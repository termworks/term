#define _GNU_SOURCE
#include "internal.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include <fontconfig/fontconfig.h>
#include <xkbcommon/xkbcommon.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <libseat.h>
#include <libudev.h>
#include <security/pam_appl.h>

#define KMS_MAX_INPUTS 16
#define KMS_EV_CAP 128

#define KMS_EV_NONE 0
#define KMS_EV_KEY_PRESS 1
#define KMS_EV_KEY_RELEASE 2
#define KMS_EV_SEAT_ENABLED 3
#define KMS_EV_SEAT_DISABLED 4
#define KMS_EV_CLOSED 5
#define KMS_EV_RESIZED 6

#define MOD_SHIFT 1
#define MOD_CTRL 2
#define MOD_ALT 4
#define MOD_SUPER 8
#define MOD_CAPS 16

void *term_dlopen_or(const char *soname, const char *fallback) {
    void *h = dlopen(soname, RTLD_NOW | RTLD_LOCAL);
    if (!h && fallback && fallback[0] != '\0') {
        h = dlopen(fallback, RTLD_NOW | RTLD_LOCAL);
    }
    return h;
}

static void *dlopen_or(const char *soname, const char *fallback) {
    return term_dlopen_or(soname, fallback);
}

#ifndef TERM_LIB_FT
#define TERM_LIB_FT ""
#endif
#ifndef TERM_LIB_FC
#define TERM_LIB_FC ""
#endif
#ifndef TERM_LIB_XKB
#define TERM_LIB_XKB ""
#endif
#ifndef TERM_LIB_DRM
#define TERM_LIB_DRM ""
#endif
#ifndef TERM_LIB_SEAT
#define TERM_LIB_SEAT ""
#endif
#ifndef TERM_LIB_UDEV
#define TERM_LIB_UDEV ""
#endif
#ifndef TERM_LIB_PAM
#define TERM_LIB_PAM ""
#endif

/* FreeType + Fontconfig dynamic loader and rasterizer. */

#define TERM_MAX_FALLBACKS 32

struct ft_api {
    void *ft_lib;
    void *fc_lib;
    FT_Error (*init)(FT_Library *);
    FT_Error (*done)(FT_Library);
    FT_Error (*new_face)(FT_Library, const char *, FT_Long, FT_Face *);
    FT_Error (*done_face)(FT_Face);
    FT_Error (*set_pixel_sizes)(FT_Face, FT_UInt, FT_UInt);
    FT_Error (*select_size)(FT_Face, FT_Int);
    FT_UInt (*get_char_index)(FT_Face, FT_ULong);
    FT_Error (*load_glyph)(FT_Face, FT_UInt, FT_Int32);
    FT_Error (*render_glyph)(FT_GlyphSlot, FT_Render_Mode);

    FcBool (*fc_init)(void);
    FcPattern *(*fc_name_parse)(const FcChar8 *);
    FcBool (*fc_pattern_add_int)(FcPattern *, const char *, int);
    FcBool (*fc_pattern_add_charset)(FcPattern *, const char *, const FcCharSet *);
    FcCharSet *(*fc_charset_create)(void);
    FcBool (*fc_charset_add_char)(FcCharSet *, FcChar32);
    void (*fc_charset_destroy)(FcCharSet *);
    FcBool (*fc_config_sub)(FcConfig *, FcPattern *, FcMatchKind);
    void (*fc_default_sub)(FcPattern *);
    FcPattern *(*fc_font_match)(FcConfig *, FcPattern *, FcResult *);
    FcResult (*fc_pattern_get_str)(const FcPattern *, const char *, int, FcChar8 **);
    FcResult (*fc_pattern_get_int)(const FcPattern *, const char *, int, int *);
    void (*fc_pattern_destroy)(FcPattern *);
};

struct term_font {
    struct ft_api api;
    FT_Library lib;
    FT_Face faces[4];
    char family[256];
    char base_path[512];
    int base_index;
    int px_size;
    int cell_w;
    int cell_h;
    int baseline;
    FT_Face fallbacks[TERM_MAX_FALLBACKS];
    char fb_paths[TERM_MAX_FALLBACKS][512];
    int fb_indices[TERM_MAX_FALLBACKS];
    int fb_count;
};

static int load_ft_api(struct ft_api *api) {
    memset(api, 0, sizeof(*api));
    api->ft_lib = dlopen_or("libfreetype.so.6", TERM_LIB_FT);
    if (!api->ft_lib) return 0;
    *(void **)&api->init = dlsym(api->ft_lib, "FT_Init_FreeType");
    *(void **)&api->done = dlsym(api->ft_lib, "FT_Done_FreeType");
    *(void **)&api->new_face = dlsym(api->ft_lib, "FT_New_Face");
    *(void **)&api->done_face = dlsym(api->ft_lib, "FT_Done_Face");
    *(void **)&api->set_pixel_sizes = dlsym(api->ft_lib, "FT_Set_Pixel_Sizes");
    *(void **)&api->select_size = dlsym(api->ft_lib, "FT_Select_Size");
    *(void **)&api->get_char_index = dlsym(api->ft_lib, "FT_Get_Char_Index");
    *(void **)&api->load_glyph = dlsym(api->ft_lib, "FT_Load_Glyph");
    *(void **)&api->render_glyph = dlsym(api->ft_lib, "FT_Render_Glyph");
    if (!api->init || !api->done || !api->new_face || !api->done_face ||
        !api->set_pixel_sizes || !api->get_char_index || !api->load_glyph || !api->render_glyph) {
        dlclose(api->ft_lib);
        memset(api, 0, sizeof(*api));
        return 0;
    }

    api->fc_lib = dlopen_or("libfontconfig.so.1", TERM_LIB_FC);
    if (api->fc_lib) {
        *(void **)&api->fc_init = dlsym(api->fc_lib, "FcInit");
        *(void **)&api->fc_name_parse = dlsym(api->fc_lib, "FcNameParse");
        *(void **)&api->fc_pattern_add_int = dlsym(api->fc_lib, "FcPatternAddInteger");
        *(void **)&api->fc_pattern_add_charset = dlsym(api->fc_lib, "FcPatternAddCharSet");
        *(void **)&api->fc_charset_create = dlsym(api->fc_lib, "FcCharSetCreate");
        *(void **)&api->fc_charset_add_char = dlsym(api->fc_lib, "FcCharSetAddChar");
        *(void **)&api->fc_charset_destroy = dlsym(api->fc_lib, "FcCharSetDestroy");
        *(void **)&api->fc_config_sub = dlsym(api->fc_lib, "FcConfigSubstitute");
        *(void **)&api->fc_default_sub = dlsym(api->fc_lib, "FcDefaultSubstitute");
        *(void **)&api->fc_font_match = dlsym(api->fc_lib, "FcFontMatch");
        *(void **)&api->fc_pattern_get_str = dlsym(api->fc_lib, "FcPatternGetString");
        *(void **)&api->fc_pattern_get_int = dlsym(api->fc_lib, "FcPatternGetInteger");
        *(void **)&api->fc_pattern_destroy = dlsym(api->fc_lib, "FcPatternDestroy");
    }
    return 1;
}

static int apply_face_size(const struct ft_api *api, FT_Face face, int px_size) {
    if (!face) return 0;
    if (api->set_pixel_sizes(face, 0, (FT_UInt)px_size) == 0) return 1;
    if (api->select_size && face->num_fixed_sizes > 0) {
        int best = 0;
        int best_diff = 100000;
        for (int i = 0; i < face->num_fixed_sizes; i++) {
            int diff = face->available_sizes[i].height - px_size;
            if (diff < 0) diff = -diff;
            if (diff < best_diff) {
                best_diff = diff;
                best = i;
            }
        }
        if (api->select_size(face, best) == 0) return 1;
    }
    return 0;
}

static int resolve_font_path(
    const struct ft_api *api,
    const char *family,
    int weight,
    int slant,
    uint32_t req_cp,
    char *out,
    size_t out_cap,
    int *out_index
) {
    if (out_index) *out_index = 0;
    if (!family || family[0] == '\0') family = "monospace";
    if (req_cp == 0 && weight == FC_WEIGHT_REGULAR && slant == FC_SLANT_ROMAN &&
        family[0] == '/' && access(family, R_OK) == 0) {
        snprintf(out, out_cap, "%s", family);
        return 1;
    }
    if (!api->fc_lib || !api->fc_init || !api->fc_name_parse || !api->fc_config_sub ||
        !api->fc_default_sub || !api->fc_font_match || !api->fc_pattern_get_str ||
        !api->fc_pattern_destroy) {
        return 0;
    }
    api->fc_init();
    FcPattern *pat = api->fc_name_parse((const FcChar8 *)(family[0] == '/' ? "monospace" : family));
    if (!pat) return 0;
    if (api->fc_pattern_add_int) {
        if (weight != FC_WEIGHT_REGULAR) api->fc_pattern_add_int(pat, FC_WEIGHT, weight);
        if (slant != FC_SLANT_ROMAN) api->fc_pattern_add_int(pat, FC_SLANT, slant);
    }
    FcCharSet *cs = NULL;
    if (req_cp != 0 && api->fc_charset_create && api->fc_charset_add_char &&
        api->fc_charset_destroy && api->fc_pattern_add_charset) {
        cs = api->fc_charset_create();
        if (cs) {
            api->fc_charset_add_char(cs, (FcChar32)req_cp);
            api->fc_pattern_add_charset(pat, FC_CHARSET, cs);
        }
    }
    api->fc_config_sub(NULL, pat, FcMatchPattern);
    api->fc_default_sub(pat);
    FcResult res = FcResultNoMatch;
    FcPattern *match = api->fc_font_match(NULL, pat, &res);
    int ok = 0;
    if (match) {
        FcChar8 *file = NULL;
        if (api->fc_pattern_get_str(match, FC_FILE, 0, &file) == FcResultMatch && file) {
            snprintf(out, out_cap, "%s", (const char *)file);
            if (out_index && api->fc_pattern_get_int) {
                int idx = 0;
                if (api->fc_pattern_get_int(match, FC_INDEX, 0, &idx) == FcResultMatch && idx >= 0) {
                    *out_index = idx;
                }
            }
            ok = 1;
        }
        api->fc_pattern_destroy(match);
    }
    if (cs) api->fc_charset_destroy(cs);
    api->fc_pattern_destroy(pat);
    return ok;
}

static void update_font_metrics(struct term_font *f) {
    FT_Face base = f->faces[0];
    int asc = (int)((base->size->metrics.ascender + 32) >> 6);
    int desc = (int)(((-base->size->metrics.descender) + 32) >> 6);
    int line_h = (int)((base->size->metrics.height + 32) >> 6);
    if (line_h < asc + desc) line_h = asc + desc;
    if (line_h < f->px_size) line_h = f->px_size;

    int adv = (int)((base->size->metrics.max_advance + 32) >> 6);
    FT_UInt m_idx = f->api.get_char_index(base, (FT_ULong)'M');
    if (m_idx != 0 && f->api.load_glyph(base, m_idx, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) == 0) {
        int m_adv = (int)((base->glyph->advance.x + 32) >> 6);
        if (m_adv > 0) adv = m_adv;
    }
    if (adv < 6) adv = f->px_size / 2;
    if (adv < 6) adv = 6;

    f->cell_w = adv;
    f->cell_h = line_h;
    int extra = line_h - (asc + desc);
    if (asc > 0) {
        f->baseline = asc + (extra > 0 ? extra / 2 : 0);
    } else {
        f->baseline = (line_h * 4) / 5;
    }
}

int term_font_open(const char *family, int px_size, struct term_font **out_font) {
    if (!out_font || !family || px_size < 8 || px_size > 96) {
        return 2;
    }
    *out_font = NULL;
    struct term_font *f = (struct term_font *)calloc(1, sizeof(*f));
    if (!f) return 1;
    if (!load_ft_api(&f->api)) {
        free(f);
        return 1;
    }
    snprintf(f->family, sizeof(f->family), "%s", family[0] ? family : "monospace");
    f->px_size = px_size;

    if (!resolve_font_path(&f->api, f->family, FC_WEIGHT_REGULAR, FC_SLANT_ROMAN, 0, f->base_path, sizeof(f->base_path), &f->base_index)) {
        if (f->api.fc_lib) dlclose(f->api.fc_lib);
        dlclose(f->api.ft_lib);
        free(f);
        return 1;
    }
    if (f->api.init(&f->lib) != 0) {
        if (f->api.fc_lib) dlclose(f->api.fc_lib);
        dlclose(f->api.ft_lib);
        free(f);
        return 1;
    }
    if (f->api.new_face(f->lib, f->base_path, (FT_Long)f->base_index, &f->faces[0]) != 0 ||
        !apply_face_size(&f->api, f->faces[0], px_size)) {
        term_font_close(f);
        return 1;
    }

    const int weights[4] = { FC_WEIGHT_REGULAR, FC_WEIGHT_BOLD, FC_WEIGHT_REGULAR, FC_WEIGHT_BOLD };
    const int slants[4] = { FC_SLANT_ROMAN, FC_SLANT_ROMAN, FC_SLANT_ITALIC, FC_SLANT_ITALIC };
    for (int s = 1; s < 4; s++) {
        char vpath[512];
        int vidx = 0;
        if (resolve_font_path(&f->api, f->family, weights[s], slants[s], 0, vpath, sizeof(vpath), &vidx) &&
            (strcmp(vpath, f->base_path) != 0 || vidx != f->base_index)) {
            FT_Face vf = NULL;
            if (f->api.new_face(f->lib, vpath, (FT_Long)vidx, &vf) == 0) {
                if (apply_face_size(&f->api, vf, px_size)) {
                    f->faces[s] = vf;
                } else {
                    f->api.done_face(vf);
                }
            }
        }
    }

    update_font_metrics(f);
    *out_font = f;
    return 0;
}

int term_font_set_size(struct term_font *f, int px_size) {
    if (!f || !f->faces[0] || px_size < 8 || px_size > 96) return -1;
    if (!apply_face_size(&f->api, f->faces[0], px_size)) return -1;
    f->px_size = px_size;
    for (int s = 1; s < 4; s++) {
        if (f->faces[s]) apply_face_size(&f->api, f->faces[s], px_size);
    }
    for (int i = 0; i < f->fb_count; i++) {
        if (f->fallbacks[i]) apply_face_size(&f->api, f->fallbacks[i], px_size);
    }
    update_font_metrics(f);
    return 0;
}

void term_font_close(struct term_font *f) {
    if (!f) return;
    for (int s = 0; s < 4; s++) {
        if (f->faces[s] && f->api.done_face) f->api.done_face(f->faces[s]);
    }
    for (int i = 0; i < f->fb_count; i++) {
        if (f->fallbacks[i] && f->api.done_face) f->api.done_face(f->fallbacks[i]);
    }
    if (f->lib && f->api.done) f->api.done(f->lib);
    if (f->api.fc_lib) dlclose(f->api.fc_lib);
    if (f->api.ft_lib) dlclose(f->api.ft_lib);
    free(f);
}

int term_font_cell_w(const struct term_font *f) {
    return f ? f->cell_w : 8;
}

int term_font_cell_h(const struct term_font *f) {
    return f ? f->cell_h : 16;
}

static FT_Face select_glyph_face(struct term_font *f, int cp, int style, FT_UInt *out_gidx, int *syn_bold, int *syn_italic) {
    int want_bold = (style & 1) != 0;
    int want_italic = (style & 2) != 0;
    int slot = (want_bold ? 1 : 0) | (want_italic ? 2 : 0);

    FT_Face primary = f->faces[slot];
    *syn_bold = 0;
    *syn_italic = 0;
    if (!primary) {
        if (want_bold && want_italic && f->faces[1]) {
            primary = f->faces[1];
            *syn_italic = 1;
        } else if (want_bold && want_italic && f->faces[2]) {
            primary = f->faces[2];
            *syn_bold = 1;
        } else {
            primary = f->faces[0];
            *syn_bold = want_bold;
            *syn_italic = want_italic;
        }
    }

    FT_UInt gidx = f->api.get_char_index(primary, (FT_ULong)cp);
    if (gidx != 0) {
        *out_gidx = gidx;
        return primary;
    }
    if (primary != f->faces[0]) {
        gidx = f->api.get_char_index(f->faces[0], (FT_ULong)cp);
        if (gidx != 0) {
            *syn_bold = want_bold;
            *syn_italic = want_italic;
            *out_gidx = gidx;
            return f->faces[0];
        }
    }

    for (int i = 0; i < f->fb_count; i++) {
        gidx = f->api.get_char_index(f->fallbacks[i], (FT_ULong)cp);
        if (gidx != 0) {
            *syn_bold = want_bold;
            *syn_italic = want_italic;
            *out_gidx = gidx;
            return f->fallbacks[i];
        }
    }

    if (f->fb_count < TERM_MAX_FALLBACKS) {
        char fpath[512];
        int fidx = 0;
        if (resolve_font_path(&f->api, f->family, FC_WEIGHT_REGULAR, FC_SLANT_ROMAN, (uint32_t)cp, fpath, sizeof(fpath), &fidx)) {
            for (int i = 0; i < f->fb_count; i++) {
                if (strcmp(f->fb_paths[i], fpath) == 0 && f->fb_indices[i] == fidx) return NULL;
            }
            FT_Face nf = NULL;
            if (f->api.new_face(f->lib, fpath, (FT_Long)fidx, &nf) == 0) {
                if (apply_face_size(&f->api, nf, f->px_size)) {
                    gidx = f->api.get_char_index(nf, (FT_ULong)cp);
                    if (gidx != 0) {
                        int idx = f->fb_count++;
                        f->fallbacks[idx] = nf;
                        snprintf(f->fb_paths[idx], sizeof(f->fb_paths[idx]), "%s", fpath);
                        f->fb_indices[idx] = fidx;
                        *syn_bold = want_bold;
                        *syn_italic = want_italic;
                        *out_gidx = gidx;
                        return nf;
                    }
                }
                f->api.done_face(nf);
            }
        }
    }
    return NULL;
}

int term_font_rasterize_u8(
    struct term_font *f,
    int codepoint,
    int style,
    uint8_t *out_alpha,
    int out_w,
    int out_h
) {
    if (!f || !out_alpha || codepoint < 32 || out_w < 1 || out_h != f->cell_h) return 0;
    size_t needed = (size_t)out_w * (size_t)out_h;
    memset(out_alpha, 0, needed);

    FT_UInt gidx = 0;
    int syn_bold = 0;
    int syn_italic = 0;
    FT_Face face = select_glyph_face(f, codepoint, style, &gidx, &syn_bold, &syn_italic);
    if (!face || gidx == 0) return 0;
    if (f->api.load_glyph(face, gidx, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) != 0) return 0;
    if (f->api.render_glyph(face->glyph, FT_RENDER_MODE_NORMAL) != 0) return 0;

    FT_Bitmap *bm = &face->glyph->bitmap;
    int bw = (int)bm->width;
    int bh = (int)bm->rows;
    int pitch = bm->pitch < 0 ? -bm->pitch : bm->pitch;

    if (bm->pixel_mode == FT_PIXEL_MODE_BGRA && bw > 0 && bh > 0) {
        int dw = out_w;
        int dh = out_h;
        int ox = 0;
        int oy = 0;
        if (bw * dh > bh * dw) {
            dh = (bh * dw) / bw;
            if (dh < 1) dh = 1;
            oy = (out_h - dh) / 2;
        } else {
            dw = (bw * dh) / bh;
            if (dw < 1) dw = 1;
            ox = (out_w - dw) / 2;
        }
        for (int dy = 0; dy < dh; dy++) {
            int sy = (dy * bh) / dh;
            const unsigned char *src = bm->buffer + (size_t)sy * (size_t)pitch;
            for (int dx = 0; dx < dw; dx++) {
                int sx = (dx * bw) / dw;
                uint8_t a = src[sx * 4 + 3];
                out_alpha[(size_t)(oy + dy) * (size_t)out_w + (size_t)(ox + dx)] = a;
            }
        }
        return 1;
    }

    int left = face->glyph->bitmap_left;
    int top = f->baseline - face->glyph->bitmap_top;

    int is_fallback = (face != f->faces[0] && face != f->faces[1] && face != f->faces[2] && face != f->faces[3]);
    if (is_fallback) {
        if (bw > 0 && (left < 0 || left + bw > out_w) && bw <= out_w) left = (out_w - bw) / 2;
        if (bh > 0 && (top < 0 || top + bh > out_h) && bh <= out_h) top = (out_h - bh) / 2;
    } else {
        if (left < 0 && left + bw <= out_w) left = 0;
    }

    for (int r = 0; r < bh; r++) {
        int dy = top + r;
        if (dy < 0 || dy >= out_h) continue;
        int shear = syn_italic ? (f->baseline - dy) / 4 : 0;
        const unsigned char *src = bm->buffer + (size_t)r * (size_t)pitch;
        for (int c = 0; c < bw; c++) {
            int dx = left + c + shear;
            if (dx < 0 || dx >= out_w) continue;
            uint8_t v = 0;
            if (bm->pixel_mode == FT_PIXEL_MODE_MONO) {
                v = (src[c >> 3] & (0x80 >> (c & 7))) ? 255 : 0;
            } else {
                v = src[c];
            }
            size_t idx = (size_t)dy * (size_t)out_w + (size_t)dx;
            if (v > out_alpha[idx]) out_alpha[idx] = v;
            if (syn_bold && dx + 1 < out_w) {
                uint8_t bv = (uint8_t)((v * 3u) / 4u);
                if (bv > out_alpha[idx + 1]) out_alpha[idx + 1] = bv;
            }
        }
    }
    return 1;
}

int term_font_rasterize(
    struct term_font *f,
    int codepoint,
    int style,
    long *out_alpha,
    unsigned long alpha_len
) {
    if (!f || !out_alpha || codepoint < 32) return 0;
    int out_w = (style & 4) ? (f->cell_w * 2) : f->cell_w;
    unsigned long needed = (unsigned long)out_w * (unsigned long)f->cell_h;
    if (alpha_len < needed) return 0;
    uint8_t *tmp = (uint8_t *)malloc(needed);
    if (!tmp) return 0;
    int ok = term_font_rasterize_u8(f, codepoint, style & 3, tmp, out_w, f->cell_h);
    if (ok) {
        for (unsigned long i = 0; i < needed; i++) out_alpha[i] = (long)tmp[i];
    } else {
        for (unsigned long i = 0; i < needed; i++) out_alpha[i] = 0;
    }
    free(tmp);
    return ok;
}

struct xkb_api {
    void *lib;
    struct xkb_context *(*context_new)(enum xkb_context_flags);
    void (*context_unref)(struct xkb_context *);
    struct xkb_keymap *(*keymap_new_from_names)(
        struct xkb_context *, const struct xkb_rule_names *, enum xkb_keymap_compile_flags);
    struct xkb_keymap *(*keymap_new_from_string)(
        struct xkb_context *, const char *, enum xkb_keymap_format, enum xkb_keymap_compile_flags);
    void (*keymap_unref)(struct xkb_keymap *);
    struct xkb_state *(*state_new)(struct xkb_keymap *);
    void (*state_unref)(struct xkb_state *);
    enum xkb_state_component (*state_update_mask)(
        struct xkb_state *, xkb_mod_mask_t, xkb_mod_mask_t, xkb_mod_mask_t,
        xkb_layout_index_t, xkb_layout_index_t, xkb_layout_index_t);
    uint32_t (*state_key_get_utf32)(struct xkb_state *, xkb_keycode_t);
    xkb_mod_index_t (*keymap_mod_get_index)(struct xkb_keymap *, const char *);
};

struct term_xkb {
    struct xkb_api api;
    struct xkb_context *ctx;
    struct xkb_keymap *keymap;
    struct xkb_state *state;
    xkb_mod_mask_t shift_bit;
    xkb_mod_mask_t ctrl_bit;
    xkb_mod_mask_t alt_bit;
    xkb_mod_mask_t super_bit;
    xkb_mod_mask_t caps_bit;
};

static void cache_xkb_mod_bits(struct term_xkb *x) {
    x->shift_bit = 1u;
    x->caps_bit = 2u;
    x->ctrl_bit = 4u;
    x->alt_bit = 8u;
    x->super_bit = 64u;
    if (!x->keymap || !x->api.keymap_mod_get_index) return;
    xkb_mod_index_t idx;
    idx = x->api.keymap_mod_get_index(x->keymap, XKB_MOD_NAME_SHIFT);
    if (idx != XKB_MOD_INVALID) x->shift_bit = 1u << idx;
    idx = x->api.keymap_mod_get_index(x->keymap, XKB_MOD_NAME_CAPS);
    if (idx != XKB_MOD_INVALID) x->caps_bit = 1u << idx;
    idx = x->api.keymap_mod_get_index(x->keymap, XKB_MOD_NAME_CTRL);
    if (idx != XKB_MOD_INVALID) x->ctrl_bit = 1u << idx;
    idx = x->api.keymap_mod_get_index(x->keymap, XKB_MOD_NAME_ALT);
    if (idx != XKB_MOD_INVALID) x->alt_bit = 1u << idx;
    idx = x->api.keymap_mod_get_index(x->keymap, XKB_MOD_NAME_LOGO);
    if (idx != XKB_MOD_INVALID) x->super_bit = 1u << idx;
}

int term_xkb_open(struct term_xkb **out_xkb) {
    if (!out_xkb) return 2;
    *out_xkb = NULL;
    struct term_xkb *x = (struct term_xkb *)calloc(1, sizeof(*x));
    if (!x) return 1;
    x->api.lib = dlopen_or("libxkbcommon.so.0", TERM_LIB_XKB);
    if (!x->api.lib) {
        free(x);
        return 1;
    }
    *(void **)&x->api.context_new = dlsym(x->api.lib, "xkb_context_new");
    *(void **)&x->api.context_unref = dlsym(x->api.lib, "xkb_context_unref");
    *(void **)&x->api.keymap_new_from_names = dlsym(x->api.lib, "xkb_keymap_new_from_names");
    *(void **)&x->api.keymap_new_from_string = dlsym(x->api.lib, "xkb_keymap_new_from_string");
    *(void **)&x->api.keymap_unref = dlsym(x->api.lib, "xkb_keymap_unref");
    *(void **)&x->api.state_new = dlsym(x->api.lib, "xkb_state_new");
    *(void **)&x->api.state_unref = dlsym(x->api.lib, "xkb_state_unref");
    *(void **)&x->api.state_update_mask = dlsym(x->api.lib, "xkb_state_update_mask");
    *(void **)&x->api.state_key_get_utf32 = dlsym(x->api.lib, "xkb_state_key_get_utf32");
    *(void **)&x->api.keymap_mod_get_index = dlsym(x->api.lib, "xkb_keymap_mod_get_index");

    if (!x->api.context_new || !x->api.context_unref || !x->api.keymap_new_from_names ||
        !x->api.keymap_new_from_string || !x->api.keymap_unref || !x->api.state_new ||
        !x->api.state_unref || !x->api.state_update_mask || !x->api.state_key_get_utf32) {
        dlclose(x->api.lib);
        free(x);
        return 1;
    }
    x->ctx = x->api.context_new(XKB_CONTEXT_NO_FLAGS);
    if (!x->ctx) {
        dlclose(x->api.lib);
        free(x);
        return 1;
    }
    x->keymap = x->api.keymap_new_from_names(x->ctx, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (x->keymap) {
        x->state = x->api.state_new(x->keymap);
        cache_xkb_mod_bits(x);
    }
    *out_xkb = x;
    return 0;
}

void term_xkb_close(struct term_xkb *x) {
    if (!x) return;
    if (x->state && x->api.state_unref) x->api.state_unref(x->state);
    if (x->keymap && x->api.keymap_unref) x->api.keymap_unref(x->keymap);
    if (x->ctx && x->api.context_unref) x->api.context_unref(x->ctx);
    if (x->api.lib) dlclose(x->api.lib);
    free(x);
}

int term_xkb_load_keymap(struct term_xkb *x, const char *keymap_str) {
    if (!x || !x->ctx || !keymap_str || keymap_str[0] == '\0') return -1;
    struct xkb_keymap *km = x->api.keymap_new_from_string(
        x->ctx, keymap_str, XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!km) return -1;
    struct xkb_state *st = x->api.state_new(km);
    if (!st) {
        x->api.keymap_unref(km);
        return -1;
    }
    if (x->state) x->api.state_unref(x->state);
    if (x->keymap) x->api.keymap_unref(x->keymap);
    x->keymap = km;
    x->state = st;
    cache_xkb_mod_bits(x);
    return 0;
}

int term_xkb_key_utf32(struct term_xkb *x, int evdev_code, int mods_mask) {
    if (!x || !x->state || evdev_code < 0) return 0;
    xkb_mod_mask_t depressed = 0;
    xkb_mod_mask_t locked = 0;
    if (mods_mask & MOD_SHIFT) depressed |= x->shift_bit;
    if (mods_mask & MOD_CAPS) locked |= x->caps_bit;
    x->api.state_update_mask(x->state, depressed, 0, locked, 0, 0, 0);
    return (int)x->api.state_key_get_utf32(x->state, (xkb_keycode_t)(evdev_code + 8));
}

/* DRM/KMS + libseat + libudev + evdev boot VT backend. */

struct drm_api {
    void *lib;
    drmModeResPtr (*get_resources)(int);
    void (*free_resources)(drmModeResPtr);
    drmModeConnectorPtr (*get_connector)(int, uint32_t);
    void (*free_connector)(drmModeConnectorPtr);
    drmModeEncoderPtr (*get_encoder)(int, uint32_t);
    void (*free_encoder)(drmModeEncoderPtr);
    drmModeCrtcPtr (*get_crtc)(int, uint32_t);
    void (*free_crtc)(drmModeCrtcPtr);
    int (*set_crtc)(int, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t *, int, drmModeModeInfoPtr);
    int (*add_fb)(int, uint32_t, uint32_t, uint8_t, uint8_t, uint32_t, uint32_t, uint32_t *);
    int (*rm_fb)(int, uint32_t);
    int (*page_flip)(int, uint32_t, uint32_t, uint32_t, void *);
    int (*handle_event)(int, drmEventContextPtr);
};

struct seat_api {
    void *lib;
    struct libseat *(*open_seat)(const struct libseat_seat_listener *, void *);
    int (*close_seat)(struct libseat *);
    int (*get_fd)(struct libseat *);
    int (*dispatch)(struct libseat *, int);
    int (*open_device)(struct libseat *, const char *, int *);
    int (*close_device)(struct libseat *, int);
    int (*disable_seat)(struct libseat *);
    int (*switch_session)(struct libseat *, int);
};

struct udev_api {
    void *lib;
    struct udev *(*new_udev)(void);
    struct udev *(*unref)(struct udev *);
    struct udev_enumerate *(*enum_new)(struct udev *);
    int (*enum_add_match_subsystem)(struct udev_enumerate *, const char *);
    int (*enum_scan_devices)(struct udev_enumerate *);
    struct udev_list_entry *(*enum_get_list_entry)(struct udev_enumerate *);
    struct udev_list_entry *(*list_entry_get_next)(struct udev_list_entry *);
    const char *(*list_entry_get_name)(struct udev_list_entry *);
    struct udev_device *(*dev_new_from_syspath)(struct udev *, const char *);
    const char *(*dev_get_devnode)(struct udev_device *);
    const char *(*dev_get_property)(struct udev_device *, const char *);
    struct udev_device *(*dev_unref)(struct udev_device *);
    struct udev_enumerate *(*enum_unref)(struct udev_enumerate *);
    struct udev_monitor *(*mon_new_from_netlink)(struct udev *, const char *);
    int (*mon_add_match_subsystem)(struct udev_monitor *, const char *, const char *);
    int (*mon_enable_receiving)(struct udev_monitor *);
    int (*mon_get_fd)(struct udev_monitor *);
    struct udev_device *(*mon_receive_device)(struct udev_monitor *);
    struct udev_monitor *(*mon_unref)(struct udev_monitor *);
    const char *(*dev_get_action)(struct udev_device *);
    const char *(*dev_get_subsystem)(struct udev_device *);
};

struct kms_fb {
    uint32_t fb_id;
    uint32_t handle;
    uint32_t pitch;
    uint64_t size;
    uint32_t *pixels;
};

struct kms_ev {
    int kind;
    int a;
    int b;
};

struct term_kms {
    struct drm_api drm;
    struct seat_api seat;
    struct udev_api udev;

    struct libseat *seat_handle;
    int seat_active;
    int drm_fd;
    int drm_dev_id;

    uint32_t conn_id;
    uint32_t crtc_id;
    drmModeModeInfo mode;
    drmModeCrtcPtr saved_crtc;

    struct kms_fb fbs[2];
    int front;
    int width;
    int height;
    int dpi;
    int stride_px;
    struct udev *udev_ctx;
    struct udev_monitor *udev_mon;
    int udev_fd;

    int input_fds[KMS_MAX_INPUTS];
    int input_dev_ids[KMS_MAX_INPUTS];
    int input_count;
    int epoll_fd;
    int mods;

    struct kms_ev queue[KMS_EV_CAP];
    struct kms_ev current;
    int q_head;
    int q_tail;
    int q_count;
};

static void kms_push_ev(struct term_kms *k, int kind, int a, int b) {
    if (k->q_count == KMS_EV_CAP) {
        k->q_head = (k->q_head + 1) % KMS_EV_CAP;
        k->q_count--;
    }
    k->queue[k->q_tail].kind = kind;
    k->queue[k->q_tail].a = a;
    k->queue[k->q_tail].b = b;
    k->q_tail = (k->q_tail + 1) % KMS_EV_CAP;
    k->q_count++;
}

static void on_seat_enable(struct libseat *s, void *data) {
    (void)s;
    struct term_kms *k = (struct term_kms *)data;
    k->seat_active = 1;
    if (k->drm_fd >= 0 && k->fbs[k->front].fb_id != 0) {
        k->drm.set_crtc(k->drm_fd, k->crtc_id, k->fbs[k->front].fb_id, 0, 0, &k->conn_id, 1, &k->mode);
    }
    kms_push_ev(k, KMS_EV_SEAT_ENABLED, 0, 0);
}

static void on_seat_disable(struct libseat *s, void *data) {
    struct term_kms *k = (struct term_kms *)data;
    k->seat_active = 0;
    k->seat.disable_seat(s);
    kms_push_ev(k, KMS_EV_SEAT_DISABLED, 0, 0);
}

static const struct libseat_seat_listener kms_seat_listener = {
    .enable_seat = on_seat_enable,
    .disable_seat = on_seat_disable,
};

static int load_drm_api(struct drm_api *api) {
    memset(api, 0, sizeof(*api));
    api->lib = dlopen_or("libdrm.so.2", TERM_LIB_DRM);
    if (!api->lib) return 0;
    *(void **)&api->get_resources = dlsym(api->lib, "drmModeGetResources");
    *(void **)&api->free_resources = dlsym(api->lib, "drmModeFreeResources");
    *(void **)&api->get_connector = dlsym(api->lib, "drmModeGetConnector");
    *(void **)&api->free_connector = dlsym(api->lib, "drmModeFreeConnector");
    *(void **)&api->get_encoder = dlsym(api->lib, "drmModeGetEncoder");
    *(void **)&api->free_encoder = dlsym(api->lib, "drmModeFreeEncoder");
    *(void **)&api->get_crtc = dlsym(api->lib, "drmModeGetCrtc");
    *(void **)&api->free_crtc = dlsym(api->lib, "drmModeFreeCrtc");
    *(void **)&api->set_crtc = dlsym(api->lib, "drmModeSetCrtc");
    *(void **)&api->add_fb = dlsym(api->lib, "drmModeAddFB");
    *(void **)&api->rm_fb = dlsym(api->lib, "drmModeRmFB");
    *(void **)&api->page_flip = dlsym(api->lib, "drmModePageFlip");
    *(void **)&api->handle_event = dlsym(api->lib, "drmHandleEvent");
    if (!api->get_resources || !api->free_resources || !api->get_connector ||
        !api->free_connector || !api->get_encoder || !api->free_encoder ||
        !api->get_crtc || !api->free_crtc || !api->set_crtc || !api->add_fb || !api->rm_fb) {
        dlclose(api->lib);
        memset(api, 0, sizeof(*api));
        return 0;
    }
    return 1;
}

static int load_seat_api(struct seat_api *api) {
    memset(api, 0, sizeof(*api));
    api->lib = dlopen_or("libseat.so.1", TERM_LIB_SEAT);
    if (!api->lib) return 0;
    *(void **)&api->open_seat = dlsym(api->lib, "libseat_open_seat");
    *(void **)&api->close_seat = dlsym(api->lib, "libseat_close_seat");
    *(void **)&api->get_fd = dlsym(api->lib, "libseat_get_fd");
    *(void **)&api->dispatch = dlsym(api->lib, "libseat_dispatch");
    *(void **)&api->open_device = dlsym(api->lib, "libseat_open_device");
    *(void **)&api->close_device = dlsym(api->lib, "libseat_close_device");
    *(void **)&api->disable_seat = dlsym(api->lib, "libseat_disable_seat");
    *(void **)&api->switch_session = dlsym(api->lib, "libseat_switch_session");
    if (!api->open_seat || !api->close_seat || !api->get_fd || !api->dispatch ||
        !api->open_device || !api->close_device || !api->disable_seat || !api->switch_session) {
        dlclose(api->lib);
        memset(api, 0, sizeof(*api));
        return 0;
    }
    return 1;
}

static void load_udev_api(struct udev_api *api) {
    memset(api, 0, sizeof(*api));
    api->lib = dlopen_or("libudev.so.1", TERM_LIB_UDEV);
    if (!api->lib) return;
    *(void **)&api->new_udev = dlsym(api->lib, "udev_new");
    *(void **)&api->unref = dlsym(api->lib, "udev_unref");
    *(void **)&api->enum_new = dlsym(api->lib, "udev_enumerate_new");
    *(void **)&api->enum_add_match_subsystem = dlsym(api->lib, "udev_enumerate_add_match_subsystem");
    *(void **)&api->enum_scan_devices = dlsym(api->lib, "udev_enumerate_scan_devices");
    *(void **)&api->enum_get_list_entry = dlsym(api->lib, "udev_enumerate_get_list_entry");
    *(void **)&api->list_entry_get_next = dlsym(api->lib, "udev_list_entry_get_next");
    *(void **)&api->list_entry_get_name = dlsym(api->lib, "udev_list_entry_get_name");
    *(void **)&api->dev_new_from_syspath = dlsym(api->lib, "udev_device_new_from_syspath");
    *(void **)&api->dev_get_devnode = dlsym(api->lib, "udev_device_get_devnode");
    *(void **)&api->dev_get_property = dlsym(api->lib, "udev_device_get_property_value");
    *(void **)&api->dev_unref = dlsym(api->lib, "udev_device_unref");
    *(void **)&api->enum_unref = dlsym(api->lib, "udev_enumerate_unref");
    *(void **)&api->mon_new_from_netlink = dlsym(api->lib, "udev_monitor_new_from_netlink");
    *(void **)&api->mon_add_match_subsystem = dlsym(api->lib, "udev_monitor_filter_add_match_subsystem_devtype");
    *(void **)&api->mon_enable_receiving = dlsym(api->lib, "udev_monitor_enable_receiving");
    *(void **)&api->mon_get_fd = dlsym(api->lib, "udev_monitor_get_fd");
    *(void **)&api->mon_receive_device = dlsym(api->lib, "udev_monitor_receive_device");
    *(void **)&api->mon_unref = dlsym(api->lib, "udev_monitor_unref");
    *(void **)&api->dev_get_action = dlsym(api->lib, "udev_device_get_action");
    *(void **)&api->dev_get_subsystem = dlsym(api->lib, "udev_device_get_subsystem");
}

static int kms_alloc_fb(struct term_kms *k, struct kms_fb *fb) {
    struct drm_mode_create_dumb creq;
    memset(&creq, 0, sizeof(creq));
    creq.width = (uint32_t)k->width;
    creq.height = (uint32_t)k->height;
    creq.bpp = 32;
    if (ioctl(k->drm_fd, DRM_IOCTL_MODE_CREATE_DUMB, &creq) < 0) return 0;

    uint32_t fb_id = 0;
    if (k->drm.add_fb(k->drm_fd, creq.width, creq.height, 24, 32, creq.pitch, creq.handle, &fb_id) != 0) {
        struct drm_mode_destroy_dumb dreq = { .handle = creq.handle };
        ioctl(k->drm_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
        return 0;
    }

    struct drm_mode_map_dumb mreq;
    memset(&mreq, 0, sizeof(mreq));
    mreq.handle = creq.handle;
    if (ioctl(k->drm_fd, DRM_IOCTL_MODE_MAP_DUMB, &mreq) < 0) {
        k->drm.rm_fb(k->drm_fd, fb_id);
        struct drm_mode_destroy_dumb dreq = { .handle = creq.handle };
        ioctl(k->drm_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
        return 0;
    }

    void *map = mmap(NULL, (size_t)creq.size, PROT_READ | PROT_WRITE, MAP_SHARED, k->drm_fd, (off_t)mreq.offset);
    if (map == MAP_FAILED) {
        k->drm.rm_fb(k->drm_fd, fb_id);
        struct drm_mode_destroy_dumb dreq = { .handle = creq.handle };
        ioctl(k->drm_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
        return 0;
    }

    fb->fb_id = fb_id;
    fb->handle = creq.handle;
    fb->pitch = creq.pitch;
    fb->size = creq.size;
    fb->pixels = (uint32_t *)map;
    return 1;
}

static void kms_free_fb(struct term_kms *k, struct kms_fb *fb) {
    if (fb->pixels) {
        munmap(fb->pixels, (size_t)fb->size);
        fb->pixels = NULL;
    }
    if (fb->fb_id != 0 && k->drm_fd >= 0 && k->drm.rm_fb) {
        k->drm.rm_fb(k->drm_fd, fb->fb_id);
        fb->fb_id = 0;
    }
    if (fb->handle != 0 && k->drm_fd >= 0) {
        struct drm_mode_destroy_dumb dreq = { .handle = fb->handle };
        ioctl(k->drm_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
        fb->handle = 0;
    }
}

static void kms_open_keyboards(struct term_kms *k) {
    if (!k->udev.lib || !k->udev.new_udev) return;
    struct udev *u = k->udev.new_udev();
    if (!u) return;
    struct udev_enumerate *en = k->udev.enum_new(u);
    if (!en) {
        k->udev.unref(u);
        return;
    }
    k->udev.enum_add_match_subsystem(en, "input");
    k->udev.enum_scan_devices(en);
    struct udev_list_entry *entry = k->udev.enum_get_list_entry(en);
    while (entry && k->input_count < KMS_MAX_INPUTS) {
        const char *syspath = k->udev.list_entry_get_name(entry);
        struct udev_device *dev = k->udev.dev_new_from_syspath(u, syspath);
        if (dev) {
            const char *node = k->udev.dev_get_devnode(dev);
            const char *is_kb = k->udev.dev_get_property(dev, "ID_INPUT_KEYBOARD");
            if (node && is_kb && strcmp(is_kb, "1") == 0) {
                int fd = -1;
                int dev_id = -1;
                if (k->seat_handle) {
                    dev_id = k->seat.open_device(k->seat_handle, node, &fd);
                } else {
                    fd = open(node, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                }
                if (fd >= 0) {
                    int fl = fcntl(fd, F_GETFL, 0);
                    if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
                    k->input_fds[k->input_count] = fd;
                    k->input_dev_ids[k->input_count] = dev_id;
                    k->input_count++;
                }
            }
            k->udev.dev_unref(dev);
        }
        entry = k->udev.list_entry_get_next(entry);
    }
    k->udev.enum_unref(en);
    k->udev.unref(u);
}

int term_kms_open(int vt_num, struct term_kms **out_kms) {
    (void)vt_num;
    if (!out_kms) return 2;
    *out_kms = NULL;
    struct term_kms *k = (struct term_kms *)calloc(1, sizeof(*k));
    if (!k) return 1;
    k->drm_fd = -1;
    k->drm_dev_id = -1;
    k->epoll_fd = -1;
    k->udev_fd = -1;
    k->dpi = 96;

    if (!load_drm_api(&k->drm)) {
        free(k);
        return 1;
    }
    load_udev_api(&k->udev);
    if (load_seat_api(&k->seat)) {
        k->seat_handle = k->seat.open_seat(&kms_seat_listener, k);
        if (k->seat_handle) {
            int tries = 0;
            while (!k->seat_active && tries < 10) {
                if (k->seat.dispatch(k->seat_handle, 100) < 0) break;
                tries++;
            }
        }
    }

    const char *cards[] = { "/dev/dri/card0", "/dev/dri/card1", "/dev/dri/card2" };
    for (int i = 0; i < 3 && k->drm_fd < 0; i++) {
        if (k->seat_handle && k->seat_active) {
            int fd = -1;
            int id = k->seat.open_device(k->seat_handle, cards[i], &fd);
            if (id >= 0 && fd >= 0) {
                k->drm_fd = fd;
                k->drm_dev_id = id;
            }
        } else {
            int fd = open(cards[i], O_RDWR | O_CLOEXEC);
            if (fd >= 0) k->drm_fd = fd;
        }
    }
    if (k->drm_fd < 0) {
        term_kms_close(k);
        return 1;
    }

    drmModeResPtr res = k->drm.get_resources(k->drm_fd);
    if (!res) {
        term_kms_close(k);
        return 1;
    }

    drmModeConnectorPtr chosen_conn = NULL;
    for (int i = 0; i < res->count_connectors; i++) {
        drmModeConnectorPtr conn = k->drm.get_connector(k->drm_fd, res->connectors[i]);
        if (conn && conn->connection == DRM_MODE_CONNECTED && conn->count_modes > 0) {
            chosen_conn = conn;
            break;
        }
        if (conn) k->drm.free_connector(conn);
    }
    if (!chosen_conn) {
        k->drm.free_resources(res);
        term_kms_close(k);
        return 1;
    }

    k->conn_id = chosen_conn->connector_id;
    k->mode = chosen_conn->modes[0];
    for (int i = 0; i < chosen_conn->count_modes; i++) {
        if (chosen_conn->modes[i].type & DRM_MODE_TYPE_PREFERRED) {
            k->mode = chosen_conn->modes[i];
            break;
        }
    }

    if (chosen_conn->encoder_id != 0) {
        drmModeEncoderPtr enc = k->drm.get_encoder(k->drm_fd, chosen_conn->encoder_id);
        if (enc) {
            k->crtc_id = enc->crtc_id;
            k->drm.free_encoder(enc);
        }
    }
    if (k->crtc_id == 0 && res->count_crtcs > 0) {
        k->crtc_id = res->crtcs[0];
    }

    k->width = (int)k->mode.hdisplay;
    k->height = (int)k->mode.vdisplay;
    if (chosen_conn->mmWidth > 0) {
        int calc_dpi = (int)(((uint64_t)k->width * 254u) / ((uint64_t)chosen_conn->mmWidth * 10u));
        if (calc_dpi >= 72 && calc_dpi <= 400) k->dpi = calc_dpi;
    }
    k->drm.free_connector(chosen_conn);
    k->drm.free_resources(res);

    if (k->crtc_id == 0) {
        term_kms_close(k);
        return 1;
    }
    k->saved_crtc = k->drm.get_crtc(k->drm_fd, k->crtc_id);

    if (!kms_alloc_fb(k, &k->fbs[0]) || !kms_alloc_fb(k, &k->fbs[1])) {
        term_kms_close(k);
        return 1;
    }
    k->stride_px = (int)(k->fbs[0].pitch / 4);
    k->front = 0;
    k->seat_active = 1;

    if (k->drm.set_crtc(k->drm_fd, k->crtc_id, k->fbs[0].fb_id, 0, 0, &k->conn_id, 1, &k->mode) != 0) {
        term_kms_close(k);
        return 1;
    }

    kms_open_keyboards(k);
    if (k->udev.lib && k->udev.new_udev && k->udev.mon_new_from_netlink &&
        k->udev.mon_add_match_subsystem && k->udev.mon_enable_receiving && k->udev.mon_get_fd) {
        k->udev_ctx = k->udev.new_udev();
        if (k->udev_ctx) {
            k->udev_mon = k->udev.mon_new_from_netlink(k->udev_ctx, "udev");
            if (k->udev_mon) {
                k->udev.mon_add_match_subsystem(k->udev_mon, "input", NULL);
                k->udev.mon_add_match_subsystem(k->udev_mon, "drm", NULL);
                k->udev.mon_enable_receiving(k->udev_mon);
                k->udev_fd = k->udev.mon_get_fd(k->udev_mon);
                if (k->udev_fd >= 0) {
                    int fl = fcntl(k->udev_fd, F_GETFL, 0);
                    if (fl >= 0) fcntl(k->udev_fd, F_SETFL, fl | O_NONBLOCK);
                }
            }
        }
    }
    k->epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    if (k->epoll_fd >= 0) {
        if (k->seat_handle) {
            int sfd = k->seat.get_fd(k->seat_handle);
            if (sfd >= 0) {
                struct epoll_event ev = { .events = EPOLLIN, .data.fd = sfd };
                epoll_ctl(k->epoll_fd, EPOLL_CTL_ADD, sfd, &ev);
            }
        }
        if (k->udev_fd >= 0) {
            struct epoll_event ev = { .events = EPOLLIN, .data.fd = k->udev_fd };
            epoll_ctl(k->epoll_fd, EPOLL_CTL_ADD, k->udev_fd, &ev);
        }
        for (int i = 0; i < k->input_count; i++) {
            struct epoll_event ev = { .events = EPOLLIN, .data.fd = k->input_fds[i] };
            epoll_ctl(k->epoll_fd, EPOLL_CTL_ADD, k->input_fds[i], &ev);
        }
    }
    *out_kms = k;
    return 0;
}

void term_kms_close(struct term_kms *k) {
    if (!k) return;
    if (k->saved_crtc && k->drm_fd >= 0 && k->drm.set_crtc) {
        k->drm.set_crtc(
            k->drm_fd, k->saved_crtc->crtc_id, k->saved_crtc->buffer_id,
            k->saved_crtc->x, k->saved_crtc->y, &k->conn_id, 1, &k->saved_crtc->mode);
        k->drm.free_crtc(k->saved_crtc);
    }
    kms_free_fb(k, &k->fbs[0]);
    kms_free_fb(k, &k->fbs[1]);

    if (k->epoll_fd >= 0) close(k->epoll_fd);
    if (k->udev_mon && k->udev.mon_unref) k->udev.mon_unref(k->udev_mon);
    if (k->udev_ctx && k->udev.unref) k->udev.unref(k->udev_ctx);
    for (int i = 0; i < k->input_count; i++) {
        if (k->seat_handle && k->input_dev_ids[i] >= 0) {
            k->seat.close_device(k->seat_handle, k->input_dev_ids[i]);
        }
        if (k->input_fds[i] >= 0) close(k->input_fds[i]);
    }
    if (k->seat_handle && k->drm_dev_id >= 0) {
        k->seat.close_device(k->seat_handle, k->drm_dev_id);
    }
    if (k->drm_fd >= 0) close(k->drm_fd);
    if (k->seat_handle && k->seat.close_seat) k->seat.close_seat(k->seat_handle);
    if (k->udev.lib) dlclose(k->udev.lib);
    if (k->seat.lib) dlclose(k->seat.lib);
    if (k->drm.lib) dlclose(k->drm.lib);
    free(k);
}

int term_kms_width(const struct term_kms *k) { return k ? k->width : 0; }
int term_kms_height(const struct term_kms *k) { return k ? k->height : 0; }
int term_kms_dpi(const struct term_kms *k) { return k ? k->dpi : 96; }
int term_kms_active(const struct term_kms *k) { return k ? k->seat_active : 0; }
int term_kms_fd(const struct term_kms *k) { return k ? k->epoll_fd : -1; }

int term_kms_get_drm_fd(const struct term_kms *k) { return k ? k->drm_fd : -1; }

int term_kms_add_fb_handle(
    struct term_kms *k,
    uint32_t width,
    uint32_t height,
    uint32_t stride,
    uint32_t handle,
    uint32_t *out_fb_id
) {
    if (!k || k->drm_fd < 0 || !out_fb_id) return -1;
    return k->drm.add_fb(k->drm_fd, width, height, 24, 32, stride, handle, out_fb_id);
}

void term_kms_rm_fb_id(struct term_kms *k, uint32_t fb_id) {
    if (k && k->drm_fd >= 0 && fb_id != 0 && k->drm.rm_fb) {
        k->drm.rm_fb(k->drm_fd, fb_id);
    }
}

static void on_drm_page_flip(int fd, unsigned int frame, unsigned int sec, unsigned int usec, void *data) {
    (void)fd; (void)frame; (void)sec; (void)usec;
    int *waiting = (int *)data;
    if (waiting) *waiting = 0;
}

int term_kms_flip_fb(struct term_kms *k, uint32_t fb_id) {
    if (!k || !k->seat_active || k->drm_fd < 0 || fb_id == 0) return 0;
    if (k->drm.page_flip && k->drm.handle_event) {
        int waiting = 1;
        if (k->drm.page_flip(k->drm_fd, k->crtc_id, fb_id, DRM_MODE_PAGE_FLIP_EVENT, &waiting) == 0) {
            drmEventContext ev;
            memset(&ev, 0, sizeof(ev));
            ev.version = DRM_EVENT_CONTEXT_VERSION;
            ev.page_flip_handler = on_drm_page_flip;
            int tries = 0;
            while (waiting && tries < 4) {
                struct pollfd pfd = { .fd = k->drm_fd, .events = POLLIN, .revents = 0 };
                int rc = poll(&pfd, 1, 50);
                if (rc > 0 && (pfd.revents & POLLIN)) {
                    k->drm.handle_event(k->drm_fd, &ev);
                } else {
                    break;
                }
                tries++;
            }
            return 0;
        }
    }
    return k->drm.set_crtc(k->drm_fd, k->crtc_id, fb_id, 0, 0, &k->conn_id, 1, &k->mode);
}

int term_kms_switch_vt(struct term_kms *k, int vt_num) {
    if (!k || !k->seat_handle || vt_num < 1) return -1;
    return k->seat.switch_session(k->seat_handle, vt_num);
}

static void kms_update_mod(struct term_kms *k, int code, int val) {
    int bit = 0;
    if (code == KEY_LEFTSHIFT || code == KEY_RIGHTSHIFT) bit = MOD_SHIFT;
    else if (code == KEY_LEFTCTRL || code == KEY_RIGHTCTRL) bit = MOD_CTRL;
    else if (code == KEY_LEFTALT || code == KEY_RIGHTALT) bit = MOD_ALT;
    else if (code == KEY_LEFTMETA || code == KEY_RIGHTMETA) bit = MOD_SUPER;
    else if (code == KEY_CAPSLOCK && val == 1) {
        k->mods ^= MOD_CAPS;
        return;
    }
    if (bit) {
        if (val != 0) k->mods |= bit;
        else k->mods &= ~bit;
    }
}

static void kms_handle_udev(struct term_kms *k) {
    if (!k->udev_mon || !k->udev.mon_receive_device) return;
    struct udev_device *dev = NULL;
    while ((dev = k->udev.mon_receive_device(k->udev_mon)) != NULL) {
        const char *subsys = k->udev.dev_get_subsystem ? k->udev.dev_get_subsystem(dev) : NULL;
        const char *action = k->udev.dev_get_action ? k->udev.dev_get_action(dev) : NULL;
        if (subsys && strcmp(subsys, "input") == 0 && action && strcmp(action, "add") == 0) {
            const char *node = k->udev.dev_get_devnode(dev);
            const char *is_kb = k->udev.dev_get_property(dev, "ID_INPUT_KEYBOARD");
            if (node && is_kb && strcmp(is_kb, "1") == 0 && k->input_count < KMS_MAX_INPUTS) {
                int fd = -1;
                int dev_id = -1;
                if (k->seat_handle) dev_id = k->seat.open_device(k->seat_handle, node, &fd);
                else fd = open(node, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                if (fd >= 0) {
                    int fl = fcntl(fd, F_GETFL, 0);
                    if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
                    k->input_fds[k->input_count] = fd;
                    k->input_dev_ids[k->input_count] = dev_id;
                    if (k->epoll_fd >= 0) {
                        struct epoll_event ev = { .events = EPOLLIN, .data.fd = fd };
                        epoll_ctl(k->epoll_fd, EPOLL_CTL_ADD, fd, &ev);
                    }
                    k->input_count++;
                }
            }
        } else if (subsys && strcmp(subsys, "drm") == 0 && action && strcmp(action, "change") == 0) {
            drmModeConnectorPtr conn = k->drm.get_connector(k->drm_fd, k->conn_id);
            if (conn) {
                if (conn->connection == DRM_MODE_CONNECTED && conn->count_modes > 0) {
                    drmModeModeInfo next = conn->modes[0];
                    for (int i = 0; i < conn->count_modes; i++) {
                        if (conn->modes[i].type & DRM_MODE_TYPE_PREFERRED) { next = conn->modes[i]; break; }
                    }
                    if ((int)next.hdisplay != k->width || (int)next.vdisplay != k->height) {
                        k->mode = next;
                        k->width = (int)next.hdisplay;
                        k->height = (int)next.vdisplay;
                        kms_push_ev(k, KMS_EV_RESIZED, k->width, k->height);
                    }
                }
                k->drm.free_connector(conn);
            }
        }
        k->udev.dev_unref(dev);
    }
}

int term_kms_poll_event(struct term_kms *k, int timeout_ms) {
    if (!k) return KMS_EV_NONE;
    if (k->q_count > 0) {
        k->current = k->queue[k->q_head];
        k->q_head = (k->q_head + 1) % KMS_EV_CAP;
        k->q_count--;
        return k->current.kind;
    }

    struct pollfd pfds[KMS_MAX_INPUTS + 2];
    int nfds = 0;
    int seat_idx = -1;
    int udev_idx = -1;
    if (k->seat_handle) {
        seat_idx = nfds;
        pfds[nfds].fd = k->seat.get_fd(k->seat_handle);
        pfds[nfds].events = POLLIN;
        pfds[nfds].revents = 0;
        nfds++;
    }
    if (k->udev_fd >= 0) {
        udev_idx = nfds;
        pfds[nfds].fd = k->udev_fd;
        pfds[nfds].events = POLLIN;
        pfds[nfds].revents = 0;
        nfds++;
    }
    int input_start = nfds;
    for (int i = 0; i < k->input_count; i++) {
        pfds[nfds].fd = k->input_fds[i];
        pfds[nfds].events = POLLIN;
        pfds[nfds].revents = 0;
        nfds++;
    }

    int rc = poll(pfds, (nfds_t)nfds, timeout_ms);
    if (rc > 0) {
        if (seat_idx >= 0 && (pfds[seat_idx].revents & POLLIN)) {
            k->seat.dispatch(k->seat_handle, 0);
        }
        if (udev_idx >= 0 && (pfds[udev_idx].revents & POLLIN)) {
            kms_handle_udev(k);
        }
        for (int i = 0; i < k->input_count; i++) {
            if (pfds[input_start + i].revents & POLLIN) {
                struct input_event iev;
                while (read(k->input_fds[i], &iev, sizeof(iev)) == (ssize_t)sizeof(iev)) {
                    if (iev.type == EV_KEY) {
                        kms_update_mod(k, (int)iev.code, (int)iev.value);
                        if (iev.value == 1 || iev.value == 2) {
                            kms_push_ev(k, KMS_EV_KEY_PRESS, (int)iev.code, k->mods);
                        } else if (iev.value == 0) {
                            kms_push_ev(k, KMS_EV_KEY_RELEASE, (int)iev.code, k->mods);
                        }
                    }
                }
            }
        }
    }

    if (k->q_count > 0) {
        k->current = k->queue[k->q_head];
        k->q_head = (k->q_head + 1) % KMS_EV_CAP;
        k->q_count--;
        return k->current.kind;
    }
    memset(&k->current, 0, sizeof(k->current));
    return KMS_EV_NONE;
}

int term_kms_event_a(const struct term_kms *k) { return k ? k->current.a : 0; }
int term_kms_event_b(const struct term_kms *k) { return k ? k->current.b : 0; }

void term_kms_clear(struct term_kms *k, int xrgb) {
    if (!k) return;
    int back = 1 - k->front;
    uint32_t *pix = k->fbs[back].pixels;
    if (!pix) return;
    uint32_t color = 0xFF000000u | ((uint32_t)xrgb & 0x00FFFFFFu);
    for (int r = 0; r < k->height; r++) {
        uint32_t *row = pix + (size_t)r * (size_t)k->stride_px;
        for (int c = 0; c < k->width; c++) row[c] = color;
    }
}

void term_kms_fill_rect(struct term_kms *k, int x, int y, int rw, int rh, int xrgb) {
    if (!k || rw <= 0 || rh <= 0) return;
    int back = 1 - k->front;
    uint32_t *pix = k->fbs[back].pixels;
    if (!pix) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + rw > k->width ? k->width : x + rw;
    int y1 = y + rh > k->height ? k->height : y + rh;
    uint32_t color = 0xFF000000u | ((uint32_t)xrgb & 0x00FFFFFFu);
    for (int r = y0; r < y1; r++) {
        uint32_t *row = pix + (size_t)r * (size_t)k->stride_px;
        for (int c = x0; c < x1; c++) row[c] = color;
    }
}

void term_kms_write_pixel(struct term_kms *k, int x, int y, int xrgb) {
    if (!k || x < 0 || y < 0 || x >= k->width || y >= k->height) return;
    int back = 1 - k->front;
    uint32_t *pix = k->fbs[back].pixels;
    if (!pix) return;
    pix[(size_t)y * (size_t)k->stride_px + (size_t)x] = 0xFF000000u | ((uint32_t)xrgb & 0x00FFFFFFu);
}

void term_kms_blit_alpha(
    struct term_kms *k,
    int x,
    int y,
    int w,
    int h,
    const long *alpha,
    unsigned long alpha_len,
    int fg_rgb,
    int bg_rgb
) {
    if (!k || !alpha || w <= 0 || h <= 0) return;
    if (alpha_len < (unsigned long)w * (unsigned long)h) return;
    int back = 1 - k->front;
    uint32_t *pix = k->fbs[back].pixels;
    if (!pix) return;
    uint32_t fr = (uint32_t)((fg_rgb >> 16) & 255);
    uint32_t fg = (uint32_t)((fg_rgb >> 8) & 255);
    uint32_t fb = (uint32_t)(fg_rgb & 255);
    uint32_t br = (uint32_t)((bg_rgb >> 16) & 255);
    uint32_t bg = (uint32_t)((bg_rgb >> 8) & 255);
    uint32_t bb = (uint32_t)(bg_rgb & 255);

    for (int gy = 0; gy < h; gy++) {
        int dy = y + gy;
        if (dy < 0 || dy >= k->height) continue;
        uint32_t *row = pix + (size_t)dy * (size_t)k->stride_px;
        for (int gx = 0; gx < w; gx++) {
            int dx = x + gx;
            if (dx < 0 || dx >= k->width) continue;
            long a_raw = alpha[(size_t)gy * (size_t)w + (size_t)gx];
            uint32_t a = a_raw < 0 ? 0u : (a_raw > 255 ? 255u : (uint32_t)a_raw);
            uint32_t inv = 255u - a;
            uint32_t rr = (fr * a + br * inv + 127u) / 255u;
            uint32_t gg = (fg * a + bg * inv + 127u) / 255u;
            uint32_t b2 = (fb * a + bb * inv + 127u) / 255u;
            row[dx] = 0xFF000000u | (rr << 16) | (gg << 8) | b2;
        }
    }
}

int term_kms_present(struct term_kms *k) {
    if (!k || !k->seat_active || k->drm_fd < 0) return 0;
    int back = 1 - k->front;
    if (term_kms_flip_fb(k, k->fbs[back].fb_id) != 0) {
        return -1;
    }
    k->front = back;
    return 0;
}

/* Optional PAM authentication for native boot greeter mode. */

static int pam_conv_cb(
    int num_msg,
    const struct pam_message **msg,
    struct pam_response **resp,
    void *appdata_ptr
) {
    if (num_msg <= 0 || !resp) return PAM_CONV_ERR;
    struct pam_response *r = (struct pam_response *)calloc((size_t)num_msg, sizeof(*r));
    if (!r) return PAM_BUF_ERR;
    const char *pw = (const char *)appdata_ptr;
    for (int i = 0; i < num_msg; i++) {
        if (msg[i]->msg_style == PAM_PROMPT_ECHO_OFF || msg[i]->msg_style == PAM_PROMPT_ECHO_ON) {
            r[i].resp = pw ? strdup(pw) : strdup("");
            r[i].resp_retcode = 0;
        }
    }
    *resp = r;
    return PAM_SUCCESS;
}

int term_pam_auth(const char *user, const char *password) {
    if (!user || !password || user[0] == '\0') return 2;
    void *lib = dlopen_or("libpam.so.0", TERM_LIB_PAM);
    if (!lib) return 1;
    int (*p_start)(const char *, const char *, const struct pam_conv *, pam_handle_t **);
    int (*p_auth)(pam_handle_t *, int);
    int (*p_acct)(pam_handle_t *, int);
    int (*p_end)(pam_handle_t *, int);
    *(void **)&p_start = dlsym(lib, "pam_start");
    *(void **)&p_auth = dlsym(lib, "pam_authenticate");
    *(void **)&p_acct = dlsym(lib, "pam_acct_mgmt");
    *(void **)&p_end = dlsym(lib, "pam_end");
    if (!p_start || !p_auth || !p_acct || !p_end) {
        dlclose(lib);
        return 1;
    }
    struct pam_conv conv = { .conv = pam_conv_cb, .appdata_ptr = (void *)password };
    pam_handle_t *pamh = NULL;
    int rc = p_start("login", user, &conv, &pamh);
    if (rc == PAM_SUCCESS) rc = p_auth(pamh, 0);
    if (rc == PAM_SUCCESS) rc = p_acct(pamh, 0);
    if (pamh) p_end(pamh, rc);
    dlclose(lib);
    return rc == PAM_SUCCESS ? 0 : 3;
}
