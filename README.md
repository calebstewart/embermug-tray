# EmberMug Tray

A Linux system tray application for [Ember Mug](https://ember.com/) smart mugs. Monitor and control your mug's temperature directly from your desktop.

## Features

- System tray integration with temperature display
- Optional tile in [Strata](https://github.com/calebstewart/strata)'s overlay, instead of or beside the tray icon
- Bluetooth LE connectivity
- Real-time temperature monitoring
- Target temperature control
- Desktop notifications for mug events (via the desktop portal, or D-Bus org.freedesktop.Notifications where there is none)

## Requirements

- Qt 6 (Core, DBus, Widgets, Bluetooth, Svg)
- CMake 3.16+
- C++17 compiler
- Linux with Bluetooth LE support

## Building

### With Nix (recommended)

```bash
nix build
```

### With CMake

```bash
cmake -B build -G Ninja
cmake --build build
```

## Installation

### NixOS / Home Manager

Add the flake to your inputs:

```nix
{
  inputs.embermug-tray.url = "github:your-username/embermug-tray";
}
```

Enable the service in your home-manager configuration:

```nix
{
  imports = [ inputs.embermug-tray.homeManagerModules.default ];

  services.embermug-tray = {
    enable = true;

    # Optional: configure settings
    settings = {
      notifications = {
        batteryLow = "25";
        batteryCritical = "10";
      };
    };
  };
}
```

This will install the application and set up a systemd user service that starts automatically with your graphical session.

### Module Options

| Option | Default | Description |
|--------|---------|-------------|
| `enable` | `false` | Install and run the service |
| `package` | this flake's package | The package to run |
| `frontend` | `"tray"` | `"tray"`, `"strata"` or `"both"`: where to show the mug |
| `strata.appId` | `"art.calebstew.EmberMugTray"` | App id with every frontend: names the systemd unit and desktop entry, and is the Strata tile's session bus name |
| `sandbox.enable` | `false` | Run the app in a sandbox; needs `frontend = "strata"` (see [Sandbox](#sandbox)) |
| `settings` | `{ }` | Written to `~/.config/embermug/tray.conf` (see below) |

### Service Name

The user service is `app-<strata.appId>.service`, by default `app-art.calebstew.EmberMugTray.service`. A `-` in the app id is written as `\x2d` in the unit name. The module also installs a matching desktop entry, hidden from menus, so xdg-desktop-portal can identify the app.

```bash
systemctl --user status app-art.calebstew.EmberMugTray
journalctl --user -u app-art.calebstew.EmberMugTray
```

The service used to be called `embermug-tray.service`, and that name is gone. If you refer to it anywhere (`systemd.user.services` overrides, drop-ins, scripts, `journalctl --user -u`), change it to the new name. Logs from before the rename stay under the old one.

### Available Settings

| Section | Key | Default | Description |
|---------|-----|---------|-------------|
| `device` | `address` | (none) | Preferred mug Bluetooth address |
| `notifications` | `batteryLow` | `20` | Battery percentage for low warning |
| `notifications` | `batteryCritical` | `5` | Battery percentage for critical alert |

### Manual

```bash
cmake --install build --prefix ~/.local
```

## Device Setup

Before the tray application can connect to your Ember Mug, you must pair the mug with your system's Bluetooth stack. The application discovers and connects to already-paired devices—it does not handle initial pairing.

### Pairing Mode

To put your Ember Mug in pairing mode:

1. Ensure the mug is on its charging coaster
2. Hold down the button on the bottom of the coaster for 5-6 seconds
3. The LED will flash blue, indicating the mug is discoverable

### Using bluetoothctl (CLI)

```bash
bluetoothctl
```

Once in the bluetoothctl shell:

```
[bluetooth]# scan on
```

Wait for your Ember Mug to appear (look for "Ember Ceramic Mug" or similar):

```
[NEW] Device AA:BB:CC:DD:EE:FF Ember Ceramic Mug
```

Then pair and trust the device:

```
[bluetooth]# pair AA:BB:CC:DD:EE:FF
[bluetooth]# trust AA:BB:CC:DD:EE:FF
[bluetooth]# scan off
[bluetooth]# exit
```

### Using a GUI Bluetooth Manager

You can also use your desktop environment's Bluetooth settings (GNOME Settings, KDE Bluedevil, Blueman, etc.). Simply put the mug in pairing mode and connect to it through the GUI. The tray application will be able to discover any mug that has been paired with your system.

## Strata Tile

With `frontend = "strata"` (or `"both"`), the app adds a tile to [Strata](https://github.com/calebstewart/strata)'s overlay through Strata's external tile D-Bus API. The tile shows the mug's name, its current and target temperature, the liquid state and the battery. Opening its list shows the temperature presets and the nearby mugs, and picking a row sets the target or switches mugs.

```nix
services.embermug-tray = {
  enable = true;
  frontend = "both"; # tray icon and Strata tile
};
```

The first time it registers, Strata asks whether to allow the tile. To place it and skip that prompt, name it in your Strata configuration:

```nix
programs.strata.overlay.tiles = [
  "network"
  "external:art.calebstew.EmberMugTray/mug"
  "external"
];
```

If Strata isn't running yet, the app waits for it, and it registers the tile again whenever strata-core restarts. Notifications are sent once, whichever frontends are enabled.

Outside home-manager, pass the same choice on the command line:

```bash
embermug-tray                    # tray icon only (default)
embermug-tray --frontend strata  # Strata tile only
embermug-tray --frontend both
```

## Sandbox

The home-manager module can run the app in a [NixPak](https://github.com/nixpak/nixpak) sandbox. It is off by default, and only works with the Strata frontend: with `"tray"` or `"both"`, evaluation fails.

```nix
services.embermug-tray = {
  enable = true;
  frontend = "strata";
  sandbox.enable = true;
};
```

Inside it, the app has:

- **Files:** `~/.config/embermug`, writable, and the store paths it needs to run. If you set `settings`, it gets only that generated file, read-only.
- **Session bus:** its own name, Strata's tiles and the desktop portals.
- **System bus:** the BlueZ calls for scanning, connecting, and reading and writing the mug.
- **No** network, display socket or raw Bluetooth sockets.

Good to know:

- **Pair the mug first** (see [Device Setup](#device-setup)). The sandboxed app cannot pair one.
- **Stopping it from the desktop** lasts until you start the service again or log in again. systemd doesn't restart the app after exit codes 137 and 143, so it also stays stopped if the system kills it for running out of memory. It does restart after a crash.
- The installed `embermug-tray` command is the sandboxed app too, with the Strata frontend.

It does not protect against everything. The app can still:

- see every Bluetooth device BlueZ knows, connect to or disconnect them, and read and write their GATT characteristics;
- call any desktop portal, though portals ask you before most sensitive actions;
- read the environment variables of your systemd user session.

There is no system call filter, so a kernel bug could be a way out. And the sandbox doesn't stop other, unsandboxed programs from posing as this app.

## Configuration

The application uses QSettings for persistent configuration. On Linux, settings are stored in `~/.config/embermug/tray.conf`.

## Development

Enter the development shell:

```bash
nix develop
```

Run tests:

```bash
cmake -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build
```

## Credits

The coffee mug icon is from [Zondicons](https://github.com/dukestreetstudio/zondicons) ([commit e5901f4](https://github.com/dukestreetstudio/zondicons/tree/e5901f49e88d05cfddd788161e9f6acd6af90cc7)), licensed under MIT.

## License

MIT License. See [LICENSE](LICENSE) for details.
