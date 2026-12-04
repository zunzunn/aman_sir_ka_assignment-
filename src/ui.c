#include "ui.h"
#include "audio.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MSG_DURATION_MS 4000ULL

Key term_decode_bytes(const unsigned char *buf, size_t len, size_t *consumed) {
    Key none = {KEY_NONE, 0};
    if (consumed) {
        *consumed = 0;
    }
    if (buf == NULL || len == 0) {
        return none;
    }

    unsigned char b0 = buf[0];
    if (b0 == 0x1BU) {
        if (len >= 3 && buf[1] == '[') {
            if (buf[2] == 'A') { if (consumed) *consumed = 3; return (Key){KEY_UP, 0}; }
            if (buf[2] == 'B') { if (consumed) *consumed = 3; return (Key){KEY_DOWN, 0}; }
            if (buf[2] == 'C') { if (consumed) *consumed = 3; return (Key){KEY_RIGHT, 0}; }
            if (buf[2] == 'D') { if (consumed) *consumed = 3; return (Key){KEY_LEFT, 0}; }
            if (buf[2] == 'H') { if (consumed) *consumed = 3; return (Key){KEY_HOME, 0}; }
            if (buf[2] == 'F') { if (consumed) *consumed = 3; return (Key){KEY_END, 0}; }
            if (len >= 4 && buf[3] == '~') {
                if (buf[2] == '1' || buf[2] == '7') { if (consumed) *consumed = 4; return (Key){KEY_HOME, 0}; }
                if (buf[2] == '4' || buf[2] == '8') { if (consumed) *consumed = 4; return (Key){KEY_END, 0}; }
            }
        }
        if (consumed) {
            *consumed = 1;
        }
        return (Key){KEY_ESC, 0};
    }

    if (b0 == '\r' || b0 == '\n') {
        if (consumed) *consumed = 1;
        return (Key){KEY_ENTER, 0};
    }
    if (b0 == 0x7FU || b0 == 0x08U) {
        if (consumed) *consumed = 1;
        return (Key){KEY_BACKSPACE, 0};
    }
    if (b0 < 0x20U) {
        if (consumed) *consumed = 1;
        return none;
    }
    if (b0 < 0x80U) {
        if (consumed) *consumed = 1;
        return (Key){KEY_CHAR, (unsigned int)b0};
    }

    /* UTF-8 multibyte character */
    if ((b0 & 0xE0U) == 0xC0U && len >= 2 && (buf[1] & 0xC0U) == 0x80U) {
        unsigned int cp = ((unsigned int)(b0 & 0x1FU) << 6) | (unsigned int)(buf[1] & 0x3FU);
        if (consumed) *consumed = 2;
        return (Key){KEY_CHAR, cp};
    }
    if ((b0 & 0xF0U) == 0xE0U && len >= 3 && (buf[1] & 0xC0U) == 0x80U && (buf[2] & 0xC0U) == 0x80U) {
        unsigned int cp = ((unsigned int)(b0 & 0x0FU) << 12) |
                          ((unsigned int)(buf[1] & 0x3FU) << 6) |
                          (unsigned int)(buf[2] & 0x3FU);
        if (consumed) *consumed = 3;
        return (Key){KEY_CHAR, cp};
    }
    if ((b0 & 0xF8U) == 0xF0U && len >= 4 &&
        (buf[1] & 0xC0U) == 0x80U && (buf[2] & 0xC0U) == 0x80U && (buf[3] & 0xC0U) == 0x80U) {
        unsigned int cp = ((unsigned int)(b0 & 0x07U) << 18) |
                          ((unsigned int)(buf[1] & 0x3FU) << 12) |
                          ((unsigned int)(buf[2] & 0x3FU) << 6) |
                          (unsigned int)(buf[3] & 0x3FU);
        if (consumed) *consumed = 4;
        return (Key){KEY_CHAR, cp};
    }

    if (consumed) *consumed = 1;
    return none;
}

static int find_pos_by_id(const MusicPlaylist *pl, int id) {
    if (pl == NULL || pl->head == NULL || id <= 0) {
        return -1;
    }
    SongNode *iter = pl->head;
    for (int i = 0; i < pl->count; ++i) {
        if (iter->id == id) {
            return i;
        }
        iter = iter->next;
    }
    return -1;
}

static SongNode *node_at_zero_idx(const MusicPlaylist *pl, int idx) {
    if (pl == NULL || pl->head == NULL || idx < 0 || idx >= pl->count) {
        return NULL;
    }
    SongNode *iter = pl->head;
    for (int i = 0; i < idx; ++i) {
        iter = iter->next;
    }
    return iter;
}

static void clamp_sel_and_scroll(const MusicPlaylist *pl, UiState *ui) {
    if (pl == NULL || pl->count <= 0) {
        ui->sel = 0;
        ui->scroll = 0;
        return;
    }
    if (ui->sel < 0) {
        ui->sel = 0;
    } else if (ui->sel >= pl->count) {
        ui->sel = pl->count - 1;
    }
    ui_ensure_scroll(pl, ui);
}

static void sync_sel_to_current(const MusicPlaylist *pl, UiState *ui) {
    int pos = playlist_get_current_position(pl);
    if (pos > 0) {
        ui->sel = pos - 1;
    } else {
        ui->sel = 0;
    }
    ui_ensure_scroll(pl, ui);
}

static void clear_input(UiState *ui) {
    ui->input_buf[0] = '\0';
    ui->input_len = 0;
    ui->input_cursor = 0;
}

static void reset_to_normal(UiState *ui) {
    ui->mode = MODE_NORMAL;
    ui->prompt_kind = PROMPT_NONE;
    ui->confirm_kind = CONFIRM_NONE;
    ui->confirm_pos = 0;
    ui->confirm_label[0] = '\0';
    ui->add_file[0] = '\0';
    ui->add_duration_sec = 0;
    ui->move_from = 0;
    ui->move_to = 0;
    clear_input(ui);
}

void ui_init(UiState *ui, ThemeMode theme, int ascii, int no_color, unsigned long long now_ms) {
    if (ui == NULL) {
        return;
    }
    memset(ui, 0, sizeof(*ui));
    ui->cols = 80;
    ui->rows = 24;
    ui->last_ms = now_ms;
    ui->last_song_id = -1;
    ui->theme = theme;
    ui->ascii = ascii;
    ui->no_color = no_color;
    ui->dirty = 1;
}

void ui_set_msg(UiState *ui, const char *msg, int is_err, unsigned long long now_ms) {
    if (ui == NULL) {
        return;
    }
    if (msg == NULL || msg[0] == '\0') {
        ui->msg[0] = '\0';
        ui->msg_is_err = 0;
        ui->msg_until_ms = 0;
    } else {
        snprintf(ui->msg, sizeof(ui->msg), "%s", msg);
        ui->msg_is_err = is_err;
        ui->msg_until_ms = now_ms + MSG_DURATION_MS;
    }
    ui->dirty = 1;
}

static void report_status(UiState *ui, OpStatus st, const char *ok_msg, unsigned long long now_ms) {
    if (st == OP_OK) {
        ui_set_msg(ui, ok_msg ? ok_msg : playlist_status_msg(st), 0, now_ms);
    } else {
        ui_set_msg(ui, playlist_status_msg(st), 1, now_ms);
    }
}

int ui_parse_duration(const char *s) {
    if (s == NULL) {
        return -1;
    }
    while (*s != '\0' && isspace((unsigned char)*s)) {
        ++s;
    }
    if (*s == '\0') {
        return -1;
    }

    const char *colon = strchr(s, ':');
    if (colon == NULL) {
        errno = 0;
        char *end = NULL;
        long val = strtol(s, &end, 10);
        if (errno == ERANGE || end == s || val <= 0 || val > INT_MAX) {
            return -1;
        }
        while (*end != '\0' && isspace((unsigned char)*end)) {
            ++end;
        }
        if (*end != '\0') {
            return -1;
        }
        return (int)val;
    }

    /* mm:ss format */
    if (colon == s) {
        return -1;
    }
    errno = 0;
    char *end_m = NULL;
    long mins = strtol(s, &end_m, 10);
    if (errno == ERANGE || end_m != colon || mins < 0 || mins > 100000L) {
        return -1;
    }

    const char *sec_str = colon + 1;
    if (*sec_str == '\0' || !isdigit((unsigned char)*sec_str)) {
        return -1;
    }
    errno = 0;
    char *end_s = NULL;
    long secs = strtol(sec_str, &end_s, 10);
    if (errno == ERANGE || end_s == sec_str || secs < 0 || secs >= 60) {
        return -1;
    }
    while (*end_s != '\0' && isspace((unsigned char)*end_s)) {
        ++end_s;
    }
    if (*end_s != '\0') {
        return -1;
    }

    long total = mins * 60L + secs;
    if (total <= 0 || total > INT_MAX) {
        return -1;
    }
    return (int)total;
}

static int parse_positive_int(const char *s, int *out) {
    if (s == NULL || out == NULL) {
        return 0;
    }
    while (*s != '\0' && isspace((unsigned char)*s)) {
        ++s;
    }
    if (*s == '\0') {
        return 0;
    }
    errno = 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (errno == ERANGE || end == s || v <= 0 || v > INT_MAX) {
        return 0;
    }
    while (*end != '\0' && isspace((unsigned char)*end)) {
        ++end;
    }
    if (*end != '\0') {
        return 0;
    }
    *out = (int)v;
    return 1;
}

static void advance_to_next_on_end(MusicPlaylist *pl, UiState *ui, unsigned long long now_ms) {
    ui->elapsed_ms = 0;
    OpStatus st = playlist_next_song(pl);
    if (st == OP_AT_BOUNDARY) {
        playlist_stop(pl);
        ui_set_msg(ui, "end of queue", 0, now_ms);
    } else if (st == OP_OK) {
        ui->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
        ui->track_generation += 1U;
        sync_sel_to_current(pl, ui);
    }
    ui->dirty = 1;
}

void ui_advance_clock(MusicPlaylist *pl, UiState *ui, long dt_ms, unsigned long long now_ms) {
    if (pl == NULL || ui == NULL) {
        return;
    }
    if (pl->count == 0 || pl->current == NULL) {
        ui->elapsed_ms = 0;
        ui->last_song_id = -1;
        return;
    }
    if (pl->current->id != ui->last_song_id) {
        ui->elapsed_ms = 0;
        ui->last_song_id = pl->current->id;
        ui->dirty = 1;
    }
    if (pl->playback_state == STATE_STOPPED) {
        if (ui->elapsed_ms != 0) {
            ui->elapsed_ms = 0;
            ui->dirty = 1;
        }
        return;
    }
    if (pl->playback_state == STATE_PAUSED) {
        return;
    }

    /* STATE_PLAYING */
    if (dt_ms > 0) {
        ui->elapsed_ms += dt_ms;
    }
    long dur_ms = (long)pl->current->duration_sec * 1000L;
    if (dur_ms > 0 && ui->elapsed_ms >= dur_ms) {
        advance_to_next_on_end(pl, ui, now_ms);
    }
}

void ui_notify_audio_finished(MusicPlaylist *pl, UiState *ui, unsigned long long now_ms) {
    if (pl == NULL || ui == NULL || pl->count == 0 || pl->current == NULL) {
        return;
    }
    if (pl->playback_state != STATE_PLAYING) {
        return;
    }
    advance_to_next_on_end(pl, ui, now_ms);
}

void ui_tick(MusicPlaylist *pl, UiState *ui, unsigned long long now_ms) {
    if (ui == NULL) {
        return;
    }
    long dt = (now_ms >= ui->last_ms) ? (long)(now_ms - ui->last_ms) : 0;
    ui->last_ms = now_ms;

    if (ui->msg[0] != '\0' && ui->msg_until_ms > 0 && now_ms >= ui->msg_until_ms) {
        ui->msg[0] = '\0';
        ui->msg_is_err = 0;
        ui->msg_until_ms = 0;
        ui->dirty = 1;
    }

    long prev_sec = ui->elapsed_ms / 1000L;
    ui_advance_clock(pl, ui, dt, now_ms);
    long new_sec = ui->elapsed_ms / 1000L;
    if (new_sec != prev_sec) {
        ui->dirty = 1;
    }
}

void ui_load_samples(MusicPlaylist *pl, UiState *ui, unsigned long long now_ms) {
    audio_ensure_sample_wavs("samples");

    int added = 0;
    for (int i = 0; i < AUDIO_SAMPLE_COUNT; ++i) {
        const char *title = NULL;
        const char *artist = NULL;
        int dur = 0;
        char path[MAX_PATH_LEN];
        audio_get_sample_info(i, "samples", &title, &artist, &dur, path, sizeof(path));

        const char *attach_path = NULL;
        FILE *fp = fopen(path, "rb");
        if (fp != NULL) {
            fclose(fp);
            attach_path = path;
        }
        if (playlist_add_at_end_with_file(pl, title, artist, dur, attach_path) == OP_OK) {
            ++added;
        }
    }

    if (added > 0) {
        char buf[64];
        snprintf(buf, sizeof(buf), "loaded %d sample song(s)", added);
        ui_set_msg(ui, buf, 0, now_ms);
        clamp_sel_and_scroll(pl, ui);
    } else if (playlist_is_full(pl)) {
        ui_set_msg(ui, playlist_status_msg(OP_FULL_PLAYLIST), 1, now_ms);
    } else {
        ui_set_msg(ui, "sample songs already in queue", 0, now_ms);
    }
    ui->dirty = 1;
}

static size_t prev_utf8_boundary(const char *buf, size_t cursor) {
    if (cursor == 0) {
        return 0;
    }
    size_t i = cursor - 1;
    while (i > 0 && (((unsigned char)buf[i] & 0xC0U) == 0x80U)) {
        --i;
    }
    return i;
}

static size_t next_utf8_boundary(const char *buf, size_t len, size_t cursor) {
    if (cursor >= len) {
        return len;
    }
    size_t i = cursor + 1;
    while (i < len && (((unsigned char)buf[i] & 0xC0U) == 0x80U)) {
        ++i;
    }
    return i;
}

static void handle_line_edit_key(UiState *ui, Key key, size_t max_bytes) {
    if (key.kind == KEY_LEFT) {
        ui->input_cursor = prev_utf8_boundary(ui->input_buf, ui->input_cursor);
        ui->dirty = 1;
    } else if (key.kind == KEY_RIGHT) {
        ui->input_cursor = next_utf8_boundary(ui->input_buf, ui->input_len, ui->input_cursor);
        ui->dirty = 1;
    } else if (key.kind == KEY_HOME) {
        ui->input_cursor = 0;
        ui->dirty = 1;
    } else if (key.kind == KEY_END) {
        ui->input_cursor = ui->input_len;
        ui->dirty = 1;
    } else if (key.kind == KEY_BACKSPACE) {
        if (ui->input_cursor > 0) {
            size_t prev = prev_utf8_boundary(ui->input_buf, ui->input_cursor);
            size_t del_len = ui->input_cursor - prev;
            memmove(ui->input_buf + prev,
                    ui->input_buf + ui->input_cursor,
                    ui->input_len - ui->input_cursor + 1);
            ui->input_len -= del_len;
            ui->input_cursor = prev;
            ui->dirty = 1;
        }
    } else if (key.kind == KEY_CHAR) {
        char encoded[5];
        int n = utf8_encode(key.ch, encoded);
        if (n > 0 && ui->input_len + (size_t)n <= max_bytes &&
            ui->input_len + (size_t)n < sizeof(ui->input_buf)) {
            memmove(ui->input_buf + ui->input_cursor + (size_t)n,
                    ui->input_buf + ui->input_cursor,
                    ui->input_len - ui->input_cursor + 1);
            memcpy(ui->input_buf + ui->input_cursor, encoded, (size_t)n);
            ui->input_len += (size_t)n;
            ui->input_cursor += (size_t)n;
            ui->dirty = 1;
        }
    }
}

static void clean_file_path(const char *src, char *dst, size_t dst_size) {
    if (dst == NULL || dst_size == 0) {
        return;
    }
    dst[0] = '\0';
    if (src == NULL) {
        return;
    }
    const char *s = src;
    while (*s != '\0' && isspace((unsigned char)*s)) ++s;
    if (*s == '\0') {
        return;
    }
    const char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) --e;
    if ((e - s) >= 2 && ((*s == '"' && e[-1] == '"') || (*s == '\'' && e[-1] == '\''))) {
        ++s;
        --e;
    }
    size_t len = (size_t)(e - s);
    if (len >= dst_size) {
        len = dst_size - 1;
    }
    memcpy(dst, s, len);
    dst[len] = '\0';
}

static void handle_prompt_key(MusicPlaylist *pl, UiState *ui, Key key, unsigned long long now_ms) {
    if (key.kind == KEY_ESC) {
        reset_to_normal(ui);
        ui_set_msg(ui, "cancelled", 0, now_ms);
        return;
    }

    if (ui->prompt_kind == PROMPT_ADD_WHERE) {
        if (key.kind == KEY_CHAR) {
            char ch = (char)tolower((unsigned char)key.ch);
            OpStatus st = OP_INVALID_INPUT;
            if (ch == 'e') {
                st = playlist_add_at_end_with_file(pl, ui->add_title, ui->add_artist,
                                                   ui->add_duration_sec, ui->add_file);
            } else if (ch == 'b') {
                st = playlist_add_at_beginning_with_file(pl, ui->add_title, ui->add_artist,
                                                         ui->add_duration_sec, ui->add_file);
            } else if (ch == 'c') {
                st = playlist_add_after_current_with_file(pl, ui->add_title, ui->add_artist,
                                                          ui->add_duration_sec, ui->add_file);
            } else if (ch == 'p') {
                ui->prompt_kind = PROMPT_ADD_POS;
                clear_input(ui);
                ui->dirty = 1;
                return;
            } else {
                ui_set_msg(ui, "press e (end), b (beginning), c (after current), or p (position)", 1, now_ms);
                return;
            }
            reset_to_normal(ui);
            clamp_sel_and_scroll(pl, ui);
            report_status(ui, st, "song added", now_ms);
        }
        return;
    }

    if (key.kind != KEY_ENTER) {
        size_t limit = MAX_TITLE_LEN - 1;
        if (ui->prompt_kind == PROMPT_ADD_ARTIST) {
            limit = MAX_ARTIST_LEN - 1;
        } else if (ui->prompt_kind == PROMPT_ADD_FILE) {
            limit = MAX_PATH_LEN - 1;
        }
        handle_line_edit_key(ui, key, limit);
        return;
    }

    /* KEY_ENTER */
    switch (ui->prompt_kind) {
        case PROMPT_ADD_TITLE: {
            const char *p = ui->input_buf;
            while (*p != '\0' && isspace((unsigned char)*p)) ++p;
            if (*p == '\0') {
                ui_set_msg(ui, "title cannot be empty", 1, now_ms);
                return;
            }
            snprintf(ui->add_title, sizeof(ui->add_title), "%.*s",
                     (int)sizeof(ui->add_title) - 1, ui->input_buf);
            ui->prompt_kind = PROMPT_ADD_ARTIST;
            clear_input(ui);
            ui_set_msg(ui, NULL, 0, now_ms);
            ui->dirty = 1;
            break;
        }
        case PROMPT_ADD_ARTIST: {
            const char *p = ui->input_buf;
            while (*p != '\0' && isspace((unsigned char)*p)) ++p;
            if (*p == '\0') {
                ui_set_msg(ui, "artist cannot be empty", 1, now_ms);
                return;
            }
            snprintf(ui->add_artist, sizeof(ui->add_artist), "%.*s",
                     (int)sizeof(ui->add_artist) - 1, ui->input_buf);
            ui->add_file[0] = '\0';
            ui->add_duration_sec = 0;
            ui->prompt_kind = PROMPT_ADD_FILE;
            clear_input(ui);
            ui_set_msg(ui, NULL, 0, now_ms);
            ui->dirty = 1;
            break;
        }
        case PROMPT_ADD_FILE: {
            char cleaned[MAX_PATH_LEN];
            clean_file_path(ui->input_buf, cleaned, sizeof(cleaned));
            if (cleaned[0] != '\0') {
                FILE *fp = fopen(cleaned, "rb");
                if (fp == NULL) {
                    ui_set_msg(ui, "audio file not found (clear to skip)", 1, now_ms);
                    return;
                }
                fclose(fp);
                snprintf(ui->add_file, sizeof(ui->add_file), "%s", cleaned);
                int probed = audio_probe_duration(cleaned);
                ui->add_duration_sec = (probed > 0) ? probed : 0;
            } else {
                ui->add_file[0] = '\0';
                ui->add_duration_sec = 0;
            }
            ui->prompt_kind = PROMPT_ADD_DURATION;
            clear_input(ui);
            ui_set_msg(ui, NULL, 0, now_ms);
            ui->dirty = 1;
            break;
        }
        case PROMPT_ADD_DURATION: {
            const char *p = ui->input_buf;
            while (*p != '\0' && isspace((unsigned char)*p)) ++p;
            if (*p == '\0' && ui->add_duration_sec > 0) {
                ui->prompt_kind = PROMPT_ADD_WHERE;
                clear_input(ui);
                ui_set_msg(ui, NULL, 0, now_ms);
                ui->dirty = 1;
                break;
            }
            int dur = ui_parse_duration(ui->input_buf);
            if (dur <= 0) {
                ui_set_msg(ui, "invalid duration — use mm:ss or seconds > 0", 1, now_ms);
                return;
            }
            ui->add_duration_sec = dur;
            ui->prompt_kind = PROMPT_ADD_WHERE;
            clear_input(ui);
            ui_set_msg(ui, NULL, 0, now_ms);
            ui->dirty = 1;
            break;
        }
        case PROMPT_ADD_POS: {
            int pos = 0;
            if (!parse_positive_int(ui->input_buf, &pos) || pos < 1 || pos > pl->count + 1) {
                char hint[64];
                snprintf(hint, sizeof(hint), "enter a position between 1 and %d", pl->count + 1);
                ui_set_msg(ui, hint, 1, now_ms);
                return;
            }
            OpStatus st = playlist_add_at_position_with_file(pl, ui->add_title, ui->add_artist,
                                                             ui->add_duration_sec, ui->add_file, pos);
            reset_to_normal(ui);
            clamp_sel_and_scroll(pl, ui);
            report_status(ui, st, "song added", now_ms);
            break;
        }
        case PROMPT_FIND: {
            int pos = playlist_find_position_by_title(pl, ui->input_buf);
            if (pos < 0) {
                reset_to_normal(ui);
                ui_set_msg(ui, playlist_status_msg(OP_NOT_FOUND), 1, now_ms);
                return;
            }
            OpStatus st = playlist_play_by_position(pl, pos);
            reset_to_normal(ui);
            if (st == OP_OK) {
                ui->elapsed_ms = 0;
                ui->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
                ui->track_generation += 1U;
                sync_sel_to_current(pl, ui);
            }
            report_status(ui, st, "playing matched song", now_ms);
            break;
        }
        default:
            reset_to_normal(ui);
            break;
    }
}

static void handle_confirm_key(MusicPlaylist *pl, UiState *ui, Key key, unsigned long long now_ms) {
    if (key.kind == KEY_CHAR && (key.ch == 'y' || key.ch == 'Y')) {
        ConfirmKind kind = ui->confirm_kind;
        int pos = ui->confirm_pos;
        reset_to_normal(ui);

        if (kind == CONFIRM_DELETE_SEL) {
            OpStatus st = playlist_delete_by_position(pl, pos);
            clamp_sel_and_scroll(pl, ui);
            if (pl->count == 0) {
                ui->elapsed_ms = 0;
                ui->last_song_id = -1;
            }
            report_status(ui, st, "song deleted", now_ms);
        } else if (kind == CONFIRM_DELETE_CURR) {
            OpStatus st = playlist_delete_current(pl);
            clamp_sel_and_scroll(pl, ui);
            if (pl->count == 0) {
                ui->elapsed_ms = 0;
                ui->last_song_id = -1;
            }
            report_status(ui, st, "current song deleted", now_ms);
        } else if (kind == CONFIRM_CLEAR) {
            playlist_clear(pl);
            ui->sel = 0;
            ui->scroll = 0;
            ui->elapsed_ms = 0;
            ui->last_song_id = -1;
            ui_set_msg(ui, "playlist cleared", 0, now_ms);
        }
        return;
    }

    reset_to_normal(ui);
    ui_set_msg(ui, "cancelled", 0, now_ms);
}

static void handle_move_key(MusicPlaylist *pl, UiState *ui, Key key, unsigned long long now_ms) {
    if (key.kind == KEY_ESC) {
        reset_to_normal(ui);
        ui_set_msg(ui, "move cancelled", 0, now_ms);
        return;
    }
    if (key.kind == KEY_DOWN || (key.kind == KEY_CHAR && key.ch == 'j')) {
        if (ui->move_to < pl->count) {
            ui->move_to += 1;
            ui->sel = ui->move_to - 1;
            ui_ensure_scroll(pl, ui);
            ui->dirty = 1;
        }
        return;
    }
    if (key.kind == KEY_UP || (key.kind == KEY_CHAR && key.ch == 'k')) {
        if (ui->move_to > 1) {
            ui->move_to -= 1;
            ui->sel = ui->move_to - 1;
            ui_ensure_scroll(pl, ui);
            ui->dirty = 1;
        }
        return;
    }
    if (key.kind == KEY_ENTER) {
        int from_p = ui->move_from;
        int to_p = ui->move_to;
        reset_to_normal(ui);
        OpStatus st = playlist_move_song(pl, from_p, to_p);
        ui->sel = to_p - 1;
        clamp_sel_and_scroll(pl, ui);
        report_status(ui, st, "song moved", now_ms);
        return;
    }
}

void ui_handle_key(MusicPlaylist *pl, UiState *ui, Key key, unsigned long long now_ms) {
    if (pl == NULL || ui == NULL || key.kind == KEY_NONE) {
        return;
    }

    int dummy_w = 0, dummy_iw = 0, dummy_qr = 0, too_small = 0;
    ui_compute_layout(ui->cols, ui->rows, ui, &dummy_w, &dummy_iw, &dummy_qr, &too_small);
    if (too_small) {
        if (key.kind == KEY_CHAR && (key.ch == 'q' || key.ch == 'Q')) {
            ui->quit = 1;
        }
        return;
    }

    if (ui->show_help) {
        if (key.kind == KEY_ESC || (key.kind == KEY_CHAR && (key.ch == '?' || key.ch == 'q'))) {
            ui->show_help = 0;
            ui->dirty = 1;
        }
        return;
    }

    if (ui->mode == MODE_PROMPT) {
        handle_prompt_key(pl, ui, key, now_ms);
        return;
    }
    if (ui->mode == MODE_CONFIRM) {
        handle_confirm_key(pl, ui, key, now_ms);
        return;
    }
    if (ui->mode == MODE_MOVE) {
        handle_move_key(pl, ui, key, now_ms);
        return;
    }

    /* MODE_NORMAL */
    if (key.kind == KEY_RIGHT) {
        OpStatus st = playlist_next_song(pl);
        if (st == OP_OK) {
            ui->elapsed_ms = 0;
            ui->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
            ui->track_generation += 1U;
            sync_sel_to_current(pl, ui);
            ui_set_msg(ui, "next song", 0, now_ms);
        } else {
            report_status(ui, st, NULL, now_ms);
        }
        return;
    }
    if (key.kind == KEY_LEFT) {
        OpStatus st = playlist_prev_song(pl);
        if (st == OP_OK) {
            ui->elapsed_ms = 0;
            ui->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
            ui->track_generation += 1U;
            sync_sel_to_current(pl, ui);
            ui_set_msg(ui, "previous song", 0, now_ms);
        } else {
            report_status(ui, st, NULL, now_ms);
        }
        return;
    }
    if (key.kind == KEY_DOWN) {
        if (pl->count > 0) {
            ui->sel = (ui->sel + 1) % pl->count;
            ui_ensure_scroll(pl, ui);
            ui->dirty = 1;
        }
        return;
    }
    if (key.kind == KEY_UP) {
        if (pl->count > 0) {
            ui->sel = (ui->sel - 1 + pl->count) % pl->count;
            ui_ensure_scroll(pl, ui);
            ui->dirty = 1;
        }
        return;
    }
    if (key.kind == KEY_ENTER) {
        if (pl->count == 0) {
            ui_set_msg(ui, playlist_status_msg(OP_EMPTY_PLAYLIST), 1, now_ms);
            return;
        }
        OpStatus st = playlist_play_by_position(pl, ui->sel + 1);
        if (st == OP_OK) {
            ui->elapsed_ms = 0;
            ui->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
            ui->track_generation += 1U;
            sync_sel_to_current(pl, ui);
        }
        report_status(ui, st, "playing selected song", now_ms);
        return;
    }

    if (key.kind != KEY_CHAR) {
        return;
    }

    switch (key.ch) {
        case 'q':
            ui->quit = 1;
            break;
        case '?':
            ui->show_help = 1;
            ui->dirty = 1;
            break;
        case ' ': {
            OpStatus st = playlist_play_pause(pl);
            if (st == OP_OK) {
                ui_set_msg(ui, (pl->playback_state == STATE_PLAYING) ? "playing" : "paused", 0, now_ms);
            } else {
                report_status(ui, st, NULL, now_ms);
            }
            break;
        }
        case 'x': {
            OpStatus st = playlist_stop(pl);
            if (st == OP_OK) {
                ui->elapsed_ms = 0;
                ui_set_msg(ui, "stopped", 0, now_ms);
            } else {
                report_status(ui, st, NULL, now_ms);
            }
            break;
        }
        case 'n': {
            OpStatus st = playlist_next_song(pl);
            if (st == OP_OK) {
                ui->elapsed_ms = 0;
                ui->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
                ui->track_generation += 1U;
                sync_sel_to_current(pl, ui);
                ui_set_msg(ui, "next song", 0, now_ms);
            } else {
                report_status(ui, st, NULL, now_ms);
            }
            break;
        }
        case 'p': {
            OpStatus st = playlist_prev_song(pl);
            if (st == OP_OK) {
                ui->elapsed_ms = 0;
                ui->last_song_id = (pl->current != NULL) ? pl->current->id : -1;
                ui->track_generation += 1U;
                sync_sel_to_current(pl, ui);
                ui_set_msg(ui, "previous song", 0, now_ms);
            } else {
                report_status(ui, st, NULL, now_ms);
            }
            break;
        }
        case 'r': {
            RepeatMode m = playlist_cycle_repeat_mode(pl);
            ui_set_msg(ui, playlist_repeat_mode_str(m), 0, now_ms);
            break;
        }
        case 's': {
            int sel_id = -1;
            SongNode *sel_node = node_at_zero_idx(pl, ui->sel);
            if (sel_node != NULL) sel_id = sel_node->id;
            OpStatus st = playlist_shuffle(pl);
            if (st == OP_OK && sel_id > 0) {
                int new_idx = find_pos_by_id(pl, sel_id);
                if (new_idx >= 0) ui->sel = new_idx;
                ui_ensure_scroll(pl, ui);
            }
            report_status(ui, st, "playlist shuffled", now_ms);
            break;
        }
        case 'v': {
            int sel_id = -1;
            SongNode *sel_node = node_at_zero_idx(pl, ui->sel);
            if (sel_node != NULL) sel_id = sel_node->id;
            OpStatus st = playlist_reverse(pl);
            if (st == OP_OK && sel_id > 0) {
                int new_idx = find_pos_by_id(pl, sel_id);
                if (new_idx >= 0) ui->sel = new_idx;
                ui_ensure_scroll(pl, ui);
            }
            report_status(ui, st, "playlist reversed", now_ms);
            break;
        }
        case 'j':
            if (pl->count > 0) {
                ui->sel = (ui->sel + 1) % pl->count;
                ui_ensure_scroll(pl, ui);
                ui->dirty = 1;
            }
            break;
        case 'k':
            if (pl->count > 0) {
                ui->sel = (ui->sel - 1 + pl->count) % pl->count;
                ui_ensure_scroll(pl, ui);
                ui->dirty = 1;
            }
            break;
        case 'g':
            if (pl->count > 0) {
                ui->sel = 0;
                ui_ensure_scroll(pl, ui);
                ui->dirty = 1;
            }
            break;
        case 'G':
            if (pl->count > 0) {
                ui->sel = pl->count - 1;
                ui_ensure_scroll(pl, ui);
                ui->dirty = 1;
            }
            break;
        case 'a':
            if (playlist_is_full(pl)) {
                ui_set_msg(ui, playlist_status_msg(OP_FULL_PLAYLIST), 1, now_ms);
                return;
            }
            ui->mode = MODE_PROMPT;
            ui->prompt_kind = PROMPT_ADD_TITLE;
            clear_input(ui);
            ui->dirty = 1;
            break;
        case 'd': {
            if (playlist_is_empty(pl)) {
                ui_set_msg(ui, playlist_status_msg(OP_EMPTY_PLAYLIST), 1, now_ms);
                return;
            }
            SongNode *target = node_at_zero_idx(pl, ui->sel);
            ui->mode = MODE_CONFIRM;
            ui->confirm_kind = CONFIRM_DELETE_SEL;
            ui->confirm_pos = ui->sel + 1;
            snprintf(ui->confirm_label, sizeof(ui->confirm_label), "%s", target ? target->title : "");
            ui->dirty = 1;
            break;
        }
        case 'D': {
            if (playlist_is_empty(pl) || pl->current == NULL) {
                ui_set_msg(ui, playlist_status_msg(OP_EMPTY_PLAYLIST), 1, now_ms);
                return;
            }
            ui->mode = MODE_CONFIRM;
            ui->confirm_kind = CONFIRM_DELETE_CURR;
            snprintf(ui->confirm_label, sizeof(ui->confirm_label), "%s", pl->current->title);
            ui->dirty = 1;
            break;
        }
        case 'm':
            if (playlist_is_empty(pl)) {
                ui_set_msg(ui, playlist_status_msg(OP_EMPTY_PLAYLIST), 1, now_ms);
                return;
            }
            if (pl->count == 1) {
                ui_set_msg(ui, "only one song in queue", 0, now_ms);
                return;
            }
            ui->mode = MODE_MOVE;
            ui->move_from = ui->sel + 1;
            ui->move_to = ui->sel + 1;
            ui->dirty = 1;
            break;
        case '/':
            if (playlist_is_empty(pl)) {
                ui_set_msg(ui, playlist_status_msg(OP_EMPTY_PLAYLIST), 1, now_ms);
                return;
            }
            ui->mode = MODE_PROMPT;
            ui->prompt_kind = PROMPT_FIND;
            clear_input(ui);
            ui->dirty = 1;
            break;
        case 'c':
            if (playlist_is_empty(pl)) {
                ui_set_msg(ui, playlist_status_msg(OP_EMPTY_PLAYLIST), 1, now_ms);
                return;
            }
            ui->mode = MODE_CONFIRM;
            ui->confirm_kind = CONFIRM_CLEAR;
            ui->confirm_pos = pl->count;
            ui->dirty = 1;
            break;
        case 'l':
            ui_load_samples(pl, ui, now_ms);
            break;
        default:
            break;
    }
}
