# Hooks, Spatial VT Matchers & Interceptors

`term` routes lifecycle events, host input/output interception, and raw VT protocol matching through a unified `term.on.*` namespace (plus map shorthands `term.osc`, `term.dcs`, and `term.apc`). Every hook registration returns a numeric hook ID that can be removed with `term.off(id)`.

![Spatial VT Output Interception & Native Toast Trigger](images/lua-hooks-spatial.png)

## Lifecycle Hooks (`term.on.<event>`)

### Core Events (Lua Function or Shell Command String)

These core events accept either a Lua callback function **or** a shell command string executed asynchronously when the event fires:

| Event | Payload fields | When it fires |
| --- | --- | --- |
| `term.on.resize` | `{ cols, rows, width_px, height_px }` | Grid dimensions or pixel size change |
| `term.on.focus` | `{ focused }` | Wayland surface gains or loses keyboard focus |
| `term.on.title` | `{ title, old_title }` | Window title changed via OSC 0/2 or host call |
| `term.on.cmd` / `term.on.cmd_startstop` | `{ phase, cmdline, exit_code, duration_ms }` | OSC 133 command start/end transition |
| `term.on.user_var` | `{ name, value }` | OSC 1337 `SetUserVar` or `term.screen.set_user_var` |
| `term.on.color_scheme` | `{ scheme, dark }` | Desktop color scheme or background luma flips |
| `term.on.close` | `{ reason }` | Window closing |

### Extended Lifecycle Events

| Event | When it fires |
| --- | --- |
| `term.on.cwd` | Working directory updated (OSC 7 or `/proc` fallback) |
| `term.on.cmd_start` | Shell begins executing a command (OSC 133 `C`) |
| `term.on.cmd_end` | Command completes (OSC 133 `D`), includes `exit_code` and `duration_ms` |
| `term.on.process` | Foreground process name or PID changes |
| `term.on.alt_screen` | Terminal enters or exits alternate screen buffer (`?47`/`?1047`/`?1049`) |
| `term.on.mode_change` | DEC private mode or ANSI mode toggled |
| `term.on.selection` | Text selection created, updated, or cleared |
| `term.on.dpi_change` | Output fractional scale or DPI changes |
| `term.on.file_change` | Any `term.watch.*` file event fires |
| `term.on.before_reload` | Just before Lua config reload tears down state |
| `term.on.reload` | Immediately after Lua config reload completes |
| `term.on.tick` | Periodic host tick |
| `term.on.reset` | Terminal soft/hard reset (`RIS` / `DECSTR`) |
| `term.on.quit` | Process exiting |
| `term.on.state` | Key mutated on `term.state` (`key, new_val, old_val`) |
| `term.on.gesture_start` | Temporal gesture started (`hold`, `tap`, `combo`) |
| `term.on.hold_progress` | Progress update during a key hold (`elapsed_ms`, `target_ms`, `ratio`) |
| `term.on.gesture_match` | Temporal gesture matched and triggered |
| `term.on.gesture_cancel` | Temporal gesture cancelled before threshold |
| `term.on.chord_pending` | Waiting for next key in a multi-key chord |
| `term.on.layer_change` | Active keybinding layer pushed, popped, or switched |

You can attach multiple handlers to any event by calling `term.on.<event>(fn)` (returns a hook `id`), or replace the single default handler with `term.on.<event> = fn`.

---

## Host Interceptors (`term.on.<interceptor>`)

Interceptors run **before** the terminal executes its built-in behavior, allowing Lua to inspect, swallow, rewrite, remap, or inject replies.

### Return Value Protocol

| Return value | Meaning |
| --- | --- |
| `nil` or `true` | Pass through unchanged to built-in handler |
| `false`, `"swallow"`, `"veto"`, `"stop"`, or `{ handled = true }` | Swallow the event (suppress built-in handling) |
| `string` | Rewrite text/payload/title/URL with the returned string |
| `{ body = "...", reply = "..." }` or `{ rewrite = "...", text = "...", reply = "..." }` | Rewrite the payload and/or write `reply` bytes back to the PTY |
| `{ remap = "ctrl+c" }` (`on.key` only) | Re-dispatch key event as a different key specification |

### Supported Interceptors

| Interceptor | Event fields | Common use cases |
| --- | --- | --- |
| `term.on.key` | `{ key, mods, sym, text, action, repeat_count, in_alt_screen, fg_proc }` | Per-app key remapping, custom modal editing, blocking `Ctrl+D` |
| `term.on.mouse` | `{ button, mods, col, row, px_x, px_y, clicks, kind }` | Custom region clicks, gutter interactions |
| `term.on.paste` | `{ text, bracketed, lines }` | Sanitize dangerous pastes, strip trailing newlines, rewrite URLs |
| `term.on.drop` | `{ paths, uris, text, col, row }` | Custom drag-and-drop formatting (e.g., quote paths for `oslo` or insert markdown) |
| `term.on.bell` | `{ kind, focused }` | Custom visual bell flash, toast, or conditional suppression |
| `term.on.notify` | `{ source, id, title, body, urgency, icon }` | Filter noisy notifications, forward to custom overlays |
| `term.on.open_url` | `{ url, col, row, button }` | Route URLs to custom handlers (e.g. open `file://` in `$EDITOR`, rewrite git remotes) |
| `term.on.title_format` | `{ title, cwd, fg_proc, in_alt_screen }` | Return formatted window title string |
| `term.on.spawn_env` | `{ env, argv, cwd }` | Inject or override environment variables for newly spawned shells |
| `term.on.grid_layout` | `{ width_px, height_px, cell_w, cell_h, cols, rows }` | Return custom `{ inset_cells, inset_px, col_delta, row_delta }` per resize |

```lua
-- Intercept paste to strip leading '$ ' prompt prefixes
term.on.paste(function(ev)
  if ev.text:match("^%$ ") then
    return ev.text:gsub("^%$ ", "")
  end
end)

-- Format window title dynamically
term.on.title_format(function(ev)
  local proc = ev.fg_proc or "shell"
  return string.format("[%s] %s", proc, ev.title)
end)
```

---

## Spatial VT Matchers (`term.on.osc`, `dcs`, `apc`, `csi`, `output`)

Up to **128** VT hooks can be registered to match incoming terminal escape sequences or text output in real time — including **spatial filters** (matching only when the cursor is at a specific row/column or inside/outside the alternate screen) and **Thompson NFA regex patterns**.

### Registration Forms

1. **Function registration with filter table**:
   ```lua
   local id = term.on.osc({
     code = 44400,             -- integer or codes = { 9, 777, 99 }
     row = 0,                  -- optional: only fire if cursor row == 0
     col = { 0, 40 },          -- optional: column or { min, max } range
     alt_screen = false,       -- optional: boolean filter
     fg_proc = "nvim",         -- optional: foreground process filter
     pattern = "^status=(.+)", -- optional: Thompson NFA regex on body
     priority = 10,            -- optional: higher runs first
     cooldown_ms = 100,        -- optional: rate-limit per hook
   }, function(ev)
     term.ui.overlays.status = {
       anchor = "top-right",
       text = ev.body,
     }
     return false -- swallow before native handler
   end)
   ```

2. **Map shorthands** for quick protocol dispatch:
   ```lua
   -- Match a specific OSC code
   term.osc[44900] = function(ev)
     term.ui.toast("Custom OSC 44900: " .. ev.body)
     return false
   end

   -- Match a DCS prefix
   term.dcs["@my-tool"] = function(ev)
     return { reply = "\x1bP@my-tool ok\x1b\\" }
   end

   -- Match an APC prefix
   term.apc["X"] = function(ev)
     term.state.last_apc = ev.body
   end
   ```

### Filter Fields

| Field | Applies to | Description |
| --- | --- | --- |
| `id` | All | Optional explicit string/integer ID for replacement or `term.off(id)` |
| `priority` | All | Execution order (higher priority runs earlier) |
| `code` / `codes` | `osc` | Single integer OSC code or list of OSC codes |
| `prefix` | `dcs`, `apc` | Literal prefix matched at the start of payload |
| `final` | `csi` | Final byte character (e.g. `"m"`, `"q"`, `"t"`) |
| `pattern` | All (`osc`, `dcs`, `apc`, `csi`, `output`) | Compiled Thompson NFA regular expression matched against `body` / output text |
| `row` | All | Exact row integer or `{ min_row, max_row }` (0-based viewport row) |
| `col` | All | Exact column integer or `{ min_col, max_col }` (0-based column) |
| `alt_screen` | All | `true` (alt screen only) or `false` (main screen only) |
| `fg_proc` | All | Foreground process name match |
| `cooldown_ms` | All | Minimum milliseconds between successive firings |

### Event Object Passed to VT Callbacks

Every `osc`, `dcs`, `apc`, `csi`, and `output` hook receives a rich spatial snapshot:

| Field | Type | Description |
| --- | --- | --- |
| `kind` | string | `"osc"`, `"dcs"`, `"apc"`, `"csi"`, or `"output"` |
| `code` | integer | Numeric OSC code (for `osc`) |
| `prefix` | string | Matched prefix (for `dcs`/`apc`) |
| `final_byte` | string | Final byte (for `csi`) |
| `raw` | string | Raw sequence payload |
| `body` | string | Payload after the OSC code/prefix separator |
| `terminator` | string | `"\x07"` (BEL) or `"\x1b\\"` (ST) |
| `col`, `row` | integer | 0-based viewport cursor column and row at arrival |
| `abs_row` | integer | Absolute scrollback + viewport row index |
| `in_alt_screen` | boolean | Whether alternate screen buffer is active |
| `line_text` | string | Trimmed text on the current cursor row |
| `cwd` | string | Current working directory |
| `title` | string | Current window title |
| `fg_proc` | string | Current foreground process name |
| `cell` | table | Cell under cursor: `{ cp, text, fg, bg, flags }` |

### Removing Hooks (`term.off`)

```lua
local hid = term.on.output({ pattern = "ERROR:" }, function(ev)
  term.ui.toast("Error on row " .. ev.row)
end)

-- Later:
term.off(hid)
```
