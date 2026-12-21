# broa11y

[![CI](https://github.com/wlejon/broa11y/actions/workflows/ci.yml/badge.svg)](https://github.com/wlejon/broa11y/actions/workflows/ci.yml)

Cross-platform C++20 accessibility tree and native screen-reader bridges:
AT-SPI 2 on Linux (Orca), UI Automation on Windows (Narrator, NVDA, JAWS), and
NSAccessibility on macOS (VoiceOver), plus a text model for terminal grids.
Standalone library with no core dependency on `bro` or `bronze`.

Part of the **[bro ecosystem](https://github.com/wlejon/bro/blob/main/docs/ecosystem.md)**,
bridging UI hierarchies and `<terminal>` elements to OS assistive technologies.

## Platforms & Bridges

| Platform | Native API | Dispatch | System Requirements |
|---|---|---|---|
| **Linux** | AT-SPI 2 over D-Bus (`sd-bus`) | `poll_fd()` + `process_events()` | `libsystemd` >= 246, `at-spi2-core` |
| **Windows** | UI Automation server providers | Window message loop (STA) | `UIAutomationCore`, `comctl32`, `ole32`, `oleaut32` |
| **macOS** | `NSAccessibilityElement` | Main run loop | `AppKit` (Objective-C++ ARC) |

The application owns a `Tree` of `Node`s and updates it directly or via
`TreeTransaction`. Screen-reader actions invoke each node's `ActionHandler`;
bridges never mutate the tree themselves.

## Quick Start

```cpp
#include <broa11y/broa11y.h>

broa11y::Tree tree;
auto* win = tree.create_node_with_role(broa11y::Role::Window, 1);
win->set_name("Editor");
win->set_bounds({0, 0, 800, 600});

auto* run = tree.create_node_with_role(broa11y::Role::Button, 2);
tree.reparent_node(2, 1);
run->set_name("Run");
run->set_bounds({10, 10, 80, 28});
run->add_action({.name = std::string(broa11y::kActionActivate), .description = "Runs", .key_binding = "F5"});
run->set_action_handler([&](broa11y::NodeId, std::string_view action, const broa11y::ActionParams&) {
    if (action != broa11y::kActionActivate) return false;
    start_run();
    tree.announce("Run started");
    return true;
});

broa11y::LinuxBridge bridge({.app_name = "editor"}); // WinBridge / MacBridge elsewhere
if (!bridge.initialize(&tree)) log("accessibility off: " + bridge.last_error());
// UI loop: poll bridge.poll_fd(), then bridge.process_events()
```

## Building

Requires CMake 3.24+ and a C++20 compiler. On Linux, install `libsystemd-dev`
(Debian/Ubuntu) or `systemd-libs` (Arch); integration tests also use
`dbus-daemon`, `at-spi-bus-launcher`, `at-spi2-registryd`, and `libatspi-dev`.

```bash
# Linux / macOS
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure
```

```powershell
# Windows (MSVC)
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Consuming in CMake

```cmake
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/bro_deps.cmake)
bro_dependency(broa11y)
target_link_libraries(your_target PRIVATE broa11y::broa11y)
```

Options:
- `BROA11Y_BUILD_TESTS`: build the `ctest` suite (`ON` when top-level, `OFF` when embedded).
- `BROA11Y_ENABLE_API`: build `broa11y_api`, the standalone Bronze JS binding (`ON` when top-level, resolving `bronze` via `bro_dependency()`).
- `BROA11Y_COVERAGE`: enable atomic `gcov` instrumentation on GCC/Clang (`OFF`, top-level only).

## Documentation

- [Model, Platform Bridges & Tests](docs/bridges.md): node/event/text model,
  terminal grid mapping, header table, AT-SPI / UIA / NSAccessibility details,
  coordinate spaces, non-goals, and test matrix.

## License

[MIT](LICENSE)
