#!/bin/sh
set -eu

REPO_ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
NC_BIN="${NC_BIN:-$REPO_ROOT/target/debug/nc}"
TMP_OUT="/tmp/nc_saas_api_bench_$$"
trap 'rm -f "$TMP_OUT" "$TMP_OUT.nc_hash"; rm -rf "$REPO_ROOT/examples/nc_saas_api/.nc"' EXIT

if [ ! -x "$NC_BIN" ]; then
  echo "error: nc binary not found at $NC_BIN (set NC_BIN=/path/to/nc)" >&2
  exit 1
fi

echo "=== Nomancry vNext Cross-Language Parity Benchmark ==="
"$NC_BIN" check "$REPO_ROOT/examples/nc_saas_api/src/main.nc"
"$NC_BIN" test "$REPO_ROOT/examples/nc_saas_api/src/main.nc"

t0=$(date +%s%3N)
"$NC_BIN" build "$REPO_ROOT/examples/nc_saas_api/src/main.nc" -o "$TMP_OUT"
t1=$(date +%s%3N)
compile_ms=$((t1 - t0))

bin_bytes=$(wc -c < "$TMP_OUT" | tr -d ' ')
bin_kb=$(( (bin_bytes + 1023) / 1024 ))

r0=$(date +%s%3N)
"$TMP_OUT"
r1=$(date +%s%3N)
run_ms=$((r1 - r0))

echo "MEASURED: binary_bytes=${bin_bytes} binary_kb=${bin_kb}KB compile_ms=${compile_ms}ms cold_start_run_ms=${run_ms}ms"
