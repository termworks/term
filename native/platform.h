#ifndef TERM_PLATFORM_H
#define TERM_PLATFORM_H

struct term_font;
struct term_xkb;
struct term_kms;
struct term_gpu;

int term_font_open(const char *family, int px_size, struct term_font **out_font);
void term_font_close(struct term_font *font);
int term_font_set_size(struct term_font *font, int px_size);
int term_font_set_family(struct term_font *font, const char *family);
void term_font_set_features(struct term_font *font, const char *features);
void term_font_set_variations(struct term_font *font, const char *variations);
void term_font_set_symbol_map(struct term_font *font, const char *symbol_map, const char *narrow_symbols);
int term_font_set_adjust(struct term_font *font, int cw_delta, int ch_delta, int baseline_delta);
int term_font_cell_w(const struct term_font *font);
int term_font_cell_h(const struct term_font *font);
int term_font_rasterize(
    struct term_font *font,
    int codepoint,
    int style,
    long *out_alpha,
    unsigned long alpha_len
);

int term_xkb_open(struct term_xkb **out_xkb);
void term_xkb_close(struct term_xkb *xkb);
int term_xkb_load_keymap(struct term_xkb *xkb, const char *keymap_str);
int term_xkb_key_utf32(struct term_xkb *xkb, int evdev_code, int mods_mask);

int term_kms_open(int vt_num, struct term_kms **out_kms);
void term_kms_close(struct term_kms *kms);
int term_kms_width(const struct term_kms *kms);
int term_kms_height(const struct term_kms *kms);
int term_kms_dpi(const struct term_kms *kms);
int term_kms_active(const struct term_kms *kms);
int term_kms_fd(const struct term_kms *kms);
int term_kms_switch_vt(struct term_kms *kms, int vt_num);
int term_kms_poll_event(struct term_kms *kms, int timeout_ms);
int term_kms_event_a(const struct term_kms *kms);
int term_kms_event_b(const struct term_kms *kms);
void term_kms_clear(struct term_kms *kms, int xrgb);
void term_kms_fill_rect(struct term_kms *kms, int x, int y, int w, int h, int xrgb);
void term_kms_write_pixel(struct term_kms *kms, int x, int y, int xrgb);
void term_kms_blit_alpha(
    struct term_kms *kms,
    int x,
    int y,
    int w,
    int h,
    const long *alpha,
    unsigned long alpha_len,
    int fg_rgb,
    int bg_rgb
);
int term_kms_present(struct term_kms *kms);

int term_gpu_open_dmabuf(int width, int height, struct term_gpu **out_gpu);
int term_gpu_open_kms(struct term_kms *kms, struct term_gpu **out_gpu);
void term_gpu_close(struct term_gpu *gpu);
int term_gpu_resize(struct term_gpu *gpu, int width, int height);
int term_gpu_dmabuf_fd(const struct term_gpu *gpu, int slot);
int term_gpu_send_dmabuf(const struct term_gpu *gpu, int slot, const char *abstract_name);
int term_gpu_dmabuf_stride(const struct term_gpu *gpu, int slot);
int term_gpu_dmabuf_mod_hi(const struct term_gpu *gpu, int slot);
int term_gpu_dmabuf_mod_lo(const struct term_gpu *gpu, int slot);
int term_gpu_dmabuf_format(const struct term_gpu *gpu, int slot);
void term_gpu_set_grid(struct term_gpu *gpu, int cols, int rows, int cell_w, int cell_h, int pad);
void term_gpu_set_typography(
    struct term_gpu *gpu,
    int min_contrast_x10,
    int faint_pct,
    int gamma_x100,
    int disable_ligatures,
    int pad_balance,
    int pad_extend
);
void term_gpu_set_cursor_pos(struct term_gpu *gpu, int cur_col, int cur_row);
void term_gpu_clear_atlas(struct term_gpu *gpu);
void term_gpu_upload_row(
    struct term_gpu *gpu,
    struct term_font *font,
    int row,
    const long *row_data,
    unsigned long row_data_len
);
void term_gpu_begin_frame(struct term_gpu *gpu, int slot, int bg_rgb, int opacity);
void term_gpu_draw_cells(struct term_gpu *gpu, int cur_col, int cur_row, int cur_rgb, int cur_mode);
void term_gpu_draw_rect(struct term_gpu *gpu, int x, int y, int w, int h, int rgb, int alpha_255);
void term_gpu_draw_image(
    struct term_gpu *gpu,
    int x,
    int y,
    int w,
    int h,
    const long *rgba,
    unsigned long rgba_len
);
int term_gpu_end_frame(struct term_gpu *gpu, int slot);
int term_gpu_present_kms(struct term_gpu *gpu, struct term_kms *kms);

int term_pam_auth(const char *user, const char *password);

#endif
