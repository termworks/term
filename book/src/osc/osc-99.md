# OSC 99 — Kitty Desktop Notifications

| Property | Value |
| --- | --- |
| **OSC Code** | `99` |
| **Name** | Kitty Desktop Notifications Protocol |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | Capability query (`p=?`), alive query (`p=alive`), and async click/button/close replies (async replies always use `ST`) |
| **Lua Hooks** | `term.on.osc` (`code = 99`), `term.on.notify` |
| **Source** | `src/core/screen/osc.fol`, `src/app/wl/lib.fol` |

![OSC 99 Kitty Desktop Notifications screenshot](images/osc-99.png)

## Wire Format

```text
ESC ] 99 ; <key=value:key=value,...> ; <payload> <BEL | ST>
```

Multi-chunk notifications stream several OSC 99 sequences with `d=0` sharing the same `i=<id>`, concluding with a final packet having `d=1` (default).

## Metadata Keys (`:` separated)

| Key | Values | Description |
| --- | --- | --- |
| `i` | string | Unique client notification identifier (used for chunk assembly, updates, close, and click callbacks) |
| `d` | `0` \| `1` (default `1`) | Done flag: `0` buffers a draft chunk, `1` finalizes and dispatches the notification |
| `p` | `title` (default), `body`, `icon`, `buttons`, `close`, `alive`, `?` | Payload type or query command |
| `e` | `0` \| `1` | Payload encoding: `0` raw UTF-8 (default), `1` Base64 |
| `u` | `0` (low), `1` (normal), `2` (critical) | Urgency level mapped to freedesktop D-Bus urgency hint |
| `o` | `always`, `unfocused`, `invisible` | Display occasion filter (`unfocused` suppresses when window has keyboard focus) |
| `a` | `focus`, `-focus`, `report` (comma-separated) | Activation actions: raise/focus window and/or emit activation report back to PTY |
| `c` | `0` \| `1` | Request a close notification event when the user dismisses the popup |
| `g` | string | Icon cache identifier (`p=icon` caches raw PNG/image bytes under `g=`) |
| `n` | string | Named freedesktop theme icon (e.g. `dialog-information`) |
| `f` | string | Application name override |
| `t` | string | Notification category/type |
| `s` | string | Sound name (`silent`, `system`, `error`, etc.) |
| `w` | integer | Expiration timeout in milliseconds (`-1` system default, `0` never expire) |

## Limits & Caching

- **In-flight drafts**: Up to **16** concurrent multi-chunk (`d=0`) drafts.
- **Icon cache**: Up to **16** cached icons (`g=`), maximum **256 KiB** per icon image.
- **Action buttons**: Up to **8** clickable buttons (`p=buttons`, separated by U+2028 / newlines).
- **Tracked active notifications**: Up to **64** live D-Bus notification mappings (`alive` / `meta`) for `p=close`, `p=alive`, and click/close callbacks.

## Replies

- **Capability query (`p=?`)**: Replies synchronously (mirroring caller terminator) with supported keys, payload types, urgencies, and actions.
- **Alive query (`p=alive`)**: Replies with comma-separated active client IDs.
- **Activation & Close events**: Emitted asynchronously when the user clicks the notification, clicks a button (`b=<index>`), or closes it. Async D-Bus callbacks always terminate with **`ST` (`ESC \`)**:
  ```text
  ESC ] 99 ; i=<id> ; <button_or_empty> ESC \
  ESC ] 99 ; i=<id>:p=close ; ESC \
  ```

## Lua Interception

```lua
-- Route critical OSC 99 notifications to an in-window toast as well
term.on.notify(function(ev)
  if ev.source == "osc99" and ev.urgency == 2 then
    term.ui.toast(ev.title .. ": " .. (ev.body or ""), { bg = "#c92a2a", fg = "#fff" })
  end
end)
```

## Shell Examples

```bash
# Simple one-shot notification
printf '\033]99;i=job1:d=1;Build succeeded\033\\'

# Multi-chunk notification with title, body, urgency=critical, and click reporting
printf '\033]99;i=job2:d=0:p=title:u=2:a=focus,report;Deploy Alert\033\\'
printf '\033]99;i=job2:d=1:p=body;Production rollout complete.\033\\'

# Close notification job2 programmatically
printf '\033]99;i=job2:p=close;\033\\'

# Query OSC 99 capabilities
printf '\033]99;i=probe:p=?;\033\\'
```
