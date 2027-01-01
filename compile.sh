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

merge_compile_commands() {
	python3 - "$BUILD_DIR" <<'PY'
import json
import pathlib
import sys

build_dir = pathlib.Path(sys.argv[1])
entries = []
for module in ("runner", "simlibs", "demo", "smoke_test", "benchmark"):
    db = build_dir / module / "compile_commands.json"
    if db.is_file():
        entries.extend(json.loads(db.read_text()))
if entries:
    (build_dir / "compile_commands.json").write_text(
        json.dumps(entries, indent=2, ensure_ascii=False) + "\n"
    )
PY
}

if [[ "$SIMLIBS_ONLY" == true ]]; then
	cmake -U toolkit_DIR -S "$SCRIPT_DIR/simlibs" -B "$BUILD_DIR/simlibs" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
	cmake --build "$BUILD_DIR/simlibs" -j4
	merge_compile_commands
	echo "   simlibs build finished"
	exit 0
fi

cmake -U toolkit_DIR -S "$SCRIPT_DIR/runner" -B "$BUILD_DIR/runner" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE" -DBUILD_TESTING=ON -DSIM_RUNNER_OUTPUT_DIR="$BUILD_DIR"
cmake --build "$BUILD_DIR/runner" -j4

cmake -U toolkit_DIR -S "$SCRIPT_DIR/simlibs" -B "$BUILD_DIR/simlibs" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
cmake --build "$BUILD_DIR/simlibs" -j4

cmake -U toolkit_DIR -S "$SCRIPT_DIR/demo" -B "$BUILD_DIR/demo" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE" -DSIM_RUNNER_OUTPUT_DIR="$BUILD_DIR"
cmake --build "$BUILD_DIR/demo" -j4

cmake -U toolkit_DIR -S "$SCRIPT_DIR/smoke_test" -B "$BUILD_DIR/smoke_test" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE" -DSIM_RUNNER_OUTPUT_DIR="$BUILD_DIR"
cmake --build "$BUILD_DIR/smoke_test" -j4

cmake -U toolkit_DIR -S "$SCRIPT_DIR/benchmark" -B "$BUILD_DIR/benchmark" "-DCMAKE_BUILD_TYPE=$BUILD_TYPE" -DSIM_RUNNER_OUTPUT_DIR="$BUILD_DIR"
cmake --build "$BUILD_DIR/benchmark" -j4

merge_compile_commands