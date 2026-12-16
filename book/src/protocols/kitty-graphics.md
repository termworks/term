# Kitty Graphics Protocol (`APC G`)

`term` implements the **Kitty Graphics Protocol** for high-resolution inline images, animations, relative placements, and Unicode placeholders, rendered with full 3-tier z-ordering across all four backends: **OpenGL ES 3.0 GPU** (bilinear filtering + premultiplied alpha), **Wayland SHM**, **DRM/KMS fallback**, and **headless `+screenshot`**.

![Animated Kitty Graphics Protocol (APC G) 32-Bit RGBA Alpha Showcase](images/kitty-gfx-showcase-anim.webp)

> **Note on Sixel**: Sixel graphics (`DCS ... q`) are **not** implemented. Use the Kitty Graphics Protocol (`APC G`), which supports 32-bit RGBA alpha, lossless PNG/zlib compression, animation frames, z-index layering, and tmux/multiplexer-safe Unicode placeholders.

## Wire Framing & Limits

```text
ESC _ G <key=value,key=value,...> ; <base64-payload> ESC \
```

- **Buffer capacity**: Up to **16 MiB** per APC frame; chunked uploads (`m=1`) capped at **320 MiB** with automatic recovery from abandoned chunks (`CAN`/`SUB`/new `a=`).
- **Image quota**: **320 MiB** decoded pixel storage per screen buffer (including animation frames), with automatic **LRU eviction** (preferring unplaced images first) when the quota is exceeded.
- **Screen & tab isolation**: Main and alternate screen buffers maintain separate image stores and placement lists, and each tab isolates its GPU/media storage namespace and drains textures cleanly on close.

## Actions (`a=`)

| Action | Name | Description |
| --- | --- | --- |
| `t` | Transmit | Upload image data into memory without placing it on screen (default if `a=` omitted when not displaying) |
| `T` | Transmit & Display | Upload image data and immediately create a placement at the cursor |
| `p` | Put (Display) | Place an already-transmitted image (`i=` or `I=`) at the cursor or relative parent |
| `d` | Delete | Delete placements and/or stored image data using selector `d=` |
| `q` | Query | Validate transmission/format support and reply `OK` without storing the image |
| `f` | Frame | Transmit an animation frame (`r=` frame number, `z=` gap ms, `c=` base frame, `X=`/`Y=` background/composition) |
| `a` | Animate | Control animation playback (`s=1` stop, `s=2` loading, `s=3` run; `v=` loop count; `r=` target frame) |
| `c` | Compose | Composite rectangular regions between animation frames |

## Pixel Formats (`f=`), Compression (`o=`) & Transports (`t=`)

| Key | Supported Values | Description |
| --- | --- | --- |
| `f=` | `24` (RGB), `32` (RGBA, default), `100` (PNG) | Payload pixel format (`s=` width and `v=` height required for `24`/`32`) |
| `o=` | `z` | Decompress payload with zlib (`inflate`) before decoding pixels |
| `t=` | `d` (direct, default), `f` (regular file path; rejects `/dev/` except `/dev/shm/`, `/proc/`, `/sys/`), `t` (temporary regular file inside `/tmp/`, `/var/tmp/`, `/dev/shm/`, or `$TMPDIR` containing `tty-graphics-protocol`, unlinked after read), `s` (POSIX shared memory `shm_open`, bounded read + `shm_unlink`) | Data transport medium |
| `m=` | `1` (more chunks follow), `0` (final chunk) | Chunked streaming across multiple `APC G` sequences |
| `q=` | `0` (all replies), `1` (errors only), `2` (silent) | Quiet mode controlling `APC G i=<id>;OK ST` responses |

## Layering, Placement & Coordinates

- **Z-index tiers (`z=`)**:
  - `z < -1073741824` (`INT32_MIN / 2`): Drawn behind cell background colors.
  - `z < 0`: Drawn between cell backgrounds and text glyphs.
  - `z >= 0`: Drawn above text glyphs.
- **Sub-cell positioning & cropping**: `x`, `y`, `w`, `h` (source crop in pixels); `X`, `Y` (sub-cell pixel offsets); `c`, `r` (target columns/rows); `C=1` (do not move cursor after placing).
- **Relative placements (`P=`, `Q=`, `H=`, `V=`)**: Anchor a child placement to a parent image/placement ID (including `U=1` virtual parents) with horizontal/vertical cell offsets. Chains up to **depth 8** are resolved; deeper chains return `ETOODEEP`, cycles return `ECYCLE`, and `Q=` without `P=` returns `EINVAL`.

## Unicode Placeholders (`U=1`)

For multiplexers (`hexe`, `tmux`, `zellij`) and TUI split panes that manage their own cell grids, `term` supports virtual placements (`U=1`) referenced via **`U+10EEEE`** combined with Kitty's **297 row/column diacritics** (foreground color encodes the 24-bit image ID, underline color encodes placement ID, 3rd diacritic `< 256` encodes the top byte of the 32-bit image ID, and combining diacritics encode the cell's `(row, col)` inside the image). Virtual placements default to `z = -1` (between cell backgrounds and text) unless an explicit `z=` is supplied, and default-foreground cells are ignored cleanly.

## Deletion Selectors (`a=d,d=<sel>`)

Lowercase selectors remove **placements only** (keeping image data cached); uppercase selectors also **free the underlying image data** once no placements remain:

| Selector | Scope |
| --- | --- |
| `a` / `A` | All visible placements on the current screen |
| `i` / `I` | By image ID (`i=`) and optional placement ID (`p=`) |
| `n` / `N` | By image number (`I=`) and optional placement ID (`p=`) |
| `c` / `C` | Placements intersecting the current cursor cell |
| `p` / `P` | Placements intersecting cell `(x, y)` |
| `q` / `Q` | Placements intersecting cell `(x, y)` at z-index `z` |
| `r` / `R` | Placements with image IDs in inclusive range `x..y` |
| `x` / `X` | Placements intersecting column `x` |
| `y` / `Y` | Placements intersecting row `y` |
| `z` / `Z` | Placements at exact z-index `z` |
| `f` / `F` | Animation frames of image `i=` |

## Quick Shell Test

```bash
# Query Kitty graphics support (replies ESC _ G i=1;OK ESC \)
printf '\033_Gi=1,s=1,v=1,a=q,t=d,f=24;AAAA\033\\'
```

## Rio Glyph Protocol (Runtime Vector & `COLRv1` APC Streaming)

`term` supports streaming custom vector and multi-color glyphs at runtime over APC without installing fonts (`src/core/screen/glyph_proto.fol`, routed into the Slug GPU Bézier engine and RGBA8 color atlas):

```text
ESC _ G g=<action>,c=<pua_codepoint>,f=<svg|glyf|colrv1>,u=<upem>,a=<advance>;<payload> ESC \
```

- **Actions**: `g=1` defines/updates a glyph, `g=0` deletes `c`, `g=2` clears all custom glyphs, `g=q` queries support (replies `ESC _ Gg=1,ok=1,formats=svg|glyf|colrv1 ESC \`).
- **PUA Security Gate**: Only Private Use Area codepoints (`U+E000–F8FF`, `U+F0000–FFFFD`, `U+100000–10FFFD`) are accepted; non-PUA codepoints are rejected so applications cannot spoof ASCII text.
- **Formats**:
  - `f=svg`: SVG path `d` commands (`M/m/L/l/H/h/V/v/Q/q/C/c/Z/z`) compiled directly into the Slug GPU `RGBA32F` curve + `RG16UI` band textures (renders resolution-independently in both regular cells and `OSC 66` scaled text).
  - `f=glyf`: Base64-encoded OpenType simple `glyf` contour binary decomposed directly into Slug quadratic Béziers.
  - `f=colrv1`: Multi-layer colored vector glyph (`#RRGGBB:<svg_path>|#RRGGBB:<svg_path>`) composited into the RGBA8 color atlas.
- Live count is reported as `custom_glyphs` in `term @ ls`.

**Before (streamed PUA codepoints `U+E900..U+E902` fall back to unrelated font icons):**

![Before: unstreamed PUA codepoints falling back to random font icons](../architecture/images/glyph-protocol-before.png)

**After (4 runtime-streamed Star, Ring, Diamond Slug Bézier glyphs + multi-color `COLRv1` badge in normal cells & `OSC 66` 4×):**

![After: runtime-streamed Rio Glyph Protocol vector and COLRv1 glyphs](../architecture/images/glyph-protocol-after.png)
