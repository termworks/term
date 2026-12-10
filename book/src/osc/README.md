# OSC Reference Overview

Operating System Command (**OSC**) sequences allow shells, editors, multiplexers, and CLI tools running inside the PTY to communicate structured out-of-band metadata with `term` — titles, working directories, colors, hyperlinks, desktop notifications, progress bars, cursor pointer shapes, clipboards, file transfers, drag-and-drop, text sizing, and shell prompt semantics.

Every OSC implemented natively in `term` has its **own dedicated page** in this section so future OSCs can be documented cleanly one file per sequence.

## Framing, Terminators & Buffer Limits

```text
ESC ] <code> ; <payload> <ST | BEL>
```

- **Introducer**: 7-bit `ESC ]` (`0x1B 0x5D`).
- **Terminator**: Either `BEL` (`0x07`) or 7-bit String Terminator `ST` (`ESC \`, `0x1B 0x5C`).
- **Reply terminator mirroring**: Synchronous replies mirror the terminator used by the caller (`BEL` -> `BEL`, `ST` -> `ST`). Asynchronous replies emitted later from D-Bus callbacks (such as OSC 99 click/close notifications) always terminate with `ST` (`ESC \`).
- **Maximum payload size**: **`osc_buf` is capped at 256 KiB** (262,144 bytes). Sequences exceeding this limit are safely truncated/aborted without stalling the parser.
- **Zero-round-trip discovery (`TERM_EXT_OSC`)**: `term` exports `TERM_EXT_OSC=1330:1,1331:2,1332:1,1333:1,1334:1,1335:1,1336:1,1338:1` in the PTY environment so TUIs and shells can detect extended protocol versions without blocking on `ask` queries.

## Universal Color Specification Parser (`osc::parse_hex_color`)

All color-setting OSCs (`4`, `10`, `11`, `12`, `17`, `19`, `21`) share the same color parser (`src/core/screen/osc.fol`):

| Format | Examples | Notes |
| --- | --- | --- |
| Hex `#RGB` | `#f0a` | 4-bit per channel expanded to 8-bit |
| Hex `#RRGGBB` | `#120c10` | Standard 24-bit sRGB |
| Hex `#RRRGGGBBB` / `#RRRRGGGGBBBB` | `#1234abcd5678` | 12-bit / 16-bit per channel downscaled to 8-bit |
| X11 `rgb:R/G/B` | `rgb:ff/88/00`, `rgb:ffff/8888/0000` | 1–4 hex digits per channel |
| CSS Color 4 | `oklch(0.7 0.15 320)`, `oklab(0.65 -0.1 0.12)`, `lab(60 20 -30)`, `lch(60 36 300)`, `color(display-p3 0.9 0.2 0.4)` | Converted to sRGB |
| Named X11/CSS colors | `rebeccapurple`, `cornflowerblue`, `red`, `black`, `white`, ... | 100+ built-in named colors |
| Opacity suffix (`@<n>`) | `#120c10@800` | Optional `@0..1000` suffix used by OSC 21 `transparent_background_color1..7` |

Color **query replies** always use standard 16-bit X11 `rgb:RRRR/GGGG/BBBB` format (e.g., `rgb:1212/0c0c/1010`).

## Pre-Dispatch Lua Interception

Before any native OSC handler executes, `term` evaluates registered Lua hooks (`term.on.osc` and `term.osc[code]`, `HOOK_OSC`). A Lua hook receives the full spatial event (`code`, `body`, `raw`, `terminator`, `col`, `row`, `abs_row`, `in_alt_screen`, `line_text`, `cwd`, `title`, `fg_proc`, `cell`) and can:

- Return `nil` / `true` to pass through to the native handler.
- Return `false` / `"swallow"` / `"veto"` to block the native handler completely.
- Return a string or `{ body = "...", reply = "..." }` to rewrite the OSC payload and/or inject a custom reply straight back to the PTY.

See [Hooks, Spatial VT Matchers & Interceptors](../lua-api/hooks-and-interceptors.md) and [Custom & Unknown OSC Sequences](custom-osc.md) for details.

---

## Complete Index of Implemented OSCs (39 Native Codes)

| Code | Name | Reply? | Category | Page |
| --- | --- | --- | --- | --- |
| **0** | Set Icon Name & Window Title | No | Window | [OSC 0](osc-0.md) |
| **2** | Set Window Title | No | Window | [OSC 2](osc-2.md) |
| **4** | Set / Query 256-Color Palette | On `?` | Colors | [OSC 4](osc-4.md) |
| **7** | Current Working Directory | No | Shell | [OSC 7](osc-7.md) |
| **8** | Explicit Hyperlinks | No | Text / UI | [OSC 8](osc-8.md) |
| **9** | Progress Bar (`9;4`) & Simple Notification | No | UI / Notify | [OSC 9](osc-9.md) |
| **10** | Default Foreground Color | On `?` | Colors | [OSC 10](osc-10.md) |
| **11** | Default Background Color | On `?` (+ `?2031`) | Colors | [OSC 11](osc-11.md) |
| **12** | Cursor Color | On `?` | Colors | [OSC 12](osc-12.md) |
| **17** | Selection Background Color | On `?` | Colors | [OSC 17](osc-17.md) |
| **19** | Selection Foreground Color | On `?` | Colors | [OSC 19](osc-19.md) |
| **21** | Kitty Unified Color Control | On `=?` | Colors | [OSC 21](osc-21.md) |
| **22** | Mouse Pointer Shape | On `?` | Pointer | [OSC 22](osc-22.md) |
| **52** | Clipboard & Primary Selection | On `?` | Clipboard | [OSC 52](osc-52.md) |
| **66** | Kitty Text Sizing | No | Text / GPU | [OSC 66](osc-66.md) |
| **72** | Kitty Drag & Drop | Yes | Drag & Drop | [OSC 72](osc-72.md) |
| **99** | Kitty Desktop Notifications | Async / Query | Notify | [OSC 99](osc-99.md) |
| **104** | Reset 256-Color Palette | No | Colors | [OSC 104](osc-104.md) |
| **110** | Reset Default Foreground Color | No | Colors | [OSC 110](osc-110.md) |
| **111** | Reset Default Background Color | On `?2031` flip | Colors | [OSC 111](osc-111.md) |
| **112** | Reset Cursor Color | No | Colors | [OSC 112](osc-112.md) |
| **117** | Reset Selection Background Color | No | Colors | [OSC 117](osc-117.md) |
| **119** | Reset Selection Foreground Color | No | Colors | [OSC 119](osc-119.md) |
| **133** | Shell Integration (Semantic Prompts) | No | Shell | [OSC 133](osc-133.md) |
| **777** | urxvt Desktop Notifications | No | Notify | [OSC 777](osc-777.md) |
| **1330** | Palette Namespaces (`0..31`) | On `ask` | Colors | [OSC 1330](osc-1330.md) |
| **1331** | Per-Cell Opacity v2 (`fg`, `bg`) | On `ask` | Colors / GPU | [OSC 1331](osc-1331.md) |
| **1332** | Stretch Lines (Dynamic Width Fill) | On `ask` | Layout / Text | [OSC 1332](osc-1332.md) |
| **1333** | Agent & Process Lifecycle Status | On `ask` | Metadata / UI | [OSC 1333](osc-1333.md) |
| **1334** | Extensible Semantic Event Bus | On `ask` | Events / IPC | [OSC 1334](osc-1334.md) |
| **1335** | Multi-Layer Cell Compositing (`0..15`) | On `ask` | Layers / GPU | [OSC 1335](osc-1335.md) |
| **1336** | Independent Per-Cell Pixel Borders | On `ask` | Borders / GPU | [OSC 1336](osc-1336.md) |
| **1337** | iTerm2 User Variables (`SetUserVar`) | No | Metadata | [OSC 1337](osc-1337.md) |
| **1338** | Cell & Layer Introspection Query | Yes (gated) | Introspection | [OSC 1338](osc-1338.md) |
| **5113** | Kitty TTY File Transfer | Yes | File Transfer | [OSC 5113](osc-5113.md) |
| **5522** | Kitty Rich Multi-MIME Clipboard | Yes | Clipboard | [OSC 5522](osc-5522.md) |
| **7501** | Program Status | No | Metadata | [OSC 7501](osc-7501.md) |
| **30001** | Kitty Push Colors | No | Colors | [OSC 30001](osc-30001.md) |
| **30101** | Kitty Pop Colors | On `?2031` flip | Colors | [OSC 30101](osc-30101.md) |
| *Other* | Unrecognized / Custom OSCs | Via Lua | Custom | [Custom OSCs](custom-osc.md) |

## Adding a New OSC Page

When adding a new native OSC to `term`:
1. Implement the parser/handler in `src/core/screen/osc.fol` (or a dedicated module under `src/core/screen/`).
2. Add a page `book/src/osc/osc-<CODE>.md` following the standard section layout (Metadata Table, Wire Format, Parameters, Replies, Behavior & State, Config & Security, Lua Interception, Shell Examples).
3. Register the page in `book/src/SUMMARY.md` and the master index table above.
