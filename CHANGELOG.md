# Changelog

## [0.16.1] - 2027-01-01

### <!-- 1 -->🐛 Bug Fixes

- Harden dnd, clipboard, and overlays

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Build a release that runs without Nix

## [0.16.0] - 2026-12-31

### <!-- 2 -->🚜 Refactor

- Build with FOL 0.10.0 and its new `std`: file, terminal and process calls report errors instead of returning empty values
- Move to `libterm` 0.3.0, `libluna` 0.9.0, `libbuzz` 0.2.0 and `libargs` 0.2.0

## [0.15.1] - 2026-12-30

### <!-- 1 -->🐛 Bug Fixes

- Route `file://` OSC 8 drags inside active `knot` sessions (such as remote `hexe`) through `start_knot_drag` instead of local `text/uri-list`
- Fix Wayland `wl_data_source` event opcodes (`3=dnd_drop_performed`, `4=dnd_finished`, `5=action`), preserve pre-enter `wl_data_offer.action`, and clear stale drag state on `wl_pointer.enter` and focus loss

## [0.15.0] - 2026-12-30

### <!-- 0 -->🚀 Features

- Extract the VT/OSC engine, PTY session manager, font/shaping pipeline, sprites, and GPU/CPU renderer into `libterm` (`v0.2.1`) so `term` is a thin Wayland/KMS/Lua/CLI host
- Overhaul the CLI with `libargs` + `libcolr`: Catppuccin-themed categorized `--help`, clean subcommands alongside `+`-prefixed/`@`/`ctl` aliases, typo suggestions, `--json` output on `list-themes`/`list-fonts`, and `completions` (`bash`/`zsh`/`fish`/`oslo`), `man`, `tree`, and `help` subcommands
- Migrate Lua color utilities to `libcolr` and JSON/TOML/RPC codecs to `libdata` (removing all `std::jsondoc` usage)

### <!-- 1 -->🐛 Bug Fixes

- Update `live_used` tracking in `libterm v0.2.1` on `OSC 44102` stretched rows, `OSC 66` sized text, and `DECALN` so recycled rows clear cleanly on scroll-wrap and preserve scrollback

## [0.14.11] - 2026-12-29

### <!-- 4 -->⚡ Performance

- Pass `app::Config` by borrow across GPU/UIKit/theme hot paths to eliminate ~100 per-frame deep clones on multi-layer layouts
- Use O(1) ASCII/BMP glyph tables and AVX2/SSE2 `vbo_copy_bytes` in layer VBO packing, unify ASCII + box/block/braille `0xE2` + inline SGR into `feed_layer_run_u8`, auto-compact layer bucket/shadow pools, reset freed layer cursor slots, and key Wayland layer damage on padding/cell size

## [0.14.10] - 2026-12-29

### <!-- 1 -->🐛 Bug Fixes

- Prevent indeterminate DnD copy progress bar from looping repeatedly

## [0.14.9] - 2026-12-29

### <!-- 4 -->⚡ Performance

- Flatten `LayerStore` buckets/dirty-slot ring buffers, `ToneState` multi-mode LUTs, and `NsPaletteState` slot0 checks to eliminate per-cell clones (~10–28× faster 12-layer frame handling)
- Add `feed_layer_ascii_run_u8`, O(1) `OSC 44201;select;layer=<ref>` fast path, in-place `DECSTBM` layer scrolling, flat GPU shadow VBO coalesced patching, and cached Wayland layer damage bounds

## [0.14.8] - 2026-12-28

### <!-- 1 -->🐛 Bug Fixes

- Destroy active Wayland drag source on self-drop/cancel/click to prevent lingering drag overlays across windows, add hover highlight on DnD confirm buttons, and show an OSC 44600 progress slider during file copies

## [0.14.7] - 2026-12-28

### <!-- 4 -->⚡ Performance

- Add per-layer dense cell buckets, dirty-slot tracking, incremental GPU VBO patching, UIKit opaque backdrop blur short-circuits, and full `DECSTBM` (`CSI r`, `CSI S/T`, `CSI L/M`, `LF`, `RI`, `origin_mode`) inside `OSC 44200` layer grids

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Upgrade dependencies to `libluna` `v0.8.0` and `libbuzz` `v0.1.0`

## [0.14.6] - 2026-12-28

### <!-- 0 -->🚀 Features

- Add centered frosted-glass Yes/No copy confirmation popup for non-mux DnD drops, suppress prompt pasting after copies, and isolate Wayland DnD hover to the target surface

## [0.14.5] - 2026-12-28

### <!-- 1 -->🐛 Bug Fixes

- Resolve same-window Wayland DnD drops directly from local drag source without pipe deadlock and flush OSC 72 hover/drop replies immediately

## [0.14.4] - 2026-12-28

### <!-- 0 -->🚀 Features

- Support Ctrl+drag OSC 8 remote and local file hyperlinks inside TUI multiplexers and forward local/remote drops to remote-aware OSC 72 multiplexers

## [0.14.3] - 2026-12-28

### <!-- 1 -->🐛 Bug Fixes

- Fix inverted GLSL ES 3.00 `smoothstep` UB and shadow blend state in UIKit/vector passes

## [0.14.2] - 2026-12-28

### <!-- 1 -->🐛 Bug Fixes

- Refine UIKit focus/unfocused container & pill styles, panel bg parity, `clip_parent=0`, and state-filtered Lua overrides

## [0.14.1] - 2026-12-28

### <!-- 0 -->⛰️  Features

- Add per-cell glyph transforms (OSC 44800)

## [0.14.0] - 2026-12-27

### <!-- 0 -->⛰️  Features

- Add dynamic palette tones (OSC 44105)

## [0.13.0] - 2026-12-26

### <!-- 0 -->⛰️  Features

- Switch to fol 0.8.1 native backend

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.13.0

## [0.12.5] - 2026-12-25

### <!-- 1 -->🐛 Bug Fixes

- Preserve named images on layer clear

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.12.5

## [0.12.4] - 2026-12-25

### <!-- 1 -->🐛 Bug Fixes

- Fix underlay blur and damage sync

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.12.4

## [0.12.3] - 2026-12-23

### <!-- 1 -->🐛 Bug Fixes

- Harden sixel, toast, get-cells, gpu, reset

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.12.3

## [0.12.2] - 2026-12-23

### <!-- 1 -->🐛 Bug Fixes

- Clear wide lead on half overwrite

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.12.2

## [0.12.1] - 2026-12-23

### <!-- 1 -->🐛 Bug Fixes

- Pair flags and render layer clusters

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.12.1

## [0.12.0] - 2026-12-23

### <!-- 1 -->🐛 Bug Fixes

- Prevent alt-screen and hash panics

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.12.0

## [0.11.12] - 2026-12-22

### <!-- 0 -->⛰️  Features

- Add NO_OSC44XXX env var

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.11.12

## [0.11.11] - 2026-12-22

### <!-- 0 -->⛰️  Features

- Cross-host drag, RAM relay, and UI card

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.11.11

## [0.11.10] - 2026-12-21

### <!-- 0 -->⛰️  Features

- Add OSC 44104 vertical cell slices

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.11.10

## [0.11.9] - 2026-12-21

### <!-- 1 -->🐛 Bug Fixes

- Resolve parent chain for exit ghosts

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.11.9

## [0.11.8] - 2026-12-21

### <!-- 1 -->🐛 Bug Fixes

- Opt-in isolate stacking contexts

### <!-- 7 -->⚙️ Miscellaneous Tasks

- V0.11.8

## [0.11.7] - 2026-12-21

### <!-- 0 -->⛰️  Features

- Add stacking contexts and z planes

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.7

## [0.11.6] - 2026-12-21

### <!-- 4 -->⚡ Performance

- Cache uikit frame and layer styles

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.6

## [0.11.5] - 2026-12-21

### <!-- 0 -->⛰️  Features

- Unify fg and bg layer transparency

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.5

## [0.11.4] - 2026-12-21

### <!-- 0 -->⛰️  Features

- Resolve palette tokens in osc 44600

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.4

## [0.11.3] - 2026-12-21

### <!-- 0 -->⛰️  Features

- Expose window padding in osc 44600

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.3

## [0.11.2] - 2026-12-20

### <!-- 1 -->🐛 Bug Fixes

- Stop blinking steady cursors in compute

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.2

## [0.11.1] - 2026-12-20

### <!-- 1 -->🐛 Bug Fixes

- Keep layers synced on padding flex

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.1

## [0.11.0] - 2026-12-20

### <!-- 0 -->⛰️  Features

- Fast extended RPC and mux cleanup

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.11.0

## [0.10.7] - 2026-12-20

### <!-- 0 -->⛰️  Features

- Add window padding_flex suspension

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.7

## [0.10.6] - 2026-12-20

### <!-- 0 -->⛰️  Features

- Add osc 44700 gesture protocol

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.6

## [0.10.5] - 2026-12-20

### <!-- 0 -->⛰️  Features

- Support osc 66 and fix float glass

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.5

## [0.10.4] - 2026-12-20

### <!-- 1 -->🐛 Bug Fixes

- Keep prompt_right role transparent

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.4

## [0.10.3] - 2026-12-20

### <!-- 0 -->⛰️  Features

- Support explicit overrides & parents

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.3

## [0.10.2] - 2026-12-20

### <!-- 2 -->🚜 Refactor

- Own osc 44600 role padding in term

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.2

## [0.10.1] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Cover all glass layers in z0 blur rect

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.1

## [0.10.0] - 2026-12-19

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.10.0
- Update fol input to 0.7.9

## [0.9.19] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Default overlay cell ba to auto

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.19

## [0.9.18] - 2026-12-19

### <!-- 0 -->⛰️  Features

- Polish halo themes and layer glass

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.18

## [0.9.17] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Strip hover fx and tint from floats

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.17

## [0.9.16] - 2026-12-19

### <!-- 0 -->⛰️  Features

- Add symmetric nested bar box roles

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.16

## [0.9.15] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Remove focus animations from uikit

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.15

## [0.9.14] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Mask panel shadows outside box fill

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.14

## [0.9.13] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Match float background to pane bg

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.13

## [0.9.12] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Remove glossy rim and surface gradients

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.12

## [0.9.11] - 2026-12-19

### <!-- 0 -->⛰️  Features

- Match halo themes, animations and tabs

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.11

## [0.9.10] - 2026-12-18

### <!-- 0 -->⛰️  Features

- Add composited theme animations

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.10

## [0.9.9] - 2026-12-18

### <!-- 1 -->🐛 Bug Fixes

- Refine hairline borders and glass depth

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.9

## [0.9.8] - 2026-12-18

### <!-- 1 -->🐛 Bug Fixes

- Polish float glass, blur, focus states

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.8

## [0.9.7] - 2026-12-18

### <!-- 0 -->⛰️  Features

- Default tsugumori and polish ui themes

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.7

## [0.9.6] - 2026-12-18

### <!-- 0 -->⛰️  Features

- Add unified themes and OSC 44600 kit

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.6

## [0.9.5] - 2026-12-18

### <!-- 0 -->⛰️  Features

- Optimize layers and wayland pacing

### <!-- 3 -->📚 Documentation

- Replace showcase GIF with 42s reel
- Simplify README and add showcase GIF

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.5

## [0.9.4] - 2026-12-17

### <!-- 1 -->🐛 Bug Fixes

- Retry PTY writes on EINTR

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.4

## [0.9.3] - 2026-12-16

### <!-- 1 -->🐛 Bug Fixes

- Restore smooth linear-light text AA

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.3

## [0.9.2] - 2026-12-16

### <!-- 0 -->⛰️  Features

- Add F12 terminal info overlay

### <!-- 1 -->🐛 Bug Fixes

- Snap analytical sprites to int pixels
- Prevent io_uring and syncobj hangs

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.2

## [0.9.1] - 2026-12-16

### <!-- 1 -->🐛 Bug Fixes

- Eliminate typing flicker and font shift

### <!-- 3 -->📚 Documentation

- Add protocol and font animations
- Add remote-control and protocol demos
- Add Lua API showcases and animations
- Add configuration showcases and demos
- Add intro and getting-started demos

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.1

## [0.9.0] - 2026-12-16

### <!-- 0 -->⛰️  Features

- GLES 3.1 compute shader cell grid
- Kinetic scroll and shm fallback
- Native DEC ReGIS and inline SVG
- Rio Glyph Protocol APC streaming
- Public-domain Slug Bezier text engine
- 10/16-bit linear FBO and Wayland HDR
- Analytical box powerline and octants
- Overflow glyph quads and scroll-blit
- Dual-source LCD blend and 4x subpx X
- Add variable font axes and COLRv1
- Add instant replay frame delta ring
- Trigram search and chacha20 spill
- Add lazy lz4 scrollback compression
- Add relocatable TPG1 page arena
- Opportunistic gles 3.1 and tight vbo
- Add wp_presentation scanout pacing

### <!-- 1 -->🐛 Bug Fixes

- Avoid i64 bitmask shift overflow

### <!-- 4 -->⚡ Performance

- Io_uring reactor and flood coalescing
- Defer cold scrollback resize reflow

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.9.0

## [0.8.6] - 2026-12-16

### <!-- 1 -->🐛 Bug Fixes

- Track mouse idle time for cursor

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.8.6

## [0.8.5] - 2026-12-15

### <!-- 1 -->🐛 Bug Fixes

- Wire shm ui, send_key, and rpc retry

### <!-- 4 -->⚡ Performance

- Async syncobj, cell cull, fast type

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.8.5

## [0.8.4] - 2026-12-15

### <!-- 6 -->🧪 Testing

- Handle unset XDG_RUNTIME_DIR in nix

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.8.4

## [0.8.3] - 2026-12-15

### <!-- 1 -->🐛 Bug Fixes

- Route stream natives in live hooks

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.8.3

## [0.8.2] - 2026-12-15

### <!-- 3 -->📚 Documentation

- Add cross-tool lua ipc guide

### <!-- 6 -->🧪 Testing

- Add live oslo cross-process test

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.8.2

## [0.8.1] - 2026-12-15

### <!-- 0 -->⛰️  Features

- Harden live lua socket backend

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.8.1

## [0.8.0] - 2026-12-15

### <!-- 0 -->⛰️  Features

- Add FOL 0.5.1 SIMD and 32B cells

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.8.0

## [0.7.9] - 2026-12-15

### <!-- 0 -->⛰️  Features

- Wire configs, parity, paths, and +ssh

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Bump version to 0.7.9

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
