#ifndef TERM_INTERNAL_H
#define TERM_INTERNAL_H

#include <stdint.h>
#include "platform.h"

#define TERM_GLYPH_NONE 0
#define TERM_GLYPH_MONO 1
#define TERM_GLYPH_COLOR 2
#define TERM_MAX_LIGATURE_SPAN 8

struct term_shaped_glyph {
    uint32_t glyph_id;
    uint32_t cluster;
    int32_t x_advance;
    int32_t y_advance;
    int32_t x_offset;
    int32_t y_offset;
};

void *term_dlopen_or(const char *soname, const char *fallback);
int term_font_rasterize_u8(
    struct term_font *font,
    int codepoint,
    int style,
    uint8_t *out_alpha,
    int out_w,
    int out_h
);
int term_font_rasterize_cell(
    struct term_font *font,
    int codepoint,
    int style,
    uint8_t *out_mono,
    uint8_t *out_rgba,
    int out_w,
    int out_h,
    int pua_normalize
);
int term_font_rasterize_cluster(
    struct term_font *font,
    const uint32_t *cps,
    int count,
    int style,
    uint8_t *out_mono,
    uint8_t *out_rgba,
    int out_w,
    int out_h
);
int term_font_has_harfbuzz(const struct term_font *font);
int term_font_has_custom_features(const struct term_font *font);
int term_font_is_narrow_symbol(const struct term_font *font, int cp);
int term_font_primary_has_cp(struct term_font *font, int cp, int style, uint32_t *out_gid);
int term_font_shape_run(
    struct term_font *font,
    int style,
    const uint32_t *cps,
    int count,
    int allow_ligatures,
    struct term_shaped_glyph *out_glyphs,
    int out_cap
);
int term_font_rasterize_shaped_u8(
    struct term_font *font,
    int style,
    const struct term_shaped_glyph *glyphs,
    int glyph_count,
    uint32_t base_cluster,
    uint8_t *out_alpha,
    int out_w,
    int out_h
);
int term_font_px_size(const struct term_font *font);
int term_font_rasterize_sized_rgba(
    struct term_font *font,
    const char *utf8_text,
    int style,
    int scale,
    int frac_n,
    int frac_d,
    int valign,
    int halign,
    int fg_rgb,
    int flags,
    int faint_pct,
    uint8_t *out_rgba,
    int box_w,
    int box_h
);

int term_sprite_has(int cp);
int term_sprite_rasterize_u8(int cp, uint8_t *out, int w, int h);

int term_kms_get_drm_fd(const struct term_kms *kms);
int term_kms_flip_fb(struct term_kms *kms, uint32_t fb_id);
int term_kms_add_fb_handle(
    struct term_kms *kms,
    uint32_t width,
    uint32_t height,
    uint32_t stride,
    uint32_t handle,
    uint32_t *out_fb_id
);
void term_kms_rm_fb_id(struct term_kms *kms, uint32_t fb_id);
void term_kms_blit_rgba(
    struct term_kms *kms,
    const uint8_t *rgba,
    int img_w,
    int img_h,
    int src_x,
    int src_y,
    int src_w,
    int src_h,
    int dst_x,
    int dst_y,
    int dst_w,
    int dst_h
);

struct term_media_frame_view {
    const uint8_t *rgba;
    int width;
    int height;
    uint64_t generation;
};

int term_media_get_frame(
    const struct term_media *media,
    int storage_id,
    int frame_idx,
    struct term_media_frame_view *out_view
);
uint8_t *term_media_decode_file_rgba(const char *path, int *out_w, int *out_h);

#endif
