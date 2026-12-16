# Font Engine (`buzz`) & Typography Pipeline

Since `v0.5.0`, `term` uses the pure-FOL **`buzz`** text shaping and rasterization library (`fol-libs/buzz`) paired with FreeType, HarfBuzz, and Fontconfig for high-DPI, crisp monospace typography.

![Animated buzz Typography, Procedural Sprites & Multi-Script Fallback Scaling](images/varfont-morph-anim.webp)

## Pipeline Overview

1. **Font Discovery & Fallback**:
   - Resolves primary regular, bold, italic, and bold-italic faces via Fontconfig (including `.ttc` `FC_INDEX` selection).
   - Dynamically discovers up to **32 fallback faces** on demand (Emoji, CJK, Nerd Font symbols, Math, Hebrew, Arabic) with zero startup penalty.
2. **Shaping & Ligatures**:
   - HarfBuzz shapes grapheme clusters (`Mode ?2027`) and programming ligatures (`->`, `!==`, `==>`, etc.).
   - Configurable ligature behavior (`disable_ligatures = "never" | "cursor" | "always"`), OpenType features, and variable font axes.
3. **Antialiasing & Stem Darkening (`v0.5.1`)**:
   - Linear-light gamma-correct sRGB blending prevents thin, washed-out stems on dark backgrounds.
   - Asymmetric contrast enhancement (dark-background stem darkening) matches or exceeds native macOS/FreeType clarity without muddying color emoji or Nerd Font icons.
4. **Dual GPU Glyph Atlases**:
   - **`GL_R8` Grayscale Atlas**: Packs antialiased text glyphs and procedural sprites tightly using a shelf allocator with automatic atlas eviction/regeneration.
   - **`GL_RGBA8` Color Atlas**: Stores full-color COLR/CBDT/SBIX emoji bitmaps separately with premultiplied alpha blending.
5. **Procedural Sprites & Icon Normalization**:
   - Box-drawing (`U+2500..U+257F`), block elements (`U+2580..U+259F`), Legacy Computing sextants/octants (`U+1FB00..`), Braille (`U+2800..U+28FF`), and Powerline Extra glyphs are rasterized procedurally at exact integer cell geometry so borders and dotted lines align seamlessly at every zoom level.
   - Nerd Font / symbol icons are normalized to cell metrics so file-manager icons (`yazi`, `trek`, prompts) never clip or overflow adjacent cells.

## Variable Font Rasterization (`fvar` + Auto-`opsz`) & Native `COLRv1`

`src/core/colrv1/lib.fol` and `src/platform/font/ft_ext.fol` extend the rasterizer with full OpenType variable-font design coordinates and native `COLRv1` vector paint-graph evaluation:

- **Variable Font Axes (`FT_Set_Var_Design_Coordinates`)**: parses the SFNT `fvar` table directly (supporting `.ttf`, `.otf`, and `.ttc` collections), auto-computes optical size (`opsz`) from physical point size, applies style-aware `wght`/`slnt`/`ital` defaults, and clamps user `term.font.variation` axes (`wght`, `GRAD`, `opsz`, `wdth`, `slnt`) directly in FreeType rasterization for both mono and LCD RGB output.
- **Native `COLRv1` + `CPAL` Paint Graph Evaluator**: parses `COLR` v1 (`BaseGlyphList` / `LayerList`) and `CPAL` (preferring dark-background palettes and `0xFFFF` foreground inheritance), evaluating `PaintColrLayers`, `PaintSolid`, `PaintLinearGradient` / `PaintRadialGradient` / `PaintSweepGradient` (`PAD`/`REPEAT`/`REFLECT`), `PaintGlyph` / `PaintColrGlyph`, affine transforms, and Porter-Duff/blend `PaintComposite` modes into `RGBA8` with full GPU and CPU fallback parity.

**Before (`term.font.variation = "wght=900"` ignored by FreeType rasterizer, stuck at `wght=400`):**

![Before: variable font stuck at default regular weight 400](images/varfont-colrv1-before.png)

**After (`FT_Set_Var_Design_Coordinates` renders true heavy `wght=900` variable ASCII + CJK glyphs live):**

![After: live GPU variable font rendering wght=900](images/varfont-colrv1-after.png)
