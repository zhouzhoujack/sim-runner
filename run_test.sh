#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"
TARGET=all

usage() {
	echo "Usage: $0 [ut|smoke|all]"
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		ut|smoke|all)
			TARGET="$1"
			shift
			;;
		-h|--help)
			usage
			exit 0
			;;
		*)
			echo "Unknown option: $1" >&2
			usage >&2
			exit 2
			;;
	esac
done

run_ctest() {
	local name="$1"
	local test_dir="$2"

	if [[ ! -d "$test_dir" ]]; then
		echo "$name build directory not found: $test_dir" >&2
		echo "Run ./compile.sh first." >&2
		exit 1
	fi

	echo "==> Running $name tests"
	ctest --test-dir "$test_dir" --output-on-failure
}

case "$TARGET" in
	ut)
		run_ctest "UT" "$BUILD_DIR/runner"
		;;
	smoke)
		run_ctest "smoke" "$BUILD_DIR/smoke_test"
		;;
	all)
		run_ctest "UT" "$BUILD_DIR/runner"
		run_ctest "smoke" "$BUILD_DIR/smoke_test"
		;;
esac
