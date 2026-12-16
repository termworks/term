# Bidirectional Text (UAX #9 BiDi)

`term` implements the core **Unicode Bidirectional Algorithm (UAX #9)** directly in the rendering pipeline so right-to-left (RTL) scripts such as **Hebrew** and **Arabic** render in correct visual order while keeping embedded left-to-right (LTR) text, ASCII digits, and logical cell coordinates intact.

![Unicode UAX #9 Bidirectional Text — Arabic, Hebrew, LTR Digits & Bracket Mirroring](images/proto-bidi-rtl.png)

## Zero-Cost Fast Path

Every terminal row performs a single linear scan for RTL or BiDi control codepoints (`cp >= U+0590`). Standard ASCII, Latin, Greek, Cyrillic, and CJK rows exit immediately with **zero allocations and zero reordering overhead**.

## Supported UAX #9 Rules

When a row contains RTL characters or directional controls, `term` computes a visual-to-logical column map:

- **Paragraph Direction (`P2`/`P3`)**: Determined from the first strong directional character (`L`, `R`, or `AL`) outside directional isolates.
- **Explicit Isolates & Overrides (`X1`–`X8`)**: Supports `LRI` (`U+2066`), `RLI` (`U+2067`), `FSI` (`U+2068`), `PDI` (`U+2069`), `LRE`/`RLE`/`LRO`/`RLO`/`PDF` (`U+202A..U+202E`).
- **Weak Types (`W2`–`W7`)**: Resolves `AL -> R`, European vs Arabic-Indic numbers (`EN`/`AN`), numeric separators (`ES`/`CS`), and terminators (`ET`).
- **Neutral Resolution (`N1`–`N2`)**: Resolves spaces and punctuation between surrounding strong runs or paragraph direction.
- **Implicit Levels & Reordering (`I1`–`I2`, `L1`–`L2`)**: Keeps numbers (`123`, `42`) running left-to-right even inside RTL paragraphs and resets trailing whitespace to paragraph direction.
- **Glyph Mirroring (`L4`)**: Automatically mirrors paired brackets `()`, `[]`, `{}`, `<>`, `«»`, `‹›` on odd (RTL) embedding levels.

## DECSET Control (`?2501`)

Applications that perform their own BiDi reordering (such as full-screen editors or custom TUI frameworks) can toggle terminal-side BiDi at runtime:

```sh
printf '\033[?2501l'   # disable BiDi reordering (logical order)
printf '\033[?2501h'   # enable BiDi reordering (default)
```

Selection, search highlights, markers, and cursor placement automatically follow the visual-to-logical mapping across GPU, Wayland SHM, DRM/KMS, and `+screenshot` renderers.
