# Configuration

Every parameter of swarm-core: its default, its unit, where the default comes
from and how to change it. For someone reproducing a result or tuning a
scenario. swarm-core is a library: it has no ns-3 attributes, command-line
flags or environment variables. A parameter is a constructor argument, a
field of a parameter struct, or a CMake option, and each protocol that builds
on it decides which of these it exposes to its users.

## How to set a parameter

```cpp
swarm::core::EnergyMetric energy(0.05);              // constructor argument
swarm::core::FuzzyMetricParams p;  p.delayHigh = 6.0;  // field of a parameter struct
swarm::core::FuzzyMetric fuzzy(p);
swarm::core::PheromoneTable table(1024);             // capacity: no default, always given
```

```bash
cmake -S core -B build/core -DSWARM_CORE_SANITIZE=ON   # a CMake option
```

A value outside its range reads as the default or is clamped, as the Range
column says; none of these constructors throws.

## Primitives

| Name | Type | Default | Unit | Range | Source | Set by |
|---|---|---|---|---|---|---|
| `capacity` of `PheromoneTable` ([`core/swarm-pheromone-table.h`](../core/swarm-pheromone-table.h)) | `std::size_t` | none (required) | entries | at least 1 | implementation choice: bounded structures carry a cap (golden rule 7), sized by the protocol | constructor |
| `capacity` of `DedupHistory` ([`core/swarm-dedup-history.h`](../core/swarm-dedup-history.h)) | `std::size_t` | none (required) | entries | at least 1 | implementation choice: golden rule 7 | constructor |
| `maxAge` of `DedupHistory` | `std::optional<Time>` | none (entries never expire) | s | finite; negative reads as 0 | implementation choice: opt-in lifetime (#33) | constructor |
| `capacity` of `VisitedPath` ([`core/swarm-visited-path.h`](../core/swarm-visited-path.h)) | `std::size_t` | none (required) | hops | 1 to `kMaxCapacity` (65535, the wire's `u16` count) | implementation choice: golden rule 7 | constructor |
| `beta` of `selectNextHop`, `selectionWeights`, `selectionDistribution` ([`core/swarm-selection.h`](../core/swarm-selection.h)) | `double` | none (required) | none | the protocol's | the protocol's paper, in the protocol's own configuration | function argument |
| `exclude` of the same functions | `NodeAddress` | `kInvalidAddress` (-1, none excluded) | none | any address | implementation choice: the previous hop is left out unless it is the only candidate | function argument |
| `retain`, `floor` of `PheromoneTable::evaporate` | `double` | none (required) | none | `retain` in [0, 1] and finite, else nothing changes | the protocol's paper, in the protocol's own configuration | function arguments |
| `retainPerInterval`, `elapsed`, `interval` of `evaporationFactor` and `det::evaporationFactor` | `double`, `Time`, `Time` | none (required) | none, s, s | `retainPerInterval` in [0, 1]; `elapsed` and `interval` positive; else the factor is 1 (no ageing) | the protocol's paper, in the protocol's own configuration | function arguments |

## Metrics

| Name | Type | Default | Unit | Range | Source | Set by |
|---|---|---|---|---|---|---|
| `floor` of `EnergyMetric` (`kDefaultFloor`, [`core/swarm-energy-metric.h`](../core/swarm-energy-metric.h)) | `double` | `0.01` (a drained relay costs 100 hops) | none (fraction of the battery) | finite, in (0, 1]; non-finite or not positive reads as the default, a positive value below the smallest normal `double` as that value, above 1 as 1 | AntHocNet's `Config::energyCostFloor`, itself an implementation choice (no paper gives it, as the header says); the metric's line is BeeAdHoc and EEABR (Camilo et al., 2006, cited in the header) | constructor argument |
| `delayLow` of `FuzzyMetricParams` ([`core/swarm-fuzzy-metric.h`](../core/swarm-fuzzy-metric.h)) | `double` | `1.5` | none (path time per hop over `hopTime`) | finite, below `delayHigh`, else both read as their defaults | implementation choice: no source gives the fuzzy breakpoints (#3) | field of `FuzzyMetricParams` |
| `delayHigh` of `FuzzyMetricParams` | `double` | `4.0` | none (path time per hop over `hopTime`) | finite, above `delayLow` | implementation choice (#3) | field of `FuzzyMetricParams` |
| `stabilityLow` of `FuzzyMetricParams` | `double` | `0.25` | none (link stability) | finite, below `stabilityHigh`, else both read as their defaults | implementation choice (#3) | field of `FuzzyMetricParams` |
| `stabilityHigh` of `FuzzyMetricParams` | `double` | `0.75` | none (link stability) | finite, above `stabilityLow` | implementation choice (#3) | field of `FuzzyMetricParams` |
| `rules` of `FuzzyMetricParams` | `std::array<std::array<double, 3>, 3>` | rows delay Low, Medium, High; columns stability Low, Medium, High: `{0.40, 0.70, 1.00}`, `{0.25, 0.50, 0.70}`, `{0.10, 0.25, 0.40}` | none (quality) | each in [0, 1]; non-finite reads as its default, others are clamped | implementation choice: monotone in both signals (#3) | field of `FuzzyMetricParams` |

`FuzzyMetric` is experimental (`docs/api-policy.md`): its defaults may change
before a release decides its second user.

## Testbench

These shape the in-process network of
[`core/testbench/swarm-testbench.h`](../core/testbench/swarm-testbench.h) and
the contract suite of
[`core/testbench/swarm-contract-tests.h`](../core/testbench/swarm-contract-tests.h).

| Name | Type | Default | Unit | Range | Source | Set by |
|---|---|---|---|---|---|---|
| `seed` of `NetworkConfig` | `std::uint64_t` | `1` | none | any | implementation choice | field of `NetworkConfig` (a contract-suite run replaces `ContractSpec::config.seed` with `ContractSpec::seed` or `otherSeed`, so set those) |
| `macDelay` of `NetworkConfig` | `Time` | `0.001` | s | any (the header states none) | implementation choice: send to receive on every hop | field of `NetworkConfig` |
| `maxPendingEvents` of `NetworkConfig` (`EventQueue::kDefaultMaxPending`) | `std::size_t` | `1048576` (2^20) | events | any; 0 is kept, not clamped, and `EventQueue` then refuses every event, which a contract run reports | implementation choice: golden rule 7 | field of `NetworkConfig`, or the `EventQueue` constructor |
| `maxTrace` of `NetworkConfig` | `std::size_t` | `65536` (2^16) | records | any; the digest sees every record | implementation choice: golden rule 7 | field of `NetworkConfig` |
| `topology` of `ContractSpec` | `Topology` | `Topology::line(6)` | nodes | at least 3 for the hop-limit check | implementation choice: a line has one path, so a flood's reach is easy to assert | field of `ContractSpec` |
| `duration` of `ContractSpec` | `Time` | `10.0` | s | positive | implementation choice | field of `ContractSpec` |
| `maxEvents` of `ContractSpec` | `std::uint64_t` | `1000000` | events | any; a run needing more fails | implementation choice: golden rule 7 | field of `ContractSpec` |
| `seed`, `otherSeed` of `ContractSpec` | `std::uint64_t` | `1`, `2` | none | different from each other | implementation choice: org rule 5 needs two seeds that differ | fields of `ContractSpec` |
| `seedChangesTrace` of `ContractSpec` | `bool` | `true` | none | `true`, `false` | implementation choice: `false` for a core that draws no randomness onto the air | field of `ContractSpec` |
| `liveHopLimit` of `ContractSpec` | `int` | `8` | hops | at least 1 | implementation choice: the control case of the hop-limit check | field of `ContractSpec` |
| `injectAt` of `ContractSpec` | `Time` | `-1.0` (half of `duration`) | s | negative reads as `duration / 2` | implementation choice | field of `ContractSpec` |

## Build

| Name | Type | Default | Unit | Range | Source | Set by |
|---|---|---|---|---|---|---|
| `SWARM_CORE_TESTS` ([`core/CMakeLists.txt`](../core/CMakeLists.txt)) | `bool` | `ON` at the top level, else `OFF` | none | `ON`, `OFF` | implementation choice: a consumer adding `core/` builds no tests | `-DSWARM_CORE_TESTS=` |
| `SWARM_CORE_INSTALL` | `bool` | `ON` at the top level, else `OFF` | none | `ON`, `OFF` | implementation choice | `-DSWARM_CORE_INSTALL=` |
| `SWARM_CORE_SANITIZE` | `bool` | `OFF` | none | `ON`, `OFF` | implementation choice: AddressSanitizer and UndefinedBehaviorSanitizer; CI turns it on | `-DSWARM_CORE_SANITIZE=` |
| `SWARM_CORE_BENCH` | `bool` | `OFF` | none | `ON`, `OFF` | implementation choice: fetches Google Benchmark | `-DSWARM_CORE_BENCH=` |
| `SWARM_CORE_FUZZ` | `bool` | `OFF` | none | `ON`, `OFF` (Clang only) | implementation choice: the libFuzzer targets in `core/fuzz/` | `-DSWARM_CORE_FUZZ=` |
| `SWARM_CORE_VERSION` | `STRING` | `0.0.0` | none | a version | implementation choice: used only when the repository's `VERSION` file is absent | `-DSWARM_CORE_VERSION=` |

## Changing a default

A default here is the value in the header today, and this table is the only
place it is written. Changing one needs the source for the new value (a paper
section with its DOI link, or the issue or benchmark run that calibrated it),
a paired comparison over at least 20 seeds in the protocol that selects it
(golden rule 6), and a note in `CHANGELOG.md`. A changed default of a released
class is an API change: see [`api-policy.md`](api-policy.md). The wire-visible
constants (`kEnvelopeVersion`, `kEnvelopeMagic`, the `protocol_id` values) are
not parameters; they change only with a version bump
([`protocol-ids.md`](protocol-ids.md)).
