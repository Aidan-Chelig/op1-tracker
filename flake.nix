{
  description = "Original OP-1 tracker host development and Opus SDK";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  inputs.opus = {
    url = "github:LizardMan245/opus/281b8bd4c651c672ce72d4d7a1fbfd37998c7153";
    flake = false;
  };
  outputs = { self, nixpkgs, opus }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      SDK = "${opus}/plugin-kit";
      blackfin = pkgs.callPackage ./blackfin.nix {};
      host = pkgs.mkShell {
        inherit SDK;
        packages = [ pkgs.python3 pkgs.gnumake ];
      };
    in {
      packages.${system} = {
        inherit blackfin;
        default = pkgs.stdenvNoCC.mkDerivation {
          name = "icy-tracker";
          src = self;
          inherit SDK;
          OP1_BFIN_TOOLCHAIN = blackfin;
          nativeBuildInputs = [ pkgs.python3 ];
          buildPhase = "make probe";
          installPhase = "install -Dm644 build/tracker.opmod $out/tracker.opmod";
        };
      };
      devShells.${system} = {
        default = host;
        device = pkgs.mkShell {
          inputsFrom = [ host ];
          inherit SDK;
          OP1_BFIN_TOOLCHAIN = blackfin;
        };
      };
      checks.${system}.host = pkgs.stdenv.mkDerivation {
        name = "tracker-check";
        inherit SDK;
        src = self;
        buildPhase = "make test";
        installPhase = "touch $out";
      };
    };
}
