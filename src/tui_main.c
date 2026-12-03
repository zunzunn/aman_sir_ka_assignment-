#include "frame.h"
#include "playlist.h"
#include "term.h"
#include "theme.h"
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void print_usage(const char *prog) {
    printf("Usage: %s [options]\n", prog);
    printf("  --theme dark|light   Select color palette (default: dark)\n");
    printf("  --ascii              Use ASCII-only glyphs instead of Unicode\n");
    printf("  --no-color           Disable ANSI colors\n");
    printf("  --sample             Preload 6 sample songs\n");
    printf("  --help               Show this help and exit\n");
}

int main(int argc, char **argv) {
    ThemeMode theme = THEME_DARK;
    int ascii = !term_is_utf8();
    int no_color = (getenv("NO_COLOR") != NULL);
    int load_sample = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--ascii") == 0) {
            ascii = 1;
        } else if (strcmp(argv[i], "--no-color") == 0) {
            no_color = 1;
        } else if (strcmp(argv[i], "--sample") == 0) {
            load_sample = 1;
        } else if (strcmp(argv[i], "--theme") == 0 && i + 1 < argc) {
            ++i;
            if (strcmp(argv[i], "light") == 0) {
                theme = THEME_LIGHT;
            } else if (strcmp(argv[i], "dark") == 0) {
                theme = THEME_DARK;
            } else {
                fprintf(stderr, "Unknown theme: %s (expected dark or light)\n", argv[i]);
                return 1;
            }
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    srand((unsigned int)time(NULL));

    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    if (term_init() != 0) {
        fprintf(stderr, "Failed to initialize terminal raw mode.\n");
        playlist_destroy(&pl);
        return 1;
    }

    unsigned long long now = term_now_ms();
    UiState ui;
    ui_init(&ui, theme, ascii, no_color, now);
    term_size(&ui.cols, &ui.rows);

    if (load_sample) {
        ui_load_samples(&pl, &ui, now);
    }

    Frame frame;
    frame_init(&frame);

    while (!ui.quit) {
        now = term_now_ms();
        ui_tick(&pl, &ui, now);

        int new_cols = 0, new_rows = 0;
        term_size(&new_cols, &new_rows);
        if (new_cols != ui.cols || new_rows != ui.rows) {
            ui.cols = new_cols;
            ui.rows = new_rows;
            ui_ensure_scroll(&pl, &ui);
            static const char clr[] = "\x1b[2J";
            term_write(clr, sizeof(clr) - 1);
            ui.dirty = 1;
        }

        if (ui.dirty) {
            frame_reset(&frame);
            ui_render(&pl, &ui, &frame);
            term_write(frame.data, frame.len);
            ui.dirty = 0;
        }

        Key key = term_read_key(100);
        if (key.kind == KEY_RESIZE) {
            ui.dirty = 1;
        } else if (key.kind != KEY_NONE) {
            ui_handle_key(&pl, &ui, key, term_now_ms());
        }
    }

    frame_free(&frame);
    term_restore();
    playlist_destroy(&pl);
    return 0;
}
