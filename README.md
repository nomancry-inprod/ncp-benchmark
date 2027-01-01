# `ncp-benchmark`: Cross-Language Benchmarks for Nomancry (`nc`)

Standard microbenchmarks comparing **Nomancry (`nc`)** against **C99**, **Rust** (unchecked & overflow-checked), **Go**, **Node.js**, and **Python 3**.

Every language computes the **exact same algorithm** and stdout is **verified identical** across all 7 targets before recording timings.

## Latest Results (Median Wall-Clock, `ms`)

> Lower is better. `nc` checks integer overflow by default, so **Rust (overflow checks)** is the like-for-like comparison column.

| Workload | Verified Output | Nomancry (`nc`) | C99 (`zig cc -O2`) | Rust (`-O2`) | Rust (overflow checks) | Go | Node.js | Python 3 |
| :--- | :---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** (recursive calls) | `39088169` | **136.74 ms** | 77.56 ms | 88.90 ms | 144.93 ms | 159.39 ms | 304.71 ms | 3007.49 ms |
| **`primes`** (trial div `2..200k`) | `17984` | **12.25 ms** | 12.11 ms | 12.34 ms | 12.23 ms | 19.92 ms | 33.40 ms | 246.82 ms |
| **`collatz`** (steps `1..200k`) | `22938602` | **34.35 ms** | 25.91 ms | 26.05 ms | 42.89 ms | 41.26 ms | 149.88 ms | 975.45 ms |
| **`hashmap`** (100k ops + 100k gets) | `24498425` | **6.93 ms** | 12.72 ms | 15.12 ms | 15.17 ms | 13.81 ms | 38.25 ms | 45.89 ms |
| **`json_rt`** (20k JSON roundtrips) | `300070000` | **1.34 ms** | 2.90 ms | 5.33 ms | 5.07 ms | 22.49 ms | 31.14 ms | 72.30 ms |
| **`mt_collatz`** (4 threads, `1..1M`) | `131434424` | **67.53 ms** | 40.01 ms | 41.31 ms | 86.18 ms | 75.46 ms | 502.79 ms | 5460.32 ms |

Measured on a GitHub-hosted Linux runner ([run log](https://github.com/nomancry-inprod/ncp-benchmark/actions/runs/53070433942), `nc 0.0.44` commit `b96a1b6`, `native_cpu=true` / `-maes`). Do not compare these numbers directly with the earlier `v4.0.0` baseline run without noting `-maes`.

- **vs C99 & Rust (`-O2`)**: NC beats both C99 and Rust on `hashmap` (**1.84x** faster than C99, **2.18x** faster than Rust) and `json_rt` (**2.16x** faster than C99, **3.98x** faster than Rust), and is essentially tied on `primes` (`12.25` vs `12.11` / `12.34 ms`).
- **vs Rust (overflow checks)**: NC beats overflow-checked Rust on 5 of 6 workloads (`fib`, `collatz`, `hashmap`, `json_rt`, `mt_collatz`) and ties on `primes` (`12.25` vs `12.23 ms`).
- **vs Go, Node.js, Python 3**: NC beats Go, Node.js, and Python 3 on **all 6 workloads**.

## Performance: Relative Ratio (`Nomancry / Other`, below `1.00x` means `nc` is faster)

| Workload | vs C99 | vs Rust (`-O2`) | vs Rust (checked) | vs Go | vs Node.js | vs Python 3 |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** | `1.76x` | `1.54x` | **`0.94x`** | **`0.86x`** | **`0.45x`** (2.2x faster) | **`0.05x`** (22.0x faster) |
| **`primes`** | `1.01x` | **`0.99x`** | `1.00x` | **`0.61x`** | **`0.37x`** (2.7x faster) | **`0.05x`** (20.1x faster) |
| **`collatz`** | `1.33x` | `1.32x` | **`0.80x`** | **`0.83x`** | **`0.23x`** (4.4x faster) | **`0.04x`** (28.4x faster) |
| **`hashmap`** | **`0.54x`** (1.8x faster) | **`0.46x`** (2.2x faster) | **`0.46x`** (2.2x faster) | **`0.50x`** (2.0x faster) | **`0.18x`** (5.5x faster) | **`0.15x`** (6.6x faster) |
| **`json_rt`** | **`0.46x`** (2.2x faster) | **`0.25x`** (4.0x faster) | **`0.26x`** (3.8x faster) | **`0.06x`** (16.8x faster) | **`0.04x`** (23.2x faster) | **`0.02x`** (54.0x faster) |
| **`mt_collatz`** | `1.69x` | `1.63x` | **`0.78x`** | **`0.89x`** | **`0.13x`** (7.4x faster) | **`0.01x`** (80.9x faster) |

## Security & Defense Verification (Live Compile-Time Probes)

Run `python security_bench.py` to verify that `nc check --ai` rejects unsafe patterns **at compile time** before any binary is produced:

| Attack / Footgun Probe | Expected Code | Result | Check Latency |
| :--- | :--- | :---: | ---: |
| Missing capability (ambient file read) | `E204_MISSING_CAPABILITY` | **BLOCKED** | `4.21 ms` |
| Secret leak to stdout (`secret[str]` → `print`) | `E216_SECRET_LEAK` | **BLOCKED** | `2.85 ms` |
| Linear resource reuse / double-spend | `E219_USE_AFTER_MOVE` | **BLOCKED** | `2.76 ms` |
| Heap allocation inside `#[no_heap]` | `E262_NO_HEAP_VIOLATION` | **BLOCKED** | `2.58 ms` |
| Validated type `trust()` bypass | `E4104_VALIDATED_BYPASS` | **BLOCKED** | `2.81 ms` |
| Out-of-domain validated literal | `E4101_VALIDATED_LITERAL` | **BLOCKED** | `2.95 ms` |

Raw results: [`security_results.json`](security_results.json) (`6/6` blocked at compile time).


## AI Self-Repair Benchmark (`nc fix --safe --ai`)

Run `python ai_repair_bench.py` to measure 1-round deterministic repair pass rate, zero-escalation security refusals, latency, and `--ai` JSON token footprint:

| Case | Result | Repair + Re-check Latency | `--ai` Payload |
| :--- | :---: | ---: | ---: |
| Immutable binding reassignment (E203) | **FIXED (1 round)** | `8.26 ms` | `~106 tok` |
| Redundant trust() inside Validated Type (E4104) | **FIXED (1 round)** | `7.23 ms` | `~116 tok` |
| Missing mod header (E102) | **FIXED (1 round)** | `4.46 ms` | `~123 tok` |
| Refuse capability escalation (E204) | **REFUSED (security)** | `4.52 ms` | `~92 tok` |
| Refuse trust() insertion on taint sink (E223) | **REFUSED (security)** | `4.84 ms` | `~101 tok` |

Raw results: [`ai_repair_results.json`](ai_repair_results.json) (`5/5` passed in 1 round).

## Async I/O & Compiler Speed Benchmark (v4.3)

Run `python async_io_bench.py` to measure zero-hop direct `await`, O(1) `epoll`/`kqueue` HTTP server scaling under idle keep-alive load, and `-O0` dev vs `--release` build latency:

| Benchmark | Workload | Median Result | Notes |
| :--- | :--- | ---: | :--- |
| **Direct `await` (zero-hop)** | 20,000 `await compute(i)` calls (`600110000`) | **`0.65 ms`** | Direct call without heap arg struct / pool hop |
| **`http_server` (`epoll`, 500 idle)** | 500 idle keep-alive + 16 active workers (4,000 reqs) | **`78,032.0 req/s`** (`p95 0.366 ms`) | Zero `epoll_ctl` per keep-alive request |
| **`http_server` (`epoll`, 2,000 idle)** | 2,000 idle keep-alive + 16 active workers (4,000 reqs) | **`75,984.6 req/s`** (`p95 0.377 ms`) | Flat O(1) scaling vs 500 idle connections |
| **Dev build (`nc build`, `-O0`)** | Cold build of `http_server` app | **`406.1 ms`** | **5.42x faster** than `--release` (`2,201.3 ms`) |

Raw results: [`async_io_results.json`](async_io_results.json) (Linux x86_64, 3 runs each).

## Performance Wave 2 Benchmark (v4.4)

Run `python perf_wave2_bench.py` to measure `nc 0.0.41` (single-pass zero-alloc-key `#[derive(Json)]` decoding, fused `str_concat` + `i64_to_str`, CPU-count-sized async worker pool, and rare-bound-first Collatz overflow guard) against C99 (`gcc 12.2 -O2`) and Rust (`rustc 1.100.1 -O2` and `-C overflow-checks=on`):

| Workload | Nomancry (`nc 0.0.41`) | C99 (`gcc -O2`) | Rust (`-O2`) | Rust (`overflow-checks`) | `nc / C99` |
| :--- | ---: | ---: | ---: | ---: | ---: |
| **`json_rt`** *(20k roundtrips)* | **`6.29 ms`** | `4.96 ms` | `7.52 ms` | `7.37 ms` | **1.27x** *(faster than Rust)* |
| **`hashmap`** *(100k set + 100k get)* | **`21.36 ms`** | `18.29 ms` | `19.94 ms` | `19.75 ms` | **1.17x** *(keeps SipHash)* |
| **`mt_collatz`** *(4 tasks, `1..1M`)* | **`97.88 ms`** | `118.92 ms` | `85.64 ms` | `142.47 ms` | **0.82x** *(faster than C99 & Rust-checked)* |
| **`fib(38)`** | **`22.09 ms`** | `64.77 ms` | `124.37 ms` | `201.18 ms` | **0.34x** *(2.93x faster than C99)* |

Raw results: [`perf_wave2_results.json`](perf_wave2_results.json) (Linux x86_64, 2 vCPUs, 1 warmup + 5 timed runs in rotation, verified identical stdout across all languages).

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

- **Platform:** GitHub-hosted `ubuntu-24.04` runner, 4 vCPUs, Intel(R) Xeon(R) 6975P-C. This is a shared virtual machine.
- **Method:** 1 warmup run + 9 timed runs per workload/language, whole-process wall-clock median. Languages run in rotation within each round. Minimum and maximum are in [`results.json`](results.json).
- **CPU target:** baseline x86-64 with `-maes` enabled for NC-generated C and C99 (`native_cpu=true`).
- **Compilers:**
  - Nomancry: `nc 0.0.44 (b96a1b6 2026-12-31)`, built from source in release mode (`nc emit-c` → `zig cc -std=c99 -O2 -mcpu=baseline -maes -DNDEBUG`)
  - C99: `zig cc -std=c99 -O2 -mcpu=baseline -maes -Wall -Wextra` (`zig 0.17.1`)
  - Rust: `rustc 1.96.1 (31fca3adb 2026-06-26)` (`-C opt-level=2` and `-C opt-level=2 -C overflow-checks=on`)
  - Go: `go version go1.24.1 linux/amd64` (`go build`)
  - Node.js `v22.23.5`, `Python 3.12.3`
- **Workload notes:**
  - `hashmap` uses each language's built-in map (`map[str, i64]` in `nc`, `HashMap` in Rust with default SipHash, `map[string]int64` in Go, `Map` in JS, `dict` in Python, custom FNV-1a open-addressing in C99).
  - `json_rt` uses `#[derive(Json)]` in `nc`, `encoding/json` in Go, `JSON.parse/stringify` in JS, `json` in Python, and minimal hand-written struct parsers in standalone C99/Rust (no external crates).
  - `mt_collatz` spawns 4 real OS threads/workers (`spawn`/`await` in `nc`, Win32/pthread in C99, `std::thread` in Rust, goroutines in Go, `worker_threads` in Node.js, `threading` in Python).
  - For string workloads (`str_concat`, `str_search`), see [`nomancry/bench/CROSS_LANG.md`](https://github.com/nomancry-inprod/nomancry/blob/main/bench/CROSS_LANG.md).

## Reproduce

```sh
python run_bench.py
```

Set `NC_BIN` to choose the `nc` binary and `BENCH_RUNS` to change the number of timed runs. To measure on GitHub instead, start the [Benchmark workflow](.github/workflows/bench.yml). The workflow builds NC from commit `b96a1b6` in release mode. Leave native_cpu off for baseline measurements or enable it to pass -maes to both NC-generated C and C99 on Linux x86-64 with AES-NI. The artifact records the compiler revision and flags.

Raw machine-readable output is saved to [`results.json`](results.json).
