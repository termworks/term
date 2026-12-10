# Kitty Graphics Protocol (`APC G`)

`term` implements the **Kitty Graphics Protocol** for high-resolution inline images, animations, relative placements, and Unicode placeholders, rendered on both the OpenGL GPU pipeline and the CPU SHM fallback.

> **Note on Sixel**: Sixel graphics (`DCS ... q`) are **not** implemented. Use the Kitty Graphics Protocol (`APC G`), which supports 32-bit RGBA alpha, lossless PNG/zlib compression, animation frames, z-index layering, and tmux/multiplexer-safe Unicode placeholders.

## Wire Framing & Limits

```text
ESC _ G <key=value,key=value,...> ; <base64-payload> ESC \
```

- **Buffer capacity**: Up to **16 MiB** per APC frame.
- **Image quota**: **320 MiB** decoded pixel storage per screen buffer, with automatic **LRU eviction** when the quota is exceeded.
- **Screen isolation**: Main and alternate screen buffers maintain completely separate image stores and placement lists.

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
| `t=` | `d` (direct, default), `f` (file path), `t` (temporary file — unlinked after read), `s` (POSIX shared memory `shm_open`) | Data transport medium |
| `m=` | `1` (more chunks follow), `0` (final chunk) | Chunked streaming across multiple `APC G` sequences |
| `q=` | `0` (all replies), `1` (errors only), `2` (silent) | Quiet mode controlling `APC G i=<id>;OK ST` responses |

## Layering, Placement & Coordinates

- **Z-index tiers (`z=`)**:
  - `z < -1073741824` (`INT32_MIN / 2`): Drawn behind cell background colors.
  - `z < 0`: Drawn between cell backgrounds and text glyphs.
  - `z >= 0`: Drawn above text glyphs.
- **Sub-cell positioning & cropping**: `x`, `y`, `w`, `h` (source crop in pixels); `X`, `Y` (sub-cell pixel offsets); `c`, `r` (target columns/rows); `C=1` (do not move cursor after placing).
- **Relative placements (`P=`, `Q=`, `H=`, `V=`)**: Anchor a child placement to a parent image/placement ID with horizontal/vertical cell offsets. Chains up to **depth 32** are resolved; cycles are rejected with `ECYCLE`.

## Unicode Placeholders (`U=1`)

For multiplexers (`hexe`, `tmux`, `zellij`) and TUI split panes that manage their own cell grids, `term` supports virtual placements (`U=1`) referenced via **`U+10EEEE`** combined with Kitty's **297 row/column diacritics** (foreground color encodes the 24-bit image ID, underline color encodes placement ID, and combining diacritics encode the cell's `(row, col)` inside the image).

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
