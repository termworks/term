# OSC 66 — Kitty Text Sizing

| Property | Value |
| --- | --- |
| **OSC Code** | `66` |
| **Name** | Kitty Text Sizing Protocol (Scaled / Fractional Text Spans) |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | None |
| **Lua Hooks** | `term.on.osc` (`code = 66`) |
| **Source** | `src/core/screen/osc.fol`, `src/core/gpu/lib.fol` |

![OSC 66 Kitty Text Sizing screenshot](images/osc-66.png)

## Wire Format

```text
ESC ] 66 ; <key=value:key=value,...> ; <utf8-text> <BEL | ST>
```

## Metadata Parameters (`:` separated)

| Key | Range | Default | Meaning |
| --- | --- | --- | --- |
| `s` | `1..7` | `1` | Integer cell scale factor (`s=2` renders text at 2x2 cell scale, `s=3` at 3x3, etc.) |
| `w` | `0..7` | `0` | Explicit width override in cells per glyph (`0` = automatic width) |
| `n` | `0..15` | `0` | Fractional scale numerator (used with `d`, where `0 < n < d`) |
| `d` | `0..15` | `0` | Fractional scale denominator (sub-cell font scaling inside the box) |
| `v` | `0..2` | `0` | Vertical alignment inside the scaled box: `0` top, `1` bottom, `2` center |
| `h` | `0..2` | `0` | Horizontal alignment inside the scaled box: `0` left, `1` right, `2` center |

## Limits & Behavior

- **Maximum text length**: **4096 bytes** per OSC 66 span.
- **Span table cap**: Up to **256** sized text spans per screen buffer (main and alternate screens maintain independent span tables).
- **Cursor advance & cell layout**: Reserves the scaled cell bounding box in the grid (width × `s` rows), inherits current SGR foreground/background/bold/italic attributes, and advances the cursor past the scaled box.
- **GPU rendering**: Rendered natively at full vector glyph resolution via `draw_sized_text` in the OpenGL renderer so headlines, Markdown titles, and presentation slides stay razor-sharp at every scale factor.

## Lua Interception

```lua
-- Clamp maximum scale factor to 3x
term.osc[66] = function(ev)
  local meta, txt = ev.body:match("^([^;]*);(.*)$")
  if meta and meta:find("s=[4-7]") then
    return { body = meta:gsub("s=[4-7]", "s=3") .. ";" .. txt }
  end
end
```

## Shell Examples

```bash
# Double-size heading (2x2 cells)
printf '\033]66;s=2;Big Heading\033\\\n\n'

# Triple-size heading with fractional 2/3 font scale, centered vertically
printf '\033]66;s=3:n=2:d=3:v=2;Centered Banner\033\\\n\n\n'
```
