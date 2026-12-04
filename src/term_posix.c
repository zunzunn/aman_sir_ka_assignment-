#define _POSIX_C_SOURCE 200809L
#include "term.h"

#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static struct termios g_orig_termios;
static int g_initialized = 0;
static volatile sig_atomic_t g_signal_exit = 0;

static void posix_signal_handler(int sig) {
    (void)sig;
    g_signal_exit = 1;
}

int term_signal_exit(void) {
    return g_signal_exit ? 1 : 0;
}

void term_write(const char *s, size_t n) {
    if (s == NULL || n == 0) {
        return;
    }
    size_t offset = 0;
    while (offset < n) {
        ssize_t w = write(STDOUT_FILENO, s + offset, n - offset);
        if (w < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        offset += (size_t)w;
    }
}

int term_init(void) {
    if (g_initialized) {
        return 0;
    }
    if (tcgetattr(STDIN_FILENO, &g_orig_termios) != 0) {
        return -1;
    }

    struct termios raw = g_orig_termios;
    raw.c_iflag &= (tcflag_t)~(IXON | ICRNL);
    raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
        return -1;
    }

    g_initialized = 1;
    atexit(term_restore);

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = posix_signal_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    static const char init_seq[] = "\x1b[?1049h\x1b[?25l\x1b[2J";
    term_write(init_seq, sizeof(init_seq) - 1);
    return 0;
}

void term_restore(void) {
    if (!g_initialized) {
        return;
    }
    g_initialized = 0;

    static const char restore_seq[] = "\x1b[0m\x1b[?25h\x1b[?1049l";
    term_write(restore_seq, sizeof(restore_seq) - 1);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_termios);
}

void term_size(int *cols, int *rows) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        if (cols) {
            *cols = (int)ws.ws_col;
        }
        if (rows) {
            *rows = (int)ws.ws_row;
        }
        return;
    }
    if (cols) {
        *cols = 80;
    }
    if (rows) {
        *rows = 24;
    }
}

static int wait_fd_read(int fd, int timeout_ms) {
    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(fd, &rfds);
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    int r = select(fd + 1, &rfds, NULL, NULL, (timeout_ms < 0) ? NULL : &tv);
    return (r > 0);
}

Key term_read_key(int timeout_ms) {
    Key none = {KEY_NONE, 0};
    if (g_signal_exit) {
        return none;
    }
    if (!wait_fd_read(STDIN_FILENO, timeout_ms)) {
        return none;
    }

    unsigned char buf[16];
    ssize_t n = read(STDIN_FILENO, buf, 1);
    if (n <= 0) {
        return none;
    }

    size_t total = (size_t)n;
    if (buf[0] == 0x1B) {
        /* Wait briefly for escape sequence bytes */
        while (total < sizeof(buf) && wait_fd_read(STDIN_FILENO, 25)) {
            ssize_t more = read(STDIN_FILENO, buf + total, sizeof(buf) - total);
            if (more <= 0) {
                break;
            }
            total += (size_t)more;
            if (total >= 3 && buf[1] == '[' && ((buf[total - 1] >= '@' && buf[total - 1] <= '~'))) {
                break;
            }
        }
    } else if ((buf[0] & 0x80U) != 0) {
        /* Wait briefly for remaining UTF-8 bytes */
        size_t expected = 1;
        if ((buf[0] & 0xE0U) == 0xC0U) {
            expected = 2;
        } else if ((buf[0] & 0xF0U) == 0xE0U) {
            expected = 3;
        } else if ((buf[0] & 0xF8U) == 0xF0U) {
            expected = 4;
        }
        while (total < expected && wait_fd_read(STDIN_FILENO, 10)) {
            ssize_t more = read(STDIN_FILENO, buf + total, expected - total);
            if (more <= 0) {
                break;
            }
            total += (size_t)more;
        }
    }

    size_t consumed = 0;
    return term_decode_bytes(buf, total, &consumed);
}

unsigned long long term_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000ULL + (unsigned long long)(ts.tv_nsec / 1000000L);
}

static int str_contains_ci(const char *hay, const char *needle) {
    if (hay == NULL || needle == NULL) {
        return 0;
    }
    size_t nlen = strlen(needle);
    for (; *hay != '\0'; ++hay) {
        size_t i = 0;
        while (i < nlen && hay[i] != '\0' &&
               tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) {
            ++i;
        }
        if (i == nlen) {
            return 1;
        }
    }
    return 0;
}

int term_is_utf8(void) {
    const char *vars[] = {getenv("LC_ALL"), getenv("LC_CTYPE"), getenv("LANG")};
    for (int i = 0; i < 3; ++i) {
        if (vars[i] != NULL && vars[i][0] != '\0') {
            return str_contains_ci(vars[i], "UTF-8") || str_contains_ci(vars[i], "UTF8");
        }
    }
    return 0;
}

int term_supports_truecolor(void) {
    const char *ct = getenv("COLORTERM");
    if (ct != NULL && (strcmp(ct, "truecolor") == 0 || strcmp(ct, "24bit") == 0)) {
        return 1;
    }
    return 0;
}
