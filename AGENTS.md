# broa11y: Agent Guide

## Role & API Surface
- **Role**: Cross-platform C++20 accessibility tree, transaction batching, terminal-grid text adapter, and native screen-reader bridges (Linux AT-SPI 2 via `sd-bus`, Windows UI Automation, macOS NSAccessibility).
- **Namespace**: `broa11y` (umbrella header `<broa11y/broa11y.h>`).
- **JS API status**: Ships optional `broa11y_api` (`BROA11Y_ENABLE_API`, `ON` top-level / `OFF` embedded) via `<broa11y/api.h>` and `src/api/`.
- **Consumers**: `bro` (UI trees and `<terminal>` accessibility).

## Build & Test
```bash
# Linux / macOS (Ninja)
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure

# Windows (MSVC / Visual Studio)
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
- Top-level Ninja builds set `BRO_COMPILE_JOBS` (default 4) and `BRO_LINK_JOBS` (default 2) job pools.
- `test_linux_atspi` spawns a private `dbus-daemon` + AT-SPI registry and runs `atspi_client`; skips (exit 77) if `atspi-2`, `dbus-daemon`, or `at-spi-bus-launcher` is absent.
- When `BROA11Y_ENABLE_API=ON` and `BRASS_HOST_BACKEND` is available, ctest runs `broa11y_test_api` and `broa11y_test_api_gc_stress`.

## CMake Targets & Options
- **Targets**: `broa11y` (alias `broa11y::broa11y`, static library) and optional `broa11y_api`.
- **Options**:
  - `BROA11Y_BUILD_TESTS` (`ON` top-level / `OFF` embedded): build the ctest suite.
  - `BROA11Y_ENABLE_API` (`ON` top-level / `OFF` embedded): build `broa11y_api`.
  - `BROA11Y_COVERAGE` (`OFF`): atomic gcov instrumentation (GCC/Clang, top-level only).

## Dependencies
- Core `broa11y`: zero sibling dependencies.
  - Linux: `libsystemd >= 246` (`sd-bus`, `PRIVATE`); tests optionally use `atspi-2`, `glib-2.0`, `gobject-2.0`.
  - Windows: `uiautomationcore`, `comctl32`, `ole32`, `oleaut32` (`PUBLIC`).
  - macOS: `AppKit` (`PUBLIC`, `OBJCXX` with `-fobjc-arc`).
- Optional `broa11y_api`: resolves `bronze` (`GITHUB wlejon/bronze`, pulling `brass`) via `cmake/bro_deps.cmake` (existing target → sibling `../<name>` → GitHub `main` head; no git submodules or commit pins).

## Directory Map
- `include/broa11y/`: public headers (`broa11y.h`, `api.h`, `version.h`, `tree.h`, `node.h`, `role.h`, `state.h`, `action.h`, `events.h`, `types.h`, `terminal.h`, `bridge.h`, `linux_bridge.h`, `win_bridge.h`, `mac_bridge.h`).
- `src/`: `common/`, `linux/` (AT-SPI 2), `win/` (UIA), `mac/` (NSAccessibility), and `api/`.
- `tests/`: core and hardening tests, `test_linux_atspi` + `atspi_client`, `test_win_uia` (`test_win_uia.cpp` + `test_win_uia_client.cpp`), `test_mac_bridge.mm`, and `test_a11y_api.cpp`.
- `docs/bridges.md`: accessibility model, platform bridges, and test matrix.

## Invariants
- Keep every source and documentation file strictly under 1,000 lines; decompose oversized files.
- Edit sibling dependencies in `../bronze` or `../brass`, never inside `_deps/<name>-src`.
- Bridges never mutate the `Tree` directly; screen-reader requests must route through each node's `ActionHandler`.
- Keep internal model text offsets in UTF-8 bytes; convert at bridge boundaries (Unicode chars for AT-SPI 2, UTF-16 code units for UIA/NSAccessibility).
- On Windows MSVC, keep the DLL CRT (`/MD`/`/MDd`) for `broa11y_api` compatibility with `bronze_runtime_shared.dll`.
