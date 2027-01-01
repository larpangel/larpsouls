#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
exe="$(mktemp)"; trap 'rm -f "$exe"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -Iinclude tests/charge_test.cpp -o "$exe"
"$exe"
