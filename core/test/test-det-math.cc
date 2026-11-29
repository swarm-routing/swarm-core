// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// det::exp and det::pow (SWC-001, #113): the same bits on every compiler and
// platform. The golden values pin exact bit patterns; each is the correctly
// rounded result, computed outside this code with Python's decimal at 70
// digits (exp(y * ln x)), so a compiler, a flag or a target that changes any
// bit fails here, on every leg of core.yml (GCC 13, GCC 14, Clang 18, the
// sanitized builds). The last rows of each table are inputs where glibc's
// pow and exp return the neighbour of the correctly rounded value, so a
// det:: call that fell through to the libm fails too. The accuracy test
// measures the error against long double where it has at least 64 bits.
#include "../swarm-det-math.h"
#include "../swarm-pheromone-table.h"
#include "../swarm-selection.h"
#include "swarm-core-tests.h"

#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

namespace swarm::core::test {

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

bool sameBits(double a, double b) {
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

std::string hex(double v) {
    std::array<char, 40> buf{};
    std::snprintf(buf.data(), buf.size(), "%a", v);
    return buf.data();
}

struct PowCase {
    double x;
    double y;
    double expected;
};
struct ExpCase {
    double x;
    double expected;
};

// x, y, the correctly rounded x^y.
constexpr std::array<PowCase, 24> kPowGolden{{
    // Evaporation: retainPerInterval^(elapsed / interval).
    {0x1.ccccccccccccdp-1, 0x1.7ae147ae147aep-2, 0x1.ec6caec5697a4p-1},   // 0.9^0.37
    {0x1.ccccccccccccdp-1, 0x1.4p+1, 0x1.89701ca9cf25ep-1},               // 0.9^2.5
    {0x1.e666666666666p-1, 0x1.999999999999ap-4, 0x1.fd6168eb56e59p-1},   // 0.95^0.1
    {0x1.e666666666666p-1, 0x1.5555555555555p-2, 0x1.f75202ec86e0bp-1},   // 0.95^(1/3)
    {0x1p-1, 0x1.8p-1, 0x1.306fe0a31b715p-1},                             // 0.5^0.75
    {0x1.fae147ae147aep-1, 0x1.88p+3, 0x1.c4b0b114c9f86p-1},              // 0.99^12.25
    {0x1.999999999999ap-1, 0x1.0624dd2f1a9fcp-10, 0x1.ffe2c161554b0p-1},  // 0.8^0.001
    {0x1.6666666666666p-1, 0x1.2aaaaaaaaaaabp+1, 0x1.bd83c428f711ap-2},   // 0.7^(7/3)
    {0x1p-1, 0x1.12e0be826d695p-30, 0x1.fffffffa0bc0dp-1},                // 0.5^1e-9
    // Selection weights: (value / best)^beta.
    {0x1p-2, 0x1.8p+0, 0x1p-3},                               // 0.25^1.5, exact
    {0x1.3c6ef372fe950p-1, 0x1p+1, 0x1.8722191a02d62p-2},     // phi^-1 squared
    {0x1.3333333333333p-2, 0x1.8p+1, 0x1.ba5e353f7ced8p-6},   // 0.3^3
    {0x1.f9add3739635fp-4, -0x1p+1, 0x1.0670a4272cc1bp+6},    // 0.123456789^-2
    {0x1.cp-1, 0x1p-1, 0x1.deeea11683f49p-1},                 // 0.875^0.5
    {0x1.999999999999ap-4, 0x1.1p+4, 0x1.70ef54646d49dp-57},  // 0.1^17
    // Wider: near 1 with a large y, small and large magnitudes.
    {0x1.0000000000001p+0, 0x1.c6bf526340000p+49, 0x1.3fa60615291eep+0},  // (1+2^-52)^1e15
    {0x1.4p+3, -0x1p-1, 0x1.43d136248490fp-2},                            // 10^-0.5
    {0x1p+1, 0x1p-1, 0x1.6a09e667f3bcdp+0},                               // 2^0.5 = sqrt 2
    {0x1.56e1fc2f8f359p-997, 0x1p-1, 0x1.a2fe76a3f9475p-499},             // (1e-300)^0.5
    {0x1.8p+1, 0x1.5555555555555p+0, 0x1.14e9736cdaf38p+2},               // 3^(4/3)
    // glibc 2.39 returns the neighbour of each of these.
    {0x1.00e73207c0055p+26, 0x1.e8dae1703be18p+4, 0x1.756848c01db7ap+794},
    {0x1.9fe89c96fc0d4p+15, -0x1.32699fbfa8530p+3, 0x1.95f23d07ca179p-151},
    {0x1.a75a3f959d548p+4, -0x1.0552e414dd01ap+4, 0x1.c2bb8af388da7p-78},
    {0x1.60ba558da4ec9p+34, 0x1.d12d8f7b79038p+3, 0x1.f6b617b0cbc06p+500},
}};

// x, the correctly rounded e^x.
constexpr std::array<ExpCase, 16> kExpGolden{{
    {0x1.7ae147ae147aep-2, 0x1.729ebc574421dp+0},   // 0.37
    {-0x1.999999999999ap-4, 0x1.cf46d99d52b3ap-1},  // -0.1
    {0x1p+0, 0x1.5bf0a8b145769p+1},                 // e
    {-0x1p+0, 0x1.78b56362cef38p-2},                // 1 / e
    {0x1p-1, 0x1.a61298e1e069cp+0},
    {-0x1.a43fe5c91d14ep-5, 0x1.e66590a5d988ep-1},  // -0.0513
    {0x1.4p+3, 0x1.5829dcf950560p+14},              // 10
    {-0x1.48p+4, 0x1.57a3afeed00abp-30},            // -20.5
    {0x1.5ep+9, 0x1.d945df4f8ec8ep+1009},           // 700
    {-0x1.5ep+9, 0x1.14f2b0fb9307fp-1010},          // -700
    {0x1.b7cdfd9d7bdbbp-34, 0x1.000000006df38p+0},  // 1e-10
    {-0x1.dp+2, 0x1.7455fe323fafdp-11},             // -7.25
    // glibc 2.39 returns the neighbour of each of these.
    {-0x1.301b38aaad744p+9, 0x1.72d3aa17847bbp-878},
    {0x1.b4ce353506730p+7, 0x1.103529a89cd2fp+315},
    {-0x1.db30c01a0c742p+7, 0x1.2ab395b0aeeb3p-343},
    {-0x1.b2a7b476e6023p+8, 0x1.e6256ddb47a13p-628},
}};

// |got - exact| in ulps of the double nearest `exact`.
long double ulpError(double got, long double exact) {
    int e = 0;
    std::frexp(static_cast<double>(exact), &e);
    const long double ulp = std::ldexp(1.0L, e - 53 < -1074 ? -1074 : e - 53);
    return std::fabs(static_cast<long double>(got) - exact) / ulp;
}

// The largest error so far; a NaN error stays the maximum for good (later
// finite errors never replace it), so it fails every bound.
void keepWorst(long double& worst, long double e) {
    if (std::isnan(worst)) return;
    if (!(e <= worst)) worst = e;
}

}  // namespace

void TestDetMathGolden(Checker& c) {
    for (const auto& g : kPowGolden) {
        const double got = det::pow(g.x, g.y);
        c.check(sameBits(got, g.expected), "det::pow(" + hex(g.x) + ", " + hex(g.y) +
                                               ") = " + hex(got) + ", pinned " + hex(g.expected));
    }
    for (const auto& g : kExpGolden) {
        const double got = det::exp(g.x);
        c.check(sameBits(got, g.expected),
                "det::exp(" + hex(g.x) + ") = " + hex(got) + ", pinned " + hex(g.expected));
    }
    // The guarantee's preconditions on this build.
    c.check(FLT_EVAL_METHOD == 0, "double evaluated at its own precision (FLT_EVAL_METHOD 0)");
#if defined(__FAST_MATH__)
    c.check(false, "built with -ffast-math: det:: is not deterministic");
#endif
}

void TestDetMathSpecials(Checker& c) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double tiny = std::numeric_limits<double>::denorm_min();
    auto is = [](double got, double want) { return sameBits(got, want); };

    // exp
    c.check(std::isnan(det::exp(nan)), "exp(NaN) is NaN");
    c.check(is(det::exp(0.0), 1.0) && is(det::exp(-0.0), 1.0), "exp(+-0) is 1");
    c.check(is(det::exp(kInf), kInf) && is(det::exp(-kInf), 0.0), "exp(+-inf)");
    c.check(det::exp(709.78) < kInf, "exp(709.78) is finite");
    c.check(is(det::exp(709.79), kInf) && is(det::exp(1e6), kInf), "exp overflows to +inf");
    c.check(is(det::exp(-745.2), 0.0) && is(det::exp(-1e6), 0.0), "exp underflows to +0");
    c.check(is(det::exp(-745.0), tiny), "exp(-745) is the smallest subnormal");
    c.check(is(det::exp(1e-300), 1.0), "exp of a tiny x is 1");

    // pow: C23 F.10.4.5, case by case.
    c.check(is(det::pow(nan, 0.0), 1.0) && is(det::pow(nan, -0.0), 1.0), "pow(NaN, +-0) is 1");
    c.check(is(det::pow(1.0, nan), 1.0) && is(det::pow(1.0, kInf), 1.0), "pow(1, y) is 1");
    c.check(std::isnan(det::pow(nan, 2.0)) && std::isnan(det::pow(2.0, nan)), "NaN in, NaN out");
    const double snan = std::bit_cast<double>(0x7ff0000000000001ULL);
    c.check(is(det::pow(snan, 0.0), 1.0) && is(det::pow(1.0, snan), 1.0) &&
                std::isnan(det::pow(snan, 2.0)) && std::isnan(det::exp(snan)),
            "a signaling NaN is treated as a quiet one");
    c.check(is(det::pow(-1.0, kInf), 1.0) && is(det::pow(-1.0, -kInf), 1.0), "pow(-1, +-inf)");
    c.check(is(det::pow(0.5, kInf), 0.0) && is(det::pow(0.5, -kInf), kInf), "|x| < 1, y inf");
    c.check(is(det::pow(-2.0, kInf), kInf) && is(det::pow(2.0, -kInf), 0.0), "|x| > 1, y inf");
    c.check(is(det::pow(0.0, -3.0), kInf) && is(det::pow(-0.0, -3.0), -kInf),
            "pow(+-0, negative odd integer) is +-inf");
    c.check(is(det::pow(-0.0, -2.0), kInf) && is(det::pow(-0.0, -0.5), kInf),
            "pow(+-0, other negative) is +inf");
    c.check(is(det::pow(0.0, 3.0), 0.0) && is(det::pow(-0.0, 3.0), -0.0),
            "pow(+-0, positive odd integer) is +-0");
    c.check(is(det::pow(-0.0, 2.0), 0.0) && is(det::pow(-0.0, 0.5), 0.0),
            "pow(+-0, other positive) is +0");
    c.check(is(det::pow(-kInf, -3.0), -0.0) && is(det::pow(-kInf, -2.0), 0.0), "pow(-inf, y < 0)");
    c.check(is(det::pow(-kInf, 3.0), -kInf) && is(det::pow(-kInf, 2.5), kInf), "pow(-inf, y > 0)");
    c.check(is(det::pow(kInf, -1.0), 0.0) && is(det::pow(kInf, 0.5), kInf), "pow(+inf, y)");
    c.check(std::isnan(det::pow(-2.0, 0.5)) && std::isnan(det::pow(-0.9, 0.37)),
            "negative x, non-integer y: NaN");

    // Negative x with an integer y: x^y with the sign of an odd y.
    c.check(is(det::pow(-2.0, 3.0), -8.0) && is(det::pow(-2.0, 4.0), 16.0), "(-2)^3, (-2)^4");
    c.check(is(det::pow(-2.0, -1.0), -0.5) && is(det::pow(-3.0, 0x1p53), det::pow(3.0, 0x1p53)),
            "an integer from 2^53 on is even");
    c.check(is(det::pow(-1.0, 1e300), 1.0) && is(det::pow(-1.0, 0x1.fffffffffffffp+1023), 1.0),
            "(-1)^(huge even)");
    c.check(is(det::pow(-1.0, 3.0), -1.0) && is(det::pow(-1.0, -0x1.fffffffffffffp+52), -1.0),
            "(-1)^(odd)");

    // Exact cases: one rounding, as the IEEE operation.
    for (const double x : {0.1, 0.3, 0.7, 1.7, 3.0, 1e-200, 1e200}) {
        c.check(is(det::pow(x, 1.0), x), "pow(x, 1) is x");
        c.check(is(det::pow(x, 2.0), x * x), "pow(x, 2) is x * x");
        c.check(is(det::pow(x, -1.0), 1.0 / x), "pow(x, -1) is 1 / x");
    }
    // A square that is subnormal: once rounded, not through exp/log.
    const double x512 = 0x1.0000000000001p-512;
    c.check(is(det::pow(x512, 2.0), x512 * x512) && is(det::pow(-x512, 2.0), x512 * x512),
            "pow(x, 2) is x * x for a subnormal square");
    c.check(is(det::pow(2.0, 10.0), 1024.0) && is(det::pow(2.0, -1074.0), tiny), "powers of 2");
    c.check(is(det::pow(10.0, 22.0), 1e22), "10^22 is exact");
    c.check(is(det::pow(2.0, 1024.0), kInf) && is(det::pow(2.0, -1075.0), 0.0), "range ends");
    c.check(is(det::pow(1e300, 2.0), kInf) && is(det::pow(1e-300, 2.0), 0.0),
            "squaring past the range");
    c.check(is(det::pow(tiny, 0.5), 0x1p-537), "a subnormal x");
    c.check(is(det::pow(0.9, 1e300), 0.0) && is(det::pow(1.1, 1e300), kInf), "huge y");
    c.check(is(det::pow(0.9, -1e300), kInf) && is(det::pow(1.1, -1e300), 0.0), "huge -y");
}

void TestDetMathAccuracy(Checker& c) {
    if constexpr (std::numeric_limits<long double>::digits < 64) {
        return;  // no wider reference here (MSVC); the golden values still run
    } else {
        SeededRng rng(0x5c001);
        long double worstExp = 0.0L;
        long double worstPow = 0.0L;
        long double worstInt = 0.0L;
        const int n = 20000;
        for (int i = 0; i < n; ++i) {
            const double x = -745.0 + 1454.0 * rng.uniform();
            const long double exact = std::exp(static_cast<long double>(x));
            if (exact < 0x1p-1022L) continue;  // subnormal: within 1 ulp, checked below
            const long double e = ulpError(det::exp(x), exact);
            keepWorst(worstExp, e);
        }
        for (int i = 0; i < n; ++i) {
            const double x = std::exp(60.0 * rng.uniform() - 30.0);
            const double y = 100.0 * rng.uniform() - 50.0;
            const long double exact =
                std::pow(static_cast<long double>(x), static_cast<long double>(y));
            if (exact < 0x1p-1022L || exact > 0x1.fffffffffffffp+1023L) continue;
            const long double e = ulpError(det::pow(x, y), exact);
            keepWorst(worstPow, e);
        }
        for (int i = 0; i < n; ++i) {
            const double x = std::exp(4.0 * rng.uniform() - 2.0);
            const double y = static_cast<double>(rng.uniformInt(801) - 400);
            const long double exact =
                std::pow(static_cast<long double>(x), static_cast<long double>(y));
            if (exact < 0x1p-1022L || exact > 0x1.fffffffffffffp+1023L) continue;
            const long double e = ulpError(det::pow(x, y), exact);
            keepWorst(worstInt, e);
        }
        // The header's bound, 0.501 ulp, plus long double's own error (~2^-10 ulp).
        c.check(worstExp <= 0.502L, "det::exp within 0.502 ulp of long double");
        c.check(worstPow <= 0.502L, "det::pow within 0.502 ulp of long double");
        c.check(worstInt <= 0.502L, "det::pow, integer y, within 0.502 ulp of long double");

        // Subnormal results: within 1 ulp.
        long double worstSub = 0.0L;
        for (int i = 0; i < 2000; ++i) {
            const double x = -745.0 + 37.0 * rng.uniform();  // e^x below 2^-1022
            const long double e = ulpError(det::exp(x), std::exp(static_cast<long double>(x)));
            keepWorst(worstSub, e);
        }
        c.check(worstSub <= 1.0L, "det::exp subnormal results within 1 ulp");

        // keepWorst itself: a NaN, then a finite error, still fails the bound.
        long double probe = 0.0L;
        keepWorst(probe, std::numeric_limits<long double>::quiet_NaN());
        keepWorst(probe, 0.25L);
        c.check(!(probe <= 0.502L), "a NaN error is not replaced by a later finite one");
    }
}

void TestDetSelection(Checker& c) {
    // det::evaporationFactor: the same guards, det::pow inside.
    c.check(det::evaporationFactor(0.5, 2.0, 1.0) == 0.25, "two intervals");
    c.check(det::evaporationFactor(0.25, 0.5, 1.0) == 0.5, "half an interval");
    c.check(det::evaporationFactor(0.5, 0.0, 1.0) == 1.0, "no time, no ageing");
    c.check(det::evaporationFactor(0.5, 1.0, 0.0) == 1.0, "no interval, no ageing");
    c.check(det::evaporationFactor(1.5, 1.0, 1.0) == 1.0, "retain outside [0, 1] is ignored");
    c.check(det::evaporationFactor(std::nan(""), 1.0, 1.0) == 1.0, "NaN retain is ignored");
    c.check(det::evaporationFactor(0.0, 1.0, 1.0) == 0.0, "retain 0 drops everything");
    c.check(sameBits(det::evaporationFactor(0.9, 0.37, 1.0), 0x1.ec6caec5697a4p-1),
            "0.9^0.37, pinned");
    c.check(sameBits(det::evaporationFactor(0.95, 1.0, 10.0), det::pow(0.95, 0.1)),
            "retain^(elapsed / interval)");

    // The unqualified functions keep the libm: their results are unchanged.
    c.check(sameBits(evaporationFactor(0.9, 0.37, 1.0), std::pow(0.9, 0.37)),
            "evaporationFactor still calls std::pow");

    PheromoneTable t(8);
    t.set(5, 1, 0.3);
    t.set(5, 2, 0.9);
    t.set(5, 3, 0.45);
    for (const double beta : {1.0, 1.5, 2.0, 2.5, 0.37}) {
        const auto libm = selectionWeights(t, 5, beta);
        const auto weights = det::selectionWeights(t, 5, beta);
        bool same = libm.size() == 3 && weights.size() == 3;
        for (std::size_t i = 0; same && i < 3; ++i) {
            const double v = t.get(5, weights[i].node) / 0.9;
            same = weights[i].node == libm[i].node &&
                   sameBits(weights[i].weight, det::pow(v, beta)) &&
                   sameBits(libm[i].weight, std::pow(v, beta));
        }
        c.check(same, "det::selectionWeights is (value / best)^beta with det::pow");

        std::vector<WeightedHop> scratch;
        const auto into = det::selectionWeights(t, 5, beta, scratch, 2);
        c.check(into.size() == 2 && into[0].node == 1 && into[1].node == 3,
                "det::selectionWeights excludes the previous hop");
        const auto dist = det::selectionDistribution(t, 5, beta);
        double sum = 0.0;
        for (const auto& w : dist)
            sum += w.weight;
        c.check(dist.size() == 3 && std::fabs(sum - 1.0) < 1e-12, "det distribution sums to 1");

        SeededRng a(9);
        SeededRng b(9);
        bool sameDraws = true;
        for (int i = 0; i < 200; ++i) {
            const NodeAddress p = det::selectNextHop(t, 5, beta, a);
            const NodeAddress q = det::selectNextHop(t, 5, beta, b, scratch);
            sameDraws = sameDraws && p == q && p != kInvalidAddress;
        }
        c.check(sameDraws && a.draws() == 200 && b.draws() == 200,
                "det::selectNextHop: one draw each, both overloads agree");
    }
    SeededRng none(1);
    c.check(det::selectNextHop(t, 99, 2.0, none) == kInvalidAddress && none.draws() == 0,
            "no route: no draw");
}

namespace {

struct EvapCase {
    double retain;
    Time elapsed;
    Time interval;
    double expected;
};

// retain, elapsed, interval, the correctly rounded retain^(elapsed / interval)
// (the quotient one IEEE division). The first four are evaporation-grid
// points where glibc 2.39's std::pow returns the neighbour (the SWC-001
// reproduction).
constexpr std::array<EvapCase, 9> kEvapGolden{{
    {0.51, 1.05, 1.0, 0x1.f8f347649ae30p-2},
    {0.189, 0.98, 1.0, 0x1.902fc3af54a2ap-3},
    {0.778, 0.19, 1.0, 0x1.e82733f9d7e7fp-1},
    {0.945, 5.57, 1.0, 0x1.759d9f737b0fep-1},
    {0.9, 3.7, 10.0, 0x1.ec6caec5697a4p-1},
    {0.95, 0.25, 0.5, 0x1.f3092ece5bc35p-1},
    {0.999, 12.5, 2.0, 0x1.fccef285ed7bep-1},
    {0.3, 0.001, 1.0, 0x1.ff6249afa2715p-1},
    {0.8, 7.0, 3.0, 0x1.3030f03de9991p-1},
}};

constexpr std::array<double, 7> kGoldenDraws{0.0, 0.1, 0.3, 0.5, 0.7, 0.9, 0.999};

struct SelectionCase {
    NodeAddress dest;
    double beta;
    NodeAddress exclude;
    std::vector<WeightedHop> weights;       // (value / best)^beta, correctly rounded
    std::vector<WeightedHop> distribution;  // weight / sum, the sum in neighbour order
    std::array<NodeAddress, 7> picks;       // the roulette's pick for each kGoldenDraws
};

// The table below: dest 7 holds 1: 1.0, 2: 0.51, 3: 0.25, 4: 0.7 (0.51^1.05
// is one of glibc's misses); dest 5 holds 1: 0.3, 2: 0.9, 3: 0.45. No draw
// lies within 1e-6 of a bucket boundary, so the picks hold on any target.
std::vector<SelectionCase> selectionGolden() {
    return {
        {7,
         1.05,
         kInvalidAddress,
         {{1, 0x1.0000000000000p+0},
          {2, 0x1.f8f347649ae30p-2},
          {3, 0x1.ddb680117ab12p-3},
          {4, 0x1.6010a685c33fep-1}},
         {{1, 0x1.a8312b6983edfp-2},
          {2, 0x1.a259f53823e4dp-3},
          {3, 0x1.8bc90287020dep-4},
          {4, 0x1.23af9958a99c5p-2}},
         {1, 1, 1, 2, 3, 4, 4}},
        {7,
         2.5,
         kInvalidAddress,
         {{1, 0x1.0000000000000p+0},
          {2, 0x1.7c69bcd1f72edp-3},
          {3, 0x1.0000000000000p-5},
          {4, 0x1.a3cd72ed9866dp-2}},
         {{1, 0x1.3ab26c947a68ep-1},
          {2, 0x1.d3a2d47811dd4p-4},
          {3, 0x1.3ab26c947a68ep-6},
          {4, 0x1.02074aefbf105p-2}},
         {1, 1, 1, 1, 2, 4, 4}},
        {7,
         0.37,
         kInvalidAddress,
         {{1, 0x1.0000000000000p+0},
          {2, 0x1.8f170f13ea532p-1},
          {3, 0x1.328df6e1fea77p-1},
          {4, 0x1.c0b33e74e5856p-1}},
         {{1, 0x1.3aa2313234f86p-2},
          {2, 0x1.ea7f21c7a6fbep-3},
          {3, 0x1.78c45990b8c64p-3},
          {4, 0x1.13bc11219b269p-2}},
         {1, 1, 1, 2, 3, 4, 4}},
        {5,
         1.05,
         kInvalidAddress,
         {{1, 0x1.4316df79a7b97p-2}, {2, 0x1.0000000000000p+0}, {3, 0x1.ee8f34dd8042ep-2}},
         {{1, 0x1.674a6133e0dfep-3}, {2, 0x1.1caf1d09f3aa7p-1}, {3, 0x1.12fc9552283b1p-2}},
         {1, 1, 2, 2, 2, 3, 3}},
        {5,
         2.5,
         kInvalidAddress,
         {{1, 0x1.06c22e8802d6ep-4}, {2, 0x1.0000000000000p+0}, {3, 0x1.6a09e667f3bcdp-3}},
         {{1, 0x1.a77cd1790fa6ep-5}, {2, 0x1.9c98495ac592fp-1}, {3, 0x1.23bfa636a5ca5p-3}},
         {1, 2, 2, 2, 2, 3, 3}},
        {5,
         0.37,
         kInvalidAddress,
         {{1, 0x1.54fc1fcd4e434p-1}, {2, 0x1.0000000000000p+0}, {3, 0x1.8c2d382bb2f2bp-1}},
         {{1, 0x1.1785b58b56d5fp-2}, {2, 0x1.a3b641e981ef8p-2}, {3, 0x1.44c4088b273a9p-2}},
         {1, 1, 2, 2, 3, 3, 3}},
        {7,
         2.5,
         1,
         {{2, 0x1.cff5b18d95d8fp-2}, {3, 0x1.383915751388ep-4}, {4, 0x1.0000000000000p+0}},
         {{2, 0x1.2f60c9f7473b2p-2}, {3, 0x1.9851777a7f21dp-5}, {4, 0x1.4eca838cb4706p-1}},
         {2, 2, 3, 4, 4, 4, 4}},
    };
}

bool sameHops(std::span<const WeightedHop> got, const std::vector<WeightedHop>& want) {
    if (got.size() != want.size()) return false;
    for (std::size_t i = 0; i < got.size(); ++i) {
        if (got[i].node != want[i].node || !sameBits(got[i].weight, want[i].weight)) return false;
    }
    return true;
}

}  // namespace

void TestDetSelectionGolden(Checker& c) {
    // The det:: selection and evaporation results pinned bit for bit on fixed
    // inputs (SWC-001's preventive action, #113). Each expected value is the
    // correctly rounded result, computed outside this code with Python's
    // decimal at 100 digits (and confirmed at 150): the bits every platform
    // must give, whatever its libm.
    for (const auto& g : kEvapGolden) {
        const double got = det::evaporationFactor(g.retain, g.elapsed, g.interval);
        c.check(sameBits(got, g.expected), "det::evaporationFactor(" + hex(g.retain) + ", " +
                                               hex(g.elapsed) + ", " + hex(g.interval) +
                                               ") = " + hex(got) + ", pinned " + hex(g.expected));
    }

    PheromoneTable t(8);
    t.set(7, 1, 1.0);
    t.set(7, 2, 0.51);
    t.set(7, 3, 0.25);
    t.set(7, 4, 0.7);
    t.set(5, 1, 0.3);
    t.set(5, 2, 0.9);
    t.set(5, 3, 0.45);
    std::vector<WeightedHop> scratch;
    for (const auto& g : selectionGolden()) {
        const std::string name = "dest " + std::to_string(g.dest) + ", beta " + hex(g.beta) +
                                 ", exclude " + std::to_string(g.exclude);
        c.check(sameHops(det::selectionWeights(t, g.dest, g.beta, g.exclude), g.weights),
                "det::selectionWeights pinned: " + name);
        c.check(sameHops(det::selectionWeights(t, g.dest, g.beta, scratch, g.exclude), g.weights),
                "det::selectionWeights into scratch pinned: " + name);
        c.check(sameHops(det::selectionDistribution(t, g.dest, g.beta, g.exclude), g.distribution),
                "det::selectionDistribution pinned: " + name);
        bool picks = true;
        for (std::size_t i = 0; i < kGoldenDraws.size(); ++i) {
            FixedRng rng(kGoldenDraws[i]);
            picks = picks && det::selectNextHop(t, g.dest, g.beta, rng, g.exclude) == g.picks[i] &&
                    det::selectNextHop(t, g.dest, g.beta, rng, scratch, g.exclude) == g.picks[i];
        }
        c.check(picks, "det::selectNextHop picks pinned: " + name);
    }
}

}  // namespace swarm::core::test
