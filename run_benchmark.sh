#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
build="$root/build"

if [[ "${1:-}" == "--help" ]]; then
    echo "Usage: bash run_benchmark.sh [runs=1] [results.csv]"
    echo "Build first with: bash compile.sh --build-type Release"
    exit 0
fi

if [[ ! -x "$build/polygon_benchmark" || ! -f "$root/sim-libs/0.1.0/lib/libsimlib.so.0.1.0" ]]; then
    echo "Run bash compile.sh --build-type Release first." >&2
    exit 1
fi

exec "$build/polygon_benchmark" "$@"
