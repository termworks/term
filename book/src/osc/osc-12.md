# OSC 12 — Cursor Color

| Property | Value |
| --- | --- |
| **OSC Code** | `12` |
| **Name** | Set / Query Cursor Color |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?`: `ESC ] 12 ; rgb:RRRR/GGGG/BBBB <caller-terminator>` |
| **Lua Hooks** | `term.on.osc` (`code = 12`) |
| **Source** | `src/core/screen/osc.fol` |

![OSC 12 Dynamic Cursor Color](images/osc-12.png)

## Wire Format

```text
ESC ] 12 ; <color-spec | ?> <BEL | ST>
```

## Parameters

- `<color-spec>`: Any color parsed by `osc::parse_hex_color`.
- `?`: Queries the active cursor RGB color. If no explicit cursor color is configured or set, `term` falls back to `Screen.default_fg`.

## Replies

```text
ESC ] 12 ; rgb:RRRR/GGGG/BBBB <BEL | ST>
```

## Behavior & State

- Updates `Screen.cursor_rgb` immediately (also updates the animated cursor trail color when `term.cursor.trail` is active).
- Resets back to `theme_cursor_rgb` via [OSC 112](osc-112.md) or [OSC 21](osc-21.md).
- Supports XTerm semicolon chaining when reached from [OSC 10](osc-10.md) or [OSC 11](osc-11.md).

## Lua Interception

```lua
-- Highlight normal vs insert mode if an editor drives cursor color via OSC 12
term.osc[12] = function(ev)
  if ev.body ~= "?" then
    term.state.cursor_hex = ev.body
  end
end
```

## Shell Examples

```bash
# Set cursor color to rose pink
printf '\033]12;#df98c9\033\\'

# Query current cursor color
printf '\033]12;?\033\\'
```
