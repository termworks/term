# Wayland & DRM/KMS Backends

## Pure-FOL Wayland Client (`src/backend/wayland/protocol/`)

`term` speaks the Wayland binary wire protocol directly over `$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY` (including `SCM_RIGHTS` FD passing and split-read FD preservation), with zero `libwayland-client` dependency.

### Supported Wayland Globals & Protocols

| Category | Protocols |
|---|---|
| **Core & Buffers** | `wl_compositor`, `wl_shm`, `wl_subcompositor`, `zwp_linux_dmabuf_v1` (v3+), `wp_single_pixel_buffer_manager_v1` |
| **Window Management** | `xdg_wm_base` / `xdg_toplevel`, `zxdg_decoration_manager_v1` (SSD), `zwlr_layer_shell_v1` (`--quick-terminal` / `--panel`), `xdg_activation_v1`, `xdg_toplevel_icon_v1`, `xdg_toplevel_tag_v1`, `xdg_toplevel_drag_v1` |
| **HiDPI & Outputs** | `wl_output`, `zxdg_output_manager_v1`, `wp_fractional_scale_manager_v1` (120-based scale), `wp_viewporter`, `wp_presentation` (v1/v2 hardware vblank feedback & scanout-deadline pacing) |
| **Input & IME** | `wl_seat` (keyboard, pointer, touch), `wp_cursor_shape_manager_v1` (36 shapes for OSC 22), `zwp_text_input_manager_v3` (IME preedit & cursor rect), `zwp_pointer_gestures_v1` (pinch zoom & swipe scroll), `zwp_pointer_constraints_v1`, `zwp_relative_pointer_manager_v1`, `zwp_keyboard_shortcuts_inhibit_manager_v1` (`--grab-keyboard`), `zwp_tablet_manager_v2` |
| **Clipboard & DnD** | `wl_data_device_manager` (multi-MIME clipboard & bidirectional drag-and-drop for OSC 52 / 5522 / 72), `zwp_primary_selection_device_manager_v1` |
| **Desktop Polish** | `xdg_system_bell_v1`, `org_kde_kwin_blur_manager`, `ext_background_effect_manager_v1`, `zwp_idle_inhibit_manager_v1` |

### Scanout-Deadline Frame Pacing (`wp_presentation`)

`term` binds Wayland's `wp_presentation` (v1/v2) protocol (`src/backend/wayland/protocol/presentation.fol`) and requests `wp_presentation_feedback` on every DMA-BUF and SHM commit. Combined with `wl_output.mode` fallback on VRR compositors and an exponential moving average of GPU render time (`render_ema_us`), `term` schedules non-interactive frames to start just before the next vblank deadline (`next_vblank - render_ema - safety_margin`) so frames arrive fresh at scanout, while active typing (`< 50 ms`) bypasses waiting completely for minimum keystroke latency.

Live presentation telemetry is exposed via `term @ ls` (and `debug_rendering`):

**Before (`v0.8.6` — fixed `repaint_delay_ms`, no vblank feedback):**

![Before wp_presentation: fixed repaint delay without hardware vblank telemetry](images/wp-presentation-before.png)

**After (`wp_presentation` scanout-deadline pacing + live compositor telemetry):**

![After wp_presentation: hardware vblank clock, 60 Hz refresh, 0.79 ms render EMA, and 3.4 ms commit-to-scanout latency](images/wp-presentation-after.png)

### Per-Pixel Kinetic Scrollback & Dynamic GPU-Contention SHM Fallback

- **Per-Pixel Kinetic Scrollback (`src/core/app/kinetic.fol`)**: Consumes high-resolution Wayland `wl_pointer.axis` / `axis_value120` events and touchpad `axis_stop` releases to drive critically-damped inertial scrollback physics (`KineticScroll`) paced by `wp_presentation` refresh intervals. Sub-pixel offsets stream directly into the GPU shader `u_scroll_px` while integer `cell_h` carries seamlessly advance `view_offset` across row boundaries and settle crisply onto integer pixel lines at rest. Configurable via `term.wayland.kinetic_scroll = true` (default).
- **Dynamic GPU-Contention CPU Fallback (`GpuFallbackState`)**: Monitors per-frame GPU render + `wp_linux_drm_syncobj_v1` wait durations against `2 × refresh_ns`. After 3 consecutive stalled interactive frames under `term.wayland.gpu_contention_fallback = "auto"` (or unconditionally under `"always"`), `term` cleanly detaches `wp_linux_drm_syncobj_surface_v1` and switches the active `wl_surface` to double-buffered `wl_shm` CPU rendering (`draw_screen_mmap_ft`) **without recreating `xdg_toplevel` or dropping the PTY**, periodically probing GPU health to re-attach explicit sync and return to DMA-BUF rendering once load subsides. Live status (`render_backend`, `gpu_stalls`, `fallback_switches`, `shm_frames`, `kinetic_active`, `kinetic_vel_px_s`) is exposed in `term @ ls`.

**Before (discrete cell-step scrollback without kinetic coast or live `wl_shm` contention fallback):**

![Before kinetic scroll and dynamic SHM fallback](images/kinetic-fallback-before.png)

**After (live `wl_shm` CPU fallback active on the GPU `wl_surface` + per-pixel kinetic scrollback engine):**

![After kinetic scroll and dynamic SHM fallback](images/kinetic-fallback-after.png)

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

`term --kms` runs directly on bare-metal Linux DRM/KMS without X11 or Wayland — with full GPU acceleration (`GBM + EGL + GLES3`), FreeType/`buzz` shaping, OSC 44200–44204 v2 multi-layer compositing (including 13-tap Gaussian backdrop blur), OSC 44103/44104/44105/44300/44800, OSC 66, and Kitty Graphics Protocol.

### Four Clean Operating Modes

| Mode | Command | When It Starts | What Appears on Screen |
|---|---|---|---|
| **0. Zero-Handover `initrd` Console** | `@term --kms --console --attach-sock /run/term-kms/attach.sock` + `term +attach-pty` | Inside `systemd` `initrd` right when DRM loads | Kernel `fbcon` is silenced (`fbcon=map:9`). One continuous `@term` PID survives `switch-root` with full GLES3 GPU, streams live `initrd` + stage-2 `systemd` `[  OK  ]` logs, and hot-attaches real-rootfs `agetty`/login via `SCM_RIGHTS` with zero flicker |
| **1. Early-Boot `systemd` Console** | `term --kms --console` *(+ optional `--kmsg`)* | Early in `sysinit.target` / right after DRM loads | Captures live `/dev/console` writes via `TIOCCONS` so real `systemd` `[  OK  ]` logs stream live inside `term --kms`, with full GLES3/OSC/Kitty graphics available even during boot, then transitions into login |
| **2. Clean Post-`systemd` TTY** | `term --kms [--login]` | After `multi-user.target` (replacing `getty@tty1`) | Leaves `fbcon` live during `systemd` boot, initializes XKB & fonts before `KD_GRAPHICS`, and performs a single-frame atomic cut straight into a clean login screen with zero black gap |
| **3. Desktop Wayland** | `term` | Inside a Wayland compositor | Pure-FOL Wayland client sharing the same GLES3 renderer and lazy shader pipeline |

### Mode 0: Zero-Handover `initrd` → Real-Rootfs Console (`@term` + `--attach-sock` + `+attach-pty`)

See the dedicated chapter **[Zero-Handover `initrd` Boot Console (`@term`)](zero-handover-initrd.md)** for the full architecture diagram, live VM boot recording, NixOS `boot.initrd.systemd` module, and bare-metal troubleshooting notes.

![Zero-handover @term initrd boot: initrd @term surviving switch_root with live systemd TIOCCONS logs, SCM_RIGHTS login, Kitty Graphics, and OSC 44200](images/kms-initrd-zero-handover.webp)

For systems with `systemd`-in-`initrd` (e.g. NixOS `boot.initrd.systemd.enable = true`), `term` can replace kernel `fbcon` completely from the moment DRM initializes in `initrd` all the way into your logged-in real-rootfs shell with **one continuous PID and zero handover**:

1. **Silence `fbcon` while keeping `systemd` status output**: Pass `fbcon=map:9 systemd.show_status=yes vt.global_cursor_default=0` on the kernel command line so `fbcon` never binds to `fb0`, while `systemd` writes color-coded `[  OK  ]` status lines to `/dev/console` → `TIOCCONS` → `@term`.
2. **Survive `switch-root` (`argv[0] = "@term"`)**: Start `term` inside `initrd` via `ExecStart=@/path/to/term @term --kms --console --vt 1 --attach-sock /run/term-kms/attach.sock` with `IgnoreOnIsolate=yes` and `KillMode=none`, and install a matching `term-kms-console.service` unit in the real rootfs so real-rootfs `systemd` deserializes the already-running initrd PID as `active (running)` instead of stopping it.
3. **Hot-attach real-rootfs login over `/run` via `SCM_RIGHTS`** (`src/backend/kms/attach.fol`, `src/cli/attach_pty.fol`):
   - Because `/run` persists across `switch-root`, a real-rootfs `term-kms-attach.service` waits for `multi-user.target` and runs:
     ```bash
     term +attach-pty /run/term-kms/attach.sock -- \
       agetty --noclear --noreset --local-line --login-program /run/current-system/sw/bin/login - 38400 xterm-term
     ```
   - `@term` sends its exact KMS grid (`TERM_KMS_GRID cols rows px_w px_h`), receives the real-rootfs PTY master FD via `SCM_RIGHTS`, and binds it in-place with zero CRTC reset. On logout, `@term` stays alive and `Restart=always` on `term-kms-attach.service` immediately attaches a fresh `agetty` prompt.
   - *(On NixOS initrd, include `term`'s `dlopen` `/lib` directories, Mesa's `libEGL_mesa.so.0`/`gbm`/`dri`/`50_mesa.json`, `xkeyboard-config`, and your monospace font in `boot.initrd.systemd.storePaths`, with `__EGL_VENDOR_LIBRARY_DIRS`, `GBM_BACKENDS_PATH`, and `LIBGL_DRIVERS_PATH` pointing directly into the Nix store so frame 0 is GPU-accelerated.)*

### Mode 1: Early-Boot Live `systemd` Console (`--console` / `--kmsg`)

![Bare-metal DRM/KMS Mode 1: live systemd TIOCCONS boot stream, login, OSC 44200–44204 v2 frosted blur, and Kitty Graphics](images/kms-boot-console.webp)

**How it works under the hood** (`src/backend/kms/console.fol`, `src/platform/kms/lib.fol`):

1. **Auxiliary `TIOCCONS` PTY (`--console` / `--kms-console`)**:
   - `kms_console_open()` opens an auxiliary PTY sized to the KMS grid and invokes `ioctl(slave_fd, TIOCCONS, 0)` (kernel `0x541D`, requires `CAP_SYS_ADMIN` / root).
   - Linux redirects all user-space `/dev/console` writes — including `systemd` PID 1's `[  OK  ]` / `[FAILED]` boot status lines — into the auxiliary PTY master without interfering with the terminal's main shell/login PTY.
   - The KMS event loop polls `cons.master` alongside the main PTY, DRM/seat fd, and timers, normalizing bare `LF` to `CRLF` (`kms_console_normalize_crlf`) and feeding bytes directly into the VT screen.
2. **Optional Kernel Ring Buffer (`--kmsg` / `--kms-kmsg`)**:
   - Raw kernel `printk` bypasses `TIOCCONS`. Passing `--kmsg` opens `/dev/kmsg` non-blocking, parses structured `pri,seq,usec,flags;text` records (`kms_console_format_kmsg`), and streams timestamped kernel lines into the screen.
3. **Clean Auto-Detach**:
   - The moment an application enters the alternate screen (`CSI ? 1049 h`, e.g. `vim`, `htop`, or a TUI) — or when `term` exits — `kms_console_close()` closes the auxiliary PTY master, which makes the kernel automatically reset `/dev/console` redirection (`redirect = NULL`) so interactive full-screen apps are never spammed by console logs.
4. **Full Graphics During Boot**:
   - Because `term --kms --console` runs the full GLES3 compositor while `systemd` is booting, boot scripts can simultaneously render OSC 44200–44204 v2 layers, frosted-glass status pills, OSC 44300 vector progress bars, or Kitty Graphics logos while real `systemd` logs scroll underneath.

#### Example `systemd` Unit (Mode 1 — Early Boot Console)

```ini
# /etc/systemd/system/term-kms-console.service
[Unit]
Description=Term DRM/KMS Early Boot Console
DefaultDependencies=no
After=systemd-udev-settle.service
Conflicts=getty@tty1.service

[Service]
Type=simple
StandardInput=tty
StandardOutput=null
StandardError=journal
TTYPath=/dev/tty1
TTYReset=no
TTYVHangup=no
ExecStart=/usr/bin/term --kms --console --login --vt 1
Restart=always

[Install]
WantedBy=sysinit.target
```

### Mode 2: Clean Post-`systemd` TTY (`term --kms`)

![Bare-metal DRM/KMS Mode 2: full live fbcon systemd boot with atomic zero-black-frame cut to clean login](images/kms-after-systemd.webp)

When `term --kms` runs as a post-`systemd` replacement for `getty@tty1`, four startup optimizations eliminate the classic multi-second freeze and black-screen flash:

1. **Pre-KMS XKB & Font Initialization (`src/backend/kms/lib.fol`)**:
   - `xkb_open()` and `pfont::open()` execute **before** `pkms::open()` enters `KD_GRAPHICS`, so `fbcon` stays live in `KD_TEXT` while Fontconfig, FreeType, and the XKB keymap load. (If the monitor's physical DPI requires a different pixel size, only the face size is adjusted after probing the connector.)
2. **Deferred First-Frame `drmModeSetCrtc` (`src/platform/kms/drm.fol`)**:
   - `pkms::open()` probes connectors and saves the CRTC without scanning out a blank black framebuffer. The initial `drmModeSetCrtc()` runs inside `drm_flip_fb_impl()` only when **frame 1** is fully rendered — producing an atomic single-frame cut directly from `fbcon` to `term`.
3. **Deferred Dumb-Buffer Allocation (`src/platform/kms/lib.fol`)**:
   - Double-buffered DRM dumb buffers are allocated lazily via `pkms::ensure_dumb_fbs()` only if GBM/EGL/GLES3 fails and the CPU fallback (`kms_event_loop` / `kms_loop_no_face`) is entered.
4. **Lazy GLSL Shader Compilation (`src/platform/gpu/glsl.fol`)**:
   - Startup compiles **only `cell_prog`** (the primary text/cell shader). The other 7 programs (`trail`, `bg`, `blend_rect`, `img`, `border`, `blur`, `vec`) compile on first use — cutting cold-start GL compile time on both KMS and Wayland.

#### Example `systemd` Unit (Mode 2 — Post-`systemd` `getty@tty1` Replacement)

```ini
# /etc/systemd/system/term-kms@tty1.service
[Unit]
Description=Term DRM/KMS Login on %I
After=systemd-user-sessions.service plymouth-quit-wait.service
Conflicts=getty@%i.service

[Service]
Type=simple
StandardInput=tty
StandardOutput=null
StandardError=journal
TTYPath=/dev/%I
TTYReset=no
TTYVHangup=no
ExecStart=/usr/bin/term --kms --login --vt 1
Restart=always

[Install]
WantedBy=multi-user.target
```

### Hardware Access, Early-Boot Input & Fallbacks

- **Seat & VT switching**: Acquires DRM and evdev devices via **`libseat`** (`seatd`, `systemd-logind`, or `LIBSEAT_BACKEND=builtin` as root), supporting `Ctrl+Alt+F1..F12` VT switching and clean CRTC restoration on VT leave/exit.
- **Keyboard, mouse, touchpad & touchscreen input (`src/platform/kms/seat.fol`)**: Enumerates `ID_INPUT_KEYBOARD`, `ID_INPUT_MOUSE`, `ID_INPUT_TOUCHPAD`, and `ID_INPUT_TOUCHSCREEN` devices via **`libudev`** and hotplugs newly connected devices over netlink (with `/dev/input/event0..24` early-boot fallback). Decodes `EV_KEY`, `EV_REL` (`REL_X/Y`, `REL_WHEEL`, `REL_WHEEL_HI_RES`, `REL_HWHEEL`), and `EV_ABS` (`ABS_X/Y`, `ABS_MT_POSITION_X/Y`), rendering a crisp GPU software pointer sprite (arrow / I-beam / link pointer honoring `OSC 22` and `mouse_hide_while_typing`), supporting SGR/legacy mouse reporting, text selection + middle-click paste, scrollback wheel, and `OSC 44300` vector hit-testing.
- **Multi-monitor live hotplug (`src/platform/kms/drm.fol`, `src/platform/gpu/lib.fol`)**: `drm` udev `change` events re-enumerate all connectors, automatically switch to an external HDMI/DisplayPort output when `term.kms.prefer_external = true` (or fall back cleanly when unplugged), reallocate GBM scanout framebuffers via `pgpu::resize_kms`, and resize the grid + PTY live without restarting.
- **KMS configuration (`init.lua`)**: `term.kms.pointer_speed = 1.0` (`0.1..10.0`) and `term.kms.prefer_external = false`.
- **Wayland display & input frontier (`src/backend/wayland/protocol/explicit_sync.fol`, `touch.fol`)**:
  - **Explicit GPU sync (`wp_linux_drm_syncobj_v1`)** + **FIFO presentation (`wp_fifo_v1`)** for tear-free, minimal-latency pacing on Vulkan/GBM/Mesa/NVIDIA compositors.
  - **Native `wl_touch` & trackpad gestures**: 1-finger drag smooth pixel scrolling / SGR wheel, tap click, long-press word select + clipboard copy, 2-finger pinch font zoom, and Lua `gesture` lifecycle hooks.
  - **Window icon (`xdg_toplevel_icon_v1`) & content-type hints (`wp_content_type_v1`)**: ships a built-in 32×32 ARGB8888 icon and automatically switches `video` (Kitty animations) / `photo` (static images) / `none` (text).
- **Renderer fallback chain**: GBM/EGL/GLES3 hardware page-flips (`kms_gpu_loop`) → double-buffered DRM dumb buffers with FreeType (`kms_event_loop`) → 8×16 built-in bitmap fallback (`kms_loop_no_face`).
- **Full feature parity**: Supports `--login`, `--vt N`, `--console`, `--kmsg`, `--attach-sock`, `+attach-pty`, full Lua configuration, live config reload, and Lua hooks.
