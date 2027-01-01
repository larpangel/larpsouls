#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
exe="$(mktemp)"
trap 'rm -f "$exe"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -Iinclude tools/trace.cpp -o "$exe"
"$exe" techniques.csv "${1:-Glasswake_Measured}"
