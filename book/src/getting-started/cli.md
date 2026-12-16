# CLI Flags & Subcommands

![term +subcommands showing theme swatches, font face resolution, and CLI parity](images/cli-subcommands.png)

![Animated tour of native CLI widgets: +menu, +notify, +popover, and +pill](images/cli-widgets-anim.webp)

`term` supports standard terminal invocation flags, Kitty-compatible `-o`/`--override` and `--<option>` overrides, DRM/KMS and layer-shell modes, and `+` utility / `@` remote-control subcommands.

## Invocation Forms

```bash
term [OPTIONS...] [-- | -e CMD [ARGS...]]
term +<subcommand> [ARGS...]
term @ [REMOTE_OPTIONS...] <ipc-cmd> [ARGS...]
term api [--to|--sock PATH] <verb> [ARGS...]
term lua-api
```

Scanning for prescan flags stops at `-e`, `--command`, `--execute`, or `--`. Any first positional argument not starting with `-` also begins the command `exec_args`.

## Core CLI Flags

| Flag | Description |
|---|---|
| `-h`, `--help` | Print usage help and exit `0` |
| `-V`, `-v`, `--version` | Print `term 0.9.0` and exit `0` |
| `-c PATH`, `--config PATH`, `--config=PATH` | Load config from `PATH` (`NONE`/`none` disables config & plugins) |
| `--clean` | Skip `init.lua` and all plugins (`default_config()` only) |
| `--noplugin` | Load `init.lua` but skip `pack/*/start/*`, `plugin/**`, and `after/plugin/**` |
| `-o KEY=VAL`, `--override KEY=VAL` | Override any config key (replayed on every live reload) |
| `-T TITLE` | Set window title and lock it |
| `-d DIR`, `--directory DIR` | Set initial working directory (`~` expanded) |
| `-e CMD...`, `--command`, `--execute`, `--` | Execute `CMD` instead of default shell |
| `-1`, `--single-instance`, `--daemon` | Join or start a single-process multi-window daemon (`--daemon` stays alive with 0 windows) |
| `--no-single-instance` | Force a separate process even if configured as single-instance |
| `--systemd-scope` | Run child inside `systemd-run --user --scope --quiet --collect` |
| `--quick-terminal` | Launch as a `zwlr_layer_shell_v1` quick-terminal overlay |
| `--panel` | Launch as a top-layer `zwlr_layer_shell_v1` panel |
| `--kms`, `--login`, `--vt N` | Launch on a Linux DRM/KMS console (optional `/bin/login` and target VT; see [Wayland & DRM/KMS Backends](../architecture/wayland-and-kms.md)) |
| `--console`, `--kms-console` | Enable `--kms` and attach `TIOCCONS` to stream live `/dev/console` (`systemd` boot) output directly into `term` (auto-detaches on alt-screen/exit) |
| `--kmsg`, `--kms-kmsg` | Enable `--kms` and stream formatted timestamped Linux `/dev/kmsg` kernel ring-buffer records into `term` |
| `--attach-sock PATH` | Enable `--kms` in zero-handover initrd console mode: listen on Unix socket `PATH` and hot-attach real-rootfs PTY master FDs via `SCM_RIGHTS` without exiting on logout |
| `+attach-pty SOCK -- CMD...` | Real-rootfs companion helper: connect to `SOCK`, spawn `CMD` on a PTY sized to `@term`'s KMS grid, pass its master FD via `SCM_RIGHTS`, and wait for exit |
| `--grab-keyboard` | Request Wayland keyboard grab (`zwp_keyboard_shortcuts_inhibit_v1`) |
| `--hold` | Keep window open after child exits |
| `--detach`, `--detached-log PATH` | Detach flags |
| `--wait-for-single-instance-window-close` | Wait until the spawned single-instance window closes |
| `--dump-commands`, `--replay-commands PATH`, `--dump-bytes PATH` | VT stream debugging flags |
| `--debug-rendering` / `--debug-gl`, `--debug-input` / `--debug-keyboard`, `--debug-font-fallback` | Diagnostic flags |

## Full Config-Key CLI Parity

**Any** configuration key can also be passed directly on the CLI as `--<key> <value>` or `--<key>=<value>` (hyphens are normalized to underscores, lowercased, and replayed on hot reload). Examples:

```bash
term --font-size=16 --window-padding-width="24 24" --theme=tokyonight
term --allow-remote-control=yes --listen-on=unix:/tmp/term.sock
term --quick-terminal --edge=top --layer=overlay --margin="10 40"
term --start-as=maximized --opacity=92 --background-blur=true
```

## Built-in Subcommands

| Subcommand | Purpose |
|---|---|
| `term +show-config [-c PATH] [--noplugin] [--clean] [--scheme dark\|light] [overrides...]` | Print the resolved Lua configuration |
| `term +validate-config [-c PATH] [--noplugin] [--clean]` | Validate `init.lua`, plugins, keybinds, and mouse maps (`OK (N files checked)`) |
| `term +list-themes` | List all built-in & custom themes with 24-bit ANSI color swatches |
| `term +list-fonts` | List available Fontconfig font families |
| `term +show-key` | Interactive key inspector (enables `CSI > 31 u`, prints hex & escaped bytes until `Ctrl+D`) |
| `term +icat [--cols N] [--rows N] <image.png>` | Display a PNG inline via Kitty Graphics (`APC G`) |
| `term +show-face [--font NAME] [--size N] <text>` | Show which font face resolves each UTF-8 codepoint in `<text>` |
| `term +screenshot [OPTIONS] <out.png>` | Render a VT/OSC stream (`--file`, `--cmd`, or `stdin`) headlessly to a PNG image (`--cols`, `--rows`, `--font`, `--font-size`, `--theme`, `--padding`, `--scale`, `--no-cursor`) |
| `term +unicode-input [-l\|--list] [-1\|--first] [query\|hex]` | Search Unicode names, resolve hex codepoints, or open an interactive picker |
| `term +menu [KIND] [OPTIONS]` | Shell-friendly launcher for native GPU/CPU menus (`OSC 44500`: `fuzzy`, `list`, `confirm`, `input`, `context`, `tree`, `grid`, `form`, `keybind`, `progress`, `color`, `table`, `file`, `dir`, `date`); reads piped stdin and prints selection to stdout |
| `term +notify [OPTIONS] [MSG...]` | Emit a non-blocking frosted-glass in-terminal toast (`OSC 44501`) with severity, live progress bar, hover-to-pause TTL, `--bell`, `--history`, and clickable action buttons |
| `term +popover [OPTIONS] [MD...]` | Display a non-blocking frosted-glass floating Markdown popover (`OSC 44502`) anchored at cursor, pointer, cell, or corner |
| `term +pill [OPTIONS] [LABEL...]` | Pin non-blocking frosted-glass HUD status pills (`OSC 44503`) to any of the 6 screen anchors |
| `term +install-terminfo` | Compile and install `xterm-term.terminfo` into `~/.terminfo` via `tic -x` |
| `term +ssh [--fallback] [ARGS...]` | Auto-provision `xterm-term` terminfo on the remote host if missing and connect with `TERM=xterm-term` + `COLORTERM=truecolor` (falls back to `xterm-256color`) |
| `term @ [OPTIONS] <cmd> [ARGS...]` | Send a JSON IPC command to a running `term` instance ([Remote Control](../remote-control/ipc.md)) |
| `term api [--to\|--sock PATH] <verb> [ARGS...]` | Call a verb on `term`'s live Lua RPC server ([Live RPC](../lua-api/live-rpc.md)) |
| `term lua-api` | Print the standalone plain-Lua client stub for calling into `term` from external scripts |
