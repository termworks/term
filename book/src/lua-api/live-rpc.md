# Cross-Process Live RPC (`term api` / `term lua-api`)

In addition to Kitty-compatible remote control (`term @`), `term` exposes a structured **Live Lua RPC** socket so external tools, scripts, status bars, and sibling Lua programs (`oslo`, `hexe`, `magi`, `trek`, `knot`) can inspect and control running `term` instances programmatically.

![Animated Cross-Process Live Lua RPC Calls](images/lua-live-rpc-anim.webp)

## Transport & Discovery

- **Socket path**: `$XDG_RUNTIME_DIR/term/<pid>.sock` (fallback `/tmp/term-<uid>/<pid>.sock`).
  - Directory mode is `0700`; socket mode is `0600`; path length is verified `< 108` bytes before bind/connect.
  - Every incoming connection is authenticated fail-closed via Linux `SO_PEERCRED` (same UID required).
  - Child PTYs inherit `TERM_LIVE_SOCK=<sock_path>`.
- **Wire framing**: 4-byte **big-endian** unsigned length prefix followed by a UTF-8 JSON payload (`64 KiB` max request, `4 MiB` max response, `8` max concurrent clients, `30 s` idle timeout).

```text
+--------------------+----------------------------------+
| uint32_be length   | UTF-8 JSON request or response   |
+--------------------+----------------------------------+
```

## CLI Usage (`term api` / `term lua-api`)

```bash
# Emit the plain-Lua sibling client library
term lua-api
term lua-api --path
term lua-api --verbs

# Query running window info or session metadata
term api verbs
term api session
term api info
term api title "build-server"
term api reload
```

Target a specific instance with `--sock <path>` or `--to <path>` when multiple `term` windows are open.

## Server Verbs

| Verb | Arguments | Description |
| --- | --- | --- |
| `verbs` | — | Returns the list of permitted RPC verbs |
| `client` | — | Returns the plain-Lua client library source |
| `version` | — | Returns `term` version string |
| `session` | — | Returns `{ id, pid, title, cwd, socket }` |
| `info` | — | Window geometry, grid size, PID, CWD, title, focus, alt-screen, fg process |
| `colors` | `{ ... }` | Inspect or update live colors and opacity |
| `layout` | `{ inset_cells?, inset_px?, col_delta?, row_delta? }` | Query or update live `term.layout` insets |
| `title` | `string?` | Query or set the window title |
| `text` | `extent?` | Read visible screen, scrollback, or selection text |
| `user_var` | `key, value` | Set OSC 1337 user variable |
| `notify` | `message` | Show in-window toast |
| `state` | `key, value?` | Read or mutate `term.state` (fires `term.on.state`) |
| `reload` | — | Live-reload `init.lua` |
| `keys` | — | Inspect gesture/layer state |
| `layer` | `name?` | Inspect, push, or pop active keybinding layer |
| `send_text` | `text` | Write text to child PTY (requires `term.live.allow_input = true`) |
| `send_key` | `spec, phase?` | Synthesize key press (requires `term.live.allow_input = true`) |
| `action` | `name, arg?` | Run action (requires `term.live.allow_input = true`) |

## Calling from Lua (`term.live` & `term.stream`)

```lua
local src  = io.popen("term lua-api"):read("a")
local term_client = load(src)(oslo.stream) -- or term.stream / hexe.stream
local peer = term_client.connect()
print(peer.session().title, peer.info().cols)
peer:close()
```

Inside `term`'s own Lua VM:
- `term.live.serve()`, `term.live.stop()`, `term.live.serving()`, `term.live.path()`, `term.live.verbs()`, `term.live.client()`
- `term.live.auto_serve` (default `true`), `term.live.allow_input` (default `false`)
- `term.stream.connect(path, timeout_ms)` / `term.stream.path(tool, session)` (also mounted on `_G.__stream`)

For the full multi-tool wire specification, security contract, `magi` transport adapter, per-tool verb references (`oslo`, `hexe`, `term`, `magi`, `trek`, `knot`), and cross-tool Lua recipes, see [Cross-Tool Lua Socket & IPC Guide](cross-tool-ipc.md).
