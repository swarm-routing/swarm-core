# Roadmap

Which release each piece of work serves, and what each release must show to
ship. The live state is always the issues; the org-wide view is the
[org ROADMAP](https://github.com/swarm-routing/.github/blob/main/ROADMAP.md).
What a major, a minor and a patch may change is in
[api-policy.md](api-policy.md).

## How this plan is tracked

- An issue a release gates carries that release's `release:vX.Y.Z` label, and
  a release's scope is that label set. Everything else lands when it lands.
- Releases are cut on the maintainer's request only
  ([CONTRIBUTING](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md),
  "Cutting a release").
- The version's row below must exist before its release is dispatched:
  swarm-routing/.github `tools/release/release_check.py ladder . --version X.Y.Z`.

## Release ladder

The 1.x and earlier releases of `core/` are swarm-routing/swarm-adapter-ns3's
([its roadmap](https://github.com/swarm-routing/swarm-adapter-ns3/blob/main/docs/roadmap.md));
this ladder starts at the first release from this repository (#6, #10).

| Release | What it holds and its exit criteria | Non-goals |
|---|---|---|
| **v2.0.0** "from its own repository" (shipped 2026-11-23) | `core/` extracted with its history (#6) and released through `release.yml` (#10). **Exit:** the tarball's `core/` builds alone, passes ctest and installs as the CMake package `swarm-core` (`tools/release/dist.sh` checks it before the tag); no `core` line of the API record changes from v1.0.0 | The host contract; any new port |
| **v2.1.0** "the ports the next protocols need" (shipped 2026-11-25) | The 4-byte wire envelope and its `protocol_id` table (#52), `IEnergyProvider` with `EnergySnapshot` and `PowerSource`, the experimental `ILocationProvider` (#7), and the header-only protocol contract suite (#8). **Exit:** additions only in `docs/api-surface.txt`; the envelope's reader fuzzed | The envelope in ns-3 (swarm-routing/.github ADR-0006); a position service for other nodes |
| **v2.1.1** (patch, shipped 2026-11-29) | Repository upkeep. **Exit:** `core/` identical to v2.1.0's | Any change to `core/` |
| **v2.2.0** "deterministic math" (shipped 2026-11-29) | `det::exp`, `det::pow` and the opt-in `det::` selection and evaporation variants, the corrective action of SWC-001 (#113, #114). **Exit:** golden bit patterns pass on every compiler leg; the existing functions keep their results | Changing the default of any protocol: each adopts `det::` in its own repository |
| **v2.2.1** (patch, shipped 2026-12-01) | `core/` builds clean at `-O3` on GCC 13 and 14 (SWC-002, #120, #123). **Exit:** a Release leg with warnings as errors per compiler in `core.yml`; the same bytes on the wire | New API |
| **v2.3.0** "positions of other nodes" (shipped 2026-12-03) | The experimental `ILocationService` (#127, #128). **Exit:** additions only in `docs/api-surface.txt` | Freezing `ILocationService`, which waits for a second protocol to use it (`docs/api-policy.md`, "Experimental") |
| **v2.4.0** (the next minor, not scheduled) | `SpanWireWriter`, the frozen `ILocationProvider`, the contract suite's energy and location providers, and `WireWriter` inlined again (SWC-003, #184). **Exit:** `make api-surface-since REF=v2.3.0` finds nothing removed or changed; `core`, `fuzz`, `cxx-standard` and `api-surface` green on `main`; no open `release:v2.4.0` issue. See [below](#v240-what-is-on-main-since-v230) | Anything of the host contract |
| **v3.0.0** "the host contract" (not started; version decided 2026-11-24, #11) | Epic #62: one interface every protocol core is driven through on any host (#59), `NodeAddress` as an opaque node id (#60), link signals as one port with fallbacks (#61), and the simulator-neutral host library (swarm-routing/.github#254). **Exit:** see below | See below |

### v2.4.0: what is on main since v2.3.0

What changes for a consumer. The rest is CI, documentation and org templates.

| Change | Evidence | Who gains |
|---|---|---|
| `WireWriter` no longer calls a function per field with GCC 13 at `-O3` (SWC-003, since v2.2.1) | #185 (`b6bcf37`), completed by #187 (`5a19a5d`); [the RCAPA](rcapa/rcapa-wire-writer-append-not-inlined.md) | Encoding with GCC 13 at `-O3`, v2.3.0 to #187: AntHocNet 1263 to 444 ns, HOPNET 444 to 137, BeeAdHoc 130 to 60, POSANT 80 to 34, Termite 46 to 13, ARA 39 to 11, Q-Swarm 33 to 12, BeeSensor 148 to 131. A whole run does not get measurably faster, see below |
| `SpanWireWriter`: fields written into bytes the caller sized | #168 (`b516905`) | None yet. It is for frames of many fields (swarm-routing/swarm-adapter-ns3#157) |
| `ILocationProvider`, `GeoPose` and `Vec3` leave the experimental set | #162 (`ec26e70`), #73 | POSANT, which builds on them: they are now inside the SemVer promise |
| `ContractProviders::energyProvider` and `locationProvider`: the contract suite can hand a protocol both | #160 (`be4648c`), #72 | BeeAdHoc (energy) and POSANT (location), once their tests pass them; the other users of the suite need no change |

**Whole runs show no difference (SWC-003).** GCC 13 at `-O3`, user time, paired
against v2.3.0 with the same output from every version: BeeSensor's ns-3 example
(ns-3.49, 36 nodes, 30 s, 8 pairs) takes about 7.0 s with either, and ARA's
testbench network (100 nodes, 20 seeds, 15 pairs) 0.43 s. The medians differ by
+1.1 % and -0.3 %, inside the runs' own spread of about 5 %. BeeSensor's is
the only ns-3 module that encodes every message through `WireWriter`; the others
write into ns-3's buffer or a fixed one. So the gain is for code that encodes a
lot and does little else.

### v3.0.0's exit criteria

Not started and not scheduled: the work waits for the maintainer to re-plan it
([org ROADMAP](https://github.com/swarm-routing/.github/blob/main/ROADMAP.md),
decision 23, "Now and Later"). No date and no other release starts it.

The criteria are #62's; the issue is the record when the two differ.

- #59, #60, #61 and swarm-routing/.github#254 are closed, each with its own
  criteria met.
- `kSwarmCoreApiVersion` names the 3.0.0 contract, with a migration note for
  each protocol.
- Every protocol's ns-3 module builds and passes on the contract, with the
  scenes of swarm-routing/.github#268 byte-identical to its run before it.
- swarm-routing/swarm-adapter-ns3 has its matching v3.0.0 ready
  (`SwarmRoutingBase` on the contract).

Non-goals:

- Changing any protocol's algorithm. A wire format changes only if #60's ADR
  decides to change the width of an address.
- IPv6 forwarding in the ns-3 adapter (out of scope in #60).
- The hosts themselves, such as the Linux daemon and other simulators: they
  build on v3.0.0 and are planned in their own repositories.

## Not on the ladder

Open issues with no `release:` label gate no release: a fix or an addition
ships in the next release that can carry it.

## Shipped releases

Every published release with its Zenodo version DOI, read from Zenodo by swarm-routing/.github `tools/zenodo/zenodo.py shipped` (org-bot's `release-aftercare` task); never edit the block by hand.

<!-- releases:shipped:begin (zenodo.py shipped --write; never edit by hand) -->
- **v2.3.0** shipped 2026-12-03 ([release](https://github.com/swarm-routing/swarm-core/releases/tag/v2.3.0), Zenodo version DOI [10.5281/zenodo.24769520](https://doi.org/10.5281/zenodo.24769520))
- **v2.2.1** shipped 2026-12-01 ([release](https://github.com/swarm-routing/swarm-core/releases/tag/v2.2.1), Zenodo version DOI [10.5281/zenodo.24719564](https://doi.org/10.5281/zenodo.24719564))
- **v2.2.0** shipped 2026-11-29 ([release](https://github.com/swarm-routing/swarm-core/releases/tag/v2.2.0), Zenodo version DOI [10.5281/zenodo.24655557](https://doi.org/10.5281/zenodo.24655557))
- **v2.1.1** shipped 2026-11-29 ([release](https://github.com/swarm-routing/swarm-core/releases/tag/v2.1.1), Zenodo version DOI [10.5281/zenodo.24646626](https://doi.org/10.5281/zenodo.24646626))
- **v2.1.0** shipped 2026-11-25 ([release](https://github.com/swarm-routing/swarm-core/releases/tag/v2.1.0), Zenodo version DOI [10.5281/zenodo.24535744](https://doi.org/10.5281/zenodo.24535744))
- **v2.0.0** shipped 2026-11-23 ([release](https://github.com/swarm-routing/swarm-core/releases/tag/v2.0.0), Zenodo version DOI [10.5281/zenodo.24476620](https://doi.org/10.5281/zenodo.24476620))
<!-- releases:shipped:end -->
