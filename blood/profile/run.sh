#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp="$(mktemp -d)"
mkdir -p "$tmp/blood"
curl -fsSL --retry 3 -o "$tmp/blood.tar.gz" https://github.com/anomalyco/blood/releases/download/v0.0.27/blood-0.0.27-linux-x86_64.tar.gz
echo "cf8ed8424b7a6bf28425c3464ba9f4d4c005bd0a3c424a14df612ece0e28878a  $tmp/blood.tar.gz" | sha256sum -c -
tar -xzf "$tmp/blood.tar.gz" -C "$tmp/blood"
export BLOOD_STD_STORE="$tmp/blood/std-store"
export CC="$(command -v clang)"
export BLOOD_CC="$CC" BLOOD_CPU=x86-64
export BLOOD_RELEASE_CC=clang
export PATH="$tmp/blood:$PATH"
export NC_CACHE_DIR="$tmp/nc-cache" BLOOD_CACHE_DIR="$tmp/blood-cache"
python3 run.py "${1:-36}"
