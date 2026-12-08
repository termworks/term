#ifndef TERM_GPU_INTERNAL_H
#define TERM_GPU_INTERNAL_H

#include "internal.h"

#include <stddef.h>
#include <stdint.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <gbm.h>

#define ATLAS_SIZE 2048
#define COLOR_ATLAS_SIZE 1024
#define GLYPH_CAP 8192
#define GLYPH_MASK (GLYPH_CAP - 1)
#define GPU_KITTY_TEX_CAP 256
#define GPU_SIZED_TEX_CAP 64
#define GPU_MAX_CUSTOM_SHADERS 8

#define FLAG_BOLD 1
#define FLAG_DIM 2
#define FLAG_ITALIC 4
#define FLAG_UNDERLINE 8
#define FLAG_INVERSE 16
#define FLAG_STRIKE 32
#define FLAG_CURLY_UL 64
#define FLAG_SELECTED 128
#define FLAG_WIDE_LEAD 256
#define FLAG_WIDE_TAIL 512
#define FLAG_SEARCH_MATCH 1024
#define FLAG_SEARCH_CUR 2048
#define FLAG_DOUBLE_UL 4096
#define FLAG_DOTTED_UL 8192
#define FLAG_DASHED_UL 16384
#define FLAG_BLINK 32768
#define FLAG_CONCEAL 65536
#define FLAG_OVERLINE 131072
#define FLAG_WIDE_SPACER 262144
#define FLAG_MARK1 16777216
#define FLAG_MARK2 33554432
#define FLAG_MARK3 67108864

struct egl_api {
    void *lib;
    __eglMustCastToProperFunctionPointerType (*get_proc)(const char *);
    EGLDisplay (*get_display)(EGLNativeDisplayType);
    EGLDisplay (*get_platform_display)(EGLenum, void *, const EGLint *);
    EGLBoolean (*initialize)(EGLDisplay, EGLint *, EGLint *);
    EGLBoolean (*terminate)(EGLDisplay);
    EGLBoolean (*bind_api)(EGLenum);
    EGLBoolean (*choose_config)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *);
    EGLContext (*create_context)(EGLDisplay, EGLConfig, EGLContext, const EGLint *);
    EGLBoolean (*destroy_context)(EGLDisplay, EGLContext);
    EGLSurface (*create_window_surface)(EGLDisplay, EGLConfig, EGLNativeWindowType, const EGLint *);
    EGLBoolean (*destroy_surface)(EGLDisplay, EGLSurface);
    EGLBoolean (*make_current)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
    EGLBoolean (*swap_buffers)(EGLDisplay, EGLSurface);
    EGLImageKHR (*create_image)(EGLDisplay, EGLContext, EGLenum, EGLClientBuffer, const EGLint *);
    EGLBoolean (*destroy_image)(EGLDisplay, EGLImageKHR);
};

struct gl_api {
    void *lib;
    GLuint (*create_shader)(GLenum);
    void (*shader_source)(GLuint, GLsizei, const GLchar *const *, const GLint *);
    void (*compile_shader)(GLuint);
    void (*get_shaderiv)(GLuint, GLenum, GLint *);
    void (*get_shader_info_log)(GLuint, GLsizei, GLsizei *, GLchar *);
    GLuint (*create_program)(void);
    void (*attach_shader)(GLuint, GLuint);
    void (*link_program)(GLuint);
    void (*get_programiv)(GLuint, GLenum, GLint *);
    void (*get_program_info_log)(GLuint, GLsizei, GLsizei *, GLchar *);
    void (*delete_shader)(GLuint);
    void (*delete_program)(GLuint);
    void (*use_program)(GLuint);
    GLint (*get_uniform_loc)(GLuint, const GLchar *);
    void (*uniform1i)(GLint, GLint);
    void (*uniform1f)(GLint, GLfloat);
    void (*uniform2f)(GLint, GLfloat, GLfloat);
    void (*uniform2fv)(GLint, GLsizei, const GLfloat *);
    void (*uniform3f)(GLint, GLfloat, GLfloat, GLfloat);
    void (*uniform3fv)(GLint, GLsizei, const GLfloat *);
    void (*uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
    void (*uniform4fv)(GLint, GLsizei, const GLfloat *);
    void (*gen_vaos)(GLsizei, GLuint *);
    void (*bind_vertex_array)(GLuint);
    void (*delete_vaos)(GLsizei, const GLuint *);
    void (*gen_buffers)(GLsizei, GLuint *);
    void (*bind_buffer)(GLenum, GLuint);
    void (*buffer_data)(GLenum, GLsizeiptr, const void *, GLenum);
    void (*buffer_sub_data)(GLenum, GLintptr, GLsizeiptr, const void *);
    void (*delete_buffers)(GLsizei, const GLuint *);
    void (*enable_attrib)(GLuint);
    void (*attrib_ipointer)(GLuint, GLint, GLenum, GLsizei, const void *);
    void (*attrib_divisor)(GLuint, GLuint);
    void (*gen_textures)(GLsizei, GLuint *);
    void (*bind_texture)(GLenum, GLuint);
    void (*tex_parami)(GLenum, GLenum, GLint);
    void (*tex_image2d)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
    void (*tex_sub_image2d)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
    void (*pixel_storei)(GLenum, GLint);
    void (*active_texture)(GLenum);
    void (*delete_textures)(GLsizei, const GLuint *);
    void (*gen_framebuffers)(GLsizei, GLuint *);
    void (*bind_framebuffer)(GLenum, GLuint);
    void (*fb_tex2d)(GLenum, GLenum, GLenum, GLuint, GLint);
    GLenum (*check_fb_status)(GLenum);
    void (*blit_framebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
    void (*delete_framebuffers)(GLsizei, const GLuint *);
    void (*viewport)(GLint, GLint, GLsizei, GLsizei);
    void (*scissor)(GLint, GLint, GLsizei, GLsizei);
    void (*clear_color)(GLfloat, GLfloat, GLfloat, GLfloat);
    void (*clear)(GLbitfield);
    void (*enable)(GLenum);
    void (*disable)(GLenum);
    void (*blend_func)(GLenum, GLenum);
    void (*draw_arrays)(GLenum, GLint, GLsizei);
    void (*draw_arrays_instanced)(GLenum, GLint, GLsizei, GLsizei);
    void (*finish)(void);
    void (*egl_image_target_tex2d)(GLenum, GLeglImageOES);
};

struct gbm_api {
    void *lib;
    struct gbm_device *(*create_device)(int);
    void (*device_destroy)(struct gbm_device *);
    struct gbm_bo *(*bo_create)(struct gbm_device *, uint32_t, uint32_t, uint32_t, uint32_t);
    void (*bo_destroy)(struct gbm_bo *);
    int (*bo_get_fd)(struct gbm_bo *);
    uint32_t (*bo_get_stride)(struct gbm_bo *);
    uint64_t (*bo_get_modifier)(struct gbm_bo *);
    union gbm_bo_handle (*bo_get_handle)(struct gbm_bo *);
    struct gbm_surface *(*surface_create)(struct gbm_device *, uint32_t, uint32_t, uint32_t, uint32_t);
    void (*surface_destroy)(struct gbm_surface *);
    struct gbm_bo *(*surface_lock_front)(struct gbm_surface *);
    void (*surface_release)(struct gbm_surface *, struct gbm_bo *);
    void *(*bo_get_user_data)(struct gbm_bo *);
    void (*bo_set_user_data)(struct gbm_bo *, void *, void (*)(struct gbm_bo *, void *));
};

struct gpu_dmabuf_slot {
    struct gbm_bo *bo;
    int dmabuf_fd;
    uint32_t format;
    uint32_t stride;
    uint64_t modifier;
    EGLImageKHR image;
    GLuint tex;
    GLuint fbo;
};

struct gpu_cell_inst {
    uint32_t col_row;
    uint32_t atlas_xy;
    uint32_t fg_rgb;
    uint32_t bg_rgb;
    uint32_t flags;
    uint32_t ul_rgb;
    uint32_t has_glyph;
    uint32_t pad;
};

struct glyph_entry {
    uint64_t key;
    uint16_t ax;
    uint16_t ay;
    uint8_t used;
    uint8_t kind;
};

struct kms_bo_fb {
    struct term_kms *kms;
    uint32_t fb_id;
};

struct gpu_kitty_tex {
    int storage_id;
    int frame_idx;
    int w;
    int h;
    uint64_t generation;
    uint64_t last_use;
    GLuint tex;
};

struct gpu_sized_tex {
    uint64_t key;
    int w;
    int h;
    uint64_t last_use;
    GLuint tex;
    int used;
};

struct gpu_custom_shader {
    GLuint prog;
    GLint u_res;
    GLint u_time;
    GLint u_time_delta;
    GLint u_frame;
    GLint u_channel0;
    GLint u_cur_cursor;
    GLint u_prev_cursor;
    GLint u_cur_cursor_color;
    GLint u_prev_cursor_color;
    GLint u_time_cursor_change;
    GLint u_focus;
    GLint u_palette;
    GLint u_bg_color;
};

struct term_gpu {
    struct egl_api egl;
    struct gl_api gl;
    struct gbm_api gbm;

    int is_kms;
    int render_fd;
    struct gbm_device *gbm_dev;
    struct gbm_surface *gbm_surf;
    struct gbm_bo *kms_front_bo;
    EGLDisplay dpy;
    EGLConfig cfg;
    EGLContext ctx;
    EGLSurface surf;

    int width;
    int height;
    struct gpu_dmabuf_slot slots[2];

    int cols;
    int rows;
    int cell_w;
    int cell_h;
    int pad;
    int def_bg_rgb;
    float bg_alpha;
    int min_contrast_x10;
    int faint_pct;
    int gamma_x100;
    int disable_ligatures;
    int pad_balance;
    int pad_extend;
    int cur_col;
    int cur_row;
    int sel_bg_rgb;
    int sel_fg_rgb;

    /* Slice 7 visual options, markers, transparent bg, and palette16. */
    int inactive_text_alpha_pct;
    int focused;
    int cursor_opacity_pct;
    int cursor_invert_fg_bg;
    int cursor_text_rgb;
    int mark_rgb[3];
    int trans_bg[7];
    float palette16[48];

    /* Slice 7 Shadertoy post-processing pipeline. */
    GLuint fbo_scene;
    GLuint tex_scene;
    GLuint fbo_post[2];
    GLuint tex_post[2];
    int fbo_w;
    int fbo_h;
    struct gpu_custom_shader shaders[GPU_MAX_CUSTOM_SHADERS];
    int shader_count;
    int shader_anim_mode;
    char *shader_paths_cache;
    int64_t shader_start_ns;
    int64_t shader_last_ns;
    int shader_frame;
    float shader_cur_cursor[4];
    float shader_prev_cursor[4];
    float shader_cur_color[4];
    float shader_prev_color[4];
    float shader_time_cursor_change;
    int shader_cursor_inited;
    int active_slot;

    /* Slice 7 built-in GPU cursor trail. */
    GLuint trail_prog;
    GLint u_trail_pts;
    GLint u_trail_fb;
    GLint u_trail_flip;
    GLint u_trail_color;
    int trail_ms;
    int trail_decay_fast_ms;
    int trail_decay_slow_ms;
    int trail_start_threshold;
    int trail_active;
    int trail_inited;
    int trail_prev_col;
    int trail_prev_row;
    int64_t trail_last_move_ns;
    int64_t trail_last_step_ns;
    float trail_x[4];
    float trail_y[4];

    /* Slice 7 background image wallpaper pass. */
    GLuint bg_prog;
    GLint u_bg_fb;
    GLint u_bg_img_size;
    GLint u_bg_layout;
    GLint u_bg_flip;
    GLint u_bg_tex;
    GLint u_bg_def_bg;
    GLint u_bg_opts;
    GLuint bg_tex;
    int bg_img_w;
    int bg_img_h;
    int bg_layout;
    int bg_opacity_pct;
    int bg_tint_pct;
    char *bg_img_path;

    /* Slice 7 alpha-blended solid rect pass. */
    GLuint blend_rect_prog;
    GLint u_br_rect;
    GLint u_br_fb;
    GLint u_br_flip;
    GLint u_br_color;

    GLuint cell_prog;
    GLuint cell_vao;
    GLuint cell_vbo;
    size_t cell_vbo_cap;
    struct gpu_cell_inst *row_scratch;
    size_t row_scratch_cap;

    GLint u_fb_size;
    GLint u_cell_size;
    GLint u_pad_origin;
    GLint u_grid_size;
    GLint u_render_opts;
    GLint u_flip_y;
    GLint u_cursor;
    GLint u_cursor_rgb;
    GLint u_default_bg;
    GLint u_sel_bg;
    GLint u_sel_fg;
    GLint u_mark_bg;
    GLint u_trans_bg;
    GLint u_visual_opts;
    GLint u_cursor_text;
    GLint u_atlas_tex;
    GLint u_color_atlas_tex;
    GLint u_pass;

    GLuint img_prog;
    GLuint img_vao;
    GLuint img_tex;
    GLint u_img_rect;
    GLint u_img_uv;
    GLint u_img_fb;
    GLint u_img_flip;
    GLint u_img_tex;

    struct gpu_kitty_tex kitty_tex[GPU_KITTY_TEX_CAP];
    uint64_t kitty_use_clock;
    struct gpu_sized_tex sized_tex[GPU_SIZED_TEX_CAP];
    uint64_t sized_use_clock;

    GLuint atlas_tex;
    int atlas_x;
    int atlas_y;
    int atlas_row_h;
    GLuint color_atlas_tex;
    int color_atlas_x;
    int color_atlas_y;
    int color_atlas_row_h;
    struct glyph_entry glyph_tab[GLYPH_CAP];
    uint8_t *glyph_tmp;
    size_t glyph_tmp_cap;
    uint8_t *glyph_rgba_tmp;
    size_t glyph_rgba_tmp_cap;
    uint32_t *shape_cps;
    uint32_t *shape_gids;
    struct term_shaped_glyph *shape_out;
    size_t shape_cap;
};

GLuint gpu_compile_shader(struct gl_api *gl, GLenum type, const char *src, const char *label);
GLuint gpu_build_program(struct gl_api *gl, const char *vs_src, const char *fs_src, const char *label);
float gpu_effective_flip_y(const struct term_gpu *g);
void gpu_shaders_init_defaults(struct term_gpu *g);
int gpu_shaders_init_gl(struct term_gpu *g);
void gpu_shaders_free(struct term_gpu *g);
void gpu_shaders_on_resize(struct term_gpu *g);
int gpu_begin_scene_target(struct term_gpu *g, int slot);
void gpu_draw_bg_image(struct term_gpu *g);
void gpu_update_cursor_and_trail(
    struct term_gpu *g,
    int cur_col,
    int cur_row,
    int cur_rgb,
    int cur_mode,
    int pad_x,
    int pad_y,
    int draw_trail
);
void gpu_finish_post_shaders(struct term_gpu *g, int slot);

#endif
