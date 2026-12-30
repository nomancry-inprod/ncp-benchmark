# Cross-Language Benchmark: Nomancry 4.0.0 vs C99 vs Rust vs Go vs C++ (O2)

- **Date (UTC):** 2026-12-30T02:49:58Z
- **Host:** Windows-11-10.0.26300-SP0 | CPU: Intel64 Family 6 Model 186 Stepping 3, GenuineIntel (12 logical cores)
- **Config:** opt=`O2`, 1 warmup + 7 timed runs per workload
- **All Outputs Verified Identical:** PASS

- **Nomancry:** `nc 4.0.0 (8454964 2026-12-30)` (`nc build --no-manifest --no-cache`)
- **C99:** `clang version 22.1.8` (`zig cc -std=c99 -O2 -Wall -Wextra -mcpu=baseline`)
- **Rust:** `rustc 1.96.1 (31fca3adb 2026-06-26)` (`rustc -C opt-level=2`)
- **Rust (overflow checks):** `rustc 1.96.1 (31fca3adb 2026-06-26)` (`rustc -C opt-level=2 -C overflow-checks=on`)
- **Go:** `go version go1.24.1 windows/amd64` (`go build`)
- **C++:** `clang version 22.1.8` (`zig c++ -std=c++17 -O2 -Wall -Wextra -mcpu=baseline`)
- **Nomancry C backend:** `zig cc -mcpu=baseline`

## Runtime Comparison (Median Wall-Clock, ms)

| Workload | Output | Match | Nomancry (ms) | C99 (ms) | Rust (ms) | Rust (overflow checks) (ms) | Go (ms) | C++ (ms) | Nomancry / C99 | Nomancry / Rust | Nomancry / Rust (overflow checks) | Nomancry / Go | Nomancry / C++ |
| --- | --- | :---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `hello` | `hello battle bench` | PASS | 10.387 | 9.441 | 9.433 | 10.221 | 12.456 | 9.323 | 1.10x | 1.10x | 1.02x | 0.83x | 1.11x |
| `collatz` | `740438133` | PASS | 1021.261 | 778.403 | 793.569 | 1447.821 | 1204.628 | 769.757 | 1.31x | 1.29x | 0.71x | 0.85x | 1.33x |
| `dot2d` | `684288148900` | PASS | 603.894 | 512.658 | 520.824 | 594.890 | 504.094 | 514.454 | 1.18x | 1.16x | 1.02x | 1.20x | 1.17x |
| `str_concat` | `1334513400` | PASS | 811.774 | 551.640 | 720.038 | 754.629 | 2409.401 | 3005.626 | 1.47x | 1.13x | 1.08x | 0.34x | 0.27x |
| `str_search` | `160000` | PASS | 69.618 | 660.430 | 64.956 | 67.795 | 2241.669 | 1116.189 | 0.11x | 1.07x | 1.03x | 0.03x | 0.06x |
| `str_search_absent` | `160000` | PASS | 85.184 | 91.519 | 58.418 | 57.587 | 50.876 | 54.799 | 0.93x | 1.46x | 1.48x | 1.67x | 1.55x |
| `str_search_dense` | `160000` | PASS | 84.910 | 740.065 | 60.086 | 63.190 | 231.055 | 2955.593 | 0.11x | 1.41x | 1.34x | 0.37x | 0.03x |

## Peak Memory, Compile Time & Binary Size

| Workload | Nomancry peak | C99 peak | Rust peak | Rust (overflow checks) peak | Go peak | C++ peak | Nomancry compile (ms) | C99 compile (ms) | Rust compile (ms) | Rust (overflow checks) compile (ms) | Go compile (ms) | C++ compile (ms) | Nomancry size | C99 size | Rust size | Rust (overflow checks) size | Go size | C++ size |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `hello` | 4716.0 KiB | 4164.0 KiB | 4284.0 KiB | 4292.0 KiB | 5500.0 KiB | 4324.0 KiB | 980.012 | 263.543 | 226.201 | 229.557 | 1192.686 | 445.836 | 215.5 KiB | 215.0 KiB | 122.5 KiB | 122.5 KiB | 2249.0 KiB | 864.5 KiB |
| `collatz` | 4720.0 KiB | 4184.0 KiB | 4308.0 KiB | 4288.0 KiB | 5544.0 KiB | 4356.0 KiB | 1241.755 | 282.474 | 264.865 | 219.623 | 976.143 | 488.328 | 217.5 KiB | 215.0 KiB | 123.0 KiB | 123.5 KiB | 2249.5 KiB | 864.5 KiB |
| `dot2d` | 4728.0 KiB | 4188.0 KiB | 4308.0 KiB | 4288.0 KiB | 5540.0 KiB | 4356.0 KiB | 1336.081 | 290.587 | 289.924 | 269.517 | 1290.914 | 545.311 | 217.5 KiB | 215.0 KiB | 123.0 KiB | 123.5 KiB | 2249.5 KiB | 865.0 KiB |
| `str_concat` | 5820.0 KiB | 5280.0 KiB | 5464.0 KiB | 5456.0 KiB | 62064.0 KiB | 6228.0 KiB | 1109.651 | 256.899 | 305.471 | 349.164 | 1275.633 | 513.947 | 218.5 KiB | 215.0 KiB | 124.0 KiB | 124.0 KiB | 2251.5 KiB | 865.0 KiB |
| `str_search` | 5080.0 KiB | 4360.0 KiB | 4440.0 KiB | 4452.0 KiB | 6216.0 KiB | 4356.0 KiB | 2872.239 | 537.837 | 839.848 | 687.877 | 1443.252 | 760.909 | 219.0 KiB | 215.0 KiB | 126.0 KiB | 127.0 KiB | 2259.5 KiB | 865.0 KiB |
| `str_search_absent` | 4880.0 KiB | 4356.0 KiB | 4444.0 KiB | 4456.0 KiB | 6344.0 KiB | 4360.0 KiB | 1301.505 | 305.887 | 439.072 | 416.774 | 1258.606 | 577.420 | 219.0 KiB | 215.0 KiB | 126.0 KiB | 127.0 KiB | 2259.5 KiB | 865.0 KiB |
| `str_search_dense` | 4880.0 KiB | 4360.0 KiB | 4460.0 KiB | 4436.0 KiB | 6224.0 KiB | 4360.0 KiB | 1444.594 | 309.141 | 607.807 | 642.510 | 1655.409 | 659.614 | 219.0 KiB | 215.0 KiB | 126.0 KiB | 127.0 KiB | 2259.5 KiB | 865.0 KiB |

## Spread (Min / Median / Max / Stdev, ms)

| Workload | Language | Min | Median | Mean | Max | Stdev |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `hello` | Nomancry | 8.625 | 10.387 | 10.522 | 12.250 | 1.532 |
| `hello` | C99 | 6.981 | 9.441 | 9.460 | 11.447 | 1.342 |
| `hello` | Rust | 6.620 | 9.433 | 9.508 | 11.858 | 1.737 |
| `hello` | Rust (overflow checks) | 7.935 | 10.221 | 10.097 | 12.016 | 1.442 |
| `hello` | Go | 11.152 | 12.456 | 12.396 | 13.402 | 0.836 |
| `hello` | C++ | 7.803 | 9.323 | 9.404 | 11.287 | 1.142 |
| `collatz` | Nomancry | 896.593 | 1021.261 | 1239.383 | 2495.571 | 565.219 |
| `collatz` | C99 | 745.638 | 778.403 | 1070.213 | 2242.888 | 567.057 |
| `collatz` | Rust | 755.237 | 793.569 | 1112.060 | 2093.833 | 567.769 |
| `collatz` | Rust (overflow checks) | 1319.787 | 1447.821 | 1487.535 | 2015.477 | 246.083 |
| `collatz` | Go | 1188.485 | 1204.628 | 1228.779 | 1346.610 | 54.917 |
| `collatz` | C++ | 759.091 | 769.757 | 892.481 | 1454.059 | 253.875 |
| `dot2d` | Nomancry | 478.203 | 603.894 | 563.946 | 642.240 | 76.615 |
| `dot2d` | C99 | 416.193 | 512.658 | 562.759 | 1115.915 | 249.474 |
| `dot2d` | Rust | 410.512 | 520.824 | 496.844 | 640.991 | 87.015 |
| `dot2d` | Rust (overflow checks) | 483.304 | 594.890 | 554.043 | 622.151 | 65.278 |
| `dot2d` | Go | 424.202 | 504.094 | 489.231 | 577.102 | 62.726 |
| `dot2d` | C++ | 413.986 | 514.454 | 495.527 | 616.128 | 76.387 |
| `str_concat` | Nomancry | 547.731 | 811.774 | 831.783 | 1091.520 | 197.494 |
| `str_concat` | C99 | 416.566 | 551.640 | 632.453 | 1220.846 | 275.051 |
| `str_concat` | Rust | 469.798 | 720.038 | 721.624 | 914.437 | 163.350 |
| `str_concat` | Rust (overflow checks) | 628.299 | 754.629 | 862.368 | 1365.754 | 284.016 |
| `str_concat` | Go | 1335.874 | 2409.401 | 2245.137 | 2659.060 | 466.747 |
| `str_concat` | C++ | 1908.954 | 3005.626 | 3160.332 | 4597.535 | 898.211 |
| `str_search` | Nomancry | 61.807 | 69.618 | 74.057 | 104.445 | 13.899 |
| `str_search` | C99 | 587.511 | 660.430 | 700.301 | 935.420 | 118.926 |
| `str_search` | Rust | 46.087 | 64.956 | 66.675 | 91.544 | 15.722 |
| `str_search` | Rust (overflow checks) | 46.673 | 67.795 | 70.663 | 104.166 | 23.792 |
| `str_search` | Go | 2041.806 | 2241.669 | 2237.016 | 2446.609 | 139.125 |
| `str_search` | C++ | 950.591 | 1116.189 | 1121.061 | 1330.376 | 140.697 |
| `str_search_absent` | Nomancry | 61.032 | 85.184 | 86.195 | 124.420 | 20.353 |
| `str_search_absent` | C99 | 77.914 | 91.519 | 96.187 | 120.071 | 14.264 |
| `str_search_absent` | Rust | 50.267 | 58.418 | 61.069 | 81.574 | 10.539 |
| `str_search_absent` | Rust (overflow checks) | 48.510 | 57.587 | 60.910 | 77.668 | 10.016 |
| `str_search_absent` | Go | 48.281 | 50.876 | 50.554 | 52.600 | 1.386 |
| `str_search_absent` | C++ | 44.064 | 54.799 | 53.734 | 63.324 | 6.546 |
| `str_search_dense` | Nomancry | 78.560 | 84.910 | 84.605 | 91.291 | 4.797 |
| `str_search_dense` | C99 | 676.891 | 740.065 | 747.399 | 869.824 | 67.584 |
| `str_search_dense` | Rust | 54.324 | 60.086 | 63.668 | 74.760 | 8.193 |
| `str_search_dense` | Rust (overflow checks) | 52.328 | 63.190 | 64.196 | 77.829 | 8.088 |
| `str_search_dense` | Go | 200.508 | 231.055 | 264.088 | 424.708 | 79.905 |
| `str_search_dense` | C++ | 2740.790 | 2955.593 | 2912.999 | 3129.493 | 134.002 |

## Notes

- Below 1.00x means Nomancry was faster. Differences smaller than the spread below are noise.
- Nomancry traps on integer overflow. C, C++, Go and default Rust do not check it, so `Rust (overflow checks)` is the like-for-like Rust column for integer loops.
- Every language uses its own idiomatic growable string for `str_concat` (`strings.Builder` in Go, `std::string` in C++, a doubling buffer in C) and its standard substring search for the `str_search` workloads.
- The `str_search` workloads run 10,000 failed searches over a 160,000-byte repeating string and differ only in data. The needle's first byte occurs once every 8 bytes in `str_search`, never in `str_search_absent`, and twice every 8 bytes in `str_search_dense`. Standard libraries react very differently to this, so read the three rows together; none of them is a general search speed. Building the string once is included in the time.
- `hello` measures process startup only. It is not a language speed result.
- Times are whole-process wall-clock. Languages run in rotation within each round, so machine drift affects all of them.
- Peak memory comes from a separate untimed run: `VmHWM` on Linux, `PeakWorkingSetSize` on Windows, `n/a` elsewhere.
- This is one machine under normal desktop or server conditions. Rerun it on yours before relying on small differences.
- Compile time is one sample per workload. Nomancry uses `--no-manifest --no-cache`, but Go, Zig and the Nomancry runtime object keep their own caches, so do not rank compilers by it.
- `str_search_dense` was measured again on its own at 2026-12-30T03:01:58Z, because another build ran during its first measurement.

## Reproduce

```sh
python3 bench/cross_lang_bench.py --cc 'zig cc' --cxx 'zig c++' --nc ./target/release/nc.exe --runs 7 --bin-dir 'D:\Projects\Github\nomancry-inprod\nomancry\bench\out\bin_isolated' --md bench/out/cross_lang_v400_patterns.md --json bench/out/cross_lang_v400_patterns.json
```
