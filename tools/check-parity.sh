#!/usr/bin/env bash
# Proof that the C++ and JavaScript palette engines are the same algorithm, and
# that web/engine.js - generated from the JavaScript modules - is not stale.
#
#   tools/check-parity.sh [path-to-vkbrand-dump]
#
# With no argument it builds vkbrand-dump into build/ itself, so it can be run
# from a bare checkout.  Exits non-zero on the first difference.

set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
dump="${1:-}"

if [[ -z "$dump" ]]; then
    dump="$root/build/libvkbrand/vkbrand-dump"
    echo "building $dump"
    cmake -S "$root" -B "$root/build" -G Ninja >/dev/null
    cmake --build "$root/build" --target vkbrand-dump >/dev/null
fi

node_out="$(mktemp)"
cpp_out="$(mktemp)"
trap 'rm -f "$node_out" "$cpp_out"' EXIT

node "$root/tools/vkdump.mjs" >"$node_out"
"$dump" >"$cpp_out"

if diff -u "$node_out" "$cpp_out" >/tmp/vk-parity.diff; then
    lines=$(wc -l <"$cpp_out")
    echo "parity OK: $lines lines identical across C++ and JavaScript"
else
    echo "PARITY FAILED - the two engines disagree:" >&2
    head -40 /tmp/vk-parity.diff >&2
    exit 1
fi

echo "checking web/engine.js is not stale"
node "$root/tools/bundle-web.mjs" --check