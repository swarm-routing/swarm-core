// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Deterministic exp and pow (SWC-001, #113): the same bits on every
// conforming platform, native or WebAssembly, whatever its libm. std::pow and
// std::exp are not specified to the last bit, and glibc and Emscripten's musl
// round some results differently, so a protocol that puts a decayed or
// weighted value on the air sent different bytes from a native and a browser
// build of the same seed.
//
// Built only from the operations IEEE 754 rounds exactly (+ - * / on
// binary64, round to nearest even) and bit manipulation: no libm call, no
// table, no fused multiply-add (the implementation turns contraction off).
// The guarantee holds wherever double is IEEE binary64 evaluated at its own
// precision (FLT_EVAL_METHOD == 0: every x86-64, AArch64 and WebAssembly
// target; not x87 without SSE2) and swarm-det-math.cc is not built with
// -ffast-math, -ffp-contract=fast or another value-changing option.
//
// Accuracy: the result is computed in double-double (about 2^-90 relative
// before the final rounding) and rounded once, so it is the correctly rounded
// result except in rare cases within about 2^-37 ulp of a rounding boundary,
// where it may be the neighbour: at most 0.501 ulp from the exact value. A
// subnormal result is rounded twice and is within 1 ulp. Measured against
// long double in core/test/test-det-math.cc.
//
// Opt-in: the existing evaporationFactor() and the selection functions keep
// calling the libm (their results are unchanged); their det:: variants in
// swarm-selection.h use these.
#ifndef SWARM_CORE_DET_MATH_H
#define SWARM_CORE_DET_MATH_H

namespace swarm::core::det {

/// e^x. NaN for NaN; +inf for x above about 709.78, +0 below about -745.13;
/// exp(+-0) is 1 and exp(-inf) is +0.
double exp(double x);

/// x^y, with the special cases of C's pow (C23 F.10.4.5): pow(x, +-0) and
/// pow(1, y) are 1 even for a NaN; a negative finite x with a non-integer y
/// is NaN; zeros and infinities give the signed zero or infinity C gives.
/// A signaling NaN is treated as a quiet one (pow(sNaN, 0) is 1).
/// An integer y of moderate size is evaluated by repeated squaring in
/// double-double (so pow(x, 2) is x * x and pow(x, -1) is 1 / x, each
/// rounded once); any other y as exp(y * log(x)) in double-double.
double pow(double x, double y);

}  // namespace swarm::core::det

#endif  // SWARM_CORE_DET_MATH_H
