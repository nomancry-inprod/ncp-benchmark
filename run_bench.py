#!/usr/bin/env python3
"""Standard cross-language benchmark runner for ncp-benchmark."""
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
BUILD = ROOT / ".build"
WORKLOADS = ["fib", "primes", "collatz", "hashmap", "json_rt", "mt_collatz"]
LANGS = ["nc", "c", "rust", "rust_checked", "go", "js", "py"]
LABELS = {
    "nc": "Nomancry (`nc`)",
    "c": "C99 (`zig cc -O2`)",
    "rust": "Rust (`-O2`)",
    "rust_checked": "Rust (`-O2`, overflow checks)",
    "go": "Go",
    "js": "Node.js",
    "py": "Python 3",
}
NC_BIN = pathlib.Path(r"d:\Projects\Github\nomancry-inprod\nomancry\target\release\nc.exe")
RUNS = 3


def run_cmd(cmd, env=None, cwd=None):
    return subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True, check=True)


def build_target(lang: str, wl: str):
    wdir = ROOT / "workloads" / wl
    out_exe = BUILD / f"{wl}_{lang}.exe"
    if lang == "nc":
        out_c = BUILD / f"{wl}_nc.c"
        r = run_cmd([str(NC_BIN), "emit-c", str(wdir / f"{wl}.nc")])
        out_c.write_text(r.stdout, encoding="utf-8")
        extra = ["-lws2_32", "-lbcrypt"] if os.name == "nt" else ["-pthread"]
        run_cmd(["zig", "cc", "-std=c99", "-O2", "-DNDEBUG", str(out_c), "-o", str(out_exe), *extra])
        return [str(out_exe)]
    if lang == "c":
        extra = [] if os.name == "nt" else ["-pthread"]
        run_cmd(["zig", "cc", "-std=c99", "-O2", "-Wall", "-Wextra", str(wdir / f"{wl}.c"), "-o", str(out_exe), *extra])
        return [str(out_exe)]
    if lang == "rust":
        run_cmd(["rustc", "-C", "opt-level=2", str(wdir / f"{wl}.rs"), "-o", str(out_exe)])
        return [str(out_exe)]
    if lang == "rust_checked":
        run_cmd(["rustc", "-C", "opt-level=2", "-C", "overflow-checks=on", str(wdir / f"{wl}.rs"), "-o", str(out_exe)])
        return [str(out_exe)]
    if lang == "go":
        run_cmd(["go", "build", "-o", str(out_exe), str(wdir / f"{wl}.go")])
        return [str(out_exe)]
    if lang == "js":
        return ["node", str(wdir / f"{wl}.js")]
    if lang == "py":
        return [sys.executable, str(wdir / f"{wl}.py")]
    raise ValueError(lang)


def measure(cmd):
    # 1 warmup
    w = subprocess.run(cmd, capture_output=True, text=True, check=True)
    expected = w.stdout.strip()
    times = []
    for _ in range(RUNS):
        t0 = time.perf_counter()
        r = subprocess.run(cmd, capture_output=True, text=True, check=True)
        dt = (time.perf_counter() - t0) * 1000.0
        if r.stdout.strip() != expected:
            raise RuntimeError(f"Output mismatch for {cmd}: {r.stdout.strip()} != {expected}")
        times.append(dt)
    return expected, statistics.median(times)


def main():
    if BUILD.exists():
        shutil.rmtree(BUILD)
    BUILD.mkdir(parents=True, exist_ok=True)

    results = {}
    outputs = {}
    for wl in WORKLOADS:
        results[wl] = {}
        ref_out = None
        for lang in LANGS:
            print(f"[{wl}] building & running {lang}...", flush=True)
            cmd = build_target(lang, wl)
            out, med = measure(cmd)
            if ref_out is None:
                ref_out = out
            elif out != ref_out:
                raise RuntimeError(f"Cross-lang mismatch in {wl}/{lang}: {out} != {ref_out}")
            results[wl][lang] = round(med, 2)
            print(f"   -> {out} | median {med:.2f} ms", flush=True)
        outputs[wl] = ref_out

    payload = {
        "date_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "platform": platform.platform(),
        "runs_per_workload": RUNS,
        "outputs": outputs,
        "results_ms": results,
    }
    (ROOT / "results.json").write_text(json.dumps(payload, indent=2), encoding="utf-8")
    print("Saved results.json")


if __name__ == "__main__":
    main()
