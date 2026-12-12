#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p res
mpicc -O3 -std=c11 heat.c -lm -o res/heat
mpiexec -n 4 ./res/heat 193 1e-4 --output res/temperature-193.csv | tee res/run.log
uv run --locked heatmap.py res/temperature-193.csv res/temperature-193.pdf
