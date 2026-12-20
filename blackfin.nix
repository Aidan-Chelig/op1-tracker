{ stdenv, gcc14Stdenv, fetchurl, gmp, mpfr, libmpc, flex, bison, texinfo, zlib, symlinkJoin }:
let
  common = {
    nativeBuildInputs = [ flex bison texinfo ];
    buildInputs = [ zlib ];
    enableParallelBuilding = true;
    hardeningDisable = [ "all" ];
    preConfigure = ''
      configureScript=$PWD/configure
      mkdir build && cd build
      export CFLAGS='-O1 -std=gnu17' CXXFLAGS='-O1 -std=gnu++17'
    '';
    configureFlags = [ "--target=bfin-elf" "--disable-nls" "--disable-werror" "--with-system-zlib" ];
  };
  binutils = stdenv.mkDerivation (common // {
    pname = "bfin-elf-binutils";
    version = "2.38";
    src = fetchurl {
      url = "mirror://gnu/binutils/binutils-2.38.tar.bz2";
      sha256 = "070ec71cf077a6a58e0b959f05a09a35015378c2d8a51e90f3aeabfe30590ef8";
    };
  });
  gcc = gcc14Stdenv.mkDerivation (common // {
    preConfigure = common.preConfigure + ''
      export CFLAGS=-O1 CXXFLAGS=-O1
    '';
    dontDisableStatic = true;
    dontStrip = true;
    pname = "bfin-elf-gcc";
    version = "13.3.0";
    src = fetchurl {
      url = "mirror://gnu/gcc/gcc-13.3.0/gcc-13.3.0.tar.xz";
      sha256 = "0845e9621c9543a13f484e94584a49ffc0129970e9914624235fc1d061a0c083";
    };
    nativeBuildInputs = common.nativeBuildInputs ++ [ binutils ];
    buildInputs = common.buildInputs ++ [ gmp mpfr libmpc ];
    configureFlags = common.configureFlags ++ [
      "--with-as=${binutils}/bin/bfin-elf-as" "--with-ld=${binutils}/bin/bfin-elf-ld"
      "--enable-languages=c" "--without-headers" "--with-newlib" "--disable-shared"
      "--disable-threads" "--disable-multilib" "--disable-libssp" "--disable-libgomp"
      "--disable-libquadmath" "--disable-libatomic" "--disable-bootstrap" "--without-isl"
    ];
    buildFlags = [ "all-gcc" "all-target-libgcc" ];
    installTargets = [ "install-gcc" "install-target-libgcc" ];
  });
in symlinkJoin { name = "bfin-elf-toolchain"; paths = [ gcc binutils ]; }
