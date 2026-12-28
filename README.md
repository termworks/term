# term

A GPU-accelerated terminal emulator written in **FOL** with embedded **Lua 5.4** — one binary that runs both as a **Wayland desktop terminal** and as a **bare-metal Linux DRM/KMS boot console**.

![term showcase](book/src/images/showcase.gif)

---

## Highlights

- **Wayland + bare-metal KMS** — pure-FOL Wayland client with fractional HiDPI and layer-shell `--quick-terminal`, or boot straight into `--kms --login` on DRM/KMS + `libseat` + `evdev` with zero desktop environment.
- **GPU engine & `buzz` typography** — GLES 3.1 instanced rendering, linear-light sRGB AA, FreeType + HarfBuzz ligatures, styled underlines, variable fonts, BiDi, procedural sprites, Sixel, ReGIS, and full Kitty graphics, keyboard & text-sizing (`OSC 66`) protocols.
- **Native GPU UI & vector protocols (`OSC 44xxx`)** — 63-layer frosted-glass compositing & blend modes (`44200`), SDF vector & chart canvas (`44300`), native spotlight menus (`44500`), progress toasts (`44501`), Markdown popovers (`44502`), HUD pills (`44503`), 32 palette namespaces (`44100`), dynamic palette tones (`44105`), and per-cell glyph mirror/rotate transforms (`44800`).
- **Live Lua 5.4 scripting & RPC** — hot-reloaded `~/.config/term/init.lua`, `inotify` watchers, context rules, spatial VT hooks, plugin runtimepath, `term @` remote control, and cross-tool `term api` Unix RPC.
- **Built-in PNG screenshots** — capture headless VT/OSC streams (`term +screenshot`) or a live GPU window (`term @ screenshot` / `Ctrl+Shift+S`).

## Quick Start

```sh
oslo make build             # release binary -> .fol/install/bin/term
oslo make install           # install binary, terminfo & shell integration
```

```sh
term --theme tokyonight --font-size 16
term --quick-terminal --edge top
term +screenshot --cmd "ls -la" out.png     # headless render to PNG
term api info                               # live JSON RPC
term +list-themes                           # 15 built-in dark/light themes
```

## Configuration

`~/.config/term/init.lua` reloads live on save:

```lua
local term = require("term")

term.theme = { dark = "tokyonight", light = "tokyonight-day" }
term.font.family = "CaskaydiaCove Nerd Font Mono"
term.font.size = 16
term.window.padding = 12
term.cursor.shape = "block"
term.keys["ctrl+shift+r"] = "reload_config"
```

See ready-to-use plugins in [`config/plugins/`](config/plugins/).

## Documentation

The full reference lives in [`book/src/`](book/src/SUMMARY.md):

| Section | Covers |
| --- | --- |
| [Getting Started](book/src/getting-started/installation.md) | Building, CLI flags, terminfo & shell integration |
| [Architecture & KMS](book/src/architecture/wayland-and-kms.md) | GPU pipeline, `buzz` font engine, bare-metal Linux boot VT & NixOS module ([`nix/term-vt.nix`](nix/term-vt.nix)) |
| [Configuration & Shaders](book/src/configuration/lua-config.md) | Options, 15 themes, GLSL post-processing shaders, gestures, Vi mode |
| [Dynamic Lua API](book/src/lua-api/overview.md) | Live proxies, watchers, spatial VT hooks, rules, overlays & cross-tool RPC |
| [Native UI & OSC Reference](book/src/osc/README.md) | Standard OSCs + `44100`–`44503` layers, vectors, menus, toasts, popovers & pills |
| [Remote Control & Screenshots](book/src/remote-control/ipc.md) | `term @`, in-band DCS commands, headless & live PNG capture |

## License

MIT — see [LICENSE](LICENSE).
