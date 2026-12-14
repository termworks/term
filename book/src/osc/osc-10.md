# OSC 10 — Default Foreground Color

| Property | Value |
| --- | --- |
| **OSC Code** | `10` |
| **Name** | Set / Query Default Foreground Color |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?`: `ESC ] 10 ; rgb:RRRR/GGGG/BBBB <caller-terminator>` |
| **Lua Hooks** | `term.on.osc` (`code = 10`) |
| **Source** | `src/core/screen/osc.fol` |

![OSC 10 Dynamic Default Foreground Color](images/osc-10.png)

## Wire Format

```text
ESC ] 10 ; <color-spec | ?> [ ; <bg-spec> [ ; <cursor-spec> ] ] <BEL | ST>
```

## Parameters

- `<color-spec>`: Any color parsed by `osc::parse_hex_color` (`#RGB`, `#RRGGBB`, `rgb:R/G/B`, CSS Color 4, or X11 named color).
- `?`: Queries the current default foreground RGB color.
- **XTerm semicolon chaining**: Additional semicolon-separated values automatically advance to successive dynamic color registers (`10` -> `11` background -> `12` cursor).

## Replies

```text
ESC ] 10 ; rgb:RRRR/GGGG/BBBB <BEL | ST>
```

## Behavior & State

- Updates `Screen.default_fg` immediately and marks the viewport dirty.
- Resets back to the configured `theme_fg` via [OSC 110](osc-110.md) or [OSC 21](osc-21.md) (`foreground`).
- Included in color stack snapshots saved/restored by [OSC 30001](osc-30001.md) and [OSC 30101](osc-30101.md).

## Lua Interception

```lua
term.osc[10] = function(ev)
  if ev.body ~= "?" then
    term.state.dynamic_fg = ev.body
  end
end
```

## Shell Examples

```bash
# Query current foreground color
printf '\033]10;?\033\\'

# Set foreground to soft lavender
printf '\033]10;#fbf3f9\033\\'

# Chained: set foreground (10), background (11), and cursor (12) together
printf '\033]10;#fbf3f9;#120c10;#df98c9\033\\'
```
