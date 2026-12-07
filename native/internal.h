#ifndef TERM_INTERNAL_H
#define TERM_INTERNAL_H

#include <stdint.h>
#include "platform.h"

void *term_dlopen_or(const char *soname, const char *fallback);
int term_font_rasterize_u8(
    struct term_font *font,
    int codepoint,
    int bold,
    uint8_t *out_alpha,
    int cell_w,
    int cell_h
);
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

#endif
