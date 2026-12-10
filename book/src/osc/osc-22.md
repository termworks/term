# OSC 22 — Mouse Pointer Shape

| Property | Value |
| --- | --- |
| **OSC Code** | `22` |
| **Name** | Kitty Mouse Pointer Shape Protocol |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?`: `ESC ] 22 ; <result> <caller-terminator>` |
| **Lua Hooks** | `term.on.osc` (`code = 22`) |
| **Source** | `src/core/screen/osc.fol`, `src/app/wl/lib.fol` |

![OSC 22 Kitty Mouse Pointer Shape screenshot](images/osc-22.png)

## Wire Format

```text
ESC ] 22 ; <op-and-payload> <BEL | ST>
```

## Operations

| Syntax | Operation | Description |
| --- | --- | --- |
| `=<shape>` or `<shape>` | Set | Replace top-of-stack pointer shape (`name,fallback1,fallback2` picks the first supported shape) |
| `><shape>` | Push | Push pointer shape onto the active screen's stack (**max depth 64**) |
| `<` | Pop | Pop the most recent pointer shape from the stack |
| `?<name1>,<name2>,...` | Query support | Replies with comma-separated `1` (supported) or `0` (unsupported) for each queried name |
| `?__current__` | Query active | Replies with the currently active pointer shape name |
| `?__default__` | Query default | Replies with the terminal's default pointer shape name |
| `?__grabbed__` | Query grabbed | Replies with the pointer shape used while mouse tracking is active |

## Supported Shapes

`term` supports **all 36 standard Wayland `wp_cursor_shape_device_v1` shapes**, `"none"` (invisible cursor), plus standard X11 legacy aliases:

- `default`, `context-menu`, `help`, `pointer`, `progress`, `wait`, `cell`, `crosshair`, `text`, `vertical-text`, `alias`, `copy`, `move`, `no-drop`, `not-allowed`, `grab`, `grabbing`, `e-resize`, `n-resize`, `ne-resize`, `nw-resize`, `s-resize`, `se-resize`, `sw-resize`, `w-resize`, `ew-resize`, `ns-resize`, `nesw-resize`, `nwse-resize`, `col-resize`, `row-resize`, `all-scroll`, `zoom-in`, `zoom-out`, `dnd-ask`, `all-resize`, and `none`.
- Common X11 aliases (such as `xterm` -> `text`, `hand2` -> `pointer`, `left_ptr` -> `default`, `watch` -> `wait`) are automatically normalized.

## Behavior & State

- Main and alternate screen buffers maintain **separate 64-entry pointer stacks** so TUI apps running in alt-screen never leak custom cursors back into the shell on exit.
- Applied directly through Wayland `wp_cursor_shape_device_v1` (zero cursor theme file I/O).

## Lua Interception

```lua
-- Prevent applications from hiding the mouse cursor
term.osc[22] = function(ev)
  if ev.body == "none" or ev.body == "=none" or ev.body == ">none" then
    return false
  end
end
```

## Shell Examples

```bash
# Push a pointer (hand) cursor, then pop back
printf '\033]22;>pointer\033\\'
sleep 2
printf '\033]22;<\033\\'

# Query support for pointer, crosshair, and an invalid shape
printf '\033]22;?pointer,crosshair,bogus\033\\'
# Reply: ESC ] 22 ; 1,1,0 ESC \

# Query the current active pointer shape
printf '\033]22;?__current__\033\\'
```
