# OSC 52 — Clipboard & Primary Selection

| Property | Value |
| --- | --- |
| **OSC Code** | `52` |
| **Name** | Manipulate Selection Data (Clipboard & Primary) |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?` (if permitted): `ESC ] 52 ; <targets> ; <base64-text> <caller-terminator>` |
| **Lua Hooks** | `term.on.osc` (`code = 52`) |
| **Source** | `src/core/screen/osc.fol`, `src/app/wl/lib.fol` |

![OSC 52 Clipboard & Primary Selection Policy Gate](images/osc-52.png)

## Wire Format

```text
ESC ] 52 ; <targets> ; <base64-data | ? | empty> <BEL | ST>
```

## Parameters

- `<targets>`: Selection target characters (default `c` if empty):
  - `c` — System clipboard (`wl_data_device`).
  - `p` — Primary selection (`zwp_primary_selection_device_v1`).
  - `s` — Selection (maps to primary).
  - Multiple targets may be combined (e.g. `cp` writes to both clipboard and primary).
- Payload:
  - **`?`**: Request clipboard contents (read).
  - **Empty (`""`)**: Clear the targeted selection(s).
  - **`<base64>`**: Decode Base64 UTF-8 bytes and write to the targeted selection(s).

## Replies

When `<payload>` is `?` and clipboard reading is allowed by configuration:

```text
ESC ] 52 ; <targets> ; <base64-contents> <BEL | ST>
```

If reading is disallowed, the query is silently ignored (no reply is sent) to prevent clipboard exfiltration by untrusted remote programs.

## Configuration & Security

Clipboard access is strictly gated by configuration:

| Lua Config Option | Default | Effect |
| --- | --- | --- |
| `term.clipboard.write` | `true` | Permit OSC 52 writes to clipboard/primary |
| `term.clipboard.read` | `false` | Permit OSC 52 `?` reads (disabled by default for security) |
| `term.clipboard.control` / `clipboard_control` | — | Fine-grained Kitty-compatible policy tokens (`write-clipboard`, `write-primary`, `read-clipboard`, `read-primary`, `no-append`, etc.) |

For rich multi-MIME clipboard access with password/OTP authentication, see [OSC 5522](osc-5522.md).

## Lua Interception

```lua
-- Allow OSC 52 reads only when running nvim locally (never over SSH)
term.osc[52] = function(ev)
  if ev.body:match(";%?$") and term.proc.is_ssh() then
    return false
  end
end
```

## Shell Examples

```bash
# Copy "hello world" to the Wayland clipboard
printf '\033]52;c;%s\033\\' "$(printf 'hello world' | base64 -w0)"

# Clear clipboard
printf '\033]52;c;\033\\'

# Query clipboard (requires term.clipboard.read = true)
printf '\033]52;c;?\033\\'
```
