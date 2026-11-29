// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// libFuzzer target for det::pow and det::exp (SWC-001, #113). The input is
// two doubles' bits (x, y; missing bytes are zero), so every special value,
// subnormal and boundary is reachable. Beyond "never crashes" (ASan + UBSan:
// no out-of-range float-to-int conversion in the reductions), it checks:
//
//   - NaN exactly where the libm gives NaN, and otherwise within 1 ulp of the
//     libm, counted as the distance between the bit patterns (so 0, the
//     smallest subnormal, DBL_MAX and inf are neighbours) and 2 for a
//     subnormal result, which det:: rounds twice. Both sides are within
//     about half an ulp of the exact value elsewhere, so a larger gap is a
//     det:: bug, not a libm one.
//   - the same input twice gives the same bits (no hidden state).
//
// A signaling NaN is compared as its quiet NaN: det:: treats the two alike
// (pow(sNaN, 0) is 1, as for any x), while glibc returns NaN for a
// signaling one, which C23 F.10 allows.
//
// Built only with -DSWARM_CORE_FUZZ=ON (clang).
#include "../swarm-det-math.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

void check(bool condition) {
    if (!condition) std::abort();
}

// The distance between a and b along the ordered doubles of one sign; a
// large number when the signs differ (except +-0).
std::uint64_t bitDistance(double a, double b) {
    if (a == 0.0 && b == 0.0) return 0;
    const auto ua = std::bit_cast<std::uint64_t>(a);
    const auto ub = std::bit_cast<std::uint64_t>(b);
    if ((ua >> 63) != (ub >> 63)) {
        // a zero of either sign next to the other sign's smallest values
        const std::uint64_t ma = ua & 0x7fffffffffffffffULL;
        const std::uint64_t mb = ub & 0x7fffffffffffffffULL;
        return ma + mb;
    }
    return ua > ub ? ua - ub : ub - ua;
}

// x with a NaN's quiet bit set: the libm oracle's input.
double quiet(double x) {
    if (!std::isnan(x)) return x;
    return std::bit_cast<double>(std::bit_cast<std::uint64_t>(x) | 0x0008000000000000ULL);
}

void compare(double got, double libm) {
    if (std::isnan(libm)) {
        check(std::isnan(got));
        return;
    }
    check(!std::isnan(got));
    const bool subnormal = std::fabs(libm) < 0x1p-1022 || std::fabs(got) < 0x1p-1022;
    check(bitDistance(got, libm) <= (subnormal ? 2U : 1U));
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    std::uint8_t bytes[16] = {};
    std::memcpy(bytes, data, size < sizeof bytes ? size : sizeof bytes);
    double x = 0.0;
    double y = 0.0;
    std::memcpy(&x, bytes, sizeof x);
    std::memcpy(&y, bytes + 8, sizeof y);

    const double p = swarm::core::det::pow(x, y);
    check(std::bit_cast<std::uint64_t>(p) ==
              std::bit_cast<std::uint64_t>(swarm::core::det::pow(x, y)) ||
          std::isnan(p));
    compare(p, std::pow(quiet(x), quiet(y)));

    const double e = swarm::core::det::exp(x);
    check(std::bit_cast<std::uint64_t>(e) ==
              std::bit_cast<std::uint64_t>(swarm::core::det::exp(x)) ||
          std::isnan(e));
    compare(e, std::exp(quiet(x)));
    return 0;
}
