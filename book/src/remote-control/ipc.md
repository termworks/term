# Remote Control IPC (`term @`)

`term @` provides a Kitty-style remote control interface over a Unix domain socket (and optionally in-band via DCS) so scripts, editors, and shells can query or drive a running `term` window.

![Animated Remote Control IPC Commands via term @](images/rc-ipc-anim.webp)

![Remote Control IPC Overview & JSON Inspection](images/rc-ipc-ls.png)

## Enabling Remote Control

Remote control is governed by `term.remote.allow` (config key `allow_remote_control`):

| Mode | Socket (`term @ --to`) | In-band DCS (`ESC P @term-cmd`) | Notes |
| --- | --- | --- | --- |
| `"no"` (default) | Disabled | Disabled | No remote control socket is opened |
| `"socket-only"` | Allowed | **Blocked** | Recommended when you only trust local socket clients |
| `"yes"` | Allowed | Allowed | Enables both socket and in-band PTY DCS commands |
| `"password"` | Requires password | Requires password | Constant-time password check against configured password |

Configure it in `~/.config/term/init.lua`:

```lua
term.remote.allow = "socket-only"
term.remote.listen_on = "unix:/tmp/my-term.sock"
-- Optional password when allow = "password":
-- term.remote.password = "secret"
```

Or on the CLI when launching `term`:

```bash
term --listen-on unix:/tmp/term.sock -o allow_remote_control=socket-only
```

When listening, `term` exports `TERM_LISTEN_ON` into the child shell's environment so `term @ <cmd>` works inside that shell without passing `--to`.

## Transport Limits & Security

- **Framing**: Newline-delimited UTF-8 JSON (`\n` terminated), maximum **256 KiB** per message.
- **Concurrency**: Up to **16** simultaneous socket clients; idle clients are reaped after **5 seconds**.
- **Authentication**: Password verification uses a constant-time byte comparison. Supply the password via `--password <pw>` or the `TERM_REMOTE_PASSWORD` environment variable.

## CLI Syntax

```bash
term @ [--to <unix:path>] [--password <pw>] [--match <expr>] <command> [args...]
```

## Supported Commands (16 Commands)

| Command | Arguments / Flags | Description |
| --- | --- | --- |
| `ls` | `[-m expr]` | Dump JSON metadata for matching windows/tabs (id, pid, title, cwd, cols, rows, focus, fg process, user vars) |
| `get-text` | `[--extent screen\|all\|selection\|last_cmd_output] [--ansi] [-m expr]` | Read terminal text from the matching window |
| `send-text` | `[--bracketed-paste] [--] <text>` | Write UTF-8 text (or stdin) to the PTY |
| `send-key` | `<key-spec>...` | Synthesize keystrokes (e.g. `ctrl+c`, `alt+enter`) |
| `set-colors` | `[--reset] <key=value>...` | Dynamically change fg, bg, cursor, selection, or `color0..color255` |
| `set-font-size` | `<size \| +delta \| -delta \| 0>` | Change font size (`0` resets to configured default) |
| `set-background-opacity` | `<0.0..1.0 \| 0..100>` | Adjust live window background opacity |
| `set-window-title` | `<title>` | Override the window title |
| `load-config` | `[path]` | Live-reload `init.lua` (or a specified Lua config file) |
| `create-marker` | `<text\|regex> <slot 1..3> <pattern>` | Highlight matching text across screen and scrollback |
| `remove-marker` | `[slot]` | Remove active highlight markers |
| `launch` | `[--cwd path] [--title str] [--] <cmd...>` | Spawn a new command / window |
| `new-tab` | `[--cwd path] [--title str] [--] <cmd...>` | Open a new tab when tab bar is enabled |
| `focus-tab` | `[-m expr]` | Focus a tab matching the expression |
| `close-window` | `[-m expr]` | Close matching window(s) |
| `screenshot` | `<out.png>` | Capture the live GPU or SHM framebuffer of the matching window directly to a PNG file |

## Examples

```bash
# Inspect live terminal state as JSON
term @ ls

# Capture the output of the last shell command (requires OSC 133)
term @ get-text --extent last_cmd_output

# Bump font size by 2pt on the window running nvim
term @ set-font-size -m 'cmdline:nvim' +2

# Highlight all ERROR lines in marker slot 1
term @ create-marker regex 1 'ERROR:.*'

# Send Ctrl+C followed by a rebuild command
term @ send-key ctrl+c
term @ send-text 'oslo make test\n'

# Trigger live config reload
term @ load-config

# Capture a live GPU/SHM PNG screenshot of the window
term @ screenshot /tmp/term.png

# Multi-window daemon IPC (when running `term --daemon` or `--single-instance`)
term @ new-window --cwd /tmp --title "build"
term @ ls
term @ focus-window --match "title:build"
term @ send-text --match "id:2" 'echo hello\n'
term @ get-text --match "id:2" --extent screen
term @ close-window --match "id:2"
```

### Subpixel LCD Text Configuration

For crisp horizontal subpixel antialiasing on non-HiDPI RGB or BGR LCD displays, set `term.font.subpixel` in `init.lua` (alias of `term.font.antialias`):

```lua
local term = require("term")
term.font.subpixel = "rgb"   -- "none" | "rgb" | "bgr"
```
