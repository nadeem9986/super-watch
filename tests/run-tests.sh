#!/bin/sh
# Builds and runs every host-side test. These need no ESP-IDF and no board: they cover
# the ANCS parser, the attribute request it depends on, and the quiet policy.
#
#   sh tests/run-tests.sh
set -e
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

cc=${CC:-cc}
cxx=${CXX:-c++}

echo "building parser_test"
$cc -std=c11 -Wall -Wextra -o "$out/parser_test" tests/parser_test.c
echo "building ancs_request_test"
$cc -std=c11 -Wall -Wextra -o "$out/ancs_request_test" tests/ancs_request_test.c
echo "building capacity_test"
$cc -std=c11 -Wall -Wextra -o "$out/capacity_test" tests/capacity_test.c
echo "building quiet_test"
$cxx -std=c++17 -Wall -Wextra -o "$out/quiet_test" tests/quiet_test.cpp

"$out/parser_test"
"$out/ancs_request_test"
"$out/capacity_test"
"$out/quiet_test"
echo "all host tests passed"
