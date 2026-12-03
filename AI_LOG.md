# AI Usage Log (`AI_LOG.md`)

**Course:** 1BAI303 · Data Structures and Applications  
**Project:** Music Playlist Player using Circular Doubly Linked List (C11)  
**AI Tool Used:** Antigravity  

---

## 1. Key Prompts Used

| # | Prompt Summary | Purpose |
|---|---|---|
| 1 | *"We are making a music player, can you build it for me"* (with Capstone AAT specification sheet) | Design and implement a menu-driven music player centered around a manually coded Circular Doubly Linked List. |
| 2 | *"make it in c"* | Convert the entire implementation, CLI, test suite, Makefile, and documentation to pure standard C (`-std=c11`) with manual `malloc`/`free`. |

---

## 2. What AI Generated

1. **Header & Types (`include/playlist.h`):**
   - Defined `SongNode` with `next` and `prev` pointers, `RepeatMode`, `PlaybackState`, `OpStatus`, and `MusicPlaylist`, plus the `playlist_*` function prototypes.
2. **Core Data Structure (`src/playlist.c`):**
   - Implemented all Circular Doubly Linked List operations manually using `malloc`/`free` (`playlist_add_at_end`, `playlist_add_at_beginning`, `playlist_add_after_current`, `playlist_add_at_position`, `playlist_delete_current`, `playlist_delete_by_title`, `playlist_delete_by_position`, `playlist_clear`, `playlist_next_song`, `playlist_prev_song`, `playlist_play_by_title`, `playlist_play_by_position`, `playlist_move_song`, `playlist_reverse`, `playlist_shuffle`, and `playlist_verify_integrity`).
3. **Interactive CLI (`src/main.c`) & Build (`Makefile`):**
   - Built the 14-option menu-driven C player with live "Now Playing" status, `Prev` / `Next` pointer preview, forward & reverse traversal display, sample track loader, and `fgets`/`strtol` input validation.
4. **Automated Tests (`tests/test_playlist.c`):**
   - Added C unit tests covering empty playlist, full capacity, invalid input, duplicate song rejection, single-node circular invariants, multi-node insertions/deletions, repeat modes, move/reverse/shuffle, and `free()` cleanup.
5. **Documentation (`README.md`, `SLIDES_OUTLINE.md`):**
   - Updated complexity analysis, data structure comparison, ASCII diagram, and slide-by-slide outline for C11.

---

## 3. What Our Team Reviewed, Changed, or Fixed

> **Reminder for Viva:** Review every file line-by-line, customize any features or sample tracks you want, and log your own changes below so each group member can explain every line.

- **C11 Port & Verification:** Replaced C++ classes/`std::string` with `struct SongNode`, bounded `char` arrays (`snprintf`/`trim_copy`), manual `malloc`/`free`, and `gcc -std=c11 -Wall -Wextra -Werror`.
- **Code Walkthrough & Ownership:** *(Fill in which team member reviewed/modified which functions, e.g., pointer rewiring in `playlist_move_song` / `playlist_reverse`, custom sample songs, or additional test cases.)*
- **Git Commit History:** *(Record your individual team commits when pushing to your GitHub repository.)*

---

## 4. `ring` Terminal UI Extension (Branch `feat/tui-ring`)

- **Platform Shim (`include/term.h`, `src/term_win.c`, `src/term_posix.c`):** Raw mode, alternate screen, cursor hide/show, UTF-8 / VT processing on Windows, `ReadConsoleInputW` / `select` key input with byte-sequence decoding, monotonic clock, and `atexit` / signal / console-ctrl restoration.
- **Frame & Theme (`include/frame.h`, `src/frame.c`, `include/theme.h`, `src/theme.c`):** Growable output buffer, UTF-8 display-width & truncation (`utf8_trunc`), dark/light palettes with truecolor / xterm-256 / `NO_COLOR` fallback, and Unicode/ASCII glyph sets.
- **UI State & Renderer (`include/ui.h`, `src/ui.c`, `src/ui_view.c`, `src/tui_main.c`):** Single-key playback controls, simulated playback clock with auto-advance, ring visualization with windowing, scrollable queue, add/find/move/delete/clear prompts, help overlay, and CLI flags (`--theme`, `--ascii`, `--no-color`, `--sample`).
- **Verification (`tests/test_ui.c`, `docs/tui-notes.md`, `Makefile`):** Pure unit tests for UTF-8 truncation, duration parsing, key decoding, layout/render smoke tests, and clock logic; verified `include/playlist.h` and `src/playlist.c` remain unchanged.
