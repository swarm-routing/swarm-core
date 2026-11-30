# CONTEXT.md — orientation and history

Background an agent or a new contributor needs that does not belong in
`AGENTS.md`: domain notes, current state, glossary, open questions. Read the
section a task needs, not the whole file.

## Current state

swarm-core is released (latest `v2.2.0`); `core/` is the CMake project and the
whole shipped library. What it holds and where: [docs/architecture.md](docs/architecture.md).
Release state and the open epics: [README.md](README.md).

## Glossary

- **Port**: an interface a host implements and a protocol core calls (`IClock`, `IRng`, ...; `core/swarm-ports.h`), so the core names no simulator.
- **Core**: a protocol's simulator-free C++ library, built on these ports.
- **Adapter**: the host-side code that implements the ports for one host (ns-3, swarm-routingd).
- **Pheromone**: the per-(destination, neighbour) value `PheromoneTable` holds; a higher value is a better next hop.
- **Evaporation**: ageing every pheromone by a retain factor, `evaporationFactor` in `core/swarm-selection.h`.
- **Roulette selection**: drawing a next hop with probability proportional to its weight, `rouletteSelect`.
- **Link metric**: an `ILinkMetric` that turns a path's observed hops, time and signals into a pheromone value.
- **Envelope**: the 4-byte header swarm-routingd puts before a protocol message on its socket; never in ns-3.
- **Contract suite**: the header-only checks every protocol core passes, `core/testbench/swarm-contract-tests.h`.
- **RCAPA**: root cause analysis with corrective and preventive actions, for a regression (`docs/rcapa/`).

## Open questions
