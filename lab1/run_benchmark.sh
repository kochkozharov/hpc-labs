#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p res
mpicc -O3 -std=c11 heat.c -lm -o res/heat

run_grid() {
    local nodes=$1 epsilon=$2 tmp
    tmp=$(mktemp "res/benchmark-${nodes}.XXXXXX")
    if python3 benchmark.py ./res/heat "$nodes" "$epsilon" > "$tmp"; then
        mv "$tmp" "res/benchmark-${nodes}.csv"
    else
        rm -f "$tmp"
        return 1
    fi
}

run_grid 12 1e-10
run_grid 193 1e-4
