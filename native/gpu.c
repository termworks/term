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
#define GLYPH_CAP 8192
#define GLYPH_MASK (GLYPH_CAP - 1)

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
};

struct kms_bo_fb {
    struct term_kms *kms;
    uint32_t fb_id;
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

    GLuint cell_prog;
    GLuint cell_vao;
    GLuint cell_vbo;
    size_t cell_vbo_cap;
    struct gpu_cell_inst *row_scratch;
    size_t row_scratch_cap;

    GLint u_fb_size;
    GLint u_cell_size;
    GLint u_pad;
    GLint u_atlas_size;
    GLint u_flip_y;
    GLint u_cursor;
    GLint u_cursor_rgb;
    GLint u_default_bg;
    GLint u_atlas_tex;

    GLuint img_prog;
    GLuint img_vao;
    GLuint img_tex;
    GLint u_img_rect;
    GLint u_img_fb;
    GLint u_img_flip;
    GLint u_img_tex;

    GLuint atlas_tex;
    int atlas_x;
    int atlas_y;
    int atlas_row_h;
    struct glyph_entry glyph_tab[GLYPH_CAP];
    uint8_t *glyph_tmp;
    size_t glyph_tmp_cap;
};

static const char *CELL_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "layout(location=0) in uvec4 a_p0;\n"
    "layout(location=1) in uvec4 a_p1;\n"
    "uniform vec2 u_fb_size;\n"
    "uniform vec2 u_cell_size;\n"
    "uniform float u_pad;\n"
    "uniform float u_flip_y;\n"
    "uniform vec4 u_cursor;\n"
    "uniform vec4 u_cursor_rgb;\n"
    "uniform vec4 u_default_bg;\n"
    "out vec2 v_local;\n"
    "out vec2 v_atlas_origin;\n"
    "out vec2 v_cell_dim;\n"
    "out vec3 v_fg;\n"
    "out vec3 v_bg;\n"
    "out vec3 v_ul;\n"
    "flat out float v_bg_alpha;\n"
    "flat out uint v_flags;\n"
    "flat out uint v_has_glyph;\n"
    "flat out int v_cur_mode;\n"
    "vec3 unpack_rgb(uint c) {\n"
    "  return vec3(float((c >> 16u) & 255u), float((c >> 8u) & 255u), float(c & 255u)) / 255.0;\n"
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
    "  vec2 px = vec2(u_pad + float(col) * u_cell_size.x, u_pad + float(row) * u_cell_size.y) + corner * cdim;\n"
    "  float nx = (px.x / u_fb_size.x) * 2.0 - 1.0;\n"
    "  float ny = ((px.y / u_fb_size.y) * 2.0 - 1.0) * u_flip_y;\n"
    "  gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "  v_local = corner;\n"
    "  v_cell_dim = cdim;\n"
    "  v_atlas_origin = vec2(float(a_p0.y & 65535u), float((a_p0.y >> 16u) & 65535u));\n"
    "  vec3 fg = unpack_rgb(a_p0.z);\n"
    "  vec3 bg = unpack_rgb(a_p0.w);\n"
    "  if ((flags & 16u) != 0u) { vec3 t = fg; fg = bg; bg = t; }\n"
    "  if ((flags & 128u) != 0u) { bg = vec3(0.184, 0.259, 0.388); }\n"
    "  if ((flags & 1024u) != 0u) { bg = vec3(0.38, 0.30, 0.11); fg = vec3(0.98, 0.94, 0.80); }\n"
    "  if ((flags & 2048u) != 0u) { bg = vec3(0.88, 0.58, 0.14); fg = vec3(0.06, 0.07, 0.10); }\n"
    "  if ((flags & 2u) != 0u) { fg *= 0.667; }\n"
    "  bool is_def_bg = all(lessThan(abs(bg - u_default_bg.rgb), vec3(0.004)));\n"
    "  float bg_a = is_def_bg ? u_default_bg.a : 1.0;\n"
    "  v_cur_mode = 0;\n"
    "  if (int(col) == int(u_cursor.x) && int(row) == int(u_cursor.y)) {\n"
    "    int cm = int(u_cursor.z);\n"
    "    if (cm == 1) { bg = u_cursor_rgb.rgb; fg = vec3(0.063, 0.078, 0.110); bg_a = 1.0; }\n"
    "    else if (cm >= 2) { v_cur_mode = cm; }\n"
    "  }\n"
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
    "in vec3 v_ul;\n"
    "flat in float v_bg_alpha;\n"
    "flat in uint v_flags;\n"
    "flat in uint v_has_glyph;\n"
    "flat in int v_cur_mode;\n"
    "uniform float u_atlas_size;\n"
    "uniform vec4 u_cursor;\n"
    "uniform vec4 u_cursor_rgb;\n"
    "uniform sampler2D u_atlas_tex;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "  vec2 p = v_local * v_cell_dim;\n"
    "  float out_a = v_bg_alpha;\n"
    "  vec3 out_rgb = v_bg * v_bg_alpha;\n"
    "  bool conceal = (v_flags & 65536u) != 0u;\n"
    "  bool hide_glyph = conceal || (((v_flags & 32768u) != 0u) && (u_cursor.w < 0.5));\n"
    "  if (v_has_glyph != 0u && !hide_glyph) {\n"
    "    ivec2 max_p = max(ivec2(v_cell_dim) - ivec2(1), ivec2(0));\n"
    "    ivec2 tc = ivec2(v_atlas_origin) + clamp(ivec2(floor(p)), ivec2(0), max_p);\n"
    "    float a = texelFetch(u_atlas_tex, tc, 0).r;\n"
    "    if (a > 0.0 && a < 1.0) {\n"
    "      float fg_l = dot(v_fg, vec3(0.299, 0.587, 0.114));\n"
    "      float bg_l = dot(v_bg, vec3(0.299, 0.587, 0.114));\n"
    "      if (fg_l > bg_l) a = pow(a, 0.72);\n"
    "    }\n"
    "    out_a = mix(out_a, 1.0, a);\n"
    "    out_rgb = mix(out_rgb, v_fg, a);\n"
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
    "uniform vec2 u_img_fb;\n"
    "uniform float u_img_flip;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "  vec2 c = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));\n"
    "  vec2 px = u_img_rect.xy + c * u_img_rect.zw;\n"
    "  float nx = (px.x / u_img_fb.x) * 2.0 - 1.0;\n"
    "  float ny = ((px.y / u_img_fb.y) * 2.0 - 1.0) * u_img_flip;\n"
    "  gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "  v_uv = c;\n"
    "}\n";

static const char *IMG_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_uv;\n"
    "uniform sampler2D u_img_tex;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "  o_color = texture(u_img_tex, v_uv);\n"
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
    g->u_pad = g->gl.get_uniform_loc(g->cell_prog, "u_pad");
    g->u_atlas_size = g->gl.get_uniform_loc(g->cell_prog, "u_atlas_size");
    g->u_flip_y = g->gl.get_uniform_loc(g->cell_prog, "u_flip_y");
    g->u_cursor = g->gl.get_uniform_loc(g->cell_prog, "u_cursor");
    g->u_cursor_rgb = g->gl.get_uniform_loc(g->cell_prog, "u_cursor_rgb");
    g->u_default_bg = g->gl.get_uniform_loc(g->cell_prog, "u_default_bg");
    g->u_atlas_tex = g->gl.get_uniform_loc(g->cell_prog, "u_atlas_tex");

    g->u_img_rect = g->gl.get_uniform_loc(g->img_prog, "u_img_rect");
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
        if (g->img_tex) g->gl.delete_textures(1, &g->img_tex);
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
    size_t gsize = (size_t)cell_w * 2u * (size_t)cell_h;
    if (gsize > g->glyph_tmp_cap) {
        uint8_t *buf = (uint8_t *)realloc(g->glyph_tmp, gsize);
        if (buf) {
            g->glyph_tmp = buf;
            g->glyph_tmp_cap = gsize;
        }
    }
}

static void fill_box_rect(uint8_t *out, int w, int h, int x0, int y0, int x1, int y1, uint8_t v) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            if (v > out[y * w + x]) out[y * w + x] = v;
        }
    }
}

static int rasterize_box_u8(int cp, uint8_t *out, int w, int h) {
    memset(out, 0, (size_t)w * (size_t)h);
    int mx = w / 2;
    int my = h / 2;
    int t = (h >= 24) ? 2 : 1;
    int ht = t + 1;

    if (cp >= 0x2580 && cp <= 0x259f) {
        if (cp == 0x2580) { fill_box_rect(out, w, h, 0, 0, w, my, 255); return 1; }
        if (cp >= 0x2581 && cp <= 0x2588) {
            int k = cp - 0x2580;
            int bh = (h * k + 4) / 8;
            if (bh < 1) bh = 1;
            fill_box_rect(out, w, h, 0, h - bh, w, h, 255);
            return 1;
        }
        if (cp >= 0x2589 && cp <= 0x258f) {
            int k = 8 - (cp - 0x2588);
            int bw = (w * k + 4) / 8;
            if (bw < 1) bw = 1;
            fill_box_rect(out, w, h, 0, 0, bw, h, 255);
            return 1;
        }
        if (cp == 0x2590) { fill_box_rect(out, w, h, mx, 0, w, h, 255); return 1; }
        if (cp == 0x2591) { fill_box_rect(out, w, h, 0, 0, w, h, 64); return 1; }
        if (cp == 0x2592) { fill_box_rect(out, w, h, 0, 0, w, h, 128); return 1; }
        if (cp == 0x2593) { fill_box_rect(out, w, h, 0, 0, w, h, 192); return 1; }
        if (cp == 0x2594) { fill_box_rect(out, w, h, 0, 0, w, (h + 7) / 8, 255); return 1; }
        if (cp == 0x2595) { fill_box_rect(out, w, h, w - (w + 7) / 8, 0, w, h, 255); return 1; }
        static const uint8_t quad_mask[10] = { 4, 8, 1, 13, 9, 7, 11, 2, 6, 14 };
        if (cp >= 0x2596 && cp <= 0x259f) {
            uint8_t m = quad_mask[cp - 0x2596];
            if (m & 1) fill_box_rect(out, w, h, 0, 0, mx, my, 255);
            if (m & 2) fill_box_rect(out, w, h, mx, 0, w, my, 255);
            if (m & 4) fill_box_rect(out, w, h, 0, my, mx, h, 255);
            if (m & 8) fill_box_rect(out, w, h, mx, my, w, h, 255);
            return 1;
        }
        return 0;
    }

    if (cp >= 0x2800 && cp <= 0x28ff) {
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
                fill_box_rect(out, w, h, px, py, px + dw, py + dh, 255);
            }
        }
        return 1;
    }

    if (cp == 0xe0b0 || cp == 0xe0b2) {
        for (int y = 0; y < h; y++) {
            float d = fabsf((float)y + 0.5f - (float)h * 0.5f) / ((float)h * 0.5f);
            int span = (int)((1.0f - d) * (float)w + 0.5f);
            if (cp == 0xe0b0) fill_box_rect(out, w, h, 0, y, span, y + 1, 255);
            else fill_box_rect(out, w, h, w - span, y, w, y + 1, 255);
        }
        return 1;
    }

    if (cp < 0x2500 || cp > 0x257f) return 0;

    int l = 0, r = 0, u = 0, d = 0;
    switch (cp) {
        case 0x2500: l = 1; r = 1; break;
        case 0x2501: l = 2; r = 2; break;
        case 0x2502: u = 1; d = 1; break;
        case 0x2503: u = 2; d = 2; break;
        case 0x250c: case 0x256d: r = 1; d = 1; break;
        case 0x250f: r = 2; d = 2; break;
        case 0x2510: case 0x256e: l = 1; d = 1; break;
        case 0x2513: l = 2; d = 2; break;
        case 0x2514: case 0x2570: r = 1; u = 1; break;
        case 0x2517: r = 2; u = 2; break;
        case 0x2518: case 0x256f: l = 1; u = 1; break;
        case 0x251b: l = 2; u = 2; break;
        case 0x251c: u = 1; d = 1; r = 1; break;
        case 0x2523: u = 2; d = 2; r = 2; break;
        case 0x2524: u = 1; d = 1; l = 1; break;
        case 0x252b: u = 2; d = 2; l = 2; break;
        case 0x252c: l = 1; r = 1; d = 1; break;
        case 0x2533: l = 2; r = 2; d = 2; break;
        case 0x2534: l = 1; r = 1; u = 1; break;
        case 0x253b: l = 2; r = 2; u = 2; break;
        case 0x253c: l = 1; r = 1; u = 1; d = 1; break;
        case 0x254b: l = 2; r = 2; u = 2; d = 2; break;
        case 0x2550: l = 3; r = 3; break;
        case 0x2551: u = 3; d = 3; break;
        case 0x2554: r = 3; d = 3; break;
        case 0x2557: l = 3; d = 3; break;
        case 0x255a: r = 3; u = 3; break;
        case 0x255d: l = 3; u = 3; break;
        case 0x2560: u = 3; d = 3; r = 3; break;
        case 0x2563: u = 3; d = 3; l = 3; break;
        case 0x2566: l = 3; r = 3; d = 3; break;
        case 0x2569: l = 3; r = 3; u = 3; break;
        case 0x256c: l = 3; r = 3; u = 3; d = 3; break;
        case 0x2574: l = 1; break;
        case 0x2575: u = 1; break;
        case 0x2576: r = 1; break;
        case 0x2577: d = 1; break;
        case 0x2578: l = 2; break;
        case 0x2579: u = 2; break;
        case 0x257a: r = 2; break;
        case 0x257b: d = 2; break;
        default: return 0;
    }

    int ox = (w >= 8) ? 2 : 1;
    int oy = (h >= 12) ? 2 : 1;
    if (l == 1) fill_box_rect(out, w, h, 0, my, mx + t, my + t, 255);
    if (l == 2) fill_box_rect(out, w, h, 0, my, mx + ht, my + ht, 255);
    if (l == 3) {
        fill_box_rect(out, w, h, 0, my - oy, mx + ox, my - oy + t, 255);
        fill_box_rect(out, w, h, 0, my + oy, mx + ox, my + oy + t, 255);
    }
    if (r == 1) fill_box_rect(out, w, h, mx, my, w, my + t, 255);
    if (r == 2) fill_box_rect(out, w, h, mx, my, w, my + ht, 255);
    if (r == 3) {
        fill_box_rect(out, w, h, mx - ox, my - oy, w, my - oy + t, 255);
        fill_box_rect(out, w, h, mx - ox, my + oy, w, my + oy + t, 255);
    }
    if (u == 1) fill_box_rect(out, w, h, mx, 0, mx + t, my + t, 255);
    if (u == 2) fill_box_rect(out, w, h, mx, 0, mx + ht, my + ht, 255);
    if (u == 3) {
        fill_box_rect(out, w, h, mx - ox, 0, mx - ox + t, my + oy, 255);
        fill_box_rect(out, w, h, mx + ox, 0, mx + ox + t, my + oy, 255);
    }
    if (d == 1) fill_box_rect(out, w, h, mx, my, mx + t, h, 255);
    if (d == 2) fill_box_rect(out, w, h, mx, my, mx + ht, h, 255);
    if (d == 3) {
        fill_box_rect(out, w, h, mx - ox, my - oy, mx - ox + t, h, 255);
        fill_box_rect(out, w, h, mx + ox, my - oy, mx + ox + t, h, 255);
    }
    return 1;
}

static int gpu_ensure_glyph(struct term_gpu *g, struct term_font *font, int cp, int style, int wide, uint16_t *ax, uint16_t *ay) {
    uint64_t key = ((uint64_t)(uint32_t)cp << 3) | (uint64_t)((wide ? 4 : 0) | (style & 3));
    uint32_t slot = (uint32_t)((key * 2654435761ULL) & GLYPH_MASK);
    int gw = wide ? (g->cell_w * 2) : g->cell_w;
    for (int probe = 0; probe < 32; probe++) {
        uint32_t idx = (slot + (uint32_t)probe) & GLYPH_MASK;
        if (!g->glyph_tab[idx].used) {
            if (!g->glyph_tmp || gw < 1 || g->cell_h < 1) return 0;
            int ok = 0;
            if (!wide && ((cp >= 0x2500 && cp <= 0x259f) || (cp >= 0x2800 && cp <= 0x28ff) ||
                          cp == 0xe0b0 || cp == 0xe0b2)) {
                ok = rasterize_box_u8(cp, g->glyph_tmp, gw, g->cell_h);
            }
            if (!ok && font) {
                ok = term_font_rasterize_u8(font, cp, style, g->glyph_tmp, gw, g->cell_h);
            }
            if (!ok) return 0;

            if (g->atlas_x + gw > ATLAS_SIZE) {
                g->atlas_x = 0;
                g->atlas_y += g->atlas_row_h;
                g->atlas_row_h = 0;
            }
            if (g->atlas_y + g->cell_h > ATLAS_SIZE) {
                term_gpu_clear_atlas(g);
                idx = slot;
            }
            uint16_t gx = (uint16_t)g->atlas_x;
            uint16_t gy = (uint16_t)g->atlas_y;
            g->atlas_x += gw;
            if (g->cell_h > g->atlas_row_h) g->atlas_row_h = g->cell_h;

            g->gl.bind_texture(GL_TEXTURE_2D, g->atlas_tex);
            g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 1);
            g->gl.tex_sub_image2d(GL_TEXTURE_2D, 0, gx, gy, gw, g->cell_h, GL_RED, GL_UNSIGNED_BYTE, g->glyph_tmp);

            g->glyph_tab[idx].key = key;
            g->glyph_tab[idx].ax = gx;
            g->glyph_tab[idx].ay = gy;
            g->glyph_tab[idx].used = 1;
            *ax = gx;
            *ay = gy;
            return 1;
        }
        if (g->glyph_tab[idx].key == key) {
            *ax = g->glyph_tab[idx].ax;
            *ay = g->glyph_tab[idx].ay;
            return 1;
        }
    }
    return 0;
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
        int cp = (int)row_data[base];
        uint32_t fg = (uint32_t)row_data[base + 1];
        uint32_t bg = (uint32_t)row_data[base + 2];
        uint32_t flags = (uint32_t)row_data[base + 3];
        long ul_raw = row_data[base + 4];
        uint32_t ul = ul_raw < 0 ? 0xFFFFFFFFu : (uint32_t)ul_raw;

        uint16_t ax = 0, ay = 0;
        uint32_t has_g = 0;
        if (cp != 32 && cp != 0 && (flags & FLAG_WIDE_TAIL) == 0) {
            int style = ((flags & FLAG_BOLD) ? 1 : 0) | ((flags & FLAG_ITALIC) ? 2 : 0);
            int wide = (flags & FLAG_WIDE_LEAD) != 0;
            if (gpu_ensure_glyph(g, font, cp, style, wide, &ax, &ay)) {
                has_g = 1;
            }
        }
        g->row_scratch[c].col_row = ((uint32_t)row << 16) | (uint32_t)c;
        g->row_scratch[c].atlas_xy = ((uint32_t)ay << 16) | (uint32_t)ax;
        g->row_scratch[c].fg_rgb = fg;
        g->row_scratch[c].bg_rgb = bg;
        g->row_scratch[c].flags = flags;
        g->row_scratch[c].ul_rgb = ul;
        g->row_scratch[c].has_glyph = has_g;
        g->row_scratch[c].pad = 0;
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

void term_gpu_draw_cells(struct term_gpu *g, int cur_col, int cur_row, int cur_rgb, int cur_mode) {
    if (!g || g->cols < 1 || g->rows < 1) return;
    g->gl.disable(GL_BLEND);
    g->gl.use_program(g->cell_prog);
    g->gl.uniform2f(g->u_fb_size, (float)g->width, (float)g->height);
    g->gl.uniform2f(g->u_cell_size, (float)g->cell_w, (float)g->cell_h);
    g->gl.uniform1i(g->u_atlas_tex, 0);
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
    if (g->gl.uniform1f) {
        g->gl.uniform1f(g->u_pad, (float)g->pad);
        g->gl.uniform1f(g->u_atlas_size, (float)ATLAS_SIZE);
        g->gl.uniform1f(g->u_flip_y, g->is_kms ? -1.0f : 1.0f);
    }

    g->gl.active_texture(GL_TEXTURE0);
    g->gl.bind_texture(GL_TEXTURE_2D, g->atlas_tex);
    g->gl.bind_vertex_array(g->cell_vao);
    g->gl.draw_arrays_instanced(GL_TRIANGLE_STRIP, 0, 4, g->cols * g->rows);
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
    g->gl.blend_func(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    g->gl.use_program(g->img_prog);
    g->gl.uniform4f(g->u_img_rect, (float)x, (float)y, (float)w, (float)h);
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
