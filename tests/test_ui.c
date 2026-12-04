#include "audio.h"
#include "frame.h"
#include "playlist.h"
#include "term.h"
#include "theme.h"
#include "ui.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void strip_ansi(const char *src, char *dst, size_t dst_size) {
    size_t i = 0;
    size_t o = 0;
    while (src[i] != '\0' && o + 1 < dst_size) {
        if (src[i] == '\x1b') {
            ++i;
            if (src[i] == '[') {
                ++i;
                while (src[i] != '\0' && !(src[i] >= '@' && src[i] <= '~')) {
                    ++i;
                }
                if (src[i] != '\0') {
                    ++i;
                }
            }
            continue;
        }
        dst[o++] = src[i++];
    }
    dst[o] = '\0';
}

static void test_utf8_trunc(void) {
    char out[64];

    /* ASCII exact fit and overflow */
    utf8_trunc("hello", 5, "...", out, sizeof(out));
    assert(strcmp(out, "hello") == 0);

    utf8_trunc("hello world", 8, "...", out, sizeof(out));
    assert(strcmp(out, "hello...") == 0);
    assert(utf8_display_width(out) == 8);

    /* Multibyte width 1 ('é' = U+00E9) */
    utf8_trunc("caf\xc3\xa9!", 5, "\xe2\x80\xa6", out, sizeof(out));
    assert(strcmp(out, "caf\xc3\xa9!") == 0);

    utf8_trunc("caf\xc3\xa9!!", 5, "\xe2\x80\xa6", out, sizeof(out));
    assert(strcmp(out, "caf\xc3\xa9\xe2\x80\xa6") == 0);
    assert(utf8_display_width(out) == 5);

    /* Multibyte width 2 ('日' = U+65E5) */
    utf8_trunc("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", 5, "\xe2\x80\xa6", out, sizeof(out));
    /* Fits 2 wide chars (4 cols) + ellipsis (1 col) = 5 cols */
    assert(strcmp(out, "\xe6\x97\xa5\xe6\x9c\xac\xe2\x80\xa6") == 0);
    assert(utf8_display_width(out) == 5);

    /* Width 0 and 1 */
    utf8_trunc("abcdef", 0, "\xe2\x80\xa6", out, sizeof(out));
    assert(strcmp(out, "") == 0);

    utf8_trunc("abcdef", 1, "\xe2\x80\xa6", out, sizeof(out));
    assert(strcmp(out, "\xe2\x80\xa6") == 0);
    assert(utf8_display_width(out) == 1);
}

static void test_duration_format_and_parse(void) {
    char buf[32];
    playlist_format_duration(200, buf, sizeof(buf));
    assert(strcmp(buf, "03:20") == 0);

    assert(ui_parse_duration("3:20") == 200);
    assert(ui_parse_duration("200") == 200);
    assert(ui_parse_duration(" 03:20 ") == 200);
    assert(ui_parse_duration("0") == -1);
    assert(ui_parse_duration("-5") == -1);
    assert(ui_parse_duration("abc") == -1);
    assert(ui_parse_duration("1:99") == -1);
    assert(ui_parse_duration("") == -1);
    assert(ui_parse_duration("   ") == -1);
}

static void test_key_decoder(void) {
    size_t consumed = 0;

    const unsigned char up[] = {0x1B, '[', 'A'};
    Key k = term_decode_bytes(up, sizeof(up), &consumed);
    assert(k.kind == KEY_UP && consumed == 3);

    const unsigned char esc[] = {0x1B};
    k = term_decode_bytes(esc, sizeof(esc), &consumed);
    assert(k.kind == KEY_ESC && consumed == 1);

    const unsigned char bs[] = {0x7F};
    k = term_decode_bytes(bs, sizeof(bs), &consumed);
    assert(k.kind == KEY_BACKSPACE && consumed == 1);

    const unsigned char e_acute[] = {0xC3, 0xA9};
    k = term_decode_bytes(e_acute, sizeof(e_acute), &consumed);
    assert(k.kind == KEY_CHAR && k.ch == 0x00E9U && consumed == 2);
}

static void test_layout_and_ring_and_render_smoke(void) {
    UiState ui;
    ui_init(&ui, THEME_DARK, 1, 1, 1000);

    int w = 0, iw = 0, qrows = 0, small = 0;
    ui_compute_layout(60, 20, &ui, &w, &iw, &qrows, &small);
    assert(!small && w == 58 && iw == 54 && qrows >= 1);

    ui_compute_layout(80, 24, &ui, &w, &iw, &qrows, &small);
    assert(!small && w == 76 && iw == 72);

    ui_compute_layout(200, 50, &ui, &w, &iw, &qrows, &small);
    assert(!small && w == 76 && iw == 72);

    ui_compute_layout(59, 20, &ui, &w, &iw, &qrows, &small);
    assert(small == 1);
    ui_compute_layout(60, 19, &ui, &w, &iw, &qrows, &small);
    assert(small == 1);

    /* Render smoke test at 80x24 with 6 songs */
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);
    ui_load_samples(&pl, &ui, 1000);
    playlist_play_pause(&pl);
    ui.cols = 80;
    ui.rows = 24;
    ui.elapsed_ms = 8000; /* 00:08 */
    ui_compute_layout(ui.cols, ui.rows, &ui, &w, &iw, &qrows, &small);

    Frame f;
    frame_init(&f);
    ui_render(&pl, &ui, &f);
    assert(f.len > 0);

    char *plain = (char *)malloc(f.len + 1);
    assert(plain != NULL);
    strip_ansi(f.data, plain, f.len + 1);

    /* Verify now-playing title appears and every boxed row has width w */
    assert(strstr(plain, "Blinding Lights") != NULL);
    assert(strstr(plain, "00:08") != NULL);

    int box_rows = 0;
    char *line = plain;
    while (line != NULL && *line != '\0') {
        char *nl = strchr(line, '\n');
        if (nl != NULL) *nl = '\0';
        /* Trimmed left padding: boxed rows start with '+' in ASCII mode */
        const char *p = line;
        while (*p == ' ') ++p;
        if (*p == '+' || *p == '|') {
            assert((int)strlen(p) == w);
            ++box_rows;
        }
        line = (nl != NULL) ? (nl + 1) : NULL;
    }
    assert(box_rows == 23); /* 24 total rows - 1 top blank row */

    free(plain);

    /* 50 songs: ring windowing & render never overflows width */
    playlist_clear(&pl);
    for (int i = 1; i <= 50; ++i) {
        char title[32];
        snprintf(title, sizeof(title), "Track %d", i);
        assert(playlist_add_at_end(&pl, title, "Artist", 180) == OP_OK);
    }
    playlist_play_by_position(&pl, 25);
    frame_reset(&f);
    ui_render(&pl, &ui, &f);
    plain = (char *)malloc(f.len + 1);
    assert(plain != NULL);
    strip_ansi(f.data, plain, f.len + 1);
    line = plain;
    while (line != NULL && *line != '\0') {
        char *nl = strchr(line, '\n');
        if (nl != NULL) *nl = '\0';
        const char *p = line;
        while (*p == ' ') ++p;
        if (*p == '+' || *p == '|') {
            assert((int)strlen(p) == w);
        }
        line = (nl != NULL) ? (nl + 1) : NULL;
    }
    free(plain);
    frame_free(&f);
    playlist_destroy(&pl);
}

static void test_clock_logic(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);
    assert(playlist_add_at_end(&pl, "A", "Artist", 10) == OP_OK);
    assert(playlist_add_at_end(&pl, "B", "Artist", 10) == OP_OK);

    UiState ui;
    ui_init(&ui, THEME_DARK, 1, 1, 0);

    /* Play track A for 4s */
    playlist_play_pause(&pl);
    ui_advance_clock(&pl, &ui, 4000, 4000);
    assert(ui.elapsed_ms == 4000);
    assert(ui.last_song_id == pl.current->id);

    /* Pause keeps elapsed */
    playlist_play_pause(&pl);
    ui_advance_clock(&pl, &ui, 3000, 7000);
    assert(ui.elapsed_ms == 4000);

    /* Stop resets elapsed */
    playlist_stop(&pl);
    ui_advance_clock(&pl, &ui, 1000, 8000);
    assert(ui.elapsed_ms == 0);

    /* Change of song id resets elapsed */
    playlist_play_pause(&pl);
    ui_advance_clock(&pl, &ui, 3000, 11000);
    assert(ui.elapsed_ms == 3000);
    playlist_next_song(&pl);
    ui_advance_clock(&pl, &ui, 0, 11000);
    assert(ui.elapsed_ms == 0);
    assert(strcmp(pl.current->title, "B") == 0);

    /* End of song under REPEAT_ALL wraps B -> A */
    ui_advance_clock(&pl, &ui, 10000, 21000);
    assert(strcmp(pl.current->title, "A") == 0);
    assert(pl.playback_state == STATE_PLAYING);
    assert(ui.elapsed_ms == 0);

    /* End of song under REPEAT_ONE stays on A */
    playlist_cycle_repeat_mode(&pl);
    assert(pl.repeat_mode == REPEAT_ONE);
    unsigned int gen_before = ui.track_generation;
    ui_advance_clock(&pl, &ui, 10000, 31000);
    assert(strcmp(pl.current->title, "A") == 0);
    assert(pl.playback_state == STATE_PLAYING);
    assert(ui.track_generation == gen_before + 1U);

    /* End of song under NO_REPEAT at tail stops and sets message */
    playlist_cycle_repeat_mode(&pl);
    assert(pl.repeat_mode == NO_REPEAT);
    playlist_next_song(&pl); /* moves to B (tail) */
    ui_advance_clock(&pl, &ui, 0, 31000);
    ui_advance_clock(&pl, &ui, 10000, 41000);
    assert(pl.playback_state == STATE_STOPPED);
    assert(strcmp(ui.msg, "end of queue") == 0);

    playlist_destroy(&pl);
}

static void send_text(MusicPlaylist *pl, UiState *ui, const char *s, unsigned long long now) {
    for (size_t i = 0; s[i] != '\0'; ++i) {
        ui_handle_key(pl, ui, (Key){KEY_CHAR, (unsigned int)(unsigned char)s[i]}, now);
    }
}

static void test_audio_helpers_and_add_file_wizard(void) {
    assert(audio_ensure_sample_wavs("samples") == AUDIO_SAMPLE_COUNT);
    assert(audio_probe_duration("samples/01_blinding_lights.wav") == 16);
    assert(audio_probe_duration("samples/02_bohemian_rhapsody.wav") == 20);
    assert(audio_probe_duration("nonexistent_track_xyz.wav") == -1);

    /* Load directory into playlist */
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);
    int loaded = audio_load_directory(&pl, "samples");
    assert(loaded == AUDIO_SAMPLE_COUNT);
    assert(pl.count == AUDIO_SAMPLE_COUNT);
    assert(pl.head != NULL && pl.head->file_path[0] != '\0');
    assert(pl.head->duration_sec == 16);

    /* Add song wizard with quoted file path & auto-detected duration */
    playlist_clear(&pl);
    UiState ui;
    ui_init(&ui, THEME_DARK, 1, 1, 1000);
    ui.cols = 80;
    ui.rows = 24;

    ui_handle_key(&pl, &ui, (Key){KEY_CHAR, 'a'}, 1000);
    assert(ui.mode == MODE_PROMPT && ui.prompt_kind == PROMPT_ADD_TITLE);
    send_text(&pl, &ui, "Test Track", 1000);
    ui_handle_key(&pl, &ui, (Key){KEY_ENTER, 0}, 1000);

    assert(ui.prompt_kind == PROMPT_ADD_ARTIST);
    send_text(&pl, &ui, "Test Artist", 1000);
    ui_handle_key(&pl, &ui, (Key){KEY_ENTER, 0}, 1000);

    assert(ui.prompt_kind == PROMPT_ADD_FILE);
    send_text(&pl, &ui, "\"samples/01_blinding_lights.wav\"", 1000);
    ui_handle_key(&pl, &ui, (Key){KEY_ENTER, 0}, 1000);

    assert(ui.prompt_kind == PROMPT_ADD_DURATION);
    assert(ui.add_duration_sec == 16);
    /* Blank Enter accepts auto-detected duration */
    ui_handle_key(&pl, &ui, (Key){KEY_ENTER, 0}, 1000);

    assert(ui.prompt_kind == PROMPT_ADD_WHERE);
    ui_handle_key(&pl, &ui, (Key){KEY_CHAR, 'e'}, 1000);

    assert(ui.mode == MODE_NORMAL);
    assert(pl.count == 1);
    assert(strcmp(pl.head->title, "Test Track") == 0);
    assert(strcmp(pl.head->file_path, "samples/01_blinding_lights.wav") == 0);
    assert(pl.head->duration_sec == 16);

    /* Natural audio completion triggers track advance */
    playlist_play_pause(&pl);
    unsigned int g = ui.track_generation;
    ui_notify_audio_finished(&pl, &ui, 17000);
    assert(ui.track_generation == g + 1U);
    assert(pl.playback_state == STATE_PLAYING);

    playlist_destroy(&pl);
}

int main(void) {
    test_utf8_trunc();
    test_duration_format_and_parse();
    test_key_decoder();
    test_layout_and_ring_and_render_smoke();
    test_clock_logic();
    test_audio_helpers_and_add_file_wizard();

    printf("All ring TUI unit tests passed!\n");
    return 0;
}
