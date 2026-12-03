# Presentation Outline (7 Slides)

Use this structure to build your 6–8 slide PowerPoint / Google Slides deck for the live demo & viva.

---

## Slide 1 — Title Slide
- **Title:** Music Playlist Player using Circular Doubly Linked List
- **Subtitle:** 1BAI303 · Data Structures and Applications · Capstone AAT (2026–27)
- **Team Members:** Names, USNs, and Section

---

## Slide 2 — Problem Statement & Real-Life Fit
- Why a music player needs more than a static list:
  - Instant **Next** & **Previous** track skipping
  - **Repeat All** (wrap from last song back to first) & **Repeat One**
  - Adding "Play Next" songs right after the current track
  - Removing tracks mid-playback without shifting the entire queue
- Goal: Build a menu-driven **C** application where the **Circular Doubly Linked List** drives every operation.

---

## Slide 3 — Why Circular Doubly Linked List? (Comparison)
- Include the comparison table from `README.md`:
  - **Array:** `O(n)` mid-queue insert/delete due to shifting.
  - **Singly Linked List / Circular Singly Linked List:** `O(n)` for Previous Track (must walk from `head`).
  - **Stack / Queue:** Restricted ends; cannot jump, reorder, or traverse bidirectionally.
  - **Circular Doubly Linked List:** `O(1)` Next, `O(1)` Previous, `O(1)` wrap-around (`tail->next == head`, `head->prev == tail`), `O(1)` deletion of `current`.

---

## Slide 4 — Data Structure Design & Diagram
- Show the `struct SongNode` layout (`id`, `title`, `artist`, `duration_sec`, `next`, `prev`) and `MusicPlaylist` pointers (`head`, `current`, `count`).
- Include the circular ring diagram (`HEAD <-> Node 2 <-> ... <-> TAIL <-> HEAD`).
- Highlight key invariants:
  - Single node: `node->next == node` and `node->prev == node`
  - Empty queue: `head == NULL`, `current == NULL`, `count == 0`

---

## Slide 5 — Operations & Time Complexity
- Table of core C operations:
  - `playlist_next_song()` / `playlist_prev_song()` — **O(1)**
  - `playlist_delete_current()` — **O(1)**
  - `playlist_add_at_beginning()` / `playlist_add_at_end()` / `playlist_add_after_current()` — **O(n)** (due to duplicate check; splice is **O(1)**)
  - `playlist_add_at_position()` / `playlist_delete_by_position()` — **O(n)** (uses `count/2` shortest-half traversal)
  - `playlist_play_by_title()` / `playlist_delete_by_title()` — **O(n)**
  - `playlist_reverse()` — **O(n)** time, **O(1)** extra space (swaps `next` & `prev`)
  - `playlist_shuffle()` — **O(n)** time, **O(n)** space (Fisher–Yates on temporary `SongNode **` array with `malloc`/`free`)

---

## Slide 6 — Edge Cases & Live Demo Screenshots
- Edge cases demonstrated:
  1. Empty playlist operations -> `[!] Playlist is empty`
  2. Full playlist (`count == max_capacity`) -> `[!] Playlist is full`
  3. Duplicate `(title, artist)` -> rejected (case-insensitive)
  4. Invalid numeric/string/duration input -> safely handled (`fgets` + `strtol`)
  5. Repeat modes (`REPEAT_ALL` wrap vs `NO_REPEAT` boundary)
- *(Paste 2–3 terminal screenshots from running `./music_player` and `./test_playlist`.)*

---

## Slide 7 — AI Collaboration Log & Individual Contributions
- **AI Tool:** Antigravity
- **What AI helped with:** Boilerplate scaffolding, CLI formatting, automated C test structure, documentation draft.
- **What we did / verified:** Pointer logic review (`playlist_move_song`, `playlist_reverse`, `delete_node`), `malloc`/`free` cleanup, compilation with `gcc -std=c11 -Wall -Wextra -Werror`, live testing, and viva walkthrough.
- **Per-member ownership:** List each student's modules & functions.
