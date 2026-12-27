# Themes & Color Management

![Animated gallery of built-in dark and light themes](images/themes-gallery-anim.webp)

![Adaptive desktop dark/light switching, WCAG contrast enforcement, and HDR color spaces](images/themes-contrast.png)

## Built-in Themes

`term` ships 15 built-in themes (inspect them with `term +list-themes`):

`catppuccin-latte`, `catppuccin-mocha`, `dracula`, `gruvbox-dark`, `gruvbox-light`, `kanagawa`, `nord`, `onedark`, `rose-pine`, `rose-pine-dawn`, `solarized-dark`, `solarized-light`, `tokyonight`, `tokyonight-day`, `tokyonight-storm` (plus aliases like `tokyo-night`, `one-dark`, `gruvbox`, `catppuccin`, `solarized`).

### Automatic Dark / Light Portal Switching

`term` monitors the Freedesktop XDG Desktop Portal (`org.freedesktop.portal.Settings` `color-scheme`) over D-Bus:

```lua
term.theme = { dark = "tokyonight", light = "tokyonight-day" }
-- or string form:
term.theme = "dark:catppuccin-mocha,light:catppuccin-latte"
```

When the desktop color scheme switches, `term` re-applies the matching theme and emits `CSI ? 997 ; 1 n` (dark) or `CSI ? 997 ; 2 n` (light) to applications with DEC mode `?2031` enabled.

## Custom Themes

Theme lookup order:
1. Inline `term.themes[name]` table in `init.lua`
2. `$XDG_CONFIG_HOME/term/themes/<name>.lua` (or `~/.config/term/themes/<name>.lua`)
3. `/etc/xdg/term/themes/<name>.lua`
4. `/etc/term/themes/<name>.lua`
5. Built-in themes

Explicit `term.colors.*` fields always take precedence over theme colors.

```lua
term.themes["my-dark"] = {
  bg = "#0b120d",
  fg = "#f1fbf4",
  cursor = "#8bdda7",
  selection_bg = "#33503d",
  selection_fg = "#f1fbf4",
  is_light = false,
  palette = {
    [0] = "#0b120d", [1] = "#8bdda7", [2] = "#85cbd4", [3] = "#7d84c8",
    [4] = "#74ba8c", [5] = "#b48ead", [6] = "#88c0d0", [7] = "#d8dee9",
  },
}
term.theme = "my-dark"
```

## Live pywal / lule Palette Watching (OKLAB Helpers)

Combine `term.watch.json` with `term.color.*` (OKLAB mixing & WCAG readability) to live-recolor every open terminal window immediately on startup and whenever your wallpaper/palette changes:

```lua
local function apply_palette(data)
  if type(data) ~= "table" then return end
  term.color.apply_wal(data, { derive_selection = true })
  local bg = (data.special or {}).background or (data.colors or {}).color0
  local fg = (data.special or {}).foreground or (data.colors or {}).color15
  if bg and fg then
    term.colors.palette[7] = term.color.mix(bg, fg, 0.72, "oklab")
    term.colors.palette[8] = term.color.mix(bg, fg, 0.48, "oklab")
  end
end

if term.fs.exists("~/.cache/lule/colors.json") then
  term.watch.json("~/.cache/lule/colors.json", { debounce_ms = 30, immediate = true }, apply_palette)
end
```

## Dynamic Runtime Color Protocols

Applications can also inspect, modify, stack, and reset colors dynamically at runtime via:
- [`OSC 4`](../osc/osc-4.md) / [`OSC 104`](../osc/osc-104.md) — 256-color palette
- [`OSC 10`](../osc/osc-10.md), [`11`](../osc/osc-11.md), [`12`](../osc/osc-12.md), [`17`](../osc/osc-17.md), [`19`](../osc/osc-19.md) and resets [`110`](../osc/osc-110.md)–[`119`](../osc/osc-119.md)
- [`OSC 21`](../osc/osc-21.md) — Kitty unified color control (including CSS Color 4 `oklch`/`oklab`/`lab`/`lch`/`display-p3` and transparent background slots)
- [`OSC 30001`](../osc/osc-30001.md) / [`OSC 30101`](../osc/osc-30101.md) — Push/pop full color snapshots
- [`OSC 44100`](../osc/osc-44100.md) — Palette namespaces (`0..31` isolated live-rethemable palettes)
- [`OSC 44105`](../osc/osc-44105.md) — Dynamic palette tones (`colorN/0..255` via SGR colon syntax, scoped `OSC 44105`, and `/tone` color tokens — recalculated instantaneously across grid, scrollback, and GPU layers on every `pywal`/`lule`/`matugen`/`OSC 4`/`OSC 21` palette update)
