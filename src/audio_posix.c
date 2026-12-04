#define _POSIX_C_SOURCE 200809L
#include "audio.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef enum {
    BACKEND_UNINIT = 0,
    BACKEND_NONE,
    BACKEND_AFPLAY,
    BACKEND_FFPLAY,
    BACKEND_MPV,
    BACKEND_PAPLAY,
    BACKEND_APLAY
} PosixBackend;

static PosixBackend g_backend = BACKEND_UNINIT;
static pid_t g_child_pid = -1;
static int g_paused = 0;
static int g_atexit_registered = 0;
static char g_last_error[128] = "";

static int command_in_path(const char *cmd) {
    if (cmd == NULL || cmd[0] == '\0') {
        return 0;
    }
    if (strchr(cmd, '/') != NULL) {
        return access(cmd, X_OK) == 0;
    }
    const char *path_env = getenv("PATH");
    if (path_env == NULL) {
        return 0;
    }
    char buf[1024];
    const char *p = path_env;
    while (*p != '\0') {
        const char *colon = strchr(p, ':');
        size_t dir_len = (colon != NULL) ? (size_t)(colon - p) : strlen(p);
        if (dir_len > 0 && dir_len + 1 + strlen(cmd) + 1 < sizeof(buf)) {
            memcpy(buf, p, dir_len);
            buf[dir_len] = '/';
            snprintf(buf + dir_len + 1, sizeof(buf) - dir_len - 1, "%s", cmd);
            if (access(buf, X_OK) == 0) {
                return 1;
            }
        }
        if (colon == NULL) {
            break;
        }
        p = colon + 1;
    }
    return 0;
}

static PosixBackend detect_backend(void) {
    if (g_backend != BACKEND_UNINIT) {
        return g_backend;
    }
#ifdef __APPLE__
    if (access("/usr/bin/afplay", X_OK) == 0 || command_in_path("afplay")) {
        g_backend = BACKEND_AFPLAY;
        return g_backend;
    }
#endif
    if (command_in_path("ffplay")) {
        g_backend = BACKEND_FFPLAY;
    } else if (command_in_path("mpv")) {
        g_backend = BACKEND_MPV;
    } else if (command_in_path("paplay")) {
        g_backend = BACKEND_PAPLAY;
    } else if (command_in_path("aplay")) {
        g_backend = BACKEND_APLAY;
    } else {
        g_backend = BACKEND_NONE;
    }
    return g_backend;
}

void audio_init(void) {
    detect_backend();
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
    if (access(file_path, R_OK) != 0) {
        snprintf(g_last_error, sizeof(g_last_error), "audio file not found");
        return -1;
    }

    PosixBackend backend = detect_backend();
    if (backend == BACKEND_NONE) {
        snprintf(g_last_error, sizeof(g_last_error), "no audio player backend found");
        return -1;
    }

    int use_seek = (offset_ms >= 500L);
    PosixBackend chosen = backend;
    if (use_seek && chosen != BACKEND_FFPLAY && chosen != BACKEND_MPV) {
        if (command_in_path("ffplay")) {
            chosen = BACKEND_FFPLAY;
        } else if (command_in_path("mpv")) {
            chosen = BACKEND_MPV;
        } else {
            use_seek = 0;
        }
    }

    char ss_buf[32] = "0";
    if (use_seek) {
        snprintf(ss_buf, sizeof(ss_buf), "%.2f", (double)offset_ms / 1000.0);
    }

    audio_stop();

    pid_t pid = fork();
    if (pid < 0) {
        snprintf(g_last_error, sizeof(g_last_error), "failed to start audio process");
        return -1;
    }

    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > STDERR_FILENO) {
                close(devnull);
            }
        }

        switch (chosen) {
            case BACKEND_AFPLAY:
                if (access("/usr/bin/afplay", X_OK) == 0) {
                    execl("/usr/bin/afplay", "afplay", file_path, (char *)NULL);
                }
                execlp("afplay", "afplay", file_path, (char *)NULL);
                break;
            case BACKEND_FFPLAY:
                if (use_seek) {
                    execlp("ffplay", "ffplay", "-ss", ss_buf, "-nodisp", "-autoexit",
                           "-loglevel", "quiet", file_path, (char *)NULL);
                } else {
                    execlp("ffplay", "ffplay", "-nodisp", "-autoexit", "-loglevel", "quiet",
                           file_path, (char *)NULL);
                }
                break;
            case BACKEND_MPV:
                if (use_seek) {
                    char start_arg[48];
                    snprintf(start_arg, sizeof(start_arg), "--start=%s", ss_buf);
                    execlp("mpv", "mpv", start_arg, "--no-video", "--really-quiet",
                           file_path, (char *)NULL);
                } else {
                    execlp("mpv", "mpv", "--no-video", "--really-quiet", file_path, (char *)NULL);
                }
                break;
            case BACKEND_PAPLAY:
                execlp("paplay", "paplay", file_path, (char *)NULL);
                break;
            case BACKEND_APLAY:
                execlp("aplay", "aplay", "-q", file_path, (char *)NULL);
                break;
            default:
                break;
        }
        _exit(127);
    }

    g_child_pid = pid;
    g_paused = 0;
    g_last_error[0] = '\0';
    return 0;
}

/* ffplay or mpv can start mid-track, so a paused track can be restarted at elapsed_ms. */
static int seek_backend_available(void) {
    static int cached = -1;
    if (cached < 0) {
        cached = (command_in_path("ffplay") || command_in_path("mpv")) ? 1 : 0;
    }
    return cached;
}

void audio_pause(void) {
    if (g_child_pid <= 0 || g_paused) {
        return;
    }
    if (seek_backend_available()) {
        /* Stop the child so the audio device closes immediately with no lingering sound.
           Resume restarts at elapsed_ms via audio_play_at(). */
        audio_stop();
        return;
    }
    /* afplay / paplay / aplay cannot seek: restarting would replay from 0:00 while the
       UI clock continues, so suspend the process instead and SIGCONT it on resume. */
    if (kill(g_child_pid, SIGSTOP) == 0) {
        g_paused = 1;
    }
}

void audio_resume(void) {
    if (g_child_pid > 0 && g_paused) {
        if (kill(g_child_pid, SIGCONT) == 0) {
            g_paused = 0;
        }
    }
}

void audio_stop(void) {
    if (g_child_pid <= 0) {
        g_paused = 0;
        return;
    }

    pid_t pid = g_child_pid;
    if (g_paused) {
        kill(pid, SIGCONT);
        g_paused = 0;
    }
    kill(pid, SIGTERM);

    int status = 0;
    for (int i = 0; i < 10; ++i) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid || (r < 0 && errno == ECHILD)) {
            g_child_pid = -1;
            return;
        }
        struct timespec ts = {0, 5000000L}; /* 5ms */
        nanosleep(&ts, NULL);
    }

    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    g_child_pid = -1;
}

int audio_poll_finished(void) {
    if (g_child_pid <= 0) {
        return 0;
    }
    int status = 0;
    pid_t r = waitpid(g_child_pid, &status, WNOHANG);
    if (r == g_child_pid) {
        g_child_pid = -1;
        g_paused = 0;
        if (WIFEXITED(status) && WEXITSTATUS(status) == 127) {
            snprintf(g_last_error, sizeof(g_last_error), "audio player command failed");
            return 0;
        }
        return 1;
    }
    if (r < 0 && errno == ECHILD) {
        g_child_pid = -1;
        g_paused = 0;
    }
    return 0;
}

int audio_is_active(void) {
    return (g_child_pid > 0) ? 1 : 0;
}

int audio_is_paused(void) {
    return (g_child_pid > 0 && g_paused) ? 1 : 0;
}

const char *audio_backend_name(void) {
    switch (detect_backend()) {
        case BACKEND_AFPLAY: return "afplay";
        case BACKEND_FFPLAY: return "ffplay";
        case BACKEND_MPV:    return "mpv";
        case BACKEND_PAPLAY: return "paplay";
        case BACKEND_APLAY:  return "aplay";
        default:             return "none";
    }
}

const char *audio_last_error(void) {
    return g_last_error;
}

int audio_os_mkdir(const char *dir) {
    if (dir == NULL || dir[0] == '\0') {
        return -1;
    }
    struct stat st;
    if (stat(dir, &st) == 0) {
        return S_ISDIR(st.st_mode) ? 0 : -1;
    }
    if (mkdir(dir, 0755) == 0 || errno == EEXIST) {
        return 0;
    }
    return -1;
}

int audio_os_probe_duration(const char *file_path) {
    if (file_path == NULL || file_path[0] == '\0' || access(file_path, R_OK) != 0) {
        return -1;
    }

    int use_afinfo = 0;
    int use_ffprobe = 0;
#ifdef __APPLE__
    if (access("/usr/bin/afinfo", X_OK) == 0 || command_in_path("afinfo")) {
        use_afinfo = 1;
    }
#endif
    if (!use_afinfo && command_in_path("ffprobe")) {
        use_ffprobe = 1;
    }
    if (!use_afinfo && !use_ffprobe) {
        return -1;
    }

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }

    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > STDERR_FILENO) close(devnull);
        }
        if (use_afinfo) {
            if (access("/usr/bin/afinfo", X_OK) == 0) {
                execl("/usr/bin/afinfo", "afinfo", file_path, (char *)NULL);
            }
            execlp("afinfo", "afinfo", file_path, (char *)NULL);
        } else {
            execlp("ffprobe", "ffprobe", "-v", "error",
                   "-show_entries", "format=duration",
                   "-of", "default=noprint_wrappers=1:nokey=1",
                   file_path, (char *)NULL);
        }
        _exit(127);
    }

    close(pipefd[1]);
    char out[1024];
    size_t total = 0;
    while (total + 1 < sizeof(out)) {
        ssize_t n = read(pipefd[0], out + total, sizeof(out) - 1 - total);
        if (n <= 0) {
            break;
        }
        total += (size_t)n;
    }
    out[total] = '\0';
    close(pipefd[0]);

    int st = 0;
    waitpid(pid, &st, 0);

    double secs = -1.0;
    if (use_afinfo) {
        const char *tag = strstr(out, "estimated duration:");
        if (tag != NULL) {
            tag += strlen("estimated duration:");
            secs = strtod(tag, NULL);
        }
    } else {
        secs = strtod(out, NULL);
    }

    if (secs <= 0.0) {
        return -1;
    }
    int rounded = (int)(secs + 0.5);
    return (rounded > 0) ? rounded : 1;
}

static int has_audio_extension(const char *name) {
    static const char *exts[] = {".wav", ".mp3", ".m4a", ".aac", ".flac", ".ogg", ".aiff", ".aif"};
    const char *dot = strrchr(name, '.');
    if (dot == NULL) {
        return 0;
    }
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); ++i) {
        const char *a = dot;
        const char *b = exts[i];
        int match = 1;
        while (*a != '\0' && *b != '\0') {
            if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
                match = 0;
                break;
            }
            ++a;
            ++b;
        }
        if (match && *a == '\0' && *b == '\0') {
            return 1;
        }
    }
    return 0;
}

static int cmp_str_ptr(const void *a, const void *b) {
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    return strcmp(sa, sb);
}

int audio_load_directory(MusicPlaylist *pl, const char *dir) {
    if (pl == NULL || dir == NULL || dir[0] == '\0') {
        return 0;
    }
    DIR *dp = opendir(dir);
    if (dp == NULL) {
        return -1;
    }

    char *paths[256];
    int npaths = 0;

    struct dirent *ent;
    while ((ent = readdir(dp)) != NULL && npaths < 256) {
        if (ent->d_name[0] == '.') {
            continue;
        }
        if (!has_audio_extension(ent->d_name)) {
            continue;
        }
        size_t need = strlen(dir) + 1 + strlen(ent->d_name) + 1;
        if (need >= MAX_PATH_LEN) {
            continue;
        }
        char *full = (char *)malloc(need);
        if (full == NULL) {
            continue;
        }
        /* need was sized exactly above, so join dir + '/' + name directly. */
        size_t dlen = strlen(dir);
        size_t nlen = strlen(ent->d_name);
        memcpy(full, dir, dlen);
        if (dlen > 0 && dir[dlen - 1] != '/') {
            full[dlen++] = '/';
        }
        memcpy(full + dlen, ent->d_name, nlen + 1);
        struct stat st;
        if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) {
            paths[npaths++] = full;
        } else {
            free(full);
        }
    }
    closedir(dp);

    if (npaths > 1) {
        qsort(paths, (size_t)npaths, sizeof(paths[0]), cmp_str_ptr);
    }

    int added = 0;
    for (int i = 0; i < npaths; ++i) {
        if (!playlist_is_full(pl) && audio_add_file(pl, paths[i]) == OP_OK) {
            ++added;
        }
        free(paths[i]);
    }
    return added;
}
