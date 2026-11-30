#pragma once

// A small kit for app screens (the system layer, TALKIE): boxes with soft round corners,
// soft circles and rings, colour mixes, and text in the quest fonts (UTF-8: English and Hebrew, a Hebrew line from
// the right). It writes g_fb directly: it obeys the screen edges, NOT the gfx clip box.
#include <stdbool.h>
#include <stdint.h>
#include "kfont.h"

// true when (x, y) is in the box rx, ry, rw x rh, or less than m px out of it (a margin for a thumb)
static inline bool ui_hit(int x, int y, int rx, int ry, int rw, int rh, int m)
{
    return x >= rx - m && x < rx + rw + m && y >= ry - m && y < ry + rh + m;
}

// a mix of two gfx colours (rgb()): t = 0 gives a, t = 255 gives b
uint16_t ui_mix(uint16_t a, uint16_t b, int t);
// a filled box with round corners of radius r (soft edges)
void ui_rrect(int x, int y, int w, int h, int r, uint16_t c);
// a box with a border of t px: the border colour, then the fill inside it
void ui_rbox(int x, int y, int w, int h, int r, uint16_t fill, uint16_t border, int t);
// a filled circle (soft edge) at alpha a
void ui_circle(int cx, int cy, int r, uint16_t c, int a);
// a ring of radius r and width t (soft edges) at alpha a
void ui_ring(int cx, int cy, int r, int t, uint16_t c, int a);

// Text: one line, x = the centre (ui_text_c) or the left end (ui_text); base = the baseline. A line with Hebrew is laid
// out from the right. ui_text_w: the width in px. ui_text_fit: the largest of the fonts (big to small) whose width of
// the text is w or less (the last one if none).
void ui_text_c(const kfont_t *f, int cx, int base, const char *utf8, uint16_t col);
int ui_text_w(const kfont_t *f, const char *utf8);
void ui_text(const kfont_t *f, int x, int base, const char *utf8, uint16_t col);
const kfont_t *ui_text_fit(const kfont_t *const *fonts, int n, const char *utf8, int w);

// a friendly colour for a name (the same name: the same colour), for an avatar
uint16_t ui_name_colour(const char *utf8);
// the first letter of a name (UTF-8) as a short string (for an avatar)
void ui_initial(const char *utf8, char out[4]);
