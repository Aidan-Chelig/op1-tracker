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
    in {
      devShells.${system}.default = pkgs.mkShell {
        inherit SDK;
        packages = [ pkgs.python3 pkgs.gnumake ];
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
