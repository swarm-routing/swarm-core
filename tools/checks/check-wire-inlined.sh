#!/usr/bin/env bash
# Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
# SPDX-License-Identifier: MIT OR GPL-2.0-only
#
# WireWriter::append must be inlined into an encoder compiled at -O3 (SWC-003,
# swarm-routing/swarm-core#184): called once per field, it made encoding about
# 3 times slower, and a benchmark file did not show it, because a compiler's
# choice depends on the file. So this compiles a protocol-sized encoder alone
# and fails when the object file refers to append.
#
#   CXX=g++-13 tools/checks/check-wire-inlined.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/encoder.cc" <<'EOF'
#include "swarm-wire.h"
template <typename W>
void fields(swarm::core::WireFields<W>& w, std::int32_t a, std::uint32_t b, std::uint8_t c) {
    w.version(1);
    w.u8(c);
    w.i32(a);
    w.i32(a + 1);
    w.u32(b);
    w.u8(c);
    w.u8(c);
}
void encode(std::vector<std::uint8_t>& out, std::int32_t a, std::uint32_t b, std::uint8_t c) {
    swarm::core::WireWriter w(out);
    w.reserve(16);
    fields(w, a, b, c);
}
EOF
"${CXX:-c++}" -std=c++23 -O3 -DNDEBUG -Icore -c "$tmp/encoder.cc" -o "$tmp/encoder.o"
nm -C "$tmp/encoder.o" > "$tmp/symbols"
grep -q ' T encode(' "$tmp/symbols" || { echo "check-wire-inlined: no encoder in the object" >&2; exit 2; }
if grep 'WireWriter::append' "$tmp/symbols"; then
    echo "check-wire-inlined: ${CXX:-c++} calls WireWriter::append instead of inlining it" >&2
    exit 1
fi
echo "check-wire-inlined: ok (${CXX:-c++})"
