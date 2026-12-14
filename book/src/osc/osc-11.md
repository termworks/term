# OSC 11 — Default Background Color

| Property | Value |
| --- | --- |
| **OSC Code** | `11` |
| **Name** | Set / Query Default Background Color |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?`: `ESC ] 11 ; rgb:RRRR/GGGG/BBBB <caller-terminator>` (+ `CSI ? 997 ; 1|2 n` if `?2031` active and luminance crosses 128) |
| **Lua Hooks** | `term.on.osc` (`code = 11`), `term.on.color_scheme` |
| **Source** | `src/core/screen/osc.fol` |

![OSC 11 Dynamic Default Background Color](images/osc-11.png)

## Wire Format

```text
ESC ] 11 ; <color-spec | ?> [ ; <cursor-spec> ] <BEL | ST>
```

## Parameters

- `<color-spec>`: Any color parsed by `osc::parse_hex_color`.
- `?`: Queries the current default background color (commonly used by Neovim, `bat`, `delta`, and `fzf` to detect dark vs light terminal themes).
- **XTerm semicolon chaining**: A second semicolon-separated parameter chains into [OSC 12](osc-12.md) (cursor color).

## Replies

### Query Response (`?`)

```text
ESC ] 11 ; rgb:RRRR/GGGG/BBBB <BEL | ST>
```

### Color Scheme Change Notification (DEC Mode `?2031`)

If DEC private mode `?2031` is enabled and setting the new background causes perceived luminance to cross **128** (dark `< 128` vs light `>= 128`), `term` automatically emits:

- Dark background: `CSI ? 997 ; 1 n`
- Light background: `CSI ? 997 ; 2 n`

## Behavior & State

- Updates `Screen.default_bg` immediately and repaints the entire viewport (including window padding margins).
- Resets back to `theme_bg` via [OSC 111](osc-111.md) or [OSC 21](osc-21.md).
- Saved/restored by [OSC 30001](osc-30001.md) and [OSC 30101](osc-30101.md).

## Lua Interception

```lua
-- Auto-adjust foreground contrast whenever an app overrides OSC 11 background
term.osc[11] = function(ev)
  if ev.body ~= "?" then
    local fg = term.color.readable_fg(ev.body)
    if fg then term.colors.fg = fg end
  end
end
```

## Shell Examples

```bash
# Query terminal background color
printf '\033]11;?\033\\'

# Switch background to dark plum
printf '\033]11;#120c10\033\\'
```
