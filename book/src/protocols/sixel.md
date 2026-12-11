# Sixel Graphics (`DCS ... q`)

`term` implements the VT340/xterm **Sixel Graphics Protocol**, enabling inline pixel-accurate images from classic and modern CLI tools (`chafa`, `img2sixel`, `lsix`, `gnuplot`, `viu`, `yazi`, etc.) across all rendering backends (**GPU OpenGL ES 3.0**, **Wayland SHM**, **DRM/KMS**, and headless **`+screenshot`**).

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
