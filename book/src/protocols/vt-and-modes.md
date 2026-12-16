# VT Emulation, DECSET Modes & Queries

`term` implements a full VT100/VT220/VT420/XTerm/Kitty state machine (`src/core/vt/` and `src/core/screen/`), with full UTF-8 + grapheme cluster handling, independent main and alternate screen buffers, scroll margins (`DECSTBM`, `DECSLRM`), and synchronous frame updates.

![VT420 Rectangular Fill (DECFRA), DECSET Private Modes & DECRQM Queries](images/proto-vt-decdhl.png)

## ANSI Modes (`CSI Ps h` / `CSI Ps l` / `CSI Ps $ p`)

| Mode | Name | Behavior |
| --- | --- | --- |
| `4` | `IRM` (Insert/Replace Mode) | Inserts characters shifting existing cells right instead of overwriting |
| `20` | `LNM` (Automatic Newline) | Translates `LF` into `CR+LF` on output and `Enter` into `CR+LF` on input |

## DEC Private Modes (`CSI ? Ps h` / `CSI ? Ps l` / `CSI ? Ps $ p`)

All modes below support `DECRQM` (`CSI ? Ps $ p`), replying with `CSI ? Ps ; Pm $ y` (`1` = set, `2` = reset, `0` = unrecognized).

| Mode | Name | Description |
| --- | --- | --- |
| `?1` | `DECCKM` | Application cursor keys (`ESC O A..D` instead of `CSI A..D`) |
| `?5` | `DECSCNM` | Reverse video screen mode |
| `?6` | `DECOM` | Origin mode (cursor coordinates relative to scroll margins) |
| `?7` | `DECAWM` | Auto-wrap mode |
| `?9` | X10 Mouse | Press-only X10 mouse reporting |
| `?12` | Cursor Blink | Enable/disable blinking cursor |
| `?25` | `DECTCEM` | Show/hide cursor (hiding also suppresses idle blink wakeups and 2-pass cursor shader work) |
| `?45` | Reverse Wraparound | Backspace wraps across soft-wrapped line boundaries |
| `?47` | Alt Screen (legacy) | Switch to alternate screen buffer without saving cursor |
| `?66` | `DECNKM` | Application numeric keypad mode |
| `?67` | `DECBKM` | Backarrow key sends `BS` (`0x08`) instead of `DEL` (`0x7F`) |
| `?69` | `DECLRMM` | Enable left/right margins (`DECSLRM`) |
| `?1000` | Normal Mouse | Press and release mouse reporting |
| `?1002` | Button-Event Mouse | Report motion while a mouse button is held |
| `?1003` | Any-Event Mouse | Report all pointer movement across cells |
| `?1004` | Focus Events | Emit `CSI I` on focus-in and `CSI O` on focus-out |
| `?1005` | UTF-8 Mouse | Legacy UTF-8 mouse coordinate encoding |
| `?1006` | SGR Mouse | Extended decimal `CSI < b;x;y M/m` mouse coordinates (no 223-column limit) |
| `?1007` | Alternate Scroll | Translate scroll wheel to `Up`/`Down` arrow keys in alternate screen |
| `?1015` | URXVT Mouse | Legacy decimal `CSI b;x;y M` mouse encoding |
| `?1016` | SGR-Pixels Mouse | SGR mouse reporting with exact pixel coordinates instead of cell coordinates |
| `?1036` | `metaSendsEscape` | Prefix `Alt` key chords with `ESC` |
| `?1039` | `altSendsEscape` | Alt key sends `ESC` prefix |
| `?1047` | Alt Screen | Switch to alternate screen and clear on exit |
| `?1048` | Save/Restore Cursor | Save (`h`) / restore (`l`) cursor state (`DECSC`/`DECRC`) |
| `?1049` | Alt Screen + Cursor | Combined save cursor + switch to cleared alt screen / restore on exit |
| `?2004` | Bracketed Paste | Wrap pasted text in `CSI 200 ~` ... `CSI 201 ~` |
| `?2026` | Synchronized Output | Buffer renders until `?2026l` (with a **250 ms safety watchdog** to prevent frozen frames) |
| `?2027` | Grapheme Clustering | Enable UAX #29 extended grapheme cluster cell width handling |
| `?2031` | Color Scheme Reporting | Emit `CSI ? 997 ; 1 n` (dark) or `CSI ? 997 ; 2 n` (light) when background luminance crosses 128; also supports explicit query `CSI ? 996 n` |
| `?2048` | In-Band Resize Notifications | Emits `CSI 48 ; rows ; cols ; px_h ; px_w t` immediately on enable and on every subsequent grid/pixel resize (including zoom and background tabs) |
| `?5522` | Kitty Paste Events | Delivers interactive pastes via OSC 5522 with single-use OTP authorization |

## Device Identification & Queries

| Query | Reply | Purpose |
| --- | --- | --- |
| `CSI c` / `CSI 0 c` (DA1) | `CSI ? 62 ; 6 ; 22 ; 28 c` | Primary Device Attributes (VT220, selective erase, ANSI color, rectangular ops) |
| `CSI > c` (DA2) | `CSI > 0 ; 10 ; 1 c` | Secondary Device Attributes |
| `CSI = c` (DA3) | `DCS ! | <id> ST` | Tertiary Device Attributes |
| `CSI > q` (`XTVERSION`) | `DCS > | term <version> ST` | Terminal name and semantic version (e.g. `term 0.3.13`) |
| `CSI 5 n` / `CSI 6 n` (DSR) | `CSI 0 n` / `CSI row ; col R` | Device status and cursor position report |
| `CSI ? 996 n` | `CSI ? 997 ; 1 n` (dark) or `2 n` (light) | Current color scheme query |
| `CSI 14 t` / `16 t` / `18 t` | `CSI 4;h;w t` / `6;ch;cw t` / `8;rows;cols t` | XTWINOPS pixel size, cell size, and grid dimensions |
| `CSI 22 t` / `23 t` | — | Push / pop window title onto the title stack |
| `CSI # {` / `CSI # }` | — | `XTPUSHSGR` / `XTPOPSGR` SGR attribute stack |
| `CSI # P` / `CSI # Q` / `CSI # R` | — | Color palette push/pop/report (shares 10-slot stack with OSC 30001 / 30101) |
| `DCS + q <hex-cap> ST` (`XTGETTCAP`) | `DCS 1 + r <hex>=<val> ST` | Query terminfo capabilities (`TN`, `Co`, `RGB`, `Tc`, `Smulx`, `Setulc`, etc.) |
| `DCS $ q <sel> ST` (`DECRQSS`) | `DCS 1 $ r <state> ST` | Query current SGR (`m`), scroll margins (`r`), cursor style (`SP q`), etc. |

## VT420 Rectangular Area Operations

`term` supports the full VT420 rectangular block suite used by editors and terminal test suites:

- **`DECFRA`** (`CSI Pc ; Pt ; Pl ; Pb ; Pr $ x`) — Fill rectangular area with character `Pc`.
- **`DECCRA`** (`CSI Pts ; Pls ; Pbs ; Prs ; Pps ; Ptd ; Pld ; Ppd $ v`) — Copy rectangular area.
- **`DECERA`** (`CSI Pt ; Pl ; Pb ; Pr $ z`) — Erase rectangular area.
- **`DECSERA`** (`CSI Pt ; Pl ; Pb ; Pr $ {`) — Selective erase rectangular area (respects `DECSCA`).
- **`DECCARA`** (`CSI Pt ; Pl ; Pb ; Pr ; Ps... $ r`) — Change SGR attributes in rectangular area.
- **`DECRARA`** (`CSI Pt ; Pl ; Pb ; Pr ; Ps... $ t`) — Reverse SGR attributes in rectangular area.
- **`DECRQCRA`** (`CSI Pid ; Pp ; Pt ; Pl ; Pb ; Pr * y`) — Request checksum of rectangular area.
- **`DECSACE`** (`CSI Ps * x`) — Select attribute change extent (stream vs rectangle).
- **`DECSCA`** (`CSI Ps " q`) — Select character protection attribute (used with `DECSED` `CSI ? Ps J` and `DECSEL` `CSI ? Ps K`).
- **`DECRQDE`** (`CSI " v`) — Request Displayed Extent; replies `CSI Ph ; Pw ; 1 ; 1 ; 1 " w`.
- **`DECDWL` / `DECDHL` / `DECSWL`** (`ESC # 3` double-height top, `ESC # 4` double-height bottom, `ESC # 5` single-width, `ESC # 6` double-width): Per-row line attributes stored with zero cell-stride increase, automatically clamping cursor/wrap to `cols / 2`, surviving scrollback, and rendered at 2× horizontal/vertical scale on both GPU (GLES3) and CPU/SHM fallback.
- **Multi-line VT fast-path scanner (`src/core/screen/vt.fol`)**: Hoisted batch scanner that processes printable ASCII runs, `\r`/`\n` (including inline scroll), and `CSI ... m` SGR codes without returning to per-byte VT dispatch.

## Kitty Extensions

- **Kitty Multicursor** (`CSI > shape ; coords SP q`): Up to **256** secondary cursors rendered simultaneously with independent shapes (`block`, `beam`, `underline`, `follow`, `text`, `color`).
- **Kitty Unscroll** (`CSI Ps + T`): Pull `Ps` lines back down from scrollback into the visible viewport without erasing history.
