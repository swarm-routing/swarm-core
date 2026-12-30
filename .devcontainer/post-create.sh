#!/usr/bin/env bash
# Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
# SPDX-License-Identifier: MIT OR GPL-2.0-only
#
# Dev container post-create (#190): the compilers and tools CI uses, from Ubuntu
# 24.04's own packages, then core/ built and tested.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

packages=(
  cmake make git python3
  g++-13 g++ g++-14        # g++ is 13, the default
  clang-18 libclang-rt-18-dev  # with the sanitizers and libFuzzer
  clang-format             # 18, as CI
  golang-go                # make headers; it fetches the Go version go.mod names
)
# an Ubuntu mirror fails now and then
for try in 1 2 3; do
  sudo apt-get update -q --error-on=any && break
  [ "$try" -lt 3 ] || { echo "post-create: apt-get update failed 3 times" >&2; exit 1; }
  sleep $((try * 10))
done
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -q --no-install-recommends "${packages[@]}"

make test

cat <<'EOF'

>> core/ is built and tested. From here:

     make test                      # after an edit
     make check                     # everything CI gates on, before a push
     CXX=clang++-18 cmake -S core -B build/clang   # another compiler (or g++-14)
EOF
