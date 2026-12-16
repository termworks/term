# Fonts, Shaping & Procedural Sprites

![HarfBuzz ligatures, Slug Bézier scaled text, styles, variable fonts, and color emoji](images/fonts-typography.png)

![Analytical GPU sprites: box drawing, rounded/dashed, blocks, shades, sextants, Braille, and Powerline](images/fonts-sprites-all.png)

## Font Engine (`src/platform/font/`)

`term` combines **Fontconfig**, **FreeType2**, and **HarfBuzz** for crisp, subpixel-accurate typography:

- **4 primary style faces**: `family` (regular), `bold`, `italic`, `bold_italic` (each accepts `"auto"`, a family name, or `"postscript_name=..."`).
- **Up to 16 automatic fallback faces** discovered via Fontconfig for missing scripts and emoji, plus explicit per-range overrides via `symbol_map` and width overrides via `narrow_symbols`.
- **Stem darkening**: FreeType stem darkening is enabled on `cff`, `type1`, `t1cid`, and `autofitter` modules with `FT_LOAD_TARGET_LIGHT`, composited directly in sRGB (`text_gamma = 1.0`, `linear_compositing = false`) for maximum crispness.
- **HarfBuzz shaping & ligatures**: Enabled by default (`features = { "calt", "liga" }`), supporting ligature runs up to 8 cells wide (`MAX_LIGATURE_SPAN = 8`), variable font axes (`variations`), and `disable_ligatures = "never" | "cursor" | "always"`.
- **Color Emoji**: Rasterizes `FT_LOAD_COLOR` / `BGRA` bitmaps into the dedicated `1024×1024` RGBA8 color atlas.

```lua
term.font.family = "Goku"
term.font.size = 13
term.font.bold = "postscript_name=Goku-700"
term.font.italic = "postscript_name=Goku-200Italic"
term.font.bold_italic = "postscript_name=Goku-600Italic"
term.font.features = { "calt", "liga" }
term.font.symbol_map = {
  ["U+E000-U+F8FF"] = "Symbols Nerd Font Mono",
}
```

Inspect font resolution from the terminal:

```bash
term +list-fonts
term +show-face --font "Goku" --size 13 "Hello -> != ⣿ ─"
```

## Procedural Sprite Rasterizer (`src/core/sprites/`)

Instead of relying on inconsistent font glyphs that misalign across cells, `term` procedurally rasterizes geometric, box-drawing, and UI Unicode ranges directly to the exact `cell_w × cell_h` pixel grid (shared by both GPU and SHM renderers):

| Unicode Range | Sprites |
|---|---|
| `U+2500..U+257F` | Box Drawing (light/heavy/double arms, rounded corners, diagonals, balanced dashed lines `┄┅┈┉╌╍┆┇┊┋╎╏`, scaled via `box_drawing_scale`) |
| `U+2580..U+259F` | Block Elements (half/eighth blocks, quadrants, shades) |
| `U+2800..U+28FF` | Braille Patterns — centered in each half-cell (`[0, w/2)`, `[w/2, w)`) and quarter-cell vertically so tiled dotted lines (`⠒⠒⠒`, `⠉⠉⠉`, `⠤⠤⠤`, `btop` graphs) have uniform spacing with zero 2-by-2 pairing |
| `U+1FB00..U+1FB6F`, `U+1FB70..U+1FBEF` | Symbols for Legacy Computing (sextants, wedges, smooth mosaics) |
| `U+1CD00..U+1CDE5`, `U+1CC1B..U+1CEAF` | Octants & Legacy Supplement |
| `U+25C9..U+25E5` | Geometric Shapes (circles, half-circles, arcs, triangles) |
| `U+EE00..U+EE0B` | FiraCode / Progress bar & spinner segments |
| `U+E0B0..U+E0C7`, `U+E0D2/D4/D6/D7` | Powerline triangles, rounded caps, diagonals, flames, pixelated transitions |

## Text Sizing Protocol (`OSC 66`)

For multi-row scaled headings and fractional text inside the terminal grid, see [`OSC 66`](../osc/osc-66.md).
