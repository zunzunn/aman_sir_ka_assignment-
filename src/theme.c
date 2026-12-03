#include "theme.h"

#include <stddef.h>

void theme_init(Theme *t, ThemeMode mode, ColorDepth depth) {
    if (t == NULL) {
        return;
    }
    t->depth = depth;
    if (mode == THEME_LIGHT) {
        t->fg   = (Color){0x2c, 0x2e, 0x3b};
        t->dim  = (Color){0x8b, 0x8f, 0xa3};
        t->line = (Color){0xdc, 0xdb, 0xe6};
        t->acc  = (Color){0x5b, 0x4b, 0xd1};
        t->soft = (Color){0xe6, 0xe3, 0xf7};
        t->warn = (Color){0xb4, 0x57, 0x2e};
    } else {
        t->fg   = (Color){0xd3, 0xd5, 0xe0};
        t->dim  = (Color){0x66, 0x6b, 0x80};
        t->line = (Color){0x26, 0x28, 0x36};
        t->acc  = (Color){0xa9, 0x9c, 0xff};
        t->soft = (Color){0x25, 0x24, 0x4a};
        t->warn = (Color){0xe0, 0xa0, 0x7a};
    }
}

void glyphs_init(GlyphSet *g, int ascii) {
    if (g == NULL) {
        return;
    }
    if (ascii) {
        g->tl           = "+";
        g->tr           = "+";
        g->bl           = "+";
        g->br           = "+";
        g->h            = "-";
        g->v            = "|";
        g->play         = ">";
        g->idle         = ".";
        g->ring_curr    = "*";
        g->ring_other   = "o";
        g->bar_fill     = "=";
        g->bar_knob     = "*";
        g->bar_empty    = "-";
        g->prev_arrow   = "<";
        g->next_arrow   = ">";
        g->move_mark    = "^";
        g->ellipsis     = "...";
        g->dot          = ".";
        g->cursor_block = "_";
    } else {
        g->tl           = "\xe2\x95\xad"; /* ╭ */
        g->tr           = "\xe2\x95\xae"; /* ╮ */
        g->bl           = "\xe2\x95\xb0"; /* ╰ */
        g->br           = "\xe2\x95\xaf"; /* ╯ */
        g->h            = "\xe2\x94\x80"; /* ─ */
        g->v            = "\xe2\x94\x82"; /* │ */
        g->play         = "\xe2\x96\xb8"; /* ▸ */
        g->idle         = "\xc2\xb7";     /* · */
        g->ring_curr    = "\xe2\x97\x8f"; /* ● */
        g->ring_other   = "\xe2\x97\x8b"; /* ○ */
        g->bar_fill     = "\xe2\x94\x81"; /* ━ */
        g->bar_knob     = "\xe2\x97\x8f"; /* ● */
        g->bar_empty    = "\xe2\x94\x80"; /* ─ */
        g->prev_arrow   = "\xe2\x80\xb9"; /* ‹ */
        g->next_arrow   = "\xe2\x80\xba"; /* › */
        g->move_mark    = "\xe2\x86\x95"; /* ↕ */
        g->ellipsis     = "\xe2\x80\xa6"; /* … */
        g->dot          = "\xc2\xb7";     /* · */
        g->cursor_block = "\xe2\x96\x8c"; /* ▌ */
    }
}

static int cube_level(unsigned char v) {
    if (v < 48) {
        return 0;
    }
    if (v < 115) {
        return 1;
    }
    return (int)((v - 35) / 40);
}

static unsigned char cube_val(int idx) {
    static const unsigned char vals[6] = {0, 95, 135, 175, 215, 255};
    return vals[idx];
}

int theme_rgb_to_256(Color c) {
    int r_idx = cube_level(c.r);
    int g_idx = cube_level(c.g);
    int b_idx = cube_level(c.b);

    int cr = cube_val(r_idx);
    int cg = cube_val(g_idx);
    int cb = cube_val(b_idx);
    int c_dist = (c.r - cr) * (c.r - cr) + (c.g - cg) * (c.g - cg) + (c.b - cb) * (c.b - cb);

    int avg = (c.r + c.g + c.b) / 3;
    int gray_idx = (avg > 238) ? 23 : (avg < 8 ? 0 : (avg - 8) / 10);
    int gv = 8 + gray_idx * 10;
    int g_dist = (c.r - gv) * (c.r - gv) + (c.g - gv) * (c.g - gv) + (c.b - gv) * (c.b - gv);

    if (g_dist < c_dist) {
        return 232 + gray_idx;
    }
    return 16 + 36 * r_idx + 6 * g_idx + b_idx;
}

void theme_fg(Frame *f, const Theme *t, Color c) {
    if (f == NULL || t == NULL || t->depth == COLOR_NONE) {
        return;
    }
    if (t->depth == COLOR_TRUECOLOR) {
        frame_printf(f, "\x1b[38;2;%u;%u;%um", c.r, c.g, c.b);
    } else {
        frame_printf(f, "\x1b[38;5;%dm", theme_rgb_to_256(c));
    }
}

void theme_bg_sel(Frame *f, const Theme *t) {
    if (f == NULL || t == NULL) {
        return;
    }
    if (t->depth == COLOR_NONE) {
        frame_puts(f, "\x1b[7m");
    } else if (t->depth == COLOR_TRUECOLOR) {
        frame_printf(f, "\x1b[48;2;%u;%u;%um", t->soft.r, t->soft.g, t->soft.b);
    } else {
        frame_printf(f, "\x1b[48;5;%dm", theme_rgb_to_256(t->soft));
    }
}

void theme_bold(Frame *f) {
    if (f == NULL) {
        return;
    }
    frame_puts(f, "\x1b[1m");
}

void theme_reset(Frame *f) {
    if (f == NULL) {
        return;
    }
    frame_puts(f, "\x1b[0m");
}
