# Wayland & DRM/KMS Backends

## Pure-FOL Wayland Client (`src/backend/wayland/protocol/`)

`term` speaks the Wayland binary wire protocol directly over `$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY` (including `SCM_RIGHTS` FD passing and split-read FD preservation), with zero `libwayland-client` dependency.

### Supported Wayland Globals & Protocols

| Category | Protocols |
|---|---|
| **Core & Buffers** | `wl_compositor`, `wl_shm`, `wl_subcompositor`, `zwp_linux_dmabuf_v1` (v3+), `wp_single_pixel_buffer_manager_v1` |
| **Window Management** | `xdg_wm_base` / `xdg_toplevel`, `zxdg_decoration_manager_v1` (SSD), `zwlr_layer_shell_v1` (`--quick-terminal` / `--panel`), `xdg_activation_v1`, `xdg_toplevel_icon_v1`, `xdg_toplevel_tag_v1`, `xdg_toplevel_drag_v1` |
| **HiDPI & Outputs** | `wl_output`, `zxdg_output_manager_v1`, `wp_fractional_scale_manager_v1` (120-based scale), `wp_viewporter` |
| **Input & IME** | `wl_seat` (keyboard, pointer, touch), `wp_cursor_shape_manager_v1` (36 shapes for OSC 22), `zwp_text_input_manager_v3` (IME preedit & cursor rect), `zwp_pointer_gestures_v1` (pinch zoom & swipe scroll), `zwp_pointer_constraints_v1`, `zwp_relative_pointer_manager_v1`, `zwp_keyboard_shortcuts_inhibit_manager_v1` (`--grab-keyboard`), `zwp_tablet_manager_v2` |
| **Clipboard & DnD** | `wl_data_device_manager` (multi-MIME clipboard & bidirectional drag-and-drop for OSC 52 / 5522 / 72), `zwp_primary_selection_device_manager_v1` |
| **Desktop Polish** | `xdg_system_bell_v1`, `org_kde_kwin_blur_manager`, `ext_background_effect_manager_v1`, `zwp_idle_inhibit_manager_v1` |

### Quick-Terminal & Panel Mode (`zwlr_layer_shell_v1`)

Launch a slide-down dropdown terminal or docked panel on wlroots/Hyprland/Sway/Niri compositors:

```bash
term --quick-terminal --edge=top --layer=overlay --margin="12 64" --width=1200 --height=420
term --panel --edge=bottom --exclusive-zone=32 --height=32
```

Configure permanently via `term.quick` in `init.lua`.

### Single-Instance Mode & Systemd Scopes

- **`-1` / `--single-instance`** (`term.instance.single_instance = true`): Connects to abstract socket `@term-si-<uid>` (or `@term-si-<uid>-<group>` with `term.instance.group`). If an instance is already listening, forwards `--cwd`, `--title`, and `exec_args` to open a new tab (`mode = "tab"`) or window (`mode = "window"`).
- **`--systemd-scope`** (`term.instance.systemd_scope = true`): Wraps the spawned shell in `systemd-run --user --scope --quiet --collect`, optionally enforcing `memory_high`, `memory_max`, and `tasks_max`.

## DRM/KMS Console Backend (`--kms`, `src/backend/kms/`)

`term --kms` runs directly on a Linux virtual terminal without Wayland or X11:

- Acquires DRM/evdev device access cleanly via **`libseat`** (supporting `seatd` and `systemd-logind`, including VT switching with `Ctrl+Alt+F1..F12`).
- Discovers connected monitors and input devices via **`libudev`** + **`libdrm`**.
- Renders via GBM/EGL/GLES3 page-flips (`pgpu::open_kms`) with automatic fallback to double-buffered DRM dumb buffers (`kms_event_loop`) and 8×16 bitmap fallback (`kms_loop_no_face`).
- Supports `--login` (spawns `/bin/login`) and `--vt N`, plus full Lua configuration, live reload, and Lua hooks.
