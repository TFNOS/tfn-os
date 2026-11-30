// qeng, the quest engine of the 2D quests (one copy of the code that they share): the glow in the world, the light
// beam, the dark screen of a fade, and the text (UTF-8, Hebrew right to left, the labels).
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static void glow(float wx, float wy, float wr, kc_t col, int a)
{
    float x, y;
    xf(wx, wy, &x, &y);
    glow_s(x, y, fminf(wr * unit(), SH * 0.55f), col, a);
}
// a light beam (world): from (x0, y0) to (x1, y1), half width w0 at the start and w1 at the end
__attribute__((unused)) static void beam(float x0, float y0, float x1, float y1, float w0, float w1, kc_t col, int a)
{
    float ax, ay, bx, by;
    xf(x0, y0, &ax, &ay);
    xf(x1, y1, &bx, &by);
    float u = unit(), dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy);
    if (l < 1) {
        return;
    }
    s_bx = ax;
    s_by = ay;
    s_bux = dx / l;
    s_buy = dy / l;
    s_bil = 1.0f / l;
    float nx = -s_buy, ny = s_bux, a0 = w0 * u, a1 = w1 * u;
    float p[8] = {ax + nx * a0, ay + ny * a0, bx + nx * a1, by + ny * a1,
                  bx - nx * a1, by - ny * a1, ax - nx * a0, ay - ny * a0};
    set_pm(PM_BEAM, col, a);
    fill_s(p, 4);
}
// darken the whole screen (fades): a = 0..255
static void dim_screen(int a)
{
    if (a <= 0) {
        return;
    }
    set_pm(PM_ALPHA, 0, a > 255 ? 255 : a);
    float p[8] = {0, 0, SW, 0, SW, SH, 0, SH};
    fill_s(p, 4);
}

// ---------------------------------------------------------------- text (UTF-8; Hebrew right to left)
static uint32_t u8next(const char **ps, const char *end)
{
    const uint8_t *s = (const uint8_t *)*ps;
    uint32_t c = *s++;
    if (c >= 0xE0) {
        if ((const char *)s + 2 <= end) {
            c = ((c & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63);
            s += 2;
        } else {
            c = '?';
            s = (const uint8_t *)end;
        }
    } else if (c >= 0xC0) {
        if ((const char *)s + 1 <= end) {
            c = ((c & 31) << 6) | (s[0] & 63);
            s += 1;
        } else {
            c = '?';
            s = (const uint8_t *)end;
        }
    }
    *ps = (const char *)s;
    return c;
}
static const kglyph_t *kg(const kfont_t *f, uint32_t cp)
{
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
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
static int text_w(const kfont_t *f, const char *s, int n)
{
    const char *e = s + n;
    int w4 = 0;
    while (s < e) {
        const kglyph_t *g = kg(f, u8next(&s, e));
        if (g) {
            w4 += g->adv4;
        }
    }
    return (w4 + 2) / 4;
}
static bool is_heb(uint32_t c)
{
    return c >= 0x590 && c <= 0x5FF;
}
static bool is_ltr(uint32_t c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
// one line; x is the left end, base the baseline. Hebrew lines go right to left (Latin and digits stay in order).
static void r_text_line(rc_t *RC, const kfont_t *f, const char *s, int n, float x, int base, kc_t col, int a)
{
    uint32_t cp[160];
    int m = 0;
    bool rtl = false;
    const char *e = s + n;
    while (s < e && m < 160) {
        cp[m] = u8next(&s, e);
        if (is_heb(cp[m])) {
            rtl = true;
        }
        m++;
    }
    if (rtl) {
        uint8_t L[160];
        for (int i = 0; i < m; i++) {
            L[i] = is_ltr(cp[i]) ? 1 : 0;
        }
        for (int i = 0; i < m; i++) {
            if (!is_ltr(cp[i]) && !is_heb(cp[i])) {
                int p = i - 1, q = i + 1;
                while (p >= 0 && !is_ltr(cp[p]) && !is_heb(cp[p])) {
                    p--;
                }
                while (q < m && !is_ltr(cp[q]) && !is_heb(cp[q])) {
                    q++;
                }
                if (p >= 0 && q < m && is_ltr(cp[p]) && is_ltr(cp[q])) {
                    L[i] = 1;
                }
            }
        }
        for (int i = 0, j = m - 1; i < j; i++, j--) {
            uint32_t t = cp[i];
            cp[i] = cp[j];
            cp[j] = t;
            uint8_t u = L[i];
            L[i] = L[j];
            L[j] = u;
        }
        for (int i = 0; i < m;) {
            if (!L[i]) {
                i++;
                continue;
            }
            int j = i;
            while (j < m && L[j]) {
                j++;
            }
            for (int p = i, q = j - 1; p < q; p++, q--) {
                uint32_t t = cp[p];
                cp[p] = cp[q];
                cp[q] = t;
            }
            i = j;
        }
        for (int i = 0; i < m; i++) {
            if (!L[i]) {  // the brackets turn around in a right-to-left run
                if (cp[i] == '(') {
                    cp[i] = ')';
                } else if (cp[i] == ')') {
                    cp[i] = '(';
                } else if (cp[i] == '[') {
                    cp[i] = ']';
                } else if (cp[i] == ']') {
                    cp[i] = '[';
                }
            }
        }
    }
    for (int i = 0; i < m; i++) {
        const kglyph_t *g = kg(f, cp[i]);
        if (!g) {
            continue;
        }
        int gx = (int)lroundf(x) + g->ox, gy = base + g->oy;
        if (gy + g->h <= s_cy0 || gy >= s_cy1) {
            x += g->adv4 / 4.0f;
            continue;
        }
        const uint8_t *src = f->a4 + g->off;
        for (int j = 0; j < g->h; j++) {
            for (int k = 0; k < g->w; k++) {
                int idx = j * g->w + k, v = (idx & 1) ? src[idx >> 1] >> 4 : src[idx >> 1] & 15;
                if (v) {
                    r_plot(RC, gx + k, gy + j, col, v * 17 * a / 255);
                }
            }
        }
        x += g->adv4 / 4.0f;
    }
}
static void text_line(const kfont_t *f, const char *s, int n, float x, int base, kc_t col, int a)
{
    if (!s_rec) {
        r_text_line(RC, f, s, n, x, base, col, a);
        return;
    }
    if (a <= 0 || n <= 0) {
        return;
    }
    dl_t *d = dl_new(DL_TEXT, 1, (float)(base - f->line - 2), (float)(base + f->line));
    if (!d) {
        return;
    }
    d->p1 = f;
    d->p2 = s;
    d->i[0] = n;
    d->i[1] = base;
    d->i[2] = col;
    d->i[3] = a;
    s_dlf[d->off] = x;
}
static void text_at(const kfont_t *f, const char *s, float cx, int base, kc_t col, int a)
{
    int n = (int)strlen(s);
    text_line(f, s, n, cx - text_w(f, s, n) / 2.0f, base, col, a);
}
// a label: light text with a dark edge (it reads on any picture)
// text that belongs to the world (a sign): no clamp into the screen (off the screen, it is not seen)
__attribute__((unused)) static void text_world(const kfont_t *f, const char *s, float cx, int base, kc_t col, int a)
{
    int n = (int)strlen(s), w = text_w(f, s, n);
    if (cx + w / 2.0f < 0 || cx - w / 2.0f > SW) {
        return;
    }
    static const int8_t O[4][2] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};
    for (int k = 0; k < 4; k++) {
        text_line(f, s, n, cx - w / 2.0f + O[k][0], base + O[k][1], KC(0x05060c), a * 3 / 4);
    }
    text_line(f, s, n, cx - w / 2.0f, base, col, a);
}
