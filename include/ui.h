#ifndef UI_H
#define UI_H

#include "frame.h"
#include "playlist.h"
#include "term.h"
#include "theme.h"

typedef enum {
    MODE_NORMAL,
    MODE_PROMPT,
    MODE_CONFIRM,
    MODE_MOVE
} UiMode;

typedef enum {
    PROMPT_NONE,
    PROMPT_ADD_TITLE,
    PROMPT_ADD_ARTIST,
    PROMPT_ADD_FILE,
    PROMPT_ADD_DURATION,
    PROMPT_ADD_WHERE,
    PROMPT_ADD_POS,
    PROMPT_FIND
} PromptKind;

typedef enum {
    CONFIRM_NONE,
    CONFIRM_DELETE_SEL,
    CONFIRM_DELETE_CURR,
    CONFIRM_CLEAR
} ConfirmKind;

typedef struct {
    int                sel;          /* 0-based selected queue row */
    int                scroll;       /* first visible queue row */
    int                cols;
    int                rows;
    unsigned long long last_ms;
    long               elapsed_ms;
    int                last_song_id;

    char               msg[96];
    int                msg_is_err;
    unsigned long long msg_until_ms;

    UiMode             mode;
    int                show_help;

    /* Prompt / wizard state */
    PromptKind         prompt_kind;
    char               input_buf[MAX_PATH_LEN];
    size_t             input_len;
    size_t             input_cursor;
    char               add_title[MAX_TITLE_LEN];
    char               add_artist[MAX_ARTIST_LEN];
    char               add_file[MAX_PATH_LEN];
    int                add_duration_sec;
    unsigned int       track_generation;

    /* Confirm state */
    ConfirmKind        confirm_kind;
    int                confirm_pos;
    char               confirm_label[MAX_TITLE_LEN];

    /* Move state (1-based positions) */
    int                move_from;
    int                move_to;

    int                dirty;
    int                quit;
    int                ascii;
    int                no_color;
    ThemeMode          theme;
} UiState;

void ui_init(UiState *ui, ThemeMode theme, int ascii, int no_color, unsigned long long now_ms);
void ui_set_msg(UiState *ui, const char *msg, int is_err, unsigned long long now_ms);
void ui_advance_clock(MusicPlaylist *pl, UiState *ui, long dt_ms, unsigned long long now_ms);
void ui_notify_audio_finished(MusicPlaylist *pl, UiState *ui, unsigned long long now_ms);
void ui_tick(MusicPlaylist *pl, UiState *ui, unsigned long long now_ms);
void ui_handle_key(MusicPlaylist *pl, UiState *ui, Key key, unsigned long long now_ms);
void ui_load_samples(MusicPlaylist *pl, UiState *ui, unsigned long long now_ms);
int  ui_parse_duration(const char *s);

/* Layout & rendering (implemented in ui_view.c) */
void ui_compute_layout(int cols, int rows, const UiState *ui,
                       int *out_w, int *out_iw, int *out_queue_rows, int *out_too_small);
void ui_ensure_scroll(const MusicPlaylist *pl, UiState *ui);
void ui_render(const MusicPlaylist *pl, const UiState *ui, Frame *f);

#endif /* UI_H */
