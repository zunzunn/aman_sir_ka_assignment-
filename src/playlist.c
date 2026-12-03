#include "playlist.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trim_copy(const char *src, char *dst, size_t dst_size) {
    if (dst == NULL || dst_size == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    const char *start = src;
    while (*start != '\0' && isspace((unsigned char)*start)) {
        ++start;
    }
    if (*start == '\0') {
        dst[0] = '\0';
        return;
    }

    const char *end = start + strlen(start) - 1;
    while (end > start && isspace((unsigned char)*end)) {
        --end;
    }

    size_t len = (size_t)(end - start + 1);
    if (len >= dst_size) {
        len = dst_size - 1;
    }
    memcpy(dst, start, len);
    dst[len] = '\0';
}

static bool equals_ignore_case(const char *a, const char *b) {
    if (a == NULL || b == NULL) {
        return false;
    }
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static bool is_duplicate(const MusicPlaylist *pl, const char *clean_title, const char *clean_artist) {
    if (pl->head == NULL) {
        return false;
    }
    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        if (equals_ignore_case(iter->title, clean_title) &&
            equals_ignore_case(iter->artist, clean_artist)) {
            return true;
        }
        iter = iter->next;
    }
    return false;
}

static OpStatus validate_new_song(const MusicPlaylist *pl,
                                  const char *clean_title,
                                  const char *clean_artist,
                                  int duration_sec) {
    if (pl == NULL || clean_title[0] == '\0' || clean_artist[0] == '\0' || duration_sec <= 0) {
        return OP_INVALID_INPUT;
    }
    if (playlist_is_full(pl)) {
        return OP_FULL_PLAYLIST;
    }
    if (is_duplicate(pl, clean_title, clean_artist)) {
        return OP_DUPLICATE_SONG;
    }
    return OP_OK;
}

static SongNode *create_song_node(int id, const char *clean_title, const char *clean_artist, int duration_sec) {
    SongNode *node = (SongNode *)malloc(sizeof(SongNode));
    if (node == NULL) {
        return NULL;
    }
    node->id = id;
    snprintf(node->title, MAX_TITLE_LEN, "%s", clean_title);
    snprintf(node->artist, MAX_ARTIST_LEN, "%s", clean_artist);
    node->duration_sec = duration_sec;
    node->next = NULL;
    node->prev = NULL;
    return node;
}

static void insert_into_empty(MusicPlaylist *pl, SongNode *node) {
    node->next = node;
    node->prev = node;
    pl->head = node;
    pl->current = node;
    pl->count = 1;
}

static SongNode *get_node_at_position(const MusicPlaylist *pl, int position) {
    if (pl == NULL || pl->head == NULL || position < 1 || position > pl->count) {
        return NULL;
    }
    /* Optimize traversal direction using doubly linked structure */
    if (position <= (pl->count / 2) + 1) {
        SongNode *iter = pl->head;
        for (int i = 1; i < position; ++i) {
            iter = iter->next;
        }
        return iter;
    } else {
        SongNode *iter = pl->head->prev; /* Tail (position == count) */
        for (int i = pl->count; i > position; --i) {
            iter = iter->prev;
        }
        return iter;
    }
}

static void delete_node(MusicPlaylist *pl, SongNode *target) {
    if (pl == NULL || target == NULL || pl->count == 0) {
        return;
    }

    if (pl->count == 1) {
        free(target);
        pl->head = NULL;
        pl->current = NULL;
        pl->count = 0;
        pl->playback_state = STATE_STOPPED;
        return;
    }

    SongNode *prev_node = target->prev;
    SongNode *next_node = target->next;

    prev_node->next = next_node;
    next_node->prev = prev_node;

    if (target == pl->head) {
        pl->head = next_node;
    }
    if (target == pl->current) {
        pl->current = next_node;
    }

    free(target);
    pl->count -= 1;
}

void playlist_init(MusicPlaylist *pl, int max_capacity) {
    if (pl == NULL) {
        return;
    }
    pl->head = NULL;
    pl->current = NULL;
    pl->count = 0;
    pl->max_capacity = (max_capacity > 0) ? max_capacity : DEFAULT_MAX_CAPACITY;
    pl->next_song_id = 1;
    pl->repeat_mode = REPEAT_ALL;
    pl->playback_state = STATE_STOPPED;
}

void playlist_destroy(MusicPlaylist *pl) {
    playlist_clear(pl);
}

bool playlist_is_empty(const MusicPlaylist *pl) {
    return (pl == NULL || pl->count == 0);
}

bool playlist_is_full(const MusicPlaylist *pl) {
    return (pl != NULL && pl->count >= pl->max_capacity);
}

OpStatus playlist_add_at_end(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec) {
    char clean_title[MAX_TITLE_LEN];
    char clean_artist[MAX_ARTIST_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    trim_copy(artist, clean_artist, sizeof(clean_artist));

    OpStatus check = validate_new_song(pl, clean_title, clean_artist, duration_sec);
    if (check != OP_OK) {
        return check;
    }

    SongNode *node = create_song_node(pl->next_song_id, clean_title, clean_artist, duration_sec);
    if (node == NULL) {
        return OP_ALLOC_FAILED;
    }
    pl->next_song_id += 1;

    if (pl->head == NULL) {
        insert_into_empty(pl, node);
        return OP_OK;
    }

    SongNode *tail = pl->head->prev;
    node->next = pl->head;
    node->prev = tail;
    tail->next = node;
    pl->head->prev = node;
    pl->count += 1;
    return OP_OK;
}

OpStatus playlist_add_at_beginning(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec) {
    char clean_title[MAX_TITLE_LEN];
    char clean_artist[MAX_ARTIST_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    trim_copy(artist, clean_artist, sizeof(clean_artist));

    OpStatus check = validate_new_song(pl, clean_title, clean_artist, duration_sec);
    if (check != OP_OK) {
        return check;
    }

    SongNode *node = create_song_node(pl->next_song_id, clean_title, clean_artist, duration_sec);
    if (node == NULL) {
        return OP_ALLOC_FAILED;
    }
    pl->next_song_id += 1;

    if (pl->head == NULL) {
        insert_into_empty(pl, node);
        return OP_OK;
    }

    SongNode *tail = pl->head->prev;
    node->next = pl->head;
    node->prev = tail;
    tail->next = node;
    pl->head->prev = node;
    pl->head = node; /* New node becomes the head of the circular list */
    pl->count += 1;
    return OP_OK;
}

OpStatus playlist_add_after_current(MusicPlaylist *pl, const char *title, const char *artist, int duration_sec) {
    char clean_title[MAX_TITLE_LEN];
    char clean_artist[MAX_ARTIST_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    trim_copy(artist, clean_artist, sizeof(clean_artist));

    OpStatus check = validate_new_song(pl, clean_title, clean_artist, duration_sec);
    if (check != OP_OK) {
        return check;
    }

    SongNode *node = create_song_node(pl->next_song_id, clean_title, clean_artist, duration_sec);
    if (node == NULL) {
        return OP_ALLOC_FAILED;
    }
    pl->next_song_id += 1;

    if (pl->head == NULL || pl->current == NULL) {
        insert_into_empty(pl, node);
        return OP_OK;
    }

    SongNode *after = pl->current->next;
    node->prev = pl->current;
    node->next = after;
    pl->current->next = node;
    after->prev = node;
    pl->count += 1;
    return OP_OK;
}

OpStatus playlist_add_at_position(MusicPlaylist *pl,
                                  const char *title,
                                  const char *artist,
                                  int duration_sec,
                                  int position) {
    if (pl == NULL || position < 1 || position > pl->count + 1) {
        return OP_INVALID_INPUT;
    }
    if (position == 1) {
        return playlist_add_at_beginning(pl, title, artist, duration_sec);
    }
    if (position == pl->count + 1) {
        return playlist_add_at_end(pl, title, artist, duration_sec);
    }

    char clean_title[MAX_TITLE_LEN];
    char clean_artist[MAX_ARTIST_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    trim_copy(artist, clean_artist, sizeof(clean_artist));

    OpStatus check = validate_new_song(pl, clean_title, clean_artist, duration_sec);
    if (check != OP_OK) {
        return check;
    }

    SongNode *node = create_song_node(pl->next_song_id, clean_title, clean_artist, duration_sec);
    if (node == NULL) {
        return OP_ALLOC_FAILED;
    }
    pl->next_song_id += 1;

    SongNode *prev_node = get_node_at_position(pl, position - 1);
    SongNode *next_node = prev_node->next;

    node->prev = prev_node;
    node->next = next_node;
    prev_node->next = node;
    next_node->prev = node;
    pl->count += 1;
    return OP_OK;
}

OpStatus playlist_delete_current(MusicPlaylist *pl) {
    if (playlist_is_empty(pl) || pl->current == NULL) {
        return OP_EMPTY_PLAYLIST;
    }
    delete_node(pl, pl->current);
    return OP_OK;
}

OpStatus playlist_delete_by_title(MusicPlaylist *pl, const char *title) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    char clean_title[MAX_TITLE_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    if (clean_title[0] == '\0') {
        return OP_INVALID_INPUT;
    }
    SongNode *target = playlist_find_by_title(pl, clean_title);
    if (target == NULL) {
        return OP_NOT_FOUND;
    }
    delete_node(pl, target);
    return OP_OK;
}

OpStatus playlist_delete_by_position(MusicPlaylist *pl, int position) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    if (position < 1 || position > pl->count) {
        return OP_INVALID_INPUT;
    }
    SongNode *target = get_node_at_position(pl, position);
    delete_node(pl, target);
    return OP_OK;
}

void playlist_clear(MusicPlaylist *pl) {
    if (pl == NULL || pl->head == NULL) {
        return;
    }
    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        SongNode *next_node = iter->next;
        free(iter);
        iter = next_node;
    }
    pl->head = NULL;
    pl->current = NULL;
    pl->count = 0;
    pl->playback_state = STATE_STOPPED;
}

OpStatus playlist_play_pause(MusicPlaylist *pl) {
    if (playlist_is_empty(pl) || pl->current == NULL) {
        return OP_EMPTY_PLAYLIST;
    }
    if (pl->playback_state == STATE_PLAYING) {
        pl->playback_state = STATE_PAUSED;
    } else {
        pl->playback_state = STATE_PLAYING;
    }
    return OP_OK;
}

OpStatus playlist_stop(MusicPlaylist *pl) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    pl->playback_state = STATE_STOPPED;
    return OP_OK;
}

OpStatus playlist_next_song(MusicPlaylist *pl) {
    if (playlist_is_empty(pl) || pl->current == NULL) {
        return OP_EMPTY_PLAYLIST;
    }
    if (pl->repeat_mode == REPEAT_ONE) {
        pl->playback_state = STATE_PLAYING;
        return OP_OK;
    }
    if (pl->repeat_mode == NO_REPEAT && pl->current == pl->head->prev) {
        pl->playback_state = STATE_STOPPED;
        return OP_AT_BOUNDARY;
    }
    pl->current = pl->current->next;
    pl->playback_state = STATE_PLAYING;
    return OP_OK;
}

OpStatus playlist_prev_song(MusicPlaylist *pl) {
    if (playlist_is_empty(pl) || pl->current == NULL) {
        return OP_EMPTY_PLAYLIST;
    }
    if (pl->repeat_mode == REPEAT_ONE) {
        pl->playback_state = STATE_PLAYING;
        return OP_OK;
    }
    if (pl->repeat_mode == NO_REPEAT && pl->current == pl->head) {
        return OP_AT_BOUNDARY;
    }
    pl->current = pl->current->prev;
    pl->playback_state = STATE_PLAYING;
    return OP_OK;
}

OpStatus playlist_play_by_title(MusicPlaylist *pl, const char *title) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    char clean_title[MAX_TITLE_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    if (clean_title[0] == '\0') {
        return OP_INVALID_INPUT;
    }
    SongNode *found = playlist_find_by_title(pl, clean_title);
    if (found == NULL) {
        return OP_NOT_FOUND;
    }
    pl->current = found;
    pl->playback_state = STATE_PLAYING;
    return OP_OK;
}

OpStatus playlist_play_by_position(MusicPlaylist *pl, int position) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    if (position < 1 || position > pl->count) {
        return OP_INVALID_INPUT;
    }
    pl->current = get_node_at_position(pl, position);
    pl->playback_state = STATE_PLAYING;
    return OP_OK;
}

RepeatMode playlist_cycle_repeat_mode(MusicPlaylist *pl) {
    if (pl == NULL) {
        return REPEAT_ALL;
    }
    if (pl->repeat_mode == REPEAT_ALL) {
        pl->repeat_mode = REPEAT_ONE;
    } else if (pl->repeat_mode == REPEAT_ONE) {
        pl->repeat_mode = NO_REPEAT;
    } else {
        pl->repeat_mode = REPEAT_ALL;
    }
    return pl->repeat_mode;
}

OpStatus playlist_move_song(MusicPlaylist *pl, int from_pos, int to_pos) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    if (from_pos < 1 || from_pos > pl->count || to_pos < 1 || to_pos > pl->count) {
        return OP_INVALID_INPUT;
    }
    if (from_pos == to_pos || pl->count == 1) {
        return OP_OK;
    }

    SongNode *target = get_node_at_position(pl, from_pos);

    /* Step 1: Unlink target from its current position in the ring */
    if (target == pl->head) {
        pl->head = target->next;
    }
    target->prev->next = target->next;
    target->next->prev = target->prev;

    /* Step 2: Re-insert target at to_pos in the (count - 1)-node ring */
    if (to_pos == 1) {
        SongNode *tail = pl->head->prev;
        target->next = pl->head;
        target->prev = tail;
        tail->next = target;
        pl->head->prev = target;
        pl->head = target;
    } else {
        SongNode *prev_node = pl->head;
        for (int i = 1; i < to_pos - 1; ++i) {
            prev_node = prev_node->next;
        }
        SongNode *next_node = prev_node->next;
        target->prev = prev_node;
        target->next = next_node;
        prev_node->next = target;
        next_node->prev = target;
    }
    return OP_OK;
}

OpStatus playlist_reverse(MusicPlaylist *pl) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    if (pl->count == 1) {
        return OP_OK;
    }

    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        SongNode *temp = iter->next;
        iter->next = iter->prev;
        iter->prev = temp;
        /* Advance using iter->prev because next/prev were just swapped */
        iter = iter->prev;
    }
    /* Old tail is now head->next after swapping, so advance head to old tail */
    pl->head = pl->head->next;
    return OP_OK;
}

OpStatus playlist_shuffle(MusicPlaylist *pl) {
    if (playlist_is_empty(pl)) {
        return OP_EMPTY_PLAYLIST;
    }
    if (pl->count == 1) {
        return OP_OK;
    }

    SongNode **nodes = (SongNode **)malloc((size_t)pl->count * sizeof(SongNode *));
    if (nodes == NULL) {
        return OP_ALLOC_FAILED;
    }

    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        nodes[i] = iter;
        iter = iter->next;
    }

    /* Fisher-Yates shuffle */
    for (int i = pl->count - 1; i > 0; --i) {
        int j = rand() % (i + 1);
        SongNode *temp = nodes[i];
        nodes[i] = nodes[j];
        nodes[j] = temp;
    }

    /* Rewire circular doubly linked pointers in shuffled order */
    for (int i = 0; i < pl->count; ++i) {
        nodes[i]->next = nodes[(i + 1) % pl->count];
        nodes[i]->prev = nodes[(i - 1 + pl->count) % pl->count];
    }
    pl->head = nodes[0];

    free(nodes);
    return OP_OK;
}

SongNode *playlist_find_by_title(const MusicPlaylist *pl, const char *title) {
    if (playlist_is_empty(pl)) {
        return NULL;
    }
    char clean_title[MAX_TITLE_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    if (clean_title[0] == '\0') {
        return NULL;
    }

    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        if (equals_ignore_case(iter->title, clean_title)) {
            return iter;
        }
        iter = iter->next;
    }
    return NULL;
}

int playlist_find_position_by_title(const MusicPlaylist *pl, const char *title) {
    if (playlist_is_empty(pl)) {
        return -1;
    }
    char clean_title[MAX_TITLE_LEN];
    trim_copy(title, clean_title, sizeof(clean_title));
    if (clean_title[0] == '\0') {
        return -1;
    }

    SongNode *iter = pl->head;
    for (int i = 1; i <= pl->count; ++i) {
        if (equals_ignore_case(iter->title, clean_title)) {
            return i;
        }
        iter = iter->next;
    }
    return -1;
}

int playlist_get_current_position(const MusicPlaylist *pl) {
    if (playlist_is_empty(pl) || pl->current == NULL) {
        return 0;
    }
    SongNode *iter = pl->head;
    for (int i = 1; i <= pl->count; ++i) {
        if (iter == pl->current) {
            return i;
        }
        iter = iter->next;
    }
    return 0;
}

int playlist_get_total_duration_sec(const MusicPlaylist *pl) {
    if (playlist_is_empty(pl)) {
        return 0;
    }
    int total = 0;
    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        total += iter->duration_sec;
        iter = iter->next;
    }
    return total;
}

bool playlist_verify_integrity(const MusicPlaylist *pl) {
    if (pl == NULL) {
        return false;
    }
    if (pl->count == 0) {
        return (pl->head == NULL && pl->current == NULL && pl->playback_state == STATE_STOPPED);
    }
    if (pl->head == NULL || pl->current == NULL) {
        return false;
    }

    bool current_seen = false;
    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        if (iter == NULL || iter->next == NULL || iter->prev == NULL) {
            return false;
        }
        if (iter->next->prev != iter || iter->prev->next != iter) {
            return false;
        }
        if (iter == pl->current) {
            current_seen = true;
        }
        iter = iter->next;
        if (i < pl->count - 1 && iter == pl->head) {
            return false; /* Premature cycle */
        }
    }
    return (iter == pl->head && current_seen);
}

void playlist_format_duration(int total_seconds, char *buf, size_t buf_size) {
    if (buf == NULL || buf_size == 0) {
        return;
    }
    if (total_seconds < 0) {
        total_seconds = 0;
    }
    int hours = total_seconds / 3600;
    int mins = (total_seconds % 3600) / 60;
    int secs = total_seconds % 60;

    if (hours > 0) {
        snprintf(buf, buf_size, "%d:%02d:%02d", hours, mins, secs);
    } else {
        snprintf(buf, buf_size, "%02d:%02d", mins, secs);
    }
}

const char *playlist_repeat_mode_str(RepeatMode mode) {
    switch (mode) {
        case REPEAT_ALL:
            return "REPEAT ALL (Circular)";
        case REPEAT_ONE:
            return "REPEAT ONE";
        case NO_REPEAT:
            return "NO REPEAT";
    }
    return "UNKNOWN";
}

const char *playlist_state_str(PlaybackState state) {
    switch (state) {
        case STATE_STOPPED:
            return "STOPPED";
        case STATE_PLAYING:
            return "PLAYING";
        case STATE_PAUSED:
            return "PAUSED";
    }
    return "UNKNOWN";
}

const char *playlist_status_msg(OpStatus status) {
    switch (status) {
        case OP_OK:
            return "Operation completed successfully.";
        case OP_EMPTY_PLAYLIST:
            return "Playlist is empty. Add songs first.";
        case OP_FULL_PLAYLIST:
            return "Playlist is full. Delete a song before adding another.";
        case OP_DUPLICATE_SONG:
            return "Duplicate song detected (same title and artist already in playlist).";
        case OP_NOT_FOUND:
            return "Song not found in the playlist.";
        case OP_INVALID_INPUT:
            return "Invalid input provided. Please check values and try again.";
        case OP_AT_BOUNDARY:
            return "Reached playlist boundary in NO REPEAT mode.";
        case OP_ALLOC_FAILED:
            return "Memory allocation failed.";
    }
    return "Unknown status.";
}
