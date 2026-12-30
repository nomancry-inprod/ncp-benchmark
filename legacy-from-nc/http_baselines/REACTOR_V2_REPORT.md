# F04 Report: `nc_server_reactor_v2.nc` (E02 Reactor Helpers)

## Summary

Upgraded `/tmp/nc_320/bench/http_baselines/nc_server_reactor_ka.nc` to `/tmp/phase_f_agents/f04/nc_server_reactor_v2.nc` using the E02 non-blocking reactor helpers declared in `/tmp/nc_320/src/checker.rs` and implemented in `/tmp/nc_320/runtime/nc_rt.h`:

- `reactor_poll_events(rx, poll_timeout_ms)` + `reactor_last_events()`: replaces `reactor_poll` so the event loop inspects `NC_IO_READ` (`1`), `NC_IO_ERR` (`4`), and `NC_IO_HUP` (`8`) before attempting reads. Fatal error events (`NC_IO_ERR`) and hang-ups without readable data (`NC_IO_HUP && !NC_IO_READ`) remove and close the client descriptor immediately.
- `reactor_recv_nb_status(fd, 4096)` + `reactor_recv_last_status()`: replaces `reactor_recv_nb` + empty-string EOF heuristic with distinct status handling:
  - `1` (`NC_RECV_OK`): parse and dispatch HTTP request.
  - `0` (`NC_RECV_EAGAIN`): keep the keep-alive connection open (no close on spurious wake/empty buffer).
  - `-1` (`NC_RECV_EOF`): peer closed cleanly; remove from reactor and close fd.
  - `-2` (`NC_RECV_ERR`): socket error; remove from reactor and close fd.
- `reactor_send_nb_off(fd, resp, offset)`: wrapped in `send_all_nb(fd, resp)` with an offset-advancing retry loop for partial writes and bounded `EAGAIN` retries (`64` attempts before returning `0` so a stalled peer cannot wedge the single-threaded reactor loop).

## Build

```bash
/tmp/nc_320/target/release/nc build --no-manifest \
  /tmp/phase_f_agents/f04/nc_server_reactor_v2.nc \
  -o /tmp/phase_f_agents/f04/nc_server_reactor_v2
```

- Exit code: `0` (clean compile, no errors/warnings).
- Self-check assertions in `main()` passed on startup (including `has_event_flag` bit checks and `dispatch_request` route/header checks).

## Smoke Benchmark Results

- Endpoint: `http://127.0.0.1:18380/json`
- Harness: `/tmp/nc_320/bench/http_load_bench.py`
- Config: `concurrency=8`, `requests=500`, `warmup=50`, `--keep-alive`

| Metric | Value |
| --- | --- |
| Total / OK / Errors | `500` / `500` / `0` |
| HTTP Status Counts | `{"200": 500}` |
| Duration | `0.056918 s` |
| Throughput | `8784.592 req/s` (`254753.18 bytes/s`) |
| Latency min | `0.0779 ms` |
| Latency mean | `0.8696 ms` |
| Latency p50 | `0.7707 ms` |
| Latency p95 | `1.8123 ms` |
| Latency p99 | `2.6157 ms` |
| Latency max | `3.7981 ms` |
| RSS (before / peak / after) | `140 / 140 / 140 KiB` (PID `35846`) |

### Server Shutdown Counters (`server.log`)

```text
nc_server_reactor_v2: listening on http://127.0.0.1:18380
nc_server_reactor_v2: eagain=0
nc_server_reactor_v2: eof=16
nc_server_reactor_v2: recv_err=0
nc_server_reactor_v2: hup_ev=0
nc_server_reactor_v2: err_ev=0
nc_server_reactor_v2: served 550 requests
```

`served 550 requests` matches `50` warmup + `500` measured requests; `eof=16` matches 8 warmup + 8 measured keep-alive connections closing cleanly.

## Raw Benchmark JSON (`bench_result.json`)

```json
{
  "url": "http://127.0.0.1:18380/json",
  "concurrency": 8,
  "warmup": 50,
  "keep_alive": true,
  "total_requests": 500,
  "ok_requests": 500,
  "error_count": 0,
  "status_counts": {
    "200": 500
  },
  "duration_sec": 0.056918,
  "req_per_sec": 8784.592,
  "bytes_total": 14500,
  "bytes_per_sec": 254753.18,
  "latency_ms": {
    "min": 0.0779,
    "mean": 0.8696,
    "p50": 0.7707,
    "p95": 1.8123,
    "p99": 2.6157,
    "max": 3.7981
  },
  "rss_kib": {
    "pid": 35846,
    "before": 140,
    "peak": 140,
    "after": 140
  },
  "sample_errors": []
}
```

## Caveats / Notes

- This is a single-shot localhost smoke benchmark (`n=500`, `c=8`), not a saturation or partial-write stress test. Under loopback with small HTTP JSON responses, `eagain=0` and `send_all_nb` completed on the first call.
- `/tmp/nc_320` was not modified.

## Output Files

- `/tmp/phase_f_agents/f04/nc_server_reactor_v2.nc`
- `/tmp/phase_f_agents/f04/nc_server_reactor_v2`
- `/tmp/phase_f_agents/f04/bench_result.json`
- `/tmp/phase_f_agents/f04/server.log`
- `/tmp/phase_f_agents/f04/report.md`
