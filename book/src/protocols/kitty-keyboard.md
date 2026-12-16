# Kitty Keyboard Protocol (`CSI u`)

`term` implements the full **Kitty Keyboard Protocol** (`CSI u`) alongside XTerm `modifyOtherKeys`, enabling unambiguous key reporting (e.g. distinguishing `Ctrl+I` from `Tab`, `Ctrl+[` from `Escape`, `Ctrl+Shift+A` from `Ctrl+A`, release events, and alternate shifted/layout keys) for modern TUI apps such as Neovim, Helix, Kakoune, fish, and `oslo`.

![Kitty Keyboard Protocol (CSI u) Disambiguated Keys & Stack Isolation](images/proto-kitty-kbd.png)

## Progressive Enhancement Stack

Main and alternate screen buffers each maintain an **independent 64-entry mode stack**. Entering or exiting the alternate screen never leaks keyboard enhancement flags into the parent shell.

| Sequence | Operation | Description |
| --- | --- | --- |
| `CSI > flags u` | Push | Push `flags` bitmask onto the active buffer's stack (default `0` if omitted) |
| `CSI < [n] u` | Pop | Pop `n` entries from the stack (default `1`; clamps safely to empty = `0`) |
| `CSI = flags [; mode] u` | Set / Modify | Modify current top-of-stack flags: `mode=1` replace (default), `2` bitwise OR, `3` bitwise AND-NOT |
| `CSI ? u` | Query | Replies with `CSI ? <current_flags> u` |

## Enhancement Flags Bitmask

| Bit | Value | Name | Behavior |
| --- | --- | --- | --- |
| 0 | `1` | Disambiguate escape codes | Encode `Esc`, `Ctrl+key`, `Alt+key`, and functional keys unambiguously using `CSI codepoint ; mods u` |
| 1 | `2` | Report event types | Append `:1` (press), `:2` (repeat), and `:3` (release) to the modifier field |
| 2 | `4` | Report alternate keys | Append `:shifted_key:base_layout_key` to the keycode field |
| 3 | `8` | Report all keys as escape codes | Report every key — including printable ASCII, `Enter`, `Tab`, `Backspace`, and bare modifiers — as `CSI u` |
| 4 | `16` | Report associated text | Append `;utf32_cp1:utf32_cp2...` as the third CSI parameter containing produced Unicode text |

## Wire Encoding

```text
CSI unicode-key-code [:shifted-key [:base-layout-key]] ; modifiers [:event-type] ; text-as-codepoints u
```

### Modifier Bitmask (`modifiers = 1 + mask`)

| Bit | Value | Modifier |
| --- | --- | --- |
| 0 | `1` | `Shift` |
| 1 | `2` | `Alt` |
| 2 | `4` | `Ctrl` |
| 3 | `8` | `Super` |
| 4 | `16` | `Hyper` |
| 5 | `32` | `Meta` |
| 6 | `64` | `CapsLock` |
| 7 | `128` | `NumLock` |

For example:
- `Ctrl+Shift+A` (press, flags = `1`): `CSI 97 ; 6 u` (`1 + 1 (Shift) + 4 (Ctrl) = 6`).
- `Ctrl+Shift+A` (release, flags = `3`): `CSI 97 ; 6:3 u`.
- `Escape` (press, flags = `1`): `CSI 27 u`.

## XTerm `modifyOtherKeys` Compatibility

For older applications that negotiate `modifyOtherKeys` instead of Kitty `CSI u`:

| Sequence | Behavior |
| --- | --- |
| `CSI > 4 ; 0 m` | Disable `modifyOtherKeys` |
| `CSI > 4 ; 1 m` | Enable level 1 (modified non-conflicting keys sent as `CSI 27 ; mods ; key ~`) |
| `CSI > 4 ; 2 m` | Enable level 2 (all modified keys sent as `CSI 27 ; mods ; key ~`) |
| `CSI ? 4 m` | Query current `modifyOtherKeys` level (`CSI > 4 ; <level> m`) |

When Kitty keyboard flags (`flags > 0`) are active on the current screen, Kitty encoding takes precedence over `modifyOtherKeys`.
