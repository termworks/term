# `THEME.md` — `OSC 44600` Themed UI Kit & Unified Theme Engine for `term`

> **Goal:** Introduce a high-level, ready-made **Themed UI Kit (`OSC 44600`)** backed by a unified internal **`UiTheme` engine** inside `term` with **three built-in, animation-rich themes** ported faithfully from `halo` (**`pixel`**, **`tsugumori`**, **`material`**) — while keeping the low-level graphics primitives (`OSC 44200–44205` layers/shaders and `OSC 44300` vector canvas) 100% intact for freeform drawing.

---

## 1. Two-Tier Architecture

`term` separates **freeform GPU drawing** from **semantic, user-themed UI**:

| Tier | OSC Codes | Responsibility | Who Controls Look |
|---|---|---|---|
| **Low-level graphics (kept unchanged)** | `44200–44205` (layers, cells, transforms, hit-test, GLSL shaders)<br>`44300` (vector canvas: rects, lines, arcs, paths, meshes) | Raw pixel/cell compositor & vector drawing for custom tools, visualizations, and experiments. | The client program (`radius=`, `shadow=`, `panel_bg=`, raw vectors/shaders). |
| **High-level UI Kit (new) + Native Overlays (unified)** | **`44600`** (UI Kit elements & events)<br>`44500–44503` (menus, toasts, popovers, pills) | Ready-made semantic UI elements (`card`, `float`, `bar`, `prompt`, `button`, `toggle`, `pill`, `tab_group`, `progress`, `kpi`, etc.) with states, decorations, and theme-native animations. | **The user's local `term` Lua theme (`pixel`, `tsugumori`, `material`, or custom overrides).** |

### Key Properties
1. **One switch restyles everything live:** Changing `term.ui.theme` in `~/.config/term/init.lua` (or pressing a theme-cycle hotkey) instantly restyles `OSC 44600` elements, `OSC 44500–44503` menus/toasts/popovers/pills, `hexe` floats/status/popups, `oslo` prompts, and `pixy` islands — **including active SSH sessions**, because remote tools emit semantic roles and your *local* `term` skins them.
2. **No CSS/DOM layout engine in `term`:** Clients (`hexe`, `oslo`, `pixy`, shell scripts) still own geometry (`x, y, w, h` in cells/px/anchors). `term` owns visual skinning, GPU/CPU decorations, micro-animations, hover/press/focus feedback, and click/change event replies.
3. **Zero per-frame Lua:** All built-in theme decorators, transitions, ripples, reticles, particles, and wipes execute in native `term` GPU/CPU passes. Lua runs only on config load, theme reload, or optional element resize/state change (caching generated vector ops). When animations settle, `term` returns to zero-CPU `poll()` sleep.
4. **Graceful degradation:** Terminals without `44600` (or `term --no-osc444xx`) receive fallback `44200`/`44300` or plain Layer-0 ANSI, preserving 100% compatibility.

---

## 2. Shared Color & Surface Token Derivation

Instead of hardcoding dark-only hex colors (as `OSC 44500–44503` currently do), `UiTheme` derives a complete semantic palette automatically from `term`'s active `ThemeDef` (`bg_rgb`, `fg_rgb`, `palette[0..15]`) in **Oklch/Oklab** (reusing the Oklab math already in `prelude.fol`), reacting automatically to dark/light scheme changes (`apply_theme_for_scheme`) and `term.ui.accent`:

| Token | Derivation (Dark / Light) | Usage |
|---|---|---|
| `accent` | `term.ui.accent` (default: `palette[4]` or `palette[1]` / user hue) | Seed hue `h` for theme color derivation |
| `primary` | `oklch(L=0.81..0.825, C=0.093..0.113, h)` dark / `oklch(L=0.435..0.465, C=0.11..0.133, h)` light | Active tabs, primary buttons, accents, reticles, ticks |
| `on_primary` | `oklch(L=0.23, C=0.07, h)` dark / `#ffffff` light (D65 luminance threshold `Y=0.17913`) | Text/icons on `primary` fills |
| `primary_container` | `oklch(L=0.39, C=0.089, h)` dark / `oklch(L=0.893, C=0.066, h)` light | Material tonal containers & gliding pill start |
| `on_container` | `oklch(L=0.931, C=0.046, h)` dark / `oklch(L=0.265, C=0.082, h)` light | Foreground on `primary_container` |
| `secondary_container` | `oklch(L=0.387, C=0.042, h)` dark / `oklch(L=0.879, C=0.036, h)` light | Selected rows, secondary chips |
| `tertiary` / `tertiary_container` | Complementary accent shifted **`h + 62°`** (`L=0.825/0.32` dark, `L=0.445/0.918` light) | Material dual-hue waves, 3rd KPI card, avatar hover |
| **5 Surface Tiers** | `page` → `raised` (`+4%` / `L=0.265`) → `panel` (`+8%` / `L=0.304`) → `surface_high` (`L=0.341`) → `surface_highest` (`L=0.381`), tinted toward `accent` | Material borderless elevation; Pixel/Tsugumori card layers |
| `line` / `line_strong` | Theme-specific mix of `primary`/`mute` into `raised` (`14%/28%` Tsugumori, `21%/46%` Pixel, `10%/21%` Material) | Borders, dividers, rulers |
| `ok` / `warn` / `bad` | `palette[2]` (`#83d89a`/`#176530`), `palette[3]` (`#f1c268`/`#815300`), `palette[1]` (`#ff9298`/`#ac2933`) | Status dots, danger controls, toasts |
| `glass` (optional per-theme) | `backdrop_blur` (`0..18px`), `panel_a` (`78..94%`), top specular `glass_rim` (`1px` horizontal fade) & `glass_shine` | Translucent frosted backdrop over Layer 0 (toggleable via `term.ui.glass`) |

---

## 3. Forensic Specification of the Three Built-In Themes (Ported from `halo`)

Every visual detail, geometry token, decoration, easing curve, and micro-interaction below is lifted directly from `../../nix/halo/crates/halo-protocol/styles/{themes,header,info}.css` and `halo-bff/src/{feedback,panels,tsugumori,material}.js`.

---

### Theme 1: `pixel` — Flat Crisp Controls, Stepped Motion & Tiled Reveal Edges

**Identity:** Flat, zero-shadow, high-contrast digital UI with tight radii, pixel-art micro-decorations, and strictly quantized `steps(N)` motion everywhere.

#### Geometry & Surface Tokens
- **Radii:** `small = 3px` (pills, chips, badges, counts), `base = 5px` (cards, buttons, tabs, menus), `large = 7px` (modals, floats), `status_dot = 1px`, `mark = 2px`.
- **Shadows:** **None** (`shadow = 0`). All elevation comes from `1px` crisp `--line` (`21%`) and `--line-strong` (`46%`) borders (plus optional frosted `backdrop_blur = 10` when `glass = true`).
- **Colors:** High-contrast `--px-ink` / `--px-paper` pair; `--px-wash` (`8%` ink), `--px-select` (`15%` ink over `raised`), `--px-tile` (`35%` ink).
- **Focus Ring:** `2px` crisp `--px-ink` outline (`offset +2px`, or `-3px` inside nav/tabs/lists; inverted `--px-paper` at `-4px` on solid active buttons).

#### Signature Decorations (GPU/CPU Native Primitives)
1. **Top-Right 4-Block Pixel Cluster** (on `card`, `kpi`, `float`, `box`, `panel`):
   - Four crisp squares at top-right + subtle top-right radial wash (`min(48%, 100px) × 48px`):
     - Resting (`--px-tile`): `(right 5, top 5) 4×4`, `(right 13, top 5) 2×2`, `(right 5, top 13) 2×2`, `(right 17, top 13) 2×2`.
     - Hover / focused: color switches to `--px-ink` and the 4 blocks cascade downward over `220ms steps(5)` to `top = 9, 15, 20, 24px`.
2. **Left Pixel Rail** (on hovered/active list rows, menu items, tabs):
   - `3px × 22px` vertical segmented bar at left edge (`12%` tile, `8%` gap, `60%` ink, `8%` gap, `12%` tile) + horizontal radial wash (`min(160px, 65%)`).
3. **Section Header Right Dotted Edge:** `4px` wide vertical dashed column (`4px` tile / `4px` gap) + right fade wash.
4. **Segmented Progress & Toast Bar Mask (`--px-grid`):** `6px` solid / `2px` transparent vertical cuts across progress bars, meters, and toast TTL clocks.
5. **2×2 Quadrant Live Status Dot:** Active `status_dot` (`7×7px`, `r=1px`) masked into a 2×2 pixel quadrant grid (`4×4` tile with `3×3` quadrant).
6. **Blinking Brand Block Cursor:** Optional `6×3px` block accent pulsing via `3400ms steps(1)` (`93%/99% → 0.25` alpha).

#### Complete Animation & Interaction Catalog (`pixel`)
| Animation / Interaction | Exact Spec (`halo`) | Native `term` Implementation |
|---|---|---|
| **Panel / Card Enter (`pixel-form` + `pixel-edge`)** | `290ms steps(15)` (`320ms steps(16)` for popups/modals). Top-to-bottom jagged 8-column falling pixel curtain (`8×12` `--px-matrix` wave, `96px` height, `48px` on small items) + trailing `--px-ink` edge sweep (`pixel-edge`). | Fragment mask pass in `uikit_fs_src` sampling an 8×12 bitmask procedural wave advancing `y = -wave .. h+wave` quantized to `steps(15..16)`. |
| **Panel Exit (`.panel-exit`)** | `16×16px` checkerboard (`15% raised` over `--px-ink`), plays `pixel-form 230ms steps(12) reverse`. | Detach-ghost entry in `UiKitStore` rendering reversed `pixel-form` mask over `16×16` checker fill, auto-freed at `t = 1`. |
| **List Item Stagger (`pixel-arrive`)** | `200ms steps(5)` from `ty = -4px, a = 0.4`, delays `40 / 70 / 100ms`. | Per-item spawn `start_ms` offset in `UiKitStore` / `osc_menu`. |
| **Button / Control Press** | `140ms steps(3)` color + `100ms steps(2)` **`ty = +2px`** physical press depression. | State tween with `steps(2)` vertical offset on `STATE_PRESSED`. |
| **Hover Spark & Pixel Specks (`.pixel-feedback`)** | Pointer-tracked top `42×2px` hairline + `78×48px` hotspot masked by `32×20` `--px-specks` (10 crisp 2×2/3×3 blocks), `pixel-track 200..280ms steps(8)` + idle shimmer `1800ms steps(4)`. | Shared pointer-tracked overlay pass for the currently hovered/focused `44600`/`44500` control. |
| **Click Scan + 5 Falling Pixel Particles (`pixel-drop`)** | On press: `60px` `8×8` checkerboard sweep (`200ms steps(8)` + `290ms steps(5)` fade) + **5 `3×3px` `--px-ink` squares** spawning at bottom edge near click X and falling `+14px` over `350ms steps(7)` (odd delayed `50ms`, `0.65×` scale; 3rd `250ms`). | Fixed 32-slot lightweight `UiParticle` ring in `UiKitStore` rendered as a single instanced GPU rect pass. |
| **Tab Active Underline (`pixel-track`)** | `2px` `--lit-line` revealing vertically `260ms steps(5)` + `58%` bottom radial `--lit-edge` wash. | SDF rect with quantized clip reveal. |
| **Icon Tap (`pixel-tap`) & Progress Fill** | Icon hover/done bounce: `280ms steps(3)` (`0 → -2px → +1px → 0`); bar fill `330ms steps(12)` with `6px/2px` mask. | State-change micro-tween on `icon`/`progress`. |
| **Skeleton / Loading** | `12×12px` checkerboard sweeping with `pixel-form 1.4s steps(18) infinite`. | Built-in `progress` indeterminate mode under `pixel`. |

---

### Theme 2: `tsugumori` — 0px Technical Instrumentation, EVA Curtains, Reticle Lock-On & Glyph Decode

**Identity:** Ultra-sharp `0px` tactical/architectural HUD with corner registration ticks, diagonal `-55°` hazard/caution hatches, Japanese technical captions, EVA-style covered panel wipes, lock-on reticles, chromatic splits, and glyph-scramble decode animations.

#### Geometry & Surface Tokens
- **Radii:** Strictly **`0px`** on EVERY element (`cards`, `buttons`, `pills`, `chips`, `bars`, `avatars`, `menus`, `inputs`, `progress`).
- **Shadows:** **No card drop shadows** on inline elements (popups keep crisp `--popup-shadow` + `1px` `--primary` top accent border); **neon micro-glows** (`drop-shadow 0 0 4..6px --ts-mark` on active icons/toasts/dots; subtle `text-shadow 0 0 9..14px` on KPIs & active tabs).
- **Borders:** `--line` (`14% primary`), `--line-strong` (`28% primary`), `--ts-mark` (`50% primary`).
- **Easings:** `--ts-ease = cubic-bezier(0.33, 1, 0.68, 1)` (crisp decelerate) and `--ts-snap = cubic-bezier(0.25, 1.4, 0.45, 1)` (snappy overshoot).

#### Signature Decorations (GPU/CPU Native Primitives)
1. **8-Stroke Corner Registration Ticks (`--ts-corners`)** (on `card`, `float`, `modal`, `box`, `panel`, `kpi`):
   - `9px × 1px` horizontal + `1px × 9px` vertical `--ts-mark` L-brackets at all 4 corners (`top-left`, `top-right`, `bottom-left`, `bottom-right`).
2. **Title Registration Square:** `5×5px` `--primary` square at `0.22` alpha to the left of headers (flashes `0.22 → 1.0 → 0.22 → 1.0 → 0.22` on idle telemetry pulse).
3. **Diagonal `-55°` Hatch Accents:**
   - **Caution strip** (top-right of `kpi`/`card`/`float`): `23px × 3px` `-55°` stripes (`3px` primary / `2px` gap) with `4px` glow; expands from `52px` on hover (`440ms steps(7)`).
   - **Heading / caption hatch:** `15px × 7px` `-55°` stripes (`2px` on / `2px` off) paired with optional right-aligned label/caption (e.g. `設定` / `表示` / `選択` or user-supplied `caption=`).
   - **Left footer/hazard strip:** `4–6px` vertical `-55°` hatch on palette footers (`--ts-mark`) and `intent=danger` buttons (`--bad`).
4. **Top Ruler Ticks** (on `bar` / header containers): repeating `1px` major ticks every `100px` (`7px` tall, `--line-strong`) + minor ticks every `10px` (`3px` tall, `--line`).
5. **Numbered Slots (`01`, `02`, …):** Optional auto-numbered vertical/compact index prefixes on `tab_group` / `bar` nav items (`opacity: 0.65`).
6. **Telemetry Signal Rail:** Optional horizontal `1px` rail with `3×3px` end tick, `3×8px` 3-bar signal strength indicator, and periodic `56px` sweeping tracer.
7. **Segmented Progress Mask:** `7px` solid / `2px` transparent cuts across all `progress` bars and meters.
8. **Active Row Bar:** Solid `3px` left `--primary` accent bar + `--secondary-container` fill + `1px --primary` border (`2px` bar + radial `--ts-spill` on hover).

#### Complete Animation & Interaction Catalog (`tsugumori`)
| Animation / Interaction | Exact Spec (`halo`) | Native `term` Implementation |
|---|---|---|
| **Corner Bracket Snap (`ts-engage`)** | `380ms --ts-snap`: corners fly in from `inset: -10px` (`a=0`) → overshoot `+2px` (`65%`, `a=1`) → settle at `0px`. | Driven directly by container enter `t` with `--ts-snap` easing on the 8 corner-tick rect vertices. |
| **EVA Covered Panel Curtain (`ts-arrive` → hold → `ts-uncover` + `ts-edge`)** | 1) Panel clips in left-to-right (`clip: inset(0 100% 0 0) → 0`) over `140ms` (`185ms` for modals/palettes) covered by a solid `--primary` curtain with inner `10×2px` brackets & unit callsign (e.g. `TS / 006 / HAGANE` or element `caption=`).<br>2) Curtain uncovers left-to-right in `220ms cubic-bezier(0.16, 1, 0.3, 1)` with a `4px` bright `--fg` leading edge bar (`ts-edge`).<br>3) **Exit:** curtain covers back (`130ms ease-in`), then collapses (`110ms ease-in`). | Built-in 2-stage `CURTAIN_WIPE` enter/exit pass in `uikit_pass.fol` (optional `callsign=` / `curtain=on|off` in `term.ui.tsugumori`). |
| **Popup Iris Lock (`ts-lock`)** | `280ms --ts-ease`: vertical shutter open `clip: inset(47% 0) → 26% → 0`. | Vertical symmetric scissor reveal for compact popovers/menus. |
| **Reticle Lock-On (`.ts-reticle`, `ts-close`)** | On hover/focus of any control: `5.5%` fill (`18%` on press) + 4 glowing outer L-brackets (`leg = min(10, floor(min(w,h)/3))`px) snapping inward from `inset: -12px` → `+1px` (`55%`) → `-2px` (`290ms --ts-ease`; snaps to `0px` on press). | Shared active-reticle overlay pass over hovered/focused `44600`/`44500` controls. |
| **Diagonal Hover Glint (`ts-glint` + `ts-shine`)** | `28px` diagonal (`to bottom right`) light bar sweeping `-36px → w+64px` over `440ms cubic-bezier(0.27, 0.75, 0.45, 1)` peaking at `0.33` alpha. | Single tilted SDF quad clipped to the element's rect on `hover_in`. |
| **Click Horizontal Scanline (`ts-scan` + `ts-flash`)** | On press: `19%` fill flash decay (`330ms`) + `16px` bright-leading-edge scanline sweeping `-16px → w+16px` (`320ms --ts-ease`). | Horizontal gradient rect pass triggered on `press`/`click`. |
| **Chromatic Split (`ts-split`)** | `140ms --ts-ease`: `±2px` horizontal split tinted at `hue + 90°` and `hue - 90°` (`0.62` alpha at `25%`). | Dual-offset tinted glyph draw during the `140ms` split window (works on both GPU Slug text and CPU!). |
| **Glyph Scramble / Decode (`tsugumori.js`)** | Every `40ms`, unsolved alphanumeric glyphs cycle `symbols[(k*7 + step*11) % 16]` from `!<>-_/[]{}=+*^?#`, locking 1 char/step starting at `280ms` (max ~10 chars) + `ts-split` at start. Optional subtle idle pulse (`480ms`). | Lightweight `UiTextDecode` state attached to `card`/`modal`/`bar` titles & headers (toggleable via `term.ui.tsugumori.decode = true`). |
| **List Decode Stagger (`ts-decode`)** | `240ms --ts-ease`: `-8px` horizontal slide + opacity flicker (`0 → 0.8 → 0.32 → 0.8 → 1.0`), staggered `18ms/item` (cap `160ms`). | Per-row enter tween on `osc_menu` & `44600` lists. |
| **Laser Scan Skeleton & Progress Fill** | Indeterminate bar: bright `6%` laser line sweeping `1.65s linear infinite`; value fill `440ms steps(15)` with `7px/2px` mask; live dot double-blink `3.8s steps(1)`. | Native `progress` & `status_dot` animations under `tsugumori`. |

---

### Theme 3: `material` — Material You (M3 Expressive): Squircles, 5 Tonal Tiers, Ink Ripples & Gooey Glides

**Identity:** Tactile, borderless, tonal Material 3 Expressive UI with `superellipse(1.35)` squircles, dual-hue (`primary` + `tertiary` at `h+62°`) accents, layered elevation shadows, shape-morphing press/hover physics, radial ink ripples, and liquid-pinched sliding pills.

#### Geometry & Surface Tokens
- **Radii & Corner Shape:** `small = 6px`, `base = 10px`, `nav / button = 14px`, `large = 18px`, `hover_card = 24px`, `enter/exit morph = 36px`, `press morph = 6px` (`5px` on tiny icon buttons).
  - Major containers use **continuous superellipse / squircle (`n = 2.7`, matching CSS `corner-shape: superellipse(1.35)`)** rather than circular arcs!
- **Borderless Tonal Hierarchy:** `border_w = 0` on cards, buttons, tabs, pills, menus, and dividers; depth comes from the **5 Oklch tonal surface tiers** (`page` → `raised` → `panel` → `surface_high` → `surface_highest`).
- **Dual-Layer Elevation Shadows:**
  - `--m3-lift` (hovered cards): tight `0 1px 3px 11%` + soft `0 4px 10px 8%`.
  - `--popup-shadow` (modals/menus/floats): `0 3px 6px 8%` + wide `0 12px 32px` (`14%` light / `32%` dark).
- **Easings:**
  - `--m3-spatial = cubic-bezier(0.38, 1.21, 0.22, 1)` (expressive spring overshoot — shape morphs, scales, entrances)
  - `--m3-standard = cubic-bezier(0.2, 0, 0, 1)` (emphasized glides, ripples, color transitions)
  - `--m3-out = cubic-bezier(0.05, 0.7, 0.1, 1)` (decelerate — drawers, lists, underlines)

#### Signature Decorations (GPU/CPU Native Primitives)
1. **Continuous Superellipse SDF (`sd_superellipse`):** Smooth squircle corners on `card`, `float`, `modal`, `panel`, `kpi`, `box`.
2. **Ambient Dual-Hue Corner Glow:** Soft top-left `10% --primary` + bottom-right `8% --tertiary` radial gradients on hero cards / modals / floats.
3. **3-Way Cycling Expressive KPI Emblems** (for `kpi` elements):
   - Index `3n+1`: `primary_container` tint + 7-circle **scallop/flower** watermark at bottom-right (`9%` alpha).
   - Index `3n+2`: `secondary_container` tint + **rotated squircle** (`r=26%, 18°`) watermark.
   - Index `3n`: `tertiary_container` tint + **rotated leaf/petal** (`55%/18%, 28°`) watermark.
   - Hover morphs the emblem: `rotate +90°, scale 1.12`.
4. **Header Dual Organic Wave Accent:** Soft layered sine/cubic hill waves (`--tertiary` `22%` + mirrored `--primary` `35%`) along the bottom of wide `bar` containers.
5. **Filled Input Growing Underline:** `--surface_high` filled box with centered `2px` `--primary` (or `--bad`) bottom bar growing from `0% → 100%` width on focus (`320ms --m3-out`), while bottom corners morph down to `5px`.
6. **Tonal 8% Hover State Layer:** `8% currentColor` uniform overlay on hovered buttons/rows without harsh border changes.

#### Complete Animation & Interaction Catalog (`material`)
| Animation / Interaction | Exact Spec (`halo`) | Native `term` Implementation |
|---|---|---|
| **Squishy Morph Enter (`m3-enter`)** | `from { a: 0, sx: 0.87, sy: 0.72, r: 36px }` → `55% { a: 1, sx: 1.006, sy: 1 }` → settle (`--m3-spatial`). | Animated `sx, sy, radius, opacity` in `UiElement` enter track. |
| **Squishy Dismiss (`m3-dismiss`)** | `160ms cubic-bezier(0.3, 0, 0.8, 0.15)`: `a: 0.7 → 0, sx: 1 → 0.91, sy: 1 → 0.68, r → 36px`. | Detach-ghost exit track in `UiKitStore`. |
| **Drawer Reveal (`m3-drawer`)** | `380ms --m3-out`: `a: 0, ty: -8px, clip: inset(0 0 42% round 14px)` → `inset(0 round 14px)`. | Rounded clip-rect expansion pass for drawers/dropdowns. |
| **Shape-Morphing Press (`--m3-interaction`)** | Buttons/controls morph `border-radius` (`14px → 6px` over `320ms --m3-spatial`) + `scale: 0.97` (`240ms --m3-spatial`). Small icons: `scale: 0.9, r → 5px`. | Animated `radius` + `scale` tween in `UiElement` on `STATE_PRESSED`. |
| **Card Hover Lift + Morph** | `ty: -2px`, `radius: 18px → 24px`, dual-layer `--m3-lift` shadow (`--m3-interaction`). | Animated `ty`, `radius`, `elevation` on `STATE_HOVER`. |
| **Radial Ink Ripple (`m3-ripple` + `m3-fade`)** | On pointerdown (at click `(x,y)`) or Space/Enter (at center): clipped expanding circle `r: 0 → 145%` (`450ms --m3-standard`) + opacity fade `0.17 → 0` (`420ms ease-out`). **Holds at `0.17` while pointer/key stays down**, fades on release! | Per-element `UiRipple` uniform `(cx, cy, r_t, alpha)` rendered inside `uikit_fs_src` clipped to the element's squircle SDF. |
| **Gooey Pinched Pill Glide (`m3-glide` + `m3-label`)** | When active tab/segment changes in a `seg_group` / `tab_group`: pill glides from old slot to new slot over `420ms --m3-standard`, stretching up to `min(2.4, span + dist/w)` at `32%` while **pinching top/bottom edges inward (`sy = 0.94`, waist pinch `32%`)** and rebounding `sx = 0.94` at `68%`, color shifting `primary_container → primary`. | Native `UiGroupGlide` state on `tab_group`/`seg_group` rendered via pinched-waist SDF shader term! |
| **Tab Underline Glide (`m3-indicator`)** | `3px` rounded indicator gliding across `tab_group` (`440ms --m3-standard`) with stretch at `32%` and `0.9×` rebound at `68%`. | Same `UiGroupGlide` track driving the `3px` bottom indicator bar. |
| **List Stagger (`m3-rise`) & Progress Fill** | Rows `1..6`: `320ms --m3-out`, `24ms` stagger (`24/48/72ms`). Progress fill `520ms --m3-standard` + `420ms` smooth width tween. | Per-item stagger & smooth `value` interpolation in `UiKitStore`. |

---

### Side-by-Side Component Summary

| Element | `pixel` | `tsugumori` | `material` |
|---|---|---|---|
| **Corners** | `3 / 5 / 7px` circular | **`0px`** strictly sharp | `6 / 10 / 14 / 18px` **superellipse** |
| **Shadows** | None (flat) | Popups only + subtle neon glow | Dual-layer soft elevation shadows |
| **Borders** | Crisp `1px` `--line-strong` | Hairline `1px` + **8 L-ticks** | Borderless (5 tonal surface tiers) |
| **Card Decor** | Top-right 4-block pixel cluster | Corner L-ticks + `-55°` caution strip | Dual-hue ambient glow / KPI emblems |
| **Panel Enter** | Jagged pixel curtain (`steps(15)`) | EVA solid curtain + callsign wipe | Squishy scale+radius morph (`r=36→18`) |
| **Hover Effect** | Pointer sparks + pixel specks + cluster cascade | Glowing lock-on reticle + diagonal glint | `8%` tonal layer + lift + radius morph |
| **Press Effect** | `ty +2px` + checker scan + 5 falling pixel drops | Reticle tightens + horizontal scanline | Radial ink ripple (held) + `scale 0.97, r→6px` |
| **Tab Switch** | Stepped `2px` underline + rail | `270ms steps(6)` underline + glow | Gooey pinched-waist pill glide (`420ms`) |
| **Progress Bar** | `6px/2px` segmented mask (`steps(12)`) | `7px/2px` segmented mask (`steps(15)`) | Smooth rounded capsule (`520ms` standard) |
| **Motion Feel** | Quantized `steps(N)` | Crisp `--ts-ease` + `--ts-snap` | Elastic `--m3-spatial` + `--m3-standard` |

---

## 4. `OSC 44600` Wire Protocol Specification

### 4.1 Discovery & Capability Advertisement
- `TERM_EXT_OSC` adds `44600:1` (suppressed when `--no-osc444xx` is passed).
- `OSC 44000;ask` includes `44600:1` in its `44000;have;...` reply.
- `OSC 44600;ask` replies with active theme & capabilities:
  ```
  \x1b]44600;have;1;theme=tsugumori;glass=1;motion=full;themes=pixel,tsugumori,material\x1b\\
  ```
- Optional live theme-change notification (when client subscribes via `44600;watch;on=1`):
  ```
  \x1b]44600;ev;kind=theme;theme=pixel;dark=1\x1b\\
  ```

### 4.2 Ready-Made Element Catalog (`role=`)
| Category | Roles | Default Behavior |
|---|---|---|
| **Containers** *(auto-backed by an internal cell-grid surface or styled box)* | `card`, `panel`, `box`, `float`, `bar`, `prompt`, `prompt_right`, `modal`, `drawer`, `toast`, `popover` | Theme surface tier, corner shape, glass blur (if enabled), shadow, borders, theme decorators (`corner_ticks` / `pixel_cluster` / ambient glow), enter/exit transitions. |
| **Interactive Controls** | `button`, `icon_btn`, `toggle`, `tab`, `seg`, `chip`, `input` | Built-in `hover` / `pressed` / `focused` / `active` / `disabled` visual states, theme hover/press feedback (sparks+drops / reticle+scan / ripple+morph), pointer hit-testing, and event replies. |
| **Linked Groups** | `tab_group`, `seg_group` | Tracks active child index so switching active item triggers theme-native indicator motion (`m3-glide` pinched pill, `ts-tab` snap, `pixel-track` step). |
| **Display / Telemetry** | `pill`, `badge`, `progress`, `divider`, `status_dot`, `kpi`, `header` | Theme-styled badges, segmented/smooth progress bars (`val=0..100` or `indeterminate=1`), 3-way KPI cards, live pulsing status dots, decode-animated headers. |

### 4.3 Commands (Client → `term`)
All commands follow the exact `;key=val` convention of `OSC 44200` / `44300` / `44500`:

```text
# Create or update an element (idempotent upsert by id)
\x1b]44600;set;id=<id>;role=<role>;[parent=<id>];[group=<id>];[z=<i16>];
  [rx=<len>];[ry=<len>];[rw=<len>];[rh=<len>];[anchor=<a9>];[pin=0|1];
  [label=<text>];[caption=<text>];[icon=<name>];[callsign=<text>];
  [intent=default|primary|secondary|tertiary|ok|warn|danger];
  [variant=default|solid|tonal|outlined|ghost];
  [state=normal|active|focused|unfocused|disabled];
  [val=<0..100|indeterminate>];[checked=0|1];[index=<u16>];
  [layer=<name>];            # optionally bind to an existing 44200 cell layer!
  [interactive=0|1];[decode=auto|0|1];[curtain=auto|0|1];
  [radius=<px>];[blur=<px>];[a=<0..100>];[shadow=<px>];[decor=<name>]  # optional explicit overrides
\x1b\\

# Lightweight state/value update (triggers animations without resending layout)
\x1b]44600;state;id=<id>;[state=...];[val=...];[checked=0|1];[label=...]\x1b\\

# Switch active member of a tab_group / seg_group (triggers m3-glide / ts-tab / pixel-track)
\x1b]44600;select;group=<gid>;id=<member_id>\x1b\\

# Draw ANSI/UTF-8 cell text directly inside a container element (just like 44201)
\x1b]44600;draw;id=<id>;[clear=1];<ansi-payload>\x1b\\

# Remove element (plays theme-native exit animation: panel-exit / curtain-close / m3-dismiss)
\x1b]44600;del;id=<id>;[immediate=0|1]\x1b\\

# Clear all or prefix-matched elements
\x1b]44600;clear;[prefix=<p>]\x1b\\
```

> **Notice `layer=<name>` binding:** Existing `44200` cell-streaming tools (`hexe` floats, `oslo` prompts) can EITHER draw directly via `44600;draw` OR bind a `44600` themed frame (`role=float` / `role=prompt`) to an existing `44200` cell layer — giving zero-copy migration for complex multi-row VT panes like `hexe` floats!

### 4.4 Events (`term` → Client PTY)
When `interactive=1` (default for `button`, `icon_btn`, `toggle`, `tab`, `seg`, `chip`, `input`):
```text
\x1b]44600;ev;id=<id>;kind=click|press|release|hover_in|hover_out|toggle|select|submit;
  [btn=1..3];[mods=s,c,a];[checked=0|1];[val=<text>]\x1b\\
```

---

## 5. Lua Theme & Customization API (`~/.config/term/init.lua`)

### 5.1 One-Line Theme Selection & Global Knobs
```lua
local term = require("term")

term.ui.theme   = "tsugumori" -- "pixel" | "tsugumori" | "material" | custom registered name
term.ui.glass   = true        -- enable frosted backdrop blur behind UI surfaces (default: true)
term.ui.motion  = "full"      -- "full" | "reduced" | "none" (mirrors prefers-reduced-motion)
term.ui.accent  = "auto"      -- "auto" (from colorscheme), palette index 0..15, or "#rrggbb"
term.ui.density = "normal"    -- "compact" | "normal" | "comfortable"
```

### 5.2 Per-Role Overrides (Tune Any Corner, Blur, Shadow, Decorator, or Animation)
```lua
-- Example: keep Material theme, but make corners sharper and reduce shadow
term.ui.theme = "material"
term.ui.elements.card = { radius = 5, shadow = 4, backdrop_blur = 12 }
term.ui.elements.float = { radius = 6, panel_a = 84 }
term.ui.elements.pill = { radius = 3 }

-- Example: keep Tsugumori, disable EVA curtain callsign on fast popups, keep corner ticks & decode
term.ui.theme = "tsugumori"
term.ui.tsugumori = {
  curtain = true,
  curtain_hold_ms = 120,
  decode = true,
  idle_pulse = false,
  reticle = true,
  callsigns = { modal = "KONGOU", float = "HAGANE", menu = "TSUKUYOMI" },
}

-- Example: customize Pixel particles and corner cluster
term.ui.pixel = {
  particles = true,
  corner_cluster = true,
  steps_scale = 1.0,
}
```

### 5.3 Registering Custom Themes & Cached Lua Decorators
```lua
term.ui.register_theme("cyber_pixel", {
  extends = "pixel",
  radius = { small = 0, base = 2, large = 4 },
  glass = { blur = 16, panel_a = 82 },
  elements = {
    card = {
      border = { color = "primary", a = 45, w = 1 },
      decor = { "corner_ticks", "pixel_cluster" }, -- mix & match built-in GPU decorators!
      anim_enter = { kind = "pixel_form", dur = 260, steps = 14 },
      anim_exit  = { kind = "pixel_form", dur = 200, steps = 10, reverse = true },
    },
    button = {
      press_dy = 2,
      click_fx = "pixel_drops", -- "none" | "pixel_drops" | "ts_scan" | "m3_ripple"
      hover_fx = "ts_reticle",  -- "none" | "pixel_sparks" | "ts_reticle" | "m3_tint"
    },
  },
})

-- Optional custom Lua vector decorator (runs ONLY on element create/resize/state change, NOT per frame!)
term.ui.register_decor("my_brackets", function(g, w, h, state)
  local c = state.focused and "primary" or "line_strong"
  g.line(0, 0, 12, 0, { color = c, w = 2 })
  g.line(0, 0, 0, 12, { color = c, w = 2 })
  g.line(w - 12, h, w, h, { color = c, w = 2 })
  g.line(w, h - 12, w, h, { color = c, w = 2 })
end)
```

### 5.4 Live Hotkey Switching & Live Proxy
- Add built-in actions `cycle_ui_theme` (`pixel` → `tsugumori` → `material`) and `set_ui_theme:<name>` so users can bind e.g. `Ctrl+Alt+T` to live-flip themes on screen.
- Wire `term.ui` into `sub_kv_map` (`prelude.fol`) and `HostTx` (`lua_bridge.fol`) so live Lua edits or config reloads (`inotify` / `SIGUSR1`) swap `UiTheme` atomically and repaint on the next vblank.

---

## 6. Engine Architecture inside `term`

### 6.1 New & Modified Modules in `term`
| File | Action | Purpose |
|---|---|---|
| `src/core/app/easing.fol` (or extend `app/lib.fol`) | **Extend** | Add `steps(N, end|start)`, damped `spring(stiffness, damping)`, and named presets (`ts-ease`, `ts-snap`, `m3-spatial`, `m3-standard`, `m3-out`, `m3-dismiss`). |
| `src/core/app/ui_theme.fol` | **New** | `UiTheme`, `UiPalette`, `UiElementStyle`, `UiAnimSpec`, `UiDecorFlags`, Oklch derivation from `ThemeDef`, and the 3 built-in presets (`pixel`, `tsugumori`, `material`). |
| `src/core/screen/osc/uikit.fol` | **New** | Parser & formatter for `OSC 44600` (`ask`, `have`, `set`, `state`, `select`, `draw`, `del`, `clear`, `watch`, `ev`). |
| `src/core/screen/osc_uikit.fol` | **New** | `UiKitStore` (up to 128 live elements + 16 exit ghosts + 32 particle slots + active hover/focus reticle + active `UiGroupGlide` tracks + `UiTextDecode` timers + hit-testing + `next_osc_uikit_ms()` / `tick_osc_uikit()`). |
| `src/core/screen/osc_dispatch.fol` & `osc/lib.fol` | **Extend** | Dispatch `44600`, advertise `44600:1` in `TERM_EXT_OSC_SPEC` (respecting `--no-osc444xx`). |
| `src/platform/gpu/glsl.fol` & `ext_passes.fol` | **Extend** | Upgrade SDF fragment shader (`uikit_fs_src` or extended `vec_fs_src`): **superellipse SDF**, **per-corner `vec4` radii**, **0-blur hard shadow support** (fix `sblur > 0.5` gate!), **radial ink ripple**, **pinched-waist pill glide**, **diagonal `-55°` hatch**, **8×12 `--px-matrix` curtain mask**, **checkerboard / specks / segmented bar masks**, **dual-layer M3 shadow**. |
| `src/render/osc_uikit.fol` & `osc_uikit_cpu.fol` | **New** | Unified GPU + CPU/SHM/KMS renderer for `OSC 44600` elements, decorators (`corner_ticks`, `pixel_cluster`, `hatch`, `ruler`, `wave`, `kpi_emblem`, `left_rail`), reticles, particles, curtains, and chromatic-split / decoded titles. |
| `src/render/osc_{menu,toast,popover,pill}.fol` | **Refactor** | Replace hardcoded TokyoNight colors with `UiTheme` tokens + shared `UiTransition` enter/exit/hover/glide/ripple effects so `44500–44503` automatically match `pixel` / `tsugumori` / `material`. |
| `src/core/config/lua_extract_ui.fol` & `prelude.fol` | **Extend** | Extract `term.ui.*` (theme, glass, motion, accent, elements, custom themes/decors), expose live `HostTx` proxy, and trigger `44600;ev;kind=theme` on live theme change. |
| `src/backend/wayland/{gpu,lib,mouse,dispatch}.fol` & `kms/lib.fol` | **Extend** | Hook `next_osc_uikit_ms()` into `fold_timeout_ms`, route pointer hover/press/release/click to `UiKitStore` (right after `44500–44503` overlays, before `44300`), and add `cycle_ui_theme` keybind action. |

### 6.2 GPU Performance & Frame-Pacing Guarantees
- **Single-pass SDF chrome:** Superellipse corners, per-corner radii, border, dual shadow, ink ripple, pinched-waist glide, hatch/grid/matrix masks are all computed analytically inside one instanced fragment shader — **zero extra FBO passes** for normal cards, buttons, pills, or ripples!
- **Shared backdrop blur:** All frosted `44600` surfaces share the exact same single Dual-Kawase `prepare_z0_backdrop_blur_cached` pass already used by `44200` and `44500`.
- **Zero idle CPU:** `UiKitStore.has_active_anims()` tracks running enters, exits, reticles, ripples, glides, particles, and decode timers. When all settle (`next_osc_uikit_ms() == -1`), the Wayland/KMS loop sleeps cleanly on `poll(-1)` with 0% CPU.
- **CPU / SHM / KMS Parity:** `osc_uikit_cpu.fol` implements matching integer stepped rects, hard pixel shadows, L-ticks, diagonal hatches, segmented bar masks, clipped ripples, and squircle approximations so screenshots, Wayland SHM, and KMS dumb-buffer rendering stay visually faithful.

---

## 7. Ecosystem Integration (`hexe`, `oslo`, `pixy`, `~/.dot`)

Once `term` ships `OSC 44600` + `UiTheme`:

1. **`hexe`:**
   - Extend `outer_caps.zig` (`has_44600`, `has_44500`), `wire.zig` (`FrontendCapabilityFlag.ext_osc_44600`), and `server_register_handler.zig` (`TERM_EXT_OSC` propagation on attach/reattach & over SSH!).
   - Proxy `OSC 44600` per pane in `pane_output.zig` + `pane_layers.zig` (prefixing `id=p.<uuid6>.<id>`, translating pane coordinates + `cur` anchors, routing `44600;ev;` replies back to the owning pane's PTY).
   - Migrate `hexe`'s own UI chrome (`status_layers.zig`) to emit `OSC 44600` when `has_44600`:
     - Floating panes → `role=float;layer=hexe.float.<n>` (plus `role=pill` title/chip bar)
     - Status islands → `role=bar;layer=hexe.status.{left,center,right}`
     - Popups/menus/confirm → `role=modal` / `role=popover`
     - Notifications → `role=toast`
   - Fallback chain: `has_44600` → `has_44200` → Layer-0 ANSI.

2. **`oslo`:**
   - Detect `44600:1` in `capability.rs`, `negotiate.rs`, and `client_env.rs` (including live upgrade/downgrade on `hexe attach`).
   - Prompt renderer emits `role=prompt` + `role=prompt_right` (bound to its prompt cell rows) + `role=pill` badges when `44600` is supported, falling back to `44200`/`44300` → plain ANSI.

3. **`pixy` & `~/.dot/configs/assets/pixy/init.lua`:**
   - Add semantic `role` / `intent` fields to `pixy.zone(..., { role = "prompt" })` and `pixy.pill(..., { intent = "primary" })`.
   - `pixy/init.lua` no longer needs hardcoded `radius = 10` or `shadow = 12` when running on `term` with `44600` — changing `term.ui.theme` in `~/.config/term/init.lua` instantly switches `pixy` + `oslo` + `hexe` + `term` together between **`pixel`**, **`tsugumori`**, and **`material`**!

---

## 8. Phased Implementation Plan & Verification Gates

| Phase | Scope | Deliverables & Verification |
|---|---|---|
| **Phase 1: Core Theme & Easing Engine (`term`)** | `easing.fol`, `ui_theme.fol`, `lua_extract_ui.fol`, `prelude.fol`, `cycle_ui_theme` action | `steps(N)`, `spring`, M3 curves; Oklch token derivation for dark & light; full `pixel`/`tsugumori`/`material` presets; `term.ui.*` Lua config + live reload + hotkey switcher; unit tests for easing curves & token contrast. |
| **Phase 2: GPU & CPU Theme Primitives (`term`)** | `glsl.fol`, `ext_passes.fol`, `osc_uikit_cpu.fol` | Superellipse SDF, `vec4` per-corner radii, 0-blur hard shadow fix, radial ripple, pinched-waist pill glide, `-55°` hatch, `8×12` matrix curtain, checker/specks/grid masks, dual M3 shadow, corner ticks, pixel cluster, reticle, particles, chromatic split. Verified via headless PNG screenshots in all 3 themes. |
| **Phase 3: Unify `OSC 44500–44503` onto `UiTheme`** | `osc_{menu,toast,popover,pill}.fol` + `osc_menu_cpu.fol` | Native menus, toasts, popovers, and pills automatically skin in `pixel` / `tsugumori` / `material` with theme-native enter/exit, hover reticle/sparks/tint, click drops/scan/ripple, and list stagger. Visual before/after screenshots for all 3 themes. |
| **Phase 4: `OSC 44600` UI Kit Protocol & Runtime** | `osc/uikit.fol`, `osc_uikit.fol`, `render/osc_uikit.fol`, Wayland/KMS loops & mouse/kbd routing | Full `44600` verb set (`ask/set/state/select/draw/del/clear/watch`), all container/control/display roles, `layer=` binding, `tab_group`/`seg_group` glides, title glyph decode, pointer hover/press/click `ev` replies, CLI showcase script demonstrating every widget in all 3 themes + 60fps frame-pacing check (`0.0%` missed vblanks, `0%` idle CPU). |
| **Phase 5: `hexe` + `oslo` + `pixy` + `~/.dot` Integration** | `hexe` proxy & native `44600` chrome, `oslo` `44600` capability + prompt, `pixy` semantic roles, `~/.dot` configs, `./book` docs | Live test local + SSH + `hexe attach` switching between `pixel`, `tsugumori`, and `material`, plus `term --no-osc444xx` Layer-0 fallback check; add animated showcase GIFs to `./book`. |
