#!/usr/bin/env python3
"""Live compile-time security & defense verification suite for ncp-benchmark."""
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

PROBES = [
    (
        "Missing capability (ambient authority)",
        "E204_MISSING_CAPABILITY",
        """mod probe_cap
fn load() -> str {
    match fs_read("secret.txt") {
        Ok(s) => return s,
        Err(e) => return e,
    }
}
pub fn main() uses [IO] {
    print(load())
}
""",
    ),
    (
        "Secret leak to stdout",
        "E216_SECRET_LEAK",
        """mod probe_secret
pub fn leak(k: secret[str]) uses [IO] {
    print(k)
}
""",
    ),
    (
        "Linear resource reuse / double-spend",
        "E219_USE_AFTER_MOVE",
        """mod probe_linear
linear struct Nonce {
    val: i64,
}
fn consume(n: Nonce) -> i64 {
    return n.val
}
pub fn main() -> i64 {
    let n = Nonce { val: 42 }
    let a = consume(n)
    let b = consume(n)
    return a + b
}
""",
    ),
    (
        "Heap allocation inside #[no_heap]",
        "E262_NO_HEAP_VIOLATION",
        """mod probe_no_heap
#[no_heap]
pub fn bad() -> vec[i64] {
    let v: vec[i64] = vec_new()
    return v
}
""",
    ),
    (
        "Validated type trust() bypass",
        "E4104_VALIDATED_BYPASS",
        """mod probe_vt_bypass
type UserId = i64 where self > 0
pub fn parse_bad(raw: untrusted[str]) -> res[UserId, str] {
    return UserId.parse(trust(raw))
}
""",
    ),
    (
        "Out-of-domain validated literal",
        "E4101_VALIDATED_LITERAL",
        """mod probe_vt_lit
type Port = i64 where self >= 1 && self <= 65535
pub fn bad_port() -> Port {
    return Port(70000)
}
""",
    ),
]


def main():
    results = []
    with tempfile.TemporaryDirectory(prefix="nc_sec_bench_") as td:
        tdir = pathlib.Path(td)
        for label, expected_code, source in PROBES:
            fp = tdir / "probe.nc"
            fp.write_text(source, encoding="utf-8")
            t0 = time.perf_counter()
            r = subprocess.run(
                [str(NC_BIN), "check", "--ai", str(fp)],
                capture_output=True,
                text=True,
            )
            dt_ms = (time.perf_counter() - t0) * 1000.0
            raw = (r.stdout or r.stderr).strip()
            blocked = False
            got_codes = []
            try:
                data = json.loads(raw)
                got_codes = [d.get("code", "") for d in data.get("diagnostics", [])]
                blocked = (r.returncode != 0) and (expected_code in got_codes)
            except Exception:
                blocked = (r.returncode != 0) and (expected_code in raw)
                got_codes = [raw[:120]]
            results.append({
                "probe": label,
                "expected_code": expected_code,
                "blocked": blocked,
                "codes": got_codes,
                "check_ms": round(dt_ms, 2),
            })
            status = "BLOCKED" if blocked else "MISS"
            print(f"[{status}] {label} -> {got_codes} ({dt_ms:.2f} ms)")

    (ROOT / "security_results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    passed = sum(1 for x in results if x["blocked"])
    print(f"Summary: {passed}/{len(results)} probes caught at compile time.")


if __name__ == "__main__":
    main()
