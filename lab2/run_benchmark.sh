#!/usr/bin/env bash
set -euo pipefail

lab_dir=$(cd "$(dirname "$0")" && pwd)
res_dir="$lab_dir/res"
mkdir -p "$res_dir"
mpicc -O3 -std=c11 -Wall -Wextra "$lab_dir/gaussian.c" -lm -o "$res_dir/gaussian"

tmp=$(mktemp "$res_dir/benchmark.XXXXXX")
trap 'rm -f "$tmp"' EXIT
uv run --project "$lab_dir" --locked "$lab_dir/benchmark.py" "$res_dir/gaussian" "$@" | tee "$tmp"
mv "$tmp" "$res_dir/benchmark.csv"
