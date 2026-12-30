# JSON Serialization Fast-Path Patch & Benchmark Report (d01)

## Summary
- **Repo**: `/tmp/nc_320` (kept strictly **READ-ONLY**; zero files modified)
- **Patch**: `/tmp/phase_d_agents/d01/json_fast_path.patch` (224 lines, unified diff against `runtime/nc_rt.h`)
- **Dry-run status**: `patch --dry-run -p1 -d /tmp/nc_320 < /tmp/phase_d_agents/d01/json_fast_path.patch` -> **PASS** (`checking file runtime/nc_rt.h`, exit 0)
- **Benchmark data**: `/tmp/phase_d_agents/d01/results_n50k.json` (1 warmup + 5 timed runs, `N = 50,000`, `os.fork` + `os.execv` + `os.wait4`, identical checksum `3663890`)

## Root Causes Fixed in `runtime/nc_rt.h`
1. **`nc_json_escape()` arena leak (400,000 leaked heap allocs per `N = 50,000`)**:
   - Previously called `nc_arena_track(malloc(cap))`, which performed **two** heap allocations (escaped buffer + `nc_arena_node_t`) per call and never freed them (`nc_arena_reset()` is not called anywhere in `/tmp/nc_320`).
   - Fix: return `""` for `NULL`/empty input, single-pass scan with `memcpy` fast path when no characters require escaping, and return `nc_str_own_cap(out, len, cap)` so Perceus RC (`nc_str_dec`) frees escaped strings immediately.
2. **Global `nc_str_rc_mu` mutex & atomic overhead on single-threaded programs**:
   - Added `static int nc_str_rc_mt = 0;`, flipped to `1` in `nc_scope_spawn()` immediately before `pthread_create()`.
   - When `!nc_str_rc_mt`, `nc_str_rc_lock()`/`nc_str_rc_unlock()`, `nc_str_rc_live_fast()`, `nc_str_rc_len_gen_fast()`, and live/gen updates bypass `pthread_mutex_lock`/`unlock` and atomic release/acquire barriers.
3. **`nc_str_rc_tab` tombstone accumulation & unbounded doubling bug**:
   - Previously `nc_str_dec()` and `nc_str_concat_take()` left `state = 2U` tombstones and `nc_str_rc_grow()` never reset `nc_str_rc_used`, causing unnecessary rehashes and unbounded capacity doubling even when `live_allocs` stayed tiny.
   - Fix: added linear-probing backward-shift deletion (`nc_str_rc_erase_at()`), decremented `nc_str_rc_used` on erase, and fixed `nc_str_rc_grow()` to only double when `live * 2 >= nc_str_rc_cap` and to recompute `nc_str_rc_used`.
4. **`nc_str_concat()` length propagation**:
   - Now returns `nc_str_own_cap(out, total, total + 1U)` so subsequent `nc_str_len()` calls can reuse the cached length.
5. **`nc_i64_to_str()` `snprintf` replacement**:
   - Replaced `snprintf(buf, 32, "%lld", ...)` with an `INT64_MIN`-safe unsigned reverse-digit loop returning `nc_str_own_cap(buf, len, len + 1U)`.

## Measured Results (`N = 50,000`, 1 warmup + 5 timed runs)

| Variant | Median Wall (ms) | Min / Max (ms) | Median Ops/sec | Speedup vs Orig | User (ms) | Sys (ms) | Peak RSS Median / Max (KiB) | Checksum |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `nc_orig` | 145.024 | 143.349 / 154.801 | 344,771 | 1.00x | 111.277 | 35.120 | 33,844 / 33,864 | `3663890` |
| `nc_v3` (patched `nc_rt.h`) | **38.039** | 37.642 / 39.059 | **1,314,441** | **3.81x** | 36.673 | **0.991** | **4,632 / 4,636** | `3663890` |
| `c99_alloc` | 6.114 | 6.092 / 6.264 | 8,178,329 | 23.72x | 4.924 | 0.984 | 4,636 / 4,636 | `3663890` |
| `c99_buf` | 4.329 | 4.226 / 4.397 | 11,548,680 | 33.50x | 3.154 | 1.006 | 4,636 / 4,636 | `3663890` |
| `rust_alloc` | 5.320 | 5.251 / 5.551 | 9,397,927 | 27.26x | 4.098 | 1.029 | 4,644 / 4,648 | `3663890` |
| `rust_buf` | 4.973 | 4.870 / 5.124 | 10,055,112 | 29.16x | 4.764 | 0.000 | 4,648 / 4,648 | `3663890` |

### Key Gains (`nc_orig` -> `nc_v3`)
- **Peak RSS**: `33,864 KiB` -> `4,636 KiB` (**7.30x reduction**, identical to C99's `4,636 KiB`)
- **Kernel/sys time**: `35.120 ms` -> `0.991 ms` (**35.4x reduction**)
- **Wall time**: `145.024 ms` -> `38.039 ms` (**3.81x faster**; **344,771 -> 1,314,441 ops/sec**)
- **Remaining gap vs C99/Rust**: `nc_v3` is **6.22x** slower than `c99_alloc` and **8.79x** slower than `c99_buf` (down from **23.72x** and **33.50x**). The remaining ~32 ms of user CPU time comes from `packages/json_codec/lib.nc` chaining `str_concat` calls and re-escaping constant field keys (`"msg"`, `"count"`, `"active"`), resulting in **26 `malloc`/`free` + RC table insert/erase pairs per object** (1.3M pairs for `N = 50,000`) instead of a single builder allocation per object.

## Safety & Verification
- `tests/test_rt_safety.c` compiled against patched `nc_rt_v3.h`: **23 passed, 0 failed, 23 total** (all overflow/div-by-zero exit 106 and bounds exit 102 traps preserved).
- `test_json_rt_v3.c`:
  - `i64_to_str` edge cases (`0`, `INT64_MIN`, `INT64_MAX`) verified.
  - `json_escape` edge cases (`NULL`, `""`, plain ASCII, `\"\\\b\f\n\r\t\x01`) verified.
  - 10,000 sequential alloc/free cycles: `nc_str_rc_cap=64`, `nc_str_rc_used=0`, `nc_str_rc_live=0`.
  - 2-thread concurrent stress test via `nc_scope_spawn`: `nc_str_rc_mt=1`, `nc_str_rc_live=0`.
  - Result: `ALL JSON RT V3 SAFETY CHECKS PASSED (cap=64, used=0, live=0, mt=1)`.

## Outputs
- `/tmp/phase_d_agents/d01/json_fast_path.patch`
- `/tmp/phase_d_agents/d01/report.md`
- `/tmp/phase_d_agents/d01/results_n50k.json`
- `/tmp/phase_d_agents/d01/run_bench.py`
- `/tmp/phase_d_agents/d01/test_json_rt_v3.c`
- `/tmp/phase_d_agents/d01/nc_rt_v3.h`
