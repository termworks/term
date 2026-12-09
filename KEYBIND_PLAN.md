# `term` Advanced Keybinding & Temporal Gesture Engine — Architecture & Implementation Plan

> **Goal**: Upgrade `term`'s input layer into a QMK / ZMK / Kanata / Hyprland / Neovim-grade programmable keybinding and temporal gesture engine backed by a deterministic FOL state machine, millisecond `timerfd` scheduling, and first-class Lua (`luna`) hooks — with **0 ms added latency** on normal unbound typing and full Wayland + KMS parity.

---

## Table of Contents

1. [Design Principles & Performance Guarantees](#1-design-principles--performance-guarantees)
2. [Current Input Pipeline vs. Target Architecture](#2-current-input-pipeline-vs-target-architecture)
3. [Complete Gesture & Keybinding Taxonomy](#3-complete-gesture--keybinding-taxonomy)
   - 3.1 [Long-Press / Hold-for-Duration & Multi-Stage Holds](#31-long-press--hold-for-duration--multi-stage-holds)
   - 3.2 [Tap-Hold (Dual-Role Keys & Home-Row Mods)](#32-tap-hold-dual-role-keys--home-row-mods)
   - 3.3 [Tap-Dance & Double-Hold (Tap-Then-Hold)](#33-tap-dance--double-hold-tap-then-hold)
   - 3.4 [Simultaneous Combos & Dual-Key Hold](#34-simultaneous-combos--dual-key-hold)
   - 3.5 [Armed Hold + Sub-Key / Sub-Chord ("Hold 3s + Another Key")](#35-armed-hold--sub-key--sub-chord-hold-3s--another-key)
   - 3.6 [Chords, Mixed Sequences & Which-Key Hints](#36-chords-mixed-sequences--which-key-hints)
   - 3.7 [Bare Modifiers & Left/Right Modifier Distinction](#37-bare-modifiers--leftright-modifier-distinction)
   - 3.8 [Layers, Modes & Context Guards (`when`)](#38-layers-modes--context-guards-when)
   - 3.9 [Key + Pointer / Wheel / Pinch Hybrids](#39-key--pointer--wheel--pinch-hybrids)
   - 3.10 [Macros, Key Remapping & Synthetic Input](#310-macros-key-remapping--synthetic-input)
4. [Full Hook & Interception Lifecycle](#4-full-hook--interception-lifecycle)
5. [String DSL & Structured Lua API (`require("term")`)](#5-string-dsl--structured-lua-api-requireterm)
6. [Deterministic FOL Gesture State Machine Design](#6-deterministic-fol-gesture-state-machine-design)
   - 6.1 [Zero-Latency Fast Path & Key Index Bitmask](#61-zero-latency-fast-path--key-index-bitmask)
   - 6.2 [Decision Flavors, Typing-Streak Guard & Deferral Queue](#62-decision-flavors-typing-streak-guard--deferral-queue)
   - 6.3 [Edge Cases: Auto-Repeat, Focus Loss, VT Switch, Kitty `CSI u`](#63-edge-cases-auto-repeat-focus-loss-vt-switch-kitty-csi-u)
   - 6.4 [Timer Integration (`timerfd` — Zero Polling)](#64-timer-integration-timerfd--zero-polling)
7. [FOL Folder Hierarchy & Data Structures](#7-fol-folder-hierarchy--data-structures)
8. [Backend Integration (Wayland + KMS Parity)](#8-backend-integration-wayland--kms-parity)
9. [Live RPC & Introspection (`term api`)](#9-live-rpc--introspection-term-api)
10. [Real-World `init.lua` Recipes](#10-real-world-initlua-recipes)
11. [Phased Implementation & Verification Plan](#11-phased-implementation--verification-plan)

---

## 1. Design Principles & Performance Guarantees

1. **Zero-latency fast path for normal typing**: A precomputed `watched_evdev_bits` bitset (covering evdev codes `0..255`) and `watched_cp_set` identify every key participating in a temporal, combo, or release binding. Any key not in that set skips the gesture buffer completely and hits the PTY immediately (`0 ms` added latency).
2. **Event-driven timing (`timerfd`)**: All hold thresholds, multi-stage ticks, tap-dance windows, combo windows, armed-hold progress ticks, and chord timeouts arm `LuaLiveEngine.timer_fd` to the exact next deadline (`nearest_gesture_ms(now_ms)`). Zero busy-loops and zero wakeups when idle.
3. **Host-owned state machine, Lua-owned policy**: High-frequency press/release/timer state transitions run in pure compiled FOL (`src/core/input/gesture/`) with O(1) lookups. The Luna VM is only entered when a hook matches, a threshold fires, a progress tick is requested, or a `when` closure needs evaluation.
4. **Full backwards compatibility**: Every existing `term.keys["ctrl+shift+c"] = "copy_to_clipboard"`, `term.keys["ctrl+a>c"] = fn`, `term.modes.resize = { ... }`, and `term.on.key(fn)` continues to work identically without changes.
5. **No stuck keys, ever**: Focus loss (`wl_keyboard::leave`), KMS VT switch (`KMS_EV_SEAT_DISABLED`), config reload, and modal entry atomically cancel all active holds, pop momentary layers, clear `held_keys`, and disarm gesture timers.
6. **Wayland + KMS parity**: Both Wayland ([dispatch.fol](file:///home/bresilla/data/code/tools/term/src/backend/wayland/dispatch.fol)) and KMS ([gpu.fol](file:///home/bresilla/data/code/tools/term/src/backend/kms/gpu.fol), [lib.fol](file:///home/bresilla/data/code/tools/term/src/backend/kms/lib.fol)) feed the exact same `GestureEngine` with `(evdev, unshifted_cp, utf32, mods, phase, now_ms)`.

---

## 2. Current Input Pipeline vs. Target Architecture

### Current Pipeline
```
wl_keyboard::key (press/release) / KMS evdev
  └─ press only:
       modal -> banner -> palette -> inspector -> hints -> search
       -> term.modes[active]
       -> term.on.key (press only; no release, no held_keys, no duration)
       -> KeybindState.match_key (instant single-stroke or sequence chord)
       -> encode_xkb_key -> write_all_pty + arm repeat_fd
  └─ release:
       disarm repeat_fd -> Kitty CSI u release (if flags > 0)
```

### Target Pipeline
```
wl_keyboard::key (press/release) / wl_keyboard::leave / pointer+wheel / timerfd
  └─ Physical Keyboard Tracker (held_keys[evdev] = { pressed_ms, mods, utf32, unshifted, consumed })
  └─ UI Focus Gate (modal / banner / palette / inspector / hints / search)
  └─ Raw Stream Hook: term.on.key (press | repeat | release, with held_keys & held_ms; veto/remap/reply)
  └─ Fast-Path Check:
       ├─ Key unbound in active layers/gestures AND no pending combo/chord/armed-hold?
       │    └─ IMMEDIATE encode_xkb_key -> PTY (0 ms overhead)
       └─ Otherwise -> GestureEngine.step(ev, active_ctx, now_ms) -> vec[GestureAction]:
            ├─ ACT_EMIT_KEY(evdev, mods, utf32, phase)     -- flush deferred tap / remapped key to PTY
            ├─ ACT_RUN_BUILTIN(action, param, param_int)   -- built-in terminal action
            ├─ ACT_INVOKE_LUA(cb_id, GestureEvent)         -- Lua trigger / arm / progress / release / cancel
            ├─ ACT_LAYER_PUSH / POP / SET                  -- momentary, one-shot, or locked layer change
            ├─ ACT_SUPPRESS_REPEAT(evdev)                  -- hold back OS/Wayland auto-repeat
            ├─ ACT_SEND_PTY(bytes)                         -- direct escape/text/macro emission
            └─ ACT_EMIT_HOOK(kind, payload)                -- chord_pending / hold_progress / mode_change
  └─ timerfd expiry -> GestureEngine.tick(now_ms) -> same vec[GestureAction]
```

---

## 3. Complete Gesture & Keybinding Taxonomy

### 3.1 Long-Press / Hold-for-Duration & Multi-Stage Holds
- **Single-threshold hold**: Hold key `K` for `ms` (e.g. `3000` ms):
  - `fire = "on_threshold"` (default): fires the instant `elapsed_ms >= ms` while the key is still down (great for visual feedback, entering armed mode, or closing/resetting without waiting for release).
  - `fire = "on_release"`: waits until key release, then triggers if `held_ms >= ms` (great for destructive confirmation or distinguishing short vs long hold on release).
- **Multi-stage holds (`stages`)**: Ordered list of `{ ms, run, label? }` thresholds on a single hold:
  - Example: `500ms` ("Preview"), `1500ms` ("Reload"), `3000ms` ("Hard Reset").
  - `stage_mode = "each"` fires every stage as its timestamp is crossed; `stage_mode = "highest_on_release"` fires only the highest crossed stage when released (while still firing `on_stage_enter` for live HUD updates).
- **Live progress callback (`on_progress`)**:
  - Configurable `progress_interval_ms` (default `50ms`, only armed when `on_progress` or global `term.on.hold_progress` is registered).
  - Delivers `{ key, evdev, elapsed_ms, target_ms, ratio, stage_idx, stage_label }` so Lua can render a smooth progress bar in `term.ui.overlays` or animate a shader uniform.

### 3.2 Tap-Hold (Dual-Role Keys & Home-Row Mods)
Every bound key can behave differently when **tapped** vs **held** (QMK / ZMK / Kanata semantics):
- `tap`: action, `"passthrough"` (emit the original key), key remap string (`"esc"`), or Lua function.
- `hold`: action, layer activation (`{ layer = "nav" }`), virtual modifier (`{ mod = "ctrl" }`), armed hold table, or Lua function.
- **Decision flavors (`flavor`)**:
  - `"balanced"` (default, ZMK `balanced` / QMK permissive-hold): If another key `B` is pressed **and released** while `A` is held (even before `hold_ms`), `A` resolves immediately to `hold`. If `B` is pressed and `A` is released first (typing roll), `A` resolves to `tap` and both keys flush in exact order.
  - `"hold_preferred"`: Pressing any other key while `A` is down resolves `A` to `hold` immediately.
  - `"tap_preferred"`: Only time (`elapsed_ms >= hold_ms`) resolves `A` to `hold`; fast overlapping rolls always tap.
  - `"eager"`: Never delays the initial keypress (`defer = false`) — emits `A` immediately on press, and only triggers the hold action if `A` stays down for `hold_ms` (ideal for `hold(3s)` on keys where tap latency must be strictly 0 ms).
- **Quick-tap auto-repeat (`quick_tap_ms`)**: Tapping `A` and immediately pressing-and-holding `A` again within `quick_tap_ms` (e.g. `150ms`) repeats the `tap` key instead of activating `hold` (so holding `backspace` or `space` after a tap repeats normally, unless a `double_hold` binding overrides it).

### 3.3 Tap-Dance & Double-Hold (Tap-Then-Hold)
Full QMK Tap-Dance matrix: every tap count `n = 1, 2, 3, ...` can independently define BOTH a **tap** outcome (released before `hold_ms`) AND a **hold** outcome (held `>= hold_ms` on the `n`-th press):
- `1× tap` → action A
- `1× hold(T)` → action B
- `2× tap` (double-tap) → action C
- `2× hold(T)` (**double-hold / tap-then-hold**) → action D (and can even be an **armed hold + sub-key**!)
- `3× tap` / `3× hold(T)` → action E / F
- Configurable `tap_window_ms` (default `250ms`) between consecutive presses.
- **Early resolution**: If no higher tap count exists (e.g. only `1×` and `2×` are bound), the `2×` tap resolves immediately on the 2nd release without waiting for `tap_window_ms`.

### 3.4 Simultaneous Combos & Dual-Key Hold
Supports both **simultaneous tap combos** and **simultaneous dual/N-key holds**:
- **Combo detection (`window_ms`, default `40ms`)**: Pressing keys `{ k1, k2, ... }` (2 to 4 keys) in any order within `window_ms` enters the combo state without emitting individual keys.
- **Combo tap vs. combo hold**:
  - Release before `hold_ms` → fires `on_tap` (e.g. `j + k` → `Esc`, `d + f` → Command Palette).
  - Keep all combo keys held for `hold_ms` (e.g. `1500ms` or `3000ms`) → fires `on_hold` (**simultaneous dual-key hold**!), with optional `stages`, `on_progress`, and **armed sub-keys** (`keys = { ... }` while the pair stays held!).
  - If only `k1` is pressed and `window_ms` expires (or an unrelated key is pressed), `k1` flushes cleanly as a normal keypress in exact timestamp order.

### 3.5 Armed Hold + Sub-Key / Sub-Chord ("Hold 3s + Another Key")
First-class support for **quasi-modes** and **timed armed holds**:
- **Instant quasi-mode (`ms = 0` or `ms = 200`)**: While holding `A`, pressing `B`, `C`, or a chord `g > t` runs sub-bindings; releasing `A` exits the quasi-mode.
- **Timed armed hold (`ms = 3000`)**:
  1. Press `A` → progress ticks run (optional HUD: `"Hold A: 1.8s / 3.0s"`).
  2. At `3000ms` → `A` transitions to **ARMED**; fires `on_arm(ev)`.
  3. While `A` remains held in ARMED state:
     - Pressing any key `B` (or chord `B > C`, or mouse wheel/click!) matches the armed sub-table `keys = { ... }`.
     - Optional `multi = true` (default `true`): keep holding `A` to press multiple sub-keys (`B`, then `C`, then `D`) before releasing `A`; or `multi = false` to disarm after the first sub-key.
     - Optional `fallback = "swallow" | "passthrough" | function(ev)` for unbound keys pressed while armed.
  4. Releasing `A`:
     - If no sub-key was pressed while armed: optionally fires `on_trigger` (so "hold 3s alone" and "hold 3s + B" can coexist on the same key!).
     - Always fires `on_release({ held_ms, armed, sub_keys_fired })` to clean up HUD overlays.
- **Composable**: Works on single keys, modifier+keys (`ctrl+a` held 3s + `x`), bare modifiers (`rshift` held 3s + `k`), double-holds (`2x+hold(2s):esc + r`), and simultaneous combos (`hold(j+k, 1s) + l`)!

### 3.6 Chords, Mixed Sequences & Which-Key Hints
- Extends existing `KeybindState` sequences (`a > b > c`) so **any step in a sequence** can be:
  - A standard stroke (`ctrl+a`)
  - A multi-tap (`2x:space`)
  - A hold (`hold(1s):k`)
  - A combo (`combo(j+k)`)
  - An armed hold (`hold(3s):a + b`)
- **Per-step timeout** (`timeout_ms`, default `cfg.chord_timeout_ms`), `esc` cancel, and **`term.on.chord_pending(ev)`** delivering `{ prefix, next_keys = { { key, desc }, ... }, timeout_ms }` for instant Which-Key overlays.

### 3.7 Bare Modifiers & Left/Right Modifier Distinction
- Wayland `wl_keyboard::key` and KMS evdev send press/release for every physical modifier key (`KEY_LCTRL=29`, `KEY_RCTRL=97`, `KEY_LSHIFT=42`, `KEY_RSHIFT=54`, `KEY_LALT=56`, `KEY_RALT=100`, `KEY_LMETA=125`, `KEY_RMETA=126`, `KEY_CAPSLOCK=58`).
- Key parser adds explicit names: `lctrl`, `rctrl`, `lshift`, `rshift`, `lalt`, `ralt`, `lsuper`/`lmeta`, `rsuper`/`rmeta`, `caps`/`capslock`, `menu`, `compose`, `f13`..`f24`.
- **Clean bare-modifier tap detection**: A bare modifier tap (e.g. `tap:lshift` or `2x:lctrl`) only triggers if **no other key was pressed** between the modifier's press and release! Normal `Shift+A` typing never falsely triggers a bare `lshift` tap.
- **Modifier hold without breaking combos**: `hold(2s):rshift` only fires if `rshift` is held for 2s with no intervening key (or can be configured as an armed hold: hold `rshift` 2s, then press `t`).

### 3.8 Layers, Modes & Context Guards (`when`)
- **Layer stack (`term.layers` / `term.modes`)**:
  - `momentary`: pushed on key/hold press, popped automatically on release.
  - `oneshot`: pushed on tap, popped after next handled (or any) keypress, with optional `timeout_ms`.
  - `locked`: stays active until `term.input.pop_layer()` / `Esc` / exit binding; supports `timeout_ms` auto-exit and `on_enter` / `on_exit` hooks.
  - `transparent = true` (default for layers) falls through unbound keys to lower layers / base table; `transparent = false` (default for strict modes) swallows or runs `on_unmatched`.
- **Per-binding & per-layer context predicates (`when`)**:
  - Fast FOL-evaluated declarative table (0 Lua overhead when unmatched!):
    ```lua
    when = {
      alt_screen = false,      -- or true
      fg_proc = "nvim",        -- string, glob, or list { "nvim", "vim" }
      not_fg_proc = "nvim",
      shell = "oslo",
      in_mux = true,
      has_selection = true,
      focused = true,
      layer = "nav",
      cwd_match = "*/tools/*",
    }
    ```
  - Plus arbitrary Lua predicate `when = function(ctx) return ... end` for complex logic.

### 3.9 Key + Pointer / Wheel / Pinch Hybrids
Because `GestureEngine` tracks the live `held_keys` bitset and armed holds, [mouse.fol](file:///home/bresilla/data/code/tools/term/src/backend/wayland/mouse.fol) and [dispatch.fol](file:///home/bresilla/data/code/tools/term/src/backend/wayland/dispatch.fol) can match pointer events against currently held keys:
- `hold:z + wheel_up` / `wheel_down` → zoom font smoothly while `z` is held (without typing `z`!).
- `hold(1s):o + wheel_up` → adjust window opacity.
- `hold:space + left_click` → custom action at `(col, row)`.
- Exposed in Lua via `keys = { wheel_up = ..., wheel_down = ..., left_click = ..., right_click = ..., middle_click = ... }` inside any hold/armed-hold spec or `term.mouse_maps`.

### 3.10 Macros, Key Remapping & Synthetic Input
- **Key remap**: `remap = "esc"` or `remap = "ctrl+w"` (re-encodes through XKB + Kitty keyboard protocol accurately, including press/repeat/release).
- **Timed macros**:
  - `term.input.record_start(name)` / `term.input.record_stop()` — captures keystrokes + optional inter-key delays.
  - `term.input.play_macro(name, { speed = 1.0, instant = false })` — plays back via `timerfd` or instantaneously.
- **Synthetic input**: `term.input.send_key(spec, phase?)`, `term.input.send_text(str)`, `term.input.press_mod(mod)` / `release_mod(mod)`.

---

## 4. Full Hook & Interception Lifecycle

### 4.1 Raw Keystream Hook (`term.on.key`)
Upgraded to fire on **press, repeat, AND release** (with optional filter so fast path skips Lua if no hook wants release/repeat):

```lua
term.on.key({ phases = { "press", "release" } }, function(ev)
  -- ev = {
  --   evdev = 1,                  -- Linux evdev scancode
  --   key = "esc",                -- canonical key name
  --   text = "",                  -- UTF-8 text from XKB
  --   codepoint = 27,             -- XKB UTF-32
  --   unshifted = 27,             -- level-0 codepoint
  --   mods = 0,                   -- bitmask (plus ev.ctrl, ev.shift, ev.alt, ev.super)
  --   phase = "press",            -- "press" | "repeat" | "release"
  --   pressed = true,             -- backwards-compat alias
  --   time_ms = 1796846500123,    -- monotonic ms
  --   held_ms = 0,                -- duration since press (non-zero on repeat/release)
  --   tap_count = 1,              -- consecutive tap count on this key
  --   held_keys = { esc = 0, lctrl = 412 }, -- map of all currently held keys -> elapsed_ms
  --   layer = "",                 -- active layer/mode name
  -- }
  -- Return values:
  --   nil / true              -> continue to gesture engine & normal dispatch
  --   false / "swallow"       -> consume event
  --   { reply = "\x1b[A" }    -> consume & write bytes to PTY
  --   { remap = "ctrl+c" }    -> replace keystroke before gesture/PTY dispatch
end)
```

### 4.2 Gesture Lifecycle & HUD Hooks
- **Per-binding hooks**: `on_press`, `on_tap`, `on_arm`, `on_stage`, `on_progress`, `on_trigger`, `on_subkey`, `on_release`, `on_cancel`.
- **Global observer hooks** (for universal HUDs, keycast OSDs, or Which-Key popups):
  - `term.on.gesture_start(ev)` — temporal gesture/hold/combo started tracking.
  - `term.on.hold_progress(ev)` — periodic progress tick `{ id, key, elapsed_ms, target_ms, ratio, armed, stage }`.
  - `term.on.gesture_match(ev)` — gesture resolved `{ id, kind, key, elapsed_ms, tap_count, sub_key }`.
  - `term.on.gesture_cancel(ev)` — gesture cancelled `{ id, reason = "released_early" | "interrupted" | "focus_lost" | "timeout" }`.
  - `term.on.chord_pending(ev)` — chord/armed-hold awaiting next key `{ prefix, candidates, timeout_ms }`.
  - `term.on.layer_change(ev)` — `{ prev, next, stack, kind }`.

---

## 5. String DSL & Structured Lua API (`require("term")`)

Users get **both** a compact string shorthand inside `term.keys[...]` AND full structured builders under `term.keys.*`:

### 5.1 String Shorthand Syntax (in `term.keys["..."] = ...`)
Extends [keybind_parse.fol](file:///home/bresilla/data/code/tools/term/src/core/input/keybind_parse.fol) cleanly while staying 100% backwards compatible:

| Shorthand | Meaning |
|---|---|
| `hold(3s):esc` | Hold `esc` for 3000ms (fires on threshold) |
| `hold(3s,release):esc` | Hold `esc` for 3000ms, fire on release |
| `hold(3s,eager):ctrl+q` | Non-blocking hold (no tap deferral) |
| `tap:lshift` | Bare `lshift` tap (no other key pressed) |
| `2x:lctrl` / `3x:esc` | Double-tap / triple-tap within `tap_window_ms` |
| `2x+hold(2s):esc` | **Double-hold**: tap once, press again & hold 2s |
| `combo(j+k)` | Simultaneous tap of `j` and `k` within `40ms` |
| `combo(j+k,hold=1500ms)` | **Dual-key hold**: hold `j` + `k` together for 1.5s |
| `hold(3s):space+k` | **Armed hold + key**: hold `space` 3s, then press `k` |
| `hold(3s):space+g>t` | **Armed hold + chord**: hold `space` 3s, then `g > t` |
| `hold(200ms):z+wheel_up` | **Key hold + scroll**: hold `z` and scroll up |
| `2x:space>hold(1s):r` | **Mixed sequence**: double-tap `space`, then hold `r` 1s |
| `nav/hold(500ms):h` | Scoped to layer/mode `nav` |

### 5.2 Structured Lua API (`term.keys.*`, `term.layers.*`, `term.input.*`)
```lua
-- Bind a single key with arbitrary tap / hold / tap-dance / multi-stage / armed sub-keys
local id = term.keys.bind("space", {
  id = "space_master",           -- optional stable ID for override / unbind / reload
  layer = nil,                   -- nil = base, or "nav" / { "nav", "copy" }
  desc = "Space leader & armed hold",
  when = { alt_screen = false }, -- fast FOL guard or function(ctx)
  flavor = "balanced",           -- "balanced" | "hold_preferred" | "tap_preferred" | "eager"
  physical = false,              -- match physical evdev instead of XKB logical key
  defer = true,                  -- buffer initial press until tap/hold resolves
  tap_window_ms = 250,
  quick_tap_ms = 150,
  require_prior_idle_ms = 0,     -- typing-streak guard (e.g. 120ms for home-row mods)

  tap = "passthrough",           -- action string | function | "passthrough" | { remap = ... }
  double_tap = "toggle_command_palette",
  taps = {                       -- full Tap-Dance table (overrides tap/double_tap for index N)
    [1] = { tap = "passthrough", hold_ms = 300, hold = { layer = "nav", momentary = true } },
    [2] = { tap = "toggle_command_palette", hold_ms = 2000, hold = function() ... end },
  },

  hold = {
    ms = 3000,
    fire = "on_threshold",       -- "on_threshold" | "on_release"
    progress_interval_ms = 50,
    multi = true,                -- allow multiple sub-keys while held
    stages = {
      { ms = 1000, label = "Half", run = function(ev) ... end },
      { ms = 3000, label = "Armed", arm = true },
    },
    on_press = function(ev) ... end,
    on_progress = function(ev) ... end,
    on_arm = function(ev) ... end,
    on_trigger = function(ev) ... end,
    on_release = function(ev) ... end,
    on_cancel = function(ev) ... end,
    keys = {                     -- sub-keys / chords / pointer events while armed
      k = "clear_screen",
      r = "reload_config",
      ["g>t"] = "next_tab",
      wheel_up = "increase_font_size",
      wheel_down = "decrease_font_size",
    },
  },
})

-- Simultaneous multi-key combo & dual-key hold
term.keys.combo({ "j", "k" }, {
  id = "jk_combo",
  window_ms = 40,
  hold_ms = 1500,
  require_prior_idle_ms = 100,
  when = { alt_screen = false },
  on_tap = { remap = "esc" },
  on_progress = function(ev) ... end,
  on_hold = "toggle_command_palette",
  keys = { ... },                -- optional sub-keys while combo stays held!
})

-- Declarative layers (momentary / one-shot / locked)
term.layers.nav = {
  transparent = true,            -- unbound keys fall through
  timeout_ms = 0,
  on_enter = function() term.ui.overlays.layer = { text = " NAV ", anchor = "top-right" } end,
  on_exit = function() term.ui.overlays.layer = nil end,
  keys = {
    h = { remap = "left" },
    j = { remap = "down" },
    k = { remap = "up" },
    l = { remap = "right" },
    esc = function() term.input.pop_layer() end,
  },
}

-- Dynamic management & introspection
term.keys.unbind(id)
term.keys.list()                 -- active bindings + descriptions
term.input.held_keys()           -- live map { key_name = held_ms }
term.input.active_layers()       -- live layer stack
term.input.push_layer(name, opts)
term.input.pop_layer()
term.input.clear_layers()
term.input.send_key(spec, phase)
term.input.record_start(name) / term.input.record_stop() / term.input.play_macro(name, opts)
```

---

## 6. Deterministic FOL Gesture State Machine Design

### 6.1 Zero-Latency Fast Path & Key Index Bitmask
To guarantee zero performance regression on normal typing:
- `GestureTable` precomputes a 4×64-bit (`vec[int]` of 4 words, covering evdev `0..255`) bitmask `temporal_evdev_bits` + `combo_evdev_bits` + `release_hook_wanted: bol`.
- On every `EV_KEY_PRESS`:
  1. Always update `HeldKeyTable` (`held[evdev] = { down = true, pressed_ms = now_ms, ... }`, O(1) array index — takes nanoseconds).
  2. If `active_holds == 0 and pending_taps == 0 and pending_combos == 0 and pending_chord == 0 and not has_layer_bindings and not bit_test(temporal_evdev_bits, evdev) and not has_key_hook`:
     - **Immediate bypass**: jump directly to legacy `KeybindState.match_key` → `encode_xkb_key` → PTY.

### 6.2 Decision Flavors, Typing-Streak Guard & Deferral Queue
To make home-row mods (`a/s/d/f`), SpaceFN (`space` tap/hold), and `j+k` combos feel crisp instead of sluggish:
- **Typing-streak guard (`require_prior_idle_ms`)**:
  - Track `last_non_mod_typing_ms`. If `now_ms - last_non_mod_typing_ms < spec.require_prior_idle_ms`, skip deferral and resolve immediately as `tap` / passthrough! Eliminates accidental misfires while typing fast prose or code.
- **FIFO Deferral Queue (`deferred_events: vec[DeferredKey]`)**:
  - When a press enters a pending tap-hold, tap-dance, or combo window, we push `{ evdev, unshifted_cp, utf32, mods, pressed_ms, released, released_ms }` into `deferred_events` (max 16 slots).
  - If the gesture **matches**, its participating deferred events are consumed (dropped).
  - If the gesture **cancels / falls back to tap**, the deferred events flush **in exact chronological order**, encoding both press (and release, if already released and Kitty `KITTY_REPORT_EVENTS` is active) to the PTY.
- **Permissive-hold / Balanced resolution**:
  - If `A` is in `PENDING_TAP_HOLD` (`flavor == BALANCED`) and `B` is pressed then released while `A` is still down: `A` resolves to `HOLD` immediately (even before `hold_ms`), and `B` dispatches against `A`'s hold layer/modifier!
  - If `A` is released before `B` is released (normal typing roll): `A` resolves to `TAP`, flushes `A` to PTY, then flushes/dispatches `B` normally.

### 6.3 Edge Cases: Auto-Repeat, Focus Loss, VT Switch, Kitty `CSI u`
1. **Auto-repeat suppression**: Whenever an evdev key has an active `PendingHold` / `ArmedHold` / `PendingCombo`, the backend skips arming `repeat_fd` (Wayland) and drops `KMS_EV_KEY_REPEAT` (KMS) for that key. If the gesture later resolves to `quick_tap_repeat` or `passthrough` while still held, `repeat_fd` is armed cleanly.
2. **Focus loss (`wl_keyboard::leave` / `KMS_EV_SEAT_DISABLED`)**:
   - Calls `gesture_eng.reset_on_focus_loss(now_ms)`:
     - Cancels every active hold/combo/tap-dance and fires `on_cancel({ reason = "focus_lost" })` so overlays clear.
     - Pops all `momentary` layers and clears virtual held modifiers.
     - Clears `HeldKeyTable` and disarms `repeat_fd`.
3. **Virtual modifiers from Tap-Hold**:
   - Holding a key bound to `{ mod = "ctrl" }` sets a `virtual_mods` bitmask in `GestureEngine` that is OR'd with `client.mods` before XKB/keybind/PTY encoding, and cleared on release or focus loss.
4. **Kitty keyboard protocol parity**:
   - Deferred tap flush checks `screen.kitty_kbd_flags`; if `KITTY_REPORT_EVENTS` is active and the key was already released while buffered, both `KEY_EV_PRESS` and `KEY_EV_RELEASE` CSI u sequences are emitted in order.
   - Remapped keys (`{ remap = "esc" }`) resolve target `(evdev, mods, cp)` and encode through the same `encode_xkb_key` / `encode_kitty_key` pipeline.

### 6.4 Timer Integration (`timerfd` — Zero Polling)
In [tick.fol](file:///home/bresilla/data/code/tools/term/src/core/lua/runtime/tick.fol), `LuaLiveEngine.arm_next_timer(now_ms)` already folds:
- Watch debounce deadlines
- Lua timer deadlines (`term.timer.*`)
- Toast expiration
- Async spawn polling (`30ms`)

We simply fold **one more deadline**:
```fol
var g_ms: int = self.gestures.nearest_deadline_ms(now_ms);
if (g_ms >= 0 and (next_ms < 0 or g_ms < next_ms)) { next_ms = g_ms; } else {};
```
When `timer_fd` wakes in `handle_fd_vm`:
- Call `self.gestures.tick(now_ms)` → drains any expired hold thresholds, multi-stage crossings, progress tick intervals, tap-dance timeouts, combo windows, chord timeouts, layer timeouts, and macro playback steps.
- Execute resulting `GestureAction`s (invoke Lua callbacks, push `HostTx`, flush deferred keys to PTY, re-arm `timer_fd`).

---

## 7. FOL Folder Hierarchy & Data Structures

Clean modular expansion under `src/core/input/gesture/` (zero bloat in existing files, strict split-borrow safety):

```text
src/core/input/
├── lib.fol                    # Existing key/mod constants (add helper key_name <-> evdev bidirectional map)
├── keybind.fol                # Existing fast single-stroke/chord table (preserved)
├── keybind_parse.fol          # Extended to parse DSL shorthands (hold(), 2x:, combo(), lctrl/rshift, etc.)
├── keybind_fmt.fol            # Formatter updated for gesture specs
├── kitty_kbd.fol              # Existing Kitty CSI u encoder
├── mouse.fol / mouse_map.fol  # Existing mouse maps + held-key condition matching
└── gesture/                   # NEW FOL package: pure deterministic temporal gesture engine
    ├── lib.fol                # GestureSpec, GestureTable, GestureState, GestureAction, HeldKeyTable, bitmasks
    ├── compile.fol            # Compile DSL + Lua specs -> GestureTable, conflict/shadow resolution, bitmask build
    ├── machine.fol            # Core press/release/pointer/focus_loss state machine (tap-hold, tap-dance, combo, armed-hold)
    ├── timer.fol              # nearest_deadline_ms(now_ms) & tick(now_ms) (thresholds, stages, progress, windows)
    ├── layers.fol             # Momentary / one-shot / locked layer stack + virtual modifiers + context guard eval
    └── macro.fol              # Macro recorder & timed playback queue

src/core/lua/
├── api/
│   ├── prelude.fol            # Add term.keys.{bind,combo,unbind,list}, term.layers, term.input.*, new term.on.* hooks
│   ├── gesture_sync.fol       # NEW: sync GestureSpec & LayerSpec from Luna VM -> FOL GestureTable; dispatch GestureEvent
│   └── interceptors.fol       # Upgrade intercept_key() with press/repeat/release, held_keys, held_ms, remap
├── runtime/
│   ├── lib.fol                # Add `gestures: lgest::GestureEngine` to LuaLiveEngine
│   ├── split.fol              # Wire gestures.tick() into timer_fd handler + gesture RPC inspection
│   └── apply.fol              # Handle OP_LAYER_CMD, OP_MACRO_CMD, OP_SEND_KEY_PHASE
└── tx/
    └── lib.fol                # Add OP_LAYER_CMD, OP_GESTURE_CMD HostOp kinds

src/backend/
├── wayland/
│   ├── dispatch.fol           # Route EV_KEY_PRESS, EV_KEY_RELEASE, wheel/mouse, focus_loss through GestureEngine
│   ├── gpu.fol / lib.fol      # Flush GestureActions (PTY bytes, repeat suppression, Lua Tx, redraw)
│   └── protocol/events.fol    # Emit explicit EV_FOCUS_OUT on wl_keyboard::leave (opcode 2)
└── kms/
    ├── gpu.fol / lib.fol      # Identical GestureEngine wiring on KMS_EV_KEY_PRESS/RELEASE/REPEAT & SEAT_DISABLED
    └── lua_bridge.fol         # KMS gesture action applicator
```

### Core FOL Data Structures (`src/core/input/gesture/lib.fol`)

```fol
con[exp] GEST_HOLD: int        = 1;  // single or multi-stage hold / armed hold
con[exp] GEST_TAP_HOLD: int    = 2;  // dual-role tap vs hold
con[exp] GEST_TAP_DANCE: int   = 3;  // N-tap + N-tap-then-hold (double-hold)
con[exp] GEST_COMBO: int       = 4;  // simultaneous N-key tap or dual-key hold
con[exp] GEST_BARE_MOD: int    = 5;  // bare modifier tap / multi-tap / hold
con[exp] GEST_SEQUENCE: int    = 6;  // mixed sequence step chain

con[exp] FLAVOR_BALANCED: int      = 0;
con[exp] FLAVOR_HOLD_PREFERRED: int = 1;
con[exp] FLAVOR_TAP_PREFERRED: int  = 2;
con[exp] FLAVOR_EAGER: int          = 3;

typ[exp] ContextGuard: rec = {
    alt_screen: int,           // -1 = any, 0 = false, 1 = true
    in_mux: int,               // -1 = any, 0 = false, 1 = true
    has_selection: int,        // -1 = any, 0 = false, 1 = true
    fg_procs: vec[str],        // match any if non-empty
    not_fg_procs: vec[str],    // reject if matches
    shell: str,
    cwd_glob: str,
    lua_pred_cb: int,          // optional Lua when(ctx) callback id
};

typ[exp] HoldStage: rec = {
    threshold_ms: int,
    label: str,
    arm: bol,
    action: int,
    param: str,
    cb_id: int,
};

typ[exp] TapSlot: rec = {
    tap_count: int,            // 1, 2, 3, ...
    tap_action: int,
    tap_param: str,
    tap_cb: int,
    tap_passthrough: bol,
    tap_remap_evdev: int,
    tap_remap_mods: int,
    hold_ms: int,              // > 0 enables tap-then-hold (e.g. tap_count=2 -> double-hold!)
    hold_fire_on_release: bol,
    hold_action: int,
    hold_param: str,
    hold_cb: int,
    hold_layer: str,
    hold_mod: int,
    arm_on_hold: bol,
};

typ[exp] SubKeyBind: rec = {
    trigger_evdev: int,        // or pointer pseudo-code (BTN_LEFT, WHEEL_UP, WHEEL_DOWN)
    trigger_mods: int,
    trigger_cp: int,
    chord_evdevs: vec[int],    // supports multi-step sub-chords while armed!
    action: int,
    param: str,
    cb_id: int,
    remap_evdev: int,
    remap_mods: int,
};

typ[exp] GestureSpec: rec = {
    id: str,
    kind: int,
    layer: str,                // "" = base layer
    flavor: int,
    physical: bol,
    defer: bol,
    trigger_evdevs: vec[int],  // length 1 for single key, 2..4 for combo / dual-key hold
    trigger_mods: int,
    trigger_cp: int,
    tap_window_ms: int,
    combo_window_ms: int,
    quick_tap_ms: int,
    prior_idle_ms: int,
    progress_interval_ms: int,
    multi_subkey: bol,
    guard: ContextGuard,
    taps: vec[TapSlot],
    stages: vec[HoldStage],
    subkeys: vec[SubKeyBind],
    on_press_cb: int,
    on_arm_cb: int,
    on_progress_cb: int,
    on_release_cb: int,
    on_cancel_cb: int,
};
```

---

## 8. Backend Integration (Wayland + KMS Parity)

### Wayland (`src/backend/wayland/`)
1. [protocol/events.fol](file:///home/bresilla/data/code/tools/term/src/backend/wayland/protocol/events.fol):
   - Add `EV_FOCUS_OUT` pushed on `wl_keyboard::leave` (opcode 2), alongside `self.focused = false`.
2. [dispatch.fol](file:///home/bresilla/data/code/tools/term/src/backend/wayland/dispatch.fol):
   - Build a small `GestureContext` snapshot (`in_alt`, `fg_proc`, `shell`, `in_mux`, `has_sel`, `cwd`) from `ctx.screen` + `lua_live.last_proc`.
   - On `EV_KEY_PRESS`:
     - Fire `term.on.key` (`phase = "press"`, with `held_keys`).
     - Run `lua_live.gestures.on_key_press(...)` → apply returned `GestureAction`s (flush/remap/run/suppress-repeat/arm-timer).
     - Fall through to legacy `kb_state.match_key` + `encode_xkb_key` if not consumed.
   - On `EV_KEY_RELEASE`:
     - Fire `term.on.key` (`phase = "release"`, with `held_ms` & `held_keys`).
     - Run `lua_live.gestures.on_key_release(...)` → resolve tap vs hold, release momentary layers / armed holds, fire `on_release`, flush deferred tap if needed.
   - On `EV_MOUSE_BUTTON` / `EV_MOUSE_WHEEL` / `EV_MOUSE_WHEEL_120`:
     - Check `lua_live.gestures.on_pointer_event(...)` first so `hold(key) + wheel/click` intercepts cleanly before scrollback/selection.
   - On `EV_FOCUS_OUT`:
     - Call `lua_live.gestures.reset_on_focus_loss(now_ms)` and disarm `repeat_fd`.
3. [gpu.fol](file:///home/bresilla/data/code/tools/term/src/backend/wayland/gpu.fol) & [lib.fol](file:///home/bresilla/data/code/tools/term/src/backend/wayland/lib.fol):
   - Arm `lua_live.timer_fd` after any gesture state transition; execute `GestureAction`s returned from `handle_fd_vm(timer_fd)` (including PTY writes for deferred tap flushes!).

### KMS (`src/backend/kms/`)
- Mirror the exact same `on_key_press`, `on_key_release`, `KMS_EV_KEY_REPEAT` suppression, `KMS_EV_SEAT_DISABLED` focus-loss reset, and `timer_fd` tick dispatch in [kms/gpu.fol](file:///home/bresilla/data/code/tools/term/src/backend/kms/gpu.fol) and [kms/lib.fol](file:///home/bresilla/data/code/tools/term/src/backend/kms/lib.fol).

---

## 9. Live RPC & Introspection (`term api`)

Extend [server.fol](file:///home/bresilla/data/code/tools/term/src/core/lua/rpc/server.fol) with 3 small safe verbs (great for debugging, status bars, and automated live testing!):
- `term api keys` → JSON list of active bindings, layers, and currently held keys (`{ held_keys, active_layers, armed, bindings_count }`).
- `term api layer '"nav"'` / `term api layer 'null'` → push/pop/query active input layer externally (e.g. from `hexe` or `oslo`).
- `term api send_key '"esc"' '"press"'` (optional test/automation verb, gated or local-UID-verified like `send_text`) → injects synthetic press/release through `GestureEngine` so even live Wayland E2E tests can verify 3-second holds, double-holds, and combos deterministically!

---

## 10. Real-World `init.lua` Recipes

### Recipe 1 — Hold `Esc` 3s to Force-Close with Live Progress Overlay
```lua
local term = require("term")

term.keys.bind("esc", {
  tap = "passthrough",
  flavor = "eager", -- 0ms latency on normal Esc taps in nvim!
  hold = {
    ms = 3000,
    progress_interval_ms = 50,
    on_progress = function(ev)
      if ev.elapsed_ms < 250 then return end
      local bars = math.floor(ev.ratio * 10)
      local meter = string.rep("#", bars) .. string.rep("-", 10 - bars)
      term.ui.overlays.esc_hold = {
        text = string.format(" Close [%s] %.1fs ", meter, ev.elapsed_ms / 1000),
        anchor = "bottom-right",
      }
    end,
    on_trigger = function() term.win.close(true) end,
    on_cancel = function() term.ui.overlays.esc_hold = nil end,
    on_release = function() term.ui.overlays.esc_hold = nil end,
  },
})
```

### Recipe 2 — Double-Hold (`tap + hold 2s`) & Dual-Key Hold (`j + k` 1.5s)
```lua
-- Double-press & hold Ctrl+R for 2s -> hard terminal reset; single tap -> reload config
term.keys.bind("ctrl+r", {
  taps = {
    [1] = { tap = "reload_config" },
    [2] = { hold_ms = 2000, hold = function() term.screen.reset(true) end },
  },
})

-- Press j+k together -> Esc; hold j+k together for 1.5s -> Command Palette
term.keys.combo({ "j", "k" }, {
  window_ms = 40,
  hold_ms = 1500,
  require_prior_idle_ms = 120,
  when = { alt_screen = false },
  on_tap = { remap = "esc" },
  on_hold = "toggle_command_palette",
})
```

### Recipe 3 — Hold `Space` 3s (Armed) + Another Key / Chord / Scroll
```lua
term.keys.bind("space", {
  tap = "passthrough",
  flavor = "balanced",
  require_prior_idle_ms = 120,
  hold = {
    ms = 3000,
    on_arm = function()
      term.ui.overlays.armed = { text = " ARMED: [k]lear [r]eload [g>t]ab [wheel]zoom ", anchor = "top" }
    end,
    on_release = function() term.ui.overlays.armed = nil end,
    on_cancel = function() term.ui.overlays.armed = nil end,
    keys = {
      k = "clear_screen",
      r = "reload_config",
      ["g>t"] = "next_tab",
      wheel_up = "increase_font_size",
      wheel_down = "decrease_font_size",
    },
  },
})
```

### Recipe 4 — Bare Left/Right Modifiers + Multi-Stage Hold
```lua
term.keys.bind("lshift", {
  tap = function() term.ui.toast("Left Shift tapped") end,
  double_tap = "toggle_command_palette",
})

term.keys.bind("rctrl", {
  hold = {
    stages = {
      { ms = 800,  label = "Dim",   run = function() term.win.set_opacity(0.75) end },
      { ms = 2000, label = "Glass", run = function() term.win.set_opacity(0.45) end },
      { ms = 3000, label = "Reset", run = function() term.win.set_opacity(1.0) end },
    },
  },
})
```

### Recipe 5 — Universal Which-Key Popup via Global Hooks
```lua
term.on.chord_pending(function(ev)
  local parts = {}
  for _, c in ipairs(ev.candidates or {}) do
    parts[#parts + 1] = c.key .. ":" .. (c.desc or "")
  end
  term.ui.overlays.which_key = {
    text = " " .. ev.prefix .. " -> " .. table.concat(parts, "  ") .. " ",
    anchor = "bottom",
  }
end)
term.on.gesture_match(function() term.ui.overlays.which_key = nil end)
term.on.gesture_cancel(function() term.ui.overlays.which_key = nil end)
```

---

## 11. Phased Implementation & Verification Plan

### Phase 1 — Core FOL Gesture Engine (`src/core/input/gesture/`)
- Add canonical `key_name <-> evdev` map including `lctrl`/`rctrl`/`lshift`/`rshift`/`lalt`/`ralt`/`lsuper`/`rsuper`/`caps`/`f13..f24`.
- Implement `HeldKeyTable`, `GestureSpec`, `GestureTable` with `temporal_evdev_bits` zero-latency fast path.
- Implement `GestureEngine` state machine:
  - Single & multi-stage holds (`on_threshold`, `on_release`, `on_progress`).
  - Tap-Hold (`balanced`, `hold_preferred`, `tap_preferred`, `eager`, `quick_tap_ms`, `require_prior_idle_ms`) + FIFO deferral queue.
  - Tap-Dance & Double-Hold (`taps[n].tap` and `taps[n].hold_ms`).
  - Simultaneous 2–4 key combos & dual-key holds (`window_ms` + `hold_ms`).
  - Armed holds + sub-key / sub-chord / pointer-hybrid tables (`multi` mode).
  - Momentary / one-shot / locked layers + virtual modifiers + `ContextGuard` evaluator.
  - Deterministic `nearest_deadline_ms(now_ms)` & `tick(now_ms)`.
- Unit tests in `test/gesture.fol` using synthetic timestamps (no sleeps!):
  - 3s hold threshold & release modes, multi-stage crossings, progress ticks, early cancel.
  - Double-tap & double-hold (`tap` + `hold 2s`), early release vs full hold.
  - Dual-key simultaneous tap (`j+k`) & dual-key hold (`j+k` held 1.5s), non-combo typing roll order preservation.
  - Armed hold (`3s`) + sub-key + sub-chord + `wheel_up` + release cleanup.
  - Bare modifier tap (`lshift` alone fires; `lshift + a` does not).
  - Typing-streak guard (`require_prior_idle_ms`), focus-loss reset, and 0-latency fast-path check.

### Phase 2 — DSL Parser & Lua Bridge (`src/core/input/keybind_parse.fol`, `src/core/lua/`)
- Extend `keybind_parse.fol` for `hold(...)`, `Nx:`, `Nx+hold(...)`, `combo(...)`, `hold(...):a+b`, and L/R modifier names.
- Add `term.keys.{bind,combo,unbind,list}`, `term.layers`, `term.input.*`, upgraded `term.on.key` (press/repeat/release + `held_keys` + `remap`), and global gesture hooks in `prelude.fol` + `gesture_sync.fol`.
- Integrate `gestures` into `LuaLiveEngine` (`arm_next_timer`, `handle_fd_vm` on `timer_fd`, `reload_vm_only`).
- Add Macro recorder & timed playback (`macro.fol`).
- Add Lua integration tests in `test/lua_gesture.fol`.

### Phase 3 — Wayland + KMS Backend Wiring & Live Verification
- Emit `EV_FOCUS_OUT` on `wl_keyboard::leave` in `protocol/events.fol`.
- Wire `GestureEngine` into Wayland (`dispatch.fol`, `mouse.fol`, `gpu.fol`, `lib.fol`) and KMS (`kms/gpu.fol`, `kms/lib.fol`, `kms/lua_bridge.fol`) with repeat suppression and Kitty `CSI u` deferred-flush parity.
- Add live `term api` verbs (`keys`, `layer`, `send_key`).
- Run `oslo make fmt && oslo make verify` (`failures: 0`), rebuild `.fol/install/bin/term`, and run a live Wayland E2E test verifying:
  - Cold start & typing latency unchanged (~100ms launch, 0ms fast path on unbound keys).
  - Live 3s hold (tested with shorter ms + full timerfd wakeup), progress overlay updates, double-hold, dual-key hold, armed hold + sub-key, bare modifier tap, and clean focus-loss cancellation.
