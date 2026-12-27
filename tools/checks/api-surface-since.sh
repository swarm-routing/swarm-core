#!/usr/bin/env bash
# Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
# SPDX-License-Identifier: MIT OR GPL-2.0-only
#
# api-surface-since.sh <ref>: nothing in the API record (docs/api-surface.txt)
# was removed or changed since <ref>, a release tag such as v2.3.0, and the
# record is current (docs/api-policy.md "The API record"; swarm-routing/swarm-core#178). Run it as
# `make api-surface-since REF=<ref>`, which refreshes the org's script in
# ORG_DIR first. Needs clang++-18. A ref that does not exist, or has no record,
# is an error, not a pass.
set -euo pipefail

record=docs/api-surface.txt
ref=${1:-}
[ -n "$ref" ] || { echo "api-surface-since: pass a ref: make api-surface-since REF=v2.3.0" >&2; exit 2; }
org=${ORG_DIR:-$HOME/.cache/swarm-routing/dotgithub}

git rev-parse --quiet --verify --end-of-options "$ref^{commit}" > /dev/null \
  || { echo "api-surface-since: no commit $ref here (a tag may need: git fetch --tags)" >&2; exit 2; }
base=$(mktemp)
trap 'rm -f "$base"' EXIT
git show "$ref:$record" > "$base" 2> /dev/null && [ -s "$base" ] \
  || { echo "api-surface-since: $ref has no $record" >&2; exit 2; }

python3 -I "$org/tools/checks/check-api-surface.py" check --strict --base-snapshot "$base"
