#!/usr/bin/env bash
# Run from the repository root with CMake, a C++17 compiler and clang-tidy 18.
set -euo pipefail

build_dir=${1:-build-quality}
tool=${CLANG_TIDY:-clang-tidy-18}
command -v "$tool" >/dev/null || {
  echo "clang-tidy not found (set CLANG_TIDY to its executable)" >&2
  exit 2
}

cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DBUILD_TESTING=OFF \
  -DQUANTLAB_BUILD_BENCHMARKS=OFF -DQUANTLAB_BUILD_DOCS=OFF
cmake --build "$build_dir" --target check-architecture

# glob entries deliberately originate only in project production code.
mapfile -t sources < <(find src app -type f -name '*.cpp' -print | sort)
if (( ${#sources[@]} == 0 )); then
  echo "No project sources found for static analysis" >&2
  exit 1
fi
"$tool" --version
printf 'Analyzing %s C++ translation units.\n' "${#sources[@]}"
"$tool" --quiet --config-file=.clang-tidy -p "$build_dir" "${sources[@]}"
