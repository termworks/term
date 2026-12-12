# Regions, Clipping, Local Coordinates & Stream Mode

To support real widget surfaces (scrollable lists, floating cards, split overlays, drawers, sidebars), any layer can declare a **region** with pixel-exact clipping, widget-local `(0, 0)` addressing, sub-pixel scrolling, and an isolated cursor.

![OSC 44200–44204 v2 clipped rounded region with sub-pixel scrolling](../images/osc-44200/regions.png)

![OSC 44200–44204 v2 animated sub-pixel region scroll and shift](../images/osc-44200/anim-scroll-shift.webp)

---

## Defining a Region (`rx`, `ry`, `rw`, `rh` / `x`, `y`, `w`, `h`)

Inside `cfg`, both `rx`/`ry`/`rw`/`rh` and shorthand `x`/`y`/`w`/`h` accept full [Length Expressions](transforms.md#length-expressions-lengthexpr):

```bash
# 36×10 cell region centered in the viewport
printf '\033]44200;cfg;layer=panel;pin=1;rw=36c;rh=10c;anchor=cc;clip=1;local=1\033\\'

# Remove region and return layer to full-viewport extent
printf '\033]44200;cfg;layer=panel;region=none\033\\'
```

### Coordinate Resolution Formula
1. Resolve parent region `(p_x, p_y, p_w, p_h)` (or grid viewport if `parent=0`).
2. Resolve `(rw_px, rh_px)` and `(rx_px, ry_px)` in pixels.
3. Compute `anchor_dx`, `anchor_dy` inside `(p_w, p_h)`.
4. Final panel box:
   - `panel_x = p_x + anchor_dx + rx_px + tx_px`
   - `panel_y = p_y + anchor_dy + ry_px + ty_px`
   - `panel_w = rw_px`, `panel_h = rh_px`

---

## Sub-Pixel & Rounded Clipping (`clip=1`, `radius=`)

When `clip=1` is set on a layer with a region:
- **Hard rectangular scissor**: Both GPU (`glScissor`) and CPU (`mmap`/RGBA bounds clamp) discard pixels outside `[panel_x, panel_x + panel_w) × [panel_y, panel_y + panel_h)`.
- **Anti-aliased rounded corner clip**: When `radius=<px>` is also set (`> 0`), fragments near the four corners are smoothly masked using a signed-distance rounded-box function (`sd_rbox`) — so scrolled text and borders clip cleanly inside rounded modal cards.
- **Hierarchical clip intersection**: Child layers with `parent=<id|name>` automatically intersect their own clip rect with every ancestor's clip rect.

---

## Global vs. Local Coordinates (`local=0` vs `local=1`)

| Mode | Default | Cell `(0, 0)` Origin | Auto-Wrap & Erase Bounds | Best For |
| --- | :---: | --- | --- | --- |
| `local=0` | Yes | Terminal top-left `(pad_l, pad_t)` + `tx`/`ty` | Full terminal `(cols × rows)` | Highlight overlays, screen-aligned annotations, clipped viewport masks |
| `local=1` | Opt-in | Region top-left `(panel_x, panel_y)` | Region cell dimensions `(rw_cells × rh_cells)` | Floating windows, modals, popups, reusable widget components |

When `local=1` is active:
- `put;layer=modal;x=0;y=0;text=Hello` writes to the top-left cell of the modal regardless of where the modal is anchored or shifted.
- Stream mode (`use` / `select`) wraps lines at the region's right edge, resets column to `0` on `CR`, scopes `EL`/`ED`/`ECH` to the region, and **automatically scrolls the layer's region cells upward on `LF` at the bottom row** without touching layer `0`!

---

## Sub-Pixel Virtual Scrolling (`scroll_x=`, `scroll_y=`)

A layer with a clipped region can store **overscan cells** outside the visible `(rw × rh)` box (up to `4096` columns / `rows + 512` rows) and pan through them smoothly using `scroll_x` / `scroll_y`:

```bash
# Write 20 rows into a 6-row clipped local panel
printf '\033]44200;cfg;layer=list;pin=1;rw=28c;rh=6c;anchor=cc;clip=1;local=1;panel_bg=#181825;panel_a=95;radius=8\033\\'
for i in $(seq 0 19); do
  printf '\033]44201;put;layer=list;x=1;y=%d;fg=#cdd6f4;text=Item #%02d — scrollable row\033\\' "$i" "$i"
done

# Smoothly scroll down 4.5 rows over 250ms
printf '\033]44202;shift;layer=list;scroll_y=4.5c;dur=250ms;ease=ease-out\033\\'
```

Because `scroll_y` shifts the cell origin by `-scroll_y_px` inside the pixel-clipped box, partially scrolled top and bottom rows clip smoothly to the pixel!

---

## Stream Mode & Isolated Per-Layer Cursors (`use`, `select`, `end`, `own_cursor=1`)

Two ways to stream standard VT/ANSI text + SGR + cursor movement + `EL`/`ED`/`ECH` onto a layer:

1. **Scoped stack (`use` / `end`)**: Pushes the current active layer and pen (`fa`, `ba`, `ox`, `oy`) onto a 16-deep stack; `end` pops and restores.
2. **Flat switch (`select` / `target`)**: Switches the active layer in place with zero stack growth — ideal for tight TUI render loops (`select;0` returns to layer 0).

### `own_cursor=1` (Cursor & SGR Isolation)
By default (`own_cursor=0`), stream mode shares the global terminal cursor. Setting `own_cursor=1` on a layer (`cfg;layer=2;own_cursor=1` or `use;layer=2;own_cursor=1`):
- Saves `layer 0`'s `(cur_col, cur_row, wrap_next)` and active SGR state (`fg`, `bg`, `flags`, `ul_color`) when entering the layer.
- Remembers each `own_cursor=1` layer's own `(cur_col, cur_row, wrap_next)` across switches.
- Restores `layer 0`'s cursor and SGR cleanly on `end` or `select;0` — so background HUD updates never collide with an app's `DECSC`/`DECRC` or shell prompt!

---

## Grapheme Clusters on Upper Layers

Both `put` (`;text=...`) and stream mode (`use`/`select`) attach Unicode combining marks, VS15/VS16 variation selectors, skin-tone modifiers, and ZWJ emoji sequences into the screen's shared grapheme cluster table (`cluster_id`). Upper-layer clusters survive `compact_clusters()` and render through `ensure_cluster` on GPU backends.
