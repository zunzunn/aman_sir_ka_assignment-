#ifndef TERM_H
#define TERM_H

#include <stddef.h>

typedef enum {
    KEY_NONE,
    KEY_CHAR,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_HOME,
    KEY_END,
    KEY_ENTER,
    KEY_ESC,
    KEY_BACKSPACE,
    KEY_RESIZE
} KeyKind;

typedef struct {
    KeyKind kind;
    unsigned int ch; /* Unicode code point for KEY_CHAR */
} Key;

int                term_init(void);
void               term_restore(void);
void               term_size(int *cols, int *rows);
Key                term_read_key(int timeout_ms);
void               term_write(const char *s, size_t n);
unsigned long long term_now_ms(void);
int                term_is_utf8(void);
int                term_supports_truecolor(void);
int                term_signal_exit(void);

/* Pure byte-sequence decoder (used by POSIX backend and unit tests). */
Key term_decode_bytes(const unsigned char *buf, size_t len, size_t *consumed);

#endif /* TERM_H */
