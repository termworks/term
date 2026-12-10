# Cross-Process Live RPC (`term api`)

In addition to Kitty-compatible remote control (`term @`), `term` exposes a structured **Live Lua RPC** socket so external tools, scripts, status bars, and sibling Lua programs (such as `oslo` or `hexe`) can inspect and control running `term` instances programmatically.

## Transport & Discovery

- **Socket path**: `$XDG_RUNTIME_DIR/term/<pid>.sock`
  - Created with `0600` permissions.
  - Every incoming connection is authenticated via Linux `SO_PEERCRED` — connections from a different UID are rejected immediately.
- **Discovery descriptor**: `$XDG_RUNTIME_DIR/term/term.tool`
  - Lists active socket metadata so sibling tools and clients can discover running instances without hardcoding PIDs.
- **Wire framing**: 4-byte **big-endian** unsigned length prefix followed by a UTF-8 JSON payload (maximum **1 MiB** per frame).

```text
+--------------------+----------------------------------+
| uint32_be length   | UTF-8 JSON request or response   |
+--------------------+----------------------------------+
```

## CLI Usage (`term api` / `term lua-api`)

Invoke any server verb directly from the command line:

```bash
# List available verbs
term api verbs

# Query running window info
term api info

# Change title
term api title "build-server"

# Send text to the PTY
term api send_text "ls -la\n"

# Read or write shared Lua state
term api state '{"op":"get","key":"zen_mode"}'
term api state '{"op":"set","key":"zen_mode","value":true}'

# Trigger a custom Lua action defined on term.actions
term api action toggle_zen

# Reload init.lua
term api reload
```

Target a specific instance with `--sock <path>` or `--pid <pid>` when multiple `term` windows are open.

## Server Verbs (17 Built-in Verbs)

| Verb | Arguments | Description |
| --- | --- | --- |
| `verbs` | — | Returns the list of supported RPC verbs |
| `client` | — | Returns client protocol/stub metadata |
| `version` | — | Returns `term` version string |
| `info` | — | Window geometry, grid size, PID, CWD, title, focus, alt-screen, fg process |
| `colors` | `{ set?, get? }` | Inspect or update live foreground, background, cursor, and 256-color palette |
| `layout` | `{ inset_cells?, inset_px?, col_delta?, row_delta? }` | Query or update live `term.layout` insets |
| `title` | `string` or `{ title }` | Query or set the window title |
| `text` | `{ extent?, ansi? }` | Read visible screen, scrollback, selection, or last command output |
| `send_text` | `string` or `{ text }` | Write text to the child PTY |
| `user_var` | `{ name, value? }` | Read or set OSC 1337 user variables |
| `notify` | `{ title, body?, urgency?, timeout_ms? }` | Emit a desktop notification or in-window toast |
| `state` | `{ op, key, value? }` | Read or mutate `term.state` (fires `term.on.state`) |
| `action` | `string` or `{ name, args? }` | Invoke any built-in or Lua `term.actions[name]` action |
| `reload` | — | Live-reload `init.lua` |
| `keys` | — | List active keybindings, gestures, and layers |
| `layer` | `{ name?, op? }` | Inspect, push, pop, or switch the active keybinding layer |
| `send_key` | `string` or `{ key }` | Synthesize a keybinding or key press |

## Calling from Lua (`term.live` & `__stream`)

Inside `term` Lua scripts — or from another Lua host using the generated client stub (`term lua-api` exports the 14 core client verbs) — you can talk to any running `term` socket directly:

```lua
local term = require("term")

-- Introspect local socket path and available verbs
local path = term.live.sock_path()
local verbs = term.live.verbs()

-- Connect to a sibling term instance over Unix stream socket
local peer = term.live.client(other_sock_path)
local info = peer.info()
peer.notify({ title = "Peer", body = "Connected from " .. term.win.title() })
peer.action("toggle_zen")
```

For low-level custom Unix stream protocols (such as talking to `hexe`, `hyprland`, or a local daemon), `term` also provides the global `__stream.connect(path)` primitive used internally by `term.live.client`.
