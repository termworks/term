# Bulk Operations, Introspection & Hit-Testing

OSC 44200–44204 v2 provides server-side cell manipulation, tear-free double-buffering, state inspection, and pointer hit-testing so libraries don't have to re-transmit grids over the PTY.

![OSC 44200–44204 v2 copy from base layer 0 and style highlight](../images/osc-44200/operations.png)

---

## Bulk Rect & Layer Operations

### `move` — Overlap-Safe Rect Move
Snapshots cells in `(x, y, w, h)` on `layer`, erases the source rect, and places them at `(dx, dy)` on `layer` (or another layer via `dst=<id|name>`):

```bash
# Shift a 12×4 block 3 columns right in place (overlap-safe)
printf '\033]44203;move;layer=2;x=4;y=2;w=12;h=4;dx=7;dy=2\033\\'

# Move a block from layer 2 to named layer "floating"
printf '\033]44203;move;layer=2;dst=floating;x=0;y=0;w=10;h=3;dx=0;dy=0\033\\'
```

### `copy` — Copy Rect (Including Live Snapshot from Layer 0!)
Copies cells from `src` to `dst` at `(dx, dy)`. When **`src=0`**, reads directly from the base terminal grid (`layer 0`) — capturing text, grapheme clusters, colors, and flags — so you can lift terminal content into a floating, shifted, or animated overlay!

```bash
# Snapshot rows 0..3, cols 0..39 from base terminal (layer 0) onto layer 4 at 85% opacity
printf '\033]44203;copy;src=0;dst=4;x=0;y=0;w=40;h=4;dx=0;dy=0;fa=85;ba=90\033\\'
printf '\033]44202;shift;layer=4;tx=2c;ty=1c;dur=200ms;ease=ease-out\033\\'
```

### `scroll` — In-Place Rect Scrolling
Scrolls cells inside `(x, y, w, h)` (defaults to the full layer or `local=1` region bounds) by integer cell deltas `(dx, dy)`:

```bash
# Scroll a log widget up by 1 line (dy=-1)
printf '\033]44202;scroll;layer=logpanel;dy=-1\033\\'
```

### `style` / `tint` — Recolor or Re-Alpha Without Resending Text
Updates any subset of `fg`, `bg`, `ul`, `fa`, `ba`, `flags`, `ox`, `oy` across existing populated cells in `(x, y, w, h)` while leaving characters and grapheme clusters untouched:

```bash
# Highlight row 2 of a menu layer on hover
printf '\033]44203;style;layer=menu;x=0;y=2;w=24;h=1;fg=#11111b;bg=#89b4fa;ba=100;flags=b\033\\'
```

### `swap` — Atomic Double-Buffering
Swaps all cells between layers `a` and `b` in one step (pass `meta=1` to swap metadata too). Build a complex frame off-screen on a hidden back-buffer (`vis=0`), then `swap` atomically for zero tearing:

```bash
printf '\033]44200;cfg;layer=10;vis=1\033\\'
printf '\033]44200;cfg;layer=11;vis=0\033\\'
# ... draw entire next frame onto layer 11 ...
printf '\033]44203;swap;a=10;b=11\033\\'
```

### `merge` — Flatten One Layer Onto Another
Composites `src` cells onto `dst` (matching `pin` coordinate spaces) and clears `src` (pass `keep=1` to preserve `src`):

```bash
printf '\033]44203;merge;src=shadow_tmp;dst=card\033\\'
```

---

## Layer Introspection (`list`, `info`)

### `list`
Enumerates all allocated, named, populated, or chrome-bearing layers:

```text
Send:  ESC ] 44204 ; list ST
Reply: ESC ] 44204 ; list ; id=1 ; name=modal ; z=50 ; parent=0 ; vis=1 ; a=100 ; pin=1 ; count=24 ST
       ESC ] 44204 ; list ; id=2 ; name=badge ; z=51 ; parent=1 ; vis=1 ; a=80 ; pin=1 ; count=6 ST
       ESC ] 44204 ; list ; end ST
```

### `info`
Returns full resolved state for one layer (accepts ID or name), including its stacking-context `depth` (`0` for roots, `1+` for nested isolated children) and `isolate` flag:

```text
Send:  ESC ] 44204 ; info ; layer=modal ST
Reply: ESC ] 44204 ; info ; id=1 ; name=modal ; z=50 ; parent=0 ; vis=1 ; a=100 ; pin=1 ; tx_px=120 ; ty_px=60 ; sx=100 ; sy=100 ; anchor=cc ; clip=1 ; local=1 ; blend=over ; count=24 ; anim=0 ; depth=0 ; isolate=1 ST
```

*(If the layer does not exist, replies `ESC ] 44204 ; info ; err=ENOENT <term>`.)*

[OSC 44001](../osc-44001.md) (`44001;get` / `44001;rect`) also accepts named `layer=<name>` references and `0..127` numeric IDs.

---

## Pointer Hit-Testing (`hit` & `pointer=`)

Query which topmost visible layer occupies a cell `(x, y)` or framebuffer pixel `(px, py)` — accurately accounting for **z-order, parent chains, percentage transforms (`tx`/`ty`), scaling (`sx`/`sy`), virtual scrolling, and clip rectangles**:

```text
Send:  ESC ] 44204 ; hit ; x=18 ; y=6 ST
   or: ESC ] 44204 ; hit ; px=215 ; py=140 ST

Reply: ESC ] 44204 ; hit ; layer=1 ; name=modal ; z=50 ; lx=4 ; ly=2 ST
```

- `lx`, `ly` report the hit coordinates transformed into the hit layer's **own local cell space** (accounting for shift, scroll, and scale!).
- If no upper/underlay layer matches, replies `layer=0;name=;z=0;lx=<col>;ly=<row>`.

### Pointer Modes (`pointer=`)
| Mode | Behavior in `hit` |
| --- | --- |
| `auto` (default) | Matches if the point hits a populated cell on the layer OR falls inside a layer's visible `panel_bg` region (`panel_a > 0`). |
| `none` / `passthrough` | Always skipped (click-through badges, watermarks, visual overlays). |
| `capture` / `block` | Captures all points inside the layer's region (or entire viewport if no region) even over empty cells — ideal for modal scrims! |
