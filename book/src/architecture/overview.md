# System Overview

`term` is organized into five clean layers under `src/`, separating pure terminal logic from platform/OS adapters and display backends:

```text
src/
├── main.fol          # Entrypoint: CLI prescan -> subcommand or session -> KMS/Wayland
├── cli/              # +subcommands, term @ IPC client, term api RPC client, +unicode-input
├── core/             # Platform-independent logic (no GL/Wayland/DRM dependencies)
│   ├── app/          # Config structs, layout engine, UI overlay state, hooks, Unicode tables
│   ├── config/       # CLI parser, KV parsers, Lua host & plugin loader, 15 built-in themes
│   ├── screen/       # VT500/UTF-8 parser, CSI/DCS/SGR/modes, 31 OSCs, Kitty gfx, reflow, search
│   ├── input/        # Key encoding, Kitty CSI u, mouse maps, keybinds, temporal gesture engine
│   ├── ipc/          # JSON IPC wire codec, constant-time auth, --match DSL
│   ├── lua/          # Live Lua 5.4 runtime (luna): API prelude, watchers, rules, hooks, RPC
│   ├── dbus/         # Pure-FOL D-Bus wire client (notifications, portal color-scheme, watches)
│   ├── sprites/      # Procedural sprite rasterizer (box, block, braille, powerline, geometric)
│   ├── media/        # Pure-FOL PNG decoder & MediaStore RGBA frame store
│   ├── proc/         # /proc foreground process, shell, SSH, and multiplexer inspection
│   └── font/         # Built-in 8x16 bitmap fallback font
├── platform/         # Hardware & C library adapters (loaded via binds.fol + dynlib)
│   ├── gpu/          # Surfaceless EGL + GLES 3.0 + GBM DMA-BUF instanced renderer & shaders
│   ├── font/         # FreeType2 + Fontconfig + HarfBuzz shaping & rasterization
│   ├── kms/          # DRM/KMS + libseat + libudev + evdev VT console adapter
│   ├── xkb/          # libxkbcommon + Compose state
│   ├── dynlib/       # Runtime shared library discovery across Nix/Linux paths
│   └── rawfd/        # Raw file descriptor adoption helpers
├── render/           # Bridges between core::screen and GPU / SHM / KMS framebuffers
└── backend/          # Event loops and windowing protocols
    ├── wayland/      # Pure-FOL Wayland wire protocol + GPU/SHM/fallback loops + tabs + IPC
    └── kms/          # DRM/KMS GPU/dumb-buffer/fallback boot console loops
```

## Event Loop Design

Every backend runs a single-threaded, `poll()`-driven event loop with zero busy-waiting:

- **Wayland socket** (`client.sock`) — Compositor events, input, clipboard/DnD, frame callbacks, configures
- **PTY master(s)** (`master` + background tab FDs) — Non-blocking 64 KiB reads fed directly into `Screen::feed_u8`
- **Signal FD** (`signalfd`) — `SIGINT`, `SIGTERM`, `SIGUSR1`/`SIGUSR2` (live reload), and `SIGCHLD` (instant close when the active shell exits even if background jobs still hold `/dev/pts/N`)
- **Timer FDs** (`timerfd`) — Cursor blink (suppressed when cursor is hidden or blinking stopped), key repeat, Lua timers & gesture deadlines
- **Inotify FDs** — Config/plugin hot-reload + user `term.watch.*` file/dir watchers
- **D-Bus FD** — Portal dark/light theme changes, desktop notification actions/close signals, and custom `term.watch.dbus` signals
- **IPC & RPC sockets** — `term @` remote control server, single-instance listener, and `term api` live Lua RPC server

## Viewport-First Deferred Resize Reflow

During interactive window drag-resizes (`Screen::resize_interactive` in `src/core/screen/reflow.fol`), `term` reflows **only** the hot scrollback ring (≤ 128 rows) and live viewport while keeping the cold scrollback archive untouched in O(1) at its recorded width (`deferred_cols`). Full cold reflow (`flush_deferred_reflow`) runs automatically once resize settles (120 ms idle), or immediately on demand if the user scrolls up into cold history, starts a search, or spills hot rows past `SB_HOT_CAP`.

**Before (eager full-cold reflow on every resize tick):**

![Before: eager full-cold reflow taking 16.42 ms on 3,000 lines](images/deferred-reflow-before.png)

**After (viewport-first deferred cold reflow — 19.6× faster, O(1) in cold depth):**

![After: viewport-first deferred reflow taking 0.84 ms on 3,000 lines](images/deferred-reflow-after.png)

## Self-Contained Relocatable Scrollback Arena (`PageList` / `TPG1`)

Once a 256-row cold scrollback page fills (`src/core/screen/page_arena.fol`, `scrollback_cold.fol`), `seal_cold_chunk()` packs its 10 working vectors into a single offset-addressed, `memcpy`-relocatable `TPG1` byte slab (`Header | Rows | Interned Styles | Runs | ASCII`) and drops the working vectors immediately. Lookups read directly from byte offsets inside the slab with zero deserialization, O(1) `PagePin { page_id, row_in_page, col }` handles resolve against `head_page_id`, and hitting the scrollback limit recycles head slots directly to the tail in O(1).

**Before (10 separate 64-bit heap vectors per 256-row chunk):**

![Before: 10-vector heap ColdChunk per 256 rows](images/page-arena-before.png)

**After (single flat relocatable `TPG1` slab per page + O(1) `Pin`s):**

![After: relocatable TPG1 page arena at 70 bytes/row](images/page-arena-after.png)

### Lazy LZ4 Scrollback Compression (`src/core/screen/page_lz4.fol`)

Sealed `TPG1` pages beyond the 2-page warm tail are compressed in-memory using a zero-dependency pure-FOL LZ4 block encoder (`lz4_compress_block`), dropping their uncompressed slab immediately (`76.8%` additional RAM reduction on already-packed `TPG1` slabs). Scrolling back into cold history lazily decompresses only the visible pages (`warm_cold_window`), and leaving them drops the uncompressed copy in O(1) without re-compressing because `slab_lz4` stays immutable.

**Before (uncompressed `TPG1` slabs in RAM):**

![Before: 108.6 KB uncompressed TPG1 slabs across 7 pages](images/page-lz4-before.png)

**After (lazy LZ4 warm compression — 76.8% RAM drop):**

![After: 24.6 KB LZ4 compressed TPG1 slabs](images/page-lz4-after.png)

### Trigram Bloom Search & Encrypted `VteSnake` Spill (`trigram_index.fol`, `page_spill.fol`)

Each sealed page carries a 256-byte (2,048-bit) case-insensitive trigram Bloom filter computed before compression. During literal and regex searches (`search.fol`), non-matching cold pages are skipped in O(1) without decompressing or decrypting (`14 / 15` pages skipped on 4,000-line log search). When opt-in `VteSnake` disk spilling is enabled (`enable_disk_spill`), cold LZ4 blobs beyond the RAM budget are encrypted with a pure-FOL RFC 8439 ChaCha20 stream cipher (ephemeral RAM-only 256-bit key, unique `page_id` nonce) into an anonymous `memfd_create` mmap ring, leaving only the 256-byte trigram filter in RAM (`10.5 bytes/row` total).

**Before (linear cell scan across every cold page + heap-only cap):**

![Before: linear search and heap-pinned cold scrollback](images/trigram-spill-before.png)

**After (93.3% cold pages skipped via trigram Bloom + ChaCha20 `VteSnake` spill):**

![After: trigram Bloom search and encrypted VteSnake spill at 42.2 KB RAM](images/trigram-spill-after.png)

## Instant Replay Frame Delta Ring

`src/core/screen/replay.fol` records a bounded (default 16 MiB) ring of LZ4-compressed viewport keyframes and row-level delta frames — including alternate-screen TUIs (`htop`, `nvim`, `less`) and frames wiped by `clear` (`CSI 2 J`):

- **Automatic capture**: captures immediately before `CSI 2 J` / `CSI 22 J` erasures and `CSI ?1049h` / `CSI ?1049l` alt-screen transitions, plus throttled periodic captures (~12 Hz) on dirty frames while deduplicating unchanged screen hashes.
- **GOP delta compression**: emits a full LZ4 keyframe every 16 frames (or on dimension change) and compact LZ4 row deltas in between, evicting oldest GOPs cleanly when the ring exceeds budget.
- **Non-blocking scrubber**: pressing `ctrl+shift+b` (`toggle_instant_replay`) or running `term @ replay enter` pauses live presentation while the PTY keeps recording in the background; `Left`/`Right`/`PgUp`/`PgDn`/`Home`/`End` scrub frames, normal mouse selection + `ctrl+shift+c` copy text straight from historical frames, and `Esc`/`q` returns to live output.

**Before (alt-screen exit or `clear` wipes transient output permanently):**

![Before: alt-screen TUI wiped permanently on exit or clear](images/instant-replay-before.png)

**After (Instant Replay scrubs back into the wiped alt-screen TUI frame in full color at ~3 KB LZ4):**

![After: live GPU Instant Replay recovering wiped alt-screen diagnostic TUI](images/instant-replay-after.png)

## Direct Linux `io_uring` PTY Reactor & Flood Coalescing

`src/platform/iouring/` (`uring_sys.asm`, `lib.fol`) invokes Linux `io_uring_setup` (425) and `io_uring_enter` (426) via direct x86_64 syscalls with **zero `liburing` runtime dependency**, falling back transparently to `poll()` when `io_uring` is unavailable or blocked by seccomp:

- **Zero-copy 4×64 KiB `IOSQE_IO_LINK` batches**: submits 4 strictly-ordered `IORING_OP_READ` SQEs per `io_uring_enter` syscall into pinned buffers and feeds them directly into `Screen::feed_u8_n` (`vt_simd.asm`) with zero extra allocation or memcpy.
- **Dirty-Row `RenderStatePair` Double-Buffering (`src/core/screen/render_state.fol`)**: captures dirty-row bitmasks and cursor metadata into alternating front/back snapshot slots (`snapshot_gen`) prior to GPU submission.
- **Keyboard-Priority Adaptive Flood Coalescing (`PtyFloodState`)**: services `wl_keyboard` / `wl_pointer` events ahead of PTY drains, polls the Wayland socket non-blockingly every 8 batches to preempt floods immediately on input, and coalesces redundant intermediate repaints within one refresh interval (`flood_coalesced_frames`, `kbd_preempts`, `io_backend`, `io_sqes`, `io_enters` exposed in `term @ ls`).

**Before (synchronous `poll()` read loop without `io_uring` or mid-flood paint coalescing):**

![Before: poll() PTY read loop](images/iouring-pty-before.png)

**After (direct Linux `io_uring` 4×64 KiB batches, 124 coalesced mid-flood frames, and keyboard-priority preemption):**

![After: io_uring PTY reactor and flood coalescing](images/iouring-pty-after.png)

## Language & Dependencies

`term` is written in **FOL** (`build.fol`) with `fol_model = "memo"`. Its sole external FOL package dependency is **`luna`** (`https://github.com/fol-libs/luna`), providing the embedded Lua 5.4 VM. All C library interop is declared cleanly in `binds.fol` using `pkg-config`.
