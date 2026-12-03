#ifndef THEME_H
#define THEME_H

#include "frame.h"

typedef enum {
    THEME_DARK,
    THEME_LIGHT
} ThemeMode;

typedef enum {
    COLOR_NONE,
    COLOR_256,
    COLOR_TRUECOLOR
} ColorDepth;

typedef struct {
    unsigned char r;
    unsigned char g;
    unsigned char b;
} Color;

typedef struct {
    Color      fg;
    Color      dim;
    Color      line;
    Color      acc;
    Color      soft;
    Color      warn;
    ColorDepth depth;
} Theme;

typedef struct {
    const char *tl;
    const char *tr;
    const char *bl;
    const char *br;
    const char *h;
    const char *v;
    const char *play;
    const char *idle;
    const char *ring_curr;
    const char *ring_other;
    const char *bar_fill;
    const char *bar_knob;
    const char *bar_empty;
    const char *prev_arrow;
    const char *next_arrow;
    const char *move_mark;
    const char *ellipsis;
    const char *dot;
    const char *cursor_block;
} GlyphSet;

void theme_init(Theme *t, ThemeMode mode, ColorDepth depth);
void glyphs_init(GlyphSet *g, int ascii);
int  theme_rgb_to_256(Color c);

void theme_fg(Frame *f, const Theme *t, Color c);
void theme_bg_sel(Frame *f, const Theme *t);
void theme_bold(Frame *f);
void theme_reset(Frame *f);

#endif /* THEME_H */
