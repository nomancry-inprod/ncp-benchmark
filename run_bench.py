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
EXE = ".exe" if os.name == "nt" else ""
# NC_BIN overrides the default, which is a release build in a sibling `nomancry` checkout.
NC_BIN = pathlib.Path(os.environ.get("NC_BIN") or ROOT.parent / "nomancry" / "target" / "release" / f"nc{EXE}")
RUNS = int(os.environ.get("BENCH_RUNS", "5"))
# zig cc targets the host CPU by default; rustc and go target the baseline CPU.
ZIG_CC = ["zig", "cc", "-std=c99", "-O2", "-mcpu=baseline"]


def run_cmd(cmd, env=None, cwd=None):
    r = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"{cmd} exited with {r.returncode}:\n{r.stderr or r.stdout}")
    return r


def tool_versions():
    cmds = {
        "nc": [str(NC_BIN), "--version"],
        "zig": ["zig", "version"],
        "rustc": ["rustc", "--version"],
        "go": ["go", "version"],
        "node": ["node", "--version"],
        "python": [sys.executable, "--version"],
    }
    return {name: run_cmd(cmd).stdout.strip() for name, cmd in cmds.items()}


def cpu_model():
    cpuinfo = pathlib.Path("/proc/cpuinfo")
    if cpuinfo.exists():
        for line in cpuinfo.read_text(encoding="utf-8").splitlines():
            if line.startswith("model name"):
                return line.split(":", 1)[1].strip()
    return platform.processor()


def build_target(lang: str, wl: str):
    wdir = ROOT / "workloads" / wl
    out_exe = BUILD / f"{wl}_{lang}{EXE}"
    if lang == "nc":
        out_c = BUILD / f"{wl}_nc.c"
        r = run_cmd([str(NC_BIN), "emit-c", str(wdir / f"{wl}.nc")])
        out_c.write_text(r.stdout, encoding="utf-8")
        extra = ["-lws2_32", "-lbcrypt"] if os.name == "nt" else ["-pthread"]
        run_cmd([*ZIG_CC, "-DNDEBUG", str(out_c), "-o", str(out_exe), *extra])
        return [str(out_exe)]
    if lang == "c":
        extra = [] if os.name == "nt" else ["-pthread"]
        run_cmd([*ZIG_CC, "-Wall", "-Wextra", str(wdir / f"{wl}.c"), "-o", str(out_exe), *extra])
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


def measure_all(cmds):
    """Time all languages round-robin so machine drift affects every one of them."""
    langs = list(cmds)
    times = {lang: [] for lang in langs}
    expected = None
    for round_no in range(1 + RUNS):  # round 0 is the warmup
        shift = round_no % len(langs)
        for lang in langs[shift:] + langs[:shift]:
            t0 = time.perf_counter()
            r = subprocess.run(cmds[lang], capture_output=True, text=True, check=True)
            dt = (time.perf_counter() - t0) * 1000.0
            out = r.stdout.strip()
            if expected is None:
                expected = out
            elif out != expected:
                raise RuntimeError(f"Output mismatch for {cmds[lang]}: {out} != {expected}")
            if round_no > 0:
                times[lang].append(dt)
    return expected, times


def main():
    if BUILD.exists():
        shutil.rmtree(BUILD)
    BUILD.mkdir(parents=True, exist_ok=True)

    if os.getenv("NC_NATIVE_CPU") == "1":
        cpuinfo = pathlib.Path("/proc/cpuinfo")
        if platform.machine() != "x86_64" or not cpuinfo.exists() or "aes" not in cpuinfo.read_text().split():
            raise SystemExit("NC_NATIVE_CPU=1 requires Linux x86_64 with AES-NI")
        ZIG_CC.append("-maes")
    versions = tool_versions()
    print(json.dumps(versions, indent=2), flush=True)
    results = {}
    spread = {}
    outputs = {}
    for wl in WORKLOADS:
        print(f"[{wl}] building...", flush=True)
        cmds = {lang: build_target(lang, wl) for lang in LANGS}
        outputs[wl], times = measure_all(cmds)
        results[wl] = {lang: round(statistics.median(t), 2) for lang, t in times.items()}
        spread[wl] = {lang: [round(min(t), 2), round(max(t), 2)] for lang, t in times.items()}
        for lang in LANGS:
            lo, hi = spread[wl][lang]
            print(f"   {lang:12s} median {results[wl][lang]:9.2f} ms  [{lo:.2f} .. {hi:.2f}]", flush=True)

    payload = {
        "date_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "platform": platform.platform(),
        "cpu": cpu_model(),
        "cpu_count": os.cpu_count(),
        "versions": versions,
        "nc_revision": os.getenv("NC_REV"),
        "zig_cc": ZIG_CC,
        "nc_extra_flags": ["-DNDEBUG"],
        "runs_per_workload": RUNS,
        "outputs": outputs,
        "results_ms": results,
        "min_max_ms": spread,
    }
    (ROOT / "results.json").write_text(json.dumps(payload, indent=2), encoding="utf-8")
    print("Saved results.json")


if __name__ == "__main__":
    main()
