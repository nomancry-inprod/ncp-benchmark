# JSON Serialization `nc_strbuf` & Fused Fast-Path Report (e01)

## Summary
- **Repo**: `/tmp/nc_320` (kept strictly **READ-ONLY**; zero files modified)
- **Patch**: `/tmp/phase_e_agents/e01/json_strbuf.patch` (347 lines, unified diff against `runtime/nc_rt.h` and `packages/json_codec/lib.nc`)
- **Dry-run status**: `patch --dry-run -p1 -d /tmp/nc_320 < /tmp/phase_e_agents/e01/json_strbuf.patch` -> **PASS** (`checking file runtime/nc_rt.h`, `checking file packages/json_codec/lib.nc`, exit 0)
- **Benchmark data**: `/tmp/phase_e_agents/e01/results_n50k_e01.json` (`N = 50,000`, 1 warmup + 5 timed runs, `os.fork` + `os.execv` + `os.wait4`, identical checksum `3663890`)

## Root Causes & Changes in `json_strbuf.patch`
1. **Arena leaks in `nc_raw_json_quote()`, `nc_raw_json_array_build()`, `nc_raw_json_object_build()` (`runtime/nc_rt.h`)**:
   - Previously allocated with `nc_arena_track(malloc(...))`, which leaked every allocation permanently (and performed 2 allocations per call).
   - Fixed to return `nc_str_own_cap(out, len, cap)` so Perceus RC frees them immediately, plus `""` fast path returning `"\"\""` and `memcpy` fast path when no characters need escaping.
2. **`json_str()` chained allocations (`packages/json_codec/lib.nc`)**:
   - Previously called `json_escape(value)` + two `str_concat` calls (3 alloc/RC pairs per call).
   - Changed to call the existing `json_quote(value)` builtin directly (1 alloc/RC pair, zero compiler changes required).
3. **Reusable `nc_strbuf` JSON serialization helpers (`runtime/nc_rt.h`)**:
   - Added `nc_strbuf_reset()`, `nc_strbuf_reserve()`, `nc_strbuf_push_i64()` (`INT64_MIN`-safe reverse-digit loop), `nc_strbuf_push_json_str()` (single-buffer escape with `memcpy` fast path), and `nc_strbuf_finish_own()` (single `nc_str_own_cap` ownership transfer).
   - Enables **1 alloc/obj** (with Perceus RC ownership) or **0 alloc/obj** (reusing buffer capacity in place across iterations).
4. **Fused single-alloc `nc_raw_json_field_*` & `nc_raw_json_object_{1,2,3}` helpers (`runtime/nc_rt.h`)**:
   - Added `nc_jx_fmt_i64_into()`, `nc_raw_json_field_{raw,str,i64,bool}()`, and `nc_raw_json_object_{1,2,3}()`.
   - Reduces `json_object_3(json_field_str, json_field_i64, json_field_bool)` from **25-26** malloc/free + RC insert/erase pairs per object down to **4** (each returning `nc_str_own_cap`).

## Measured Results (`N = 50,000`, 1 warmup + 5 timed runs)

| Variant | Median Wall (ms) | Min / Max (ms) | Median Ops/sec | Speedup vs `nc_v3` | Ratio vs `c99_alloc` | User (ms) | Sys (ms) | Peak RSS Med / Max (KiB) | Checksum |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `nc_v3` (baseline) | 38.360 | 37.996 / 39.824 | 1,303,441 | 1.00x | 5.83x | 37.767 | 0.994 | 4,644 / 4,644 | `3663890` |
| `nc_e01_quote` (no `src/` change) | 29.559 | 29.188 / 30.704 | 1,691,513 | 1.30x | 4.49x | 28.196 | 1.018 | 4,648 / 4,652 | `3663890` |
| `nc_e01_fused` (4 allocs/obj) | 13.369 | 12.755 / 13.769 | 3,740,119 | 2.87x | 2.03x | 11.950 | 0.995 | 4,652 / 4,652 | `3663890` |
| **`nc_e01_strbuf_alloc` (1 alloc/obj)** | **6.578** | **6.251 / 7.129** | **7,601,069** | **5.83x** | **1.00x** | **5.452** | **0.929** | **4,652 / 4,652** | `3663890` |
| **`nc_e01_strbuf_buf` (0 alloc/obj)** | **5.940** | **5.887 / 5.953** | **8,418,129** | **6.46x** | **0.90x** | **4.755** | **0.951** | **4,664 / 4,664** | `3663890` |
| `c99_alloc` (reference) | 6.582 | 6.266 / 7.039 | 7,596,867 | 5.83x | 1.00x | 5.547 | 1.056 | 4,664 / 4,664 | `3663890` |
| `c99_buf` (reference) | 4.494 | 4.301 / 4.720 | 11,125,899 | 8.54x | 0.68x | 3.232 | 1.029 | 4,668 / 4,668 | `3663890` |

### Key Takeaways
- **Gap vs `c99_alloc` completely closed**: `nc_e01_strbuf_alloc` (**6.578 ms**) matches `c99_alloc` (**6.582 ms**) at **1.00x parity** (**5.83x** faster than `nc_v3` baseline **38.360 ms**), with Perceus RC ownership and identical `4,652 KiB` RSS.
- **Zero-alloc reusable buffer**: `nc_e01_strbuf_buf` (**5.940 ms**) is **6.46x** faster than `nc_v3` and **1.32x** vs `c99_buf` (`4.494 ms`).
- **Incremental no-compiler-change wins**:
  - Switching `json_str()` to `json_quote()` alone cuts `38.360 -> 29.559 ms` (**1.30x**).
  - Fusing `json_field_*` and `json_object_3` drops `38.360 -> 13.369 ms` (**2.87x**).
  - Note: compiler (`src/checker.rs` / `src/codegen_c.rs`) builtin wiring is needed only to expose the new `nc_raw_json_field_*`, `nc_raw_json_object_{1,2,3}`, and `nc_strbuf_*` helpers directly to `.nc` code; this patch keeps `src/` untouched for minimal blast radius.

## Safety Verification
- `test_json_strbuf_e01.c` (compiled with `-O2 -std=c99 -D_POSIX_C_SOURCE=200809L`):
  - `nc_raw_json_quote`: `NULL`, `""`, plain ASCII, `\"\\\b\f\n\r\t\x01` verified.
  - `nc_raw_json_field_{raw,str,i64,bool}` and `nc_raw_json_object_{1,2,3}` including `INT64_MIN` verified.
  - `nc_raw_json_array_build` / `nc_raw_json_object_build` verified.
  - `nc_strbuf_reset`, `nc_strbuf_reserve` overflow rejection (`SIZE_MAX`), `nc_strbuf_push_i64` (`0`, `INT64_MAX`), `nc_strbuf_push_json_str`, `nc_strbuf_finish_own` verified.
  - 10,000 sequential cycles: constant buffer capacity after first growth, zero RC leaks:
    `ALL E01 JSON STRBUF SAFETY CHECKS PASSED (cap=64, used=0, live=0)`.
- `/tmp/nc_320/tests/test_rt_safety.c` compiled against patched `nc_rt_e01.h`:
  - `SUMMARY: 23 passed, 0 failed, 23 total` (all overflow/div-by-zero exit 106 and bounds exit 102 traps preserved).

## Outputs
- `/tmp/phase_e_agents/e01/json_strbuf.patch`
- `/tmp/phase_e_agents/e01/report.md`
- `/tmp/phase_e_agents/e01/results_n50k_e01.json`
- `/tmp/phase_e_agents/e01/run_bench.py`
- `/tmp/phase_e_agents/e01/build_and_patch.py`
- `/tmp/phase_e_agents/e01/gen_benches.py`
- `/tmp/phase_e_agents/e01/test_json_strbuf_e01.c`
- `/tmp/phase_e_agents/e01/nc_rt_e01.h`
- `/tmp/phase_e_agents/e01/lib_e01.nc`
