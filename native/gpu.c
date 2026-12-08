#define _GNU_SOURCE
#include "internal.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <gbm.h>

#ifndef TERM_LIB_EGL
#define TERM_LIB_EGL ""
#endif
#ifndef TERM_LIB_GLES
#define TERM_LIB_GLES ""
#endif
#ifndef TERM_LIB_GBM
#define TERM_LIB_GBM ""
#endif

#ifndef DRM_FORMAT_XRGB8888
#define DRM_FORMAT_XRGB8888 0x34325258u
#endif
#ifndef DRM_FORMAT_MOD_INVALID
#define DRM_FORMAT_MOD_INVALID 0x00ffffffffffffffULL
#endif
#ifndef EGL_PLATFORM_GBM_KHR
#define EGL_PLATFORM_GBM_KHR 0x31D7
#endif

#define ATLAS_SIZE 2048
#define COLOR_ATLAS_SIZE 1024
#define GLYPH_CAP 8192
#define GLYPH_MASK (GLYPH_CAP - 1)
#define GPU_KITTY_TEX_CAP 256
#define GPU_SIZED_TEX_CAP 64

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
    GLuint (*create_program)(void);
    void (*attach_shader)(GLuint, GLuint);
    void (*link_program)(GLuint);
    void (*get_programiv)(GLuint, GLenum, GLint *);
    void (*delete_shader)(GLuint);
    void (*delete_program)(GLuint);
    void (*use_program)(GLuint);
    GLint (*get_uniform_loc)(GLuint, const GLchar *);
    void (*uniform1i)(GLint, GLint);
    void (*uniform1f)(GLint, GLfloat);
    void (*uniform2f)(GLint, GLfloat, GLfloat);
    void (*uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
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

static const char *CELL_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "layout(location=0) in uvec4 a_p0;\n"
    "layout(location=1) in uvec4 a_p1;\n"
    "uniform vec2 u_fb_size;\n"
    "uniform vec2 u_cell_size;\n"
    "uniform vec2 u_pad_origin;\n"
    "uniform vec2 u_grid_size;\n"
    "uniform vec4 u_render_opts;\n"
    "uniform float u_flip_y;\n"
    "uniform vec4 u_cursor;\n"
    "uniform vec4 u_cursor_rgb;\n"
    "uniform vec4 u_default_bg;\n"
    "uniform vec4 u_sel_bg;\n"
    "uniform vec4 u_sel_fg;\n"
    "out vec2 v_local;\n"
    "out vec2 v_atlas_origin;\n"
    "out vec2 v_cell_dim;\n"
    "out vec3 v_fg;\n"
    "out vec3 v_bg;\n"
    "out vec3 v_pad_bg;\n"
    "out vec3 v_ul;\n"
    "flat out float v_bg_alpha;\n"
    "flat out float v_pad_alpha;\n"
    "flat out uint v_flags;\n"
    "flat out uint v_has_glyph;\n"
    "flat out int v_cur_mode;\n"
    "flat out int v_is_def_bg;\n"
    "vec3 unpack_rgb(uint c) {\n"
    "  return vec3(float((c >> 16u) & 255u), float((c >> 8u) & 255u), float(c & 255u)) / 255.0;\n"
    "}\n"
    "float srgb_lin(float c) {\n"
    "  return (c <= 0.04045) ? (c / 12.92) : pow((c + 0.055) / 1.055, 2.4);\n"
    "}\n"
    "float rel_luma(vec3 rgb) {\n"
    "  return 0.2126 * srgb_lin(rgb.r) + 0.7152 * srgb_lin(rgb.g) + 0.0722 * srgb_lin(rgb.b);\n"
    "}\n"
    "float contrast_ratio(float l1, float l2) {\n"
    "  return (max(l1, l2) + 0.05) / (min(l1, l2) + 0.05);\n"
    "}\n"
    "vec3 enforce_contrast(vec3 fg, vec3 bg, float min_cr) {\n"
    "  if (min_cr <= 1.001 || all(lessThan(abs(fg - bg), vec3(0.004)))) return fg;\n"
    "  float lf = rel_luma(fg);\n"
    "  float lb = rel_luma(bg);\n"
    "  if (contrast_ratio(lf, lb) >= min_cr) return fg;\n"
    "  vec3 target = (contrast_ratio(1.0, lb) >= contrast_ratio(0.0, lb)) ? vec3(1.0) : vec3(0.0);\n"
    "  float lo = 0.0;\n"
    "  float hi = 1.0;\n"
    "  for (int i = 0; i < 8; i++) {\n"
    "    float mid = 0.5 * (lo + hi);\n"
    "    if (contrast_ratio(rel_luma(mix(fg, target, mid)), lb) >= min_cr) hi = mid;\n"
    "    else lo = mid;\n"
    "  }\n"
    "  return mix(fg, target, hi);\n"
    "}\n"
    "void main() {\n"
    "  uint flags = a_p1.x;\n"
    "  if ((flags & 512u) != 0u) {\n"
    "    gl_Position = vec4(2.0, 2.0, 0.0, 1.0);\n"
    "    return;\n"
    "  }\n"
    "  vec2 corner = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));\n"
    "  uint col = a_p0.x & 65535u;\n"
    "  uint row = (a_p0.x >> 16u) & 65535u;\n"
    "  float span = ((flags & 256u) != 0u) ? 2.0 : 1.0;\n"
    "  vec2 cdim = vec2(u_cell_size.x * span, u_cell_size.y);\n"
    "  vec2 cell_origin = u_pad_origin + vec2(float(col) * u_cell_size.x, float(row) * u_cell_size.y);\n"
    "  vec2 q0 = cell_origin;\n"
    "  vec2 q1 = cell_origin + cdim;\n"
    "  if (u_render_opts.w > 0.5) {\n"
    "    if (col == 0u) q0.x = 0.0;\n"
    "    if (float(col) + span >= u_grid_size.x - 0.5) q1.x = u_fb_size.x;\n"
    "    if (row == 0u) q0.y = 0.0;\n"
    "    if (float(row) + 1.0 >= u_grid_size.y - 0.5) q1.y = u_fb_size.y;\n"
    "  }\n"
    "  vec2 px = mix(q0, q1, corner);\n"
    "  float nx = (px.x / u_fb_size.x) * 2.0 - 1.0;\n"
    "  float ny = ((px.y / u_fb_size.y) * 2.0 - 1.0) * u_flip_y;\n"
    "  gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "  v_local = (px - cell_origin) / cdim;\n"
    "  v_cell_dim = cdim;\n"
    "  v_atlas_origin = vec2(float(a_p0.y & 65535u), float((a_p0.y >> 16u) & 65535u));\n"
    "  vec3 fg = unpack_rgb(a_p0.z);\n"
    "  vec3 bg = unpack_rgb(a_p0.w);\n"
    "  if ((flags & 16u) != 0u) { vec3 t = fg; fg = bg; bg = t; }\n"
    "  if ((flags & 128u) != 0u) { bg = u_sel_bg.rgb; if (u_sel_fg.a > 0.5) fg = u_sel_fg.rgb; }\n"
    "  if ((flags & 1024u) != 0u) { bg = vec3(0.38, 0.30, 0.11); fg = vec3(0.98, 0.94, 0.80); }\n"
    "  if ((flags & 2048u) != 0u) { bg = vec3(0.88, 0.58, 0.14); fg = vec3(0.06, 0.07, 0.10); }\n"
    "  if ((flags & 2u) != 0u) { fg = mix(bg, fg, u_render_opts.y); }\n"
    "  bool is_def_bg = all(lessThan(abs(bg - u_default_bg.rgb), vec3(0.004)));\n"
    "  float bg_a = is_def_bg ? u_default_bg.a : 1.0;\n"
    "  v_is_def_bg = is_def_bg ? 1 : 0;\n"
    "  v_pad_bg = bg;\n"
    "  v_pad_alpha = bg_a;\n"
    "  v_cur_mode = 0;\n"
    "  if (int(col) == int(u_cursor.x) && int(row) == int(u_cursor.y)) {\n"
    "    int cm = int(u_cursor.z);\n"
    "    if (cm == 1) { bg = u_cursor_rgb.rgb; fg = vec3(0.063, 0.078, 0.110); bg_a = 1.0; v_cur_mode = 1; }\n"
    "    else if (cm >= 2) { v_cur_mode = cm; }\n"
    "  }\n"
    "  fg = enforce_contrast(fg, bg, u_render_opts.x);\n"
    "  v_fg = fg;\n"
    "  v_bg = bg;\n"
    "  v_bg_alpha = bg_a;\n"
    "  v_ul = (a_p1.y == 0xFFFFFFFFu) ? fg : unpack_rgb(a_p1.y);\n"
    "  v_flags = flags;\n"
    "  v_has_glyph = a_p1.z;\n"
    "}\n";

static const char *CELL_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_local;\n"
    "in vec2 v_atlas_origin;\n"
    "in vec2 v_cell_dim;\n"
    "in vec3 v_fg;\n"
    "in vec3 v_bg;\n"
    "in vec3 v_pad_bg;\n"
    "in vec3 v_ul;\n"
    "flat in float v_bg_alpha;\n"
    "flat in float v_pad_alpha;\n"
    "flat in uint v_flags;\n"
    "flat in uint v_has_glyph;\n"
    "flat in int v_cur_mode;\n"
    "flat in int v_is_def_bg;\n"
    "uniform vec4 u_render_opts;\n"
    "uniform vec4 u_cursor;\n"
    "uniform vec4 u_cursor_rgb;\n"
    "uniform sampler2D u_atlas_tex;\n"
    "uniform sampler2D u_color_atlas_tex;\n"
    "uniform int u_pass;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "  bool in_cell = all(greaterThanEqual(v_local, vec2(0.0))) && all(lessThan(v_local, vec2(1.0)));\n"
    "  if (u_pass == 0) {\n"
    "    if (v_is_def_bg != 0) discard;\n"
    "    if (!in_cell) { o_color = vec4(v_pad_bg * v_pad_alpha, v_pad_alpha); return; }\n"
    "    o_color = vec4(v_pad_bg, 1.0);\n"
    "    return;\n"
    "  }\n"
    "  if (u_pass == 1) {\n"
    "    if (!in_cell) discard;\n"
    "    vec2 p = v_local * v_cell_dim;\n"
    "    vec3 fg_rgb = vec3(0.0);\n"
    "    float fg_a = 0.0;\n"
    "    if (v_cur_mode == 1) { fg_rgb = u_cursor_rgb.rgb; fg_a = 1.0; }\n"
    "    bool conceal = (v_flags & 65536u) != 0u;\n"
    "    bool hide_glyph = conceal || (((v_flags & 32768u) != 0u) && (u_cursor.w < 0.5));\n"
    "    if (v_has_glyph != 0u && !hide_glyph) {\n"
    "      ivec2 max_p = max(ivec2(v_cell_dim) - ivec2(1), ivec2(0));\n"
    "      ivec2 tc = ivec2(v_atlas_origin) + clamp(ivec2(floor(p)), ivec2(0), max_p);\n"
    "      if (v_has_glyph == 2u) {\n"
    "        vec4 ce = texelFetch(u_color_atlas_tex, tc, 0);\n"
    "        if ((v_flags & 2u) != 0u) { ce *= u_render_opts.y; }\n"
    "        if (v_cur_mode == 1) { fg_rgb = ce.rgb + fg_rgb * (1.0 - ce.a); fg_a = 1.0; }\n"
    "        else { fg_rgb = ce.rgb; fg_a = ce.a; }\n"
    "      } else {\n"
    "        float a = texelFetch(u_atlas_tex, tc, 0).r;\n"
    "        if (a > 0.0 && a < 1.0) {\n"
    "          float fg_l = dot(v_fg, vec3(0.299, 0.587, 0.114));\n"
    "          float bg_l = dot(v_bg, vec3(0.299, 0.587, 0.114));\n"
    "          if (fg_l > bg_l) a = pow(a, u_render_opts.z);\n"
    "        }\n"
    "        if (v_cur_mode == 1) { fg_rgb = mix(fg_rgb, v_fg, a); fg_a = 1.0; }\n"
    "        else { fg_rgb = v_fg * a; fg_a = a; }\n"
    "      }\n"
    "    }\n"
    "    if ((v_flags & 8u) != 0u && !conceal) {\n"
    "      if ((v_flags & 64u) != 0u) {\n"
    "        float wave = v_cell_dim.y - 2.0 + sin(p.x * 1.5707963) * 1.0;\n"
    "        if (abs(p.y - wave) < 0.85) { fg_rgb = v_ul; fg_a = 1.0; }\n"
    "      } else if ((v_flags & 4096u) != 0u) {\n"
    "        if ((p.y >= v_cell_dim.y - 1.0 && p.y < v_cell_dim.y) || (p.y >= v_cell_dim.y - 3.0 && p.y < v_cell_dim.y - 2.0)) {\n"
    "          fg_rgb = v_ul; fg_a = 1.0;\n"
    "        }\n"
    "      } else if ((v_flags & 8192u) != 0u) {\n"
    "        if (p.y >= v_cell_dim.y - 2.0 && p.y < v_cell_dim.y - 1.0 && mod(floor(p.x), 2.0) < 1.0) {\n"
    "          fg_rgb = v_ul; fg_a = 1.0;\n"
    "        }\n"
    "      } else if ((v_flags & 16384u) != 0u) {\n"
    "        if (p.y >= v_cell_dim.y - 2.0 && p.y < v_cell_dim.y - 1.0 && mod(floor(p.x), 5.0) < 3.0) {\n"
    "          fg_rgb = v_ul; fg_a = 1.0;\n"
    "        }\n"
    "      } else if (p.y >= v_cell_dim.y - 2.0 && p.y < v_cell_dim.y - 1.0) {\n"
    "        fg_rgb = v_ul; fg_a = 1.0;\n"
    "      }\n"
    "    }\n"
    "    if ((v_flags & 32u) != 0u && !conceal) {\n"
    "      float mid = floor(v_cell_dim.y * 0.5);\n"
    "      if (p.y >= mid && p.y < mid + 1.0) { fg_rgb = v_fg; fg_a = 1.0; }\n"
    "    }\n"
    "    if ((v_flags & 131072u) != 0u && !conceal) {\n"
    "      if (p.y < 1.0) { fg_rgb = v_fg; fg_a = 1.0; }\n"
    "    }\n"
    "    if (v_cur_mode == 2) {\n"
    "      if (p.x < 1.0 || p.x >= v_cell_dim.x - 1.0 || p.y < 1.0 || p.y >= v_cell_dim.y - 1.0) {\n"
    "        fg_rgb = u_cursor_rgb.rgb; fg_a = 1.0;\n"
    "      }\n"
    "    } else if (v_cur_mode == 3) {\n"
    "      if (p.y >= v_cell_dim.y - 2.0) { fg_rgb = u_cursor_rgb.rgb; fg_a = 1.0; }\n"
    "    } else if (v_cur_mode == 4) {\n"
    "      if (p.x < 2.0) { fg_rgb = u_cursor_rgb.rgb; fg_a = 1.0; }\n"
    "    }\n"
    "    if (fg_a <= 0.0) discard;\n"
    "    o_color = vec4(fg_rgb, fg_a);\n"
    "    return;\n"
    "  }\n"
    "  if (!in_cell) {\n"
    "    o_color = vec4(v_pad_bg * v_pad_alpha, v_pad_alpha);\n"
    "    return;\n"
    "  }\n"
    "  vec2 p = v_local * v_cell_dim;\n"
    "  float out_a = v_bg_alpha;\n"
    "  vec3 out_rgb = v_bg * v_bg_alpha;\n"
    "  bool conceal = (v_flags & 65536u) != 0u;\n"
    "  bool hide_glyph = conceal || (((v_flags & 32768u) != 0u) && (u_cursor.w < 0.5));\n"
    "  if (v_has_glyph != 0u && !hide_glyph) {\n"
    "    ivec2 max_p = max(ivec2(v_cell_dim) - ivec2(1), ivec2(0));\n"
    "    ivec2 tc = ivec2(v_atlas_origin) + clamp(ivec2(floor(p)), ivec2(0), max_p);\n"
    "    if (v_has_glyph == 2u) {\n"
    "      vec4 ce = texelFetch(u_color_atlas_tex, tc, 0);\n"
    "      if ((v_flags & 2u) != 0u) { ce *= u_render_opts.y; }\n"
    "      out_rgb = ce.rgb + out_rgb * (1.0 - ce.a);\n"
    "      out_a = ce.a + out_a * (1.0 - ce.a);\n"
    "    } else {\n"
    "      float a = texelFetch(u_atlas_tex, tc, 0).r;\n"
    "      if (a > 0.0 && a < 1.0) {\n"
    "        float fg_l = dot(v_fg, vec3(0.299, 0.587, 0.114));\n"
    "        float bg_l = dot(v_bg, vec3(0.299, 0.587, 0.114));\n"
    "        if (fg_l > bg_l) a = pow(a, u_render_opts.z);\n"
    "      }\n"
    "      out_a = mix(out_a, 1.0, a);\n"
    "      out_rgb = mix(out_rgb, v_fg, a);\n"
    "    }\n"
    "  }\n"
    "  if ((v_flags & 8u) != 0u && !conceal) {\n"
    "    if ((v_flags & 64u) != 0u) {\n"
    "      float wave = v_cell_dim.y - 2.0 + sin(p.x * 1.5707963) * 1.0;\n"
    "      if (abs(p.y - wave) < 0.85) { out_rgb = v_ul; out_a = 1.0; }\n"
    "    } else if ((v_flags & 4096u) != 0u) {\n"
    "      if ((p.y >= v_cell_dim.y - 1.0 && p.y < v_cell_dim.y) || (p.y >= v_cell_dim.y - 3.0 && p.y < v_cell_dim.y - 2.0)) {\n"
    "        out_rgb = v_ul; out_a = 1.0;\n"
    "      }\n"
    "    } else if ((v_flags & 8192u) != 0u) {\n"
    "      if (p.y >= v_cell_dim.y - 2.0 && p.y < v_cell_dim.y - 1.0 && mod(floor(p.x), 2.0) < 1.0) {\n"
    "        out_rgb = v_ul; out_a = 1.0;\n"
    "      }\n"
    "    } else if ((v_flags & 16384u) != 0u) {\n"
    "      if (p.y >= v_cell_dim.y - 2.0 && p.y < v_cell_dim.y - 1.0 && mod(floor(p.x), 5.0) < 3.0) {\n"
    "        out_rgb = v_ul; out_a = 1.0;\n"
    "      }\n"
    "    } else if (p.y >= v_cell_dim.y - 2.0 && p.y < v_cell_dim.y - 1.0) {\n"
    "      out_rgb = v_ul; out_a = 1.0;\n"
    "    }\n"
    "  }\n"
    "  if ((v_flags & 32u) != 0u && !conceal) {\n"
    "    float mid = floor(v_cell_dim.y * 0.5);\n"
    "    if (p.y >= mid && p.y < mid + 1.0) { out_rgb = v_fg; out_a = 1.0; }\n"
    "  }\n"
    "  if ((v_flags & 131072u) != 0u && !conceal) {\n"
    "    if (p.y < 1.0) { out_rgb = v_fg; out_a = 1.0; }\n"
    "  }\n"
    "  if (v_cur_mode == 2) {\n"
    "    if (p.x < 1.0 || p.x >= v_cell_dim.x - 1.0 || p.y < 1.0 || p.y >= v_cell_dim.y - 1.0) {\n"
    "      out_rgb = u_cursor_rgb.rgb; out_a = 1.0;\n"
    "    }\n"
    "  } else if (v_cur_mode == 3) {\n"
    "    if (p.y >= v_cell_dim.y - 2.0) { out_rgb = u_cursor_rgb.rgb; out_a = 1.0; }\n"
    "  } else if (v_cur_mode == 4) {\n"
    "    if (p.x < 2.0) { out_rgb = u_cursor_rgb.rgb; out_a = 1.0; }\n"
    "  }\n"
    "  o_color = vec4(out_rgb, out_a);\n"
    "}\n";

static const char *IMG_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform vec4 u_img_rect;\n"
    "uniform vec4 u_img_uv;\n"
    "uniform vec2 u_img_fb;\n"
    "uniform float u_img_flip;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "  vec2 c = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));\n"
    "  vec2 px = u_img_rect.xy + c * u_img_rect.zw;\n"
    "  float nx = (px.x / u_img_fb.x) * 2.0 - 1.0;\n"
    "  float ny = ((px.y / u_img_fb.y) * 2.0 - 1.0) * u_img_flip;\n"
    "  gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "  v_uv = u_img_uv.xy + c * u_img_uv.zw;\n"
    "}\n";

static const char *IMG_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_uv;\n"
    "uniform sampler2D u_img_tex;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "  vec4 c = texture(u_img_tex, v_uv);\n"
    "  o_color = vec4(c.rgb * c.a, c.a);\n"
    "}\n";

static int load_gpu_apis(struct term_gpu *g) {
    g->egl.lib = term_dlopen_or("libEGL.so.1", TERM_LIB_EGL);
    g->gl.lib = term_dlopen_or("libGLESv2.so.2", TERM_LIB_GLES);
    g->gbm.lib = term_dlopen_or("libgbm.so.1", TERM_LIB_GBM);
    if (!g->egl.lib || !g->gl.lib || !g->gbm.lib) return 0;

    *(void **)&g->egl.get_proc = dlsym(g->egl.lib, "eglGetProcAddress");
    *(void **)&g->egl.get_display = dlsym(g->egl.lib, "eglGetDisplay");
    *(void **)&g->egl.initialize = dlsym(g->egl.lib, "eglInitialize");
    *(void **)&g->egl.terminate = dlsym(g->egl.lib, "eglTerminate");
    *(void **)&g->egl.bind_api = dlsym(g->egl.lib, "eglBindAPI");
    *(void **)&g->egl.choose_config = dlsym(g->egl.lib, "eglChooseConfig");
    *(void **)&g->egl.create_context = dlsym(g->egl.lib, "eglCreateContext");
    *(void **)&g->egl.destroy_context = dlsym(g->egl.lib, "eglDestroyContext");
    *(void **)&g->egl.create_window_surface = dlsym(g->egl.lib, "eglCreateWindowSurface");
    *(void **)&g->egl.destroy_surface = dlsym(g->egl.lib, "eglDestroySurface");
    *(void **)&g->egl.make_current = dlsym(g->egl.lib, "eglMakeCurrent");
    *(void **)&g->egl.swap_buffers = dlsym(g->egl.lib, "eglSwapBuffers");
    if (!g->egl.get_proc || !g->egl.get_display || !g->egl.initialize || !g->egl.terminate ||
        !g->egl.bind_api || !g->egl.choose_config || !g->egl.create_context ||
        !g->egl.destroy_context || !g->egl.make_current) {
        return 0;
    }
    *(void **)&g->egl.get_platform_display = (void *)g->egl.get_proc("eglGetPlatformDisplayEXT");
    *(void **)&g->egl.create_image = (void *)g->egl.get_proc("eglCreateImageKHR");
    *(void **)&g->egl.destroy_image = (void *)g->egl.get_proc("eglDestroyImageKHR");

    *(void **)&g->gl.create_shader = dlsym(g->gl.lib, "glCreateShader");
    *(void **)&g->gl.shader_source = dlsym(g->gl.lib, "glShaderSource");
    *(void **)&g->gl.compile_shader = dlsym(g->gl.lib, "glCompileShader");
    *(void **)&g->gl.get_shaderiv = dlsym(g->gl.lib, "glGetShaderiv");
    *(void **)&g->gl.create_program = dlsym(g->gl.lib, "glCreateProgram");
    *(void **)&g->gl.attach_shader = dlsym(g->gl.lib, "glAttachShader");
    *(void **)&g->gl.link_program = dlsym(g->gl.lib, "glLinkProgram");
    *(void **)&g->gl.get_programiv = dlsym(g->gl.lib, "glGetProgramiv");
    *(void **)&g->gl.delete_shader = dlsym(g->gl.lib, "glDeleteShader");
    *(void **)&g->gl.delete_program = dlsym(g->gl.lib, "glDeleteProgram");
    *(void **)&g->gl.use_program = dlsym(g->gl.lib, "glUseProgram");
    *(void **)&g->gl.get_uniform_loc = dlsym(g->gl.lib, "glGetUniformLocation");
    *(void **)&g->gl.uniform1i = dlsym(g->gl.lib, "glUniform1i");
    *(void **)&g->gl.uniform1f = dlsym(g->gl.lib, "glUniform1f");
    *(void **)&g->gl.uniform2f = dlsym(g->gl.lib, "glUniform2f");
    *(void **)&g->gl.uniform4f = dlsym(g->gl.lib, "glUniform4f");
    *(void **)&g->gl.gen_vaos = dlsym(g->gl.lib, "glGenVertexArrays");
    *(void **)&g->gl.bind_vertex_array = dlsym(g->gl.lib, "glBindVertexArray");
    *(void **)&g->gl.delete_vaos = dlsym(g->gl.lib, "glDeleteVertexArrays");
    *(void **)&g->gl.gen_buffers = dlsym(g->gl.lib, "glGenBuffers");
    *(void **)&g->gl.bind_buffer = dlsym(g->gl.lib, "glBindBuffer");
    *(void **)&g->gl.buffer_data = dlsym(g->gl.lib, "glBufferData");
    *(void **)&g->gl.buffer_sub_data = dlsym(g->gl.lib, "glBufferSubData");
    *(void **)&g->gl.delete_buffers = dlsym(g->gl.lib, "glDeleteBuffers");
    *(void **)&g->gl.enable_attrib = dlsym(g->gl.lib, "glEnableVertexAttribArray");
    *(void **)&g->gl.attrib_ipointer = dlsym(g->gl.lib, "glVertexAttribIPointer");
    *(void **)&g->gl.attrib_divisor = dlsym(g->gl.lib, "glVertexAttribDivisor");
    *(void **)&g->gl.gen_textures = dlsym(g->gl.lib, "glGenTextures");
    *(void **)&g->gl.bind_texture = dlsym(g->gl.lib, "glBindTexture");
    *(void **)&g->gl.tex_parami = dlsym(g->gl.lib, "glTexParameteri");
    *(void **)&g->gl.tex_image2d = dlsym(g->gl.lib, "glTexImage2D");
    *(void **)&g->gl.tex_sub_image2d = dlsym(g->gl.lib, "glTexSubImage2D");
    *(void **)&g->gl.pixel_storei = dlsym(g->gl.lib, "glPixelStorei");
    *(void **)&g->gl.active_texture = dlsym(g->gl.lib, "glActiveTexture");
    *(void **)&g->gl.delete_textures = dlsym(g->gl.lib, "glDeleteTextures");
    *(void **)&g->gl.gen_framebuffers = dlsym(g->gl.lib, "glGenFramebuffers");
    *(void **)&g->gl.bind_framebuffer = dlsym(g->gl.lib, "glBindFramebuffer");
    *(void **)&g->gl.fb_tex2d = dlsym(g->gl.lib, "glFramebufferTexture2D");
    *(void **)&g->gl.check_fb_status = dlsym(g->gl.lib, "glCheckFramebufferStatus");
    *(void **)&g->gl.delete_framebuffers = dlsym(g->gl.lib, "glDeleteFramebuffers");
    *(void **)&g->gl.viewport = dlsym(g->gl.lib, "glViewport");
    *(void **)&g->gl.scissor = dlsym(g->gl.lib, "glScissor");
    *(void **)&g->gl.clear_color = dlsym(g->gl.lib, "glClearColor");
    *(void **)&g->gl.clear = dlsym(g->gl.lib, "glClear");
    *(void **)&g->gl.enable = dlsym(g->gl.lib, "glEnable");
    *(void **)&g->gl.disable = dlsym(g->gl.lib, "glDisable");
    *(void **)&g->gl.blend_func = dlsym(g->gl.lib, "glBlendFunc");
    *(void **)&g->gl.draw_arrays = dlsym(g->gl.lib, "glDrawArrays");
    *(void **)&g->gl.draw_arrays_instanced = dlsym(g->gl.lib, "glDrawArraysInstanced");
    *(void **)&g->gl.finish = dlsym(g->gl.lib, "glFinish");
    *(void **)&g->gl.egl_image_target_tex2d = (void *)g->egl.get_proc("glEGLImageTargetTexture2DOES");

    *(void **)&g->gbm.create_device = dlsym(g->gbm.lib, "gbm_create_device");
    *(void **)&g->gbm.device_destroy = dlsym(g->gbm.lib, "gbm_device_destroy");
    *(void **)&g->gbm.bo_create = dlsym(g->gbm.lib, "gbm_bo_create");
    *(void **)&g->gbm.bo_destroy = dlsym(g->gbm.lib, "gbm_bo_destroy");
    *(void **)&g->gbm.bo_get_fd = dlsym(g->gbm.lib, "gbm_bo_get_fd");
    *(void **)&g->gbm.bo_get_stride = dlsym(g->gbm.lib, "gbm_bo_get_stride");
    *(void **)&g->gbm.bo_get_modifier = dlsym(g->gbm.lib, "gbm_bo_get_modifier");
    *(void **)&g->gbm.bo_get_handle = dlsym(g->gbm.lib, "gbm_bo_get_handle");
    *(void **)&g->gbm.surface_create = dlsym(g->gbm.lib, "gbm_surface_create");
    *(void **)&g->gbm.surface_destroy = dlsym(g->gbm.lib, "gbm_surface_destroy");
    *(void **)&g->gbm.surface_lock_front = dlsym(g->gbm.lib, "gbm_surface_lock_front_buffer");
    *(void **)&g->gbm.surface_release = dlsym(g->gbm.lib, "gbm_surface_release_buffer");
    *(void **)&g->gbm.bo_get_user_data = dlsym(g->gbm.lib, "gbm_bo_get_user_data");
    *(void **)&g->gbm.bo_set_user_data = dlsym(g->gbm.lib, "gbm_bo_set_user_data");

    if (!g->gl.create_shader || !g->gl.draw_arrays_instanced || !g->gl.gen_vaos ||
        !g->gbm.create_device || !g->gbm.bo_create || !g->gbm.bo_get_fd) {
        return 0;
    }
    return 1;
}

static GLuint compile_shader(struct gl_api *gl, GLenum type, const char *src) {
    GLuint s = gl->create_shader(type);
    if (!s) return 0;
    gl->shader_source(s, 1, &src, NULL);
    gl->compile_shader(s);
    GLint ok = 0;
    gl->get_shaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        gl->delete_shader(s);
        return 0;
    }
    return s;
}

static GLuint build_program(struct gl_api *gl, const char *vs_src, const char *fs_src) {
    GLuint vs = compile_shader(gl, GL_VERTEX_SHADER, vs_src);
    if (!vs) return 0;
    GLuint fs = compile_shader(gl, GL_FRAGMENT_SHADER, fs_src);
    if (!fs) {
        gl->delete_shader(vs);
        return 0;
    }
    GLuint p = gl->create_program();
    gl->attach_shader(p, vs);
    gl->attach_shader(p, fs);
    gl->link_program(p);
    gl->delete_shader(vs);
    gl->delete_shader(fs);
    GLint ok = 0;
    gl->get_programiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        gl->delete_program(p);
        return 0;
    }
    return p;
}

static int gpu_init_gl_objects(struct term_gpu *g) {
    g->cell_prog = build_program(&g->gl, CELL_VS, CELL_FS);
    g->img_prog = build_program(&g->gl, IMG_VS, IMG_FS);
    if (!g->cell_prog || !g->img_prog) return 0;

    g->u_fb_size = g->gl.get_uniform_loc(g->cell_prog, "u_fb_size");
    g->u_cell_size = g->gl.get_uniform_loc(g->cell_prog, "u_cell_size");
    g->u_pad_origin = g->gl.get_uniform_loc(g->cell_prog, "u_pad_origin");
    g->u_grid_size = g->gl.get_uniform_loc(g->cell_prog, "u_grid_size");
    g->u_render_opts = g->gl.get_uniform_loc(g->cell_prog, "u_render_opts");
    g->u_flip_y = g->gl.get_uniform_loc(g->cell_prog, "u_flip_y");
    g->u_cursor = g->gl.get_uniform_loc(g->cell_prog, "u_cursor");
    g->u_cursor_rgb = g->gl.get_uniform_loc(g->cell_prog, "u_cursor_rgb");
    g->u_default_bg = g->gl.get_uniform_loc(g->cell_prog, "u_default_bg");
    g->u_sel_bg = g->gl.get_uniform_loc(g->cell_prog, "u_sel_bg");
    g->u_sel_fg = g->gl.get_uniform_loc(g->cell_prog, "u_sel_fg");
    g->u_atlas_tex = g->gl.get_uniform_loc(g->cell_prog, "u_atlas_tex");
    g->u_color_atlas_tex = g->gl.get_uniform_loc(g->cell_prog, "u_color_atlas_tex");
    g->u_pass = g->gl.get_uniform_loc(g->cell_prog, "u_pass");

    g->u_img_rect = g->gl.get_uniform_loc(g->img_prog, "u_img_rect");
    g->u_img_uv = g->gl.get_uniform_loc(g->img_prog, "u_img_uv");
    g->u_img_fb = g->gl.get_uniform_loc(g->img_prog, "u_img_fb");
    g->u_img_flip = g->gl.get_uniform_loc(g->img_prog, "u_img_flip");
    g->u_img_tex = g->gl.get_uniform_loc(g->img_prog, "u_img_tex");

    g->gl.gen_vaos(1, &g->cell_vao);
    g->gl.bind_vertex_array(g->cell_vao);
    g->gl.gen_buffers(1, &g->cell_vbo);
    g->gl.bind_buffer(GL_ARRAY_BUFFER, g->cell_vbo);
    g->gl.enable_attrib(0);
    g->gl.attrib_ipointer(0, 4, GL_UNSIGNED_INT, (GLsizei)sizeof(struct gpu_cell_inst), (void *)0);
    g->gl.attrib_divisor(0, 1);
    g->gl.enable_attrib(1);
    g->gl.attrib_ipointer(1, 4, GL_UNSIGNED_INT, (GLsizei)sizeof(struct gpu_cell_inst), (void *)(4 * sizeof(uint32_t)));
    g->gl.attrib_divisor(1, 1);

    g->gl.gen_vaos(1, &g->img_vao);
    g->gl.gen_textures(1, &g->img_tex);
    g->gl.bind_texture(GL_TEXTURE_2D, g->img_tex);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    g->gl.gen_textures(1, &g->atlas_tex);
    g->gl.bind_texture(GL_TEXTURE_2D, g->atlas_tex);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 1);
    g->gl.tex_image2d(GL_TEXTURE_2D, 0, GL_R8, ATLAS_SIZE, ATLAS_SIZE, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);

    g->gl.gen_textures(1, &g->color_atlas_tex);
    g->gl.bind_texture(GL_TEXTURE_2D, g->color_atlas_tex);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 4);
    g->gl.tex_image2d(GL_TEXTURE_2D, 0, GL_RGBA8, COLOR_ATLAS_SIZE, COLOR_ATLAS_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    return 1;
}

static void gpu_free_dmabuf_slot(struct term_gpu *g, struct gpu_dmabuf_slot *s) {
    if (s->fbo) { g->gl.delete_framebuffers(1, &s->fbo); s->fbo = 0; }
    if (s->tex) { g->gl.delete_textures(1, &s->tex); s->tex = 0; }
    if (s->image != EGL_NO_IMAGE_KHR && g->egl.destroy_image) {
        g->egl.destroy_image(g->dpy, s->image);
        s->image = EGL_NO_IMAGE_KHR;
    }
    if (s->dmabuf_fd >= 0) { close(s->dmabuf_fd); s->dmabuf_fd = -1; }
    if (s->bo) { g->gbm.bo_destroy(s->bo); s->bo = NULL; }
    s->stride = 0;
    s->modifier = 0;
}

static int gpu_alloc_dmabuf_slot(struct term_gpu *g, struct gpu_dmabuf_slot *s, int w, int h) {
    gpu_free_dmabuf_slot(g, s);
    s->dmabuf_fd = -1;
    s->image = EGL_NO_IMAGE_KHR;
    int dbg = getenv("TERM_GPU_DEBUG") != NULL;
    if (!g->egl.create_image || !g->gl.egl_image_target_tex2d) {
        if (dbg) fprintf(stderr, "gpu: missing create_image=%p target_tex2d=%p\n",
                         (void *)g->egl.create_image, (void *)g->gl.egl_image_target_tex2d);
        return 0;
    }

    uint32_t fmts[2] = { GBM_FORMAT_ARGB8888, GBM_FORMAT_XRGB8888 };
    uint32_t flags_try[2] = { GBM_BO_USE_RENDERING | GBM_BO_USE_LINEAR, GBM_BO_USE_RENDERING };
    uint32_t chosen_fmt = GBM_FORMAT_ARGB8888;
    for (int fi = 0; fi < 2 && !s->bo; fi++) {
        for (int ui = 0; ui < 2 && !s->bo; ui++) {
            s->bo = g->gbm.bo_create(g->gbm_dev, (uint32_t)w, (uint32_t)h, fmts[fi], flags_try[ui]);
            if (s->bo) chosen_fmt = fmts[fi];
        }
    }
    if (!s->bo) {
        if (dbg) fprintf(stderr, "gpu: gbm_bo_create failed %dx%d\n", w, h);
        return 0;
    }
    s->format = chosen_fmt;

    s->dmabuf_fd = g->gbm.bo_get_fd(s->bo);
    if (s->dmabuf_fd < 0) {
        if (dbg) fprintf(stderr, "gpu: gbm_bo_get_fd failed\n");
        gpu_free_dmabuf_slot(g, s);
        return 0;
    }
    s->stride = g->gbm.bo_get_stride(s->bo);
    s->modifier = g->gbm.bo_get_modifier ? g->gbm.bo_get_modifier(s->bo) : DRM_FORMAT_MOD_INVALID;

    EGLint attribs[16];
    int n = 0;
    attribs[n++] = EGL_WIDTH; attribs[n++] = w;
    attribs[n++] = EGL_HEIGHT; attribs[n++] = h;
    attribs[n++] = EGL_LINUX_DRM_FOURCC_EXT; attribs[n++] = (EGLint)chosen_fmt;
    attribs[n++] = EGL_DMA_BUF_PLANE0_FD_EXT; attribs[n++] = s->dmabuf_fd;
    attribs[n++] = EGL_DMA_BUF_PLANE0_OFFSET_EXT; attribs[n++] = 0;
    attribs[n++] = EGL_DMA_BUF_PLANE0_PITCH_EXT; attribs[n++] = (EGLint)s->stride;
    if (s->modifier != DRM_FORMAT_MOD_INVALID) {
        attribs[n++] = EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT;
        attribs[n++] = (EGLint)(s->modifier & 0xFFFFFFFFu);
        attribs[n++] = EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT;
        attribs[n++] = (EGLint)((s->modifier >> 32) & 0xFFFFFFFFu);
    }
    attribs[n++] = EGL_NONE;

    s->image = g->egl.create_image(g->dpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, attribs);
    if (s->image == EGL_NO_IMAGE_KHR) {
        if (dbg) fprintf(stderr, "gpu: eglCreateImageKHR failed fmt=0x%x stride=%u mod=0x%llx\n",
                         chosen_fmt, s->stride, (unsigned long long)s->modifier);
        gpu_free_dmabuf_slot(g, s);
        return 0;
    }

    g->gl.gen_textures(1, &s->tex);
    g->gl.bind_texture(GL_TEXTURE_2D, s->tex);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    g->gl.egl_image_target_tex2d(GL_TEXTURE_2D, s->image);

    g->gl.gen_framebuffers(1, &s->fbo);
    g->gl.bind_framebuffer(GL_FRAMEBUFFER, s->fbo);
    g->gl.fb_tex2d(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s->tex, 0);
    GLenum st = g->gl.check_fb_status(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) {
        if (dbg) fprintf(stderr, "gpu: FBO incomplete status=0x%x\n", (unsigned)st);
        g->gl.bind_framebuffer(GL_FRAMEBUFFER, 0);
        gpu_free_dmabuf_slot(g, s);
        return 0;
    }
    g->gl.bind_framebuffer(GL_FRAMEBUFFER, 0);
    if (dbg) fprintf(stderr, "gpu: dmabuf slot ready %dx%d fd=%d stride=%u mod=0x%llx\n",
                     w, h, s->dmabuf_fd, s->stride, (unsigned long long)s->modifier);
    return 1;
}

int term_gpu_open_dmabuf(int width, int height, struct term_gpu **out_gpu) {
    if (!out_gpu || width < 64 || height < 64) return 2;
    *out_gpu = NULL;
    struct term_gpu *g = (struct term_gpu *)calloc(1, sizeof(*g));
    if (!g) return 1;
    g->render_fd = -1;
    g->slots[0].dmabuf_fd = -1;
    g->slots[1].dmabuf_fd = -1;
    g->dpy = EGL_NO_DISPLAY;
    g->ctx = EGL_NO_CONTEXT;
    g->surf = EGL_NO_SURFACE;
    g->min_contrast_x10 = 10;
    g->faint_pct = 50;
    g->gamma_x100 = 140;
    g->cur_col = -1;
    g->cur_row = -1;
    g->sel_bg_rgb = 0x2e3b52;
    g->sel_fg_rgb = -1;

    if (!load_gpu_apis(g)) { term_gpu_close(g); return 1; }

    const char *nodes[] = { "/dev/dri/renderD128", "/dev/dri/renderD129" };
    for (int i = 0; i < 2 && g->render_fd < 0; i++) {
        g->render_fd = open(nodes[i], O_RDWR | O_CLOEXEC);
    }
    if (g->render_fd < 0) { term_gpu_close(g); return 1; }

    g->gbm_dev = g->gbm.create_device(g->render_fd);
    if (!g->gbm_dev) { term_gpu_close(g); return 1; }

    if (g->egl.get_platform_display) {
        g->dpy = g->egl.get_platform_display(EGL_PLATFORM_GBM_KHR, g->gbm_dev, NULL);
    }
    if (g->dpy == EGL_NO_DISPLAY) {
        g->dpy = g->egl.get_display((EGLNativeDisplayType)g->gbm_dev);
    }
    if (g->dpy == EGL_NO_DISPLAY || !g->egl.initialize(g->dpy, NULL, NULL)) {
        term_gpu_close(g);
        return 1;
    }
    if (!g->egl.bind_api(EGL_OPENGL_ES_API)) { term_gpu_close(g); return 1; }

    static const EGLint cfg_attr[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_NONE,
    };
    EGLint num_cfg = 0;
    if (!g->egl.choose_config(g->dpy, cfg_attr, &g->cfg, 1, &num_cfg) || num_cfg < 1) {
        term_gpu_close(g);
        return 1;
    }
    static const EGLint ctx_attr[] = {
        EGL_CONTEXT_MAJOR_VERSION, 3,
        EGL_CONTEXT_MINOR_VERSION, 0,
        EGL_NONE,
    };
    g->ctx = g->egl.create_context(g->dpy, g->cfg, EGL_NO_CONTEXT, ctx_attr);
    if (g->ctx == EGL_NO_CONTEXT) { term_gpu_close(g); return 1; }
    if (!g->egl.make_current(g->dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, g->ctx)) {
        term_gpu_close(g);
        return 1;
    }
    if (!gpu_init_gl_objects(g)) { term_gpu_close(g); return 1; }

    g->width = width;
    g->height = height;
    if (!gpu_alloc_dmabuf_slot(g, &g->slots[0], width, height) ||
        !gpu_alloc_dmabuf_slot(g, &g->slots[1], width, height)) {
        term_gpu_close(g);
        return 1;
    }
    *out_gpu = g;
    return 0;
}

int term_gpu_open_kms(struct term_kms *kms, struct term_gpu **out_gpu) {
    if (!kms || !out_gpu) return 2;
    *out_gpu = NULL;
    int drm_fd = term_kms_get_drm_fd(kms);
    int w = term_kms_width(kms);
    int h = term_kms_height(kms);
    if (drm_fd < 0 || w < 64 || h < 64) return 1;

    struct term_gpu *g = (struct term_gpu *)calloc(1, sizeof(*g));
    if (!g) return 1;
    g->is_kms = 1;
    g->render_fd = -1;
    g->slots[0].dmabuf_fd = -1;
    g->slots[1].dmabuf_fd = -1;
    g->dpy = EGL_NO_DISPLAY;
    g->ctx = EGL_NO_CONTEXT;
    g->surf = EGL_NO_SURFACE;
    g->min_contrast_x10 = 10;
    g->faint_pct = 50;
    g->gamma_x100 = 140;
    g->cur_col = -1;
    g->cur_row = -1;
    g->sel_bg_rgb = 0x2e3b52;
    g->sel_fg_rgb = -1;

    if (!load_gpu_apis(g) || !g->gbm.surface_create || !g->egl.create_window_surface || !g->egl.swap_buffers) {
        term_gpu_close(g);
        return 1;
    }
    g->gbm_dev = g->gbm.create_device(drm_fd);
    if (!g->gbm_dev) { term_gpu_close(g); return 1; }

    if (g->egl.get_platform_display) {
        g->dpy = g->egl.get_platform_display(EGL_PLATFORM_GBM_KHR, g->gbm_dev, NULL);
    }
    if (g->dpy == EGL_NO_DISPLAY) {
        g->dpy = g->egl.get_display((EGLNativeDisplayType)g->gbm_dev);
    }
    if (g->dpy == EGL_NO_DISPLAY || !g->egl.initialize(g->dpy, NULL, NULL)) {
        term_gpu_close(g);
        return 1;
    }
    if (!g->egl.bind_api(EGL_OPENGL_ES_API)) { term_gpu_close(g); return 1; }

    static const EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_NONE,
    };
    EGLint num_cfg = 0;
    if (!g->egl.choose_config(g->dpy, cfg_attr, &g->cfg, 1, &num_cfg) || num_cfg < 1) {
        term_gpu_close(g);
        return 1;
    }
    static const EGLint ctx_attr[] = {
        EGL_CONTEXT_MAJOR_VERSION, 3,
        EGL_CONTEXT_MINOR_VERSION, 0,
        EGL_NONE,
    };
    g->ctx = g->egl.create_context(g->dpy, g->cfg, EGL_NO_CONTEXT, ctx_attr);
    if (g->ctx == EGL_NO_CONTEXT) { term_gpu_close(g); return 1; }

    g->gbm_surf = g->gbm.surface_create(g->gbm_dev, (uint32_t)w, (uint32_t)h,
                                        GBM_FORMAT_XRGB8888, GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);
    if (!g->gbm_surf) { term_gpu_close(g); return 1; }

    g->surf = g->egl.create_window_surface(g->dpy, g->cfg, (EGLNativeWindowType)g->gbm_surf, NULL);
    if (g->surf == EGL_NO_SURFACE) { term_gpu_close(g); return 1; }
    if (!g->egl.make_current(g->dpy, g->surf, g->surf, g->ctx)) {
        term_gpu_close(g);
        return 1;
    }
    if (!gpu_init_gl_objects(g)) { term_gpu_close(g); return 1; }

    g->width = w;
    g->height = h;
    *out_gpu = g;
    return 0;
}

void term_gpu_close(struct term_gpu *g) {
    if (!g) return;
    if (g->dpy != EGL_NO_DISPLAY && g->ctx != EGL_NO_CONTEXT) {
        g->egl.make_current(g->dpy, g->surf, g->surf, g->ctx);
        gpu_free_dmabuf_slot(g, &g->slots[0]);
        gpu_free_dmabuf_slot(g, &g->slots[1]);
        if (g->atlas_tex) g->gl.delete_textures(1, &g->atlas_tex);
        if (g->color_atlas_tex) g->gl.delete_textures(1, &g->color_atlas_tex);
        if (g->img_tex) g->gl.delete_textures(1, &g->img_tex);
        for (int i = 0; i < GPU_KITTY_TEX_CAP; i++) {
            if (g->kitty_tex[i].tex) {
                g->gl.delete_textures(1, &g->kitty_tex[i].tex);
                g->kitty_tex[i].tex = 0;
            }
        }
        for (int i = 0; i < GPU_SIZED_TEX_CAP; i++) {
            if (g->sized_tex[i].tex) {
                g->gl.delete_textures(1, &g->sized_tex[i].tex);
                g->sized_tex[i].tex = 0;
            }
        }
        if (g->cell_vbo) g->gl.delete_buffers(1, &g->cell_vbo);
        if (g->cell_vao) g->gl.delete_vaos(1, &g->cell_vao);
        if (g->img_vao) g->gl.delete_vaos(1, &g->img_vao);
        if (g->cell_prog) g->gl.delete_program(g->cell_prog);
        if (g->img_prog) g->gl.delete_program(g->img_prog);
        g->egl.make_current(g->dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
    if (g->kms_front_bo && g->gbm_surf && g->gbm.surface_release) {
        g->gbm.surface_release(g->gbm_surf, g->kms_front_bo);
    }
    if (g->surf != EGL_NO_SURFACE && g->egl.destroy_surface) g->egl.destroy_surface(g->dpy, g->surf);
    if (g->ctx != EGL_NO_CONTEXT && g->egl.destroy_context) g->egl.destroy_context(g->dpy, g->ctx);
    if (g->dpy != EGL_NO_DISPLAY && g->egl.terminate) g->egl.terminate(g->dpy);
    if (g->gbm_surf && g->gbm.surface_destroy) g->gbm.surface_destroy(g->gbm_surf);
    if (g->gbm_dev && g->gbm.device_destroy) g->gbm.device_destroy(g->gbm_dev);
    if (g->render_fd >= 0) close(g->render_fd);
    free(g->row_scratch);
    free(g->glyph_tmp);
    free(g->glyph_rgba_tmp);
    free(g->shape_cps);
    free(g->shape_gids);
    free(g->shape_out);
    if (g->gbm.lib) dlclose(g->gbm.lib);
    if (g->gl.lib) dlclose(g->gl.lib);
    if (g->egl.lib) dlclose(g->egl.lib);
    free(g);
}

int term_gpu_resize(struct term_gpu *g, int width, int height) {
    if (!g || width < 64 || height < 64) return -1;
    if (width == g->width && height == g->height) return 0;
    g->width = width;
    g->height = height;
    if (g->is_kms) return 0;
    g->egl.make_current(g->dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, g->ctx);
    if (!gpu_alloc_dmabuf_slot(g, &g->slots[0], width, height) ||
        !gpu_alloc_dmabuf_slot(g, &g->slots[1], width, height)) {
        return -1;
    }
    return 0;
}

int term_gpu_dmabuf_fd(const struct term_gpu *g, int slot) {
    if (!g || slot < 0 || slot > 1) return -1;
    return g->slots[slot].dmabuf_fd;
}

int term_gpu_send_dmabuf(const struct term_gpu *g, int slot, const char *abstract_name) {
    if (!g || slot < 0 || slot > 1 || !abstract_name || !abstract_name[0]) return -1;
    int dmabuf_fd = g->slots[slot].dmabuf_fd;
    if (dmabuf_fd < 0) return -1;
    size_t nlen = strlen(abstract_name);
    if (nlen + 1 >= sizeof(((struct sockaddr_un *)0)->sun_path)) return -1;

    int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (s < 0) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    addr.sun_path[0] = '\0';
    memcpy(addr.sun_path + 1, abstract_name, nlen);
    socklen_t alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + nlen);
    if (connect(s, (struct sockaddr *)&addr, alen) != 0) {
        close(s);
        return -1;
    }

    char byte = 'D';
    struct iovec iov = { .iov_base = &byte, .iov_len = 1 };
    union {
        char buf[CMSG_SPACE(sizeof(int))];
        struct cmsghdr align;
    } cbuf;
    memset(&cbuf, 0, sizeof(cbuf));
    struct msghdr msg;
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = cbuf.buf;
    msg.msg_controllen = sizeof(cbuf.buf);
    struct cmsghdr *cm = CMSG_FIRSTHDR(&msg);
    cm->cmsg_level = SOL_SOCKET;
    cm->cmsg_type = SCM_RIGHTS;
    cm->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(cm), &dmabuf_fd, sizeof(int));

    ssize_t sent = sendmsg(s, &msg, MSG_NOSIGNAL);
    close(s);
    return sent == 1 ? 0 : -1;
}

int term_gpu_dmabuf_stride(const struct term_gpu *g, int slot) {
    if (!g || slot < 0 || slot > 1) return 0;
    return (int)g->slots[slot].stride;
}

int term_gpu_dmabuf_mod_hi(const struct term_gpu *g, int slot) {
    if (!g || slot < 0 || slot > 1) return 0;
    uint64_t m = g->slots[slot].modifier;
    if (m == DRM_FORMAT_MOD_INVALID) return 0;
    return (int)((m >> 32) & 0xFFFFFFFFu);
}

int term_gpu_dmabuf_mod_lo(const struct term_gpu *g, int slot) {
    if (!g || slot < 0 || slot > 1) return 0;
    uint64_t m = g->slots[slot].modifier;
    if (m == DRM_FORMAT_MOD_INVALID) return 0;
    return (int)(m & 0xFFFFFFFFu);
}

int term_gpu_dmabuf_format(const struct term_gpu *g, int slot) {
    if (!g || slot < 0 || slot > 1) return (int)DRM_FORMAT_XRGB8888;
    return (int)(g->slots[slot].format ? g->slots[slot].format : DRM_FORMAT_XRGB8888);
}

void term_gpu_clear_atlas(struct term_gpu *g) {
    if (!g) return;
    memset(g->glyph_tab, 0, sizeof(g->glyph_tab));
    g->atlas_x = 0;
    g->atlas_y = 0;
    g->atlas_row_h = 0;
    g->color_atlas_x = 0;
    g->color_atlas_y = 0;
    g->color_atlas_row_h = 0;
    for (int i = 0; i < GPU_SIZED_TEX_CAP; i++) {
        if (g->sized_tex[i].tex) g->gl.delete_textures(1, &g->sized_tex[i].tex);
        memset(&g->sized_tex[i], 0, sizeof(g->sized_tex[i]));
    }
}

void term_gpu_set_sel_colors(struct term_gpu *g, int sel_bg_rgb, int sel_fg_rgb) {
    if (!g) return;
    g->sel_bg_rgb = (sel_bg_rgb >= 0) ? (sel_bg_rgb & 0xFFFFFF) : 0x2e3b52;
    g->sel_fg_rgb = (sel_fg_rgb >= 0) ? (sel_fg_rgb & 0xFFFFFF) : -1;
}

void term_gpu_set_typography(
    struct term_gpu *g,
    int min_contrast_x10,
    int faint_pct,
    int gamma_x100,
    int disable_ligatures,
    int pad_balance,
    int pad_extend
) {
    if (!g) return;
    if (min_contrast_x10 < 10) min_contrast_x10 = 10;
    if (min_contrast_x10 > 210) min_contrast_x10 = 210;
    if (faint_pct < 0) faint_pct = 0;
    if (faint_pct > 100) faint_pct = 100;
    if (gamma_x100 < 30) gamma_x100 = 30;
    if (gamma_x100 > 250) gamma_x100 = 250;
    if (disable_ligatures < 0) disable_ligatures = 0;
    if (disable_ligatures > 2) disable_ligatures = 2;
    g->min_contrast_x10 = min_contrast_x10;
    g->faint_pct = faint_pct;
    g->gamma_x100 = gamma_x100;
    g->disable_ligatures = disable_ligatures;
    g->pad_balance = pad_balance ? 1 : 0;
    g->pad_extend = pad_extend ? 1 : 0;
}

void term_gpu_set_cursor_pos(struct term_gpu *g, int cur_col, int cur_row) {
    if (!g) return;
    g->cur_col = cur_col;
    g->cur_row = cur_row;
}

void term_gpu_set_grid(struct term_gpu *g, int cols, int rows, int cell_w, int cell_h, int pad) {
    if (!g || cols < 1 || rows < 1) return;
    if (cell_w != g->cell_w || cell_h != g->cell_h) {
        term_gpu_clear_atlas(g);
    }
    g->cols = cols;
    g->rows = rows;
    g->cell_w = cell_w;
    g->cell_h = cell_h;
    g->pad = pad;

    size_t total = (size_t)cols * (size_t)rows;
    if (total > g->cell_vbo_cap) {
        g->cell_vbo_cap = total;
        g->gl.bind_buffer(GL_ARRAY_BUFFER, g->cell_vbo);
        g->gl.buffer_data(GL_ARRAY_BUFFER, (GLsizeiptr)(total * sizeof(struct gpu_cell_inst)), NULL, GL_DYNAMIC_DRAW);
    }
    if ((size_t)cols > g->row_scratch_cap) {
        struct gpu_cell_inst *buf = (struct gpu_cell_inst *)realloc(
            g->row_scratch, (size_t)cols * sizeof(struct gpu_cell_inst));
        if (buf) {
            g->row_scratch = buf;
            g->row_scratch_cap = (size_t)cols;
        }
    }
    size_t gsize = (size_t)cell_w * (size_t)TERM_MAX_LIGATURE_SPAN * (size_t)cell_h;
    if (gsize > g->glyph_tmp_cap) {
        uint8_t *buf = (uint8_t *)realloc(g->glyph_tmp, gsize);
        if (buf) {
            g->glyph_tmp = buf;
            g->glyph_tmp_cap = gsize;
        }
    }
    size_t csize = (size_t)cell_w * 2u * (size_t)cell_h * 4u;
    if (csize > g->glyph_rgba_tmp_cap) {
        uint8_t *buf = (uint8_t *)realloc(g->glyph_rgba_tmp, csize);
        if (buf) {
            g->glyph_rgba_tmp = buf;
            g->glyph_rgba_tmp_cap = csize;
        }
    }
    if ((size_t)cols > g->shape_cap) {
        size_t ncap = (size_t)cols;
        uint32_t *nc = (uint32_t *)realloc(g->shape_cps, ncap * sizeof(uint32_t));
        uint32_t *ng = (uint32_t *)realloc(g->shape_gids, ncap * sizeof(uint32_t));
        struct term_shaped_glyph *no = (struct term_shaped_glyph *)realloc(
            g->shape_out, ncap * 2u * sizeof(struct term_shaped_glyph));
        if (nc && ng && no) {
            g->shape_cps = nc;
            g->shape_gids = ng;
            g->shape_out = no;
            g->shape_cap = ncap;
        } else {
            if (nc) g->shape_cps = nc;
            if (ng) g->shape_gids = ng;
            if (no) g->shape_out = no;
        }
    }
}

static uint64_t fnv1a_step(uint64_t h, uint64_t v) {
    h ^= v;
    return h * 1099511628211ULL;
}

static int is_nerd_pua(int cp) {
    if (cp >= 0xE000 && cp <= 0xF8FF) return !term_sprite_has(cp);
    if (cp >= 0xF0000 && cp <= 0xFFFFD) return 1;
    if (cp >= 0x23FB && cp <= 0x23FE) return 1;
    if (cp == 0x2B58) return 1;
    return 0;
}

static void gpu_upload_atlas_slot(
    struct term_gpu *g,
    int kind,
    int gw,
    uint32_t slot,
    uint32_t *io_idx,
    uint16_t *out_gx,
    uint16_t *out_gy
) {
    if (kind == TERM_GLYPH_COLOR) {
        if (g->color_atlas_x + gw > COLOR_ATLAS_SIZE) {
            g->color_atlas_x = 0;
            g->color_atlas_y += g->color_atlas_row_h;
            g->color_atlas_row_h = 0;
        }
        if (g->color_atlas_y + g->cell_h > COLOR_ATLAS_SIZE) {
            term_gpu_clear_atlas(g);
            *io_idx = slot;
        }
        uint16_t gx = (uint16_t)g->color_atlas_x;
        uint16_t gy = (uint16_t)g->color_atlas_y;
        g->color_atlas_x += gw;
        if (g->cell_h > g->color_atlas_row_h) g->color_atlas_row_h = g->cell_h;
        g->gl.bind_texture(GL_TEXTURE_2D, g->color_atlas_tex);
        g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 4);
        g->gl.tex_sub_image2d(GL_TEXTURE_2D, 0, gx, gy, gw, g->cell_h, GL_RGBA, GL_UNSIGNED_BYTE, g->glyph_rgba_tmp);
        *out_gx = gx;
        *out_gy = gy;
    } else {
        if (g->atlas_x + gw > ATLAS_SIZE) {
            g->atlas_x = 0;
            g->atlas_y += g->atlas_row_h;
            g->atlas_row_h = 0;
        }
        if (g->atlas_y + g->cell_h > ATLAS_SIZE) {
            term_gpu_clear_atlas(g);
            *io_idx = slot;
        }
        uint16_t gx = (uint16_t)g->atlas_x;
        uint16_t gy = (uint16_t)g->atlas_y;
        g->atlas_x += gw;
        if (g->cell_h > g->atlas_row_h) g->atlas_row_h = g->cell_h;
        g->gl.bind_texture(GL_TEXTURE_2D, g->atlas_tex);
        g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 1);
        g->gl.tex_sub_image2d(GL_TEXTURE_2D, 0, gx, gy, gw, g->cell_h, GL_RED, GL_UNSIGNED_BYTE, g->glyph_tmp);
        *out_gx = gx;
        *out_gy = gy;
    }
}

static int gpu_ensure_glyph(
    struct term_gpu *g,
    struct term_font *font,
    int cp,
    int style,
    int wide,
    int pua_norm,
    uint16_t *ax,
    uint16_t *ay
) {
    uint64_t key = ((uint64_t)(uint32_t)cp << 4) | (uint64_t)((pua_norm ? 8 : 0) | (wide ? 4 : 0) | (style & 3));
    uint32_t slot = (uint32_t)((key * 2654435761ULL) & GLYPH_MASK);
    int gw = wide ? (g->cell_w * 2) : g->cell_w;
    for (int probe = 0; probe < 32; probe++) {
        uint32_t idx = (slot + (uint32_t)probe) & GLYPH_MASK;
        if (!g->glyph_tab[idx].used) {
            if (!g->glyph_tmp || gw < 1 || g->cell_h < 1) return TERM_GLYPH_NONE;
            int kind = TERM_GLYPH_NONE;
            if (!wide && term_sprite_has(cp)) {
                if (term_sprite_rasterize_u8(cp, g->glyph_tmp, gw, g->cell_h)) {
                    kind = TERM_GLYPH_MONO;
                }
            }
            if (kind == TERM_GLYPH_NONE && font) {
                kind = term_font_rasterize_cell(font, cp, style, g->glyph_tmp, g->glyph_rgba_tmp, gw, g->cell_h, pua_norm);
            }
            if (kind == TERM_GLYPH_NONE) return TERM_GLYPH_NONE;

            uint16_t gx = 0, gy = 0;
            gpu_upload_atlas_slot(g, kind, gw, slot, &idx, &gx, &gy);
            g->glyph_tab[idx].key = key;
            g->glyph_tab[idx].ax = gx;
            g->glyph_tab[idx].ay = gy;
            g->glyph_tab[idx].used = 1;
            g->glyph_tab[idx].kind = (uint8_t)kind;
            *ax = gx;
            *ay = gy;
            return kind;
        }
        if (g->glyph_tab[idx].key == key) {
            *ax = g->glyph_tab[idx].ax;
            *ay = g->glyph_tab[idx].ay;
            return (int)g->glyph_tab[idx].kind;
        }
    }
    return TERM_GLYPH_NONE;
}

static int gpu_ensure_cluster(
    struct term_gpu *g,
    struct term_font *font,
    const uint32_t *cps,
    int clen,
    int style,
    int wide,
    uint16_t *ax,
    uint16_t *ay
) {
    uint64_t h = 1469598103934665603ULL;
    h = fnv1a_step(h, (uint64_t)((wide ? 4 : 0) | (style & 3)));
    h = fnv1a_step(h, (uint64_t)clen);
    for (int i = 0; i < clen; i++) h = fnv1a_step(h, (uint64_t)cps[i]);
    uint64_t key = (1ULL << 62) | (h & 0x3FFFFFFFFFFFFFFFULL);
    uint32_t slot = (uint32_t)(h & GLYPH_MASK);
    int gw = wide ? (g->cell_w * 2) : g->cell_w;

    for (int probe = 0; probe < 32; probe++) {
        uint32_t idx = (slot + (uint32_t)probe) & GLYPH_MASK;
        if (!g->glyph_tab[idx].used) {
            if (!font || !g->glyph_tmp || gw < 1 || g->cell_h < 1) return TERM_GLYPH_NONE;
            int kind = term_font_rasterize_cluster(font, cps, clen, style, g->glyph_tmp, g->glyph_rgba_tmp, gw, g->cell_h);
            if (kind == TERM_GLYPH_NONE) return TERM_GLYPH_NONE;

            uint16_t gx = 0, gy = 0;
            gpu_upload_atlas_slot(g, kind, gw, slot, &idx, &gx, &gy);
            g->glyph_tab[idx].key = key;
            g->glyph_tab[idx].ax = gx;
            g->glyph_tab[idx].ay = gy;
            g->glyph_tab[idx].used = 1;
            g->glyph_tab[idx].kind = (uint8_t)kind;
            *ax = gx;
            *ay = gy;
            return kind;
        }
        if (g->glyph_tab[idx].key == key) {
            *ax = g->glyph_tab[idx].ax;
            *ay = g->glyph_tab[idx].ay;
            return (int)g->glyph_tab[idx].kind;
        }
    }
    return TERM_GLYPH_NONE;
}

static int gpu_ensure_shaped_strip(
    struct term_gpu *g,
    struct term_font *font,
    int style,
    const struct term_shaped_glyph *glyphs,
    int ng,
    int span,
    uint16_t *ax,
    uint16_t *ay
) {
    if (!font || !g->glyph_tmp || span < 1 || span > TERM_MAX_LIGATURE_SPAN) return TERM_GLYPH_NONE;
    int gw = g->cell_w * span;
    if (gw < 1 || gw > ATLAS_SIZE || g->cell_h < 1) return TERM_GLYPH_NONE;

    uint64_t h = 1469598103934665603ULL;
    h = fnv1a_step(h, (uint64_t)(style & 3));
    h = fnv1a_step(h, (uint64_t)span);
    h = fnv1a_step(h, (uint64_t)ng);
    for (int i = 0; i < ng; i++) {
        h = fnv1a_step(h, (uint64_t)glyphs[i].glyph_id);
        h = fnv1a_step(h, (uint64_t)(uint32_t)glyphs[i].x_offset);
        h = fnv1a_step(h, (uint64_t)(uint32_t)glyphs[i].y_offset);
        h = fnv1a_step(h, (uint64_t)(uint32_t)glyphs[i].x_advance);
    }
    uint64_t key = (2ULL << 62) | (h & 0x3FFFFFFFFFFFFFFFULL);
    uint32_t slot = (uint32_t)(h & GLYPH_MASK);

    for (int probe = 0; probe < 32; probe++) {
        uint32_t idx = (slot + (uint32_t)probe) & GLYPH_MASK;
        if (!g->glyph_tab[idx].used) {
            if (!term_font_rasterize_shaped_u8(font, style, glyphs, ng, glyphs[0].cluster, g->glyph_tmp, gw, g->cell_h)) {
                return TERM_GLYPH_NONE;
            }
            uint16_t gx = 0, gy = 0;
            gpu_upload_atlas_slot(g, TERM_GLYPH_MONO, gw, slot, &idx, &gx, &gy);
            g->glyph_tab[idx].key = key;
            g->glyph_tab[idx].ax = gx;
            g->glyph_tab[idx].ay = gy;
            g->glyph_tab[idx].used = 1;
            g->glyph_tab[idx].kind = TERM_GLYPH_MONO;
            *ax = gx;
            *ay = gy;
            return TERM_GLYPH_MONO;
        }
        if (g->glyph_tab[idx].key == key) {
            *ax = g->glyph_tab[idx].ax;
            *ay = g->glyph_tab[idx].ay;
            return (int)g->glyph_tab[idx].kind;
        }
    }
    return TERM_GLYPH_NONE;
}

static void emit_shaped_run(
    struct term_gpu *g,
    struct term_font *font,
    int run_start,
    int run_len,
    int style,
    int allow_lig
) {
    int ng = term_font_shape_run(
        font, style, g->shape_cps, run_len, allow_lig, g->shape_out, (int)(g->shape_cap * 2u)
    );
    if (ng <= 0) {
        for (int i = 0; i < run_len; i++) {
            uint16_t ax = 0, ay = 0;
            int kind = gpu_ensure_glyph(g, font, (int)g->shape_cps[i], style, 0, 0, &ax, &ay);
            g->row_scratch[run_start + i].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
            g->row_scratch[run_start + i].has_glyph = (uint32_t)kind;
        }
        return;
    }

    int k = 0;
    while (k < ng) {
        uint32_t cl = g->shape_out[k].cluster;
        uint32_t next_cl = (k + 1 < ng) ? g->shape_out[k + 1].cluster : (uint32_t)run_len;
        int unchanged = (cl < (uint32_t)run_len) &&
                        (g->shape_out[k].glyph_id == g->shape_gids[cl]) &&
                        (g->shape_out[k].x_offset == 0 && g->shape_out[k].y_offset == 0) &&
                        (next_cl == cl + 1u);
        if (unchanged) {
            uint16_t ax = 0, ay = 0;
            int kind = gpu_ensure_glyph(g, font, (int)g->shape_cps[cl], style, 0, 0, &ax, &ay);
            g->row_scratch[run_start + (int)cl].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
            g->row_scratch[run_start + (int)cl].has_glyph = (uint32_t)kind;
            k++;
            continue;
        }

        int g0 = k;
        uint32_t c0 = cl;
        int g1 = k + 1;
        while (g1 < ng) {
            uint32_t gcl = g->shape_out[g1].cluster;
            uint32_t gncl = (g1 + 1 < ng) ? g->shape_out[g1 + 1].cluster : (uint32_t)run_len;
            if (gcl > c0 && (int)(gncl - c0) > TERM_MAX_LIGATURE_SPAN) break;
            int g_plain = (gcl < (uint32_t)run_len) &&
                          (g->shape_out[g1].glyph_id == g->shape_gids[gcl]) &&
                          (g->shape_out[g1].x_offset == 0 && g->shape_out[g1].y_offset == 0) &&
                          (gncl == gcl + 1u) && (gcl > g->shape_out[g1 - 1].cluster);
            if (g_plain) break;
            g1++;
        }
        if (c0 >= (uint32_t)run_len) {
            k = g1;
            continue;
        }

        uint32_t c1 = (g1 < ng) ? g->shape_out[g1].cluster : (uint32_t)run_len;
        if (c1 <= c0) c1 = c0 + 1u;
        if (c1 > (uint32_t)run_len) c1 = (uint32_t)run_len;
        int span = (int)(c1 - c0);
        if (span > TERM_MAX_LIGATURE_SPAN) span = TERM_MAX_LIGATURE_SPAN;

        uint16_t ax = 0, ay = 0;
        int kind = gpu_ensure_shaped_strip(g, font, style, &g->shape_out[g0], g1 - g0, span, &ax, &ay);
        if (kind != TERM_GLYPH_NONE) {
            for (int m = 0; m < span; m++) {
                g->row_scratch[run_start + (int)c0 + m].atlas_xy =
                    ((uint32_t)ay << 16) | (uint32_t)(ax + m * g->cell_w);
                g->row_scratch[run_start + (int)c0 + m].has_glyph = (uint32_t)kind;
            }
        }
        k = g1;
    }
}

void term_gpu_upload_row(
    struct term_gpu *g,
    struct term_font *font,
    int row,
    const long *row_data,
    unsigned long row_data_len
) {
    if (!g || !row_data || !g->row_scratch || row < 0 || row >= g->rows) return;
    if (row_data_len < (unsigned long)g->cols * 5u) return;

    for (int c = 0; c < g->cols; c++) {
        size_t base = (size_t)c * 5u;
        uint32_t fg = (uint32_t)row_data[base + 1];
        uint32_t bg = (uint32_t)row_data[base + 2];
        uint32_t flags = (uint32_t)row_data[base + 3];
        long ul_raw = row_data[base + 4];
        uint32_t ul = ul_raw < 0 ? 0xFFFFFFFFu : (uint32_t)ul_raw;

        g->row_scratch[c].col_row = ((uint32_t)row << 16) | (uint32_t)c;
        g->row_scratch[c].atlas_xy = 0;
        g->row_scratch[c].fg_rgb = fg;
        g->row_scratch[c].bg_rgb = bg;
        g->row_scratch[c].flags = flags;
        g->row_scratch[c].ul_rgb = ul;
        g->row_scratch[c].has_glyph = 0;
        g->row_scratch[c].pad = 0;
    }

    int use_hb = term_font_has_harfbuzz(font) && g->shape_cps && g->shape_gids && g->shape_out &&
                 g->shape_cap >= (size_t)g->cols &&
                 (g->disable_ligatures != 2 || term_font_has_custom_features(font));
    const uint32_t RUN_ATTR_MASK = FLAG_INVERSE | FLAG_SELECTED | FLAG_SEARCH_MATCH | FLAG_SEARCH_CUR;
    const uint32_t WIDE_MASK = FLAG_WIDE_LEAD | FLAG_WIDE_TAIL | FLAG_WIDE_SPACER;
    const uint32_t PUA_MATCH_MASK = FLAG_SELECTED | FLAG_SEARCH_MATCH | FLAG_SEARCH_CUR | FLAG_UNDERLINE | FLAG_INVERSE;

    int c = 0;
    while (c < g->cols) {
        size_t base = (size_t)c * 5u;
        long raw_cp = row_data[base];
        uint32_t flags = g->row_scratch[c].flags;
        if ((flags & FLAG_WIDE_TAIL) != 0) {
            c++;
            continue;
        }
        int style = ((flags & FLAG_BOLD) ? 1 : 0) | ((flags & FLAG_ITALIC) ? 2 : 0);
        int wide = (flags & FLAG_WIDE_LEAD) != 0;

        if (raw_cp < 0) {
            size_t toff = (size_t)g->cols * 5u + (size_t)(-(raw_cp + 1));
            if (toff < row_data_len) {
                int clen = (int)row_data[toff];
                if (clen >= 1 && clen <= 16 && toff + 1u + (size_t)clen <= row_data_len) {
                    uint32_t cps[16];
                    for (int k = 0; k < clen; k++) cps[k] = (uint32_t)row_data[toff + 1u + (size_t)k];
                    if (cps[0] == 0x10EEEEu) {
                        c++;
                        continue;
                    }
                    uint16_t ax = 0, ay = 0;
                    int kind = gpu_ensure_cluster(g, font, cps, clen, style, wide, &ax, &ay);
                    g->row_scratch[c].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
                    g->row_scratch[c].has_glyph = (uint32_t)kind;
                }
            }
            c++;
            continue;
        }

        int cp = (int)raw_cp;
        if (cp <= 32 || cp == 0x10EEEE) {
            c++;
            continue;
        }

        if (!wide && is_nerd_pua(cp)) {
            int can_overflow = 0;
            if (!term_font_is_narrow_symbol(font, cp) && c + 1 < g->cols &&
                !(row == g->cur_row && (c == g->cur_col || c + 1 == g->cur_col))) {
                long next_cp = row_data[(size_t)(c + 1) * 5u];
                uint32_t next_flags = g->row_scratch[c + 1].flags;
                if ((next_cp == 32 || next_cp == 0) &&
                    g->row_scratch[c + 1].bg_rgb == g->row_scratch[c].bg_rgb &&
                    (next_flags & WIDE_MASK) == 0 &&
                    (next_flags & PUA_MATCH_MASK) == (flags & PUA_MATCH_MASK)) {
                    can_overflow = 1;
                }
            }
            uint16_t ax = 0, ay = 0;
            if (can_overflow) {
                int kind = gpu_ensure_glyph(g, font, cp, style, 1, 1, &ax, &ay);
                if (kind != TERM_GLYPH_NONE) {
                    g->row_scratch[c].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
                    g->row_scratch[c].has_glyph = (uint32_t)kind;
                    g->row_scratch[c + 1].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)(ax + g->cell_w);
                    g->row_scratch[c + 1].fg_rgb = g->row_scratch[c].fg_rgb;
                    g->row_scratch[c + 1].flags = (g->row_scratch[c + 1].flags & ~(FLAG_DIM | FLAG_BLINK | FLAG_CONCEAL)) |
                                                  (flags & (FLAG_DIM | FLAG_BLINK | FLAG_CONCEAL));
                    g->row_scratch[c + 1].has_glyph = (uint32_t)kind;
                    c += 2;
                    continue;
                }
            }
            int kind = gpu_ensure_glyph(g, font, cp, style, 0, 1, &ax, &ay);
            g->row_scratch[c].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
            g->row_scratch[c].has_glyph = (uint32_t)kind;
            c++;
            continue;
        }

        uint32_t first_gid = 0;
        if (use_hb && (flags & WIDE_MASK) == 0 && !term_sprite_has(cp) &&
            term_font_primary_has_cp(font, cp, style, &first_gid)) {
            int run_start = c;
            int run_len = 0;
            uint32_t fg0 = g->row_scratch[c].fg_rgb;
            uint32_t bg0 = g->row_scratch[c].bg_rgb;
            uint32_t attr0 = flags & RUN_ATTR_MASK;
            int solo_cursor = (g->disable_ligatures == 1 && row == g->cur_row && c == g->cur_col);

            while (c < g->cols) {
                if (run_len > 0 && g->disable_ligatures == 1 && row == g->cur_row && c == g->cur_col) break;
                long rcp = row_data[(size_t)c * 5u];
                uint32_t rf = g->row_scratch[c].flags;
                int rst = ((rf & FLAG_BOLD) ? 1 : 0) | ((rf & FLAG_ITALIC) ? 2 : 0);
                if (rcp <= 32 || (rf & WIDE_MASK) != 0 || rst != style ||
                    g->row_scratch[c].fg_rgb != fg0 || g->row_scratch[c].bg_rgb != bg0 ||
                    (rf & RUN_ATTR_MASK) != attr0 || term_sprite_has((int)rcp) || is_nerd_pua((int)rcp)) {
                    break;
                }
                uint32_t gid = 0;
                if (!term_font_primary_has_cp(font, (int)rcp, style, &gid)) break;
                g->shape_cps[run_len] = (uint32_t)rcp;
                g->shape_gids[run_len] = gid;
                run_len++;
                c++;
                if (solo_cursor) break;
            }

            if (run_len >= 2 || (run_len == 1 && term_font_has_custom_features(font))) {
                int allow_lig = (g->disable_ligatures != 2) && !solo_cursor;
                emit_shaped_run(g, font, run_start, run_len, style, allow_lig);
            } else if (run_len == 1) {
                uint16_t ax = 0, ay = 0;
                int kind = gpu_ensure_glyph(g, font, (int)g->shape_cps[0], style, 0, 0, &ax, &ay);
                g->row_scratch[run_start].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
                g->row_scratch[run_start].has_glyph = (uint32_t)kind;
            }
            continue;
        }

        uint16_t ax = 0, ay = 0;
        int kind = gpu_ensure_glyph(g, font, cp, style, wide, 0, &ax, &ay);
        g->row_scratch[c].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
        g->row_scratch[c].has_glyph = (uint32_t)kind;
        c++;
    }

    g->gl.bind_buffer(GL_ARRAY_BUFFER, g->cell_vbo);
    GLintptr byte_off = (GLintptr)((size_t)row * (size_t)g->cols * sizeof(struct gpu_cell_inst));
    GLsizeiptr byte_sz = (GLsizeiptr)((size_t)g->cols * sizeof(struct gpu_cell_inst));
    g->gl.buffer_sub_data(GL_ARRAY_BUFFER, byte_off, byte_sz, g->row_scratch);
}

void term_gpu_begin_frame(struct term_gpu *g, int slot, int bg_rgb, int opacity) {
    if (!g) return;
    if (!g->is_kms && (slot == 0 || slot == 1)) {
        g->gl.bind_framebuffer(GL_FRAMEBUFFER, g->slots[slot].fbo);
    } else {
        g->gl.bind_framebuffer(GL_FRAMEBUFFER, 0);
    }
    g->gl.viewport(0, 0, g->width, g->height);
    g->def_bg_rgb = bg_rgb;
    float a = (g->is_kms || opacity >= 100) ? 1.0f : (opacity <= 0 ? 0.0f : (float)opacity / 100.0f);
    g->bg_alpha = a;
    float r = (float)((bg_rgb >> 16) & 255) / 255.0f;
    float gr = (float)((bg_rgb >> 8) & 255) / 255.0f;
    float b = (float)(bg_rgb & 255) / 255.0f;
    g->gl.clear_color(r * a, gr * a, b * a, a);
    g->gl.clear(GL_COLOR_BUFFER_BIT);
}

void term_gpu_draw_cells_pass(
    struct term_gpu *g,
    int cur_col,
    int cur_row,
    int cur_rgb,
    int cur_mode,
    int pass
) {
    if (!g || g->cols < 1 || g->rows < 1) return;
    if (pass == 1) {
        g->gl.enable(GL_BLEND);
        g->gl.blend_func(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        g->gl.disable(GL_BLEND);
    }
    g->gl.use_program(g->cell_prog);
    g->gl.uniform2f(g->u_fb_size, (float)g->width, (float)g->height);
    g->gl.uniform2f(g->u_cell_size, (float)g->cell_w, (float)g->cell_h);

    int extra_w = g->width - g->cols * g->cell_w;
    int extra_h = g->height - g->rows * g->cell_h;
    if (extra_w < 0) extra_w = 0;
    if (extra_h < 0) extra_h = 0;
    int pad_x = g->pad_balance ? (extra_w / 2) : g->pad;
    int pad_y = g->pad_balance ? (extra_h / 2) : g->pad;
    g->gl.uniform2f(g->u_pad_origin, (float)pad_x, (float)pad_y);
    g->gl.uniform2f(g->u_grid_size, (float)g->cols, (float)g->rows);

    float min_cr = (float)g->min_contrast_x10 / 10.0f;
    float faint = (float)g->faint_pct / 100.0f;
    float gamma_exp = 100.0f / (float)g->gamma_x100;
    g->gl.uniform4f(g->u_render_opts, min_cr, faint, gamma_exp, g->pad_extend ? 1.0f : 0.0f);

    g->gl.uniform1i(g->u_atlas_tex, 0);
    g->gl.uniform1i(g->u_color_atlas_tex, 1);
    g->gl.uniform1i(g->u_pass, pass);
    int cm = cur_mode & 15;
    float blink_vis = (cur_mode & 16) ? 1.0f : 0.0f;
    g->gl.uniform4f(g->u_cursor, (float)cur_col, (float)cur_row, (float)cm, blink_vis);
    g->gl.uniform4f(
        g->u_cursor_rgb,
        (float)((cur_rgb >> 16) & 255) / 255.0f,
        (float)((cur_rgb >> 8) & 255) / 255.0f,
        (float)(cur_rgb & 255) / 255.0f,
        1.0f
    );
    g->gl.uniform4f(
        g->u_default_bg,
        (float)((g->def_bg_rgb >> 16) & 255) / 255.0f,
        (float)((g->def_bg_rgb >> 8) & 255) / 255.0f,
        (float)(g->def_bg_rgb & 255) / 255.0f,
        g->bg_alpha
    );
    g->gl.uniform4f(
        g->u_sel_bg,
        (float)((g->sel_bg_rgb >> 16) & 255) / 255.0f,
        (float)((g->sel_bg_rgb >> 8) & 255) / 255.0f,
        (float)(g->sel_bg_rgb & 255) / 255.0f,
        1.0f
    );
    if (g->sel_fg_rgb >= 0) {
        g->gl.uniform4f(
            g->u_sel_fg,
            (float)((g->sel_fg_rgb >> 16) & 255) / 255.0f,
            (float)((g->sel_fg_rgb >> 8) & 255) / 255.0f,
            (float)(g->sel_fg_rgb & 255) / 255.0f,
            1.0f
        );
    } else {
        g->gl.uniform4f(g->u_sel_fg, 0.0f, 0.0f, 0.0f, 0.0f);
    }
    if (g->gl.uniform1f) {
        g->gl.uniform1f(g->u_flip_y, g->is_kms ? -1.0f : 1.0f);
    }

    g->gl.active_texture(GL_TEXTURE0);
    g->gl.bind_texture(GL_TEXTURE_2D, g->atlas_tex);
    g->gl.active_texture(GL_TEXTURE1);
    g->gl.bind_texture(GL_TEXTURE_2D, g->color_atlas_tex);
    g->gl.active_texture(GL_TEXTURE0);
    g->gl.bind_vertex_array(g->cell_vao);
    g->gl.draw_arrays_instanced(GL_TRIANGLE_STRIP, 0, 4, g->cols * g->rows);
    if (pass == 1) g->gl.disable(GL_BLEND);
}

void term_gpu_draw_cells(struct term_gpu *g, int cur_col, int cur_row, int cur_rgb, int cur_mode) {
    term_gpu_draw_cells_pass(g, cur_col, cur_row, cur_rgb, cur_mode, 2);
}

void term_gpu_draw_rect(struct term_gpu *g, int x, int y, int w, int h, int rgb, int alpha_255) {
    if (!g || !g->gl.scissor || w < 1 || h < 1) return;
    int sy = g->is_kms ? (g->height - y - h) : y;
    float a = (alpha_255 >= 255) ? 1.0f : (alpha_255 <= 0 ? 0.0f : (float)alpha_255 / 255.0f);
    float r = (float)((rgb >> 16) & 255) / 255.0f;
    float gr = (float)((rgb >> 8) & 255) / 255.0f;
    float b = (float)(rgb & 255) / 255.0f;
    g->gl.enable(GL_SCISSOR_TEST);
    g->gl.scissor(x, sy, w, h);
    g->gl.clear_color(r * a, gr * a, b * a, a);
    g->gl.clear(GL_COLOR_BUFFER_BIT);
    g->gl.disable(GL_SCISSOR_TEST);
}

void term_gpu_draw_image(
    struct term_gpu *g,
    int x,
    int y,
    int w,
    int h,
    const long *rgba,
    unsigned long rgba_len
) {
    if (!g || !rgba || w < 1 || h < 1) return;
    size_t needed = (size_t)w * (size_t)h * 4u;
    if (rgba_len < needed) return;
    uint8_t *px = (uint8_t *)malloc(needed);
    if (!px) return;
    for (size_t i = 0; i < needed; i++) {
        long v = rgba[i];
        px[i] = v < 0 ? 0 : (v > 255 ? 255 : (uint8_t)v);
    }
    g->gl.enable(GL_BLEND);
    g->gl.blend_func(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    g->gl.use_program(g->img_prog);
    g->gl.uniform4f(g->u_img_rect, (float)x, (float)y, (float)w, (float)h);
    g->gl.uniform4f(g->u_img_uv, 0.0f, 0.0f, 1.0f, 1.0f);
    g->gl.uniform2f(g->u_img_fb, (float)g->width, (float)g->height);
    g->gl.uniform1i(g->u_img_tex, 0);
    if (g->gl.uniform1f) g->gl.uniform1f(g->u_img_flip, g->is_kms ? -1.0f : 1.0f);

    g->gl.active_texture(GL_TEXTURE0);
    g->gl.bind_texture(GL_TEXTURE_2D, g->img_tex);
    g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 4);
    g->gl.tex_image2d(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    g->gl.bind_vertex_array(g->img_vao);
    g->gl.draw_arrays(GL_TRIANGLE_STRIP, 0, 4);
    g->gl.disable(GL_BLEND);
    free(px);
}

void term_gpu_kitty_evict(struct term_gpu *g, int storage_id) {
    if (!g || storage_id <= 0) return;
    for (int i = 0; i < GPU_KITTY_TEX_CAP; i++) {
        if (g->kitty_tex[i].storage_id == storage_id) {
            if (g->kitty_tex[i].tex) g->gl.delete_textures(1, &g->kitty_tex[i].tex);
            memset(&g->kitty_tex[i], 0, sizeof(g->kitty_tex[i]));
        }
    }
}

void term_gpu_kitty_clear(struct term_gpu *g) {
    if (!g) return;
    for (int i = 0; i < GPU_KITTY_TEX_CAP; i++) {
        if (g->kitty_tex[i].tex) g->gl.delete_textures(1, &g->kitty_tex[i].tex);
        memset(&g->kitty_tex[i], 0, sizeof(g->kitty_tex[i]));
    }
}

void term_gpu_draw_kitty(
    struct term_gpu *g,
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
) {
    if (!g || !media || storage_id <= 0 || src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) return;
    if (frame_idx < 1) frame_idx = 1;
    struct term_media_frame_view view;
    if (!term_media_get_frame(media, storage_id, frame_idx, &view)) return;
    if (view.width < 1 || view.height < 1 || !view.rgba) return;

    if (src_x < 0) { src_w += src_x; src_x = 0; }
    if (src_y < 0) { src_h += src_y; src_y = 0; }
    if (src_x >= view.width || src_y >= view.height) return;
    if (src_w > view.width - src_x) src_w = view.width - src_x;
    if (src_h > view.height - src_y) src_h = view.height - src_y;
    if (src_w <= 0 || src_h <= 0) return;

    int found = -1;
    int free_i = -1;
    int lru_i = 0;
    uint64_t lru_t = UINT64_MAX;
    for (int i = 0; i < GPU_KITTY_TEX_CAP; i++) {
        if (g->kitty_tex[i].storage_id == storage_id && g->kitty_tex[i].frame_idx == frame_idx) {
            found = i;
            break;
        }
        if (g->kitty_tex[i].storage_id == 0 && free_i < 0) free_i = i;
        if (g->kitty_tex[i].last_use < lru_t) {
            lru_t = g->kitty_tex[i].last_use;
            lru_i = i;
        }
    }

    int idx = found;
    if (idx < 0) {
        idx = (free_i >= 0) ? free_i : lru_i;
        if (g->kitty_tex[idx].tex) {
            g->gl.delete_textures(1, &g->kitty_tex[idx].tex);
        }
        memset(&g->kitty_tex[idx], 0, sizeof(g->kitty_tex[idx]));
        g->kitty_tex[idx].storage_id = storage_id;
        g->kitty_tex[idx].frame_idx = frame_idx;
    }

    struct gpu_kitty_tex *slot = &g->kitty_tex[idx];
    slot->last_use = ++g->kitty_use_clock;
    g->gl.active_texture(GL_TEXTURE0);
    if (!slot->tex || slot->generation != view.generation || slot->w != view.width || slot->h != view.height) {
        if (!slot->tex) g->gl.gen_textures(1, &slot->tex);
        g->gl.bind_texture(GL_TEXTURE_2D, slot->tex);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 4);
        g->gl.tex_image2d(
            GL_TEXTURE_2D, 0, GL_RGBA8, view.width, view.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, view.rgba
        );
        slot->generation = view.generation;
        slot->w = view.width;
        slot->h = view.height;
    } else {
        g->gl.bind_texture(GL_TEXTURE_2D, slot->tex);
    }

    float u0 = (float)src_x / (float)view.width;
    float v0 = (float)src_y / (float)view.height;
    float du = (float)src_w / (float)view.width;
    float dv = (float)src_h / (float)view.height;

    g->gl.enable(GL_BLEND);
    g->gl.blend_func(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    g->gl.use_program(g->img_prog);
    g->gl.uniform4f(g->u_img_rect, (float)dst_x, (float)dst_y, (float)dst_w, (float)dst_h);
    g->gl.uniform4f(g->u_img_uv, u0, v0, du, dv);
    g->gl.uniform2f(g->u_img_fb, (float)g->width, (float)g->height);
    g->gl.uniform1i(g->u_img_tex, 0);
    if (g->gl.uniform1f) g->gl.uniform1f(g->u_img_flip, g->is_kms ? -1.0f : 1.0f);
    g->gl.bind_vertex_array(g->img_vao);
    g->gl.draw_arrays(GL_TRIANGLE_STRIP, 0, 4);
    g->gl.disable(GL_BLEND);
}

void term_gpu_draw_sized_text(
    struct term_gpu *g,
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
) {
    if (!g || !font || !utf8_text || !utf8_text[0] || box_w < 1 || box_h < 1) return;
    if (box_w > 4096) box_w = 4096;
    if (box_h > 2048) box_h = 2048;

    uint64_t h = 1469598103934665603ULL;
    h = fnv1a_step(h, (uint64_t)box_w);
    h = fnv1a_step(h, (uint64_t)box_h);
    h = fnv1a_step(h, (uint64_t)scale);
    h = fnv1a_step(h, (uint64_t)frac_n);
    h = fnv1a_step(h, (uint64_t)frac_d);
    h = fnv1a_step(h, (uint64_t)valign);
    h = fnv1a_step(h, (uint64_t)halign);
    h = fnv1a_step(h, (uint64_t)(uint32_t)fg_rgb);
    h = fnv1a_step(h, (uint64_t)(uint32_t)flags);
    h = fnv1a_step(h, (uint64_t)(uint32_t)g->faint_pct);
    h = fnv1a_step(h, (uint64_t)term_font_px_size(font));
    for (const unsigned char *p = (const unsigned char *)utf8_text; *p; p++) {
        h = fnv1a_step(h, (uint64_t)*p);
    }

    int found = -1;
    int free_i = -1;
    int lru_i = 0;
    uint64_t lru_t = UINT64_MAX;
    for (int i = 0; i < GPU_SIZED_TEX_CAP; i++) {
        if (g->sized_tex[i].used && g->sized_tex[i].key == h &&
            g->sized_tex[i].w == box_w && g->sized_tex[i].h == box_h) {
            found = i;
            break;
        }
        if (!g->sized_tex[i].used && free_i < 0) free_i = i;
        if (g->sized_tex[i].last_use < lru_t) {
            lru_t = g->sized_tex[i].last_use;
            lru_i = i;
        }
    }

    int idx = found;
    if (idx < 0) {
        size_t bytes = (size_t)box_w * (size_t)box_h * 4u;
        uint8_t *rgba = (uint8_t *)malloc(bytes);
        if (!rgba) return;
        int style = ((flags & FLAG_BOLD) ? 1 : 0) | ((flags & FLAG_ITALIC) ? 2 : 0);
        int ok = term_font_rasterize_sized_rgba(
            font, utf8_text, style, scale, frac_n, frac_d,
            valign, halign, fg_rgb, flags, g->faint_pct, rgba, box_w, box_h
        );
        if (!ok) {
            free(rgba);
            return;
        }
        idx = (free_i >= 0) ? free_i : lru_i;
        if (!g->sized_tex[idx].tex) {
            g->gl.gen_textures(1, &g->sized_tex[idx].tex);
        }
        g->gl.active_texture(GL_TEXTURE0);
        g->gl.bind_texture(GL_TEXTURE_2D, g->sized_tex[idx].tex);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 4);
        g->gl.tex_image2d(GL_TEXTURE_2D, 0, GL_RGBA8, box_w, box_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        free(rgba);
        g->sized_tex[idx].key = h;
        g->sized_tex[idx].w = box_w;
        g->sized_tex[idx].h = box_h;
        g->sized_tex[idx].used = 1;
    } else {
        g->gl.active_texture(GL_TEXTURE0);
        g->gl.bind_texture(GL_TEXTURE_2D, g->sized_tex[idx].tex);
    }

    g->sized_tex[idx].last_use = ++g->sized_use_clock;
    g->gl.enable(GL_BLEND);
    g->gl.blend_func(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    g->gl.use_program(g->img_prog);
    g->gl.uniform4f(g->u_img_rect, (float)dst_x, (float)dst_y, (float)box_w, (float)box_h);
    g->gl.uniform4f(g->u_img_uv, 0.0f, 0.0f, 1.0f, 1.0f);
    g->gl.uniform2f(g->u_img_fb, (float)g->width, (float)g->height);
    g->gl.uniform1i(g->u_img_tex, 0);
    if (g->gl.uniform1f) g->gl.uniform1f(g->u_img_flip, g->is_kms ? -1.0f : 1.0f);
    g->gl.bind_vertex_array(g->img_vao);
    g->gl.draw_arrays(GL_TRIANGLE_STRIP, 0, 4);
    g->gl.disable(GL_BLEND);
}

int term_gpu_end_frame(struct term_gpu *g, int slot) {
    (void)slot;
    if (!g) return -1;
    g->gl.finish();
    return 0;
}

static void kms_bo_destroy_cb(struct gbm_bo *bo, void *data) {
    (void)bo;
    struct kms_bo_fb *info = (struct kms_bo_fb *)data;
    if (info) {
        term_kms_rm_fb_id(info->kms, info->fb_id);
        free(info);
    }
}

int term_gpu_present_kms(struct term_gpu *g, struct term_kms *kms) {
    if (!g || !kms || !g->is_kms || !g->gbm_surf) return -1;
    if (!g->egl.swap_buffers(g->dpy, g->surf)) return -1;
    struct gbm_bo *bo = g->gbm.surface_lock_front(g->gbm_surf);
    if (!bo) return -1;

    struct kms_bo_fb *info = (struct kms_bo_fb *)g->gbm.bo_get_user_data(bo);
    if (!info) {
        uint32_t fb_id = 0;
        uint32_t stride = g->gbm.bo_get_stride(bo);
        uint32_t handle = g->gbm.bo_get_handle(bo).u32;
        if (term_kms_add_fb_handle(kms, (uint32_t)g->width, (uint32_t)g->height, stride, handle, &fb_id) != 0) {
            g->gbm.surface_release(g->gbm_surf, bo);
            return -1;
        }
        info = (struct kms_bo_fb *)calloc(1, sizeof(*info));
        if (!info) {
            term_kms_rm_fb_id(kms, fb_id);
            g->gbm.surface_release(g->gbm_surf, bo);
            return -1;
        }
        info->kms = kms;
        info->fb_id = fb_id;
        g->gbm.bo_set_user_data(bo, info, kms_bo_destroy_cb);
    }

    int rc = term_kms_flip_fb(kms, info->fb_id);
    if (g->kms_front_bo) {
        g->gbm.surface_release(g->gbm_surf, g->kms_front_bo);
    }
    g->kms_front_bo = bo;
    return rc;
}
