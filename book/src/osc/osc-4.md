# OSC 4 — Set / Query 256-Color Palette

| Property | Value |
| --- | --- |
| **OSC Code** | `4` |
| **Name** | Set / Query Indexed 256-Color Palette |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | On `?`: `ESC ] 4 ; <idx> ; rgb:RRRR/GGGG/BBBB <caller-terminator>` |
| **Lua Hooks** | `term.on.osc` (`code = 4`) |
| **Source** | `src/core/screen/osc.fol` |

![OSC 4 Dynamic 256-Color Palette](images/osc-4.png)

## Wire Format

```text
ESC ] 4 ; <index> ; <color-spec | ?> [ ; <index> ; <color-spec | ?> ... ] <BEL | ST>
```

## Parameters

- `<index>`: Palette slot integer `0..255` (`0..15` ANSI standard/bright colors, `16..231` 6x6x6 RGB cube, `232..255` grayscale ramp). Out-of-range indices are ignored.
- `<color-spec>`: Any color accepted by `osc::parse_hex_color` (`#RGB`, `#RRGGBB`, `rgb:R/G/B`, CSS Color 4 `oklch(...)` / `oklab(...)` / `lab(...)` / `lch(...)` / `color(display-p3 ...)`, or X11/CSS named color).
- `?`: Queries the current RGB value of `<index>`.
- Multiple `<index>;<spec>` pairs may be chained in a single OSC 4 sequence.

## Replies

For each pair whose spec is `?`, `term` writes back:

```text
ESC ] 4 ; <index> ; rgb:RRRR/GGGG/BBBB <BEL | ST>
```

where each 8-bit channel `XX` is expanded to 16-bit `XXXX` and the terminator matches the request's terminator.

## Behavior & State

- Mutates the live 256-entry palette (`Screen.palette[idx]`) immediately and marks the viewport dirty so all cells referencing that indexed color repaint on the next frame.
- Use [OSC 104](osc-104.md) to reset individual entries or the entire palette back to the configured theme defaults.
- Palette snapshots are saved/restored by [OSC 30001](osc-30001.md) / [OSC 30101](osc-30101.md) and `CSI # P` / `CSI # Q`.

## Lua Interception

```lua
-- Log or block palette overrides when running a locked theme
term.osc[4] = function(ev)
  if term.state.lock_palette and not ev.body:find(";%?$") then
    return false
  end
end
```

## Shell Examples

```bash
# Set ANSI color 1 (red) and color 4 (blue) in one sequence
printf '\033]4;1;#f38ba8;4;oklch(0.72 0.14 255)\033\\'

# Query ANSI color 1
printf '\033]4;1;?\033\\'
```
