# Transforms, Percentage Units, Anchors & Scaling

OSC 44200–44204 v2 decouples layer placement from the integer terminal grid. Every layer (`1..63`) carries a live, dynamically resolved transform evaluated per frame against the active cell geometry `(cell_w, cell_h)`, viewport size `(cols * cell_w, rows * cell_h)`, parent region size, and HiDPI scale (`scale_120`).

Shifting, scaling, or re-anchoring a layer requires **zero cell rewrites** and stays crisp across font zoom (`Ctrl++`/`Ctrl+-`), terminal resize, and HiDPI monitor changes.

![OSC 44200–44204 v2 fractional shifts, scaling, and bottom-right anchor](../images/osc-44200/transforms.png)

![OSC 44200–44204 v2 animated horizontal shift and sub-pixel scroll](../images/osc-44200/anim-scroll-shift.webp)

---

## Length Expressions (`LengthExpr`)

All spatial properties (`tx`, `ty`, `rx`, `ry`, `rw`, `rh`, `scroll_x`, `scroll_y`) accept either a single signed decimal term or a **two-term additive expression** (`<term>[+|-<term>]`):

| Suffix | Reference Dimension | Example | Resolved Formula |
| --- | --- | --- | --- |
| `%` | Cell width (X) or cell height (Y) | `tx=50%`, `ty=-25%` | `(val / 100.0) * cell_dim` |
| `c` | Grid cells (fractional) | `tx=1.5c`, `rw=32c` | `val * cell_dim` |
| `vw` | Grid viewport width (`cols * cell_w`) | `tx=50vw`, `rw=60vw` | `(val / 100.0) * vp_w` |
| `vh` | Grid viewport height (`rows * cell_h`) | `ty=10vh`, `rh=40vh` | `(val / 100.0) * vp_h` |
| `pw` | Parent layer region width (viewport if root) | `rx=5pw`, `rw=90pw` | `(val / 100.0) * parent_w` |
| `ph` | Parent layer region height (viewport if root) | `ry=10ph`, `rh=80ph` | `(val / 100.0) * parent_h` |
| `px` | Physical framebuffer pixels | `tx=4px`, `ty=-2px` | `val` |
| `dp` | HiDPI-scaled logical pixels | `tx=6dp` | `val * (scale_120 / 120.0)` |

### Default Units When Bare Numbers Are Passed
- `tx` / `ty`: defaults to `%` (cell percentage) so `tx=50` shifts half a cell right.
- `rx` / `ry` / `rw` / `rh` / `scroll_x` / `scroll_y`: defaults to `c` (cells).
- Per-cell `ox` / `oy` on `put`/`fill`/`use`/`select`: always integer pixels (`-2047..2047`), scaled automatically by layer `(sx, sy)`.

### Compound Expression Examples

```bash
# Center a 30-col card horizontally without using anchor:
printf '\033]44200;cfg;layer=2;tx=50vw-15c;ty=25vh-4c\033\\'

# Half-cell staggered grid (shifts every cell by 50% X and 50% Y):
printf '\033]44200;cfg;layer=3;tx=50%%;ty=50%%\033\\'

# Fine nudge combining cells and HiDPI logical pixels:
printf '\033]44200;cfg;layer=4;tx=1c+4dp;ty=-0.5c+2px\033\\'
```

---

## Anchors (`anchor=`)

When a layer defines a region (`rw`/`rh`), `anchor=` positions that box inside its parent (or the grid viewport if `parent=0`) **before** applying `rx`/`ry` and `tx`/`ty`:

| Token | Aliases | Alignment |
| --- | --- | --- |
| `tl` | `top-left`, `top_left` | Top-left (default) |
| `tc` | `top-center`, `top` | Horizontally centered, top edge |
| `tr` | `top-right` | Top-right |
| `cl` | `center-left`, `left` | Left edge, vertically centered |
| `cc` | `center`, `c` | Dead center of parent / viewport |
| `cr` | `center-right`, `right` | Right edge, vertically centered |
| `bl` | `bottom-left` | Bottom-left |
| `bc` | `bottom-center`, `bottom` | Horizontally centered, bottom edge |
| `br` | `bottom-right` | Bottom-right |

Because anchoring is evaluated at render time, an `anchor=cc` modal or `anchor=br` toast stays perfectly aligned automatically whenever the terminal window is resized or zoomed.

---

## Relative Shifting (`shift` & `rel=1`)

Use `shift` as a lightweight shorthand for updating a layer's offset or scroll position without resending other `cfg` keys:

```bash
# Absolute shift
printf '\033]44202;shift;layer=toast;tx=-2c;ty=-1c\033\\'

# Relative shift (adds +50% cell X to current target tx)
printf '\033]44202;shift;layer=toast;tx=50%%;rel=1\033\\'

# Animated slide-in from off-screen right (100vw -> 0px)
printf '\033]44202;shift;layer=drawer;tx=0px;dur=220ms;ease=ease-out\033\\'
```

---

## Layer Scaling (`scale=`, `sx=`, `sy=`)

Scale all cells, per-cell offsets, and bound borders on a layer from `10%` to `400%`:

- Accepted formats: percentage (`150%`, `75%`), bare percent (`150`), decimal multiplier (`1.5`, `0.75`), or `x` suffix (`1.5x`, `2x`).
- `scale=<val>` sets both `sx` and `sy`; `sx=` and `sy=` set axes independently.
- Child layers multiply their scale by their parent's scale (`acc_sx = parent.sx * child.sx`).
- On GPU backends (`cell_vs_src` / `cell_fs_src`), glyphs continue sampling the exact unscaled atlas texels (`v_atlas_dim`) while stretching/shrinking the rendered quad cleanly with zero neighbor-glyph bleed.

```bash
# 150% floating banner header on layer 5
printf '\033]44200;cfg;layer=5;pin=1;scale=150%%;tx=2c;ty=1c\033\\'
printf '\033]44201;put;layer=5;x=0;y=0;fg=#89b4fa;flags=b;text=DASHBOARD\033\\'

# 75% compact inline annotation layer shifted up by 30% of a cell
printf '\033]44200;cfg;layer=6;scale=75%%;ty=-30%%\033\\'
```

---

## Automatic Sync with OSC 44103 Borders & OSC 44300 Vectors

- **[OSC 44103](../osc-44103.md) pixel borders** bound to `layer=<id|name>` receive the exact same resolved `(tx_px, ty_px, sx, sy)` transform and rounded clip mask as their layer's cells on every backend (KMS GPU, KMS CPU dumb-buffer, Wayland GPU, Wayland SHM, `+screenshot`).
- **[OSC 44300](../osc-44300.md) vector shapes** created with `layer=<id|name>` inherit the layer's pixel shift, opacity, clipping, pin flag, and animations, and render inside that layer's z-order pass.
