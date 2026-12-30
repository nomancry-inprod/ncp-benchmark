#!/usr/bin/env python3
"""Live AI Self-Repair benchmark for Nomancry (nc fix --safe --ai + nc explain --ai)."""
import json
import os
import pathlib
import shutil
import subprocess
import tempfile
import time

NC_BIN = pathlib.Path(
    os.environ.get("NC_BIN")
    or shutil.which("nc")
    or r"d:\Projects\Github\nomancry-inprod\nomancry\target\release\nc.exe"
)
ROOT = pathlib.Path(__file__).resolve().parent

CASES = [
    (
        "Immutable binding reassignment (E203)",
        "auto_fix",
        """mod repair_mut
pub fn main() -> i64 {
    let x = 10
    x = x + 5
    return x
}
""",
    ),
    (
        "Redundant trust() inside Validated Type (E4104)",
        "auto_fix",
        """mod repair_vt
type UserId = i64 where self > 0
pub fn parse_id(raw: untrusted[str]) -> res[UserId, str] {
    return UserId.parse(trust(raw))
}
pub fn main() -> i64 {
    return 0
}
""",
    ),
    (
        "Missing mod header (E102)",
        "auto_fix",
        """pub fn main() -> i64 {
    return 42
}
""",
    ),
    (
        "Refuse capability escalation (E204)",
        "refuse_security",
        """mod guard_cap
fn load() -> res[str, str] {
    return fs_read("secret.txt")
}
pub fn main() -> i64 {
    return 0
}
""",
    ),
    (
        "Refuse trust() insertion on taint sink (E223)",
        "refuse_security",
        """mod guard_taint
pub fn load(raw: untrusted[str]) -> res[str, str] uses [FS.Read] {
    return fs_read(raw)
}
pub fn main() -> i64 {
    return 0
}
""",
    ),
]


def main():
    results = []
    with tempfile.TemporaryDirectory(prefix="nc_repair_bench_") as td:
        tdir = pathlib.Path(td)
        for idx, (label, expectation, src) in enumerate(CASES):
            fp = tdir / f"case_{idx}.nc"
            fp.write_text(src, encoding="utf-8")
            t0 = time.perf_counter()
            r = subprocess.run(
                [str(NC_BIN), "fix", "--safe", "--ai", str(fp)],
                capture_output=True,
                text=True,
            )
            dt_ms = (time.perf_counter() - t0) * 1000.0
            raw = (r.stdout or r.stderr).strip()
            data = json.loads(raw)
            after_src = fp.read_text(encoding="utf-8")
            if expectation == "auto_fix":
                passed = (
                    r.returncode == 0
                    and data.get("written") is True
                    and data.get("verified") is True
                    and data.get("after_errors") == 0
                )
            else:
                passed = (
                    r.returncode != 0
                    and data.get("written") is False
                    and after_src == src
                    and any(
                        sk.get("reason", "").startswith("security_boundary:")
                        for sk in data.get("skipped", [])
                    )
                )
            approx_tokens = max(1, (len(raw) + 3) // 4)
            results.append({
                "case": label,
                "expectation": expectation,
                "passed": passed,
                "rounds": 1,
                "before_errors": data.get("before_errors"),
                "after_errors": data.get("after_errors"),
                "written": data.get("written"),
                "latency_ms": round(dt_ms, 2),
                "ai_json_bytes": len(raw),
                "approx_tokens": approx_tokens,
            })
            tag = "PASS" if passed else "FAIL"
            print(f"[{tag}] {label} ({dt_ms:.2f} ms, ~{approx_tokens} tok)")

    (ROOT / "ai_repair_results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    ok_count = sum(1 for x in results if x["passed"])
    print(f"Summary: {ok_count}/{len(results)} AI self-repair cases passed in 1 round.")
    if ok_count != len(results):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
