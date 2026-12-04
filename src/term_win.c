#define WIN32_LEAN_AND_MEAN
#include "term.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

static HANDLE g_hin = INVALID_HANDLE_VALUE;
static HANDLE g_hout = INVALID_HANDLE_VALUE;
static DWORD g_orig_in_mode = 0;
static DWORD g_orig_out_mode = 0;
static UINT g_orig_out_cp = 0;
static UINT g_orig_in_cp = 0;
static int g_initialized = 0;
static wchar_t g_pending_surrogate = 0;

int term_signal_exit(void) {
    return 0;
}

static BOOL WINAPI win_ctrl_handler(DWORD ctrl_type) {
    switch (ctrl_type) {
        case CTRL_C_EVENT:
        case CTRL_BREAK_EVENT:
        case CTRL_CLOSE_EVENT:
        case CTRL_LOGOFF_EVENT:
        case CTRL_SHUTDOWN_EVENT:
            term_restore();
            ExitProcess(130);
            return TRUE;
        default:
            return FALSE;
    }
}

void term_write(const char *s, size_t n) {
    if (s == NULL || n == 0) {
        return;
    }
    HANDLE hout = (g_hout != INVALID_HANDLE_VALUE) ? g_hout : GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written = 0;
    size_t offset = 0;
    while (offset < n) {
        DWORD chunk = (DWORD)((n - offset) > 65536 ? 65536 : (n - offset));
        if (!WriteFile(hout, s + offset, chunk, &written, NULL) || written == 0) {
            break;
        }
        offset += (size_t)written;
    }
}

int term_init(void) {
    if (g_initialized) {
        return 0;
    }

    g_hin = GetStdHandle(STD_INPUT_HANDLE);
    g_hout = GetStdHandle(STD_OUTPUT_HANDLE);
    if (g_hin == INVALID_HANDLE_VALUE || g_hout == INVALID_HANDLE_VALUE) {
        return -1;
    }

    if (!GetConsoleMode(g_hin, &g_orig_in_mode) || !GetConsoleMode(g_hout, &g_orig_out_mode)) {
        return -1;
    }

    g_orig_out_cp = GetConsoleOutputCP();
    g_orig_in_cp = GetConsoleCP();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    DWORD out_mode = g_orig_out_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(g_hout, out_mode);

    DWORD in_mode = g_orig_in_mode;
    in_mode &= ~(DWORD)(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_QUICK_EDIT_MODE);
    in_mode |= ENABLE_PROCESSED_INPUT | ENABLE_WINDOW_INPUT;
    SetConsoleMode(g_hin, in_mode);

    g_initialized = 1;
    g_pending_surrogate = 0;
    atexit(term_restore);
    SetConsoleCtrlHandler(win_ctrl_handler, TRUE);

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

    if (g_hin != INVALID_HANDLE_VALUE) {
        SetConsoleMode(g_hin, g_orig_in_mode);
    }
    if (g_hout != INVALID_HANDLE_VALUE) {
        SetConsoleMode(g_hout, g_orig_out_mode);
    }
    if (g_orig_out_cp != 0) {
        SetConsoleOutputCP(g_orig_out_cp);
    }
    if (g_orig_in_cp != 0) {
        SetConsoleCP(g_orig_in_cp);
    }
}

void term_size(int *cols, int *rows) {
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE hout = (g_hout != INVALID_HANDLE_VALUE) ? g_hout : GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleScreenBufferInfo(hout, &csbi)) {
        int c = (int)(csbi.srWindow.Right - csbi.srWindow.Left + 1);
        int r = (int)(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);
        if (cols) {
            *cols = (c > 0) ? c : 80;
        }
        if (rows) {
            *rows = (r > 0) ? r : 24;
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

static Key translate_key_event(const KEY_EVENT_RECORD *kev) {
    Key k = {KEY_NONE, 0};
    if (!kev->bKeyDown) {
        return k;
    }

    switch (kev->wVirtualKeyCode) {
        case VK_UP:
            k.kind = KEY_UP;
            return k;
        case VK_DOWN:
            k.kind = KEY_DOWN;
            return k;
        case VK_LEFT:
            k.kind = KEY_LEFT;
            return k;
        case VK_RIGHT:
            k.kind = KEY_RIGHT;
            return k;
        case VK_HOME:
            k.kind = KEY_HOME;
            return k;
        case VK_END:
            k.kind = KEY_END;
            return k;
        case VK_RETURN:
            k.kind = KEY_ENTER;
            return k;
        case VK_ESCAPE:
            k.kind = KEY_ESC;
            return k;
        case VK_BACK:
            k.kind = KEY_BACKSPACE;
            return k;
        default:
            break;
    }

    wchar_t wc = kev->uChar.UnicodeChar;
    if (wc == 0) {
        return k;
    }
    if (wc >= 0xD800 && wc <= 0xDBFF) {
        g_pending_surrogate = wc;
        return k;
    }
    if (wc >= 0xDC00 && wc <= 0xDFFF && g_pending_surrogate != 0) {
        unsigned int hi = (unsigned int)(g_pending_surrogate - 0xD800);
        unsigned int lo = (unsigned int)(wc - 0xDC00);
        g_pending_surrogate = 0;
        k.kind = KEY_CHAR;
        k.ch = 0x10000U + ((hi << 10) | lo);
        return k;
    }
    g_pending_surrogate = 0;

    if (wc == '\r' || wc == '\n') {
        k.kind = KEY_ENTER;
        return k;
    }
    if (wc == 0x1B) {
        k.kind = KEY_ESC;
        return k;
    }
    if (wc == 0x08 || wc == 0x7F) {
        k.kind = KEY_BACKSPACE;
        return k;
    }
    if (wc < 0x20) {
        return k;
    }

    k.kind = KEY_CHAR;
    k.ch = (unsigned int)wc;
    return k;
}

Key term_read_key(int timeout_ms) {
    Key none = {KEY_NONE, 0};
    if (g_hin == INVALID_HANDLE_VALUE) {
        return none;
    }

    ULONGLONG start = GetTickCount64();
    for (;;) {
        DWORD wait_ms = 0;
        if (timeout_ms < 0) {
            wait_ms = INFINITE;
        } else {
            ULONGLONG elapsed = GetTickCount64() - start;
            if (elapsed >= (ULONGLONG)timeout_ms) {
                return none;
            }
            wait_ms = (DWORD)((ULONGLONG)timeout_ms - elapsed);
        }

        DWORD res = WaitForSingleObject(g_hin, wait_ms);
        if (res != WAIT_OBJECT_0) {
            return none;
        }

        INPUT_RECORD rec;
        DWORD read_count = 0;
        if (!ReadConsoleInputW(g_hin, &rec, 1, &read_count) || read_count == 0) {
            return none;
        }

        if (rec.EventType == WINDOW_BUFFER_SIZE_EVENT) {
            Key k = {KEY_RESIZE, 0};
            return k;
        }
        if (rec.EventType == KEY_EVENT) {
            Key k = translate_key_event(&rec.Event.KeyEvent);
            if (k.kind != KEY_NONE) {
                return k;
            }
        }
    }
}

unsigned long long term_now_ms(void) {
    return (unsigned long long)GetTickCount64();
}

int term_is_utf8(void) {
    return 1;
}

int term_supports_truecolor(void) {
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
