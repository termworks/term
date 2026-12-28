# Native PNG Screenshots & Clipboard Capture

`term` can capture pixel-accurate PNG screenshots directly — without `grim`, `slurp`, or external screenshot utilities — from the keyboard, CLI, IPC, or Lua.

![Native PNG Screenshot Capture Modes (Clipboard, IPC, Headless CLI & Lua)](images/rc-screenshot-modes.png)

## Instant Clipboard Screenshot (`Ctrl+Shift+S`)

- **`Ctrl+Shift+S`** (`screenshot_to_clipboard`): Captures the live terminal (or **only the active selection** if text is currently selected!) and copies an `image/png` payload directly to the Wayland clipboard (`wl_data_source`).
- **`screenshot_last_command`**: Crops and copies an `image/png` of the most recent `OSC 133` command block.

## Remote Control IPC (`term @ screenshot`)

Capture a running window to a file or directly to the clipboard:

```sh
term @ --to unix:/tmp/term.sock screenshot /tmp/live.png
term @ --to unix:/tmp/term.sock screenshot --clipboard
```

On the GPU backend, live screenshots read back the composited OpenGL ES 3.0 framebuffer via `glReadPixels` (including `OSC 44300` vectors, Kitty graphics, Sixel images, and shaders). On the CPU SHM fallback, pixels are read directly from the `wl_shm` ARGB8888 surface.

## Headless CLI (`term +screenshot`)

Render any VT/OSC stream or command output directly into a PNG file in CI, scripts, or documentation pipelines:

```sh
term +screenshot --cols 90 --rows 24 --font-size 14 --no-cursor --cmd ./demo.sh out.png
printf '\033]66;s=2;Scaled Heading\033\\\n' | term +screenshot --cols 60 --rows 8 out.png
```

Supports full `buzz` typography, Kitty Graphics, Sixel Graphics, UAX #9 BiDi, `OSC 66` text sizing, `OSC 44100`/`44105` palette namespaces & dynamic tones, `OSC 44200–44204` multi-layer compositing, `OSC 44103` pixel borders, `OSC 44104` vertical cell slices, `OSC 44300` vector primitives, and `OSC 44800` glyph transforms.

## Lua API

From `~/.config/term/init.lua`, any keybind, watcher, or OSC hook can call:

```lua
term.win.screenshot("/tmp/capture.png")
```
