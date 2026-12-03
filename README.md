# Music Playlist Player — Circular Doubly Linked List (CDLL)

**Course:** 1BAI303 · Data Structures and Applications (III Semester, 2026–27)  
**Assessment:** Capstone AAT — Code a Data Structure into a Real-Life Application  
**Language:** C11 (Pure manual pointer & `malloc`/`free` implementation)

---

## 1. Problem Statement --

Modern music players (Spotify, Apple Music, VLC) need a responsive playback queue that lets listeners:
- Play, pause, and stop the current track
- Skip forward (**Next**) and backward (**Previous**) instantaneously
- Loop seamlessly from the last song back to the first (**Repeat All**), loop one track (**Repeat One**), or stop at the boundary (**No Repeat**)
- Insert songs anywhere (end, beginning, play-next after current song, or a specific position)
- Delete tracks (even the currently playing track or single remaining track) without breaking playback
- Reorder, reverse, shuffle, search, and inspect the queue in both forward and reverse order

---

## 2. Why Circular Doubly Linked List (and Why Not Another Structure)?

In this application, the **Circular Doubly Linked List** is the heart of the music player: every song is a `SongNode` containing `next` and `prev` pointers, `head->prev` points to the tail, and `tail->next` points back to `head`. Playback tracks a `current` pointer directly on the ring.

| Data Structure | Next (`O(1)`) | Previous (`O(1)`) | Repeat-All Wrap (`tail -> head`) | Insert/Delete at Current | Why / Why Not Chosen |
|---|---|---|---|---|---|
| **Circular Doubly Linked List (Chosen)** | **Yes — `O(1)`** | **Yes — `O(1)`** | **Yes — `O(1)` (`tail->next == head`)** | **Yes — `O(1)`** | Natural fit for bidirectional, looping playback and mid-queue edits without shifting elements. |
| **Dynamic / Static Array** | `O(1)` | `O(1)` | Modulo index | `O(n)` shifting | Inserting after current song or deleting from the middle requires shifting up to `n` elements. |
| **Singly Linked List** | `O(1)` | **`O(n)`** | Not circular | `O(n)` to find `prev` | Going to the *Previous* song requires traversing from `head` every time (`O(n)`). |
| **Circular Singly Linked List** | `O(1)` | **`O(n)`** | `O(1)` forward only | `O(n)` for `prev` | Supports Repeat All forward, but *Previous* track still takes `O(n)`. |
| **Stack / Queue** | Restricted | Restricted | No | No mid-queue edit | Restricts access to top/ends; cannot jump, reorder, or traverse both ways freely. |

---

## 3. Data Structure Diagram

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

- **Empty list:** `head = NULL`, `current = NULL`, `count = 0`
- **Single-node ring:** `head->next = head`, `head->prev = head`, `current = head`
- **Non-empty ring:** `head->prev` is always the tail, `tail->next == head`, and every node satisfies `node->next->prev == node` and `node->prev->next == node`.

---

## 4. Operations & Time / Space Complexity

Let `n` be the number of songs currently in the playlist.

| Operation | Function in `playlist.c` | Time Complexity | Space Complexity | Notes |
|---|---|---|---|---|
| Next Song | `playlist_next_song()` | **O(1)** | O(1) | `current = current->next` (wraps in Repeat All) |
| Previous Song | `playlist_prev_song()` | **O(1)** | O(1) | `current = current->prev` (wraps in Repeat All) |
| Play / Pause / Stop | `playlist_play_pause()`, `playlist_stop()` | **O(1)** | O(1) | Updates playback state on `current` |
| Cycle Repeat Mode | `playlist_cycle_repeat_mode()` | **O(1)** | O(1) | Cycles `REPEAT_ALL -> REPEAT_ONE -> NO_REPEAT` |
| Add at Beginning / End / After Current | `playlist_add_at_beginning()`, `playlist_add_at_end()`, `playlist_add_after_current()` | **O(n)** (pointer splice is `O(1)`, duplicate check is `O(n)`) | O(1) | Duplicate check scans `n` songs; relinking pointers is `O(1)` |
| Add at Position `k` | `playlist_add_at_position()` | **O(n)** | O(1) | Traverses shortest half (`min(k, n-k)`) + duplicate check |
| Delete Current Song | `playlist_delete_current()` | **O(1)** | O(1) | Rewires `current->prev` and `current->next`, advances `current` |
| Delete by Title | `playlist_delete_by_title()` | **O(n)** | O(1) | Linear search + `O(1)` pointer removal |
| Delete by Position `k` | `playlist_delete_by_position()` | **O(n)** | O(1) | Traverses shortest direction (`head` or `tail`) + `O(1)` unlink |
| Search & Play by Title | `playlist_play_by_title()` | **O(n)** | O(1) | Case-insensitive linear search on the ring |
| Move / Reorder Song | `playlist_move_song()` | **O(n)** | O(1) | Unlinks node and splices at target position in-place |
| Reverse Playlist | `playlist_reverse()` | **O(n)** | O(1) | Swaps `next` and `prev` pointers of all `n` nodes |
| Shuffle Playlist | `playlist_shuffle()` | **O(n)** | O(n) | Fisher–Yates shuffle using a temporary `SongNode **` array (`malloc`/`free`) |
| Display Forward / Reverse | `display_playlist_details()` | **O(n)** | O(1) | Traverses `next` from `head` or `prev` from `tail` |
| Clear Playlist | `playlist_clear()` | **O(n)** | O(1) | Frees every `SongNode` cleanly via `free()` |

---

## 5. Edge Cases Handled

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
│   └── playlist.h          # SongNode struct, enums, and MusicPlaylist API
├── src/
│   ├── playlist.c          # Manual Circular Doubly Linked List implementation
│   └── main.c              # Menu-driven terminal Music Player
├── tests/
│   └── test_playlist.c     # Automated unit & edge-case tests
├── Makefile                # Build, run, and test targets
├── README.md               # Project documentation
├── AI_LOG.md               # AI usage log
└── SLIDES_OUTLINE.md       # 7-slide presentation outline
```

---

## 7. Build, Run & Test

```bash
# Build the music player
make all

# Run the interactive music player
make run

# Build and run all unit & edge-case tests
make test

# Build and run the full-screen terminal UI (`ring`)
make tui
make run-tui

# Build and run the TUI unit tests
make test-ui

# Remove compiled binaries
make clean
```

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
| `a` | Add song wizard (title → artist → length → position) |
| `d` / `D` | Delete selected / current song (with confirmation) |
| `m` | Move selected song (`j`/`k` to position, `enter` to drop) |
| `/` | Find and play by title |
| `c` | Clear playlist (with confirmation) |
| `l` | Load 6 sample songs |
| `?` / `q` | Toggle help / quit |

Flags: `--theme dark|light`, `--ascii`, `--no-color`, `--sample`, `--help`.

Or compile manually with `gcc`:

```bash
gcc -std=c11 -Wall -Wextra -Werror -Iinclude src/playlist.c src/main.c -o music_player
./music_player
```

---

## 8. Sample Run

```text
====================================================================
          CIRCULAR DOUBLY LINKED LIST MUSIC PLAYER (C11)            
====================================================================
 Status  : [EMPTY] No songs in queue
 Repeat  : REPEAT ALL (Circular)
 Queue   : 0 / 50 songs | Total: 00:00
--------------------------------------------------------------------
Select an option (0-14): 3

[!] Playlist is empty. Add songs first.

Select an option (0-14): abc

[!] Invalid input. Please enter a number between 0 and 14.

Select an option (0-14): 14

[+] Loaded 6 sample song(s) into the playlist.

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

---

## 9. Team Members & Roles

| # | Name | USN | Role & Viva Ownership |
|---|---|---|---|
| 1 | Shourya | 1DS25AI098 | Core CDLL design: `SongNode` struct, `malloc`/`free`, all insertions (`add_at_beginning`, `add_at_end`, `add_after_current`, `add_at_position`), duplicate detection, `playlist_clear` |
| 2 | Saket Kumar | 1DS25AI090 | Deletions and reordering: `delete_current`, `delete_by_title`, `delete_by_position`, `move_song`, `reverse`; single-node and empty-ring pointer handling |
| 3 | Saloni Gupta | 1DS25AI091 | Playback engine: `next_song`, `prev_song`, `play_pause`, `stop`, repeat modes (All / One / None), `play_by_title` search, `shuffle` (Fisher–Yates) |
| 4 | Ridima Jain | 1DS25AI087 | Menu CLI (`fgets`/`strtol` input validation), forward/reverse display, `test_playlist.c` unit and edge-case tests, Makefile, README, `AI_LOG.md` and slides |
