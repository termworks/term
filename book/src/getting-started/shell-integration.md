# Shell Integration & Terminfo

![Shell integration with OSC 133 prompt markers, OSC 7 CWD, and OSC 9;4 progress bar](images/shell-integration.png)

![Animated shell command lifecycle with OSC 133, OSC 9;4 progress, and completion toast](images/shell-integration-anim.webp)

## Terminfo (`xterm-term`)

`term` bundles `share/terminfo/xterm-term.terminfo` (and precompiled `share/terminfo/x/xterm-term`), inheriting from `xterm-256color` and declaring:

- Truecolor (`RGB`, `Tc`, `setrgbf`, `setrgbb`)
- Styled & colored underlines (`Su`, `Smulx=\E[4:%p1%dm`, `Setulc=\E[58:2::...m`)
- Overline (`Smol=\E[53m`, `Rmol=\E[55m`), italics (`sitm`/`ritm`), dim (`dim`), strikethrough (`smxx`/`rmxx`)
- Clear scrollback (`E3=\E[3J`)
- Kitty keyboard capability (`fullkbd`), synchronized output (`Sync`), OSC 52 clipboard (`Ms`), SGR mouse (`xm`), DECSCUSR cursor shapes (`Ss`/`Se`), cursor color (`Cs`/`Cr`), and window title status line (`hs`/`tsl`/`fsl`/`dsl`).

When `term.term = "auto"` (the default) and `xterm-term` is found, `term` automatically exports into every spawned PTY:

- `TERM=xterm-term` (falls back to `xterm-256color` if terminfo isn't present)
- `COLORTERM=truecolor`
- `TERM_PROGRAM=term`
- `TERM_PROGRAM_VERSION=0.9.0`
- `TERMINFO_DIRS` (pointing to the bundled terminfo directory)
- `TERM_RESOURCES_DIR` and `TERM_SHELL_INTEGRATION`

For remote hosts that lack `xterm-term`, either set `term.term = "xterm-256color"` in `init.lua`, use `term +ssh user@host`, or install it locally with `term +install-terminfo`.

## Automatic Shell Integration

Controlled by `term.shell_integration` (default `"enabled"`). Supports flags such as `"disabled"`, `"no-cursor"`, `"no-title"`, `"no-sudo"`.

Bundled integration scripts live in `share/shell-integration/`:

| Shell | Files | Mechanism |
|---|---|---|
| **Bash** | `bash/term-bashrc.bash`, `bash/term-integration.bash` | `PROMPT_COMMAND` + `DEBUG` trap |
| **Zsh** | `zsh/.zshenv`, `zsh/term-integration.zsh` | `ZDOTDIR` bootstrap + `precmd` / `preexec` hooks |
| **Fish** | `fish/vendor_conf.d/term-integration.fish` | `PWD` watcher + `fish_prompt` / `fish_preexec` / `fish_postexec` |
| **Oslo** | `oslo/term-integration.lua` | Lua helpers: `emit_cwd`, `prompt_start`, `prompt_end`, `preexec`, `postexec` |

### Emitted Sequences

The shell integration scripts emit:

- **Working directory**: [`OSC 7`](../osc/osc-7.md) (`file://<host><urlencoded_pwd>`)
- **Semantic prompt lifecycle**: [`OSC 133`](../osc/osc-133.md) (`A;k=i;cl=line`, `B`, `C;cmdline_url=...`, `D;<exit_code>`)
- **Cursor shape**: `CSI 5 SP q` (bar at prompt) and `CSI 1 SP q` (block during running command), unless `no-cursor` is set
- **Window title**: [`OSC 0`](../osc/osc-0.md), unless `no-title` is set

### Features Unlocked by Shell Integration

- Jump between prompts (`Ctrl+Shift+Up` / `Ctrl+Shift+Down` — `scroll_to_prompt`)
- Select or view last command output (`Ctrl+Shift+G` / `Ctrl+Shift+Z` / `term @ get-text --extent last_cmd_output`)
- Click to move cursor inside a prompt line (`term.cursor.click_to_move = true`)
- Smart close confirmation only while a command is running (`term.window.confirm_close = true`)
- Automatic shell-quoting of pasted URLs at the prompt (`term.clipboard.quote_urls_at_prompt = true`)
- Long-running command completion desktop notifications (`term.notify_on_command_finish`)
- Live `at_prompt` and `cwd` matching in [`term.rules`](../lua-api/rules-and-layout.md)
