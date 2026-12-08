#define _GNU_SOURCE
#include "internal.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <math.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <termios.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include <fontconfig/fontconfig.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-compose.h>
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
#define KMS_EV_KEY_REPEAT 7

#define MOD_SHIFT 1
#define MOD_CTRL 2
#define MOD_ALT 4
#define MOD_SUPER 8
#define MOD_CAPS 16
#define MOD_NUM 32
#define MOD_HYPER 64
#define MOD_META 128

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
#ifndef TERM_LIB_HB
#define TERM_LIB_HB ""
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

/* FreeType, Fontconfig, and HarfBuzz dynamic loader, shaper, and rasterizer. */

#define TERM_MAX_FALLBACKS 32
#define TERM_MAX_FEATURES 32
#define TERM_MAX_VARIATIONS 16
#define TERM_MAX_SYMMAP 64
#define TERM_MAX_NARROW 64

typedef int hb_bool_t;
typedef uint32_t hb_codepoint_t;
typedef int32_t hb_position_t;
typedef uint32_t hb_mask_t;
typedef uint32_t hb_tag_t;

typedef union {
    uint32_t u32;
    int32_t i32;
    uint16_t u16[2];
    int16_t i16[2];
    uint8_t u8[4];
    int8_t i8[4];
} hb_var_int_t;

typedef struct hb_blob_t hb_blob_t;
typedef struct hb_face_t hb_face_t;
typedef struct hb_font_t hb_font_t;
typedef struct hb_buffer_t hb_buffer_t;

typedef struct {
    hb_codepoint_t codepoint;
    hb_mask_t mask;
    uint32_t cluster;
    hb_var_int_t var1;
    hb_var_int_t var2;
} hb_glyph_info_t;

typedef struct {
    hb_position_t x_advance;
    hb_position_t y_advance;
    hb_position_t x_offset;
    hb_position_t y_offset;
    hb_var_int_t var;
} hb_glyph_position_t;

typedef struct {
    hb_tag_t tag;
    uint32_t value;
    unsigned int start;
    unsigned int end;
} hb_feature_t;

typedef struct {
    hb_tag_t tag;
    float value;
} hb_variation_t;

enum {
    TERM_HB_DIRECTION_LTR = 4,
    TERM_HB_CLUSTER_MONOTONE_CHARS = 1
};

struct hb_api {
    void *lib;
    hb_buffer_t *(*buffer_create)(void);
    void (*buffer_destroy)(hb_buffer_t *);
    void (*buffer_clear_contents)(hb_buffer_t *);
    void (*buffer_set_direction)(hb_buffer_t *, int);
    void (*buffer_set_cluster_level)(hb_buffer_t *, int);
    void (*buffer_add_utf32)(hb_buffer_t *, const uint32_t *, int, unsigned int, int);
    void (*buffer_guess_segment_properties)(hb_buffer_t *);
    hb_glyph_info_t *(*buffer_get_glyph_infos)(hb_buffer_t *, unsigned int *);
    hb_glyph_position_t *(*buffer_get_glyph_positions)(hb_buffer_t *, unsigned int *);
    hb_font_t *(*ft_font_create_referenced)(FT_Face);
    void (*ft_font_changed)(hb_font_t *);
    void (*font_destroy)(hb_font_t *);
    void (*shape)(hb_font_t *, hb_buffer_t *, const hb_feature_t *, unsigned int);
    hb_bool_t (*feature_from_string)(const char *, int, hb_feature_t *);
    void (*font_set_variations)(hb_font_t *, const hb_variation_t *, unsigned int);
    hb_bool_t (*variation_from_string)(const char *, int, hb_variation_t *);
    hb_blob_t *(*blob_create_from_file_or_fail)(const char *);
    void (*blob_destroy)(hb_blob_t *);
    hb_face_t *(*face_create)(hb_blob_t *, unsigned int);
    void (*face_destroy)(hb_face_t *);
    hb_font_t *(*font_create)(hb_face_t *);
    void (*font_set_scale)(hb_font_t *, int, int);
};

struct symbol_map_entry {
    uint32_t lo;
    uint32_t hi;
    char family[128];
};

struct narrow_range {
    uint32_t lo;
    uint32_t hi;
};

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
    FT_Error (*get_mm_var)(FT_Face, FT_MM_Var **);
    FT_Error (*done_mm_var)(FT_Library, FT_MM_Var *);
    FT_Error (*set_var_design_coords)(FT_Face, FT_UInt, FT_Fixed *);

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
    struct hb_api hb;
    FT_Library lib;
    FT_Face faces[4];
    hb_font_t *hb_faces[4];
    char face_paths[4][512];
    int face_indices[4];
    hb_buffer_t *hb_buf;
    char family[256];
    char base_path[512];
    int base_index;
    int px_size;
    int cell_w;
    int cell_h;
    int baseline;
    int adj_cell_w;
    int adj_cell_h;
    int adj_baseline;
    hb_feature_t features[TERM_MAX_FEATURES];
    int feature_count;
    hb_variation_t variations[TERM_MAX_VARIATIONS];
    int variation_count;
    struct symbol_map_entry sym_map[TERM_MAX_SYMMAP];
    int sym_map_count;
    struct narrow_range narrow_ranges[TERM_MAX_NARROW];
    int narrow_count;
    FT_Face fallbacks[TERM_MAX_FALLBACKS];
    hb_font_t *fb_hb_faces[TERM_MAX_FALLBACKS];
    char fb_paths[TERM_MAX_FALLBACKS][512];
    int fb_indices[TERM_MAX_FALLBACKS];
    int fb_count;
};

static int load_hb_api(struct hb_api *hb) {
    memset(hb, 0, sizeof(*hb));
    hb->lib = dlopen_or("libharfbuzz.so.0", TERM_LIB_HB);
    if (!hb->lib) return 0;
    *(void **)&hb->buffer_create = dlsym(hb->lib, "hb_buffer_create");
    *(void **)&hb->buffer_destroy = dlsym(hb->lib, "hb_buffer_destroy");
    *(void **)&hb->buffer_clear_contents = dlsym(hb->lib, "hb_buffer_clear_contents");
    *(void **)&hb->buffer_set_direction = dlsym(hb->lib, "hb_buffer_set_direction");
    *(void **)&hb->buffer_set_cluster_level = dlsym(hb->lib, "hb_buffer_set_cluster_level");
    *(void **)&hb->buffer_add_utf32 = dlsym(hb->lib, "hb_buffer_add_utf32");
    *(void **)&hb->buffer_guess_segment_properties = dlsym(hb->lib, "hb_buffer_guess_segment_properties");
    *(void **)&hb->buffer_get_glyph_infos = dlsym(hb->lib, "hb_buffer_get_glyph_infos");
    *(void **)&hb->buffer_get_glyph_positions = dlsym(hb->lib, "hb_buffer_get_glyph_positions");
    *(void **)&hb->ft_font_create_referenced = dlsym(hb->lib, "hb_ft_font_create_referenced");
    *(void **)&hb->ft_font_changed = dlsym(hb->lib, "hb_ft_font_changed");
    *(void **)&hb->font_destroy = dlsym(hb->lib, "hb_font_destroy");
    *(void **)&hb->shape = dlsym(hb->lib, "hb_shape");
    *(void **)&hb->feature_from_string = dlsym(hb->lib, "hb_feature_from_string");
    *(void **)&hb->font_set_variations = dlsym(hb->lib, "hb_font_set_variations");
    *(void **)&hb->variation_from_string = dlsym(hb->lib, "hb_variation_from_string");
    *(void **)&hb->blob_create_from_file_or_fail = dlsym(hb->lib, "hb_blob_create_from_file_or_fail");
    *(void **)&hb->blob_destroy = dlsym(hb->lib, "hb_blob_destroy");
    *(void **)&hb->face_create = dlsym(hb->lib, "hb_face_create");
    *(void **)&hb->face_destroy = dlsym(hb->lib, "hb_face_destroy");
    *(void **)&hb->font_create = dlsym(hb->lib, "hb_font_create");
    *(void **)&hb->font_set_scale = dlsym(hb->lib, "hb_font_set_scale");

    if (!hb->buffer_create || !hb->buffer_destroy || !hb->buffer_clear_contents ||
        !hb->buffer_set_direction || !hb->buffer_set_cluster_level || !hb->buffer_add_utf32 ||
        !hb->buffer_guess_segment_properties || !hb->buffer_get_glyph_infos ||
        !hb->buffer_get_glyph_positions || !hb->font_destroy || !hb->shape ||
        (!hb->ft_font_create_referenced && (!hb->blob_create_from_file_or_fail || !hb->face_create || !hb->font_create))) {
        dlclose(hb->lib);
        memset(hb, 0, sizeof(*hb));
        return 0;
    }
    return 1;
}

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
    *(void **)&api->get_mm_var = dlsym(api->ft_lib, "FT_Get_MM_Var");
    *(void **)&api->done_mm_var = dlsym(api->ft_lib, "FT_Done_MM_Var");
    *(void **)&api->set_var_design_coords = dlsym(api->ft_lib, "FT_Set_Var_Design_Coordinates");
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

static hb_font_t *create_hb_font(struct term_font *f, FT_Face face, const char *path, int face_idx) {
    if (!f || !f->hb.lib || !face) return NULL;
    if (f->hb.ft_font_create_referenced) {
        return f->hb.ft_font_create_referenced(face);
    }
    if (path && path[0] && f->hb.blob_create_from_file_or_fail && f->hb.face_create && f->hb.font_create) {
        hb_blob_t *blob = f->hb.blob_create_from_file_or_fail(path);
        if (!blob) return NULL;
        hb_face_t *hface = f->hb.face_create(blob, (unsigned int)(face_idx >= 0 ? face_idx : 0));
        if (f->hb.blob_destroy) f->hb.blob_destroy(blob);
        if (!hface) return NULL;
        hb_font_t *hfont = f->hb.font_create(hface);
        if (f->hb.face_destroy) f->hb.face_destroy(hface);
        if (hfont && f->hb.font_set_scale) {
            f->hb.font_set_scale(hfont, f->px_size * 64, f->px_size * 64);
        }
        return hfont;
    }
    return NULL;
}

static void sync_hb_font_size(struct term_font *f, hb_font_t *hbf) {
    if (!f || !f->hb.lib || !hbf) return;
    if (f->hb.ft_font_create_referenced && f->hb.ft_font_changed) {
        f->hb.ft_font_changed(hbf);
    } else if (f->hb.font_set_scale) {
        f->hb.font_set_scale(hbf, f->px_size * 64, f->px_size * 64);
    }
}

static void apply_variations_to_face(struct term_font *f, FT_Face face, hb_font_t *hbf) {
    if (!f || !face) return;
    if (f->api.get_mm_var && f->api.done_mm_var && f->api.set_var_design_coords) {
        FT_MM_Var *mm = NULL;
        if (f->api.get_mm_var(face, &mm) == 0 && mm) {
            if (mm->num_axis > 0 && mm->num_axis <= 64) {
                FT_Fixed coords[64];
                for (FT_UInt i = 0; i < mm->num_axis; i++) {
                    coords[i] = mm->axis[i].def;
                    for (int v = 0; v < f->variation_count; v++) {
                        if ((uint32_t)mm->axis[i].tag == f->variations[v].tag) {
                            long fx = lroundf(f->variations[v].value * 65536.0f);
                            if (fx < mm->axis[i].minimum) fx = mm->axis[i].minimum;
                            if (fx > mm->axis[i].maximum) fx = mm->axis[i].maximum;
                            coords[i] = (FT_Fixed)fx;
                        }
                    }
                }
                f->api.set_var_design_coords(face, mm->num_axis, coords);
            }
            f->api.done_mm_var(f->lib, mm);
        }
    }
    if (hbf) {
        if (f->hb.ft_font_create_referenced && f->hb.ft_font_changed) {
            f->hb.ft_font_changed(hbf);
        } else if (f->hb.font_set_variations) {
            f->hb.font_set_variations(hbf, f->variations, (unsigned int)f->variation_count);
        }
    }
}

static void clear_fallback_faces(struct term_font *f) {
    for (int i = 0; i < f->fb_count; i++) {
        if (f->fb_hb_faces[i] && f->hb.font_destroy) {
            f->hb.font_destroy(f->fb_hb_faces[i]);
            f->fb_hb_faces[i] = NULL;
        }
        if (f->fallbacks[i] && f->api.done_face) {
            f->api.done_face(f->fallbacks[i]);
            f->fallbacks[i] = NULL;
        }
        f->fb_paths[i][0] = '\0';
        f->fb_indices[i] = 0;
    }
    f->fb_count = 0;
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

    int cw = adv + f->adj_cell_w;
    if (cw < 4) cw = 4;
    int ch = line_h + f->adj_cell_h;
    if (ch < 8) ch = 8;

    int extra = ch - (asc + desc);
    int bl = (asc > 0) ? (asc + (extra > 0 ? extra / 2 : 0)) : ((ch * 4) / 5);
    bl += f->adj_baseline;
    if (bl < 1) bl = 1;
    if (bl >= ch) bl = ch - 1;

    f->cell_w = cw;
    f->cell_h = ch;
    f->baseline = bl;
}

static void load_style_variants(struct term_font *f) {
    const int weights[4] = { FC_WEIGHT_REGULAR, FC_WEIGHT_BOLD, FC_WEIGHT_REGULAR, FC_WEIGHT_BOLD };
    const int slants[4] = { FC_SLANT_ROMAN, FC_SLANT_ROMAN, FC_SLANT_ITALIC, FC_SLANT_ITALIC };
    snprintf(f->face_paths[0], sizeof(f->face_paths[0]), "%s", f->base_path);
    f->face_indices[0] = f->base_index;
    f->hb_faces[0] = create_hb_font(f, f->faces[0], f->face_paths[0], f->face_indices[0]);

    for (int s = 1; s < 4; s++) {
        char vpath[512];
        int vidx = 0;
        if (resolve_font_path(&f->api, f->family, weights[s], slants[s], 0, vpath, sizeof(vpath), &vidx) &&
            (strcmp(vpath, f->base_path) != 0 || vidx != f->base_index)) {
            FT_Face vf = NULL;
            if (f->api.new_face(f->lib, vpath, (FT_Long)vidx, &vf) == 0) {
                if (apply_face_size(&f->api, vf, f->px_size)) {
                    f->faces[s] = vf;
                    snprintf(f->face_paths[s], sizeof(f->face_paths[s]), "%s", vpath);
                    f->face_indices[s] = vidx;
                    f->hb_faces[s] = create_hb_font(f, vf, vpath, vidx);
                } else {
                    f->api.done_face(vf);
                }
            }
        }
    }
}

int term_font_open(const char *family, int px_size, struct term_font **out_font) {
    if (!out_font || !family || px_size < 8 || px_size > 256) {
        return 2;
    }
    *out_font = NULL;
    struct term_font *f = (struct term_font *)calloc(1, sizeof(*f));
    if (!f) return 1;
    if (!load_ft_api(&f->api)) {
        free(f);
        return 1;
    }
    load_hb_api(&f->hb);
    if (f->hb.lib) {
        f->hb_buf = f->hb.buffer_create();
    }
    snprintf(f->family, sizeof(f->family), "%s", family[0] ? family : "monospace");
    f->px_size = px_size;

    if (!resolve_font_path(&f->api, f->family, FC_WEIGHT_REGULAR, FC_SLANT_ROMAN, 0, f->base_path, sizeof(f->base_path), &f->base_index)) {
        term_font_close(f);
        return 1;
    }
    if (f->api.init(&f->lib) != 0) {
        term_font_close(f);
        return 1;
    }
    if (f->api.new_face(f->lib, f->base_path, (FT_Long)f->base_index, &f->faces[0]) != 0 ||
        !apply_face_size(&f->api, f->faces[0], px_size)) {
        term_font_close(f);
        return 1;
    }

    load_style_variants(f);
    update_font_metrics(f);
    *out_font = f;
    return 0;
}

int term_font_set_size(struct term_font *f, int px_size) {
    if (!f || !f->faces[0] || px_size < 8 || px_size > 256) return -1;
    if (!apply_face_size(&f->api, f->faces[0], px_size)) return -1;
    f->px_size = px_size;
    sync_hb_font_size(f, f->hb_faces[0]);
    for (int s = 1; s < 4; s++) {
        if (f->faces[s]) {
            apply_face_size(&f->api, f->faces[s], px_size);
            sync_hb_font_size(f, f->hb_faces[s]);
        }
    }
    for (int i = 0; i < f->fb_count; i++) {
        if (f->fallbacks[i]) {
            apply_face_size(&f->api, f->fallbacks[i], px_size);
            sync_hb_font_size(f, f->fb_hb_faces[i]);
        }
    }
    update_font_metrics(f);
    return 0;
}

int term_font_set_family(struct term_font *f, const char *family) {
    if (!f || !f->lib) return -1;
    const char *fam = (family && family[0]) ? family : "monospace";
    char new_path[512];
    int new_idx = 0;
    if (!resolve_font_path(&f->api, fam, FC_WEIGHT_REGULAR, FC_SLANT_ROMAN, 0, new_path, sizeof(new_path), &new_idx)) {
        return -1;
    }
    FT_Face new_base = NULL;
    if (f->api.new_face(f->lib, new_path, (FT_Long)new_idx, &new_base) != 0) return -1;
    if (!apply_face_size(&f->api, new_base, f->px_size)) {
        f->api.done_face(new_base);
        return -1;
    }

    for (int s = 0; s < 4; s++) {
        if (f->hb_faces[s] && f->hb.font_destroy) {
            f->hb.font_destroy(f->hb_faces[s]);
            f->hb_faces[s] = NULL;
        }
        if (f->faces[s] && f->api.done_face) {
            f->api.done_face(f->faces[s]);
            f->faces[s] = NULL;
        }
        f->face_paths[s][0] = '\0';
        f->face_indices[s] = 0;
    }
    clear_fallback_faces(f);

    snprintf(f->family, sizeof(f->family), "%s", fam);
    snprintf(f->base_path, sizeof(f->base_path), "%s", new_path);
    f->base_index = new_idx;
    f->faces[0] = new_base;
    load_style_variants(f);
    if (f->variation_count > 0) {
        for (int s = 0; s < 4; s++) {
            if (f->faces[s]) apply_variations_to_face(f, f->faces[s], f->hb_faces[s]);
        }
    }
    update_font_metrics(f);
    return 0;
}

void term_font_set_features(struct term_font *f, const char *features) {
    if (!f) return;
    f->feature_count = 0;
    if (!features || !features[0] || !f->hb.lib || !f->hb.feature_from_string) return;
    const char *p = features;
    while (*p && f->feature_count < TERM_MAX_FEATURES) {
        while (*p == ' ' || *p == '\t' || *p == ',' || *p == ';' || *p == '\n') p++;
        if (!*p) break;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t' && *p != ',' && *p != ';' && *p != '\n') p++;
        int len = (int)(p - start);
        if (len > 0) {
            hb_feature_t feat;
            memset(&feat, 0, sizeof(feat));
            if (f->hb.feature_from_string(start, len, &feat)) {
                f->features[f->feature_count++] = feat;
            }
        }
    }
}

void term_font_set_variations(struct term_font *f, const char *variations) {
    if (!f) return;
    f->variation_count = 0;
    if (variations && variations[0]) {
        const char *p = variations;
        while (*p && f->variation_count < TERM_MAX_VARIATIONS) {
            while (*p == ' ' || *p == '\t' || *p == ',' || *p == ';' || *p == '\n') p++;
            if (!*p) break;
            const char *start = p;
            while (*p && *p != ' ' && *p != '\t' && *p != ',' && *p != ';' && *p != '\n') p++;
            const char *eq = NULL;
            for (const char *q = start; q < p; q++) {
                if (*q == '=') { eq = q; break; }
            }
            if (eq && (eq - start) == 4 && eq + 1 < p) {
                char vbuf[64];
                size_t vlen = (size_t)(p - (eq + 1));
                if (vlen >= sizeof(vbuf)) vlen = sizeof(vbuf) - 1;
                memcpy(vbuf, eq + 1, vlen);
                vbuf[vlen] = '\0';
                char *endp = NULL;
                float val = strtof(vbuf, &endp);
                if (endp && endp != vbuf) {
                    hb_variation_t var;
                    var.tag = (uint32_t)FT_MAKE_TAG(
                        (unsigned char)start[0], (unsigned char)start[1],
                        (unsigned char)start[2], (unsigned char)start[3]
                    );
                    var.value = val;
                    f->variations[f->variation_count++] = var;
                }
            }
        }
    }
    for (int s = 0; s < 4; s++) {
        if (f->faces[s]) apply_variations_to_face(f, f->faces[s], f->hb_faces[s]);
    }
    if (f->faces[0]) update_font_metrics(f);
}

static int parse_cp_token(const char *s, const char *end, uint32_t *out) {
    while (s < end && (*s == ' ' || *s == '\t')) s++;
    while (end > s && (end[-1] == ' ' || end[-1] == '\t')) end--;
    if (end - s >= 2 && (s[0] == 'U' || s[0] == 'u') && s[1] == '+') s += 2;
    else if (end - s >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    if (s >= end) return 0;
    uint32_t v = 0;
    for (const char *p = s; p < end; p++) {
        int d = -1;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (*p >= 'a' && *p <= 'f') d = 10 + (*p - 'a');
        else if (*p >= 'A' && *p <= 'F') d = 10 + (*p - 'A');
        else return 0;
        if (v > 0x10FFFFu) return 0;
        v = (v << 4) | (uint32_t)d;
    }
    if (v > 0x10FFFFu) return 0;
    *out = v;
    return 1;
}

static int parse_cp_range(const char *s, const char *end, uint32_t *lo, uint32_t *hi) {
    const char *dash = NULL;
    for (const char *p = s; p < end; p++) {
        if (*p == '-') { dash = p; break; }
    }
    if (dash) {
        if (!parse_cp_token(s, dash, lo) || !parse_cp_token(dash + 1, end, hi)) return 0;
        if (*hi < *lo) { uint32_t tmp = *lo; *lo = *hi; *hi = tmp; }
        return 1;
    }
    if (!parse_cp_token(s, end, lo)) return 0;
    *hi = *lo;
    return 1;
}

void term_font_set_symbol_map(struct term_font *f, const char *symbol_map, const char *narrow_symbols) {
    if (!f) return;
    f->sym_map_count = 0;
    f->narrow_count = 0;
    clear_fallback_faces(f);

    if (symbol_map && symbol_map[0]) {
        const char *p = symbol_map;
        while (*p && f->sym_map_count < TERM_MAX_SYMMAP) {
            const char *ls = p;
            while (*p && *p != '\n' && *p != ';') p++;
            const char *le = p;
            if (*p) p++;
            const char *eq = NULL;
            for (const char *q = ls; q < le; q++) {
                if (*q == '=') { eq = q; break; }
            }
            if (!eq || eq == ls || eq + 1 >= le) continue;
            const char *fs = eq + 1;
            const char *fe = le;
            while (fs < fe && (*fs == ' ' || *fs == '\t')) fs++;
            while (fe > fs && (fe[-1] == ' ' || fe[-1] == '\t' || fe[-1] == '\r')) fe--;
            if (fs >= fe) continue;
            const char *rp = ls;
            while (rp < eq && f->sym_map_count < TERM_MAX_SYMMAP) {
                const char *rs = rp;
                while (rp < eq && *rp != ',') rp++;
                uint32_t lo = 0, hi = 0;
                if (parse_cp_range(rs, rp, &lo, &hi)) {
                    struct symbol_map_entry *e = &f->sym_map[f->sym_map_count++];
                    e->lo = lo;
                    e->hi = hi;
                    size_t flen = (size_t)(fe - fs);
                    if (flen >= sizeof(e->family)) flen = sizeof(e->family) - 1;
                    memcpy(e->family, fs, flen);
                    e->family[flen] = '\0';
                }
                if (rp < eq) rp++;
            }
        }
    }

    if (narrow_symbols && narrow_symbols[0]) {
        const char *p = narrow_symbols;
        while (*p && f->narrow_count < TERM_MAX_NARROW) {
            const char *ls = p;
            while (*p && *p != '\n' && *p != ';') p++;
            const char *le = p;
            if (*p) p++;
            const char *eq = le;
            for (const char *q = ls; q < le; q++) {
                if (*q == '=') { eq = q; break; }
            }
            const char *rp = ls;
            while (rp < eq && f->narrow_count < TERM_MAX_NARROW) {
                const char *rs = rp;
                while (rp < eq && *rp != ',') rp++;
                uint32_t lo = 0, hi = 0;
                if (parse_cp_range(rs, rp, &lo, &hi)) {
                    f->narrow_ranges[f->narrow_count].lo = lo;
                    f->narrow_ranges[f->narrow_count].hi = hi;
                    f->narrow_count++;
                }
                if (rp < eq) rp++;
            }
        }
    }
}

int term_font_set_adjust(struct term_font *f, int cw_delta, int ch_delta, int baseline_delta) {
    if (!f || !f->faces[0]) return -1;
    if (cw_delta < -16) cw_delta = -16;
    if (cw_delta > 32) cw_delta = 32;
    if (ch_delta < -16) ch_delta = -16;
    if (ch_delta > 32) ch_delta = 32;
    if (baseline_delta < -16) baseline_delta = -16;
    if (baseline_delta > 16) baseline_delta = 16;
    f->adj_cell_w = cw_delta;
    f->adj_cell_h = ch_delta;
    f->adj_baseline = baseline_delta;
    update_font_metrics(f);
    return 0;
}

void term_font_close(struct term_font *f) {
    if (!f) return;
    if (f->hb_buf && f->hb.buffer_destroy) f->hb.buffer_destroy(f->hb_buf);
    for (int s = 0; s < 4; s++) {
        if (f->hb_faces[s] && f->hb.font_destroy) f->hb.font_destroy(f->hb_faces[s]);
    }
    clear_fallback_faces(f);
    for (int s = 0; s < 4; s++) {
        if (f->faces[s] && f->api.done_face) f->api.done_face(f->faces[s]);
    }
    if (f->lib && f->api.done) f->api.done(f->lib);
    if (f->hb.lib) dlclose(f->hb.lib);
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

int term_font_px_size(const struct term_font *f) {
    return f ? f->px_size : 15;
}

int term_font_has_harfbuzz(const struct term_font *f) {
    return (f && f->hb.lib && f->hb_buf && f->hb_faces[0]) ? 1 : 0;
}

int term_font_has_custom_features(const struct term_font *f) {
    return (f && f->feature_count > 0) ? 1 : 0;
}

static int cmp_str_ptr(const void *a, const void *b) {
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    return strcmp(sa, sb);
}

int term_font_list_families(long *out_buf, unsigned long buf_len) {
    if (!out_buf || buf_len == 0) return 0;
    void *fc_lib = dlopen_or("libfontconfig.so.1", TERM_LIB_FC);
    if (!fc_lib) return 0;
    FcBool (*p_init)(void) = NULL;
    FcPattern *(*p_pat_create)(void) = NULL;
    FcBool (*p_pat_add_int)(FcPattern *, const char *, int) = NULL;
    FcObjectSet *(*p_os_create)(void) = NULL;
    FcBool (*p_os_add)(FcObjectSet *, const char *) = NULL;
    FcFontSet *(*p_font_list)(FcConfig *, FcPattern *, FcObjectSet *) = NULL;
    FcResult (*p_pat_get_str)(const FcPattern *, const char *, int, FcChar8 **) = NULL;
    void (*p_fs_destroy)(FcFontSet *) = NULL;
    void (*p_os_destroy)(FcObjectSet *) = NULL;
    void (*p_pat_destroy)(FcPattern *) = NULL;

    *(void **)&p_init = dlsym(fc_lib, "FcInit");
    *(void **)&p_pat_create = dlsym(fc_lib, "FcPatternCreate");
    *(void **)&p_pat_add_int = dlsym(fc_lib, "FcPatternAddInteger");
    *(void **)&p_os_create = dlsym(fc_lib, "FcObjectSetCreate");
    *(void **)&p_os_add = dlsym(fc_lib, "FcObjectSetAdd");
    *(void **)&p_font_list = dlsym(fc_lib, "FcFontList");
    *(void **)&p_pat_get_str = dlsym(fc_lib, "FcPatternGetString");
    *(void **)&p_fs_destroy = dlsym(fc_lib, "FcFontSetDestroy");
    *(void **)&p_os_destroy = dlsym(fc_lib, "FcObjectSetDestroy");
    *(void **)&p_pat_destroy = dlsym(fc_lib, "FcPatternDestroy");

    if (!p_init || !p_pat_create || !p_pat_add_int || !p_os_create || !p_os_add ||
        !p_font_list || !p_pat_get_str || !p_fs_destroy || !p_os_destroy || !p_pat_destroy) {
        dlclose(fc_lib);
        return 0;
    }

    p_init();
    FcPattern *pat = p_pat_create();
    FcObjectSet *os = p_os_create();
    if (!pat || !os) {
        if (os) p_os_destroy(os);
        if (pat) p_pat_destroy(pat);
        dlclose(fc_lib);
        return 0;
    }
    p_pat_add_int(pat, FC_SPACING, FC_MONO);
    p_os_add(os, FC_FAMILY);
    FcFontSet *fs = p_font_list(NULL, pat, os);

    char **names = NULL;
    int count = 0;
    int cap = 0;
    if (fs && fs->nfont > 0) {
        cap = fs->nfont;
        names = (char **)malloc((size_t)cap * sizeof(char *));
        if (names) {
            for (int i = 0; i < fs->nfont; i++) {
                FcChar8 *fam = NULL;
                if (p_pat_get_str(fs->fonts[i], FC_FAMILY, 0, &fam) == FcResultMatch && fam && fam[0]) {
                    char *dup = strdup((const char *)fam);
                    if (dup) names[count++] = dup;
                }
            }
        }
    }
    if (fs) p_fs_destroy(fs);
    p_os_destroy(os);
    p_pat_destroy(pat);
    dlclose(fc_lib);

    if (count > 1) qsort(names, (size_t)count, sizeof(char *), cmp_str_ptr);
    unsigned long pos = 0;
    for (int i = 0; i < count; i++) {
        if (i == 0 || strcmp(names[i - 1], names[i]) != 0) {
            size_t l = strlen(names[i]);
            if (pos + l + 1u <= buf_len) {
                for (size_t k = 0; k < l; k++) out_buf[pos++] = (long)(unsigned char)names[i][k];
                out_buf[pos++] = '\n';
            }
        }
    }
    for (int i = 0; i < count; i++) {
        free(names[i]);
    }
    free(names);
    return (int)pos;
}

static struct termios g_saved_termios;
static int g_saved_termios_valid = 0;

int term_tty_raw_mode(int fd, int enable) {
    if (fd < 0) return -1;
    if (enable) {
        struct termios cur;
        if (tcgetattr(fd, &cur) != 0) return -1;
        g_saved_termios = cur;
        g_saved_termios_valid = 1;
        struct termios raw = cur;
        cfmakeraw(&raw);
        return tcsetattr(fd, TCSANOW, &raw) == 0 ? 0 : -1;
    }
    if (!g_saved_termios_valid) return 0;
    int rc = tcsetattr(fd, TCSANOW, &g_saved_termios);
    g_saved_termios_valid = 0;
    return rc == 0 ? 0 : -1;
}

int term_font_is_narrow_symbol(const struct term_font *f, int cp) {
    if (!f || cp < 0) return 0;
    uint32_t u = (uint32_t)cp;
    for (int i = 0; i < f->narrow_count; i++) {
        if (u >= f->narrow_ranges[i].lo && u <= f->narrow_ranges[i].hi) return 1;
    }
    return 0;
}

static const char *lookup_symbol_map_family(const struct term_font *f, uint32_t cp) {
    for (int i = 0; i < f->sym_map_count; i++) {
        if (cp >= f->sym_map[i].lo && cp <= f->sym_map[i].hi) {
            return f->sym_map[i].family;
        }
    }
    return NULL;
}

static FT_Face select_primary_face(struct term_font *f, int style, int *out_slot, int *syn_bold, int *syn_italic) {
    int want_bold = (style & 1) != 0;
    int want_italic = (style & 2) != 0;
    int slot = (want_bold ? 1 : 0) | (want_italic ? 2 : 0);

    FT_Face primary = f->faces[slot];
    *syn_bold = 0;
    *syn_italic = 0;
    if (!primary) {
        if (want_bold && want_italic && f->faces[1]) {
            primary = f->faces[1];
            slot = 1;
            *syn_italic = 1;
        } else if (want_bold && want_italic && f->faces[2]) {
            primary = f->faces[2];
            slot = 2;
            *syn_bold = 1;
        } else {
            primary = f->faces[0];
            slot = 0;
            *syn_bold = want_bold;
            *syn_italic = want_italic;
        }
    }
    if (out_slot) *out_slot = slot;
    return primary;
}

int term_font_primary_has_cp(struct term_font *f, int cp, int style, uint32_t *out_gid) {
    if (!f || !f->faces[0] || cp < 32) return 0;
    if (lookup_symbol_map_family(f, (uint32_t)cp) != NULL) return 0;
    int slot = 0, sb = 0, si = 0;
    FT_Face primary = select_primary_face(f, style, &slot, &sb, &si);
    if (!primary || FT_HAS_COLOR(primary)) return 0;
    FT_UInt gid = f->api.get_char_index(primary, (FT_ULong)cp);
    if (gid == 0) return 0;
    if (out_gid) *out_gid = (uint32_t)gid;
    return 1;
}

static FT_Face load_fallback_face(struct term_font *f, const char *family, uint32_t cp, FT_UInt *out_gidx, int *out_fb_idx) {
    char fpath[512];
    int fidx = 0;
    if (!resolve_font_path(&f->api, family, FC_WEIGHT_REGULAR, FC_SLANT_ROMAN, cp, fpath, sizeof(fpath), &fidx)) {
        return NULL;
    }
    for (int i = 0; i < f->fb_count; i++) {
        if (strcmp(f->fb_paths[i], fpath) == 0 && f->fb_indices[i] == fidx) {
            FT_UInt g = f->api.get_char_index(f->fallbacks[i], (FT_ULong)cp);
            if (g != 0) {
                *out_gidx = g;
                if (out_fb_idx) *out_fb_idx = i;
                return f->fallbacks[i];
            }
            return NULL;
        }
    }
    if (f->fb_count >= TERM_MAX_FALLBACKS) return NULL;
    FT_Face nf = NULL;
    if (f->api.new_face(f->lib, fpath, (FT_Long)fidx, &nf) != 0) return NULL;
    if (apply_face_size(&f->api, nf, f->px_size)) {
        FT_UInt g = f->api.get_char_index(nf, (FT_ULong)cp);
        if (g != 0) {
            int idx = f->fb_count++;
            f->fallbacks[idx] = nf;
            snprintf(f->fb_paths[idx], sizeof(f->fb_paths[idx]), "%s", fpath);
            f->fb_indices[idx] = fidx;
            f->fb_hb_faces[idx] = create_hb_font(f, nf, fpath, fidx);
            *out_gidx = g;
            if (out_fb_idx) *out_fb_idx = idx;
            return nf;
        }
    }
    f->api.done_face(nf);
    return NULL;
}

static FT_Face select_glyph_face(
    struct term_font *f,
    int cp,
    int style,
    FT_UInt *out_gidx,
    int *syn_bold,
    int *syn_italic,
    hb_font_t **out_hb
) {
    int want_bold = (style & 1) != 0;
    int want_italic = (style & 2) != 0;
    if (out_hb) *out_hb = NULL;

    const char *mapped_fam = lookup_symbol_map_family(f, (uint32_t)cp);
    if (mapped_fam) {
        int fb_i = -1;
        FT_Face mf = load_fallback_face(f, mapped_fam, (uint32_t)cp, out_gidx, &fb_i);
        if (mf) {
            *syn_bold = want_bold;
            *syn_italic = want_italic;
            if (out_hb && fb_i >= 0) *out_hb = f->fb_hb_faces[fb_i];
            return mf;
        }
    }

    int slot = 0;
    FT_Face primary = select_primary_face(f, style, &slot, syn_bold, syn_italic);
    FT_UInt gidx = f->api.get_char_index(primary, (FT_ULong)cp);
    if (gidx != 0) {
        *out_gidx = gidx;
        if (out_hb) *out_hb = f->hb_faces[slot];
        return primary;
    }
    if (primary != f->faces[0]) {
        gidx = f->api.get_char_index(f->faces[0], (FT_ULong)cp);
        if (gidx != 0) {
            *syn_bold = want_bold;
            *syn_italic = want_italic;
            *out_gidx = gidx;
            if (out_hb) *out_hb = f->hb_faces[0];
            return f->faces[0];
        }
    }

    for (int i = 0; i < f->fb_count; i++) {
        gidx = f->api.get_char_index(f->fallbacks[i], (FT_ULong)cp);
        if (gidx != 0) {
            *syn_bold = want_bold;
            *syn_italic = want_italic;
            *out_gidx = gidx;
            if (out_hb) *out_hb = f->fb_hb_faces[i];
            return f->fallbacks[i];
        }
    }

    int fb_i = -1;
    FT_Face nf = load_fallback_face(f, f->family, (uint32_t)cp, out_gidx, &fb_i);
    if (nf) {
        *syn_bold = want_bold;
        *syn_italic = want_italic;
        if (out_hb && fb_i >= 0) *out_hb = f->fb_hb_faces[fb_i];
        return nf;
    }
    return NULL;
}

int term_font_debug_face(struct term_font *f, int codepoint, long *out_buf, unsigned long buf_len) {
    if (!f || !out_buf || buf_len == 0) return 0;
    FT_UInt gidx = 0;
    int sb = 0, si = 0;
    FT_Face face = select_glyph_face(f, codepoint, 0, &gidx, &sb, &si, NULL);
    char msg[1024];
    if (!face) {
        snprintf(msg, sizeof(msg), "(missing)");
    } else {
        const char *fam = face->family_name ? face->family_name : f->family;
        const char *path = f->base_path;
        int idx = f->base_index;
        int matched = 0;
        for (int s = 0; s < 4; s++) {
            if (f->faces[s] == face) {
                if (f->face_paths[s][0]) path = f->face_paths[s];
                idx = f->face_indices[s];
                matched = 1;
                break;
            }
        }
        if (!matched) {
            for (int i = 0; i < f->fb_count; i++) {
                if (f->fallbacks[i] == face) {
                    path = f->fb_paths[i];
                    idx = f->fb_indices[i];
                    break;
                }
            }
        }
        snprintf(msg, sizeof(msg), "%.255s (%.511s#%d)", fam ? fam : "unknown", path ? path : "", idx);
    }
    size_t len = strlen(msg);
    if (len > buf_len) len = (size_t)buf_len;
    for (size_t i = 0; i < len; i++) out_buf[i] = (long)(unsigned char)msg[i];
    return (int)len;
}

static void downscale_bgra_to_rgba(
    const FT_Bitmap *bm,
    uint8_t *out_rgba,
    uint8_t *out_mono,
    int out_w,
    int out_h
) {
    int bw = (int)bm->width;
    int bh = (int)bm->rows;
    int pitch = bm->pitch < 0 ? -bm->pitch : bm->pitch;
    if (bw <= 0 || bh <= 0) return;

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
        int sy0 = (dy * bh) / dh;
        int sy1 = ((dy + 1) * bh + dh - 1) / dh;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > bh) sy1 = bh;
        for (int dx = 0; dx < dw; dx++) {
            int sx0 = (dx * bw) / dw;
            int sx1 = ((dx + 1) * bw + dw - 1) / dw;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > bw) sx1 = bw;
            uint32_t sr = 0, sg = 0, sb = 0, sa = 0, cnt = 0;
            for (int sy = sy0; sy < sy1; sy++) {
                const unsigned char *row = bm->buffer + (size_t)sy * (size_t)pitch;
                for (int sx = sx0; sx < sx1; sx++) {
                    sb += row[sx * 4 + 0];
                    sg += row[sx * 4 + 1];
                    sr += row[sx * 4 + 2];
                    sa += row[sx * 4 + 3];
                    cnt++;
                }
            }
            if (cnt == 0) continue;
            if (out_rgba) {
                size_t di = ((size_t)(oy + dy) * (size_t)out_w + (size_t)(ox + dx)) * 4u;
                out_rgba[di + 0] = (uint8_t)((sr + cnt / 2u) / cnt);
                out_rgba[di + 1] = (uint8_t)((sg + cnt / 2u) / cnt);
                out_rgba[di + 2] = (uint8_t)((sb + cnt / 2u) / cnt);
                out_rgba[di + 3] = (uint8_t)((sa + cnt / 2u) / cnt);
            } else if (out_mono) {
                size_t di = (size_t)(oy + dy) * (size_t)out_w + (size_t)(ox + dx);
                out_mono[di] = (uint8_t)((sa + cnt / 2u) / cnt);
            }
        }
    }
}

static void downscale_mono_centered(const FT_Bitmap *bm, uint8_t *out_mono, int out_w, int out_h) {
    int bw = (int)bm->width;
    int bh = (int)bm->rows;
    int pitch = bm->pitch < 0 ? -bm->pitch : bm->pitch;
    if (bw <= 0 || bh <= 0) return;

    int pad_x = (out_w >= 10) ? 1 : 0;
    int pad_y = (out_h >= 12) ? 1 : 0;
    int tw = out_w - pad_x * 2;
    int th = out_h - pad_y * 2;
    int dw = tw;
    int dh = th;
    if (bw * dh > bh * dw) {
        dh = (bh * dw) / bw;
        if (dh < 1) dh = 1;
    } else {
        dw = (bw * dh) / bh;
        if (dw < 1) dw = 1;
    }
    int ox = (out_w - dw) / 2;
    int oy = (out_h - dh) / 2;

    for (int dy = 0; dy < dh; dy++) {
        int sy0 = (dy * bh) / dh;
        int sy1 = ((dy + 1) * bh + dh - 1) / dh;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > bh) sy1 = bh;
        for (int dx = 0; dx < dw; dx++) {
            int sx0 = (dx * bw) / dw;
            int sx1 = ((dx + 1) * bw + dw - 1) / dw;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > bw) sx1 = bw;
            uint32_t sum = 0, cnt = 0;
            for (int sy = sy0; sy < sy1; sy++) {
                const unsigned char *row = bm->buffer + (size_t)sy * (size_t)pitch;
                for (int sx = sx0; sx < sx1; sx++) {
                    uint8_t v = (bm->pixel_mode == FT_PIXEL_MODE_MONO)
                        ? ((row[sx >> 3] & (0x80 >> (sx & 7))) ? 255u : 0u)
                        : row[sx];
                    sum += v;
                    cnt++;
                }
            }
            if (cnt > 0) {
                uint8_t a = (uint8_t)((sum + cnt / 2u) / cnt);
                size_t di = (size_t)(oy + dy) * (size_t)out_w + (size_t)(ox + dx);
                if (a > out_mono[di]) out_mono[di] = a;
            }
        }
    }
}

static void composite_mono_bitmap(
    const struct term_font *f,
    const FT_Bitmap *bm,
    int left,
    int top,
    int syn_bold,
    int syn_italic,
    uint8_t *out_mono,
    int out_w,
    int out_h
) {
    int bw = (int)bm->width;
    int bh = (int)bm->rows;
    int pitch = bm->pitch < 0 ? -bm->pitch : bm->pitch;
    for (int r = 0; r < bh; r++) {
        int dy = top + r;
        if (dy < 0 || dy >= out_h) continue;
        int shear = syn_italic ? (f->baseline - dy) / 4 : 0;
        const unsigned char *src = bm->buffer + (size_t)r * (size_t)pitch;
        for (int c = 0; c < bw; c++) {
            int dx = left + c + shear;
            if (dx < 0 || dx >= out_w) continue;
            uint8_t v = (bm->pixel_mode == FT_PIXEL_MODE_MONO)
                ? ((src[c >> 3] & (0x80 >> (c & 7))) ? 255 : 0)
                : src[c];
            size_t idx = (size_t)dy * (size_t)out_w + (size_t)dx;
            if (v > out_mono[idx]) out_mono[idx] = v;
            if (syn_bold && dx + 1 < out_w) {
                uint8_t bv = (uint8_t)((v * 3u) / 4u);
                if (bv > out_mono[idx + 1]) out_mono[idx + 1] = bv;
            }
        }
    }
}

int term_font_rasterize_cell(
    struct term_font *f,
    int codepoint,
    int style,
    uint8_t *out_mono,
    uint8_t *out_rgba,
    int out_w,
    int out_h,
    int pua_normalize
) {
    if (!f || !out_mono || codepoint < 32 || out_w < 1 || out_h != f->cell_h) return TERM_GLYPH_NONE;
    FT_UInt gidx = 0;
    int syn_bold = 0;
    int syn_italic = 0;
    FT_Face face = select_glyph_face(f, codepoint, style, &gidx, &syn_bold, &syn_italic, NULL);
    if (!face || gidx == 0) return TERM_GLYPH_NONE;

    int use_color = (out_rgba != NULL && FT_HAS_COLOR(face));
    FT_Int32 load_flags = use_color
        ? (FT_LOAD_COLOR | FT_LOAD_DEFAULT)
        : (FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT);
    if (f->api.load_glyph(face, gidx, load_flags) != 0 ||
        f->api.render_glyph(face->glyph, FT_RENDER_MODE_NORMAL) != 0 ||
        (!use_color && FT_HAS_COLOR(face) && (face->glyph->bitmap.width == 0 || face->glyph->bitmap.rows == 0))) {
        if (!use_color && FT_HAS_COLOR(face)) {
            if (f->api.load_glyph(face, gidx, FT_LOAD_COLOR | FT_LOAD_DEFAULT) != 0 ||
                f->api.render_glyph(face->glyph, FT_RENDER_MODE_NORMAL) != 0) {
                return TERM_GLYPH_NONE;
            }
        } else {
            return TERM_GLYPH_NONE;
        }
    }

    FT_Bitmap *bm = &face->glyph->bitmap;
    int bw = (int)bm->width;
    int bh = (int)bm->rows;

    if (bm->pixel_mode == FT_PIXEL_MODE_BGRA && bw > 0 && bh > 0) {
        if (out_rgba) {
            memset(out_rgba, 0, (size_t)out_w * (size_t)out_h * 4u);
            downscale_bgra_to_rgba(bm, out_rgba, NULL, out_w, out_h);
            return TERM_GLYPH_COLOR;
        }
        memset(out_mono, 0, (size_t)out_w * (size_t)out_h);
        downscale_bgra_to_rgba(bm, NULL, out_mono, out_w, out_h);
        return TERM_GLYPH_MONO;
    }

    memset(out_mono, 0, (size_t)out_w * (size_t)out_h);
    if (bw <= 0 || bh <= 0) return TERM_GLYPH_MONO;

    int left = face->glyph->bitmap_left;
    int top = f->baseline - face->glyph->bitmap_top;
    int is_fallback = (face != f->faces[0] && face != f->faces[1] && face != f->faces[2] && face != f->faces[3]);

    if (pua_normalize) {
        if (bw > out_w || bh > out_h) {
            downscale_mono_centered(bm, out_mono, out_w, out_h);
            return TERM_GLYPH_MONO;
        }
        if (left < 0 || left + bw > out_w || top < 0 || top + bh > out_h) {
            left = (out_w - bw) / 2;
            top = (out_h - bh) / 2;
        }
    } else if (is_fallback) {
        if ((left < 0 || left + bw > out_w) && bw <= out_w) left = (out_w - bw) / 2;
        if ((top < 0 || top + bh > out_h) && bh <= out_h) top = (out_h - bh) / 2;
    } else {
        if (left < 0 && left + bw <= out_w) left = 0;
    }

    composite_mono_bitmap(f, bm, left, top, syn_bold, syn_italic, out_mono, out_w, out_h);
    return TERM_GLYPH_MONO;
}

int term_font_rasterize_u8(
    struct term_font *f,
    int codepoint,
    int style,
    uint8_t *out_alpha,
    int out_w,
    int out_h
) {
    return term_font_rasterize_cell(f, codepoint, style, out_alpha, NULL, out_w, out_h, 0) != TERM_GLYPH_NONE ? 1 : 0;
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

int term_font_shape_run(
    struct term_font *f,
    int style,
    const uint32_t *cps,
    int count,
    int allow_ligatures,
    struct term_shaped_glyph *out_glyphs,
    int out_cap
) {
    if (!f || !f->hb.lib || !f->hb_buf || !cps || count <= 0 || !out_glyphs || out_cap <= 0) return 0;
    int slot = 0, sb = 0, si = 0;
    (void)select_primary_face(f, style, &slot, &sb, &si);
    hb_font_t *hbf = f->hb_faces[slot];
    if (!hbf) hbf = f->hb_faces[0];
    if (!hbf) return 0;

    f->hb.buffer_clear_contents(f->hb_buf);
    f->hb.buffer_set_direction(f->hb_buf, TERM_HB_DIRECTION_LTR);
    f->hb.buffer_set_cluster_level(f->hb_buf, TERM_HB_CLUSTER_MONOTONE_CHARS);
    f->hb.buffer_add_utf32(f->hb_buf, cps, count, 0, count);
    f->hb.buffer_guess_segment_properties(f->hb_buf);

    hb_feature_t feats[TERM_MAX_FEATURES + 4];
    unsigned int nf = 0;
    for (int i = 0; i < f->feature_count && nf < TERM_MAX_FEATURES; i++) {
        feats[nf++] = f->features[i];
    }
    if (!allow_ligatures) {
        const hb_tag_t no_lig[4] = {
            (hb_tag_t)FT_MAKE_TAG('l', 'i', 'g', 'a'),
            (hb_tag_t)FT_MAKE_TAG('c', 'a', 'l', 't'),
            (hb_tag_t)FT_MAKE_TAG('c', 'l', 'i', 'g'),
            (hb_tag_t)FT_MAKE_TAG('d', 'l', 'i', 'g'),
        };
        for (int i = 0; i < 4; i++) {
            feats[nf].tag = no_lig[i];
            feats[nf].value = 0;
            feats[nf].start = 0;
            feats[nf].end = (unsigned int)-1;
            nf++;
        }
    }

    f->hb.shape(hbf, f->hb_buf, nf > 0 ? feats : NULL, nf);

    unsigned int ng = 0;
    hb_glyph_info_t *infos = f->hb.buffer_get_glyph_infos(f->hb_buf, &ng);
    hb_glyph_position_t *pos = f->hb.buffer_get_glyph_positions(f->hb_buf, &ng);
    if (!infos || !pos) return 0;
    int n = (int)ng;
    if (n > out_cap) n = out_cap;
    for (int i = 0; i < n; i++) {
        out_glyphs[i].glyph_id = infos[i].codepoint;
        out_glyphs[i].cluster = infos[i].cluster;
        out_glyphs[i].x_advance = pos[i].x_advance;
        out_glyphs[i].y_advance = pos[i].y_advance;
        out_glyphs[i].x_offset = pos[i].x_offset;
        out_glyphs[i].y_offset = pos[i].y_offset;
    }
    return n;
}

int term_font_rasterize_shaped_u8(
    struct term_font *f,
    int style,
    const struct term_shaped_glyph *glyphs,
    int glyph_count,
    uint32_t base_cluster,
    uint8_t *out_alpha,
    int out_w,
    int out_h
) {
    (void)base_cluster;
    if (!f || !glyphs || glyph_count <= 0 || !out_alpha || out_w < 1 || out_h != f->cell_h) return 0;
    memset(out_alpha, 0, (size_t)out_w * (size_t)out_h);
    int slot = 0, syn_bold = 0, syn_italic = 0;
    FT_Face face = select_primary_face(f, style, &slot, &syn_bold, &syn_italic);
    if (!face) return 0;

    int32_t pen_x = 0;
    int32_t pen_y = 0;
    int any = 0;
    for (int i = 0; i < glyph_count; i++) {
        if (glyphs[i].glyph_id != 0 &&
            f->api.load_glyph(face, glyphs[i].glyph_id, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) == 0 &&
            f->api.render_glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0) {
            FT_Bitmap *bm = &face->glyph->bitmap;
            if (bm->width > 0 && bm->rows > 0) {
                int dst_x = ((pen_x + glyphs[i].x_offset + 32) >> 6) + face->glyph->bitmap_left;
                int dst_y = f->baseline - ((pen_y + glyphs[i].y_offset + 32) >> 6) - face->glyph->bitmap_top;
                composite_mono_bitmap(f, bm, dst_x, dst_y, syn_bold, syn_italic, out_alpha, out_w, out_h);
                any = 1;
            }
        }
        pen_x += glyphs[i].x_advance;
        pen_y += glyphs[i].y_advance;
    }
    return any ? 1 : 0;
}

int term_font_rasterize_cluster(
    struct term_font *f,
    const uint32_t *cps,
    int count,
    int style,
    uint8_t *out_mono,
    uint8_t *out_rgba,
    int out_w,
    int out_h
) {
    if (!f || !cps || count <= 0 || !out_mono || out_w < 1 || out_h != f->cell_h) return TERM_GLYPH_NONE;
    if (count == 1) {
        return term_font_rasterize_cell(f, (int)cps[0], style, out_mono, out_rgba, out_w, out_h, 0);
    }

    int force_mono = 0;
    int prefer_color = 0;
    for (int i = 0; i < count; i++) {
        if (cps[i] == 0xFE0E) force_mono = 1;
        if (cps[i] == 0xFE0F || cps[i] == 0x200D ||
            (cps[i] >= 0x1F3FB && cps[i] <= 0x1F3FF) ||
            (cps[i] >= 0x1F1E6 && cps[i] <= 0x1F1FF)) {
            prefer_color = 1;
        }
    }

    FT_UInt gidx = 0;
    int syn_bold = 0, syn_italic = 0;
    hb_font_t *hbf = NULL;
    FT_Face face = select_glyph_face(f, (int)cps[0], style, &gidx, &syn_bold, &syn_italic, &hbf);

    if (prefer_color && !force_mono && (!face || !FT_HAS_COLOR(face))) {
        int fb_i = -1;
        FT_UInt eg = 0;
        FT_Face ef = load_fallback_face(f, "emoji", cps[0], &eg, &fb_i);
        if (ef && FT_HAS_COLOR(ef)) {
            face = ef;
            gidx = eg;
            syn_bold = 0;
            syn_italic = 0;
            hbf = (fb_i >= 0) ? f->fb_hb_faces[fb_i] : NULL;
        }
    }
    if (!face) return TERM_GLYPH_NONE;

    if (f->hb.lib && f->hb_buf && hbf) {
        f->hb.buffer_clear_contents(f->hb_buf);
        f->hb.buffer_set_direction(f->hb_buf, TERM_HB_DIRECTION_LTR);
        f->hb.buffer_set_cluster_level(f->hb_buf, TERM_HB_CLUSTER_MONOTONE_CHARS);
        f->hb.buffer_add_utf32(f->hb_buf, cps, count, 0, count);
        f->hb.buffer_guess_segment_properties(f->hb_buf);
        f->hb.shape(hbf, f->hb_buf, NULL, 0);

        unsigned int ng = 0;
        hb_glyph_info_t *infos = f->hb.buffer_get_glyph_infos(f->hb_buf, &ng);
        hb_glyph_position_t *pos = f->hb.buffer_get_glyph_positions(f->hb_buf, &ng);
        if (infos && pos && ng > 0) {
            int want_color = (out_rgba != NULL && !force_mono && FT_HAS_COLOR(face));
            FT_Int32 lflags = want_color
                ? (FT_LOAD_COLOR | FT_LOAD_DEFAULT)
                : (FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT);
            if (want_color) {
                for (unsigned int i = 0; i < ng; i++) {
                    if (infos[i].codepoint == 0) continue;
                    if (f->api.load_glyph(face, infos[i].codepoint, lflags) == 0 &&
                        f->api.render_glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0 &&
                        face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA &&
                        face->glyph->bitmap.width > 0 && face->glyph->bitmap.rows > 0) {
                        memset(out_rgba, 0, (size_t)out_w * (size_t)out_h * 4u);
                        downscale_bgra_to_rgba(&face->glyph->bitmap, out_rgba, NULL, out_w, out_h);
                        return TERM_GLYPH_COLOR;
                    }
                }
            }
            memset(out_mono, 0, (size_t)out_w * (size_t)out_h);
            int32_t pen_x = 0, pen_y = 0;
            int any = 0;
            for (unsigned int i = 0; i < ng; i++) {
                if (infos[i].codepoint == 0) {
                    uint32_t cl = infos[i].cluster;
                    if (cl < (uint32_t)count) {
                        uint32_t mcp = cps[cl];
                        if (mcp >= 32 && mcp != 0xFE0E && mcp != 0xFE0F && mcp != 0x200D) {
                            FT_UInt mg = 0;
                            int mb = 0, mi = 0;
                            FT_Face mf = select_glyph_face(f, (int)mcp, style, &mg, &mb, &mi, NULL);
                            if (mf && mg != 0 &&
                                f->api.load_glyph(mf, mg, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) == 0 &&
                                f->api.render_glyph(mf->glyph, FT_RENDER_MODE_NORMAL) == 0) {
                                FT_Bitmap *mbm = &mf->glyph->bitmap;
                                if (mbm->pixel_mode != FT_PIXEL_MODE_BGRA && mbm->width > 0 && mbm->rows > 0) {
                                    int mx = (out_w - (int)mbm->width) / 2;
                                    int my = f->baseline - mf->glyph->bitmap_top;
                                    composite_mono_bitmap(f, mbm, mx, my, mb, mi, out_mono, out_w, out_h);
                                    any = 1;
                                }
                            }
                        }
                    }
                    pen_x += pos[i].x_advance;
                    pen_y += pos[i].y_advance;
                    continue;
                }
                if (f->api.load_glyph(face, infos[i].codepoint, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) == 0 &&
                    f->api.render_glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0) {
                    FT_Bitmap *bm = &face->glyph->bitmap;
                    if (bm->pixel_mode == FT_PIXEL_MODE_BGRA && bm->width > 0 && bm->rows > 0) {
                        downscale_bgra_to_rgba(bm, NULL, out_mono, out_w, out_h);
                        any = 1;
                    } else if (bm->width > 0 && bm->rows > 0) {
                        int dx = ((pen_x + pos[i].x_offset + 32) >> 6) + face->glyph->bitmap_left;
                        int dy = f->baseline - ((pen_y + pos[i].y_offset + 32) >> 6) - face->glyph->bitmap_top;
                        composite_mono_bitmap(f, bm, dx, dy, syn_bold, syn_italic, out_mono, out_w, out_h);
                        any = 1;
                    }
                }
                pen_x += pos[i].x_advance;
                pen_y += pos[i].y_advance;
            }
            if (any) return TERM_GLYPH_MONO;
        }
    }

    /* Fallback when HarfBuzz is unavailable: render base and overlay combining marks. */
    int kind = term_font_rasterize_cell(f, (int)cps[0], style, out_mono, force_mono ? NULL : out_rgba, out_w, out_h, 0);
    if (kind == TERM_GLYPH_MONO) {
        for (int i = 1; i < count; i++) {
            if (cps[i] == 0xFE0E || cps[i] == 0xFE0F || cps[i] == 0x200D) continue;
            FT_UInt mg = 0;
            int mb = 0, mi = 0;
            FT_Face mf = select_glyph_face(f, (int)cps[i], style, &mg, &mb, &mi, NULL);
            if (mf && mg != 0 &&
                f->api.load_glyph(mf, mg, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) == 0 &&
                f->api.render_glyph(mf->glyph, FT_RENDER_MODE_NORMAL) == 0) {
                FT_Bitmap *mbm = &mf->glyph->bitmap;
                if (mbm->pixel_mode != FT_PIXEL_MODE_BGRA && mbm->width > 0 && mbm->rows > 0) {
                    int mx = (out_w - (int)mbm->width) / 2;
                    int my = f->baseline - mf->glyph->bitmap_top;
                    composite_mono_bitmap(f, mbm, mx, my, mb, mi, out_mono, out_w, out_h);
                }
            }
        }
    }
    return kind;
}

static int decode_utf8_next(const char *s, size_t *pos, uint32_t *out_cp) {
    const unsigned char *p = (const unsigned char *)s + *pos;
    unsigned char b0 = p[0];
    if (b0 == 0) return 0;
    if (b0 < 0x80) {
        *out_cp = b0;
        *pos += 1;
        return 1;
    }
    if ((b0 & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
        *out_cp = ((uint32_t)(b0 & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
        *pos += 2;
        return 1;
    }
    if ((b0 & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        *out_cp = ((uint32_t)(b0 & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (uint32_t)(p[2] & 0x3F);
        *pos += 3;
        return 1;
    }
    if ((b0 & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 && (p[3] & 0xC0) == 0x80) {
        *out_cp = ((uint32_t)(b0 & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) |
                  ((uint32_t)(p[2] & 0x3F) << 6) | (uint32_t)(p[3] & 0x3F);
        *pos += 4;
        return 1;
    }
    *out_cp = 0xFFFD;
    *pos += 1;
    return 1;
}

static void sized_blend_pixel(uint8_t *dst, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (a == 0) return;
    if (a >= dst[3]) {
        dst[0] = r;
        dst[1] = g;
        dst[2] = b;
        dst[3] = a;
    }
}

static void sized_fill_rect_rgba(uint8_t *rgba, int bw, int bh, int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > bw) w = bw - x;
    if (y + h > bh) h = bh - y;
    if (w <= 0 || h <= 0) return;
    for (int row = y; row < y + h; row++) {
        uint8_t *line = rgba + (size_t)row * (size_t)bw * 4u;
        for (int col = x; col < x + w; col++) {
            sized_blend_pixel(line + (size_t)col * 4u, r, g, b, a);
        }
    }
}

int term_font_rasterize_sized_rgba(
    struct term_font *f,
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
) {
    if (!f || !f->faces[0] || !utf8_text || !out_rgba || box_w < 1 || box_h < 1) return 0;
    if (scale < 1) scale = 1;
    if (scale > 7) scale = 7;

    int scaled_px = (frac_n > 0 && frac_d > frac_n)
        ? (f->px_size * scale * frac_n + frac_d / 2) / frac_d
        : (f->px_size * scale);
    if (scaled_px < 6) scaled_px = 6;
    if (scaled_px > 512) scaled_px = 512;

    uint32_t cps[256];
    int ncp = 0;
    size_t pos = 0;
    uint32_t cp = 0;
    while (ncp < 256 && decode_utf8_next(utf8_text, &pos, &cp)) {
        cps[ncp++] = cp;
    }
    if (ncp == 0) return 0;

    memset(out_rgba, 0, (size_t)box_w * (size_t)box_h * 4u);

    FT_Face base = f->faces[0];
    int slot = 0, syn_bold = 0, syn_italic = 0;
    FT_Face primary = select_primary_face(f, style, &slot, &syn_bold, &syn_italic);
    if (!primary) primary = base;
    apply_face_size(&f->api, primary, scaled_px);

    int asc = (int)((primary->size->metrics.ascender + 32) >> 6);
    int desc = (int)(((-primary->size->metrics.descender) + 32) >> 6);
    int line_h = asc + desc;
    if (line_h < scaled_px) line_h = scaled_px;
    int default_adv = (int)((primary->size->metrics.max_advance + 32) >> 6);
    if (default_adv < scaled_px / 2) default_adv = scaled_px / 2;
    if (default_adv < 1) default_adv = 1;

    int total_adv = 0;
    int advs[256];
    for (int i = 0; i < ncp; i++) {
        FT_UInt gidx = 0;
        int sb = 0, si = 0;
        FT_Face gf = select_glyph_face(f, (int)cps[i], style, &gidx, &sb, &si, NULL);
        int adv = default_adv;
        if (gf && gidx != 0) {
            if (gf != primary) apply_face_size(&f->api, gf, scaled_px);
            int is_col = FT_HAS_COLOR(gf);
            FT_Int32 mlf = is_col ? (FT_LOAD_COLOR | FT_LOAD_DEFAULT) : (FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT);
            if (f->api.load_glyph(gf, gidx, mlf) == 0) {
                int ga = (int)((gf->glyph->advance.x + 32) >> 6);
                if (ga > 0) adv = ga;
                else if (is_col) adv = scaled_px;
            }
            if (gf != primary) apply_face_size(&f->api, gf, f->px_size);
        }
        advs[i] = adv;
        total_adv += adv;
    }

    int ox = 0;
    if (halign == 1) ox = box_w - total_adv;
    else if (halign == 2) ox = (box_w - total_adv) / 2;
    if (ox < 0) ox = 0;

    int top_y = 0;
    if (valign == 1) top_y = box_h - line_h;
    else if (valign == 2) top_y = (box_h - line_h) / 2;
    int baseline = top_y + asc;

    uint8_t fr = (uint8_t)((fg_rgb >> 16) & 255);
    uint8_t fg = (uint8_t)((fg_rgb >> 8) & 255);
    uint8_t fb = (uint8_t)(fg_rgb & 255);
    int dim_pct = (flags & 2) ? (faint_pct < 0 ? 0 : (faint_pct > 100 ? 100 : faint_pct)) : 100;

    int pen_x = ox;
    for (int i = 0; i < ncp; i++) {
        if (cps[i] <= 32) {
            pen_x += advs[i];
            continue;
        }
        FT_UInt gidx = 0;
        int sb = 0, si = 0;
        hb_font_t *hbf = NULL;
        FT_Face gf = select_glyph_face(f, (int)cps[i], style, &gidx, &sb, &si, &hbf);
        if (!gf || gidx == 0) {
            pen_x += advs[i];
            continue;
        }
        if (gf != primary) apply_face_size(&f->api, gf, scaled_px);
        int want_color = FT_HAS_COLOR(gf);
        FT_Int32 lflags = want_color ? (FT_LOAD_COLOR | FT_LOAD_DEFAULT) : (FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT);
        if (f->api.load_glyph(gf, gidx, lflags) == 0 &&
            f->api.render_glyph(gf->glyph, FT_RENDER_MODE_NORMAL) == 0) {
            FT_Bitmap *bm = &gf->glyph->bitmap;
            int bw = (int)bm->width;
            int bh = (int)bm->rows;
            if (bm->pixel_mode == FT_PIXEL_MODE_BGRA && bw > 0 && bh > 0) {
                int box_sz = scaled_px;
                if (box_sz > box_h) box_sz = box_h;
                if (box_sz < 1) box_sz = 1;
                uint8_t *tmp = (uint8_t *)calloc((size_t)box_sz * (size_t)box_sz * 4u, 1);
                if (tmp) {
                    downscale_bgra_to_rgba(bm, tmp, NULL, box_sz, box_sz);
                    int cy0 = baseline - asc;
                    for (int r = 0; r < box_sz; r++) {
                        int dy = cy0 + r;
                        if (dy < 0 || dy >= box_h) continue;
                        for (int c = 0; c < box_sz; c++) {
                            int dx = pen_x + c;
                            if (dx < 0 || dx >= box_w) continue;
                            uint8_t *sp = tmp + ((size_t)r * (size_t)box_sz + (size_t)c) * 4u;
                            uint8_t sa = sp[3];
                            uint8_t a = (uint8_t)((sa * dim_pct) / 100);
                            if (a > 0 && sa > 0) {
                                uint32_t ur = ((uint32_t)sp[0] * 255u + sa / 2u) / sa;
                                uint32_t ug = ((uint32_t)sp[1] * 255u + sa / 2u) / sa;
                                uint32_t ub = ((uint32_t)sp[2] * 255u + sa / 2u) / sa;
                                if (ur > 255u) ur = 255u;
                                if (ug > 255u) ug = 255u;
                                if (ub > 255u) ub = 255u;
                                uint8_t *dp = out_rgba + ((size_t)dy * (size_t)box_w + (size_t)dx) * 4u;
                                sized_blend_pixel(dp, (uint8_t)ur, (uint8_t)ug, (uint8_t)ub, a);
                            }
                        }
                    }
                    free(tmp);
                }
            } else if (bw > 0 && bh > 0 && bm->buffer) {
                int pitch = bm->pitch < 0 ? -bm->pitch : bm->pitch;
                int left = pen_x + gf->glyph->bitmap_left;
                int top = baseline - gf->glyph->bitmap_top;
                for (int r = 0; r < bh; r++) {
                    int dy = top + r;
                    if (dy < 0 || dy >= box_h) continue;
                    int shear = si ? (baseline - dy) / 4 : 0;
                    int src_row = bm->pitch < 0 ? (bh - 1 - r) : r;
                    const unsigned char *src = bm->buffer + (size_t)src_row * (size_t)pitch;
                    for (int c = 0; c < bw; c++) {
                        int dx = left + c + shear;
                        if (dx < 0 || dx >= box_w) continue;
                        uint8_t v = (bm->pixel_mode == FT_PIXEL_MODE_MONO)
                            ? ((src[c >> 3] & (0x80 >> (c & 7))) ? 255 : 0)
                            : src[c];
                        uint8_t a = (uint8_t)((v * dim_pct) / 100);
                        if (a > 0) {
                            uint8_t *dp = out_rgba + ((size_t)dy * (size_t)box_w + (size_t)dx) * 4u;
                            sized_blend_pixel(dp, fr, fg, fb, a);
                            if (sb && dx + 1 < box_w) {
                                uint8_t ba = (uint8_t)((a * 3u) / 4u);
                                sized_blend_pixel(dp + 4, fr, fg, fb, ba);
                            }
                        }
                    }
                }
            }
        }
        if (gf != primary) {
            apply_face_size(&f->api, gf, f->px_size);
            if (hbf) sync_hb_font_size(f, hbf);
        }
        pen_x += advs[i];
    }

    int thick = scale > 1 ? scale : 1;
    uint8_t da = (uint8_t)((255 * dim_pct) / 100);
    if ((flags & 8) != 0) {
        int uly = baseline + (desc > thick ? thick : 1);
        if (uly + thick > box_h) uly = box_h - thick;
        sized_fill_rect_rgba(out_rgba, box_w, box_h, ox, uly, total_adv, thick, fr, fg, fb, da);
    }
    if ((flags & 32) != 0) {
        int sty = baseline - (asc / 2);
        sized_fill_rect_rgba(out_rgba, box_w, box_h, ox, sty, total_adv, thick, fr, fg, fb, da);
    }
    if ((flags & 131072) != 0) {
        int ovy = top_y < 0 ? 0 : top_y;
        sized_fill_rect_rgba(out_rgba, box_w, box_h, ox, ovy, total_adv, thick, fr, fg, fb, da);
    }

    apply_face_size(&f->api, primary, f->px_size);
    if (f->hb_faces[slot]) sync_hb_font_size(f, f->hb_faces[slot]);
    return 1;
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
    xkb_keysym_t (*state_key_get_one_sym)(struct xkb_state *, xkb_keycode_t);
    uint32_t (*keysym_to_utf32)(xkb_keysym_t);
    int (*keymap_key_get_syms_by_level)(
        struct xkb_keymap *, xkb_keycode_t, xkb_layout_index_t, xkb_level_index_t, const xkb_keysym_t **);
    xkb_mod_index_t (*keymap_mod_get_index)(struct xkb_keymap *, const char *);
    struct xkb_compose_table *(*compose_table_new_from_locale)(
        struct xkb_context *, const char *, enum xkb_compose_compile_flags);
    void (*compose_table_unref)(struct xkb_compose_table *);
    struct xkb_compose_state *(*compose_state_new)(
        struct xkb_compose_table *, enum xkb_compose_state_flags);
    void (*compose_state_unref)(struct xkb_compose_state *);
    enum xkb_compose_feed_result (*compose_state_feed)(struct xkb_compose_state *, xkb_keysym_t);
    enum xkb_compose_status (*compose_state_get_status)(struct xkb_compose_state *);
    xkb_keysym_t (*compose_state_get_one_sym)(struct xkb_compose_state *);
    int (*compose_state_get_utf8)(struct xkb_compose_state *, char *, size_t);
    void (*compose_state_reset)(struct xkb_compose_state *);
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
    xkb_mod_mask_t num_bit;
    xkb_mod_mask_t hyper_bit;
    xkb_mod_mask_t meta_bit;
    xkb_layout_index_t active_group;
    struct xkb_compose_table *compose_table;
    struct xkb_compose_state *compose_state;
};

static void cache_xkb_mod_bits(struct term_xkb *x) {
    x->shift_bit = 1u;
    x->caps_bit = 2u;
    x->ctrl_bit = 4u;
    x->alt_bit = 8u;
    x->num_bit = 16u;
    x->hyper_bit = 32u;
    x->super_bit = 64u;
    x->meta_bit = 0u;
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
    idx = x->api.keymap_mod_get_index(x->keymap, XKB_MOD_NAME_NUM);
    if (idx != XKB_MOD_INVALID) x->num_bit = 1u << idx;
    idx = x->api.keymap_mod_get_index(x->keymap, "Hyper");
    if (idx == XKB_MOD_INVALID) idx = x->api.keymap_mod_get_index(x->keymap, "Mod3");
    if (idx != XKB_MOD_INVALID) x->hyper_bit = 1u << idx;
    idx = x->api.keymap_mod_get_index(x->keymap, XKB_MOD_NAME_LOGO);
    if (idx != XKB_MOD_INVALID) x->super_bit = 1u << idx;
    idx = x->api.keymap_mod_get_index(x->keymap, "Meta");
    if (idx != XKB_MOD_INVALID) x->meta_bit = 1u << idx;
}

static uint32_t utf8_first_cp(const char *s, int len) {
    if (!s || len <= 0) return 0;
    const uint8_t *u = (const uint8_t *)s;
    if (u[0] < 0x80u) return u[0];
    if ((u[0] & 0xE0u) == 0xC0u && len >= 2) {
        return ((uint32_t)(u[0] & 0x1Fu) << 6) | (uint32_t)(u[1] & 0x3Fu);
    }
    if ((u[0] & 0xF0u) == 0xE0u && len >= 3) {
        return ((uint32_t)(u[0] & 0x0Fu) << 12) | ((uint32_t)(u[1] & 0x3Fu) << 6) | (uint32_t)(u[2] & 0x3Fu);
    }
    if ((u[0] & 0xF8u) == 0xF0u && len >= 4) {
        return ((uint32_t)(u[0] & 0x07u) << 18) | ((uint32_t)(u[1] & 0x3Fu) << 12) |
               ((uint32_t)(u[2] & 0x3Fu) << 6) | (uint32_t)(u[3] & 0x3Fu);
    }
    return 0;
}

static void xkb_init_compose(struct term_xkb *x) {
    if (!x->api.compose_table_new_from_locale || !x->api.compose_state_new ||
        !x->api.compose_state_feed || !x->api.compose_state_get_status ||
        !x->api.compose_state_reset) {
        return;
    }
    const char *loc = getenv("LC_ALL");
    if (!loc || !loc[0]) loc = getenv("LC_CTYPE");
    if (!loc || !loc[0]) loc = getenv("LANG");
    if (!loc || !loc[0]) loc = "C.UTF-8";

    x->compose_table = x->api.compose_table_new_from_locale(x->ctx, loc, XKB_COMPOSE_COMPILE_NO_FLAGS);
    if (!x->compose_table) {
        x->compose_table = x->api.compose_table_new_from_locale(x->ctx, "en_US.UTF-8", XKB_COMPOSE_COMPILE_NO_FLAGS);
    }
    if (!x->compose_table) {
        x->compose_table = x->api.compose_table_new_from_locale(x->ctx, "C", XKB_COMPOSE_COMPILE_NO_FLAGS);
    }
    if (x->compose_table) {
        x->compose_state = x->api.compose_state_new(x->compose_table, XKB_COMPOSE_STATE_NO_FLAGS);
    }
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
    *(void **)&x->api.state_key_get_one_sym = dlsym(x->api.lib, "xkb_state_key_get_one_sym");
    *(void **)&x->api.keysym_to_utf32 = dlsym(x->api.lib, "xkb_keysym_to_utf32");
    *(void **)&x->api.keymap_key_get_syms_by_level = dlsym(x->api.lib, "xkb_keymap_key_get_syms_by_level");
    *(void **)&x->api.keymap_mod_get_index = dlsym(x->api.lib, "xkb_keymap_mod_get_index");
    *(void **)&x->api.compose_table_new_from_locale = dlsym(x->api.lib, "xkb_compose_table_new_from_locale");
    *(void **)&x->api.compose_table_unref = dlsym(x->api.lib, "xkb_compose_table_unref");
    *(void **)&x->api.compose_state_new = dlsym(x->api.lib, "xkb_compose_state_new");
    *(void **)&x->api.compose_state_unref = dlsym(x->api.lib, "xkb_compose_state_unref");
    *(void **)&x->api.compose_state_feed = dlsym(x->api.lib, "xkb_compose_state_feed");
    *(void **)&x->api.compose_state_get_status = dlsym(x->api.lib, "xkb_compose_state_get_status");
    *(void **)&x->api.compose_state_get_one_sym = dlsym(x->api.lib, "xkb_compose_state_get_one_sym");
    *(void **)&x->api.compose_state_get_utf8 = dlsym(x->api.lib, "xkb_compose_state_get_utf8");
    *(void **)&x->api.compose_state_reset = dlsym(x->api.lib, "xkb_compose_state_reset");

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
    xkb_init_compose(x);
    *out_xkb = x;
    return 0;
}

void term_xkb_close(struct term_xkb *x) {
    if (!x) return;
    if (x->compose_state && x->api.compose_state_unref) x->api.compose_state_unref(x->compose_state);
    if (x->compose_table && x->api.compose_table_unref) x->api.compose_table_unref(x->compose_table);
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
    x->active_group = 0;
    cache_xkb_mod_bits(x);
    if (x->compose_state && x->api.compose_state_reset) {
        x->api.compose_state_reset(x->compose_state);
    }
    return 0;
}

void term_xkb_set_group(struct term_xkb *x, int group) {
    if (!x) return;
    x->active_group = (group >= 0) ? (xkb_layout_index_t)group : 0u;
}

static void xkb_apply_text_mods(struct term_xkb *x, int mods_mask) {
    xkb_mod_mask_t depressed = 0;
    xkb_mod_mask_t locked = 0;
    if (mods_mask & MOD_SHIFT) depressed |= x->shift_bit;
    if (mods_mask & MOD_CAPS) locked |= x->caps_bit;
    if (mods_mask & MOD_NUM) locked |= x->num_bit;
    x->api.state_update_mask(x->state, depressed, 0, locked, 0, 0, x->active_group);
}

int term_xkb_key_utf32(struct term_xkb *x, int evdev_code, int mods_mask) {
    if (!x || !x->state || evdev_code < 0) return 0;
    xkb_apply_text_mods(x, mods_mask);
    return (int)x->api.state_key_get_utf32(x->state, (xkb_keycode_t)(evdev_code + 8));
}

int term_xkb_key_feed(struct term_xkb *x, int evdev_code, int mods_mask) {
    if (!x || !x->state || evdev_code < 0) return 0;
    xkb_apply_text_mods(x, mods_mask);
    xkb_keycode_t kc = (xkb_keycode_t)(evdev_code + 8);
    if ((mods_mask & (MOD_CTRL | MOD_ALT | MOD_SUPER | MOD_HYPER | MOD_META)) != 0) {
        return (int)x->api.state_key_get_utf32(x->state, kc);
    }
    if (x->compose_state && x->api.state_key_get_one_sym) {
        xkb_keysym_t sym = x->api.state_key_get_one_sym(x->state, kc);
        if (sym != XKB_KEY_NoSymbol) {
            enum xkb_compose_feed_result res = x->api.compose_state_feed(x->compose_state, sym);
            enum xkb_compose_status st = x->api.compose_state_get_status(x->compose_state);
            if (res == XKB_COMPOSE_FEED_ACCEPTED && st == XKB_COMPOSE_COMPOSING) {
                return -1;
            }
            if (st == XKB_COMPOSE_COMPOSED) {
                uint32_t cp = 0;
                if (x->api.compose_state_get_one_sym && x->api.keysym_to_utf32) {
                    xkb_keysym_t csym = x->api.compose_state_get_one_sym(x->compose_state);
                    if (csym != XKB_KEY_NoSymbol) cp = x->api.keysym_to_utf32(csym);
                }
                if (cp == 0 && x->api.compose_state_get_utf8) {
                    char buf[32];
                    int n = x->api.compose_state_get_utf8(x->compose_state, buf, sizeof(buf));
                    if (n > 0) cp = utf8_first_cp(buf, n);
                }
                x->api.compose_state_reset(x->compose_state);
                return (int)cp;
            }
            if (st == XKB_COMPOSE_CANCELLED) {
                x->api.compose_state_reset(x->compose_state);
                return -2;
            }
        }
    }
    return (int)x->api.state_key_get_utf32(x->state, kc);
}

int term_xkb_key_level(struct term_xkb *x, int evdev_code, int level) {
    if (!x || !x->keymap || evdev_code < 0 || !x->api.keymap_key_get_syms_by_level || !x->api.keysym_to_utf32) {
        return 0;
    }
    xkb_layout_index_t group = (level == 2) ? 0u : x->active_group;
    xkb_level_index_t lvl = (level == 1) ? 1u : 0u;
    const xkb_keysym_t *syms = NULL;
    int n = x->api.keymap_key_get_syms_by_level(x->keymap, (xkb_keycode_t)(evdev_code + 8), group, lvl, &syms);
    if (n <= 0 || !syms) return 0;
    return (int)x->api.keysym_to_utf32(syms[0]);
}

int term_xkb_key_sym(struct term_xkb *x, int evdev_code, int mods_mask) {
    if (!x || !x->state || evdev_code < 0 || !x->api.state_key_get_one_sym) return 0;
    xkb_apply_text_mods(x, mods_mask);
    return (int)x->api.state_key_get_one_sym(x->state, (xkb_keycode_t)(evdev_code + 8));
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
    } else if (code == KEY_NUMLOCK && val == 1) {
        k->mods ^= MOD_NUM;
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
                        if (iev.value == 1) {
                            kms_push_ev(k, KMS_EV_KEY_PRESS, (int)iev.code, k->mods);
                        } else if (iev.value == 2) {
                            kms_push_ev(k, KMS_EV_KEY_REPEAT, (int)iev.code, k->mods);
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

void term_kms_blit_rgba(
    struct term_kms *k,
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
) {
    if (!k || !rgba || img_w < 1 || img_h < 1 || src_w < 1 || src_h < 1 || dst_w < 1 || dst_h < 1) return;
    int back = 1 - k->front;
    uint32_t *pix = k->fbs[back].pixels;
    if (!pix) return;
    for (int dy = 0; dy < dst_h; dy++) {
        int ty = dst_y + dy;
        if (ty < 0 || ty >= k->height) continue;
        int sy = src_y + (int)(((int64_t)dy * src_h) / dst_h);
        if (sy < 0 || sy >= img_h) continue;
        uint32_t *row = pix + (size_t)ty * (size_t)k->stride_px;
        for (int dx = 0; dx < dst_w; dx++) {
            int tx = dst_x + dx;
            if (tx < 0 || tx >= k->width) continue;
            int sx = src_x + (int)(((int64_t)dx * src_w) / dst_w);
            if (sx < 0 || sx >= img_w) continue;
            const uint8_t *sp = rgba + ((size_t)sy * (size_t)img_w + (size_t)sx) * 4u;
            uint32_t a = sp[3];
            if (a == 0) continue;
            if (a == 255) {
                row[tx] = 0xFF000000u | ((uint32_t)sp[0] << 16) | ((uint32_t)sp[1] << 8) | (uint32_t)sp[2];
                continue;
            }
            uint32_t dp = row[tx];
            uint32_t dr = (dp >> 16) & 255u;
            uint32_t dg = (dp >> 8) & 255u;
            uint32_t db = dp & 255u;
            uint32_t inv = 255u - a;
            uint32_t rr = (sp[0] * a + dr * inv + 127u) / 255u;
            uint32_t gg = (sp[1] * a + dg * inv + 127u) / 255u;
            uint32_t bb = (sp[2] * a + db * inv + 127u) / 255u;
            row[tx] = 0xFF000000u | (rr << 16) | (gg << 8) | bb;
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
