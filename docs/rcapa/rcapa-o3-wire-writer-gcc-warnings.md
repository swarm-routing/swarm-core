# SWC-002: the tests fail to build at -O3 on GCC 13 and 14, from false-positive warnings on WireWriter's vector insert

## Summary

| | |
|---|---|
| ID | SWC-002 |
| RCAPA ticket | [swarm-routing/swarm-core#120](https://github.com/swarm-routing/swarm-core/issues/120): `[rcapa] SWC-002 swarm-core v2.2.0's own tests fail to build on GCC 13.3: -Werror=stringop-overflow in test/test-wire.cc` |
| Status | closed: fixed in v2.2.1 (DOI [10.5281/zenodo.24719564](https://doi.org/10.5281/zenodo.24719564)); the reproducer fails on v2.2.0 and passes on v2.2.1 on GCC 13.3 and 14.2, and the consumer that found it builds v2.2.1 with its tests on |
| Releases | fails: v2.0.0, v2.1.0, v2.1.1, v2.2.0 (GitHub release tarball, Zenodo concept DOI [10.5281/zenodo.24476619](https://doi.org/10.5281/zenodo.24476619), the vcpkg port `swarm-core`); last good: none, every release has the code, so there is no good release before `bf289ba` and the reproducer's passing side is the fix release, v2.2.1; introduced by commit `bf289ba` (swarm-routing/swarm-adapter-ns3#97, imported with `core/`'s history) |
| Found | 2026-11-30, by the worker writing BeeSensor's install guide ([swarm-routing/BeeSensor#53](https://github.com/swarm-routing/BeeSensor/issues/53), [swarm-routing/BeeSensor#84](https://github.com/swarm-routing/BeeSensor/pull/84)) |
| Last checked | 2026-12-02 (the v2.2.0 and v2.2.1 tarballs, Release with tests on, GCC 13.3 and 14.2); 2026-12-01 (all four earlier release tarballs, checked against their `SHA256SUMS`, rebuilt on GCC 13.3 in four build types; `main` and the fix on GCC 13.3, GCC 14.2 and Clang 18) |
| Impact | anyone who builds swarm-core on its own (`cmake -S core`, so tests and `-Werror` on) with `-DCMAKE_BUILD_TYPE=Release` on GCC 13 or 14: the build stops in the tests. Consumer code that writes through a `WireWriter` (or calls `writeEnvelope`) and compiles itself at `-O3` with `-Werror` hits the same warnings in its own files. Nothing compiled wrong: the warnings are false positives, the library built and the tests pass under ASan + UBSan. No published number moves |
| Fixed in | [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123) (`35db884`); release: v2.2.1 (tag commit `0cdb853`, 2026-12-01), DOI [10.5281/zenodo.24719564](https://doi.org/10.5281/zenodo.24719564) (read from Zenodo) |

`WireWriter::append` appends each field with `vector::insert`. At `-O3`, GCC
13 and 14 inline a whole frame's worth of these inserts into one function,
follow the vector's small capacities from one insert into the next, and warn
about a reallocation path that never runs. `-Werror` turns that into a
failed build, and CI never compiled at `-O3`, so every release shipped it.
`append` now makes room before it inserts, and every compiler leg of CI also
builds in Release.

## Problem and detection

A worker writing BeeSensor's install guide built the v2.2.0 release tarball on
its own, tests on (the default at top level) and with GCC 13.3, and the build
failed in `core/test/test-wire.cc` with `-Werror=stringop-overflow`. The guide
worked around it with `-DSWARM_CORE_TESTS=OFF`
([swarm-routing/BeeSensor#84](https://github.com/swarm-routing/BeeSensor/pull/84), `d487af0`).
swarm-core's own `core` check, with GCC 13, GCC 14 and Clang 18 legs, was green
on the same sources, so the ticket asked what differed: the compiler patch
level, the flags or the build type. The answer was the build type: the patch
level is the same (`13.3.0-6ubuntu2~24.04.1` on the runner and here), and the
failure needs `-O3`, which only `-DCMAKE_BUILD_TYPE=Release` gives.

## Reproduction

```bash
# each release's tarball, by REST, checked against its SHA256SUMS
for v in 2.0.0 2.1.0 2.1.1 2.2.0; do
  mkdir -p $v src-$v
  gh api repos/swarm-routing/swarm-core/releases/tags/v$v \
    --jq '.assets[] | select(.name=="SHA256SUMS" or (.name|endswith(".tar.gz"))) | "\(.id) \(.name)"' |
    while read -r id name; do
      gh api -H 'Accept: application/octet-stream' repos/swarm-routing/swarm-core/releases/assets/$id > $v/$name
    done
  (cd $v && sha256sum -c --ignore-missing SHA256SUMS)
  tar -xzf $v/swarm-core-$v.tar.gz -C src-$v
  for bt in Release RelWithDebInfo Debug; do
    CXX=g++-13 cmake -S src-$v/swarm-core/core -B b-$v-$bt -DCMAKE_BUILD_TYPE=$bt
    cmake --build b-$v-$bt -j && ctest --test-dir b-$v-$bt
  done
done
```

The same failure without our tests: a translation unit that includes only the
public header.

```bash
cat > r2.cc <<'EOF'
#include "swarm-wire.h"
#include <cstdint>
#include <vector>
using namespace swarm::core;
std::vector<std::uint8_t> encode(std::uint8_t a, bool flag, std::uint16_t b, std::uint32_t c) {
    std::vector<std::uint8_t> out;
    WireWriter w(out);
    w.version(0x2A);
    w.u8(a);
    w.boolean(flag);
    w.u16(b);
    w.u32(c);
    return out;
}
EOF
g++-13 -std=c++23 -O3 -Wall -Werror -I src-2.2.0/swarm-core/core -c r2.cc -o /dev/null  # fails
g++-13 -std=c++23 -O2 -Wall -Werror -I src-2.2.0/swarm-core/core -c r2.cc -o /dev/null  # clean
```

- Release / commit: v2.0.0 (`5fb7c180ea3a`), v2.1.0 (`392e84d98cef`), v2.1.1 (`11e100b91fc6`), v2.2.0 (`c54cbbcd97b8`), each from its release tarball (v2.2.0 `f71ca2fe95fa285e36525bca461d1f510b8b4307b39ec6b0c4a684fb77859431`, v2.1.1 `0fcd18874ff568c6ea3a23231b7c635e53aead017d4a609c1236399e0bffba3f`, both `OK` against `SHA256SUMS`), and `main` at `c0e0807`. Compilers: `g++-13 (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0` (apt `g++-13 13.3.0-6ubuntu2~24.04.1 amd64`, the one on `ubuntu-24.04` runners), `g++-14 (Ubuntu 14.2.0-4ubuntu2~24.04.1) 14.2.0`, Ubuntu clang 18; CMake 3.28.3; x86-64.
- Seed / run: none, a compile.
- Expected: every build type builds and passes, as Debug does.
- Actual, GCC 13.3: Release (`-O3 -DNDEBUG`, CMake's default for that build type) fails on every release and on `main`. Default (no build type), Debug, RelWithDebInfo (`-O2 -g`), MinSizeRel (`-Os`) and Release with `CMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG"` pass. The diagnostics are byte-identical between v2.1.1 and v2.2.0. The error, v2.2.0, paths from the tarball root:

```text
In static member function 'static constexpr _Up* std::__copy_move<_IsMove, true, std::random_access_iterator_tag>::__copy_m(_Tp*, _Tp*, _Up*) [with _Tp = const unsigned char; _Up = unsigned char; bool _IsMove = false]',
    [...]
    inlined from 'constexpr void std::vector<_Tp, _Alloc>::_M_range_insert(iterator, _ForwardIterator, _ForwardIterator, std::forward_iterator_tag) [with _ForwardIterator = const unsigned char*; _Tp = unsigned char; _Alloc = std::allocator<unsigned char>]' at /usr/include/c++/13/bits/vector.tcc:781:34,
    inlined from 'constexpr std::vector<_Tp, _Alloc>::iterator std::vector<_Tp, _Alloc>::insert(const_iterator, _InputIterator, _InputIterator) [with _InputIterator = const unsigned char*; <template-parameter-2-2> = void; _Tp = unsigned char; _Alloc = std::allocator<unsigned char>]' at /usr/include/c++/13/bits/stl_vector.h:1486:19,
    inlined from 'void swarm::core::WireWriter::append(const uint8_t*, std::size_t)' at src-2.2.0/swarm-core/core/test/../swarm-wire.h:76:20,
    inlined from 'void swarm::core::WireFields<Derived>::put(uint64_t, std::size_t) [with Derived = swarm::core::WireWriter]' at src-2.2.0/swarm-core/core/test/../swarm-wire.h:58:22,
    inlined from 'void swarm::core::WireFields<Derived>::u16(uint16_t) [with Derived = swarm::core::WireWriter]' at src-2.2.0/swarm-core/core/test/../swarm-wire.h:44:36,
    inlined from 'swarm::core::test::{anonymous}::Bytes swarm::core::test::{anonymous}::encode(const Sample&)' at src-2.2.0/swarm-core/core/test/test-wire.cc:50:10:
/usr/include/c++/13/bits/stl_algobase.h:437:30: error: writing 2 bytes into a region of size 1 [-Werror=stringop-overflow=]
  437 |             __builtin_memmove(__result, __first, sizeof(_Tp) * _Num);
      |             ~~~~~~~~~~~~~~~~~^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
[...]
    inlined from 'void swarm::core::WireWriter::append(const uint8_t*, std::size_t)' at src-2.2.0/swarm-core/core/test/../swarm-wire.h:76:20,
    inlined from 'void swarm::core::WireFields<Derived>::u8(uint8_t) [with Derived = swarm::core::WireWriter]' at src-2.2.0/swarm-core/core/test/../swarm-wire.h:42:44,
    inlined from 'void swarm::core::WireFields<Derived>::boolean(bool) [with Derived = swarm::core::WireWriter]' at src-2.2.0/swarm-core/core/test/../swarm-wire.h:43:30,
    inlined from 'swarm::core::test::{anonymous}::Bytes swarm::core::test::{anonymous}::encode(const Sample&)' at src-2.2.0/swarm-core/core/test/test-wire.cc:49:14:
/usr/include/c++/13/bits/new_allocator.h:151:55: note: at offset 3 into destination object of size 4 allocated by 'operator new'
cc1plus: all warnings being treated as errors
gmake[2]: *** [CMakeFiles/swarm_core_tests.dir/build.make:244: CMakeFiles/swarm_core_tests.dir/test/test-wire.cc.o] Error 1
```

- Actual, GCC 14.2, Release, `main`: the same stringop-overflow (`stl_algobase.h:452:30`), plus `'void operator delete(void*, std::size_t)' called on pointer '<unknown>' with nonzero offset [1, 9223372036854775807] [-Werror=free-nonheap-object]` inside `_M_range_insert`, inlined from `writeEnvelope` (`core/swarm-envelope.h:72`) through `test-envelope.cc:34`, and `potential null pointer dereference [-Werror=null-dereference]` at `core/test/test-envelope.cc:116`, `:125` and `:137`. RelWithDebInfo and MinSizeRel pass.
- Actual, Clang 18: every build type passes.
- Actual, the reduced TU: fails on g++-13 and g++-14 at `-O3`, clean at `-O2`. With v2.0.0's predecessor header, `swarm-wire.h` at `9173fcd`, it is clean at `-O3` on both.
- In CI: the preventive leg alone, run [46592653642](https://github.com/swarm-routing/swarm-core/actions/runs/46592653642), fails `core (gcc-13)` and `core (gcc-14)` in its Release step with the same diagnostics, and passes `core (clang-18)`.
- Verified against the failing release and the fix release (2026-12-02): no release before `bf289ba` is good (Releases above), so the reproducer runs on v2.2.0 (fails) and v2.2.1 (passes), each from its release tarball, checked `OK` against `SHA256SUMS` (v2.2.1 `48efafb6a335607716643386d37b5bbdc628211fd9abcd8010b31b1148ce87f9`), `-DCMAKE_BUILD_TYPE=Release -DSWARM_CORE_TESTS=ON`, CMake 3.28.3:

| Compiler | v2.2.0 (`c54cbbcd97b8`) | v2.2.1 (`0cdb853111fb`) |
|----------|-------------------------|-------------------------|
| `g++-13 (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0` | build fails: `-Werror=stringop-overflow` (`stl_algobase.h:437:30`, `test-wire.cc`) | builds clean; ctest `100% tests passed, 0 tests failed out of 1` |
| `g++-14 (Ubuntu 14.2.0-4ubuntu2~24.04.1) 14.2.0` | build fails: `-Werror=free-nonheap-object` (`writeEnvelope`), `-Werror=null-dereference` (`test-envelope.cc:116`, `:125`) | builds clean; ctest `100% tests passed, 0 tests failed out of 1` |

- Logged on the ticket: [verified on v2.2.0 and v2.2.1](https://github.com/swarm-routing/swarm-core/issues/120#issuecomment-7330610867), [release and consumer](https://github.com/swarm-routing/swarm-core/issues/120#issuecomment-7330612180), [reproduce](https://github.com/swarm-routing/swarm-core/issues/120#issuecomment-7303041823), [source](https://github.com/swarm-routing/swarm-core/issues/120#issuecomment-7303171116), [fix](https://github.com/swarm-routing/swarm-core/issues/120#issuecomment-7303255560).

## Root cause: five whys

1. **Why does the build fail?** A `-O3`-only warning is an error. `encode()` writes nine fields in a row through one `WireWriter` (evidence: `core/test/test-wire.cc:44-58` at v2.2.0 `c54cbbcd97b8`), and each field is `out_.insert(out_.end(), data, data + n)` (`core/swarm-wire.h:76` at v2.0.0 `5fb7c180ea3a` and v2.2.0 `c54cbbcd97b8`). A top-level `cmake -S core` adds `-Werror` to the strict warnings (`core/CMakeLists.txt:61` at v2.0.0; `:68`, `:71` at v2.2.0), so the warning raised inside `vector::_M_range_insert` stops the build (the error above).
2. **Why does GCC warn about code that is correct?** It is a false positive of GCC's object-size tracking at `-O3`. The vector grows 0, 1, 2, 4 bytes as the first fields go in. With every insert inlined into `encode()`, GCC carries those constant capacities into a later insert's reallocating branch and sizes a 2-byte copy against a 1-byte region ("at offset 3 into destination object of size 4"), on a path where the capacity check has already sent the copy elsewhere. Evidence that the writes are in bounds: the same test passes under ASan + UBSan on every compiler leg (`core.yml` "Build and test (ASan + UBSan)", green at `c0e0807`) and in Release on Clang 18. Evidence that it is the optimiser: GCC 13.3 and 14.2 warn at `-O3` only, never at `-O2`, `-Os` or `-O0` (Reproduction). No GCC bug number is cited: GCC's Bugzilla could not be read from the session that investigated (a bot-protection page, and the REST API not permitted). So this is shown by the evidence above, not by an upstream report.
3. **Why does `append` use a range insert?** `bf289ba` (2026-11-13, swarm-routing/swarm-adapter-ns3#97, "a non-allocating wire path") made every field one `append(data, n)` call instead of a `push_back` per byte, for speed. The first version of the header, `9173fcd` (swarm-routing/swarm-adapter-ns3#27), used `out_.push_back(v)` (`core/swarm-wire.h:41`, `:56` at `9173fcd`), and the reduced TU is clean with it at `-O3` on both GCCs. `git tag --contains bf289ba`: v2.0.0, v2.1.0, v2.1.1, v2.2.0.
4. **Why was the GCC 13 leg green?** Same compiler build, different optimisation level. Every build CI made was Debug: the compiler legs' "Build and test (debug, strict warnings)" and ASan + UBSan steps pass `-DCMAKE_BUILD_TYPE=Debug` (`.github/workflows/core.yml:66`, `:72` at v2.0.0; `:116`, `:124` at v2.2.0), and so does the fuzz job (`:179` at v2.2.0). `tools/checks/check-core-consumer.sh`, the check that builds the release tarball as a consumer would, sets no build type and turns the tests off (`:93`), and its by-URL consumer (`:133`) fetches the tarball with FetchContent, so it is a subproject, which gets no `-Werror` (both lines the same at v2.0.0 and v2.2.0).
5. **Why did our checks let it into a release?** The matrix was chosen along compilers (GCC 13 and 14 as in the ns3-dev images, Clang 18) and sanitizers, not along build types (evidence: `core.yml`'s header comment at v2.2.0, "each with the strict warnings as errors, then under ASan + UBSan"). The way BeeSensor's guide consumes swarm-core, a standalone Release build of the tarball with its tests, was not among the uses `check-core-consumer.sh` tests (subproject, installed package, tarball by URL; its header at v2.2.0). So no check compiled anything at `-O3`, where GCC's late warnings appear.

## Diagrams

### Failing call chain

```mermaid
sequenceDiagram
    participant T as encode in test-wire.cc
    participant F as WireFields
    participant W as WireWriter append
    participant V as vector range insert
    participant G as GCC at O3
    T->>F: version, u8, boolean, u16, ...
    F->>W: append(bytes, n) per field
    W->>V: insert at end, n bytes
    V-->>W: grows 0, 1, 2, 4
    G->>V: inlines every insert, carries the capacities
    G-->>T: stringop-overflow on a branch that never runs
    Note over T,G: Werror turns the warning into a failed build
```

### Components involved

```mermaid
classDiagram
    class WireFields {
        version()
        u8()
        boolean()
        u16()
        u32()
        u64()
        put()
    }
    class WireWriter {
        reserve(bytes)
        append(data, n)
    }
    class writeEnvelope {
        reserve then five appends
    }
    class std_vector {
        insert(end, first, last)
        reserve()
    }
    WireFields <|-- WireWriter
    writeEnvelope --> WireWriter
    WireWriter --> std_vector : room first, then insert
```

## Corrective actions

| Action | Where | Status |
|--------|-------|--------|
| `WireWriter::append` makes room first, `reserve(max(2 * capacity, size + n))` (the growth `insert` itself uses), then inserts. The insert never reallocates, so GCC no longer follows earlier capacities into a reallocating copy. Bytes written, the growth and `reserve()`'s one-allocation contract are unchanged. The cost is one capacity comparison per field; `BM_WireEncode` (`core/bench/`) was not run, because the session could not download Google Benchmark (HTTP 403). This fixes consumer code as well as our tests. No pragma: a suppression needs a cited GCC bug, and none could be read | `core/swarm-wire.h`, [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123) (`46fd302`, squashed as `35db884`) | done |
| `TestEnvelopeFailsClosed` spells out its reference frame (`01 53 01 00 04 10 20`) and checks `wrap()` against it. Its mutated copies then start from a vector GCC 14 knows is non-empty (the null-dereference warnings), and the exact frame is now pinned | `core/test/test-envelope.cc`, [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123) | done |
| Tried and not taken: `resize` + `memcpy`/`copy_n` in `append` (GCC 13 at `-O3` then reports array-bounds and stringop-overflow on `resize`'s memset); `[[gnu::noinline]]` on `append` (a call per field, and the envelope test still fails); a `reserve` in the test only (GCC 14 still fails inside `writeEnvelope`, and consumer code keeps the defect) | [fix step](https://github.com/swarm-routing/swarm-core/issues/120#issuecomment-7303255560) | recorded |
| A release that carries the fix (a patch, `core/` source only), cut on the maintainer's request | v2.2.1 (tag commit `0cdb853`), DOI [10.5281/zenodo.24719564](https://doi.org/10.5281/zenodo.24719564) | done |
| The consumer that found it builds swarm-core with its tests on, on that release, and drops `-DSWARM_CORE_TESTS=OFF` from its guide | [swarm-routing/BeeSensor#86](https://github.com/swarm-routing/BeeSensor/issues/86) ([evidence](https://github.com/swarm-routing/BeeSensor/issues/86#issuecomment-7330465169): the v2.2.1 tarball, SHA256 `OK`, Release, tests on, GCC 13.3.0 and 14.2.0: build exit 0, 0 warnings, ctest 100% passed; BeeSensor's `core/` green against the installed package), [swarm-routing/BeeSensor#87](https://github.com/swarm-routing/BeeSensor/pull/87) (`9585dfa`, 15 checks passed) | done |

## Preventive actions

| Action | Where | Status |
|--------|-------|--------|
| Each compiler leg of `core.yml` (`core (gcc-13)`, `core (gcc-14)`, `core (clang-18)`, all under the required `core`) also builds and tests `-DCMAKE_BUILD_TYPE=Release`, the `-O3` a consumer gets from the tarball with tests and `-Werror` on. Red on GCC 13 and 14 before the fix ([run 46592653642](https://github.com/swarm-routing/swarm-core/actions/runs/46592653642)), green with it | `.github/workflows/core.yml`, [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123) (`448470c`) | done |

## Timeline

| Date | Event |
|------|-------|
| 2026-11-09 | `9173fcd` adds `core/swarm-wire.h` with a `push_back` per byte (swarm-routing/swarm-adapter-ns3#27) |
| 2026-11-13 | `bf289ba` makes `append` a range insert (swarm-routing/swarm-adapter-ns3#97) |
| 2026-11-23 | v2.0.0, the first release from this repository, ships it; v2.1.0 (2026-11-25), v2.1.1 and v2.2.0 (2026-11-29) too |
| 2026-11-30 | found while writing BeeSensor's install guide ([swarm-routing/BeeSensor#84](https://github.com/swarm-routing/BeeSensor/pull/84), worked around with `-DSWARM_CORE_TESTS=OFF`); RCAPA ticket [swarm-routing/swarm-core#120](https://github.com/swarm-routing/swarm-core/issues/120) opened |
| 2026-12-01 | maintainer decision: start the RCAPA now ([comment](https://github.com/swarm-routing/swarm-core/issues/120#issuecomment-7302863022)); reproduced on every release, root cause and fix logged on the ticket |
| 2026-12-01 | [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123): the Release leg (red on GCC 13 and 14 alone), then the fix; merged as `35db884` |
| 2026-12-01 | v2.2.1 released with the fix (`0cdb853`), DOI [10.5281/zenodo.24719564](https://doi.org/10.5281/zenodo.24719564) |
| 2026-12-02 | BeeSensor builds v2.2.1 with its tests on, GCC 13.3 and 14.2 ([swarm-routing/BeeSensor#86](https://github.com/swarm-routing/BeeSensor/issues/86)); its guide drops `-DSWARM_CORE_TESTS=OFF` ([swarm-routing/BeeSensor#87](https://github.com/swarm-routing/BeeSensor/pull/87), `9585dfa`) |
| 2026-12-02 | reproducer verified: fails on v2.2.0, passes on v2.2.1, GCC 13.3 and 14.2; ticket closed |

## Links

- RCAPA ticket: [swarm-routing/swarm-core#120](https://github.com/swarm-routing/swarm-core/issues/120)
- Finding: [swarm-routing/BeeSensor#53](https://github.com/swarm-routing/BeeSensor/issues/53), [swarm-routing/BeeSensor#84](https://github.com/swarm-routing/BeeSensor/pull/84)
- Release: v2.2.1, DOI [10.5281/zenodo.24719564](https://doi.org/10.5281/zenodo.24719564); consumer: [swarm-routing/BeeSensor#86](https://github.com/swarm-routing/BeeSensor/issues/86), [swarm-routing/BeeSensor#87](https://github.com/swarm-routing/BeeSensor/pull/87)
- Corrective and preventive action: [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123), the red run [46592653642](https://github.com/swarm-routing/swarm-core/actions/runs/46592653642)
- The code: [`core/swarm-wire.h`](../../core/swarm-wire.h), [`core/test/test-envelope.cc`](../../core/test/test-envelope.cc), [`.github/workflows/core.yml`](../../.github/workflows/core.yml)
