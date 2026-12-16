# Sixel Graphics (`DCS ... q`)

`term` implements the VT340/xterm **Sixel Graphics Protocol**, enabling inline pixel-accurate images from classic and modern CLI tools (`chafa`, `img2sixel`, `lsix`, `gnuplot`, `viu`, `yazi`, etc.) across all rendering backends (**GPU OpenGL ES 3.0**, **Wayland SHM**, **DRM/KMS**, and headless **`+screenshot`**).

![Animated Transparent VT340 Sixel Multi-Channel Waveform](images/sixel-regis-anim.webp)

## Capability Advertisement

`term` advertises Sixel support via **Primary Device Attributes (`DA1`, `CSI c`)**:

```text
CSI c  ->  CSI ? 62 ; 4 ; 6 ; 22 ; 28 c
```

Attribute `4` signals native Sixel capability so CLI applications auto-select Sixel output when Kitty graphics are not preferred.

## Wire Format

```text
ESC P P1 ; P2 ; P3 q <sixel-data> ESC \
```

- **`P1`** — Pixel aspect ratio (accepted for compatibility; 1:1 square pixels).
- **`P2`** — Background select:
  - `1`: **Transparent** — untouched pixels stay transparent (`alpha = 0`), revealing terminal background/text beneath.
  - `0` or `2` (default): **Opaque** — untouched pixels are filled with the active terminal background color.
- **`P3`** — Horizontal grid size (ignored per modern terminal convention).

### Supported Sixel Operators

| Operator | Syntax | Behavior |
| --- | --- | --- |
| Sixel glyph | `'?'`..`'~'` (`63..126`) | 6 vertical pixels (`bit 0` top .. `bit 5` bottom) at `(x, y..y+5)`, then `x += 1` |
| Repeat (RLE) | `!<Pn><ch>` | Repeats sixel character `<ch>` `<Pn>` times |
| Color select | `#<Pc>` | Selects color register `0..255` (initialized with VT340 16-color defaults) |
| Define RGB | `#<Pc>;2;<r>;<g>;<b>` | Sets register `Pc` using `0..100` percentage RGB |
| Define HLS | `#<Pc>;1;<h>;<l>;<s>` | Sets register `Pc` using VT340 HLS (`H=0..360` with `0=blue`, `L=0..100`, `S=0..100`) |
| Raster attrs | `"<Pan>;<Pad>;<Ph>;<Pv>` | Declares pixel dimensions `(Ph, Pv)` (up to `4096 x 4096`) |
| Graphics CR | `$` | Resets `x = 0` on current 6-pixel band |
| Graphics LF | `-` | Resets `x = 0` and advances `y += 6` |

## DECSET Modes

- **`CSI ? 80 h` / `CSI ? 80 l` (`DECSDM` — Sixel Display Mode)**:
  - Default (`?80l`, scrolling enabled): image is placed at the current cursor position, scrolls the screen if it overflows the bottom margin, and advances the cursor.
  - Enabled (`?80h`, scrolling disabled): image is anchored at `(0, 0)` without scrolling or moving the cursor.
- **`CSI ? 8452 h` / `CSI ? 8452 l` (Sixel Cursor-Right Mode)**:
  - Default (`?8452l`): cursor moves to column `0` of the line immediately below the image.
  - Enabled (`?8452h`): cursor stops immediately to the right of the image on its bottom row.

## Unified Storage & Scrollback

Decoded Sixel bitmaps are uploaded as RGBA8 images into `term`'s unified `KittyState` / `MediaStore` pipeline. Consequently, Sixel graphics automatically scroll into scrollback, survive viewport scrolling, clear on `ED 2`/`ED 3`/alt-screen exit, and appear identically in `term +screenshot` and `Ctrl+Shift+S`.

---

## Native DEC VT340 ReGIS (`DCS ... p`) & Inline Vector Figures

In addition to raster Sixel (`DCS ... q`), `term` natively decodes **DEC VT340 ReGIS** (`ESC P <P1> p <commands> ESC \`) in `src/core/screen/regis.fol` and compiles vector commands directly into the unified GPU vector canvas (`OSC 44300`) instead of downsampling into a low-DPI bitmap.

### Supported ReGIS Commands

| Command | Syntax | Behavior |
| --- | --- | --- |
| Screen | `S(E)`, `S(A[x0,y0][x1,y1])` | Clears ReGIS canvas shapes or sets logical coordinate window (default `0..799` × `0..479`) |
| Write | `W(I(R\|G\|B\|C\|M\|Y\|W\|D\|<0-7>))`, `W(S0\|S1)`, `W(M<n>)` | Selects VT340 pen color, polygon shading toggle, and stroke width multiplier |
| Position | `P[x,y]`, `P[+dx,-dy]` | Moves pen cursor in absolute or signed relative coordinates |
| Vector | `V[x,y]...`, `V(B)[x,y]...(E)` | Draws anti-aliased polylines or shaded polygons via `OSC 44300` vector meshes |
| Curve | `C[+r]`, `C(C)[x,y]`, `C(A<deg>)[x,y]` | Draws GPU SDF circles, center-to-rim circles, and stroked circular arcs |
| Text | `T"..."`, `T'...'` | Places selectable terminal text mapped from ReGIS coordinates to cell grid columns/rows |
| Macrograph | `@:A...@`, `@A` | Records and invokes single-letter ReGIS macrographs (`A`–`Z`) with bounded recursion |

### Inline SVG Figures (`OSC 44300;op=svg`)

`OSC 44300` also advertises `regis,svg` in `OSC 44300;ask` and accepts `op=svg` (or `svg`) as an inline vector figure command accepting standard SVG `d=` path geometry (`M/m/L/l/H/h/V/v/Q/q/C/c/Z/z`), filled and stroked directly on the GPU canvas.

### Before & After Verification

Before native ReGIS (`DCS ... p`) and `OSC 44300;op=svg` support, ReGIS commands were silently ignored:

![Before ReGIS and inline SVG](../architecture/images/regis-vectors-before.png)

After implementation, concentric VT340 ReGIS circles, axes, polyline waveforms, selectable ReGIS text, and inline `OSC 44300;op=svg` Bezier figures render natively on the GPU vector canvas:

![After ReGIS and inline SVG](../architecture/images/regis-vectors-after.png)
