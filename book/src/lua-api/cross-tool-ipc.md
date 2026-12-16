# Cross-Tool Lua Socket & IPC Guide (`oslo`, `hexe`, `term`, `magi`, `trek`, `knot`)

Every tool in the family (`oslo`, `hexe`, `term`, `magi`, `trek`, `knot`) speaks the same local Unix domain socket protocol, uses the same runtime directory convention (`$XDG_RUNTIME_DIR/<tool>/`), enforces the same security and resource bounds, and ships a self-contained plain-Lua client library.

Any tool with an embedded Lua VM can load another tool's client library with `load(src)(transport)` and call its live verbs directly — no C bindings, no external JSON libraries, and no shelling out per call.

![Unified Cross-Tool Lua Socket Bus](images/lua-cross-tool-ipc.png)

---

## 1. Architecture Overview

```text
Caller Lua VM            Plain-Lua Client Stub      Host Stream Primitive       Target Tool Unix Socket
(term/oslo/hexe/magi)    (load(src)(stream))        (<tool>.stream)             ($XDG_RUNTIME_DIR/<tool>/*.sock)
      |                          |                           |                             |
      | peer = sibling.connect() |                           |                             |
      |------------------------->|                           |                             |
      |                          |-- discover socket         |                             |
      |                          |   ($ENV -> name -> ls)    |                             |
      |                          |-- self-socket guard       |                             |
      |                          |   (refuse __self_socket)  |                             |
      |                          |                           |                             |
      |                          | transport.connect(path)   |                             |
      |                          |-------------------------->| connect(AF_UNIX, STREAM)    |
      |                          |                           |---------------------------->|
      |                          |                           |                             |-- SO_PEERCRED
      |                          |                           |                             |   fail-closed
      |                          |                           |                             |   (uid == getuid())
      | res = peer.info()        |                           |                             |
      |------------------------->|                           |                             |
      |                          |-- JSON encode             |                             |
      |                          |   {"call":"info",...}     |                             |
      |                          |   + 4B BE length prefix   |                             |
      |                          | h:send(frame)             |                             |
      |                          |-------------------------->| raw 8-bit bytes             |
      |                          |                           |---------------------------->|
      |                          |                           |                             |-- cap <= 64 KiB
      |                          |                           |                             |-- dispatch verb
      |                          |                           | 4B BE + {"ok":true,...}     |
      |                          | h:recv() (loop exact,     |<----------------------------|
      |                          |          cap <= 4 MiB)    |                             |
      |                          |<--------------------------|                             |
      | table.unpack(result,1,n) |                           |                             |
      |<-------------------------|                           |                             |
```

### Layer Responsibilities

| Layer | Where It Lives | Responsibility |
| --- | --- | --- |
| **Socket primitive** (`<tool>.stream` / `_G.__stream`) | Host binary (FOL / Rust / Zig) | Opens `AF_UNIX` stream socket, enforces `< 108` byte path limit and deadlines, sends/receives raw 8-bit binary strings |
| **Framing + JSON + discovery + verbs** | Plain-Lua client stub (`<tool> lua-api`) | Zero dependencies (`no require`), runs unmodified in `luna`, `ziglua`, PUC Lua 5.4, or LuaJIT |
| **Control socket server** | Target tool's event loop / server thread | Creates `0700` dir + `0600` socket, authenticates `SO_PEERCRED` fail-closed, dispatches an explicit verb surface |

---

## 2. Unified Directory Layout & Discovery

All six tools use **`$XDG_RUNTIME_DIR/<tool>/`**, falling back to **`/tmp/<tool>-<uid>/`** when `$XDG_RUNTIME_DIR` is unset.

| Tool | Socket Path | Fallback Path | Inherited Env Var |
| --- | --- | --- | --- |
| **oslo** | `$XDG_RUNTIME_DIR/oslo/<session>.sock` | `/tmp/oslo-<uid>/<session>.sock` | `OSLO_SOCK` |
| **hexe** | `$XDG_RUNTIME_DIR/hexe/api@<session>.sock` | `/tmp/hexe-<uid>/api@<session>.sock` | `HEXE_API_SOCKET`, `HEXE_PANE_API_SOCKET` |
| **term** | `$XDG_RUNTIME_DIR/term/<pid>.sock` | `/tmp/term-<uid>/<pid>.sock` | `TERM_LIVE_SOCK` |
| **magi** | `$XDG_RUNTIME_DIR/magi/api@<session>.sock` | `/tmp/magi-<uid>/api@<session>.sock` | `MAGI_API_SOCKET`, `MAGI_SESSION_API_SOCKET` |
| **trek** | `$XDG_RUNTIME_DIR/trek/<pid>.sock` | `/tmp/trek-<uid>/<pid>.sock` | `TREK_SOCK` |
| **knot** | `$XDG_RUNTIME_DIR/knot/knot.sock` | `/tmp/knot-<uid>/knot.sock` | `KNOT_SOCKET` |

> **Note:** Named instances in `hexe` and `magi` append a subdirectory when `HEXE_INSTANCE` or `MAGI_INSTANCE` is set (for example, `$XDG_RUNTIME_DIR/hexe/<instance>/api@<session>.sock`).

### Discovery Precedence (`connect(where)`)

1. **Explicit path table**: `connect({ path = "/run/user/1000/term/1234.sock", timeout_ms = 2000 })`
2. **Explicit session / PID / name**: `connect("1234")` resolves to `$XDG_RUNTIME_DIR/<tool>/1234.sock` (or `api@name.sock` for `hexe`/`magi`)
3. **Inherited environment variable**: `$OSLO_SOCK`, `$TERM_LIVE_SOCK`, `$HEXE_API_SOCKET`, `$MAGI_API_SOCKET`, `$TREK_SOCK`, `$KNOT_SOCKET` — a child process started inside a tool automatically targets its parent instance
4. **Newest live socket scan**: lists `<tool_dir>/*.sock` via the host's `fs.ls(dir)` (falling back to `pcall(io.popen, ...)` only in unsandboxed standalone Lua), sorts newest-first by `mtime`, and attempts `connect()` in order. Attempting `connect()` is the race-free staleness check — dead socket files left by killed processes are skipped automatically and swept on the next server bind.

---

## 3. Security & Hardening Contract

Every server and client in the family enforces the following invariants:

| Control | Standard |
| --- | --- |
| **Directory permissions** | `0700` (owner-only traversal, regardless of `umask`) |
| **Socket file permissions** | `0600` (owner read/write only) |
| **Kernel peer auth** | `SO_PEERCRED` **fail-closed** (`getsockopt` error or `peer.uid != getuid()` closes the fd immediately) |
| **Unix path length** | Checked `< 108` bytes before `bind()` / `connect()` (prevents silent `sockaddr_un.sun_path` truncation) |
| **Max concurrent clients** | `8` (excess connections refused immediately rather than queued) |
| **Max incoming request** | `64 KiB` (refused and connection dropped before allocating) |
| **Max response / client frame** | `4 MiB` (checked on the 4-byte header before reading the body on the client side) |
| **Idle connection timeout** | `30 s` (unsubscribed idle clients reaped automatically; `hexe` uses `5 s` per single-request connection) |
| **JSON encode depth cap** | `24` levels (prevents cyclic-table stack overflow) |
| **UID resolution** | `host_uid()` reads `_G.<host>.uid` (from kernel `getuid()`), falling back to `$UID` only outside a sibling host |
| **Self-socket deadlock guard** | Single-threaded hosts publish `_G.<tool>.__self_socket`; clients refuse to connect to their own socket instead of deadlocking |
| **No arbitrary RCE** | Surfaces expose inspect/query/safe-control verbs only; `term` additionally gates `send_text`, `send_key`, and `action` behind `term.live.allow_input = true` (off by default) |

---

## 4. Wire Protocol Specification

Every message in both directions is a **4-byte unsigned big-endian length prefix** followed by that exact number of **UTF-8 JSON bytes**:

```text
+-----+-----+-----+-----+----------------------------------+
| b0  | b1  | b2  | b3  | UTF-8 JSON body (N bytes)        |
+-----+-----+-----+-----+----------------------------------+
  N = (b0 << 24) | (b1 << 16) | (b2 << 8) | b3
```

> **Important:** Because any message of length `>= 128` bytes has a byte `>= 0x80` in its 4-byte header (which is invalid UTF-8), host `stream:send` and `stream:recv` must be **8-bit binary-clean** (raw byte buffers, never UTF-8 validated).

### Request Shape

```json
{"call": "info", "args": []}
```

```json
{"call": "env.set", "args": ["MY_VAR", "hello"]}
```

*Note: `knot` and `term` also accept legacy single-argument `{"call":"peer","arg":"node1"}` alongside the standard `"args": [...]` array.*

### Success Reply Shape

```json
{"ok": true, "n": 1, "result": [{"pid": 1234, "cols": 120, "rows": 40}]}
```

- `result` is **always a JSON array** of Lua return values.
- `n` is the exact return count so trailing `nil`s survive `table.unpack(reply.result, 1, reply.n)`.
- `magi` may also include `"family": 1`; clients ignore unknown fields unless `family` is newer than supported.

### Error Reply Shape

```json
{"ok": false, "error": "no such call: bogus"}
```

An unknown verb or invalid argument returns an error reply without dropping the socket — the client returns `nil, err` cleanly and the persistent connection remains usable.

### Server-Push Event Frame (`trek`)

```json
{"event": "root", "sub": 1, "args": ["/home/user/project"]}
```

Distinguished from replies by carrying `"event"` instead of `"ok"`. If an event arrives while a `Session:call()` is waiting for a reply, the client parks it in `self.queued` and delivers it only when the caller invokes `session:poll()` — preventing reentrant callbacks mid-call.

---

## 5. Host Transport Contract & Compatibility Matrix

### Standard Raw Stream Transport (`oslo`, `hexe`, `term`)

```lua
local handle, err = transport.connect(path, timeout_ms)
local n, err      = handle:send(bytes)       -- raw 8-bit string; returns byte count (truthy) or nil, err
local chunk, err  = handle:recv(max_bytes)   -- returns non-empty bytes, "" on clean EOF, or nil, err on error/timeout
handle:close()                               -- idempotent
local p           = transport.path(tool, id) -- optional path helper
```

Host globals inspected automatically by every client stub:

```lua
local HOSTS = { "oslo", "hexe", "term", "magi", "trek", "knot" }
```

When a host embeds Lua, it exposes:
- `_G.<tool>.stream` (and `_G.__stream`) — the transport table
- `_G.<tool>.uid` — integer real UID (`getuid()`)
- `_G.<tool>.fs.ls(dir)` — returns `{ { name = "...", size = N, mtime = N, is_dir = bool, type = "..." }, ... }`
- `_G.<tool>.fs.read(path)` — returns raw file contents or `nil`
- `_G.<tool>.__self_socket` — own listening socket path (when serving on the main loop)

### Tool-to-Tool Compatibility Matrix

| Caller Host \ Target Server | `oslo` | `hexe` | `term` | `trek` | `knot` | `magi` |
| --- | :---: | :---: | :---: | :---: | :---: | :---: |
| **`oslo`** (`oslo.stream`) | Direct | Direct | Direct | Direct | Direct | Adapter* |
| **`term`** (`term.stream`) | Direct | Direct | Direct | Direct | Direct | Adapter* |
| **`hexe`** (`hexe.stream`) | Direct | Direct | Direct | Direct | Direct | Adapter* |
| **`magi`** (`magi.stream`) | Direct | Direct | Direct | Direct | Direct | Direct |
| **Standalone Lua** (any stream impl) | Direct | Direct | Direct | Direct | Direct | Adapter* |

**Why `magi` uses an adapter (`*`):** `magi`'s `magi.lua` delegates framing and JSON encoding to `handle:call(request_table, { deadline_ms = ms })` (implemented in Rust by `magi.stream` so `magi` can inject private `<socket>.key` auth tokens without exposing them to Lua). `magi.stream` exposes **both** `handle:call(...)` and raw `handle:send`/`recv`, so `magi` can call every sibling directly.

To load `magi.lua` from `oslo`, `hexe`, or `term` (which provide `send`/`recv`), wrap their stream with this small adapter:

```lua
local function wrap_for_magi(raw_stream, json_encode, json_decode)
  return {
    connect = function(path, timeout_ms)
      local h, err = raw_stream.connect(path, timeout_ms)
      if not h then return nil, err end
      return {
        close = function() return h:close() end,
        call = function(_, body)
          local payload = json_encode(body)
          local n = #payload
          local hdr = string.char(
            math.floor(n / 16777216) % 256,
            math.floor(n / 65536) % 256,
            math.floor(n / 256) % 256,
            n % 256
          )
          local ok, werr = h:send(hdr .. payload)
          if not ok then return nil, werr end
          local function exact(want)
            local buf, got = {}, 0
            while got < want do
              local c, rerr = h:recv(want - got)
              if not c then return nil, rerr end
              if #c == 0 then return nil, "closed" end
              buf[#buf + 1] = c; got = got + #c
            end
            return table.concat(buf)
          end
          local rh, herr = exact(4)
          if not rh then return nil, herr end
          local rlen = rh:byte(1)*16777216 + rh:byte(2)*65536 + rh:byte(3)*256 + rh:byte(4)
          if rlen > 4 * 1024 * 1024 then return nil, "frame exceeds 4 MiB" end
          local rb, berr = exact(rlen)
          if not rb then return nil, berr end
          return json_decode(rb)
        end,
      }
    end,
  }
end

-- Example inside term:
local magi_src = term.fs.read("~/.config/lua-clients/magi.lua")
local magi = assert(load(magi_src))(wrap_for_magi(term.stream, term.json.encode, term.json.decode))
local agent = assert(magi.connect())
print(agent.cwd())
```

---

## 6. Three Ways to Load a Sibling's Client Library

### Method A: From the Sibling's CLI (Scripts & Unsandboxed Hosts)

```lua
-- Inside oslo (uses oslo.run, no shell)
local r = oslo.run({ "term", "lua-api", capture = true })
local term_client = assert(load(r.out))(oslo.stream)

-- Inside standard Lua / hosts with io.popen
local src = assert(io.popen("term lua-api")):read("a")
local term_client = assert(load(src))(my_transport)
```

### Method B: Cached on Disk (Fast Startup in `init.lua`)

Export each client stub once into your config directory:

```bash
mkdir -p ~/.config/lua-clients
oslo lua-api > ~/.config/lua-clients/oslo.lua
hexe lua-api > ~/.config/lua-clients/hexe.lua
term lua-api > ~/.config/lua-clients/term.lua
magi lua-api > ~/.config/lua-clients/magi.lua
trek --lua-api > ~/.config/lua-clients/trek.lua
knot lua-api > ~/.config/lua-clients/knot.lua
```

Load with zero process spawning:

```lua
-- Inside term's init.lua
local oslo_c = assert(load(term.fs.read("~/.config/lua-clients/oslo.lua")))(term.stream)
local hexe_c = assert(load(term.fs.read("~/.config/lua-clients/hexe.lua")))(term.stream)
```

### Method C: Bootstrapping from a Live Socket (`client` Verb)

Because the wire framing is identical across every tool, you can use **any** sibling client stub you already have to connect to a different tool's socket and fetch *its* exact client source via `call("client")`:

```lua
-- Inside term, using term's built-in stub to bootstrap trek's stub with zero files or popen:
local self_mod = assert(load(term.live.client()))(term.stream)
local raw_trek = assert(self_mod.connect({ path = "/run/user/1000/trek/12345.sock" }))
local trek_src = assert(raw_trek:call("client"))
raw_trek:close()

local trek = assert(load(trek_src))(term.stream)
local t = assert(trek.connect())
print(t.cwd(), t.selection())
```

---

## 7. Complete Per-Tool Reference

### 7.1 `oslo` (Shell)

- **Start serving:** Opt-in (does not bind by default). Add `oslo.live.serve()` in `~/.config/oslo/init.lua`:
  ```lua
  oslo.live.serve() -- binds $XDG_RUNTIME_DIR/oslo/<session>.sock and exports $OSLO_SOCK
  ```
- **Local control:** `oslo.live.serve()`, `oslo.live.stop()`, `oslo.live.serving()`, `oslo.live.path()`, `oslo.live.verbs()`, `oslo.live.client()`
- **CLI:** `oslo lua-api`, `oslo lua-api --path [SESSION]`, `oslo lua-api --verbs`
- **Verbs:**
  - `sh.cwd()` — current working directory
  - `sh.session()` — session id string
  - `sh.verbs()` — list of `{ name, about }` records
  - `sh.client()` — plain-Lua client library source
  - `sh.env.get(name)` — variable value or `nil` (falls back to last-prompt snapshot while a foreground command is running)
  - `sh.env.all()` — table of all exported variables
  - `sh.env.set(name, value)` — exports variable in the live shell
  - `sh.macros.get(name)` — stored macro body or `nil`
  - `sh.notify(line)` — logs a note to the shell's message log
  - `sh.cd(dir)` — queues a directory change applied at the shell's next safe point

### 7.2 `hexe` (Terminal Multiplexer)

- **Start serving:** Automatic when a `hexe` session attaches (`$XDG_RUNTIME_DIR/hexe/api@<session>.sock`). Panes also receive a scoped `$HEXE_PANE_API_SOCKET` door.
- **CLI:** `hexe lua-api`, `hexe api <verb> ...`
- **Connection modes:**
  - `hexe.connect()` — session-wide socket (`$HEXE_API_SOCKET`, session name, or newest `api@*.sock`)
  - `hexe.connect_pane()` — pane-scoped socket (`$HEXE_PANE_API_SOCKET`, narrowed server-side to that pane)
- **Surface verbs:**
  - `mux.panes()`, `mux.pane(id)`, `mux.tabs()`, `mux.session()`, `mux.ui()`, `mux.count()`, `mux.verbs()`
  - `mux.screen_text(...)`, `mux.line(...)`
  - `mux.send(...)`, `mux.keys(...)`, `mux.focus(...)`
  - `mux.notify(...)`, `mux.popup(...)`, `mux.capture(...)`, `mux.draw(...)`, `mux.undraw(...)`
  - Plus `mux:call("client")`, `mux:call("floats")`, `mux:call("splits")`, etc.

### 7.3 `term` (GPU Terminal Emulator)

- **Start serving:** Automatic on startup (`term.live.auto_serve = true` by default; set `term.live.auto_serve = false` in `init.lua` to make it opt-in). Exports `TERM_LIVE_SOCK` into every child PTY.
- **Input gate:** Remote `send_text`, `send_key`, and `action` are disabled by default (`term.live.allow_input = false`). Opt in explicitly in `~/.config/term/init.lua`:
  ```lua
  term.live.allow_input = true
  ```
- **Local control:** `term.live.serve([path])`, `term.live.stop()`, `term.live.serving()`, `term.live.path()`, `term.live.verbs()`, `term.live.client()`
- **CLI:**
  - `term lua-api` — prints the plain-Lua client stub
  - `term lua-api --path [PID]` — prints live socket path or runtime directory
  - `term lua-api --verbs` — lists all verbs
  - `term api [--sock PATH] <verb> [args...]` — invokes a verb from the shell
- **Verbs:** See [Cross-Process Live RPC (`term api`)](live-rpc.md) for the complete verb table.

### 7.4 `magi` (Coding Agent)

- **Start serving:** Automatic when `magi` / `balthasar` runs a session (`$XDG_RUNTIME_DIR/magi/api@<session>.sock`). Exports `MAGI_API_SOCKET`.
- **CLI:** `magi lua-api`
- **Surface verbs (read-only by design):**
  - `agent.sessions()`, `agent.session()`, `agent.verbs()`
  - `agent.status()`, `agent.transcript()`, `agent.cwd()`, `agent.models()`
- **Allowed sibling directories:** `magi.stream` permits dialing sockets under `magi`, `casper`, `melchior`, `memory`, `balthasar`, `hexe`, `oslo`, `term`, `trek`, and `knot`.

### 7.5 `trek` (File Browser / Explorer)

- **Start serving:** Opt-in via `trek --serve` (`$XDG_RUNTIME_DIR/trek/<pid>.sock`).
- **CLI:** `trek --lua-api`
- **Verbs:**
  - `t.cwd()`, `t.selection()` (string or `nil`), `t.tabs()`, `t.session()` (`{ id, root, tab, socket }`), `t.verbs()`, `t.client()`
- **Live event subscriptions:**
  ```lua
  local sub_id = assert(t:subscribe("selection", function(path)
    print("cursor moved to:", path)
  end))
  -- later, inside your loop or timer:
  t:poll()
  t:unsubscribe(sub_id)
  ```
- **Built-in `oslo` integration:** When `trek` runs inside a serving `oslo` (`$OSLO_SOCK` set), re-rooting in explorer mode automatically sends `{"call":"cd","args":[path]}` to `oslo`.

### 7.6 `knot` (Mesh / Tunnel Daemon)

- **Start serving:** `knot daemon` (`$XDG_RUNTIME_DIR/knot/knot.sock`).
- **CLI:** `knot lua-api`
- **Verbs:**
  - `k.verbs()`, `k.client()`, `k.session()`, `k.status()`, `k.id()`
  - `k.peers()`, `k.peer(name)`
  - `k.routes()`, `k.tunnels()`, `k.tools()`
  - `k:call("admin.punch", ...)`, `k:call("fleet.exec", ...)`

---

## 8. Practical Cross-Tool Recipes

### Recipe 1: `oslo` Showing a Toast in Its Parent `term` Window

```lua
-- ~/.config/oslo/init.lua
oslo.live.serve()

local term_client
local function get_term()
  if not term_client then
    local r = oslo.run({ "term", "lua-api", capture = true })
    if r.ok then term_client = load(r.out)(oslo.stream) end
  end
  return term_client and term_client.connect()
end

-- Targets the parent terminal automatically via inherited $TERM_LIVE_SOCK
local t = get_term()
if t then
  local info = t.info()
  t.notify("oslo ready (" .. info.cols .. "x" .. info.rows .. ")")
  t:close()
end
```

### Recipe 2: `term` Inspecting the Live `oslo` Shell on a Keybinding

```lua
-- ~/.config/term/init.lua
local oslo_src = term.fs.read("~/.config/lua-clients/oslo.lua")
local oslo_mod = oslo_src and load(oslo_src)(term.stream)

term.keys["ctrl+shift+o"] = function()
  if not oslo_mod then return end
  local sh, err = oslo_mod.connect()
  if not sh then
    term.ui.toast("no serving oslo: " .. tostring(err))
    return
  end
  local cwd = sh.cwd()
  local nix_shell = sh.env.get("IN_NIX_SHELL") or "none"
  sh:close()
  term.ui.toast("oslo cwd=" .. tostring(cwd) .. " nix=" .. nix_shell)
end
```

### Recipe 3: `term` Querying Live `hexe` Panes

```lua
-- ~/.config/term/init.lua
local hexe_src = term.fs.read("~/.config/lua-clients/hexe.lua")
local hexe_mod = hexe_src and load(hexe_src)(term.stream)

term.keys["ctrl+shift+h"] = function()
  local hx = hexe_mod and hexe_mod.connect()
  if not hx then return end
  local panes = hx.panes() or {}
  hx:close()
  term.ui.toast("hexe has " .. tostring(#panes) .. " panes")
end
```

### Recipe 4: `oslo` Listing `knot` Mesh Peers

```lua
-- check_mesh.lua (run with `oslo check_mesh.lua`)
local r = oslo.run({ "knot", "lua-api", capture = true })
local knot = assert(load(r.out))(oslo.stream)
local k = assert(knot.connect())
for _, p in ipairs(k.peers() or {}) do
  print(p.name, p.overlay_ipv4)
end
k:close()
```

### Recipe 5: One-Shot `fetch()` (No Handle to Close)

Every client stub supports `M.fetch(where, verb, ...)` which opens a connection, runs one call, closes the socket, and returns the unpacked results — and if no socket is listening for a stateless tool, falls back to reading `$XDG_RUNTIME_DIR/<tool>/<tool>.tool` when the host lends a synchronous `run` function:

```lua
local title = term_client.fetch(nil, "title")
local info  = term_client.fetch("12345", "info")
```

---

## 9. Adding a New Tool to the Family

To make a future tool interoperate cleanly with all six existing tools:

1. **Socket path:** Bind `$XDG_RUNTIME_DIR/<name>/<id>.sock` (fallback `/tmp/<name>-<uid>/<id>.sock`), `chmod 0700` on directory, `chmod 0600` on socket, and reject path length `>= 108` bytes.
2. **Auth & bounds:** Enforce fail-closed `SO_PEERCRED` (`peer.uid == getuid()`), max 8 concurrent clients, 64 KiB max request, 4 MiB max response, 30 s idle timeout, and buffered non-blocking writes (`POLLOUT`).
3. **Wire & required verbs:** Speak 4-byte BE framed JSON (`{"call","args"}` → `{"ok":true,"n":N,"result":[...]}` / `{"ok":false,"error":"..."}`). Always ship `"verbs"`, `"session"`, and `"client"` from v1.
4. **Export env var:** Export `<NAME>_SOCK` (or `<NAME>_API_SOCKET`) into child processes so descendants target their parent automatically.
5. **Ship plain-Lua stub:** Print it from `<name> lua-api`, accept `local transport = ...`, auto-discover `transport`/`uid`/`fs.ls` across `HOSTS`, enforce `MAX_FRAME = 4 MiB`, JSON encode depth `24`, and self-socket guard.
6. **If the tool embeds Lua:** Expose `_G.<name>.stream` (8-bit binary-clean `connect`/`send`/`recv`/`close`), `_G.<name>.uid`, `_G.<name>.fs.{ls,read}`, and `_G.<name>.__self_socket`.

---

## 10. Troubleshooting

| Symptom | Cause & Fix |
| --- | --- |
| `no <tool> socket found` | Target tool isn't serving (`oslo.live.serve()`, `trek --serve`, `knot daemon`) or `$XDG_RUNTIME_DIR` differs between shells. Inspect with `ls -la "$XDG_RUNTIME_DIR"/{oslo,hexe,term,magi,trek,knot}`. |
| `refusing to connect to own socket` | You tried connecting to the same single-threaded process you are currently running inside (`__self_socket` guard). Use the local in-VM API (`term.*`, `ctx.*`) instead. |
| `send_text is disabled` (`term`) | Remote input injection is gated off by default. Set `term.live.allow_input = true` in `~/.config/term/init.lua` and reload. |
| `only the family's own sockets are this VM's to open` (`magi`) | Target socket is outside `$XDG_RUNTIME_DIR/<known-tool>/` (or an old `$OSLO_SOCK` pointing at a stale path from an older shell — restart that shell). |
| `this transport lends no handle:call` (`magi.lua` inside `oslo`/`term`/`hexe`) | Wrap `<host>.stream` with `wrap_for_magi` from Section 5. |
| `socket path exceeds 107 bytes` | `$XDG_RUNTIME_DIR` + session name is too long for Linux `sockaddr_un.sun_path` (108 bytes incl. NUL). Use a shorter session or instance name. |
| Quick CLI smoke check | `term lua-api --path`, `oslo lua-api --verbs`, `term api info`, `hexe api verbs`. |
