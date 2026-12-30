# `ncp-benchmark`: Cross-Language Benchmarks for Nomancry (`nc`)

Standard microbenchmarks comparing **Nomancry (`nc`)** against **C99**, **Rust** (unchecked & overflow-checked), **Go**, **Node.js**, and **Python 3**.

Every language computes the **exact same algorithm** and stdout is **verified identical** across all 7 targets before recording timings.

## Latest Results (Median Wall-Clock, `ms`)

> Lower is better. `nc` checks integer overflow by default, so **Rust (overflow checks)** is the like-for-like comparison column.

| Workload | Verified Output | Nomancry (`nc`) | C99 (`zig cc -O2`) | Rust (`-O2`) | Rust (overflow checks) | Go | Node.js | Python 3 |
| :--- | :---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** (recursive calls) | `39088169` | **127.72 ms** | 101.06 ms | 84.49 ms | 126.53 ms | 159.57 ms | 307.21 ms | 4488.43 ms |
| **`primes`** (trial div `2..200k`) | `17984` | **20.22 ms** | 18.08 ms | 16.24 ms | 16.46 ms | 26.99 ms | 49.13 ms | 406.87 ms |
| **`collatz`** (steps `1..200k`) | `22938602` | **39.05 ms** | 33.96 ms | 31.18 ms | 78.47 ms | 53.71 ms | 191.36 ms | 3265.16 ms |
| **`hashmap`** (100k ops + 100k gets) | `24498425` | **55.57 ms** | 26.11 ms | 63.13 ms | 63.03 ms | 30.22 ms | 70.64 ms | 171.08 ms |
| **`json_rt`** (20k JSON roundtrips) | `300070000` | **37.54 ms** | 20.75 ms | 13.14 ms | 15.38 ms | 34.33 ms | 62.60 ms | 183.66 ms |
| **`mt_collatz`** (4 threads, `1..1M`) | `131434424` | **120.77 ms** | 65.87 ms | 66.52 ms | 122.11 ms | 84.67 ms | 1482.20 ms | 16103.98 ms |

## Performance: Relative Ratio (`Nomancry / Other`, below `1.00x` means `nc` is faster)

| Workload | vs C99 | vs Rust (`-O2`) | vs Rust (checked) | vs Go | vs Node.js | vs Python 3 |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** | `1.26x` | `1.51x` | `1.01x` | **`0.80x`** | **`0.42x`** (2.4x faster) | **`0.03x`** (35.1x faster) |
| **`primes`** | `1.12x` | `1.25x` | `1.23x` | **`0.75x`** | **`0.41x`** (2.4x faster) | **`0.05x`** (20.1x faster) |
| **`collatz`** | `1.15x` | `1.25x` | **`0.50x`** | **`0.73x`** | **`0.20x`** (4.9x faster) | **`0.01x`** (83.6x faster) |
| **`hashmap`** | `2.13x` | **`0.88x`** | **`0.88x`** | `1.84x` | **`0.79x`** (1.3x faster) | **`0.32x`** (3.1x faster) |
| **`json_rt`** | `1.81x` | `2.86x` | `2.44x` | `1.09x` | **`0.60x`** (1.7x faster) | **`0.20x`** (4.9x faster) |
| **`mt_collatz`** | `1.83x` | `1.82x` | **`0.99x`** | `1.43x` | **`0.08x`** (12.3x faster) | **`0.01x`** (133.3x faster) |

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
- **Workload notes:**
  - `hashmap` uses each language's built-in map (`map[str, i64]` in `nc`, `HashMap` in Rust with default SipHash, `map[string]int64` in Go, `Map` in JS, `dict` in Python, custom FNV-1a open-addressing in C99).
  - `json_rt` uses `#[derive(Json)]` in `nc`, `encoding/json` in Go, `JSON.parse/stringify` in JS, `json` in Python, and minimal hand-written struct parsers in standalone C99/Rust (no external crates).
  - `mt_collatz` spawns 4 real OS threads/workers (`spawn`/`await` in `nc`, Win32/pthread in C99, `std::thread` in Rust, goroutines in Go, `worker_threads` in Node.js, `threading` in Python).
  - For string workloads (`str_concat`, `str_search`), see [`nomancry/bench/CROSS_LANG.md`](https://github.com/nomancry-inprod/nomancry/blob/main/bench/CROSS_LANG.md).

## Reproduce

```sh
python run_bench.py
```

Raw machine-readable output is saved to [`results.json`](results.json).
