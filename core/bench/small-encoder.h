// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// A protocol's encoder as the protocols write it: a few small fields, in a
// source file of its own. GCC's inlining depends on the file, so the encoders in
// swarm-core-bench.cc did not show SWC-003 (swarm-routing/swarm-core#184).
#ifndef SWARM_CORE_BENCH_SMALL_ENCODER_H
#define SWARM_CORE_BENCH_SMALL_ENCODER_H

#include <cstddef>
#include <cstdint>
#include <vector>

struct SmallHeader {
    std::uint8_t type = 1;
    std::int32_t source = 1;
    std::int32_t destination = 2;
    std::int32_t previousHop = 3;
    std::int32_t nextHop = 4;
    std::uint32_t sequence = 0;
    std::uint8_t ttl = 9;
};

inline constexpr std::size_t kSmallHeaderBytes = 23;

void encodeSmallHeader(const SmallHeader& h, std::vector<std::uint8_t>& out);

#endif  // SWARM_CORE_BENCH_SMALL_ENCODER_H
