#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp="$(mktemp -d)"
mkdir "$tmp/nc" "$tmp/blood"
curl -fsSL --retry 3 -o "$tmp/blood.tar.gz" https://github.com/anomalyco/blood/releases/download/v0.0.27/blood-0.0.27-linux-x86_64.tar.gz
curl -fsSL --retry 3 -o "$tmp/nc.tar.gz" https://github.com/nomancry-inprod/nomancry/releases/download/v0.0.41/nc-linux-x86_64.tar.gz
echo "cf8ed8424b7a6bf28425c3464ba9f4d4c005bd0a3c424a14df612ece0e28878a  $tmp/blood.tar.gz" | sha256sum -c -
echo "80c13a9b22b570a30009dcc8940e5c6ce83156582df2e71a1ea617110adfdf3f  $tmp/nc.tar.gz" | sha256sum -c -
tar -xzf "$tmp/blood.tar.gz" -C "$tmp/blood"
tar -xzf "$tmp/nc.tar.gz" -C "$tmp/nc"
nc_bin="$(find "$tmp/nc" -type f -name nc -print -quit)"
test -x "$nc_bin"
export PATH="$tmp/blood:$(dirname "$nc_bin"):$PATH"
export BLOOD_STD_STORE="$tmp/blood/std-store"
export CC="$(command -v clang)"
export BLOOD_CC="$CC" BLOOD_CPU=x86-64
export BLOOD_RELEASE_CC=clang
lscpu | sed -n "1,25p"
for case in fib collatz primes hashmap mt_collatz json_rt; do
    cp "../workloads/$case/$case.nc" "$case/"
done
nc --version
blood --version
clang --version
python3 bench.py --pairs "${1:-20}"
python3 bench.py --pairs "${1:-20}" --reuse --name repeat
