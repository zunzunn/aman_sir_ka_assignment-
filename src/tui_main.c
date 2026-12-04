#include "audio.h"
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
    printf("Usage: %s [options] [audio_file ...]\n", prog);
    printf("  --theme dark|light   Select color palette (default: dark)\n");
    printf("  --ascii              Use ASCII-only glyphs instead of Unicode\n");
    printf("  --no-color           Disable ANSI colors\n");
    printf("  --sample             Preload 6 synthesized sample songs\n");
    printf("  --dir <folder>       Load audio files (.wav/.mp3/.m4a/...) from folder\n");
    printf("  --help               Show this help and exit\n");
}

static void sync_audio_with_ui(AudioSync *sync, const MusicPlaylist *pl, UiState *ui, unsigned long long now_ms) {
    char err_buf[128];
    if (audio_sync_update(sync, pl, ui->track_generation, ui->elapsed_ms, err_buf, sizeof(err_buf)) != 0 &&
        err_buf[0] != '\0') {
        char msg[sizeof(err_buf) + 32];
        snprintf(msg, sizeof(msg), "audio: %s (timer only)", err_buf);
        ui_set_msg(ui, msg, 1, now_ms);
    }
}

int main(int argc, char **argv) {
    ThemeMode theme = THEME_DARK;
    int ascii = !term_is_utf8();
    int no_color = (getenv("NO_COLOR") != NULL);
    int load_sample = 0;
    const char *load_dirs[16];
    int n_dirs = 0;
    const char *load_files[64];
    int n_files = 0;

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
        } else if (strcmp(argv[i], "--dir") == 0 && i + 1 < argc) {
            ++i;
            if (n_dirs < 16) {
                load_dirs[n_dirs++] = argv[i];
            }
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
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        } else if (n_files < 64) {
            load_files[n_files++] = argv[i];
        }
    }

    srand((unsigned int)time(NULL));

    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);
    audio_init();

    if (term_init() != 0) {
        fprintf(stderr, "Failed to initialize terminal raw mode.\n");
        audio_shutdown();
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

    int loaded_files = 0;
    for (int i = 0; i < n_dirs; ++i) {
        int n = audio_load_directory(&pl, load_dirs[i]);
        if (n > 0) {
            loaded_files += n;
        } else if (n < 0) {
            ui_set_msg(&ui, "could not open directory", 1, now);
        }
    }
    for (int i = 0; i < n_files; ++i) {
        if (audio_add_file(&pl, load_files[i]) == OP_OK) {
            ++loaded_files;
        }
    }
    if (loaded_files > 0) {
        char msg[96];
        snprintf(msg, sizeof(msg), "loaded %d audio track(s) (%s)", loaded_files, audio_backend_name());
        ui_set_msg(&ui, msg, 0, now);
    }

    AudioSync audio_sync;
    audio_sync_init(&audio_sync);

    Frame frame;
    frame_init(&frame);

    while (!ui.quit && !term_signal_exit()) {
        now = term_now_ms();

        if (pl.playback_state == STATE_PLAYING && pl.current != NULL &&
            pl.current->file_path[0] != '\0' && audio_poll_finished()) {
            ui_notify_audio_finished(&pl, &ui, now);
        }

        ui_tick(&pl, &ui, now);
        sync_audio_with_ui(&audio_sync, &pl, &ui, now);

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
            unsigned long long key_now = term_now_ms();
            ui_handle_key(&pl, &ui, key, key_now);
            sync_audio_with_ui(&audio_sync, &pl, &ui, key_now);
        }
    }

    audio_shutdown();
    frame_free(&frame);
    term_restore();
    playlist_destroy(&pl);
    return 0;
}
