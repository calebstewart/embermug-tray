{
  description = "EmberMug Tray - Qt6 CMake project";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  inputs.flake-utils.url = "github:numtide/flake-utils";
  # Only used by the home-manager module's sandbox.enable.
  inputs.nixpak.url = "github:nixpak/nixpak";
  inputs.nixpak.inputs.nixpkgs.follows = "nixpkgs";

  outputs =
    {
      self,
      nixpkgs,
      flake-utils,
      nixpak,
    }:
    flake-utils.lib.eachDefaultSystem (
      system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
      in
      {
        packages.default = pkgs.callPackage ./nix { };
        devShells.default = pkgs.mkShell.override { stdenv = pkgs.clangStdenv; } {
          name = "embermug-tray-dev";

          nativeBuildInputs = with pkgs; [
            clang-tools
          ];

          buildInputs =
            with pkgs;
            [
              clang-tools
              cmake
              ninja
              pkg-config
              clazy
            ]
            ++ (with qt6; [
              qtbase
              qttools
              qtwayland
              qtconnectivity
              qtsvg
            ]);

          shellHook = ''
            echo "EmberMug Tray devshell activated (clang)"
          '';
        };
      }
    )
    // {
      homeManagerModules.default = import ./nix/hm-module.nix { inherit self nixpak; };
    };
}
