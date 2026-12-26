# swarm-core

<!-- org-sync:begin badges -->
| Group | Badges |
| --- | --- |
| Build | [![Built on: ns3-dev](https://img.shields.io/badge/built%20on-ns3--dev%20image-blue?logo=docker)](https://github.com/orgs/swarm-routing/packages/container/package/ns3-dev) |
| Quality | [![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_swarm-core&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=swarm-routing_swarm-core) [![Bugs](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_swarm-core&metric=bugs)](https://sonarcloud.io/summary/new_code?id=swarm-routing_swarm-core) [![Security Rating](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_swarm-core&metric=security_rating)](https://sonarcloud.io/summary/new_code?id=swarm-routing_swarm-core) [![Maintainability Rating](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_swarm-core&metric=sqale_rating)](https://sonarcloud.io/summary/new_code?id=swarm-routing_swarm-core) [![CodeRabbit Pull Request Reviews](https://img.shields.io/coderabbit/prs/github/swarm-routing/swarm-core?utm_source=oss&utm_medium=github&utm_campaign=swarm-routing%2Fswarm-core&labelColor=171717&color=FF570A&link=https%3A%2F%2Fcoderabbit.ai&label=CodeRabbit+Reviews)](https://coderabbit.ai) |
| Release | [![Release](https://img.shields.io/github/v/release/swarm-routing/swarm-core?sort=semver&cacheSeconds=1800)](https://github.com/swarm-routing/swarm-core/releases) [![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.24476619.svg)](https://doi.org/10.5281/zenodo.24476619) [![Cite](https://img.shields.io/badge/cite-CITATION.cff-blue)](CITATION.cff) [![vcpkg: swarm-core](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fraw.githubusercontent.com%2Fswarm-routing%2Fvcpkg-registry%2Fmain%2Fports%2Fswarm-core%2Fvcpkg.json&query=%24%5B%22version-semver%22%5D&label=vcpkg%20swarm-core)](https://github.com/swarm-routing/vcpkg-registry/tree/main/ports/swarm-core) [![Licence: MIT OR GPL-2.0-only](https://img.shields.io/badge/licence-MIT%20OR%20GPL--2.0--only-blue)](LICENSING.md) |
| Trust | [![OpenSSF Scorecard](https://api.securityscorecards.dev/projects/github.com/swarm-routing/swarm-core/badge)](https://scorecard.dev/viewer/?uri=github.com/swarm-routing/swarm-core) [![OpenSSF Best Practices](https://www.bestpractices.dev/projects/17075/badge)](https://www.bestpractices.dev/projects/17075) |
| Stack | [![C++23](https://img.shields.io/badge/C%2B%2B-23-blue?logo=cplusplus)](AGENTS.md) |
| Community & docs | [![Colony Arena: swarm-core](https://img.shields.io/badge/Colony%20Arena-project%20page-orange)](https://swarm-routing.github.io/projects/swarm-core/) [![Open RCAPA](https://img.shields.io/github/issues/swarm-routing/swarm-core/rcapa?label=open%20RCAPA&color=blue)](https://github.com/swarm-routing/swarm-core/blob/main/docs/rcapa/README.md) [![Conventional Commits](https://img.shields.io/badge/Conventional%20Commits-1.0.0-yellow)](https://www.conventionalcommits.org) |
<!-- org-sync:end badges -->

swarm-core is layer 1 of the org's hexagonal layout (swarm-routing/.github#672): the pure C++23 ports (`IClock`, `IRng`, `INeighborProvider`, `ITimerScheduler`, the link, energy and location ports) and the primitives (pheromone table, next-hop selection, link metrics, little-endian wire helpers) that every swarm-routing protocol core builds on. It has no OS or simulator header, so a core runs unchanged in ns-3 and in swarm-routingd. Protocol authors use it as the CMake package `swarm::core` or the vcpkg port `swarm-core`, and pass the header-only contract suite it ships.

## Status

Latest release `v2.3.0` (2026-12-03, [CHANGELOG.md](CHANGELOG.md)). Each port, and each other piece added since the first release, first ships in:

| Release | First ships |
|---|---|
| `v2.0.0` (2026-11-23, #10) | `IClock`, `IRng`, `INeighborProvider`, `ITimerScheduler`, `ILinkState`, `ILinkQuality`, `ILinkMetric`, `IEnergy`, `IRouterObserver` |
| `v2.1.0` (2026-11-25, #80) | `IEnergyProvider` with `EnergySnapshot` and `PowerSource`; `ILocationProvider`, experimental until #73; the 4-byte envelope; the contract suite |
| `v2.2.0` (2026-11-29, #116) | no port; `det::exp`, `det::pow` and the opt-in `det::` selection and evaporation variants, the same bits native and in WebAssembly (SWC-001, #113) |
| `v2.3.0` (2026-12-03, #131) | `ILocationService`, experimental: another node's position (#127) |

`v2.1.1` (2026-11-29) did not change `core/`; `v2.2.1` (2026-12-01) fixed the `-O3` build on GCC 13 and 14 (SWC-002, #120). An experimental port is outside the SemVer promise ([docs/api-policy.md](docs/api-policy.md#experimental)). Not yet: the host contract, the next major `v3.0.0` (#62). The plan is #3 and swarm-routing/.github#672; the open epics are under [Epics](#epics).

## Quick start

```bash
git clone https://github.com/swarm-routing/swarm-core.git && cd swarm-core
make test    # cmake -S core -B build/core, build, then ctest
```

It prints the ctest summary, `100% tests passed` when everything is green. It needs CMake 3.20 or newer and a C++23 compiler (CI builds with GCC 13, GCC 14 and Clang 18). A consumer adds `core/` to its own `CMakeLists.txt`:

```cmake
include(FetchContent)
FetchContent_Declare(swarm-core GIT_REPOSITORY https://github.com/swarm-routing/swarm-core.git
                     GIT_TAG v2.3.0 SOURCE_SUBDIR core)
FetchContent_MakeAvailable(swarm-core)
target_link_libraries(my_protocol PRIVATE swarm::core)
```

or installs it and uses `find_package(swarm-core CONFIG REQUIRED)` with the same target. More: [docs/install.md](docs/install.md) (vcpkg, an install prefix, `FetchContent`) and [docs/development.md](docs/development.md) (the toolchain and the CI map).

## How it works

```mermaid
flowchart TB
    host["host: ns-3, swarm-routingd"] --> adapter["adapter: implements the ports"]
    adapter -->|ports| core["protocol core"]
    core --> prims["swarm-core primitives"]
```

A protocol's `core/` takes time, randomness, neighbours, timers, link state and energy only through the ports in `core/swarm-ports.h`, so one seed gives one trace on a host (org rule 5). Across hosts the trace is the same only where the floating-point functions agree: the plain selection and evaporation functions call the libm's `pow`, which can differ by 1 ulp between native and WebAssembly (SWC-001), and their `det::` variants do not. The primitives hold what the protocols share: `PheromoneTable`, `selectNextHop`, `DedupHistory`, `VisitedPath`, `EnergyMetric` and `FuzzyMetric`, the wire helpers in `core/swarm-wire.h`, and the daemon's envelope in `core/swarm-envelope.h` (never in ns-3, [ADR-0006](https://github.com/swarm-routing/.github/blob/main/docs/adr/0006-one-wire-format-rule-and-a-daemon-only-envelope.md), #52).

Every structure that grows is capped (golden rule 7), and a value a host cannot provide reads as NaN or "no evidence", never as a wrong number. In full, with the file and class of each concept: [docs/architecture.md](docs/architecture.md).

## Configuration

swarm-core has no flags or attributes; a first user sets these:

- `PheromoneTable` `capacity`, `DedupHistory` `capacity`, `VisitedPath` `capacity` (no default, `entries` or `hops`): the caps of golden rule 7, given to each constructor.
- `EnergyMetric` `floor` (default `0.01`, a fraction of the battery): the residual below which a node costs no more.
- `beta` of `selectNextHop` (no default, none): the exponent of the roulette weights.
- `SWARM_CORE_SANITIZE`, `SWARM_CORE_FUZZ` (default `OFF`): CMake options for the sanitizer and libFuzzer builds.

Every parameter, its default and where it comes from: [docs/configuration.md](docs/configuration.md).

## Documentation

| Page | What it answers |
|---|---|
| [docs/README.md](docs/README.md) | The map of every page. |
| [docs/architecture.md](docs/architecture.md) | The layers and ports, each class with its file. |
| [docs/configuration.md](docs/configuration.md) | Every parameter: default, unit, source. |
| [docs/install.md](docs/install.md) | Installing it, per platform and simulator release. |
| [docs/api-policy.md](docs/api-policy.md) | The public API, what is experimental, and how versions change. |
| [Class documentation](https://swarm-routing.github.io/swarm-core/api/) | Every public class, port and function. |
| [Project page](https://swarm-routing.github.io/projects/swarm-core/) | The project on the org's site. |

## Protocol contract suite: how a protocol opts in

`core/testbench/swarm-contract-tests.h` (#8) holds the checks every protocol
core passes, header-only on the testbench (`core/testbench/swarm-testbench.h`),
with no test framework: a plain executable under `ctest`.

| Check | What it asserts |
|---|---|
| `DeterministicExecution` | two runs with one seed give the same trace and digest; another seed gives another digest (org rule 5) |
| `NullAndUnavailableProvidersAreSafe` | the core runs with every optional port null, and with every port present but without a sample (NaN, no queue, an unknown power source, no position, a no-op observer); both runs give one trace |
| `ZeroTtlAndSelfLoopPacketsAreDropped` | only when the protocol's messages carry a hop limit: a message with hop limit 0, and one back at its origin, change nothing on the air (a live message, the control case, must) |

A protocol supplies only its testbench adapter, `INodeAdapter<Msg>`, built
with the optional ports in `ContractProviders` (`linkState`, `linkQuality`,
`energy`, `observer`, `locationService`, `energyProvider`, `locationProvider`;
null means "no such port"), and adds one test:

```cpp
// core/test/test-contract.cc of the protocol; link swarm::core, add_test it.
#include "testbench/swarm-contract-tests.h"
namespace tb = swarm::core::testbench;

int main() {
    tb::ContractSpec<MyMsg> spec;              // a 6-node line, 10 s, seeds 1 and 2
    spec.factory = [](tb::NodePorts<MyMsg>& p, const tb::ContractProviders& prov) {
        return std::make_unique<MyAdapter>(p, prov);  // hand prov's ports to the core
    };
    spec.script = [](tb::Network<MyMsg>& net) { /* traffic, link changes */ };
    // Recommended: the trace digest sees times, endpoints and kinds; this
    // adds the contents of every message received to the comparisons.
    spec.payloadHash = [](const MyMsg& m) { return fnv1a(encode(m)); };
    // Only if MyMsg carries a hop limit; leave unset to skip that check.
    spec.hopLimited = [](swarm::core::NodeAddress origin, swarm::core::NodeAddress dest,
                         int hopLimit) { return MyMsg::data(origin, dest, hopLimit); };
    return tb::runProtocolContract(spec) == 0 ? 0 : 1;  // prints ok / skip / FAIL per check
}
```

The scene must put traffic on the air, or the checks fail as proving
nothing. Each check is also callable alone (`checkDeterministicExecution`, ...)
and returns its failures. A port added to `ContractProviders` later becomes
one more pointer there, null by default, so an adapter written today keeps
compiling.
`core/test/test-contract.cc` is the reference: a toy hop-limited flood that
passes, and broken variants each check catches.

<!-- org-sync:begin develop -->
## Develop

New here? [docs/development.md](docs/development.md) is the developer guide:
the tools to install, how to get the code and its dependencies, how to
build, test, run and lint it, the Docker images, what CI checks and how to
read a red run. How changes are proposed, reviewed and released is the org's
[CONTRIBUTING.md](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md).
Where this repository sits among the org's layers and hosts:
[the org's architecture](https://github.com/swarm-routing/.github/blob/main/docs/architecture.md).
Whether a regression here gets an RCAPA (root cause analysis with corrective
and preventive actions), and how: [docs/rcapa/README.md](docs/rcapa/README.md).
<!-- org-sync:end develop -->

<!-- org-sync:begin citing -->
## Releases & citing

Versions follow [SemVer](https://semver.org) ([CHANGELOG.md](CHANGELOG.md)). Each release is listed under [Releases](https://github.com/swarm-routing/swarm-core/releases), built by the org's release workflow and archived on [Zenodo](https://zenodo.org) with its own DOI.

To cite this repository, use the “Cite this repository” button (from [CITATION.cff](CITATION.cff)):

| DOI | resolves to |
|---|---|
| [`10.5281/zenodo.24476619`](https://doi.org/10.5281/zenodo.24476619) | **concept DOI**: always the latest release. This is the badge above, and the right citation when you mean this project. |

Each release also has its own **version DOI**, listed on [its Zenodo record](https://doi.org/10.5281/zenodo.24476619): cite that one when you reproduce a number measured at that release.

Works that build on it:

- D. H. Joppi, *swarm-adapter-ns3: the ns-3 adapter of swarm-core*, 2026, [doi:10.5281/zenodo.24138628](https://doi.org/10.5281/zenodo.24138628). The ns-3 adapter of these ports (swarm-routing/swarm-adapter-ns3): the ns-3 contrib module every protocol links, built on swarm-core's release.

Using it in your work? Contributions are welcome, and citing the DOI helps just as much.
<!-- org-sync:end citing -->

## Epics

<!-- epics:begin -->
<!-- Generated by swarm-routing/.github tools/epics/epics.py from the issues labelled `epic`; edit the issues, then re-run it. -->

What is planned and in progress here: the issues labelled [`epic`](https://github.com/swarm-routing/swarm-core/issues?q=label%3Aepic). An epic's open sub-issues carry a `priority:*` and a `model:*` label, so a contributor or an AI agent can pick one up ([how issues work](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md#issues)). The whole org's plan: the [roadmap](https://github.com/swarm-routing/.github/blob/main/ROADMAP.md#epics).

| Epic | Status | Sub-issues closed |
|------|--------|-------------------|
| [#3](https://github.com/swarm-routing/swarm-core/issues/3) Extract swarm-core (C++23 ports, the daemon's 4-byte wire envelope, ProtocolContractTest) & release v1.0.0 | In progress | 11 / 12 |
| [#62](https://github.com/swarm-routing/swarm-core/issues/62) swarm-core 3.0.0: the host contract, so a protocol core runs on any host | Planned | 0 / 5 |

<!-- epics:end -->

## Licence

MIT OR GPL-2.0-only, the whole repository: see [LICENSING.md](LICENSING.md).
