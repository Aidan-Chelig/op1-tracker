{
  description = "Original OP-1 tracker host development and Opus SDK";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  inputs.opus = {
    url = "github:LizardMan245/opus/281b8bd4c651c672ce72d4d7a1fbfd37998c7153";
    flake = false;
  };
  inputs.hxc = {
    url = "github:jfdelnero/HxCModPlayer/cb5c9f586b61eacc3b6f038f2129db9fb9a1e08e";
    flake = false;
  };
  outputs = { self, nixpkgs, opus, hxc }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      SDK = "${opus}/plugin-kit";
      blackfin = pkgs.callPackage ./blackfin.nix {};
      # Include the core in our adapter to access its private row/tick functions.
      HXC = pkgs.runCommand "hxcmod-core" {} ''
        mkdir $out
        cp ${hxc}/hxcmod.h ${hxc}/LICENSE $out/
        substitute ${hxc}/hxcmod.c $out/hxcmod.inc \
          --replace-fail 'getnote( modcontext * mod,' 'getnote( modcontext * mod __attribute__((unused)),' \
          --replace-fail 'channel * cptr,char t,' 'channel * cptr,char t __attribute__((unused)),' \
          --replace-fail 'modcontext * modctx, note * nptr,' 'modcontext * modctx, note * nptr __attribute__((unused)),'
      '';
      host = pkgs.mkShell {
        inherit SDK HXC;
        packages = [ pkgs.python3 pkgs.gnumake ];
      };
    in {
      packages.${system} = {
        inherit blackfin;
        default = pkgs.stdenvNoCC.mkDerivation {
          name = "icy-tracker";
          src = self;
          inherit SDK HXC;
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
          inherit SDK HXC;
          OP1_BFIN_TOOLCHAIN = blackfin;
        };
      };
      checks.${system}.host = pkgs.stdenv.mkDerivation {
        name = "tracker-check";
        inherit SDK HXC;
        src = self;
        buildPhase = "make test";
        installPhase = "touch $out";
      };
    };
}
