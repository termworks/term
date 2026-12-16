# Mouse Maps & Selection

![Linear selection, Alt+Drag rectangular column selection, and OSC 8 URL hover](images/mouse-selection-urls.png)

## Mouse Map Syntax

Assign mouse bindings via `term.mouse_maps`:

```lua
term.mouse_maps["ctrl+left click ungrabbed"] = "open_url"
term.mouse_maps["middle press ungrabbed"] = "paste_from_selection"
term.mouse_maps["right click ungrabbed"] = function(ev)
  term.ui.toast(string.format("Clicked %d,%d", ev.col, ev.row))
end
```

Format: `"[mods+]button event [mode]"`

- **Buttons**: `left` (`btn_left`), `right` (`btn_right`), `middle` (`btn_middle`), `back` (`b1`/`side`), `forward` (`b2`/`extra`).
- **Events**: `click` (`single`), `double` (`doubleclick`), `triple` (`tripleclick`), `press`, `drag`.
- **Modes**: `ungrabbed` (default — only when mouse tracking is off or Shift-bypassed), `grabbed` (only when app grabbed mouse), `any` (both).

Call `term.clear_mouse_maps()` to remove built-in defaults.

## Default Mouse Maps

| Trigger | Action |
|---|---|
| `ctrl+left click ungrabbed` | `open_url` |
| `middle press ungrabbed` | `paste_from_selection` |
| `alt+left drag ungrabbed` | `select_rect` |
| `shift+left click ungrabbed` | `extend_selection` |
| `ctrl+left triple ungrabbed` | `select_output` |
| `ctrl+shift+left click any` | `select_output` |

## All 12 Mouse Actions

`none` (`unbind`/`ignore`), `open_url` (`mouse_handle_click`), `paste_from_selection`, `paste_from_clipboard`, `select_normal` (`mouse_selection`), `select_rect` (`select_rectangle`), `select_word`, `select_line`, `select_output`, `extend_selection`, `prompt_click`, `lua_action:<name>` (`action:<name>`).

## Selection, Scrolling & Pointer Behavior

- **Selection**: Normal drag, double-click word (`term.selection.word_chars`), triple-click line, Alt+drag rectangular block selection, and `copy_on_select = "clipboard" | "primary" | "off"`.
- **Shift bypass**: When `term.mouse.shift_capture = true`, holding `Shift` bypasses application mouse reporting (`?1000`/`?1002`/`?1003`) so you can select text or click links inside `nvim`, `btop`, or `tmux`/`hexe`.
- **High-resolution wheel & touchpad gestures**: Supports Wayland `axis_value120` sub-detent wheel accumulation, touchpad pinch-to-zoom, and 2-finger swipe scrollback.
- **Pointer shape priority**: Hidden while typing (`hide_while_typing`) > scrollbar hover/drag > local selection drag > hyperlink hover (`pointer`) > [`OSC 22`](../osc/osc-22.md) app cursor > mouse-grabbed (`pointer_shape_when_grabbed`) > `default_pointer_shape`.
