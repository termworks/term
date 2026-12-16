# Keybindings & Built-in Actions

![Animated Command Palette (Ctrl+Shift+P) and Keyboard Hints (Ctrl+Shift+O) overlays](images/keybindings-palette-anim.webp)

## Binding Syntax

Assign bindings in `init.lua` via `term.keys`:

```lua
term.keys["ctrl+shift+c"] = "copy_to_clipboard"
term.keys["ctrl+equal"] = "increase_font_size:1"
term.keys["ctrl+shift+t"] = false -- unbind default

-- Lua closure binding
term.keys["ctrl+alt+p"] = function(ev)
  term.ui.toast("CWD: " .. term.win.cwd())
end
```

Full LHS syntax:

```text
[table/][performable:|unconsumed:|physical:]trigger[>chord2[>chord3...]]
```

- **Flags**:
  - `performable:` — if the action cannot perform (e.g. `copy_to_clipboard` with no selection), pass the key through to the PTY.
  - `unconsumed:` — run the action **and** forward the key to the PTY.
  - `physical:` — match by physical Linux evdev scancode instead of layout-translated codepoint.
- **Modifiers**: `shift`, `ctrl`/`control`, `alt`/`opt`/`option`, `super`/`cmd`/`win`/`logo`, `hyper`, `meta` (CapsLock and NumLock are ignored during matching).
- **Special key names**: `esc`, `enter`/`return`/`cr`, `tab`, `backspace`/`bs`, `space`, `up`/`down`/`left`/`right`, `home`, `end`, `page_up`/`pgup`, `page_down`/`pgdn`, `insert`/`ins`, `delete`/`del`, `f1`..`f24`, `equal`, `plus`, `minus`, `left_bracket`, `right_bracket`, `backslash`, `slash`, `comma`, `period`, `semicolon`, `apostrophe`, `grave`, `kp_0`..`kp_9`, `kp_add`/`subtract`/`multiply`/`divide`/`enter`/`decimal`/`equal`, `lctrl`/`rctrl`/`lshift`/`rshift`/`lalt`/`ralt`/`lsuper`/`rsuper`, `caps`, `numlock`, `scrolllock`, `menu`, `compose`, `pause`, `print`, or `0x<hex>`.
- Call `term.clear_keys()` before defining your own bindings to wipe all built-in defaults.

## Default Keybindings

| Shortcut | Action |
|---|---|
| `ctrl+shift+c` / `ctrl+shift+v` | `copy_to_clipboard` / `paste_from_clipboard` |
| `shift+insert` | `paste_from_selection` |
| `ctrl+[shift+]equal`, `ctrl+[shift+]plus`, `ctrl+[shift+]kp_add` | `increase_font_size` |
| `ctrl+[shift+]minus`, `ctrl+[shift+]kp_subtract` | `decrease_font_size` |
| `ctrl+0`, `ctrl+kp_0`, `ctrl+shift+backspace` | `reset_font_size` |
| `shift+page_up` / `shift+page_down` | `scroll_page_up` / `scroll_page_down` |
| `shift+home` / `shift+end` | `scroll_to_top` / `scroll_to_bottom` |
| `ctrl+shift+up` / `ctrl+shift+down` | `scroll_to_prompt:-1` / `scroll_to_prompt:1` |
| `ctrl+shift+f` | `start_search` |
| `ctrl+shift+o` | `hints` |
| `ctrl+shift+g` | `select_last_output` |
| `ctrl+shift+h` | `write_scrollback_file:open` |
| `ctrl+shift+e` / `ctrl+shift+z` | `open_scrollback_pager` / `show_last_command_output` |
| `ctrl+shift+left_bracket` / `right_bracket` / `backslash` | `decrease_opacity:5` / `increase_opacity:5` / `reset_opacity` |
| `ctrl+shift+t` / `w` / `ctrl+tab` / `ctrl+shift+tab` | `new_tab` / `close_tab` / `next_tab` / `prev_tab` |
| `ctrl+shift+i` / `ctrl+shift+p` | `toggle_inspector` / `toggle_command_palette` |
| `ctrl+shift+b` | `toggle_instant_replay` |
| `ctrl+shift+r` | `reload_config` |

## Complete Built-in Actions (47)

- **Clipboard**: `copy_to_clipboard`, `paste_from_clipboard`, `paste_from_selection`
- **Font zoom**: `increase_font_size[:step]` (`zoom_in`), `decrease_font_size[:step]` (`zoom_out`), `reset_font_size` (`zoom_reset`)
- **Scrolling & prompts**: `scroll_page_up`, `scroll_page_down`, `scroll_page_lines:<N>`, `scroll_to_top`, `scroll_to_bottom`, `scroll_to_prompt[:prev|next|N]` (`jump_prompt`), `select_last_output`, `write_scrollback_file[:open|copy|paste|plain]`, `open_scrollback_pager[:output]` (`show_scrollback`), `show_last_command_output`
- **Search, hints & markers**: `start_search[:regex]` (`open_search`), `search_next`, `search_prev`, `hints[:url|path|hash|ip|line|regex|<lua_src>[:open|copy|insert[:regex]]]`, `toggle_marker:<slot>:<pattern>`, `remove_marker[:slot]`, `scroll_to_mark[:prev|next]`
- **Opacity & appearance**: `increase_opacity[:delta]`, `decrease_opacity[:delta]`, `reset_opacity`, `set_background_opacity:<0..100>`
- **Tabs & window**: `new_tab`, `close_tab`, `next_tab`, `prev_tab`, `goto_tab:<1..N>`, `close_window` (`quit`), `clear_screen`, `reset`, `reload_config`, `toggle_inspector`, `toggle_command_palette`, `toggle_instant_replay` (`instant_replay`, `replay`)
- **Key tables**: `activate_key_table:<name>`, `activate_key_table_once:<name>`, `deactivate_key_table`, `deactivate_all_key_tables` (stack depth 16)
- **Raw PTY injection**: `text:<escaped>`, `csi:<escaped>`, `esc:<escaped>` (supports `\n`, `\r`, `\t`, `\e`, `\\`, `\xHH`)
- **Extensibility**: `lua_action:<name>` (`action:<name>`, `lua_key`), `unbind` (`ignore`)

For temporal holds, multi-stage holds, tap-dance, combos, armed sub-keys, layers, and macros, see [Temporal Gesture Engine](gestures.md).
