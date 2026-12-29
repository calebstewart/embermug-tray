# The app confined with NixPak: a drop-in for the package, whose
# bin/embermug-tray starts the Strata frontend inside the sandbox.
{
  lib,
  pkgs,
  nixpak,
  package,
  # Strata and the portals read the app id from the sandbox's .flatpak-info, so
  # it must be the one the app registers its tile with.
  appId,
  # The generated tray.conf, or null if the app keeps its own.
  settingsFile ? null,
}:
let
  # There is no tray in here, so make the bare command start the right frontend.
  app =
    pkgs.runCommandLocal "embermug-tray-strata"
      {
        nativeBuildInputs = [ pkgs.makeBinaryWrapper ];
        meta.mainProgram = "embermug-tray";
      }
      ''
        makeWrapper ${lib.getExe' package "embermug-tray"} $out/bin/embermug-tray \
          --add-flags ${lib.escapeShellArg "--frontend strata --app-id ${appId}"}
      '';

  sandboxed = nixpak.lib.nixpak { inherit lib pkgs; } {
    config =
      { sloth, ... }:
      let
        configDir = sloth.concat' sloth.xdgConfigHome "/embermug";
      in
      {
        app.package = app;
        flatpak.appId = appId;

        dbus.policies = {
          ${appId} = "own";
          "art.calebstew.Strata.Tiles" = "talk";
          "org.freedesktop.portal.Desktop" = "talk";
        };

        # Pairing (Device1.Pair) and changing properties, such as turning the
        # adapter off, are left out on purpose.
        dbus.system.rules = {
          call."org.bluez" = [
            "org.freedesktop.DBus.ObjectManager.GetManagedObjects"
            "org.freedesktop.DBus.Properties.Get"
            "org.freedesktop.DBus.Properties.GetAll"
            "org.bluez.Adapter1.StartDiscovery"
            "org.bluez.Adapter1.StopDiscovery"
            "org.bluez.Adapter1.SetDiscoveryFilter"
            "org.bluez.Device1.Connect"
            "org.bluez.Device1.Disconnect"
            "org.bluez.GattCharacteristic1.*"
            "org.bluez.GattDescriptor1.*"
          ];
          broadcast."org.bluez" = [ "*" ];
        };

        bubblewrap = {
          # A network namespace of its own also rules out raw Bluetooth sockets.
          network = false;
          # Only the app's own closure, not every package and generated file.
          bindEntireStore = false;
          # Keeps the app from typing into a terminal it was started from.
          newSession = true;

          # QApplication needs a platform, and there is no display socket.
          env.QT_QPA_PLATFORM = "offscreen";
          # Qt logs to journald when stderr isn't a terminal, but its socket is
          # not in here, so the log would be lost. The unit's stderr goes to the
          # journal anyway.
          env.QT_FORCE_STDERR_LOGGING = "1";

          # Writable, because choosing a mug saves device.address. The directory
          # may not exist yet, and bwrap skips a missing one.
          bind.rw = lib.optional (settingsFile == null) (sloth.mkdir configDir);
          # A generated tray.conf is a chain of links into the store, which is
          # not in here. Nothing could be saved to it anyway, so bind the file
          # itself in place of the directory.
          bind.ro = lib.optional (settingsFile != null) [
            "${settingsFile}"
            (sloth.concat' configDir "/tray.conf")
          ];
        };
      };
  };
in
sandboxed.config.script
