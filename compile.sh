#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"
BUILD_TYPE=Release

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
		-h|--help)
			echo "Usage: $0 [--build-type <Debug|Release|RelWithDebInfo|MinSizeRel>]"
			exit 0
			;;
		*)
			echo "Unknown option: $1" >&2
			echo "Usage: $0 [--build-type <Debug|Release|RelWithDebInfo|MinSizeRel>]" >&2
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

if [[ -f "$BUILD_DIR/CMakeCache.txt" ]] &&
   ! grep -Fxq "CMAKE_HOME_DIRECTORY:INTERNAL=$SCRIPT_DIR/src" "$BUILD_DIR/CMakeCache.txt"; then
	rm -rf -- "$BUILD_DIR"
fi

mkdir -p "$BUILD_DIR"

cmake -S "$SCRIPT_DIR/src" -B "$BUILD_DIR" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE" -DBUILD_TESTING=ON
cmake --build "$BUILD_DIR" -j4
ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "   build and tests passed"