# Temporal Gesture Engine (Holds, Combos, Layers)

![Animated temporal gesture states: tap, armed hold, simultaneous chord, and locked modal layer](images/gestures-timeline-anim.webp)

`term` includes a full-featured, `timerfd`-driven temporal gesture engine (`src/core/input/gesture/`) with a 256-bit evdev watched-key fast path so unbound keys incur **0 ms** latency. All active gesture state resets cleanly on focus loss.

## String DSL (`term.keys[...]`)

| Pattern | Meaning |
|---|---|
| `hold(3s):q` | Hold `q` for 3 seconds (supports `ms`, `s`, decimals like `1.5s`, flags `release`/`on_release`/`eager`/`balanced`/`hold_preferred`/`tap_preferred`) |
| `hold(500ms):space+j` | Armed hold: hold `space` for 500ms, then press `j` |
| `hold(500ms):space+g>t` | Armed hold + sub-chord `g` then `t` |
| `hold(300ms):space+wheel_up` | Armed hold + pointer/wheel token (`wheel_up`/`down`/`left`/`right`, `left_click`, `right_click`, `middle_click`) |
| `tap:lshift` | Bare modifier tap (fires only if released without pressing another key) |
| `2x:lctrl`, `3x:esc` | Tap-dance (double/triple/quadruple tap) |
| `2x+hold(2s):esc` | Double-hold (tap once, then hold the second press for 2s) |
| `combo(j+k)` | Simultaneous chord within 40ms window (`window=40ms`) |
| `combo(j+k,hold=1500ms)` | Simultaneous dual-key hold |
| `2x:space>hold(1s):r` | Mixed temporal sequence (1000ms default step timeout) |
| `nav/hold(500ms):j` | Scoped to layer `nav` |

## Structured Lua API (`term.keys.bind` & `term.keys.combo`)

```lua
-- Multi-stage hold with live progress toast & armed sub-keys
term.keys.bind("space", {
  flavor = "balanced",         -- "balanced" | "hold_preferred" | "tap_preferred" | "eager"
  require_prior_idle_ms = 120, -- typing-streak guard (bypass during fast typing)
  quick_tap_ms = 150,          -- rapid re-tap bypasses gesture for auto-repeat
  progress_interval_ms = 50,
  tap = "passthrough",
  when = { alt_screen = false }, -- or function(ctx) return not ctx.alt_screen end
  hold = {
    ms = 400,
    arm = true,
    multi = true,
    fallback = "swallow",      -- or "passthrough"
    keys = {
      ["j"] = "scroll_page_lines:-5",
      ["k"] = "scroll_page_lines:5",
      ["g>t"] = "next_tab",
      ["wheel_up"] = "increase_font_size:1",
    },
  },
  stages = {
    { ms = 500,  label = "arm",   run = function() term.ui.toast("Armed") end },
    { ms = 1500, label = "deep",  run = function() term.ui.toast("Deep hold") end },
    { ms = 3000, label = "reset", action = "reset_font_size" },
  },
  on_progress = function(ev)
    -- ev: { id, key, elapsed_ms, target_ms, ratio, tap_count, stage_idx, stage_label, armed, triggered }
  end,
  on_arm     = function(ev) end,
  on_stage   = function(ev) end,
  on_subkey  = function(ev) end,
  on_release = function(ev) end,
  on_cancel  = function(ev) end,
})

-- Simultaneous combo
term.keys.combo({ "j", "k" }, {
  window_ms = 40,
  hold_ms = 1500,
  tap = "esc",
  hold = function() term.ui.toast("Dual hold!") end,
})
```

### Context Guards (`when`)

`when` accepts either a declarative table (`alt_screen`, `in_mux`, `has_selection`, `fg_proc`, `not_fg_proc`, `shell`, `cwd_match`) or a predicate `function(ctx) -> bool` receiving `{ alt_screen, in_mux, has_selection, fg_proc, shell, cwd }`.

## Layers (`term.layers`)

Layers form a stack up to depth 16, supporting **locked** (toggle), **momentary** (auto-popped on owner key release), and **oneshot** (auto-popped after one key) modes:

```lua
term.layers.nav = {
  transparent = true,
  timeout_ms = 3000,
  on_enter = function() term.ui.toast("NAV layer") end,
  on_exit  = function() end,
  keys = {
    ["h"] = { remap = "left" },
    ["j"] = { remap = "down" },
    ["k"] = { remap = "up" },
    ["l"] = { remap = "right" },
    ["esc"] = { exit = true },
  },
}

-- Activate from a keybind or Lua
term.input.push_layer("nav", { momentary = false, oneshot = false, timeout_ms = 3000 })
term.input.pop_layer()
term.input.clear_layers()
```

## Input Synthesis, Virtual Modifiers & Macros (`term.input.*`)

- `term.input.held_keys()` -> `{ [key_name] = held_ms }`
- `term.input.active_layers()` -> `{ "nav", ... }`
- `term.input.send_key(spec, phase)` (`"tap" | "press" | "release"`)
- `term.input.send_text(str, { bracketed = bool })`
- `term.input.press_mod(mod)` / `term.input.release_mod(mod)` (`"shift"|"ctrl"|"alt"|"super"|"hyper"`, or omit to release all)
- **Timed macros** (up to 512 steps, inter-key delays `0..5000ms`):
  - `term.input.record_start(name)`
  - `term.input.record_stop()`
  - `term.input.play_macro(name, { speed = 1.0, instant = false })`
