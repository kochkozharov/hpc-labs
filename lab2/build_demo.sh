#!/usr/bin/env bash
set -euo pipefail

lab_dir=$(cd "$(dirname "$0")" && pwd)
res_dir="$lab_dir/res"
mkdir -p "$res_dir"
mpicc -O3 -std=c11 -Wall -Wextra "$lab_dir/gaussian.c" -lm -o "$res_dir/gaussian"

if [[ $# -eq 0 ]]; then
    set -- "$lab_dir/assets/golden-retriever.jpg" --width 640
fi
source_image=$1
shift
uv run --project "$lab_dir" --locked --no-active "$lab_dir/demo.py" convert "$source_image" "$res_dir/input.pgm" "$@"
mpiexec -n 3 "$res_dir/gaussian" "$res_dir/input.pgm" "$res_dir/filtered.pgm" 10 30
uv run --project "$lab_dir" --locked --no-active "$lab_dir/demo.py" compare "$res_dir/input.pgm" "$res_dir/filtered.pgm" "$res_dir/demo.png"
printf 'Обработанное фото сохранено в %s\nСравнение сохранено в %s\n' "$res_dir/filtered.pgm" "$res_dir/demo.png"
