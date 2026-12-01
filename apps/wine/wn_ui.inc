// WINE HELPER: the drawing helpers: a pixel with alpha, gradients, the text of a line with the accent marks (the KF
// fonts have no accented letters: the line is drawn with plain letters, then a mark over each), the wrap of a text
// into lines, and the line of a text at its start side (the left in English, the right in Hebrew).

static bool s_he;  // the text is Hebrew
#define TX(t) (s_he ? (t).he : (t).en)

// ---- colours (g_fb has the bytes swapped) ----
static inline uint16_t wn_sw(uint16_t c)
{
    return (uint16_t)((c >> 8) | (c << 8));
}
static inline uint16_t wn_blend(uint16_t dst, uint16_t src, int a)  // swapped colours, a 0..255
{
    uint16_t d = wn_sw(dst), s = wn_sw(src);
    int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31;
    int sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
    dr += ((sr - dr) * a) >> 8;
    dg += ((sg - dg) * a) >> 8;
    db += ((sb - db) * a) >> 8;
    return wn_sw((uint16_t)((dr << 11) | (dg << 5) | db));
}
static inline void wn_px(int x, int y, uint16_t c, int a)
{
    if ((unsigned)x >= (unsigned)gfx_w || (unsigned)y >= (unsigned)gfx_h || a <= 0) {
        return;
    }
    uint16_t *p = &g_fb[y * gfx_w + x];
    *p = a >= 255 ? c : wn_blend(*p, c, a);
}
// a horizontal span with alpha
static void wn_hspan(int x0, int x1, int y, uint16_t c, int a)
{
    if ((unsigned)y >= (unsigned)gfx_h || a <= 0) {
        return;
    }
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 > gfx_w) {
        x1 = gfx_w;
    }
    uint16_t *p = &g_fb[y * gfx_w];
    for (int x = x0; x < x1; x++) {
        p[x] = a >= 255 ? c : wn_blend(p[x], c, a);
    }
}
static uint16_t wn_rgb3(const uint8_t *c)
{
    return rgb(c[0], c[1], c[2]);
}
static uint16_t wn_lerp3(const uint8_t *a, const uint8_t *b, int t)  // t 0..255
{
    return rgb((uint8_t)(a[0] + ((b[0] - a[0]) * t >> 8)), (uint8_t)(a[1] + ((b[1] - a[1]) * t >> 8)),
               (uint8_t)(a[2] + ((b[2] - a[2]) * t >> 8)));
}
// a vertical gradient from colour a (top) to colour b (bottom) in the box
static void wn_vgrad(int x, int y, int w, int h, const uint8_t *a, const uint8_t *b)
{
    for (int j = 0; j < h; j++) {
        gfx_fill_rect(x, y + j, w, 1, wn_lerp3(a, b, h > 1 ? j * 255 / (h - 1) : 0));
    }
}
// a soft line (dots with a soft edge)
static void wn_line(float x0, float y0, float x1, float y1, float r, uint16_t c, int a)
{
    float dx = x1 - x0, dy = y1 - y0, len = dx < 0 ? -dx : dx;
    len = (dy < 0 ? -dy : dy) > len ? (dy < 0 ? -dy : dy) : len;
    int n = (int)(len * 1.5f) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / (float)n;
        ui_circle((int)(x0 + dx * t + 0.5f), (int)(y0 + dy * t + 0.5f), (int)(r + 0.5f), c, a);
    }
}

// ---- text ----
enum {
    MK_NONE,
    MK_ACUTE,
    MK_DIAER,
    MK_CIRC,
    MK_RING,
    MK_TILDE,
    MK_GRAVE
};
#define WN_LMAX 160
typedef struct {
    char s[WN_LMAX];
    int16_t pos[8];  // the byte place of each marked letter in s
    uint8_t kind[8];
    int n;
} wn_plain_t;

// the plain copy of n bytes of in: an accented letter becomes its plain letter and a mark
static void wn_plain(const char *in, int n, wn_plain_t *p)
{
    int o = 0;
    p->n = 0;
    for (int i = 0; i < n && o < WN_LMAX - 1;) {
        unsigned char c = (unsigned char)in[i], d = i + 1 < n ? (unsigned char)in[i + 1] : 0;
        char base = 0;
        int k = MK_NONE;
        if (c == 0xC3) {
            switch (d) {
            case 0xA9:
                base = 'e', k = MK_ACUTE;
                break;
            case 0xBA:
                base = 'u', k = MK_ACUTE;
                break;
            case 0xBC:
                base = 'u', k = MK_DIAER;
                break;
            case 0xB4:
                base = 'o', k = MK_CIRC;
                break;
            case 0xA2:
                base = 'a', k = MK_CIRC;
                break;
            case 0xB1:
                base = 'n', k = MK_TILDE;
                break;
            case 0xA3:
                base = 'a', k = MK_TILDE;
                break;
            case 0xA8:
                base = 'e', k = MK_GRAVE;
                break;
            default:
                break;
            }
        } else if (c == 0xC2 && d == 0xB0) {
            base = ' ', k = MK_RING;
        }
        if (k != MK_NONE) {
            if (p->n < 8) {
                p->pos[p->n] = (int16_t)o;
                p->kind[p->n++] = (uint8_t)k;
            }
            p->s[o++] = base;
            i += 2;
        } else {
            p->s[o++] = (char)c;
            i++;
        }
    }
    p->s[o] = 0;
}
static int wn_w(const kfont_t *f, const char *s, int n)  // the width of n bytes of s
{
    wn_plain_t p;
    wn_plain(s, n, &p);
    return ui_text_w(f, p.s);
}
static void wn_mark(const kfont_t *f, int cx, int base, int kind, uint16_t col)
{
    float a = (float)f->asc, y = (float)base - a * 0.80f;
    float r = a > 20 ? 1.4f : 0.9f;
    switch (kind) {
    case MK_ACUTE:
        wn_line(cx - a * 0.08f, y + a * 0.10f, cx + a * 0.12f, y - a * 0.12f, r, col, 255);
        break;
    case MK_GRAVE:
        wn_line(cx + a * 0.08f, y + a * 0.10f, cx - a * 0.12f, y - a * 0.12f, r, col, 255);
        break;
    case MK_DIAER:
        ui_circle(cx - (int)(a * 0.16f), (int)(y + a * 0.02f), (int)(r + 0.8f), col, 255);
        ui_circle(cx + (int)(a * 0.16f), (int)(y + a * 0.02f), (int)(r + 0.8f), col, 255);
        break;
    case MK_CIRC:
        wn_line(cx - a * 0.15f, y + a * 0.08f, (float)cx, y - a * 0.10f, r, col, 255);
        wn_line((float)cx, y - a * 0.10f, cx + a * 0.15f, y + a * 0.08f, r, col, 255);
        break;
    case MK_TILDE:
        wn_line(cx - a * 0.18f, y + a * 0.04f, cx - a * 0.05f, y - a * 0.06f, r, col, 255);
        wn_line(cx - a * 0.05f, y - a * 0.06f, cx + a * 0.05f, y + a * 0.04f, r, col, 255);
        wn_line(cx + a * 0.05f, y + a * 0.04f, cx + a * 0.18f, y - a * 0.06f, r, col, 255);
        break;
    case MK_RING:
        ui_ring(cx, (int)(base - a * 0.86f), (int)(a * 0.16f + 1), a > 20 ? 2 : 1, col, 255);
        break;
    default:
        break;
    }
}
// n bytes of s with the centre at cx
static void wn_text_n(const kfont_t *f, int cx, int base, const char *s, int n, uint16_t col)
{
    wn_plain_t p;
    wn_plain(s, n, &p);
    ui_text_c(f, cx, base, p.s, col);
    if (!p.n) {
        return;
    }
    int x0 = cx - ui_text_w(f, p.s) / 2;  // the marked lines are Latin: left to right
    for (int i = 0; i < p.n; i++) {
        char keep = p.s[p.pos[i]];
        p.s[p.pos[i]] = 0;
        int a = ui_text_w(f, p.s);
        p.s[p.pos[i]] = keep;
        char nx = p.s[p.pos[i] + 1];
        p.s[p.pos[i] + 1] = 0;
        int b = ui_text_w(f, p.s);
        p.s[p.pos[i] + 1] = nx;
        int mx = x0 + (a + b) / 2 + (p.kind[i] == MK_RING ? 1 : 0);
        wn_mark(f, mx, base, p.kind[i], col);
    }
}
static void wn_text_c(const kfont_t *f, int cx, int base, const char *s, uint16_t col)
{
    wn_text_n(f, cx, base, s, (int)strlen(s), col);
}
// a line at its start side in the box x..x+w (English: from the left; Hebrew: from the right)
static void wn_text_s(const kfont_t *f, int x, int w, int base, const char *s, int n, uint16_t col)
{
    int tw = wn_w(f, s, n);
    int cx = s_he ? x + w - tw / 2 : x + tw / 2;
    wn_text_n(f, cx, base, s, n, col);
}
// the largest of the fonts in which s fits w px
static const kfont_t *wn_fit(const kfont_t *const *fs, int n, const char *s, int w)
{
    for (int i = 0; i < n; i++) {
        if (wn_w(fs[i], s, (int)strlen(s)) <= w) {
            return fs[i];
        }
    }
    return fs[n - 1];
}

// ---- the wrap ----
typedef struct {
    const char *s;
    uint16_t n;
} wn_span_t;
// the lines of s in w px: out[] (at most max); returns the count
static int wn_wrap(const kfont_t *f, const char *s, int w, wn_span_t *out, int max)
{
    int nl = 0;
    const char *p = s;
    while (*p && nl < max) {
        while (*p == ' ') {
            p++;
        }
        if (!*p) {
            break;
        }
        const char *end = p, *best = NULL;
        for (;;) {
            const char *q = end;
            while (*q && *q != ' ') {
                q++;
            }
            if (q - p >= WN_LMAX - 8 || (best && wn_w(f, p, (int)(q - p)) > w)) {
                break;
            }
            best = q;
            end = q;
            if (!*q) {
                break;
            }
            end = q + 1;
        }
        if (!best) {  // one word longer than the line: cut it
            best = p + 1;
            while (*best && *best != ' ' && wn_w(f, p, (int)(best - p + 1)) <= w) {
                best++;
            }
        }
        out[nl].s = p;
        out[nl].n = (uint16_t)(best - p);
        nl++;
        p = best;
    }
    return nl;
}
// a text in lines from y (the first base line), at the start side; returns the y under the text
static int wn_para(const kfont_t *f, int x, int w, int y, const char *s, uint16_t col, int maxl)
{
    wn_span_t sp[24];
    int n = wn_wrap(f, s, w, sp, maxl < 24 ? maxl : 24);
    for (int i = 0; i < n; i++) {
        wn_text_s(f, x, w, y + i * f->line, sp[i].s, sp[i].n, col);
    }
    return y + n * f->line;
}
// the same with the lines in the centre
static int wn_para_c(const kfont_t *f, int cx, int w, int y, const char *s, uint16_t col, int maxl)
{
    wn_span_t sp[12];
    int n = wn_wrap(f, s, w, sp, maxl < 12 ? maxl : 12);
    for (int i = 0; i < n; i++) {
        wn_text_n(f, cx, y + i * f->line, sp[i].s, sp[i].n, col);
    }
    return n;
}
