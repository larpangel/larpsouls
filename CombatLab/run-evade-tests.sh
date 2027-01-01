#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
exe="$(mktemp)"
legacy="$(mktemp)"
trap 'rm -f "$exe" "$legacy"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -Iinclude ../Tools/Tests/DodgeClockTests.cpp -o "$legacy"
"$legacy"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -Iinclude tests/evade_test.cpp -o "$exe"
"$exe"
