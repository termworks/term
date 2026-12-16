# Rendering Pipeline (GPU, SHM, KMS)

`term` uses a three-tier rendering fallback chain so it delivers maximum GPU performance where hardware acceleration is available while still booting cleanly in headless, software, or emergency VT environments.

## 1. Primary Path: Zero-Copy EGL/GLES3/GBM DMA-BUF (`src/platform/gpu/`, `src/render/gpu.fol`)

On Wayland compositors advertising `zwp_linux_dmabuf_v1` (v3+) and on `--kms` consoles:

1. **Device & Context Init**: Probes DRM render nodes `/dev/dri/renderD128..130` (or the KMS DRM FD), creates a `gbm_device`, and initializes surfaceless EGL (`EGL_PLATFORM_SURFACELESS_MESA`) requesting an opportunistic **OpenGL ES 3.1+** context (falling back cleanly to **3.0**). Right after context creation, `probe_gles_caps()` records runtime support for compute shaders, `GL_EXT_blend_func_extended`, `GL_EXT_buffer_storage`, and `GL_EXT_color_buffer_half_float`, exposing live capabilities and VBO upload telemetry via `term @ ls`.
2. **Double-Buffered DMA-BUF Slots**: Allocates two GBM BOs (`slot0`, `slot1`) exported via `gbm_bo_get_fd`, imported as EGL images (`EGL_LINUX_DMA_BUF_EXT`) bound to GLES3 FBO textures, and attached to Wayland via `zwp_linux_dmabuf_v1` (or DRM framebuffers via `drmModeAddFB` on KMS).
3. **Glyph Atlas (`atlas.fol`)**:
   - **R8 monochrome atlas** (`2048×2048`) for normal text, bold/italic, ligatures, and procedural sprites.
   - **RGBA8 color atlas** (`1024×1024`) for color emoji (`FT_LOAD_COLOR` / `BGRA`).
   - 8192-slot open-addressed hash table + fast direct ASCII cache. If the atlas fills or hash probes overflow mid-frame, `atlas_gen` increments and `draw_screen_gpu_tabs_ui` triggers a single full-grid re-upload so no cell is ever drawn stale.
4. **Instanced Cell Drawing (`glsl.fol`, `draw.fol`)**:
   - Each terminal cell is uploaded as a compact 32-byte VBO instance record. `flush_vbo()` uploads only the tight dirty byte span `[vbo_dirty_lo .. vbo_dirty_hi]` using AVX2 staging copies (`vbo_copy_bytes`), avoiding prefix re-uploads of unchanged top rows when editing near the bottom of large terminals.

**Before (hardcoded GLES 3.0 + `0..dirty_hi` prefix upload):**

![Before: GLES 3.0 and prefix VBO upload](images/gles31-vbo-before.png)

**After (opportunistic GLES 3.1/3.2 capability probing + tight `[lo..hi]` span upload):**

![After: GLES 3.2 runtime probes and 7.36 MB VBO upload savings](images/gles31-vbo-after.png)
   - Single-pass opaque draw (`u_pass = 2`) when no Kitty graphics, wallpaper, or active cursor trail are present; switches automatically to 2-pass (`u_pass = 0` backgrounds + `u_pass = 1` foregrounds) to sandwich Kitty graphics tiers (`z < -2^30`, `-2^30 <= z < 0`, `z >= 0`) and smooth cursor trails.
   - Text alpha compositing defaults to `text_gamma = 100` (`1.0`) and `linear_compositing = false`, matching `mmap.fol`'s direct sRGB blend on top of FreeType's stem-darkened outlines for maximum crispness.
5. **Post-Processing Pipeline (`post.fol`)**: When custom GLSL shaders are configured, the scene renders to an offscreen `fbo_scene` and ping-pongs through up to 8 Shadertoy-compatible fragment passes before blitting to the DMA-BUF slot.

## 2. Secondary Path: FreeType + `wl_shm` / KMS Dumb-Buffer CPU Renderer (`src/render/mmap.fol`, `kms.fol`)

If DMA-BUF / EGL initialization fails (or on compositors without `zwp_linux_dmabuf_v1`):

- Pre-caches `u8` alpha bitmaps for ASCII (`32..126`, regular & bold) in `FontAtlas` to avoid per-cell allocations.
- Uses `sprites::sprite_rasterize_u8` for box drawing, blocks, Braille, and Powerline glyphs, and live FreeType `rasterize_cell` / `rasterize_cluster` for Unicode, wide CJK characters, italics, and grapheme clusters.
- Supports selections, search highlights, underlines (including curly/double/dotted/dashed), IME preedit, Kitty graphics (CPU store), progress bar, banners, and Lua UI overlays.

## 3. Emergency Fallback: Built-in 8×16 Bitmap Renderer (`wayland/fallback.fol`, `kms/fallback.fol`)

If FreeType itself cannot be loaded or no font can be opened, `term` still starts using its embedded 8×16 bitmap font (`src/core/font/lib.fol`) over `wl_shm` or DRM dumb buffers.

## Hardware Dual-Source LCD Subpixel Blending & 4× Subpixel X

When the driver advertises `GL_EXT_blend_func_extended` (`dual_src_blend: true`), `src/platform/gpu/glsl.fol` compiles the cell fragment shader with dual fragment outputs (`layout(location=0, index=0) out vec4 o_color; layout(location=0, index=1) out vec4 o_blend;`) and binds `glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC1_COLOR_EXT)` (`0x88FA`) on pass 1:

- **Per-channel RGB subpixel AA everywhere**: LCD glyphs (`v_has_glyph == 3u`) retain full 3-channel RGB subpixel coverage over translucent terminal windows (`opacity < 100`), background images, and Kitty graphics z-layers instead of collapsing to monochrome luminance.
- **4× Subpixel horizontal positioning**: `src/platform/gpu/atlas.fol` (`ensure_glyph_subpx`) keys 4 fractional horizontal phase buckets (`0, 0.25, 0.50, 0.75` px) in the atlas hash table, shifting FreeType outlines via `FT_Outline_Translate` before rasterization.

**Before (single-source blend collapses translucent LCD text to grayscale):**

![Before: translucent LCD text collapsing to monochrome grayscale](images/dual-src-lcd-before.png)

**After (`GL_EXT_blend_func_extended` `SRC1_COLOR` active with 4× subpixel X buckets over 70% translucent surface):**

![After: live GPU dual-source LCD subpixel blending over translucent background](images/dual-src-lcd-after.png)

## Non-Clipping Overflow Glyph Quads & GPU `slot_prev` Scroll-Blit

1. **Non-Clipping `2 * cell_w` Overflow Glyph Pass (`u_pass = 6`)**:
   - Italic swashes (`f`, `j`, `g`, `W`), bold-italic flourishes, and glyphs under narrow horizontal adjustments (`term.font.adjust_cell_w < 0`) often extend past `[0 .. cell_w]`.
   - `font::rasterize_cell_overflow` (`src/platform/font/ft_ext.fol`) checks FreeType's real bitmap bounds (`left < 0` or `left + bw > cell_w`). Overhanging glyphs are packed at `2 * cell_w` width centered at `pad_l = cell_w / 2` in the atlas (`ensure_overflow_glyph`, wired into both `emit_shaped_run` and `ensure_ascii_glyph_fast`), suppressed on the base cell quad, and drawn in a dedicated blended `u_pass = 6` pass (`draw_overflow_glyphs`) shifted left by `-(cell_w / 2)` with full dual-source LCD AA.
2. **GPU Framebuffer `slot_prev -> slot_cur` Scroll-Blit (`begin_frame_scroll_blit`)**:
   - `Screen.lifecycle.scroll_blit_delta` accumulates pure full-screen vertical scrolls (`scroll_up_region`) between presents.
   - When the window size, background, and compositor state are stable (`allow_scissor`), `begin_frame_scroll_blit()` uses `glBlitFramebuffer` from the previously presented DMA-BUF slot (`last_presented_slot`) into the active slot, shifts the retained grid rows in VRAM, and scissors rendering strictly to the newly exposed rows. Live counters (`overflow_glyphs`, `scroll_blits`, `scroll_blit_rows_saved`) are reported in `term @ ls`.

**Before (italic swashes clipped to `[0..cell_w]` and full-frame redraws on every vertical scroll):**

![Before: clipped italic swashes and full-frame scroll redraw](images/overflow-scrollblit-before.png)

**After (296 unclipped `2 * cell_w` overflow quads + 6 GPU `slot_prev` scroll-blits saving 414 rows):**

![After: unclipped italic swashes with GPU slot_prev scroll-blit](images/overflow-scrollblit-after.png)

## GPU-Shader Analytical Box-Drawing, Powerline & Unicode 16 Sprites

Procedural geometric glyphs bypass the R8 bitmap atlas completely on the GPU path (`has_glyph == 4u`):

- `sprites::analytical_encode()` (`src/core/sprites/lib.fol`) packs a 32-bit `(kind << 24) | data` descriptor directly into `CellInst.atlas_xy` (zero texture atlas slots, zero CPU rasterization, zero `glTexSubImage2D` traffic):
  - **Kind 1**: Straight, heavy, double, half, and mixed box-drawing (`U+2500..257F`) via 8-bit arm masks with mitered double-line corners.
  - **Kind 2**: Rounded box arcs (`U+256D..2570`), diagonals (`U+2571..2573`), and dashed strokes (`U+2504..250B`, `U+254C..254F`) evaluated via analytical SDFs.
  - **Kind 3**: Block elements, fractional bars, uniform shades, and 2×2 quadrants (`U+2580..259F`).
  - **Kind 4**: Legacy Computing 2×3 sextants (`U+1FB00..1FB3B`).
  - **Kind 5**: Unicode 16 2×4 octants (`U+1CD00..1CDE5`).
  - **Kind 6**: Braille dot grids (`U+2800..28FF`).
  - **Kind 7**: Powerline filled/outline triangles, rounded pills, and corner diagonals (`U+E0B0..E0BF`, `U+E0D6..E0D7`).
- `eval_analytical_sprite()` (`src/platform/gpu/glsl.fol`) evaluates coverage analytically in `u_pass = 1, 2, 3, 4` at native pixel resolution (and scales cleanly under fractional HiDPI and `OSC 66`). `src/core/sprites/` remains intact for the `wl_shm` and KMS CPU fallbacks. Live counts are exposed as `analytical_sprites` in `term @ ls`.

**Before (CPU-rasterized procedural sprites consuming R8 atlas slots):**

![Before: CPU-rasterized box drawing, Powerline, sextants, and octants](images/analytical-box-before.png)

**After (276 live GPU-analytical sprites evaluated in GLSL with zero atlas slots):**

![After: GPU-shader analytical box drawing, Powerline, sextants, and Unicode 16 octants](images/analytical-box-after.png)

## 10-Bit / 16-Bit Linear Framebuffers & HDR Wayland Output

`term` negotiates high-bit-depth DMA-BUF framebuffers and Wayland HDR color management automatically with graceful fallback:

- **DMA-BUF Format Tier Negotiation (`egl_ctx.fol`, `events.fol`)**: Listens to `zwp_linux_dmabuf_v1` `format`/`modifier` advertisements and ranks candidate GBM formats in descending precision order (`ABGR16161616F` 16-bit half-float -> `ARGB2101010`/`XRGB2101010` 10-bit -> `ARGB8888`/`XRGB8888` 8-bit), verifying GBM allocation, EGLImage import, and `GL_FRAMEBUFFER_COMPLETE` before committing each slot.
- **Extended `wp_color_management_v1` (`color_mgmt.fol`, `glsl.fol`)**: Supports `term.wayland.color_space = "auto" | "srgb" | "display_p3" | "scrgb" | "hdr_pq"`. When the compositor advertises `CM_TF_EXT_LINEAR` (scRGB extended linear) or `CM_PRIM_BT2020` + `CM_TF_ST2084_PQ` (HDR PQ), `apply_gamut()` outputs linear light or Rec.2020 PQ directly into the 16-bit FP16 framebuffer, and `begin_frame()` matches `glClearColor` in linear space.
- **FP16 Post-Processing & Legacy Shadertoy Guard (`post.fol`, `glsl.fol`)**: Scene and ping-pong post-processing FBOs upgrade to `GL_RGBA16F` when high-bit-depth or linear output is active. Custom Shadertoy passes without a `// hdr: linear` pragma are automatically converted from sRGB to linear output under `scrgb_linear` so legacy shaders stay color-accurate. Live state (`fb_format`, `fb_bpc`, `hdr_mode`) is exposed in `term @ ls`.

**Before (8-bit `ARGB8888` sRGB-only framebuffer):**

![Before: 8-bit ARGB8888 sRGB framebuffer](images/hdr-linear-fbo-before.png)

**After (live `ABGR16161616F` 16-bit FP16 DMA-BUF + `wp_color_management_v1` `scrgb_linear`):**

![After: live 16-bit ABGR16161616F linear FBO with Wayland scRGB color management](images/hdr-linear-fbo-after.png)

## Public-Domain Slug GPU Quadratic Bézier Text Engine

Scaled typography (`OSC 66`) renders resolution-independently directly from font Bézier outlines on the GPU using Eric Lengyel's public-domain Slug algorithm:

- **Outline Decomposition & 8×8 Band Compiler (`src/core/slug/lib.fol`, `src/platform/font/ft_ext.fol`)**: Loads unhinted font-unit outlines via `FT_Load_Glyph(..., FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP)` (preserving variable font `fvar` coordinates), decomposes TrueType quadratic contours and midpoint-splits CFF/OTF cubic curves into pure quadratic Béziers, and partitions each glyph into 8 horizontal and 8 vertical sorted acceleration bands.
- **GPU Curve & Band Winding Shader (`src/platform/gpu/slug.fol`)**: Packs quadratic curves into an `RGBA32F` curve texture (`2` texels/curve) and band headers + sorted curve indices into an `RG16UI` band texture. The GLSL ES 3.00 fragment shader computes exact em-space pixel footprints via `fwidth(v_em)`, evaluates the 8-case quadratic root eligibility bitmask (`0x2E74u`) along horizontal and vertical rays with early exit, and outputs crisp anti-aliased vector coverage at any scale without re-rasterizing CPU bitmaps. Bitmap glyphs (such as color emoji) fall back transparently to `rasterize_sized_rgba`. Live telemetry (`slug_glyphs`, `slug_curves`, `slug_draws`) is exposed in `term @ ls`.

**Before (CPU bitmap `OSC 66` scaled textures):**

![Before: CPU bitmap OSC 66 scaled text](images/slug-bezier-before.png)

**After (35 Slug glyphs / 636 GPU quadratic Bézier curves evaluated analytically in GLSL):**

![After: Slug GPU quadratic Bezier winding for OSC 66 scaled text](images/slug-bezier-after.png)

## Optional GLES 3.1 Compute-Shader Cell Grid Fast Path

On GLES 3.1+ GPUs (`src/platform/gpu/compute.fol`), opaque terminal grids can render directly via a single compute dispatch (`layout(local_size_x = 8, local_size_y = 8) in;`, `glDispatchCompute`) with **zero vertex assembly overhead**:

- **Zero-Copy SSBO Binding**: Binds the existing 32-byte-per-cell VBO (`cell_vbo`) directly to `GL_SHADER_STORAGE_BUFFER` binding `0` — zero duplicate upload or buffer copy.
- **Full Feature Parity**: Evaluates wide-char continuations, monochrome R8 / RGBA8 emoji / RGB LCD subpixel glyphs (`texelFetch`), linear-light blending & stem darkening, WCAG contrast enforcement, all analytical sprites (`eval_analytical_sprite`), styled underlines (single/double/curly/dotted/dashed), strikethrough, overline, and all cursor shapes directly in the compute shader, writing into an immutable `GL_RGBA16F` / `GL_RGBA8` storage image (`imageStore`) followed by `glMemoryBarrier` and a single hardware `glBlitFramebuffer` into the active DMA-BUF FBO.
- **Automatic Guard & Config**: Controlled via `term.wayland.gpu_renderer = "auto" | "instanced" | "compute"`. Automatically falls back to the VS+FS instanced renderer whenever incompatible passes are active (opacity `< 100`, wallpaper, custom Shadertoy passes, sub-pixel scroll offset, or overflow glyphs). Live state (`compute_mode`, `compute_active`, `compute_dispatches`) is exposed in `term @ ls`.

**Before (VS+FS instanced cell rasterization):**

![Before: VS+FS instanced cell grid](images/compute-grid-before.png)

**After (GLES 3.1 `glDispatchCompute` cell grid fast path with bit-exact visual parity):**

![After: GLES 3.1 compute-shader cell grid fast path](images/compute-grid-after.png)

## Frame Pacing & Synchronization

- **Wayland frame callbacks**: Presents are gated by `wl_surface.frame` (`frame_pending`), while pending `xdg_surface.configure` events bypass `frame_pending` and flush `ack_configure` atomically right before `wl_surface.commit` to prevent resize deadlocks.
- **DEC Mode `?2026` (Synchronized Output)**: Suppresses drawing while an application brackets a frame with `CSI ? 2026 h` .. `CSI ? 2026 l`, guarded by a 250 ms anti-starvation watchdog (`SyncWatch`).
- **Idle Efficiency**: Cursor blink timers do not mark the window dirty when the cursor is hidden (`btop`, `htop`, `mpv`), unfocused, or after `stop_blinking_after` expires.
