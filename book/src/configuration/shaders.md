# Custom GLSL Post-Processing Shaders

![Live GPU CRT curvature, chromatic aberration, and scanline Shadertoy shader](images/shaders-crt-anim.webp)

![Live GPU neon phosphor bloom Shadertoy post-processing shader](images/shaders-bloom-anim.webp)

![Custom GLSL post-processing shader rendered on live Wayland GLES 3.2](images/shaders-overview.png)

`term`'s GPU renderer supports chaining up to **8 Shadertoy-compatible GLSL fragment shaders** over the rendered terminal scene.

## Configuration

```lua
term.window.shaders = {
  "builtin:bloom",
  "~/.config/term/shaders/crt.glsl",
}
-- "false" (static), "true" / "focused" (animate while focused, default), "always"
term.window.shader_animation = "focused"
```

### Built-in Shader Presets

Reference by `builtin:<name>` or `<name>`:

- `crt`
- `bloom`
- `negative`
- `spotlight`
- `focus-highlight`
- `dim-inactive-windows`

## Writing a Custom Shader

`term` strips any leading `#version` line, prepends `#version 300 es` plus all standard uniforms, and wraps `void main()` to call your `mainImage(out vec4 fragColor, in vec2 fragCoord)`:

```glsl
void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = fragCoord / iResolution.xy;
    vec4 col = texture(iChannel0, uv);
    float vignette = 1.0 - 0.18 * dot(uv - 0.5, uv - 0.5);
    fragColor = vec4(col.rgb * vignette, col.a);
}
```

### Standard Uniforms

| Uniform | Type | Description |
|---|---|---|
| `iResolution` | `vec3` | `(width, height, 1.0)` in physical pixels |
| `iTime` | `float` | Seconds elapsed since shader load |
| `iTimeDelta` | `float` | Frame delta in seconds (`0.0001..0.25`) |
| `iFrame` | `int` | Incrementing frame counter |
| `iChannel0` | `sampler2D` | Input scene (pass 0) or previous shader pass output |
| `iChannel1` | `sampler2D` | Previous frame's final persistent output (`tex_persist`) |
| `iMouse` | `vec4` | `(mouse_x, mouse_y, mouse_down, 0.0)` |
| `iCurrentCursor` | `vec4` | `(x, height - y, w, h)` in GL bottom-left coordinates |
| `iPreviousCursor` | `vec4` | Previous cursor rect |
| `iCurrentCursorColor` | `vec4` | `(r, g, b, cursor_opacity)` |
| `iPreviousCursorColor` | `vec4` | Previous cursor color |
| `iTimeCursorChange` | `float` | `iTime` at last cursor move |
| `iFocus` | `int` | `1` when window is focused, `0` unfocused |
| `iPalette[16]` | `vec3[16]` | Current 16 ANSI palette colors |
| `iBackgroundColor` | `vec4` | `(r, g, b, bg_alpha)` |

### Dynamic Lua Uniforms & Live Control

Up to **32 dynamic `float` uniforms** can be updated live from Lua without recompiling shaders:

```lua
term.gpu.set_shader_uniform("u_intensity", 0.75)
term.gpu.set_shaders({ "~/.config/term/shaders/scanlines.glsl" })
term.gpu.reload_shaders()
```
