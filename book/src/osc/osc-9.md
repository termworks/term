# OSC 9 — Progress Bar (`9;4`) & Simple Notification

| Property | Value |
| --- | --- |
| **OSC Code** | `9` |
| **Name** | ConEmu / Ghostty Progress Bar (`9;4`) & iTerm2 Simple Notification |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | None |
| **Lua Hooks** | `term.on.osc` (`code = 9`), `term.on.notify` |
| **Source** | `src/core/screen/osc.fol`, `src/app/wl/lib.fol`, `src/core/render/` |

![OSC 9;4 Native Progress Bar screenshot](images/osc-9.png)

## Wire Format

### Subcommand 1: Progress Bar (`OSC 9;4`)

```text
ESC ] 9 ; 4 ; <state> [ ; <progress> ] <BEL | ST>
```

### Subcommand 2: Simple Desktop Notification (`OSC 9;<message>`)

```text
ESC ] 9 ; <message> <BEL | ST>
```

Any OSC 9 payload that does **not** begin with `4;` is treated as a simple desktop notification.

## Parameters (`9;4` Progress Bar)

| `<state>` | Meaning | `<progress>` (`0..100`) | Visual Rendering |
| --- | --- | --- | --- |
| `0` | Hidden / Clear | Ignored | Removes the progress bar |
| `1` | Normal | `0..100` | Accent-colored 3 px bar across the configured edge |
| `2` | Error | `0..100` (defaults to full if omitted) | Error-red 3 px bar |
| `3` | Indeterminate | Ignored | Animated pulsing/sliding bar driven at **33 ms** (~30 fps) cadence |
| `4` | Paused / Warning | `0..100` | Amber/warning 3 px bar |

## Behavior & State

- **Progress bar**: Controlled by `term.window.progress_bar` (`"top"`, `"bottom"`, or `"off"`). Renders a crisp **3 px** edge indicator on both GPU and SHM renderers. When state `3` (indeterminate) is active, the event loop schedules a 33 ms animation frame timer and stops it immediately when state returns to `0`, `1`, `2`, or `4`.
- **Notification (`9;<message>`)**: Passes through `term.on.notify` (with `source = "osc9"`, `body = <message>`). Unless swallowed by Lua, dispatches a desktop notification via D-Bus (`org.freedesktop.Notifications.Notify`).

## Lua Interception

```lua
-- Suppress OSC 9 notifications while focused, show an in-window toast instead
term.on.notify(function(ev)
  if ev.source == "osc9" and term.win.focused() then
    term.ui.toast(ev.body, { timeout_ms = 2500 })
    return false
  end
end)
```

## Shell Examples

```bash
# Show 65% normal progress
printf '\033]9;4;1;65\033\\'

# Show indeterminate spinner
printf '\033]9;4;3\033\\'

# Show error state at 100%
printf '\033]9;4;2;100\033\\'

# Clear progress bar
printf '\033]9;4;0\033\\'

# Send a simple desktop notification
printf '\033]9;Build finished!\007'
```
