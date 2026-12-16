# Installation & Building

![Building and verifying term with Nix and oslo make](images/install-build.png)

## Building with Nix (Recommended)

`term` ships a self-contained `flake.nix` that pins the FOL compiler, the `luna` Lua 5.4 FOL library, and all runtime C libraries, and patches `PT_INTERP` and `RUNPATH` to match `pkgs.glibc` and `/run/opengl-driver/lib`.

```bash
# Build the release package
nix build .#term

# Run directly
nix run .#term -- --version

# Enter the development shell (includes fol, clang, mold, patchelf, pkg-config, nixGL)
nix develop
```

The Nix derivation builds with `fol code --profile release build`, runs `fol code test` in `checkPhase`, compiles `share/terminfo/xterm-term.terminfo`, installs `config/` and `share/shell-integration/` into `$out/share/term/`, and verifies `PT_INTERP`, `RUNPATH`, `--version`, `--help`, and `+validate-config` in `installCheckPhase`.

> **Note on glibc & GPU drivers**: `term` dynamically links against `libc.so.6` / `libm.so.6` / `libgcc_s.so.1` so it can `dlopen()` the host's Mesa or NVIDIA EGL/GBM drivers from `/run/opengl-driver/lib`. On NixOS, ensure `term`'s `nixpkgs` matches your host's glibc generation (e.g. NixOS 26.05 / `glibc 2.42+`) so Mesa's `dri_gbm.so` loads cleanly instead of falling back to CPU `wl_shm`.

## Building Locally with `oslo make`

Inside the development shell (`direnv` / `nix develop`), use the project `.make.lua` recipes:

```bash
# List available recipes
oslo make

# Run the full test suite (all unit, Lua, gesture, and hardening tests)
oslo make test

# Build the release binary -> .fol/install/bin/term
oslo make build
```

## Runtime Dependencies

Dynamically resolved via `pkg-config` (`binds.fol`) and runtime library search (`src/platform/dynlib/lib.fol`):

| Library | Purpose |
|---|---|
| `libxkbcommon` | Keymap compilation, key translation, dead-key Compose tables |
| `freetype2`, `fontconfig`, `harfbuzz` | Font discovery, stem-darkened rasterization, OpenType shaping & ligatures |
| `libglvnd` (`libEGL`, `libGLESv2`), `libgbm`, `libdrm` | Zero-copy EGL/GLES3/GBM DMA-BUF GPU rendering & DRM/KMS |
| `libseat`, `libudev` | Unprivileged VT / input session management in `--kms` mode |
| `zlib`, `libturbojpeg` | Kitty graphics zlib decompression, OSC 5113 compression, JPEG wallpapers |

## Installing Terminfo & Shell Integration

To install `xterm-term` into `~/.terminfo`:

```bash
term +install-terminfo
```

See [Shell Integration & Terminfo](shell-integration.md) for automatic `bash`, `zsh`, `fish`, and `oslo` integration.
