#ifndef FRAME_H
#define FRAME_H

#include <stddef.h>

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
} Frame;

void frame_init(Frame *f);
void frame_free(Frame *f);
void frame_reset(Frame *f);

void frame_putc(Frame *f, char c);
void frame_putn(Frame *f, const char *s, size_t n);
void frame_puts(Frame *f, const char *s);
void frame_repeat(Frame *f, const char *s, int count);
void frame_printf(Frame *f, const char *fmt, ...);

/* UTF-8 display width and truncation helpers */
int  utf8_decode_next(const char *s, size_t *idx, unsigned int *out_cp);
int  utf8_encode(unsigned int cp, char out[5]);
int  utf8_char_width(unsigned int cp);
int  utf8_display_width(const char *s);
void utf8_trunc(const char *s, int max_cols, const char *ellipsis, char *out, size_t out_size);
void frame_put_padded(Frame *f, const char *s, int width, const char *ellipsis);

#endif /* FRAME_H */
