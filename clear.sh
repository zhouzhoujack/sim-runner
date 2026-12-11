#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

rm -rf -- "$SCRIPT_DIR/build"
rm -f -- \
    "$SCRIPT_DIR/libs/libsimlib_v1.so" \
    "$SCRIPT_DIR/libs/libsimlib_v2.so"

echo "Build artifacts cleared."