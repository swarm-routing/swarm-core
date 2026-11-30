# Architecture

How swarm-core is built: its layers, the ports between them, and which class
in which file does what. For someone about to read or change the code. Where
it sits in the org: [the org's architecture](https://github.com/swarm-routing/.github/blob/main/docs/architecture.md).

## Layers

```mermaid
flowchart TB
    host["host: ns-3, swarm-routingd, a test"] --> adapter["adapter: implements the ports"]
    adapter -->|ports| core["protocol core"]
    core --> prims["swarm-core primitives"]
    adapter --> prims
```

swarm-core is layer 1 of the org's hexagonal layout
(swarm-routing/.github#672): the ports (interfaces a host implements) and the
primitives (tables, selection, metrics, wire helpers) that every protocol core
builds on. A protocol's `core/` depends only on these headers and the C++
standard library; an adapter in a host (swarm-routing/swarm-adapter-ns3, the
daemon) implements the ports. Nothing in `core/` includes an OS or simulator
header, and a `core/` file includes only the standard library and other
`core/` files (golden rule 2). `core/` builds as the static library
`swarm::core` (`core/CMakeLists.txt`).

## Classes and ports

Class pages are in the [class documentation](https://swarm-routing.github.io/swarm-core/api/).

### Ports (a host implements them)

| Class or port | File | What it does |
|---|---|---|
| [`IClock`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IClock.html) | [`core/swarm-ports.h`](../core/swarm-ports.h) | Simulation time in seconds, `now()`. |
| [`IRng`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IRng.html) | [`core/swarm-ports.h`](../core/swarm-ports.h) | The seeded random stream: `uniform()` in [0, 1), `uniformInt(n)` in [0, n). The only source of randomness (golden rule 5). |
| [`INeighborProvider`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1INeighborProvider.html) | [`core/swarm-ports.h`](../core/swarm-ports.h) | The current one-hop neighbours. |
| [`ITimerScheduler`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1ITimerScheduler.html) | [`core/swarm-ports.h`](../core/swarm-ports.h) | Deferred callbacks: `schedule`, and the cancellable `scheduleCancellable` / `cancel` with a `TimerHandle`. |
| [`ILinkState`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1ILinkState.html) | [`core/swarm-ports.h`](../core/swarm-ports.h) | MAC queue length and smoothed service time toward a next hop. |
| [`ILinkQuality`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1ILinkQuality.html) | [`core/swarm-ports.h`](../core/swarm-ports.h) | SINR (dB) of the frames last heard from a neighbour; NaN when there is no sample. |
| [`IEnergy`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IEnergy.html) | [`core/swarm-ports.h`](../core/swarm-ports.h) | Residual battery fraction 0..1; NaN without an energy model. |
| [`IEnergyProvider`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IEnergyProvider.html), [`EnergySnapshot`](https://swarm-routing.github.io/swarm-core/api/structswarm_1_1core_1_1EnergySnapshot.html), `PowerSource`, `NullEnergyProvider` | [`core/swarm-ports.h`](../core/swarm-ports.h) | The energy reading with its power source (`Unknown`, `Battery`, `Mains`); `residualFraction()` gives `IEnergy`'s meaning (#7). |
| [`ILocationProvider`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1ILocationProvider.html), `GeoPose`, `Vec3`, `NullLocationProvider` | [`core/swarm-location.h`](../core/swarm-location.h) | The node's position and optional velocity. Experimental (`docs/api-policy.md`). |
| [`IRouterObserver`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IRouterObserver.html) | [`core/swarm-observer.h`](../core/swarm-observer.h) | Optional callbacks for control traffic, route changes, data decisions and state size; every method is a no-op by default. |

### Primitives (a protocol core uses them)

| Class or function | File | What it does |
|---|---|---|
| `NodeAddress`, `Time`, `kInvalidAddress` | [`core/swarm-types.h`](../core/swarm-types.h) | A 32-bit integer address, time in seconds, the "no node" sentinel (-1). |
| `RouteAction`, `RouteDecision<Message>` | [`core/swarm-route-decision.h`](../core/swarm-route-decision.h) | What a core decides for a packet: `None`, `Unicast`, `Broadcast`, `Queue`, `Deliver`, `Drop`, `DiscardPending`. |
| [`PheromoneTable`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1PheromoneTable.html) | [`core/swarm-pheromone-table.h`](../core/swarm-pheromone-table.h), `.cc` | A capped (destination, neighbour) to value table with `set`, `add`, `best` and `evaporate`. Capacity is a constructor argument (golden rule 7). |
| `selectNextHop`, `selectionWeights`, `selectionDistribution`, `rouletteSelect`, `evaporationFactor` | [`core/swarm-selection.h`](../core/swarm-selection.h), `.cc` | Roulette-wheel next-hop choice over a table's `(value / best)^beta` weights; exactly one `IRng::uniform()` draw. The `det::` variants use `det::pow`. |
| `det::exp`, `det::pow` | [`core/swarm-det-math.h`](../core/swarm-det-math.h), `.cc` | Bit-identical `exp` and `pow` from exactly rounded IEEE operations, no libm (unreleased, for `v2.2.0`; SWC-001, [RCAPA](rcapa/rcapa-libm-pow-differs-native-wasm.md)). |
| [`DedupHistory`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1DedupHistory.html) | [`core/swarm-dedup-history.h`](../core/swarm-dedup-history.h), `.cc` | FIFO memory of the last `capacity` (source, sequence) pairs, with an optional entry lifetime. |
| [`VisitedPath`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1VisitedPath.html), `Hop` | [`core/swarm-visited-path.h`](../core/swarm-visited-path.h) | A fixed-capacity list of visited nodes and per-hop times; `push` refuses when full. |
| `ILinkMetric`, `LinkObservation`, `HopSignals` | [`core/swarm-link-metric.h`](../core/swarm-link-metric.h) | The metric interface: `pheromone(obs)`, and for link-priced metrics `usesLinkQuality()` and `hopCost()`. |
| `EnergyMetric` | [`core/swarm-energy-metric.h`](../core/swarm-energy-metric.h) | Energy-aware metric: hop cost `1 / max(residual, floor)`; the line of BeeAdHoc and EEABR (Camilo et al., 2006, cited in the header). |
| `FuzzyMetric`, `FuzzyMetricParams` | [`core/swarm-fuzzy-metric.h`](../core/swarm-fuzzy-metric.h) | Experimental fuzzy composite metric: delay and stability through a 3x3 rule table, divided by hops. |
| `CountingObserver`, `RouterStats`, `ControlCounters`, `KindName` | [`core/swarm-observer.h`](../core/swarm-observer.h), `.cc` | A ready `IRouterObserver` that counts control traffic and state footprint. |
| `WireWriter`, `FixedWireWriter`, `WireReader` | [`core/swarm-wire.h`](../core/swarm-wire.h) | Little-endian, bounds-checked codec helpers; the reader fails closed. |
| `Envelope`, `writeEnvelope`, `readEnvelope` | [`core/swarm-envelope.h`](../core/swarm-envelope.h) | The daemon's 4-byte envelope. |

### Testbench

| Class or function | File | What it does |
|---|---|---|
| `Network`, `Topology`, `EventQueue`, `Rng`, `INodeAdapter` | [`core/testbench/swarm-testbench.h`](../core/testbench/swarm-testbench.h) | A deterministic in-process network that runs protocol cores on a seeded event queue. |
| `runProtocolContract`, `ContractSpec`, `ContractResult`, `ContractProviders` | [`core/testbench/swarm-contract-tests.h`](../core/testbench/swarm-contract-tests.h) | The header-only checks every protocol core passes (#8); how a protocol opts in is in the [README](../README.md#protocol-contract-suite-how-a-protocol-opts-in). |

## Data flow

One decision, as a protocol core makes it:

```mermaid
sequenceDiagram
    participant H as host adapter
    participant C as protocol core
    participant T as PheromoneTable
    H->>C: packet, via the core's own API
    C->>H: IClock::now(), INeighborProvider::neighbors()
    C->>T: best(dest), selectionWeights(dest, beta)
    C->>H: IRng::uniform() (one draw, rouletteSelect)
    C-->>H: RouteDecision (Unicast, Queue, Drop, ...)
    C->>H: IRouterObserver::onDataDecision(dest, action)
```

The core never reads time, randomness, neighbours or timers except through a
port, so one seed gives one trace on any host (golden rule 5).

## Wire format

The library ships codec helpers, not a protocol's headers. By the one wire
rule (golden rule 3) a control header is a POD struct whose byte 0 is its
protocol's version, with little-endian fields and a `u16` count before each
array, written and read through `WireWriter` and `WireReader` in
[`core/swarm-wire.h`](../core/swarm-wire.h). The only format swarm-core owns is
the envelope in [`core/swarm-envelope.h`](../core/swarm-envelope.h), used only
on swarm-routingd's socket and never in ns-3:

| Offset | Field | Value |
|---|---|---|
| 0 | `envelope_version` | `0x01` (`kEnvelopeVersion`); any other value is a drop |
| 1 | `magic` | `0x53` (`kEnvelopeMagic`) |
| 2 | `protocol_id` | the protocol's id, `0x00` invalid; the table is [protocol-ids.md](protocol-ids.md) |
| 3 | `flags` | none defined in version `0x01`; a set bit is a drop |
| 4 | message | the protocol's own message, unchanged |

## Decisions

- [ADR-0001](adr/0001-record-architecture-decisions.md): record architecture decisions.
- [ADR-0006 in swarm-routing/.github](https://github.com/swarm-routing/.github/blob/main/docs/adr/0006-one-wire-format-rule-and-a-daemon-only-envelope.md): one wire-format rule and a daemon-only envelope.
