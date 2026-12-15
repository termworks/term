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
- **Hover & preview**: Holding `Ctrl` over an explicit `OSC 8` link, auto-detected URL (including soft-wrapped multi-line URLs and scrollback), or `file:line:col` path immediately underlines the link, switches the cursor to `pointer`, and displays a floating URL preview tooltip when `link_previews` is enabled (including inside mouse-grabbing TUIs like `hexe` and `nvim`).
- **Click & opening**: `Ctrl+Click` works everywhere (both plain shells and mouse-grabbing TUIs; non-link `Ctrl+Click` passes through to the TUI). Clicked URLs and `file:line:col` paths (resolved relative to `OSC 7` cwd) run through:
  1. `term.on.open_url` Lua interceptor (can swallow or rewrite the URL).
  2. `term.open_actions` custom protocol/pattern matchers (and `$EDITOR +line` for `file:line` targets).
  3. Configured `term.mouse.open_url_with` (`"default"` → `xdg-open` with `$BROWSER` fallback, `"browser"` → `$BROWSER`, or custom command/args).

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
