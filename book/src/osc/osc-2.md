# OSC 2 — Set Window Title

| Property | Value |
| --- | --- |
| **OSC Code** | `2` |
| **Name** | Set Window Title |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | None |
| **Lua Hooks** | `term.on.osc` (`code = 2`), `term.on.title_format`, `term.on.title` |
| **Source** | `src/core/screen/osc.fol`, `src/app/wl/lib.fol` |

![OSC 2 Set Window Title](images/osc-2.png)

## Wire Format

```text
ESC ] 2 ; <title> <BEL | ST>
```

## Parameters

- `<title>`: UTF-8 window title string.

## Behavior & State

- Dispatches `ACT_TITLE` identically to [OSC 0](osc-0.md), updating `Screen.title` and pushing the formatted string to Wayland `xdg_toplevel_set_title`.
- Passes through `term.on.title_format` before applying to the compositor and triggers `term.on.title` (`WATCH_TITLE`) on change.
- Preserved and restored across `XTWINOPS` `CSI 22 t` (push title) and `CSI 23 t` (pop title).
- Readable via `term.win.title()`, `term @ ls`, and `term api info`.

## Lua Interception

```lua
term.on.title(function(ev)
  term.state.last_title = ev.title
end)
```

## Shell Examples

```bash
# Set title to current directory basename
printf '\033]2;%s\033\\' "$(basename "$PWD")"
```
