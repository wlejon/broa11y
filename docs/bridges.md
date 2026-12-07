# broa11y Model, Platform Bridges & Tests

This document details `broa11y`'s tree model, text indexing, terminal adapter,
platform accessibility bridges (AT-SPI 2, UI Automation, NSAccessibility),
build options, and test suites.

## Accessibility Model

The application owns a `Tree` of `Node`s carrying role, name, description,
states, bounds, an optional value range, text with caret and selection,
attributes, relations, and named actions:
- Every mutation emits an `Event` (property, state, bounds, value, caret,
  selection, children, focus, announcement).
- `TreeTransaction` batches changes into one event burst or rolls them back
  (removed nodes, including their handlers, are restored).
- Bridges never mutate the model directly. Screen-reader requests (press a
  button, set a value, move the caret, take focus) arrive at the node's
  `ActionHandler`; the application updates the tree and the tree's events drive
  platform notifications.

### Text & Terminal Grid

Text is UTF-8, and model caret, selection, and terminal offsets are UTF-8 byte
offsets. Each bridge converts as required:
- **AT-SPI 2**: counts Unicode characters.
- **UI Automation / NSAccessibility**: count UTF-16 code units.

Character, word, line, and paragraph boundaries are computed once in
`src/common/text_util` so every platform reports consistent units.
`TerminalAccessibility` exposes a terminal grid of rows (soft-wrapped or not)
as a single text node with cursor and selection (columns count characters).

### Header Overview

| Header | Contents |
| :--- | :--- |
| `types.h`, `role.h`, `state.h`, `action.h`, `events.h` | Model vocabulary, roles, states, actions, event types |
| `node.h`, `tree.h` | `Node`, `Tree`, `TreeTransaction` |
| `terminal.h` | `TerminalAccessibility` (grid -> text node mapping) |
| `bridge.h` | `Bridge`: base lifecycle interface (`initialize`, `shutdown`, `process_events`, `last_error`) |
| `linux_bridge.h`, `win_bridge.h`, `mac_bridge.h` | Platform-specific bridge implementations |
| `version.h` | Compile-time version macros (`BROA11Y_VERSION_*`) |
| `api.h` | Bronze JavaScript API registration entry point (`broa11y_api`) |
| `broa11y.h` | Master umbrella header (includes current platform bridge) |

## Platform Bridges

Each bridge compiles only on its own platform. When the required OS service is
unavailable, `initialize()` returns `false` and `last_error()` explains why.

| | Linux | Windows | macOS |
|---|---|---|---|
| **API** | AT-SPI 2 over D-Bus (`sd-bus`, `libsystemd`) | UI Automation server-side providers | NSAccessibility (`NSAccessibilityElement`) |
| **Needs** | Accessibility bus: `AT_SPI_BUS_ADDRESS`, or `org.a11y.Bus` on the session bus (`at-spi2-core`) | `WinBridgeConfig::hwnd`; `initialize()` on the window's thread, COM single-threaded apartment (STA) | `MacBridgeConfig::ns_view`; main thread; view forwards `accessibilityChildren`, `accessibilityHitTest:`, and `accessibilityFocusedUIElement` to bridge |
| **Request handling** | `process_events()`, on caller's thread (`poll_fd()` for poll loop) | Window message loop | Main run loop |
| **Exposes** | Accessible, Application, Component, Action, Text, EditableText, Value, Cache; registers via `Socket.Embed` | Invoke, Toggle, Value, RangeValue, Text (with text ranges) patterns; fragment navigation, hit testing, focus | Roles, labels, values, frames, children, press / increment / decrement, focus, text ranges, line queries |
| **Events** | `org.a11y.atspi.Event.Object` (`PropertyChange`, `StateChanged`, `ChildrenChanged`, `TextChanged`, `TextCaretMoved`, `TextSelectionChanged`, `BoundsChanged`, `Announcement`), `Event.Window` | Property-changed, focus, structure-changed, text, invoke, notification (`UiaRaiseNotificationEvent`) | `NSAccessibilityPostNotification` (focus, value, title, selected text, layout, created / destroyed, announcement) |

### Coordinates & Non-Goals

Node bounds are window-relative: client-area pixels on Windows, view points
with a top-left origin on macOS, and window-relative with optional global
screen offset via `LinuxBridgeConfig::window_origin` on Linux.

Explicitly not modelled:
- Per-glyph geometry (a text range's rectangle is its node's, and a point
  inside text maps to no offset)
- Text attributes
- Sentence boundaries (answered as lines)
- More than one selection
- Clipboard operations (`EditableText` Copy/Cut/Paste are refused; the
  application owns its clipboard)

## CMake Options & Dependency Resolution

- `BROA11Y_BUILD_TESTS`: Build tests (default `ON` when top-level, `OFF` when
  included via `add_subdirectory`).
- `BROA11Y_COVERAGE`: Instrument the build for `gcov` coverage (GCC/Clang).
- `BROA11Y_ENABLE_API`: Build the standalone Bronze JavaScript API (default
  `ON` when top-level; `bronze` with `brass` resolved from `../bronze` or
  fetched from GitHub `main` via `cmake/bro_deps.cmake`).

Ecosystem consumers declare `broa11y` via `bro_dependency()`: an existing
target wins, else `../broa11y`, else GitHub `main` fetched at configure
(`-DFETCHCONTENT_SOURCE_DIR_BROA11Y=<path>` overrides the path).

## Test Suite

Test assertions use `tests/check.h` (active in every configuration, no
`assert()`). Tests that cannot run in the current environment exit with code 77
and print the reason so `ctest` marks them skipped.

| Test | Platform | Target / Environment | Oracle |
|---|---|---|---|
| `test_tree`, `test_transaction`, `test_actions` | Everywhere | In-process | Navigation, hit testing, focus, cycle-free reparenting, commit/rollback (removed subtrees come back), actions only through handlers |
| `test_text_index` | Everywhere | In-process | UTF-8 / character / UTF-16 conversions, invalid input, unit boundaries |
| `test_terminal_a11y` | Everywhere | In-process | Grid as text, cursor and selection mapping, non-ASCII rows |
| `test_win_uia` | Windows | Hidden HWND + separate UIA client process | Hidden window serves providers; a second process using `IUIAutomation` (as Narrator does) reads the tree, drives Invoke / Toggle / Value / RangeValue / Text / focus, and checks property, structure, and notification events |
| `test_linux_atspi` | Linux | Private D-Bus session bus + `at-spi-bus-launcher` + `at-spi2-registryd` | Private session bus with real AT-SPI registry; a second process built on `libatspi` (Orca's library) discovers the app from desktop root, reads the tree, drives actions/values/text/selection/focus, and waits for events |
| `test_mac_bridge` | macOS | Real `NSWindow` + view | AppKit window traversal reaches tree; elements are read and driven through NSAccessibility protocol |
| `broa11y_test_api`, `broa11y_test_api_gc_stress` | Linux / Windows / macOS (when API enabled) | Bronze runtime | Bronze JavaScript bindings (`broa11y_api`) and GC stress/poison pass (`BRONZE_GC_STRESS=1;BRONZE_GC_POISON=1`) |

### Fixtures & CI Skipping

- **Windows UI Automation**: Exercises the provider against the real Windows
  `IUIAutomation` COM client API in a helper process.
- **Linux AT-SPI 2**: Spawns a private `dbus-daemon` session bus,
  `at-spi-bus-launcher`, and `at-spi2-registryd`. If `atspi-2` (`libatspi-dev`),
  `dbus-daemon`, or `at-spi-bus-launcher` is absent, `test_linux_atspi` exits
  77 (skipped) with the missing dependency printed.
- **macOS NSAccessibility**: Traverses the hierarchy in-process. Cross-process
  `AXUIElement` testing requires Accessibility permissions unavailable to
  headless CI runners, so notifications are verified in-process.
