#include "frame.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void frame_reserve(Frame *f, size_t extra) {
    if (f == NULL) {
        return;
    }
    size_t needed = f->len + extra + 1;
    if (needed <= f->cap) {
        return;
    }
    size_t new_cap = (f->cap == 0) ? 4096 : f->cap;
    while (new_cap < needed) {
        new_cap *= 2;
    }
    char *p = (char *)realloc(f->data, new_cap);
    if (p == NULL) {
        return;
    }
    f->data = p;
    f->cap = new_cap;
}

void frame_init(Frame *f) {
    if (f == NULL) {
        return;
    }
    f->data = NULL;
    f->len = 0;
    f->cap = 0;
    frame_reserve(f, 4096);
    if (f->data != NULL) {
        f->data[0] = '\0';
    }
}

void frame_free(Frame *f) {
    if (f == NULL) {
        return;
    }
    free(f->data);
    f->data = NULL;
    f->len = 0;
    f->cap = 0;
}

void frame_reset(Frame *f) {
    if (f == NULL) {
        return;
    }
    f->len = 0;
    if (f->data != NULL) {
        f->data[0] = '\0';
    }
}

void frame_putc(Frame *f, char c) {
    if (f == NULL) {
        return;
    }
    frame_reserve(f, 1);
    if (f->len + 1 < f->cap) {
        f->data[f->len++] = c;
        f->data[f->len] = '\0';
    }
}

void frame_putn(Frame *f, const char *s, size_t n) {
    if (f == NULL || s == NULL || n == 0) {
        return;
    }
    frame_reserve(f, n);
    if (f->len + n < f->cap) {
        memcpy(f->data + f->len, s, n);
        f->len += n;
        f->data[f->len] = '\0';
    }
}

void frame_puts(Frame *f, const char *s) {
    if (s == NULL) {
        return;
    }
    frame_putn(f, s, strlen(s));
}

void frame_repeat(Frame *f, const char *s, int count) {
    if (f == NULL || s == NULL || count <= 0) {
        return;
    }
    size_t slen = strlen(s);
    if (slen == 0) {
        return;
    }
    frame_reserve(f, slen * (size_t)count);
    for (int i = 0; i < count; ++i) {
        frame_putn(f, s, slen);
    }
}

void frame_printf(Frame *f, const char *fmt, ...) {
    if (f == NULL || fmt == NULL) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    va_list ap2;
    va_copy(ap2, ap);
    int needed = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);

    if (needed > 0) {
        frame_reserve(f, (size_t)needed);
        if (f->len + (size_t)needed < f->cap) {
            vsnprintf(f->data + f->len, f->cap - f->len, fmt, ap2);
            f->len += (size_t)needed;
        }
    }
    va_end(ap2);
}

int utf8_decode_next(const char *s, size_t *idx, unsigned int *out_cp) {
    if (s == NULL || idx == NULL) {
        return 0;
    }
    const unsigned char *u = (const unsigned char *)s;
    size_t i = *idx;
    if (u[i] == '\0') {
        return 0;
    }

    unsigned char b0 = u[i];
    if (b0 < 0x80U) {
        *idx = i + 1;
        if (out_cp) {
            *out_cp = b0;
        }
        return 1;
    }
    if ((b0 & 0xE0U) == 0xC0U && (u[i + 1] & 0xC0U) == 0x80U) {
        unsigned int cp = ((unsigned int)(b0 & 0x1FU) << 6) | (unsigned int)(u[i + 1] & 0x3FU);
        *idx = i + 2;
        if (out_cp) {
            *out_cp = cp;
        }
        return 2;
    }
    if ((b0 & 0xF0U) == 0xE0U &&
        (u[i + 1] & 0xC0U) == 0x80U &&
        (u[i + 2] & 0xC0U) == 0x80U) {
        unsigned int cp = ((unsigned int)(b0 & 0x0FU) << 12) |
                          ((unsigned int)(u[i + 1] & 0x3FU) << 6) |
                          (unsigned int)(u[i + 2] & 0x3FU);
        *idx = i + 3;
        if (out_cp) {
            *out_cp = cp;
        }
        return 3;
    }
    if ((b0 & 0xF8U) == 0xF0U &&
        (u[i + 1] & 0xC0U) == 0x80U &&
        (u[i + 2] & 0xC0U) == 0x80U &&
        (u[i + 3] & 0xC0U) == 0x80U) {
        unsigned int cp = ((unsigned int)(b0 & 0x07U) << 18) |
                          ((unsigned int)(u[i + 1] & 0x3FU) << 12) |
                          ((unsigned int)(u[i + 2] & 0x3FU) << 6) |
                          (unsigned int)(u[i + 3] & 0x3FU);
        *idx = i + 4;
        if (out_cp) {
            *out_cp = cp;
        }
        return 4;
    }

    /* Invalid UTF-8 byte: advance by 1 */
    *idx = i + 1;
    if (out_cp) {
        *out_cp = 0xFFFD;
    }
    return 1;
}

int utf8_encode(unsigned int cp, char out[5]) {
    if (out == NULL) {
        return 0;
    }
    if (cp <= 0x7FU) {
        out[0] = (char)cp;
        out[1] = '\0';
        return 1;
    } else if (cp <= 0x7FFU) {
        out[0] = (char)(0xC0U | (cp >> 6));
        out[1] = (char)(0x80U | (cp & 0x3FU));
        out[2] = '\0';
        return 2;
    } else if (cp <= 0xFFFFU) {
        out[0] = (char)(0xE0U | (cp >> 12));
        out[1] = (char)(0x80U | ((cp >> 6) & 0x3FU));
        out[2] = (char)(0x80U | (cp & 0x3FU));
        out[3] = '\0';
        return 3;
    } else if (cp <= 0x10FFFFU) {
        out[0] = (char)(0xF0U | (cp >> 18));
        out[1] = (char)(0x80U | ((cp >> 12) & 0x3FU));
        out[2] = (char)(0x80U | ((cp >> 6) & 0x3FU));
        out[3] = (char)(0x80U | (cp & 0x3FU));
        out[4] = '\0';
        return 4;
    }
    out[0] = '\0';
    return 0;
}

int utf8_char_width(unsigned int cp) {
    if (cp == 0 || cp < 0x20U || (cp >= 0x7FU && cp < 0xA0U)) {
        return 0;
    }
    /* Combining diacritical marks & variation selectors */
    if ((cp >= 0x0300U && cp <= 0x036FU) ||
        (cp >= 0x1AB0U && cp <= 0x1AFFU) ||
        (cp >= 0x1DC0U && cp <= 0x1DFFU) ||
        (cp >= 0x20D0U && cp <= 0x20FFU) ||
        (cp >= 0xFE00U && cp <= 0xFE0FU) ||
        (cp >= 0xFE20U && cp <= 0xFE2FU)) {
        return 0;
    }
    /* East Asian Wide / Fullwidth & common emoji blocks */
    if (cp >= 0x1100U &&
        (cp <= 0x115FU ||
         cp == 0x2329U || cp == 0x232AU ||
         (cp >= 0x2E80U && cp <= 0xA4CFU && cp != 0x303FU) ||
         (cp >= 0xAC00U && cp <= 0xD7A3U) ||
         (cp >= 0xF900U && cp <= 0xFAFFU) ||
         (cp >= 0xFE10U && cp <= 0xFE19U) ||
         (cp >= 0xFE30U && cp <= 0xFE6FU) ||
         (cp >= 0xFF00U && cp <= 0xFF60U) ||
         (cp >= 0xFFE0U && cp <= 0xFFE6U) ||
         (cp >= 0x1F300U && cp <= 0x1FAFFU) ||
         (cp >= 0x20000U && cp <= 0x3FFFDU))) {
        return 2;
    }
    return 1;
}

int utf8_display_width(const char *s) {
    if (s == NULL) {
        return 0;
    }
    size_t idx = 0;
    unsigned int cp = 0;
    int width = 0;
    while (utf8_decode_next(s, &idx, &cp) > 0) {
        width += utf8_char_width(cp);
    }
    return width;
}

void utf8_trunc(const char *s, int max_cols, const char *ellipsis, char *out, size_t out_size) {
    if (out == NULL || out_size == 0) {
        return;
    }
    out[0] = '\0';
    if (s == NULL || max_cols <= 0) {
        return;
    }

    int total_w = utf8_display_width(s);
    if (total_w <= max_cols) {
        size_t slen = strlen(s);
        if (slen >= out_size) {
            /* Copy complete code points within out_size - 1 bytes */
            size_t idx = 0;
            size_t pos = 0;
            unsigned int cp = 0;
            int step;
            while ((step = utf8_decode_next(s, &idx, &cp)) > 0) {
                if (pos + (size_t)step >= out_size) {
                    break;
                }
                memcpy(out + pos, s + idx - (size_t)step, (size_t)step);
                pos += (size_t)step;
            }
            out[pos] = '\0';
        } else {
            memcpy(out, s, slen + 1);
        }
        return;
    }

    const char *ell = (ellipsis != NULL) ? ellipsis : "";
    int ell_w = utf8_display_width(ell);
    size_t ell_len = strlen(ell);

    if (ell_w > max_cols) {
        /* Not even the ellipsis fits; truncate without ellipsis */
        ell = "";
        ell_w = 0;
        ell_len = 0;
    }

    int budget = max_cols - ell_w;
    size_t idx = 0;
    size_t pos = 0;
    int used_w = 0;
    unsigned int cp = 0;
    int step;

    while ((step = utf8_decode_next(s, &idx, &cp)) > 0) {
        int cw = utf8_char_width(cp);
        if (used_w + cw > budget) {
            break;
        }
        if (pos + (size_t)step + ell_len >= out_size) {
            break;
        }
        memcpy(out + pos, s + idx - (size_t)step, (size_t)step);
        pos += (size_t)step;
        used_w += cw;
    }

    if (ell_len > 0 && pos + ell_len < out_size) {
        memcpy(out + pos, ell, ell_len);
        pos += ell_len;
    }
    out[pos] = '\0';
}

void frame_put_padded(Frame *f, const char *s, int width, const char *ellipsis) {
    if (f == NULL || width <= 0) {
        return;
    }
    char buf[512];
    utf8_trunc(s ? s : "", width, ellipsis, buf, sizeof(buf));
    frame_puts(f, buf);
    int w = utf8_display_width(buf);
    if (w < width) {
        frame_repeat(f, " ", width - w);
    }
}
