#!/usr/bin/env bash
# Host unit tests for the Version library (Linux, g++).
# Usage: tests/host/run.sh   (from any directory)
#
# Builds the tests twice:
#   char API   - no Arduino headers on the include path, proving the core needs none
#   String API - VERSION_STRING_API against the String stand-in in fake_arduino
# and runs each once plainly and once under the address and undefined-behavior sanitizers.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/../../src" && pwd)
OUT="$HERE/_build"
mkdir -p "$OUT"

CXX=${CXX:-g++}
BASE="-std=c++11 -Wall -Wextra -Werror -g -I$SRC"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"
FAIL=0

build_and_run() { # name, flags...
    local name=$1; shift
    echo "== $name =="
    if $CXX $BASE "$@" -o "$OUT/$name" "$HERE/test_version.cpp" "$SRC/Version.cpp"; then
        "$OUT/$name" || FAIL=1
    else
        echo "FAIL build $name"; FAIL=1
    fi
}

build_and_run char_api
build_and_run char_api_sanitized $SAN
build_and_run string_api -DVERSION_STRING_API -I"$HERE/fake_arduino"
build_and_run string_api_sanitized -DVERSION_STRING_API -I"$HERE/fake_arduino" $SAN

if [ $FAIL -ne 0 ]; then echo "HOST TESTS FAILED"; exit 1; fi
echo "HOST TESTS PASSED"
