# Building a UI / Widget Library on OSC 44200–44204 v2

This guide shows practical patterns for authoring a reusable TUI/GUI widget library (in Rust, FOL, Lua, Python, Zig, or C) on top of OSC 44200–44204 v2.

![OSC 44200–44204 v2 sliding drawer and floating toast component demo](../images/osc-44200/anim-drawer.webp)

---

## 1. Feature Detection at Startup

Check `$TERM_EXT_OSC` (zero latency) or send `44200;ask` once at startup:

```text
Send:  ESC ] 44200 ; ask ST
Reply: ESC ] 44200 ; have ; 1 ; max=127,z,name,parent,iso-stack,plane,shift,anchor,scale,region,clip,local,scroll,cursor,ops,blend,backdrop,chrome,anim,hit,grapheme,pin,vis,alpha,offset,stream,select,media,cursor-render,border,pad,sel-layer,link-layer,cur,panel-grad ST
```

Check for `iso-stack` and `plane` in the capability list to know that opt-in `isolate=1` CSS-style stacking contexts and `plane=` presets are available.

---

## 2. Semantic Planes & Local Subtree Z-Order

Prefer **semantic `plane=` roots** plus **small relative `z` on `parent=` children** over inventing large global Z numbers:

| Plane (`plane=`) | Baseline `z` | Typical Usage |
| --- | :---: | --- |
| `underlay` | `-10` | Selection highlights, command block cards, prompt chrome (behind base text) |
| `content` | `0` | Split/pane clipping roots (`hexe.pane.<id>`) aligned with `layer 0` |
| `overlay` | `10` | In-pane sticky headers, inline popovers, autocomplete menus |
| `float` | `20` | Floating windows and panes (MRU stack `20, 21, 22, ...`) |
| `hud` / `bar` | `40` | Status bars, HUD strips |
| `modal` / `toast` | `50` | Blocking modals (`backdrop_dim` + `pointer=capture`), notifications |

Inside any isolated container root (e.g., a float card with `plane=float;isolate=1`), keep child `z` small and local (`z=1` cells, `z=2` title pill, `z=-1` inner underlay). Because `isolate=1` traps descendants in that container's subtree, your widget never collides with sibling floats or outer multiplexers like `hexe`.

---

## 3. Pattern: Reusable Floating Modal Component

```bash
# 1. Allocate named layer in modal band
printf '\033]44200;alloc;name=ui.confirm;z=750;pin=1\033\\'

# 2. Configure centered rounded card + dimmed modal capture + start slightly above & transparent
printf '\033]44200;cfg;layer=ui.confirm;rw=38c;rh=9c;anchor=cc;clip=1;local=1;own_cursor=1;pointer=capture;panel_bg=#1e1e2e;panel_a=96;radius=10;shadow=16;backdrop_dim=45;ty=-3c;a=0\033\\'

# 3. Draw content in local (0,0)..(37,8) without disturbing layer 0 cursor
printf '\033]44201;use;layer=ui.confirm\033\\'
printf '\033[1;2H\033[1;38;2;243;139;168mDelete 3 files?\033[0m'
printf '\033[3;2H\033[38;2;205;214;244mThis action cannot be undone.\033[0m'
printf '\033[7;2H\033[48;2;49;50;68m [Cancel] \033[0m  \033[1;38;2;17;17;27;48;2;243;139;168m [Delete] \033[0m'
printf '\033]44201;end\033\\'

# 4. Crisp 1px accent border attached to the same layer (inherits animation & clip!)
printf '\033]44103;box;layer=ui.confirm;x=0;y=0;w=38;h=9;c=#f38ba8;px=1;a=75\033\\'

# 5. Animate smoothly into place in one escape sequence
printf '\033]44200;cfg;layer=ui.confirm;ty=0px;a=100;dur=180ms;ease=ease-out\033\\'
```

To dismiss smoothly:
```bash
printf '\033]44200;cfg;layer=ui.confirm;ty=2c;a=0;dur=140ms;ease=ease-in\033\\'
# After 150ms:
printf '\033]44200;free;layer=ui.confirm\033\\'
```

---

## 4. Pattern: Tear-Free Double-Buffered TUI Loop

Pair `swap` with a hidden back-buffer layer (`vis=0`) and `select` (non-stacking) so complex multi-widget repaints never flicker:

```bash
# Setup once
printf '\033]44200;alloc;name=ui.front;z=200;pin=1;vis=1\033\\'
printf '\033]44200;alloc;name=ui.back;z=200;pin=1;vis=0\033\\'

# Per-frame update:
printf '\033]44200;clear;layer=ui.back\033\\'
printf '\033]44201;select;layer=ui.back;fa=100;ba=90\033\\'
# ... stream frame with standard ANSI CSI cursor + SGR ...
printf '\033]44201;select;0\033\\'
printf '\033]44203;swap;a=ui.front;b=ui.back\033\\'
```

---

## 5. Pattern: Interactive Hover & Click Routing

On mouse move/click `(col, row)` (from SGR mouse `?1006h` or pixel mouse `?1016h`):
1. Query `ESC ] 44204 ; hit ; x=<col> ; y=<row> ST` (or `px=<x>;py=<y>`).
2. Parse `44204;hit;layer=<id>;name=<widget>;z=<z>;lx=<lx>;ly=<ly>`.
3. Route the event directly to `<widget>` with its local coordinates `(lx, ly)`!
4. For instant hover highlights with zero text redraw, emit `44203;style;layer=<widget>;x=0;y=<ly>;w=<w>;h=1;bg=#313244;ba=100`.

---

## 6. Embedded Lua API (`term.cell_layers`)

Plugins running inside `term`'s embedded Lua runtime have direct wrappers for every v2 subcommand:

```lua
local L = term.cell_layers

-- Allocate and configure a frosted toast in the bottom-right corner
L.alloc("toast", { z = 950, pin = true })
L.cfg("toast", {
  rw = "30c", rh = "3c", anchor = "br", rx = "-2c", ry = "-1c",
  clip = true, ["local"] = true, pointer = "none",
  panel_bg = "#1e1e2e", panel_a = 90, radius = 8,
  shadow = 12, backdrop_blur = 6,
  tx = "34c", a = 0,
})
L.put("toast", 1, 1, "Build succeeded (0 errors)", { fg = "#a6e3a1", flags = "b" })

-- Slide in smoothly
L.cfg("toast", { tx = "0px", a = 100, dur = "220ms", ease = "ease-out" })
```
