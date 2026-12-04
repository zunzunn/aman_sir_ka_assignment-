#ifndef PLAYLIST_H
#define PLAYLIST_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_TITLE_LEN 100
#define MAX_ARTIST_LEN 100
#define MAX_PATH_LEN 512
#define DEFAULT_MAX_CAPACITY 50

/**
 * Repeat modes supported by the music player.
 * Directly governs how Next/Previous traverse the circular doubly linked list.
 */
typedef enum {
    REPEAT_ALL, /* Tail wraps to head and head wraps to tail (true circular loop) */
    REPEAT_ONE, /* Stays on the current song on next/previous */
    NO_REPEAT   /* Stops at tail (next) or holds at head (previous) */
} RepeatMode;

/**
 * Current playback state of the active track.
 */
typedef enum {
    STATE_STOPPED,
    STATE_PLAYING,
    STATE_PAUSED
} PlaybackState;

/**
 * Result status returned by playlist operations so callers handle every edge case cleanly.
 */
typedef enum {
    OP_OK,
    OP_EMPTY_PLAYLIST,
    OP_FULL_PLAYLIST,
    OP_DUPLICATE_SONG,
    OP_NOT_FOUND,
    OP_INVALID_INPUT,
    OP_AT_BOUNDARY,
    OP_ALLOC_FAILED
} OpStatus;

/**
 * Node in the Circular Doubly Linked List representing a single song.
 */
typedef struct SongNode {
    int id;
    char title[MAX_TITLE_LEN];
    char artist[MAX_ARTIST_LEN];
    char file_path[MAX_PATH_LEN];
    int duration_sec;
    struct SongNode *next;
    struct SongNode *prev;
} SongNode;

/**
 * MusicPlaylist powered by a manually implemented Circular Doubly Linked List.
 *
 * Invariants when count > 0:
 *   - head != NULL and current != NULL
 *   - head->prev is always the tail node, and tail->next == head
 *   - Every node u satisfies u->next->prev == u and u->prev->next == u
 *   - Traversing next from head visits exactly `count` distinct nodes before returning to head
 */
typedef struct MusicPlaylist {
    SongNode *head;
    SongNode *current;
    int count;
    int max_capacity;
    int next_song_id;
    RepeatMode repeat_mode;
    PlaybackState playback_state;
} MusicPlaylist;

/* Lifecycle */
void playlist_init(MusicPlaylist *pl, int max_capacity);
void playlist_destroy(MusicPlaylist *pl);

/* Insertion operations */
OpStatus playlist_add_at_end(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec);
OpStatus playlist_add_at_beginning(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec);
OpStatus playlist_add_after_current(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec);
OpStatus playlist_add_at_position(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec, int position);
OpStatus playlist_add_at_end_with_file(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec, const char *file_path);
OpStatus playlist_add_at_beginning_with_file(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec, const char *file_path);
OpStatus playlist_add_after_current_with_file(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec, const char *file_path);
OpStatus playlist_add_at_position_with_file(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec, const char *file_path, int position);
OpStatus playlist_set_song_file(SongNode *node, const char *file_path);

/* Deletion operations */
OpStatus playlist_delete_current(MusicPlaylist *pl);
OpStatus playlist_delete_by_title(MusicPlaylist *pl, const char *title);
OpStatus playlist_delete_by_title_and_artist(MusicPlaylist *pl, const char *title, const char *artist);
OpStatus playlist_delete_by_position(MusicPlaylist *pl, int position);
void playlist_clear(MusicPlaylist *pl);

/* Playback & circular navigation operations */
OpStatus playlist_play_pause(MusicPlaylist *pl);
OpStatus playlist_stop(MusicPlaylist *pl);
OpStatus playlist_next_song(MusicPlaylist *pl);
OpStatus playlist_prev_song(MusicPlaylist *pl);
OpStatus playlist_play_by_title(MusicPlaylist *pl, const char *title);
OpStatus playlist_play_by_title_and_artist(MusicPlaylist *pl, const char *title, const char *artist);
OpStatus playlist_play_by_position(MusicPlaylist *pl, int position);
RepeatMode playlist_cycle_repeat_mode(MusicPlaylist *pl);

/* Queue management operations */
OpStatus playlist_move_song(MusicPlaylist *pl, int from_pos, int to_pos);
OpStatus playlist_reverse(MusicPlaylist *pl);
OpStatus playlist_shuffle(MusicPlaylist *pl);

/* Search & inspection helpers */
SongNode *playlist_find_by_title(const MusicPlaylist *pl, const char *title);
SongNode *playlist_find_by_title_and_artist(const MusicPlaylist *pl, const char *title, const char *artist);
int playlist_find_position_by_title(const MusicPlaylist *pl, const char *title);
int playlist_find_position_by_title_and_artist(const MusicPlaylist *pl, const char *title, const char *artist);
int playlist_get_current_position(const MusicPlaylist *pl);
int playlist_get_total_duration_sec(const MusicPlaylist *pl);
bool playlist_verify_integrity(const MusicPlaylist *pl);

/* Status predicates */
bool playlist_is_empty(const MusicPlaylist *pl);
bool playlist_is_full(const MusicPlaylist *pl);

/* Formatting utilities */
void playlist_format_duration(int total_seconds, char *buf, size_t buf_size);
const char *playlist_repeat_mode_str(RepeatMode mode);
const char *playlist_state_str(PlaybackState state);
const char *playlist_status_msg(OpStatus status);

#endif /* PLAYLIST_H */
