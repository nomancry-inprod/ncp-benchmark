# `ncp-benchmark` — Cross-Language Benchmarks for Nomancry (`nc`)

Standard microbenchmarks comparing **Nomancry (`nc`)** against **C99**, **Rust** (unchecked & overflow-checked), **Go**, **Node.js**, and **Python 3**.

Every language computes the **exact same algorithm** and stdout is **verified identical** across all 7 targets before recording timings.

## Latest Results (Median Wall-Clock, `ms`)

> Lower is better. `nc` checks integer overflow by default, so **Rust (overflow checks)** is the like-for-like comparison column.

| Workload | Verified Output | Nomancry (`nc`) | C99 (`zig cc -O2`) | Rust (`-O2`) | Rust (overflow checks) | Go | Node.js | Python 3 |
| :--- | :---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** (recursive calls) | `39088169` | **130.81 ms** | 129.88 ms | 102.60 ms | 140.76 ms | 161.87 ms | 313.66 ms | 3729.09 ms |
| **`primes`** (trial div `2..200k`) | `17984` | **16.70 ms** | 16.57 ms | 16.29 ms | 17.60 ms | 24.93 ms | 47.89 ms | 380.65 ms |
| **`collatz`** (steps `1..200k`) | `22938602` | **31.98 ms** | 26.78 ms | 28.86 ms | 42.19 ms | 42.54 ms | 164.44 ms | 1393.33 ms |

## Relative Ratio (`Nomancry / Other` — below `1.00x` means `nc` is faster)

| Workload | vs C99 | vs Rust (`-O2`) | vs Rust (checked) | vs Go | vs Node.js | vs Python 3 |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| **`fib(38)`** | `1.01x` | `1.27x` | **`0.93x`** | **`0.81x`** | **`0.42x`** (2.4x faster) | **`0.04x`** (28.5x faster) |
| **`primes`** | `1.01x` | `1.03x` | **`0.95x`** | **`0.67x`** | **`0.35x`** (2.9x faster) | **`0.04x`** (22.8x faster) |
| **`collatz`** | `1.19x` | `1.11x` | **`0.76x`** | **`0.75x`** | **`0.19x`** (5.1x faster) | **`0.02x`** (43.6x faster) |

## Environment & Methodology

- **Platform:** Windows (`x86_64`) — see raw timings in [`results.json`](results.json)
- **Method:** 1 warmup run + 3 timed runs per workload/language (whole-process wall-clock median)
- **Compilers:**
  - Nomancry: `nc 3.6.0` (`nc emit-c` → `zig cc -std=c99 -O2 -DNDEBUG`)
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
