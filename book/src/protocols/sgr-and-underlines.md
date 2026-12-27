# SGR Attributes & Styled Underlines

`term` supports standard ECMA-48 / XTerm SGR attributes (`CSI Ps... m`), 24-bit TrueColor, independent underline colors, and all 5 Kitty underline styles with GPU anti-aliased rendering and descender exclusion.

![SGR Attributes, 24-Bit TrueColor & All 5 Styled Underlines with SGR 58 Color](images/proto-sgr-underlines.png)

![Animated TrueColor Spectrum & Styled Undercurl Showcase](images/proto-sgr-anim.webp)

## Standard SGR Attributes

| Code | Effect | Reset Code |
| --- | --- | --- |
| `0` | Reset all attributes, colors, and underline style | — |
| `1` | Bold (also enables bright-bold fallback if configured) | `22` (or `221` bold-only) |
| `2` | Dim / Faint | `22` (or `222` dim-only) |
| `3` | Italic | `23` |
| `4` | Single straight underline | `24` (or `4:0`) |
| `5` | Slow blink | `25` |
| `6` | Rapid blink | `25` |
| `7` | Reverse video (swap fg/bg) | `27` |
| `8` | Concealed / Invisible | `28` |
| `9` | Strikethrough | `29` |
| `21` | Double underline | `24` (or `4:0`) |
| `53` | Overline | `55` |

## Styled Underlines (`4:x`)

Colon-separated subparameters select the exact underline style (used by Neovim LSP diagnostics, spellcheckers, and hyperlinks):

| Sequence | Style | Rendering |
| --- | --- | --- |
| `CSI 4:0 m` | None | Disables underline |
| `CSI 4:1 m` | Straight | Single solid horizontal rule |
| `CSI 4:2 m` | Double | Two parallel rules |
| `CSI 4:3 m` | Curly (Undercurl) | Smooth sinusoidal wave (`undercurl_style`: `thin-sparse`, `thin-dense`, `thick-sparse`, `thick-dense`) |
| `CSI 4:4 m` | Dotted | Evenly spaced dots |
| `CSI 4:5 m` | Dashed | Evenly spaced dashes |

On the GPU backend, `term.font.underline_exclusion` (or `underline_exclusion` config option) masks the underline cleanly around glyph descenders (`g`, `j`, `p`, `q`, `y`) for legible code diagnostics.

## Foreground, Background & Underline Colors

### Foreground (`38`) & Background (`48`)

Both standard **colon** (ISO-8613-3) and legacy **semicolon** forms are supported:

- **Basic 16 ANSI colors**: `30..37` / `90..97` (fg), `40..47` / `100..107` (bg), `39` / `49` (reset to default).
- **256-color indexed**:
  - `CSI 38:5:<idx> m` or `CSI 38;5;<idx> m`
  - `CSI 48:5:<idx> m` or `CSI 48;5;<idx> m`
- **24-bit TrueColor RGB**:
  - `CSI 38:2::<r>:<g>:<b> m` (with optional colorspace ID) or `CSI 38:2:<r>:<g>:<b> m` or `CSI 38;2;<r>;<g>;<b> m`
  - `CSI 48:2::<r>:<g>:<b> m` or `CSI 48;2;<r>;<g>;<b> m`
- **Dynamic Palette Tones (`0..255`, [OSC 44105](../osc/osc-44105.md))**:
  - `CSI 38:5:<idx>:<tone>[:<mode>] m`, `CSI 48:5:<idx>:<tone>[:<mode>] m`, `CSI 58:5:<idx>:<tone>[:<mode>] m`
  - `CSI <30..37|40..47|90..97|100..107>:<tone>[:<mode>] m` and `CSI 39:<tone>[:<mode>] m` / `CSI 49:<tone>[:<mode>] m`
  - `<tone>` blends from `0` (pure white) through `128` (exact base color) to `255` (pure black), and optional `<mode>` selects `0` (`oklab`), `1` (`oklch`), or `2` (`srgb`). Live palette updates (`OSC 4`, `OSC 21`, `pywal`/`lule`/`matugen`) recalculate all toned cells automatically without redrawing; other terminals ignore the trailing `:tone` subparameter and fall back to plain `<idx>`.

### Independent Underline Color (`58` / `59`)

Set the underline color independently from text foreground color:

- **256-color**: `CSI 58:5:<idx> m` or `CSI 58;5;<idx> m`
- **24-bit RGB**: `CSI 58:2::<r>:<g>:<b> m`, `CSI 58:2:<r>:<g>:<b> m`, or `CSI 58;2;<r>;<g>;<b> m`
- **Reset to foreground color**: `CSI 59 m`

### Quick Shell Preview

```bash
printf '\033[4:1mstraight\033[0m  '
printf '\033[4:2m\033[58;2;250;179;135mdouble\033[0m  '
printf '\033[4:3m\033[58;2;243;139;168mcurly\033[0m  '
printf '\033[4:4m\033[58;2;137;180;250mdotted\033[0m  '
printf '\033[4:5m\033[58;2;166;227;161mdashed\033[0m\n'
```
