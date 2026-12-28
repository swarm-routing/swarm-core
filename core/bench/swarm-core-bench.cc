// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Microbenchmarks of the per-packet primitives (#45, #46, swarm-routing/.github#32):
// the pheromone table's add, entries and row, roulette next-hop selection at
// 4, 16 and 64 neighbours, evaporation of a 64 x 16 table, and encoding and
// decoding a 41-byte header with the wire helpers; the hot paths the
// protocols' ports measured by hand (#170, swarm-routing/AntHocNet#1019): a full
// frame (the header and an 8- or 32-hop visited path) encoded and decoded,
// evaporate() with a retain factor per destination and an ages filter, the
// bare roulette draw, and DedupHistory::seen(); and an ant of 20 fields and 100
// hops through each writer (swarm-routing/swarm-core#184). CI runs the PR head
// and its base on one runner and reports the deltas
// (tools/bench/bench_compare.py). Dev-only: built with -DSWARM_CORE_BENCH=ON,
// linked against Google Benchmark (Apache-2.0, fetched at a pinned commit at
// configure time, never shipped). Run:
//
//   cmake -S core -B build/bench -DCMAKE_BUILD_TYPE=Release -DSWARM_CORE_BENCH=ON
//   cmake --build build/bench --target swarm_core_bench
//   build/bench/swarm_core_bench --benchmark_repetitions=5 --benchmark_report_aggregates_only
#include "../swarm-dedup-history.h"
#include "../swarm-pheromone-table.h"
#include "../swarm-selection.h"
#include "../swarm-visited-path.h"
#include "../swarm-wire.h"
#include "../test/swarm-core-check.h"
#include "small-encoder.h"

#include <benchmark/benchmark.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

using swarm::core::NodeAddress;
using swarm::core::PheromoneTable;
using swarm::core::WeightedHop;

/// `dests` destinations x `neighbors` neighbours, every value positive.
PheromoneTable filled(int dests, int neighbors) {
    PheromoneTable t(static_cast<std::size_t>(dests * neighbors));
    for (NodeAddress d = 0; d < dests; ++d) {
        for (NodeAddress n = 0; n < neighbors; ++n)
            t.set(d + 1000, n, 0.1 + 0.01 * ((d * 7 + n * 3) % 50));
    }
    return t;
}

// A deposit on an existing entry, cycling over a 64 x 16 table.
void BM_Add(benchmark::State& state) {
    PheromoneTable t = filled(64, 16);
    NodeAddress i = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(t.add(1000 + (i & 63), (i >> 6) & 15, 1e-9));
        ++i;
    }
}
BENCHMARK(BM_Add);

// The allocating call every protocol uses today.
void BM_SelectNextHop(benchmark::State& state) {
    const int n = static_cast<int>(state.range(0));
    const PheromoneTable t = filled(1, n);
    swarm::core::test::SeededRng rng(1);
    for (auto _ : state)
        benchmark::DoNotOptimize(swarm::core::selectNextHop(t, 1000, 2.0, rng, 3));
}
BENCHMARK(BM_SelectNextHop)->Arg(4)->Arg(16)->Arg(64);

// The same selection with the caller's scratch buffer (#45).
void BM_SelectNextHopScratch(benchmark::State& state) {
    const int n = static_cast<int>(state.range(0));
    const PheromoneTable t = filled(1, n);
    swarm::core::test::SeededRng rng(1);
    std::vector<WeightedHop> scratch;
    for (auto _ : state)
        benchmark::DoNotOptimize(swarm::core::selectNextHop(t, 1000, 2.0, rng, scratch, 3));
}
BENCHMARK(BM_SelectNextHopScratch)->Arg(4)->Arg(16)->Arg(64);

// A full sweep of a 64 x 16 table. retain = 1 keeps the values (and the table)
// unchanged across iterations, so every iteration does the same work: it
// multiplies and compares every entry and removes none.
void BM_Evaporate(benchmark::State& state) {
    PheromoneTable t = filled(64, 16);
    // Read through a volatile so the compiler cannot fold retain = 1 away.
    // (DoNotOptimize on a double lvalue is not used here: with GCC it can
    // clobber the value.)
    volatile double one = 1.0;
    const double retain = one;
    for (auto _ : state)
        benchmark::DoNotOptimize(t.evaporate(retain, 1e-6));
    if (t.size() != 64 * 16) state.SkipWithError("the table lost entries: not a fixed workload");
}
BENCHMARK(BM_Evaporate);

// #170: AntHocNet's ageing on the same 64 x 16 table: a retain factor per
// destination and an ages(dest, neighbour) filter that keeps one link in four
// unaged (a neighbour that is no longer current). retain = 1, as above, so the
// workload stays fixed.
void BM_EvaporateAges(benchmark::State& state) {
    PheromoneTable t = filled(64, 16);
    volatile double one = 1.0;
    const double retain = one;
    const auto retainFor = [retain](NodeAddress) { return retain; };
    const auto ages = [](NodeAddress, NodeAddress n) { return (n & 3) != 0; };
    for (auto _ : state)
        benchmark::DoNotOptimize(t.evaporate(retainFor, 1e-6, ages));
    if (t.size() != 64 * 16) state.SkipWithError("the table lost entries: not a fixed workload");
}
BENCHMARK(BM_EvaporateAges);

// #170: the bare roulette draw over 4, 16 and 64 weighted candidates, without
// the table lookup selectNextHop adds.
void BM_RouletteSelect(benchmark::State& state) {
    const int n = static_cast<int>(state.range(0));
    std::vector<WeightedHop> hops;
    for (NodeAddress i = 0; i < n; ++i)
        hops.push_back({i, 0.1 + 0.01 * ((i * 7) % 50)});
    swarm::core::test::SeededRng rng(1);
    for (auto _ : state)
        benchmark::DoNotOptimize(swarm::core::rouletteSelect(hops, rng));
}
BENCHMARK(BM_RouletteSelect)->Arg(4)->Arg(16)->Arg(64);

// #170: a duplicate check on a full 1024-entry history, alternating a pair it
// holds and one it does not (a flood's copies and its first sighting).
void BM_DedupSeen(benchmark::State& state) {
    swarm::core::DedupHistory h(1024);
    for (std::uint32_t s = 0; s < 1024; ++s)
        h.record(static_cast<NodeAddress>(s & 31), s);
    std::uint32_t i = 0;
    for (auto _ : state) {
        const std::uint32_t s = (i * 37) & 2047;  // below 1024: held; above: not
        benchmark::DoNotOptimize(h.seen(static_cast<NodeAddress>(s & 31), s));
        ++i;
    }
}
BENCHMARK(BM_DedupSeen);

// A copy of one 16-neighbour row out of a 64 x 16 table.
void BM_Entries(benchmark::State& state) {
    const PheromoneTable t = filled(64, 16);
    NodeAddress i = 0;
    for (auto _ : state) {
        auto e = t.entries(1000 + (i++ & 63));
        benchmark::DoNotOptimize(e.data());
    }
}
BENCHMARK(BM_Entries);

// The same row as a view (#45).
void BM_Row(benchmark::State& state) {
    const PheromoneTable t = filled(64, 16);
    NodeAddress i = 0;
    for (auto _ : state) {
        auto r = t.row(1000 + (i++ & 63));
        benchmark::DoNotOptimize(r.data());
    }
}
BENCHMARK(BM_Row);

// A 41-byte header (version, two addresses, a sequence number, a time, a hop
// count, a flag, a cost), as a protocol's control header writes it.
template <typename W>
[[gnu::always_inline]] inline void WriteHeaderFields(W& w, std::uint32_t seq) {
    w.version(1);
    w.i32(0x0A000001);
    w.i32(0x0A000002);
    w.u32(seq);
    w.f64(12.5);
    w.u16(3);
    w.boolean(true);
    w.f64(0.75);
    w.u64(0x1122334455667788ull);
    w.u8(9);
}

template <typename W> void WriteHeader(W& w, std::uint32_t seq) {
    WriteHeaderFields(w, seq);
}

// Into a fresh vector each time: what every protocol's header does today.
void BM_WireEncode(benchmark::State& state) {
    std::uint32_t seq = 0;
    for (auto _ : state) {
        std::vector<std::uint8_t> bytes;
        swarm::core::WireWriter w(bytes);
        WriteHeader(w, ++seq);
        benchmark::DoNotOptimize(bytes.data());
    }
}
BENCHMARK(BM_WireEncode);

// BEGIN-NEW-WIRE (#46: not in the writer before it)
void BM_WireEncodeReserved(benchmark::State& state) {
    std::uint32_t seq = 0;
    for (auto _ : state) {
        std::vector<std::uint8_t> bytes;
        swarm::core::WireWriter w(bytes);
        w.reserve(41);
        WriteHeader(w, ++seq);
        benchmark::DoNotOptimize(bytes.data());
    }
}
BENCHMARK(BM_WireEncodeReserved);

void BM_WireEncodeFixed(benchmark::State& state) {
    std::uint32_t seq = 0;
    for (auto _ : state) {
        swarm::core::FixedWireWriter<41> w;
        WriteHeader(w, ++seq);
        if (!w.ok()) {
            state.SkipWithError("the header did not fit");
            break;
        }
        benchmark::DoNotOptimize(w.bytes().data());
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_WireEncodeFixed);
// END-NEW-WIRE

void BM_WireDecode(benchmark::State& state) {
    std::vector<std::uint8_t> bytes;
    swarm::core::WireWriter w(bytes);
    WriteHeader(w, 7);
    for (auto _ : state) {
        swarm::core::WireReader r(bytes);
        r.expectVersion(1);
        std::uint64_t acc =
            static_cast<std::uint32_t>(r.i32()) + static_cast<std::uint32_t>(r.i32());
        acc += r.u32();
        acc += std::bit_cast<std::uint64_t>(r.f64());
        acc += r.u16();
        acc += r.boolean() ? 1 : 0;
        acc += std::bit_cast<std::uint64_t>(r.f64());
        acc += r.u64() + r.u8();
        benchmark::DoNotOptimize(acc);
        benchmark::DoNotOptimize(r.atEnd());
    }
}
BENCHMARK(BM_WireDecode);

// swarm-routing/swarm-adapter-ns3#157: a 1,025-byte frame of 250 fields (25 of
// the header above) into a fresh vector sized once: by a raw cursor (the
// floor), by SpanWireWriter and by a reserved WireWriter; then read back.
// The fields are inlined into every encoder alike: left to itself, GCC inlines
// them for the raw cursor only, and a writer passed by reference to a call
// reloads its cursor after every field (a byte store may alias it).
constexpr std::size_t kKiloHeaders = 25;
constexpr std::size_t kKiloBytes = kKiloHeaders * 41;

/// A little-endian host's unchecked cursor: what the other writers cost more than.
class RawCursor : public swarm::core::WireFields<RawCursor> {
public:
    explicit RawCursor(std::uint8_t* out) : cur_(out) {}
    void append(const std::uint8_t* data, std::size_t n) {
        std::memcpy(cur_, data, n);
        cur_ += n;
    }

private:
    std::uint8_t* cur_;
};

template <typename W> [[gnu::always_inline]] inline void WriteKilo(W& w, std::uint32_t seq) {
    for (std::size_t i = 0; i < kKiloHeaders; ++i)
        WriteHeaderFields(w, seq + static_cast<std::uint32_t>(i));
}

void BM_KiloEncodeRaw(benchmark::State& state) {
    std::uint32_t seq = 0;
    for (auto _ : state) {
        std::vector<std::uint8_t> bytes(kKiloBytes);
        RawCursor w(bytes.data());
        WriteKilo(w, ++seq);
        benchmark::DoNotOptimize(bytes.data());
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_KiloEncodeRaw);

void BM_KiloEncodeSpan(benchmark::State& state) {
    std::uint32_t seq = 0;
    for (auto _ : state) {
        std::vector<std::uint8_t> bytes(kKiloBytes);
        swarm::core::SpanWireWriter w(bytes);
        WriteKilo(w, ++seq);
        if (!w.ok()) {
            state.SkipWithError("the frame did not fit");
            break;
        }
        benchmark::DoNotOptimize(bytes.data());
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_KiloEncodeSpan);

void BM_KiloEncodeReserved(benchmark::State& state) {
    std::uint32_t seq = 0;
    for (auto _ : state) {
        std::vector<std::uint8_t> bytes;
        swarm::core::WireWriter w(bytes);
        w.reserve(kKiloBytes);
        WriteKilo(w, ++seq);
        benchmark::DoNotOptimize(bytes.data());
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_KiloEncodeReserved);

void BM_KiloDecode(benchmark::State& state) {
    std::vector<std::uint8_t> bytes(kKiloBytes);
    swarm::core::SpanWireWriter w(bytes);
    WriteKilo(w, 7);
    bool ok = w.ok();
    for (auto _ : state) {
        swarm::core::WireReader r(bytes);
        std::uint64_t acc = 0;
        for (std::size_t i = 0; i < kKiloHeaders; ++i) {
            r.expectVersion(1);
            acc += static_cast<std::uint32_t>(r.i32()) + static_cast<std::uint32_t>(r.i32());
            acc += r.u32();
            acc += std::bit_cast<std::uint64_t>(r.f64());
            acc += r.u16();
            acc += r.boolean() ? 1 : 0;
            acc += std::bit_cast<std::uint64_t>(r.f64());
            acc += r.u64() + r.u8();
        }
        ok = ok && r.atEnd();
        benchmark::DoNotOptimize(acc);
    }
    if (!ok) state.SkipWithError("the frame did not decode");
}
BENCHMARK(BM_KiloDecode);

// #170: a full frame as a protocol's ant carries it: the 41-byte header, then
// a visited path of 8 or 32 hops (u16 count, i32 node + f64 time per hop),
// into a fresh vector, and decoded back into a path of capacity 64.
swarm::core::VisitedPath FramePath(int hops) {
    swarm::core::VisitedPath path(64);
    for (NodeAddress n = 0; n < hops; ++n)
        path.push(0x0A000000 + n, 0.25 * n);
    return path;
}

void BM_FrameEncode(benchmark::State& state) {
    const swarm::core::VisitedPath path = FramePath(static_cast<int>(state.range(0)));
    std::uint32_t seq = 0;
    for (auto _ : state) {
        std::vector<std::uint8_t> bytes;
        swarm::core::WireWriter w(bytes);
        WriteHeader(w, ++seq);
        path.write(w);
        benchmark::DoNotOptimize(bytes.data());
    }
}
BENCHMARK(BM_FrameEncode)->Arg(8)->Arg(32);

void BM_FrameDecode(benchmark::State& state) {
    const swarm::core::VisitedPath path = FramePath(static_cast<int>(state.range(0)));
    std::vector<std::uint8_t> bytes;
    swarm::core::WireWriter w(bytes);
    WriteHeader(w, 7);
    path.write(w);
    swarm::core::VisitedPath out(64);
    for (auto _ : state) {
        swarm::core::WireReader r(bytes);
        r.expectVersion(1);
        std::uint64_t acc =
            static_cast<std::uint32_t>(r.i32()) + static_cast<std::uint32_t>(r.i32());
        acc += r.u32();
        acc += std::bit_cast<std::uint64_t>(r.f64());
        acc += r.u16();
        acc += r.boolean() ? 1 : 0;
        acc += std::bit_cast<std::uint64_t>(r.f64());
        acc += r.u64() + r.u8();
        bool ok = swarm::core::VisitedPath::read(r, out);
        benchmark::DoNotOptimize(acc);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(r.atEnd());
    }
    if (out.size() != static_cast<std::size_t>(state.range(0)))
        state.SkipWithError("the frame did not decode");
}
BENCHMARK(BM_FrameDecode)->Arg(8)->Arg(32);

// SWC-003 (swarm-routing/swarm-core#184): an AntHocNet forward ant, a header of
// 20 fields and a visited path of 100 hops (1,291 bytes), encoded as its codec
// does: one function with a call per field, left to the compiler's own inlining.
// That inlining is what is measured, so nothing here is always_inline. Each
// writer fills a buffer it keeps (Reserved, Insert, Fixed) or a fresh vector.
constexpr std::size_t kAntHops = 100;
constexpr std::size_t kAntBytes = 85 + 3 * 2 + kAntHops * 12;

struct AntHop {
    NodeAddress node;
    double time;
};

std::vector<AntHop> AntPath() {
    std::vector<AntHop> path;
    for (std::size_t i = 0; i < kAntHops; ++i)
        path.push_back({static_cast<NodeAddress>(i), 0.25 * static_cast<double>(i)});
    return path;
}

/// WireWriter before SWC-002 (v2.2.0): the plain insert.
class InsertWriter : public swarm::core::WireFields<InsertWriter> {
public:
    explicit InsertWriter(std::vector<std::uint8_t>& out) : out_(out) {}
    void append(const std::uint8_t* data, std::size_t n) {
        out_.insert(out_.end(), data, data + n);
    }

private:
    std::vector<std::uint8_t>& out_;
};

/// The three sections AntHocNet's ant has: here only the first holds entries.
struct Ant {
    std::vector<AntHop> visited = AntPath();
    std::vector<AntHop> history;
    std::vector<AntHop> adverts;
};

template <typename W> void WriteAnt(W& w, const Ant& ant, std::uint32_t seq) {
    w.version(1);
    w.u8(2);
    w.u8(1);
    w.i32(0x0A000001);
    w.i32(0x0A000002);
    w.u32(seq);
    w.f64(12.5);
    w.f64(0.25);
    w.i32(3);
    w.u16(7);
    w.boolean(true);
    w.f64(0.75);
    w.u64(0x1122334455667788ull);
    w.u8(9);
    w.u32(seq + 1);
    w.f64(1.5);
    w.f64(2.5);
    w.i32(-1);
    w.u16(5);
    w.f32(0.5F);
    w.u16(static_cast<std::uint16_t>(ant.visited.size()));
    for (const AntHop& h : ant.visited) {
        w.i32(h.node);
        w.f64(h.time);
    }
    w.u16(static_cast<std::uint16_t>(ant.history.size()));
    for (const AntHop& h : ant.history) {
        w.i32(h.node);
        w.f64(h.time);
    }
    w.u16(static_cast<std::uint16_t>(ant.adverts.size()));
    for (const AntHop& h : ant.adverts) {
        w.i32(h.node);
        w.f64(h.time);
    }
}

[[gnu::noinline]] void EncodeAntReserved(const Ant& ant, std::uint32_t seq,
                                         std::vector<std::uint8_t>& out) {
    out.clear();
    swarm::core::WireWriter w(out);
    w.reserve(kAntBytes);
    WriteAnt(w, ant, seq);
}

[[gnu::noinline]] void EncodeAntInsert(const Ant& ant, std::uint32_t seq,
                                       std::vector<std::uint8_t>& out) {
    out.clear();
    out.reserve(kAntBytes);
    InsertWriter w(out);
    WriteAnt(w, ant, seq);
}

[[gnu::noinline]] void EncodeAntGrowing(const Ant& ant, std::uint32_t seq,
                                        std::vector<std::uint8_t>& out) {
    swarm::core::WireWriter w(out);
    WriteAnt(w, ant, seq);
}

void BM_AntEncodeReserved(benchmark::State& state) {
    const Ant ant;
    std::vector<std::uint8_t> bytes;
    std::uint32_t seq = 0;
    for (auto _ : state) {
        EncodeAntReserved(ant, ++seq, bytes);
        benchmark::DoNotOptimize(bytes.data());
        benchmark::ClobberMemory();
    }
    if (bytes.size() != kAntBytes) state.SkipWithError("not the ant's size");
}
BENCHMARK(BM_AntEncodeReserved);

void BM_AntEncodeInsert(benchmark::State& state) {
    const Ant ant;
    std::vector<std::uint8_t> bytes;
    std::uint32_t seq = 0;
    for (auto _ : state) {
        EncodeAntInsert(ant, ++seq, bytes);
        benchmark::DoNotOptimize(bytes.data());
        benchmark::ClobberMemory();
    }
    if (bytes.size() != kAntBytes) state.SkipWithError("not the ant's size");
}
BENCHMARK(BM_AntEncodeInsert);

void BM_AntEncodeGrowing(benchmark::State& state) {
    const Ant ant;
    std::uint32_t seq = 0;
    for (auto _ : state) {
        std::vector<std::uint8_t> bytes;
        EncodeAntGrowing(ant, ++seq, bytes);
        benchmark::DoNotOptimize(bytes.data());
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_AntEncodeGrowing);

void BM_AntEncodeFixed(benchmark::State& state) {
    const Ant ant;
    std::uint32_t seq = 0;
    for (auto _ : state) {
        swarm::core::FixedWireWriter<kAntBytes> w;
        WriteAnt(w, ant, ++seq);
        if (!w.ok()) {
            state.SkipWithError("the ant did not fit");
            break;
        }
        benchmark::DoNotOptimize(w.bytes().data());
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_AntEncodeFixed);

// SWC-003: a small header through an encoder in a source file of its own
// (small-encoder.cc), into a buffer the caller keeps.
void BM_SmallHeaderEncode(benchmark::State& state) {
    SmallHeader header;
    std::vector<std::uint8_t> bytes;
    for (auto _ : state) {
        ++header.sequence;
        bytes.clear();
        encodeSmallHeader(header, bytes);
        benchmark::DoNotOptimize(bytes.data());
        benchmark::ClobberMemory();
    }
    if (bytes.size() != kSmallHeaderBytes) state.SkipWithError("not the header's size");
}
BENCHMARK(BM_SmallHeaderEncode);

}  // namespace

BENCHMARK_MAIN();
