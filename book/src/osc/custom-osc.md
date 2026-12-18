# Custom & Unknown OSC Sequences

![Custom OSC 44900–44999 Lua term.on.osc hook demo](images/osc-44900.png)

Any numeric OSC sequence that does not match one of the 44 built-in native handlers (for example OSC `1`, custom application codes like `50000`, or non-`notify;` / non-`SetUserVar=` subcommands of OSC `777` and `1337`) is **never silently dropped** — `term` routes it cleanly through Lua hooks, the custom OSC ring buffer, and the built-in VT inspector.

## Dispatch Pipeline for Unknown OSCs

1. **Lua pre-dispatch (`term.on.osc` / `term.osc[code]`)**:
   - Every OSC passes through `HOOK_OSC` **before** native dispatch.
   - A Lua handler can inspect `ev.code`, `ev.body`, `ev.col`, `ev.row`, `ev.line_text`, `ev.cwd`, `ev.fg_proc`, and `ev.cell`, execute arbitrary Lua actions, and optionally return `{ reply = "..." }` to write a response straight back to the PTY.
2. **Native fallback (`ACT_CUSTOM` -> `Screen.custom_oscs`)**:
   - Unrecognized codes emit `ACT_CUSTOM` and append the `(code, body)` pair to `Screen.custom_oscs`.
3. **VT Inspector (`VT_EV_OSC`)**:
   - All OSC sequences (native and custom alike) are recorded in the VT debug event stream (`VT_EV_OSC`) for diagnostics.

## Building Your Own Custom OSC Protocol in `init.lua`

You can invent private OSC codes in the reserved `44900–44999` range for your shell (`oslo`), editor, or build tools without recompiling `term`. For example, a custom **OSC 44901** that sets a floating badge and replies with the current terminal geometry:

```lua
local term = require("term")

-- Spatial custom OSC: only accept OSC 44901 when emitted from row 0..5
term.on.osc({ code = 44901, row = { 0, 5 } }, function(ev)
  local cmd, arg = ev.body:match("^([^;]+);?(.*)$")
  if cmd == "badge" then
    term.ui.overlays.custom = arg ~= "" and {
      anchor = "top-right",
      text = " " .. arg .. " ",
      fg = "#120c10",
      bg = "#a6e3a1",
    } or nil
    return false
  elseif cmd == "geom?" then
    local s = term.screen.size()
    local reply = string.format("\x1b]44901;%dx%d;%dx%d%s", s.cols, s.rows, s.width_px, s.height_px, ev.terminator)
    return { handled = true, reply = reply }
  end
end)
```

Trigger it from any shell or script:

```bash
printf '\033]44901;badge;DEPLOYING\033\\'
printf '\033]44901;geom?\033\\'
```

---

## Contributor Checklist: Adding a New Native OSC

When promoting a protocol from Lua to a first-class native OSC inside `term`:

1. **Parser & state (`src/core/screen/osc.fol`)**:
   - Add the numeric code branch in the OSC dispatcher (keeping the 256 KiB `osc_buf` guard and caller terminator mirroring `BEL` vs `ST`).
   - If the OSC carries state across main/alt buffers, decide whether it belongs per-screen or window-global.
   - If it writes to the filesystem, clipboard, or desktop notifications, gate it with an explicit config policy option and wire the corresponding `term.on.*` interceptor.
2. **Unit & hardening tests (`tests/`)**:
   - Add parser, reply-framing, and edge-case tests in `tests/`.
3. **Dedicated documentation page (`book/src/osc/osc-<CODE>.md`)**:
   - Create `book/src/osc/osc-<CODE>.md` with the standard sections:
     - Metadata table (Code, Name, Terminators, Reply, Lua Hooks, Source)
     - Wire Format
     - Parameters / Subcommands
     - Replies (if any)
     - Behavior & State
     - Configuration & Security (if applicable)
     - Lua Interception example
     - Shell Examples (`printf`)
   - Add the page to `book/src/SUMMARY.md` in numeric order and to the master table in [OSC Overview](README.md).
