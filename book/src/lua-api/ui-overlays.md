# Overlays, Toasts, Modals & Choosers

The `term.ui` namespace lets Lua render native GPU/SHM overlays directly inside the terminal window — status badges, full-width inset bars, cell-anchored annotations, transient toasts, confirmation modals, text prompts, and fuzzy choosers — without touching the PTY grid or interfering with running terminal applications.

![Animated Lua UI Overlays — Toasts, Markdown Popovers, Choosers & Modals](images/lua-ui-overlays-anim.webp)

![Native Fuzzy Chooser via term.ui.choose](images/lua-ui-chooser.png)

## Persistent Overlays (`term.ui.overlays`)

Up to **64** concurrent overlays can be active. Assign a spec table to `term.ui.overlays.<id>` to create or update an overlay, and assign `nil` to remove it:

```lua
term.ui.overlays.mode_pill = {
  anchor = "bottom-right",
  text = " NORMAL ",
  fg = "#120c10",
  bg = "#df98c9",
  padding_x = 8,
  padding_y = 2,
  z = 10,
}

-- Remove later:
term.ui.overlays.mode_pill = nil
```

### Overlay Kinds (Inferred Automatically)

`term` infers the overlay kind from the fields present in the spec table:

1. **Cell-anchored overlay** (when `col` and `row` are set):
   Pinned to a specific terminal grid cell `(col, row)`. Ideal for inline diagnostics, hover previews, or spatial OSC indicators.
2. **Inset bar** (when `bar = true`):
   Spans the full top or bottom edge of the window (`anchor = "top"` or `"bottom"`). Pairs naturally with `term.layout.inset_cells = { top = 1 }` or `{ bottom = 1 }` so the bar never covers terminal text.
3. **Floating badge** (default):
   Anchored to one of the 9 window anchor positions:
   `top-left`, `top`, `top-right`, `left`, `center`, `right`, `bottom-left`, `bottom`, `bottom-right`.

### Overlay Spec Fields

| Field | Type | Description |
| --- | --- | --- |
| `anchor` | string | `"top-left"`, `"top"`, `"top-right"`, `"left"`, `"center"`, `"right"`, `"bottom-left"`, `"bottom"`, `"bottom-right"` |
| `col`, `row` | integer | 0-based grid coordinates (switches overlay to cell-anchored mode) |
| `bar` | boolean | When `true`, renders as a full-width edge bar |
| `text` | string | Static text content |
| `render` | `function(snap)` | Dynamic callback returning text (or `{ text, fg, bg }`) computed per redraw snapshot |
| `fg`, `bg` | string | Hex color strings (defaults to inverted terminal colors) |
| `border` | string | Optional border color |
| `alpha` / `opacity` | integer | Opacity `0..100` |
| `offset_x`, `offset_y` | integer | Pixel offset from the anchor point |
| `z` | integer | Draw order (higher draws on top) |
| `visible` | boolean | Toggle visibility without removing the definition |

### Dynamic `render(snap)` Example

```lua
term.ui.overlays.hud = {
  bar = true,
  anchor = "top",
  fg = "#fbf3f9",
  bg = "#251a22",
  render = function(snap)
    return string.format(
      " %s  |  %dx%d  |  %s ",
      snap.fg_proc or "shell",
      snap.cols,
      snap.rows,
      snap.cwd or ""
    )
  end,
}
```

---

## Toasts (`term.ui.toast`)

Display a non-blocking, auto-dismissing notification pill inside the terminal window:

```lua
term.ui.toast("Config reloaded")

term.ui.toast("Build failed (exit 1)", {
  timeout_ms = 3500,
  anchor = "top-right",
  fg = "#ffffff",
  bg = "#c92a2a",
})
```

---

## Interactive Modals

Interactive UI prompts grab keyboard input within `term` while leaving the PTY process undisturbed, then invoke your callback when the user confirms or cancels (`Escape`).

### Confirmation Dialog (`term.ui.confirm`)

```lua
term.ui.confirm("Kill foreground session?", function(accepted)
  if accepted then
    term.win.close()
  end
end)
```

### Text Input (`term.ui.input`)

```lua
term.ui.input({
  prompt = "Set window title: ",
  initial = term.win.title(),
}, function(value)
  if value then
    term.win.set_title(value)
  end
end)
```

### Fuzzy Chooser (`term.ui.choose`)

Present a filterable list of choices (strings or `{ label, value, desc }` items):

```lua
term.actions.pick_theme = function()
  term.ui.choose({
    prompt = "Theme > ",
    items = {
      { label = "Rosé Pine", value = "rose-pine" },
      { label = "Catppuccin Mocha", value = "catppuccin-mocha" },
      { label = "Gruvbox Dark", value = "gruvbox-dark" },
    },
  }, function(choice)
    if choice then
      term.win.apply_theme(choice.value)
    end
  end)
end
```
