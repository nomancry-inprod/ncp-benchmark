# `ncp-benchmark`: Cross-Language Benchmarks for Nomancry (`nc`)

Standard microbenchmarks comparing **Nomancry (`nc`)** against **C99**, **Rust** (unchecked & overflow-checked), **Go**, **Node.js**, and **Python 3**.

Every language computes the **exact same algorithm** and stdout is **verified identical** across all 7 targets before recording timings.

## Latest Results (Median Wall-Clock, `ms`)

> Lower is better. `nc` checks integer overflow by default, so **Rust (overflow checks)** is the like-for-like comparison column.

| Workload | Verified Output | Nomancry (`nc`) | C99 (`zig cc -O2`) | Rust (`-O2`) | Rust (overflow checks) | Go | Node.js | Python 3 |
| :--- | :---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** (recursive calls) | `39088169` | **130.81 ms** | 129.88 ms | 102.60 ms | 140.76 ms | 161.87 ms | 313.66 ms | 3729.09 ms |
| **`primes`** (trial div `2..200k`) | `17984` | **16.70 ms** | 16.57 ms | 16.29 ms | 17.60 ms | 24.93 ms | 47.89 ms | 380.65 ms |
| **`collatz`** (steps `1..200k`) | `22938602` | **31.98 ms** | 26.78 ms | 28.86 ms | 42.19 ms | 42.54 ms | 164.44 ms | 1393.33 ms |

## Performance: Relative Ratio (`Nomancry / Other`, below `1.00x` means `nc` is faster)

| Workload | vs C99 | vs Rust (`-O2`) | vs Rust (checked) | vs Go | vs Node.js | vs Python 3 |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** | `1.01x` | `1.27x` | **`0.93x`** | **`0.81x`** | **`0.42x`** (2.4x faster) | **`0.04x`** (28.5x faster) |
| **`primes`** | `1.01x` | `1.03x` | **`0.95x`** | **`0.67x`** | **`0.35x`** (2.9x faster) | **`0.04x`** (22.8x faster) |
| **`collatz`** | `1.19x` | `1.11x` | **`0.76x`** | **`0.75x`** | **`0.19x`** (5.1x faster) | **`0.02x`** (43.6x faster) |

## Security & Defense Verification (Live Compile-Time Probes)

Run `python security_bench.py` to verify that `nc check --ai` rejects unsafe patterns **at compile time** before any binary is produced:

| Attack / Footgun Probe | Expected Code | Result | Check Latency |
| :--- | :--- | :---: | ---: |
| Missing capability (ambient file read) | `E204_MISSING_CAPABILITY` | **BLOCKED** | `48.50 ms` |
| Secret leak to stdout (`secret[str]` → `print`) | `E216_SECRET_LEAK` | **BLOCKED** | `32.76 ms` |
| Linear resource reuse / double-spend | `E219_USE_AFTER_MOVE` | **BLOCKED** | `46.66 ms` |
| Heap allocation inside `#[no_heap]` | `E262_NO_HEAP_VIOLATION` | **BLOCKED** | `75.93 ms` |

Raw results: [`security_results.json`](security_results.json) (`4/4` blocked at compile time).

## Built-In Defense Matrix (Default Compiler Enforcement)

| Defense Mechanism | Nomancry (`nc`) | Blood *(pre-alpha)* | C99 | Rust | Go | Node.js | Python 3 |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Integer overflow trap (default release)** | ✅ Yes (`exit 106`) | ⚠️ Checked/typed | ❌ UB | ⚠️ Debug only (`-C overflow-checks`) | ❌ Wraps | ❌ Float | ✅ BigInt |
| **Memory safety without GC** | ✅ Perceus RC | ✅ Ownership (no lifetimes) | ❌ Manual | ✅ Ownership/Borrow | ⚠️ GC | ⚠️ GC | ⚠️ GC |
| **Static function capability/effect declarations** | ✅ `uses [...]` | ✅ `needs { ... }` | ❌ | ❌ | ❌ | ❌ | ❌ |
| **Swappable mock effect handlers in tests** | ✅ `provide { MemFs, FakeClock, MemEnv }` | ✅ `provide { MemFs }` | ❌ | ❌ | ❌ | ❌ | ❌ |
| **Scoped path/host/FFI permissions in signatures** | ✅ Built-in | ⚠️ Service-level | ❌ | ❌ | ❌ | ⚠️ Runtime flag | ❌ |
| **Secret taint tracking + constant-time `ct_eq` + zeroize** | ✅ Built-in (`secret[T]`) | ⚠️ Tooling (`ctgrind`) | ❌ | ⚠️ Crates | ❌ | ❌ | ❌ |
| **Untrusted AI/network input taint tracking** | ✅ Built-in (`untrusted[T]`) | ❌ | ❌ | ❌ | ❌ | ❌ | ❌ |
| **Linear / single-use types (nonce/lease reuse guard)** | ✅ Built-in (`linear struct`) | ⚠️ Ownership/linear | ❌ | ⚠️ Affine (drop allowed) | ❌ | ❌ | ❌ |
| **Compile-time allocation-free check (`#[no_heap]`)** | ✅ Built-in + `-DNC_NO_HEAP=1` | ❌ | ❌ | ⚠️ `no_std` (crate-level) | ❌ | ❌ | ❌ |
| **Built-in `pre`/`post` contracts + fuzzer / SMT prover** | ✅ Built-in (`nc fuzz`, `nc prove`, `nc verify`) | ✅ `verify` + prop shrinking | ❌ | ❌ (external) | ❌ | ❌ | ❌ |
| **First-class honeytokens (`canary[T]`)** | ✅ Built-in | ❌ | ❌ | ❌ | ❌ | ❌ | ❌ |
| **Default-on signed package lock (ML-DSA-65)** | ✅ Built-in (`E266`) | ❌ | ❌ | ❌ | ⚠️ Checksum DB | ⚠️ Optional | ❌ |
| **Built-in OS kernel sandbox flag (`--os-sandbox`)** | ✅ Built-in | ❌ | ❌ | ❌ | ❌ | ⚠️ Experimental | ❌ |

> **Blood note:** Based on the local [`anomalyco/blood`](https://github.com/anomalyco/blood) repository (`pre-alpha`, Windows support marked *experimental*). No `blood.exe` binary is installed on this host, so Blood is included in the **architecture & defense matrix** only (no fabricated runtime timings).

## Nomancry (`nc`) vs Blood: Key Architectural Differences

| Dimension | Nomancry (`nc`) | Blood (`anomalyco/blood`) |
| :--- | :--- | :--- |
| **Backend** | ISO C99 (Clang/GCC/MSVC/Zig) + WASM + WGSL | Native LLVM / direct dev backends (`dev_x64`, `dev_arm64`) + WASM |
| **Windows status** | First-class (`v4.0.0`, CI + Scoop + installer) | Experimental (source bootstrap guide) |
| **Effect system** | Capability isolation (`uses [...]` + `[policy]` + `nc audit --diff`) + `provide { MemFs, FakeClock, MemEnv }` | Testability-oriented algebraic services (`needs { ... }` + `provide { MemFs }`) |
| **Security primitives** | `secret[T]`, `untrusted[T]`, `canary[T]`, `linear struct`, `#[no_heap]`, ML-DSA-65 lockfile, `--os-sandbox` | Compile-time ownership checker (known pre-alpha gaps), `verify` model checker |
| **Compile speed** | Per-module C99 cache (incremental ~120–134 ms) | Self-hosted incremental cache (~0.2 s on 3.6M LOC claimed in README) |
| **AI agent ergonomics** | `nc mcp` (17 tools), `--ai` JSON patches, `ncp-skills`, PR `audit-pr` gate | `skills/`, property shrinking, `blood check` fast incremental feedback |

> **Honest caveat:** Both Nomancry's and Blood's cryptography implementations have **not** yet undergone independent third-party audits. In `nc`, capabilities are enforced at compile time for `.nc` code (use `--os-sandbox` when calling `FFI` or `Proc`).

## Environment & Methodology

- **Platform:** Windows (`x86_64`), see raw timings in [`results.json`](results.json)
- **Method:** 1 warmup run + 3 timed runs per workload/language (whole-process wall-clock median)
- **Compilers:**
  - Nomancry: `nc 4.0.0` (`nc emit-c` → `zig cc -std=c99 -O2 -DNDEBUG`)
  - C99: `zig cc -std=c99 -O2 -Wall -Wextra` (`zig 0.17.1`)
  - Rust: `rustc 1.96.1` (`-C opt-level=2` and `-C opt-level=2 -C overflow-checks=on`)
  - Go: `go build`
  - Node.js / Python 3: system runtime (`node`, `python`)
- **Known limitation:** This suite currently focuses on integer/branch/recursion compute. For string workloads (`str_concat`, `str_search`), see [`nomancry/bench/CROSS_LANG.md`](https://github.com/nomancry-inprod/nomancry/blob/main/bench/CROSS_LANG.md).

## Reproduce

```sh
python run_bench.py
```

Raw machine-readable output is saved to [`results.json`](results.json).
