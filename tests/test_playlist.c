#include "playlist.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void assert_order(const MusicPlaylist *pl, const char *expected_titles[], int expected_count) {
    assert(playlist_verify_integrity(pl));
    assert(pl->count == expected_count);
    if (expected_count == 0) {
        assert(pl->head == NULL);
        assert(pl->current == NULL);
        return;
    }

    SongNode *iter = pl->head;
    for (int i = 0; i < expected_count; ++i) {
        assert(strcmp(iter->title, expected_titles[i]) == 0);
        iter = iter->next;
    }
    assert(iter == pl->head);

    /* Verify backward links too */
    iter = pl->head->prev;
    for (int i = expected_count - 1; i >= 0; --i) {
        assert(strcmp(iter->title, expected_titles[i]) == 0);
        iter = iter->prev;
    }
    assert(iter == pl->head->prev);
}

static void test_empty_edge_cases(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    assert(playlist_is_empty(&pl));
    assert(playlist_verify_integrity(&pl));
    assert(playlist_play_pause(&pl) == OP_EMPTY_PLAYLIST);
    assert(playlist_stop(&pl) == OP_EMPTY_PLAYLIST);
    assert(playlist_next_song(&pl) == OP_EMPTY_PLAYLIST);
    assert(playlist_prev_song(&pl) == OP_EMPTY_PLAYLIST);
    assert(playlist_delete_current(&pl) == OP_EMPTY_PLAYLIST);
    assert(playlist_delete_by_title(&pl, "Song") == OP_EMPTY_PLAYLIST);
    assert(playlist_delete_by_position(&pl, 1) == OP_EMPTY_PLAYLIST);
    assert(playlist_play_by_title(&pl, "Song") == OP_EMPTY_PLAYLIST);
    assert(playlist_play_by_position(&pl, 1) == OP_EMPTY_PLAYLIST);
    assert(playlist_move_song(&pl, 1, 1) == OP_EMPTY_PLAYLIST);
    assert(playlist_reverse(&pl) == OP_EMPTY_PLAYLIST);
    assert(playlist_shuffle(&pl) == OP_EMPTY_PLAYLIST);
    assert(playlist_find_by_title(&pl, "Song") == NULL);
    assert(playlist_get_current_position(&pl) == 0);
    assert(playlist_get_total_duration_sec(&pl) == 0);
    assert(playlist_cycle_repeat_mode(NULL) == REPEAT_ALL);

    playlist_destroy(&pl);
}

static void test_validation_duplicate_and_full(void) {
    MusicPlaylist pl;
    playlist_init(&pl, 3);

    /* Invalid inputs */
    assert(playlist_add_at_end(&pl, "", "Artist", 120) == OP_INVALID_INPUT);
    assert(playlist_add_at_end(&pl, "   ", "Artist", 120) == OP_INVALID_INPUT);
    assert(playlist_add_at_end(&pl, "Title", "", 120) == OP_INVALID_INPUT);
    assert(playlist_add_at_end(&pl, "Title", "Artist", 0) == OP_INVALID_INPUT);
    assert(playlist_add_at_end(&pl, "Title", "Artist", -5) == OP_INVALID_INPUT);
    assert(playlist_add_at_position(&pl, "Title", "Artist", 100, 0) == OP_INVALID_INPUT);
    assert(playlist_add_at_position(&pl, "Title", "Artist", 100, 2) == OP_INVALID_INPUT);
    assert(playlist_is_empty(&pl));

    /* Valid additions */
    assert(playlist_add_at_end(&pl, "Song A", "Artist 1", 180) == OP_OK);
    /* Duplicate check (case-insensitive + trimmed) */
    assert(playlist_add_at_end(&pl, "  song a ", "artist 1", 200) == OP_DUPLICATE_SONG);
    /* Same title by different artist is allowed */
    assert(playlist_add_at_end(&pl, "Song A", "Artist 2", 190) == OP_OK);
    assert(playlist_add_at_beginning(&pl, "Song B", "Artist 3", 210) == OP_OK);

    /* Full check */
    assert(playlist_is_full(&pl));
    assert(playlist_add_at_end(&pl, "Song C", "Artist 4", 150) == OP_FULL_PLAYLIST);
    assert(playlist_add_at_beginning(&pl, "Song C", "Artist 4", 150) == OP_FULL_PLAYLIST);
    assert(playlist_add_after_current(&pl, "Song C", "Artist 4", 150) == OP_FULL_PLAYLIST);
    assert(playlist_add_at_position(&pl, "Song C", "Artist 4", 150, 2) == OP_FULL_PLAYLIST);
    assert(playlist_verify_integrity(&pl));

    playlist_destroy(&pl);
}

static void test_single_node_circular_invariants(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    assert(playlist_add_at_end(&pl, "Solo", "Artist", 240) == OP_OK);
    assert(playlist_verify_integrity(&pl));
    assert(pl.head->next == pl.head);
    assert(pl.head->prev == pl.head);
    assert(pl.current == pl.head);

    assert(playlist_next_song(&pl) == OP_OK);
    assert(pl.current == pl.head);
    assert(playlist_prev_song(&pl) == OP_OK);
    assert(pl.current == pl.head);

    assert(playlist_delete_current(&pl) == OP_OK);
    assert(playlist_is_empty(&pl));
    assert(playlist_verify_integrity(&pl));

    playlist_destroy(&pl);
}

static void test_insertions_and_deletions(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    assert(playlist_add_at_end(&pl, "B", "A", 100) == OP_OK);         /* [B], curr=B */
    assert(playlist_add_at_beginning(&pl, "A", "A", 100) == OP_OK);   /* [A, B], curr=B */
    assert(playlist_add_after_current(&pl, "D", "A", 100) == OP_OK);  /* [A, B, D], curr=B */
    assert(playlist_add_at_position(&pl, "C", "A", 100, 3) == OP_OK); /* [A, B, C, D] */

    const char *expected1[] = {"A", "B", "C", "D"};
    assert_order(&pl, expected1, 4);

    /* Not found & invalid delete */
    assert(playlist_delete_by_title(&pl, "Z") == OP_NOT_FOUND);
    assert(playlist_delete_by_title(&pl, "") == OP_INVALID_INPUT);
    assert(playlist_delete_by_position(&pl, 0) == OP_INVALID_INPUT);
    assert(playlist_delete_by_position(&pl, 5) == OP_INVALID_INPUT);

    /* Delete head ("A") */
    assert(playlist_delete_by_title(&pl, "a") == OP_OK);
    const char *expected2[] = {"B", "C", "D"};
    assert_order(&pl, expected2, 3);

    /* Current is "B"; delete_current should advance current to "C" */
    assert(strcmp(pl.current->title, "B") == 0);
    assert(playlist_delete_current(&pl) == OP_OK);
    assert(strcmp(pl.current->title, "C") == 0);
    const char *expected3[] = {"C", "D"};
    assert_order(&pl, expected3, 2);

    /* Delete tail by position */
    assert(playlist_delete_by_position(&pl, 2) == OP_OK);
    const char *expected4[] = {"C"};
    assert_order(&pl, expected4, 1);

    playlist_destroy(&pl);
}

static void test_navigation_and_repeat_modes(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    assert(playlist_add_at_end(&pl, "T1", "A", 60) == OP_OK);
    assert(playlist_add_at_end(&pl, "T2", "A", 60) == OP_OK);
    assert(playlist_add_at_end(&pl, "T3", "A", 60) == OP_OK);

    /* Default: REPEAT_ALL */
    assert(pl.repeat_mode == REPEAT_ALL);
    assert(strcmp(pl.current->title, "T1") == 0);

    /* Backward wrap: T1 -> T3 */
    assert(playlist_prev_song(&pl) == OP_OK);
    assert(strcmp(pl.current->title, "T3") == 0);
    assert(pl.playback_state == STATE_PLAYING);

    /* Forward wrap: T3 -> T1 */
    assert(playlist_next_song(&pl) == OP_OK);
    assert(strcmp(pl.current->title, "T1") == 0);

    /* Play/Pause/Stop */
    assert(playlist_play_pause(&pl) == OP_OK);
    assert(pl.playback_state == STATE_PAUSED);
    assert(playlist_play_pause(&pl) == OP_OK);
    assert(pl.playback_state == STATE_PLAYING);
    assert(playlist_stop(&pl) == OP_OK);
    assert(pl.playback_state == STATE_STOPPED);

    /* REPEAT_ONE */
    assert(playlist_cycle_repeat_mode(&pl) == REPEAT_ONE);
    assert(playlist_next_song(&pl) == OP_OK);
    assert(strcmp(pl.current->title, "T1") == 0);
    assert(playlist_prev_song(&pl) == OP_OK);
    assert(strcmp(pl.current->title, "T1") == 0);

    /* NO_REPEAT */
    assert(playlist_cycle_repeat_mode(&pl) == NO_REPEAT);
    assert(playlist_prev_song(&pl) == OP_AT_BOUNDARY);
    assert(strcmp(pl.current->title, "T1") == 0);
    assert(playlist_next_song(&pl) == OP_OK);
    assert(strcmp(pl.current->title, "T2") == 0);
    assert(playlist_next_song(&pl) == OP_OK);
    assert(strcmp(pl.current->title, "T3") == 0);
    assert(playlist_next_song(&pl) == OP_AT_BOUNDARY);
    assert(pl.playback_state == STATE_STOPPED);

    /* Play by title & position */
    assert(playlist_play_by_title(&pl, "missing") == OP_NOT_FOUND);
    assert(playlist_play_by_title(&pl, "t2") == OP_OK);
    assert(strcmp(pl.current->title, "T2") == 0);
    assert(playlist_play_by_position(&pl, 3) == OP_OK);
    assert(strcmp(pl.current->title, "T3") == 0);
    assert(playlist_play_by_position(&pl, 9) == OP_INVALID_INPUT);

    playlist_destroy(&pl);
}

static void test_move_reverse_and_shuffle(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    assert(playlist_add_at_end(&pl, "1", "A", 100) == OP_OK);
    assert(playlist_add_at_end(&pl, "2", "A", 100) == OP_OK);
    assert(playlist_add_at_end(&pl, "3", "A", 100) == OP_OK);
    assert(playlist_add_at_end(&pl, "4", "A", 100) == OP_OK);

    /* Move head to tail: [1, 2, 3, 4] -> [2, 3, 4, 1] */
    assert(playlist_move_song(&pl, 1, 4) == OP_OK);
    const char *moved1[] = {"2", "3", "4", "1"};
    assert_order(&pl, moved1, 4);

    /* Move tail to head: [2, 3, 4, 1] -> [1, 2, 3, 4] */
    assert(playlist_move_song(&pl, 4, 1) == OP_OK);
    const char *moved2[] = {"1", "2", "3", "4"};
    assert_order(&pl, moved2, 4);

    /* Move middle: [1, 2, 3, 4] -> [1, 3, 2, 4] */
    assert(playlist_move_song(&pl, 2, 3) == OP_OK);
    const char *moved3[] = {"1", "3", "2", "4"};
    assert_order(&pl, moved3, 4);

    /* Reverse: [1, 3, 2, 4] -> [4, 2, 3, 1] */
    assert(playlist_reverse(&pl) == OP_OK);
    const char *reversed[] = {"4", "2", "3", "1"};
    assert_order(&pl, reversed, 4);
    assert(strcmp(pl.current->title, "1") == 0);

    /* Shuffle preserves circular doubly linked invariants and count */
    srand(42);
    assert(playlist_shuffle(&pl) == OP_OK);
    assert(playlist_verify_integrity(&pl));
    assert(pl.count == 4);
    assert(playlist_get_total_duration_sec(&pl) == 400);

    /* Clear resets everything cleanly */
    playlist_clear(&pl);
    assert(playlist_is_empty(&pl));
    assert(playlist_verify_integrity(&pl));

    playlist_destroy(&pl);
}

static void test_same_title_different_artists(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    assert(playlist_add_at_end(&pl, "Hello", "Adele", 295) == OP_OK);
    assert(playlist_add_at_end(&pl, "Hello", "Lionel Richie", 250) == OP_OK);
    assert(playlist_add_at_end(&pl, "Other", "Someone", 180) == OP_OK);

    /* Find by title & artist */
    SongNode *second = playlist_find_by_title_and_artist(&pl, "  hello ", "lionel richie");
    assert(second != NULL);
    assert(strcmp(second->artist, "Lionel Richie") == 0);
    assert(playlist_find_position_by_title_and_artist(&pl, "Hello", "Adele") == 1);
    assert(playlist_find_position_by_title_and_artist(&pl, "Hello", "Lionel Richie") == 2);
    assert(playlist_find_by_title_and_artist(&pl, "Hello", "Unknown") == NULL);
    assert(playlist_find_by_title_and_artist(&pl, "Hello", "") == NULL);

    /* Play second same-title song by title & artist */
    assert(playlist_play_by_title_and_artist(&pl, "Hello", "") == OP_INVALID_INPUT);
    assert(playlist_play_by_title_and_artist(&pl, "Hello", "Unknown") == OP_NOT_FOUND);
    assert(playlist_play_by_title_and_artist(&pl, "Hello", "Lionel Richie") == OP_OK);
    assert(pl.current == second);
    assert(pl.playback_state == STATE_PLAYING);

    /* Delete second same-title song by title & artist without affecting the first */
    assert(playlist_delete_by_title_and_artist(&pl, "Hello", "") == OP_INVALID_INPUT);
    assert(playlist_delete_by_title_and_artist(&pl, "Hello", "Unknown") == OP_NOT_FOUND);
    assert(playlist_delete_by_title_and_artist(&pl, "Hello", "Lionel Richie") == OP_OK);
    assert(pl.count == 2);
    assert(playlist_find_by_title_and_artist(&pl, "Hello", "Lionel Richie") == NULL);
    assert(playlist_find_by_title_and_artist(&pl, "Hello", "Adele") != NULL);
    assert(playlist_verify_integrity(&pl));

    playlist_destroy(&pl);
}

static void test_song_file_paths(void) {
    MusicPlaylist pl;
    playlist_init(&pl, DEFAULT_MAX_CAPACITY);

    assert(playlist_add_at_end_with_file(&pl, "End Track", "Artist", 120, "  /tmp/end.wav  ") == OP_OK);
    assert(playlist_add_at_beginning_with_file(&pl, "Start Track", "Artist", 100, "/tmp/start.wav") == OP_OK);
    assert(playlist_add_after_current_with_file(&pl, "Next Track", "Artist", 110, "/tmp/next.wav") == OP_OK);
    assert(playlist_add_at_position_with_file(&pl, "Mid Track", "Artist", 90, "/tmp/mid.wav", 2) == OP_OK);

    SongNode *s = playlist_find_by_title(&pl, "Start Track");
    assert(s != NULL && strcmp(s->file_path, "/tmp/start.wav") == 0);
    SongNode *e = playlist_find_by_title(&pl, "End Track");
    assert(e != NULL && strcmp(e->file_path, "/tmp/end.wav") == 0);
    SongNode *n = playlist_find_by_title(&pl, "Next Track");
    assert(n != NULL && strcmp(n->file_path, "/tmp/next.wav") == 0);
    SongNode *m = playlist_find_by_title(&pl, "Mid Track");
    assert(m != NULL && strcmp(m->file_path, "/tmp/mid.wav") == 0);

    assert(playlist_set_song_file(m, NULL) == OP_OK);
    assert(m->file_path[0] == '\0');
    assert(playlist_set_song_file(NULL, "x.wav") == OP_INVALID_INPUT);
    assert(playlist_verify_integrity(&pl));

    playlist_destroy(&pl);
}

int main(void) {
    test_empty_edge_cases();
    test_validation_duplicate_and_full();
    test_single_node_circular_invariants();
    test_insertions_and_deletions();
    test_navigation_and_repeat_modes();
    test_move_reverse_and_shuffle();
    test_same_title_different_artists();
    test_song_file_paths();

    printf("All Circular Doubly Linked List MusicPlayer (C) tests passed!\n");
    return 0;
}
