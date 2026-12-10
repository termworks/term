# OSC 72 — Kitty Drag & Drop Protocol

| Property | Value |
| --- | --- |
| **OSC Code** | `72` |
| **Name** | Kitty Drag & Drop Protocol (In-Band DnD over Wayland) |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | Host sends `ESC ] 72 ; t=<type>,... ; <payload> ST` events back to the PTY |
| **Lua Hooks** | `term.on.osc` (`code = 72`), `term.on.drop` |
| **Source** | `src/core/screen/osc.fol`, `src/app/wl/lib.fol` |

![OSC 72 Kitty Drag & Drop screenshot](images/osc-72.png)

## Wire Format

```text
ESC ] 72 ; <key=value,key=value,...> [ ; <payload> ] <BEL | ST>
```

OSC 72 is bidirectional: TUI applications register drop targets or initiate drags toward `term`, and `term` translates Wayland `wl_data_device` drag/drop offers into OSC 72 events back to the PTY.

## Message Types (`t=`)

### Client -> Terminal (App to `term`)

| `t=` | Direction / Meaning |
| --- | --- |
| `q` | Query DnD protocol support / capabilities |
| `a` / `A` | Register / announce accepted MIME types (`a` set, `A` clear/disable) |
| `r` / `R` | Accept or reject incoming drag offer at cursor position (with supported operations `o=`) |
| `o` | Request payload data for a chosen MIME type (`m=<mime>`) |
| `p` / `P` | Outgoing drag offer: register offered MIME types (`p`) or cancel (`P`) |
| `e` / `E` | Outgoing drag data chunk (`e`, `m=1` more chunks / `m=0` done) or error (`E`) |
| `k` | Acknowledge / finish drag-and-drop transaction |

### Terminal -> Client (`term` to App)

| `t=` | Meaning |
| --- | --- |
| `M` | Host drag movement / enter / leave / drop event with cell coordinates (`x`, `y`), modifiers, and offered MIME list |
| `e` | Streamed drop payload chunks (**3072-byte** Base64 chunks) |
| `k` | Transaction completion / cancellation |

## Limits & Wayland Integration

- **Maximum MIME types**: Up to **32** advertised or accepted MIME types per drag session.
- **Chunk size**: Payload transfers are chunked in **3072-byte** increments so large drops never exceed the 256 KiB OSC buffer.
- **Fallback behavior**: When no application inside the PTY has opted into OSC 72 drop handling, dropping files onto `term` runs `term.on.drop` (if registered) and otherwise pastes shell-quoted file paths into the PTY.

## Lua Interception

```lua
-- Format dropped files as Markdown links when editing in nvim
term.on.drop(function(ev)
  if term.proc.foreground().name == "nvim" and ev.paths and #ev.paths > 0 then
    local out = {}
    for _, p in ipairs(ev.paths) do
      table.insert(out, string.format("[%s](%s)", term.fs.basename(p), p))
    end
    return table.concat(out, " ")
  end
end)
```

## Shell Examples

```bash
# Register interest in receiving text/uri-list drops
printf '\033]72;t=a;text/uri-list\033\\'

# Unregister drop handler
printf '\033]72;t=A\033\\'
```
