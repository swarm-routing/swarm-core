# RCAPA: regressions in a release of swarm-routing/swarm-core

An **RCAPA** (root cause analysis with corrective and preventive actions) is
the full record of one **regression in a published library**: a version of
it that another project consumes (a release pinned by a lock, PyPI, a vcpkg
port) worked, and a later one broke. A bug or change that never reached a
published version needs none (an ordinary `bug` issue is enough), a Docker
image needs one only when its composition is the cause, and an upstream
ns-3 bug is an `NS3-NNN` in swarm-routing/ns3-tools. If nothing consumes
this repository at a version, write here that RCAPA does not apply to its
own changes, and why. The org's rule and its decision table are in
[CONTRIBUTING.md, "RCAPA"](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md#rcapa)
([ADR-0003](https://github.com/swarm-routing/.github/blob/main/docs/adr/0003-rcapa-for-ns3-bugs-and-released-regressions.md)).
This page is the project's flow and its index.

## The flow for this project

| | |
|---|---|
| Published as | the GitHub release tarball (`make dist`), its Zenodo record (concept DOI [10.5281/zenodo.24476619](https://doi.org/10.5281/zenodo.24476619)) and the vcpkg port `swarm-core`, from v2.0.0 (2026-11-23); every protocol and swarm-routing/swarm-adapter-ns3 lock a release |
| ID prefix | `SWC` (CONTRIBUTING's prefix table still maps it to swarm-routing/swarm-adapter-ns3, where `core/` lived before its extraction; swarm-routing/swarm-core#113) |
| Ticket | an issue in swarm-routing/swarm-core, form *Regression in a release (RCAPA)*, title `[rcapa] <PREFIX>-NNN <short description>` (the prefix above, once assigned), labels `rcapa` and `bug` |
| Verified by | from the first release: the consumer's failing check on the new version against the old one, and this repository's own required checks |
| Corrective action | from the first release: the fix with its test, then a patch release (CONTRIBUTING "Cutting a release") |
| Preventive action | from the first release: the check that would have caught it before the release, added to CI |
| Closes when | the fix is merged **and** a release of the channel above carries it |

```mermaid
sequenceDiagram
    participant U as Reporter
    participant T as RCAPA ticket
    participant D as This page
    participant M as main
    participant R as Release
    U->>T: regression found against a release
    T->>D: RCAPA document and index row
    T->>M: fix and test, merged
    M->>R: release that carries the fix
    R->>T: tag and DOI recorded, ticket closed
```

## Index

| ID | RCAPA | RCAPA ticket | Fixed in |
|----|-------|--------------|----------|
| SWC-001 | [evaporationFactor and the selection weights use the libm's pow, so native and WebAssembly differ by 1 ulp](rcapa-libm-pow-differs-native-wasm.md) | [swarm-routing/swarm-core#113](https://github.com/swarm-routing/swarm-core/issues/113) | v2.2.0, DOI [10.5281/zenodo.24655557](https://doi.org/10.5281/zenodo.24655557): the opt-in `det::` functions ([swarm-routing/swarm-core#114](https://github.com/swarm-routing/swarm-core/pull/114)); the site's native-vs-WebAssembly frame comparison runs green on it |
| SWC-002 | [the tests fail to build at -O3 on GCC 13 and 14, from false-positive warnings on WireWriter's vector insert](rcapa-o3-wire-writer-gcc-warnings.md) | [swarm-routing/swarm-core#120](https://github.com/swarm-routing/swarm-core/issues/120) | v2.2.1, DOI [10.5281/zenodo.24719564](https://doi.org/10.5281/zenodo.24719564): [swarm-routing/swarm-core#123](https://github.com/swarm-routing/swarm-core/pull/123) (`35db884`); closed |
| SWC-003 | [WireWriter::append is no longer inlined by GCC 13 at -O3, so encoding a frame costs 3 to 6 times more](rcapa-wire-writer-append-not-inlined.md) | [swarm-routing/swarm-core#184](https://github.com/swarm-routing/swarm-core/issues/184) | not released yet |

## Adding one: the ticket first

1. Open the RCAPA ticket (the table above). `NNN` is the next free number in
   the index.
2. Copy [`_template.md`](_template.md) to `rcapa-<short-description>.md`
   (lowercase, hyphens: what breaks, not where it was found), and add its row
   to the index in the same pull request.
3. The ticket stays open until the corrective action is merged **and a
   release carries the fix**; record that release in the index.

## What an RCAPA answers

1. **What broke, in which release, and who did it touch?** The symptom, the
   releases that fail and the last that passes, the users, numbers or
   downstream pins it affects.
2. **How do I see it myself?** Exact commands, the release or commit, an
   image by tag and digest when one is involved, seeds, expected against
   actual.
3. **Why did it happen, and why did our checks let it into a release?** Five
   whys, each citing its evidence: a source line at a named commit, a log, a
   run, a comment. An answer without a source is a hypothesis and says so.
4. **What does it look like?** Mermaid diagrams: the failing call chain, the
   types or components involved.
5. **What did we do about it?** Corrective actions (the fix, its PR, the
   release that carries it) and preventive actions (the test or check that
   catches a recurrence). An action not done yet is an open issue, linked.
6. **When?** A dated timeline and every link.

## Writing one

- Every issue and PR reference is fully qualified: `swarm-routing/<repo>#N`,
  also for this repository's own items; an ns-3 item is a link whose text is
  `nsnam/ns-3-dev#N` to its full gitlab.com URL. Never a bare number with a
  hash. In a mermaid block, which cannot hold a hash, name the item in words.
- Mermaid: no HTML entities inside a block; write template arguments as
  words.
- An RCAPA is never deleted. Later findings update its status and timeline.
