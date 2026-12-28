// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
#include "small-encoder.h"

#include "../swarm-wire.h"

namespace {

template <typename Writer>
void writeFields(const SmallHeader& h, swarm::core::WireFields<Writer>& w) {
    w.version(1);
    w.u8(h.type);
    w.i32(h.source);
    w.i32(h.destination);
    w.i32(h.previousHop);
    w.i32(h.nextHop);
    w.u32(h.sequence);
    w.u8(h.ttl);
}

}  // namespace

void encodeSmallHeader(const SmallHeader& h, std::vector<std::uint8_t>& out) {
    swarm::core::WireWriter w(out);
    w.reserve(kSmallHeaderBytes);
    writeFields(h, w);
}
