{
  description = "term GPU-accelerated terminal emulator in FOL";

  nixConfig = {
    extra-substituters = [ "https://cache.bresilla.com/bresilla" ];
    extra-trusted-public-keys = [
      "bresilla:zsecaZYIrjCJQS4AuGPmEVU5PRkiMmB/Mds3KaCzTvE="
    ];
  };

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs?rev=81aaf405385a4a2b475fa9983647adf5e057f87b";
    flake-utils.url = "github:numtide/flake-utils";
    nixgl.url = "github:nix-community/nixGL";
    fol.url = "github:fol-lang/fol/v0.8.1";
    libluna = {
      url = "github:fol-libs/libluna/v0.8.0";
      flake = false;
    };
    libbuzz = {
      url = "github:fol-libs/libbuzz/v0.1.0";
      flake = false;
    };
  };

  outputs =
    { nixpkgs, flake-utils, nixgl, fol, libluna, libbuzz, ... }:
    flake-utils.lib.eachSystem [ "x86_64-linux" ] (
      system:
      let
        overlays = [
          (final: prev: {
            xorg = prev.xorg // {
              libX11 = final.libx11;
              libxcb = final.libxcb;
              libxshmfence = final.libxshmfence;
            };
          })
        ];

        pkgs = import nixpkgs {
          inherit system overlays;
          config = {
            allowUnfree = true;
            nvidia.acceptLicense = true;
          };
        };

        lib = pkgs.lib;
        folPkg = fol.packages.${system}.default;
        version = builtins.head (builtins.match
          ''.*build\.meta\(\{[[:space:]]*name[[:space:]]*=[[:space:]]*"term",[[:space:]]*version[[:space:]]*=[[:space:]]*"([^"]+)".*''
          (builtins.readFile ./build.fol));

        src = lib.fileset.toSource {
          root = ./.;
          fileset = lib.fileset.unions [
            ./build.fol
            ./binds.fol
            ./src
            ./test
            ./config
            ./share
            ./README.md
            ./LICENSE
          ];
        };

        runtimeLibs = with pkgs; [
          libxkbcommon
          freetype
          fontconfig.lib
          harfbuzz
          libglvnd
          libgbm
          libdrm
          seatd
          udev
          zlib
          libjpeg_turbo
        ];

        buildLibs = with pkgs; [
          libxkbcommon
          freetype
          fontconfig
          harfbuzz
          libglvnd
          libgbm
          libdrm
          seatd
          udev
          zlib
          libjpeg_turbo
        ];

        term = pkgs.stdenv.mkDerivation {
          pname = "term";
          inherit version src;

          nativeBuildInputs = [
            folPkg
            pkgs.pkg-config
            pkgs.patchelf
            pkgs.ncurses
            pkgs.removeReferencesTo
          ];
          buildInputs = buildLibs;
          disallowedReferences = [ folPkg ];

          dontConfigure = true;

          buildPhase = ''
            runHook preBuild
            export HOME="$TMPDIR/home"
            mkdir -p "$HOME"
            cp -r ${libluna} "$TMPDIR/libluna"
            chmod -R u+w "$TMPDIR/libluna"
            cp -r ${libbuzz} "$TMPDIR/libbuzz"
            chmod -R u+w "$TMPDIR/libbuzz"
            awk -v luna_t="$TMPDIR/libluna" -v buzz_t="$TMPDIR/libbuzz" '
              /alias = "libluna",/ { dep = "libluna" }
              /alias = "libbuzz",/ { dep = "libbuzz" }
              dep != "" && /source = "git",/ { sub(/source = "git",/, "source = \"loc\",") }
              dep == "libluna" && /target = / { sub(/target = "[^"]*",/, "target = \"" luna_t "\",") }
              dep == "libbuzz" && /target = / { sub(/target = "[^"]*",/, "target = \"" buzz_t "\",") }
              dep != "" && /version = / { next }
              dep != "" && /\}\);/ { dep = "" }
              { print }
            ' build.fol > build.fol.tmp
            mv build.fol.tmp build.fol
            tic -x -o share/terminfo share/terminfo/xterm-term.terminfo
            fol code --profile release build
            runHook postBuild
          '';

          doCheck = true;
          checkPhase = ''
            runHook preCheck
            fol code test
            runHook postCheck
          '';

          installPhase = ''
            runHook preInstall
            install -Dm755 .fol/install/bin/term "$out/bin/term"
            install -Dm644 share/terminfo/x/xterm-term "$out/share/terminfo/x/xterm-term"
            mkdir -p "$out/share/term"
            cp -r config share/shell-integration "$out/share/term/"
            runHook postInstall
          '';

          postFixup = ''
            patchelf --set-interpreter "$(cat "$NIX_CC/nix-support/dynamic-linker")" "$out/bin/term"
            patchelf --set-rpath "/run/opengl-driver/lib:${lib.makeLibraryPath (runtimeLibs ++ [ pkgs.glibc pkgs.stdenv.cc.cc.lib ])}" "$out/bin/term"
            remove-references-to -t "${folPkg}" "$out/bin/term"
          '';

          doInstallCheck = true;
          installCheckPhase = ''
            runHook preInstallCheck
            interp="$(patchelf --print-interpreter "$out/bin/term")"
            expected_interp="$(cat "$NIX_CC/nix-support/dynamic-linker")"
            test "$interp" = "$expected_interp"
            rpath="$(patchelf --print-rpath "$out/bin/term")"
            echo "$rpath" | grep -q "${pkgs.glibc}/lib"
            "$out/bin/term" --version | grep -q "${version}"
            "$out/bin/term" --help > /dev/null
            "$out/bin/term" +validate-config -c "$out/share/term/config/init.lua"
            runHook postInstallCheck
          '';

          meta = {
            description = "GPU-accelerated terminal emulator written in FOL";
            homepage = "https://github.com/termworks/term";
            license = lib.licenses.mit;
            mainProgram = "term";
            platforms = [ "x86_64-linux" ];
          };
        };

        termApp = {
          type = "app";
          program = "${term}/bin/term";
          meta.description = "Run term";
        };

        nvidiaVersion = builtins.getEnv "NVIDIA_VERSION";
        hasNvidia = nvidiaVersion != "";

        nixglPkgs = import "${nixgl}/default.nix" ({
          inherit pkgs;
        } // pkgs.lib.optionalAttrs hasNvidia {
          inherit nvidiaVersion;
          nvidiaHash = null;
        });

        nixGLTarget =
          if hasNvidia
          then "${nixglPkgs.nixGLNvidia}/bin/nixGLNvidia-${nvidiaVersion}"
          else "${nixglPkgs.nixGLIntel}/bin/nixGLIntel";
        nixVulkanTarget =
          if hasNvidia
          then "${nixglPkgs.nixVulkanNvidia}/bin/nixVulkanNvidia-${nvidiaVersion}"
          else "${nixglPkgs.nixVulkanIntel}/bin/nixVulkanIntel";

        nixGLAlias = pkgs.runCommand "nixGL" { } ''
          mkdir -p $out/bin
          ln -s ${nixGLTarget} $out/bin/nixGL
        '';
        nixVulkanAlias = pkgs.runCommand "nixVulkan" { } ''
          mkdir -p $out/bin
          ln -s ${nixVulkanTarget} $out/bin/nixVulkan
        '';

        guiLibs = with pkgs; [
          alsa-lib
          udev
          vulkan-loader
          libxkbcommon
          wayland
          libglvnd
          libgbm
          freetype
          fontconfig
          harfbuzz
          zlib
          libjpeg_turbo
          libdrm
          seatd
          libx11
          libxcursor
          libxi
          libxrandr
        ];
      in
      {
        packages = {
          inherit term;
          default = term;
        };
        apps = {
          term = termApp;
          default = termApp;
        };
        checks = { inherit term; };

        devShells.default = pkgs.mkShell {
          packages = [
            folPkg
            pkgs.git-cliff
            pkgs.clang
            pkgs.mold
            pkgs.patchelf
            pkgs.pkg-config

            nixGLAlias
            nixVulkanAlias
            nixglPkgs.nixGLIntel
            nixglPkgs.nixVulkanIntel
          ] ++ pkgs.lib.optionals hasNvidia [
            nixglPkgs.nixGLNvidia
            nixglPkgs.nixVulkanNvidia
          ] ++ guiLibs;

          MUSL_CC = pkgs.pkgsMusl.stdenv.cc;
          MUSL_CLANG = pkgs.musl.dev;

          LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath guiLibs;
          WGPU_VALIDATION = "0";
          WGPU_DEBUG = "0";
        };
      }
    );
}
