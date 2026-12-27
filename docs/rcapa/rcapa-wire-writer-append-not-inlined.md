# SWC-003: WireWriter::append is no longer inlined by GCC 13 at -O3, so encoding a frame costs 3 to 6 times more

## Summary

| | |
|---|---|
| ID | SWC-003 |
| RCAPA ticket | [swarm-routing/swarm-core#184](https://github.com/swarm-routing/swarm-core/issues/184): `[rcapa] SWC-003 WireWriter::append is no longer inlined since v2.2.1, so encoding a frame costs 3 to 6 times more with GCC 13 at -O3` |
| Status | open: the fix waits for a release |
| Releases | fails: v2.2.1, v2.3.0; last good: v2.2.0; introduced by commit `35db884` ([swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123), the fix of SWC-002) |
| Found | 2026-12-27, in AntHocNet's core speed history ([swarm-routing/AntHocNet#918](https://github.com/swarm-routing/AntHocNet/issues/918)) |
| Last checked | 2026-12-27 (AntHocNet's codec against v2.2.0, v2.3.0, `main` at `7920212` and the fix, on GCC 13.3, GCC 14.2 and Clang 18) |
| Impact | speed only: protocols that encode through a `WireWriter` and compile with GCC 13 at `-O3`. The bytes on the wire are the same, so no simulation result moves |
| Fixed in | the pull request that adds this document; release: none yet |

The fix of SWC-002 made `WireWriter::append` reserve room before it inserts.
That put a reallocation into a function called once per field, and GCC 13 at
`-O3` may then call the function instead of inlining it. The growth is now a
private function of its own.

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

The factor 3 is GCC 13 at `-O3` only. The container is shared: differences
under about 10 % are not findings.

## Root cause: five whys

1. **Why does an ant cost 3 times more to encode?** Every field is a function call. The compiled `codec::serialize` calls `WireWriter::append` out of line at 20 places with v2.2.1 and at none with v2.2.0 (`objdump` of `ant_message_codec.cpp.o`, GCC 13.3, `-O3`).
2. **Why is `append` not inlined?** Since `35db884` it holds the reallocation too: `out_.reserve(std::max(2 * out_.capacity(), out_.size() + n))` before the insert (`core/swarm-wire.h` at v2.2.1). With only that growth moved out of `append`, GCC 13 inlines it in every file measured.
3. **Why did `main` look repaired?** `b516905` ([swarm-routing/swarm-core#168](https://github.com/swarm-routing/swarm-core/pull/168), not released) made `WireFields::put` smaller, and AntHocNet's codec is inlined again (474 ns). It is not a fix: the choice depends on the rest of the file. On `main`, `BM_KiloEncodeReserved` takes 1,352 ns, and 346 ns once other encoders are added to the same source file, its own code unchanged.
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
| The growth moves to a private function, `WireWriter::grow`, called on an unlikely branch: the same condition, capacity and insert, so the same bytes and allocations. GCC 13 `-O3`: `BM_KiloEncodeReserved` 1,352 to 288 ns, `BM_FrameEncode/32` 685 to 389 ns. SWC-002's warnings stay away: Debug, Release, Release with `-fPIC` and RelWithDebInfo build without a warning on GCC 13.3, GCC 14.2 and Clang 18, and its reduced reproducer is clean at `-O3` | `core/swarm-wire.h` | done |
| Tried and not taken: `resize` and `memcpy` (Clang 18 much faster, GCC at `-O3` about 30 % slower; SWC-002 records that GCC 13 warns on it); forcing `append` or `grow` with compiler attributes (no clear gain over the plain function) | the ticket | recorded |
| A release that carries the fix, cut on the maintainer's request | | open |
| AntHocNet's `codec_encode_full_ant` on that release | [swarm-routing/AntHocNet#918](https://github.com/swarm-routing/AntHocNet/issues/918) | open |

## Preventive actions

| Action | Where | Status |
|--------|-------|--------|
| `bench (report-only)` in `core.yml` builds a pull request and its base with GCC 13 in Release, runs both interleaved on one runner, and warns above +15 %. It reports and never blocks: shared runners are noisy | `.github/workflows/core.yml` | done |
| `BM_AntEncode*`: an ant of 20 fields and 100 hops, left to the compiler's own inlining. With `append` as in v2.3.0 and the field writer before `b516905`, GCC 13 at `-O3` takes 1,649 ns, against 585 ns on `main` | `core/bench/swarm-core-bench.cc` | done |

## Timeline

| Date | Event |
|------|-------|
| 2026-12-01 | `35db884` fixes SWC-002 and introduces this; v2.2.1 ships it, then v2.3.0 (2026-12-03) |
| 2026-12-16 | AntHocNet's history records 845 ns |
| 2026-12-26 | `b516905` hides it for AntHocNet's codec on `main` |
| 2026-12-27 | reported, measured, ticket [swarm-routing/swarm-core#184](https://github.com/swarm-routing/swarm-core/issues/184) opened, fixed |

## Links

- RCAPA ticket: [swarm-routing/swarm-core#184](https://github.com/swarm-routing/swarm-core/issues/184)
- The change that caused it: [SWC-002](rcapa-o3-wire-writer-gcc-warnings.md), [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123)
- The code: [`core/swarm-wire.h`](../../core/swarm-wire.h), [`core/bench/swarm-core-bench.cc`](../../core/bench/swarm-core-bench.cc), [`.github/workflows/core.yml`](../../.github/workflows/core.yml)
