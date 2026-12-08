#define _GNU_SOURCE
#include "internal.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef TERM_LIB_Z
#define TERM_LIB_Z ""
#endif
#ifndef TERM_LIB_PNG
#define TERM_LIB_PNG ""
#endif
#ifndef TERM_LIB_TURBOJPEG
#define TERM_LIB_TURBOJPEG ""
#endif

#define MEDIA_MAX_DIM 16384
#define MEDIA_MAX_BYTES (128u * 1024u * 1024u)
#define MEDIA_MAX_FRAMES 4096

struct z_api {
    void *lib;
    int (*uncompress)(uint8_t *, unsigned long *, const uint8_t *, unsigned long);
};

struct png_api {
    void *lib;
    uint32_t (*access_version_number)(void);
    void *(*create_read_struct)(const char *, void *, void (*)(void *, const char *), void (*)(void *, const char *));
    void *(*create_info_struct)(void *);
    void (*destroy_read_struct)(void **, void **, void **);
    void *(*get_error_ptr)(void *);
    void (*set_read_fn)(void *, void *, void (*)(void *, uint8_t *, size_t));
    void *(*get_io_ptr)(void *);
    void (*read_info)(void *, void *);
    uint32_t (*get_IHDR)(void *, void *, uint32_t *, uint32_t *, int *, int *, int *, int *, int *);
    void (*set_strip_16)(void *);
    void (*set_palette_to_rgb)(void *);
    void (*set_expand_gray_1_2_4_to_8)(void *);
    uint32_t (*get_valid)(void *, void *, uint32_t);
    void (*set_tRNS_to_alpha)(void *);
    void (*set_filler)(void *, uint32_t, int);
    void (*set_gray_to_rgb)(void *);
    int (*set_interlace_handling)(void *);
    void (*read_update_info)(void *, void *);
    void (*read_image)(void *, uint8_t **);
    void (*read_end)(void *, void *);
};

struct media_frame {
    uint8_t *rgba;
    uint64_t generation;
};

struct media_image {
    int storage_id;
    int width;
    int height;
    int frame_count;
    int frame_cap;
    struct media_frame *frames;
};

struct term_media {
    struct z_api z;
    struct png_api png;
    int libs_loaded;
    uint64_t gen_clock;
    struct media_image *images;
    int image_count;
    int image_cap;
    uint8_t *zlib_out;
    size_t zlib_out_len;
};

/* Dynamic loader for libz and libpng. */

static void media_ensure_libs(struct term_media *m) {
    if (m->libs_loaded) return;
    m->libs_loaded = 1;

    m->z.lib = term_dlopen_or("libz.so.1", TERM_LIB_Z);
    if (m->z.lib) {
        *(void **)&m->z.uncompress = dlsym(m->z.lib, "uncompress");
    }

    m->png.lib = term_dlopen_or("libpng16.so.16", TERM_LIB_PNG);
    if (!m->png.lib) m->png.lib = dlopen("libpng.so", RTLD_NOW | RTLD_LOCAL);
    if (m->png.lib) {
        *(void **)&m->png.access_version_number = dlsym(m->png.lib, "png_access_version_number");
        *(void **)&m->png.create_read_struct = dlsym(m->png.lib, "png_create_read_struct");
        *(void **)&m->png.create_info_struct = dlsym(m->png.lib, "png_create_info_struct");
        *(void **)&m->png.destroy_read_struct = dlsym(m->png.lib, "png_destroy_read_struct");
        *(void **)&m->png.get_error_ptr = dlsym(m->png.lib, "png_get_error_ptr");
        *(void **)&m->png.set_read_fn = dlsym(m->png.lib, "png_set_read_fn");
        *(void **)&m->png.get_io_ptr = dlsym(m->png.lib, "png_get_io_ptr");
        *(void **)&m->png.read_info = dlsym(m->png.lib, "png_read_info");
        *(void **)&m->png.get_IHDR = dlsym(m->png.lib, "png_get_IHDR");
        *(void **)&m->png.set_strip_16 = dlsym(m->png.lib, "png_set_strip_16");
        *(void **)&m->png.set_palette_to_rgb = dlsym(m->png.lib, "png_set_palette_to_rgb");
        *(void **)&m->png.set_expand_gray_1_2_4_to_8 = dlsym(m->png.lib, "png_set_expand_gray_1_2_4_to_8");
        *(void **)&m->png.get_valid = dlsym(m->png.lib, "png_get_valid");
        *(void **)&m->png.set_tRNS_to_alpha = dlsym(m->png.lib, "png_set_tRNS_to_alpha");
        *(void **)&m->png.set_filler = dlsym(m->png.lib, "png_set_filler");
        *(void **)&m->png.set_gray_to_rgb = dlsym(m->png.lib, "png_set_gray_to_rgb");
        *(void **)&m->png.set_interlace_handling = dlsym(m->png.lib, "png_set_interlace_handling");
        *(void **)&m->png.read_update_info = dlsym(m->png.lib, "png_read_update_info");
        *(void **)&m->png.read_image = dlsym(m->png.lib, "png_read_image");
        *(void **)&m->png.read_end = dlsym(m->png.lib, "png_read_end");
    }
}

static int png_api_ready(const struct png_api *p) {
    return p->lib && p->access_version_number && p->create_read_struct && p->create_info_struct &&
           p->destroy_read_struct && p->get_error_ptr && p->set_read_fn && p->get_io_ptr &&
           p->read_info && p->get_IHDR && p->set_strip_16 && p->set_palette_to_rgb &&
           p->set_expand_gray_1_2_4_to_8 && p->get_valid && p->set_tRNS_to_alpha &&
           p->set_filler && p->set_gray_to_rgb && p->set_interlace_handling &&
           p->read_update_info && p->read_image && p->read_end;
}

static uint8_t *inflate_zlib_capped(
    const struct z_api *z,
    const uint8_t *src,
    size_t src_len,
    size_t known_len,
    size_t max_bytes,
    size_t *out_len
) {
    if (!z->uncompress || !src || src_len == 0 || src_len > max_bytes) return NULL;
    if (known_len > 0) {
        if (known_len > max_bytes) return NULL;
        uint8_t *dst = (uint8_t *)malloc(known_len);
        if (!dst) return NULL;
        unsigned long dlen = (unsigned long)known_len;
        int rc = z->uncompress(dst, &dlen, src, (unsigned long)src_len);
        if (rc != 0) {
            free(dst);
            return NULL;
        }
        *out_len = (size_t)dlen;
        return dst;
    }
    size_t cap = (src_len > max_bytes / 4u) ? max_bytes : (src_len * 4u);
    if (cap < 65536u) cap = 65536u;
    if (cap > max_bytes) cap = max_bytes;
    while (cap <= max_bytes) {
        uint8_t *dst = (uint8_t *)malloc(cap);
        if (!dst) return NULL;
        unsigned long dlen = (unsigned long)cap;
        int rc = z->uncompress(dst, &dlen, src, (unsigned long)src_len);
        if (rc == 0) {
            *out_len = (size_t)dlen;
            return dst;
        }
        free(dst);
        if (rc != -5) return NULL;
        if (cap >= max_bytes) break;
        cap *= 2u;
        if (cap > max_bytes) cap = max_bytes;
    }
    return NULL;
}

static uint8_t *inflate_zlib(
    const struct z_api *z,
    const uint8_t *src,
    size_t src_len,
    size_t known_len,
    size_t *out_len
) {
    return inflate_zlib_capped(z, src, src_len, known_len, MEDIA_MAX_BYTES, out_len);
}

struct png_decode_ctx {
    const struct png_api *api;
    const uint8_t *data;
    size_t len;
    size_t pos;
    jmp_buf jb;
    void *png;
    void *info;
    uint8_t *rgba;
    uint8_t **rows;
};

/* Thread-local decode context for libpng error callback longjmp. */
static _Thread_local struct png_decode_ctx *g_png_ctx = NULL;

static void png_error_handler(void *png_ptr, const char *msg) {
    (void)png_ptr;
    (void)msg;
    if (g_png_ctx) longjmp(g_png_ctx->jb, 1);
}

static void png_warn_handler(void *png_ptr, const char *msg) {
    (void)png_ptr;
    (void)msg;
}

static void png_mem_read(void *png_ptr, uint8_t *out, size_t count) {
    struct png_decode_ctx *ctx = g_png_ctx;
    if (!ctx) return;
    if (ctx->api && ctx->api->get_io_ptr) {
        struct png_decode_ctx *io = (struct png_decode_ctx *)ctx->api->get_io_ptr(png_ptr);
        if (io) ctx = io;
    }
    if (count > ctx->len - ctx->pos) longjmp(ctx->jb, 1);
    memcpy(out, ctx->data + ctx->pos, count);
    ctx->pos += count;
}

static uint8_t *decode_png_rgba(
    const struct png_api *api,
    const uint8_t *src,
    size_t src_len,
    int *out_w,
    int *out_h
) {
    if (!png_api_ready(api) || !src || src_len < 24) return NULL;
    struct png_decode_ctx *ctx = (struct png_decode_ctx *)calloc(1, sizeof(*ctx));
    if (!ctx) return NULL;
    ctx->api = api;
    ctx->data = src;
    ctx->len = src_len;
    g_png_ctx = ctx;

    uint32_t ver = api->access_version_number();
    char ver_str[32];
    snprintf(ver_str, sizeof(ver_str), "%u.%u.%u",
             (unsigned)(ver / 10000u), (unsigned)((ver / 100u) % 100u), (unsigned)(ver % 100u));

    if (setjmp(ctx->jb) != 0) {
        if (ctx->png) api->destroy_read_struct(&ctx->png, ctx->info ? &ctx->info : NULL, NULL);
        free(ctx->rows);
        free(ctx->rgba);
        g_png_ctx = NULL;
        free(ctx);
        return NULL;
    }

    ctx->png = api->create_read_struct(ver_str, ctx, png_error_handler, png_warn_handler);
    if (!ctx->png) longjmp(ctx->jb, 1);
    ctx->info = api->create_info_struct(ctx->png);
    if (!ctx->info) longjmp(ctx->jb, 1);

    api->set_read_fn(ctx->png, ctx, png_mem_read);
    api->read_info(ctx->png, ctx->info);

    uint32_t w = 0, h = 0;
    int bit_depth = 0, color_type = 0;
    api->get_IHDR(ctx->png, ctx->info, &w, &h, &bit_depth, &color_type, NULL, NULL, NULL);
    if (w < 1 || w > MEDIA_MAX_DIM || h < 1 || h > MEDIA_MAX_DIM) longjmp(ctx->jb, 1);
    uint64_t total = (uint64_t)w * (uint64_t)h * 4u;
    if (total > MEDIA_MAX_BYTES) longjmp(ctx->jb, 1);

    if (bit_depth == 16) api->set_strip_16(ctx->png);
    if (color_type == 3) api->set_palette_to_rgb(ctx->png);
    if (color_type == 0 && bit_depth < 8) api->set_expand_gray_1_2_4_to_8(ctx->png);
    if (api->get_valid(ctx->png, ctx->info, 0x0010u)) api->set_tRNS_to_alpha(ctx->png);
    if (color_type == 2 || color_type == 0 || color_type == 3) api->set_filler(ctx->png, 0xFFu, 1);
    if (color_type == 0 || color_type == 4) api->set_gray_to_rgb(ctx->png);
    api->set_interlace_handling(ctx->png);
    api->read_update_info(ctx->png, ctx->info);

    ctx->rgba = (uint8_t *)malloc((size_t)total);
    ctx->rows = (uint8_t **)malloc((size_t)h * sizeof(uint8_t *));
    if (!ctx->rgba || !ctx->rows) longjmp(ctx->jb, 1);
    for (uint32_t y = 0; y < h; y++) {
        ctx->rows[y] = ctx->rgba + (size_t)y * (size_t)w * 4u;
    }
    api->read_image(ctx->png, ctx->rows);
    api->read_end(ctx->png, NULL);
    api->destroy_read_struct(&ctx->png, &ctx->info, NULL);
    free(ctx->rows);
    uint8_t *result = ctx->rgba;
    g_png_ctx = NULL;
    free(ctx);
    *out_w = (int)w;
    *out_h = (int)h;
    return result;
}

/* Frame storage and alpha composition helpers. */

static void free_media_image(struct media_image *img) {
    if (!img) return;
    for (int i = 0; i < img->frame_count; i++) {
        free(img->frames[i].rgba);
    }
    free(img->frames);
    memset(img, 0, sizeof(*img));
}

static struct media_image *find_image(const struct term_media *m, int storage_id) {
    if (!m || storage_id <= 0) return NULL;
    for (int i = 0; i < m->image_count; i++) {
        if (m->images[i].storage_id == storage_id) return &m->images[i];
    }
    return NULL;
}

static struct media_image *find_or_alloc_image(struct term_media *m, int storage_id) {
    struct media_image *existing = find_image(m, storage_id);
    if (existing) return existing;
    if (m->image_count == m->image_cap) {
        int ncap = m->image_cap ? m->image_cap * 2 : 16;
        struct media_image *next = (struct media_image *)realloc(
            m->images, (size_t)ncap * sizeof(struct media_image));
        if (!next) return NULL;
        m->images = next;
        m->image_cap = ncap;
    }
    struct media_image *slot = &m->images[m->image_count++];
    memset(slot, 0, sizeof(*slot));
    slot->storage_id = storage_id;
    return slot;
}

static void fill_canvas_rgba(uint8_t *dst, int w, int h, int bg_rgb, int bg_alpha) {
    uint8_t r = (uint8_t)((bg_rgb >> 16) & 255);
    uint8_t g = (uint8_t)((bg_rgb >> 8) & 255);
    uint8_t b = (uint8_t)(bg_rgb & 255);
    uint8_t a = (uint8_t)(bg_alpha & 255);
    size_t count = (size_t)w * (size_t)h;
    if (r == 0 && g == 0 && b == 0 && a == 0) {
        memset(dst, 0, count * 4u);
        return;
    }
    for (size_t i = 0; i < count; i++) {
        dst[i * 4u + 0] = r;
        dst[i * 4u + 1] = g;
        dst[i * 4u + 2] = b;
        dst[i * 4u + 3] = a;
    }
}

static void blit_rgba_rect(
    uint8_t *dst,
    int dst_w,
    int dst_h,
    int dst_x,
    int dst_y,
    const uint8_t *src,
    int src_stride_w,
    int src_x,
    int src_y,
    int w,
    int h,
    int comp_mode
) {
    for (int ry = 0; ry < h; ry++) {
        int ty = dst_y + ry;
        if (ty < 0 || ty >= dst_h) continue;
        int sy = src_y + ry;
        const uint8_t *srow = src + ((size_t)sy * (size_t)src_stride_w + (size_t)src_x) * 4u;
        uint8_t *drow = dst + ((size_t)ty * (size_t)dst_w) * 4u;
        for (int rx = 0; rx < w; rx++) {
            int tx = dst_x + rx;
            if (tx < 0 || tx >= dst_w) continue;
            const uint8_t *sp = srow + (size_t)rx * 4u;
            uint8_t *dp = drow + (size_t)tx * 4u;
            if (comp_mode == 1) {
                dp[0] = sp[0];
                dp[1] = sp[1];
                dp[2] = sp[2];
                dp[3] = sp[3];
            } else {
                uint8_t sa = sp[3];
                if (sa == 0) continue;
                uint8_t da = dp[3];
                if (sa == 255 || da == 0) {
                    dp[0] = sp[0];
                    dp[1] = sp[1];
                    dp[2] = sp[2];
                    dp[3] = sa;
                    continue;
                }
                float as = (float)sa / 255.0f;
                float ad = (float)da / 255.0f;
                float inv = 1.0f - as;
                float ao = as + ad * inv;
                for (int ch = 0; ch < 3; ch++) {
                    float c = ((float)sp[ch] * as + (float)dp[ch] * ad * inv) / ao;
                    int ci = (int)lroundf(c);
                    dp[ch] = ci < 0 ? 0 : (ci > 255 ? 255 : (uint8_t)ci);
                }
                int ai = (int)lroundf(ao * 255.0f);
                dp[3] = ai < 0 ? 0 : (ai > 255 ? 255 : (uint8_t)ai);
            }
        }
    }
}

/* Public MediaStore API. */

int term_media_open(struct term_media **out_media) {
    if (!out_media) return 2;
    *out_media = NULL;
    struct term_media *m = (struct term_media *)calloc(1, sizeof(*m));
    if (!m) return 1;
    *out_media = m;
    return 0;
}

void term_media_close(struct term_media *media) {
    if (!media) return;
    free(media->zlib_out);
    media->zlib_out = NULL;
    media->zlib_out_len = 0;
    term_media_clear(media);
    free(media->images);
    if (media->png.lib) dlclose(media->png.lib);
    if (media->z.lib) dlclose(media->z.lib);
    free(media);
}

int term_media_zlib_begin(struct term_media *media, const long *src, unsigned long src_len) {
    const size_t max_out = 32u * 1024u * 1024u;
    if (!media || !src || src_len == 0 || (size_t)src_len > max_out) return -1;
    free(media->zlib_out);
    media->zlib_out = NULL;
    media->zlib_out_len = 0;
    media_ensure_libs(media);
    uint8_t *raw = (uint8_t *)malloc((size_t)src_len);
    if (!raw) return -1;
    for (unsigned long i = 0; i < src_len; i++) {
        long v = src[i];
        raw[i] = v < 0 ? 0 : (v > 255 ? 255 : (uint8_t)v);
    }
    size_t out_len = 0;
    uint8_t *out = inflate_zlib_capped(&media->z, raw, (size_t)src_len, 0, max_out, &out_len);
    free(raw);
    if (!out || out_len > max_out) {
        free(out);
        return -1;
    }
    if (out_len == 0) {
        free(out);
        return 0;
    }
    media->zlib_out = out;
    media->zlib_out_len = out_len;
    return (int)out_len;
}

int term_media_zlib_read(struct term_media *media, int offset, long *dst, unsigned long dst_len) {
    if (!media || !media->zlib_out || !dst || offset < 0) return -1;
    size_t off = (size_t)offset;
    if (off >= media->zlib_out_len) {
        free(media->zlib_out);
        media->zlib_out = NULL;
        media->zlib_out_len = 0;
        return 0;
    }
    size_t rem = media->zlib_out_len - off;
    size_t n = rem < (size_t)dst_len ? rem : (size_t)dst_len;
    for (size_t i = 0; i < n; i++) {
        dst[i] = (long)media->zlib_out[off + i];
    }
    if (off + n >= media->zlib_out_len) {
        free(media->zlib_out);
        media->zlib_out = NULL;
        media->zlib_out_len = 0;
    }
    return (int)n;
}

int term_media_get_frame(
    const struct term_media *media,
    int storage_id,
    int frame_idx,
    struct term_media_frame_view *out_view
) {
    if (!media || !out_view) return 0;
    struct media_image *img = find_image(media, storage_id);
    if (!img || img->frame_count < 1) return 0;
    int idx = frame_idx - 1;
    if (idx < 0 || idx >= img->frame_count) idx = 0;
    if (!img->frames[idx].rgba) return 0;
    out_view->rgba = img->frames[idx].rgba;
    out_view->width = img->width;
    out_view->height = img->height;
    out_view->generation = img->frames[idx].generation;
    return 1;
}

int term_media_upload_frame(
    struct term_media *media,
    int storage_id,
    int frame_idx,
    int is_edit,
    int src_w,
    int src_h,
    int fmt,
    int compressed,
    int dst_x,
    int dst_y,
    int base_frame,
    int comp_mode,
    int bg_rgb,
    int bg_alpha,
    const long *payload,
    unsigned long payload_len
) {
    if (!media || storage_id <= 0 || frame_idx < 1 || frame_idx > MEDIA_MAX_FRAMES) return -1;
    media_ensure_libs(media);

    uint8_t *raw = NULL;
    if (payload && payload_len > 0) {
        if (payload_len > MEDIA_MAX_BYTES) return -1;
        raw = (uint8_t *)malloc((size_t)payload_len);
        if (!raw) return -1;
        for (unsigned long i = 0; i < payload_len; i++) {
            long v = payload[i];
            raw[i] = v < 0 ? 0 : (v > 255 ? 255 : (uint8_t)v);
        }
    }

    uint8_t *bytes = raw;
    size_t blen = (size_t)payload_len;
    uint8_t *inflated = NULL;
    if (compressed && bytes && blen > 0) {
        size_t expected = 0;
        if (fmt == 24 || fmt == 32) {
            if (src_w < 1 || src_h < 1 || src_w > MEDIA_MAX_DIM || src_h > MEDIA_MAX_DIM) {
                free(raw);
                return -1;
            }
            expected = (size_t)src_w * (size_t)src_h * (fmt == 24 ? 3u : 4u);
        }
        inflated = inflate_zlib(&media->z, bytes, blen, expected, &blen);
        if (!inflated) {
            free(raw);
            return -1;
        }
        bytes = inflated;
    }

    int dec_w = src_w;
    int dec_h = src_h;
    uint8_t *dec_rgba = NULL;
    if (bytes && blen > 0) {
        if (fmt == 100) {
            dec_rgba = decode_png_rgba(&media->png, bytes, blen, &dec_w, &dec_h);
            if (!dec_rgba) {
                free(inflated);
                free(raw);
                return -1;
            }
        } else if (fmt == 32) {
            if (dec_w < 1 || dec_h < 1 || dec_w > MEDIA_MAX_DIM || dec_h > MEDIA_MAX_DIM) {
                free(inflated); free(raw); return -1;
            }
            uint64_t need = (uint64_t)dec_w * (uint64_t)dec_h * 4u;
            if (need > MEDIA_MAX_BYTES || blen < (size_t)need) {
                free(inflated); free(raw); return -1;
            }
            dec_rgba = (uint8_t *)malloc((size_t)need);
            if (!dec_rgba) { free(inflated); free(raw); return -1; }
            memcpy(dec_rgba, bytes, (size_t)need);
        } else if (fmt == 24) {
            if (dec_w < 1 || dec_h < 1 || dec_w > MEDIA_MAX_DIM || dec_h > MEDIA_MAX_DIM) {
                free(inflated); free(raw); return -1;
            }
            uint64_t need_in = (uint64_t)dec_w * (uint64_t)dec_h * 3u;
            uint64_t need_out = (uint64_t)dec_w * (uint64_t)dec_h * 4u;
            if (need_out > MEDIA_MAX_BYTES || blen < (size_t)need_in) {
                free(inflated); free(raw); return -1;
            }
            dec_rgba = (uint8_t *)malloc((size_t)need_out);
            if (!dec_rgba) { free(inflated); free(raw); return -1; }
            size_t px_n = (size_t)dec_w * (size_t)dec_h;
            for (size_t i = 0; i < px_n; i++) {
                dec_rgba[i * 4u + 0] = bytes[i * 3u + 0];
                dec_rgba[i * 4u + 1] = bytes[i * 3u + 1];
                dec_rgba[i * 4u + 2] = bytes[i * 3u + 2];
                dec_rgba[i * 4u + 3] = 255;
            }
        } else {
            free(inflated); free(raw); return -1;
        }
    }
    free(inflated);
    free(raw);

    if (frame_idx == 1 && !is_edit) {
        if (!dec_rgba || dec_w < 1 || dec_h < 1) {
            free(dec_rgba);
            return -1;
        }
        struct media_image *img = find_or_alloc_image(media, storage_id);
        if (!img) { free(dec_rgba); return -1; }
        for (int i = 0; i < img->frame_count; i++) free(img->frames[i].rgba);
        free(img->frames);
        img->frames = (struct media_frame *)calloc(1, sizeof(struct media_frame));
        if (!img->frames) { img->frame_count = 0; img->frame_cap = 0; free(dec_rgba); return -1; }
        img->width = dec_w;
        img->height = dec_h;
        img->frame_count = 1;
        img->frame_cap = 1;
        img->frames[0].rgba = dec_rgba;
        img->frames[0].generation = ++media->gen_clock;
        return 0;
    }

    struct media_image *img = find_image(media, storage_id);
    if (!img || img->width < 1 || img->height < 1) {
        free(dec_rgba);
        return -1;
    }
    size_t canvas_bytes = (size_t)img->width * (size_t)img->height * 4u;
    if (!is_edit) {
        if (frame_idx > img->frame_cap) {
            int ncap = img->frame_cap ? img->frame_cap : 4;
            while (ncap < frame_idx) ncap *= 2;
            struct media_frame *nf = (struct media_frame *)realloc(
                img->frames, (size_t)ncap * sizeof(struct media_frame));
            if (!nf) { free(dec_rgba); return -1; }
            memset(nf + img->frame_cap, 0, (size_t)(ncap - img->frame_cap) * sizeof(struct media_frame));
            img->frames = nf;
            img->frame_cap = ncap;
        }
        while (img->frame_count < frame_idx) {
            uint8_t *canvas = (uint8_t *)malloc(canvas_bytes);
            if (!canvas) { free(dec_rgba); return -1; }
            if (img->frame_count == frame_idx - 1 && base_frame >= 1 && base_frame <= img->frame_count &&
                img->frames[base_frame - 1].rgba) {
                memcpy(canvas, img->frames[base_frame - 1].rgba, canvas_bytes);
            } else {
                fill_canvas_rgba(canvas, img->width, img->height, bg_rgb, bg_alpha);
            }
            img->frames[img->frame_count].rgba = canvas;
            img->frames[img->frame_count].generation = ++media->gen_clock;
            img->frame_count++;
        }
    } else if (frame_idx > img->frame_count || !img->frames[frame_idx - 1].rgba) {
        free(dec_rgba);
        return -1;
    }

    if (dec_rgba && dec_w > 0 && dec_h > 0) {
        blit_rgba_rect(
            img->frames[frame_idx - 1].rgba,
            img->width, img->height, dst_x, dst_y,
            dec_rgba, dec_w, 0, 0, dec_w, dec_h, comp_mode
        );
        img->frames[frame_idx - 1].generation = ++media->gen_clock;
    }
    free(dec_rgba);
    return 0;
}

int term_media_compose_frame(
    struct term_media *media,
    int storage_id,
    int src_frame,
    int dst_frame,
    int src_x,
    int src_y,
    int dst_x,
    int dst_y,
    int w,
    int h,
    int comp_mode
) {
    struct media_image *img = find_image(media, storage_id);
    if (!img || src_frame < 1 || src_frame > img->frame_count ||
        dst_frame < 1 || dst_frame > img->frame_count) {
        return -1;
    }
    uint8_t *sbuf = img->frames[src_frame - 1].rgba;
    uint8_t *dbuf = img->frames[dst_frame - 1].rgba;
    if (!sbuf || !dbuf) return -1;

    if (w <= 0) w = img->width;
    if (h <= 0) h = img->height;
    if (src_x < -img->width || src_y < -img->height) return 0;
    if (src_x < 0) {
        int64_t nw = (int64_t)w + (int64_t)src_x;
        int64_t ndx = (int64_t)dst_x - (int64_t)src_x;
        if (nw <= 0 || ndx > INT32_MAX || ndx < INT32_MIN) return 0;
        w = (int)nw;
        dst_x = (int)ndx;
        src_x = 0;
    }
    if (src_y < 0) {
        int64_t nh = (int64_t)h + (int64_t)src_y;
        int64_t ndy = (int64_t)dst_y - (int64_t)src_y;
        if (nh <= 0 || ndy > INT32_MAX || ndy < INT32_MIN) return 0;
        h = (int)nh;
        dst_y = (int)ndy;
        src_y = 0;
    }
    if (src_x >= img->width || src_y >= img->height) return 0;
    if (w > img->width - src_x) w = img->width - src_x;
    if (h > img->height - src_y) h = img->height - src_y;
    if (w <= 0 || h <= 0) return 0;

    if (src_frame == dst_frame) {
        size_t tmp_sz = (size_t)w * (size_t)h * 4u;
        uint8_t *tmp = (uint8_t *)malloc(tmp_sz);
        if (!tmp) return -1;
        for (int ry = 0; ry < h; ry++) {
            memcpy(
                tmp + (size_t)ry * (size_t)w * 4u,
                sbuf + ((size_t)(src_y + ry) * (size_t)img->width + (size_t)src_x) * 4u,
                (size_t)w * 4u
            );
        }
        blit_rgba_rect(dbuf, img->width, img->height, dst_x, dst_y, tmp, w, 0, 0, w, h, comp_mode);
        free(tmp);
    } else {
        blit_rgba_rect(dbuf, img->width, img->height, dst_x, dst_y, sbuf, img->width, src_x, src_y, w, h, comp_mode);
    }
    img->frames[dst_frame - 1].generation = ++media->gen_clock;
    return 0;
}

void term_media_delete_image(struct term_media *media, int storage_id) {
    if (!media || storage_id <= 0) return;
    for (int i = 0; i < media->image_count; i++) {
        if (media->images[i].storage_id == storage_id) {
            free_media_image(&media->images[i]);
            if (i + 1 < media->image_count) {
                media->images[i] = media->images[media->image_count - 1];
            }
            media->image_count--;
            return;
        }
    }
}

void term_media_delete_frames(struct term_media *media, int storage_id) {
    struct media_image *img = find_image(media, storage_id);
    if (!img || img->frame_count <= 1) return;
    for (int i = 1; i < img->frame_count; i++) {
        free(img->frames[i].rgba);
        img->frames[i].rgba = NULL;
        img->frames[i].generation = 0;
    }
    img->frame_count = 1;
}

void term_media_clear(struct term_media *media) {
    if (!media) return;
    for (int i = 0; i < media->image_count; i++) {
        free_media_image(&media->images[i]);
    }
    media->image_count = 0;
}

void term_media_unlink_temp(const char *path) {
    if (!path || !path[0]) return;
    if (!strstr(path, "tty-graphics-protocol")) return;
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return;
    struct stat st;
    int ok = (fstat(fd, &st) == 0 && S_ISREG(st.st_mode));
    close(fd);
    if (ok) unlink(path);
}

void term_media_blit_kms(
    const struct term_media *media,
    struct term_kms *kms,
    int storage_id,
    int frame_idx,
    int src_x,
    int src_y,
    int src_w,
    int src_h,
    int dst_x,
    int dst_y,
    int dst_w,
    int dst_h
) {
    if (!media || !kms) return;
    struct term_media_frame_view view;
    if (!term_media_get_frame(media, storage_id, frame_idx, &view)) return;
    term_kms_blit_rgba(kms, view.rgba, view.width, view.height, src_x, src_y, src_w, src_h, dst_x, dst_y, dst_w, dst_h);
}

/* Standalone file decoder for PNG and JPEG background images. */

struct tj_api {
    void *lib;
    int loaded;
    void *(*init_decompress)(void);
    int (*decompress_header3)(void *, const unsigned char *, unsigned long, int *, int *, int *, int *);
    int (*decompress2)(void *, const unsigned char *, unsigned long, unsigned char *, int, int, int, int, int);
    int (*destroy)(void *);
};

static struct tj_api g_tj = {0};
static struct png_api g_file_png = {0};
static int g_file_png_loaded = 0;

static void ensure_file_png(void) {
    if (g_file_png_loaded) return;
    g_file_png_loaded = 1;
    g_file_png.lib = term_dlopen_or("libpng16.so.16", TERM_LIB_PNG);
    if (!g_file_png.lib) g_file_png.lib = dlopen("libpng.so", RTLD_NOW | RTLD_LOCAL);
    if (!g_file_png.lib) return;
    *(void **)&g_file_png.access_version_number = dlsym(g_file_png.lib, "png_access_version_number");
    *(void **)&g_file_png.create_read_struct = dlsym(g_file_png.lib, "png_create_read_struct");
    *(void **)&g_file_png.create_info_struct = dlsym(g_file_png.lib, "png_create_info_struct");
    *(void **)&g_file_png.destroy_read_struct = dlsym(g_file_png.lib, "png_destroy_read_struct");
    *(void **)&g_file_png.get_error_ptr = dlsym(g_file_png.lib, "png_get_error_ptr");
    *(void **)&g_file_png.set_read_fn = dlsym(g_file_png.lib, "png_set_read_fn");
    *(void **)&g_file_png.get_io_ptr = dlsym(g_file_png.lib, "png_get_io_ptr");
    *(void **)&g_file_png.read_info = dlsym(g_file_png.lib, "png_read_info");
    *(void **)&g_file_png.get_IHDR = dlsym(g_file_png.lib, "png_get_IHDR");
    *(void **)&g_file_png.set_strip_16 = dlsym(g_file_png.lib, "png_set_strip_16");
    *(void **)&g_file_png.set_palette_to_rgb = dlsym(g_file_png.lib, "png_set_palette_to_rgb");
    *(void **)&g_file_png.set_expand_gray_1_2_4_to_8 = dlsym(g_file_png.lib, "png_set_expand_gray_1_2_4_to_8");
    *(void **)&g_file_png.get_valid = dlsym(g_file_png.lib, "png_get_valid");
    *(void **)&g_file_png.set_tRNS_to_alpha = dlsym(g_file_png.lib, "png_set_tRNS_to_alpha");
    *(void **)&g_file_png.set_filler = dlsym(g_file_png.lib, "png_set_filler");
    *(void **)&g_file_png.set_gray_to_rgb = dlsym(g_file_png.lib, "png_set_gray_to_rgb");
    *(void **)&g_file_png.set_interlace_handling = dlsym(g_file_png.lib, "png_set_interlace_handling");
    *(void **)&g_file_png.read_update_info = dlsym(g_file_png.lib, "png_read_update_info");
    *(void **)&g_file_png.read_image = dlsym(g_file_png.lib, "png_read_image");
    *(void **)&g_file_png.read_end = dlsym(g_file_png.lib, "png_read_end");
}

static void ensure_tj(void) {
    if (g_tj.loaded) return;
    g_tj.loaded = 1;
    g_tj.lib = term_dlopen_or("libturbojpeg.so.0", TERM_LIB_TURBOJPEG);
    if (!g_tj.lib) g_tj.lib = dlopen("libturbojpeg.so", RTLD_NOW | RTLD_LOCAL);
    if (!g_tj.lib) return;
    *(void **)&g_tj.init_decompress = dlsym(g_tj.lib, "tjInitDecompress");
    *(void **)&g_tj.decompress_header3 = dlsym(g_tj.lib, "tjDecompressHeader3");
    *(void **)&g_tj.decompress2 = dlsym(g_tj.lib, "tjDecompress2");
    *(void **)&g_tj.destroy = dlsym(g_tj.lib, "tjDestroy");
}

static uint8_t *decode_jpeg_rgba(const uint8_t *src, size_t src_len, int *out_w, int *out_h) {
    ensure_tj();
    if (!g_tj.init_decompress || !g_tj.decompress_header3 || !g_tj.decompress2 || !g_tj.destroy) {
        return NULL;
    }
    void *h = g_tj.init_decompress();
    if (!h) return NULL;
    int w = 0, ht = 0, subsamp = 0, cs = 0;
    if (g_tj.decompress_header3(h, src, (unsigned long)src_len, &w, &ht, &subsamp, &cs) != 0 ||
        w < 1 || w > MEDIA_MAX_DIM || ht < 1 || ht > MEDIA_MAX_DIM) {
        g_tj.destroy(h);
        return NULL;
    }
    uint64_t total = (uint64_t)w * (uint64_t)ht * 4u;
    if (total > MEDIA_MAX_BYTES) {
        g_tj.destroy(h);
        return NULL;
    }
    uint8_t *rgba = (uint8_t *)malloc((size_t)total);
    if (!rgba) {
        g_tj.destroy(h);
        return NULL;
    }
    /* TJPF_RGBA == 7 in TurboJPEG ABI. */
    if (g_tj.decompress2(h, src, (unsigned long)src_len, rgba, w, 0, ht, 7, 0) != 0) {
        free(rgba);
        g_tj.destroy(h);
        return NULL;
    }
    g_tj.destroy(h);
    *out_w = w;
    *out_h = ht;
    return rgba;
}

uint8_t *term_media_decode_file_rgba(const char *path, int *out_w, int *out_h) {
    if (!path || !path[0] || !out_w || !out_h) return NULL;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return NULL;
    struct stat st;
    const size_t max_file = 32u * 1024u * 1024u;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 16 || (size_t)st.st_size > max_file) {
        close(fd);
        return NULL;
    }
    size_t len = (size_t)st.st_size;
    uint8_t *buf = (uint8_t *)malloc(len);
    if (!buf) {
        close(fd);
        return NULL;
    }
    size_t got = 0;
    while (got < len) {
        ssize_t n = read(fd, buf + got, len - got);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            free(buf);
            close(fd);
            return NULL;
        }
        got += (size_t)n;
    }
    close(fd);

    uint8_t *rgba = NULL;
    if (len >= 8 && buf[0] == 0x89 && buf[1] == 0x50 && buf[2] == 0x4E && buf[3] == 0x47) {
        ensure_file_png();
        rgba = decode_png_rgba(&g_file_png, buf, len, out_w, out_h);
    } else if (len >= 3 && buf[0] == 0xFF && buf[1] == 0xD8 && buf[2] == 0xFF) {
        rgba = decode_jpeg_rgba(buf, len, out_w, out_h);
    }
    free(buf);
    return rgba;
}
