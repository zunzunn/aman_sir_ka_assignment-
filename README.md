# MUSIC PLAYER

<!-- BANNER: save your banner as docs/banner.png and it will appear here. -->
<p align="center">
  <img src="docs/banner.png" alt="MUSIC PLAYER, a quiet terminal music player" width="100%">
</p>

a quiet terminal music player, built on a circular doubly linked list.

course · 1BAI303 Data Structures and Applications, III semester, 2026–27
assessment · Capstone AAT, code a data structure into a real-life application
language · C11, manual pointers with `malloc` / `free`, no dependencies

<!-- SCREENSHOT: save your capture as docs/screenshot.png and this image will appear. -->
<p align="center">
  <img src="docs/screenshot.png" alt="ring, the terminal music player" width="720">
</p>

---

## the idea

a playback queue has to move forward, move back, and loop, all instantly. so every song is a node with `next` and `prev`, the last song points back to the first, and playback is just a `current` pointer travelling around the ring.

```text
         +------------------------------------------------------------------+
         |                                                                  |
         v                                                                  |
   +-----------+       +-----------+       +-----------+       +-----------+ |
   |  Song 1   | next  |  Song 2   | next  |  Song 3   | next  |  Song 4   |-+
   |  (HEAD)   |------>| (CURRENT) |------>|           |------>|  (TAIL)   |
+--|           |<------|           |<------|           |<------|           |
|  +-----------+ prev  +-----------+ prev  +-----------+ prev  +-----------+
|                                                                    ^
+--------------------------------------------------------------------+
```

- empty list: `head = NULL`, `current = NULL`, `count = 0`
- one song: `head->next = head`, `head->prev = head`, `current = head`
- otherwise: `head->prev` is the tail, `tail->next` is the head, and every node satisfies `node->next->prev == node` and `node->prev->next == node`

## why this structure

| structure | next | previous | repeat-all wrap | edit at current | verdict |
|---|---|---|---|---|---|
| circular doubly linked list | O(1) | O(1) | O(1), `tail->next == head` | O(1) | chosen: bidirectional, looping, edits without shifting |
| array | O(1) | O(1) | modulo index | O(n) shifting | inserting or deleting mid-queue moves up to n items |
| singly linked list | O(1) | O(n) | not circular | O(n) to find `prev` | previous means walking from the head |
| circular singly linked list | O(1) | O(n) | forward only | O(n) for `prev` | wraps, but cannot step back cheaply |
| stack / queue | restricted | restricted | no | no | cannot jump, reorder, or walk both ways |

## the player

ring is a full-screen terminal interface over the same playlist. it shows the now playing track, the ring itself with the current song lit, the queue, and a single line of keys. playback is simulated, there is no audio.

| key | action |
|---|---|
| `space` | play / pause |
| `n` `→` | next |
| `p` `←` | previous |
| `r` | repeat: all, one, none |
| `s` | shuffle |
| `v` | reverse |
| `j` `k` `↓` `↑` | move the selection |
| `enter` | play the selected song |
| `a` | add a song |
| `d` | delete the selected song |
| `m` | move the selected song |
| `/` | find a song by title |
| `c` | clear the queue |
| `l` | load six sample songs |
| `?` | help |
| `q` | quit |

options: `--theme dark|light`, `--ascii`, `--no-color`, `--sample`

needs a terminal at least 60 × 20. works in Windows Terminal, Linux terminals and tmux.

## operations

n is the number of songs in the playlist.

| operation | function | time | space | notes |
|---|---|---|---|---|
| next song | `playlist_next_song()` | O(1) | O(1) | `current = current->next`, wraps in repeat all |
| previous song | `playlist_prev_song()` | O(1) | O(1) | `current = current->prev`, wraps in repeat all |
| play / pause / stop | `playlist_play_pause()`, `playlist_stop()` | O(1) | O(1) | updates playback state |
| cycle repeat mode | `playlist_cycle_repeat_mode()` | O(1) | O(1) | all → one → none |
| add at beginning / end / after current | `playlist_add_at_beginning()`, `playlist_add_at_end()`, `playlist_add_after_current()` | O(n) | O(1) | splice is O(1), duplicate check scans n |
| add at position k | `playlist_add_at_position()` | O(n) | O(1) | walks the shorter half, plus duplicate check |
| delete current | `playlist_delete_current()` | O(1) | O(1) | rewires neighbours, advances `current` |
| delete by title | `playlist_delete_by_title()` | O(n) | O(1) | linear search, O(1) unlink |
| delete by position k | `playlist_delete_by_position()` | O(n) | O(1) | walks from the nearer end, O(1) unlink |
| search and play by title | `playlist_play_by_title()` | O(n) | O(1) | case-insensitive linear search |
| move song | `playlist_move_song()` | O(n) | O(1) | unlinks and splices in place |
| reverse | `playlist_reverse()` | O(n) | O(1) | swaps `next` and `prev` on every node |
| shuffle | `playlist_shuffle()` | O(n) | O(n) | Fisher–Yates over a temporary `SongNode **` array |
| display forward / reverse | `display_playlist_details()` | O(n) | O(1) | follows `next` from head or `prev` from tail |
| clear | `playlist_clear()` | O(n) | O(1) | frees every node |

## edge cases

- empty playlist: play, stop, next, previous, delete, search, move, reverse, shuffle and display return `OP_EMPTY_PLAYLIST` without touching a null pointer
- full playlist: capacity is 50 by default, further inserts return `OP_FULL_PLAYLIST`
- single node: `node->next` and `node->prev` both point to the node, and deleting it resets `head` and `current` to `NULL`
- duplicates: a case-insensitive, whitespace-trimmed check on (title, artist) returns `OP_DUPLICATE_SONG`
- not found: searching or deleting a missing title returns `OP_NOT_FOUND`
- invalid input: empty titles or artists, durations of 0 or less, out-of-range positions and non-numeric menu input are rejected without crashing
- repeat boundaries: no repeat stops at the tail on next and holds at the head on previous; repeat all wraps both ways

<<<<<<< HEAD
## build, run, test
=======
- **Empty Playlist:** Play/Pause, Stop, Next, Previous, Delete, Search, Move, Reverse, Shuffle, and Display all return `OP_EMPTY_PLAYLIST` safely without null-pointer dereferences.
- **Full Playlist:** Enforces `max_capacity` (default `50` songs) and rejects insertions with `OP_FULL_PLAYLIST`.
- **Single-Node Circular Link:** Correctly maintains `node->next = node` and `node->prev = node` on insertion, traversal, and resets `head = current = NULL` on deletion.
- **Duplicate Song Detection:** Case-insensitive and whitespace-trimmed check on `(title, artist)` prevents duplicate tracks (`OP_DUPLICATE_SONG`).
- **Not Found:** Searching or deleting a non-existent title returns `OP_NOT_FOUND`.
- **Invalid Input:** Rejects empty titles/artists, non-positive durations (`<= 0`), out-of-range positions, and non-numeric menu inputs (`fgets` + `strtol`) without crashing or infinite looping.
- **Repeat Mode Boundaries:** `NO_REPEAT` stops cleanly at `tail` (Next) and holds at `head` (Previous), while `REPEAT_ALL` loops around `tail <-> head`.

---

## 6. Project Structure

```text
dsa_assi/
├── include/
│   ├── audio.h             # Real audio playback, probing & sample WAV synth API
│   ├── frame.h             # Buffered TUI frame builder
│   ├── playlist.h          # SongNode struct, enums, and MusicPlaylist API
│   ├── term.h              # Cross-platform raw terminal abstraction
│   ├── theme.h             # Dark/light color themes & ASCII/UTF-8 glyphs
│   └── ui.h                # Ring TUI state & input/clock controller
├── src/
│   ├── audio_common.c      # Audio sync, WAV duration probe & 6-track C synth
│   ├── audio_posix.c       # POSIX audio playback (afplay/ffplay/mpv/paplay/aplay)
│   ├── audio_win.c         # Windows MCI (winmm) audio playback
│   ├── frame.c             # Frame buffer & UTF-8 display-width helpers
│   ├── main.c              # Menu-driven terminal Music Player
│   ├── playlist.c          # Manual Circular Doubly Linked List implementation
│   ├── term_posix.c        # POSIX termios/select terminal backend
│   ├── term_win.c          # Windows Console terminal backend
│   ├── theme.c             # Color & glyph initialization
│   ├── tui_main.c          # `ring` TUI entry point & event loop
│   ├── ui.c                # `ring` TUI state machine & keybindings
│   └── ui_view.c           # `ring` TUI layout & renderer
├── tests/
│   ├── test_playlist.c     # Automated CDLL unit & edge-case tests
│   └── test_ui.c           # Automated TUI & audio helper unit tests
├── Makefile                # Build, run, and test targets
├── README.md               # Project documentation
├── AI_LOG.md               # AI usage log
└── SLIDES_OUTLINE.md       # 7-slide presentation outline
```

---

## 7. Build, Run & Test
>>>>>>> c948f28 (music plays but wrong one :()

```bash
make all        # classic menu player        -> music_player
make run        # run the classic menu player
make tui        # the ring interface          -> ring
make run-tui    # run ring with sample songs
make test       # playlist unit and edge-case tests
make test-ui    # interface tests
make clean
```

<<<<<<< HEAD
or by hand:

```bash
gcc -std=c11 -Wall -Wextra -Werror -Iinclude src/playlist.c src/main.c -o music_player
=======
### `ring` TUI Keybindings

| Key | Action |
|---|---|
| `space` | Play / pause |
| `x` | Stop playback |
| `n` / `→`, `p` / `←` | Next / previous song |
| `r` | Cycle repeat mode (`repeat all` → `repeat one` → `no repeat`) |
| `s` / `v` | Shuffle / reverse playlist |
| `j` / `↓`, `k` / `↑` | Move selection |
| `g` / `G` | Jump selection to head / tail |
| `enter` | Play selected song |
| `a` | Add song wizard (title → artist → optional audio file → length → position) |
| `d` / `D` | Delete selected / current song (with confirmation) |
| `m` | Move selected song (`j`/`k` to position, `enter` to drop) |
| `/` | Find and play by title |
| `c` | Clear playlist (with confirmation) |
| `l` | Load 6 synthesized sample songs (`.wav` in `samples/`) |
| `?` / `q` | Toggle help / quit |

Flags: `--theme dark|light`, `--ascii`, `--no-color`, `--sample`, `--dir <folder>`, `--help`, or pass audio files directly (`./ring song1.mp3 song2.wav`).

Audio playback uses built-in OS tools (`afplay` on macOS; `ffplay`/`mpv`/`paplay`/`aplay` on Linux; `winmm` MCI on Windows). Metadata-only tracks without a file path fall back seamlessly to the timer simulator.

Or compile manually with `gcc`:

```bash
gcc -std=c11 -Wall -Wextra -Werror -Iinclude src/playlist.c src/main.c src/audio_common.c src/audio_posix.c -o music_player
./music_player
>>>>>>> c948f28 (music plays but wrong one :()
```

all code builds clean under `-Wall -Wextra -Werror`.

## project layout

```text
.
├── include/
│   ├── playlist.h        SongNode, enums, MusicPlaylist API
│   ├── term.h            terminal layer: raw mode, size, keys, clock
│   ├── frame.h           output buffer
│   ├── theme.h           palettes and glyphs
│   └── ui.h              interface state and key handling
├── src/
│   ├── playlist.c        circular doubly linked list
│   ├── main.c            classic menu player
│   ├── tui_main.c        ring entry point
│   ├── ui.c              keys, prompts, playback clock
│   ├── ui_view.c         drawing
│   ├── frame.c
│   ├── theme.c
│   ├── term_posix.c      Linux and macOS
│   └── term_win.c        Windows
├── tests/
│   ├── test_playlist.c
│   └── test_ui.c
├── docs/
│   └── screenshot.png
├── Makefile
├── README.md
├── AI_LOG.md             AI usage log
└── SLIDES_OUTLINE.md     presentation outline
```

## classic menu, sample run

<details>
<summary>show</summary>

```text
====================================================================
          CIRCULAR DOUBLY LINKED LIST MUSIC PLAYER (C11)
====================================================================
 State   : [STOPPED]  |  Track 1 of 6  |  Repeat: REPEAT ALL (Circular)
 Playing : "Blinding Lights" - The Weeknd (03:20)
 Links   : Prev <- ["Midnight City"]  |  Next -> ["Bohemian Rhapsody"]
 Queue   : 6 / 50 songs | Total Duration: 27:01
--------------------------------------------------------------------
Select an option (0-14): 12
Display order (1 = Forward, 2 = Reverse): 1

--- Playlist (FORWARD: Head -> Tail) ---
Pos  Title                     Artist                Length   Marker
--------------------------------------------------------------------
1    Blinding Lights           The Weeknd            03:20    HEAD, NOW PLAYING
2    Bohemian Rhapsody         Queen                 05:54
3    Levitating                Dua Lipa              03:23
4    Starboy                   The Weeknd            03:50
5    Hotel California          Eagles                06:31
6    Midnight City             M83                   04:03    TAIL
--------------------------------------------------------------------
Circular Link: TAIL ("Midnight City")->next == HEAD ("Blinding Lights")
```

</details>

## team

| # | name | USN | owns |
|---|---|---|---|
| 1 | Chunchun | zunzunn | core CDLL design: `SongNode`, `malloc` / `free`, all insertions (`add_at_beginning`, `add_at_end`, `add_after_current`, `add_at_position`), duplicate detection, `playlist_clear` |
| 2 | Kachori_lover | doublerook777 | deletions and reordering: `delete_current`, `delete_by_title`, `delete_by_position`, `move_song`, `reverse`; single-node and empty-ring handling |
| 3 | Topper#1 | 1DS25AI091 | playback engine: `next_song`, `prev_song`, `play_pause`, `stop`, repeat modes, `play_by_title`, `shuffle` (Fisher–Yates) |
| 4 | Topper#2 | Logitghost | menu CLI (`fgets` / `strtol` validation), forward and reverse display, `test_playlist.c`, Makefile, README, `AI_LOG.md`, slides |
