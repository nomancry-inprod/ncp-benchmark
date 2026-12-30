#!/usr/bin/env python3
"""Performance Wave 2 (v4.4) cross-language benchmark runner for ncp-benchmark.

Measures the four workloads targeted by Nomancry v4.4 Performance Wave 2
(single-pass zero-alloc-key JSON decoding, str_concat+i64 fusion, CPU-sized
async worker pool, and rare-bound-first Collatz overflow guard) against C99
(`gcc -O2`) and Rust (`rustc -O2` and `rustc -O2 -C overflow-checks=on`).
"""
import datetime
import json
import os
import pathlib
import platform
import shutil
import statistics
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent
BUILD = ROOT / ".build" / "wave2"
WORKLOADS = ["json_rt", "hashmap", "mt_collatz", "fib"]
EXPECTED_OUTPUTS = {
    "json_rt": "300070000",
    "hashmap": "24498425",
    "mt_collatz": "131434424",
    "fib": "39088169",
}
LANGS = ["nc", "c", "rust", "rust_checked"]
EXE = ".exe" if os.name == "nt" else ""
DEFAULT_NC = ROOT.parent.parent / "nomancry" / "target" / "release" / f"nc{EXE}"
if not DEFAULT_NC.exists():
    DEFAULT_NC = ROOT.parent / "nomancry" / "target" / "release" / f"nc{EXE}"
NC_BIN = pathlib.Path(os.environ.get("NC_BIN") or DEFAULT_NC)
RUNS = int(os.environ.get("BENCH_RUNS", "5"))
CC = os.environ.get("CC", "gcc")


def run_cmd(cmd, env=None, cwd=None):
    r = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"{cmd} exited with {r.returncode}:\n{r.stderr or r.stdout}")
    return r


def verify_output(wl: str, lang: str, got: str, expected: str):
    cleaned = got.strip()
    if cleaned != expected:
        raise AssertionError(
            f"Parity mismatch on {wl}/{lang}: expected {expected!r}, got {cleaned!r}"
        )


def cpu_model():
    cpuinfo = pathlib.Path("/proc/cpuinfo")
    if cpuinfo.exists():
        for line in cpuinfo.read_text(encoding="utf-8").splitlines():
            if line.startswith("model name"):
                return line.split(":", 1)[1].strip()
    return platform.processor()


def tool_versions():
    return {
        "nc": run_cmd([str(NC_BIN), "--version"]).stdout.strip(),
        "cc": run_cmd([CC, "--version"]).stdout.splitlines()[0].strip(),
        "rustc": run_cmd(["rustc", "--version"]).stdout.strip(),
    }


def build_target(lang: str, wl: str):
    wdir = ROOT / "workloads" / wl
    out_exe = BUILD / f"{wl}_{lang}{EXE}"
    if lang == "nc":
        out_c = BUILD / f"{wl}_nc.c"
        r = run_cmd([str(NC_BIN), "emit-c", str(wdir / f"{wl}.nc")])
        out_c.write_text(r.stdout, encoding="utf-8")
        extra = ["-lws2_32", "-lbcrypt"] if os.name == "nt" else ["-pthread"]
        run_cmd([CC, "-std=c99", "-O2", "-DNDEBUG", str(out_c), "-o", str(out_exe), *extra])
        return [str(out_exe)]
    if lang == "c":
        extra = [] if os.name == "nt" else ["-pthread"]
        run_cmd([CC, "-std=c99", "-O2", "-Wall", "-Wextra", str(wdir / f"{wl}.c"), "-o", str(out_exe), *extra])
        return [str(out_exe)]
    if lang == "rust":
        run_cmd(["rustc", "-C", "opt-level=2", str(wdir / f"{wl}.rs"), "-o", str(out_exe)])
        return [str(out_exe)]
    if lang == "rust_checked":
        run_cmd(
            ["rustc", "-C", "opt-level=2", "-C", "overflow-checks=on", str(wdir / f"{wl}.rs"), "-o", str(out_exe)]
        )
        return [str(out_exe)]
    raise ValueError(f"Unknown lang: {lang}")


def time_once(cmd, wl: str, lang: str):
    t0 = time.perf_counter()
    r = run_cmd(cmd)
    dt_ms = (time.perf_counter() - t0) * 1000.0
    verify_output(wl, lang, r.stdout, EXPECTED_OUTPUTS[wl])
    return dt_ms


def run_self_test():
    try:
        verify_output("json_rt", "nc", "999999", EXPECTED_OUTPUTS["json_rt"])
    except AssertionError:
        print("Self-test PASS: parity guard rejected mismatched stdout")
        return 0
    print("Self-test FAIL: parity guard accepted mismatched stdout", file=sys.stderr)
    return 1


def main():
    if "--self-test" in sys.argv:
        return run_self_test()

    if not NC_BIN.exists():
        raise FileNotFoundError(f"nc binary not found at {NC_BIN}; set NC_BIN")

    shutil.rmtree(BUILD, ignore_errors=True)
    BUILD.mkdir(parents=True, exist_ok=True)

    versions = tool_versions()
    results_ms = {}
    min_max_ms = {}
    ratios_vs_c = {}

    for wl in WORKLOADS:
        cmds = {lang: build_target(lang, wl) for lang in LANGS}
        # 1 warmup run per language
        for lang in LANGS:
            time_once(cmds[lang], wl, lang)
        samples = {lang: [] for lang in LANGS}
        for _ in range(RUNS):
            for lang in LANGS:
                samples[lang].append(time_once(cmds[lang], wl, lang))
        results_ms[wl] = {lang: round(statistics.median(samples[lang]), 2) for lang in LANGS}
        min_max_ms[wl] = {
            lang: [round(min(samples[lang]), 2), round(max(samples[lang]), 2)]
            for lang in LANGS
        }
        c_med = results_ms[wl]["c"]
        ratios_vs_c[wl] = {
            lang: round(results_ms[wl][lang] / c_med, 2) if c_med > 0 else 0.0
            for lang in LANGS
        }
        print(
            f"{wl:12s} | nc={results_ms[wl]['nc']:7.2f} ms ({ratios_vs_c[wl]['nc']:.2f}x C) "
            f"| c={results_ms[wl]['c']:7.2f} ms "
            f"| rust={results_ms[wl]['rust']:7.2f} ms "
            f"| rust_chk={results_ms[wl]['rust_checked']:7.2f} ms"
        )

    out = {
        "date_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "platform": platform.platform(),
        "cpu": cpu_model(),
        "cpu_count": os.cpu_count(),
        "versions": versions,
        "runs_per_workload": RUNS,
        "outputs": EXPECTED_OUTPUTS,
        "results_ms": results_ms,
        "min_max_ms": min_max_ms,
        "ratios_vs_c": ratios_vs_c,
    }
    out_path = ROOT / "perf_wave2_results.json"
    out_path.write_text(json.dumps(out, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {out_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
