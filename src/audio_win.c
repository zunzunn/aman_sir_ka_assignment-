#define WIN32_LEAN_AND_MEAN
#include "audio.h"

#include <ctype.h>
#include <direct.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static int g_active = 0;
static int g_paused = 0;
static int g_atexit_registered = 0;
static char g_last_error[128] = "";

void audio_init(void) {
    if (!g_atexit_registered) {
        atexit(audio_shutdown);
        g_atexit_registered = 1;
    }
}

void audio_shutdown(void) {
    audio_stop();
}

int audio_play(const char *file_path) {
    return audio_play_at(file_path, 0);
}

int audio_play_at(const char *file_path, long offset_ms) {
    if (file_path == NULL || file_path[0] == '\0') {
        snprintf(g_last_error, sizeof(g_last_error), "no audio file path");
        return -1;
    }
    DWORD attrs = GetFileAttributesA(file_path);
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        snprintf(g_last_error, sizeof(g_last_error), "audio file not found");
        return -1;
    }

    audio_stop();

    char cmd[MAX_PATH_LEN + 64];
    snprintf(cmd, sizeof(cmd), "open \"%s\" alias ring_track", file_path);
    if (mciSendStringA(cmd, NULL, 0, NULL) != 0) {
        snprintf(g_last_error, sizeof(g_last_error), "mci open failed");
        return -1;
    }
    if (offset_ms > 0) {
        mciSendStringA("set ring_track time format milliseconds", NULL, 0, NULL);
        snprintf(cmd, sizeof(cmd), "play ring_track from %ld", offset_ms);
    } else {
        snprintf(cmd, sizeof(cmd), "play ring_track");
    }
    if (mciSendStringA(cmd, NULL, 0, NULL) != 0) {
        mciSendStringA("close ring_track", NULL, 0, NULL);
        snprintf(g_last_error, sizeof(g_last_error), "mci play failed");
        return -1;
    }

    g_active = 1;
    g_paused = 0;
    g_last_error[0] = '\0';
    return 0;
}

void audio_pause(void) {
    if (g_active && !g_paused) {
        if (mciSendStringA("pause ring_track", NULL, 0, NULL) == 0) {
            g_paused = 1;
        }
    }
}

void audio_resume(void) {
    if (g_active && g_paused) {
        if (mciSendStringA("resume ring_track", NULL, 0, NULL) == 0) {
            g_paused = 0;
        }
    }
}

void audio_stop(void) {
    if (g_active) {
        mciSendStringA("stop ring_track", NULL, 0, NULL);
        mciSendStringA("close ring_track", NULL, 0, NULL);
        g_active = 0;
        g_paused = 0;
    }
}

int audio_poll_finished(void) {
    if (!g_active || g_paused) {
        return 0;
    }
    char mode[64] = "";
    if (mciSendStringA("status ring_track mode", mode, (UINT)sizeof(mode), NULL) != 0) {
        audio_stop();
        return 0;
    }
    if (strcmp(mode, "stopped") == 0) {
        audio_stop();
        return 1;
    }
    return 0;
}

int audio_is_active(void) {
    return g_active;
}

int audio_is_paused(void) {
    return (g_active && g_paused) ? 1 : 0;
}

const char *audio_backend_name(void) {
    return "winmm";
}

const char *audio_last_error(void) {
    return g_last_error;
}

int audio_os_mkdir(const char *dir) {
    if (dir == NULL || dir[0] == '\0') {
        return -1;
    }
    if (_mkdir(dir) == 0) {
        return 0;
    }
    DWORD attrs = GetFileAttributesA(dir);
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        return 0;
    }
    return -1;
}

int audio_os_probe_duration(const char *file_path) {
    if (file_path == NULL || file_path[0] == '\0') {
        return -1;
    }
    char cmd[MAX_PATH_LEN + 64];
    char len_buf[64] = "";
    snprintf(cmd, sizeof(cmd), "open \"%s\" alias ring_probe", file_path);
    if (mciSendStringA(cmd, NULL, 0, NULL) != 0) {
        return -1;
    }
    mciSendStringA("set ring_probe time format milliseconds", NULL, 0, NULL);
    MCIERROR err = mciSendStringA("status ring_probe length", len_buf, (UINT)sizeof(len_buf), NULL);
    mciSendStringA("close ring_probe", NULL, 0, NULL);
    if (err != 0) {
        return -1;
    }
    long ms = strtol(len_buf, NULL, 10);
    if (ms <= 0) {
        return -1;
    }
    int secs = (int)((ms + 500L) / 1000L);
    return (secs > 0) ? secs : 1;
}

static int has_audio_extension(const char *name) {
    static const char *exts[] = {".wav", ".mp3", ".m4a", ".aac", ".flac", ".ogg", ".aiff", ".aif"};
    const char *dot = strrchr(name, '.');
    if (dot == NULL) {
        return 0;
    }
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); ++i) {
        if (_stricmp(dot, exts[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

int audio_load_directory(MusicPlaylist *pl, const char *dir) {
    if (pl == NULL || dir == NULL || dir[0] == '\0') {
        return 0;
    }
    char pattern[MAX_PATH_LEN];
    snprintf(pattern, sizeof(pattern), "%s\\*", dir);

    WIN32_FIND_DATAA ffd;
    HANDLE h = FindFirstFileA(pattern, &ffd);
    if (h == INVALID_HANDLE_VALUE) {
        return -1;
    }

    int added = 0;
    do {
        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        if (!has_audio_extension(ffd.cFileName)) {
            continue;
        }
        char full[MAX_PATH_LEN];
        snprintf(full, sizeof(full), "%s\\%s", dir, ffd.cFileName);
        if (!playlist_is_full(pl) && audio_add_file(pl, full) == OP_OK) {
            ++added;
        }
    } while (FindNextFileA(h, &ffd) != 0);

    FindClose(h);
    return added;
}
