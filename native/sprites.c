#include "internal.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define TERM_PI 3.14159265358979323846f

static float clampf_01(float v) {
    if (v <= 0.0f) return 0.0f;
    if (v >= 1.0f) return 1.0f;
    return v;
}

static void put_cov(uint8_t *out, int w, int h, int x, int y, float cov) {
    if (x < 0 || x >= w || y < 0 || y >= h || cov <= 0.0f) return;
    uint8_t v = (uint8_t)(clampf_01(cov) * 255.0f + 0.5f);
    size_t idx = (size_t)y * (size_t)w + (size_t)x;
    if (v > out[idx]) out[idx] = v;
}

static void fill_rect(uint8_t *out, int w, int h, int x0, int y0, int x1, int y1, uint8_t v) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            size_t idx = (size_t)y * (size_t)w + (size_t)x;
            if (v > out[idx]) out[idx] = v;
        }
    }
}

static float seg_dist(float px, float py, float ax, float ay, float bx, float by) {
    float dx = bx - ax;
    float dy = by - ay;
    float len2 = dx * dx + dy * dy;
    if (len2 <= 1e-6f) return hypotf(px - ax, py - ay);
    float t = ((px - ax) * dx + (py - ay) * dy) / len2;
    t = clampf_01(t);
    return hypotf(px - (ax + t * dx), py - (ay + t * dy));
}

static void draw_aa_seg(uint8_t *out, int w, int h, float ax, float ay, float bx, float by, float half_w) {
    for (int y = 0; y < h; y++) {
        float py = (float)y + 0.5f;
        for (int x = 0; x < w; x++) {
            float px = (float)x + 0.5f;
            float d = seg_dist(px, py, ax, ay, bx, by);
            put_cov(out, w, h, x, y, half_w + 0.5f - d);
        }
    }
}

/* Box Drawing arm table (U+2500..U+257F): L | (R << 2) | (U << 4) | (D << 6). */
#define BA(l, r, u, d) ((uint8_t)((l) | ((r) << 2) | ((u) << 4) | ((d) << 6)))

static const uint8_t BOX_ARMS[128] = {
    /* 2500..2507 */ BA(1,1,0,0), BA(2,2,0,0), BA(0,0,1,1), BA(0,0,2,2), 0, 0, 0, 0,
    /* 2508..250F */ 0, 0, 0, 0, BA(0,1,0,1), BA(0,2,0,1), BA(0,1,0,2), BA(0,2,0,2),
    /* 2510..2517 */ BA(1,0,0,1), BA(2,0,0,1), BA(1,0,0,2), BA(2,0,0,2), BA(0,1,1,0), BA(0,2,1,0), BA(0,1,2,0), BA(0,2,2,0),
    /* 2518..251F */ BA(1,0,1,0), BA(2,0,1,0), BA(1,0,2,0), BA(2,0,2,0), BA(0,1,1,1), BA(0,2,1,1), BA(0,1,2,1), BA(0,1,1,2),
    /* 2520..2527 */ BA(0,1,2,2), BA(0,2,2,1), BA(0,2,1,2), BA(0,2,2,2), BA(1,0,1,1), BA(2,0,1,1), BA(1,0,2,1), BA(1,0,1,2),
    /* 2528..252F */ BA(1,0,2,2), BA(2,0,2,1), BA(2,0,1,2), BA(2,0,2,2), BA(1,1,0,1), BA(2,1,0,1), BA(1,2,0,1), BA(2,2,0,1),
    /* 2530..2537 */ BA(1,1,0,2), BA(2,1,0,2), BA(1,2,0,2), BA(2,2,0,2), BA(1,1,1,0), BA(2,1,1,0), BA(1,2,1,0), BA(2,2,1,0),
    /* 2538..253F */ BA(1,1,2,0), BA(2,1,2,0), BA(1,2,2,0), BA(2,2,2,0), BA(1,1,1,1), BA(2,1,1,1), BA(1,2,1,1), BA(2,2,1,1),
    /* 2540..2547 */ BA(1,1,2,1), BA(1,1,1,2), BA(1,1,2,2), BA(2,1,2,1), BA(1,2,2,1), BA(2,1,1,2), BA(1,2,1,2), BA(2,2,2,1),
    /* 2548..254F */ BA(2,2,1,2), BA(2,1,2,2), BA(1,2,2,2), BA(2,2,2,2), 0, 0, 0, 0,
    /* 2550..2557 */ BA(3,3,0,0), BA(0,0,3,3), BA(0,3,0,1), BA(0,1,0,3), BA(0,3,0,3), BA(3,0,0,1), BA(1,0,0,3), BA(3,0,0,3),
    /* 2558..255F */ BA(0,3,1,0), BA(0,1,3,0), BA(0,3,3,0), BA(3,0,1,0), BA(1,0,3,0), BA(3,0,3,0), BA(0,3,1,1), BA(0,1,3,3),
    /* 2560..2567 */ BA(0,3,3,3), BA(3,0,1,1), BA(1,0,3,3), BA(3,0,3,3), BA(3,3,0,1), BA(1,1,0,3), BA(3,3,0,3), BA(3,3,1,0),
    /* 2568..256F */ BA(1,1,3,0), BA(3,3,3,0), BA(3,3,1,1), BA(1,1,3,3), BA(3,3,3,3), 0, 0, 0,
    /* 2570..2577 */ 0, 0, 0, 0, BA(1,0,0,0), BA(0,0,1,0), BA(0,1,0,0), BA(0,0,0,1),
    /* 2578..257F */ BA(2,0,0,0), BA(0,0,2,0), BA(0,2,0,0), BA(0,0,0,2), BA(1,2,0,0), BA(0,0,1,2), BA(2,1,0,0), BA(0,0,2,1),
};

static int rasterize_box_drawing(int cp, uint8_t *out, int w, int h) {
    int mx = w / 2;
    int my = h / 2;
    int t = (h >= 24) ? 2 : 1;
    int ht = t + 1;

    if (cp >= 0x256D && cp <= 0x2570) {
        float x_mid = (float)mx + 0.5f * (float)t;
        float y_mid = (float)my + 0.5f * (float)t;
        float dir_x = (cp == 0x256D || cp == 0x2570) ? 1.0f : -1.0f;
        float dir_y = (cp == 0x256D || cp == 0x256E) ? 1.0f : -1.0f;
        float max_rx = (dir_x > 0.0f) ? ((float)w - x_mid) : x_mid;
        float max_ry = (dir_y > 0.0f) ? ((float)h - y_mid) : y_mid;
        float rad = fminf(max_rx, max_ry);
        if (rad < 1.0f) rad = 1.0f;
        float hw = 0.5f * (float)t;
        for (int y = 0; y < h; y++) {
            float uy = (((float)y + 0.5f) - y_mid) * dir_y;
            for (int x = 0; x < w; x++) {
                float ux = (((float)x + 0.5f) - x_mid) * dir_x;
                float dist = 1e9f;
                if (ux <= rad && uy <= rad) {
                    dist = fabsf(hypotf(ux - rad, uy - rad) - rad);
                } else if (ux > rad && uy <= rad) {
                    dist = fabsf(uy);
                } else if (uy > rad && ux <= rad) {
                    dist = fabsf(ux);
                }
                put_cov(out, w, h, x, y, hw + 0.5f - dist);
            }
        }
        return 1;
    }

    if (cp >= 0x2571 && cp <= 0x2573) {
        float hw = 0.5f * (float)t;
        if (cp == 0x2571 || cp == 0x2573) draw_aa_seg(out, w, h, 0.0f, (float)h, (float)w, 0.0f, hw);
        if (cp == 0x2572 || cp == 0x2573) draw_aa_seg(out, w, h, 0.0f, 0.0f, (float)w, (float)h, hw);
        return 1;
    }

    if ((cp >= 0x2504 && cp <= 0x250B) || (cp >= 0x254C && cp <= 0x254F)) {
        int segs = (cp >= 0x254C) ? 2 : ((cp <= 0x2507) ? 3 : 4);
        int idx = (cp >= 0x254C) ? (cp - 0x254C) : ((cp - 0x2504) & 3);
        int vert = (idx >= 2);
        int thick = (idx & 1) ? ht : t;
        if (!vert) {
            for (int s = 0; s < segs; s++) {
                int x0 = (s * w) / segs;
                int x1 = ((s + 1) * w) / segs - 1;
                if (x1 <= x0) x1 = x0 + 1;
                fill_rect(out, w, h, x0, my, x1, my + thick, 255);
            }
        } else {
            for (int s = 0; s < segs; s++) {
                int y0 = (s * h) / segs;
                int y1 = ((s + 1) * h) / segs - 1;
                if (y1 <= y0) y1 = y0 + 1;
                fill_rect(out, w, h, mx, y0, mx + thick, y1, 255);
            }
        }
        return 1;
    }

    uint8_t arms = BOX_ARMS[cp - 0x2500];
    if (!arms) return 0;
    int l = arms & 3;
    int r = (arms >> 2) & 3;
    int u = (arms >> 4) & 3;
    int d = (arms >> 6) & 3;

    int ox = (w >= 8) ? 2 : 1;
    int oy = (h >= 12) ? 2 : 1;
    int xl0 = mx - ox;
    int xl1 = mx + ox;
    int yt0 = my - oy;
    int yt1 = my + oy;
    int cw_mid = (u == 2 || d == 2) ? ht : t;
    int ch_mid = (l == 2 || r == 2) ? ht : t;

    if (l == 1) {
        int lx1 = mx + cw_mid;
        if (r == 0 && (u == 3 || d == 3)) lx1 = (u == 3 && d == 3) ? (xl0 + t) : (xl1 + t);
        fill_rect(out, w, h, 0, my, lx1, my + t, 255);
    }
    if (l == 2) fill_rect(out, w, h, 0, my, mx + cw_mid, my + ht, 255);
    if (l == 3) {
        int x_top = (u == 3) ? (xl0 + t) : ((d == 3 && !r) ? (xl1 + t) : (r == 3 ? mx : mx + cw_mid));
        int x_bot = (d == 3) ? (xl0 + t) : ((u == 3 && !r) ? (xl1 + t) : (r == 3 ? mx : mx + cw_mid));
        fill_rect(out, w, h, 0, yt0, x_top, yt0 + t, 255);
        fill_rect(out, w, h, 0, yt1, x_bot, yt1 + t, 255);
    }
    if (r == 1) {
        int rx0 = mx;
        if (l == 0 && (u == 3 || d == 3)) rx0 = (u == 3 && d == 3) ? xl1 : xl0;
        fill_rect(out, w, h, rx0, my, w, my + t, 255);
    }
    if (r == 2) fill_rect(out, w, h, mx, my, w, my + ht, 255);
    if (r == 3) {
        int x_top = (u == 3) ? xl1 : ((d == 3 && !l) ? xl0 : mx);
        int x_bot = (d == 3) ? xl1 : ((u == 3 && !l) ? xl0 : mx);
        fill_rect(out, w, h, x_top, yt0, w, yt0 + t, 255);
        fill_rect(out, w, h, x_bot, yt1, w, yt1 + t, 255);
    }
    if (u == 1) {
        int uy1 = my + ch_mid;
        if (d == 0 && (l == 3 || r == 3)) uy1 = (l == 3 && r == 3) ? (yt0 + t) : (yt1 + t);
        fill_rect(out, w, h, mx, 0, mx + t, uy1, 255);
    }
    if (u == 2) fill_rect(out, w, h, mx, 0, mx + ht, my + ch_mid, 255);
    if (u == 3) {
        int y_l = (l == 3) ? (yt0 + t) : ((r == 3 && !d) ? (yt1 + t) : (d == 3 ? my : my + ch_mid));
        int y_r = (r == 3) ? (yt0 + t) : ((l == 3 && !d) ? (yt1 + t) : (d == 3 ? my : my + ch_mid));
        fill_rect(out, w, h, xl0, 0, xl0 + t, y_l, 255);
        fill_rect(out, w, h, xl1, 0, xl1 + t, y_r, 255);
    }
    if (d == 1) {
        int dy0 = my;
        if (u == 0 && (l == 3 || r == 3)) dy0 = (l == 3 && r == 3) ? yt1 : yt0;
        fill_rect(out, w, h, mx, dy0, mx + t, h, 255);
    }
    if (d == 2) fill_rect(out, w, h, mx, my, mx + ht, h, 255);
    if (d == 3) {
        int y_l = (l == 3) ? yt1 : ((r == 3 && !u) ? yt0 : my);
        int y_r = (r == 3) ? yt1 : ((l == 3 && !u) ? yt0 : my);
        fill_rect(out, w, h, xl0, y_l, xl0 + t, h, 255);
        fill_rect(out, w, h, xl1, y_r, xl1 + t, h, 255);
    }
    return 1;
}

static int rasterize_blocks(int cp, uint8_t *out, int w, int h) {
    int mx = w / 2;
    int my = h / 2;
    if (cp == 0x2580) { fill_rect(out, w, h, 0, 0, w, my, 255); return 1; }
    if (cp >= 0x2581 && cp <= 0x2588) {
        int bh = (h * (cp - 0x2580) + 4) / 8;
        if (bh < 1) bh = 1;
        fill_rect(out, w, h, 0, h - bh, w, h, 255);
        return 1;
    }
    if (cp >= 0x2589 && cp <= 0x258F) {
        int bw = (w * (8 - (cp - 0x2588)) + 4) / 8;
        if (bw < 1) bw = 1;
        fill_rect(out, w, h, 0, 0, bw, h, 255);
        return 1;
    }
    if (cp == 0x2590) { fill_rect(out, w, h, mx, 0, w, h, 255); return 1; }
    if (cp == 0x2591) { fill_rect(out, w, h, 0, 0, w, h, 64); return 1; }
    if (cp == 0x2592) { fill_rect(out, w, h, 0, 0, w, h, 128); return 1; }
    if (cp == 0x2593) { fill_rect(out, w, h, 0, 0, w, h, 192); return 1; }
    if (cp == 0x2594) { fill_rect(out, w, h, 0, 0, w, (h + 7) / 8, 255); return 1; }
    if (cp == 0x2595) { fill_rect(out, w, h, w - (w + 7) / 8, 0, w, h, 255); return 1; }
    static const uint8_t quad_mask[10] = { 4, 8, 1, 13, 9, 7, 11, 2, 6, 14 };
    if (cp >= 0x2596 && cp <= 0x259F) {
        uint8_t m = quad_mask[cp - 0x2596];
        if (m & 1) fill_rect(out, w, h, 0, 0, mx, my, 255);
        if (m & 2) fill_rect(out, w, h, mx, 0, w, my, 255);
        if (m & 4) fill_rect(out, w, h, 0, my, mx, h, 255);
        if (m & 8) fill_rect(out, w, h, mx, my, w, h, 255);
        return 1;
    }
    return 0;
}

static int rasterize_braille(int cp, uint8_t *out, int w, int h) {
    int bits = cp - 0x2800;
    int dw = (w >= 8) ? 2 : 1;
    int dh = (h >= 12) ? 2 : 1;
    int cx0 = w / 4;
    int cx1 = (w * 3) / 4 - (dw > 1 ? 1 : 0);
    int ys[4] = { h / 8, (h * 3) / 8, (h * 5) / 8, (h * 7) / 8 };
    static const uint8_t bx[8] = { 0, 0, 0, 1, 1, 1, 0, 1 };
    static const uint8_t by[8] = { 0, 1, 2, 0, 1, 2, 3, 3 };
    for (int b = 0; b < 8; b++) {
        if (bits & (1 << b)) {
            int px = bx[b] ? cx1 : cx0;
            int py = ys[by[b]];
            fill_rect(out, w, h, px, py, px + dw, py + dh, 255);
        }
    }
    return 1;
}

static int rasterize_sextant(int cp, uint8_t *out, int w, int h) {
    int m = (cp - 0x1FB00) + 1;
    if (m >= 0x15) m++;
    if (m >= 0x2A) m++;
    int xs[3] = { 0, w / 2, w };
    int ys[4] = { 0, h / 3, (h * 2) / 3, h };
    for (int b = 0; b < 6; b++) {
        if (m & (1 << b)) {
            fill_rect(out, w, h, xs[b & 1], ys[b >> 1], xs[(b & 1) + 1], ys[(b >> 1) + 1], 255);
        }
    }
    return 1;
}

static int rasterize_wedge(int cp, uint8_t *out, int w, int h) {
    if (cp >= 0x1FB68 && cp <= 0x1FB6F) {
        int invert = (cp <= 0x1FB6B);
        int q = (cp - 0x1FB68) & 3;
        float fw = (float)w;
        float fh = (float)h;
        float inv_len = 1.0f / hypotf(fw, fh);
        for (int y = 0; y < h; y++) {
            float py = (float)y + 0.5f;
            for (int x = 0; x < w; x++) {
                float px = (float)x + 0.5f;
                float d1 = (fh * px - fw * py) * inv_len;
                float d2 = (fh * px + fw * py - fw * fh) * inv_len;
                float sd = 0.0f;
                if (q == 0) sd = fminf(-d1, -d2);
                else if (q == 1) sd = fminf(d1, -d2);
                else if (q == 2) sd = fminf(d1, d2);
                else sd = fminf(-d1, d2);
                if (invert) sd = -sd;
                put_cov(out, w, h, x, y, sd + 0.5f);
            }
        }
        return 1;
    }

    static const uint8_t cuts[11][4] = {
        { 0, 4, 3, 6 }, { 0, 4, 6, 6 }, { 0, 2, 3, 6 }, { 0, 2, 6, 6 }, { 0, 0, 3, 6 },
        { 0, 2, 3, 0 }, { 0, 2, 6, 0 }, { 0, 4, 3, 0 }, { 0, 4, 6, 0 }, { 0, 6, 3, 0 },
        { 0, 4, 6, 2 },
    };
    int idx = cp - 0x1FB3C;
    int invert = (idx >= 22);
    int sub = idx % 22;
    int mirror = (sub >= 11);
    int base = sub % 11;
    float x0 = (float)(mirror ? (6 - cuts[base][0]) : cuts[base][0]) * ((float)w / 6.0f);
    float y0 = (float)cuts[base][1] * ((float)h / 6.0f);
    float x1 = (float)(mirror ? (6 - cuts[base][2]) : cuts[base][2]) * ((float)w / 6.0f);
    float y1 = (float)cuts[base][3] * ((float)h / 6.0f);
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = hypotf(dx, dy);
    if (len <= 1e-6f) return 0;
    float sign = (dx < 0.0f) ? -1.0f : 1.0f;
    if (invert) sign = -sign;

    for (int y = 0; y < h; y++) {
        float py = (float)y + 0.5f;
        for (int x = 0; x < w; x++) {
            float px = (float)x + 0.5f;
            float s = (dx * (py - y0) - dy * (px - x0)) / len;
            put_cov(out, w, h, x, y, s * sign + 0.5f);
        }
    }
    return 1;
}

static int rasterize_octant(int cp, uint8_t *out, int w, int h) {
    static const uint8_t skip[26] = {
        0x00, 0x01, 0x02, 0x03, 0x05, 0x0A, 0x0F, 0x14,
        0x28, 0x3F, 0x40, 0x50, 0x55, 0x5A, 0x5F, 0x80,
        0xA0, 0xA5, 0xAA, 0xAF, 0xC0, 0xF0, 0xF5, 0xFA,
        0xFC, 0xFF,
    };
    int m = cp - 0x1CD00;
    for (int i = 0; i < 26; i++) {
        if (m >= skip[i]) m++;
        else break;
    }
    int xs[3] = { 0, w / 2, w };
    int ys[5] = { 0, h / 4, h / 2, (h * 3) / 4, h };
    for (int b = 0; b < 8; b++) {
        if (m & (1 << b)) {
            fill_rect(out, w, h, xs[b & 1], ys[b >> 1], xs[(b & 1) + 1], ys[(b >> 1) + 1], 255);
        }
    }
    return 1;
}

static int rasterize_powerline(int cp, uint8_t *out, int w, int h) {
    float fw = (float)w;
    float fh = (float)h;
    float hw = (h >= 24) ? 1.0f : 0.6f;

    if (cp == 0xE0B0 || cp == 0xE0B2) {
        int left_dir = (cp == 0xE0B2);
        for (int y = 0; y < h; y++) {
            float py = (float)y + 0.5f;
            float edge = (1.0f - fabsf(py - fh * 0.5f) / (fh * 0.5f)) * fw;
            for (int x = 0; x < w; x++) {
                float px = left_dir ? (fw - ((float)x + 0.5f)) : ((float)x + 0.5f);
                put_cov(out, w, h, x, y, edge - px + 0.5f);
            }
        }
        return 1;
    }
    if (cp == 0xE0B1 || cp == 0xE0B3) {
        float x0 = (cp == 0xE0B1) ? 0.0f : fw;
        float x1 = (cp == 0xE0B1) ? fw : 0.0f;
        draw_aa_seg(out, w, h, x0, 0.0f, x1, fh * 0.5f, hw);
        draw_aa_seg(out, w, h, x1, fh * 0.5f, x0, fh, hw);
        return 1;
    }
    if (cp == 0xE0B4 || cp == 0xE0B6 || cp == 0xE0D6 || cp == 0xE0D7) {
        int right_cap = (cp == 0xE0B4 || cp == 0xE0D7);
        int invert = (cp == 0xE0D6 || cp == 0xE0D7);
        float rx = fw;
        float ry = fh * 0.5f;
        float cx = right_cap ? 0.0f : fw;
        for (int y = 0; y < h; y++) {
            float dy = ((float)y + 0.5f - ry) / ry;
            for (int x = 0; x < w; x++) {
                float dx = ((float)x + 0.5f - cx) / rx;
                float r = hypotf(dx, dy);
                float sd = (1.0f - r) * fminf(rx, ry);
                if (invert) sd = -sd;
                put_cov(out, w, h, x, y, sd + 0.5f);
            }
        }
        return 1;
    }
    if (cp == 0xE0B5 || cp == 0xE0B7) {
        float rx = fw;
        float ry = fh * 0.5f;
        float cx = (cp == 0xE0B5) ? 0.0f : fw;
        for (int y = 0; y < h; y++) {
            float dy = ((float)y + 0.5f - ry) / ry;
            for (int x = 0; x < w; x++) {
                float dx = ((float)x + 0.5f - cx) / rx;
                float d = fabsf(hypotf(dx, dy) - 1.0f) * fminf(rx, ry);
                put_cov(out, w, h, x, y, hw + 0.5f - d);
            }
        }
        return 1;
    }
    if (cp == 0xE0B8 || cp == 0xE0BA || cp == 0xE0BC || cp == 0xE0BE) {
        float inv_len = 1.0f / hypotf(fw, fh);
        for (int y = 0; y < h; y++) {
            float py = (float)y + 0.5f;
            for (int x = 0; x < w; x++) {
                float px = (float)x + 0.5f;
                float sd = 0.0f;
                if (cp == 0xE0B8) sd = (fw * py - fh * px) * inv_len;
                else if (cp == 0xE0BA) sd = (fh * px + fw * py - fw * fh) * inv_len;
                else if (cp == 0xE0BC) sd = (fw * fh - fh * px - fw * py) * inv_len;
                else sd = (fh * px - fw * py) * inv_len;
                put_cov(out, w, h, x, y, sd + 0.5f);
            }
        }
        return 1;
    }
    if (cp == 0xE0B9 || cp == 0xE0BB || cp == 0xE0BD || cp == 0xE0BF) {
        if (cp == 0xE0B9 || cp == 0xE0BF) draw_aa_seg(out, w, h, 0.0f, 0.0f, fw, fh, hw);
        else draw_aa_seg(out, w, h, 0.0f, fh, fw, 0.0f, hw);
        return 1;
    }
    if (cp >= 0xE0C0 && cp <= 0xE0C3) {
        int left_dir = (cp == 0xE0C2 || cp == 0xE0C3);
        int outline = (cp == 0xE0C1 || cp == 0xE0C3);
        for (int y = 0; y < h; y++) {
            float t = ((float)y + 0.5f) / fh;
            float env = sinf(t * TERM_PI);
            float lobe = 0.5f + 0.5f * sinf(t * 3.0f * TERM_PI - 0.5f);
            float edge = fw * (0.25f + 0.72f * env * (0.45f + 0.55f * lobe));
            for (int x = 0; x < w; x++) {
                float px = left_dir ? (fw - ((float)x + 0.5f)) : ((float)x + 0.5f);
                float cov = outline ? (hw + 0.5f - fabsf(px - edge)) : (edge - px + 0.5f);
                put_cov(out, w, h, x, y, cov);
            }
        }
        return 1;
    }
    if (cp >= 0xE0C4 && cp <= 0xE0C7) {
        int left_dir = (cp == 0xE0C5 || cp == 0xE0C7);
        int cols = (cp >= 0xE0C6) ? 3 : 4;
        int rows = (cp >= 0xE0C6) ? 6 : 8;
        for (int ry = 0; ry < rows; ry++) {
            int y0 = (ry * h) / rows;
            int y1 = ((ry + 1) * h) / rows;
            for (int rx = 0; rx < cols; rx++) {
                int cx = left_dir ? (cols - 1 - rx) : rx;
                int keep = (cx == 0) || (cx == 1 && ((ry & 1) == 0)) || (cx == 2 && ((ry % 3) == 1));
                if (keep) {
                    int x0 = (rx * w) / cols;
                    int x1 = ((rx + 1) * w) / cols;
                    fill_rect(out, w, h, x0, y0, x1, y1, 255);
                }
            }
        }
        return 1;
    }
    if (cp == 0xE0D2 || cp == 0xE0D4) {
        int left_dir = (cp == 0xE0D4);
        for (int y = 0; y < h; y++) {
            float t = ((float)y + 0.5f) / fh;
            float edge = fw * (0.55f + 0.45f * t);
            for (int x = 0; x < w; x++) {
                float px = left_dir ? (fw - ((float)x + 0.5f)) : ((float)x + 0.5f);
                put_cov(out, w, h, x, y, edge - px + 0.5f);
            }
        }
        return 1;
    }
    return 0;
}

static int rasterize_progress(int cp, uint8_t *out, int w, int h) {
    if (cp >= 0xEE00 && cp <= 0xEE05) {
        int py = h / 6;
        if (py < 1) py = 1;
        int bt = h / 12;
        if (bt < 1) bt = 1;
        int gap = bt;
        int filled = (cp >= 0xEE03);
        int part = (cp - 0xEE00) % 3;
        fill_rect(out, w, h, 0, py, w, py + bt, 255);
        fill_rect(out, w, h, 0, h - py - bt, w, h - py, 255);
        if (part == 0) fill_rect(out, w, h, 0, py, bt, h - py, 255);
        if (part == 2) fill_rect(out, w, h, w - bt, py, w, h - py, 255);
        if (filled) {
            int ix0 = (part == 0) ? (bt + gap) : 0;
            int ix1 = (part == 2) ? (w - bt - gap) : w;
            int iy0 = py + bt + gap;
            int iy1 = h - py - bt - gap;
            if (iy1 <= iy0) { iy0 = py + bt; iy1 = h - py - bt; }
            fill_rect(out, w, h, ix0, iy0, ix1, iy1, 255);
        }
        return 1;
    }
    if (cp >= 0xEE06 && cp <= 0xEE0B) {
        float cx = (float)w * 0.5f;
        float cy = (float)h * 0.5f;
        float r = fminf(cx, cy) * 0.72f;
        float hw = fmaxf(0.8f, r * 0.22f);
        float a0 = (float)(cp - 0xEE06) * (TERM_PI / 3.0f);
        float sweep = (2.0f * TERM_PI) / 3.0f;
        for (int y = 0; y < h; y++) {
            float dy = (float)y + 0.5f - cy;
            for (int x = 0; x < w; x++) {
                float dx = (float)x + 0.5f - cx;
                float dist = fabsf(hypotf(dx, dy) - r);
                if (dist > hw + 1.0f) continue;
                float ang = atan2f(dy, dx) - a0;
                while (ang < 0.0f) ang += 2.0f * TERM_PI;
                while (ang >= 2.0f * TERM_PI) ang -= 2.0f * TERM_PI;
                if (ang <= sweep) {
                    put_cov(out, w, h, x, y, hw + 0.5f - dist);
                }
            }
        }
        return 1;
    }
    return 0;
}

int term_sprite_has(int cp) {
    if (cp >= 0x2500 && cp <= 0x259F) return 1;
    if (cp >= 0x2800 && cp <= 0x28FF) return 1;
    if (cp >= 0x1FB00 && cp <= 0x1FB6F) return 1;
    if (cp >= 0x1CD00 && cp <= 0x1CDE5) return 1;
    if (cp >= 0xEE00 && cp <= 0xEE0B) return 1;
    if (cp >= 0xE0B0 && cp <= 0xE0C7) return 1;
    if (cp == 0xE0D2 || cp == 0xE0D4 || cp == 0xE0D6 || cp == 0xE0D7) return 1;
    return 0;
}

int term_sprite_rasterize_u8(int cp, uint8_t *out, int w, int h) {
    if (!out || w < 1 || h < 1 || !term_sprite_has(cp)) return 0;
    memset(out, 0, (size_t)w * (size_t)h);
    if (cp >= 0x2500 && cp <= 0x257F) return rasterize_box_drawing(cp, out, w, h);
    if (cp >= 0x2580 && cp <= 0x259F) return rasterize_blocks(cp, out, w, h);
    if (cp >= 0x2800 && cp <= 0x28FF) return rasterize_braille(cp, out, w, h);
    if (cp >= 0x1FB00 && cp <= 0x1FB3B) return rasterize_sextant(cp, out, w, h);
    if (cp >= 0x1FB3C && cp <= 0x1FB6F) return rasterize_wedge(cp, out, w, h);
    if (cp >= 0x1CD00 && cp <= 0x1CDE5) return rasterize_octant(cp, out, w, h);
    if (cp >= 0xEE00 && cp <= 0xEE0B) return rasterize_progress(cp, out, w, h);
    return rasterize_powerline(cp, out, w, h);
}
