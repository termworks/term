# Font Engine (`buzz`) & Typography Pipeline

Since `v0.5.0`, `term` uses the pure-FOL **`buzz`** text shaping and rasterization library (`fol-libs/buzz`) paired with FreeType, HarfBuzz, and Fontconfig for high-DPI, crisp monospace typography.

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
