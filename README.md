# term

A minimal, low-level terminal emulator written in **FOL 0.3.14** that runs as a single binary in two modes:

1. **Desktop Wayland window** (default when `WAYLAND_DISPLAY` is set) using a pure-FOL Wayland wire protocol client.
2. **Linux Boot VT & Login Console** (`--kms --login`) directly on DRM/KMS + `libseat` + `evdev`, replacing kernel `fbcon` + `getty@tty1.service` at the `systemd` handoff.

## Features

- **Vendor-agnostic GPU renderer** (**EGL + OpenGL ES 3.0 + GBM** via `libglvnd` / `libgbm`) with instanced cell drawing, dual `GL_R8` + `GL_RGBA8` color-emoji glyph atlases, multi-pass z-interleaved rendering, dedicated SDF vector primitives shader (`OSC 1339`), Shadertoy-compatible custom GLSL post-processing shaders, GPU cursor trail shader, PNG/JPEG background images, zero-copy `zwp_linux_dmabuf_v1` presentation with tight Wayland `damage_buffer` rects, `gbm_surface` + hardware vsync `drmModePageFlip` on KMS, and automatic CPU fallback (`wl_shm` / DRM dumb buffers).
- **Typography & Shaping (`buzz`)**: Pure-FOL `buzz` text engine with FreeType + Fontconfig (`.ttc` `FC_INDEX`, 4 styles + synthetic bold/italic, 32-face dynamic fallback), HarfBuzz shaping & programming ligatures (`disable_ligatures=cursor`), linear-light gamma-correct sRGB stem darkening, OpenType features & variable font axes, UAX #29 grapheme clusters (`Mode ?2027`), UAX #9 Bidirectional text (`Mode ?2501`, Hebrew/Arabic RTL, isolates, bracket mirroring), full-color emoji, WCAG minimum contrast, `adjust-*` metrics, and complete procedural sprites (box drawing, rounded corners, sextants, octants, Braille, Powerline Extra, Nerd Font normalization).
- **Complete VT500 / VT420 & Modern Protocols**: Fast-path ASCII ground scan & LF fast-path, streaming UTF-8 + `U+FFFD`, DEC Special Graphics, `DECOM`, `DECSLRM`, `DECSTR`, `XTGETTCAP`, `DECRQSS`, `XTWINOPS`, VT420 rectangular area & selective erase ops (`DECSCA`/`DECCRA`/`DECFRA`/`DECERA`/`DECSERA`/`DECCARA`/`DECRARA`/`DECRQCRA`), bidirectional soft-wrap line reflow + two-tier RLE/ASCII compressed cold scrollback, Kitty Multiple Cursors (`CSI > ... SP q`), **Sixel Graphics** (`DCS ... q`, RGB/HLS/RLE/transparency, DA1 `;4`, `?80`/`?8452`), and full **Kitty Graphics Protocol** (`f=100` PNG, `o=z` zlib, real-time `mpv` video streaming, IDs/placements, z-layers, crop/scale, all 11 `a=d` selectors, `U=1` `U+10EEEE` virtual Unicode placeholders, animations `a=f/a/c`).
- **Keyboard, IME & Mouse**: `libxkbcommon` with dead keys & Compose sequences, full Kitty Keyboard Protocol flags `1..31` + per-screen stacks + `modifyOtherKeys`, Wayland `zwp_text_input_v3` IME with inline preedit, and complete mouse reporting (`?9`/`?1000`/`?1002`/`?1003`/`?1005`/`?1006`/`?1015`/`?1016` SGR-pixels + `Shift` bypass).
- **Pure-FOL Wayland & D-Bus Integration**: True fractional HiDPI (`wp_fractional_scale_v1` + `wp_viewport`), server-side cursor shapes (`wp_cursor_shape_v1` + `OSC 22`), primary selection (`zwp_primary_selection_v1`), Drag-and-Drop (`wl_data_device`), `xdg_activation_v1`, `xdg_system_bell_v1`, `org_kde_kwin_blur_manager`, `zwlr_layer_shell_v1` quick-terminal/panel (`--quick-terminal`), and zero-header `dlopen` `sd-bus` for `org.freedesktop.Notifications` + `org.freedesktop.appearance.color-scheme` (`Mode ?2031`).
- **Complete OSC Ecosystem & Native PNG Screenshots**: `OSC 0/2` title, `OSC 4/104/10-19/21/110-119/30001/30101` dynamic palette & color stack, `OSC 7` cwd, `OSC 8` interned hyperlinks + URL preview toast, `OSC 9;4` progress bar, `OSC 9`/`777`/`99` desktop notifications, `OSC 22` pointer shapes, `OSC 52` & `OSC 5522` rich multi-MIME clipboard, `OSC 66` text sizing, `OSC 72` drag-and-drop, `OSC 133`/`1337`/`7501` shell integration (with command duration & `get-last-output`), `OSC 5113` TTY file transfer, extended `OSC 1330–1339` (`TERM_EXT_OSC`: palette namespaces, per-cell fg/bg opacity, stretch lines, lifecycle status, semantic event bus, 16-layer cell compositing, independent per-cell pixel borders, cell/layer introspection queries, GPU SDF vector/UI primitives canvas), and built-in PNG screenshot capture (`Ctrl+Shift+S` instant clipboard PNG, `+screenshot`, `@ screenshot`, Lua API).
- **Daily-Driver UX, Dynamic Lua Engine, Plugins & Cross-Process RPC**: Built-in **Vi Copy/Scrollback Mode** (`Ctrl+Shift+Space`), **JSON Session Save/Restore** (`save-session`/`restore-session`), full embedded Lua 5.4 (`luna`) configuration (`~/.config/term/init.lua`) with live reactive `__newindex` proxies + atomic `HostTx` flush, real-time `inotify` watchers (`term.watch.{file,json,lua,toml,kv,lines,dir,source}`) + OKLCH `term.color.apply_wal(...)` (supporting `lule` & `pywal`), `/proc` process/multiplexer/SSH detection with reversible `term.rules` and dynamic `term.layout` cell/px insets, zero-cost spatial VT hooks (`term.on.{osc,dcs,apc,csi,output}` with `col`/`row`/`line_text` + swallow/rewrite/reply), live `term.screen.*`/`term.win.*`/`term.proc.*`/`term.ui.{toast,confirm,choose,input,overlays}` kittens + closure key/mouse maps, Neovim-style runtimepath plugin discovery (`lua/`, `plugin/**/*.lua`, `pack/*/start/*`, `after/plugin/`, `--noplugin`, `--clean`), cross-process `term.live` 14-verb Unix RPC (`term api`, `term lua-api`), 15 built-in dark/light themes + automatic OS theme sync, `inotify`/`SIGUSR1` hot-reload, modal key tables, Thompson NFA regex search & markers, keyboard hints (`Ctrl+Shift+O`), live 4-tab VT Inspector (`Ctrl+Shift+I`), fuzzy Command Palette (`Ctrl+Shift+P`), lightweight native tabs (`Ctrl+Shift+T`), Unix socket & `DCS @term-cmd` Remote Control (`term @ ...`), `--single-instance`, `xterm-term` terminfo, and zero-config `bash`/`zsh`/`fish`/`oslo` shell integration.
- **Bare-Metal Linux Boot VT (`--kms --login --vt N`)**: `libseat` VT switching (`Ctrl+Alt+F1..F12`), `libudev`/`evdev` live hotplug, EDID physical DPI, and PAM auth (`nix/term-vt.nix`).

## Build & Run

```sh
oslo make verify            # fmt-check, typecheck, and unit tests
oslo make build             # release binary -> .fol/install/bin/term
oslo make install           # install to ~/.local/bin/term
```

Desktop, Quick-Terminal, IPC & CLI Utilities:

```sh
.fol/install/bin/term --theme tokyonight --font "IosevkaTerm Nerd Font Mono" --font-size 16
.fol/install/bin/term --quick-terminal --edge top
.fol/install/bin/term @ ls                          # remote control IPC
.fol/install/bin/term @ screenshot /tmp/live.png    # capture live window to PNG
.fol/install/bin/term +screenshot --cmd "ls -la" out.png  # headless PTY to PNG
.fol/install/bin/term api info                      # live cross-process JSON RPC
.fol/install/bin/term lua-api                       # plain-Lua sibling client stub
.fol/install/bin/term +show-config                  # resolved active Lua config
.fol/install/bin/term +validate-config              # validate init.lua, modules & plugins
.fol/install/bin/term +list-themes                  # list themes with color swatches
.fol/install/bin/term +list-fonts                   # list monospace font families
.fol/install/bin/term +icat image.png               # render image via Kitty graphics
.fol/install/bin/term +unicode-input arrow          # Unicode & emoji picker
.fol/install/bin/term +show-face "Hi🚀"             # font fallback inspector
.fol/install/bin/term +show-key                     # live key sequence debugger
```

Config file (`~/.config/term/init.lua`, hot-reloaded on save; plugins in `plugin/**/*.lua`, libraries in `lua/*.lua`, overrides in `after/plugin/`):

```lua
local term = require("term")

term.theme = { dark = "tokyonight", light = "tokyonight-day" }
term.title = "term"
term.font.family = "monospace"
term.font.size = 16
term.window.width = 1000
term.window.height = 640
term.window.padding = 12
term.cursor.shape = "block"
term.keys["ctrl+shift+r"] = "reload_config"

-- Live pywal / lule palette watcher (real-time inotify + atomic rename safe):
-- term.watch.json("~/.cache/lule/colors.json", function(data)
--     if data then term.color.apply_wal(data, { derive_selection = true }) end
-- end)

-- Dynamic reversible context rules (shell, fg process, multiplexer, SSH):
-- term.rules.mux = {
--     match = { in_mux = true },
--     apply = { layout = { inset_cells = { right = 1, bottom = 1 } } },
-- }

-- Spatial VT protocol hooks (col/row/line_text + swallow/reply):
-- term.on.osc({ code = 7701, row = { 0, 2 } }, function(ev)
--     return { handled = true, reply = "\27]7701;ack\7" }
-- end)
```

See ready-to-use showcase plugins in [`config/plugins/`](config/plugins/) (`lule_wal.lua`, `mux_layout.lua`, `osc_triggers.lua`, `cmd_picker.lua`).

## Capturing PNG Screenshots

`term` can render any terminal session directly to a PNG image without external screenshot tools:

- **Headless CLI (`term +screenshot`)**: Renders raw VT/OSC input (`stdin` or `--file`), or executes a command inside a PTY (`--cmd`) with full FreeType typography, `OSC 66` text sizing, `OSC 9;4` progress bars, `OSC 5113` banners, `OSC 1335` multi-layer compositing, and `OSC 1336` pixel borders:
  ```sh
  term +screenshot --cols 90 --rows 22 --font-size 14 --no-cursor --cmd ./demo.sh out.png
  printf '\033]66;s=2;Scaled Heading\033\\\n' | term +screenshot --cols 60 --rows 8 out.png
  ```
  Options: `-o`/`--out`, `--file`, `--cmd`, `--cols`, `--rows`, `--font`, `--font-size`, `--theme`, `--padding`, `--scale 1|2`, `--no-cursor`, `--cell-query off|style|full`, `--timeout MS`, `--clean` / `-c PATH`.
- **Live Window IPC (`term @ screenshot`)**: Captures the live GPU (`glReadPixels`) or CPU SHM framebuffer of a running window:
  ```sh
  term --listen-on unix:/tmp/term.sock --allow-remote-control yes
  term @ --to unix:/tmp/term.sock screenshot /tmp/live.png
  ```
- **Lua API**: Call `term.win.screenshot(path)` or `term.gpu.screenshot(path)` from any keybinding, watcher, or OSC hook in `~/.config/term/init.lua`.

See the full OSC reference and visual gallery in [`book/src/osc/README.md`](book/src/osc/README.md):

| Multi-Layer Compositing (`OSC 1335`) | Per-Cell Pixel Borders (`OSC 1336`) | Kitty Text Sizing (`OSC 66`) |
| --- | --- | --- |
| ![OSC 1335](book/src/osc/images/osc-1335.png) | ![OSC 1336](book/src/osc/images/osc-1336.png) | ![OSC 66](book/src/osc/images/osc-66.png) |

## Linux Boot VT & NixOS Rollout

Import `nix/term-vt.nix` in your NixOS configuration. Start on **TTY3** (`Ctrl+Alt+F3`) first while keeping `getty@tty1` and Hyprland untouched, then switch `vt = 1` and `silentBoot = true` once verified:

```nix
{
  imports = [ /home/bresilla/data/code/tools/term/nix/term-vt.nix ];

  services.term-vt = {
    enable = true;
    package = /home/bresilla/data/code/tools/term/.fol/install/bin/term;
    vt = 3; # test on TTY3 first; change to 1 to replace getty@tty1
    font = "monospace";
    fontSize = 16;
    silentBoot = false; # set true with vt = 1 for flicker-free boot handoff
  };
}
```

## License

MIT. See [LICENSE](LICENSE).
