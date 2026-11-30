#!/bin/sh
# Run on Linux against the bundled archive for this CPU.
set -eu
cd "$(dirname "$0")/.."
case "$(uname -m)" in
    x86_64) arc=x64 ;;
    aarch64|arm64) arc=arm64 ;;
    *) echo 'Unsupported CPU for bundled Linux library' >&2; exit 1 ;;
esac
case "$(uname -s)" in
    Linux) ;;
    *) echo 'Run this regression check on Linux' >&2; exit 1 ;;
esac
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
"${CC:-cc}" -Wall -Wextra -Werror tests/socket-enter.c \
    "lib/odoors/linux-$arc/libODoors.a" -pthread -o "$test_dir/socket-enter"
"$test_dir/socket-enter"
