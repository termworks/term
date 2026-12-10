# OSC 21 — Kitty Unified Color Control

| Property | Value |
| --- | --- |
| **OSC Code** | `21` |
| **Name** | Kitty Unified Color Protocol |
| **Terminators** | `BEL` (`0x07`) or `ST` (`ESC \`) |
| **Reply** | Single combined `ESC ] 21 ; <k1>=<v1> ; <k2>=<v2> ... <caller-terminator>` for all queried keys |
| **Lua Hooks** | `term.on.osc` (`code = 21`) |
| **Source** | `src/core/screen/osc.fol` |

![OSC 21 Kitty Unified Color Control screenshot](images/osc-21.png)

## Wire Format

```text
ESC ] 21 ; <item1> [ ; <item2> ... ] <BEL | ST>
```

Each `<item>` takes one of four forms:

| Form | Meaning |
| --- | --- |
| `<key>=?` | Query the current color value of `<key>` |
| `<key>=<color-spec>` | Set `<key>` to `<color-spec>` (supports full CSS Color 4, `#hex`, `rgb:`, X11 names, and `@<opacity>` where supported) |
| `<key>=` | Reset `<key>` dynamic override (unset) |
| `<key>` (bare, no `=`) | Reset `<key>` back to its configured theme default |

## Supported Keys

| Key | Description |
| --- | --- |
| `0` .. `255` | Indexed 256-color palette entries |
| `foreground` | Default text foreground color |
| `background` | Default background color (triggers DEC `?2031` `CSI ?997;1\|2n` if luminance crosses 128) |
| `cursor` | Cursor fill color |
| `cursor_text` | Text color drawn under a block cursor |
| `selection_foreground` | Highlighted selection text color |
| `selection_background` | Highlighted selection background color |
| `visual_bell` | Flash color for visual bell |
| `transparent_background_color1` .. `transparent_background_color7` | Per-color transparent background overrides; accept optional `@<opacity>` suffix (`0..1000`, e.g. `#1e1e2e@850`) |

## Replies

All queried items in a single OSC 21 sequence are answered together in **one combined OSC 21 reply**:

```text
ESC ] 21 ; foreground=rgb:fbfb/f3f3/f9f9 ; background=rgb:1212/0c0c/1010 <BEL | ST>
```

- Unset optional colors reply as `<key>=` (empty value).
- Unrecognized keys are echoed back as `unknown=<unpadded-base64-key>` per the Kitty specification.

## Behavior & State

- Replaces multiple legacy OSC 4 / 10 / 11 / 12 / 17 / 19 / 104 / 110–119 round-trips with a single atomic request and reply.
- All colors modified via OSC 21 are included in color stack snapshots ([OSC 30001](osc-30001.md) / [OSC 30101](osc-30101.md)).

## Lua Interception

```lua
-- Log queried keys from tools probing OSC 21
term.osc[21] = function(ev)
  if ev.body:find("=%?") then
    term.state.last_osc21_query = ev.body
  end
end
```

## Shell Examples

```bash
# Query foreground, background, and color 1 in a single round-trip
printf '\033]21;foreground=?;background=?;1=?\033\\'

# Set foreground, background, and transparent_background_color1 with 80% opacity
printf '\033]21;foreground=#fbf3f9;background=#120c10;transparent_background_color1=#120c10@800\033\\'

# Reset foreground and background back to configured theme defaults
printf '\033]21;foreground;background\033\\'
```
