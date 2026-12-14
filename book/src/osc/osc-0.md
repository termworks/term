# OSC 0 — Set Icon Name & Window Title

| Property | Value |
| --- | --- |
| **OSC Code** | `0` |
| **Name** | Set Icon Name & Window Title |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | None |
| **Lua Hooks** | `term.on.osc` (`code = 0`), `term.on.title_format`, `term.on.title` |
| **Source** | `src/core/screen/osc.fol`, `src/app/wl/lib.fol` |

![OSC 0 Set Icon Name & Window Title](images/osc-0.png)

## Wire Format

```text
ESC ] 0 ; <title> <BEL | ST>
```

## Parameters

- `<title>`: UTF-8 string for the window title. An empty string (`ESC ] 0 ; BEL`) resets/clears the dynamic title.

## Behavior & State

- In `term`, **OSC 0** maps to the same internal `ACT_TITLE` action as [OSC 2](osc-2.md) (Wayland top-level `xdg_toplevel` surfaces expose a single title string rather than a separate X11 icon name; note that **OSC 1** is not handled natively and falls through to `ACT_CUSTOM` / `custom_oscs`).
- Before the title reaches the Wayland compositor (`xdg_toplevel_set_title`), it passes through the `term.on.title_format` interceptor if registered.
- Updating the title fires `term.on.title` (`WATCH_TITLE`) and updates `term.win.title()` and `term @ ls`.
- Interacts with `XTWINOPS` title stack operations:
  - `CSI 22 t` pushes the current title onto the title stack.
  - `CSI 23 t` pops and restores the previously pushed title.

## Lua Interception

```lua
-- Prefix all OSC 0/2 titles when running over SSH
term.on.title_format(function(ev)
  if term.proc.is_ssh() then
    return "[SSH] " .. ev.title
  end
end)

-- Or intercept raw OSC 0 directly
term.osc[0] = function(ev)
  if ev.body == "" then
    return { body = "term" }
  end
end
```

## Shell Examples

```bash
# Set window title (BEL terminated)
printf '\033]0;my-workspace\007'

# Set window title (ST terminated)
printf '\033]0;build: release\033\\'
```
