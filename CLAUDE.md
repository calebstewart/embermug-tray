# Claude Code Instructions

This is **embermug-tray**, a Linux system tray application for controlling Ember Mug smart mugs via Bluetooth Low Energy.

## Project Structure

```
embermug-tray/
├── lib/                      # Core Ember library (static)
│   ├── include/ember/        # Public headers (mug.h, types.h, ember.h)
│   ├── src/                  # Implementation (mug.cpp, service.cpp, constants.h)
│   └── CMakeLists.txt
├── app/                      # Qt6 tray / Strata tile application
│   ├── src/                  # mugsession, notifier, trayfrontend, stratatile, background,
│   │                         # mugstate + tilestate + portalnotice (pure),
│   │                         # devicemonitor, connectionmanager
│   ├── resources/            # Icons and Qt resources
│   └── CMakeLists.txt
├── tests/                    # Qt Test unit tests
│   ├── test_types.cpp        # Type conversion tests
│   ├── test_mug.cpp          # Mug static method tests
│   ├── test_transitions.cpp  # Notification rules, presets, formatting
│   ├── test_tilestate.cpp    # Strata tile dictionary
│   ├── test_portalnotice.cpp # Portal notification payload and fallback rule
│   └── CMakeLists.txt
└── nix/                      # Nix package, home-manager module and NixPak sandbox
```

## Technology Stack

- **Language:** C++17
- **Framework:** Qt6 (Core, DBus, Widgets, Bluetooth, Svg)
- **Build:** CMake 3.16+ with Ninja
- **Testing:** Qt Test framework
- **Analysis:** Clang-Tidy with Clazy checks

## Building and Testing

```bash
# Enter dev shell (provides all dependencies)
nix develop

# Configure and build
cmake -B build -G Ninja
cmake --build build

# Run tests
ctest --test-dir build

# Run clang-tidy
clang-tidy -p build lib/src/*.cpp app/src/*.cpp
```

## Build Targets

| Target | Type | Description |
|--------|------|-------------|
| `ember` | Static library | Core BLE communication library |
| `embermug-app-core` | Static library | Frontend-independent state and rules (mugstate, tilestate, portalnotice) |
| `embermug-tray` | Executable | System tray / Strata tile application |
| `test_types` | Test executable | Type/conversion unit tests |
| `test_mug` | Test executable | Mug class unit tests |
| `test_transitions` | Test executable | Notification rule unit tests |
| `test_tilestate` | Test executable | Strata tile dictionary unit tests |
| `test_portalnotice` | Test executable | Portal notification payload unit tests |

## Code Style

### Qt Conventions

- Use `Q_OBJECT` macro for signal/slot classes
- Use `Q_PROPERTY` with `NOTIFY` signals for observable state
- Use `Q_DISABLE_COPY_MOVE` on QObject subclasses
- Prefix member variables with `m_`
- Use `QStringLiteral()` for compile-time string constants

### Modern C++

- Use `[[nodiscard]]` on getters
- Use `std::optional` for nullable values
- Use `constexpr` for compile-time constants
- Prefer `auto` for complex types, explicit types for primitives

### Documentation

- Use Doxygen-style comments (`/** @brief */`) for public API
- Document parameters with `@param` and return values with `@return`

### Clang-Tidy

All warnings are treated as errors. The configuration enables:
- `bugprone-*`, `cppcoreguidelines-*`, `modernize-*`, `performance-*`, `readability-*`, `clazy-*`

Disabled checks are Qt-specific accommodations (see `.clang-tidy`).

## Architecture Overview

### Library Layer (`lib/`)

**Mug** (`mug.h`): High-level interface to an Ember Mug
- Properties: temperature, battery, liquid state, heating status, LED color
- Methods: `initialize()`, `setTargetTemperature()`, `setColor()`, `refresh()`
- Signals for all state changes

**Service** (`service.h`): Internal BLE characteristic handler
- Manages service discovery and characteristic subscriptions
- Handles raw BLE read/write operations
- Emits parsed data via signals

**Types** (`types.h`): Enums and value types
- `TempUnit`, `LiquidState`, `BatteryState`, `MugEvent`
- `MugColor` struct with RGBA values

### Application Layer (`app/`)

The mug logic is separate from the presentation. `main.cpp` builds one
`MugSession` and one `Notifier`, plus the frontends that `--frontend tray|strata|both`
asks for (default `tray`).

**MugSession**: The mug as every frontend sees it
- Auto-connect (preferred address → preferred name → first mug), `device.*` settings
- 2-second refresh timer, `snapshot()` / `devices()` for frontends
- Turns state transitions into `notice(Notice)` using the pure rules in `mugstate.h`
- Scans while no mug is connected, or while a frontend asks via `setScanInterest()`

**Notifier**: The only sender of desktop notifications
- Calls `org.freedesktop.portal.Notification.AddNotification` over QtDBus, so it
  works with no tray icon and sends each notice once with both frontends
- Falls back to `org.freedesktop.Notifications.Notify` only when the portal or
  its Notification interface doesn't exist; other errors are logged, not retried,
  so nothing is sent twice
- The payload and the fallback rule are pure functions in `portalnotice.h`

**TrayFrontend**: System tray icon, context menu and tooltip
- Dynamic icon rendering based on temperature and battery
- Device selection and temperature preset menus

**StrataTile**: Strata overlay tile (`art.calebstew.Strata.Tiles1` external tile API)
- Owns the bus name equal to the app id (`--app-id`, default `art.calebstew.EmberMugTray`)
- Registers the `menu` tile `mug`; the dictionary comes from `tilestate.h`
- Accepts `Action`/`Approval` only from the owner of the Strata name;
  registers again when that owner changes

**Background**: Running with no window in a sandbox
- When `/.flatpak-info` exists, calls the portal's `RequestBackground` once at startup

**ConnectionManager**: BLE connection lifecycle
- Manages `QLowEnergyController` connections
- 10-second initialization timeout
- Reconnection handling

**DeviceMonitor**: Bluetooth device discovery
- Periodic scanning for Ember Mugs
- Filtering by name prefix and service UUID

## Notifications

`MugSession` decides when to notify (`Notices::*` in `mugstate.h`) and `Notifier`
sends them over D-Bus, whichever frontends run: through the desktop portal
(`org.freedesktop.portal.Notification`), or `org.freedesktop.Notifications` where
there is no portal.

| Event | Title | Severity | Topic |
|-------|-------|----------|-------|
| Mug connected | "Mug Connected" | Information | `connection` |
| Mug disconnected | "Mug Disconnected" | Warning | `connection` |
| Target temperature reached | "Target Temperature Reached" | Information | `heating` |
| Heating started | "Heating Started" | Information | `heating` |
| Heating stopped | "Heating Stopped" | Information | `heating` |
| Started charging | "Charging" | Information | `charging` |
| Removed from charger | "Not Charging" | Information | `charging` |
| Battery fully charged | "Fully Charged" | Information | `charging` |
| Battery low | "Battery Low" | Warning | `battery-level` |
| Battery critical | "Battery Critical" | Critical | `battery-level` |

With the portal:

- **Ids:** the topic is the notification id, so a newer notice replaces an open one
  on the same topic only. The `show-as-new` hint makes the replacement appear as a
  new notification instead of a silent edit. Version 1 portals reject that key, so
  `Notifier` reads the interface version first.
- **Priorities:** Information and Warning are `normal`, Critical is `urgent`.
- **Expiry:** none; the portal has no timeout. The fallback expires after 10 seconds.
- **App id:** the portal takes it from the sandbox or the `app-<AppID>.service` unit
  name (and needs the matching desktop entry), not from the app. Started from a
  terminal, notices carry no app id, or the terminal's.

Battery threshold notifications are configurable via QSettings (read-only):

| Key | Default | Description |
|-----|---------|-------------|
| `notifications.batteryLow` | `20` | Low battery warning threshold (%) |
| `notifications.batteryCritical` | `5` | Critical battery alert threshold (%) |

## Sandbox

`services.embermug-tray.sandbox.enable` (Strata frontend only) swaps the package for
the NixPak one in `nix/sandbox.nix`. Its D-Bus rules list each BlueZ method, so a new
BlueZ call in the app, or in a Qt upgrade, needs a rule there. `Device1.Pair` and
`Properties.Set` are left out on purpose.

## BLE Protocol Reference

For low-level Bluetooth protocol details (characteristic UUIDs, data formats, push events), invoke the skill:

```
/ember-mug-ble-protocol
```

This provides documentation on:
- Service and characteristic UUIDs
- Temperature encoding (uint16, value × 100)
- Battery data format
- Liquid state codes
- Push event notifications
- LED color RGBA format

## Validation Checklist

Before committing changes:

1. **Build succeeds:** `cmake --build build`
2. **Tests pass:** `ctest --test-dir build`
3. **Clang-tidy clean:** `clang-tidy -p build <modified-files>`

## Key Constants

| Constant | Value |
|----------|-------|
| Service UUID | `fc543622-236c-4c94-8fa9-944a3e5353fa` |
| Min temp (C) | 50.0 |
| Max temp (C) | 62.5 |
| Min temp (F) | 120.0 |
| Max temp (F) | 145.0 |
