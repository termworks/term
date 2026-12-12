# Hierarchy, Named Layers, Parenting & Z-Order

OSC 44200–44204 v2 replaces the fixed 15-layer numeric ladder with **63 dynamically addressable layers (`1..63`)**, **arbitrary signed `z`-order** (including underlays behind text), **named allocation**, and **parent/child trees**.

![OSC 44200–44204 v2 signed-Z underlays and parent/child badge hierarchy](../images/osc-44200/hierarchy.png)

---

## 63 Layers & Signed Z-Order (`z=`)

- Every layer slot `1..63` defaults to `z = id` (preserving exact v1 ascending draw order when `z` is omitted).
- Setting `z=<int>` (`-1000000..1000000`) decouples a layer's **ID** from its **render order**:
  - **`z < 0` (Underlays)**: Drawn **after** `layer 0` cell backgrounds and **before** `layer 0` text glyphs. Use underlays for translucent line highlights, diff bands, indent guides, zebra stripes, or subtle watermarks that never obscure terminal text.
  - **`z >= 0` (Overlays)**: Drawn **after** `layer 0` text glyphs in strict `(z ASC, id ASC)` order.
- Bringing a floating window to the front is an **O(1)** metadata update (`cfg;layer=win1;z=100`) — zero cell copies!

### Exact Frame Draw Order (All 5 Backends)
1. Terminal clear / wallpaper / Kitty graphics tier 0 (`z < -2^30`)
2. `layer 0` cell backgrounds
3. Kitty graphics tier 1 (`-2^30 <= z < 0`)
4. **OSC 44200–44204 Underlays (`z < 0`, sorted by `z ASC, id ASC`)** — each layer: backdrop → panel chrome → cells → bound 44103 borders → bound 44300 vectors
5. Unbound below-text OSC 44300 vectors
6. `layer 0` text glyphs, underlines, strikethroughs, and `layer=0` OSC 44103 borders
7. **OSC 44200–44204 Overlays (`z >= 0`, sorted by `z ASC, id ASC`)** — each layer: backdrop → panel chrome → cells → bound 44103 borders → bound 44300 vectors
8. OSC 66 sized text spans, unbound above-text OSC 44300 vectors, Kitty graphics tier 2, cursors, and terminal chrome

---

## Named Layers & Dynamic Allocation (`alloc`, `free`)

When multiple independent plugins or UI components share one terminal, hardcoded numeric IDs collide. Named layers eliminate collisions:

```bash
# Allocate (or look up existing) named layer
printf '\033]44200;alloc;name=lsp.hover;z=40;pin=1\033\\'
# Reply: ESC ] 44200 ; alloc ; id=1 ; name=lsp.hover ESC \

# Target directly by name in OSC 44200–44204, 44103, 44001, and 44300!
printf '\033]44200;cfg;layer=lsp.hover;rw=40c;rh=6c;panel_bg=#1e1e2e;panel_a=95;radius=8\033\\'
printf '\033]44201;put;layer=lsp.hover;x=1;y=1;fg=#cdd6f4;text=fn render() -> void\033\\'
printf '\033]44103;box;layer=lsp.hover;x=0;y=0;w=40;h=6;c=#89b4fa;px=1\033\\'

# Free when closed (clears cells, borders, vectors, children, and releases slot)
printf '\033]44200;free;layer=lsp.hover\033\\'
```

### Naming Rules
- Length `1..32` characters, allowed characters `[a-zA-Z0-9_.:-]`.
- Must **not** start with a digit (`0..9`) and must not be `all` or `final` (avoiding ambiguity with numeric IDs `0..63` and wildcards).
- If all 63 slots are occupied, `alloc` replies `ESC ] 44200 ; alloc ; err=ENOSPC <term>`.

---

## Parent/Child Layer Groups (`parent=`)

Attach any layer to a parent layer (`parent=<id|name>`, or `parent=0`/`parent=none` to detach) up to depth 8 (with automatic cycle protection):

| Inherited Property | Composition Rule |
| --- | --- |
| Visibility (`vis`) | Child is visible only if **every** ancestor is visible. |
| Opacity (`a`) | Multiplied down the chain: `eff_a = parent.a * child.a / 100`. |
| Transform (`tx`, `ty`) | Summed along the chain; moving/animating a parent moves all children in lockstep. |
| Scale (`sx`, `sy`) | Multiplied along the chain (`parent.sx * child.sx`). |
| Region & Anchors | Child `anchor=` and `pw`/`ph` units resolve against the **parent's** region box. |
| Clipping (`clip=1`) | Child clip rectangle is **intersected** with every clipped ancestor's box. |
| Cascade `free` | `free;layer=parent` recursively frees all descendant layers, their borders, and attached vectors. |

```bash
# Parent dialog + child title badge that moves & fades together
printf '\033]44200;alloc;name=dlg;z=30;pin=1\033\\'
printf '\033]44200;alloc;name=dlg.badge;parent=dlg;z=31;pin=1\033\\'
printf '\033]44200;cfg;layer=dlg;rw=32c;rh=8c;anchor=cc;panel_bg=#1e1e2e;panel_a=95;radius=10\033\\'
printf '\033]44200;cfg;layer=dlg.badge;rw=8c;rh=1c;anchor=tr;rx=-1c;ry=-50%%;local=1\033\\'
printf '\033]44201;put;layer=dlg.badge;x=0;y=0;fg=#11111b;bg=#f38ba8;ba=100;flags=b;text= ALERT \033\\'

# Fade and slide the entire composite dialog out in one command:
printf '\033]44200;cfg;layer=dlg;a=0;ty=6c;dur=180ms;ease=ease-in\033\\'
```

---

## Scrollback, Alt-Screen & Reset Lifecycle

- **Alt-screen isolation**: Main and alternate screens own completely independent 64-layer `LayerStore`s, name tables, animation states, and stream stacks.
- **Scroll-attached (`pin=0`) vs Pinned (`pin=1`)**: Scroll-attached layers scroll into scrollback and drop off with scrollback eviction; pinned layers stay anchored to viewport coordinates.
- **Resize**: Pinned layers without overscan/region/scroll prune out-of-bounds cells; layers with `local=1`, `has_region`, or virtual `scroll_*` retain off-viewport cells so scrollable content survives terminal resizing.
- **Reset**: `DECSTR` (`CSI ! p`) closes active stream mode; `RIS` (`ESC c`) and `44200;reset` wipe all layers, metadata, names, and bound borders/vectors.
