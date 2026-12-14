# OSC 17 — Selection Background Color

| Property | Value |
| --- | --- |
| **OSC Code** | `17` |
| **Name** | Set / Query Selection Background Color |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?`: `ESC ] 17 ; rgb:RRRR/GGGG/BBBB <caller-terminator>` |
| **Lua Hooks** | `term.on.osc` (`code = 17`) |
| **Source** | `src/core/screen/osc.fol` |

![OSC 17 Dynamic Selection Background Color](images/osc-17.png)

## Wire Format

```text
ESC ] 17 ; <color-spec | ?> [ ; <next-spec>... ] <BEL | ST>
```

## Parameters

- `<color-spec>`: Any color parsed by `osc::parse_hex_color`.
- `?`: Queries the current selection highlight background color (falls back to `DEFAULT_SEL_BG_RGB` when unset).
- Supports XTerm semicolon chaining across dynamic color indices.

## Replies

```text
ESC ] 17 ; rgb:RRRR/GGGG/BBBB <BEL | ST>
```

## Behavior & State

- Updates `Screen.sel_bg` immediately so any active mouse or keyboard selection repaints with the new highlight color.
- Reset back to `theme_sel_bg` via [OSC 117](osc-117.md) or [OSC 21](osc-21.md) (`selection_background`).

## Lua Interception

```lua
term.osc[17] = function(ev)
  if ev.body ~= "?" then
    -- Ensure selection background stays distinguishable from default_bg
    term.state.sel_bg = ev.body
  end
end
```

## Shell Examples

```bash
# Set selection background
printf '\033]17;#513749\033\\'

# Query selection background
printf '\033]17;?\033\\'
```
