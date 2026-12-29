#!/bin/sh
set -eu
cd "$(dirname "$0")"
exe=$(mktemp)
trap 'rm -f "$exe"' EXIT
g++ -std=c++17 -Wall -Wextra -Werror -ISoftware/Libs/Header \
    -I"$UNA_SDK/Tests/Host/support" -I"$UNA_SDK/Libs/Header" \
    Tests/SenseTest.cpp "$UNA_SDK/Libs/Source/Fit/FitWriter.cpp" \
    "$UNA_SDK/Libs/Source/Fit/FitCrc.cpp" -o "$exe"
"$exe" "$@"
