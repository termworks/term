# term

A minimal, low-level terminal emulator written in **FOL 0.3.5** that runs as a single binary in two modes:

1. **Desktop Wayland window** (default when `WAYLAND_DISPLAY` is set) using a pure-FOL Wayland wire protocol client.
2. **Linux Boot VT & Login Console** (`--kms --login`) directly on DRM/KMS + `libseat` + `evdev`, replacing kernel `fbcon` + `getty@tty1.service` at the `systemd` handoff.

## Features

- Vendor-agnostic GPU renderer (**EGL + OpenGL ES 3.0 + GBM** via `libglvnd` / `libgbm`) with instanced cell drawing, dynamic `R8` FreeType glyph atlas, dirty-row uploads, zero-copy `zwp_linux_dmabuf_v1` presentation on Wayland, `gbm_surface` + hardware vsync `drmModePageFlip` on KMS, and automatic CPU fallback (`wl_shm` / DRM dumb buffers).
- Hardware frame pacing (`wl_surface.frame` / DRM vblank), HiDPI scaling (`wl_output.scale` + `wp_fractional_scale_v1` + DRM EDID DPI), and native Wayland clipboard (`wl_data_device` / `wl_data_source`).
- Full VT500 + streaming UTF-8 parser (`CSI`, 16/256/truecolor `SGR`, curly/colored underlines, `DECSET/DECRST`, `DEC 1049` alt screen, `DEC 2026` sync output, `DSR 6n`).
- FreeType + Fontconfig antialiased TTF/OTF glyph rasterization with procedural box-drawing and built-in 8×16 bitmap fallback.
- `libxkbcommon` keyboard layouts (Wayland compositor keymap fd + KMS rules) with Kitty keyboard protocol (`CSI u` stack) and legacy xterm encoding.
- Kitty graphics protocol (`APC G` direct/SHM/file/chunked RGB & RGBA image placements) rendered on GPU or CPU across both Wayland and KMS.
- Hierarchical OSC module (`src/core/screen/osc/lib.fol`: `OSC 0/2` title, `OSC 7` cwd, `OSC 8` hyperlinks, `OSC 10/11` fg/bg, `OSC 52` clipboard, `OSC 133` prompt markers, and custom OSCs).
- 1,000-row scrollback (`Shift+PgUp/PgDn` and mouse wheel), mouse selection + `Ctrl+Shift+C/V` + SGR 1006 mouse reporting.
- Live config hot-reload via `inotify` (`$XDG_CONFIG_HOME/term/config`).
- `libseat` VT switching (`Ctrl+Alt+F1..F12`) + `libudev`/`evdev` input with live keyboard & monitor hotplug + optional PAM auth helper.

## Build & Run

```sh
oslo make verify            # fmt-check, typecheck, and unit tests
oslo make build             # release binary -> .fol/install/bin/term
oslo make install           # install to ~/.local/bin/term
```

Desktop Wayland mode:

```sh
.fol/install/bin/term
.fol/install/bin/term --font "IosevkaTerm Nerd Font Mono" --font-size 16
```

Config file (`~/.config/term/config`, hot-reloaded on save):

```ini
font = monospace
font_size = 16
padding = 12
width = 1000
height = 640
bg = #10141c
fg = #e6edf3
cursor = #e6edf3
shell = /bin/sh
title = term
```

## Linux Boot VT & NixOS Rollout

Import `nix/term-vt.nix` in your NixOS configuration. Start on **TTY3** (`Ctrl+Alt+F3`) first while keeping `getty@tty1` and Hyprland untouched, then switch `vt = 1` and `silentBoot = true` once verified:

```nix
{
  imports = [ /home/bresilla/data/code/tools/term/nix/term-vt.nix ];

  services.term-vt = {
    enable = true;
    package = /home/bresilla/data/code/tools/term/.fol/install/bin/term;
    vt = 3; # test on TTY3 first; change to 1 to replace getty@tty1
    font = "monospace";
    fontSize = 16;
    silentBoot = false; # set true with vt = 1 for flicker-free boot handoff
  };
}
```

## License

MIT. See [LICENSE](LICENSE).
