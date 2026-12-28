# Summary

[Introduction](intro.md)

# Getting Started

- [Installation & Building](getting-started/installation.md)
- [CLI Flags & Subcommands](getting-started/cli.md)
- [Shell Integration & Terminfo](getting-started/shell-integration.md)

# Architecture

- [System Overview](architecture/overview.md)
- [Font Engine (`buzz`) & Typography](architecture/font-engine.md)
- [Rendering Pipeline (GPU, SHM, KMS)](architecture/rendering.md)
- [Wayland & DRM/KMS Backends](architecture/wayland-and-kms.md)
  - [Zero-Handover `initrd` Boot Console (`@term`)](architecture/zero-handover-initrd.md)

# Configuration

- [Lua Configuration & Live Reload](configuration/lua-config.md)
- [Configuration Options Reference](configuration/options.md)
- [Themes & Color Management](configuration/themes-and-colors.md)
- [Fonts, Shaping & Procedural Sprites](configuration/fonts-and-sprites.md)
- [Custom GLSL Post-Processing Shaders](configuration/shaders.md)
- [Keybindings & Built-in Actions](configuration/keybindings.md)
- [Temporal Gesture Engine (Holds, Combos, Layers)](configuration/gestures.md)
- [Mouse Maps & Selection](configuration/mouse.md)
- [Vi Copy Mode, Command Output & Sessions](configuration/vi-mode-and-sessions.md)

# Dynamic Lua API

- [Runtime Model & Live Proxies](lua-api/overview.md)
- [Watchers & Timers](lua-api/watchers-and-timers.md)
- [Hooks, Spatial VT Matchers & Interceptors](lua-api/hooks-and-interceptors.md)
- [Context Rules & Dynamic Layout](lua-api/rules-and-layout.md)
- [Overlays, Toasts, Modals & Choosers](lua-api/ui-overlays.md)
- [Screen, Process, Window, GPU & Utilities](lua-api/screen-proc-window.md)
- [Cross-Process Live RPC (`term api`)](lua-api/live-rpc.md)
  - [Cross-Tool Lua Socket & IPC Guide](lua-api/cross-tool-ipc.md)

# Remote Control

- [Remote Control IPC (`term @`)](remote-control/ipc.md)
- [In-Band DCS Commands & `--match` Expressions](remote-control/dcs-and-matching.md)
- [Native PNG Screenshots & Clipboard Capture](remote-control/screenshot.md)

# Terminal Protocols

- [VT Emulation, DECSET Modes & Queries](protocols/vt-and-modes.md)
- [Kitty Keyboard Protocol (CSI u)](protocols/kitty-keyboard.md)
- [Kitty Graphics Protocol (APC G)](protocols/kitty-graphics.md)
- [Sixel Graphics (`DCS ... q`)](protocols/sixel.md)
- [Bidirectional Text (UAX #9 BiDi)](protocols/bidi.md)
- [SGR Attributes & Styled Underlines](protocols/sgr-and-underlines.md)

# OSC Reference

- [OSC Overview, Framing & Interception](osc/README.md)
  - [OSC 0 — Set Icon Name & Window Title](osc/osc-0.md)
  - [OSC 2 — Set Window Title](osc/osc-2.md)
  - [OSC 4 — Set / Query 256-Color Palette](osc/osc-4.md)
  - [OSC 7 — Current Working Directory](osc/osc-7.md)
  - [OSC 8 — Explicit Hyperlinks](osc/osc-8.md)
  - [OSC 9 — Progress Bar (9;4) & Simple Notification](osc/osc-9.md)
  - [OSC 10 — Default Foreground Color](osc/osc-10.md)
  - [OSC 11 — Default Background Color](osc/osc-11.md)
  - [OSC 12 — Cursor Color](osc/osc-12.md)
  - [OSC 17 — Selection Background Color](osc/osc-17.md)
  - [OSC 19 — Selection Foreground Color](osc/osc-19.md)
  - [OSC 21 — Kitty Unified Color Control](osc/osc-21.md)
  - [OSC 22 — Mouse Pointer Shape](osc/osc-22.md)
  - [OSC 52 — Clipboard & Primary Selection](osc/osc-52.md)
  - [OSC 66 — Kitty Text Sizing](osc/osc-66.md)
  - [OSC 72 — Kitty Drag & Drop](osc/osc-72.md)
  - [OSC 99 — Kitty Desktop Notifications](osc/osc-99.md)
  - [OSC 104 — Reset 256-Color Palette](osc/osc-104.md)
  - [OSC 110 — Reset Default Foreground Color](osc/osc-110.md)
  - [OSC 111 — Reset Default Background Color](osc/osc-111.md)
  - [OSC 112 — Reset Cursor Color](osc/osc-112.md)
  - [OSC 117 — Reset Selection Background Color](osc/osc-117.md)
  - [OSC 119 — Reset Selection Foreground Color](osc/osc-119.md)
  - [OSC 133 — Shell Integration (Semantic Prompts)](osc/osc-133.md)
  - [OSC 777 — urxvt Desktop Notifications](osc/osc-777.md)
  - [OSC 1337 — iTerm2 User Variables](osc/osc-1337.md)
  - [OSC 5113 — Kitty TTY File Transfer](osc/osc-5113.md)
  - [OSC 5522 — Kitty Rich Multi-MIME Clipboard](osc/osc-5522.md)
  - [OSC 7501 — Program Status](osc/osc-7501.md)
  - [OSC 30001 — Kitty Push Colors](osc/osc-30001.md)
  - [OSC 30101 — Kitty Pop Colors](osc/osc-30101.md)
  - [OSC 44000 — Capability Discovery (44xxx)](osc/osc-44000.md)
  - [OSC 44001 — Cell & Layer Introspection Query](osc/osc-44001.md)
  - [OSC 44100 — Palette Namespaces](osc/osc-44100.md)
  - [OSC 44105 — Dynamic Palette Tones](osc/osc-44105.md)
  - [OSC 44101 — Per-Cell Opacity](osc/osc-44101.md)
  - [OSC 44102 — Stretch Lines](osc/osc-44102.md)
  - [OSC 44103 — Per-Cell Pixel Borders](osc/osc-44103.md)
  - [OSC 44104 — Vertical Cell Slices & Half-Row Bands](osc/osc-44104.md)
  - [OSC 44200–44204 — Multi-Layer Cell Compositing](osc/osc-44200.md)
    - [Transforms, Units, Anchors & Scaling](osc/osc-44200/transforms.md)
    - [Regions, Clipping, Local Coords & Stream Mode](osc/osc-44200/regions.md)
    - [Hierarchy, Named Layers, Parenting & Z-Order](osc/osc-44200/hierarchy.md)
    - [Bulk Operations, Introspection & Hit-Testing](osc/osc-44200/operations.md)
    - [Compositing, Chrome, Animations & KMS Parity](osc/osc-44200/compositing.md)
    - [Building a UI Library on OSC 44200–44204](osc/osc-44200/library-guide.md)
  - [OSC 44205 — Per-Layer Custom GLSL Shaders](osc/osc-44205.md)
  - [OSC 44300 — Unified GPU Vector Canvas](osc/osc-44300.md)
  - [OSC 44400 — Lifecycle Status](osc/osc-44400.md)
  - [OSC 44401 — Semantic Event Bus](osc/osc-44401.md)
  - [OSC 44402 — Shell Transcript Frame Marks](osc/osc-44402.md)
  - [OSC 44500 — Native GPU Menus & Dialogs](osc/osc-44500.md)
  - [OSC 44501 — Native Frosted-Glass Toasts & Notifications](osc/osc-44501.md)
  - [OSC 44502 — Floating Markdown Popovers](osc/osc-44502.md)
  - [OSC 44503 — Floating HUD Pills](osc/osc-44503.md)
  - [OSC 44600 — Themed UI Kit & Unified UI Themes](osc/osc-44600.md)
  - [OSC 44800 — Glyph Transforms (Mirror & Rotate)](osc/osc-44800.md)
  - [Custom & Unknown OSC Sequences (44900–44999)](osc/custom-osc.md)
