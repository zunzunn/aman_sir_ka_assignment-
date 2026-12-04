#include "ui.h"
#include "audio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int detect_truecolor(void) {
    const char *wt = getenv("WT_SESSION");
    if (wt != NULL && wt[0] != '\0') {
        return 1;
    }
    const char *ct = getenv("COLORTERM");
    if (ct != NULL && (strcmp(ct, "truecolor") == 0 || strcmp(ct, "24bit") == 0)) {
        return 1;
    }
    return 0;
}

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void ui_compute_layout(int cols, int rows, const UiState *ui,
                       int *out_w, int *out_iw, int *out_queue_rows, int *out_too_small) {
    int too_small = (cols < 60 || rows < 20) ? 1 : 0;
    int w = cols - 2;
    if (w > 76) {
        w = 76;
    }
    if (w < 10) {
        w = 10;
    }
    int iw = w - 4;
    if (iw < 4) {
        iw = 4;
    }

    int keybar_rows = (ui != NULL && (ui->mode == MODE_PROMPT || ui->mode == MODE_CONFIRM || ui->mode == MODE_MOVE)) ? 1 : 2;
    /* top_blank(1) + border(1) + header(1) + blank(1) + title(1) + artist(1) + prog(1)
       + prevnext(1) + blank(1) + ring(2) + div(1) + blank(1) + status(1) + div(1)
       + keybar(1..2) + border(1) = 16 + keybar_rows */
    int fixed = 16 + keybar_rows;
    int qrows = rows - fixed;
    if (qrows < 1) {
        qrows = 1;
    }

    if (out_w) *out_w = w;
    if (out_iw) *out_iw = iw;
    if (out_queue_rows) *out_queue_rows = qrows;
    if (out_too_small) *out_too_small = too_small;
}

void ui_ensure_scroll(const MusicPlaylist *pl, UiState *ui) {
    if (pl == NULL || ui == NULL || pl->count <= 0) {
        if (ui) ui->scroll = 0;
        return;
    }
    int w = 0, iw = 0, qrows = 1, too_small = 0;
    ui_compute_layout(ui->cols, ui->rows, ui, &w, &iw, &qrows, &too_small);

    if (ui->sel < ui->scroll) {
        ui->scroll = ui->sel;
    } else if (ui->sel >= ui->scroll + qrows) {
        ui->scroll = ui->sel - qrows + 1;
    }
    int max_scroll = pl->count - qrows;
    if (max_scroll < 0) max_scroll = 0;
    ui->scroll = clamp_int(ui->scroll, 0, max_scroll);
}

static void row_begin(Frame *f, int pad_left, const Theme *t, const GlyphSet *g) {
    if (pad_left > 0) {
        frame_repeat(f, " ", pad_left);
    }
    theme_fg(f, t, t->dim);
    frame_puts(f, g->v);
    theme_reset(f);
    frame_putc(f, ' ');
}

static void row_end(Frame *f, const Theme *t, const GlyphSet *g) {
    frame_putc(f, ' ');
    theme_fg(f, t, t->dim);
    frame_puts(f, g->v);
    theme_reset(f);
    frame_puts(f, "\x1b[K\n");
}

static void render_border_top(Frame *f, int pad_left, int w, const Theme *t, const GlyphSet *g) {
    if (pad_left > 0) frame_repeat(f, " ", pad_left);
    theme_fg(f, t, t->dim);
    frame_puts(f, g->tl);
    frame_repeat(f, g->h, w - 2);
    frame_puts(f, g->tr);
    theme_reset(f);
    frame_puts(f, "\x1b[K\n");
}

static void render_border_bot(Frame *f, int pad_left, int w, const Theme *t, const GlyphSet *g) {
    if (pad_left > 0) frame_repeat(f, " ", pad_left);
    theme_fg(f, t, t->dim);
    frame_puts(f, g->bl);
    frame_repeat(f, g->h, w - 2);
    frame_puts(f, g->br);
    theme_reset(f);
    frame_puts(f, "\x1b[K\n");
}

static void render_divider(Frame *f, int pad_left, int iw, const Theme *t, const GlyphSet *g) {
    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->line);
    frame_repeat(f, g->h, iw);
    theme_reset(f);
    row_end(f, t, g);
}

static void render_blank_row(Frame *f, int pad_left, int iw, const Theme *t, const GlyphSet *g) {
    row_begin(f, pad_left, t, g);
    frame_repeat(f, " ", iw);
    row_end(f, t, g);
}

static const char *repeat_mode_lower(RepeatMode m) {
    switch (m) {
        case REPEAT_ALL: return "repeat all";
        case REPEAT_ONE: return "repeat one";
        case NO_REPEAT:  return "no repeat";
    }
    return "repeat all";
}

static void render_header(Frame *f, int pad_left, int iw,
                          const MusicPlaylist *pl, const Theme *t, const GlyphSet *g) {
    const char *state_word = "stopped";
    const char *icon = g->idle;
    if (pl->playback_state == STATE_PLAYING) {
        state_word = "playing";
        icon = g->play;
    } else if (pl->playback_state == STATE_PAUSED) {
        state_word = "paused";
        icon = g->idle;
    }

    char right[64];
    snprintf(right, sizeof(right), "%s %s %s %s",
             icon, state_word, g->dot, repeat_mode_lower(pl->repeat_mode));
    int rw = utf8_display_width(right);
    int lw = 4; /* "ring" */
    int gap = iw - lw - rw;
    if (gap < 1) gap = 1;

    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->fg);
    theme_bold(f);
    frame_puts(f, "ring");
    theme_reset(f);
    frame_repeat(f, " ", gap);
    theme_fg(f, t, (pl->playback_state == STATE_PLAYING) ? t->acc : t->dim);
    frame_puts(f, right);
    theme_reset(f);
    row_end(f, t, g);
}

static void render_now_playing(Frame *f, int pad_left, int iw,
                               const MusicPlaylist *pl, const UiState *ui,
                               const Theme *t, const GlyphSet *g) {
    if (pl->count == 0 || pl->current == NULL) {
        row_begin(f, pad_left, t, g);
        theme_fg(f, t, t->dim);
        frame_put_padded(f, "nothing queued", iw, g->ellipsis);
        theme_reset(f);
        row_end(f, t, g);

        row_begin(f, pad_left, t, g);
        theme_fg(f, t, t->dim);
        frame_put_padded(f, "press l to load sample songs", iw, g->ellipsis);
        theme_reset(f);
        row_end(f, t, g);

        /* Empty progress row */
        int barw = iw - 12;
        if (barw < 4) barw = 4;
        row_begin(f, pad_left, t, g);
        theme_fg(f, t, t->dim);
        frame_puts(f, "00:00 ");
        theme_fg(f, t, t->line);
        frame_repeat(f, g->bar_empty, barw);
        theme_fg(f, t, t->dim);
        frame_puts(f, " 00:00");
        theme_reset(f);
        row_end(f, t, g);

        /* Empty prev/next row */
        render_blank_row(f, pad_left, iw, t, g);
        return;
    }

    /* Title */
    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->fg);
    theme_bold(f);
    frame_put_padded(f, pl->current->title, iw, g->ellipsis);
    theme_reset(f);
    row_end(f, t, g);

    /* Artist */
    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->dim);
    frame_put_padded(f, pl->current->artist, iw, g->ellipsis);
    theme_reset(f);
    row_end(f, t, g);

    /* Progress bar */
    long elapsed_sec = ui->elapsed_ms / 1000L;
    int dur_sec = pl->current->duration_sec;
    if (elapsed_sec < 0) elapsed_sec = 0;
    if (elapsed_sec > dur_sec) elapsed_sec = dur_sec;

    char ebuf[16], dbuf[16];
    playlist_format_duration((int)elapsed_sec, ebuf, sizeof(ebuf));
    playlist_format_duration(dur_sec, dbuf, sizeof(dbuf));
    int ew = utf8_display_width(ebuf);
    int dw = utf8_display_width(dbuf);
    int barw = iw - ew - dw - 2;
    if (barw < 4) barw = 4;

    int filled = 0;
    if (dur_sec > 0 && barw > 1) {
        filled = (int)((elapsed_sec * (long)barw) / (long)dur_sec);
        filled = clamp_int(filled, 0, barw - 1);
    }

    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->dim);
    frame_puts(f, ebuf);
    frame_putc(f, ' ');
    theme_fg(f, t, t->acc);
    if (filled > 0) {
        frame_repeat(f, g->bar_fill, filled);
    }
    frame_puts(f, g->bar_knob);
    theme_fg(f, t, t->line);
    if (barw - 1 - filled > 0) {
        frame_repeat(f, g->bar_empty, barw - 1 - filled);
    }
    theme_fg(f, t, t->dim);
    frame_putc(f, ' ');
    frame_puts(f, dbuf);
    theme_reset(f);
    row_end(f, t, g);

    /* Prev / Next row */
    int show_prev = 1;
    int show_next = 1;
    if (pl->repeat_mode == NO_REPEAT) {
        if (pl->current == pl->head) show_prev = 0;
        if (pl->current == pl->head->prev) show_next = 0;
    }

    int half_max = (iw / 2) - 2;
    if (half_max < 2) half_max = 2;

    char left_str[160] = "";
    char right_str[160] = "";
    if (show_prev && pl->current->prev != NULL) {
        char tbuf[128];
        utf8_trunc(pl->current->prev->title, half_max - 2, g->ellipsis, tbuf, sizeof(tbuf));
        snprintf(left_str, sizeof(left_str), "%s %s", g->prev_arrow, tbuf);
    }
    if (show_next && pl->current->next != NULL) {
        char tbuf[128];
        utf8_trunc(pl->current->next->title, half_max - 2, g->ellipsis, tbuf, sizeof(tbuf));
        snprintf(right_str, sizeof(right_str), "%s %s", tbuf, g->next_arrow);
    }

    int lcol = utf8_display_width(left_str);
    int rcol = utf8_display_width(right_str);
    int gap = iw - lcol - rcol;
    if (gap < 0) gap = 0;

    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->dim);
    frame_puts(f, left_str);
    frame_repeat(f, " ", gap);
    frame_puts(f, right_str);
    theme_reset(f);
    row_end(f, t, g);
}

static void render_ring(Frame *f, int pad_left, int iw,
                        const MusicPlaylist *pl, const UiState *ui,
                        const Theme *t, const GlyphSet *g) {
    int n = pl->count;
    if (n <= 0) {
        return;
    }
    int cap = (iw - 2) / 3;
    if (cap < 1) cap = 1;

    int curr_idx = playlist_get_current_position(pl) - 1;
    if (curr_idx < 0) curr_idx = 0;

    int start = 0;
    int vis = n;
    int trunc_left = 0;
    int trunc_right = 0;
    if (n > cap) {
        vis = cap;
        start = curr_idx - (cap / 2);
        if (start < 0) start = 0;
        if (start + vis > n) start = n - vis;
        trunc_left = (start > 0);
        trunc_right = (start + vis < n);
    }

    int ring_w = 3 * vis + 2;
    int lpad = (iw - ring_w) / 2;
    if (lpad < 0) lpad = 0;
    int rpad = iw - ring_w - lpad;
    if (rpad < 0) rpad = 0;

    const char *trunc_glyph = ui->ascii ? "." : g->ellipsis;

    /* Top line */
    row_begin(f, pad_left, t, g);
    frame_repeat(f, " ", lpad);
    theme_fg(f, t, t->dim);
    frame_puts(f, g->tl);
    frame_puts(f, g->h);
    for (int k = 0; k < vis; ++k) {
        if (k > 0) {
            theme_fg(f, t, t->dim);
            frame_puts(f, g->h);
            frame_puts(f, g->h);
        }
        if ((k == 0 && trunc_left) || (k == vis - 1 && trunc_right)) {
            theme_fg(f, t, t->dim);
            frame_puts(f, trunc_glyph);
        } else if (start + k == curr_idx) {
            theme_fg(f, t, t->acc);
            frame_puts(f, g->ring_curr);
        } else {
            theme_fg(f, t, t->dim);
            frame_puts(f, g->ring_other);
        }
    }
    theme_fg(f, t, t->dim);
    frame_puts(f, g->h);
    frame_puts(f, g->tr);
    theme_reset(f);
    frame_repeat(f, " ", rpad);
    row_end(f, t, g);

    /* Bottom line */
    row_begin(f, pad_left, t, g);
    frame_repeat(f, " ", lpad);
    theme_fg(f, t, t->dim);
    frame_puts(f, g->bl);
    frame_repeat(f, g->h, 3 * vis);
    frame_puts(f, g->br);
    theme_reset(f);
    frame_repeat(f, " ", rpad);
    row_end(f, t, g);
}

static void render_help_rows(Frame *f, int pad_left, int iw, int qrows,
                             const Theme *t, const GlyphSet *g) {
    static const char *help_lines[] = {
        "space   play / pause          x       stop playback",
        "n / ->  next song             p / <-  previous song",
        "r       cycle repeat mode     s / v   shuffle / reverse",
        "j / k   move selection        g / G   jump head / tail",
        "enter   play selected         /       find & play by title",
        "a       add song wizard       d / D   delete sel / current",
        "m       move selected         c       clear playlist",
        "l       load sample songs     ? / q   close help / quit"
    };
    int nlines = (int)(sizeof(help_lines) / sizeof(help_lines[0]));
    for (int r = 0; r < qrows; ++r) {
        row_begin(f, pad_left, t, g);
        if (r < nlines) {
            theme_fg(f, t, t->fg);
            frame_put_padded(f, help_lines[r], iw, g->ellipsis);
            theme_reset(f);
        } else {
            frame_repeat(f, " ", iw);
        }
        row_end(f, t, g);
    }
}

static void render_queue(Frame *f, int pad_left, int w, int iw, int qrows,
                         const MusicPlaylist *pl, const UiState *ui,
                         const Theme *t, const GlyphSet *g) {
    if (ui->show_help) {
        render_help_rows(f, pad_left, iw, qrows, t, g);
        return;
    }

    if (pl->count == 0) {
        for (int r = 0; r < qrows; ++r) {
            row_begin(f, pad_left, t, g);
            if (r == 0) {
                theme_fg(f, t, t->dim);
                frame_put_padded(f, "The ring is empty. Add songs to start playback.", iw, g->ellipsis);
                theme_reset(f);
            } else {
                frame_repeat(f, " ", iw);
            }
            row_end(f, t, g);
        }
        return;
    }

    /* Build pointer array for O(1) indexed access & move preview */
    SongNode *nodes[DEFAULT_MAX_CAPACITY * 4];
    int cap_arr = (int)(sizeof(nodes) / sizeof(nodes[0]));
    int n = (pl->count < cap_arr) ? pl->count : cap_arr;

    SongNode *iter = pl->head;
    for (int i = 0; i < n; ++i) {
        nodes[i] = iter;
        iter = iter->next;
    }

    if (ui->mode == MODE_MOVE && ui->move_from >= 1 && ui->move_from <= n &&
        ui->move_to >= 1 && ui->move_to <= n && ui->move_from != ui->move_to) {
        int from_i = ui->move_from - 1;
        int to_i = ui->move_to - 1;
        SongNode *moving = nodes[from_i];
        if (from_i < to_i) {
            for (int i = from_i; i < to_i; ++i) {
                nodes[i] = nodes[i + 1];
            }
        } else {
            for (int i = from_i; i > to_i; --i) {
                nodes[i] = nodes[i - 1];
            }
        }
        nodes[to_i] = moving;
    }

    int narrow = (w < 64);
    int artist_w = 22;
    int len_w = 5;
    int tag_w = 5;
    int title_w = narrow ? (iw - 13) : (iw - 42);
    if (title_w < 8) title_w = 8;

    for (int r = 0; r < qrows; ++r) {
        int idx = ui->scroll + r;
        if (idx >= n) {
            render_blank_row(f, pad_left, iw, t, g);
            continue;
        }

        SongNode *node = nodes[idx];
        int is_curr = (node == pl->current);
        int is_sel = (idx == ui->sel);
        int is_moving = (ui->mode == MODE_MOVE && idx == ui->move_to - 1);

        const char *marker = " ";
        if (is_moving) {
            marker = g->move_mark;
        } else if (is_curr) {
            marker = (pl->playback_state == STATE_PLAYING) ? g->play : g->idle;
        } else {
            marker = g->idle;
        }

        const char *tag = "";
        if (n == 1) {
            tag = "only";
        } else if (idx == 0) {
            tag = "head";
        } else if (idx == n - 1) {
            tag = "tail";
        }

        char dur_buf[16];
        playlist_format_duration(node->duration_sec, dur_buf, sizeof(dur_buf));

        row_begin(f, pad_left, t, g);
        if (is_sel) {
            theme_bg_sel(f, t);
        }

        /* Marker (2 cols) */
        theme_fg(f, t, is_curr ? t->acc : t->dim);
        frame_puts(f, marker);
        frame_putc(f, ' ');

        /* Position (gap + 3 cols right-aligned + gap) */
        theme_fg(f, t, t->dim);
        frame_printf(f, " %3d ", idx + 1);

        /* Title */
        if (is_curr) {
            theme_fg(f, t, t->acc);
            theme_bold(f);
        } else {
            theme_fg(f, t, t->fg);
        }
        frame_put_padded(f, node->title, title_w, g->ellipsis);
        if (is_curr) {
            theme_reset(f);
            if (is_sel) theme_bg_sel(f, t);
        }

        if (!narrow) {
            frame_putc(f, ' ');
            theme_fg(f, t, t->dim);
            frame_put_padded(f, node->artist, artist_w, g->ellipsis);
        }

        frame_putc(f, ' ');
        theme_fg(f, t, t->dim);
        frame_put_padded(f, dur_buf, len_w, g->ellipsis);

        if (!narrow) {
            frame_putc(f, ' ');
            theme_fg(f, t, t->dim);
            frame_put_padded(f, tag, tag_w, g->ellipsis);
        }

        theme_reset(f);
        row_end(f, t, g);
    }
}

static void render_status_row(Frame *f, int pad_left, int iw,
                              const MusicPlaylist *pl, const UiState *ui,
                              const Theme *t, const GlyphSet *g) {
    char left[MAX_PATH_LEN + 64] = "";
    int is_err = 0;

    if (ui->msg[0] != '\0') {
        snprintf(left, sizeof(left), "%s", ui->msg);
        is_err = ui->msg_is_err;
    } else if (ui->mode == MODE_PROMPT) {
        switch (ui->prompt_kind) {
            case PROMPT_ADD_TITLE:    snprintf(left, sizeof(left), "add song (1/5): enter title, esc cancels"); break;
            case PROMPT_ADD_ARTIST:   snprintf(left, sizeof(left), "add song (2/5): enter artist, esc cancels"); break;
            case PROMPT_ADD_FILE:     snprintf(left, sizeof(left), "add song (3/5): audio file path (enter skips), esc cancels"); break;
            case PROMPT_ADD_DURATION:
                if (ui->add_duration_sec > 0) {
                    char dbuf[16];
                    playlist_format_duration(ui->add_duration_sec, dbuf, sizeof(dbuf));
                    snprintf(left, sizeof(left), "add song (4/5): detected %s (enter keeps), esc cancels", dbuf);
                } else {
                    snprintf(left, sizeof(left), "add song (4/5): mm:ss or seconds, esc cancels");
                }
                break;
            case PROMPT_ADD_WHERE:    snprintf(left, sizeof(left), "add song (5/5): e end, b beginning, c after curr, p pos"); break;
            case PROMPT_ADD_POS:      snprintf(left, sizeof(left), "enter position 1..%d, esc cancels", pl->count + 1); break;
            case PROMPT_FIND:         snprintf(left, sizeof(left), "search by title (case-insensitive), esc cancels"); break;
            default: break;
        }
    } else if (ui->mode == MODE_CONFIRM) {
        snprintf(left, sizeof(left), "confirm action (y / n)");
    } else if (ui->mode == MODE_MOVE) {
        snprintf(left, sizeof(left), "moving track %d -> %d", ui->move_from, ui->move_to);
    } else {
        if (pl->count == 0 || pl->current == NULL) {
            snprintf(left, sizeof(left), "empty");
        } else {
            const char *st_word = (pl->playback_state == STATE_PLAYING) ? "playing" :
                                  (pl->playback_state == STATE_PAUSED) ? "paused" : "stopped";
            if (pl->current->file_path[0] != '\0') {
                const char *base = pl->current->file_path;
                for (const char *p = base; *p != '\0'; ++p) {
                    if (*p == '/' || *p == '\\') base = p + 1;
                }
                snprintf(left, sizeof(left), "%s %s %s (%s)",
                         st_word, g->dot, audio_backend_name(), base);
            } else {
                snprintf(left, sizeof(left), "%s %s timer", st_word, g->dot);
            }
        }
    }

    char total_buf[16];
    playlist_format_duration(playlist_get_total_duration_sec(pl), total_buf, sizeof(total_buf));
    char right[48];
    snprintf(right, sizeof(right), "%d / %d %s %s",
             pl->count, pl->max_capacity, g->dot, total_buf);

    int rw = utf8_display_width(right);
    int max_lw = iw - rw - 2;
    if (max_lw < 4) max_lw = 4;

    char left_trunc[96];
    utf8_trunc(left, max_lw, g->ellipsis, left_trunc, sizeof(left_trunc));
    int lw = utf8_display_width(left_trunc);
    int gap = iw - lw - rw;
    if (gap < 1) gap = 1;

    row_begin(f, pad_left, t, g);
    theme_fg(f, t, is_err ? t->warn : t->dim);
    frame_puts(f, left_trunc);
    frame_repeat(f, " ", gap);
    theme_fg(f, t, t->dim);
    frame_puts(f, right);
    theme_reset(f);
    row_end(f, t, g);
}

static void render_keybar(Frame *f, int pad_left, int iw,
                          const UiState *ui, const Theme *t, const GlyphSet *g) {
    if (ui->mode == MODE_PROMPT) {
        const char *label = "input";
        switch (ui->prompt_kind) {
            case PROMPT_ADD_TITLE:    label = "title"; break;
            case PROMPT_ADD_ARTIST:   label = "artist"; break;
            case PROMPT_ADD_FILE:     label = "audio file"; break;
            case PROMPT_ADD_DURATION: label = "length"; break;
            case PROMPT_ADD_WHERE:    label = "where (e/b/c/p)"; break;
            case PROMPT_ADD_POS:      label = "position"; break;
            case PROMPT_FIND:         label = "find"; break;
            default: break;
        }
        char line[2 * MAX_PATH_LEN + 64];
        if (ui->prompt_kind == PROMPT_ADD_WHERE) {
            snprintf(line, sizeof(line), "%s %s ", label, g->next_arrow);
        } else {
            /* Insert cursor block at input_cursor */
            char prefix[MAX_PATH_LEN];
            char suffix[MAX_PATH_LEN];
            size_t c = ui->input_cursor;
            if (c > ui->input_len) c = ui->input_len;
            memcpy(prefix, ui->input_buf, c);
            prefix[c] = '\0';
            snprintf(suffix, sizeof(suffix), "%s", ui->input_buf + c);
            snprintf(line, sizeof(line), "%s %s %s%s%s",
                     label, g->next_arrow, prefix, g->cursor_block, suffix);
        }
        row_begin(f, pad_left, t, g);
        theme_fg(f, t, t->fg);
        frame_put_padded(f, line, iw, g->ellipsis);
        theme_reset(f);
        row_end(f, t, g);
        return;
    }

    if (ui->mode == MODE_CONFIRM) {
        char line[160];
        if (ui->confirm_kind == CONFIRM_CLEAR) {
            snprintf(line, sizeof(line), "clear all %d songs? y / n", ui->confirm_pos);
        } else {
            snprintf(line, sizeof(line), "delete \"%s\"? y / n", ui->confirm_label);
        }
        row_begin(f, pad_left, t, g);
        theme_fg(f, t, t->warn);
        frame_put_padded(f, line, iw, g->ellipsis);
        theme_reset(f);
        row_end(f, t, g);
        return;
    }

    if (ui->mode == MODE_MOVE) {
        row_begin(f, pad_left, t, g);
        theme_fg(f, t, t->fg);
        frame_put_padded(f, "j/k choose  enter drop  esc cancel", iw, g->ellipsis);
        theme_reset(f);
        row_end(f, t, g);
        return;
    }

    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->dim);
    frame_put_padded(f, "space play  n next  p prev  r repeat  s shuffle  v reverse  a add", iw, g->ellipsis);
    theme_reset(f);
    row_end(f, t, g);

    row_begin(f, pad_left, t, g);
    theme_fg(f, t, t->dim);
    frame_put_padded(f, "d delete  m move  / find  c clear  l load  ? help  q quit", iw, g->ellipsis);
    theme_reset(f);
    row_end(f, t, g);
}

void ui_render(const MusicPlaylist *pl, const UiState *ui, Frame *f) {
    if (pl == NULL || ui == NULL || f == NULL) {
        return;
    }

    ColorDepth depth = COLOR_256;
    if (ui->no_color) {
        depth = COLOR_NONE;
    } else if (detect_truecolor()) {
        depth = COLOR_TRUECOLOR;
    }

    Theme t;
    theme_init(&t, ui->theme, depth);
    GlyphSet g;
    glyphs_init(&g, ui->ascii);

    int w = 0, iw = 0, qrows = 0, too_small = 0;
    ui_compute_layout(ui->cols, ui->rows, ui, &w, &iw, &qrows, &too_small);

    frame_puts(f, "\x1b[?2026h\x1b[H");

    if (too_small) {
        theme_fg(f, &t, t.warn);
        frame_puts(f, "terminal too small ");
        frame_puts(f, ui->ascii ? "-- need 60x20" : "\xe2\x80\x94 need 60\xc3\x97" "20");
        theme_reset(f);
        frame_puts(f, "\x1b[K\x1b[J\x1b[?2026l");
        return;
    }

    int pad_left = (ui->cols - w) / 2;
    if (pad_left < 0) pad_left = 0;

    /* One blank row above */
    frame_puts(f, "\x1b[K\n");

    render_border_top(f, pad_left, w, &t, &g);
    render_header(f, pad_left, iw, pl, &t, &g);
    render_blank_row(f, pad_left, iw, &t, &g);
    render_now_playing(f, pad_left, iw, pl, ui, &t, &g);
    render_blank_row(f, pad_left, iw, &t, &g);
    render_ring(f, pad_left, iw, pl, ui, &t, &g);
    render_divider(f, pad_left, iw, &t, &g);
    render_queue(f, pad_left, w, iw, qrows, pl, ui, &t, &g);
    render_blank_row(f, pad_left, iw, &t, &g);
    render_status_row(f, pad_left, iw, pl, ui, &t, &g);
    render_divider(f, pad_left, iw, &t, &g);
    render_keybar(f, pad_left, iw, ui, &t, &g);
    render_border_bot(f, pad_left, w, &t, &g);

    frame_puts(f, "\x1b[J\x1b[?2026l");
}
