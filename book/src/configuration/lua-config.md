# Lua Configuration & Live Reload

![Animated live init.lua hot-reload via inotify](images/lua-config-reload-anim.webp)

![Config validation and resolved option inspection via +validate-config and +show-config](images/lua-config-validate.png)

`term` uses a **registration-style Lua 5.4 configuration API** (powered by `luna`): you `require("term")`, assign settings, register hooks/rules/keybinds, and return nothing.

```lua
-- ~/.config/term/init.lua
local term = require("term")

term.font.family = "Goku"
term.font.size = 13
term.window.padding = 24
term.theme = "tokyonight"

term.keys["ctrl+equal"] = "increase_font_size:1"
term.keys["ctrl+minus"] = "decrease_font_size:1"
term.keys["ctrl+0"] = "reset_font_size"
```

## Config Discovery & Precedence

1. **Default file**: `$XDG_CONFIG_HOME/term/init.lua` if `XDG_CONFIG_HOME` is set, otherwise `~/.config/term/init.lua`.
2. **CLI overrides**:
   - `-c PATH` / `--config PATH`: use an alternate file (`NONE`/`none` skips config & plugins).
   - `--clean`: skip `init.lua` and all plugins (`default_config()` only).
   - `--noplugin`: run `init.lua` only; skip `pack/*/start/*`, `plugin/**/*.lua`, and `after/plugin/**/*.lua`.
   - `-o key=val` / `--override key=val` and `--<key>=<val>`: applied **after** `init.lua` + plugins, and **replayed on every live reload**.
3. **Evaluation order**:
   1. Built-in defaults (`app::default_config()`)
   2. `init.lua` (text-only Lua `"t"`; binary bytecode is refused; errors are fatal at startup and abort hot-reload while preserving the previous working config)
   3. Plugins across `runtimepath` (`plugin/**/*.lua` recursively up to depth 8, sorted lexicographically; runtime errors are isolated and logged as `[plugin error]` unless running `+validate-config`)
   4. Theme resolution (`term.theme` + portal dark/light scheme; explicit `term.colors.*` fields always win over theme colors)
   5. CLI overrides (`-o` / `--<key>`)

## Neovim-Style `runtimepath` & Plugins

`term` builds `term.runtimepath` from existing directories in order:

1. `/etc/xdg/term`
2. `<config_dir>` (parent of active `init.lua`)
3. `<config_dir>/pack/<group>/start/<pkg>` (omitted under `--noplugin`)
4. `/usr/share/term/runtime`
5. `<root>/after` for each root above (so `after/plugin/**/*.lua` runs last)

`package.path` is populated with `<root>/lua/?.lua;<root>/lua/?/init.lua` for every `runtimepath` entry. Every `require()`d module is enforced text-only (`"t"`) and automatically tracked for hot-reload.

To install a plugin, drop any `.lua` file into `~/.config/term/plugin/` (or a package into `~/.config/term/pack/<group>/start/<name>/plugin/`).

## Read-Only Metadata & Reset Helpers

| Member | Type / Behavior |
|---|---|
| `term.version` | String version (e.g. `"0.3.13"`) |
| `term.config_dir` | Active config directory path |
| `term.runtimepath` | 1-indexed array of `runtimepath` roots |
| `term.clear_keys()` | Clears all default and previously registered `term.keys` bindings |
| `term.clear_mouse_maps()` | Clears all default and previously registered `term.mouse_maps` bindings |

## Strict Key Checking & Validation

Unknown fields assigned on `term.*` configuration tables are caught immediately (`check_known_keys`). Validate your entire config + plugins before restarting:

```bash
term +validate-config
term +show-config
```

## Live Reload

`term` supports zero-downtime live reload via:

- **Automatic `inotify` watching**: Watches `<config_dir>`, `<config_dir>/lua`, every visited `plugin/**` directory, parent directories of all `require()`d modules, and the user themes directory (`IN_CLOSE_WRITE | IN_MOVED_TO | IN_CREATE` on `.lua`/`.conf` and `init.lua`).
- **Signals**: `kill -USR1 <pid>` or `kill -USR2 <pid>`.
- **Keybinding / IPC / Lua**: `Ctrl+Shift+R` (`reload_config`), `term @ load-config`, `term.win.reload()`, or `term api reload`.

Reload lifecycle:
1. Fires `term.on.before_reload({ path })`.
2. Evaluates a fresh Lua VM from `default_config()`. If an error occurs, prints the `file:line: message` diagnostic and **keeps the previous config and VM untouched**.
3. Replays CLI overrides and current D-Bus portal color scheme.
4. Swaps VM & live engine, fires `term.on.reload({ path })`, reloads changed fonts/shaders/keybinds/mouse maps, and updates `inotify` directories.
