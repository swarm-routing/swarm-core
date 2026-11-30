# swarm-core class documentation {#mainpage}

swarm-core is layer 1 of the org's hexagonal layout: the pure C++23 ports (`IClock`, `IRng`, `INeighborProvider`, `ITimerScheduler`, the link, energy and location ports) and the primitives (`PheromoneTable`, next-hop selection, link metrics, little-endian wire helpers, the daemon's envelope, the protocol contract suite) that every swarm-routing protocol core builds on. It has no OS or simulator header.

This is the class reference, built by Doxygen from the public headers in `core/`. Start from the file and class table in [docs/architecture.md](https://github.com/swarm-routing/swarm-core/blob/main/docs/architecture.md), and look up a parameter's default, unit and source in [docs/configuration.md](https://github.com/swarm-routing/swarm-core/blob/main/docs/configuration.md).

- The [README](https://github.com/swarm-routing/swarm-core/blob/main/README.md): what it is, the quick start and the contract-suite opt-in.
- [docs/install.md](https://github.com/swarm-routing/swarm-core/blob/main/docs/install.md): the vcpkg port, an install prefix and `FetchContent`; the CMake target is `swarm::core`.
- [docs/api-policy.md](https://github.com/swarm-routing/swarm-core/blob/main/docs/api-policy.md): what counts as the public API, what is experimental, and how versions change.
- [docs/protocol-ids.md](https://github.com/swarm-routing/swarm-core/blob/main/docs/protocol-ids.md): the `protocol_id` byte of the daemon's wire envelope.
