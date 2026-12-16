# Runtime Model & Live Proxies

`term` embeds a persistent Lua 5.4 VM (via `luna`) that remains alive for the entire lifetime of the terminal process. Your `~/.config/term/init.lua` is not merely a static config file parsed once at startup — it registers live proxies, watchers, timers, spatial VT hooks, interceptors, context rules, custom actions, and UI overlays that react to terminal state in real time.

![Persistent Lua 5.4 Runtime & Live Proxy Architecture](images/lua-runtime-dashboard.png)

## Execution Lifecycle

1. **Startup evaluation (`init.lua` + plugins)**:
   - `term` initializes the Lua state and loads `init.lua` (from `$XDG_CONFIG_HOME/term/init.lua` or `~/.config/term/init.lua`) followed by any plugins discovered under `plugins/*.lua` and `conf.d/*.lua`.
   - During this initial phase, assigning fields on `term.*` (such as `term.font.size = 13`, `term.colors.bg = "#120c10"`, `term.window.padding = 30`) mutates the startup configuration tables directly.
2. **Transition to live mode (`enable_live_mode`)**:
   - Once `init.lua` and plugins finish executing, `term` extracts the initial `Config` struct and installs `__newindex` / `__index` metatables on live configuration sub-tables.
   - Any watchers that support initial evaluation (such as `term.watch.json` / `term.watch.file` with `run_on_start = true`) or startup hooks run with live proxies already active.
3. **Event loop integration**:
   - The main Wayland/KMS `poll()` loop multiplexes the PTY master fd, display fd, `signalfd`, `inotify` fd (watchers), `timerfd` (timers + hold/chord gestures + rule polling), remote IPC socket, live RPC socket, and async child pipes.
   - Whenever an event fires, the host invokes the corresponding Lua callback synchronously on the UI thread, collects all live mutations into a `HostTx` transaction, and commits them atomically before the next render frame.
4. **Live reload (`Ctrl+Shift+F5`, `term.win.reload()`, or `term @ load-config`)**:
   - Fires `term.on.before_reload`, tears down old watchers/timers/hooks/rules, re-evaluates `init.lua`, re-enables live proxies, applies deltas to the running window, and fires `term.on.reload`.

## Live Proxied Sub-Tables

After startup, mutating any field inside the following sub-tables immediately schedules a live update on the active `HostTx`:

| Sub-table | What updates live |
| --- | --- |
| `term.colors` | Foreground, background, cursor, cursor text, selection fg/bg, visual bell |
| `term.colors.palette` | 256-color palette entries (`term.colors.palette[0] = "#..."` through `[255]`) |
| `term.font` | Font family, size, fallback fonts, cell width/height adjustments, rendering flags |
| `term.cursor` | Shape (`block`, `beam`, `underline`), blink, opacity, trail, invert fg/bg |
| `term.window` | Padding, opacity, blur, title, progress bar, inactive alpha, confirm close |
| `term.scrollbar` | Visibility mode, width, colors, thumb radius |
| `term.logo` | Corner logo path, position, alpha, scale |
| `term.scrollback` | Scrollback capacity and scroll behavior |
| `term.bell` | Visual bell duration, audio bell, urgency hint |
| `term.layout` | Dynamic grid insets (`inset_cells`, `inset_px`, `col_delta`, `row_delta`, min/max bounds) |

### Atomic Batching with `term.batch`

Every individual live property assignment normally marks dirty flags on `HostTx`. When applying a theme or multi-property transition (for example, updating `bg`, `fg`, `cursor`, and all 16 ANSI colors together), wrap the updates in `term.batch(fn)` so they coalesce into a single `HostTx` commit, a single PTY/grid recalculation (if layout or font changed), and a single frame redraw:

```lua
local term = require("term")

local function apply_palette(colors)
  term.batch(function()
    term.colors.bg = colors.background
    term.colors.fg = colors.foreground
    term.colors.cursor = colors.cursor
    for i = 0, 15 do
      term.colors.palette[i] = colors["color" .. i]
    end
  end)
end
```

## Persistent State (`term.state`)

`term.state` is a Lua table preserved across callbacks and exposed to external tooling via `term api state` (`get`/`set`). Use it to share mutable flags between watchers, rules, keybindings, and overlays without polluting `_G`:

```lua
term.state.zen_mode = false

term.actions.toggle_zen = function()
  term.state.zen_mode = not term.state.zen_mode
  term.batch(function()
    term.layout.inset_cells = term.state.zen_mode
      and { top = 2, bottom = 2, left = 6, right = 6 }
      or  { top = 0, bottom = 0, left = 0, right = 0 }
    term.window.opacity = term.state.zen_mode and 100 or 92
  end)
end
```

Changing keys via `term.state` or the RPC `state` verb fires `term.on.state` listeners with `(key, new_value, old_value)`.

## API Namespace Map

| Namespace | Purpose | Reference |
| --- | --- | --- |
| `term.watch.*` | File, JSON/TOML/KV/Lua, directory, signal, command, and D-Bus watchers | [Watchers & Timers](watchers-and-timers.md) |
| `term.timer.*` | One-shot, repeating, and debounced timers | [Watchers & Timers](watchers-and-timers.md) |
| `term.on.*` / `term.off()` | Lifecycle hooks, host interceptors, and spatial VT matchers | [Hooks, Spatial VT Matchers & Interceptors](hooks-and-interceptors.md) |
| `term.osc` / `term.dcs` / `term.apc` | Map-style shorthands for VT sequence matchers | [Hooks, Spatial VT Matchers & Interceptors](hooks-and-interceptors.md) |
| `term.rules.*` / `term.layout` | Context-driven dynamic profiles and grid inset controls | [Context Rules & Dynamic Layout](rules-and-layout.md) |
| `term.ui.*` | Overlays, badges, inset bars, toasts, modals, inputs, choosers | [Overlays, Toasts, Modals & Choosers](ui-overlays.md) |
| `term.screen.*` | Grid inspection, marks, search, selection, PTY/VT injection | [Screen, Process, Window, GPU & Utilities](screen-proc-window.md) |
| `term.proc.*` | Foreground process, process tree, multiplexer/SSH/prompt checks | [Screen, Process, Window, GPU & Utilities](screen-proc-window.md) |
| `term.win.*` / `term.gpu.*` | Live window controls, shaders, uniforms, screenshots | [Screen, Process, Window, GPU & Utilities](screen-proc-window.md) |
| `term.color.*` / `term.fs.*` | OKLAB/WCAG color math, filesystem, JSON/TOML/KV parsers, async `spawn` | [Screen, Process, Window, GPU & Utilities](screen-proc-window.md) |
| `term.notify.*` / `term.clipboard.*` | Desktop notifications and live clipboard read/write | [Screen, Process, Window, GPU & Utilities](screen-proc-window.md) |
| `term.live.*` / `__stream` | Cross-process JSON RPC client & daemon bridge | [Cross-Process Live RPC](live-rpc.md) |

## Error Handling & Safety

- Lua callback errors are caught safely via `lua_pcall` and surfaced via stderr / log output (and optional error toast) without crashing the terminal or dropping your PTY session.
- Blocking I/O in callbacks stalls frame rendering; use `term.spawn()` for subprocesses and `term.watch.*` for external file changes rather than polling inside tight loops.
