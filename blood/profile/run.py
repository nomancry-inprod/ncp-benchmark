"""Compare P0 and Blood. Timing and instrumentation always use separate processes."""
import hashlib
import json
import os
from pathlib import Path
import platform
import random
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parents[1]
OUT = ROOT / "out"
OUT.mkdir(exist_ok=True)
NC = os.environ["NC_AFTER"]
CHECKS = {
    "hashmap": ([], [24498425]),
    "json_rt": ([], [300070000]),
    "map": (["upsert", "read"], [24498425]),
    "long": (["upsert", "read"], [24498425]),
    "integer": (["upsert", "read"], [24498425]),
    "secure": (["upsert", "read"], [24498425]),
    "keys": (["format_len", "cached_upsert", "cached_read", "cached_set", "direct_read"],
             [24498425, 1088900, 24498425, 1799990000]),
    "json": (["roundtrip", "encode_len", "decode_vec", "decode_index", "decode_hot"], [300070000, 300890000, 300070000, 1036670, 300070000]),
}
ORDER = [(0, 1, 2), (2, 1, 0), (1, 2, 0), (0, 2, 1), (2, 0, 1), (1, 0, 2)]


def output(cmd, **kw):
    return subprocess.check_output(cmd, text=True, timeout=180, **kw).strip()


def compile_one(tmp, case, lang):
    src = tmp / f"{case}-{lang}"
    src.mkdir()
    target = src / "run"
    original = case in ("hashmap", "json_rt")
    if lang == "nc":
        path = (REPO / "workloads" / case / (case + ".nc")) if original else ROOT / (case + ".nc")
        shutil.copyfile(path, src / path.name)
        subprocess.run([NC,"build","--release","--no-cache",path.name,"-o",str(target)],
                       cwd=src,check=True,timeout=120)
    else:
        path = ROOT.parent / case / "main.blood" if original else ROOT / (case + ".blood")
        shutil.copyfile(path, src / "main.blood")
        shutil.copyfile(ROOT.parent / "fib" / "package.blood", src / "package.blood")
        subprocess.run(["blood","--db",str(tmp/("db-"+case)),"build","--release","--opt","3",
                        "--symbols","bench.main","-o",str(target)],cwd=src,check=True,timeout=120)
    return target, path


def invoke(case, exe):
    labels, expected = CHECKS[case]
    start = time.perf_counter_ns()
    raw = output([exe])
    elapsed = time.perf_counter_ns() - start
    nums = [int(v) for v in raw.split()]
    if nums[len(labels):] != expected or any(t <= 0 for t in nums[:len(labels)]):
        raise RuntimeError((case, exe, raw, expected))
    values = dict(zip(labels,nums))
    if case in ("map", "secure", "integer", "long"):
        values["map_total"] = sum(values.values())
    if case == "keys":
        values["cached_total"] = values["cached_upsert"] + values["cached_read"]
    if not labels:
        values["process"] = elapsed
    return values


def instrument(case, lang, exe, path):
    # The NC diagnostic build retains inlining locations. Timings always use nc build above.
    stem = case + "-" + lang
    folder = OUT / stem
    folder.mkdir(exist_ok=True)
    if lang == "nc":
        c = folder / "generated.c"
        with c.open("w") as f:
            subprocess.run([NC,"emit-c",str(path)],stdout=f,check=True)
        diag = exe.parent / "lineinfo"
        subprocess.run([os.environ["CC"],"-std=c99","-O3","-DNDEBUG","-gdwarf-4","-g",
                        "-pthread",str(c),"-lm","-o",str(diag)],check=True)
        invoke(case,diag)
    else:
        diag = exe
    want = str(CHECKS[case][1][0])
    for mode, binary, flags in [
        ("heap",exe,["--tool=memcheck","--leak-check=no"]),
        ("counts",diag,["--tool=callgrind","--cache-sim=yes","--branch-sim=yes",
                        "--read-inline-info=yes","--callgrind-out-file=counts.out"]),
    ]:
        args = ["valgrind","--log-file="+mode+".log",*flags,str(binary)]
        got = output(args,cwd=folder)
        if got != want:
            raise ValueError((stem, mode, got, want))
    for metric in ("Ir","D1mr","Bcm"):
        with (folder / (metric+".txt")).open("w") as f:
            subprocess.run(["callgrind_annotate","--auto=no","--inclusive=no","--threshold=98",
                            "--show="+metric,"counts.out"],cwd=folder,stdout=f,check=True)
    print("Profiled",stem,flush=True)


def main(tmp):
    runs = int(sys.argv[1])
    if runs < 6 or runs > 120 or runs % 6:
        raise ValueError("Use a multiple of six, 6 to 120")
    cpu = next(l for l in Path("/proc/cpuinfo").read_text().splitlines() if l.startswith("model name"))
    info = dict(cpu=cpu.split(":",1)[1].strip(),cpus=os.cpu_count(),platform=platform.platform(),
                versions={l:output([l,"--version"]) for l in [NC,"blood","clang","valgrind"]},
                units="ns",warmups=3,runs=runs,checks=CHECKS,hashes={},samples={},stats={})
    print(info["versions"],info["cpu"],flush=True)
    groups = {}
    binaries = {}
    for c in CHECKS:
        groups[c]=[]
        for lang in (["blood"] if c=="secure" else ["nc","blood"]):
            k = c+"-"+lang
            binaries[k]=compile_one(tmp,c,lang)
            groups[c].append(k)
            info["hashes"][k]=[hashlib.sha256(p.read_bytes()).hexdigest() for p in binaries[k]]
            info["samples"][k]=[]
    groups["map"] += groups.pop("secure")
    rng=random.Random(448)
    for i in range(-3,runs):
        cases=list(groups)
        rng.shuffle(cases)
        for c in cases:
            ids=groups[c]
            indices=ORDER[i%6] if len(ids)==3 else ((0,1) if i%2==0 else (1,0))
            for idx in indices:
                k=ids[idx]
                sample=invoke(k.split("-")[0],binaries[k][0])
                if i>=0:
                    info["samples"][k].append(sample)
    for k,rs in info["samples"].items():
        stats={}
        for label in rs[0]:
            vals=[r[label] for r in rs]
            q=statistics.quantiles(vals,n=4,method="inclusive")
            stats[label]=dict(q1=q[0],median=q[1],q3=q[2])
        info["stats"][k]=stats
        print(k,{n:round(s["median"]/1e6,4) for n,s in stats.items()},"ms",flush=True)
    (OUT/"profile.json").write_text(json.dumps(info,indent=2))
    errors=[]
    for c in ("hashmap","json_rt"):
        for lang in ("nc","blood"):
            try:
                instrument(c,lang,*binaries[c+"-"+lang])
            except Exception as exc:
                errors.append(str(exc))
                print("Instrumentation error",c,lang,exc,flush=True)
    if errors:
        raise RuntimeError(errors)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="p0-prof-") as d:
        main(Path(d))
