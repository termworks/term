# Kitty 0.49.1 vs `term` — Comprehensive Feature Parity Inventory

> **Audited:** Kitty **0.49.1** (`/nix/store/wv3mlwa3g1i97h5sy9rf99y3r8l0hpyb-kitty-0.49.1/`) vs `term` **v0.1.0** (`/home/bresilla/data/code/tools/term`, updated after Domains 1–3 parity implementation)
> **Methodology:** Exhaustive source-level scan across 6 domains (Kitty Python/C/Slang/Wayland sources, HTML protocol specs, `kitten --help`, `infocmp -x`, and compiled `glfw-wayland.so` / `fast_data_types.so` symbols) cross-referenced against `term/src/` and `term/share/`.
>
> **Scope:** Single-window terminal emulator parity (Domains 1–5). **Out of scope / deferred:** Domain 6 (Remote Control, Launch, Layouts, Tab Bar, Sessions & Watchers — deferred / user-owned) and multiplexer responsibilities (tabs, split panes, layouts, sessions) across all domains.
>
> **Legend:** `[x]` Implemented (functional parity) · `[~]` Partial (implemented with specific gaps/mismatches noted) · `[ ]` Missing · `[—]` Out of scope (multiplexer / deferred)

---

## Executive Summary

### Active In-Scope Terminal Emulator Parity (Domains 1–5)

| # | Domain | `[x]` Implemented | `[~]` Partial | `[ ]` Missing | In-Scope Total | `[—]` Out of Scope |
|---:|---|---:|---:|---:|---:|---:|
| 1 | [Terminal Protocols, Escape Sequences & Wayland/Desktop](#1-terminal-protocols-escape-sequences--waylanddesktop-integration) | 88 | 3 | 2 | 93 | 0 |
| 2 | [GPU Rendering, Shaders, Visual Effects & Typography](#2-gpu-rendering-shaders-visual-effects--typography) | 48 | 7 | 0 | 55 | 3 |
| 3 | [Configuration Options & CLI Flags](#3-configuration-options--cli-flags) | 170 | 9 | 0 | 179 | 54 |
| 4 | [Mappable Actions, Keybinds, Mouse, Hints & Open Actions](#4-mappable-actions-keybindings-mouse-selection-hints--open-actions) | 44 | 56 | 103 | 203 | 51 |
| 5 | [Built-in Kittens, Shell Integration & Terminfo](#5-built-in-kittens-shell-integration--terminfo) | 13 | 20 | 29 | 62 | 3 |
| | **Active In-Scope Total** | **363** | **95** | **134** | **592** | **111** |

### Deferred / Out-of-Scope Reference Appendix

| # | Domain | Status | Reference Items |
|---:|---|---|---:|
| 6 | [Remote Control (`kitty @`, 41), Launch, Layouts, Tab Bar, Sessions & Watchers](#6-remote-control-launch-layouts-tab-bar-sessions--watchers-out-of-scope--deferred) | Deferred (user-owned; tabs/layouts are a multiplexer job) | 131 |

> *Notes:*
> - Platform-specific options (16 macOS-only + 1 X11 display-server option) are documented in §3.14 and excluded from all counts above. `color0`..`color255` (256 slots) are counted as 1 grouped entry (`478` raw Kitty options total).
> - Cross-cutting features appear from each domain's perspective (e.g., config knob in §3, mappable action in §4, shader/render behavior in §2) so every section works as a standalone implementation checklist.

### Table of Contents
- [0. Hidden Bugs, Wire-Compatibility Mismatches & High-Leverage Quick Wins](#0-hidden-bugs-wire-compatibility-mismatches--high-leverage-quick-wins)
- [1. Terminal Protocols, Escape Sequences & Wayland/Desktop Integration](#1-terminal-protocols-escape-sequences--waylanddesktop-integration)
- [2. GPU Rendering, Shaders, Visual Effects & Typography](#2-gpu-rendering-shaders-visual-effects--typography)
- [3. Configuration Options & CLI Flags](#3-configuration-options--cli-flags)
- [4. Mappable Actions, Keybindings, Mouse, Selection, Hints & Open Actions](#4-mappable-actions-keybindings-mouse-selection-hints--open-actions)
- [5. Built-in Kittens, Shell Integration & Terminfo](#5-built-in-kittens-shell-integration--terminfo)
- [6. Remote Control, Launch, Layouts, Tab Bar, Sessions & Watchers (Out of Scope / Deferred)](#6-remote-control-launch-layouts-tab-bar-sessions--watchers-out-of-scope--deferred)
- [7. Where `term` Exceeds Kitty 0.49.1](#7-where-term-exceeds-kitty-0491)

---

## 0. Hidden Bugs, Wire-Compatibility Mismatches & High-Leverage Quick Wins

Before adding brand-new Kitty features, the source audit uncovered concrete bugs and wire mismatches in features `term` **already implements**:

### A. Wire-Protocol Compatibility Bugs (All Resolved in Domains 1–3 Pass)
1. ~~**`OSC 5522` Multi-MIME Clipboard**~~ — **Fixed:** base64 `mime=`/`pw=`, `type=read:status=DATA:mime=<b64>` + `:loc=primary`, `type=walias`, `EFBIG`, plus `CSI ? 5522 h/l` paste events.
2. ~~**`OSC 5113` TTY File Transfer**~~ — **Fixed:** Kitty short wire keys (`ac=`, `n=`, `sz=`, `prm=`, `zip=`, `q=`, `st=`, `d=`) with base64, `ft=regular`/`symlink`/`link`, and `pw=` bypass.
3. ~~**Multiple Cursors**~~ — **Fixed:** `CSI > SP q` capability reply, `100` position query, `101` color query, `30`/`40` color order, coord type `0`, empty rect `0;4`, and full multi-pair/quad parsing.
4. ~~**`OSC 99` Desktop Notifications**~~ — **Fixed:** base64 `n=`/`f=`/`t=`/`s=`, `U+2028` button splitting, `p=?` sound caps, D-Bus `notify_full` with buttons/icon/app/category/sound/`ActivationToken`, activation/close callbacks routed to `Screen`, and `filter_notification` rules.
5. ~~**Kitty Graphics `t=s` Shared Memory**~~ — **Fixed:** `fstat` fallback when `f=100` and `S=` is omitted.
6. ~~**`OSC 21` Unified Color Control**~~ — **Fixed:** bare `key` reset, `unknown=<unpadded-base64>`, extended named colors, `@opacity`, and CSS Color 4 (`oklch`/`oklab`/`lab`/`lch`/`display-p3`).
7. ~~**SGR-Pixel Mouse-Leave**~~ — **Fixed:** sends `163` (`+128` + `+32` + `3`).

### B. Rendering, Font, Input, Shell & Terminfo Bugs
1. ~~**Dead `text_gamma` Uniform**~~ — **Fixed:** `u_render_opts.z` (`gamma_exp`), `text_contrast`, and `legacy` compositing are live in `src/platform/gpu/glsl.fol`.
2. **Variable Fonts Ignored by FreeType**: `src/platform/font/shape.fol:58-77` calls `hb_font_set_variations` on HarfBuzz fonts, but `FT_Set_Var_Design_Coordinates` is still pending on FreeType faces.
3. **`mouse_map` Dispatch & Button Numbering (`src/backend/wayland/mouse.fol`, `src/core/input/mouse_map.fol`)** *(Domain 4)*:
   - Only 5 of 10 parsed `MACT_*` actions are actually dispatched; `b1`/`b2` mapping and grabbed click routing remain for Domain 4.
4. **Fish Shell Integration (`share/shell-integration/fish/vendor_conf.d/term-integration.fish`)** *(Domain 5)*:
   - `OSC 133;B` timing and `XDG_DATA_DIRS` cleanup remain for Domain 5.
5. ~~**Terminfo Bugs**~~ — **Fixed:** added `fullkbd`, `hs`/`tsl`/`fsl`/`dsl`, fixed `Se=\E[0 q`, fixed `dcs.fol` `Setulc`, and exposed `fullkbd`/`XF` in `XTGETTCAP`.

### C. High-Leverage Quick Wins
1. **CLI Wrappers Over Already-Built Protocols**: `term +notify` (OSC 99), `term +clipboard` (OSC 5522/52), `term +transfer` (OSC 5113), and `term +icat` stdin/`t=d` support (enabling images over SSH).
2. **Terminfo Polish**: Add `fullkbd`, `hs`/`tsl`/`fsl`/`dsl`, fix `Se=\E[0 q`, fix `dcs.fol:69` `Setulc`, and override inherited `rv`/`xr`.
3. **Shell Integration Polish**: Fix Fish `133;B` & `XDG_DATA_DIRS`, handle Bash `PROMPT_COMMAND` arrays & login shells, add `sudo` `TERMINFO` preservation wrapper, and recognize `kitty-shell-cwd://`.
4. **Missing Core Window/Action Primitives**: `toggle_fullscreen`, `toggle_maximized`, `clear_selection`, `discard_event`, `combine`, and `scrollback_lines` config.

---

## 1. Terminal Protocols, Escape Sequences & Wayland/Desktop Integration

### 1.0 Summary Counts

| # | Category | `[x]` Impl | `[~]` Partial | `[ ]` Missing | Total |
|---:|---|---:|---:|---:|---:|
| 1.1 | Kitty Graphics Protocol (`APC G`) | 15 | 0 | 0 | 15 |
| 1.2 | Kitty Keyboard Protocol (`CSI ... u`) & Input | 9 | 0 | 0 | 9 |
| 1.3 | Mouse & Pointer Protocols (`OSC 22`, SGR-Pixel) | 3 | 1 | 0 | 4 |
| 1.4 | Clipboard & Paste (`OSC 52`, `OSC 5522`, `?5522`) | 3 | 0 | 0 | 3 |
| 1.5 | Notifications (`OSC 99`/`9`/`777`) & Progress (`9;4`) | 3 | 0 | 0 | 3 |
| 1.6 | Drag and Drop (`OSC 72` & Native Wayland DnD) | 2 | 0 | 0 | 2 |
| 1.7 | TTY File Transfer (`OSC 5113`) | 1 | 0 | 0 | 1 |
| 1.8 | Text Sizing (`OSC 66`), Multi-Cursor, Underlines & SGR | 5 | 0 | 0 | 5 |
| 1.9 | Color Control (`OSC 21`, Stack, Wide Gamut, `?2031`) | 5 | 0 | 0 | 5 |
| 1.10 | Screen, Scrollback, Rect Ops & Misc VT Extensions | 10 | 0 | 0 | 10 |
| 1.11 | Shell Integration (`OSC 133`), Hyperlinks, RC & Terminfo | 3 | 2 | 0 | 5 |
| 1.12 | Wayland Protocols (`glfw-wayland.so` vs `term`) | 25 | 0 | 0 | 25 |
| 1.13 | Linux Desktop & D-Bus Integration | 4 | 0 | 2 | 6 |
| | **Domain 1 Total** | **88** | **3** | **2** | **93** |

### 1.1 Kitty Graphics Protocol (`APC G ... ST`) — 15 / 0 / 0 (15)

- `[x]` **Transmission media `t=d` (direct), `t=f` (file), `t=t` (temp file)** — `src/core/screen/kitty/parse.fol` validates `/dev`/`/proc`/`/sys`, dir rejection, `tty-graphics-protocol` substring & temp unlink.
- `[x]` **Shared memory transmission (`t=s`)** — `parse.fol` performs `shm_open` + `fstat` size fallback when `S=` omitted + `mmap` + `shm_unlink`.
- `[x]` **Pixel formats `f=24` (RGB), `f=32` (RGBA), `f=100` (PNG)** — `src/core/screen/kitty/transmit.fol`.
- `[x]` **Zlib compression (`o=z`)** — `transmit.fol`, `binds.fol` (`zlib.uncompress`).
- `[x]` **Chunked base64 streaming (`m=1`/`m=0`)** — streaming decoder with cross-chunk carry (`kitty/lib.fol`, `kitty/parse.fol`).
- `[x]` **Query (`a=q`) & response suppression (`q=1`, `q=2`)** — `kitty/lib.fol`, `kitty/parse.fol`.
- `[x]` **Transmit (`a=t`), transmit+display (`a=T`), place (`a=p`)** — `i=` (ID), `I=` (image number), `p=` (placement ID), mutual exclusion validation.
- `[x]` **Layout, crop, scale & cursor policy** — `x`, `y`, `w`, `h`, `X`, `Y`, `c`, `r`, `C=1` (`kitty/place.fol`).
- `[x]` **Z-index layering (`z=`)** — signed 32-bit z-layers rendered above/below text & backgrounds (`kitty/place.fol`, `render/gpu.fol`).
- `[x]` **Relative placements (`P=`, `Q=`, `H=`, `V=`)** — parent chain resolution, `ECYCLE` cycle detection, cascade deletion (`kitty/place.fol`).
- `[x]` **Virtual Unicode placeholders (`U=1`)** — `U+10EEEE`, full 297-diacritic table, 32-bit ID encoding (3rd diacritic), 2D run merging, aspect-ratio fitting (`kitty/unicode.fol`).
- `[x]` **All 11 deletion selectors (`a=d`)** — `a/A, i/I, n/N, c/C, p/P, q/Q, r/R, x/X, y/Y, z/Z, f/F` (`kitty/delete.fol`).
- `[x]` **Animations (`a=f`, `a=a`, `a=c`)** — frame loading/editing, loop/gap/state control, frame composition, timer ticks (`kitty/anim.fol`).
- `[x]` **Storage quota & LRU eviction** — 320 MiB `KITTY_MAX_BYTES` quota with LRU eviction (`kitty/transmit.fol`).
- `[x]` **Usage hints (`N=1` transient hint, Kitty 0.48.0)** — parsed and tracked in `kitty/parse.fol` & `kitty/lib.fol`.

### 1.2 Kitty Keyboard Protocol (`CSI ... u`) & Input Extensions — 9 / 0 / 0 (9)

- `[x]` **Progressive enhancement stack (`CSI > flags u`, `CSI < n u`, `CSI = flags ; mode u`, `CSI ? u`)** — separate main & alt screen stacks (cap 64) (`src/core/screen/csi.fol`, `modes.fol`).
- `[x]` **Flag 1: Disambiguate escape codes** — `CSI u` for Esc/Enter/Tab/BS, modified text keys, non-text keypad PUA (`src/core/input/kitty_kbd.fol`).
- `[x]` **Flag 2: Report event types (`:1` press, `:2` repeat, `:3` release)** — `kitty_kbd.fol`.
- `[x]` **Flag 4: Report alternate keys (`key:shifted:base_layout`)** — `kitty_kbd.fol`.
- `[x]` **Flag 8: Report all keys as escape codes** — includes standalone modifier & lock key PUA codes (`57358..57454`), media keys, F13–F24 (`kitty_kbd.fol`).
- `[x]` **Flag 16: Report associated text (`;text`)** — single and multi-codepoint colon-separated UTF-8/IME text via `format_kitty_csi_text` (`kitty_kbd.fol`).
- `[x]` **8-bit modifiers (`Shift`, `Alt`, `Ctrl`, `Super`, `Hyper`, `Meta`, `CapsLock`, `NumLock`)** — `kitty_kbd.fol`.
- `[x]` **XTerm `modifyOtherKeys` (`CSI > 4 ; m` & query `CSI ? 4 m`)** — `src/core/screen/csi.fol`.
- `[x]` **Focus reporting (`Mode ?1004`) & Bracketed paste (`Mode ?2004`)** — `src/core/screen/modes.fol`.

### 1.3 Mouse & Pointer Protocols — 3 / 1 / 0 (4)

- `[x]` **Mouse tracking & encodings (`?9`, `?1000`, `?1002`, `?1003`, `?1005` UTF-8, `?1006` SGR, `?1015` URXVT, `?1016` SGR-Pixel, `?1007` alt-scroll)** — `src/core/screen/modes.fol`, `src/core/input/mouse.fol`.
- `[x]` **SGR-Pixel mouse-leave-window extension (Kitty 0.42.2)** — `backend/wayland/mouse.fol` sends `163` (`+128` + `+32` + `3`) on `EV_MOUSE_LEAVE` in mode `?1003`.
- `[x]` **`OSC 22` Mouse Pointer Shapes** — parses `set`, `reset`, multi-push `>a,b,c`, `pop`, `query` (`?__current__` -> `"0"` when empty, `?__default__`, `?__grabbed__`), all 36 `wp_cursor_shape_device_v1` names + `none` (`osc/pointer.fol`, `osc_state.fol`).
- `[~]` **High-resolution pixel & momentum scrollback scrolling (Kitty 0.46.0)** — Wayland `axis_value120` & `axis_stop` events, `u_scroll_px` shader uniform, and `pixel_scroll`/`momentum_scroll` config options implemented; smooth velocity interpolation loop can be refined further.

### 1.4 Clipboard & Paste Protocols (`OSC 52`, `OSC 5522`, Mode `?5522`) — 3 / 0 / 0 (3)

- `[x]` **`OSC 52` Clipboard & Primary Selection (`c`, `p`, `s`)** — read, write, clear, policy gating (`osc/clipboard.fol`, `osc_state.fol`).
- `[x]` **`OSC 5522` Rich Multi-MIME Clipboard** — Kitty 0.49.1 wire-compatible base64 `mime=`/`pw=`, `type=read:status=DATA:mime=<b64>` + `:loc=primary`, `type=walias`, `EFBIG` overflow, and `clipboard_max_size` (`osc/clip5522.fol`, `wayland/protocol/clipboard.fol`, `primary.fol`).
- `[x]` **Paste Events Protocol (`CSI ? 5522 h/l`, `DECRQM ?5522`, one-time `pw=` MIME notification on paste, Kitty 0.44.1/0.45.0)** — implemented in `modes.fol` and `clip5522.fol`.

### 1.5 Desktop Notifications (`OSC 99`/`9`/`777`) & Progress Bars (`OSC 9;4`) — 3 / 0 / 0 (3)

- `[x]` **Legacy notifications (`OSC 9;msg` and `OSC 777;notify;title;body`)** — `osc/lib.fol`, `osc/progress.fol`.
- `[x]` **Progress Bars (`OSC 9;4;state;percent`, Kitty 0.39.0 / 0.47.0)** — states `0..4`, rendered in GPU/CPU/KMS (`osc/progress.fol`, `render/overlay.fol`).
- `[x]` **`OSC 99` Desktop Notifications v2 (Kitty 0.36.0)** — base64 `n=`/`f=`/`t=`/`s=`, `U+2028` button splitting (up to 8), `p=?` capabilities including `s=`, D-Bus `notify_full` with buttons/icon/app/category/sound/`ActivationToken`, activation/close callbacks routed to `Screen`, and `filter_notification` rules (`osc/notify.fol`, `core/dbus/lib.fol`, `desktop.fol`).

### 1.6 Drag and Drop (`OSC 72` & Native OS DnD) — 2 / 0 / 0 (2)

- `[x]` **Native Wayland Drag-and-Drop receiver & initiator** — `wl_data_device` enter/motion/leave/drop plus `start_drag_multi` outbound drag source (`backend/wayland/protocol/dnd.fol`, `protocols_ext.fol`).
- `[x]` **Kitty Drag and Drop Protocol (`OSC 72`, Kitty 0.47.0)** — full `t=a/A`, `t=m/M`, `t=r/R`, `t=o/p/P/e/E/k`, `t=q`, and machine-id support wired to Wayland DnD (`src/core/screen/osc/dnd.fol`, `osc_state.fol`, `desktop.fol`).

### 1.7 TTY File Transfer (`OSC 5113`) — 1 / 0 / 0 (1)

- `[x]` **`OSC 5113` File Transfer over TTY** — Kitty short wire keys (`ac=`, `n=` b64, `sz=`, `prm=`, `zip=`, `q=`, `st=` b64, `d=` b64), `ft=regular`/`symlink`/`link`, `pw=` bypass (`file_transfer_confirmation_bypass`), path traversal defense, confirmation banner, chunked base64, and `zlib` (`osc/file_xfer.fol`).

### 1.8 Text Sizing (`OSC 66`), Multiple Cursors, Underlines & SGR Extensions — 5 / 0 / 0 (5)

- `[x]` **Colored & styled underlines (`SGR 4:0..5`, `SGR 58`, `SGR 59`)** — `src/core/screen/sgr.fol`.
- `[x]` **`XTPUSHSGR`/`XTPOPSGR` (`CSI # {`/`}`) & Overline (`SGR 53`/`55`)** — `csi.fol`, `sgr.fol`.
- `[x]` **Independent bold/faint reset (`SGR 221` / `SGR 222`)** — `sgr.fol`.
- `[x]` **`OSC 66` Text Sizing Protocol (Kitty 0.40.0)** — `s=1..7`, `w=0..7`, `n=0..15`, `d=0..15`, `v=0..2`, `h=0..2`, 4096-byte payload cap, `w=0` grapheme wrap splitting, unscroll support, and GPU/CPU rendering (`osc/sizing.fol`, `sizing_state.fol`, `render/overlay.fol`).
- `[x]` **Multiple Cursors Protocol (`CSI > ... SP q`, Kitty 0.43.0)** — capability query (`CSI > SP q`), position query (`100`), color query (`101`), spec-ordered `30`/`40` colors, coord type `0`, empty rect `0;4`, and full multi-pair/quad colon groups (`multicursor.fol`, `render/overlay.fol`).

### 1.9 Color Control (`OSC 21`, Color Stack, Dynamic Palette, Wide Gamut, `?2031`) — 5 / 0 / 0 (5)

- `[x]` **Legacy palette & dynamic colors (`OSC 4/104`, `OSC 10/11/12/17/19`, `OSC 110..119`)** — set, query (`?`), reset (`src/core/screen/palette.fol`).
- `[x]` **Color Stack (`OSC 30001`/`30101` & XTerm `CSI # P/Q/R`)** — saves/restores full 256-color palette + fg/bg/cursor/selection/visual-bell/transparent-bg (`src/core/screen/color_stack.fol`, `csi.fol`).
- `[x]` **`OSC 21` Unified Color Control (Kitty 0.36.0)** — bare `key` reset, `unknown=<unpadded-base64>` replies, extended CSS named colors, `@opacity` suffix, and CSS Color 4 (`osc/palette.fol`, `color_stack.fol`).
- `[x]` **Color Scheme Reporting (`Mode ?2031` + `CSI ? 996 n` -> `CSI ? 997 ; 1/2 n`, Kitty 0.38.1)** — wired to D-Bus portal & theme switches (`csi.fol`, `modes.fol`, `palette.fol`, `desktop.fol`).
- `[x]` **Wide Gamut Colors (`oklch(...)`, `oklab(...)`, `lab(...)`, `lch(...)`, `color(display-p3 ...)`, Kitty 0.46.0)** — CSS Color 4 parser with sRGB gamut mapping in `osc/palette.fol`.

### 1.10 Screen, Scrollback, Rectangular Ops & Misc VT Extensions — 10 / 0 / 0 (10)

- `[x]` **Synchronized Output (`Mode ?2026` + `DECRQM ?2026`)** — `modes.fol`.
- `[x]` **Grapheme Cluster Mode (`Mode ?2027` + UAX #29)** — `modes.fol`, `grapheme.fol`.
- `[x]` **In-Band Window Resize Notifications (`Mode ?2048`, `CSI 48 ; rows ; cols ; px_h ; px_w t`, Kitty 0.36.0)** — `modes.fol`, `backend/wayland/gpu.fol`.
- `[x]` **Move Screen Contents to Scrollback (`CSI 22 J`)** — pushes rows to scrollback, clears screen, notifies Kitty graphics (`erase.fol`).
- `[x]` **Unscroll (`CSI Ps + T`, Kitty 0.20.2)** — restores cells, wrap flags, Kitty image placements, and `OSC 66` sized spans (`csi.fol`, `scrollback.fol`, `sizing_state.fol`).
- `[x]` **Extended `DECCARA` (`CSI ... $ r`)** — full VT420 rectangular ops plus Kitty arbitrary SGR colors/styles (`rect_attrs.fol`).
- `[x]` **`XTSAVE`/`XTRESTORE` empty-list extension (`CSI ? s` / `CSI ? r`)** — saves/restores all known modes excluding `DECOM` (mode 6) (`modes.fol`).
- `[x]` **`DECSTR` Soft Terminal Reset (`CSI ! p`, Kitty 0.48.0)** — `csi.fol`, `modes.fol`.
- `[x]` **`DECST8C` Reset Tab Stops to 8 columns (`CSI ? 5 W`, Kitty 0.47.1)** — `csi.fol`.
- `[x]` **`DECRQM` (`CSI ? Ps $ p` / `CSI Ps $ p`), `DECRQSS` (`DCS $ q`), `XTGETTCAP` (`DCS + q`), `XTVERSION` (`CSI > 0 q`)** — `csi.fol`, `dcs.fol`.

### 1.11 Shell Integration (`OSC 133`), Hyperlinks, Remote Control & Terminfo — 3 / 2 / 0 (5)

- `[~]` **`OSC 133` Shell Integration & Kitty extensions** — parses `A`/`B`/`C`/`D`/`P`, `k=`, `redraw=`, `cl=line/m/v`, `aid=`, `cmdline=`, `cmdline_url=`, `err=`, exit code, command blocks, `notify_on_cmd_finish` (`osc/shell.fol`, `shell_state.fol`); **gaps (Domain 5):** `special_key=1`, `cmdline=` `%q` unescaping & terminal-side `redraw` reflow suppression.
- `[x]` **`OSC 7` CWD, `OSC 1337;SetUserVar=...`, `OSC 7501` status** — `osc_dispatch.fol`, `shell_state.fol`.
- `[x]` **`OSC 8` Hyperlinks & `open_actions`** — interned links with `id=` grouping, compaction, hover URL toast, configurable `open_actions` (`osc/hyperlink.fol`, `osc/open_actions.fol`, `osc_state.fol`).
- `[~]` **Remote Control over TTY & Unix Socket** *(Domain 6 out of scope)* — implements `DCS @term-cmd` + Unix socket IPC (`term @ ...`).
- `[x]` **Terminfo (`xterm-term`) & `XTGETTCAP`** — advertises `Tc`, `RGB`, `Su`, `Sync`, `Smulx`, `Setulc`, `Ms`, `Ss`, `Se=\E[0 q`, `Cs`, `Cr`, `E3`, `xm`, `Smol`, `Rmol`, `setrgbf`, `setrgbb`, `fullkbd`, `hs`/`tsl`/`fsl`/`dsl`, and `XF` (`share/terminfo/xterm-term.terminfo`, `dcs.fol`).

### 1.12 Wayland Protocols (`glfw-wayland.so` vs `term`) — 25 / 0 / 0 (25)

- `[x]` **Core Wayland** (`wl_compositor` v4, `wl_shm`, `wl_seat` v5, `wl_pointer`, `wl_keyboard`, `wl_output` v3, `wl_surface`, `wl_buffer`) — `protocol/client.fol`, `events.fol`.
- `[x]` **`xdg_wm_base`** (`xdg_surface`, `xdg_toplevel` including fullscreen/maximized/minimized) — `protocol/client.fol`, `events.fol`, `protocols_ext.fol`.
- `[x]` **`zxdg_decoration_manager_v1`** (server-side decorations) — `protocol/client.fol`, `events.fol`.
- `[x]` **`wp_fractional_scale_manager_v1` + `wp_viewporter`** (true fractional HiDPI scaling) — `protocol/client.fol`, `events.fol`, `extras.fol`.
- `[x]` **`wp_cursor_shape_manager_v1`** (v1/v2 server-side cursor shapes) — `protocol/cursor_shape.fol`.
- `[x]` **`wl_data_device_manager`** (v3 multi-MIME clipboard + DnD drop receiver + `start_drag_multi` drag source) — `protocol/clipboard.fol`, `dnd.fol`, `protocols_ext.fol`.
- `[x]` **`zwp_primary_selection_device_manager_v1`** (multi-MIME primary selection) — `protocol/primary.fol`.
- `[x]` **`zwp_text_input_manager_v3`** (IME inline preedit, commit, cursor rect) — `protocol/ime.fol`.
- `[x]` **`xdg_activation_v1`** (window activation tokens) — `protocol/extras.fol`.
- `[x]` **`xdg_system_bell_v1`** (compositor system bell, Kitty 0.42.0) — `protocol/extras.fol`.
- `[x]` **`org_kde_kwin_blur_manager`** (KDE background blur) — `protocol/extras.fol`.
- `[x]` **`zwlr_layer_shell_v1`** (v1–v4 quick-terminal & panel surfaces) — `protocol/layer_shell.fol`.
- `[x]` **`ext_background_effect_manager_v1`** (standard Wayland background blur extension, Kitty 0.46.0) — `protocol/protocols_ext.fol`.
- `[x]` **`xdg_toplevel_icon_manager_v1`** (custom window icon, Kitty 0.40.1) — `protocol/protocols_ext.fol`.
- `[x]` **`xdg_toplevel_tag_manager_v1`** (window tag / `--name`, Kitty 0.42.1) — `protocol/protocols_ext.fol`.
- `[x]` **`xdg_toplevel_drag_manager_v1`** (toplevel drag protocol, Kitty 0.46.0) — `protocol/protocols_ext.fol`.
- `[x]` **`wp_single_pixel_buffer_manager_v1`** (flicker-free translucent startup / solid regions) — `protocol/protocols_ext.fol`.
- `[x]` **`zxdg_output_manager_v1`** (output names & logical geometry for panel monitor targeting) — `protocol/protocols_ext.fol`.
- `[x]` **`zwp_idle_inhibit_manager_v1`** (idle/sleep inhibition) — `protocol/protocols_ext.fol`.
- `[x]` **`zwp_keyboard_shortcuts_inhibit_manager_v1`** (`--grab-keyboard` global shortcut grab, Kitty 0.42.2) — `protocol/protocols_ext.fol`.
- `[x]` **`zwp_pointer_gestures_v1`** (hold/pinch/swipe touchpad gestures, Kitty 0.47.0) — `protocol/protocols_ext.fol`.
- `[x]` **`zwp_pointer_constraints_v1` & `zwp_relative_pointer_manager_v1`** — `protocol/protocols_ext.fol`.
- `[x]` **`zwp_tablet_manager_v2`** (stylus/tablet input) — `protocol/protocols_ext.fol`.
- `[x]` **`wl_subcompositor` / `wl_subsurface`** (subsurfaces / client-side titlebars) — `protocol/protocols_ext.fol`.
- `[x]` **`zwlr_virtual_pointer_manager_v1` & `zwp_virtual_keyboard_manager_v1`** (automated Wayland input injection) — `protocol/protocols_ext.fol`.

> *Wayland protocol notes:* `wp_color_management_v1` was removed from Kitty in 0.46.0 (#9341); `ext_session_lock_v1` is not in Kitty 0.49.1; `zwp_linux_dmabuf_v1` (v3/v4 zero-copy GPU presentation) is implemented in `term` (`protocol/client.fol`), whereas Kitty uses `wl_egl_window`.

### 1.13 Linux Desktop & D-Bus Integration — 4 / 0 / 2 (6)

- `[x]` **`org.freedesktop.portal.Settings`** (`org.freedesktop.appearance` `color-scheme` initial `Read` + live `SettingChanged` via pure-FOL D-Bus 1.0 wire client) — `src/core/dbus/lib.fol`, `wire.fol`.
- `[x]` **`org.freedesktop.Notifications`** — `notify_full`, custom buttons array, icon/app/category/sound hints, `CloseNotification`, `ActionInvoked`, `NotificationClosed`, `ActivationToken` subscription, and callback routing back to `Screen` (`core/dbus/lib.fol`, `desktop.fol`).
- `[x]` **Systemd cgroup scope isolation** — wraps children with `systemd-run --user --scope` when `systemd_scope` is enabled (`core/app/slice8.fol`, `backend/wayland/reload.fol`), matching Kitty's `org.freedesktop.systemd1.Manager` isolation.
- `[ ]` **`libcanberra` sound playback** — not linked as an external C dep (`bell_path` and `command_on_bell` are supported via process spawn).
- `[ ]` **`org.freedesktop.IBus` D-Bus IME** — Kitty's non-text-input-v3/X11 IME fallback (`term` uses Wayland `zwp_text_input_v3` only).
- `[x]` **Desktop URL/file opening (`xdg-open` + `open_actions`)** — `osc/open_actions.fol`.

---

## 2. GPU Rendering, Shaders, Visual Effects & Typography

### 2.0 Summary Counts

| # | Category | `[x]` Impl | `[~]` Partial | `[ ]` Missing | In-Scope | `[—]` Out of Scope |
|---:|---|---:|---:|---:|---:|---:|
| 2.1 | GPU Rendering Pipeline & Shader Passes | 9 | 2 | 0 | 11 | 1 |
| 2.2 | Text Decorations, Cursor, Colors & Window Visual Effects | 23 | 1 | 0 | 24 | 2 |
| 2.3 | Typography & Font Engine | 16 | 4 | 0 | 20 | 0 |
| | **Domain 2 Total** | **48** | **7** | **0** | **55** | **3** |

### 2.1 GPU Rendering Pipeline & Shader Passes — 9 / 2 / 0 (11 in-scope, 1 out of scope)

- `[x]` **Instanced cell rendering (single-pass & split BG/FG multi-pass for z-layered graphics)**
  - *`term`*: `cell_vs_src`/`cell_fs_src` (`src/platform/gpu/glsl.fol`) supports `u_pass = 0` (non-default bg), `1` (fg/glyphs/decorations/cursor), `2` (single-pass combined), interleaved with 3 Kitty graphics z-tiers (`draw_kitty_tier` in `src/render/gpu.fol`).
- `[~]` **Linear-light premultiplied compositing & sRGB transfer (`linear2srgb.slang`, `blit.slang`, `GammaLUT`)**
  - *`term`*: Uses IEC 61966-2-1 `srgb_to_lin`/`lin_to_srgb`/`lin_alpha` inside `cell_fs_src` for mono glyph compositing; **gap:** renders into `GL_RGBA8` FBO rather than a dedicated linear FBO + blit pass.
- `[x]` **Text composition strategy, gamma adjustment & contrast boost (`text_composition_strategy`)**
  - *`term`*: `u_render_opts.z` (`gamma_exp`), multiplicative `text_contrast`, and `legacy` gamma-incorrect compositing live in `glsl.fol` & `draw.fol`.
- `[x]` **Foreground contrast enforcement (`text_fg_override_threshold`)**
  - *`term`*: WCAG `ratio` (1.0–21.0) and `%` luminance-difference black/white threshold modes wired in `cell_vs_src()` (`glsl.fol`).
- `[x]` **Dual monochrome + color glyph GPU atlas**
  - *`term`*: Dual 2D textures (`2048×2048` `GL_R8` mono + `1024×1024` `GL_RGBA8` color emoji) with 8192-entry open-addressed hash table (`src/platform/gpu/atlas.fol`).
- `[x]` **Graphics shader pass (`graphics.slang`: standard, premultiplied, alpha-mask)**
  - *`term`*: `img_prog` supports straight RGBA, premultiplied input, alpha-mask tinting, and `u_img_alpha` (`glsl.fol`, `shaders_ext.fol`, `draw.fol`).
- `[x]` **Background image & tint passes (`bgimage.slang`, `tint.slang`)**
  - *`term`*: All 8 layouts (`contain`, `cover`, `stretch`, `tile`, `mirror-tiled`, `clamped`, `centered`, `cscaled`), `background_image_linear`, `background_tint`, `background_tint_gaps`, glob cycling (`resolve_bg_image_glob`), and PNG/JPEG/BMP/GIF decoding (`render/img_decoders.fol`, `media_io.fol`, `post.fol`).
- `[x]` **Compensatory window padding fill (`padding.slang` / `padding_fill_strategy neighboring_cell`)**
  - *`term`*: `window_padding_extend` (`window_padding_color = extend`) extends outer edge cell quads to framebuffer edges in `cell_vs_src()` (`glsl.fol`).
- `[—]` **Window border & SDF rounded-rectangle shaders (`border.slang`, `rounded_rect.slang`, `kitty/borders.py`)** *(out of scope — split-pane borders)*
- `[x]` **Cursor trail shader pass (`trail.slang` + morphing quad)**
  - *`term`*: `trail_prog` implements 4-corner exponential fast/slow decay, separate X/Y `cursor_trail_start_threshold`, `cursor_trail_color` override, and active-cursor cutout (`glsl.fol`, `post.fol`).
- `[~]` **Custom post-processing shader pipeline (`custom_shaders`, Slang `.pipeline`)**
  - *`term`*: Ghostty/Shadertoy-compatible GLSL ES 3.00 post-processing chain (up to 8 shaders via ping-pong FBOs) with `iChannel0`, persistent `iChannel1`, `iMouse`, cursor/focus/palette uniforms, and 6 built-in presets (`crt`, `bloom`, `negative`, `spotlight`, `focus-highlight`, `dim-inactive-windows`); **gap:** GLSL ES 3.00 rather than Kitty's Slang `.pipeline` DSL.
- `[x]` **Screenshot linear-space 2×2 downsampling (`screenshot.slang`)**
  - *`term`*: `downsample_rgba_2x2_linear` in `src/platform/gpu/shaders_ext.fol`.

### 2.2 Text Decorations, Cursor, Colors & Window Visual Effects — 23 / 1 / 0 (24 in-scope, 2 out of scope)

- `[x]` **Underline styles (straight, double, curly/undercurl, dotted, dashed) + SGR 58/59 color** — all 5 styles in `sgr.fol` & `glsl.fol` with independent `v_ul` RGB.
- `[x]` **`undercurl_style` (`thin-sparse`, `thin-dense`, `thick-sparse`, `thick-dense`)** — all 4 variants in `glsl.fol` & `core/app/kitty_opts.fol`.
- `[x]` **`underline_exclusion` (descender skip)** — descender-aware underline alpha exclusion in `glsl.fol`.
- `[x]` **Strikethrough (SGR 9/29)** — configurable position/thickness via `modify_font` in `glsl.fol`.
- `[x]` **Overline (SGR 53/55)** *(exceeds Kitty 0.49.1)* — `FLAG_OVERLINE` in `glsl.fol` and sized-text spans (`cluster.fol`).
- `[x]` **URL & OSC 8 hyperlink hover styling (`url_color`, `url_style`, `underline_hyperlinks`, `show_hyperlink_targets`)** — configurable color, style, `hover`/`always`/`never`, and modifier-gated target previews (`core/app/kitty_opts.fol`, `render/gpu.fol`).
- `[x]` **Cursor shapes & thicknesses (block, beam, underline, unfocused shape)** — `cursor_shape_unfocused`, `cursor_beam_thickness`, `cursor_underline_thickness` (`glsl.fol`, `core/app/kitty_opts.fol`).
- `[x]` **Cursor color, cursor text color & reverse-video (`cursor`, `cursor_text_color`)** — `#RRGGBB`, `none`, `background` keyword, and automatic low-contrast fallback (`glsl.fol`).
- `[x]` **Cursor blink interval, CSS easing curves & inactivity timeout (`cursor_blink_interval`, `cursor_stop_blinking_after`)** — configurable blink interval + CSS `cubic-bezier`/`steps`/`ease*` easing (`parse_easing`/`eval_easing` in `kitty_opts.fol`).
- `[~]` **Multiple cursors protocol rendering (`CSI > ... SP q`)** — up to 256 extra cursors via post-pass quads (`draw_extra_cursors_gpu` in `render/overlay.fol`); **gap:** overlay quads rather than per-cell fg recoloring.
- `[x]` **Background opacity & dynamic opacity (`background_opacity`, `dynamic_background_opacity`)** — 0–100% default-bg transparency over premultiplied ARGB8888 DMA-BUF + runtime keybinds.
- `[x]` **Background blur (`background_blur`)** — `ext_background_effect_manager_v1` + `org_kde_kwin_blur_manager` with numeric `bg_blur_radius` (`protocols_ext.fol`, `extras.fol`).
- `[x]` **Transparent background colors (`transparent_background_colors`)** — up to 7 colors with per-color `@opacity` overrides via `u_trans_bg[7]` & `u_trans_bg_alpha[7]` (`glsl.fol`, `render/visuals.fol`).
- `[x]` **Inactive window text dimming (`inactive_text_alpha`)** — `0.0..1.0` and negative OS-unfocused semantics (`glsl.fol`, `kitty_kv.fol`).
- `[x]` **Faint/dim text opacity (`dim_opacity` / `faint_opacity`), SGR conceal & SGR blink** — `faint_opacity` (0–100%) on mono and color emoji glyphs, SGR 8 conceal, SGR 5/6 blink (`glsl.fol`).
- `[x]` **Mark highlighting (`mark1..3_foreground`, `mark1..3_background`)** — all 3 mark foreground & background colors (`u_mark_fg[3]` / `u_mark_bg[3]` in `glsl.fol`).
- `[x]` **Selection colors (`selection_foreground`, `selection_background`, reverse-video)** — `#RRGGBB` and `none` reverse-video mode (`glsl.fol`, `kitty_kv.fol`).
- `[x]` **Visual bell overlay (`visual_bell_duration`, `visual_bell_color`, CSS easing)** — `draw_visual_bell_gpu` with `visual_bell_ease` CSS easing (`render/overlay.fol`, `kitty_opts.fol`).
- `[x]` **Window logo (`window_logo_path`, `window_logo_position`, `window_logo_alpha`, `window_logo_scale`)** — `compute_logo_rect`, `upload_window_logo`, `draw_window_logo` (`kitty_opts.fol`, `shaders_ext.fol`, `render/overlay.fol`).
- `[x]` **Scrollbar rendering & styling (`scrollbar` + 12 options)** — all 6 visibility modes (`auto`, `always`, `never`, `scrolled`, `hovered`, `scrolled-and-hovered`), SDF rounded `draw_rect_rounded_blend`, and all 13 `ScrollbarStyle` options (`kitty_opts.fol`, `shaders_ext.fol`, `render/overlay.fol`).
- `[x]` **Progress bar rendering (`OSC 9;4`, `progress_bar`)** — all 5 positions (`top`/`bottom`/`left`/`right`/`hidden`) and all OSC 9;4 states including animated indeterminate (`render/overlay.fol`).
- `[x]` **Window padding, margins & `placement_strategy`** — 1/2/3/4-edge `compute_padding_ex` and all 9 `placement_strategy` anchors (`kitty_opts.fol`, `render/gpu.fol`).
- `[—]` **Tab bar visual styles & layout (`tab_bar_edge`, `tab_bar_style`, templates, colors)** *(out of scope — multiplexer/tabs)*.
- `[—]` **Window title bars (`window_title_bar`, `window_title_template`, colors, alignment)** *(out of scope — multiplexer/splits)*.
- `[x]` **Wide-gamut color formats (OKLCH / CIE LAB / Display-P3) & `palette_generate`** — CSS Color 4 parser + `generate_palette_256` (`fixed`/`semantic`/`legacy`) (`osc/palette.fol`, `kitty_opts.fol`).
- `[x]` **Pixel-smooth & momentum scrolling (`pixel_scroll`, `momentum_scroll`)** — `u_scroll_px` shader offset + Wayland `axis_value120`/`axis_stop` + config options (`glsl.fol`, `protocols_ext.fol`, `kitty_opts.fol`).

### 2.3 Typography & Font Engine — 16 / 4 / 0 (20)

- `[x]` **System font discovery & matching (Fontconfig)** — `FontSpec` (`family=`, `style=`, `postscript_name=`, `full_name=`, `variable_name=`, `features=`, axes) + `FC_DUAL` & `FC_MONO` discovery (`platform/font/spec.fol`, `fc.fol`).
- `[x]` **Bold / Italic / Bold-Italic faces (`bold_font`, `italic_font`, `bold_italic_font` & `FontSpec`)** — independent face overrides, structured `FontSpec` parser, and faux-bold/oblique shear fallback (`platform/font/spec.fol`, `symmap.fol`, `raster.fol`).
- `[x]` **Font size & DPI scaling (`font_size`)** — floating-point pt sizing via `set_size_pt` (`FT_Set_Char_Size`), Wayland fractional scale (`scale_120`), and runtime zoom (`platform/font/lib.fol`).
- `[x]` **`modify_font` (cell metrics, baseline, decoration geometry)** — `parse_modify_font_line` supporting `%`/`px`/`pt` for `cell_width`, `cell_height`, `baseline`, `underline_position`, `underline_thickness`, `strikethrough_position`, `strikethrough_thickness` (`platform/font/spec.fol`, `lib.fol`).
- `[x]` **`symbol_map` (Unicode codepoint range → font family)** — expanded `MAX_SYMMAP = 256` + automatic `Symbols Nerd Font Mono` discovery (`platform/font/symmap.fol`, `spec.fol`).
- `[x]` **`narrow_symbols` & multi-cell PUA/symbol overflow** — expanded `MAX_NARROW = 256` with arbitrary `N`-cell width locking (`platform/font/symmap.fol`).
- `[x]` **HarfBuzz text shaping, programming ligatures & `disable_ligatures` / `force_ltr`** — ligature shaping (`never`/`cursor`/`always`) + automatic RTL detection (`HB_DIRECTION_RTL`) + `force_ltr` override (`platform/font/shape.fol`, `spec.fol`).
- `[x]` **OpenType `font_features`** — global and per-PostScript-name scoped OpenType feature rules (`parse_scoped_features` in `platform/font/spec.fol`, `shape.fol`).
- `[~]` **Variable fonts & OpenType axes (`wght`, `wdth`, `ital`, `slnt`, named styles)** — parses axes via `FontSpec` & `font.variations` and calls `hb_font_set_variations`; **gap:** `FT_Set_Var_Design_Coordinates` C binding pending for FreeType raster outlines.
- `[~]` **Bundled Nerd Font (`SymbolsNerdFontMono-Regular.ttf`)** — auto-discovers installed `Symbols Nerd Font Mono` via `discover_nerd_font_family()`; **gap:** not statically embedded into the binary.
- `[x]` **Procedural Box Drawing & Block Elements (`U+2500–U+259F`) + `box_drawing_scale`** — all 160 glyphs with 4-tier `box_drawing_scale` thickness scaling (`core/sprites/box.fol`, `lib.fol`).
- `[x]` **Procedural Braille Patterns (`U+2800–U+28FF`)** — all 256 Braille patterns (`core/sprites/lib.fol`).
- `[x]` **Procedural Legacy Computing — Sextants, Smooth Mosaics & Lines (`U+1FB00–U+1FBEF`)** — all 209 glyphs including `U+1FB70–U+1FBEF` (`core/sprites/lib.fol`, `ext.fol`).
- `[x]` **Procedural Legacy Computing Supplement — Octants (`U+1CD00–U+1CDE5`) & Extra Shapes** — all 230 octants + 136 supplement glyphs (`U+1CC1B–U+1CEAF`) + 15 geometric shapes (`U+25C9..U+25E5`) (`core/sprites/lib.fol`, `ext.fol`).
- `[x]` **Procedural Powerline & Extra Separators (`U+E0B0–U+E0BF`, `U+E0D6–U+E0D7`)** — 28 Powerline glyphs (`core/sprites/lib.fol`).
- `[x]` **Procedural Progress Bar & Spinner PUA Glyphs (`U+EE00–U+EE0B`)** — all 12 glyphs (`core/sprites/lib.fol`).
- `[~]` **Color Emoji & Multi-Codepoint Grapheme Clusters (ZWJ, skin tones, flags, VS15/VS16, COLRv0/v1)** — up to 16 codepoints with HarfBuzz shaping, VS15/VS16 switching, `"emoji"` fallback, combining-mark overlay, BGRA downscaling; **gap:** no Cairo/COLRv1 vector paint rendering.
- `[x]` **Kitty Text Sizing Protocol (`OSC 66`)** — parser, span state, scaled FreeType RGBA rasterization with alignment & decorations (`cluster.fol`), 64-slot LRU GPU quad cache (`draw.fol`).
- `[~]` **Dynamic Fallback Font Chain & Caching** — Fontconfig `FcFontSort`/`FcFontMatch` + `FcCharSet` + cached `FtFace`/`HbFont` pairs (`fc.fol`); **gap:** fixed cap `MAX_FALLBACKS = 16`.
- `[x]` **FreeType Hinting, Stem Darkening & Bitmap Strike / Oversized PUA Scaling** — stem darkening (`cff`/`type1`/`t1cid`/`autofitter`), `FT_LOAD_TARGET_LIGHT | FT_LOAD_NO_BITMAP`, embedded bitmap strike selection, area-weighted oversized PUA downscaling (`raster.fol`, `symmap.fol`).

---

## 3. Configuration Options & CLI Flags

### 3.0 Summary Counts

| Section | `[x]` Impl | `[~]` Partial | `[ ]` Missing | In-Scope | `[—]` Out of Scope |
| :--- | ---: | ---: | ---: | ---: | ---: |
| 3.1 Fonts (`fonts`) | 16 | 0 | 0 | 16 | 0 |
| 3.2 Text Cursor (`cursor`) | 12 | 0 | 0 | 12 | 0 |
| 3.3 Scrollback (`scrollback`) | 24 | 0 | 0 | 24 | 0 |
| 3.4 Mouse (`mouse` + `mouse.mousemap`) | 21 | 0 | 0 | 21 | 1 |
| 3.5 Performance (`performance`) | 3 | 0 | 0 | 3 | 0 |
| 3.6 Terminal Bell (`bell`, in-scope) | 7 | 0 | 0 | 7 | 1 |
| 3.7 Window Layout (`window`) | 15 | 1 | 0 | 16 | 24 |
| 3.8 Tab Bar (`tabbar`) *(out of scope — multiplexer)* | 0 | 0 | 0 | 0 | 26 |
| 3.9 Color Scheme (`colors` + `colors.table`*) | 22 | 0 | 0 | 22 | 0 |
| 3.10 Advanced (`advanced`, in-scope) | 19 | 5 | 0 | 24 | 1 |
| 3.11 OS Specific (`os`, Wayland in-scope) | 2 | 0 | 0 | 2 | 0 |
| 3.12 Keyboard Shortcuts (`shortcuts`) | 6 | 0 | 0 | 6 | 0 |
| **Config Options Subtotal (in-scope)** | **147** | **6** | **0** | **153** | **53** |
| **3.13 CLI Flags (`kitty/cli.py`)** | **23** | **3** | **0** | **26** | **1** |
| **Domain 3 Total (in-scope)** | **170** | **9** | **0** | **179** | **54** |

*\*`color0`..`color255` (256 individual options) are counted as 1 grouped entry (`478` raw Kitty options = `206` in-scope entries − `1` + `256` expanded color slots + `17` platform-specific options in §3.14).*

### 3.1 Fonts (`fonts`) — 16 / 0 / 0 (16)

- `[x]` `font_family` — `term.font.family` / `--font`, `--font-family`
- `[x]` `bold_font` — `term.font.bold` / `--bold-font` (`auto` or `FontSpec`)
- `[x]` `italic_font` — `term.font.italic` / `--italic-font` (`auto` or `FontSpec`)
- `[x]` `bold_italic_font` — `term.font.bold_italic` / `--bold-italic-font` (`auto` or `FontSpec`)
- `[x]` `font_size` — `term.font.size` / `--font-size` (integer & floating-point pt via `font_size_x10`)
- `[x]` `force_ltr` — `term.font.force_ltr` / `--force-ltr`
- `[x]` `symbol_map` — `term.font.symbol_map` / `--symbol-map` (up to 256 rules)
- `[x]` `narrow_symbols` — `term.font.narrow_symbols` / `--narrow-symbols` (up to 256 rules, N-cell width)
- `[x]` `disable_ligatures` — `term.font.disable_ligatures` / `--disable-ligatures` (`never` | `cursor` | `always`)
- `[x]` `font_features` — `term.font.features` / `--font-features` (global and per-PostScript-name scoped)
- `[x]` `modify_font` — `term.font.modify_font` + `adjust_cell_w`/`h`/`baseline` (`%`/`px`/`pt`, underline/strikethrough pos & thickness)
- `[x]` `box_drawing_scale` — `term.font.box_drawing_scale` / `--box-drawing-scale`
- `[x]` `undercurl_style` — `term.font.undercurl_style` / `--undercurl-style`
- `[x]` `underline_exclusion` — `term.font.underline_exclusion` / `--underline-exclusion`
- `[x]` `text_composition_strategy` — `term.colors.text_composition_strategy` (`platform`, `legacy`, or `<gamma> <contrast>`)
- `[x]` `text_fg_override_threshold` — `term.colors.text_fg_override_threshold` / `minimum_contrast` (`ratio` or `%` mode)

### 3.2 Text Cursor Customization (`cursor`) — 12 / 0 / 0 (12)

- `[x]` `cursor` — `term.colors.cursor` (`#RRGGBB` or `none` reverse-video)
- `[x]` `cursor_text_color` — `term.colors.cursor_text` (`#RRGGBB`, `none`, or `background`)
- `[x]` `cursor_shape` — `term.cursor.shape` / `--cursor-shape`, `--cursor-style` (`block` | `underline` | `beam`/`bar`)
- `[x]` `cursor_shape_unfocused` — `term.cursor.shape_unfocused` (`block`, `beam`, `underline`, `hollow`, `unchanged`)
- `[x]` `cursor_beam_thickness` — `term.cursor.beam_thickness`
- `[x]` `cursor_underline_thickness` — `term.cursor.underline_thickness`
- `[x]` `cursor_blink_interval` — `term.cursor.blink_interval` (seconds + optional CSS easing)
- `[x]` `cursor_stop_blinking_after` — `term.cursor.stop_blinking_after` (seconds `0..3600`)
- `[x]` `cursor_trail` — `term.cursor.trail` (`0..10000` ms)
- `[x]` `cursor_trail_decay` — `term.cursor.trail_decay` (`{ fast, slow }`)
- `[x]` `cursor_trail_start_threshold` — `term.cursor.trail_start_threshold` (single int or separate `x y` thresholds)
- `[x]` `cursor_trail_color` — `term.cursor.trail_color`

### 3.3 Scrollback (`scrollback`) — 24 / 0 / 0 (24)

- `[x]` `scrollback_lines` — `term.scrollback.lines` / `--scrollback-lines` (dynamic `Screen.set_scrollback_cap`, `0..100000` or `-1`)
- `[x]` `scrollbar` — `term.scrollbar.mode` / `term.window.scrollbar` (`auto`, `always`, `never`, `scrolled`, `hovered`, `scrolled-and-hovered`)
- `[x]` `scrollbar_interactive` — `term.scrollbar.interactive`
- `[x]` `scrollbar_jump_on_click` — `term.scrollbar.jump_on_click`
- `[x]` `scrollbar_width` — `term.scrollbar.width`
- `[x]` `scrollbar_hover_width` — `term.scrollbar.hover_width`
- `[x]` `scrollbar_handle_opacity` — `term.scrollbar.handle_opacity`
- `[x]` `scrollbar_radius` — `term.scrollbar.radius`
- `[x]` `scrollbar_gap` — `term.scrollbar.gap`
- `[x]` `scrollbar_min_handle_height` — `term.scrollbar.min_handle_height`
- `[x]` `scrollbar_hitbox_expansion` — `term.scrollbar.hitbox_expansion`
- `[x]` `scrollbar_track_opacity` — `term.scrollbar.track_opacity`
- `[x]` `scrollbar_track_hover_opacity` — `term.scrollbar.track_hover_opacity`
- `[x]` `scrollbar_handle_color` — `term.scrollbar.handle_color`
- `[x]` `scrollbar_track_color` — `term.scrollbar.track_color`
- `[x]` `progress_bar` — `term.window.progress_bar` (`top` | `bottom` | `left` | `right` | `hidden`)
- `[x]` `scrollback_pager` — `term.scrollback.pager` / `--scrollback-pager`
- `[x]` `scrollback_pager_history_size` — `term.scrollback.pager_history_size`
- `[x]` `scrollback_fill_enlarged_window` — `term.scrollback.fill_enlarged_window`
- `[x]` `wheel_scroll_multiplier` — `term.mouse.wheel_scroll_multiplier` (float + negative inversion)
- `[x]` `wheel_scroll_min_lines` — `term.mouse.wheel_scroll_min_lines`
- `[x]` `touch_scroll_multiplier` — `term.mouse.touch_scroll_multiplier`
- `[x]` `pixel_scroll` — `term.scrollback.pixel_scroll`
- `[x]` `momentum_scroll` — `term.scrollback.momentum_scroll`

### 3.4 Mouse (`mouse` + `mouse.mousemap`) — 21 / 0 / 0 (21 in-scope, 1 out of scope)

- `[x]` `mouse_hide_wait` — `term.mouse.hide_wait` / `hide_while_typing` (idle seconds or hide-while-typing)
- `[x]` `url_color` — `term.colors.url_color`
- `[x]` `url_style` — `term.mouse.url_style`
- `[x]` `open_url_with` — `term.mouse.open_url_with` + `term.hints.open_actions`
- `[x]` `url_prefixes` — `term.mouse.url_prefixes` + `term.hints.links`
- `[x]` `detect_urls` — `term.mouse.detect_urls`
- `[x]` `url_excluded_characters` — `term.mouse.url_excluded_characters`
- `[x]` `show_hyperlink_targets` — `term.mouse.show_hyperlink_targets` + `term.hints.link_previews`
- `[x]` `underline_hyperlinks` — `term.mouse.underline_hyperlinks` (`hover`, `always`, `never`)
- `[x]` `copy_on_select` — `term.selection.copy_on_select` (`off`/`clipboard`/`primary`/named buffer)
- `[x]` `clear_selection_on_clipboard_loss` — `term.selection.clear_on_clipboard_loss`
- `[x]` `paste_actions` — `term.clipboard.*` + `replace-dangerous-control-codes`, `replace-newline`, `filter`, `no-op`
- `[x]` `strip_trailing_spaces` — `term.clipboard.trim_trailing_spaces` / `strip_trailing_spaces` (`never`/`smart`/`always`)
- `[x]` `select_by_word_characters` — `term.selection.word_chars`
- `[x]` `select_by_word_characters_forward` — `term.selection.word_chars_forward`
- `[x]` `click_interval` — `term.mouse.click_repeat_interval` / `click_interval` (ms or seconds float)
- `[—]` `focus_follows_mouse` *(out of scope — split panes)*
- `[x]` `pointer_shape_when_grabbed` — `term.mouse.pointer_shape_when_grabbed`
- `[x]` `default_pointer_shape` — `term.mouse.default_pointer_shape`
- `[x]` `pointer_shape_when_dragging` — `term.mouse.pointer_shape_when_dragging`
- `[x]` `drag_threshold` — `term.mouse.drag_threshold`
- `[x]` `clear_all_mouse_actions` — `term.clear_mouse_maps()` / `--mouse-map clear` / `clear_all_mouse_actions`

### 3.5 Performance Tuning (`performance`) — 3 / 0 / 0 (3)

- `[x]` `repaint_delay` — `term.performance.repaint_delay`
- `[x]` `input_delay` — `term.performance.input_delay`
- `[x]` `sync_to_monitor` — `term.performance.sync_to_monitor`

### 3.6 Terminal Bell (`bell`, in-scope) — 7 / 0 / 0 (7 in-scope, 1 out of scope)

- `[x]` `enable_audio_bell` — `term.bell.audio` / `--enable-audio-bell`
- `[x]` `visual_bell_duration` — `term.bell.visual_duration` (`0..5000` ms + CSS easing)
- `[x]` `visual_bell_color` — `term.bell.visual_color`
- `[x]` `window_alert_on_bell` — `term.window.alert_on_bell`
- `[—]` `bell_on_tab` *(out of scope — tabs)*
- `[x]` `command_on_bell` — `term.bell.command` / `command_on_bell`
- `[x]` `bell_path` — `term.bell.path` / `bell_path`
- `[x]` `linux_bell_theme` — `term.bell.linux_theme` / `linux_bell_theme`

### 3.7 Window Layout (`window`) — 15 / 1 / 0 (16 in-scope, 24 out of scope)

- `[x]` `remember_window_size` — `term.window.remember_size`
- `[x]` `initial_window_width` — `term.window.width` / `initial_window_width` (px and `c` cell-unit suffix)
- `[x]` `initial_window_height` — `term.window.height` / `initial_window_height` (px and `c` cell-unit suffix)
- `[~]` `remember_window_position` — parsed in `kitty_kv.fol`; Wayland compositors do not allow applications to restore screen coordinates.
- `[—]` `enabled_layouts` *(out of scope — layouts)*
- `[—]` `window_resize_step_cells` *(out of scope — splits)*
- `[—]` `window_resize_step_lines` *(out of scope — splits)*
- `[—]` `window_border_width` *(out of scope — splits)*
- `[—]` `draw_minimal_borders` *(out of scope — splits)*
- `[—]` `window_border_radius` *(out of scope — splits)*
- `[—]` `draw_window_borders_for_single_window` *(out of scope — splits)*
- `[—]` `window_margin_width` *(out of scope — splits)*
- `[—]` `single_window_margin_width` *(out of scope — splits)*
- `[x]` `window_padding_width` — `term.window.padding_width` / `padding` (1/2/3/4 per-side values)
- `[—]` `single_window_padding_width` *(out of scope — splits)*
- `[x]` `placement_strategy` — `term.window.placement_strategy` (all 9 anchor alignments)
- `[x]` `padding_fill_strategy` — `term.window.padding_extend` (`extend` | `background`)
- `[—]` `active_border_color` *(out of scope — splits)*
- `[—]` `inactive_border_color` *(out of scope — splits)*
- `[—]` `bell_border_color` *(out of scope — splits)*
- `[x]` `inactive_text_alpha` — `term.window.inactive_text_alpha` (`0.0..1.0` & negative mode)
- `[x]` `hide_window_decorations` — `term.window.hide_decorations` (`yes`, `no`, `titlebar-only`)
- `[x]` `window_logo_path` — `term.logo.path` / `window_logo_path`
- `[x]` `window_logo_position` — `term.logo.position` / `window_logo_position`
- `[x]` `window_logo_alpha` — `term.logo.alpha` / `window_logo_alpha`
- `[x]` `window_logo_scale` — `term.logo.scale` / `window_logo_scale`
- `[x]` `resize_debounce_time` — `term.window.resize_debounce_time`
- `[x]` `resize_in_steps` — `term.window.resize_in_steps`
- `[—]` `visual_window_select_characters` *(out of scope — splits)*
- `[x]` `confirm_os_window_close` — `term.window.confirm_close` (boolean or signed integer count threshold)
- `[—]` `window_drag_tolerance` *(out of scope — splits)*
- `[—]` `window_title_bar` *(out of scope — splits)*
- `[—]` `window_title_bar_min_windows` *(out of scope — splits)*
- `[—]` `window_title_template` *(out of scope — splits)*
- `[—]` `active_window_title_template` *(out of scope — splits)*
- `[—]` `window_title_bar_active_foreground` *(out of scope — splits)*
- `[—]` `window_title_bar_active_background` *(out of scope — splits)*
- `[—]` `window_title_bar_inactive_foreground` *(out of scope — splits)*
- `[—]` `window_title_bar_inactive_background` *(out of scope — splits)*
- `[—]` `window_title_bar_align` *(out of scope — splits)*

### 3.8 Tab Bar (`tabbar`) — Out of Scope (26 options, multiplexer job)

*(All 26 `tab_bar_*` / `tab_*` / `active_tab_*` / `inactive_tab_*` options are `[—]` out of scope: `tab_bar_edge`, `tab_bar_margin_width`, `tab_bar_margin_height`, `tab_bar_style`, `tab_bar_filter`, `tab_bar_align`, `tab_bar_show_new_tab_button`, `tab_bar_min_tabs`, `tab_switch_strategy`, `tab_fade`, `tab_separator`, `tab_powerline_style`, `tab_activity_symbol`, `tab_title_max_length`, `tab_title_max_lines`, `tab_title_wrap`, `tab_title_template`, `active_tab_title_template`, `active_tab_foreground`, `active_tab_background`, `active_tab_font_style`, `inactive_tab_foreground`, `inactive_tab_background`, `inactive_tab_font_style`, `tab_bar_background`, `tab_bar_margin_color`.)*

### 3.9 Color Scheme (`colors` + `colors.table`) — 22 / 0 / 0 (22 entries)

- `[x]` `foreground` — `term.colors.fg` / `--fg`, `--foreground`
- `[x]` `background` — `term.colors.bg` / `--bg`, `--background`
- `[x]` `background_opacity` — `term.opacity`, `term.window.opacity` / `--opacity`, `--background-opacity`
- `[x]` `background_blur` — `term.window.blur` / `--background-blur` (boolean or numeric radius)
- `[x]` `transparent_background_colors` — `term.colors.transparent_bg` (up to 7 colors with per-color `@opacity`)
- `[x]` `dynamic_background_opacity` — `term.window.dynamic_opacity`
- `[x]` `background_image` — `term.window.background_image` (PNG/JPEG/BMP/GIF + glob cycling)
- `[x]` `background_image_layout` — `term.window.background_image_layout` (all 8 layouts including `mirror-tiled`/`clamped`/`centered`/`cscaled`)
- `[x]` `background_image_linear` — `term.window.background_image_linear`
- `[x]` `background_tint` — `term.window.background_tint`
- `[x]` `background_tint_gaps` — `term.window.background_tint_gaps`
- `[x]` `dim_opacity` — `term.colors.faint_opacity`
- `[x]` `selection_foreground` — `term.colors.selection_fg` (`#RRGGBB` or `none`)
- `[x]` `selection_background` — `term.colors.selection_bg` (`#RRGGBB` or `none` reverse-video)
- `[x]` `palette_generate` — `term.colors.palette_generate` (`fixed`, `semantic`, `legacy`)
- `[x]` `color0`..`color255` *(256 options)* — `term.colors.palette[0..255]` / `--palette N=#RRGGBB`, `--color0`..`--color255`
- `[x]` `mark1_foreground` — `term.colors.mark1_fg`
- `[x]` `mark1_background` — `term.colors.mark1`
- `[x]` `mark2_foreground` — `term.colors.mark2_fg`
- `[x]` `mark2_background` — `term.colors.mark2`
- `[x]` `mark3_foreground` — `term.colors.mark3_fg`
- `[x]` `mark3_background` — `term.colors.mark3`

### 3.10 Advanced (`advanced`, in-scope) — 19 / 5 / 0 (24 in-scope, 1 out of scope)

- `[x]` `shell` — `term.shell` / `--shell`
- `[x]` `editor` — `term.advanced.editor`
- `[x]` `close_on_child_death` — `term.advanced.close_on_child_death`
- `[~]` `remote_control_password` — `term.ipc.password`; gap (Domain 6): single shared password string.
- `[x]` `allow_remote_control` — `term.ipc.allow_remote_control` (`no` | `yes` | `socket-only` | `password`)
- `[~]` `listen_on` — `term.ipc.listen_on` (`unix:/path`, `unix:@name`, `auto`); gap (Domain 6): no `tcp:` sockets.
- `[x]` `env` — `term.env.<KEY> = 'val' | false` / `env` KV
- `[~]` `custom_shaders` — `term.window.shaders` + `shader_animation` + 6 built-in presets; gap: GLSL ES 3.00 rather than Slang `.pipeline`.
- `[x]` `filter_notification` — `term.advanced.filter_notifications` / `filter_notification`
- `[~]` `watcher` — `term.on.<event>(fn_or_cmd)` / `--watcher <event>:<cmd>`; gap (Domain 6): Lua/shell callbacks rather than Python modules.
- `[x]` `exe_search_path` — `term.advanced.exe_search_path`
- `[x]` `update_check_interval` — parsed in `kitty_kv.fol` (no-op on Nix/local builds)
- `[x]` `auto_reload_config` — `term.advanced.auto_reload_config` (toggle/debounce over inotify live reload)
- `[—]` `startup_session` *(out of scope — sessions)*
- `[x]` `clipboard_control` — `term.advanced.clipboard_control` + `term.clipboard.read`/`write`
- `[x]` `clipboard_max_size` — `term.advanced.clipboard_max_size` (wired to OSC 5522 max MB)
- `[x]` `file_transfer_confirmation_bypass` — `term.advanced.file_transfer_bypass` (wired to OSC 5113 `pw=` bypass)
- `[x]` `allow_hyperlinks` — `term.advanced.allow_hyperlinks` (`yes`/`no`/`ask`)
- `[~]` `shell_integration` — `term.shell_integration`; gap (Domain 5): granular flags (`no-rc`/`no-cursor`/etc.) tracked for Domain 5.
- `[x]` `allow_cloning` — `term.advanced.allow_cloning`
- `[x]` `clone_source_strategies` — `term.advanced.clone_source_strategies`
- `[x]` `notify_on_cmd_finish` — `term.notify_on_command_finish` + focus/action/clear parsing in `kitty_kv.fol`
- `[x]` `term` — `term.term` / `--term` (`auto` -> `xterm-term` or custom `TERM`)
- `[x]` `terminfo_type` — `term.advanced.terminfo_type` (`path`, `direct`, `none`)
- `[x]` `forward_stdio` — `term.advanced.forward_stdio`

### 3.11 OS Specific Tweaks (`os`, Wayland in-scope) — 2 / 0 / 0 (2)

- `[x]` `wayland_titlebar_color` — `term.advanced.wayland_titlebar_color`
- `[x]` `wayland_enable_ime` — `term.advanced.wayland_enable_ime`

### 3.12 Keyboard Shortcuts (`shortcuts`) — 6 / 0 / 0 (6)

- `[x]` `kitty_mod` — `term.shortcuts.kitty_mod`
- `[x]` `remap_modifiers` — `term.shortcuts.remap_modifiers`
- `[x]` `clear_all_shortcuts` — `term.clear_keys()` / `--keybind clear`
- `[x]` `map_timeout` — `term.chord_timeout_ms` / `map_timeout`
- `[x]` `action_alias` — `term.shortcuts.action_aliases`
- `[x]` `kitten_alias` — `term.shortcuts.kitten_aliases`
*(Note: `map` keybinding definitions themselves are implemented via `term.keys[lhs] = rhs` / `--keybind`, `--map`.)*

### 3.13 CLI Flags (`kitty/cli.py` + `kitty/simple_cli_definitions.py`) — 23 / 3 / 0 (26 in-scope, 1 out of scope)

- `[x]` `-h`, `--help` — `-h`, `--help`
- `[x]` `-v`, `--version` — `-v`, `-V`, `--version`
- `[x]` `--class`, `--app-id` — `--class`, `--app-id`, `--app-class`
- `[x]` `--name`, `--os-window-tag` — `--name`, `--os-window-tag` (wired to `xdg_toplevel_tag_manager_v1`)
- `[x]` `-T`, `--title` — `-T` (locked title), `--title`
- `[x]` `-c`, `--config` — `-c`, `--config PATH`, `-c NONE`, multi-`-c` collection
- `[x]` `-o`, `--override` — `-o`, `--override key=val` plus `--<config-key>=<val>` with reload replay
- `[x]` `-d`, `--directory`, `--working-directory` — `-d`, `--directory`, `--working-directory`, `--cwd`
- `[x]` `--detach` — `--detach`
- `[x]` `--detached-log` — `--detached-log PATH`
- `[—]` `--session` *(out of scope — sessions)*
- `[x]` `--hold` — `--hold`
- `[x]` `-1`, `--single-instance` — `-1`, `--single-instance`, `--no-single-instance`
- `[x]` `--instance-group` — `--instance-group`, `--single-instance-group`
- `[x]` `--wait-for-single-instance-window-close` — `--wait-for-single-instance-window-close`
- `[~]` `--listen-on` — `--listen-on` (`unix:/path`, `unix:@name`, `auto`); gap: no `tcp:` socket support.
- `[x]` `--start-as` — `--start-as` (`normal`, `fullscreen`, `maximized`, `minimized`, `hidden`)
- `[~]` `--position` — accepted in `kitty_kv.fol`; Wayland does not allow apps to set screen coordinates.
- `[x]` `--grab-keyboard` — `--grab-keyboard` (wired to `zwp_keyboard_shortcuts_inhibit_manager_v1`)
- `[x]` `--dump-commands` — `--dump-commands`
- `[x]` `--replay-commands` — `--replay-commands PATH`
- `[x]` `--dump-bytes` — `--dump-bytes PATH`
- `[x]` `--debug-rendering`, `--debug-gl` — `--debug-rendering`, `--debug-gl`
- `[x]` `--debug-input`, `--debug-keyboard` — `--debug-input`, `--debug-keyboard`
- `[x]` `--debug-font-fallback` — `--debug-font-fallback`
- `[~]` `--watcher` — `--watcher <event>:<cmd>`; gap (Domain 6): shell event rule rather than Python watcher file path.
- `[x]` `-e`, `--execute` — `-e`, `--command`, `--execute`, `--`, and bare positional `[program-to-run ...]`

### 3.14 Platform-Specific / Out-of-Scope Kitty Options (17 total, excluded from parity counts)

- **macOS-only (16):** `macos_dock_badge_on_bell`, `menu_map`, `macos_titlebar_color`, `macos_option_as_alt`, `macos_hide_from_tasks`, `macos_quit_when_last_window_closed`, `macos_window_resizable`, `macos_thicken_font`, `macos_traditional_fullscreen`, `macos_fullscreen_ignore_safe_area_insets`, `macos_use_physical_screen_frame`, `macos_ns_window_layer`, `macos_show_window_title_in`, `macos_menubar_title_max_length`, `macos_custom_beam_cursor`, `macos_colorspace`.
- **X11 Selector (1):** `linux_display_server` *(`term` targets Wayland and bare-metal DRM/KMS via `--kms`, no X11 backend)*.

---

## 4. Mappable Actions, Keybindings, Mouse, Selection, Hints & Open Actions

### 4.0 Summary Counts

| # | Subsystem | `[x]` Impl | `[~]` Partial | `[ ]` Missing | In-Scope | `[—]` Out of Scope |
|---:|---|---:|---:|---:|---:|---:|
| 4.1 | Official Kitty 0.49.1 Mappable Actions (11 groups) | 12 | 29 | 52 | 93 | 49 |
| 4.2 | Hints Kitten (`kitten hints`: types, programs, options) | 7 | 3 | 12 | 22 | 0 |
| 4.3 | `mouse_map` Syntax, 11 `mouse_selection` Modes & Mouse/URL Options | 12 | 11 | 17 | 40 | 2 |
| 4.4 | Keybind Syntax, Modes, Modifiers & Aliases | 8 | 8 | 11 | 27 | 0 |
| 4.5 | `open-actions.conf` & `launch-actions.conf` | 5 | 5 | 11 | 21 | 0 |
| | **Domain 4 Total** | **44** | **56** | **103** | **203** | **51** |

*(6 of the 52 in-scope missing official actions are macOS-only -> 46 Linux-applicable missing actions. 49 official actions — split panes, tabs, layouts, sessions — are `[—]` out of scope. Kitty also accepts 5 legacy/internal parser names not decorated with `@ac`: `pipe`, `set_font_size`, `run_kitten`, `run_simple_kitten`, `visual_window_select_action_trigger`.)*

### 4.1 Official Kitty 0.49.1 Mappable Actions (93 In-Scope, 49 Out of Scope)

| Kitty Group | `[x]` | `[~]` | `[ ]` | In-Scope | `[—]` Out of Scope |
|---|---:|---:|---:|---:|---:|
| Clipboard (`cp`) | 2 | 6 | 6 | 14 | 0 |
| Scrolling (`sc`) | 4 | 6 | 5 | 15 | 0 |
| Window Management (`win`) | 1 | 4 | 7 | 12 | 29 |
| Tab Management (`tab`) *(out of scope — multiplexer)* | 0 | 0 | 0 | 0 | 12 |
| Layout Management (`lay`) *(out of scope — multiplexer)* | 0 | 0 | 0 | 0 | 5 |
| Marks (`mk`) | 1 | 2 | 1 | 4 | 0 |
| Font Sizes (`fs`) | 0 | 1 | 0 | 1 | 0 |
| Mouse Actions (`mouse`) | 0 | 5 | 3 | 8 | 0 |
| Sessions (`session`) *(out of scope — multiplexer)* | 0 | 0 | 0 | 0 | 3 |
| Miscellaneous (`misc`) | 4 | 5 | 24 | 33 | 0 |
| Debugging (`debug`) | 0 | 0 | 6 | 6 | 0 |
| **Total** | **12** | **29** | **52** | **93** | **49** |

#### 4.1.1 Clipboard (`cp` — 14)

| Status | Kitty Action | `term` Equivalent / Gap |
|---|---|---|
| `[x]` | `copy_to_clipboard` | `copy_to_clipboard` (`ACT_COPY_TO_CLIPBOARD`); honors `clipboard.trim_trailing_spaces` & `selection.clear_on_copy` |
| `[x]` | `paste_from_clipboard` | `paste_from_clipboard` (`ACT_PASTE_FROM_CLIPBOARD`); paste protection, prompt URL quoting, bracketed paste |
| `[~]` | `paste_from_selection` | `paste_from_selection` reads primary selection only; does not fall back to clipboard when primary is empty |
| `[~]` | `copy_or_interrupt` | Achievable via `performable:ctrl+c=copy_to_clipboard`, no dedicated action name |
| `[~]` | `copy_and_clear_or_interrupt` | Achievable via `performable:ctrl+c=copy_to_clipboard` + `clear_on_copy`, no dedicated action name |
| `[~]` | `copy_or_noop` | Achievable via `performable:<key>=copy_to_clipboard`, no dedicated action name |
| `[~]` | `copy_last_command_output` | `select_last_output` selects last OSC 133 output and copies per `copy_on_select`; doesn't skip empty outputs or copy unconditionally |
| `[~]` | `paste` | `text:<str>` sends ANSI-C unescaped text to PTY, skips `paste_actions` safety checks and bracketed paste wrapping |
| `[ ]` | `clear_selection` | Internal `screen.clear_selection()` exists, not exposed as mappable action |
| `[ ]` | `copy_ansi_to_clipboard` | Copy selection with ANSI SGR formatting codes |
| `[ ]` | `copy_selection_or_last_command_output` | Copy active selection or fallback to last command output |
| `[ ]` | `copy_to_buffer` | Named private clipboard buffers |
| `[ ]` | `paste_from_buffer` | Paste from named private clipboard buffer |
| `[ ]` | `pass_selection_to_program` | Pass selection to external program / `@selection` |

#### 4.1.2 Scrolling (`sc` — 15)

| Status | Kitty Action | `term` Equivalent / Gap |
|---|---|---|
| `[x]` | `scroll_home` | `scroll_to_top` (`scroll_home` not aliased) |
| `[x]` | `scroll_end` | `scroll_to_bottom` (`scroll_end` not aliased) |
| `[x]` | `show_scrollback` | `open_scrollback_pager` / `show_scrollback` |
| `[x]` | `show_last_command_output` | `show_last_command_output` |
| `[~]` | `scroll_line_up` | `scroll_page_lines:1`; no `scroll_line_up` name or `smooth` option |
| `[~]` | `scroll_line_down` | `scroll_page_lines:-1`; no `scroll_line_down` name or `smooth` option |
| `[~]` | `scroll_page_up` | Scrolls by **half-page** (`rows / 2`) instead of full page |
| `[~]` | `scroll_page_down` | Scrolls by **half-page** (`rows / 2`) instead of full page |
| `[~]` | `scroll_to_prompt` | Supports prev/next/-N/+N via OSC 133; lacks 2nd `offset` arg and `0` (last-visited) mode |
| `[~]` | `search_scrollback` | `start_search` built-in incremental/regex overlay (not pager pre-seeded with selection; no alias) |
| `[ ]` | `scroll_prompt_to_top` | Scroll current prompt to top of viewport |
| `[ ]` | `scroll_prompt_to_bottom` | Scroll prompt to bottom pulling lines from scrollback |
| `[ ]` | `show_last_non_empty_command_output` | Show last non-empty command output in pager |
| `[ ]` | `show_last_visited_command_output` | Show output below last visited prompt |
| `[ ]` | `show_first_command_output_on_screen` | Show first visible command output in pager |

#### 4.1.3 Window Management (`win` — 12 in-scope, 29 out of scope)

| Status | Kitty Action | `term` Equivalent / Gap |
|---|---|---|
| `[x]` | `close_window` | `close_window` closes OS window |
| `[~]` | `close_os_window` | `close_window`/`quit` closes OS window; no `close_os_window` name |
| `[~]` | `quit` | Aliases `ACT_CLOSE_WINDOW` (current OS window only, not all OS windows) |
| `[~]` | `set_background_opacity` | `set_background_opacity:<0..100>` int % only; relative `+`/`-` and `default` use separate actions |
| `[~]` | `close_window_with_confirmation` | `window.confirm_close` on compositor close, no keybind action with `ignore-shell` |
| `[ ]` | `new_os_window` | Open new OS window from keybind (exists only via IPC `launch`) |
| `[ ]` | `new_os_window_with_cwd` | Open new OS window inheriting CWD |
| `[ ]` | `close_other_os_windows` | Close all other OS windows |
| `[ ]` | `nth_os_window` | Focus Nth OS window (or negative MRU) |
| `[ ]` | `set_window_title` | Interactively rename active window via prompt |
| `[ ]` | `toggle_fullscreen` | Toggle OS window fullscreen (`xdg_toplevel.set_fullscreen` not wired) |
| `[ ]` | `toggle_maximized` | Toggle OS window maximized (`xdg_toplevel.set_maximized` not wired) |

*(29 split-pane/tab actions in `win` are `[—]` out of scope — multiplexer job: `new_window`, `new_window_with_cwd`, `close_other_windows_in_tab`, `detach_window`, `next_window`, `previous_window`, `neighboring_window`, `first_window`..`tenth_window` [10], `nth_window`, `focus_visible_window`, `swap_with_window`, `move_window`, `move_window_forward`, `move_window_backward`, `move_window_to_top`, `resize_window`, `start_resizing_window`, `reset_window_sizes`, `toggle_tab`, `toggle_window_title_bars`.)*

#### 4.1.4 Tab Management (`tab` — 12, Out of Scope / Multiplexer)

*(All 12 tab actions are `[—]` out of scope: `close_tab`, `next_tab`, `previous_tab`, `new_tab`, `goto_tab`, `new_tab_with_cwd`, `close_other_tabs_in_os_window`, `move_tab_forward`, `move_tab_backward`, `detach_tab`, `select_tab`, `set_tab_title`.)*

#### 4.1.5 Layout Management (`lay` — 5, Out of Scope / Multiplexer)

*(All 5 layout actions are `[—]` out of scope: `goto_layout`, `last_used_layout`, `layout_action`, `next_layout`, `toggle_layout`.)*

#### 4.1.6 Marks (`mk` — 4)

| Status | Kitty Action | `term` Equivalent / Gap |
|---|---|---|
| `[x]` | `remove_marker` | `remove_marker` clears slot `1..3` or all |
| `[~]` | `toggle_marker` | `toggle_marker:<slot>:<regex>` (1 case-insensitive regex per slot); lacks `text`/`itext`/`regex`/`iregex`/`function` and multi-group specs |
| `[~]` | `scroll_to_mark` | `scroll_to_mark:prev\|next` across all slots; cannot filter by group `1..3` |
| `[ ]` | `create_marker` | Interactive prompt to create marker (IPC exists, not keybind) |

#### 4.1.7 Font Sizes (`fs` — 1)

| Status | Kitty Action | `term` Equivalent / Gap |
|---|---|---|
| `[~]` | `change_font_size` | Separate `increase_font_size[:N]`, `decrease_font_size[:N]`, `reset_font_size` (int pt, current window); lacks unified `all\|current [+|-|*|/]N` and floats |

#### 4.1.8 Mouse Actions (`mouse` — 8)

| Status | Kitty Action | `term` Equivalent / Gap |
|---|---|---|
| `[~]` | `mouse_handle_click` | Aliased to `MACT_OPEN_URL` only; ignores ordered `selection link prompt` sub-actions |
| `[~]` | `mouse_click_url` | `open_url` in `mouse_map` (left-button press only; no `mouse_click_url` name) |
| `[~]` | `mouse_selection` | Parsed in `mouse_map.fol`, but `wayland/mouse.fol` only dispatches `MACT_EXTEND_SELECTION` and hardcodes normal/rect/word/line; 5 of 11 modes |
| `[~]` | `mouse_select_command_output` | `select_output` in `mouse_map` (left-button press only; no alias) |
| `[~]` | `paste_selection` | Works in `mouse_map` on `press` events only (not `release`/`click`) |
| `[ ]` | `mouse_click_url_or_select` | Click URL only if no active selection |
| `[ ]` | `mouse_show_command_output` | Open clicked command output in scrollback pager |
| `[ ]` | `paste_selection_or_clipboard` | Paste primary selection, else clipboard |

#### 4.1.9 Sessions (`session` — 3, Out of Scope / Multiplexer)

*(All 3 session actions are `[—]` out of scope: `goto_session`, `save_as_session`, `close_session`.)*

#### 4.1.10 Miscellaneous (`misc` — 33)

| Status | Kitty Action | `term` Equivalent / Gap |
|---|---|---|
| `[x]` | `no_op` | `unbind` / `ignore` (or Lua `false`) unbinds and passes through to PTY (`no_op` not aliased) |
| `[x]` | `command_palette` | `command_palette` / `toggle_command_palette` |
| `[x]` | `open_url_with_hints` | `hints` (`url:open` default; `open_url_with_hints` not aliased) |
| `[x]` | `pop_keyboard_mode` | `deactivate_key_table` (`pop_keyboard_mode` not aliased) |
| `[~]` | `clear_terminal` | `clear_screen` and `reset` cover active screen; missing `scroll`, `scrollback`, `to_cursor`, `to_cursor_scroll`, `last_command`, `all` |
| `[~]` | `input_unicode_character` | CLI `term +unicode-input` exists, not wired as interactive overlay keybind |
| `[~]` | `load_config_file` | `reload_config` reloads active config; cannot pass explicit file paths |
| `[~]` | `push_keyboard_mode` | `activate_key_table:<name>` & `_once` (16-deep stack); lacks per-mode `on_unknown`/`on_action`/`timeout` |
| `[~]` | `send_text` | `text:<str>` / `csi:<str>` / `esc:<str>`; lacks `all\|normal\|application\|kitty` mode filter |
| `[ ]` | `discard_event` | Swallow key/mouse event without forwarding to PTY |
| `[ ]` | `combine` | Chain multiple actions on a single keypress |
| `[ ]` | `disable_ligatures_in` | Dynamically switch ligature mode in `active`/`tab`/`all` |
| `[ ]` | `edit_config_file` | Open active config file in `$EDITOR` |
| `[ ]` | `grab_keyboard` | Grab global keyboard input |
| `[ ]` | `ungrab_keyboard` | Release global keyboard grab |
| `[ ]` | `hide_macos_app` | *(macOS-only)* |
| `[ ]` | `hide_macos_other_apps` | *(macOS-only)* |
| `[ ]` | `minimize_macos_window` | *(macOS-only)* |
| `[ ]` | `macos_cycle_through_os_windows` | *(macOS-only)* |
| `[ ]` | `macos_cycle_through_os_windows_backwards` | *(macOS-only)* |
| `[ ]` | `toggle_macos_secure_keyboard_entry` | *(macOS-only)* |
| `[ ]` | `kitten` | Run builtin or custom kitten |
| `[ ]` | `kitty_shell` | Interactive remote-control REPL overlay |
| `[ ]` | `launch` | Launch program in window/tab/overlay/background from keybind |
| `[ ]` | `open_url` | Open literal URL arg from keybind |
| `[ ]` | `remote_control` | Execute IPC remote-control command from keybind |
| `[ ]` | `remote_control_script` | Run remote-control script from keybind |
| `[ ]` | `send_key` | Synthesize named key events from keybind (IPC exists) |
| `[ ]` | `set_colors` | Dynamically apply color overrides/theme files from keybind (IPC/OSC 21 exist) |
| `[ ]` | `show_error` | Display error dialog/overlay |
| `[ ]` | `show_kitty_doc` | Open documentation page |
| `[ ]` | `signal_child` | Send POSIX signal(s) to foreground child process |
| `[ ]` | `sleep` | Delay between chained actions (used with `combine`) |

#### 4.1.11 Debugging (`debug` — 6)

| Status | Kitty Action | Gap |
|---|---|---|
| `[ ]` | `debug_config` | Show effective config in overlay (`term +show-config` CLI exists, not keybind) |
| `[ ]` | `close_shared_ssh_connections` | Close shared ControlMaster SSH connections |
| `[ ]` | `dump_lines_with_attrs` | Dump scrollback+screen lines with attrs (`term` has `toggle_inspector`) |
| `[ ]` | `show_kitty_env_vars` | Display terminal env vars |
| `[ ]` | `simulate_color_scheme_preference_change` | Simulate OS light/dark change |
| `[ ]` | `test_dragging` | Start test DnD for `mouse_map` debugging |

### 4.2 Hints Kitten (`kitten hints`) — 7 / 3 / 12 (22)

| Status | Category | Kitty Hints Feature | `term` Implementation / Gap |
|---|---|---|---|
| `[x]` | Type | `--type url` | `hints` / `hints:url` (OSC 8, builtin URLs, `hints.links` custom patterns) |
| `[x]` | Type | `--type path` | `hints:path` (Unix paths + optional `:line`) |
| `[x]` | Type | `--type line` | `hints:line` (trimmed non-empty visible lines) |
| `[x]` | Type | `--type hash` | `hints:hash` (7–40 hex commit hashes) |
| `[x]` | Type | `--type ip` | `hints:ip` (IPv4 + optional `:port`) |
| `[~]` | Type | `--type regex` | `hints:regex:<act>:<rx>`; lacks Perl 5, capture group extraction, named `key=value`, multiline |
| `[ ]` | Type | `--type word` | Match individual words using `--word-characters` |
| `[ ]` | Type | `--type linenum` | Extract `path` + `line` groups and run `--linenum-action` |
| `[ ]` | Type | `--type hyperlink` | Match OSC 8 hyperlinks exclusively |
| `[x]` | Program | `--program default` | `open` action (`open_actions` / `xdg-open` / `$EDITOR +line`) |
| `[x]` | Program | `--program -` | `insert` action pastes matched text into active PTY |
| `[~]` | Program | `--program @` / `*` | `copy` writes to both clipboard & primary; cannot target only one |
| `[ ]` | Program | `--program @NAME` | Named private buffers |
| `[ ]` | Program | `--program launch ...` | Launch arbitrary command in new tab/window/overlay from hint |
| `[ ]` | Program | Arbitrary custom command / multi-`--program` | Fixed `open`, `copy`, `insert` only |
| `[x]` | Option | `--prefix-free` | Prefix-free Vimium-style 1/2/3-char labels |
| `[x]` | Option | `--alphabet` | `term.hints.alphabet` |
| `[~]` | Option | `--url-prefixes` / custom patterns | `term.hints.links` custom regexes; URL scheme prefix list hardcoded |
| `[ ]` | Option | `--multiple` / `--multiple-joiner` | Multi-selection hint mode |
| `[ ]` | Option | `--hints-offset` / `--ascending` / `--minimum-match-length` | Numbering offset, sort order, min match length |
| `[ ]` | Option | `--add-trailing-space` | Trailing space on insert |
| `[ ]` | Option | `--customize-processing` / hint colors | Custom mark/result hook & per-invocation hint colors |

### 4.3 `mouse_map`, `mouse_selection` & Mouse/URL Options — 12 / 11 / 17 (40 in-scope, 2 out of scope)

#### 4.3.1 `mouse_map` Trigger Syntax & Dispatch (14 in-scope, 1 out of scope)

- `[x]` Buttons `left`, `middle`, `right` — `left`/`btn_left` (272), `right`/`btn_right` (273), `middle`/`btn_middle` (274).
- `[~]` Buttons `b1`..`b8` — only `b1`/`back`/`side` (275) & `b2`/`forward`/`extra` (276); **numbering mismatch** vs Kitty (`b1=left, b2=right, b3=middle, b4..b8=extra`).
- `[~]` Modifiers on mouse buttons — `shift`, `ctrl`, `alt`, `super`; missing `opt`/`cmd`/`hyper`/`meta`/`kitty_mod`.
- `[x]` Modes `grabbed`, `ungrabbed`, `grabbed,ungrabbed` — parsed; **caveat:** `use_tui` returns early before left-click `mm_table` lookup unless `shift_capture` ungrabs.
- `[~]` Event `press` — `wayland/mouse.fol` only checks `MACT_PASTE_SELECTION`/`MACT_PASTE_CLIPBOARD` on `press`.
- `[~]` Event `click` — fired immediately on left press (count=1) with no `click_interval` delay.
- `[~]` Event `doubleclick` — fired on left press (count=2), not delayed release.
- `[ ]` Event `release` — not supported.
- `[ ]` Event `doublepress` / `triplepress` — no press vs delayed-click distinction.
- `[x]` Clear all mouse maps (`clear_all_mouse_actions`) — `mouse_map clear`.
- `[x]` Unmap individual mouse action — `none` / `unbind` / `ignore` -> `MACT_NONE`.
- `[ ]` Arbitrary mappable action in `mouse_map` — restricted to 10 fixed `MACT_*` values (only 5 dispatched).
- `[ ]` `discard_event` on grabbed press — missing.
- `[—]` Tab/window drag-and-drop (`drag_threshold`, `xdg-toplevel-drag`) *(out of scope — multiplexer/tabs)* — inbound drop only.
- `[ ]` `mouse_map` for `right` / `b4..b8` click/press actions — click/double/triple only run inside `code == 272`.

#### 4.3.2 `mouse_selection` Modes (11)

- `[~]` `normal` — hardcoded on left press/drag (not driven by `mouse_map`).
- `[~]` `rectangle` — hardcoded on `alt+left` press/drag.
- `[~]` `word` — hardcoded on left double-click.
- `[~]` `line` — hardcoded on left triple-click (single screen row rather than wrapped logical line).
- `[~]` `extend` — dispatched via `MACT_EXTEND_SELECTION`, always moves `sel_end` instead of nearest boundary.
- `[ ]` `move-end` / `move_end` — explicit move-end mode.
- `[ ]` `line_from_begin` — select full logical line from column 0.
- `[ ]` `line_from_point` — select from clicked cell to end of line.
- `[ ]` `word_and_line_from_point` — select word at click and extend to end of line.
- `[ ]` `upto_surrounding_whitespace` — select non-whitespace token around click.
- `[ ]` `drag_or_normal_select` — drag existing selection/URL via DnD past `drag_threshold`, else normal select.

#### 4.3.3 Mouse, Selection, URL & Paste Options (15 in-scope, 1 out of scope)

- `[x]` `copy_on_select` — `selection.copy_on_select` (`clipboard`/`primary`/`false`; no named buffers).
- `[x]` `select_by_word_characters` — `selection.word_chars`.
- `[x]` `click_interval` — `mouse.click_repeat_interval` (`100..2000` ms).
- `[x]` `strip_trailing_spaces` — `clipboard.trim_trailing_spaces` (bool; lacks `smart`).
- `[x]` `paste_actions`: `quote-urls-at-prompt` — `clipboard.quote_urls_at_prompt`.
- `[x]` `paste_actions`: `confirm` & `confirm-if-large` — `clipboard.paste_protection` + `paste_confirm_large`.
- `[x]` OSC 8 hyperlink hover preview (`show_hyperlink_targets`) — `hints.link_previews` (bool).
- `[x]` Shift bypass for mouse-grabbed TUI apps — `mouse.shift_capture`.
- `[~]` `mouse_hide_wait` — `mouse.hide_while_typing` only; lacks timed idle hide/unhide params.
- `[~]` `detect_urls` / `url_prefixes` / `url_excluded_characters` — hover checks `http://`, `https://`, `file://` (Ctrl held) + `hints.links`; no `url_prefixes`/`url_excluded_characters`.
- `[~]` `pointer_shape_*` (`default`, `grabbed`, `dragging`) — OSC 22 + `wp_cursor_shape_v1` implemented, no static config options.
- `[ ]` `select_by_word_characters_forward` — missing.
- `[ ]` `clear_selection_on_clipboard_loss` — missing.
- `[ ]` `paste_actions`: `replace-dangerous-control-codes`, `replace-newline`, `filter` — missing.
- `[ ]` `underline_hyperlinks` / `url_style` / `url_color` — missing.
- `[—]` `focus_follows_mouse` *(out of scope — split panes)*.

### 4.4 Keybind Syntax, Modes, Modifiers & Aliases — 8 / 8 / 11 (27)

- `[x]` Multi-key chords (`a>b>c`) — `keybind_parse.fol`; `Esc` cancels pending chord.
- `[x]` Global chord timeout (`map_timeout`) — `chord_timeout_ms` (`100..10000` ms).
- `[x]` Named keyboard modes / key tables (`--mode`) — `[table/]trigger=action`.
- `[x]` `clear_all_shortcuts` — `keybind = clear` / `term.clear_keys()`.
- `[x]` Unmap shortcut (`map <key>` / `no_op`) — `unbind` / `ignore` / Lua `false`.
- `[x]` Standard modifiers (`ctrl`, `shift`, `alt`/`opt`, `super`/`cmd`, `hyper`, `meta`) — all 6 parsed (plus `win`/`logo`).
- `[x]` Kitty Keyboard Protocol encoding (`encode_key_full` in `kitty_kbd.fol`).
- `[x]` Programmatic Lua registration — `term.keys[lhs] = rhs`, `term.mouse_maps[lhs] = rhs`.
- `[~]` Modal stack (`--new-mode`, `push/pop_keyboard_mode`) — `activate_key_table` / `_once` / `deactivate_key_table` (16-deep); no inline `--new-mode`.
- `[~]` Per-mode `--on-action` (`keep`/`end`) — chosen via `activate_key_table` vs `_once`, not per-mode option.
- `[~]` Functional keys (`F1`–`F35`, `KP_*`, media/volume, modifier keys) — only `F1`–`F12`, nav, ASCII punct; missing `F13`–`F35`, `kp_*`, `media_*`, `*_volume`, non-ASCII.
- `[~]` `--allow-fallback=shifted,ascii` — `physical:` prefix + QWERTY evdev fallback; no per-binding `shifted`/`ascii` modes.
- `[~]` ANSI-C escape decoding — handles `\n`, `\r`, `\t`, `\e`, `\\`, `\xHH`; lacks `\uHHHH`, `\UHHHHHHHH`, `\0NNN`, `\a`/`\b`/`\f`/`\v`, `\cX`.
- `[~]` Kitty `map <key> <action>` syntax — `map` accepted as alias, but requires `=` and `:` rather than Kitty's space-separated syntax.
- `[~]` Modifier symbol aliases (`⌃`, `⇧`, `⌥`, `⌘`) & lock mods — ASCII names only; lock mods masked out.
- `[~]` Conditional/unconsumed bindings — has `performable:` and `unconsumed:`, lacks `--when-focus-on <match-expr>`.
- `[ ]` `--on-unknown` (`beep`/`end`/`ignore`/`passthrough`/`passthrough_and_end`).
- `[ ]` Per-mode `--timeout <sec>`.
- `[ ]` `kitty_mod` global modifier alias.
- `[ ]` `remap_modifiers <from>:<to>`.
- `[ ]` `combine <sep> <act1> <sep> <act2> ...`.
- `[ ]` `action_alias` (recursive action macro expansion).
- `[ ]` `kitten_alias`.
- `[ ]` Hex native keycodes (`0x...`).
- `[ ]` `map --when-focus-on <expr>`.
- `[ ]` `menu_map` (macOS global menu bar).
- `[ ]` `send_text` mode selector (`all`/`normal`/`application`/`kitty`).

### 4.5 `open-actions.conf` & `launch-actions.conf` — 5 / 5 / 11 (21)

- `[x]` Criterion `protocol` — `protocol:<csv>` (with safety filtering).
- `[x]` Criterion `ext` — `ext:<csv>` (case-insensitive).
- `[~]` Criterion `url` — `url:<substr>` plain substring match, not regex or percent-decoding.
- `[~]` Criterion `fragment_matches` — `fragment:any` or `fragment:num` only (plus `path:line[:col]`), no arbitrary regex.
- `[ ]` Criterion `mime` (fnmatch glob on MIME type).
- `[ ]` Criterion `file` (fnmatch glob on basename).
- `[ ]` Criterion `path` (fnmatch glob on full unquoted path).
- `[x]` Env var `$URL` -> `{url}`.
- `[x]` Env var `$FILE_PATH` -> `{path}`.
- `[x]` Env var `$FRAGMENT` -> `{fragment}` (plus `{line}`).
- `[~]` Env var `$EDITOR` -> `{editor}` (reads `$EDITOR`, empty if unset).
- `[ ]` Env var `$FILE` (basename).
- `[ ]` Env var `$URL_PATH` (path + `?query` + `#fragment`).
- `[ ]` Env var `$NETLOC` (host/authority).
- `[ ]` Env var `$SHELL`.
- `[~]` Actions `action <any KeyAction>` — spawns single external executable directly; cannot invoke internal `term` actions or chain multiple actions.
- `[~]` Default fallback handler — `$EDITOR +<line> <path>` or `xdg-open <url>`; no `open_url_with` override.
- `[ ]` Standalone `open-actions.conf` file with live mtime cache (inline via `term.hints.open_actions`).
- `[ ]` `action_alias` inside `open-actions.conf`.
- `[ ]` `launch-actions.conf` & `default_launch_actions` / `kitty:///launch/`.
- `[ ]` Additional URL schemes (`kitty+doc`, `ftp`, `ftps`, `gemini`, `git`, `gopher`, `irc`, `ircs`, `news`, `sftp`).

---

## 5. Built-in Kittens, Shell Integration & Terminfo

### 5.0 Summary Counts

| # | Area | `[x]` Impl | `[~]` Partial | `[ ]` Missing | In-Scope | `[—]` Out of Scope |
|---:|---|---:|---:|---:|---:|---:|
| 5.1 | CLI Kittens (`kitten --help`) | 0 | 9 | 16 | 25 | 3 |
| 5.2 | Non-CLI `kittens/` Components | 0 | 1 | 2 | 3 | 0 |
| 5.3 | Shell Integration Targets *(excl. `term`-only Oslo)* | 0 | 3 | 1 | 4 | 0 |
| 5.4 | Shell Integration Features | 5 | 3 | 6 | 14 | 0 |
| 5.5 | Terminfo Capability Groups (`infocmp -x`) | 8 | 4 | 4 | 16 | 0 |
| | **Domain 5 Total** | **13** | **20** | **29** | **62** | **3** |

### 5.1 All 28 CLI Kittens (`kitten --help`) — 0 / 9 / 16 (25 in-scope, 3 out of scope)

| Status | Kitten | Kitty 0.49.1 Function | `term` Status / Gap & Relevance |
| :---: | --- | --- | --- |
| `[—]` | **`@`** | Remote control CLI (41 subcommands). | *(Out of scope / deferred with Domain 6 — user-owned.)* |
| `[~]` | **`icat`** | Display images (PNG/JPEG/GIF/WebP/SVG/animated), multi-file, dirs, URLs, stdin, SSH `t=d`, `--align`, `--place`, `--clear`, `--scale-up`, `--transfer-mode`, `--unicode-placeholder`, `--detect-support`, `--z-index`. | `term +icat [--cols N] [--rows N] <image.png>` emits `APC G a=T,f=100,t=f`. Local PNG file only (breaks over SSH, no stdin, no other formats/flags). |
| `[~]` | **`show-key`** | Inspect key escape sequences with `--key-mode/-m` (`normal`/`application`/`kitty`/`unchanged`) + human-readable decoding. | `term +show-key` enables `CSI >31u` and prints raw hex + escaped strings. Hardcoded to `kitty` mode, no human-readable decoding. |
| `[~]` | **`unicode-input`** | Full Unicode UCD (~150k chars), tabs (`code`/`emoticons`/`favorites`/`name`/`previous`), persistent favorites, `--emoji-variation`. | `term +unicode-input` supports hex (`U+XXXX`/`0xXXXX`), `--list`/`--first`, and interactive picker over 157 curated symbols. Missing full UCD, tabs, favorites, `--emoji-variation`. |
| `[~]` | **`ssh`** | Uploads/compiles `xterm-kitty` terminfo, injects remote shell integration, ControlMaster sharing, `ssh.conf` file/env copies, remote shims, askpass. | `term +ssh [args...]` only runs `env TERM=xterm-256color ssh <args...>`. |
| `[~]` | **`themes`** | Interactive live-preview browser fetching `kitty-themes`, writes config & live-reloads. | `term +list-themes` prints 15 built-in + custom themes with 24-bit swatches (read-only; no interactive picker or config mutation). |
| `[~]` | **`panel`** | GPU desktop panel (Wayland layer-shell) with cell/px sizing, all edges, `--output-name`, `--focus-policy`, `--toggle-visibility`. | `term --panel` supports `wlr-layer-shell` (`--edge`, `--layer`, `--margin`). Flag on main binary; missing px sizing, `background`/`center`/`none`, `--output-name`, `--focus-policy`, `--toggle-visibility`. |
| `[~]` | **`quick-access-terminal`** | Drop-down scratchpad daemon with `quick-access-terminal.conf`, `--toggle-visibility`, `--detach`, hide-on-unfocus, `--output-name`. | `term --quick-terminal` supports Wayland layer-shell dropdown. Missing toggle-visibility daemon workflow & hide-on-unfocus config. |
| `[~]` | **`hints`** | Keyboard screen selector (URL/path/line/hash/word/ip/hyperlink/linenum/regex), `--program`, `--multiple`, custom processors. | Native Hints overlay (`Ctrl+Shift+O`, `hints.fol`): URL/Path/Hash/IP/Line/Regex with Open/Copy/Insert. UI-only; missing custom `--program`, `--multiple`, `hyperlink`/`linenum`/`word`. |
| `[~]` | **`command-palette`** | Interactive fuzzy finder over all actions & user shortcuts. | Native Command Palette (`Ctrl+Shift+P`, `palette_ui.fol`) over ~49 cataloged actions across 9 categories. Static catalog (no custom Lua actions or MRU). |
| `[ ]` | **`clipboard`** | CLI multi-MIME clipboard over TTY/SSH (`OSC 5522`/`52`). | **Protocol already built in `term`** (`clip5522.fol`); missing `term +clipboard` CLI wrapper. *High relevance.* |
| `[ ]` | **`transfer`** | Transfer files/dirs/links over TTY/SSH (`OSC 5113`). | **Protocol already built in `term`** (`file_xfer.fol`); missing `term +transfer` CLI wrapper. *High relevance.* |
| `[ ]` | **`notify`** | Desktop notifications from CLI/scripts/SSH (`OSC 99`). | **Protocol already built in `term`** (`notify.fol` + D-Bus); missing `term +notify` CLI wrapper. *High relevance.* |
| `[ ]` | **`query-terminal`** | Blocking CLI tool querying terminal capabilities via escape codes. | Partial protocol (`XTGETTCAP` 19 caps, OSC 10/11/21); no `term +query-terminal` CLI or Kitty query keys (`font_family`, `dpi_x`, `os_name`). *Medium relevance.* |
| `[ ]` | **`choose-fonts`** | Interactive TUI font selector with live glyph/ligature/variant/OpenType preview. | Non-interactive `+list-fonts` and `+show-face` only. *Medium relevance.* |
| `[ ]` | **`hyperlinked-grep`** | Wraps `rg` to emit clickable OSC 8 `file://` hyperlinks with line numbers. | Missing (`term` supports OSC 8 clicking). *Medium relevance.* |
| `[ ]` | **`diff`** | Side-by-side syntax-highlighted & image diff viewer (local & `ssh:`). | Missing. *Low-medium relevance.* |
| `[ ]` | **`dnd`** | Bidirectional drag-and-drop over TTY/SSH (`OSC 72`). | Inbound Wayland DnD only, no TTY DnD protocol or CLI. *Low-medium relevance.* |
| `[—]` | **`broadcast`** | Broadcast keystrokes to multiple matched windows/tabs. | *(Out of scope — multiplexer job.)* |
| `[ ]` | **`ask`** | Prompt user for `line`/`choices`/`file`/`password`/`yesno` with history. | Missing. *Low-medium relevance.* |
| `[ ]` | **`edit-in-kitty`** | Open local or SSH remote file at `+lnum` in overlay with local `$EDITOR`. | Missing. *Medium relevance.* |
| `[ ]` | **`remote-file`** | Helper invoked when clicking remote SSH file hyperlinks. | Missing (depends on `ssh` + `transfer`). *Low-medium relevance.* |
| `[—]` | **`resize-window`** | Interactive keyboard-driven split resizer. | *(Out of scope — multiplexer/splits job.)* |
| `[ ]` | **`choose-files`** | Fast fuzzy TUI file/directory picker + XDG portal. | Missing. *Low relevance.* |
| `[ ]` | **`desktop-ui`** | Linux `xdg-desktop-portal` file chooser & settings daemon. | Missing. *Low relevance.* |
| `[ ]` | **`mouse-demo`** | Interactive terminal mouse protocol demo. | Missing. *Low relevance.* |
| `[ ]` | **`run-shell`** | Run shell with explicit `--shell` and `--shell-integration` flags. | Missing. *Low relevance.* |
| `[ ]` | **`update-self`** | Self-updates standalone `kitten` binary from GitHub Releases. | Missing. *Very low relevance.* |

### 5.2 Non-CLI `kittens/` Components — 0 / 1 / 2 (3)

- `[~]` **`kittens/pager/`** — unregistered WIP stub in Kitty; `term` supports external `scrollback_pager` (`Ctrl+Shift+E`, default `less -R +G`) + `Show Last Command Output`.
- `[ ]` **`kittens/tui/` + `runner.py`** — Python TUI framework & `.py` kitten runner (`DCS @kitty-kitten-result`); `term` uses embedded **Lua plugins** (`plugin/`, `after/plugin/`) instead.
- `[ ]` **`kitten __complete__`** — internal dynamic completion generator for bash/zsh/fish (`term` has no shell completions).

### 5.3 Shell Integration Targets (`lib/kitty/shell-integration/` vs `share/shell-integration/`) — 0 / 3 / 1 (4)

- `[~]` **Bash** (`bash/term-bashrc.bash` + `term-integration.bash`, 80 lines vs Kitty's 414) — auto-injected via `--rcfile`. **Gaps:** `--rcfile` ignored by login shells (`bash -l`); uses `trap DEBUG` instead of `PS0`; string-appends `PROMPT_COMMAND` (breaks bash 5.1+ array `PROMPT_COMMAND`); doesn't strip/re-inject `PS1` marks idempotently; no `PS2`/multiline `133;A;k=s`; no `sudo` wrapper; no SSH `\h:` title prefix; no completions; no `clone`/`edit`.
- `[~]` **Zsh** (`zsh/.zshenv` + `term-integration.zsh`, 83 lines vs Kitty's 487) — auto-injected via `ZDOTDIR` + `TERM_ZSH_ZDOTDIR` restore. **Gaps:** No ZLE vi-mode cursor widgets; no `chpwd_functions` hook; no `O_CLOEXEC` `/dev/tty` fd (`sysopen`); no `PS2` `133;A;k=s`; no alias-safe `emulate -L zsh -o no_aliases`; no `sudo` wrapper; no SSH hostname prefix / truncated path; no `completions/_term`; no `Alt+Left`/`Alt+Right` fallbacks; no `clone`/`edit`.
- `[~]` **Fish** (`fish/vendor_conf.d/term-integration.fish`, 42 lines vs Kitty's 274) — auto-injected via `XDG_DATA_DIRS`. **Gaps:** Leaks injected `share/shell-integration` into `XDG_DATA_DIRS`; emits `133;B` inside `fish_preexec` (breaks prompt click-to-move); no Fish 3.8+ built-in OSC 133 detection, `fish_cancel`/`fish_posterror`, `fish_handle_reflow 1`, or `\e[1u` passive keybindings; no vi-mode cursors; no `sudo` wrapper; no completions; no `clone`/`edit`.
- `[ ]` **SSH Bootstrap** (`ssh/bootstrap.sh`, `bootstrap.py`, `kitten`/`kitty` shims) — missing (`term +ssh` only sets `TERM=xterm-256color`).
- *(Bonus `term`-only)* `[x]` **Oslo** (`oslo/term-integration.lua`, 51 lines) — auto-injected via `TERM_SHELL_INTEGRATION_SCRIPT` with OSC 7, OSC 133 A/B/C/D, cursor, title.

### 5.4 Cross-Cutting Shell Integration Features — 5 / 3 / 6 (14)

- `[x]` **Auto-injection on spawn** (Wayland & KMS for bash, zsh, fish, oslo).
- `[x]` **OSC 133 A/B/C/D semantic prompts & command blocks** (prompt jump, select last output, IPC `get-text`, long-running command notify, watcher hooks).
- `[x]` **OSC 7 CWD reporting** (`file://host/encoded_path` -> `screen.cwd`).
- `[x]` **Cursor shape switching + `no-cursor`** (minor diff: forces `\e[1 q` on preexec instead of `\e[0 q` user default).
- `[x]` **Window title updates + `no-title`**.
- `[~]` **Click-to-move cursor in prompt** — works in bash/zsh/oslo, **broken in Fish** (133;B bug), lacks Fish `special_key=1`.
- `[~]` **OSC 7 / 133 edge cases** — `normalize_match_cwd` lacks `kitty-shell-cwd://`; `prompt_kind` (`k=s`) and `prompt_redraw` parsed but unused on reflow.
- `[~]` **Bootstrap hygiene** — bash login-shell & array `PROMPT_COMMAND`, zsh `chpwd`/`sysopen`, fish `XDG_DATA_DIRS` cleanup.
- `[ ]` **Granular opt-out flags** (`no-prompt-mark`, `no-cwd`, `no-complete`, `no-sudo` — only `no-cursor` & `no-title` checked).
- `[ ]` **Vi-mode cursor shape tracking** (Zsh ZLE & Fish).
- `[ ]` **`sudo` `TERMINFO` preservation wrapper**.
- `[ ]` **Shell tab completions** (bash/zsh/fish for `term`, `term @`, `term +...`).
- `[ ]` **`clone-in-kitty` / `edit-in-kitty` + `DCS @kitty-clone` / `@kitty-print`**.
- `[ ]` **SSH remote shell integration bootstrap**.

### 5.5 Terminfo Comparison (`xterm-kitty` vs `xterm-term` via `infocmp -x`) — 8 / 4 / 4 (16)

- `[x]` **Core xterm / 256-color base** — inherited from `xterm-256color` (`pairs#65536`) + explicit `kbs=\177`.
- `[x]` **Extended text attributes & Truecolor flag** — `Tc`, `sitm`, `ritm`, `dim`, `smxx`, `rmxx`.
- `[x]` **Styled underlines** — `Su`, `Smulx=\E[4:%p1%dm`.
- `[x]` **Cursor shape & color** — `Ss`, `Cs`, `Cr`.
- `[x]` **OSC 52 clipboard (`Ms`)** — BEL terminator (also in `XTGETTCAP`).
- `[x]` **Bracketed paste** — `BE`, `BD`, `PS`, `PE`.
- `[x]` **Focus events** — `XF`, `fe`, `fd`, `kxIN`, `kxOUT`.
- `[x]` **Terminal queries (`RV`, `XR`)**.
- `[~]` **Underline color (`Setulc`)** — ITU T.416 `::` format in `xterm-term.terminfo:18`; **bug:** stray `%;` before `m` in `src/core/screen/dcs.fol:69`.
- `[~]` **Synchronized output (`Sync`)** — modern DEC mode 2026 in `.terminfo` (note: `XTGETTCAP` returns boolean rather than string).
- `[~]` **Direct RGB SGR (`setrgbf`/`setrgbb`) & cursor reset (`Se`)** — semicolon-separated RGB; `Se=\E[2 q` forces steady block instead of `\E[0 q`.
- `[~]` **Inherited `xterm-256color` quirks** — inherits `rv`/`xr` `XTerm` regexes, `kf15/27/39/51/63` `\E[1;...R`, shorter `acsc`, `smcup`/`rmcup` title push/pop.
- `[ ]` **`fullkbd` boolean** — missing from `xterm-term.terminfo` and `dcs.fol` `XTGETTCAP` (1-line fix!).
- `[ ]` **Status line / title caps (`hs`, `tsl`, `fsl`, `dsl`)** — missing from `xterm-term.terminfo`.
- `[ ]` **Modified Begin keys (`kBEG`, `kBEG3`–`kBEG7`) & `bw`** — missing.
- `[ ]` **Legacy termcap (`kitty.termcap`)** — missing (low relevance on Linux).

---

## 6. Remote Control, Launch, Layouts, Tab Bar, Sessions & Watchers (Out of Scope / Deferred)

> **Status: Out of Scope / Deferred Reference Appendix.** Remote control / watchers are deferred (user-owned), and tabs, split-pane layouts, and sessions are explicitly out of scope (multiplexer responsibility). Preserved below for reference only; excluded from active parity counts.

### 6.0 Summary Counts

| # | Category | `[x]` Impl | `[~]` Partial | `[ ]` Missing | Total |
|---:|---|---:|---:|---:|---:|
| 6.1 | Remote Control Commands (`kitty/rc/*.py`) | 0 | 14 | 27 | 41 |
| 6.2 | RC Transport, Auth, CLI/Env & Matching | 2 | 9 | 7 | 18 |
| 6.3 | Launch System (`kitty/launch.py`) | 0 | 5 | 20 | 25 |
| 6.4 | Layouts & Tab Bar (`layout/`, `tab_bar.py`) | 1 | 3 | 11 | 15 |
| 6.5 | Declarative & Live Sessions (`session.py`) | 0 | 0 | 20 | 20 |
| 6.6 | Watchers (`window.py`, `launch.py`, `boss.py`, `tabs.py`) | 2 | 6 | 4 | 12 |
| | **Domain 6 Total** | **5** | **37** | **89** | **131** |

### 6.1 All 41 Remote Control Commands (`kitty @ <cmd>`) — 0 / 14 / 27 (41)

| Status | Command | Kitty 0.49.1 Notable Flags / Behavior | `term` Status / Gap (`cli/remote.fol`, `wayland/ipc_dispatch.fol`) |
|---|---|---|---|
| `[ ]` | `action` | `MATCH_WINDOW`, `--self`, `--no-response`; `ACTION [ARGS...]` | Missing |
| `[ ]` | `close-tab` | `MATCH_TAB`, `--self`, `--no-response`, `--ignore-no-match` | Missing |
| `[~]` | `close-window` | `MATCH_WINDOW`, `--self`, `--no-response`, `--ignore-no-match` | Closes active tab (or OS window if 1 tab) on `--match`; missing `--self`, `--ignore-no-match`, `--no-response` CLI, background-tab closing |
| `[~]` | `create-marker` | `MATCH_WINDOW`, `--self`; `MARKER_SPEC` (`text\|itext\|regex\|iregex\|function`, multi-slot) | Active tab only; regex only (no literal `text`/`itext`), no multi-pair spec, no `function`, no `--self` |
| `[ ]` | `detach-tab` | `MATCH_TAB`, `--target-tab/-t`, `--self` | Missing |
| `[ ]` | `detach-window` | `MATCH_WINDOW`, `--target-tab/-t`, `--self`, `--stay-in-tab` | Missing |
| `[ ]` | `disable-ligatures` | `MATCH_WINDOW`, `--match-tab/-t`, `--all/-a`; `never\|cursor\|always` | Missing |
| `[ ]` | `env` | `env_var1=val ...` (mutates env for future children) | Missing |
| `[~]` | `focus-tab` | `MATCH_TAB`, `--no-response` | Accepts `next`, `prev`, `--index N` only; ignores `--match`; no `--no-response` CLI |
| `[ ]` | `focus-window` | `MATCH_WINDOW`, `--no-response` | Missing |
| `[ ]` | `get-colors` | `MATCH_WINDOW`, `--configured/-c` | Missing |
| `[~]` | `get-text` | `MATCH_WINDOW`, 9 `--extent` values, `--ansi`, `--add-cursor`, `--add-wrap-markers`, `--clear-selection`, `--self` | Active tab only; 4 extents (`screen`, `all`, `selection`, `last_cmd_output`) + `--ansi`; missing other 5 extents & flags |
| `[ ]` | `goto-layout` | `MATCH_TAB`; `LAYOUT_NAME` | Missing |
| `[ ]` | `kitten` | `MATCH_WINDOW`; `kitten_name [args...]` | Missing |
| `[ ]` | `last-used-layout` | `MATCH_TAB`, `--all/-a`, `--no-response` | Missing |
| `[~]` | `launch` | `MATCH_TAB`, async `--wait-for-child-to-exit`, + 33 `launch.py` flags | Supports `--type=tab` (queues `TAB_OP_NEW`, drops `cwd`/`title`/`argv`) vs spawning OS window process; missing other types/flags |
| `[~]` | `load-config` | `--ignore-overrides`, `--override/-o`, `--no-response`; `[CONF_FILE ...]` | Reloads active config only; missing file path args, `--override`, `--ignore-overrides` |
| `[~]` | `ls` | Nested `OSWindow → tabs → windows`, `--match-tab`, `--all-env-vars`, `--self`, `--output-format=json\|session` | Flat array of tabs with `--match`; missing OS-window/pane hierarchy, `env`, `cmdline` argv, `foreground_processes`, `--match-tab`, `--output-format=session` |
| `[ ]` | `new-window` | `MATCH_TAB`, `--title`, `--cwd`, `--keep-focus`, `--new-tab`, etc. | Missing (`term` has `new-tab` alias for `launch --type=tab`) |
| `[~]` | `remove-marker` | `MATCH_WINDOW`, `--self` | Active tab only; optional slot int; missing `--self` & background-tab targeting |
| `[ ]` | `resize-os-window` | `MATCH_WINDOW`, `--action` (`resize\|toggle-fullscreen\|toggle-maximized\|toggle-visibility\|hide\|show\|os-panel`), `--unit`, `--width`, `--height`, `--incremental` | Missing |
| `[ ]` | `resize-window` | `MATCH_WINDOW`, `--increment/-i`, `--axis/-a`, `--self` | Missing |
| `[ ]` | `run` | `--env`, `--allow-remote-control`, `--remote-control-password`; `CMD...` (async + streaming stdin) | Missing |
| `[ ]` | `screenshot` | `MATCH_WINDOW`, `--match-tab/-t`; `[OUTPUT_FILE]` (async PNG) | Missing |
| `[ ]` | `scroll-window` | `MATCH_WINDOW`, `--no-response`; `SCROLL_AMOUNT` | Missing |
| `[ ]` | `select-window` | `MATCH_TAB`, `--response-timeout`, `--self`, `--title`, `--exclude-active`, `--reactivate-prev-tab` | Missing |
| `[~]` | `send-key` | `MATCH_WINDOW`, `--match-tab/-t`, `--all`, `--exclude-active`; `[KEYS...]` | Active tab only; missing `--match-tab`, `--all`, `--exclude-active`, background-tab delivery |
| `[~]` | `send-text` | `MATCH_WINDOW`, `--match-tab`, `--all`, `--exclude-active`, `--stdin`, `--from-file`, `--bracketed-paste=disable\|auto\|enable` | Active tab only; positional/stdin + `--bracketed` (`auto` only); missing `--match-tab`, `--all`, `--from-file`, forced `enable`, ANSI-C escapes |
| `[ ]` | `set-background-image` | `MATCH_WINDOW`, `--all`, `--configured`, `--layout`, streaming | Missing |
| `[~]` | `set-background-opacity` | `MATCH_WINDOW`, `--match-tab`, `--all`, `--toggle`; `OPACITY` | Supports `0..100`/`0.0..1.0`, `±N`, `default`; missing `--match`, `--match-tab`, `--all`, `--toggle` |
| `[~]` | `set-colors` | `MATCH_WINDOW`, `--match-tab`, `--all`, `--configured`, `--reset`; `COLOR_OR_FILE...` | Active tab only; `--reset` and `key=#rrggbb`; missing `.conf` files, `--match-tab`, `--all`, `--configured`, tab bar colors |
| `[ ]` | `set-enabled-layouts` | `MATCH_TAB`, `--configured`; `LAYOUT...` | Missing |
| `[~]` | `set-font-size` | `--all/-a`; absolute, `+N`, `-N`, `*N`, `/N`, `0` | Int 8..72 absolute/`+N`/`-N`/`0`; missing `--all`, `*`/`/`, floats |
| `[ ]` | `set-os-window-title` | `MATCH_WINDOW`; `[TITLE...]` | Missing |
| `[ ]` | `set-spacing` | `MATCH_WINDOW`, `--match-tab`, `--all`, `--configured`; margin/padding | Missing |
| `[ ]` | `set-tab-color` | `MATCH_TAB`, `--self`; `COLORS...` | Missing |
| `[ ]` | `set-tab-title` | `MATCH_TAB`; `TITLE...` | Missing |
| `[ ]` | `set-user-vars` | `MATCH_WINDOW`; `[NAME=VALUE...]` | Missing (only OSC 1337 works, not RC) |
| `[ ]` | `set-window-logo` | `MATCH_WINDOW`, `--self`, `--position`, `--alpha`, streaming | Missing |
| `[~]` | `set-window-title` | `MATCH_WINDOW`, `--temporary`; `[TITLE...]` | Active tab only; missing `--temporary`, empty-title reset, ANSI-C escapes, background tabs |
| `[ ]` | `signal-child` | `MATCH_WINDOW`, `--no-response`; `[SIGNAL_NAME...]` | Missing |

*(Extra `term`-only IPC command: `new-tab`, alias for `launch --type=tab`.)*

### 6.2 Remote Control Transport, Auth, CLI/Env & Matching — 2 / 9 / 7 (18)

- `[~]` **Unix filesystem socket (`listen_on`)** — supports `unix:/path`, `auto`, `{term_pid}`, collision fallback; missing `{kitty_pid}` and `${ENV}` expansion.
- `[x]` **Linux abstract Unix socket** (`unix:@name`) — supported (`core/ipc/lib.fol`, `wayland/ipc.fol`, single-instance `@term-si-<uid>[-group]`).
- `[ ]` **TCP / TCP6 sockets** (`tcp:host:port`, `tcp6:[host]:port`).
- `[~]` **In-band TTY DCS transport** — `DCS @term-cmd` server-side only; different prefix/schema from `@kitty-cmd`, and `term @` CLI cannot send via TTY.
- `[ ]` **Encrypted RC payloads** (ECDH + AES-256-GCM + base85 + `KITTY_PUBLIC_KEY` + replay check; `term` uses plaintext `"pw"` in JSON).
- `[ ]` **Streaming multi-chunk requests** (128 MiB streaming vs `term`'s single 256 KiB newline-delimited JSON line).
- `[ ]` **Async responses & cancellation** (`async` UUID, `cancel_async`, `--response-timeout`).
- `[~]` **`--to` & listen env var** — `--to` or `TERM_LISTEN_ON` only; no `KITTY_LISTEN_ON` or controlling-TTY fallback.
- `[~]` **Password CLI/env flags** — `--password` and `TERM_REMOTE_PASSWORD` only; missing `--password-file`, `fd:`, `--use-password`.
- `[~]` **`--no-response`** — server skips DCS reply when `no_response` set, but socket always responds and CLI lacks `--no-response`.
- `[~]` **Child process RC env vars** — injects `TERM_LISTEN_ON` only; no window/tab ID or public key env vars.
- `[~]` **`allow_remote_control` modes** — supports `no`, `yes`, `socket-only`, `password`; missing `socket` (socket unconditional + TTY password).
- `[x]` **Constant-time password compare** — `ipc::const_time_eq` (`core/ipc/lib.fol:21`).
- `[ ]` **Multiple passwords, command globs & Python auth callback**.
- `[ ]` **Interactive permission prompt** on unknown password.
- `[~]` **Boolean match DSL** — `and`, `or`, `not` (lowercase), `( )`, quotes (`core/ipc/match.fol`); missing implicit AND, `all` keyword, backslash escaping.
- `[~]` **`--match` / `-m` window fields & `state:`** — 7 of 12 fields (`id`, `pid`, `title`, `cwd`, `cmdline`/`fg`, `var`, `state`); missing `num`, `env`, `neighbor`, `session`, `recent`, negative `id`, Kitty states `needs_attention`/`parent_*`/`focused_os_window`/`self`/`overlay_parent`. Non-`ls` commands only match active tab.
- `[ ]` **`--match-tab` / `-t`** (13 fields + fallback to `match_windows`).

### 6.3 Launch System (`kitty/launch.py`) — 0 / 5 / 20 (25)

#### Launch `--type` Targets (9)
- `[ ]` `window` (pane inside current tab — spawns separate OS window instead)
- `[~]` `tab` (queues `TAB_OP_NEW`, drops `cwd`/`title`/`argv` in IPC; single-instance `si-launch` passes them)
- `[~]` `os-window` (spawns independent OS process via `spawn_coordinated_window`; no shared multi-OS-window state)
- `[~]` `os-panel` (startup `--panel` / `--quick-terminal` exists, not launchable via `launch --type=os-panel`)
- `[ ]` `overlay`
- `[ ]` `overlay-main`
- `[ ]` `background`
- `[ ]` `clipboard`
- `[ ]` `primary`

#### Launch Option Groups (16)
- `[~]` `--cwd` (literal path for OS-window spawn only; ignored for `--type=tab`; no `current`/`oldest`/`last_reported`/`root`)
- `[~]` `--window-title` / `--title` (OS-window spawn only; ignored for `--type=tab`; no `current`)
- `[ ]` `--tab-title`
- `[ ]` `--source-window`, `--next-to`
- `[ ]` `--location`, `--bias`
- `[ ]` `--keep-focus` / `--dont-take-focus`
- `[ ]` `--env`
- `[ ]` `--var`
- `[ ]` `--watcher` / `-w`
- `[ ]` `--hold`, `--hold-after-ssh`
- `[ ]` `--copy-env`, `--copy-cmdline`, `--copy-colors`
- `[ ]` `--stdin-source` (`@selection`, `@screen`, `@last_cmd_output`, etc.), `--stdin-add-formatting`, `--stdin-add-line-wrap-markers`
- `[ ]` `--allow-remote-control`, `--remote-control-password`
- `[ ]` `--marker`, `--color`, `--spacing`
- `[ ]` `--logo`, `--logo-position`, `--logo-alpha`
- `[ ]` `--os-window-class/name/title/state/position`, `--os-panel`, `--add-to-session`, `--wait-for-child-to-exit`/`--response-timeout`/`--no-response`/`--self`

### 6.4 Layouts & Tab Bar — 1 / 3 / 11 (15)

#### Layouts (8)
- `[ ]` `stack` (`layout/stack.py`)
- `[ ]` `tall` (`layout/tall.py`: `bias`, `full_size`, `mirrored`)
- `[ ]` `fat` (`layout/tall.py`)
- `[ ]` `vertical` (`layout/vertical.py`)
- `[ ]` `horizontal` (`layout/vertical.py`)
- `[ ]` `grid` (`layout/grid.py`)
- `[ ]` `splits` (`layout/splits.py`: binary split tree, `equalize`, `maximize`, `rotate`, `move_to_screen_edge`)
- `[~]` Layout config & window spacing/borders (`padding`, `window_padding_balance`, `window_padding_extend`; missing borders, margins, per-edge spacing, layout options)

#### Tab Bar (7)
- `[x]` Auto-hide native tab bar + click switching + `[!]` bell badge (`TabManager`, `compute_tab_bar_rows`, `hit_test_tab_bar`)
- `[~]` `tab_bar_style` (single hardcoded chip style; missing `fade`, `slant`, `separator`, `powerline`, `custom`, `hidden`)
- `[~]` `tab_bar_edge` & vertical wrapping (top row 0 only; no `bottom`/`left`/`right` or wrapping)
- `[ ]` Alignment, margins, `tab_bar_show_new_tab_button`, `tab_bar_min_tabs`
- `[ ]` Configurable tab bar colors & font styles (hardcoded Tokyo Night RGBs in `render/overlays_s8.fol`)
- `[ ]` Tab title templates & rich accessors (`tab_title_template`, `active_tab_title_template`, `tab_title_max_length`)
- `[ ]` Tab bar filter, `tab_activity_symbol` & `tab_switch_strategy` (`previous`/`left`/`right`/`last`)

### 6.5 Declarative & Live Sessions (`kitty/session.py`) — 0 / 0 / 20 (20)

- `[ ]` Startup session loader (`--session`, `startup_session`, `${ENV}` expansion)
- `[ ]` `new_tab [name]`
- `[ ]` `new_os_window [name]`
- `[ ]` `layout <name[:opts]>`
- `[ ]` `enabled_layouts <list>`
- `[ ]` `launch [launch-opts] [cmd...]`
- `[ ]` `cd <dir>`
- `[ ]` `title <title>`
- `[ ]` `focus`
- `[ ]` `focus_tab <match>`
- `[ ]` `focus_os_window`
- `[ ]` `focus_matching_window <match>`
- `[ ]` `os_window_size <w> <h>`
- `[ ]` `os_window_class <class>`
- `[ ]` `os_window_name <name>`
- `[ ]` `os_window_title <title>`
- `[ ]` `os_window_state <state>`
- `[ ]` `resize_window <axis> <inc>`
- `[ ]` `set_layout_state <json>`
- `[ ]` Live session switching & saving (`goto_session`, `save_as_session`, `close_session`, `ls --output-format=session`)

### 6.6 Watchers — 2 / 6 / 4 (12)

- `[~]` **Global watcher runtime** — in-process Lua callbacks (`term.on.<ev>(fn)`) + async shell hooks (`watcher = <ev>:<cmd>` with 15 `TERM_*` env vars); Lua hooks cannot mutate live `Boss`/`Window` objects directly.
- `[ ]` **Per-window `--watcher` & live object API** — global watchers only.
- `[ ]` **`on_load`** — `init.lua` top-level runs on load/reload, no `term.on.load` watcher event.
- `[~]` **`on_resize`** — `term.on.resize` fires with `cols`, `rows`; missing `old_geometry` and pixel geometry.
- `[x]` **`on_focus_change`** — `term.on.focus` fires with `focused` (`TERM_FOCUSED=1|0`).
- `[~]` **`on_title_change`** — `term.on.title` fires with `title`; missing `from_child` boolean.
- `[~]` **`on_cmd_startstop`** — `term.on.cmd` / `term.on.cmd_startstop` fires with `cmd_state`, `cmdline`, `exit_code`; missing `time` timestamp.
- `[x]` **`on_set_user_var`** — `term.on.user_var` fires with `key`, `value`.
- `[~]` **`on_color_scheme_preference_change`** — `term.on.color_scheme` fires with `color_scheme` (`dark`/`light`); different name, missing `via_escape_code`.
- `[~]` **`on_close`** — `term.on.close` fires on OS window shutdown (`wayland/gpu.fol:459`), not when individual tabs close.
- `[ ]` **`on_tab_bar_dirty`** — missing.
- `[ ]` **`on_quit`** — missing (cannot veto quit).

---

## 7. Where `term` Exceeds Kitty 0.49.1

Capabilities already implemented in `term` that have **no equivalent in Kitty 0.49.1**:

1. **Bare-Metal Linux DRM/KMS Boot Console (`--kms --login --vt N`)**: Full hardware-accelerated/CPU terminal directly on Linux DRM/KMS + libinput VT with session login support (no compositor required).
2. **Zero-C Pure-FOL Wayland Wire Client + Zero-Copy DMA-BUF (`zwp_linux_dmabuf_v1`) + Automatic CPU Fallback**: Speaks Wayland and D-Bus 1.0 wire protocols directly in FOL with automatic headless/software fallback when EGL/GL is unavailable.
3. **Embedded Lua 5.4 (`luna`) Registration Config & Neovim-Style Plugin Ecosystem**: Full programmatic Lua `init.lua`, `lua/` modules, `plugin/` + `after/plugin/` `runtimepath` discovery (`--noplugin`, `--clean`), `term.theme` (`dark:A,light:B`), `term.themes[name]`, and in-process Lua watcher callbacks (`term.on.*`).
4. **Oslo Shell Integration**: Dedicated `share/shell-integration/oslo/term-integration.lua` auto-injected via `TERM_SHELL_INTEGRATION_SCRIPT`.
5. **Overline (`SGR 53`/`55`)**: Rendered in the GPU cell shader (`glsl.fol`) and OSC 66 sized text spans (absent from Kitty 0.49.1's `cell.slang`).
6. **Extra Procedural Powerline Glyphs**: 28 Powerline glyphs (`U+E0B0–U+E0C7`, `U+E0D2`, `U+E0D4`, `U+E0D6–U+E0D7`) vs Kitty's 18 (adds flames and pixelated separators).
7. **Live Interactive 4-Tab VT Inspector (`toggle_inspector`, `Ctrl+Shift+I`)**: In-terminal live cell/attribute/key/VT-log inspector overlay.
8. **Ghostty-Style Keybind Prefixes & Actions**: `performable:`, `unconsumed:`, `physical:` prefixes; `write_scrollback_file[:open|copy|paste|plain]`; built-in incremental/regex scrollback search overlay (`start_search[:regex]`, `search_next`, `search_prev`); `activate_key_table_once:<name>` & `deactivate_all_key_tables`; `csi:<seq>` / `esc:<seq>`; `term.cursor.opacity`; `term.selection.clear_on_typing` & `clear_on_copy`; `term.colors.bold` & `bold_is_bright`.
9. **Systemd Transient Cgroup Resource Limits**: `term.instance.systemd_scope`, `memory_high`, `memory_max`, `tasks_max` (`--systemd-scope`).
10. **11 Extra Terminfo Capabilities in `xterm-term`**: `RGB`, `E3=\E[3J`, `Smol=\E[53m`, `Rmol=\E[55m`, `U8#1`, `XM`/`xm`, `smglr`/`smglp`/`smgrp`/`mgc`, `invis`, `bce`, `AX`, `XT`, `pairs#65536`.
11. **Diagnostic CLI Subcommands**: `+show-config`, `+validate-config`, `+list-fonts`, `+show-face`, `+install-terminfo`.
