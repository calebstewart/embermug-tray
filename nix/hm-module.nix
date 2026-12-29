{ self, nixpak }:
{ config, lib, pkgs, ... }:
let
  cfg = config.services.embermug-tray;

  # systemd's name for an app's unit is app-<AppID>.service, and "-" separates
  # its parts, so one inside the id is escaped. xdg-desktop-portal reads the app
  # id back from this name, as Qt registers none unless a desktop file name is set.
  unitName = "app-${lib.replaceStrings [ "-" ] [ "\\x2d" ] cfg.strata.appId}";

  # What the unit, the desktop entry and the installed command all run.
  package =
    if cfg.sandbox.enable then
      import ./sandbox.nix {
        inherit lib pkgs nixpak;
        inherit (cfg) package;
        inherit (cfg.strata) appId;
        settingsFile =
          if cfg.settings != { } then config.xdg.configFile."embermug/tray.conf".source else null;
      }
    else
      cfg.package;

  # NixPak's launcher doesn't handle SIGTERM, so `systemctl stop` leaves its
  # instance directory behind, and xdg-desktop-portal goes on listing the app as
  # running. Other sandboxed apps keep theirs in the same place, and this app may
  # also run outside the unit, so remove only this app's dead instances.
  cleanUpInstances = pkgs.writeShellScript "embermug-tray-clean-up-instances" ''
    shopt -s nullglob
    for dir in "$XDG_RUNTIME_DIR"/.flatpak/nixpak-app-*; do
      ${lib.getExe pkgs.gnugrep} -sqxF ${lib.escapeShellArg "name=${cfg.strata.appId}"} "$dir/info" || continue
      if [[ -e $dir/bwrapinfo.json && $(< "$dir/bwrapinfo.json") =~ \"child-pid\":\ *([0-9]+) ]] &&
        kill -0 "''${BASH_REMATCH[1]}" 2> /dev/null; then
        continue
      fi
      id=''${dir##*/nixpak-app-}
      ${lib.getExe' pkgs.coreutils "rm"} -rf -- "$dir" \
        "$XDG_RUNTIME_DIR/nixpak-bus-$id" "$XDG_RUNTIME_DIR/nixpak-system-bus-$id"
    done
  '';
in
{
  options.services.embermug-tray = {
    enable = lib.mkEnableOption "EmberMug Tray system tray application";

    # Not mkPackageOption: that takes an attribute *path* into pkgs and resolves
    # it while the option is declared, so handing it this derivation forced the
    # package for every platform that merely imports the module (and made the
    # defaultText a derivation, which breaks option docs). A plain default is
    # only evaluated when the option is read, i.e. when the service is enabled.
    package = lib.mkOption {
      type = lib.types.package;
      default = self.packages.${pkgs.stdenv.hostPlatform.system}.default;
      defaultText = lib.literalExpression "embermug-tray.packages.\${pkgs.stdenv.hostPlatform.system}.default";
      description = "The embermug-tray package to run.";
    };

    frontend = lib.mkOption {
      type = lib.types.enum [
        "tray"
        "strata"
        "both"
      ];
      default = "tray";
      description = ''
        Where to show the mug: the system tray icon, a tile in Strata's
        overlay, or both. Notifications are sent once whichever you pick.
        The Strata tile is `external:<strata.appId>/mug`; name it in
        `programs.strata.overlay.tiles` to place and pre-approve it.
      '';
      example = "both";
    };

    strata.appId = lib.mkOption {
      type = lib.types.str;
      default = "art.calebstew.EmberMugTray";
      description = ''
        App id of the application, whichever frontend runs. It names the
        systemd user unit (`app-<appId>.service`, with any `-` in the id
        written as `\x2d`) and a hidden desktop entry (`<appId>.desktop`),
        from which xdg-desktop-portal identifies the app.

        With the Strata frontend, the app also owns this name on the session
        bus, and Strata identifies the tile as `<appId>/mug`.
      '';
    };

    sandbox.enable = lib.mkOption {
      type = lib.types.bool;
      default = false;
      example = true;
      description = ''
        Whether to run the app in a NixPak sandbox, with access only to its own
        settings, Strata's tiles, the desktop portals and the BlueZ calls it
        needs. It has no network, no display and no other files.

        Only `frontend = "strata"` can be sandboxed. Pair the mug before you
        enable this: the sandboxed app cannot.
      '';
    };

    settings = lib.mkOption {
      type = lib.types.attrsOf (lib.types.attrsOf lib.types.str);
      default = { };
      description = "Settings to write to the embermug-tray QSettings config file.";
      example = lib.literalExpression ''
        {
          device.address = "AA:BB:CC:DD:EE:FF";
          notifications = {
            batteryLow = "15";
            batteryCritical = "5";
          };
        }
      '';
    };
  };

  config = lib.mkIf cfg.enable {
    assertions = [
      {
        assertion = cfg.sandbox.enable -> cfg.frontend == "strata";
        message = ''
          services.embermug-tray.sandbox.enable needs frontend = "strata", but it is
          "${cfg.frontend}": the sandbox has no display or system tray access.
        '';
      }
    ];

    home.packages = [ package ];

    xdg.configFile."embermug/tray.conf" = lib.mkIf (cfg.settings != { }) {
      text = lib.generators.toINI { } cfg.settings;
    };

    # The portal only accepts an app id that has a desktop entry.
    xdg.desktopEntries.${cfg.strata.appId} = {
      name = "EmberMug";
      exec = "${package}/bin/embermug-tray";
      noDisplay = true;
    };

    systemd.user.services.${unitName} = {
      Unit = {
        Description = "EmberMug Tray application";
        PartOf = [ "graphical-session.target" ];
        After = [ "graphical-session.target" ];
      };

      Service = {
        Type = "simple";
        ExecStart = lib.escapeShellArgs (
          [
            "${package}/bin/embermug-tray"
            "--frontend"
            cfg.frontend
          ]
          ++ lib.optionals (cfg.frontend != "tray") [
            "--app-id"
            cfg.strata.appId
          ]
        );
        Restart = "on-failure";
        RestartSec = 5;
      }
      // lib.optionalAttrs cfg.sandbox.enable {
        # The desktop stops a sandboxed app by killing it, which the launcher
        # reports as 128 + the signal. Restarting would undo that.
        RestartPreventExitStatus = "137 143";
        ExecStopPost = "${cleanUpInstances}";
      };

      Install = {
        WantedBy = [ "graphical-session.target" ];
      };
    };
  };
}
