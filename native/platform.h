#ifndef TERM_PLATFORM_H
#define TERM_PLATFORM_H

struct term_font;
struct term_xkb;
struct term_kms;
struct term_gpu;
struct term_media;
struct term_dbus;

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
int term_font_list_families(long *out_buf, unsigned long buf_len);
int term_font_debug_face(
    struct term_font *font,
    int codepoint,
    long *out_buf,
    unsigned long buf_len
);
int term_tty_raw_mode(int fd, int enable);

int term_xkb_open(struct term_xkb **out_xkb);
void term_xkb_close(struct term_xkb *xkb);
int term_xkb_load_keymap(struct term_xkb *xkb, const char *keymap_str);
void term_xkb_set_group(struct term_xkb *xkb, int group);
int term_xkb_key_utf32(struct term_xkb *xkb, int evdev_code, int mods_mask);
int term_xkb_key_feed(struct term_xkb *xkb, int evdev_code, int mods_mask);
int term_xkb_key_level(struct term_xkb *xkb, int evdev_code, int level);
int term_xkb_key_sym(struct term_xkb *xkb, int evdev_code, int mods_mask);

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
void term_gpu_set_sel_colors(struct term_gpu *gpu, int sel_bg_rgb, int sel_fg_rgb);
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
void term_gpu_draw_cells_pass(
    struct term_gpu *gpu,
    int cur_col,
    int cur_row,
    int cur_rgb,
    int cur_mode,
    int pass
);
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
void term_gpu_draw_kitty(
    struct term_gpu *gpu,
    const struct term_media *media,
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
);
void term_gpu_kitty_evict(struct term_gpu *gpu, int storage_id);
void term_gpu_kitty_clear(struct term_gpu *gpu);
void term_gpu_draw_sized_text(
    struct term_gpu *gpu,
    struct term_font *font,
    int dst_x,
    int dst_y,
    int box_w,
    int box_h,
    int scale,
    int frac_n,
    int frac_d,
    int valign,
    int halign,
    int fg_rgb,
    int flags,
    const char *utf8_text
);
int term_gpu_end_frame(struct term_gpu *gpu, int slot);
int term_gpu_present_kms(struct term_gpu *gpu, struct term_kms *kms);
void term_gpu_set_visual_opts(
    struct term_gpu *gpu,
    int inactive_text_alpha_pct,
    int focused,
    int cursor_opacity_pct,
    int cursor_invert_fg_bg,
    int cursor_text_rgb
);
void term_gpu_set_marker_colors(struct term_gpu *gpu, int m1_rgb, int m2_rgb, int m3_rgb);
void term_gpu_set_trans_bg(
    struct term_gpu *gpu,
    int c0,
    int c1,
    int c2,
    int c3,
    int c4,
    int c5,
    int c6
);
void term_gpu_set_palette16(
    struct term_gpu *gpu,
    const long *pal16,
    unsigned long pal16_len
);
void term_gpu_set_cursor_trail(
    struct term_gpu *gpu,
    int trail_ms,
    int decay_fast_ms,
    int decay_slow_ms,
    int start_threshold
);
int term_gpu_set_shaders(struct term_gpu *gpu, const char *paths_nl, int anim_mode);
int term_gpu_set_bg_image(
    struct term_gpu *gpu,
    const char *path,
    int layout,
    int opacity_pct,
    int tint_pct
);
int term_gpu_has_bg_image(const struct term_gpu *gpu);
int term_gpu_needs_anim(const struct term_gpu *gpu);
void term_gpu_draw_rect_blend(
    struct term_gpu *gpu,
    int x,
    int y,
    int w,
    int h,
    int rgb,
    int alpha_255
);

int term_media_open(struct term_media **out_media);
void term_media_close(struct term_media *media);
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
);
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
);
void term_media_delete_image(struct term_media *media, int storage_id);
void term_media_delete_frames(struct term_media *media, int storage_id);
void term_media_clear(struct term_media *media);
void term_media_unlink_temp(const char *path);
int term_media_zlib_begin(struct term_media *media, const long *src, unsigned long src_len);
int term_media_zlib_read(struct term_media *media, int offset, long *dst, unsigned long dst_len);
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
);

int term_pam_auth(const char *user, const char *password);

int term_dbus_open(struct term_dbus **out_dbus);
void term_dbus_close(struct term_dbus *dbus);
int term_dbus_send_fd(const struct term_dbus *dbus, const char *abstract_name);
int term_dbus_poll(struct term_dbus *dbus);
int term_dbus_color_scheme(const struct term_dbus *dbus);
int term_dbus_notify(
    struct term_dbus *dbus,
    const char *id_str,
    const char *title,
    const char *body,
    int urgency,
    const char *icon_name,
    int timeout_ms
);
int term_dbus_close_notify(struct term_dbus *dbus, const char *id_str);

#endif
