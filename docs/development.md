# Developer guide

swarm-core is layer 1 of the org's hexagonal layout (swarm-routing/.github#672):
`core/`, a C++23 CMake project with no OS or simulator header. This guide says
how to build, test and check it; what it holds is in
[architecture.md](architecture.md).

## Prerequisites

The [dev container](#docker-and-dev-containers) has all of these but Docker.

GNU Make, git, CMake 3.20 or newer, a C++23 compiler (CI builds with GCC 13,
GCC 14 and Clang 18), Python 3.11 or newer (the org tooling `make check`
fetches), `clang-format` for `make lint`, and Docker for `make shell`.

## Get the code

```bash
git clone https://github.com/swarm-routing/swarm-core.git
cd swarm-core
```

No submodules or sibling checkouts are needed.

## Dependencies

`core/` needs only the C++ standard library. `make check` fetches
swarm-routing/.github's tooling into `~/.cache/swarm-routing/dotgithub` (the
licence-header gate and org-sync); `-DSWARM_CORE_BENCH=ON` fetches Google
Benchmark for the microbenchmarks.

## Build

```bash
make build   # cmake -S core -B build/core && cmake --build build/core -j
```

The options (`SWARM_CORE_SANITIZE`, `SWARM_CORE_FUZZ`, ...) are in
[configuration.md](configuration.md#build).

## Test

```bash
make test    # build, then ctest --test-dir build/core
make check   # lint, test, licence headers and the org-sync check, as CI runs them
```

## Run

`core/` is a library; nothing runs on its own. The tests are the executable `swarm_core_tests` under `ctest`, and `-DSWARM_CORE_BENCH=ON` adds `swarm_core_bench`.

## Docker and dev containers

`make shell` opens a shell in the `ghcr.io/swarm-routing/ns3-dev` image
with this repository at `/src`.

**Dev container** ([`.devcontainer/`](../.devcontainer/)): open the repository
in GitHub Codespaces or in VS Code ("Dev Containers: Reopen in Container"), or
run `devcontainer up --workspace-folder .`. It is an Ubuntu 24.04 for amd64 and
arm64, pinned by digest (how to bump it is beside the pin in
`devcontainer.json`), without ns-3. `post-create.sh` installs GCC 13 and 14,
Clang 18, CMake, clang-format 18 and Go, then builds `core/` and runs its
tests. `make check` and `make api-surface` work in it as they are.

## Lint and format

`make lint` (clang-format on any C++ files) and `make format`. Licence
headers: `make headers`, the org's `check-headers` gate.

## CI map

| Workflow | What it checks | Required |
| --- | --- | --- |
| `org-sync.yml` | the org-managed files match the pinned templates | yes (`check / org-sync`) |
| `licence.yml` | SPDX headers and the licence texts | yes (`headers / licence`) |
| `pr-title.yml` | the PR title is a lowercase Conventional Commit | yes (`title / title`) |
| `review-gate.yml` | CodeRabbit has reviewed the PR | yes (`review / coderabbit`) |
| `core.yml` | `core/` built and tested on GCC 13, GCC 14 and Clang 18 with warnings as errors, then under ASan + UBSan (`core (<compiler>)`), clang-format, the consumer check (`core checks`), all gated by `core`; `core/`'s C++ standard against ns-3's minimum; every libFuzzer target in `core/fuzz/` for 60 s (`cmake -S core -B build/fuzz -DSWARM_CORE_FUZZ=ON -DCMAKE_CXX_COMPILER=clang++`); MSVC on Windows | yes (`core`, `cxx-standard`, `fuzz`); MSVC no (`core (msvc, report-only)`) |
| `api-surface.yml` | `docs/api-surface.txt` is current, and nothing in it was removed or changed without a breaking mark; `make api-surface` regenerates it, `make api-surface-since REF=<tag>` compares it with a release's (both need `clang++-18`) | yes (`api-surface`) |
| `dco.yml` | an outside contributor signed off | no |
| `scorecard.yml`, `bestpractices-evidence.yml` | OpenSSF Scorecard; best-practices evidence | no |
| `settings-apply.yml`, `epics-changed.yml` | nudge the org's repo-settings and epic lists | no |

The required checks are the ones the `main` ruleset lists (`gh api
repos/swarm-routing/swarm-core/rules/branches/main`), applied from
`.github/org-sync.toml` `[settings]`.

## Release

Releases are cut on the maintainer's request through `release.yml`
([CHANGELOG.md](../CHANGELOG.md) lists them), as
[CONTRIBUTING "Cutting a release"](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md#cutting-a-release)
says.

## Troubleshooting

- `make check` fails fetching the org tooling: it needs network access to
  github.com.
