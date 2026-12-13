# Zero-Handover `initrd` Boot Console (`@term`)

`term` can completely replace the Linux kernel's `fbcon` from the very first second of `initrd` all the way into your logged-in real-rootfs shell — **one continuous `@term` process, one unbroken DRM CRTC + GLES3 framebuffer, zero handover, and zero flicker across `switch-root`**.

![Zero-handover @term initrd boot: initrd @term PID 104 surviving switch_root, live systemd 260.5 TIOCCONS boot stream, SCM_RIGHTS login handoff, Kitty Graphics Mandelbrot PNG, and OSC 44200 frosted-glass overlay](images/kms-initrd-zero-handover.webp)

---

## Why Standard Boot Consoles Flicker or Hand Over

Traditional Linux boot displays go through a jarring handover:
1. Kernel `fbcon` draws early boot text onto `fb0`.
2. `initrd` runs `switch-root` into the real root filesystem, killing every normal `initrd` process.
3. Stage-2 `systemd` launches `getty`, `kmscon`, or a display manager — resetting the DRM CRTC, flashing black, and losing the boot scrollback.

`term` eliminates the handover completely by combining **three Linux/systemd primitives**:

1. **Silence `fbcon` while keeping `systemd` status output**: Passing `fbcon=map:9 systemd.show_status=yes vt.global_cursor_default=0` on the kernel command line stops `fbcon` from ever binding to `fb0`, while PID 1 `systemd` continues writing color-coded `[  OK  ]` lines to `/dev/console` (which `term --kms --console` captures live via `TIOCCONS`).
2. **Survive `switch-root` as a Root Storage Daemon (`argv[0][0] == '@'`)**: Starting `term` inside `systemd`-in-`initrd` with `ExecStart=@/path/to/term @term ...`, `IgnoreOnIsolate=yes`, `KillMode=none`, and a matching `term-kms-console.service` unit in the real rootfs tells `systemd` to spare the running `initrd` PID across `switch-root` and deserialize it as already `active (running)` in stage 2 (the exact mechanism Plymouth uses).
3. **Hot-attach a real-rootfs PTY over `/run` via `SCM_RIGHTS`**: Because `/run` is moved intact across `switch-root`, a stage-2 service runs `term +attach-pty /run/term-kms/attach.sock -- agetty ...`, spawns the login PTY in the real rootfs mount namespace, and hands the PTY master FD to the surviving `@term` process over Unix `SCM_RIGHTS`.

---

## Architecture & Lifecycle

```mermaid
flowchart TD
    A["Kernel Boots (fbcon=map:9, systemd.show_status=yes)"] --> B["initrd loads DRM (i915/amdgpu/virtio-gpu) + evdev/atkbd"]
    B --> C["initrd starts @term --kms --console --vt 1 --attach-sock /run/term-kms/attach.sock"]
    C --> D["@term opens DRM/KMS + Mesa GLES3 + TIOCCONS (/dev/console) + Unix socket"]
    D --> E["Live initrd systemd [ OK ] logs stream into @term"]
    E --> F["Switching root (argv[0]='@term' + IgnoreOnIsolate + matching rootfs unit)"]
    F --> G["Same @term PID keeps DRM CRTC, GLES3 context & scrollback untouched"]
    G --> H["Live stage-2 systemd [ OK ] logs stream into same @term"]
    H --> I["multi-user.target -> term-kms-attach runs: term +attach-pty /run/term-kms/attach.sock -- agetty ..."]
    I --> J["@term sends TERM_KMS_GRID -> helper spawns real-rootfs PTY -> passes master FD via SCM_RIGHTS"]
    J --> K["@term binds PTY in-place -> interactive login & shell (Kitty Gfx + OSC 44xxx active)"]
    K --> L["On logout: @term closes old PTY FD & stays alive; systemd restarts term-kms-attach"]
    L --> I
```

---

## CLI Primitives & `SCM_RIGHTS` Wire Protocol

### 1. Server Side — `--attach-sock <PATH>` (`src/backend/kms/attach.fol`)

Passing `--attach-sock /run/term-kms/attach.sock` automatically enables `--kms` in **persistent attach-wait mode**:
- Skips spawning a local PTY inside `initrd` (`master = -1`, `child = -1`).
- Opens DRM/KMS + GLES3 GPU (or dumb-buffer fallback), attaches `TIOCCONS` when `--console` is set, and listens on the Unix stream socket `PATH` inside its main `poll()` loop.
- When a client connects:
  1. `@term` writes a single-line grid header:
     ```text
     TERM_KMS_GRID <cols> <rows> <px_w> <px_h>\n
     ```
  2. `@term` receives the PTY master file descriptor via `SCM_RIGHTS` (`std::unix::recv_fds`), sends `OK\n`, closes any previous attached master FD, sets the new master FD non-blocking, and applies `TIOCSWINSZ` to match the live KMS grid.
- When an attached PTY hits `EOF` / `POLL_HUP` (e.g. user logs out), `@term` closes the FD and resets `master = -1` **without exiting** — keeping the CRTC, GLES3 context, and listening socket alive indefinitely.
- Font zoom (`Ctrl+=` / `Ctrl+-` / `Ctrl+0`) and output hotplug resizes call `TIOCSWINSZ` directly on the received master FD across mount namespaces.

### 2. Real-Rootfs Client Side — `term +attach-pty` (`src/cli/attach_pty.fol`)

```bash
term +attach-pty /run/term-kms/attach.sock -- \
  agetty --noclear --noreset --local-line \
    --login-program /run/current-system/sw/bin/login \
    - 38400 xterm-term
```

1. Retries connecting to `/run/term-kms/attach.sock` (up to ~5s).
2. Reads `TERM_KMS_GRID <cols> <rows> <px_w> <px_h>` and opens a PTY sized to those exact dimensions in the **real rootfs** mount namespace.
3. Spawns the target command (`agetty`, `login`, or any shell) with `TERM=xterm-term`, `COLORTERM=truecolor`, and `TERM_PROGRAM=term`.
4. Passes the PTY master FD to `@term` via `SCM_RIGHTS` (`std::unix::send_fds`), waits for `OK\n`, closes its local copy of the master FD, and blocks on `await_child(child)` until logout so `systemd`'s `Restart=always` cleanly re-attaches a fresh login prompt.

---

## Complete NixOS Configuration (`boot.initrd.systemd`)

Verified on bare-metal **NixOS 26.05** (ThinkPad T480, Intel UHD Graphics 620 `/dev/dri/card1`, `systemd 260.5`):

```nix
# /etc/nixos/local.nix (or device module)
{ config, lib, pkgs, termworks, ... }:

let
  termPkg = termworks.term.packages.${pkgs.stdenv.hostPlatform.system}.default;
  gfxPkg = config.hardware.graphics.package;
  xkbPkg = pkgs.xkeyboard_config or pkgs.xkeyboard-config;
  fontPkg = termworks.goku.packages.${pkgs.stdenv.hostPlatform.system}.goku;
  initrdFontsConf = pkgs.makeFontsConf { fontDirectories = [ fontPkg ]; };
  eglMesaSymKey = builtins.unsafeDiscardStringContext "${gfxPkg}/lib/libEGL_mesa.so.0";

  # Include term's dlopen() runtime /lib directories so make-initrd-ng keeps all .so.N symlinks.
  dlopenLibDirs = with pkgs; [
    "${libxkbcommon}/lib"
    "${freetype}/lib"
    "${fontconfig.lib}/lib"
    "${harfbuzz}/lib"
    "${libglvnd}/lib"
    "${libgbm}/lib"
    "${libdrm}/lib"
    "${seatd}/lib"
    "${udev}/lib"
    "${zlib}/lib"
    "${libjpeg_turbo}/lib"
  ];

  termConsoleEnv = {
    LIBSEAT_BACKEND = "builtin";
    FONTCONFIG_FILE = "${initrdFontsConf}";
    XKB_CONFIG_ROOT = "${xkbPkg}/share/X11/xkb";
    __EGL_VENDOR_LIBRARY_DIRS = "${gfxPkg}/share/glvnd/egl_vendor.d";
    GBM_BACKENDS_PATH = "${gfxPkg}/lib/gbm";
    LIBGL_DRIVERS_PATH = "${gfxPkg}/lib/dri";
    LD_LIBRARY_PATH = "${gfxPkg}/lib";
    XDG_RUNTIME_DIR = "/run/term-kms";
    XDG_CACHE_HOME = "/run/term-kms/cache";
    HOME = "/run/term-kms";
  };

  termConsoleSvc = {
    Type = "simple";
    StandardInput = "tty";
    StandardOutput = "null";
    StandardError = "journal";
    TTYPath = "/dev/tty1";
    TTYReset = "no";
    TTYVHangup = "no";
    KillMode = "none";
    ExecStartPre = "${pkgs.coreutils}/bin/mkdir -p /run/term-kms/cache";
    ExecStart = "@${termPkg}/bin/term @term --kms --console --vt 1 --attach-sock /run/term-kms/attach.sock";
  };

  kmsAttach = pkgs.writeShellScript "term-kms-attach" ''
    i=0
    while ! /run/current-system/sw/bin/systemctl is-active --quiet multi-user.target && [ "$i" -lt 300 ]; do
      ${pkgs.coreutils}/bin/sleep 0.1
      i=$((i + 1))
    done
    ${pkgs.coreutils}/bin/sleep 0.3
    exec ${termPkg}/bin/term +attach-pty /run/term-kms/attach.sock -- \
      /run/current-system/sw/bin/agetty \
      --noclear --noreset --local-line \
      --login-program /run/current-system/sw/bin/login \
      - 38400 xterm-term
  '';
in
{
  boot.initrd.systemd.enable = true;

  # Suppress kernel fbcon while keeping live systemd [ OK ] output on /dev/console.
  boot.kernelParams = lib.mkAfter [
    "fbcon=map:9"
    "systemd.show_status=yes"
    "vt.global_cursor_default=0"
  ];

  # Replace "i915" with "amdgpu" / "xe" / "virtio-gpu" for your GPU.
  boot.initrd.kernelModules = lib.mkAfter [ "i915" "evdev" "atkbd" "i8042" ];

  boot.initrd.systemd.storePaths = [
    "${termPkg}/bin/term"
    "${gfxPkg}/lib/libEGL_mesa.so.0.0.0"
    "${gfxPkg}/lib/gbm"
    "${gfxPkg}/lib/dri"
    "${gfxPkg}/share/glvnd/egl_vendor.d"
    "${xkbPkg}/share/X11/xkb"
    initrdFontsConf
    fontPkg
    "${pkgs.coreutils}/bin/mkdir"
  ] ++ dlopenLibDirs;

  boot.initrd.systemd.contents = {
    "${eglMesaSymKey}".source = "${gfxPkg}/lib/libEGL_mesa.so.0.0.0";
  };

  # 1) Start @term inside initrd and spare it across switch-root.
  boot.initrd.systemd.services.term-kms-console = {
    description = "Term DRM/KMS Zero-Handover Initrd Console";
    wantedBy = [ "initrd.target" ];
    after = [ "systemd-modules-load.service" "systemd-udev-settle.service" ];
    before = [ "initrd-switch-root.target" ];
    unitConfig = {
      DefaultDependencies = false;
      IgnoreOnIsolate = true;
    };
    environment = termConsoleEnv;
    serviceConfig = termConsoleSvc;
  };

  # 2) Matching real-rootfs unit so systemd keeps the surviving initrd PID active.
  systemd.services.term-kms-console = {
    description = "Term DRM/KMS Zero-Handover Initrd Console";
    wantedBy = [ "sysinit.target" ];
    conflicts = [ "getty@tty1.service" ];
    restartIfChanged = false;
    unitConfig = {
      DefaultDependencies = false;
      IgnoreOnIsolate = true;
    };
    environment = termConsoleEnv;
    serviceConfig = termConsoleSvc;
  };

  systemd.services."getty@tty1".enable = lib.mkForce false;
  systemd.services."autovt@tty1".enable = lib.mkForce false;

  # 3) Attach real-rootfs agetty/login PTY to the surviving initrd @term via SCM_RIGHTS.
  systemd.services.term-kms-attach = {
    description = "Attach real-rootfs login PTY to zero-handover @term";
    wantedBy = [ "multi-user.target" ];
    after = [ "systemd-user-sessions.service" "term-kms-console.service" ];
    serviceConfig = {
      Type = "simple";
      ExecStart = "${kmsAttach}";
      Restart = "always";
      RestartSec = "1s";
    };
  };
}
```

---

## Key Implementation Gotchas (Learned on Bare Metal)

- **Include `dlopen()` `/lib` directories in `initrd`, not dereferenced symlinks**: `term` loads `libxkbcommon.so.0`, `libdrm.so.2`, `libgbm.so.1`, `libEGL.so.1`, `libGLESv2.so.2`, `libseat.so.1`, `libfreetype.so.6`, etc. via `dlopen()` rather than ELF `DT_NEEDED`. Passing the `/lib` directories to `boot.initrd.systemd.storePaths` preserves every `.so.N` symlink; passing a dereferenced symlink drops `.so.0` and causes `xkb_open()` to exit with status `2`.
- **Point Mesa directly at the Nix store in `initrd`**: `/run/opengl-driver` is created late by `systemd-tmpfiles-setup.service`. Setting `__EGL_VENDOR_LIBRARY_DIRS`, `GBM_BACKENDS_PATH`, `LIBGL_DRIVERS_PATH`, and `LD_LIBRARY_PATH` directly to `${gfxPkg}/...` gives full hardware GLES3 acceleration from frame 0 inside `initrd`.
- **Keep the `initrd` compact**: Pass only your primary monospace font package (e.g. `[ fontPkg ]`) to `makeFontsConf` instead of all `config.fonts.packages` (which can add 500+ MB of desktop Nerd Font packs to `/boot`). With Mesa + single font, the full GLES3 `initrd` is ~130 MB.
- **Define `term-kms-console.service` in both `initrd` and the real rootfs**: Without a matching unit on the real rootfs, stage-2 `systemd` deserializes the surviving initrd service as orphaned and stops it right after `Switching root.`.
- **Use `agetty` instead of raw `login` + wait for `multi-user.target`**: Calling `shadow`'s `login` directly triggers a 60-second `LOGIN_TIMEOUT` restart loop. Waiting for `systemctl is-active --quiet multi-user.target` and launching `agetty --noclear --noreset --local-line` keeps all boot logs scrollable above an indefinite `login:` prompt.
- **Keep `getty@tty2` enabled as a safety net**: Pressing `Ctrl+Alt+F2` always switches to a standard VT2 login if you ever experiment with GPU driver modules.
