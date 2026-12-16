# Watchers & Timers

`term` provides event-driven watchers backed by Linux `inotify`, `signalfd`, async child pipes, and D-Bus, alongside high-resolution timers backed by a single `timerfd`. Because everything feeds into the native `poll()` loop, idle watchers consume zero CPU.

![Animated Event-Driven Watchers & Timers Dashboard](images/lua-watchers-anim.webp)

## File & Format Watchers (`term.watch.*`)

Up to **128** active watches can be registered simultaneously. File watchers watch the parent directory as well as the target inode so atomic editor writes (`write temp -> rename`, as used by `wal`, `lule`, Neovim, and `nix` activation) are tracked reliably without losing the watch.

Every file watcher deduplicates consecutive identical contents using an **FNV-64** hash and defaults to a **30 ms debounce** (`debounce_ms = 30`) so rapid multi-write updates settle cleanly before your callback fires.

### Available Constructors

| Function | Parses file as | Callback signature |
| --- | --- | --- |
| `term.watch.file(path, [opts], fn)` | Raw UTF-8 string | `fn(content, info)` |
| `term.watch.json(path, [opts], fn)` | Decoded Lua table (`term.json.decode`) | `fn(data, info)` |
| `term.watch.toml(path, [opts], fn)` | Decoded Lua table (`term.toml.decode`) | `fn(data, info)` |
| `term.watch.kv(path, [opts], fn)` | `KEY=VALUE` pairs (`term.kv.decode`) | `fn(map, info)` |
| `term.watch.lines(path, [opts], fn)` | Array of lines (`{ line1, line2, ... }`) | `fn(lines, info)` |
| `term.watch.lua(path, [opts], fn)` | Evaluates Lua file, passes return value | `fn(result, info)` |
| `term.watch.source(path, [opts], fn)` | Auto-detects format by extension (`.json`, `.toml`, `.lua`, `.env`/`.kv`, or raw) | `fn(data, info)` |
| `term.watch.dir(path, [opts], fn)` | Directory change events (`create`, `modify`, `delete`, `move`) | `fn(event)` |

### Common Options (`opts`)

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `debounce_ms` | integer | `30` | Coalescing window in milliseconds |
| `immediate` / `run_on_start` | boolean | `true` (when file exists) | Invoke callback immediately upon registration |
| `dedupe` | boolean | `true` | Skip callback when FNV-64 content hash is unchanged |
| `missing_ok` | boolean | `true` | Keep watching parent directory if target does not exist yet |

### Example: Live Pywal / Lule Theme Sync

```lua
local term = require("term")

term.watch.json("~/.cache/lule/colors.json", { debounce_ms = 50 }, function(data)
  if not data or not data.colors then return end
  term.batch(function()
    if data.special then
      term.colors.bg = data.special.background
      term.colors.fg = data.special.foreground
      term.colors.cursor = data.special.cursor or data.special.foreground
    end
    for i = 0, 15 do
      local hex = data.colors["color" .. i]
      if hex then
        term.colors.palette[i] = hex
      end
    end
  end)
end)
```

You can also pass a pywal-formatted table directly to `term.color.apply_wal(data)` for a one-liner.

## System Watchers

### `term.watch.signal(sig, fn)`

Listen for POSIX signals (for example `"USR1"`, `"USR2"`, `"HUP"`):

```lua
term.watch.signal("USR1", function()
  term.win.reload()
end)
```

### `term.watch.command(cmd, opts, fn)`

Periodically or continuously run an external command and deliver stdout updates to Lua:

```lua
term.watch.command({ "git", "rev-parse", "--abbrev-ref", "HEAD" }, {
  interval_ms = 2000,
  dedupe = true,
}, function(stdout)
  term.state.git_branch = stdout:gsub("%s+$", "")
end)
```

### `term.watch.dbus(rule, fn)`

Subscribe to session D-Bus signals (such as `org.freedesktop.portal.Settings` `SettingChanged` for desktop light/dark color-scheme switching):

```lua
term.watch.dbus({
  interface = "org.freedesktop.portal.Settings",
  member = "SettingChanged",
}, function(ev)
  if ev.args and ev.args[2] == "color-scheme" then
    local prefer_dark = (ev.args[3] == 1)
    term.state.dark_mode = prefer_dark
  end
end)
```

## Watch Handle Control

Every `term.watch.*` constructor returns a handle table with methods:

- `handle.id` — numeric watch identifier.
- `handle:stop()` — unregister and release the watch.
- `handle:pause()` — temporarily ignore events without tearing down the `inotify` descriptor.
- `handle:resume()` — re-enable event delivery.
- `handle:trigger()` — force an immediate read and callback execution.

Global management helpers:

- `term.watch.stop(id)` — stop a watch by numeric id.
- `term.watch.list()` — return an array describing all active watches (`id`, `kind`, `path`, `paused`).

---

## Timers (`term.timer.*`)

Up to **128** active timers share a single Linux `timerfd` scheduled to the earliest next deadline.

### `term.timer.after(ms, fn)`

Run `fn` once after `ms` milliseconds. Returns a timer `id`.

```lua
term.timer.after(3000, function()
  term.ui.toast("Session ready", { timeout_ms = 1500 })
end)
```

### `term.timer.every(ms, fn)`

Run `fn` repeatedly every `ms` milliseconds until cancelled (or until `fn` explicitly returns `false`).

```lua
local clock_id = term.timer.every(1000, function()
  term.state.clock = os.date("%H:%M:%S")
end)
```

### `term.timer.debounce(ms, fn)`

Returns a wrapped function that delays calling `fn(...)` until `ms` milliseconds have elapsed since the most recent invocation:

```lua
local sync_layout = term.timer.debounce(100, function(cols, rows)
  term.state.last_grid = cols .. "x" .. rows
end)

term.on.resize = function(ev)
  sync_layout(ev.cols, ev.rows)
end
```

### `term.timer.cancel(id)`

Cancel any timer created by `term.timer.after` or `term.timer.every`.

```lua
term.timer.cancel(clock_id)
```
