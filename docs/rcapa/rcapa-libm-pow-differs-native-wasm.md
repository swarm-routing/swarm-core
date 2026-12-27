# SWC-001: evaporationFactor and the selection weights use the libm's pow, so native and WebAssembly differ by 1 ulp

## Summary

| | |
|---|---|
| ID | SWC-001 |
| RCAPA ticket | [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113): `[rcapa] SWC-001 core: evaporationFactor/selectionWeights use libm pow, so native and WebAssembly differ by 1 ULP` |
| Status | fixed in v2.2.0 (opt-in `det::` functions); the site's native-vs-WebAssembly frame-byte comparison runs green on the releases that use it (2026-12-25) |
| Releases | fails: v2.0.0, v2.1.0, v2.1.1 (GitHub release tarball, Zenodo concept DOI [10.5281/zenodo.24476619](https://doi.org/10.5281/zenodo.24476619), the vcpkg port `swarm-core`); last good: none, the call is in every release; introduced by commit `9173fcd` (swarm-routing/swarm-adapter-ns3#27, imported with `core/`'s history) |
| Found | 2026-11-29, in [swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400) (frame-byte parity between the site's WebAssembly build and native) |
| Last checked | 2026-12-26 (the site's latest `main` run read for its frame comparison); 2026-11-29 (the evaporation grid rerun at the v2.1.1 and v2.2.0 tags against a 60-digit reference; the DOI read from Zenodo) |
| Impact | every protocol core on swarm-core that calls `evaporationFactor()` or the selection functions with `beta != 1`: a pheromone value, and so the bytes a protocol puts on the air, can differ by 1 ulp between a native build and a WebAssembly one of the same seed, and a selection weight can flip a next-hop draw. No published number moves: ns-3 runs are native on glibc, and the corrective action changes no existing function's result |
| Fixed in | [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) (the opt-in `det::` functions), release v2.2.0, DOI [10.5281/zenodo.24655557](https://doi.org/10.5281/zenodo.24655557) (read with swarm-routing/.github `tools/zenodo/zenodo.py status --repo swarm-routing/swarm-core`) |

`evaporationFactor()` and the selection weights call `std::pow`, which neither
C++ nor C requires to be correctly rounded. glibc and Emscripten's libm round
some near-boundary results to different neighbours, so the same seed gives
values 1 ulp apart, and different bytes, natively and in the browser. v2.2.0
adds `det::pow`, `det::exp` and `det::` variants of the selection and
evaporation functions that return the correctly rounded bits everywhere; the
protocols adopt them behind a switch.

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

The native half, against the failing release (v2.1.1) and the release that
carries the fix (v2.2.0). There is no last good release: every release has the
call, so v2.2.0's `det::` functions are the comparison, and v2.2.0's
unqualified functions must still give v2.1.1's bits.

```bash
mkdir -p v2.1.1 v2.2.0
git archive v2.1.1 core | tar -x -C v2.1.1
git archive v2.2.0 core | tar -x -C v2.2.0
cat > grid.cc <<'EOF'
#include "core/swarm-selection.h"
#include <cstdio>
// evaporationFactor(k/1000, j/100, 1) for k, j = 1..999 (DET=1: the det:: variant).
int main() {
    for (int r = 1; r < 1000; r++)
        for (int e = 1; e < 1000; e++) {
#if DET
            const double v = swarm::core::det::evaporationFactor(r / 1000.0, e / 100.0, 1.0);
#else
            const double v = swarm::core::evaporationFactor(r / 1000.0, e / 100.0, 1.0);
#endif
            std::printf("%d %d %a\n", r, e, v);
        }
}
EOF
(cd v2.1.1 && g++ -std=c++23 -O2 -I. ../grid.cc core/swarm-selection.cc \
   core/swarm-pheromone-table.cc -o g && ./g > ../g211.txt)
(cd v2.2.0 && SRC="core/swarm-selection.cc core/swarm-det-math.cc core/swarm-pheromone-table.cc" &&
   g++ -std=c++23 -O2 -I. ../grid.cc $SRC -o g && ./g > ../g220libm.txt &&
   g++ -std=c++23 -O2 -DDET=1 -I. ../grid.cc $SRC -o gd && ./gd > ../g220det.txt)
cmp g211.txt g220libm.txt && echo "v2.2.0 libm path identical to v2.1.1"
cat > check.py <<'EOF'
import random, sys
from decimal import Decimal, getcontext
def cr(r, e):  # correctly rounded (r/1000)^(e/100), 60 digits, confirmed at 100
    out = []
    for prec in (60, 100):
        getcontext().prec = prec
        out.append(float((Decimal(e / 100) * Decimal(r / 1000).ln()).exp()))
    assert out[0] == out[1]
    return out[0]
libm = [l.split() for l in open(sys.argv[1])]
det = [l.split() for l in open(sys.argv[2])]
diff = [i for i in range(len(libm)) if libm[i][2] != det[i][2]]
ok = lambda rows, i: float.fromhex(rows[i][2]) == cr(int(rows[i][0]), int(rows[i][1]))
print(len(libm), len(diff), sum(ok(libm, i) for i in diff), sum(ok(det, i) for i in diff))
random.seed(0x5c001)
same = [i for i in random.sample(range(len(libm)), 5000) if libm[i][2] == det[i][2]]
print(sum(ok(det, i) for i in same), "of", len(same))
EOF
python3 check.py g211.txt g220det.txt
```

- Release / commit: v2.1.1 (`11e100b91fc6`; the same lines in v2.0.0 and v2.1.0) and v2.2.0 (`c54cbbcd97b8`); g++ 13.3.0 `-O2`, glibc 2.39 (Ubuntu 2.39-0ubuntu8.12), x86-64.
- Seed / run: none, a deterministic grid: retainPerInterval = k/1000, elapsed/interval = j/100, k, j = 1..999 (998001 points).
- Expected: the same bits on every platform; the correctly rounded value is the one value every platform can agree on.
- Actual, v2.1.1: glibc's `std::pow` is 1 ulp from the correctly rounded value at 794 of the 998001 points (correctly rounded at 0 of the 794), e.g. `evaporationFactor(0.51, 1.05, 1.0)` is `0x1.f8f347649ae31p-2` (`0.49311553527397495`) on glibc, correctly rounded `0x1.f8f347649ae30p-2` (`0.4931155352739749`). A libm that rounds those points differently (Emscripten's, per swarm-routing/swarm-routing.github.io#400) returns the other neighbour.
- Actual, v2.2.0: `det::evaporationFactor` is correctly rounded at all 794 points, and at 4998 of 4998 sampled points where it agrees with glibc; the unqualified `evaporationFactor` returns v2.1.1's bits at all 998001 points (`cmp` clean), as the maintainer's decision requires.
- The WebAssembly half is the consumer's check, run by the site's CI and not by this document (no emsdk in the container): each protocol built natively and with Emscripten, 120 s on seeds 1, 2, 7 and 42, every control frame compared by length and FNV-1a hash. Frame lines that differ:

  | Protocol | Pin, swarm-core | Seed 1 | 2 | 7 | 42 |
  |---|---|---|---|---|---|
  | AntHocNet, before | v2.9.0, on v2.0.0 | 655 | 650 | 0 | 275 |
  | AntHocNet, after | v2.10.0, on v2.2.0, `det::` on | 0 | 0 | 0 | 0 |
  | ARA | v1.0.0, on v2.3.0, `det::` on | 0 | 0 | 0 | 0 |
  | Termite | v0.2.0, on v2.3.0, `det::` on | 0 | 0 | 0 | 0 |
  | BeeAdHoc | v0.4.0, on v2.2.0, calls no libm function | 0 | 0 | 0 | 0 |
  | HOPNET | v0.3.0, on v2.1.1, still the libm's pow | 0 | 0 | 0 | 0 |

  Before: [the site's count of 2026-11-29](https://github.com/swarm-routing/swarm-routing.github.io/issues/400). After, and the other rows: [run 51845143249](https://github.com/swarm-routing/swarm-routing.github.io/actions/runs/51845143249) of 2026-12-25, on the site's `main` at `e8fa1309`. AntHocNet's rows are the proof: the same comparison failed before the fix and passes after it. ARA's was clean before the fix too, since its ants carry no floating-point value, and HOPNET's is clean on these four seeds without the fix, so neither shows that the fix works.
- Logged on the ticket: [reproduce, native, main](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7257894477) and the rerun at both release tags (the ticket's later `reproduce` step).

## Root cause: five whys

1. **Why do native and WebAssembly decay factors differ?** `evaporationFactor()` returns `std::pow(retainPerInterval, elapsed / interval)`, and the selection weights are `std::pow(e.value / best, beta)`, the libm's pow (evidence: `core/swarm-selection.cc:104` and `:29` at v2.0.0 `5fb7c180ea3a`, v2.1.0 `392e84d98cef` and v2.1.1 `11e100b91fc6`, read with `git show <tag>:core/swarm-selection.cc | grep -n std::pow`; [source step](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7257887839)).
2. **Why does `std::pow` differ between platforms?** Its result is not specified to the last bit: C++ defers to C for `<cmath>`, and C's Annex F only recommends correct rounding for pow, so each libm may return either neighbour near a rounding boundary. glibc 2.39 misses the correctly rounded value at 794 of 998001 evaporation-grid points (evidence: the run in "Reproduction" above, v2.1.1 `11e100b91fc6`, `g211.txt` against the 60-digit reference); Emscripten links a different libm, which rounds some of those cases the other way (evidence: [swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400), the frame-byte comparison that found it).
3. **Why does a 1 ulp difference matter?** Org rule 5 asks for byte-identical output for a fixed seed (evidence: `AGENTS.md:65` at `c54cbbcd97b8`, "A fixed `--seed=<N>` gives byte-identical output"), and the pheromone value reaches the air: a protocol encodes it in its control messages, so 1 ulp is a different frame (evidence: the site's byte comparison, swarm-routing/swarm-routing.github.io#400); and a weight 1 ulp off can move a roulette boundary past a draw, since `rouletteSelect` subtracts each weight from `u * sum` and stops at the first negative remainder (evidence: `core/swarm-selection.cc:47-48` in `rouletteSelect` at v2.1.1 `11e100b91fc6`).
4. **Why was the libm used?** `core/` was written inside the ns-3 module, whose consumers ran natively on glibc, so byte-identity held per platform; the call is in the commit that first added `core/swarm-selection.cc` (evidence: `9173fcd` "feat(core): the shared simulator-free primitives" in swarm-routing/swarm-adapter-ns3#27, `core/swarm-selection.cc:29` and `:92` at `9173fcd`, imported with `core/`'s history). The determinism rule names randomness and iteration order, not floating-point library functions, so no rule asked for a correctly rounded pow (evidence: `AGENTS.md:65-67` at v2.1.1 `11e100b91fc6`, "All randomness through the simulator's seeded streams or an injected RNG port; never libc `rand()`, wall-clock time, or unordered-container iteration order"). That no second libm was considered before the site's WebAssembly build is an inference from the history, not a recorded decision.
5. **Why did our checks let it into a release?** Every gating check runs on one libm: `core.yml`'s compiler legs (GCC 13, GCC 14, Clang 18) all run on `ubuntu-24.04` with glibc (evidence: `.github/workflows/core.yml:82-93` at v2.1.1 `11e100b91fc6`); the only other libm, the MSVC leg, is `continue-on-error: true` (`:225-229`). And no test pinned the bits of a non-exact power: `TestEvaporation` checks only cases every libm gets exactly (`0.5^2`, `0.25^0.5`) and a `1e-12` tolerance for the rest (evidence: `core/test/test-structures.cc:233-241` at v2.1.1 `11e100b91fc6`), so even a second libm would have passed.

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
| `det::exp` and `det::pow` (`core/swarm-det-math.h`): double-double arithmetic on exactly rounded IEEE operations only (+ - * /, no libm, no table, contraction off), integer exponents by repeated squaring, correctly rounded in every case measured, at most 0.501 ulp by construction (1 ulp for a subnormal result); and the `det::` variants of `evaporationFactor()`, `selectionWeights()`, `selectionDistribution()` and `selectNextHop()` in `core/swarm-selection.h`. The existing functions keep the libm and their results (maintainer decision, [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7257671219)) | [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) (`2a08896`), test follow-up [swarm-routing/swarm-core#115](https://github.com/swarm-routing/swarm-core/pull/115) (`e5527a5`) | done |
| Release v2.2.0 (minor: additions only, `docs/api-surface.txt`), DOI [10.5281/zenodo.24655557](https://doi.org/10.5281/zenodo.24655557); every lock and the vcpkg baseline on it (`release_check.py after`) | [swarm-routing/swarm-core#116](https://github.com/swarm-routing/swarm-core/pull/116) (`c54cbbc`), [release](https://github.com/swarm-routing/swarm-core/releases/tag/v2.2.0) | done |
| ARA adopts the `det::` functions, on by default | [swarm-routing/ARA#356](https://github.com/swarm-routing/ARA/pull/356) | done |
| Termite adopts the `det::` functions, on by default | [swarm-routing/Termite#264](https://github.com/swarm-routing/Termite/pull/264) | done |
| HOPNET adopts the `det::` functions behind a switch, off by default | [swarm-routing/HOPNET#280](https://github.com/swarm-routing/HOPNET/pull/280) | done on its `main`, not in its latest release, v0.3.0 |
| AntHocNet adopts the `det::` functions (its own core, AHN-001), first behind a switch, then on by default | [swarm-routing/AntHocNet#1298](https://github.com/swarm-routing/AntHocNet/pull/1298), [swarm-routing/AntHocNet#1303](https://github.com/swarm-routing/AntHocNet/pull/1303), [swarm-routing/AntHocNet#1294](https://github.com/swarm-routing/AntHocNet/issues/1294) | done, in v2.10.0 |
| The consumer that found it, the site's native-vs-WebAssembly frame-byte comparison, runs green on the `det::` protocols | [swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400), [run 51845143249](https://github.com/swarm-routing/swarm-routing.github.io/actions/runs/51845143249) | done: AntHocNet, ARA and Termite, 0 frame lines differ |
| The site fails its build on a differing frame for every protocol (`FRAMES_GATE=1` in its `pages.yml`); before, it did so for BeeAdHoc only and reported the others | [swarm-routing/swarm-routing.github.io#563](https://github.com/swarm-routing/swarm-routing.github.io/pull/563) (`f7c1278b`), first gated run on `main` [51895991436](https://github.com/swarm-routing/swarm-routing.github.io/actions/runs/51895991436) | done |

## Preventive actions

| Action | Where | Status |
|--------|-------|--------|
| Golden bit patterns for `det::pow` and `det::exp`: 24 pow and 16 exp results, each the correctly rounded value computed outside the code (Python decimal, 70 digits), compared bit for bit on every `core.yml` leg (GCC 13, GCC 14, Clang 18, sanitized and MSVC report-only); 8 of them are inputs where glibc 2.39 returns the neighbour, so a `det::` call that fell back to the libm fails | `core/test/test-det-math.cc` (`TestDetMathGolden`), [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) | done |
| Golden bit patterns for the `det::` selection helpers: 9 `det::evaporationFactor` results (4 of them evaporation-grid points where glibc 2.39 is 1 ulp off), and on a fixed table 7 cases of `det::selectionWeights` (both overloads) and `det::selectionDistribution` pinned bit for bit, plus `det::selectNextHop`'s pick (both overloads) for 7 fixed draws, each draw at least 1e-6 of the sum from a bucket boundary so a fused multiply-add in the roulette cannot move it. Every expected value is the correctly rounded result from Python's decimal at 100 digits, confirmed at 150. Checked to fail when the `det::` variants fall back to `std::pow` (8 failures on glibc 2.39) | `core/test/test-det-math.cc` (`TestDetSelectionGolden`), this RCAPA's pull request | done on merge |
| Accuracy against long double (20000 seeded inputs each for exp, pow and integer pow; 0.502 ulp bound) and every special case of C's pow | `core/test/test-det-math.cc` (`TestDetMathAccuracy`, `TestDetMathSpecials`) | done |
| libFuzzer target: any two doubles, NaN exactly where the libm gives NaN, within 1 ulp of the libm elsewhere (2 for subnormals), stable bits; 60 s in the required `fuzz` job | `core/fuzz/fuzz-det-math.cc` | done |
| A WebAssembly leg (emscripten) running the same tests in CI: not added. It needs an emsdk action outside the org's allowlist (swarm-routing/.github `templates/rulesets/` `selected_actions`) or an unpinned download; the golden values pin the same bits, since an IEEE-only computation gives the same result on every conforming target, and the site's byte comparison is the consumer-side gate | — | not planned here |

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
| 2026-11-29 | [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114) and [swarm-routing/swarm-core#115](https://github.com/swarm-routing/swarm-core/pull/115) merged; v2.2.0 released ([swarm-routing/swarm-core#116](https://github.com/swarm-routing/swarm-core/pull/116)), DOI [10.5281/zenodo.24655557](https://doi.org/10.5281/zenodo.24655557) |
| 2026-11-29 | consumers adopt `det::`: [swarm-routing/ARA#356](https://github.com/swarm-routing/ARA/pull/356) and [swarm-routing/Termite#264](https://github.com/swarm-routing/Termite/pull/264) on by default, [swarm-routing/HOPNET#280](https://github.com/swarm-routing/HOPNET/pull/280) and [swarm-routing/AntHocNet#1298](https://github.com/swarm-routing/AntHocNet/pull/1298) behind a switch |
| 2026-11-29 | maintainer decision: complete the RCAPA ([comment](https://github.com/swarm-routing/swarm-core/issues/113#issuecomment-7262261320)); reproducer rerun at v2.1.1 and v2.2.0, the `det::` selection golden test added; the site's byte gate still open |
| 2026-11-30 | AntHocNet v2.10.0, with `det::` on by default ([swarm-routing/AntHocNet#1303](https://github.com/swarm-routing/AntHocNet/pull/1303)), pinned by the site ([swarm-routing/swarm-routing.github.io#462](https://github.com/swarm-routing/swarm-routing.github.io/pull/462)) |
| 2026-12-25 | the site's [run 51845143249](https://github.com/swarm-routing/swarm-routing.github.io/actions/runs/51845143249): every frame's length and FNV-1a hash matched natively and in WebAssembly, for all five protocols on seeds 1, 2, 7 and 42 |
| 2026-12-26 | the site gates every protocol on that comparison ([swarm-routing/swarm-routing.github.io#563](https://github.com/swarm-routing/swarm-routing.github.io/pull/563)) and closes swarm-routing/swarm-routing.github.io#400; the gated run on `main` passes |

## Links

- RCAPA ticket: [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113)
- Finding: [swarm-routing/swarm-routing.github.io#400](https://github.com/swarm-routing/swarm-routing.github.io/issues/400)
- The same pattern in AntHocNet's core: [swarm-routing/AntHocNet#1294](https://github.com/swarm-routing/AntHocNet/issues/1294) (AHN-001)
- Corrective action: [swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114), [swarm-routing/swarm-core#115](https://github.com/swarm-routing/swarm-core/pull/115)
- Release: [v2.2.0](https://github.com/swarm-routing/swarm-core/releases/tag/v2.2.0) ([swarm-routing/swarm-core#116](https://github.com/swarm-routing/swarm-core/pull/116)), DOI [10.5281/zenodo.24655557](https://doi.org/10.5281/zenodo.24655557)
- Consumer adoptions: [swarm-routing/ARA#356](https://github.com/swarm-routing/ARA/pull/356), [swarm-routing/Termite#264](https://github.com/swarm-routing/Termite/pull/264), [swarm-routing/HOPNET#280](https://github.com/swarm-routing/HOPNET/pull/280), [swarm-routing/AntHocNet#1298](https://github.com/swarm-routing/AntHocNet/pull/1298)
- The deterministic functions: [`core/swarm-det-math.h`](../../core/swarm-det-math.h), [`core/swarm-selection.h`](../../core/swarm-selection.h)
