#!/usr/bin/env bash
# Build and run the Bamboo Tower longevity sampler against the current C++ engine.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CPP="$ROOT/cpp"
BIN="$CPP/longevity"

c++ -std=c++17 -O2 -Wall -Wextra -pthread -o "$BIN" "$CPP/longevity.cpp"
cd "$CPP"
exec "$BIN" "$@"
