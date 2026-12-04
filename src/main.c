#include "audio.h"
#include "playlist.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static bool read_line(const char *prompt, char *buf, size_t buf_size) {
    printf("%s", prompt);
    fflush(stdout);

    if (fgets(buf, (int)buf_size, stdin) == NULL) {
        buf[0] = '\0';
        return false;
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        /* Flush remaining characters if line exceeded buffer */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }
    return true;
}

static bool read_int(const char *prompt, int *out_value) {
    char line[64];
    if (!read_line(prompt, line, sizeof(line))) {
        return false;
    }

    char *p = line;
    while (*p != '\0' && isspace((unsigned char)*p)) {
        ++p;
    }
    if (*p == '\0') {
        return false;
    }

    errno = 0;
    char *endptr = NULL;
    long val = strtol(p, &endptr, 10);
    if (errno == ERANGE || endptr == p || val < INT_MIN || val > INT_MAX) {
        return false;
    }
    while (*endptr != '\0' && isspace((unsigned char)*endptr)) {
        ++endptr;
    }
    if (*endptr != '\0') {
        return false;
    }

    *out_value = (int)val;
    return true;
}

static void print_player_banner(const MusicPlaylist *pl) {
    char dur_buf[32];
    char total_buf[32];

    printf("\n====================================================================\n");
    printf("          CIRCULAR DOUBLY LINKED LIST MUSIC PLAYER (C11)            \n");
    printf("====================================================================\n");

    if (playlist_is_empty(pl)) {
        printf(" Status  : [EMPTY] No songs in queue\n");
        printf(" Repeat  : %s\n", playlist_repeat_mode_str(pl->repeat_mode));
        printf(" Queue   : 0 / %d songs | Total: 00:00\n", pl->max_capacity);
    } else {
        SongNode *curr = pl->current;
        int pos = playlist_get_current_position(pl);
        playlist_format_duration(curr->duration_sec, dur_buf, sizeof(dur_buf));
        playlist_format_duration(playlist_get_total_duration_sec(pl), total_buf, sizeof(total_buf));

        printf(" State   : [%s]  |  Track %d of %d  |  Repeat: %s\n",
               playlist_state_str(pl->playback_state),
               pos,
               pl->count,
               playlist_repeat_mode_str(pl->repeat_mode));
        printf(" Playing : \"%s\" - %s (%s) [%s]\n",
               curr->title, curr->artist, dur_buf,
               (curr->file_path[0] != '\0') ? audio_backend_name() : "timer only");
        printf(" Links   : Prev <- [\"%s\"]  |  Next -> [\"%s\"]\n",
               curr->prev->title, curr->next->title);
        printf(" Queue   : %d / %d songs | Total Duration: %s\n",
               pl->count, pl->max_capacity, total_buf);
    }
    printf("--------------------------------------------------------------------\n");
}

static void print_menu(void) {
    printf("  [Playback Controls]\n");
    printf("   1. Play / Pause Current Song\n");
    printf("   2. Stop Playback\n");
    printf("   3. Next Song (current = current->next)\n");
    printf("   4. Previous Song (current = current->prev)\n");
    printf("   5. Cycle Repeat Mode (Repeat All / Repeat One / No Repeat)\n");
    printf("\n  [Playlist Management]\n");
    printf("   6. Add Song (End / Beginning / After Current / At Position)\n");
    printf("   7. Delete Song (Current / By Title / By Position)\n");
    printf("   8. Search & Play Song (By Title or Position)\n");
    printf("   9. Move / Reorder Song\n");
    printf("  10. Reverse Playlist (Swap next & prev pointers)\n");
    printf("  11. Shuffle Playlist\n");
    printf("  12. Display Playlist (Forward & Reverse Traversal)\n");
    printf("  13. Clear Playlist\n");
    printf("  14. Load Sample Playlist (6 songs)\n");
    printf("   0. Exit\n");
    printf("--------------------------------------------------------------------\n");
}

static void display_playlist_details(const MusicPlaylist *pl, bool reverse_order) {
    if (playlist_is_empty(pl)) {
        printf("\n[!] Playlist is empty.\n");
        return;
    }

    SongNode *head = pl->head;
    SongNode *curr = pl->current;
    int count = pl->count;
    char dur_buf[32];

    printf("\n--- Playlist (%s) ---\n",
           reverse_order ? "REVERSE: Tail -> Head" : "FORWARD: Head -> Tail");
    printf("%-5s%-26s%-22s%-9s%s\n", "Pos", "Title", "Artist", "Length", "Marker");
    printf("--------------------------------------------------------------------\n");

    if (!reverse_order) {
        SongNode *iter = head;
        for (int i = 1; i <= count; ++i) {
            char marker[64] = "";
            if (iter == head && iter == curr) {
                snprintf(marker, sizeof(marker), "HEAD, NOW PLAYING");
            } else if (iter == head) {
                snprintf(marker, sizeof(marker), "HEAD");
            } else if (iter == curr) {
                snprintf(marker, sizeof(marker), "NOW PLAYING");
            }
            if (iter == head->prev) {
                if (marker[0] == '\0') {
                    snprintf(marker, sizeof(marker), "TAIL");
                } else {
                    strncat(marker, " / TAIL", sizeof(marker) - strlen(marker) - 1);
                }
            }

            playlist_format_duration(iter->duration_sec, dur_buf, sizeof(dur_buf));
            printf("%-5d%-26.24s%-22.20s%-9s%s\n",
                   i, iter->title, iter->artist, dur_buf, marker);
            iter = iter->next;
        }
        printf("--------------------------------------------------------------------\n");
        printf("Circular Link: TAIL (\"%s\")->next == HEAD (\"%s\")\n",
               head->prev->title, head->title);
    } else {
        SongNode *tail = head->prev;
        SongNode *iter = tail;
        for (int i = count; i >= 1; --i) {
            const char *marker = (iter == curr) ? "NOW PLAYING" : "";
            playlist_format_duration(iter->duration_sec, dur_buf, sizeof(dur_buf));
            printf("%-5d%-26.24s%-22.20s%-9s%s\n",
                   i, iter->title, iter->artist, dur_buf, marker);
            iter = iter->prev;
        }
        printf("--------------------------------------------------------------------\n");
        printf("Circular Link: HEAD (\"%s\")->prev == TAIL (\"%s\")\n",
               head->title, tail->title);
    }
}

static void handle_add_song(MusicPlaylist *pl) {
    if (playlist_is_full(pl)) {
        printf("\n[!] %s\n", playlist_status_msg(OP_FULL_PLAYLIST));
        return;
    }

    printf("\nWhere would you like to insert the song?\n");
    printf("  1. At End\n");
    printf("  2. At Beginning\n");
    printf("  3. After Current Song\n");
    printf("  4. At Specific Position (1 to %d)\n", pl->count + 1);

    int sub_choice = 0;
    if (!read_int("Enter choice: ", &sub_choice) || sub_choice < 1 || sub_choice > 4) {
        printf("\n[!] Invalid insertion option.\n");
        return;
    }

    char title[MAX_TITLE_LEN];
    char artist[MAX_ARTIST_LEN];
    char file_path[MAX_PATH_LEN];
    if (!read_line("Song Title : ", title, sizeof(title)) ||
        !read_line("Artist     : ", artist, sizeof(artist))) {
        printf("\n[!] Failed to read input.\n");
        return;
    }

    file_path[0] = '\0';
    if (!read_line("Audio File (optional, Enter to skip): ", file_path, sizeof(file_path))) {
        file_path[0] = '\0';
    }
    /* Trim surrounding quotes if dragged into terminal */
    size_t flen = strlen(file_path);
    while (flen > 0 && isspace((unsigned char)file_path[flen - 1])) {
        file_path[--flen] = '\0';
    }
    char *fp_start = file_path;
    while (*fp_start != '\0' && isspace((unsigned char)*fp_start)) {
        ++fp_start;
    }
    flen = strlen(fp_start);
    if (flen >= 2 && ((fp_start[0] == '"' && fp_start[flen - 1] == '"') ||
                      (fp_start[0] == '\'' && fp_start[flen - 1] == '\''))) {
        fp_start[flen - 1] = '\0';
        ++fp_start;
    }

    int probed_sec = (fp_start[0] != '\0') ? audio_probe_duration(fp_start) : -1;
    int duration_sec = 0;
    if (probed_sec > 0) {
        char dur_line[64];
        char prompt[96];
        snprintf(prompt, sizeof(prompt), "Duration (seconds, Enter for detected %ds): ", probed_sec);
        if (!read_line(prompt, dur_line, sizeof(dur_line))) {
            printf("\n[!] Failed to read duration.\n");
            return;
        }
        char *p = dur_line;
        while (*p != '\0' && isspace((unsigned char)*p)) ++p;
        if (*p == '\0') {
            duration_sec = probed_sec;
        } else {
            char *endp = NULL;
            long v = strtol(p, &endp, 10);
            while (endp && *endp != '\0' && isspace((unsigned char)*endp)) ++endp;
            if (endp == p || *endp != '\0' || v <= 0 || v > INT_MAX) {
                printf("\n[!] Invalid numeric duration.\n");
                return;
            }
            duration_sec = (int)v;
        }
    } else if (!read_int("Duration (seconds, > 0): ", &duration_sec)) {
        printf("\n[!] Invalid numeric duration.\n");
        return;
    }

    OpStatus status = OP_INVALID_INPUT;
    if (sub_choice == 1) {
        status = playlist_add_at_end_with_file(pl, title, artist, duration_sec, fp_start);
    } else if (sub_choice == 2) {
        status = playlist_add_at_beginning_with_file(pl, title, artist, duration_sec, fp_start);
    } else if (sub_choice == 3) {
        status = playlist_add_after_current_with_file(pl, title, artist, duration_sec, fp_start);
    } else {
        char pos_prompt[64];
        snprintf(pos_prompt, sizeof(pos_prompt), "Position (1 to %d): ", pl->count + 1);
        int pos = 0;
        if (!read_int(pos_prompt, &pos)) {
            printf("\n[!] Invalid numeric position.\n");
            return;
        }
        status = playlist_add_at_position_with_file(pl, title, artist, duration_sec, fp_start, pos);
    }

    printf("\n%s %s\n", (status == OP_OK ? "[+]" : "[!]"), playlist_status_msg(status));
}

static void handle_delete_song(MusicPlaylist *pl) {
    if (playlist_is_empty(pl)) {
        printf("\n[!] %s\n", playlist_status_msg(OP_EMPTY_PLAYLIST));
        return;
    }

    printf("\nHow would you like to delete?\n");
    printf("  1. Delete Current Song\n");
    printf("  2. Delete by Song Title\n");
    printf("  3. Delete by Position (1 to %d)\n", pl->count);
    printf("  4. Delete by Song Title & Artist\n");

    int sub_choice = 0;
    if (!read_int("Enter choice: ", &sub_choice) || sub_choice < 1 || sub_choice > 4) {
        printf("\n[!] Invalid deletion option.\n");
        return;
    }

    OpStatus status = OP_INVALID_INPUT;
    if (sub_choice == 1) {
        status = playlist_delete_current(pl);
    } else if (sub_choice == 2) {
        char title[MAX_TITLE_LEN];
        if (!read_line("Enter exact Song Title to delete: ", title, sizeof(title))) {
            printf("\n[!] Failed to read title.\n");
            return;
        }
        status = playlist_delete_by_title(pl, title);
    } else if (sub_choice == 3) {
        char pos_prompt[64];
        snprintf(pos_prompt, sizeof(pos_prompt), "Enter Position (1 to %d): ", pl->count);
        int pos = 0;
        if (!read_int(pos_prompt, &pos)) {
            printf("\n[!] Invalid numeric position.\n");
            return;
        }
        status = playlist_delete_by_position(pl, pos);
    } else {
        char title[MAX_TITLE_LEN];
        char artist[MAX_ARTIST_LEN];
        if (!read_line("Enter Song Title : ", title, sizeof(title)) ||
            !read_line("Enter Artist     : ", artist, sizeof(artist))) {
            printf("\n[!] Failed to read input.\n");
            return;
        }
        status = playlist_delete_by_title_and_artist(pl, title, artist);
    }

    printf("\n%s %s\n", (status == OP_OK ? "[+]" : "[!]"), playlist_status_msg(status));
}

static bool handle_search_and_play(MusicPlaylist *pl) {
    if (playlist_is_empty(pl)) {
        printf("\n[!] %s\n", playlist_status_msg(OP_EMPTY_PLAYLIST));
        return false;
    }

    printf("\nSearch & Play by:\n");
    printf("  1. Song Title\n");
    printf("  2. Position (1 to %d)\n", pl->count);
    printf("  3. Song Title & Artist\n");

    int sub_choice = 0;
    if (!read_int("Enter choice: ", &sub_choice) || sub_choice < 1 || sub_choice > 3) {
        printf("\n[!] Invalid search option.\n");
        return false;
    }

    OpStatus status = OP_INVALID_INPUT;
    if (sub_choice == 1) {
        char title[MAX_TITLE_LEN];
        if (!read_line("Enter Song Title: ", title, sizeof(title))) {
            printf("\n[!] Failed to read title.\n");
            return false;
        }
        status = playlist_play_by_title(pl, title);
    } else if (sub_choice == 2) {
        char pos_prompt[64];
        snprintf(pos_prompt, sizeof(pos_prompt), "Enter Position (1 to %d): ", pl->count);
        int pos = 0;
        if (!read_int(pos_prompt, &pos)) {
            printf("\n[!] Invalid numeric position.\n");
            return false;
        }
        status = playlist_play_by_position(pl, pos);
    } else {
        char title[MAX_TITLE_LEN];
        char artist[MAX_ARTIST_LEN];
        if (!read_line("Enter Song Title : ", title, sizeof(title)) ||
            !read_line("Enter Artist     : ", artist, sizeof(artist))) {
            printf("\n[!] Failed to read input.\n");
            return false;
        }
        status = playlist_play_by_title_and_artist(pl, title, artist);
    }

    printf("\n%s %s\n", (status == OP_OK ? "[+]" : "[!]"), playlist_status_msg(status));
    return (status == OP_OK);
}

static void handle_move_song(MusicPlaylist *pl) {
    if (playlist_is_empty(pl)) {
        printf("\n[!] %s\n", playlist_status_msg(OP_EMPTY_PLAYLIST));
        return;
    }

    char from_prompt[64];
    char to_prompt[64];
    snprintf(from_prompt, sizeof(from_prompt), "Move FROM position (1 to %d): ", pl->count);
    snprintf(to_prompt, sizeof(to_prompt), "Move TO position   (1 to %d): ", pl->count);

    int from_pos = 0;
    int to_pos = 0;
    if (!read_int(from_prompt, &from_pos) || !read_int(to_prompt, &to_pos)) {
        printf("\n[!] Invalid numeric position.\n");
        return;
    }

    OpStatus status = playlist_move_song(pl, from_pos, to_pos);
    printf("\n%s %s\n", (status == OP_OK ? "[+]" : "[!]"), playlist_status_msg(status));
}

static void load_sample_playlist(MusicPlaylist *pl) {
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
        printf("\n[+] Loaded %d sample song(s) with audio into the playlist.\n", added);
    } else {
        printf("\n[!] No sample songs added (playlist may already contain them or be full).\n");
    }
}

int main(void) {
    srand((unsigned int)time(NULL));

    MusicPlaylist playlist;
    playlist_init(&playlist, DEFAULT_MAX_CAPACITY);
    audio_init();

    AudioSync audio_sync;
    audio_sync_init(&audio_sync);
    unsigned int track_generation = 0;

    int choice = -1;
    while (true) {
        if (playlist.playback_state == STATE_PLAYING && playlist.current != NULL &&
            playlist.current->file_path[0] != '\0' && audio_poll_finished()) {
            OpStatus adv = playlist_next_song(&playlist);
            if (adv == OP_AT_BOUNDARY) {
                playlist_stop(&playlist);
                printf("\n[*] End of queue reached.\n");
            } else if (adv == OP_OK) {
                track_generation += 1U;
            }
            char err_buf[128];
            audio_sync_update(&audio_sync, &playlist, track_generation, 0, err_buf, sizeof(err_buf));
        }

        print_player_banner(&playlist);
        print_menu();

        if (!read_int("Select an option (0-14): ", &choice)) {
            if (feof(stdin)) {
                printf("\nInput stream closed. Cleaning up Circular Doubly Linked List nodes... Goodbye!\n");
                break;
            }
            printf("\n[!] Invalid input. Please enter a number between 0 and 14.\n");
            continue;
        }

        if (choice == 0) {
            printf("\nCleaning up Circular Doubly Linked List nodes... Goodbye!\n");
            break;
        }

        switch (choice) {
            case 1: {
                OpStatus st = playlist_play_pause(&playlist);
                printf("\n%s %s\n", (st == OP_OK ? "[+]" : "[!]"), playlist_status_msg(st));
                break;
            }
            case 2: {
                OpStatus st = playlist_stop(&playlist);
                printf("\n%s %s\n", (st == OP_OK ? "[+]" : "[!]"), playlist_status_msg(st));
                break;
            }
            case 3: {
                OpStatus st = playlist_next_song(&playlist);
                if (st == OP_OK) {
                    track_generation += 1U;
                    printf("\n[+] Moved to next song.\n");
                } else {
                    printf("\n[!] %s\n", playlist_status_msg(st));
                }
                break;
            }
            case 4: {
                OpStatus st = playlist_prev_song(&playlist);
                if (st == OP_OK) {
                    track_generation += 1U;
                    printf("\n[+] Moved to previous song.\n");
                } else {
                    printf("\n[!] %s\n", playlist_status_msg(st));
                }
                break;
            }
            case 5: {
                RepeatMode mode = playlist_cycle_repeat_mode(&playlist);
                printf("\n[+] Repeat mode changed to: %s\n", playlist_repeat_mode_str(mode));
                break;
            }
            case 6:
                handle_add_song(&playlist);
                break;
            case 7:
                handle_delete_song(&playlist);
                break;
            case 8:
                if (handle_search_and_play(&playlist)) {
                    track_generation += 1U;
                }
                break;
            case 9:
                handle_move_song(&playlist);
                break;
            case 10: {
                OpStatus st = playlist_reverse(&playlist);
                if (st == OP_OK) {
                    printf("\n[+] Playlist reversed.\n");
                } else {
                    printf("\n[!] %s\n", playlist_status_msg(st));
                }
                break;
            }
            case 11: {
                OpStatus st = playlist_shuffle(&playlist);
                if (st == OP_OK) {
                    printf("\n[+] Playlist shuffled.\n");
                } else {
                    printf("\n[!] %s\n", playlist_status_msg(st));
                }
                break;
            }
            case 12: {
                int dir = 1;
                if (!playlist_is_empty(&playlist)) {
                    if (!read_int("Display order (1 = Forward, 2 = Reverse): ", &dir) ||
                        (dir != 1 && dir != 2)) {
                        printf("\n[!] Invalid order choice; showing Forward.\n");
                        dir = 1;
                    }
                }
                display_playlist_details(&playlist, dir == 2);
                break;
            }
            case 13:
                playlist_clear(&playlist);
                printf("\n[+] Playlist cleared.\n");
                break;
            case 14:
                load_sample_playlist(&playlist);
                break;
            default:
                printf("\n[!] Unknown option. Please choose between 0 and 14.\n");
                break;
        }

        char err_buf[128];
        if (audio_sync_update(&audio_sync, &playlist, track_generation, 0, err_buf, sizeof(err_buf)) != 0 &&
            err_buf[0] != '\0') {
            printf("[!] Audio warning: %s (falling back to timer-only)\n", err_buf);
        }
    }

    audio_shutdown();
    playlist_destroy(&playlist);
    return 0;
}
