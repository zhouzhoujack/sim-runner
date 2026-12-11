#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

rm -rf -- "$SCRIPT_DIR/build" "$SCRIPT_DIR/libs"

echo "Build artifacts cleared."