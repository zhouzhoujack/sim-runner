#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"
BUILD_TYPE=Release
SIMLIBS_ONLY=false

while [[ $# -gt 0 ]]; do
	case "$1" in
		-t|--build-type)
			if [[ $# -lt 2 ]]; then
				echo "Missing value for $1" >&2
				exit 2
			fi
			BUILD_TYPE="$2"
			shift 2
			;;
		--build-type=*)
			BUILD_TYPE="${1#*=}"
			shift
			;;
		--simlibs-only)
			SIMLIBS_ONLY=true
			shift
			;;
		-h|--help)
			echo "Usage: $0 [--build-type <Debug|Release|RelWithDebInfo|MinSizeRel>] [--simlibs-only]"
			exit 0
			;;
		*)
			echo "Unknown option: $1" >&2
			echo "Usage: $0 [--build-type <Debug|Release|RelWithDebInfo|MinSizeRel>] [--simlibs-only]" >&2
			exit 2
			;;
	esac
done

case "$BUILD_TYPE" in
	Debug|Release|RelWithDebInfo|MinSizeRel) ;;
	*)
		echo "Unsupported build type: $BUILD_TYPE" >&2
		exit 2
		;;
esac

if [[ "$SIMLIBS_ONLY" == false && -f "$BUILD_DIR/CMakeCache.txt" ]]; then
	rm -rf -- "$BUILD_DIR"
fi

mkdir -p "$BUILD_DIR"

if [[ "$SIMLIBS_ONLY" == true ]]; then
	cmake -S "$SCRIPT_DIR/simlibs" -B "$BUILD_DIR/simlibs" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
	cmake --build "$BUILD_DIR/simlibs" -j4
	echo "   simlibs build finished"
	exit 0
fi

cmake -S "$SCRIPT_DIR/runner" -B "$BUILD_DIR/runner" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE" -DBUILD_TESTING=ON -DSIM_RUNNER_OUTPUT_DIR="$BUILD_DIR"
cmake --build "$BUILD_DIR/runner" -j4

cmake -S "$SCRIPT_DIR/simlibs" -B "$BUILD_DIR/simlibs" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
cmake --build "$BUILD_DIR/simlibs" -j4

cmake -S "$SCRIPT_DIR/demo" -B "$BUILD_DIR/demo" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE" -DSIM_RUNNER_OUTPUT_DIR="$BUILD_DIR"
cmake --build "$BUILD_DIR/demo" -j4

ctest --test-dir "$BUILD_DIR/runner" --output-on-failure

echo "   build and tests passed"