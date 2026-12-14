# OSC 8 — Explicit Hyperlinks

| Property | Value |
| --- | --- |
| **OSC Code** | `8` |
| **Name** | Explicit Hyperlinks |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | None |
| **Lua Hooks** | `term.on.osc` (`code = 8`), `term.on.open_url` |
| **Source** | `src/core/screen/osc.fol`, `src/core/screen/lib.fol` |

![OSC 8 Explicit Hyperlinks](images/osc-8.png)

## Wire Format

```text
ESC ] 8 ; <params> ; <uri> <BEL | ST>
```

To close an open hyperlink span, emit an empty URI:

```text
ESC ] 8 ; ; <BEL | ST>
```

## Parameters

- `<params>`: Colon-separated `key=value` pairs.
  - `id=<string>`: Optional group identifier (maximum **256 bytes**). Cells sharing the same `id` and `uri` highlight together when hovered (even across line breaks or columns).
- `<uri>`: Target URL (maximum **2048 bytes**). Empty string ends the current hyperlink.

## Behavior & State

- Interns each active `(id, uri)` pair into the screen's hyperlink table and tags subsequently written cells with its numeric `hyperlink_id`.
- **Automatic compaction**: When the hyperlink table reaches **4096** entries, `term` automatically garbage-collects unreferenced links not present on the visible screen or scrollback.
- **Hover & preview**: Hovering a hyperlinked cell highlights all cells belonging to the same link group, switches the pointer cursor, and displays a floating URL preview tooltip when `link_previews` is enabled.
- **Click & opening**: Clicking (per mouse map, default `Ctrl+Click` or `open_url_with`) runs the URL through:
  1. `term.on.open_url` Lua interceptor (can swallow or rewrite the URL).
  2. `term.open_actions` custom protocol/pattern matchers.
  3. Built-in URL sanitizer and opener (`xdg-open` / configured `open_url_with`).

## Security

- The built-in URL sanitizer blocks dangerous URI schemes (`javascript:`, `data:`, `vbscript:`) from ever being passed to the desktop opener.
- Query links programmatically in Lua with `term.screen.hyperlink_at(col, row)`.

## Lua Interception

```lua
-- Open file:// hyperlinks directly in nvim instead of xdg-open
term.on.open_url(function(ev)
  local path = ev.url:match("^file://[^/]*(/.*)$")
  if path then
    term.spawn({ "nvim-remote", path })
    return false
  end
end)
```

## Shell Examples

```bash
# Simple clickable link
printf '\033]8;;https://example.com\033\\Example Site\033]8;;\033\\\n'

# Link with shared id across two lines
printf '\033]8;id=doc1;https://example.com/docs\033\\Read the\n\033]8;id=doc1;https://example.com/docs\033\\documentation\033]8;;\033\\\n'
```
