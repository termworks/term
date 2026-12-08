#define _GNU_SOURCE
#include "gpu_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_SHADER_FILE_BYTES (1024u * 1024u)

static int64_t monotonic_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
}

GLuint gpu_compile_shader(struct gl_api *gl, GLenum type, const char *src, const char *label) {
    GLuint s = gl->create_shader(type);
    if (!s) return 0;
    gl->shader_source(s, 1, &src, NULL);
    gl->compile_shader(s);
    GLint ok = 0;
    gl->get_shaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        if (label && gl->get_shader_info_log) {
            char log[1024];
            GLsizei n = 0;
            gl->get_shader_info_log(s, (GLsizei)sizeof(log) - 1, &n, log);
            log[n > 0 ? n : 0] = '\0';
            fprintf(stderr, "term: shader compile error (%s): %s\n", label, log);
        }
        gl->delete_shader(s);
        return 0;
    }
    return s;
}

GLuint gpu_build_program(struct gl_api *gl, const char *vs_src, const char *fs_src, const char *label) {
    GLuint vs = gpu_compile_shader(gl, GL_VERTEX_SHADER, vs_src, label);
    if (!vs) return 0;
    GLuint fs = gpu_compile_shader(gl, GL_FRAGMENT_SHADER, fs_src, label);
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
        if (label && gl->get_program_info_log) {
            char log[1024];
            GLsizei n = 0;
            gl->get_program_info_log(p, (GLsizei)sizeof(log) - 1, &n, log);
            log[n > 0 ? n : 0] = '\0';
            fprintf(stderr, "term: shader link error (%s): %s\n", label, log);
        }
        gl->delete_program(p);
        return 0;
    }
    return p;
}

float gpu_effective_flip_y(const struct term_gpu *g) {
    if (!g) return 1.0f;
    if ((g->shader_count > 0 && g->fbo_scene != 0) || g->is_kms) return -1.0f;
    return 1.0f;
}

static const char *FULLSCREEN_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "void main() {\n"
    "  vec2 c = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));\n"
    "  gl_Position = vec4(c * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char *TRAIL_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform vec2 u_trail_pts[4];\n"
    "uniform vec2 u_trail_fb;\n"
    "uniform float u_trail_flip;\n"
    "void main() {\n"
    "  vec2 px = u_trail_pts[gl_VertexID & 3];\n"
    "  float nx = (px.x / u_trail_fb.x) * 2.0 - 1.0;\n"
    "  float ny = ((px.y / u_trail_fb.y) * 2.0 - 1.0) * u_trail_flip;\n"
    "  gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "}\n";

static const char *TRAIL_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform vec4 u_trail_color;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "  o_color = vec4(u_trail_color.rgb * u_trail_color.a, u_trail_color.a);\n"
    "}\n";

static const char *BG_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform float u_bg_flip;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "  vec2 c = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));\n"
    "  float nx = c.x * 2.0 - 1.0;\n"
    "  float ny = (c.y * 2.0 - 1.0) * u_bg_flip;\n"
    "  gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "  v_uv = c;\n"
    "}\n";

static const char *BG_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_uv;\n"
    "uniform vec2 u_bg_fb;\n"
    "uniform vec2 u_bg_img_size;\n"
    "uniform int u_bg_layout;\n"
    "uniform sampler2D u_bg_tex;\n"
    "uniform vec4 u_bg_def_bg;\n"
    "uniform vec2 u_bg_opts;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "  vec2 frag = v_uv * u_bg_fb;\n"
    "  vec2 uv = v_uv;\n"
    "  if (u_bg_layout == 0) {\n"
    "    float s = min(u_bg_fb.x / u_bg_img_size.x, u_bg_fb.y / u_bg_img_size.y);\n"
    "    vec2 scaled = u_bg_img_size * s;\n"
    "    vec2 off = (u_bg_fb - scaled) * 0.5;\n"
    "    uv = (frag - off) / scaled;\n"
    "    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) discard;\n"
    "  } else if (u_bg_layout == 1) {\n"
    "    float s = max(u_bg_fb.x / u_bg_img_size.x, u_bg_fb.y / u_bg_img_size.y);\n"
    "    vec2 scaled = u_bg_img_size * s;\n"
    "    vec2 off = (u_bg_fb - scaled) * 0.5;\n"
    "    uv = (frag - off) / scaled;\n"
    "  } else if (u_bg_layout == 3) {\n"
    "    uv = frag / u_bg_img_size;\n"
    "  }\n"
    "  vec4 tex = texture(u_bg_tex, uv);\n"
    "  vec3 rgb = mix(tex.rgb, u_bg_def_bg.rgb, u_bg_opts.y);\n"
    "  float a = tex.a * u_bg_opts.x * u_bg_def_bg.a;\n"
    "  o_color = vec4(rgb * a, a);\n"
    "}\n";

static const char *BLEND_RECT_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform vec4 u_br_rect;\n"
    "uniform vec2 u_br_fb;\n"
    "uniform float u_br_flip;\n"
    "void main() {\n"
    "  vec2 c = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));\n"
    "  vec2 px = u_br_rect.xy + c * u_br_rect.zw;\n"
    "  float nx = (px.x / u_br_fb.x) * 2.0 - 1.0;\n"
    "  float ny = ((px.y / u_br_fb.y) * 2.0 - 1.0) * u_br_flip;\n"
    "  gl_Position = vec4(nx, ny, 0.0, 1.0);\n"
    "}\n";

static const char *BLEND_RECT_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform vec4 u_br_color;\n"
    "out vec4 o_color;\n"
    "void main() {\n"
    "  o_color = vec4(u_br_color.rgb * u_br_color.a, u_br_color.a);\n"
    "}\n";

void gpu_shaders_init_defaults(struct term_gpu *g) {
    g->inactive_text_alpha_pct = 100;
    g->focused = 1;
    g->cursor_opacity_pct = 100;
    g->cursor_invert_fg_bg = 0;
    g->cursor_text_rgb = -1;
    g->mark_rgb[0] = 0x9ece6a;
    g->mark_rgb[1] = 0x7aa2f7;
    g->mark_rgb[2] = 0xbb9af7;
    for (int i = 0; i < 7; i++) g->trans_bg[i] = -1;
    g->shader_anim_mode = 1;
    g->trail_decay_fast_ms = 100;
    g->trail_decay_slow_ms = 400;
    g->trail_start_threshold = 2;
    g->bg_layout = 1;
    g->bg_opacity_pct = 100;
    g->bg_tint_pct = 0;
    static const int def16[16] = {
        0x1b1e28, 0xe06c75, 0x98c379, 0xe5c07b, 0x61afef, 0xc678dd, 0x56b6c2, 0xd8dee9,
        0x4c566a, 0xf07178, 0xb5e890, 0xffcb6b, 0x82aaff, 0xdda0dd, 0x89ddff, 0xedf2f7
    };
    for (int i = 0; i < 16; i++) {
        g->palette16[i * 3 + 0] = (float)((def16[i] >> 16) & 255) / 255.0f;
        g->palette16[i * 3 + 1] = (float)((def16[i] >> 8) & 255) / 255.0f;
        g->palette16[i * 3 + 2] = (float)(def16[i] & 255) / 255.0f;
    }
}

int gpu_shaders_init_gl(struct term_gpu *g) {
    g->trail_prog = gpu_build_program(&g->gl, TRAIL_VS, TRAIL_FS, "cursor_trail");
    g->bg_prog = gpu_build_program(&g->gl, BG_VS, BG_FS, "bg_image");
    g->blend_rect_prog = gpu_build_program(&g->gl, BLEND_RECT_VS, BLEND_RECT_FS, "blend_rect");
    if (!g->trail_prog || !g->bg_prog || !g->blend_rect_prog) return 0;

    g->u_trail_pts = g->gl.get_uniform_loc(g->trail_prog, "u_trail_pts");
    g->u_trail_fb = g->gl.get_uniform_loc(g->trail_prog, "u_trail_fb");
    g->u_trail_flip = g->gl.get_uniform_loc(g->trail_prog, "u_trail_flip");
    g->u_trail_color = g->gl.get_uniform_loc(g->trail_prog, "u_trail_color");

    g->u_bg_fb = g->gl.get_uniform_loc(g->bg_prog, "u_bg_fb");
    g->u_bg_img_size = g->gl.get_uniform_loc(g->bg_prog, "u_bg_img_size");
    g->u_bg_layout = g->gl.get_uniform_loc(g->bg_prog, "u_bg_layout");
    g->u_bg_flip = g->gl.get_uniform_loc(g->bg_prog, "u_bg_flip");
    g->u_bg_tex = g->gl.get_uniform_loc(g->bg_prog, "u_bg_tex");
    g->u_bg_def_bg = g->gl.get_uniform_loc(g->bg_prog, "u_bg_def_bg");
    g->u_bg_opts = g->gl.get_uniform_loc(g->bg_prog, "u_bg_opts");

    g->u_br_rect = g->gl.get_uniform_loc(g->blend_rect_prog, "u_br_rect");
    g->u_br_fb = g->gl.get_uniform_loc(g->blend_rect_prog, "u_br_fb");
    g->u_br_flip = g->gl.get_uniform_loc(g->blend_rect_prog, "u_br_flip");
    g->u_br_color = g->gl.get_uniform_loc(g->blend_rect_prog, "u_br_color");
    return 1;
}

static void gpu_free_scene_fbos(struct term_gpu *g) {
    if (g->fbo_scene) { g->gl.delete_framebuffers(1, &g->fbo_scene); g->fbo_scene = 0; }
    if (g->tex_scene) { g->gl.delete_textures(1, &g->tex_scene); g->tex_scene = 0; }
    for (int i = 0; i < 2; i++) {
        if (g->fbo_post[i]) { g->gl.delete_framebuffers(1, &g->fbo_post[i]); g->fbo_post[i] = 0; }
        if (g->tex_post[i]) { g->gl.delete_textures(1, &g->tex_post[i]); g->tex_post[i] = 0; }
    }
    g->fbo_w = 0;
    g->fbo_h = 0;
}

static void gpu_free_custom_shaders(struct term_gpu *g) {
    for (int i = 0; i < g->shader_count; i++) {
        if (g->shaders[i].prog) {
            g->gl.delete_program(g->shaders[i].prog);
            g->shaders[i].prog = 0;
        }
    }
    g->shader_count = 0;
}

void gpu_shaders_free(struct term_gpu *g) {
    if (!g) return;
    gpu_free_scene_fbos(g);
    gpu_free_custom_shaders(g);
    if (g->bg_tex) { g->gl.delete_textures(1, &g->bg_tex); g->bg_tex = 0; }
    if (g->trail_prog) { g->gl.delete_program(g->trail_prog); g->trail_prog = 0; }
    if (g->bg_prog) { g->gl.delete_program(g->bg_prog); g->bg_prog = 0; }
    if (g->blend_rect_prog) { g->gl.delete_program(g->blend_rect_prog); g->blend_rect_prog = 0; }
    free(g->shader_paths_cache);
    g->shader_paths_cache = NULL;
    free(g->bg_img_path);
    g->bg_img_path = NULL;
}

void gpu_shaders_on_resize(struct term_gpu *g) {
    if (!g) return;
    gpu_free_scene_fbos(g);
}

static int alloc_rgba_fbo(struct term_gpu *g, int w, int h, GLuint *out_fbo, GLuint *out_tex) {
    g->gl.gen_textures(1, out_tex);
    g->gl.bind_texture(GL_TEXTURE_2D, *out_tex);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    g->gl.tex_image2d(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    g->gl.gen_framebuffers(1, out_fbo);
    g->gl.bind_framebuffer(GL_FRAMEBUFFER, *out_fbo);
    g->gl.fb_tex2d(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *out_tex, 0);
    GLenum st = g->gl.check_fb_status(GL_FRAMEBUFFER);
    g->gl.bind_framebuffer(GL_FRAMEBUFFER, 0);
    return st == GL_FRAMEBUFFER_COMPLETE;
}

static int gpu_ensure_scene_fbos(struct term_gpu *g) {
    if (g->shader_count <= 0) return 0;
    if (g->fbo_scene && g->fbo_w == g->width && g->fbo_h == g->height) return 1;
    gpu_free_scene_fbos(g);
    if (g->width < 1 || g->height < 1) return 0;
    if (!alloc_rgba_fbo(g, g->width, g->height, &g->fbo_scene, &g->tex_scene) ||
        !alloc_rgba_fbo(g, g->width, g->height, &g->fbo_post[0], &g->tex_post[0]) ||
        !alloc_rgba_fbo(g, g->width, g->height, &g->fbo_post[1], &g->tex_post[1])) {
        gpu_free_scene_fbos(g);
        return 0;
    }
    g->fbo_w = g->width;
    g->fbo_h = g->height;
    return 1;
}

static char *read_text_file(const char *path, size_t *out_len) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return NULL;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 ||
        (size_t)st.st_size > MAX_SHADER_FILE_BYTES) {
        close(fd);
        return NULL;
    }
    size_t len = (size_t)st.st_size;
    char *buf = (char *)malloc(len + 1u);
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
    buf[len] = '\0';
    if (out_len) *out_len = len;
    return buf;
}

static const char *SHADERTOY_PREFIX =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform vec3 iResolution;\n"
    "uniform float iTime;\n"
    "uniform float iTimeDelta;\n"
    "uniform int iFrame;\n"
    "uniform sampler2D iChannel0;\n"
    "uniform vec4 iCurrentCursor;\n"
    "uniform vec4 iPreviousCursor;\n"
    "uniform vec4 iCurrentCursorColor;\n"
    "uniform vec4 iPreviousCursorColor;\n"
    "uniform float iTimeCursorChange;\n"
    "uniform int iFocus;\n"
    "uniform vec3 iPalette[16];\n"
    "uniform vec4 iBackgroundColor;\n"
    "out vec4 _term_frag_out;\n"
    "#line 1\n";

static const char *SHADERTOY_SUFFIX =
    "\nvoid main() {\n"
    "  vec4 _c = vec4(0.0);\n"
    "  mainImage(_c, gl_FragCoord.xy);\n"
    "  _term_frag_out = _c;\n"
    "}\n";

static int compile_shadertoy_file(struct term_gpu *g, const char *path, struct gpu_custom_shader *out) {
    size_t flen = 0;
    char *src = read_text_file(path, &flen);
    if (!src) {
        fprintf(stderr, "term: unable to read shader file: %s\n", path);
        return 0;
    }
    /* Strip any leading #version directive so wrapper header stays valid. */
    const char *body = src;
    while (*body == ' ' || *body == '\t' || *body == '\r' || *body == '\n') body++;
    if (strncmp(body, "#version", 8) == 0) {
        while (*body && *body != '\n') body++;
        if (*body == '\n') body++;
    } else {
        body = src;
    }
    size_t plen = strlen(SHADERTOY_PREFIX);
    size_t blen = strlen(body);
    size_t slen = strlen(SHADERTOY_SUFFIX);
    char *wrapped = (char *)malloc(plen + blen + slen + 1u);
    if (!wrapped) {
        free(src);
        return 0;
    }
    memcpy(wrapped, SHADERTOY_PREFIX, plen);
    memcpy(wrapped + plen, body, blen);
    memcpy(wrapped + plen + blen, SHADERTOY_SUFFIX, slen + 1u);
    free(src);

    GLuint prog = gpu_build_program(&g->gl, FULLSCREEN_VS, wrapped, path);
    free(wrapped);
    if (!prog) return 0;

    memset(out, 0, sizeof(*out));
    out->prog = prog;
    out->u_res = g->gl.get_uniform_loc(prog, "iResolution");
    out->u_time = g->gl.get_uniform_loc(prog, "iTime");
    out->u_time_delta = g->gl.get_uniform_loc(prog, "iTimeDelta");
    out->u_frame = g->gl.get_uniform_loc(prog, "iFrame");
    out->u_channel0 = g->gl.get_uniform_loc(prog, "iChannel0");
    out->u_cur_cursor = g->gl.get_uniform_loc(prog, "iCurrentCursor");
    out->u_prev_cursor = g->gl.get_uniform_loc(prog, "iPreviousCursor");
    out->u_cur_cursor_color = g->gl.get_uniform_loc(prog, "iCurrentCursorColor");
    out->u_prev_cursor_color = g->gl.get_uniform_loc(prog, "iPreviousCursorColor");
    out->u_time_cursor_change = g->gl.get_uniform_loc(prog, "iTimeCursorChange");
    out->u_focus = g->gl.get_uniform_loc(prog, "iFocus");
    out->u_palette = g->gl.get_uniform_loc(prog, "iPalette");
    out->u_bg_color = g->gl.get_uniform_loc(prog, "iBackgroundColor");
    return 1;
}

int term_gpu_set_shaders(struct term_gpu *g, const char *paths_nl, int anim_mode) {
    if (!g) return -1;
    if (anim_mode < 0) anim_mode = 0;
    if (anim_mode > 2) anim_mode = 2;
    g->shader_anim_mode = anim_mode;

    const char *spec = paths_nl ? paths_nl : "";
    if (g->shader_paths_cache && strcmp(g->shader_paths_cache, spec) == 0) {
        return g->shader_count;
    }

    char *copy = strdup(spec);
    if (!copy) return -1;
    free(g->shader_paths_cache);
    g->shader_paths_cache = copy;

    gpu_free_custom_shaders(g);
    if (!spec[0]) {
        gpu_free_scene_fbos(g);
        return 0;
    }

    const char *p = spec;
    while (*p && g->shader_count < GPU_MAX_CUSTOM_SHADERS) {
        const char *ls = p;
        while (*p && *p != '\n') p++;
        const char *le = p;
        if (*p == '\n') p++;
        while (ls < le && (*ls == ' ' || *ls == '\t' || *ls == '\r')) ls++;
        while (le > ls && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
        if (ls >= le) continue;
        char path[1024];
        size_t n = (size_t)(le - ls);
        if (n >= sizeof(path)) n = sizeof(path) - 1u;
        memcpy(path, ls, n);
        path[n] = '\0';
        struct gpu_custom_shader cs;
        if (compile_shadertoy_file(g, path, &cs)) {
            g->shaders[g->shader_count++] = cs;
        }
    }
    g->shader_start_ns = monotonic_ns();
    g->shader_last_ns = g->shader_start_ns;
    g->shader_frame = 0;
    if (g->shader_count == 0) {
        gpu_free_scene_fbos(g);
    }
    return g->shader_count;
}

int term_gpu_set_bg_image(struct term_gpu *g, const char *path, int layout, int opacity_pct, int tint_pct) {
    if (!g) return -1;
    if (layout < 0) layout = 0;
    if (layout > 3) layout = 3;
    if (opacity_pct < 0) opacity_pct = 0;
    if (opacity_pct > 100) opacity_pct = 100;
    if (tint_pct < 0) tint_pct = 0;
    if (tint_pct > 100) tint_pct = 100;
    g->bg_layout = layout;
    g->bg_opacity_pct = opacity_pct;
    g->bg_tint_pct = tint_pct;

    const char *p = path ? path : "";
    if (!p[0]) {
        if (g->bg_tex) {
            g->gl.delete_textures(1, &g->bg_tex);
            g->bg_tex = 0;
        }
        g->bg_img_w = 0;
        g->bg_img_h = 0;
        free(g->bg_img_path);
        g->bg_img_path = NULL;
        return 0;
    }

    if (g->bg_img_path && strcmp(g->bg_img_path, p) == 0) {
        if (!g->bg_tex) return -1;
        GLint wrap = (layout == 3) ? GL_REPEAT : GL_CLAMP_TO_EDGE;
        g->gl.bind_texture(GL_TEXTURE_2D, g->bg_tex);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
        g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
        return 1;
    }

    int w = 0, h = 0;
    uint8_t *rgba = term_media_decode_file_rgba(p, &w, &h);
    if (!rgba || w < 1 || h < 1) {
        free(rgba);
        if (g->bg_tex) {
            g->gl.delete_textures(1, &g->bg_tex);
            g->bg_tex = 0;
        }
        g->bg_img_w = 0;
        g->bg_img_h = 0;
        free(g->bg_img_path);
        g->bg_img_path = strdup(p);
        return -1;
    }
    if (!g->bg_tex) g->gl.gen_textures(1, &g->bg_tex);
    GLint wrap = (layout == 3) ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    g->gl.active_texture(GL_TEXTURE0);
    g->gl.bind_texture(GL_TEXTURE_2D, g->bg_tex);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    g->gl.tex_parami(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    g->gl.pixel_storei(GL_UNPACK_ALIGNMENT, 4);
    g->gl.tex_image2d(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    free(rgba);

    g->bg_img_w = w;
    g->bg_img_h = h;
    free(g->bg_img_path);
    g->bg_img_path = strdup(p);
    return 1;
}

int term_gpu_has_bg_image(const struct term_gpu *g) {
    return (g && g->bg_tex != 0 && g->bg_img_w > 0 && g->bg_img_h > 0) ? 1 : 0;
}

void term_gpu_set_visual_opts(
    struct term_gpu *g,
    int inactive_text_alpha_pct,
    int focused,
    int cursor_opacity_pct,
    int cursor_invert_fg_bg,
    int cursor_text_rgb
) {
    if (!g) return;
    if (inactive_text_alpha_pct < 10) inactive_text_alpha_pct = 10;
    if (inactive_text_alpha_pct > 100) inactive_text_alpha_pct = 100;
    if (cursor_opacity_pct < 0) cursor_opacity_pct = 0;
    if (cursor_opacity_pct > 100) cursor_opacity_pct = 100;
    g->inactive_text_alpha_pct = inactive_text_alpha_pct;
    g->focused = focused ? 1 : 0;
    g->cursor_opacity_pct = cursor_opacity_pct;
    g->cursor_invert_fg_bg = cursor_invert_fg_bg ? 1 : 0;
    g->cursor_text_rgb = (cursor_text_rgb >= 0) ? (cursor_text_rgb & 0xFFFFFF) : -1;
}

void term_gpu_set_marker_colors(struct term_gpu *g, int m1_rgb, int m2_rgb, int m3_rgb) {
    if (!g) return;
    g->mark_rgb[0] = (m1_rgb >= 0) ? (m1_rgb & 0xFFFFFF) : 0x9ece6a;
    g->mark_rgb[1] = (m2_rgb >= 0) ? (m2_rgb & 0xFFFFFF) : 0x7aa2f7;
    g->mark_rgb[2] = (m3_rgb >= 0) ? (m3_rgb & 0xFFFFFF) : 0xbb9af7;
}

void term_gpu_set_trans_bg(struct term_gpu *g, int c0, int c1, int c2, int c3, int c4, int c5, int c6) {
    if (!g) return;
    g->trans_bg[0] = c0;
    g->trans_bg[1] = c1;
    g->trans_bg[2] = c2;
    g->trans_bg[3] = c3;
    g->trans_bg[4] = c4;
    g->trans_bg[5] = c5;
    g->trans_bg[6] = c6;
}

void term_gpu_set_palette16(struct term_gpu *g, const long *pal16, unsigned long pal16_len) {
    if (!g || !pal16) return;
    unsigned long n = pal16_len < 16u ? pal16_len : 16u;
    for (unsigned long i = 0; i < n; i++) {
        int rgb = (int)(pal16[i] & 0xFFFFFFL);
        g->palette16[i * 3u + 0u] = (float)((rgb >> 16) & 255) / 255.0f;
        g->palette16[i * 3u + 1u] = (float)((rgb >> 8) & 255) / 255.0f;
        g->palette16[i * 3u + 2u] = (float)(rgb & 255) / 255.0f;
    }
}

void term_gpu_set_cursor_trail(
    struct term_gpu *g,
    int trail_ms,
    int decay_fast_ms,
    int decay_slow_ms,
    int start_threshold
) {
    if (!g) return;
    if (trail_ms < 0) trail_ms = 0;
    if (decay_fast_ms < 10) decay_fast_ms = 10;
    if (decay_slow_ms < decay_fast_ms) decay_slow_ms = decay_fast_ms;
    if (start_threshold < 0) start_threshold = 0;
    g->trail_ms = trail_ms;
    g->trail_decay_fast_ms = decay_fast_ms;
    g->trail_decay_slow_ms = decay_slow_ms;
    g->trail_start_threshold = start_threshold;
    if (trail_ms == 0) g->trail_active = 0;
}

int term_gpu_needs_anim(const struct term_gpu *g) {
    if (!g) return 0;
    if (g->trail_active) return 1;
    if (g->shader_count > 0) {
        if (g->shader_anim_mode == 2) return 1;
        if (g->shader_anim_mode == 1 && g->focused) return 1;
    }
    return 0;
}

void term_gpu_draw_rect_blend(struct term_gpu *g, int x, int y, int w, int h, int rgb, int alpha_255) {
    if (!g || !g->blend_rect_prog || w < 1 || h < 1 || alpha_255 <= 0) return;
    float a = (alpha_255 >= 255) ? 1.0f : ((float)alpha_255 / 255.0f);
    float r = (float)((rgb >> 16) & 255) / 255.0f;
    float gr = (float)((rgb >> 8) & 255) / 255.0f;
    float b = (float)(rgb & 255) / 255.0f;
    g->gl.enable(GL_BLEND);
    g->gl.blend_func(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    g->gl.use_program(g->blend_rect_prog);
    g->gl.uniform4f(g->u_br_rect, (float)x, (float)y, (float)w, (float)h);
    g->gl.uniform2f(g->u_br_fb, (float)g->width, (float)g->height);
    if (g->gl.uniform1f) g->gl.uniform1f(g->u_br_flip, gpu_effective_flip_y(g));
    g->gl.uniform4f(g->u_br_color, r, gr, b, a);
    g->gl.bind_vertex_array(g->img_vao);
    g->gl.draw_arrays(GL_TRIANGLE_STRIP, 0, 4);
    g->gl.disable(GL_BLEND);
}

int gpu_begin_scene_target(struct term_gpu *g, int slot) {
    g->active_slot = slot;
    if (g->shader_count > 0 && gpu_ensure_scene_fbos(g)) {
        g->gl.bind_framebuffer(GL_FRAMEBUFFER, g->fbo_scene);
        return 1;
    }
    if (!g->is_kms && (slot == 0 || slot == 1)) {
        g->gl.bind_framebuffer(GL_FRAMEBUFFER, g->slots[slot].fbo);
    } else {
        g->gl.bind_framebuffer(GL_FRAMEBUFFER, 0);
    }
    return 0;
}

void gpu_draw_bg_image(struct term_gpu *g) {
    if (!g || !g->bg_tex || !g->bg_prog || g->bg_img_w < 1 || g->bg_img_h < 1) return;
    float r = (float)((g->def_bg_rgb >> 16) & 255) / 255.0f;
    float gr = (float)((g->def_bg_rgb >> 8) & 255) / 255.0f;
    float b = (float)(g->def_bg_rgb & 255) / 255.0f;
    g->gl.enable(GL_BLEND);
    g->gl.blend_func(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    g->gl.use_program(g->bg_prog);
    g->gl.uniform2f(g->u_bg_fb, (float)g->width, (float)g->height);
    g->gl.uniform2f(g->u_bg_img_size, (float)g->bg_img_w, (float)g->bg_img_h);
    g->gl.uniform1i(g->u_bg_layout, g->bg_layout);
    if (g->gl.uniform1f) g->gl.uniform1f(g->u_bg_flip, gpu_effective_flip_y(g));
    g->gl.uniform1i(g->u_bg_tex, 0);
    g->gl.uniform4f(g->u_bg_def_bg, r, gr, b, g->bg_alpha);
    g->gl.uniform2f(g->u_bg_opts, (float)g->bg_opacity_pct / 100.0f, (float)g->bg_tint_pct / 100.0f);
    g->gl.active_texture(GL_TEXTURE0);
    g->gl.bind_texture(GL_TEXTURE_2D, g->bg_tex);
    g->gl.bind_vertex_array(g->img_vao);
    g->gl.draw_arrays(GL_TRIANGLE_STRIP, 0, 4);
    g->gl.disable(GL_BLEND);
}

void gpu_update_cursor_and_trail(
    struct term_gpu *g,
    int cur_col,
    int cur_row,
    int cur_rgb,
    int cur_mode,
    int pad_x,
    int pad_y,
    int draw_trail
) {
    if (!g) return;
    int cm = cur_mode & 15;
    float cx = (float)(pad_x + cur_col * g->cell_w);
    float cy = (float)(pad_y + cur_row * g->cell_h);
    float cw = (float)g->cell_w;
    float ch = (float)g->cell_h;

    float tx0 = cx, ty0 = cy, tx1 = cx + cw, ty1 = cy + ch;
    if (cm == 3) {
        ty0 = cy + ch - 2.0f;
    } else if (cm == 4) {
        tx1 = cx + 2.0f;
    }

    int64_t now_ns = monotonic_ns();
    float cur_t = (g->shader_start_ns > 0) ? (float)(now_ns - g->shader_start_ns) / 1e9f : 0.0f;
    float cur_rect[4] = { tx0, (float)g->height - ty0, tx1 - tx0, ty1 - ty0 };
    float cur_col_v[4] = {
        (float)((cur_rgb >> 16) & 255) / 255.0f,
        (float)((cur_rgb >> 8) & 255) / 255.0f,
        (float)(cur_rgb & 255) / 255.0f,
        (float)g->cursor_opacity_pct / 100.0f
    };

    if (!g->shader_cursor_inited) {
        memcpy(g->shader_cur_cursor, cur_rect, sizeof(cur_rect));
        memcpy(g->shader_prev_cursor, cur_rect, sizeof(cur_rect));
        memcpy(g->shader_cur_color, cur_col_v, sizeof(cur_col_v));
        memcpy(g->shader_prev_color, cur_col_v, sizeof(cur_col_v));
        g->shader_time_cursor_change = cur_t;
        g->shader_cursor_inited = 1;
    } else if (fabsf(cur_rect[0] - g->shader_cur_cursor[0]) > 0.5f ||
               fabsf(cur_rect[1] - g->shader_cur_cursor[1]) > 0.5f ||
               fabsf(cur_rect[2] - g->shader_cur_cursor[2]) > 0.5f ||
               fabsf(cur_rect[3] - g->shader_cur_cursor[3]) > 0.5f) {
        memcpy(g->shader_prev_cursor, g->shader_cur_cursor, sizeof(cur_rect));
        memcpy(g->shader_prev_color, g->shader_cur_color, sizeof(cur_col_v));
        memcpy(g->shader_cur_cursor, cur_rect, sizeof(cur_rect));
        memcpy(g->shader_cur_color, cur_col_v, sizeof(cur_col_v));
        g->shader_time_cursor_change = cur_t;
    }

    if (g->trail_ms <= 0 || cm == 0) {
        g->trail_active = 0;
        return;
    }

    float target_x[4] = { tx0, tx1, tx0, tx1 };
    float target_y[4] = { ty0, ty0, ty1, ty1 };

    if (!g->trail_inited) {
        for (int i = 0; i < 4; i++) {
            g->trail_x[i] = target_x[i];
            g->trail_y[i] = target_y[i];
        }
        g->trail_prev_col = cur_col;
        g->trail_prev_row = cur_row;
        g->trail_last_move_ns = now_ns;
        g->trail_last_step_ns = now_ns;
        g->trail_inited = 1;
        return;
    }

    int dc = cur_col - g->trail_prev_col;
    int dr = cur_row - g->trail_prev_row;
    if (dc < 0) dc = -dc;
    if (dr < 0) dr = -dr;
    if (dc + dr > 0) {
        int64_t dwell_ms = (now_ns - g->trail_last_move_ns) / 1000000LL;
        if ((dc + dr) >= g->trail_start_threshold &&
            (g->trail_active || g->trail_ms <= 1 || dwell_ms >= g->trail_ms)) {
            g->trail_active = 1;
        } else if (!g->trail_active) {
            for (int i = 0; i < 4; i++) {
                g->trail_x[i] = target_x[i];
                g->trail_y[i] = target_y[i];
            }
        }
        g->trail_prev_col = cur_col;
        g->trail_prev_row = cur_row;
        g->trail_last_move_ns = now_ns;
    }

    if (!g->trail_active) return;

    float dt = (float)(now_ns - g->trail_last_step_ns) / 1e9f;
    if (dt < 0.001f) dt = 0.016f;
    if (dt > 0.1f) dt = 0.1f;
    g->trail_last_step_ns = now_ns;

    float dists[4];
    float min_d = 1e9f, max_d = 0.0f;
    for (int i = 0; i < 4; i++) {
        float dx = target_x[i] - g->trail_x[i];
        float dy = target_y[i] - g->trail_y[i];
        dists[i] = sqrtf(dx * dx + dy * dy);
        if (dists[i] < min_d) min_d = dists[i];
        if (dists[i] > max_d) max_d = dists[i];
    }

    float fast_s = (float)g->trail_decay_fast_ms / 1000.0f;
    float slow_s = (float)g->trail_decay_slow_ms / 1000.0f;
    float max_rem = 0.0f;
    for (int i = 0; i < 4; i++) {
        float t = (max_d > min_d + 0.01f) ? ((dists[i] - min_d) / (max_d - min_d)) : 0.0f;
        float decay = fast_s + (slow_s - fast_s) * t;
        float k = 1.0f - expf(-dt * 6.0f / decay);
        g->trail_x[i] += (target_x[i] - g->trail_x[i]) * k;
        g->trail_y[i] += (target_y[i] - g->trail_y[i]) * k;
        float rx = fabsf(target_x[i] - g->trail_x[i]);
        float ry = fabsf(target_y[i] - g->trail_y[i]);
        if (rx > max_rem) max_rem = rx;
        if (ry > max_rem) max_rem = ry;
    }

    if (draw_trail && g->trail_prog && g->gl.uniform2fv) {
        float pts[8] = {
            g->trail_x[0], g->trail_y[0],
            g->trail_x[1], g->trail_y[1],
            g->trail_x[2], g->trail_y[2],
            g->trail_x[3], g->trail_y[3]
        };
        float alpha = ((float)g->cursor_opacity_pct / 100.0f) * 0.85f;
        g->gl.enable(GL_BLEND);
        g->gl.blend_func(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        g->gl.use_program(g->trail_prog);
        g->gl.uniform2fv(g->u_trail_pts, 4, pts);
        g->gl.uniform2f(g->u_trail_fb, (float)g->width, (float)g->height);
        if (g->gl.uniform1f) g->gl.uniform1f(g->u_trail_flip, gpu_effective_flip_y(g));
        g->gl.uniform4f(g->u_trail_color, cur_col_v[0], cur_col_v[1], cur_col_v[2], alpha);
        g->gl.bind_vertex_array(g->img_vao);
        g->gl.draw_arrays(GL_TRIANGLE_STRIP, 0, 4);
        g->gl.disable(GL_BLEND);
    }

    if (max_rem < 0.5f) {
        for (int i = 0; i < 4; i++) {
            g->trail_x[i] = target_x[i];
            g->trail_y[i] = target_y[i];
        }
        g->trail_active = 0;
    }
}

void gpu_finish_post_shaders(struct term_gpu *g, int slot) {
    if (!g || g->shader_count <= 0 || !g->fbo_scene) return;

    int64_t now_ns = monotonic_ns();
    if (g->shader_start_ns == 0) g->shader_start_ns = now_ns;
    if (g->shader_last_ns == 0) g->shader_last_ns = now_ns;
    float itime = (float)(now_ns - g->shader_start_ns) / 1e9f;
    float idelta = (float)(now_ns - g->shader_last_ns) / 1e9f;
    if (idelta < 0.0001f) idelta = 0.0001f;
    if (idelta > 0.25f) idelta = 0.25f;
    g->shader_last_ns = now_ns;
    g->shader_frame++;

    float bg_r = (float)((g->def_bg_rgb >> 16) & 255) / 255.0f;
    float bg_g = (float)((g->def_bg_rgb >> 8) & 255) / 255.0f;
    float bg_b = (float)(g->def_bg_rgb & 255) / 255.0f;

    g->gl.disable(GL_BLEND);
    GLuint src_tex = g->tex_scene;
    GLuint final_fbo = 0;
    for (int s = 0; s < g->shader_count; s++) {
        int is_last = (s == g->shader_count - 1);
        GLuint dst_fbo = g->fbo_post[s & 1];
        if (is_last && g->is_kms) dst_fbo = 0;

        g->gl.bind_framebuffer(GL_FRAMEBUFFER, dst_fbo);
        g->gl.viewport(0, 0, g->width, g->height);

        struct gpu_custom_shader *cs = &g->shaders[s];
        g->gl.use_program(cs->prog);
        if (cs->u_res >= 0 && g->gl.uniform3f) {
            g->gl.uniform3f(cs->u_res, (float)g->width, (float)g->height, 1.0f);
        }
        if (cs->u_time >= 0) g->gl.uniform1f(cs->u_time, itime);
        if (cs->u_time_delta >= 0) g->gl.uniform1f(cs->u_time_delta, idelta);
        if (cs->u_frame >= 0) g->gl.uniform1i(cs->u_frame, g->shader_frame);
        if (cs->u_channel0 >= 0) g->gl.uniform1i(cs->u_channel0, 0);
        if (cs->u_cur_cursor >= 0) {
            g->gl.uniform4f(cs->u_cur_cursor, g->shader_cur_cursor[0], g->shader_cur_cursor[1],
                            g->shader_cur_cursor[2], g->shader_cur_cursor[3]);
        }
        if (cs->u_prev_cursor >= 0) {
            g->gl.uniform4f(cs->u_prev_cursor, g->shader_prev_cursor[0], g->shader_prev_cursor[1],
                            g->shader_prev_cursor[2], g->shader_prev_cursor[3]);
        }
        if (cs->u_cur_cursor_color >= 0) {
            g->gl.uniform4f(cs->u_cur_cursor_color, g->shader_cur_color[0], g->shader_cur_color[1],
                            g->shader_cur_color[2], g->shader_cur_color[3]);
        }
        if (cs->u_prev_cursor_color >= 0) {
            g->gl.uniform4f(cs->u_prev_cursor_color, g->shader_prev_color[0], g->shader_prev_color[1],
                            g->shader_prev_color[2], g->shader_prev_color[3]);
        }
        if (cs->u_time_cursor_change >= 0) g->gl.uniform1f(cs->u_time_cursor_change, g->shader_time_cursor_change);
        if (cs->u_focus >= 0) g->gl.uniform1i(cs->u_focus, g->focused);
        if (cs->u_palette >= 0 && g->gl.uniform3fv) g->gl.uniform3fv(cs->u_palette, 16, g->palette16);
        if (cs->u_bg_color >= 0) g->gl.uniform4f(cs->u_bg_color, bg_r, bg_g, bg_b, g->bg_alpha);

        g->gl.active_texture(GL_TEXTURE0);
        g->gl.bind_texture(GL_TEXTURE_2D, src_tex);
        g->gl.bind_vertex_array(g->img_vao);
        g->gl.draw_arrays(GL_TRIANGLE_STRIP, 0, 4);

        src_tex = g->tex_post[s & 1];
        final_fbo = dst_fbo;
    }

    if (!g->is_kms && (slot == 0 || slot == 1) && g->gl.blit_framebuffer) {
        g->gl.bind_framebuffer(GL_READ_FRAMEBUFFER, final_fbo);
        g->gl.bind_framebuffer(GL_DRAW_FRAMEBUFFER, g->slots[slot].fbo);
        g->gl.blit_framebuffer(
            0, 0, g->width, g->height,
            0, g->height, g->width, 0,
            GL_COLOR_BUFFER_BIT, GL_NEAREST
        );
        g->gl.bind_framebuffer(GL_FRAMEBUFFER, g->slots[slot].fbo);
    }
}
