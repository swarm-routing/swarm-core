# Documentation map

Where to find things in `docs/`. One directory up: [`README.md`](../README.md)
(what this is and a quick start), [`CONTEXT.md`](../CONTEXT.md) (orientation
and the glossary), [`AGENTS.md`](../AGENTS.md) (build, verify, the rules).

## Understand

| Page | What it answers |
|---|---|
| [architecture.md](architecture.md) | The layers and ports, and which class in which file does what. |
| [configuration.md](configuration.md) | Every parameter: its default, unit and source. |
| [api-policy.md](api-policy.md) | What counts as the public API, what is experimental, and how versions change. |
| [protocol-ids.md](protocol-ids.md) | The `protocol_id` byte of the daemon's wire envelope: who has which id. |
| [roadmap.md](roadmap.md) | The release ladder and each release's exit criteria. |
| [adr/](adr/README.md) | The decisions, one file each. |

## Build and extend

| Page | What it answers |
|---|---|
| [install.md](install.md) | Installing it, per platform and simulator release. |
| [development.md](development.md) | Building, testing, running and linting it; the CI map. |
| [Class documentation](https://swarm-routing.github.io/swarm-core/api/) | Every public class, port and function. |
| [rcapa/](rcapa/README.md) | Regressions: root cause, corrective and preventive actions. |

## Measure and reproduce

| Page | What it answers |
|---|---|
| [references.bib](references.bib) | The bibliography: today the swarm-adapter-ns3 release record; the paper cited in `core/swarm-energy-metric.h` is not yet in it. |
