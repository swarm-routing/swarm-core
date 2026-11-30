# Install swarm-core

What a user installs from this repository: `core/`, the simulator-free C++
library that every swarm-routing protocol core builds on, as the CMake package
`swarm-core` (target `swarm::core`) or the vcpkg port `swarm-core`. swarm-core
has no ns-3 module; the ns-3 adapter is swarm-routing/swarm-adapter-ns3, which
builds on a swarm-core release.

## Supported platforms

| Part | Platform | Compiler, C++ standard | CMake | Simulator |
|------|----------|------------------------|-------|-----------|
| `core/` | Linux x64 (Ubuntu 24.04, as CI) | GCC 13, GCC 14 or Clang 18, C++23 | 3.20 | none |

CI also builds `core/` with MSVC on Windows, report-only (`core (msvc, report-only)`).

## Linux through vcpkg (manifest mode)

The C++ core is published as a port in the org's registry,
[swarm-routing/vcpkg-registry](https://github.com/swarm-routing/vcpkg-registry);
every release opens its port PR (`vcpkg-ports` of the release workflow).
Install vcpkg once:

```bash
git clone https://github.com/microsoft/vcpkg.git "$HOME/vcpkg"
"$HOME/vcpkg/bootstrap-vcpkg.sh" -disableMetrics
export VCPKG_ROOT="$HOME/vcpkg"
```

Then, in your project, declare the dependency. `vcpkg.json`:

```json
{
  "name": "my-simulation",
  "version": "0.1.0",
  "dependencies": ["swarm-core"]
}
```

`vcpkg-configuration.json` takes the port from the org's registry and
vcpkg's helper ports from the builtin one; each `baseline` is a commit of
that registry (`git -C "$VCPKG_ROOT" rev-parse HEAD` for the builtin one,
the registry's `main` for ours):

```json
{
  "default-registry": {
    "kind": "builtin",
    "baseline": "<vcpkg commit>"
  },
  "registries": [
    {
      "kind": "git",
      "repository": "https://github.com/swarm-routing/vcpkg-registry",
      "baseline": "<vcpkg-registry commit>",
      "packages": ["swarm-core"]
    }
  ]
}
```

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.20)
project(my-simulation CXX)
set(CMAKE_CXX_STANDARD 23)
find_package(swarm-core CONFIG REQUIRED)
add_executable(my-simulation main.cc)
target_link_libraries(my-simulation PRIVATE swarm::core)
```

Configure with the vcpkg toolchain, which installs the manifest's ports
first:

```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build -j
```

A minimal `main.cc` that uses the library. The installed headers are included
by their bare names, as `core/` includes them:

```cpp
#include "swarm-pheromone-table.h"
#include "swarm-selection.h"

#include <cstdio>

namespace {
struct FixedRng : swarm::core::IRng {
    double uniform() override { return 0.5; }
    int uniformInt(int) override { return 0; }
};
}  // namespace

int main() {
    swarm::core::PheromoneTable table(16);
    table.set(/*dest=*/9, /*neighbor=*/1, 1.0);
    table.set(9, 2, 3.0);
    FixedRng rng;
    std::printf("next hop toward 9: %d\n", swarm::core::selectNextHop(table, 9, 1.0, rng));
}
```

It prints `next hop toward 9: 2`: with the generator fixed at 0.5 the roulette
lands on neighbour 2, whose pheromone is the larger.

## Without vcpkg

From a swarm-core checkout, install `core/` to a prefix:

```bash
cmake -S core -B build/core -DCMAKE_INSTALL_PREFIX="$HOME/swarm-core-install"
cmake --build build/core -j
cmake --install build/core
```

then, from your own project's directory (the swarm-core checkout has no
top-level `CMakeLists.txt`), point the project at the prefix:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/swarm-core-install"
```

or add it to your own `CMakeLists.txt` without installing it:

```cmake
include(FetchContent)
FetchContent_Declare(swarm-core GIT_REPOSITORY https://github.com/swarm-routing/swarm-core.git
                     GIT_TAG v2.2.0 SOURCE_SUBDIR core)
FetchContent_MakeAvailable(swarm-core)
```

## ns-3

swarm-core is not an ns-3 module and installs nothing into ns-3. The ns-3
adapter, swarm-routing/swarm-adapter-ns3, depends on a swarm-core release and
carries the ns-3 install steps.

## OMNeT++

Not supported yet: swarm-adapter-omnet adds it.

## Known simulator bugs

<!-- org-sync:begin known-bugs -->
This repository does not build on ns-3: the org's [ns-3 bug register](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-bugs.md)
does not apply to it (swarm-routing/.github#961).
<!-- org-sync:end known-bugs -->

## Troubleshooting

- `find_package(swarm-core CONFIG)` cannot find the package: add the install
  prefix to `CMAKE_PREFIX_PATH`, or configure with the vcpkg toolchain file.
- A compile error from the library's headers: `core/` builds as C++23
  (`CMAKE_CXX_STANDARD 23`); use GCC 13 or newer or Clang 18, and set
  `CMAKE_CXX_STANDARD` to 23 in your project.
- `#include <swarm-core/...>` is not found: the installed headers are
  included by their bare names (`"swarm-selection.h"`).
