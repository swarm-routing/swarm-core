# SWC-001: evaporationFactor and the selection weights use the libm's pow, so native and WebAssembly differ by 1 ulp

## Summary

| | |
|---|---|
| ID | SWC-001 |
| RCAPA ticket | [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113): `[rcapa] SWC-001 core: evaporationFactor/selectionWeights use libm pow, so native and WebAssembly differ by 1 ULP` |
| Status | corrective action on `main` (opt-in); fixed in v2.2.0 once released |
| Releases | fails: v2.0.0, v2.1.0, v2.1.1 (GitHub release tarball, Zenodo concept DOI [10.5281/zenodo.24476619](https://doi.org/10.5281/zenodo.24476619), the vcpkg port `swarm-core`); last good: none, the call is in every release; introduced by commit `9173fcd` (swarm-routing/swarm-adapter-ns3#27, imported with `core/`'s history) |
| Found | 2026-11-29, in [swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400) (frame-byte parity between the site's WebAssembly build and native) |
| Last checked | 2026-11-29 (source read at the three release tags; glibc 2.39 measured against a 60-digit reference) |
| Impact | every protocol core on swarm-core that calls `evaporationFactor()` or the selection functions with `beta != 1`: a pheromone value, and so the bytes a protocol puts on the air, can differ by 1 ulp between a native build and a WebAssembly one of the same seed, and a selection weight can flip a next-hop draw. No published number moves: ns-3 runs are native on glibc, and the corrective action changes no existing function's result |
| Fixed in | [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) (the opt-in `det::` functions), release v2.2.0 (DOI recorded here once Zenodo has it) |

`evaporationFactor()` and the selection weights call `std::pow`, which neither
C++ nor C requires to be correctly rounded. glibc and Emscripten's libm round
some near-boundary results to different neighbours, so the same seed gives
values 1 ulp apart, and different bytes, natively and in the browser.

## Problem and detection

The site's simulator split checks that its WebAssembly build of a protocol
emits the same frame bytes as the native build for the same seed
([swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400)).
It found pheromone decay factors 1 ulp apart, traced them to
`core/swarm-selection.cc:104` (`evaporationFactor()`), and found the same
pattern at `:29` (the selection weights, `beta != 1`). The finding was
checked read-only against ARA v0.3.0 on swarm-core 2.1.0. AntHocNet's own
core has the same pattern ([swarm-routing/AntHocNet#1294](https://github.com/swarm-routing/AntHocNet/issues/1294), AHN-001).

## Reproduction

```bash
# The native half, in a checkout of main at or after the fix. The libm path,
# swarm::core::evaporationFactor (std::pow), is v2.1.1's code unchanged;
# swarm::core::det::evaporationFactor is the correctly rounded reference.
cat > evap2.cc <<'EOF'
#include "core/swarm-selection.h"
#include <cstdio>
int main() {
  for (int r = 1; r < 1000; r++)
    for (int e = 1; e < 1000; e++) {
      const double retain = r / 1000.0, t = e / 100.0;
      const double a = swarm::core::evaporationFactor(retain, t, 1.0);
      const double b = swarm::core::det::evaporationFactor(retain, t, 1.0);
      if (a != b) std::printf("%a %a %a %a\n", retain, t, a, b);
    }
}
EOF
g++-13 -std=c++23 -O2 evap2.cc core/swarm-selection.cc core/swarm-det-math.cc \
  core/swarm-pheromone-table.cc -o evap2 && ./evap2 > evap2.txt && wc -l < evap2.txt  # 794
cat > check.py <<'EOF'
from decimal import Decimal, getcontext
getcontext().prec = 60
rows = [[float.fromhex(v) for v in line.split()] for line in open("evap2.txt")]
ok = sum(float((Decimal(t) * Decimal(r).ln()).exp()) == det for r, t, libm, det in rows)
print(ok, "of", len(rows), "det:: values correctly rounded")
EOF
python3 check.py  # 794 of 794 det:: values correctly rounded
```

- Release / commit: the libm path of v2.1.1 (`11e100b91fc6`; the same lines in v2.0.0 and v2.1.0), run from `main`; glibc 2.39 (Ubuntu 2.39-0ubuntu8.12), x86-64.
- Seed / run: none, a deterministic grid: retainPerInterval = k/1000, elapsed/interval = j/100, k, j = 1..999.
- Expected: the same bits on every platform; the correctly rounded value is the one value every platform can agree on.
- Actual: glibc's `std::pow` is 1 ulp from the correctly rounded value at 794 of the 998001 points, e.g. `evaporationFactor(0.51, 1.05, 1.0)` is `0.49311553527397495` on glibc, correctly rounded `0.4931155352739749`. A libm that rounds those points differently (Emscripten's, per swarm-routing/swarm-routing.github.io#400) returns the other neighbour. The WebAssembly half was not rerun for this document (no emsdk in the container); it stands on the site's report. Logged on the ticket: [reproduce](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7257894477).

## Root cause: five whys

1. **Why do native and WebAssembly decay factors differ?** `evaporationFactor()` returns `std::pow(retainPerInterval, elapsed / interval)`, and the selection weights are `std::pow(value / best, beta)` (evidence: `core/swarm-selection.cc:104` and `:29` at v2.0.0 `5fb7c180ea3a`, v2.1.0 `392e84d98cef` and v2.1.1 `11e100b91fc6`; [source step](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7257887839)).
2. **Why does `std::pow` differ between platforms?** Its result is not specified to the last bit: C++ defers to C, and C (Annex F) only recommends correct rounding for pow; each libm is free to return either neighbour near a rounding boundary. glibc 2.39 misses the correctly rounded value at 794 of 998001 evaporation-grid points (the reproduction above); Emscripten links a different libm, which rounds some of these cases the other way (swarm-routing/swarm-routing.github.io#400).
3. **Why does a 1 ulp difference matter?** Org rule 5 (determinism) asks for byte-identical output for a fixed seed, and the pheromone value reaches the air: a protocol encodes it in its control messages, so 1 ulp is a different frame; and a selection weight 1 ulp off can move a roulette boundary past a draw, so the next hop changes (the ticket's symptom).
4. **Why was the libm used?** `core/` came from the ns-3 module (swarm-routing/swarm-adapter-ns3's `core/`, README), whose consumers ran natively on glibc, so rule 5 held per platform; no consumer ran a second libm until the site's WebAssembly build (an inference from the history, not a recorded decision). `core/` has no deterministic replacement for pow, and its policy ("All randomness through ... an injected RNG port", rule 5) names randomness, not floating-point library functions (evidence: AGENTS.md golden rule 5 at `20c8346`).
5. **Why did our checks let it into a release?** Every check runs on one libm: `core.yml` builds and tests on GCC 13, GCC 14 and Clang 18 on ubuntu-24.04, all on glibc, and the tests compare `evaporationFactor()` with values glibc itself produced or with tolerances (`core/test/test-structures.cc`, `TestEvaporation`: exact for exact cases, `1e-12` otherwise). No test pins the bits of a transcendental result, and nothing builds `core/` against a second libm.

## Diagrams

### Failing call chain

```mermaid
sequenceDiagram
    participant P as Protocol core
    participant S as swarm-selection.cc
    participant L as libm pow
    participant W as Wire writer
    P->>S: evaporationFactor(retain, elapsed, interval)
    S->>L: std::pow(retain, elapsed / interval)
    L-->>S: glibc: one neighbour, Emscripten: the other
    S-->>P: decay factor, 1 ulp apart
    P->>W: pheromone value in a control message
    W-->>P: different bytes on the air
```

### Components involved

```mermaid
classDiagram
    class swarm_selection {
        evaporationFactor()
        selectionWeights()
        selectNextHop()
    }
    class libm_pow {
        platform rounding
    }
    class det_math {
        det exp()
        det pow()
    }
    class det_selection {
        det evaporationFactor()
        det selectionWeights()
        det selectNextHop()
    }
    swarm_selection --> libm_pow : unchanged, default
    det_selection --> det_math : opt in
    det_math : IEEE plus minus times divide only
```

## Corrective actions

| Action | Where | Status |
|--------|-------|--------|
| `det::exp` and `det::pow` (`core/swarm-det-math.h`): double-double arithmetic on exactly rounded IEEE operations only (+ - * /, no libm, no table, contraction off), integer exponents by repeated squaring, correctly rounded in every case measured, at most 0.501 ulp by construction (1 ulp for a subnormal result); and the `det::` variants of `evaporationFactor()`, `selectionWeights()`, `selectionDistribution()` and `selectNextHop()` in `core/swarm-selection.h`. The existing functions keep the libm and their results (maintainer decision, [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7257671219)) | [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) | done on merge |
| Release v2.2.0 (minor: additions only, `docs/api-surface.txt`) | the coordinator's release, CONTRIBUTING "Cutting a release" | open |
| Each protocol core adopts the `det::` functions behind a default-off switch, A/B'd before any default moves | each protocol's repository (AntHocNet's own core: [swarm-routing/AntHocNet#1294](https://github.com/swarm-routing/AntHocNet/issues/1294)) | open, after v2.2.0 |

## Preventive actions

| Action | Where | Status |
|--------|-------|--------|
| Golden bit patterns: 24 pow and 16 exp results, each the correctly rounded value computed outside the code (Python decimal, 70 digits), compared bit for bit on every `core.yml` leg (GCC 13, GCC 14, Clang 18, sanitized and MSVC report-only); 8 of them are inputs where glibc 2.39 returns the neighbour, so a `det::` call that fell back to the libm fails | `core/test/test-det-math.cc` (`TestDetMathGolden`), [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) | done on merge |
| Accuracy against long double (20000 seeded inputs each for exp, pow and integer pow; 0.502 ulp bound) and every special case of C's pow | `core/test/test-det-math.cc` (`TestDetMathAccuracy`, `TestDetMathSpecials`) | done on merge |
| libFuzzer target: any two doubles, NaN exactly where the libm gives NaN, within 1 ulp of the libm elsewhere (2 for subnormals), stable bits; 60 s in the required `fuzz` job | `core/fuzz/fuzz-det-math.cc` | done on merge |
| A WebAssembly leg (emscripten) running the same tests in CI: not added. It needs an emsdk action outside the org's allowlist (swarm-routing/.github `templates/rulesets/` `selected_actions`) or an unpinned download; the golden values pin the same bits, since an IEEE-only computation gives the same result on every conforming target | — | not planned here |

## Timeline

| Date | Event |
|------|-------|
| 2026-11-09 | `9173fcd` adds `core/swarm-selection.cc` with both `std::pow` calls (swarm-routing/swarm-adapter-ns3#27) |
| 2026-11-23 | v2.0.0, the first release from this repository, ships them |
| 2026-11-25 | v2.1.0 ships them |
| 2026-11-29 | v2.1.1 ships them |
| 2026-11-29 | found by the site's frame-byte parity work, [swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400); RCAPA ticket [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113) opened |
| 2026-11-29 | maintainer decision: a deterministic pow/exp, opt-in, released as v2.2.0 ([comment](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7257671219)) |
| 2026-11-29 | source and native reproduction logged on the ticket; corrective action opened as [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) |

## Links

- RCAPA ticket: [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113)
- Finding: [swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400)
- The same pattern in AntHocNet's core: [swarm-routing/AntHocNet#1294](https://github.com/swarm-routing/AntHocNet/issues/1294) (AHN-001)
- Corrective action: [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114)
- The deterministic functions: [`core/swarm-det-math.h`](../../core/swarm-det-math.h), [`core/swarm-selection.h`](../../core/swarm-selection.h)
