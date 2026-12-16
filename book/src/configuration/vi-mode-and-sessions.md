# Vi Copy Mode, Command Output & Sessions

![Animated Vi copy mode, trigram scrollback search, visual selection, and Instant Replay](images/vi-mode-search-anim.webp)

`term` includes built-in daily-driver navigation, semantic prompt capture, JSON session persistence, and compressed cold scrollback for long-lived terminal sessions.

## Built-In Vi Copy / Scrollback Mode

Press **`Ctrl+Shift+Space`** (action `toggle_vi_mode`) to freeze the viewport and navigate live output + scrollback entirely from the keyboard.

| Key | Action |
| --- | --- |
| `h`, `j`, `k`, `l` / Arrow keys | Move Vi cursor (auto-scrolls smoothly into scrollback) |
| `0`, `^`, `$` | Start of line, first non-blank character, end of line |
| `w`, `b`, `e` | Next word, previous word, end of word |
| `g` / `G` | Jump to top of scrollback / bottom of live screen |
| `H`, `M`, `L` | Top, middle, or bottom row of current viewport |
| `Ctrl+u` / `Ctrl+d`, `Ctrl+b` / `Ctrl+f` | Half-page and full-page scroll |
| `%` | Jump to matching bracket (`()[]{}<>`) |
| `v`, `V`, `Ctrl+v` | Toggle character-wise, line-wise, or rectangular block visual selection |
| `y` / `Enter` | Yank selection to system clipboard and exit Vi mode |
| `/` | Open regex scrollback search |
| `[` / `]` | Jump to previous / next `OSC 133` prompt |
| `Esc` / `q` | Cancel selection or exit Vi mode |

While active, a compact status bar renders at the bottom row displaying the mode (`VI NORMAL`, `VI VISUAL`, `VI V-LINE`, `VI V-BLOCK`), row/column coordinates, and scrollback position.

## Semantic Command Duration & Output Capture (`OSC 133`)

When shell integration emits `OSC 133;A/B/C/D` markers, `term` records each command's start/end rows, command text, exit code, and elapsed **`duration_ms`**.

- **Copy Last Output**: Bind or run `copy_last_output` (via Command Palette or keybind) to copy the stdout/stderr of the most recent command directly to the clipboard.
- **Remote Control IPC (`get-last-output`)**:
  ```sh
  term @ get-last-output             # JSON with text, cmdline, exit_code, duration_ms
  term @ get-last-output --index 1   # inspect an earlier command block
  ```

## Session Save & Restore

Save and restore your tabs, titles, working directories, and active tab index as clean JSON (default path: `$XDG_STATE_HOME/term/session.json` or `~/.local/state/term/session.json`):

```sh
term @ save-session --path /tmp/work.json
term @ restore-session --path /tmp/work.json
```

Keybind actions `save_session` and `restore_session` are also available in `~/.config/term/init.lua` and the Command Palette (`Ctrl+Shift+P`).

## Performance: Compressed Cold Scrollback & Damage Rects

- **Two-Tier Scrollback (`v0.6.5`)**: The newest **1,024** scrollback rows stay in a flat zero-copy hot ring buffer. Older rows automatically spill into a compressed cold archive using trailing-blank trimming, per-row style deduplication, run-length encoding (RLE), and 1-byte ASCII spans — cutting scrollback memory usage by **75–90%** while preserving full search, selection, ANSI export, and resize reflow fidelity.
- **Tight Wayland Damage Rects**: On Wayland (`wl_compositor` v4+), GPU presentation emits tight `wl_surface.damage_buffer` rectangles unioned across double-buffered frames so idle and single-line updates minimize compositor repaint work.
