# Compositing, Blend Modes, Panel Chrome, Animations & KMS Parity

OSC 44200–44204 v2 brings GPU-grade visual compositing and smooth native animations to the terminal — while guaranteeing **identical behavior on bare-metal Linux KMS (before any desktop environment)** as well as Wayland.

![OSC 44200–44204 v2 blend modes and frosted glass card](../images/osc-44200/compositing.png)

![OSC 44200–44204 v2 eased native drawer and toast animation](../images/osc-44200/anim-drawer.webp)

---

## Blend Modes (`blend=`)

Configure per-layer blending on `cfg` (applied to cells and bound OSC 44103 borders):

| Value | Aliases | Visual Effect | Best Use Case |
| --- | --- | --- | --- |
| `over` | `normal`, `0` | Standard premultiplied Porter-Duff `source-over` (default) | Text overlays, modals, badges, overstrike |
| `add` | `plus`, `1` | Additive RGB (`dst + src * a`) | Neon highlights, glow indicators, light beams |
| `screen` | `2` | Photographic screen (`src + dst * (1 - src)`) | Soft bright accents without harsh clipping |
| `multiply` | `mul`, `3` | Interpolated multiply (`mix(dst, dst * src, a)`) | Highlighter-pen tinting over text while preserving crisp readability |
| `invert` | `xor`, `diff`, `4` | Inverted destination (`(1 - dst) * src * a + dst * (1 - a)`) | High-contrast crosshairs, rulers, XOR cursors |

```bash
# Yellow highlighter band behind/over text without washing out contrast:
printf '\033]44200;cfg;layer=3;blend=multiply\033\\'
printf '\033]44201;fill;layer=3;x=2;y=4;w=30;h=1;bg=#f9e2af;ba=90\033\\'
```

---

## Panel Chrome & Backdrop Effects

Give any layer region a polished card surface in a single `cfg` call — no space-filling hacks or Unicode box-drawing walls needed:

| Key | Range / Format | Description |
| --- | --- | --- |
| `panel_bg` | `#RRGGBB`, `idx:N`, `default` | Background color of the layer's region box. |
| `panel_a` | `0..100` | Opacity of the panel background (defaults to `100` when `panel_bg` is set). |
| `fg_a` | `0..100`, `auto` | Optional foreground/glyph transparency override for cells on this layer (including text, half-blocks, and powerline caps). When omitted or `auto`, foreground glyphs inherit the layer's unified transparency/frosted glass together with cell backgrounds. |
| `bg_a` | `0..100`, `auto` | Optional cell-background transparency override for cells on this layer. When omitted or `auto`, cell backgrounds share the layer's unified transparency/frosted glass together with foreground glyphs. |
| `border` / `border_rgb` | `#RRGGBB`, `idx:N`, `default` | Rounded SDF border color drawn around the outer panel frame. |
| `border_a` / `bda` | `0..100` | Opacity of the panel border (defaults to `100` when `border` is set). |
| `border_w` / `bdw` | `0..16` px | Stroke width of the panel border (defaults to `1` when `border` is set). |
| `pad` / `pad_x` / `pad_y` | `0..64` px | Outward chrome padding expanding the rendered panel, border, shadow, and frosted blur **outward** from `(rx, ry, rw, rh)` while keeping inner cells integer grid-aligned for exact SGR mouse coordinates. |
| `radius` / `r` | `0..256` px | Rounded corner radius for the panel background, border, drop shadow, backdrop blur, **and** `clip=1` content clipping. |
| `cursor_vis` / `show_cursor` | `0` \| `1` | Render the layer's own hardware cursor (`block` / `underline` / `bar`). Also toggled automatically by `DECTCEM` (`?25h`/`?25l`) when `own_cursor=1`. |
| `cursor_shape` | `inherit`, `block`, `underline`, `bar` | Cursor shape for this layer. Also updated by `DECSCUSR` (`CSI Ps SP q`) when `own_cursor=1`. |
| `cursor_rgb` / `cursor_color` | `#RRGGBB`, `idx:N`, `default` | Custom cursor color for this layer (`default` inherits terminal cursor color). |
| `cursor_x` / `cursor_y` | integer col / row | Explicitly position the layer's saved cursor without entering `44201;use`. |
| `shadow` | `0..128` px | Soft SDF drop shadow blur radius around the panel box (`0` disables). |
| `shadow_dx` / `shadow_dy` | `-128..128` px | Shadow pixel offset (default `0, 4`). |
| `shadow_rgb` / `shadow_a` | `#RRGGBB`, `0..100` | Shadow tint color (default `#000000`) and opacity (default `45`). |
| `backdrop_dim` / `dim` | `0..100` | Shorthand black scrim dimming everything behind this layer. |
| `backdrop_rgb` / `backdrop_a` | `#RRGGBB`, `0..100` | Custom tinted backdrop scrim color and opacity. |
| `backdrop_blur` / `blur` | `0..32` px | Frosted-glass blur behind the layer's region (13-tap GPU FBO blit shader on KMS GPU & Wayland GPU; software box-blur on `+screenshot`; translucent frosted tint on KMS/Wayland CPU `mmap`). |

All chrome opacities automatically multiply with the layer's `a` (and ancestor opacities), so fading a modal (`a=0;dur=200ms`) fades its backdrop, shadow, panel, borders, vectors, and text together in lockstep!

---

## Native Smooth Animations (`dur=`, `ease=`)

Attach `dur=` (`0..10000ms`, e.g. `200ms`, `0.3s`) and `ease=` (`linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`, or `cubic-bezier(...)`) to any `cfg` or `shift` command.

### Animated Properties
- Position shifts: `tx`, `ty`
- Virtual scroll: `scroll_x`, `scroll_y`
- Opacity: `a` (`0..100`)
- Scale: `sx`, `sy`

### Mid-Flight Retargeting & Idle Efficiency
- If a new `cfg`/`shift` with `dur=` arrives while an animation is already running, `term` snapshots the **current interpolated values** as the new start point — preventing visual snaps or jumps.
- While any layer animation is active, all 4 live backends (`KMS GPU`, `KMS CPU`, `Wayland GPU`, `Wayland SHM`) cap their poll timeout to `16ms` for smooth 60fps+ updates.
- The instant every animation settles (`elapsed >= dur`), `has_active_layer_anims()` returns `false` and the terminal returns to zero-CPU idle sleep.

---

## Bare-Metal KMS & Backend Parity Matrix

`term` is built to run both inside a Wayland compositor and **directly on bare-metal Linux DRM/KMS (pre-DE / raw TTY)** — including during early `systemd` boot via `--kms --console` (see [Wayland & DRM/KMS Backends](../../architecture/wayland-and-kms.md)). Every OSC 44200–44204 v2 feature works across both KMS paths:

![Bare-metal DRM/KMS live systemd boot, OSC 44200–44204 v2 frosted blur, and Kitty Graphics](../../architecture/images/kms-boot-console.webp)

| Capability | KMS GPU (`GBM + EGL + GLES3`) | KMS Dumb-Buffer (`CPU mmap`) | Wayland GPU | Wayland SHM | `+screenshot` |
| --- | :---: | :---: | :---: | :---: | :---: |
| 127 layers, CSS stacking contexts (`parent=`, `isolate=`), semantic `plane=`, signed `z` | Full | Full | Full | Full | Full |
| `LengthExpr` shifts (`%`, `c`, `vw`, `vh`, `pw`, `ph`, `px`, `dp`) & anchors | Full | Full | Full | Full | Full |
| Layer scaling (`10%..400%`) | Full | Full | Full | Full | Full |
| Clipped regions, rounded SDF corners, `local=1`, sub-pixel scroll | Full | Full | Full | Full | Full |
| All 5 blend modes (`over`, `add`, `screen`, `multiply`, `invert`) | Full | Full | Full | Full | Full |
| `backdrop_dim` / `backdrop_tint`, `panel_bg`, drop shadows | Full | Full | Full | Full | Full |
| `backdrop_blur` (frosted glass) | Full (13-tap FBO blit) | Frosted tint scrim | Full (13-tap FBO blit) | Frosted tint scrim | Software box blur |
| Synced OSC 44103 borders & OSC 44300 vectors | Full | Full | Full | Full | Full |
| Rounded panel borders (`border_*`) & outward padding (`pad_*`) | Full (SDF shader) | Full (CPU SDF) | Full (SDF shader) | Full (CPU SDF) | Full (CPU SDF) |
| Layer-bound Kitty/Sixel/iTerm2 media & base-layer occlusion | Full | Full | Full | Full | Full |
| Per-layer hardware cursor (`cursor_*`, `DECTCEM`, `DECSCUSR`) | Full | Full | Full | Full | Full |
| Layer-aware text selection & `OSC 8` hyperlinks | Full | Full | Full | Full | N/A |
| Native `dur=`/`ease=` animations | Full (vsync DRM flip) | Full (16ms poll) | Full (frame cb) | Full (16ms poll) | Snapshot at `t` |
| FreeType glyphs & grapheme clusters | Full | Full | Full | Full | Full |

---

## Render-Only Floating Surfaces (Multiplexer & Editor Integration)

![OSC 44200 floating surfaces static preview](../images/osc-44200/float-surfaces.png)

![OSC 44200 floating surfaces animated slide and Z-restack](../images/osc-44200/anim-float-surfaces.webp)

Multiplexers (`hexe`) and editors (Neovim) can keep 100% of PTY ownership, scrollback, key routing, and focus state in their own process while delegating floating pane compositing to `term` via `OSC 44200–44204`:

1. **Probe once** at startup with `ESC ] 44200 ; ask ST` and check `have;1;...` for `iso-stack,plane,media,cursor-render,border,pad,sel-layer,link-layer`. If unsupported, fall back cleanly to in-grid box drawing.
2. **Allocate & configure** a floating surface as a stacking-context root (`plane=float` or MRU `z=20 + stack_idx`) with integer cell-aligned `(rx, ry, rw, rh)` and outward pixel padding (`pad_x`, `pad_y`), then parent its cell overlay (`z=2`), blocks (`z=1`), and title pill (`z=10`) to the float card so nested apps running inside the float are automatically isolated beneath higher floats and the status bar:
   ```bash
   printf '\033]44200;alloc;name=float_1;plane=float;pin=1\033\\'
   printf '\033]44200;cfg;layer=float_1;rx=10c;ry=4c;rw=50c;rh=16c;panel_bg=#1a1b26;panel_a=92;backdrop_blur=10;border=#7aa2f7;border_a=90;border_w=2;pad_x=10;pad_y=8;radius=10;shadow=16;shadow_dy=6\033\\'
   printf '\033]44200;alloc;name=float_1.cells;parent=float_1;z=2;pin=1\033\\'
   printf '\033]44200;cfg;layer=float_1.cells;parent=float_1;rx=0c;ry=0c;rw=50c;rh=16c;clip=1;local=1;own_cursor=1;cursor_vis=1;cursor_shape=bar\033\\'
   ```
3. **Stream pane content** inside `44201;use` … `44201;end` — standard VT text, SGR, `OSC 8` hyperlinks, `DECTCEM`/`DECSCUSR` cursor state, and Kitty/Sixel/iTerm2 inline images all bind automatically to `float_1` without disturbing layer `0`:
   ```bash
   printf '\033]44201;use;layer=float_1\033\\'
   printf '\033[1;1H\033[1;38;2;122;162;247mFloating Shell\033[0m\r\n$ '
   printf '\033]44201;end\033\\'
   ```
4. **Move, restack, or close** atomically: raise focus with `44200;cfg;layer=float_1;z=60;border=#7aa2f7`, dim unfocused floats by changing `border=`/`a=`, animate drag/resize with `tx=`/`ty=`/`dur=`, and destroy cells + media + borders cleanly with `44200;free;layer=float_1`.
