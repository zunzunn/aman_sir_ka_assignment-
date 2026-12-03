# `ring` TUI — Verified `playlist.c` State Transitions

Verified against `src/playlist.c` (commit `4221a1f`, with `playlist_cycle_repeat_mode` NULL check from `b7e18b4` already merged on `main`).

## Playback State Transitions

- **`playlist_play_pause(pl)`**
  - Empty or `current == NULL` → `OP_EMPTY_PLAYLIST` (no state change).
  - `STATE_PLAYING` → `STATE_PAUSED` (`OP_OK`).
  - `STATE_PAUSED` or `STATE_STOPPED` → `STATE_PLAYING` (`OP_OK`).
- **`playlist_stop(pl)`**
  - Empty → `OP_EMPTY_PLAYLIST`.
  - Sets `playback_state = STATE_STOPPED` without moving `current` (`OP_OK`).
- **`playlist_next_song(pl)`**
  - Empty or `current == NULL` → `OP_EMPTY_PLAYLIST`.
  - `REPEAT_ONE` → keeps `current`, sets `playback_state = STATE_PLAYING` (`OP_OK`).
  - `NO_REPEAT` at tail (`current == head->prev`) → sets `playback_state = STATE_STOPPED`, returns `OP_AT_BOUNDARY`.
  - Otherwise → `current = current->next`, sets `playback_state = STATE_PLAYING` (`OP_OK`).
  - *Note:* Always transitions to `STATE_PLAYING` on success, even if previously stopped or paused.
- **`playlist_prev_song(pl)`**
  - Empty or `current == NULL` → `OP_EMPTY_PLAYLIST`.
  - `REPEAT_ONE` → keeps `current`, sets `playback_state = STATE_PLAYING` (`OP_OK`).
  - `NO_REPEAT` at head (`current == head`) → returns `OP_AT_BOUNDARY` without modifying `current` or `playback_state`.
  - Otherwise → `current = current->prev`, sets `playback_state = STATE_PLAYING` (`OP_OK`).
- **`playlist_play_by_position(pl, pos)`** / **`playlist_play_by_title(pl, title)`**
  - Empty → `OP_EMPTY_PLAYLIST`.
  - Invalid position or not found → `OP_INVALID_INPUT` / `OP_NOT_FOUND`.
  - Otherwise → updates `current`, forces `playback_state = STATE_PLAYING` (`OP_OK`).
- **`playlist_delete_current(pl)`**
  - Empty or `current == NULL` → `OP_EMPTY_PLAYLIST`.
  - `count == 1` → frees node, sets `head = NULL`, `current = NULL`, `count = 0`, `playback_state = STATE_STOPPED`.
  - `count > 1` → unlinks node, advances `current = next_node` (and `head = next_node` if head was deleted), preserves `playback_state`.
- **`playlist_cycle_repeat_mode(pl)`**
  - `pl == NULL` → returns `REPEAT_ALL`.
  - Cycles `REPEAT_ALL -> REPEAT_ONE -> NO_REPEAT -> REPEAT_ALL`.
