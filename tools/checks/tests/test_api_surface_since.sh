#!/usr/bin/env bash
# Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
# SPDX-License-Identifier: MIT OR GPL-2.0-only
#
# api-surface-since.sh in a throwaway clone of this checkout's HEAD: the same
# record passes, a frozen item the ref had and HEAD has not fails, an
# experimental one passes, and a ref without a record, or no ref, is an error
# (swarm-routing/swarm-core#178). Needs clang++-18 and the org's script in ORG_DIR (`make org-tools`).
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git clone -q "$(git -C "$here" rev-parse --show-toplevel)" "$work/repo"
cd "$work/repo"
export GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@localhost
export GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@localhost
record=docs/api-surface.txt

# tag <name>: the working tree's record as a commit of its own; HEAD stays
tag() {
  git add -A docs
  git update-ref "refs/tags/$1" "$(git commit-tree -p HEAD -m "$1" "$(git write-tree)")"
  git reset -q --hard
}
frozen=$(grep -m1 '^core ' "$record")
echo "$frozen removed-since" >> "$record"; tag had-frozen
echo "experimental $frozen removed-since" >> "$record"; tag had-experimental
rm "$record"; tag no-record

failed=0
expect() {  # <exit code> <text in the output> <ref>
  local rc=0 out
  out=$("$here/../api-surface-since.sh" "$3" 2>&1) || rc=$?
  if [ "$rc" = "$1" ] && grep -qF -- "$2" <<< "$out"; then
    echo "ok: ref '$3' exits $rc"
  else
    echo "FAIL: ref '$3' exited $rc, not $1 with '$2':"; echo "$out"; failed=1
  fi
}
expect 0 "nothing removed or changed" HEAD
expect 1 "1 API item(s) removed or changed" had-frozen
expect 0 "nothing removed or changed" had-experimental
expect 2 "has no $record" no-record
expect 2 "no commit no-such-ref" no-such-ref
expect 2 "pass a ref" ""
exit "$failed"
