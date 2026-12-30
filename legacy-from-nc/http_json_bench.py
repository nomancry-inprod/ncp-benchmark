#!/usr/bin/env python3
"""Zero-dependency HTTP/JSON load benchmark (Python 3 stdlib only).

Measures req/sec, latency (min/mean/p50/p95/p99/max in ms), non-2xx/transport
errors, and optional target-process RSS/RAM (MB) on Windows, Linux, and macOS.

Examples:
    python bench/http_json_bench.py --url http://127.0.0.1:8080/healthz \\
        --concurrency 16 --duration 5 --pid 12345

    python bench/http_json_bench.py --url http://127.0.0.1:8080/api/items \\
        --method POST --body '{"name":"widget","value":42}' \\
        --concurrency 8 --requests 200 --keep-alive --json-out bench/out/http_json.json
"""

from __future__ import annotations

import argparse
import datetime
import http.client
import json
import math
import os
import platform
import subprocess
import sys
import threading
import time
from collections import Counter
from pathlib import Path
from typing import Any
from urllib.parse import urlsplit


def _windows_rss_mb(pid: int) -> float | None:
    """Return WorkingSetSize in MiB for a Windows PID via ctypes (no deps)."""
    try:
        import ctypes
        from ctypes import wintypes

        class PROCESS_MEMORY_COUNTERS_EX(ctypes.Structure):
            _fields_ = [
                ("cb", wintypes.DWORD),
                ("PageFaultCount", wintypes.DWORD),
                ("PeakWorkingSetSize", ctypes.c_size_t),
                ("WorkingSetSize", ctypes.c_size_t),
                ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                ("QuotaPagedPoolUsage", ctypes.c_size_t),
                ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                ("PagefileUsage", ctypes.c_size_t),
                ("PeakPagefileUsage", ctypes.c_size_t),
                ("PrivateUsage", ctypes.c_size_t),
            ]

        PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        handle = kernel32.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, int(pid))
        if not handle:
            return None
        try:
            counters = PROCESS_MEMORY_COUNTERS_EX()
            counters.cb = ctypes.sizeof(counters)
            get_mem = getattr(kernel32, "K32GetProcessMemoryInfo", None)
            if get_mem is None:
                psapi = ctypes.WinDLL("psapi", use_last_error=True)
                get_mem = psapi.GetProcessMemoryInfo
            ok = get_mem(handle, ctypes.byref(counters), counters.cb)
            if not ok:
                return None
            return counters.WorkingSetSize / (1024.0 * 1024.0)
        finally:
            kernel32.CloseHandle(handle)
    except Exception:
        return None


def read_rss_mb(pid: int | None) -> float | None:
    """Read resident set size (MiB) for a PID, or None if unavailable.

    - Windows: WorkingSetSize via K32GetProcessMemoryInfo / psapi.
    - Linux:   VmRSS from /proc/<pid>/status.
    - macOS/other POSIX: `ps -o rss= -p <pid>` fallback.
    """
    if pid is None:
        return None
    if sys.platform.startswith("win"):
        return _windows_rss_mb(pid)
    try:
        with open(f"/proc/{pid}/status", "r", encoding="utf-8") as fh:
            for line in fh:
                if line.startswith("VmRSS:"):
                    parts = line.split()
                    if len(parts) >= 2:
                        return int(parts[1]) / 1024.0
        return None
    except OSError:
        pass
    try:
        out = subprocess.check_output(
            ["ps", "-o", "rss=", "-p", str(pid)],
            text=True,
            stderr=subprocess.DEVNULL,
        )
        return int(out.strip()) / 1024.0
    except Exception:
        return None


def percentile(sorted_vals: list[float], pct: float) -> float:
    """Compute linear-interpolated percentile from a sorted list."""
    if not sorted_vals:
        return 0.0
    if len(sorted_vals) == 1:
        return float(sorted_vals[0])
    k = (len(sorted_vals) - 1) * (pct / 100.0)
    f = math.floor(k)
    c = math.ceil(k)
    if f == c:
        return float(sorted_vals[int(k)])
    return float(sorted_vals[f] + (sorted_vals[c] - sorted_vals[f]) * (k - f))


def _load_body(raw: str | None) -> bytes | None:
    """Parse --body string or '@path' file reference into UTF-8 bytes."""
    if raw is None:
        return None
    if raw.startswith("@"):
        return Path(raw[1:]).read_bytes()
    return raw.encode("utf-8")


def _parse_headers(items: list[str]) -> dict[str, str]:
    headers: dict[str, str] = {}
    for item in items:
        if ":" not in item:
            raise ValueError(f"Invalid header (expected 'Key: Value'): {item!r}")
        key, val = item.split(":", 1)
        headers[key.strip()] = val.strip()
    return headers


def _make_connection(scheme: str, host: str, port: int, timeout: float) -> http.client.HTTPConnection:
    if scheme == "https":
        return http.client.HTTPSConnection(host, port, timeout=timeout)
    return http.client.HTTPConnection(host, port, timeout=timeout)


def _send_one(
    conn_holder: list[http.client.HTTPConnection | None],
    scheme: str,
    host: str,
    port: int,
    method: str,
    path: str,
    headers: dict[str, str],
    body: bytes | None,
    timeout: float,
    keep_alive: bool,
) -> tuple[bool, int, int, float, str | None]:
    """Send one HTTP request; return (is_2xx, status, body_len, elapsed_ms, err)."""
    t0 = time.perf_counter()
    conn = conn_holder[0]
    try:
        if conn is None:
            conn = _make_connection(scheme, host, port, timeout)
            conn_holder[0] = conn
        conn.request(method, path, body=body, headers=headers)
        resp = conn.getresponse()
        resp_body = resp.read()
        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        status = resp.status
        conn_hdr = (resp.getheader("Connection") or "").lower()
        if not keep_alive or "close" in conn_hdr or resp.version == 10:
            conn.close()
            conn_holder[0] = None
        is_ok = 200 <= status < 300
        err = None if is_ok else f"HTTP {status}"
        return is_ok, status, len(resp_body), elapsed_ms, err
    except Exception as exc:
        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        if conn is not None:
            try:
                conn.close()
            except Exception:
                pass
            conn_holder[0] = None
        return False, 0, 0, elapsed_ms, str(exc)


def run_phase(
    scheme: str,
    host: str,
    port: int,
    method: str,
    path: str,
    headers: dict[str, str],
    body: bytes | None,
    concurrency: int,
    total_requests: int | None,
    duration: float | None,
    timeout: float,
    keep_alive: bool,
) -> tuple[list[float], Counter[int], int, int, float, list[str]]:
    """Run concurrent HTTP requests bounded by total_requests or duration."""
    latencies_ms: list[float] = []
    status_counts: Counter[int] = Counter()
    total_bytes = 0
    error_count = 0
    sample_errors: list[str] = []
    lock = threading.Lock()
    next_index = [0]
    deadline = (time.perf_counter() + duration) if duration is not None else None

    def worker() -> None:
        conn_holder: list[http.client.HTTPConnection | None] = [None]
        local_lats: list[float] = []
        local_statuses: Counter[int] = Counter()
        local_bytes = 0
        local_errors = 0
        local_sample_errors: list[str] = []
        try:
            while True:
                if deadline is not None:
                    if time.perf_counter() >= deadline:
                        break
                else:
                    with lock:
                        if total_requests is not None and next_index[0] >= total_requests:
                            break
                        next_index[0] += 1

                ok, status, nbytes, elapsed_ms, err = _send_one(
                    conn_holder,
                    scheme,
                    host,
                    port,
                    method,
                    path,
                    headers,
                    body,
                    timeout,
                    keep_alive,
                )
                local_lats.append(elapsed_ms)
                local_statuses[status] += 1
                local_bytes += nbytes
                if not ok:
                    local_errors += 1
                    if err and len(local_sample_errors) < 5:
                        local_sample_errors.append(err)
        finally:
            if conn_holder[0] is not None:
                try:
                    conn_holder[0].close()
                except Exception:
                    pass

        with lock:
            latencies_ms.extend(local_lats)
            status_counts.update(local_statuses)
            nonlocal total_bytes, error_count
            total_bytes += local_bytes
            error_count += local_errors
            for msg in local_sample_errors:
                if len(sample_errors) >= 10:
                    break
                sample_errors.append(msg)

    t_start = time.perf_counter()
    threads = [threading.Thread(target=worker, daemon=True) for _ in range(concurrency)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    wall_sec = max(time.perf_counter() - t_start, 1e-9)
    return latencies_ms, status_counts, total_bytes, error_count, wall_sec, sample_errors


def format_summary(report: dict[str, Any]) -> str:
    lat = report["latency_ms"]
    ram = report["ram_mb"]
    lines = [
        f"HTTP/JSON Load Benchmark: {report['method']} {report['url']}",
        f"  concurrency : {report['concurrency']}  keep_alive={report['keep_alive']}  warmup={report['warmup']}",
        f"  requests    : {report['total_requests']} total, {report['ok_requests']} 2xx, {report['error_count']} errors/non-2xx",
        f"  statuses    : {report['status_counts']}",
        f"  throughput  : {report['req_per_sec']:.2f} req/s  ({report['duration_sec']:.3f}s, {report['bytes_per_sec']:.0f} B/s)",
        f"  latency ms  : min={lat['min']:.3f}  p50={lat['p50']:.3f}  p95={lat['p95']:.3f}  p99={lat['p99']:.3f}  max={lat['max']:.3f}  mean={lat['mean']:.3f}",
    ]
    if ram["pid"] is not None:
        def _fmt(v: float | None) -> str:
            return f"{v:.2f}" if v is not None else "n/a"

        lines.append(
            f"  ram mb (pid {ram['pid']}): before={_fmt(ram['before'])}  peak={_fmt(ram['peak'])}  after={_fmt(ram['after'])}"
        )
    if report["sample_errors"]:
        lines.append(f"  errors (sample): {report['sample_errors']}")
    return "\n".join(lines)


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="Zero-dependency HTTP/JSON load benchmark (stdlib only)")
    p.add_argument("--url", required=True, help="Target URL (e.g. http://127.0.0.1:8080/healthz)")
    p.add_argument("--method", default="GET", help="HTTP method (default: GET)")
    p.add_argument("--body", default=None, help="JSON body string, or @path to read body from file")
    p.add_argument(
        "--header",
        action="append",
        default=[],
        help="Extra HTTP header as 'Key: Value' (repeatable)",
    )
    p.add_argument("--concurrency", type=int, default=10, help="Number of worker threads (default: 10)")
    p.add_argument("--requests", type=int, default=None, help="Total measured requests")
    p.add_argument("--duration", type=float, default=None, help="Measured duration in seconds")
    p.add_argument("--warmup", type=int, default=0, help="Warmup requests before measurement (default: 0)")
    p.add_argument("--timeout", type=float, default=5.0, help="Per-request socket timeout in seconds")
    p.add_argument("--keep-alive", action="store_true", help="Reuse HTTP/1.1 connections per worker")
    p.add_argument("--pid", type=int, default=None, help="Optional target server PID to sample RSS/RAM (MB)")
    p.add_argument("--json-out", default=None, help="Optional path to write JSON benchmark report")
    return p


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.concurrency < 1:
        print("error: --concurrency must be >= 1", file=sys.stderr)
        return 2
    if args.requests is not None and args.requests < 1:
        print("error: --requests must be >= 1", file=sys.stderr)
        return 2
    if args.duration is not None and args.duration <= 0:
        print("error: --duration must be > 0", file=sys.stderr)
        return 2
    if args.requests is None and args.duration is None:
        args.requests = 1000
    if args.requests is not None and args.duration is not None:
        print("error: specify either --requests or --duration, not both", file=sys.stderr)
        return 2
    if args.warmup < 0:
        print("error: --warmup must be >= 0", file=sys.stderr)
        return 2

    parsed = urlsplit(args.url)
    scheme = parsed.scheme.lower()
    if scheme not in ("http", "https") or not parsed.hostname:
        print("error: --url must be a valid http:// or https:// URL", file=sys.stderr)
        return 2
    host = parsed.hostname
    port = parsed.port or (443 if scheme == "https" else 80)
    path = parsed.path or "/"
    if parsed.query:
        path = f"{path}?{parsed.query}"

    method = args.method.upper()
    try:
        body = _load_body(args.body)
        headers = _parse_headers(args.header)
    except (OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2

    headers.setdefault("Host", f"{host}:{port}" if parsed.port else host)
    headers.setdefault("Connection", "keep-alive" if args.keep_alive else "close")
    headers.setdefault("Accept", "application/json, */*;q=0.1")
    if body is not None:
        headers.setdefault("Content-Type", "application/json")
        headers.setdefault("Content-Length", str(len(body)))

    if args.warmup > 0:
        run_phase(
            scheme,
            host,
            port,
            method,
            path,
            headers,
            body,
            min(args.concurrency, args.warmup),
            args.warmup,
            None,
            args.timeout,
            args.keep_alive,
        )

    rss_before = read_rss_mb(args.pid)
    rss_peak = rss_before
    rss_stop = threading.Event()

    def sample_rss() -> None:
        nonlocal rss_peak
        while not rss_stop.is_set():
            val = read_rss_mb(args.pid)
            if val is not None and (rss_peak is None or val > rss_peak):
                rss_peak = val
            rss_stop.wait(0.05)

    rss_thread: threading.Thread | None = None
    if args.pid is not None:
        rss_thread = threading.Thread(target=sample_rss, daemon=True)
        rss_thread.start()

    latencies_ms, status_counts, total_bytes, error_count, wall_sec, sample_errors = run_phase(
        scheme,
        host,
        port,
        method,
        path,
        headers,
        body,
        args.concurrency,
        args.requests,
        args.duration,
        args.timeout,
        args.keep_alive,
    )

    rss_stop.set()
    if rss_thread is not None:
        rss_thread.join(timeout=1.0)
    rss_after = read_rss_mb(args.pid)
    if rss_after is not None and (rss_peak is None or rss_after > rss_peak):
        rss_peak = rss_after

    lat_sorted = sorted(latencies_ms)
    total_reqs = len(lat_sorted)
    ok_reqs = total_reqs - error_count
    mean_ms = (sum(lat_sorted) / total_reqs) if total_reqs else 0.0

    def _r(val: float | None, ndigits: int = 3) -> float | None:
        return round(val, ndigits) if val is not None else None

    report: dict[str, Any] = {
        "timestamp_utc": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "platform": platform.platform(),
        "url": args.url,
        "method": method,
        "concurrency": args.concurrency,
        "warmup": args.warmup,
        "keep_alive": args.keep_alive,
        "total_requests": total_reqs,
        "ok_requests": ok_reqs,
        "error_count": error_count,
        "status_counts": {str(k): v for k, v in sorted(status_counts.items())},
        "duration_sec": round(wall_sec, 6),
        "req_per_sec": round(total_reqs / wall_sec, 3),
        "bytes_total": total_bytes,
        "bytes_per_sec": round(total_bytes / wall_sec, 3),
        "latency_ms": {
            "min": round(lat_sorted[0], 4) if lat_sorted else 0.0,
            "mean": round(mean_ms, 4),
            "p50": round(percentile(lat_sorted, 50), 4),
            "p95": round(percentile(lat_sorted, 95), 4),
            "p99": round(percentile(lat_sorted, 99), 4),
            "max": round(lat_sorted[-1], 4) if lat_sorted else 0.0,
        },
        "ram_mb": {
            "pid": args.pid,
            "before": _r(rss_before, 3),
            "peak": _r(rss_peak, 3),
            "after": _r(rss_after, 3),
        },
        "sample_errors": sample_errors,
    }

    print(format_summary(report))
    if args.json_out:
        out_path = Path(args.json_out)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(f"wrote {out_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
