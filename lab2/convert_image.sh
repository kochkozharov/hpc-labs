#!/usr/bin/env bash
set -euo pipefail

lab_dir=$(cd "$(dirname "$0")" && pwd)

if [[ ${1:-} == --help || $# -lt 2 ]]; then
    printf 'Использование: %s вход.jpg выход.png [--width 640]\n' "${0##*/}"
    if [[ ${1:-} == --help ]]; then exit 0; fi
    exit 2
fi

input=$1
output=$2
shift 2
tmp_dir=$(mktemp -d)
trap 'rm -rf -- "$tmp_dir"' EXIT

mpicc -O3 -std=c11 -Wall -Wextra "$lab_dir/gaussian.c" -lm -o "$tmp_dir/gaussian"
uv run --project "$lab_dir" --locked "$lab_dir/demo.py" convert "$input" "$tmp_dir/input.pgm" "$@"
mpiexec -n 3 "$tmp_dir/gaussian" "$tmp_dir/input.pgm" "$tmp_dir/filtered.pgm" 3 9
uv run --project "$lab_dir" --locked "$lab_dir/demo.py" export "$tmp_dir/filtered.pgm" "$output"
