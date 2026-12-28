# Hierarchy, Stacking Contexts, Semantic Planes & Z-Order

OSC 44200–44204 provides **127 dynamically addressable layers (`1..127`)**, **CSS-style stacking contexts** (`parent=` + `isolate=1`), **semantic Z planes** (`plane=`), **arbitrary signed `z`-order** (including underlays behind text), and **named allocation**.

![OSC 44200–44204 v2 signed-Z underlays and parent/child badge hierarchy](../images/osc-44200/hierarchy.png)

---

## 127 Layers & Signed Z-Order (`z=`)

- Every layer slot `1..127` defaults to `z = id` (preserving exact ascending draw order when `z` and `plane` are omitted).
- Setting `z=<int>` (`-1000000..1000000`) or `plane=<name>` decouples a layer's **ID** from its **render order**:
  - **Underlay band (`root.z < 0`)**: Root layers with negative `z` (and their isolated descendants) draw **after** `layer 0` cell backgrounds and **before** `layer 0` text glyphs — ideal for translucent line highlights, diff bands, indent guides, zebra stripes, or command block cards.
  - **Overlay band (`root.z >= 0`)**: Root layers with non-negative `z` (and **all** of their isolated descendants, even children with negative local `z`) draw **after** `layer 0` text glyphs.
- Bringing a floating window to the front is an **O(1)** metadata update (`cfg;layer=win1;z=22`) — zero cell copies, and every descendant moves with it atomically!

---

## Semantic Z Planes (`plane=`)

Rather than hardcoding arbitrary numbers across independent tools, `alloc` and `cfg` accept a `plane=` token that maps to a standard baseline `z`:

| `plane=` Value | Aliases | Resolved `z` | Typical Use |
| --- | --- | :---: | --- |
| `underlay` | — | `-10` | Behind base grid text (command blocks, prompt chrome, highlights) |
| `content` | — | `0` | Per-pane / split clipping containers aligned with `layer 0` |
| `overlay` | — | `10` | In-pane overlays (sticky headers, inline popovers, sidebars) |
| `float` | — | `20` | Floating windows / panes (MRU stack `20, 21, 22, ...`) |
| `hud` | `bar` | `40` | Status bars, HUD strips, pinned chrome |
| `modal` | `toast` | `50` | Blocking modals, command palettes, corner toasts |

- When both `plane=` and `z=` appear on the same command, explicit **`z=` takes precedence**.
- Capability discovery (`44200;ask`) advertises `iso-stack,plane` in `44200;have;1;max=127,...`.

---

## CSS-Style Stacking Contexts (`parent=` & `isolate=`)

Flat global Z integers break down as soon as a **multiplexer (`hexe`) hosts a TUI (`magi`, `oslo`, `trek`) that opens its own floating layers**: two tools both pick `z=28` or `z=35`, or a nested modal inside an unfocused float bleeds through a focused float sitting above it.

`term` solves this with **CSS-style stacking contexts (`isolation: isolate`)**:

1. **Opt-in on containers (`isolate=1`)**: Setting `isolate=1` (or `stack=1`) on a container layer establishes a stacking context for all of its descendants. Any descendant's `z` is evaluated **only relative to its siblings inside that isolated ancestor**. By default (`isolate=0`), `parent=` inherits geometry, opacity, clip, and glass alpha without trapping Z-order — preserving full backwards compatibility with legacy `parent=` clients.
2. **Lexicographical ancestor-path sort**: Each layer builds a stacking chain consisting of every ancestor marked `isolate=1` from outermost down to the layer itself:
   ```text
   chain(L) = [isolated_root.z, ..., isolated_ancestor.z, L.z]
   ```
   Two layers `A` and `B` are ordered by comparing their chains element-by-element from index `0`:
   - At the first differing index `i`, smaller `z` paints first (`A[i] < B[i]`).
   - If one chain is a prefix of the other (an isolated container `P` vs a descendant `C` whose first step below `P` is `C[len(P)]`):
     - `C[len(P)] < 0` → `C` paints **before** `P` (behind `P`'s cells, while remaining in `P`'s band!).
     - `C[len(P)] >= 0` → `P` paints **before** `C` (in front of `P`).
   - Ties break by shorter chain first, then ascending `layer_id`.
3. **Underlay vs Overlay band follows the stacking root**: A child with `z = -10` inside an isolated float (`root.z = 20, isolate=1`) has chain `[20, -10]` and stays in the **overlay band** (above `layer 0` splits, right behind its container's cells!). It never leaks down behind `layer 0`.
4. **Flat legacy compatibility (`isolate=0`, default)**: When no ancestor sets `isolate=1`, `chain(L) = [L.z]`, so legacy `parent=` layers continue sorting in flat global `z` order while still inheriting position, opacity, clipping, and glass alpha.

### Worked Example: Nested `magi` Float Inside Stacked `hexe` Floats

```text
Layer                            parent          iso  z    Stacking Chain     Paint Order
──────────────────────────────   ──────────────  ─── ───   ────────────────   ───────────
layer 0 (splits)                 —                0   0    [0]                1. Base grid
hexe.pane.s1 (split container)   —                1   0    [0]                2. Split clip root
  └─ oslo.prompt.right           hexe.pane.s1     0  15    [0, 15]            3. Split overlay (< Float A)
hexe.float.A (unfocused card)    —                1  20    [20]               4. Float A glass card
  ├─ hexe.blk.A.1                hexe.float.A     0   1    [20, 1]            5. Float A command block
  ├─ hexe.fcells.A               hexe.float.A     1   2    [20, 2]            7. Float A cells (magi TUI)
  │    ├─ magi.float             hexe.fcells.A    0  -1    [20, 2, -1]        6. magi card (behind cells, above Float A card)
  │    └─ magi.ftitle            hexe.fcells.A    0  15    [20, 2, 15]        8. magi title pill (above magi cells)
  └─ hexe.ftitle.A               hexe.float.A     0  10    [20, 10]           9. Float A title pill (above magi)
hexe.float.B (focused card)      —                1  21    [21]              10. Float B covers all of Float A
  ├─ hexe.fcells.B               hexe.float.B     1   2    [21, 2]           11. Float B cells
  └─ hexe.ftitle.B               hexe.float.B     0  10    [21, 10]          12. Float B title pill
hexe.status                      —                0  38    [38]              13. Status bar glass
hexe.status.left                 —                0  40    [40]              14. Status bar islands
```

Notice the mathematical guarantee:
- `[20, 1]` < `[20, 2, -1]` < `[20, 2]` < `[20, 2, 15]` < `[20, 10]` < `[21]` < `[38]`.
- Even if a nested app inside Float A sets `z=999`, its chain `[20, 2, 999]` is still strictly `< [20, 10]` (`hexe.ftitle.A`) and `< [21]` (`hexe.float.B`).
- Standalone `magi` (outside `hexe`) sets `isolate=1` on `magi.float` (`plane=float` → `z=20`), with `magi.fcells` (`parent=magi.float;z=1`) and `magi.ftitle` (`parent=magi.float;z=2`) — clean relative Z with zero hardcoded collisions.

### Exact Frame Draw Order (All 5 Backends)
1. Terminal clear / wallpaper / Kitty graphics tier 0 (`z < -2^30`)
2. `layer 0` cell backgrounds
3. Kitty graphics tier 1 (`-2^30 <= z < 0`)
4. **OSC 44200–44204 Underlays (`root.z < 0`, sorted by stacking chain)** — each layer: backdrop → panel chrome → cells → bound 44103 borders → bound 44300 vectors
5. Unbound below-text OSC 44300 vectors
6. `layer 0` text glyphs, underlines, strikethroughs, and `layer=0` OSC 44103 borders
7. **OSC 44200–44204 Overlays (`root.z >= 0`, sorted by stacking chain)** — each layer: backdrop → panel chrome → cells → bound 44103 borders → bound 44300 vectors
8. OSC 66 sized text spans, unbound above-text OSC 44300 vectors, Kitty graphics tier 2, cursors, and terminal chrome

---

## Named Layers & Dynamic Allocation (`alloc`, `free`)

When multiple independent plugins or UI components share one terminal, hardcoded numeric IDs collide. Named layers eliminate collisions:

```bash
# Allocate (or look up existing) named layer using a semantic plane
printf '\033]44200;alloc;name=lsp.hover;plane=float;pin=1\033\\'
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
- Must **not** start with a digit (`0..9`) and must not be `all` or `final` (avoiding ambiguity with numeric IDs `0..127` and wildcards).
- If all 127 slots are occupied, `alloc` replies `ESC ] 44200 ; alloc ; err=ENOSPC <term>`.

---

## Parent/Child Layer Groups (`parent=`)

Attach any layer to a parent layer (`parent=<id|name>`, or `parent=0`/`parent=none` to detach) up to depth 8 (with automatic cycle protection):

| Inherited Property | Composition Rule |
| --- | --- |
| Stacking Context (`isolate=1`) | Set `isolate=1` on a container to trap descendants in its Z subtree (`[isolated_root.z, ..., self.z]`). Defaults to `isolate=0` (flat global Z with geometry inheritance). |
| Visibility (`vis`) | Child is visible only if **every** ancestor is visible. |
| Opacity (`a`) | Multiplied down the chain: `eff_a = parent.a * child.a / 100`. |
| Transform (`tx`, `ty`) | Summed along the chain; moving/animating a parent moves all children in lockstep. |
| Scale (`sx`, `sy`) | Multiplied along the chain (`parent.sx * child.sx`). |
| Region & Anchors | Child `anchor=`, `rx`/`ry`, and `pw`/`ph` units resolve against the **parent's** region box. |
| Clipping (`clip=1`, `clip_parent=0`) | By default (`clip_parent=1` / `overflow=clip`), a child's clip rectangle is **intersected** with every clipped ancestor's box. Set `clip_parent=0` (or `overflow=visible`) on a child layer so border-straddling or outside attachments (such as title pills with `ty=-50%` or `ty=-100%`) escape their parent's clip while still moving, scaling, and fading in GPU lockstep with the parent. |
| Glass Cell Alpha | Child cell layers without their own `44600` role automatically inherit `fg_a`/`bg_a`/glass alpha from their parent's `44600` surface. |
| Cascade `free` | `free;layer=parent` recursively frees all descendant layers, their borders, and attached vectors. |

```bash
# Parent dialog (`plane=float;isolate=1` -> z=20) + child title badge (relative z=2) that moves & fades together
printf '\033]44200;alloc;name=dlg;plane=float;isolate=1;pin=1\033\\'
printf '\033]44200;alloc;name=dlg.badge;parent=dlg;z=2;pin=1\033\\'
printf '\033]44200;cfg;layer=dlg;rw=32c;rh=8c;anchor=cc;panel_bg=#1e1e2e;panel_a=95;radius=10\033\\'
printf '\033]44200;cfg;layer=dlg.badge;rw=8c;rh=1c;anchor=tr;rx=-1c;ry=-50%%;local=1\033\\'
printf '\033]44201;put;layer=dlg.badge;x=0;y=0;fg=#11111b;bg=#f38ba8;ba=100;flags=b;text= ALERT \033\\'

# Fade and slide the entire composite dialog out in one command:
printf '\033]44200;cfg;layer=dlg;a=0;ty=6c;dur=180ms;ease=ease-in\033\\'
```

---

## Scrollback, Alt-Screen & Reset Lifecycle

- **Alt-screen isolation**: Main and alternate screens own completely independent 128-layer `LayerStore`s, name tables, animation states, and stream stacks.
- **Scroll-attached (`pin=0`) vs Pinned (`pin=1`)**: Scroll-attached layers scroll into scrollback and drop off with scrollback eviction; pinned layers stay anchored to viewport coordinates.
- **Resize**: Pinned layers without overscan/region/scroll prune out-of-bounds cells; layers with `local=1`, `has_region`, or virtual `scroll_*` retain off-viewport cells so scrollable content survives terminal resizing.
- **Reset**: `DECSTR` (`CSI ! p`) closes active stream mode; `RIS` (`ESC c`) and `44200;reset` wipe all layers, metadata, names, and bound borders/vectors.
