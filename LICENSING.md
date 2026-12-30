# Licensing

Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing).
Licensed per directory, as AntHocNet
([LICENSING.md](https://github.com/swarm-routing/AntHocNet/blob/main/LICENSING.md),
[ADR-0028](https://github.com/swarm-routing/AntHocNet/blob/main/docs/adr/0028-core-is-dual-licensed.md)).

| Path | Licence |
|------|---------|
| `*` | `MIT OR GPL-2.0-only` |
| `core/` (the primitives, testbench, tests, benchmarks, fuzz targets; also [`core/LICENSE`](core/LICENSE)) | `MIT OR GPL-2.0-only` |
| `tools/` (checks, bench comparison, release packaging) | `MIT OR GPL-2.0-only` |
| `docs/` | `MIT OR GPL-2.0-only` |
| `.devcontainer/` (the dev container) | `MIT OR GPL-2.0-only` |

<!-- org-sync:begin licence-texts -->
Texts: [`LICENSE`](LICENSE) (GPL-2.0) and [`LICENSE-MIT`](LICENSE-MIT) (the
MIT option). Each source file states its licence in its
`SPDX-License-Identifier` line; CI checks it
(`swarm-routing/.github` `cmd/check-headers`; locally `make headers`).
<!-- org-sync:end licence-texts -->
