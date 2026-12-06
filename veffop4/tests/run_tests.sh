#!/bin/sh
# veffop4's host test: builds tests/host_test.cpp with the address and undefined-behaviour sanitizers and runs it.
# Rendered WAV files go to the folder given as the first argument (default: a fresh folder under /tmp).
# Usage: sh veffop4/tests/run_tests.sh [out-folder]
set -e
export PATH=/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin:/opt/homebrew/bin:$PATH
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$(mktemp -d /tmp/veffop4.XXXXXX)}
mkdir -p "$out"
c++ -std=c++20 -O1 -g -Wall -Wextra -Wno-deprecated-anon-enum-enum-conversion -Wno-deprecated-enum-float-conversion -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -fno-omit-frame-pointer "$here/host_test.cpp" -o "$out/host_test"
"$out/host_test" "$out"
echo "renders in $out"
