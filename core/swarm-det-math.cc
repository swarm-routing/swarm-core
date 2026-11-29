// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Deterministic exp and pow (SWC-001, #113), written for swarm-core from the
// textbook methods, copied from no libm: double-double arithmetic from
// error-free transformations (Knuth's two-sum, Dekker's split product),
// log(m) = 2 atanh((m - 1) / (m + 1)), and exp(r) by its Taylor series after
// a reduction by ln 2. Every coefficient is computed here (1 / n, 1 / (2k + 1)),
// so the only constants are ln 2 and 1 / ln 2. No <cmath>: the file must not
// reach the libm.
#include "swarm-det-math.h"

#include <bit>
#include <cstdint>
#include <limits>

// a * b + c must stay two roundings: a fused multiply-add would change the
// bits, and only on targets that have one (AArch64, x86-64 with FMA, not
// WebAssembly). Without the pragma GCC 13 at -O3 -march=haswell fuses 114 of
// them. It reaches this file only; nothing else changes. Clang ignores it
// under an explicit -ffp-contract=fast, which this file must not be built with.
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif

namespace swarm::core::det {

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// ln 2 = kLn2Hi + kLn2Lo within 2^-110 relative; 1 / ln 2 rounded (it only
// picks the reduction's integer, so its rounding does not reach the result).
constexpr double kLn2Hi = 0x1.62e42fefa39efp-1;
constexpr double kLn2Lo = 0x1.abc9e3b39803fp-56;
constexpr double kInvLn2 = 0x1.71547652b82fep+0;
constexpr double kSqrt2 = 0x1.6a09e667f3bcdp+0;
// e^x overflows above about 709.78 and is below half the smallest subnormal
// under about -745.13: outside these, the result is inf or 0 outright.
constexpr double kExpMax = 710.0;
constexpr double kExpMin = -746.0;
// Series lengths: the truncation error stays under 2^-90 relative.
constexpr int kExpTerms = 20;  // |r| <= ln 2 / 2: |r|^21 / 21! < 2^-97
constexpr int kLogTerms = 16;  // u = s^2 <= 0.0295: u^17 / 35 < 2^-91
// Integer exponents by repeated squaring while every partial product stays
// within 2^+-800 (normal, with normal low parts): |n| * (|e| + 1) <= 800.
constexpr std::int64_t kSquaringBudget = 800;

/// An unevaluated sum hi + lo with |lo| <= ulp(hi) / 2.
struct DD {
    double hi;
    double lo;
};

bool isNaN(double x) {  // from the bits: exponent all ones, mantissa not zero
    return (std::bit_cast<std::uint64_t>(x) & 0x7fffffffffffffffULL) > 0x7ff0000000000000ULL;
}
bool signBit(double x) {  // true for -0.0 too, which x < 0.0 is not
    return (std::bit_cast<std::uint64_t>(x) >> 63) != 0;
}
double absOf(double x) {
    return x < 0.0 ? -x : x;
}

// a + b exactly, as s + err.
DD twoSum(double a, double b) {
    const double s = a + b;
    const double bb = s - a;
    return {s, (a - (s - bb)) + (b - bb)};
}
// The same when |a| >= |b| (or a is 0).
DD fastTwoSum(double a, double b) {
    const double s = a + b;
    return {s, b - (s - a)};
}
// a = hi + lo with 26-bit halves (|a| < 2^996).
DD split(double a) {
    const double c = 134217729.0 * a;  // 2^27 + 1
    const double hi = c - (c - a);
    return {hi, a - hi};
}
// a * b exactly, as p + err (no overflow, no underflow of the parts).
DD twoProd(double a, double b) {
    const double p = a * b;
    const DD as = split(a);
    const DD bs = split(b);
    const double err = ((as.hi * bs.hi - p) + as.hi * bs.lo + as.lo * bs.hi) + as.lo * bs.lo;
    return {p, err};
}

DD neg(DD a) {
    return {-a.hi, -a.lo};
}
DD add(DD a, DD b) {
    DD s = twoSum(a.hi, b.hi);
    const DD t = twoSum(a.lo, b.lo);
    s = fastTwoSum(s.hi, s.lo + t.hi);
    return fastTwoSum(s.hi, s.lo + t.lo);
}
DD mul(DD a, DD b) {
    const DD p = twoProd(a.hi, b.hi);
    return fastTwoSum(p.hi, p.lo + (a.hi * b.lo + a.lo * b.hi));
}
DD mul(DD a, double b) {
    const DD p = twoProd(a.hi, b);
    return fastTwoSum(p.hi, p.lo + a.lo * b);
}
DD div(DD a, DD b) {
    const double q1 = a.hi / b.hi;
    const DD r = add(a, neg(mul(b, q1)));
    return fastTwoSum(q1, r.hi / b.hi);
}
DD div(DD a, double b) {
    return div(a, DD{b, 0.0});
}

// 2^n for n in [-1022, 1023], from its bits.
double pow2(int n) {
    return std::bit_cast<double>(static_cast<std::uint64_t>(n + 1023) << 52);
}
// p * 2^k for k in [-1100, 1100], in two exact steps and one final rounding
// (a subnormal or overflowing result is rounded there, once).
double scale(double p, int k) {
    const int k1 = k / 2;
    return (p * pow2(k1)) * pow2(k - k1);
}

// e^z for a double-double z with kExpMin <= z.hi <= kExpMax, before scaling:
// e^z = p * 2^k.
double expDD(DD z) {
    if (z.hi > kExpMax) return kInf;
    if (z.hi < kExpMin) return 0.0;
    const double t = z.hi * kInvLn2;
    const int k = static_cast<int>(t >= 0.0 ? t + 0.5 : t - 0.5);
    const DD r = add(z, neg(mul(DD{kLn2Hi, kLn2Lo}, static_cast<double>(k))));
    // 1 + r (1 + r/2 (1 + r/3 (...))), innermost first.
    DD p{1.0, 0.0};
    for (int n = kExpTerms; n >= 1; --n) {
        p = add(DD{1.0, 0.0}, div(mul(r, p), static_cast<double>(n)));
    }
    return scale(p.hi, k);
}

// The unbiased exponent of a positive finite x and its mantissa, x = m * 2^e
// with m in [sqrt(1/2), sqrt(2)].
struct Decomposed {
    double m;
    int e;
};
Decomposed decompose(double x) {
    int e = 0;
    if (x < 0x1p-1022) {  // subnormal: make it normal first (exact)
        x *= 0x1p54;
        e = -54;
    }
    const auto bits = std::bit_cast<std::uint64_t>(x);
    e += static_cast<int>((bits >> 52) & 0x7ff) - 1023;
    double m = std::bit_cast<double>((bits & 0x000fffffffffffffULL) | 0x3ff0000000000000ULL);
    if (m > kSqrt2) {
        m *= 0.5;
        ++e;
    }
    return {m, e};
}

// log(x) for a positive finite x, in double-double.
DD logDD(double x) {
    const Decomposed d = decompose(x);
    // log m = 2 s (1 + u/3 + u^2/5 + ...), s = (m - 1) / (m + 1), u = s^2;
    // m - 1 is exact (Sterbenz) and m + 1 exact as a two-sum.
    const DD s = div(DD{d.m - 1.0, 0.0}, twoSum(d.m, 1.0));
    const DD u = mul(s, s);
    DD series = div(DD{1.0, 0.0}, static_cast<double>(2 * kLogTerms + 1));
    for (int k = kLogTerms - 1; k >= 0; --k) {
        series = add(div(DD{1.0, 0.0}, static_cast<double>(2 * k + 1)), mul(u, series));
    }
    const DD logM = mul(mul(s, series), 2.0);
    return add(mul(DD{kLn2Hi, kLn2Lo}, static_cast<double>(d.e)), logM);
}

// y integral, for a finite y: from 2^52 on every double is.
bool isInteger(double y) {
    const double a = absOf(y);
    if (a >= 0x1p52) return true;
    return (a + 0x1p52) - 0x1p52 == a;
}
// y an odd integer, for a finite y: from 2^53 on every double is even.
bool isOddInteger(double y) {
    if (!isInteger(y) || absOf(y) >= 0x1p53) return false;
    return (static_cast<std::int64_t>(y) & 1) != 0;
}

// x^n for a positive finite x by repeated squaring in double-double, or a NaN
// when a partial product could leave the range where that is exact enough.
double powInteger(double x, std::int64_t n) {
    if (x < 0x1p-1022) return kNaN;
    const int e = decompose(x).e;
    const std::int64_t magnitude = n < 0 ? -n : n;
    if (magnitude * (static_cast<std::int64_t>(e < 0 ? -e : e) + 1) > kSquaringBudget) return kNaN;
    DD result{1.0, 0.0};
    DD base{x, 0.0};
    for (std::int64_t left = magnitude;;) {
        if ((left & 1) != 0) result = mul(result, base);
        left >>= 1;
        if (left == 0) break;
        base = mul(base, base);
    }
    if (n < 0) result = div(DD{1.0, 0.0}, result);
    return result.hi;
}

}  // namespace

double exp(double x) {
    if (isNaN(x)) return x;
    return expDD(DD{x, 0.0});
}

double pow(double x, double y) {
    if (y == 0.0 || x == 1.0) return 1.0;
    if (isNaN(x) || isNaN(y)) return kNaN;
    const double ax = absOf(x);
    if (absOf(y) == kInf) {
        if (ax == 1.0) return 1.0;  // x == -1
        return (ax < 1.0) == (y > 0.0) ? 0.0 : kInf;
    }
    const bool odd = isOddInteger(y);
    if (x == 0.0 || ax == kInf) {
        // 0^y and inf^y: the magnitude is 0 or inf, the sign x's for an odd y.
        const bool big = (x == 0.0) == (y < 0.0);
        const double magnitude = big ? kInf : 0.0;
        return odd && signBit(x) ? -magnitude : magnitude;
    }
    if (x < 0.0 && !isInteger(y)) return kNaN;
    const double sign = x < 0.0 && odd ? -1.0 : 1.0;

    // x == -1: log |x| is 0 for any y, and a huge y would overflow the split.
    if (ax == 1.0) return sign;
    if (y == 1.0) return x;
    if (y == -1.0) return 1.0 / x;
    if (y == 2.0) return x * x;  // once rounded, also when the square is subnormal
    if (absOf(y) <= static_cast<double>(kSquaringBudget) && isInteger(y)) {
        const double r = powInteger(ax, static_cast<std::int64_t>(y));
        if (!isNaN(r)) return sign * r;
    }
    const DD l = logDD(ax);
    const double estimate = y * l.hi;  // guards the products below from overflow
    if (estimate > kExpMax) return sign * kInf;
    if (estimate < kExpMin) return sign * 0.0;
    return sign * expDD(mul(l, y));
}

}  // namespace swarm::core::det
