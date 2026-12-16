# Changelog

## [0.9.0] - 2026-12-16

### <!-- 0 -->🚀 Features

- Add `wp_presentation` (v1/v2) scanout-deadline frame pacing and live Wayland presentation telemetry
- Add relocatable 64 KiB `TPG1` scrollback page arena, lazy LZ4 cold page compression, 256-byte trigram Bloom search index, and opt-in RFC 8439 ChaCha20 encrypted `VteSnake` disk spill
- Add Instant Replay LZ4 GOP frame delta ring (`ctrl+shift+b` / `term @ replay`) preserving wiped and alt-screen TUI frames
- Add variable font `fvar` axes and `COLRv1` vector color emoji support
- Add opportunistic GLES 3.1/3.2 probing, SIMD diff-packed VBO uploads, dual-source LCD subpixel blending (`GL_EXT_blend_func_extended`), 4× subpixel horizontal glyph bins, overflow glyph quads, and GPU scroll-blit
- Add GPU-shader analytical rendering for box drawing, Powerline, Legacy Computing sextants, Unicode 16 octants, blocks, shades, and Braille
- Add 10/16-bit linear DMA-BUF framebuffers (`ABGR16161616F` / `ARGB2101010`), extended `wp_color_management_v1` (`scrgb` / `hdr_pq`), and FP16 post-processing FBOs
- Add public-domain Slug GPU quadratic Bézier text engine (`RGBA32F` curve + `RG16UI` band winding) for `OSC 66` scaled text
- Add Rio Glyph Protocol (`APC Gg=...`) PUA vector & multi-layer `COLRv1` glyph streaming
- Add native DEC VT340 ReGIS (`DCS ... p`) and inline SVG (`OSC 44300;op=svg`) vector figures compiled into the unified GPU canvas
- Add per-pixel kinetic scrollback physics (`KineticScroll`) and dynamic GPU-contention `wl_shm` CPU fallback (`term.wayland.gpu_contention_fallback`)
- Add optional GLES 3.1 compute-shader cell grid fast path (`term.wayland.gpu_renderer = "auto" | "instanced" | "compute"`)

### <!-- 4 -->⚡ Performance

- Defer cold scrollback resize reflow behind a background frame budget
- Add direct Linux `io_uring` PTY batch reader (`uring_sys.asm`, zero `liburing` dependency) with transparent `poll()` fallback, dirty-row `RenderStatePair` double-buffering, and keyboard-priority flood coalescing

### <!-- 1 -->🐛 Bug Fixes

- Avoid signed 64-bit bitmask shift overflow for rows >= 63 in `RenderStatePair`

## [0.8.6] - 2026-12-16

### <!-- 1 -->🐛 Bug Fixes

- Track actual mouse idle time (`last_mouse_ms`) instead of `last_typing_ms` for Wayland pointer auto-hide, preventing cursor flicker and premature hiding over the terminal

## [0.8.5] - 2026-12-16

### <!-- 4 -->⚡ Performance

- Replace synchronous `glFinish()` explicit sync with async `EGL_ANDROID_native_fence_sync` + DRM syncobj transfer
- Cull blank cells in vertex shader, flatten constant varyings, and remove dead shader math
- Gate cursor-trail two-pass mode behind active/threshold jumps, skip blank rows in `ED 0/1`, and preserve per-row dirty tracking across DEC 2026 and typing

### <!-- 1 -->🐛 Bug Fixes

- Wire SHM/KMS Lua UI text and modals, `send_key`, `text("all")`, plain `user_var`, `OP_WIN_CMD("title")` sync, and `STREAM_RECV` retry

## [0.8.4] - 2026-12-15

### <!-- 6 -->🧪 Testing

- Accept `/tmp/<tool>-<uid>` fallback when `XDG_RUNTIME_DIR` is unset in Nix sandbox

## [0.8.3] - 2026-12-15

### <!-- 1 -->🐛 Bug Fixes

- Route `term.stream` and `term.live.{client,verbs}` natives inside live callbacks

## [0.8.2] - 2026-12-15

### <!-- 3 -->📚 Documentation

- Add cross-tool lua ipc guide

### <!-- 6 -->🧪 Testing

- Add live oslo cross-process test and stream timeout hardening

## [0.8.1] - 2026-12-15

### <!-- 0 -->⛰️  Features

- Harden live lua socket backend

## [0.8.0] - 2026-12-15

### <!-- 0 -->⛰️  Features

- Add FOL 0.5.1 SIMD and 32B cells

## [0.7.9] - 2026-12-15

### <!-- 0 -->⛰️  Features

- Wire configs, parity, paths, and +ssh

## [0.7.8] - 2026-12-15

### <!-- 1 -->🐛 Bug Fixes

- Support grabbed Ctrl+Click and URLs

### <!-- 3 -->📚 Documentation

- Add OSC screenshots and animations

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.8

## [0.7.7] - 2026-12-14

### <!-- 0 -->⛰️  Features

- Upgrade 44200 floating surfaces

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.7

## [0.7.6] - 2026-12-14

### <!-- 0 -->⛰️  Features

- Add Lua 445xx themes and hexe UI
- Complete 44500-44503 native UI suite

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.6

## [0.7.5] - 2026-12-14

### <!-- 0 -->⛰️  Features

- Add 44500 menus and 44501 toasts

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.5

## [0.7.4] - 2026-12-14

### <!-- 0 -->⛰️  Features

- Add v0.8 vt, wayland, kms, osc v2

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Set version to 0.7.4
- Bump version to 0.8.0

## [0.7.3] - 2026-12-13

### <!-- 0 -->⛰️  Features

- Add zero-handover initrd console

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.3

## [0.7.2] - 2026-12-13

### <!-- 0 -->⛰️  Features

- Add multi-window daemon and polish

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.2

## [0.7.1] - 2026-12-12

### <!-- 0 -->⛰️  Features

- Move custom OSCs to 44xxx blocks

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.1

## [0.7.0] - 2026-12-12

### <!-- 0 -->⛰️  Features

- Fast startup, live console, and docs

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.0

## [0.6.11] - 2026-12-11

### <!-- 0 -->⛰️  Features

- Add multi-layer v2 engine and docs

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.11

## [0.6.10] - 2026-12-11

### <!-- 4 -->⚡ Performance

- Optimize graphics decode and upload

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.10

## [0.6.9] - 2026-12-11

### <!-- 1 -->🐛 Bug Fixes

- Keep viewport pinned on output

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.9

## [0.6.8] - 2026-12-11

### <!-- 1 -->🐛 Bug Fixes

- Close cleanly when shell exits

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.8

## [0.6.7] - 2026-12-11

### <!-- 4 -->⚡ Performance

- Speed up scrollback, VT, and GPU

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.7

## [0.6.6] - 2026-12-11

### <!-- 0 -->⛰️  Features

- Add Sixel, UAX #9 BiDi, and docs

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.6

## [0.6.5] - 2026-12-11

### <!-- 4 -->⚡ Performance

- Add damage rects and cold scrollback

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.5

## [0.6.4] - 2026-12-11

### <!-- 0 -->⛰️  Features

- Add Vi copy mode, prompt IPC, sessions

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.4

## [0.6.3] - 2026-12-11

### <!-- 0 -->⛰️  Features

- Add OSC 1339 vectors and PNG clip

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.3

## [0.6.2] - 2026-12-11

### <!-- 1 -->🐛 Bug Fixes

- Harden protocol, perf, and rendering

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.2

## [0.6.1] - 2026-12-10

### <!-- 4 -->⚡ Performance

- Fix mpv streaming, SHM, and copies

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.1

## [0.6.0] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Full Kitty graphics protocol support

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.6.0

## [0.5.2] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Polarity-linear AA and full-size icons

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.5.2

## [0.5.1] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add LCD subpixel AA and hinting opts

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.5.1

## [0.5.0] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Migrate font engine to buzz

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.5.0

## [0.4.1] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add layer select, stream ox/oy, 1331 sync

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.4.1

## [0.4.0] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Fix OSC 66, 5113 banner, and 5522

### <!-- 3 -->📚 Documentation

- Add PNG screenshots and capture guide

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.4.0

## [0.3.22] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add PNG screenshots and fix GLSL

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.22

## [0.3.21] - 2026-12-10

### <!-- 3 -->📚 Documentation

- Document OSC 1330-1338 extensions

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.21

## [0.3.20] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add OSC 1332-1334, env, Lua & CPU

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.20

## [0.3.19] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add OSC 1338 cell and layer queries

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.19

## [0.3.18] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add OSC 1336 cell pixel borders

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.18

## [0.3.17] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add OSC 1335 multi-layer cells

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.17

## [0.3.16] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Add OSC 1330 namespaces and 1331 opacity

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.16
- Cleanup

## [0.3.15] - 2026-12-10

### <!-- 0 -->⛰️  Features

- Smooth scroll glide and axis fix

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.15

## [0.3.14] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Fix pua priority and fallback scaling

### <!-- 3 -->📚 Documentation

- Add mdbook docs and osc reference

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.14

## [0.3.13] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Match SHM crisp text alpha compositing

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.13

## [0.3.12] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Patch PT_INTERP and rpath to pkgs glibc

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.12

## [0.3.11] - 2026-12-10

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.11
- Migrate .muros.lua to .cast.lua

## [0.3.10] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Balance braille and dashed spacing

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.10

## [0.3.9] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Close on SIGCHLD and POLL_IN+POLL_HUP

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.9

## [0.3.8] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Update nixpkgs to glibc 2.42

### <!-- 4 -->⚡ Performance

- Skip idle blink and extra pass

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.8

## [0.3.7] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Fix zoom resize and bg tab 2048

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.7

## [0.3.6] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Harden configure, resize, and SHM loop
- Harden GPU atlas, shaping, and SHM
- Harden CSI, scroll, erase, and alt screen

### <!-- 6 -->🧪 Testing

- Add 12 VT and TUI hardening regressions

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.6

## [0.3.5] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Live padding resize and user_var TX

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.5

## [0.3.4] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Strip fol store reference from closure

### <!-- 4 -->⚡ Performance

- ASCII glyph cache and batched VBO
- O(1) row ring and zero-clone VT

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.3.4

## [0.3.3] - 2026-12-10

### <!-- 1 -->🐛 Bug Fixes

- Enable SHM zoom and full +/- keybinds

## [0.3.2] - 2026-12-09

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Pin releases in bresilla cache

## [0.3.1] - 2026-12-09

### Build

- Limit flake to x86_64-linux
- Add term package, app, and check

## [0.3.0] - 2026-12-09

### <!-- 0 -->⛰️  Features

- Finish predicates, candidates, and KMS
- Wire Lua gesture API and backends
- Add temporal gesture state machine
- Wire Wayland/KMS parity and tests
- Full VT veto, interceptors, async jobs
- Wire live Lua bridge, KMS, CLI RPC
- Dynamic engine, watchers, rules, RPC

### <!-- 1 -->🐛 Bug Fixes

- Eliminate 4k lua freeze and live bugs
- Track data codec pkg and isolate sandbox

### <!-- 6 -->🧪 Testing

- Add dynamic tests, plugins, and docs

### Build

- Fetch luna from github.com/fol-libs/luna

## [0.2.0] - 2026-12-09

### <!-- 0 -->⛰️  Features

- Full Kitty options and CLI parity
- FontSpec, RTL, metrics, and sprites
- Shaders, decorations, logo, scrollbar
- Add 13 Wayland protocols and scroll
- OSC 72 DnD, multi-cursor, VT fixes

### <!-- 1 -->🐛 Bug Fixes

- Wire-compat OSC 5522, 5113, 99, 21

### <!-- 3 -->📚 Documentation

- Add kitty 0.49.1 feature inventory

### <!-- 6 -->🧪 Testing

- Add Kitty parity tests and update inventory

## [0.1.0] - 2026-12-09

### <!-- 0 -->⛰️  Features

- Wire lua hooks and cli flags
- Replace config engine with luna
- Import luna as FOL library
- Add dynamic library path resolver
- Shit, i didnt init
- Add IPC, inspector, layer-shell, and VT420
- Add themes, keybinds, hints, and shaders
- Add Wayland polish, D-Bus, and full OSCs
- Add full Kitty graphics, keyboard, and IME
- Add HarfBuzz, color emoji, and graphemes
- Harden VT500, DCS, SGR, and line reflow
- Fix TTC fonts, colon SGR, search, and URLs
- Add typography, cursors, zoom, and opacity
- Add EGL/GLES3 GPU renderer and KMS vsync
- Implement Wayland and DRM/KMS terminal

### <!-- 2 -->🚜 Refactor

- Extract C bindings to binds.fol
- Use standard dirs and ELF rpath
- Organize src into hierarchical modules

### <!-- 3 -->📚 Documentation

- Update README with full feature set

### <!-- 6 -->🧪 Testing

- Migrate and add luna config suite

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump fol to v0.3.14
- Bump fol to v0.3.13

### Build

- Patch term ELF interpreter for portability

<!-- WARP -->
