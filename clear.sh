#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

rm -rf -- "$SCRIPT_DIR/build" "$SCRIPT_DIR/lib" "$SCRIPT_DIR/libs" "$SCRIPT_DIR/sim-libs"

echo "Build artifacts cleared."