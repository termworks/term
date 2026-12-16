# Context Rules & Dynamic Layout

`term` lets your terminal adapt automatically to what is running inside it — shrinking the grid by one column or adding top/bottom padding when inside a multiplexer, changing cursor shape for `oslo` vs `nvim`, swapping keybinding layers during SSH sessions, or dimming opacity on idle prompts.

![Animated Reversible Context Rules Across Shell, Neovim & SSH](images/lua-rules-anim.webp)

## Context Rules (`term.rules.<name>`)

Up to **64** declarative rules can be registered on `term.rules`. Rules are evaluated in ascending `priority` order whenever relevant state changes and on a **250 ms** background poll (which inspects foreground process, process tree, CWD, alt-screen state, user vars, and focus).

When a rule's condition transitions from false to true, `term`:
1. Captures the previous values of every property the rule overrides.
2. Applies the rule's `apply` block atomically.
3. Invokes `on_enter(ctx)` if provided.

When the condition transitions back to false, `term`:
1. Invokes `on_leave(ctx)` if provided.
2. Automatically restores the captured baseline values (unless another higher-priority active rule still overrides the same property).

### Rule Schema

```lua
term.rules.my_rule = {
  priority = 10,              -- higher priority overrides lower priority
  match = {                   -- declarative matcher table (or `when = function(ctx) ... end`)
    shell = "oslo",
    fg_proc = "nvim",
    in_multiplexer = true,
    is_ssh = false,
    alt_screen = true,
    focused = true,
    cwd = "^/home/.*/projects",
    title = "btop",
    user_var = { env = "prod" },
  },
  apply = {
    layout = { col_delta = -1, row_delta = -1 },
    window = { padding = 0, opacity = 100 },
    cursor = { shape = "beam", blink = false },
    font = { size = 12 },
    colors = { bg = "#0d0d12" },
    scrollbar = { mode = "never" },
    keys = { layer = "nvim" },
  },
  on_enter = function(ctx)
    term.ui.overlays.rule_badge = { anchor = "top-right", text = "MUX" }
  end,
  on_leave = function(ctx)
    term.ui.overlays.rule_badge = nil
  end,
}
```

### Declarative vs Functional Matchers

- **`match = { ... }`**: All specified fields must match. String fields accept Lua/regex patterns; boolean fields match exact truthiness.
- **`when = function(ctx) return boolean end`**: Arbitrary predicate receiving the live context snapshot (`ctx.shell`, `ctx.fg_proc`, `ctx.in_multiplexer`, `ctx.is_ssh`, `ctx.alt_screen`, `ctx.focused`, `ctx.cwd`, `ctx.title`, `ctx.at_prompt`, `ctx.user_vars`, `ctx.cols`, `ctx.rows`).

### Practical Examples

#### 1. Reserve a Margin Inside Multiplexers (`hexe`, `tmux`, `zellij`)

```lua
term.rules.multiplexer_inset = {
  priority = 20,
  when = function(ctx)
    return ctx.in_multiplexer
  end,
  apply = {
    layout = {
      col_delta = -1,
      row_delta = -1,
    },
    window = {
      padding = 12,
    },
  },
}
```

#### 2. Custom Styling for `oslo` Shell vs SSH Hosts

```lua
term.rules.oslo_shell = {
  priority = 5,
  match = { shell = "oslo" },
  apply = {
    cursor = { shape = "block", trail = 1 },
  },
}

term.rules.ssh_warning = {
  priority = 50,
  match = { is_ssh = true },
  apply = {
    colors = { cursor = "#ff5555" },
  },
  on_enter = function()
    term.ui.overlays.ssh = {
      anchor = "top-right",
      text = " SSH ",
      bg = "#c92a2a",
      fg = "#ffffff",
    }
  end,
  on_leave = function()
    term.ui.overlays.ssh = nil
  end,
}
```

#### 3. Zero Padding for Fullscreen TUI Apps (`nvim`, `btop`)

```lua
term.rules.fullscreen_tui = {
  priority = 30,
  match = { alt_screen = true },
  apply = {
    window = { padding = 4 },
    scrollbar = { mode = "never" },
  },
}
```

---

## Dynamic Layout (`term.layout`)

`term.layout` controls how the terminal computes its cell grid (`cols x rows`) from the physical window pixel geometry. Changing any field on `term.layout` (directly, via `term.rules`, or from a `term.on.grid_layout` interceptor) immediately recomputes the PTY grid, sends `TIOCSWINSZ` (`SIGWINCH`) to the child process, emits `CSI 48;...t` if DEC mode `?2048` is active, and redraws.

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `inset_cells` | `{ top, right, bottom, left }` | `{ 0, 0, 0, 0 }` | Reserve empty cell rows/columns around the active grid (e.g. for inset status bars or zen margins) |
| `inset_px` | `{ top, right, bottom, left }` | `{ 0, 0, 0, 0 }` | Additional pixel insets beyond `term.window.padding` |
| `col_delta` | integer | `0` | Signed column adjustment added after pixel-to-cell division (e.g. `-1` leaves one blank column) |
| `row_delta` | integer | `0` | Signed row adjustment added after pixel-to-cell division (e.g. `-1` leaves one blank row) |
| `min_cols` | integer | `2` | Minimum clamped grid width in columns |
| `max_cols` | integer | `0` (`0` = unlimited) | Maximum clamped grid width in columns |
| `min_rows` | integer | `1` | Minimum clamped grid height in rows |
| `max_rows` | integer | `0` (`0` = unlimited) | Maximum clamped grid height in rows |
| `cell_w_offset` | integer | `0` | Extra horizontal pixels per cell |
| `cell_h_offset` | integer | `0` | Extra vertical pixels per cell |

### Dynamic Grid Callback (`term.on.grid_layout`)

For geometry-dependent math (such as centering an 80-column reading pane on ultrawide monitors), use `term.on.grid_layout`:

```lua
term.on.grid_layout(function(g)
  if term.state.center_80 and g.cols > 90 then
    local margin = math.floor((g.cols - 80) / 2)
    return { inset_cells = { left = margin, right = margin, top = 0, bottom = 0 } }
  end
end)
```
