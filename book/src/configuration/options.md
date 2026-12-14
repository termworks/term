# Configuration Options Reference

Every configuration field below is valid inside `init.lua` (`local term = require("term")`), and every scalar option also works on the CLI via `-o key=val` or `--<key>=<val>`.

## Root Fields

| Field | Type / Values | Default |
|---|---|---|
| `term.title` | `str` | `"term"` |
| `term.class` (`app_class`) | `str` (Wayland `app_id`) | `"term"` |
| `term.shell` | `str` (empty = `$SHELL`) | `""` |
| `term.shell_integration` | `str \| bool` (`true`=`"enabled"`, `false`=`"disabled"`) | `"enabled"` |
| `term.term` | `str` (`"auto"` -> `xterm-term` or `xterm-256color`) | `"auto"` |
| `term.working_directory` | `str` (`~` expanded) | `""` |
| `term.theme` | `str` (`"name"` or `"dark:A,light:B"`) or `{ dark, light }` | `""` |
| `term.width`, `term.height` | `int` (`128..7680`) | `960`, `600` |
| `term.padding` | `int` (`0..128`) | `12` |
| `term.opacity` | `0..100 \| 0.0..1.0` | `100` |
| `term.chord_timeout_ms` | `int` (`100..10000`) | `1500` |
| `term.notify_on_command_finish` | `int ms \| float sec \| false \| "5s"` | `0` (off) |

## `term.font`

| Field | Type / Values | Default |
|---|---|---|
| `family` | `str` | `"monospace"` |
| `size` | `int` (`8..72`) | `15` |
| `bold`, `italic`, `bold_italic` | `str` (`"auto"`, family, or `"postscript_name=..."`) | `"auto"` |
| `features` | `str \| {str...} \| false` | `"calt,liga"` |
| `variations` (`variation`) | `str \| false` | `""` |
| `disable_ligatures` | `bool \| "never" \| "cursor" \| "always"` | `"never"` |
| `force_ltr` | `bool` | `false` |
| `adjust_cell_w`, `adjust_cell_h` | `int` (`-16..32`) | `0` |
| `adjust_baseline` | `int` (`-16..16`) | `0` |
| `box_drawing_scale` | `str` (4 floats: `"0.1 1.0 1.5 2.0"`) | `"0.1 1.0 1.5 2.0"` |
| `undercurl_style` | `"thin-sparse" \| "thin-dense" \| "thick-sparse" \| "thick-dense"` | `"thin-sparse"` |
| `underline_exclusion` | `bool` (cut underline behind descenders) | `true` |
| `modify_font` | `str` (`"cell_width\|cell_height\|baseline\|underline_position\|underline_thickness\|strikethrough_position\|strikethrough_thickness <int>"`) | `0` |
| `symbol_map` | `{ ["U+E000-U+F8FF"] = "NerdFont" } \| {str...} \| false` | `""` |
| `narrow_symbols` | `{ ["U+..."] = 1 } \| false` | `""` |

## `term.colors`

| Field | Type / Values | Default |
|---|---|---|
| `bg`, `fg`, `cursor` | `"#RRGGBB"` | `#0e1015`, `#d8dee9`, `#d8dee9` |
| `cursor_text` | `"#RRGGBB" \| false \| "none"` | unset |
| `selection_bg`, `selection_fg` | `"#RRGGBB"` | unset (`#2e3b52` fallback) |
| `bold` | `"#RRGGBB" \| false \| "none"` | unset |
| `bold_is_bright` | `bool` | `false` |
| `faint_opacity` | `0..100 \| 0.0..1.0` | `50` |
| `minimum_contrast` | `1.0..21.0` (WCAG ratio) | `1.0` |
| `text_gamma` | `0.3..2.5` (or `"linear"`, `"legacy"`, `"platform"`, `"crisp"`) | `1.0` |
| `text_composition_strategy` | `"legacy" \| "platform" \| "linear" \| "crisp" \| "<gamma> [contrast]"` | `1.0 0` |
| `text_fg_override_threshold` | `"0" \| "none" \| "<ratio>" \| "<pct>%"` | `0` |
| `palette_generate` | `"fixed" \| "semantic" \| "legacy"` | `"fixed"` |
| `url_color` | `"#RRGGBB"` | `#0087bd` |
| `mark1`, `mark2`, `mark3` | `"#RRGGBB"` (marker backgrounds) | `#9ece6a`, `#7aa2f7`, `#bb9af7` |
| `mark1_fg`, `mark2_fg`, `mark3_fg` | `"#RRGGBB"` | `#0e1015` |
| `transparent_bg` | `{ "#RRGGBB", ... }` (up to 7 slots) | `{}` |
| `palette` | `{ [0..255] = "#RRGGBB" }` (0-indexed) | theme/ANSI defaults |

## `term.cursor`

| Field | Type / Values | Default |
|---|---|---|
| `shape` | `"block" \| "underline" \| "bar" \| "beam"` | `"block"` |
| `shape_unfocused` | `"hollow" \| "block" \| "beam" \| "underline" \| "unchanged"` | `"hollow"` |
| `beam_thickness` | `0.5..20.0` (px) | `1.5` |
| `underline_thickness` | `0.5..20.0` (px) | `2.0` |
| `blink_interval` | `int ms \| "<dur> [easing]"` (`0` disables blink) | `530ms`, `"ease-in-out"` |
| `opacity` | `0..100 \| 0.0..1.0` | `100` |
| `invert_fg_bg` | `bool` | `false` |
| `stop_blinking_after` | `int` (`0..3600` sec; `0` = never stop) | `0` |
| `click_to_move` | `bool` (click inside prompt to move cursor) | `true` |
| `trail` | `int ms` (`0..10000`, `0` = off) | `0` |
| `trail_decay` | `{ fast, slow }` (`fast >= 10ms`) | `{ 100, 400 }` |
| `trail_start_threshold` | `int` (`0..100` cells) | `2` |
| `trail_color` | `"#RRGGBB" \| "none"` | unset (uses cursor color) |

## `term.window`

| Field | Type / Values | Default |
|---|---|---|
| `width`, `height` | `int` (`128..7680`) | `960`, `600` |
| `padding` | `int` (`0..128`) | `12` |
| `padding_width` | `str` (CSS 1/2/3/4 space-separated ints) | unset |
| `placement_strategy` | `"top-left" \| "top" \| "top-right" \| "left" \| "center" \| "right" \| "bottom-left" \| "bottom" \| "bottom-right"` | `"center"` |
| `padding_balance`, `padding_extend` | `bool` | `false`, `false` |
| `remember_size`, `hide_decorations` | `bool` | `true`, `false` |
| `resize_debounce_time`, `resize_in_steps` | duration, `bool` | `100ms`, `false` |
| `start_as` | `"normal" \| "fullscreen" \| "maximized" \| "minimized" \| "hidden"` | `"normal"` |
| `grab_keyboard` | `bool` | `false` |
| `opacity`, `dynamic_opacity`, `blur` | `0..100`, `bool`, `bool` | `100`, `true`, `true` |
| `background_image` | `str \| false` (`~` expanded) | `""` |
| `background_image_layout` | `"contain" \| "cover" \| "stretch" \| "tile" \| "mirror-tiled" \| "clamped" \| "centered" \| "cscaled"` | `"cover"` |
| `background_image_linear` | `bool` | `false` |
| `background_image_opacity`, `background_tint`, `background_tint_gaps` | `0..100 \| 0.0..1.0` | `100`, `0`, `100` |
| `inactive_text_alpha` | `10..100 \| 0.1..1.0` | `100` |
| `confirm_close`, `alert_on_bell` | `bool` | `true`, `true` |
| `progress_bar` | `bool \| "top" \| "bottom" \| "left" \| "right" \| "hidden"` | `"top"` |
| `scrollbar` | `bool \| "auto" \| "always" \| "never" \| "scrolled" \| "hovered" \| "scrolled-and-hovered"` | `"auto"` |
| `shaders` | `{ path1, ... }` (up to 8 GLSL files or `builtin:<name>`) | `{}` |
| `shader_animation` | `bool \| "false" \| "true" \| "focused" \| "always"` | `"true"` |

## `term.bell`, `term.selection`, `term.clipboard`, `term.scrollback`

- **`term.bell`**: `audio` (`true`), `visual_duration` (`0..5000ms`, default `0`), `visual_color` (`"#RRGGBB"|false`), `command` (`"none"`), `path` (`"none"`), `linux_theme` (`"__custom"`).
- **`term.selection`**: `word_chars` (`"_-./~:"`), `clear_on_typing` (`true`), `clear_on_copy` (`false`), `copy_on_select` (`"clipboard"` | `"primary"` | `"off"` | `bool`).
- **`term.clipboard`**: `read` (`false`), `write` (`true`), `paste_protection` (`true`), `paste_confirm_large` (`false`), `quote_urls_at_prompt` (`true`), `trim_trailing_spaces` (`false`).
- **`term.scrollback`**: `lines` (`2000`), `pager` (`"less -R +G"`), `pager_history_size` (`0` MB), `fill_enlarged_window` (`false`), `pixel_scroll` (`false`), `momentum_scroll` (`true`).

## `term.mouse`, `term.hints`, `term.scrollbar`, `term.logo`, `term.performance`

- **`term.mouse`**: `hide_while_typing` (`false`), `hide_wait` (`"3000ms"`), `shift_capture` (`true`), `click_repeat_interval` (`420` ms), `scroll_multiplier` (`3`), `wheel_scroll_multiplier` (`5.0`), `wheel_scroll_min_lines` (`1`), `touch_scroll_multiplier` (`1.0`), `url_style` (`"curly"`), `open_url_with` (`"default"`), `url_prefixes`, `detect_urls` (`true`), `url_excluded_characters` (`""`), `underline_hyperlinks` (`"hover"` | `"always"` | `"never"`), `show_hyperlink_targets` (`"always"`), `pointer_shape_when_grabbed` (`"arrow"`), `default_pointer_shape` (`"beam"`), `pointer_shape_when_dragging` (`"beam"`), `drag_threshold` (`4`).
- **`term.hints`**: `alphabet` (`"asdfghjklqwertyuiopzxcvbnm"`), `link_previews` (`true`), `links` (`{}`), `open_actions` (`{}`), `sources` (`{}`).
- **`term.scrollbar`**: `mode` (`"auto"`), `width` (`0.5`), `hover_width` (`1.0`), `handle_opacity` (`50`), `radius` (`0.3`), `gap` (`0.1`), `min_handle_height` (`1.0`), `hitbox_expansion` (`0.5`), `track_opacity` (`0`), `track_hover_opacity` (`10`), `handle_color`, `track_color`, `interactive` (`true`), `jump_on_click` (`true`).
- **`term.logo`**: `path` (`""`), `position` (`"bottom-right"`), `alpha` (`50`), `scale` (`"0 0"`).
- **`term.performance`**: `repaint_delay` (`10` ms), `input_delay` (`3` ms), `sync_to_monitor` (`true`).

## `term.ipc`, `term.quick`, `term.instance`, `term.file_transfer`, `term.advanced`, `term.shortcuts`, `term.env`

- **`term.ipc`**: `allow_remote_control` (`"no"` | `"yes"` | `"socket-only"` | `"password"`), `listen_on` (`""` | `"auto"` | `"unix:/path"` | `"unix:@name"`), `password` (`""`).
- **`term.quick`**: `enabled` (`false`), `panel` (`false`), `edge` (`"top"` | `"bottom"` | `"left"` | `"right"` | `"center"`), `layer` (`"overlay"` | `"top"` | `"bottom"` | `"background"`), `exclusive_zone` (`0`), `margin` (`0` or `{top,right,bottom,left}`), `keyboard` (`"on_demand"` | `"exclusive"` | `"none"`), `namespace` (`"term-quick"`), `width` (`0`), `height` (`0`).
- **`term.instance`**: `single_instance` (`false`), `group` (`""`), `mode` (`"tab"` | `"window"`), `systemd_scope` (`false`), `memory_high` (`""`), `memory_max` (`""`), `tasks_max` (`0`).
- **`term.file_transfer`**: `allow` (`"ask"` | `"allow"` | `"deny"`), `dir` (`""` -> `~/Downloads`).
- **`term.advanced`**: `editor` (`"."`), `close_on_child_death` (`false`), `exe_search_path` (`""`), `auto_reload_config` (`1000ms`), `clipboard_control`, `clipboard_max_size` (`512` MB), `allow_hyperlinks` (`"yes"`), `allow_cloning` (`"ask"`), `clone_source_strategies`, `terminfo_type` (`"path"`), `forward_stdio` (`false`), `wayland_titlebar_color` (`"system"`), `wayland_enable_ime` (`true`), `filter_notifications` (`{}`), `file_transfer_bypass` (`{}`).
- **`term.shortcuts`**: `kitty_mod` (`"ctrl+shift"`), `remap_modifiers` (`""`), `action_aliases` (`{}`), `kitten_aliases` (`{}`).
- **`term.env`**: `{ VAR = "value", REMOVE_ME = false }`.

## Native UI Overlays (`term.menu`, `term.toast`, `term.popover`, `term.pill`)

Every `OSC 44500–44503` native frosted-glass UI surface is fully themeable in Lua (colors, borders, opacity, blur, radius, and proportional spacing scale) with identical GPU and CPU fallback rendering.

### `term.menu` (`OSC 44500`)

| Key | Type / Values | Default |
| --- | --- | --- |
| `enabled` | `bool` | `true` |
| `accent` | `"#RRGGBB"` | `"#7aa2f7"` |
| `bg`, `bg_alt` | `"#RRGGBB"` (top / bottom gradient surface) | `"#1b1f30"`, `"#131622"` |
| `fg`, `fg_dim` | `"#RRGGBB"` (primary / secondary text) | `"#dce2f8"`, `"#7f88ab"` |
| `border`, `border_width` | `"#RRGGBB"` (unset = `accent`), `0..4` px | `accent`, `2` |
| `selection_bg`, `selection_fg` | `"#RRGGBB"` | `"#2d3c68"`, `"#ffffff"` |
| `danger` | `"#RRGGBB"` (`danger=1` confirm accent) | `"#f7768e"` |
| `hint_bg`, `hint_fg` | `"#RRGGBB"` (`kind=hints` badge fill/text) | `accent`, `"#11131e"` |
| `blur`, `scrim`, `radius` | `0..48` px, `0..100` %, `0..32` px | `14`, `48`, `12` |
| `opacity`, `padding` | `0..100 \| 0.0..1.0`, `50..200` % | `94`, `100` |
| `max_width`, `max_rows` | `24..240` cols, `3..40` rows | `72`, `12` |

### `term.toast` (`OSC 44501`)

| Key | Type / Values | Default |
| --- | --- | --- |
| `enabled` | `bool` | `true` |
| `in_terminal` | `"auto" \| "always" \| "kms" \| "never"` | `"auto"` |
| `anchor` | `"top-right" \| "bottom-right" \| "top-left" \| "bottom-left" \| "top-center" \| "bottom-center"` | `"top-right"` |
| `ttl`, `max_visible`, `blur` | `0..600000` ms, `1..8`, `0..48` px | `4000`, `5`, `10` |
| `bg`, `bg_alt`, `fg`, `fg_dim` | `"#RRGGBB"` | `"#1c2033"`, `"#141726"`, `"#f0f4ff"`, `"#b8c2e8"` |
| `accent` (`info_color`), `ok_color`, `warn_color`, `error_color` | `"#RRGGBB"` | `"#7aa2f7"`, `"#9ece6a"`, `"#e0af68"`, `"#f7768e"` |
| `border_width`, `radius`, `opacity`, `padding` | `0..4` px, `0..32` px, `0..100 \| 0.0..1.0`, `50..200` % | `1`, `10`, `93`, `100` |

### `term.popover` (`OSC 44502`)

| Key | Type / Values | Default |
| --- | --- | --- |
| `enabled` | `bool` | `true` |
| `accent`, `bg`, `bg_alt`, `fg`, `fg_dim` | `"#RRGGBB"` | `"#7aa2f7"`, `"#1a1e30"`, `"#131624"`, `"#c0caf5"`, `"#7f88ab"` |
| `code_bg`, `code_fg` | `"#RRGGBB"` (fenced & inline code blocks) | `"#10131f"`, `"#7dcfff"` |
| `border`, `border_width` | `"#RRGGBB"` (unset = `accent`), `0..4` px | `accent`, `1` |
| `radius`, `blur`, `opacity`, `padding` | `0..32` px, `0..48` px, `0..100 \| 0.0..1.0`, `50..200` % | `10`, `14`, `94`, `100` |
| `max_width`, `max_rows` | `20..140` cols, `3..40` rows | `58`, `16` |

### `term.pill` (`OSC 44503`)

| Key | Type / Values | Default |
| --- | --- | --- |
| `enabled` | `bool` | `true` |
| `anchor` | `"top-right" \| "bottom-right" \| "top-left" \| "bottom-left" \| "top-center" \| "bottom-center"` | `"top-right"` |
| `accent`, `bg`, `bg_alt`, `fg` | `"#RRGGBB"` | `"#7aa2f7"`, `"#1a1e30"`, `"#131624"`, `"#dce2f8"` |
| `border`, `border_width` | `"#RRGGBB"` (unset = `accent`), `0..4` px | `accent`, `1` |
| `blur`, `opacity`, `padding`, `max_pills` | `0..48` px, `0..100 \| 0.0..1.0`, `50..200` %, `1..24` | `12`, `92`, `100`, `12` |
