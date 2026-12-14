# OSC 19 — Selection Foreground Color

| Property | Value |
| --- | --- |
| **OSC Code** | `19` |
| **Name** | Set / Query Selection Foreground Color |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?`: `ESC ] 19 ; rgb:RRRR/GGGG/BBBB <caller-terminator>` |
| **Lua Hooks** | `term.on.osc` (`code = 19`) |
| **Source** | `src/core/screen/osc.fol` |

![OSC 19 Dynamic Selection Foreground Color](images/osc-19.png)

## Wire Format

```text
ESC ] 19 ; <color-spec | ?> <BEL | ST>
```

## Parameters

- `<color-spec>`: Any color parsed by `osc::parse_hex_color`.
- `?`: Queries the current selection foreground text color (falls back to `Screen.default_fg` when unset).
- Supports XTerm semicolon chaining.

## Replies

```text
ESC ] 19 ; rgb:RRRR/GGGG/BBBB <BEL | ST>
```

## Behavior & State

- Updates `Screen.sel_fg` immediately.
- Reset back to `theme_sel_fg` via [OSC 119](osc-119.md) or [OSC 21](osc-21.md) (`selection_foreground`).

## Lua Interception

```lua
term.osc[19] = function(ev)
  if ev.body ~= "?" then
    term.state.sel_fg = ev.body
  end
end
```

## Shell Examples

```bash
# Set selection foreground to bright cream
printf '\033]19;#fbf3f9\033\\'

# Query selection foreground
printf '\033]19;?\033\\'
```
