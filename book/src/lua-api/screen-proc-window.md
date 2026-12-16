# Screen, Process, Window, GPU & Utilities

Beyond watchers, hooks, and overlays, `term` exposes a full standard library to inspect the live terminal grid, query OS processes, control the Wayland window and OpenGL shaders, compute perceptual colors, and interact with the filesystem and subprocesses.

![Live Screen, Process, Window & GPU Introspection](images/lua-screen-proc.png)

## Screen Inspection & Injection (`term.screen.*`)

### Reading Screen State

| Function | Returns / Behavior |
| --- | --- |
| `term.screen.size()` | `{ cols, rows, width_px, height_px, cell_w, cell_h }` |
| `term.screen.cursor()` | `{ col, row, visible, shape }` |
| `term.screen.cell(col, row)` | `{ cp, text, fg, bg, flags, hyperlink_id }` |
| `term.screen.line(row)` | Trimmed string for viewport row `row` (negative indices read scrollback) |
| `term.screen.region(r1, c1, r2, c2)` | Text slice across the inclusive grid rectangle |
| `term.screen.text([opts])` | Full screen or scrollback text (`{ extent = "screen"|"all"|"selection"|"last_cmd_output", ansi = false }`) |
| `term.screen.selection()` | Currently selected text string (or `nil`) |
| `term.screen.hyperlink_at(col, row)` | Explicit OSC 8 URI at `(col, row)` (or `nil`) |
| `term.screen.url_at(col, row)` | Explicit OSC 8 or detected plain-text URL at `(col, row)` |
| `term.screen.word_at(col, row)` | Word token under `(col, row)` using `select_by_word_characters` |
| `term.screen.prompts()` | Array of recorded OSC 133 `CmdBlock` entries (`prompt_row`, `cmd_row`, `end_row`, `exit_code`, `cmdline`) |
| `term.screen.user_vars()` | Map of all OSC 1337 `SetUserVar` key/value pairs |
| `term.screen.modes()` | Table of active DEC/ANSI terminal modes (`alt_screen`, `bracketed_paste`, `mouse`, `sync_update`, etc.) |
| `term.screen.search(pattern, [opts])` | Returns matching `{ row, col, len, text }` spans across screen/scrollback |

### Mutating Screen & Sending Input

| Function | Behavior |
| --- | --- |
| `term.screen.set_selection(r1, c1, r2, c2)` | Programmatically select a grid range |
| `term.screen.clear_selection()` | Clear active selection |
| `term.screen.set_user_var(key, val)` | Set or update an OSC 1337 user variable (and fire `on.user_var`) |
| `term.screen.mark(slot, pattern, [opts])` | Highlight matching text in scrollback (`slot` `1..3`) |
| `term.screen.clear_marks([slot])` | Clear one or all highlight markers |
| `term.screen.scroll(delta)` | Scroll viewport by `delta` lines |
| `term.screen.scroll_to(row)` | Jump viewport to absolute line |
| `term.screen.scroll_to_prompt(delta)` | Jump `-1` (previous) or `+1` (next) OSC 133 prompt |
| `term.screen.clear([scrollback])` | Clear screen (and optionally scrollback) |
| `term.screen.reset()` | Perform terminal reset |
| `term.screen.write_pty(bytes)` | Write raw bytes directly to the child PTY |
| `term.screen.send_text(text)` | Send text to the PTY (respecting bracketed paste if requested) |
| `term.screen.send_key(spec)` | Synthesize a key press (e.g. `"ctrl+c"`, `"alt+enter"`) |
| `term.screen.inject_vt(bytes)` | Feed VT/OSC escape sequences directly into the terminal parser |

---

## Process Introspection (`term.proc.*`)

`term.proc` reads live Linux `/proc` metadata for the PTY foreground process group (`tcgetpgrp`) and child process tree:

| Function | Returns |
| --- | --- |
| `term.proc.shell()` | Login/root shell executable name (e.g. `"oslo"`, `"zsh"`, `"bash"`) |
| `term.proc.foreground()` | `{ pid, ppid, name, cmdline, cwd }` for the active foreground process |
| `term.proc.tree()` | Array of processes rooted at the PTY child |
| `term.proc.has_process(name)` | `true` if any process in the tree matches `name` |
| `term.proc.in_multiplexer()` | `true` if running inside `hexe`, `tmux`, `zellij`, or `screen` |
| `term.proc.is_ssh()` | `true` if an `ssh` / `mosh` client is active in the tree |
| `term.proc.cwd()` | Best-known CWD (prefers OSC 7, falls back to `/proc/<fg_pid>/cwd`) |
| `term.proc.environ([pid])` | Environment key/value map of the target process |
| `term.proc.memory_bytes([pid])` | Resident set size (RSS) in bytes |
| `term.proc.at_prompt()` | `true` if shell is idle at an OSC 133 prompt |

---

## Window Control (`term.win.*`)

| Function | Description |
| --- | --- |
| `term.win.title()` / `term.win.set_title(str)` | Get or set the window title |
| `term.win.cwd()` | Current window working directory |
| `term.win.focused()` | Boolean focus state |
| `term.win.fullscreen()` / `term.win.set_fullscreen(bool)` | Query or toggle Wayland fullscreen |
| `term.win.maximized()` / `term.win.set_maximized(bool)` | Query or toggle maximized state |
| `term.win.minimize()` | Request compositor minimization |
| `term.win.set_opacity(0..100)` | Update background opacity immediately |
| `term.win.set_blur(bool)` | Toggle background blur request |
| `term.win.set_tag(str)` | Set Wayland app-id / tag metadata |
| `term.win.set_icon(path)` | Set window icon |
| `term.win.grab_keyboard(bool)` | Request/release Wayland keyboard shortcuts inhibitor |
| `term.win.inhibit_idle(bool)` | Request/release Wayland idle inhibitor (`zwp_idle_inhibit_manager_v1`) |
| `term.win.geometry()` | `{ width_px, height_px, cols, rows }` |
| `term.win.dpi()` / `term.win.scale()` | Output DPI and fractional Wayland scale factor |
| `term.win.reload()` | Trigger full live config reload |
| `term.win.apply_theme(name_or_path)` | Load and apply a named or file-backed color theme |
| `term.win.close()` | Request clean window shutdown |

---

## GPU, Shaders & Media (`term.gpu.*`)

| Function | Description |
| --- | --- |
| `term.gpu.set_shader_uniform(name, val)` | Push a live `float` or `vec2/vec3/vec4` uniform to active post-process shaders |
| `term.gpu.set_shaders(list)` | Replace the active GLSL post-processing shader chain |
| `term.gpu.reload_shaders()` | Recompile active shader files from disk |
| `term.gpu.set_bg_image(path, [opts])` | Change or clear (`nil`) the background image and tint/fit mode |
| `term.gpu.set_logo(path, [opts])` | Change or clear (`nil`) the corner logo |
| `term.gpu.screenshot(path)` | Capture the current rendered framebuffer to a PNG file |

---

## Notifications & Clipboard

### `term.notify.*`

- `term.notify.send(msg)` or `term.notify.send({ id, title, body, icon, urgency, timeout_ms, on_click, buttons })` — sends a desktop notification via D-Bus (`org.freedesktop.Notifications`) with optional click and button callbacks.
- `term.notify.close(id)` — dismisses a previously sent notification by ID.

### `term.clipboard.*`

Live clipboard methods mounted on `term.clipboard`:

- `term.clipboard.get([loc])` — reads clipboard (`"clipboard"` or `"primary"`).
- `term.clipboard.set(text, [loc])` — writes text to clipboard or primary selection.
- `term.clipboard.clear([loc])` — clears the selection.

---

## Color Math (`term.color.*`)

Perceptual color helpers powered by OKLAB, sRGB, and WCAG 2.1 contrast math:

- `term.color.parse(spec)` — parses `#RGB`, `#RRGGBB`, `rgb:`, `oklch()`, `oklab()`, X11 names into `{ r, g, b, hex }`.
- `term.color.mix(c1, c2, t)` — perceptually blends two colors in OKLAB (`t` in `0..1`).
- `term.color.lighten(c, amount)` / `term.color.darken(c, amount)` — adjusts OKLAB lightness.
- `term.color.saturate(c, amount)` / `term.color.rotate(c, degrees)` — adjusts chroma or hue angle.
- `term.color.contrast(c1, c2)` — WCAG contrast ratio (`1.0 .. 21.0`).
- `term.color.readable_fg(bg, [light, dark])` — picks the highest-contrast foreground for `bg`.
- `term.color.is_dark(c)` — returns `true` when perceived luminance is below threshold.
- `term.color.with_alpha(c, a)` — formats `#RRGGBBAA`.
- `term.color.apply_wal(table)` — applies a pywal/lule JSON palette table atomically.

---

## Filesystem, Data Formats, Subprocesses & Extensibility

- **Filesystem (`term.fs.*`)**: `read(path)`, `write(path, data)`, `exists(path)`, `is_dir(path)`, `stat(path)`, `ls(dir)`, `glob(pattern)`, `expand(path)` (expands `~` and `$VARS`), `realpath(path)`, `basename(path)`, `dirname(path)`, `join(...)`.
- **Encoders/Decoders**: `term.json.decode(str)`, `term.json.encode(val)`, `term.toml.decode(str)`, `term.kv.decode(str)`.
- **Subprocesses**:
  - `term.spawn(argv, [opts], [on_exit])` — non-blocking async subprocess (up to **32** concurrent jobs; supports `cwd`, `env`, `stdin`, `on_stdout`, `on_stderr`, `on_exit(code, stdout, stderr)`).
  - `term.exec_sync(argv, [opts])` — short synchronous capture helper (use sparingly during startup).
- **Custom Registries**:
  - `term.actions[name] = fn` or `{ desc = "...", run = fn }` — bindable from any keybinding, gesture, or `term api action`.
  - `term.modes[name] = { ... }` — named modal keybinding layers.
  - `term.hints.sources[name] = { pattern = "...", action = fn }` — custom hint overlay extractors.
  - `term.open_actions[key] = { ... }` — custom URL / file open rules.
