# OSC 7 — Current Working Directory

| Property | Value |
| --- | --- |
| **OSC Code** | `7` |
| **Name** | Report Current Working Directory |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | None |
| **Lua Hooks** | `term.on.osc` (`code = 7`), `term.on.cwd` |
| **Source** | `src/core/screen/osc.fol`, `src/core/proc/lib.fol` |

![OSC 7 Current Working Directory Tracking](images/osc-7.png)

## Wire Format

```text
ESC ] 7 ; file://<hostname><percent-encoded-path> <BEL | ST>
```

## Parameters

- `file://<hostname><path>`: Standard RFC 8089 file URI. `term` strips the `file://<hostname>` prefix and decodes `%XX` percent-escapes to obtain the local filesystem path.

## Behavior & State

- Stores the decoded working directory in `Screen.cwd`.
- Fires the `term.on.cwd` Lua lifecycle hook when the path changes.
- Consumed throughout `term`:
  - `term.proc.cwd()` and `term.win.cwd()` prefer OSC 7 over `/proc/<pid>/cwd` (essential when remote shells over SSH report their remote path).
  - Spawning new tabs or windows (`new_tab_with_cwd`, `launch --cwd`) inherits `Screen.cwd`.
  - `term.rules` (`match = { cwd = "..." }`) and remote control (`term @ ls -m 'cwd:...'`) evaluate against it.
  - Relative paths in `open_actions` and `file://` hyperlinks resolve against `Screen.cwd`.

## Lua Interception

```lua
term.on.cwd(function(ev)
  if ev.cwd:find("/prod/") then
    term.ui.overlays.env = { anchor = "top-right", text = " PROD ", bg = "#c92a2a", fg = "#fff" }
  else
    term.ui.overlays.env = nil
  end
end)
```

## Shell Examples

```bash
# Report current working directory (typically emitted in precmd / PROMPT_COMMAND)
printf '\033]7;file://%s%s\033\\' "$(hostname)" "$PWD"
```
