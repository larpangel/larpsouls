#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
exe="$(mktemp)"
trap 'rm -f "$exe"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -I../Plugins/LarpsoulsSettingsLab/Source/LarpsoulsSettingsLab/Public tests/mouse_test.cpp -o "$exe"
"$exe"
