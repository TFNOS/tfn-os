// RECIPES: the text of the app: the Rubik atlases of rc_font.c (kfont_t), a Hebrew line from the right with the numbers
// in their order ("180", "1/2", "2-3", "25:00"), mirrored brackets, word wrap, an alpha for a fade, and a clip box (the
// lists that scroll). Included by app_recipes.c.

static int s_cx0, s_cy0, s_cx1, s_cy1;  // the clip box of the text and the pictures (the whole frame = no clip)

static void clip_set(int x0, int y0, int x1, int y1)
{
    s_cx0 = x0 < 0 ? 0 : x0;
    s_cy0 = y0 < 0 ? 0 : y0;
    s_cx1 = x1 > gfx_w ? gfx_w : x1;
    s_cy1 = y1 > gfx_h ? gfx_h : y1;
}
static void clip_all(void)
{
    clip_set(0, 0, gfx_w, gfx_h);
}

// the frame buffer has the bytes of each RGB565 pixel swapped: a = 0..32
static inline uint16_t px_blend(uint16_t dst, uint16_t src, int a)
{
    const uint32_t d = (uint16_t)((dst >> 8) | (dst << 8)), s = (uint16_t)((src >> 8) | (src << 8));
    const uint32_t dd = (d | (d << 16)) & 0x07E0F81Fu, ss = (s | (s << 16)) & 0x07E0F81Fu;
    uint32_t r = (dd + (((ss - dd) * (uint32_t)a) >> 5)) & 0x07E0F81Fu;
    const uint16_t o = (uint16_t)(r | (r >> 16));
    return (uint16_t)((o >> 8) | (o << 8));
}

static const kglyph_t *tx_glyph(const kfont_t *f, uint16_t cp)
{
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        const int m = (lo + hi) / 2;
        if (f->g[m].cp == cp) {
            return &f->g[m];
        }
        if (f->g[m].cp < cp) {
            lo = m + 1;
        } else {
            hi = m - 1;
        }
    }
    return NULL;
}
static inline int tx_adv4(const kfont_t *f, uint16_t cp)
{
    const kglyph_t *g = tx_glyph(f, cp);
    return g ? g->adv4 : (cp == ' ' ? f->asc : 0);
}

// one glyph at x4 (quarter px) on the baseline; alpha 0..255
static void tx_glyph_draw(const kfont_t *f, int x4, int base, uint16_t cp, uint16_t col, int alpha)
{
    const kglyph_t *g = tx_glyph(f, cp);
    if (!g || !g->w) {
        return;
    }
    const int gx = (x4 + 2) / 4 + g->ox, gy = base + g->oy;
    if (gx >= s_cx1 || gx + g->w <= s_cx0 || gy >= s_cy1 || gy + g->h <= s_cy0) {
        return;
    }
    const uint8_t *src = f->a4 + g->off;
    const int am = alpha * 34 / 255;  // 0..34: a nibble of 15 gives a = 32 at full alpha
    for (int j = 0; j < g->h; j++) {
        const int y = gy + j;
        if (y < s_cy0 || y >= s_cy1) {
            continue;
        }
        uint16_t *row = g_fb + (size_t)y * gfx_w;
        const int base_i = j * g->w;
        for (int k = 0; k < g->w; k++) {
            const int x = gx + k;
            if (x < s_cx0 || x >= s_cx1) {
                continue;
            }
            const int idx = base_i + k;
            const int v = (idx & 1) ? src[idx >> 1] >> 4 : src[idx >> 1] & 15;
            if (v) {
                int a = (v * am + 7) / 15;
                if (a >= 32) {
                    row[x] = col;
                } else if (a > 0) {
                    row[x] = px_blend(row[x], col, a);
                }
            }
        }
    }
}

#define TX_MAX 200
static int tx_decode(const char *s, uint16_t *cp, int max)
{
    int n = 0;
    const uint8_t *p = (const uint8_t *)s;
    while (*p && n < max) {
        uint32_t c = *p++;
        if (c >= 0xE0 && p[0] && p[1]) {
            c = ((c & 15) << 12) | ((uint32_t)(p[0] & 63) << 6) | (p[1] & 63);
            p += 2;
        } else if (c >= 0xC0 && p[0]) {
            c = ((c & 31) << 6) | (p[0] & 63);
            p += 1;
        } else if (c >= 0x80) {
            continue;
        }
        cp[n++] = (uint16_t)c;
    }
    return n;
}
static inline bool tx_heb(uint16_t c)
{
    return c >= 0x590 && c <= 0x5FF;
}
static inline bool tx_strong_ltr(uint16_t c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == 0xBC || c == 0xBD ||
           c == 0xBE || c == 0x2153 || c == 0x2154;
}
// a sign that stays inside a number or a Latin run when a strong letter follows it ("2.5", "1/2", "2-3", "10:30")
static inline bool tx_joiner(uint16_t c)
{
    return c == '.' || c == ',' || c == '/' || c == ':' || c == '-' || c == 0x2013 || c == 0xD7 || c == '+';
}
// a sign at the end of a number ("50%", "180°")
static inline bool tx_suffix(uint16_t c)
{
    return c == '%' || c == 0xB0;
}
static uint16_t tx_mirror(uint16_t c)
{
    switch (c) {
    case '(':
        return ')';
    case ')':
        return '(';
    case '[':
        return ']';
    case ']':
        return '[';
    case '<':
        return '>';
    case '>':
        return '<';
    default:
        return c;
    }
}

// the width of cp[0..n) in quarter px
static int tx_w4(const kfont_t *f, const uint16_t *cp, int n)
{
    int w = 0;
    for (int i = 0; i < n; i++) {
        w += tx_adv4(f, cp[i]);
    }
    return w;
}
static int tx_width(const kfont_t *f, const char *s)
{
    uint16_t cp[TX_MAX];
    const int n = tx_decode(s, cp, TX_MAX);
    return (tx_w4(f, cp, n) + 3) / 4;
}

// one line; align: 0 = x is the right end, 1 = x is the centre, 2 = x is the left end. A line with a Hebrew letter goes
// from the right (the runs of numbers and Latin letters keep their order); a line with none goes from the left.
static void tx_line_cp(const kfont_t *f, const uint16_t *cp, int n, int x, int base, uint16_t col, int align, int alpha)
{
    while (n > 0 && cp[n - 1] == ' ') {
        n--;
    }
    const int w4 = tx_w4(f, cp, n);
    int x4 = align == 0 ? x * 4 - w4 : align == 1 ? x * 4 - w4 / 2 : x * 4;
    bool rtl = false;
    for (int i = 0; i < n && !rtl; i++) {
        rtl = tx_heb(cp[i]);
    }
    if (!rtl) {
        for (int i = 0; i < n; i++) {
            tx_glyph_draw(f, x4, base, cp[i], col, alpha);
            x4 += tx_adv4(f, cp[i]);
        }
        return;
    }
    // from the logical end to the start: each unit is one RTL sign, or a whole LTR run in its own order
    int i = n;
    while (i > 0) {
        int j = i - 1;
        if (tx_strong_ltr(cp[j]) || (tx_suffix(cp[j]) && j > 0 && tx_strong_ltr(cp[j - 1]))) {
            int s = j;
            while (s > 0) {
                const uint16_t p = cp[s - 1];
                if (tx_strong_ltr(p) || (tx_suffix(p) && s - 1 > 0 && tx_strong_ltr(cp[s - 2]))) {
                    s--;
                } else if (tx_joiner(p) && s - 1 > 0 && tx_strong_ltr(cp[s - 2])) {
                    s--;
                } else {
                    break;
                }
            }
            for (int k = s; k <= j; k++) {
                tx_glyph_draw(f, x4, base, cp[k], col, alpha);
                x4 += tx_adv4(f, cp[k]);
            }
            i = s;
        } else {
            const uint16_t c = tx_mirror(cp[j]);
            tx_glyph_draw(f, x4, base, c, col, alpha);
            x4 += tx_adv4(f, c);
            i = j;
        }
    }
}
static void tx_line(const kfont_t *f, int x, int base, const char *s, uint16_t col, int align)
{
    uint16_t cp[TX_MAX];
    const int n = tx_decode(s, cp, TX_MAX);
    tx_line_cp(f, cp, n, x, base, col, align, 255);
}
static void tx_line_a(const kfont_t *f, int x, int base, const char *s, uint16_t col, int align, int alpha)
{
    uint16_t cp[TX_MAX];
    const int n = tx_decode(s, cp, TX_MAX);
    tx_line_cp(f, cp, n, x, base, col, align, alpha);
}
// a line that must fit w px: the face of the list that fits (big to small), else the last one with "..." at its end
static const kfont_t *tx_fit(const kfont_t *const *fonts, int nf, const char *s, int w)
{
    for (int i = 0; i < nf; i++) {
        if (tx_width(fonts[i], s) <= w) {
            return fonts[i];
        }
    }
    return fonts[nf - 1];
}
static void tx_line_cut(const kfont_t *f, int x, int base, const char *s, uint16_t col, int align, int w)
{
    uint16_t cp[TX_MAX];
    int n = tx_decode(s, cp, TX_MAX);
    if (tx_w4(f, cp, n) > w * 4) {
        const int dots = tx_adv4(f, '.') * 3;
        while (n > 0 && tx_w4(f, cp, n) + dots > w * 4) {
            n--;
        }
        while (n > 0 && cp[n - 1] == ' ') {
            n--;
        }
        if (n + 3 < TX_MAX) {
            // (logical end of a Hebrew line = the left end on the screen)
            cp[n++] = '.';
            cp[n++] = '.';
            cp[n++] = '.';
        }
    }
    tx_line_cp(f, cp, n, x, base, col, align, 255);
}

// word wrap: the starts and the lengths (in code points) of the lines of s in width w; returns the count of lines
#define TX_LINES 16
typedef struct {
    uint16_t cp[TX_MAX];
    int n;
    int nl;
    int st[TX_LINES], len[TX_LINES];
} tx_wrap_t;
static int tx_wrap(tx_wrap_t *t, const kfont_t *f, const char *s, int w)
{
    t->n = tx_decode(s, t->cp, TX_MAX);
    t->nl = 0;
    int i = 0;
    const int w4 = w * 4;
    while (i < t->n && t->nl < TX_LINES) {
        while (i < t->n && t->cp[i] == ' ') {
            i++;
        }
        if (i >= t->n) {
            break;
        }
        int end = i, last_ok = -1, x = 0;
        while (end < t->n) {
            int e = end;
            while (e < t->n && t->cp[e] != ' ') {
                e++;
            }
            const int ww = tx_w4(f, t->cp + end, e - end) + (end > i ? tx_adv4(f, ' ') : 0);
            if (x + ww > w4 && last_ok >= 0) {
                break;
            }
            x += ww;
            last_ok = e;
            end = e;
            while (end < t->n && t->cp[end] == ' ') {
                end++;
            }
            if (x > w4) {
                break;  // one word longer than the line: it goes alone
            }
        }
        if (last_ok < 0) {
            last_ok = t->n;
        }
        t->st[t->nl] = i;
        t->len[t->nl] = last_ok - i;
        t->nl++;
        i = last_ok;
    }
    return t->nl;
}
// a block of wrapped text; returns its line count (a block of more lines than max shows max lines)
static int tx_block(const kfont_t *f, int x, int y_base, int w, int line_h, const char *s, uint16_t col, int align,
                    int max, int alpha)
{
    static tx_wrap_t t;
    tx_wrap(&t, f, s, w);
    const int n = t.nl < max ? t.nl : max;
    for (int l = 0; l < n; l++) {
        tx_line_cp(f, t.cp + t.st[l], t.len[l], x, y_base + l * line_h, col, align, alpha);
    }
    return t.nl;
}
static int tx_lines(const kfont_t *f, const char *s, int w)
{
    static tx_wrap_t t;
    return tx_wrap(&t, f, s, w);
}
