#!/usr/bin/env bash
set -e

BUILD_DIR="build"
mkdir -p "$BUILD_DIR"

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$BUILD_DIR" -j3

echo "   build finished"
echo "   run test cases: ./build/sim-runner"