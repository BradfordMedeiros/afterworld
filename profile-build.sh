#!/usr/bin/env bash

set -euo pipefail

if ! command -v perf >/dev/null 2>&1; then
  echo "error: perf is required" >&2
  exit 1
fi

if [[ ! -d "../ModEngine" ]]; then
  echo "error: ModEngine directory not found: ../ModEngine" >&2
  exit 1
fi

mkdir -p build/profile

echo "Profiling ModEngine build with -j1..."
perf record -o build/profile/modengine-build.data -g --call-graph dwarf -- \
  make -C ../ModEngine -j1 modengine \
  additional_src=../../afterworld/src

echo "Opening perf report..."
perf report -i build/profile/modengine-build.data --sort=srcline
