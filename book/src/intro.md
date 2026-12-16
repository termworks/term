# Introduction

![term v0.9.0 GPU terminal hero showcase](images/intro-hero.png)

![term v0.9.0 animated theme and live GPU vector telemetry tour](images/intro-showcase-anim.webp)

**`term`** (currently `v0.9.0`) is a GPU-accelerated Linux terminal emulator written in **FOL** (`fol_model = "memo"`), built for native Wayland and DRM/KMS consoles, with a deep embedded **Lua 5.4** configuration and live scripting runtime powered by **`luna`**.

## Core Highlights

- **Pure-FOL Wayland & D-Bus wire stacks**: Zero `libwayland` C dependency. Speaks Wayland directly over Unix sockets with zero-copy GBM/EGL/GLES3 DMA-BUF presentation (`zwp_linux_dmabuf_v1`), automatic `wl_shm` CPU fallback, and boot-VT DRM/KMS (`--kms`) via `libseat`/`libudev`/`libdrm`.
- **Crisp text & procedural sprites**: FreeType2 + Fontconfig + HarfBuzz shaping (ligatures, variable fonts, `symbol_map`, color emoji) paired with razor-sharp procedural sprites for Box Drawing, Block Elements, Braille, Sextants, Wedges, Octants, Powerline, and Progress glyphs.
- **Full dynamic Lua 5.4 runtime**: Registration-style `init.lua` + Neovim-style `runtimepath` plugins (`plugin/**/*.lua`, `after/plugin/**/*.lua`), live property proxies, `inotify`/JSON/TOML/KV/lines/command/D-Bus/signal watchers, reversible context rules (`term.rules`), spatial VT protocol hooks (`term.on.osc`/`dcs`/`apc`/`csi`/`output`), interactive UI overlays/modals/choosers (`term.ui`), and cross-process live RPC (`term api`).
- **Temporal gesture & keybinding engine**: Chords, multi-stage holds, tap-dance, double-hold, simultaneous combos, armed holds with sub-keys/sub-chords/wheel events, momentary/oneshot/locked layers, typing-streak guards, context predicates, and timed macros.
- **Modern terminal protocols**: Full VT500 + VT420 rectangular ops, Kitty Keyboard Protocol (`CSI u`), Kitty Graphics Protocol (`APC G`), Synchronized Output (`?2026`), In-Band Resize (`?2048`), Rich Paste Events (`?5522`), Styled Underlines (`SGR 4:x`, `58`), Semantic Shell Integration (`OSC 133`), Shadertoy-compatible GLSL post-processing shaders, `term @` remote control IPC, and **31 documented OSC sequences** (each with its own reference page in the [OSC Reference](osc/README.md)).

## How to Use This Book

- **New users**: Start with [Installation & Building](getting-started/installation.md), [CLI Flags & Subcommands](getting-started/cli.md), and [Lua Configuration & Live Reload](configuration/lua-config.md).
- **Power users & plugin authors**: Explore the [Dynamic Lua API](lua-api/overview.md), [Temporal Gesture Engine](configuration/gestures.md), and [Remote Control IPC](remote-control/ipc.md).
- **Terminal & TUI developers**: Jump straight to [Terminal Protocols](protocols/vt-and-modes.md) and the per-sequence [OSC Reference](osc/README.md).
