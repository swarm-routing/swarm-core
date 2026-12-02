## v2.3.0 (2026-12-02)

### Feat

- **core**: an experimental location service port for other nodes' positions (#128)

## v2.2.1 (2026-12-01)

### Fix

- **core**: build clean at -O3 on gcc 13 and 14 (SWC-002) (#123)

## v2.2.0 (2026-11-29)

### Feat

- **core**: deterministic pow and exp (SWC-001) (#114)

## v2.1.1 (2026-11-29)

No change to `core/`: its API, wire formats and behaviour are as in v2.1.0 (`git diff v2.1.0 11e100b -- core` is empty). The release carries the org-template refreshes by org-bot (#83 to #98, #104, #105), the `[settings]` classification of the checks that run on main (#103), the README split between what v2.1.0 ships and what is on main (#100), the epic-list refreshes (#101, #102) and the version bump (#106).

## v2.1.0 (2026-11-25)

### Feat

- **testbench**: add the header-only protocol contract suite (#67)
- **core**: add the energy snapshot and the experimental location port (#65)
- **core**: add the wire envelope and its protocol_id table (adr-0006) (#64)

### Fix

- **core**: state the envelope writer aliasing precondition and widen the count fuzz op (#74)
- **checks**: count only swarm_core's public or interface cxx_std_N (#44)
- **core**: pheromone aging keeps the table intact when a callback throws or reads it (#46)
- **tools**: close three gaps in the api-surface guard (#45)

## v2.0.0 (2026-11-23)

### BREAKING CHANGE

- the release asset swarm-core-<ver>.tar.gz now carries
core/ only (a CMake project: the primitives, the testbench, the CMake
package swarm::core), with no ns-3 module. The ns-3 module
(SwarmRoutingBase, the monitors, the helpers) ships from
swarm-routing/swarm-adapter-ns3 (its v2.0.0,
swarm-routing/swarm-adapter-ns3#231). A protocol's core/ keeps fetching
this tarball with SOURCE_SUBDIR core; an ns-3 module, such as
AntHocNet's contrib/swarm-core install, moves to swarm-adapter-ns3's
release.

### Feat

- **release**: release swarm-core from its own repository (#40)
- **core**: build, check and license core/ from swarm-core
- **core**: merge core/ from swarm-adapter-ns3 with its history
