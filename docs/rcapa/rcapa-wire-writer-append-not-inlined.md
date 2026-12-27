# SWC-003: WireWriter::append is no longer inlined by GCC 13 at -O3, so encoding a frame costs 3 to 6 times more

## Summary

| | |
|---|---|
| ID | SWC-003 |
| RCAPA ticket | [swarm-routing/swarm-core#184](https://github.com/swarm-routing/swarm-core/issues/184): `[rcapa] SWC-003 WireWriter::append is no longer inlined since v2.2.1, so encoding a frame costs 3 to 6 times more with GCC 13 at -O3` |
| Status | open: the fix waits for a release |
| Releases | fails: v2.2.1, v2.3.0; last good: v2.2.0; introduced by commit `35db884` ([swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123), the fix of SWC-002) |
| Found | 2026-12-27, in AntHocNet's core speed history ([swarm-routing/AntHocNet#918](https://github.com/swarm-routing/AntHocNet/issues/918)) |
| Last checked | 2026-12-27 (six protocols' encoders against v2.2.0, v2.3.0, `main` at `b6bcf37` and the fix, on GCC 13.3, GCC 14.2 and Clang 18) |
| Impact | speed only: protocols that encode through a `WireWriter` and compile with GCC 13 at `-O3`. The bytes on the wire are the same, so no simulation result moves |
| Fixed in | in part [swarm-routing/swarm-core#185](https://github.com/swarm-routing/swarm-core/pull/185) (`b6bcf37`), completed by the pull request that adds the check `tools/checks/check-wire-inlined.sh`; release: none yet |

The fix of SWC-002 made `WireWriter::append` reserve room before it inserts.
That put a reallocation into a function called once per field, and GCC 13 at
`-O3` may then call the function instead of inlining it. The growth is now a
private function that is never inlined, and `append` always is. A first fix,
without those two attributes, repaired AntHocNet's codec only.

## Problem and detection

AntHocNet's `codec_encode_full_ant` (a forward ant with 100 hops, 1,241 bytes)
rose from 135 ns (2026-11-30, `39ba2aecca6d`) to 845 ns (2026-12-16,
`76972801b553`) in `results/core-bench/history.csv`, on the same CPU model
(Intel Xeon 6975P-C). Between the two its swarm-core pin went from v2.2.0 to
v2.3.0. No check in this repository reported it.

## Reproduction

AntHocNet's `core/` at `76972801b553`, unchanged, against each swarm-core tree:

```bash
cmake -S AntHocNet/core -B build -DCMAKE_CXX_COMPILER=g++-13 \
  -DCMAKE_BUILD_TYPE=Release -DSWARM_CORE_DIR=<swarm-core>/core
cmake --build build --target bench_core
build/bench_core --csv | grep codec_encode_full_ant
```

- Expected (v2.2.0): 427 and 418 ns in two runs, on an Intel Xeon at 2.80 GHz.
- Actual: v2.2.1 1,250 and 1,236 ns; v2.3.0 1,247 and 1,239 ns.
- v2.2.0 with only `core/swarm-wire.h` taken from v2.2.1: 1,243 ns. The room
  check in `append` is that file's one change.

The same `codec::serialize` in a small timing loop, in ns per ant (minimum of
five interleaved runs), in all four trees the same frame (FNV-1a
`cfb78e164c6990d1`):

| Compiler | v2.2.0 | v2.3.0 | `main` at `7920212` | the fix |
|----------|-------:|-------:|--------------------:|--------:|
| GCC 13.3 `-O2` | 1762 | 1855 | 1371 | 1300 |
| GCC 13.3 `-O3` | 415 | 1262 | 474 | 473 |
| GCC 14.2 `-O2` | 1794 | 1995 | 1322 | 1376 |
| GCC 14.2 `-O3` | 435 | 453 | 536 | 468 |
| Clang 18 `-O2` | 1526 | 2226 | 2123 | 1771 |
| Clang 18 `-O3` | 1752 | 1905 | 1908 | 1539 |

In this table "the fix" is the first one (`b6bcf37`). For this codec the
factor 3 is GCC 13 at `-O3` only. The container is shared: differences under
about 10 % are not findings.

Every other protocol encodes from a small function in a file of its own. There
the first fix did not help GCC 13, and it brought the slowdown to GCC 14, which
v2.3.0 did not have. In ns per encoded message at `-O3` (minimum of three to
five interleaved runs, the same bytes in every column; the last column pins
both functions):

| Encoder | Compiler | v2.2.0 | v2.3.0 | `main` at `b6bcf37` | the complete fix |
|---------|----------|-------:|-------:|--------------------:|-----------------:|
| ARA, ant | GCC 13.3 | 18.6 | 39.5 | 43.4 | 10.7 |
| ARA, ant | GCC 14.2 | 9.8 | 13.9 | 39.5 | 10.5 |
| HOPNET, ant of 30 hops | GCC 13.3 | 171 | 447 | 480 | 139 |
| HOPNET, ant of 30 hops | GCC 14.2 | 220 | 145 | 414 | 131 |
| Termite, packet header | GCC 13.3 | 20.6 | 45.6 | 53.3 | 12.8 |
| Termite, packet header | GCC 14.2 | 11.7 | 15.4 | 47.8 | 12.8 |
| POSANT, header | GCC 13.3 | 29.0 | 81.3 | 88.8 | 34.5 |
| POSANT, header | GCC 14.2 | 26.9 | 31.2 | 81.2 | 32.1 |
| BeeSensor, backward scout | GCC 13.3 | 150 | 149 | 146 | 132 |
| BeeSensor, backward scout | GCC 14.2 | 123 | 131 | 144 | 134 |

At `-O2`, and with Clang 18, the complete fix and `b6bcf37` are within about
10 % of each other. BeeAdHoc and Q-Swarm were not timed; their object files show
the same calls.

## Root cause: five whys

1. **Why does an ant cost 3 times more to encode?** Every field is a function call. The compiled `codec::serialize` calls `WireWriter::append` out of line at 20 places with v2.2.1 and at none with v2.2.0 (`objdump` of `ant_message_codec.cpp.o`, GCC 13.3, `-O3`).
2. **Why is `append` not inlined?** Since `35db884` it holds the reallocation too: `out_.reserve(std::max(2 * out_.capacity(), out_.size() + n))` before the insert (`core/swarm-wire.h` at v2.2.1). Moving it to a function of its own is not enough: `grow` has one caller, `append`, so GCC inlines it back. With `b6bcf37` the encoders of ARA, Termite, HOPNET, POSANT, BeeAdHoc and Q-Swarm still call `append` out of line, on GCC 13 and 14 (`objdump` of each protocol's object files). With `grow` never inlined and `append` always, no encoder does.
3. **Why did `main` look repaired, twice?** The first fix was tested on AntHocNet's codec and on this repository's benchmark file, and neither shows the remaining calls. No other protocol was compiled before it merged. Before that, `b516905` ([swarm-routing/swarm-core#168](https://github.com/swarm-routing/swarm-core/pull/168), not released) made `WireFields::put` smaller, and AntHocNet's codec is inlined again (474 ns). It is not a fix: the choice depends on the rest of the file. Before `b6bcf37`, `BM_KiloEncodeReserved` took 1,352 ns, and 346 ns once other encoders are added to the same source file, its own code unchanged.
4. **Why was the cost not seen in the change that caused it?** SWC-002's corrective action records that `BM_WireEncode` was not run, because the session could not download Google Benchmark ([SWC-002](rcapa-o3-wire-writer-gcc-warnings.md), "Corrective actions").
5. **Why did our checks let it into a release?** Nothing here ran the benchmarks. swarm-routing/swarm-adapter-ns3#172 added a CI job that compares a pull request's benchmarks with its base's. `core/` moved here with the script, `tools/bench/bench_compare.py`, but without the job: `core.yml` ran only the script's self-test (`.github/workflows/core.yml:71` at `7920212`).

## Diagrams

### Failing call chain

```mermaid
sequenceDiagram
    participant C as codec serialize
    participant F as WireFields put
    participant A as WireWriter append
    participant V as std vector
    C->>F: one field, inlined
    F->>A: a call per field with GCC 13 at O3
    A->>V: capacity check, then insert
    Note over A,V: reserve sits in append and almost never runs
```

### Components involved

```mermaid
classDiagram
    class WireFields {
        put()
    }
    class WireWriter {
        append(data, n)
        grow(n)
    }
    class std_vector {
        reserve()
        insert(end, first, last)
    }
    WireFields <|-- WireWriter
    WireWriter --> std_vector : grow reserves, append inserts
```

## Corrective actions

| Action | Where | Status |
|--------|-------|--------|
| The growth moves to a private function, `WireWriter::grow`, called on an unlikely branch: the same condition, capacity and insert, so the same bytes and allocations. GCC 13 `-O3`: `BM_KiloEncodeReserved` 1,352 to 288 ns, `BM_FrameEncode/32` 685 to 389 ns. SWC-002's warnings stay away: Debug, Release, Release with `-fPIC` and RelWithDebInfo build without a warning on GCC 13.3, GCC 14.2 and Clang 18, and its reduced reproducer is clean at `-O3` | `core/swarm-wire.h`, [swarm-routing/swarm-core#185](https://github.com/swarm-routing/swarm-core/pull/185) (`b6bcf37`) | done, not sufficient |
| `grow` is marked never inlined and `append` always inlined, for GCC and Clang; MSVC gets neither attribute. The same bytes, allocations and API. The warning builds above stay clean | `core/swarm-wire.h` | done |
| Tried and not taken: only `grow` never inlined. As fast for most encoders, but Termite's header takes 20 ns instead of 13 on GCC 13 and 14 at `-O3`; the code size is within 7 %, except BeeSensor's and AntHocNet's (up to 16 % smaller or 4 % larger with both) | [swarm-routing/swarm-core#187](https://github.com/swarm-routing/swarm-core/pull/187) | recorded |
| Tried and not taken: `resize` and `memcpy` (Clang 18 much faster, GCC at `-O3` about 30 % slower; SWC-002 records that GCC 13 warns on it) | the ticket | recorded |
| A release that carries the fix, cut on the maintainer's request | | open |
| AntHocNet's `codec_encode_full_ant` on that release | [swarm-routing/AntHocNet#918](https://github.com/swarm-routing/AntHocNet/issues/918) | open |

## Preventive actions

| Action | Where | Status |
|--------|-------|--------|
| Every compiler leg of `core.yml` compiles a protocol-sized encoder in a file of its own at `-O3` and fails when the object file refers to `WireWriter::append`. It fails on `b6bcf37` with GCC 13 and 14 | `tools/checks/check-wire-inlined.sh` | done |
| `bench (report-only)` in `core.yml` builds a pull request and its base with GCC 13 in Release, runs both interleaved on one runner, and warns above +15 %. It reports and never blocks: shared runners are noisy | `.github/workflows/core.yml` | done |
| `BM_SmallHeaderEncode`: eight fields through an encoder in a source file of its own. With `b6bcf37`'s header it takes 64 ns on GCC 13 and 46 ns on GCC 14, against 23 and 20 ns with the complete fix | `core/bench/small-encoder.cc` | done |
| `BM_AntEncode*`: an ant of 20 fields and 100 hops, left to the compiler's own inlining. With `append` as in v2.3.0 and the field writer before `b516905`, GCC 13 at `-O3` takes 1,649 ns, against 585 ns on `main` | `core/bench/swarm-core-bench.cc` | done |

## Timeline

| Date | Event |
|------|-------|
| 2026-12-01 | `35db884` fixes SWC-002 and introduces this; v2.2.1 ships it, then v2.3.0 (2026-12-03) |
| 2026-12-16 | AntHocNet's history records 845 ns |
| 2026-12-26 | `b516905` hides it for AntHocNet's codec on `main` |
| 2026-12-27 | reported, measured, ticket [swarm-routing/swarm-core#184](https://github.com/swarm-routing/swarm-core/issues/184) opened; [swarm-routing/swarm-core#185](https://github.com/swarm-routing/swarm-core/pull/185) merged (`b6bcf37`) |
| 2026-12-27 | every protocol's encoder compiled while preparing v2.4.0: the first fix covers AntHocNet only; both functions pinned |

## Links

- RCAPA ticket: [swarm-routing/swarm-core#184](https://github.com/swarm-routing/swarm-core/issues/184)
- The change that caused it: [SWC-002](rcapa-o3-wire-writer-gcc-warnings.md), [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123)
- The code: [`core/swarm-wire.h`](../../core/swarm-wire.h), [`core/bench/swarm-core-bench.cc`](../../core/bench/swarm-core-bench.cc), [`.github/workflows/core.yml`](../../.github/workflows/core.yml)
