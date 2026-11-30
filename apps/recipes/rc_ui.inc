// RECIPES: the drawing kit: the colours, the backgrounds, the pictures (round corners, a soft edge, a shade for text),
// the icons (masks made once from distance shapes, then drawn in any colour), the buttons and the chips.
// Included by app_recipes.c.

#define C_BG    rgb(26, 20, 18)
#define C_BG2   rgb(40, 31, 27)
#define C_CARD  rgb(52, 41, 35)
#define C_CARD2 rgb(66, 52, 44)
#define C_INK   rgb(252, 244, 230)
#define C_DIM   rgb(196, 176, 154)
#define C_FAINT rgb(130, 112, 96)
#define C_ACC   rgb(244, 170, 64)
#define C_ACC2  rgb(255, 204, 120)
#define C_RED   rgb(226, 88, 64)
#define C_GREEN rgb(126, 184, 100)
#define C_DARK  rgb(12, 9, 8)

// the colour of each kind (soup, main, side, baking, dessert) and of each kitchen
static uint16_t kind_col(int k)
{
    static const uint8_t C[5][3] = {{232, 120, 66}, {214, 76, 62}, {126, 176, 88}, {226, 172, 92}, {226, 124, 156}};
    return rgb(C[k % 5][0], C[k % 5][1], C[k % 5][2]);
}
static uint16_t kitchen_col(int k)
{
    return hsv((k * 37 + 18) % 360, 150, 220);
}

// ---------------------------------------------------------------- the background
static void bg_draw(void)
{
    // a warm dark gradient: lighter at the top, a little red in the middle
    for (int y = 0; y < gfx_h; y++) {
        const int t = y * 255 / (gfx_h > 1 ? gfx_h - 1 : 1);
        const int r = 40 - t * 18 / 255, g = 30 - t * 14 / 255, b = 26 - t * 12 / 255;
        gfx_fill_rect(0, y, gfx_w, 1, rgb((uint8_t)r, (uint8_t)g, (uint8_t)b));
    }
}
// a box of the clip area: darker by alpha a (0..32) toward col
static void shade_rect(int x, int y, int w, int h, uint16_t col, int a)
{
    int x0 = x < s_cx0 ? s_cx0 : x, y0 = y < s_cy0 ? s_cy0 : y;
    int x1 = x + w > s_cx1 ? s_cx1 : x + w, y1 = y + h > s_cy1 ? s_cy1 : y + h;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = g_fb + (size_t)yy * gfx_w;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = px_blend(row[xx], col, a);
        }
    }
}
// a vertical shade: alpha a0 at the top row to a1 at the bottom row (0..32)
static void shade_v(int x, int y, int w, int h, uint16_t col, int a0, int a1)
{
    for (int j = 0; j < h; j++) {
        const int yy = y + j;
        if (yy < s_cy0 || yy >= s_cy1) {
            continue;
        }
        const int a = a0 + (a1 - a0) * j / (h > 1 ? h - 1 : 1);
        if (a <= 0) {
            continue;
        }
        uint16_t *row = g_fb + (size_t)yy * gfx_w;
        const int x0 = x < s_cx0 ? s_cx0 : x, x1 = x + w > s_cx1 ? s_cx1 : x + w;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = a >= 32 ? col : px_blend(row[xx], col, a);
        }
    }
}
// a horizontal shade: alpha a0 at the left column to a1 at the right column
static void shade_h(int x, int y, int w, int h, uint16_t col, int a0, int a1)
{
    const int x0 = x < s_cx0 ? s_cx0 : x, x1 = x + w > s_cx1 ? s_cx1 : x + w;
    const int y0 = y < s_cy0 ? s_cy0 : y, y1 = y + h > s_cy1 ? s_cy1 : y + h;
    for (int xx = x0; xx < x1; xx++) {
        const int a = a0 + (a1 - a0) * (xx - x) / (w > 1 ? w - 1 : 1);
        if (a <= 0) {
            continue;
        }
        for (int yy = y0; yy < y1; yy++) {
            uint16_t *p = g_fb + (size_t)yy * gfx_w + xx;
            *p = a >= 32 ? col : px_blend(*p, col, a);
        }
    }
}

// ---------------------------------------------------------------- the pictures
// the inset of a round corner of radius r at row j (0 = the edge row), in 1/16 px
static int corner_in16(int r, int j)
{
    if (j >= r) {
        return 0;
    }
    const float d = (float)r - (float)j - 0.5f;
    float s = (float)r * r - d * d;
    float q = s > 0 ? s : 0;
    // a square root by Newton (no call into the firmware)
    float x = q > 1 ? q * 0.5f : 1;
    for (int k = 0; k < 6; k++) {
        x = 0.5f * (x + q / x);
    }
    return (int)(((float)r - x) * 16.0f);
}
// a filled box with round corners (soft edges) inside the clip box; alpha 0..32
static void rr_fill(int x, int y, int w, int h, int r, uint16_t col, int alpha)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    if (r > w / 2) {
        r = w / 2;
    }
    if (r > h / 2) {
        r = h / 2;
    }
    for (int j = 0; j < h; j++) {
        const int yy = y + j;
        if (yy < s_cy0 || yy >= s_cy1) {
            continue;
        }
        const int in16 = r ? (j < r ? corner_in16(r, j) : (h - 1 - j < r ? corner_in16(r, h - 1 - j) : 0)) : 0;
        const int in = in16 >> 4, frac = in16 & 15;
        int a0 = x + in, a1 = x + w - in;
        uint16_t *row = g_fb + (size_t)yy * gfx_w;
        if (in16 && frac) {
            const int ea = alpha * (16 - frac) / 16;
            if (a0 - 1 >= s_cx0 && a0 - 1 < s_cx1) {
                row[a0 - 1] = px_blend(row[a0 - 1], col, ea);
            }
            if (a1 >= s_cx0 && a1 < s_cx1) {
                row[a1] = px_blend(row[a1], col, ea);
            }
        }
        if (a0 < s_cx0) {
            a0 = s_cx0;
        }
        if (a1 > s_cx1) {
            a1 = s_cx1;
        }
        if (alpha >= 32) {
            for (int xx = a0; xx < a1; xx++) {
                row[xx] = col;
            }
        } else {
            for (int xx = a0; xx < a1; xx++) {
                row[xx] = px_blend(row[xx], col, alpha);
            }
        }
    }
}
static inline void rr(int x, int y, int w, int h, int r, uint16_t col)
{
    rr_fill(x, y, w, h, r, col, 32);
}
static inline void circ(int cx, int cy, int r, uint16_t col, int alpha)
{
    rr_fill(cx - r, cy - r, 2 * r, 2 * r, r, col, alpha);
}

// the part (sx, sy, w, h) of picture p at (x, y); r = the radius of the corners (0 = square); alpha 0..32
static void pic_draw_part(const pic_t *p, int x, int y, int sx, int sy, int w, int h, int r, int alpha)
{
    if (!p || !p->px) {
        return;
    }
    if (sx < 0) {
        x -= sx;
        w += sx;
        sx = 0;
    }
    if (sy < 0) {
        y -= sy;
        h += sy;
        sy = 0;
    }
    if (sx + w > p->w) {
        w = p->w - sx;
    }
    if (sy + h > p->h) {
        h = p->h - sy;
    }
    for (int j = 0; j < h; j++) {
        const int yy = y + j;
        if (yy < s_cy0 || yy >= s_cy1) {
            continue;
        }
        const int in16 = r ? (j < r ? corner_in16(r, j) : (h - 1 - j < r ? corner_in16(r, h - 1 - j) : 0)) : 0;
        const int in = in16 >> 4, frac = in16 & 15;
        int a0 = x + in, a1 = x + w - in;
        const uint16_t *src = p->px + (size_t)(sy + j) * p->w + sx - x;
        uint16_t *row = g_fb + (size_t)yy * gfx_w;
        // the soft pixel at each end of a corner row
        if (in16 && frac) {
            const int ea = alpha * (16 - frac) / 16;
            if (a0 - 1 >= s_cx0 && a0 - 1 < s_cx1 && a0 - 1 >= x) {
                row[a0 - 1] = px_blend(row[a0 - 1], src[a0 - 1], ea);
            }
            if (a1 >= s_cx0 && a1 < s_cx1 && a1 < x + w) {
                row[a1] = px_blend(row[a1], src[a1], ea);
            }
        }
        if (a0 < s_cx0) {
            a0 = s_cx0;
        }
        if (a1 > s_cx1) {
            a1 = s_cx1;
        }
        if (a1 <= a0) {
            continue;
        }
        if (alpha >= 32) {
            memcpy(row + a0, src + a0, (size_t)(a1 - a0) * 2);
        } else {
            for (int xx = a0; xx < a1; xx++) {
                row[xx] = px_blend(row[xx], src[xx], alpha);
            }
        }
    }
}
static void pic_draw(const pic_t *p, int x, int y, int r, int alpha)
{
    if (p) {
        pic_draw_part(p, x, y, 0, 0, p->w, p->h, r, alpha);
    }
}
// a box of soft round corners in the kind colour while the picture loads (or when the pack has none)
static void pic_hole(int x, int y, int w, int h, int r, int kind, int64_t now)
{
    const uint16_t c = ui_mix(C_CARD, kind_col(kind), 60);
    rr(x, y, w, h, r, c);
    // a slow light band (it shows that the picture comes)
    const int bx = x + (int)((now / 6) % (w + 120)) - 60;
    const int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1;
    clip_set(x + r / 2 > c0 ? x + r / 2 : c0, y + 2 > c1 ? y + 2 : c1, x + w - r / 2 < c2 ? x + w - r / 2 : c2,
             y + h - 2 < c3 ? y + h - 2 : c3);
    shade_h(bx, y + 2, 30, h - 4, C_ACC2, 0, 5);
    shade_h(bx + 30, y + 2, 30, h - 4, C_ACC2, 5, 0);
    s_cx0 = c0;
    s_cy0 = c1;
    s_cx1 = c2;
    s_cy1 = c3;
}

// ---------------------------------------------------------------- the icons (masks of distance shapes)
enum {
    IC_SEARCH,
    IC_BASKET,
    IC_HEART,
    IC_HEART_O,
    IC_TIMER,
    IC_BACK,  // an arrow to the right (back in a Hebrew screen)
    IC_PLUS,
    IC_MINUS,
    IC_PLAY,  // a triangle to the left (forward in a Hebrew screen)
    IC_CHECK,
    IC_CLOSE,
    IC_LIST,
    IC_POT,
    IC_CLOCK,
    IC_PEOPLE,
    IC_FLAME,
    IC_GRID,
    IC_GLOBE,
    IC_BKSP,
    IC_TRASH,
    IC_CHEV_L,
    IC_CHEV_R,
    IC_N
};
static float sd_len(float x, float y)
{
    float q = x * x + y * y;
    if (q <= 0) {
        return 0;
    }
    float r = q > 1 ? q * 0.5f : 1;
    for (int k = 0; k < 5; k++) {
        r = 0.5f * (r + q / r);
    }
    return r;
}
static float sd_seg(float px, float py, float ax, float ay, float bx, float by, float r)
{
    const float pax = px - ax, pay = py - ay, bax = bx - ax, bay = by - ay;
    float h = (pax * bax + pay * bay) / (bax * bax + bay * bay);
    h = h < 0 ? 0 : h > 1 ? 1 : h;
    return sd_len(pax - bax * h, pay - bay * h) - r;
}
static float sd_box(float px, float py, float cx, float cy, float hw, float hh, float r)
{
    float dx = (px < cx ? cx - px : px - cx) - hw + r, dy = (py < cy ? cy - py : py - cy) - hh + r;
    const float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
    const float in = dx > dy ? dx : dy;
    return sd_len(ox, oy) + (in < 0 ? in : 0) - r;
}
static inline float sd_min(float a, float b)
{
    return a < b ? a : b;
}
static inline float sd_ring(float px, float py, float cx, float cy, float r, float t)
{
    const float d = sd_len(px - cx, py - cy) - r;
    return (d < 0 ? -d : d) - t;
}
// the distance (in units of the icon box 0..1) of one icon at (u, v)
static float icon_sd(int id, float u, float v)
{
    const float T = 0.075f;  // the half width of a line
    switch (id) {
    case IC_SEARCH:
        return sd_min(sd_ring(u, v, 0.42f, 0.42f, 0.24f, T), sd_seg(u, v, 0.6f, 0.6f, 0.84f, 0.84f, T * 1.3f));
    case IC_BASKET: {
        float d = sd_box(u, v, 0.5f, 0.62f, 0.36f, 0.2f, 0.06f);
        const float cut = v - 0.42f;
        d = d > -cut ? d : -cut;  // (only below the rim)
        d = sd_min(d, sd_seg(u, v, 0.08f, 0.42f, 0.92f, 0.42f, T));
        d = sd_min(d, sd_seg(u, v, 0.3f, 0.4f, 0.42f, 0.14f, T * 0.8f));
        d = sd_min(d, sd_seg(u, v, 0.7f, 0.4f, 0.58f, 0.14f, T * 0.8f));
        return d;
    }
    case IC_HEART:
    case IC_HEART_O: {
        float d = sd_min(sd_len(u - 0.33f, v - 0.38f) - 0.2f, sd_len(u - 0.67f, v - 0.38f) - 0.2f);
        // the lower point: the area between two lines down to (0.5, 0.86)
        const float l = (u - 0.5f) * 0.85f + (v - 0.86f) * 0.53f, r2 = -(u - 0.5f) * 0.85f + (v - 0.86f) * 0.53f;
        float tri = l > r2 ? l : r2;
        const float top = 0.38f - v;
        tri = tri > top ? tri : top;
        d = sd_min(d, tri);
        return id == IC_HEART ? d : (d < 0 ? -d : d) - T * 0.8f;
    }
    case IC_TIMER:
        return sd_min(sd_min(sd_ring(u, v, 0.5f, 0.56f, 0.32f, T), sd_seg(u, v, 0.5f, 0.56f, 0.5f, 0.36f, T * 0.9f)),
                      sd_seg(u, v, 0.4f, 0.12f, 0.6f, 0.12f, T));
    case IC_BACK:
        return sd_min(sd_seg(u, v, 0.18f, 0.5f, 0.8f, 0.5f, T),
                      sd_min(sd_seg(u, v, 0.8f, 0.5f, 0.56f, 0.26f, T), sd_seg(u, v, 0.8f, 0.5f, 0.56f, 0.74f, T)));
    case IC_PLUS:
        return sd_min(sd_seg(u, v, 0.2f, 0.5f, 0.8f, 0.5f, T * 1.2f), sd_seg(u, v, 0.5f, 0.2f, 0.5f, 0.8f, T * 1.2f));
    case IC_MINUS:
        return sd_seg(u, v, 0.2f, 0.5f, 0.8f, 0.5f, T * 1.2f);
    case IC_PLAY: {
        // a round triangle to the left
        const float a = (u - 0.28f) * 0.5f - (v - 0.5f) * 0.866f, b = (u - 0.28f) * 0.5f + (v - 0.5f) * 0.866f;
        float d = -a > -b ? -a : -b;
        d = d > (u - 0.74f) ? d : (u - 0.74f);
        return d - 0.04f;
    }
    case IC_CHECK:
        return sd_min(sd_seg(u, v, 0.18f, 0.52f, 0.42f, 0.76f, T * 1.3f),
                      sd_seg(u, v, 0.42f, 0.76f, 0.84f, 0.26f, T * 1.3f));
    case IC_CLOSE:
        return sd_min(sd_seg(u, v, 0.24f, 0.24f, 0.76f, 0.76f, T * 1.2f),
                      sd_seg(u, v, 0.76f, 0.24f, 0.24f, 0.76f, T * 1.2f));
    case IC_LIST: {
        float d = 9;
        for (int k = 0; k < 3; k++) {
            const float y = 0.28f + k * 0.22f;
            d = sd_min(d, sd_seg(u, v, 0.18f, y, 0.66f, y, T));
            d = sd_min(d, sd_len(u - 0.82f, v - y) - 0.08f);
        }
        return d;
    }
    case IC_POT: {
        float d = sd_box(u, v, 0.5f, 0.64f, 0.36f, 0.2f, 0.12f);
        d = sd_min(d, sd_seg(u, v, 0.06f, 0.5f, 0.94f, 0.5f, T * 0.9f));
        d = sd_min(d, sd_seg(u, v, 0.36f, 0.32f, 0.36f, 0.12f, T * 0.6f));
        d = sd_min(d, sd_seg(u, v, 0.5f, 0.3f, 0.5f, 0.06f, T * 0.6f));
        d = sd_min(d, sd_seg(u, v, 0.64f, 0.32f, 0.64f, 0.12f, T * 0.6f));
        return d;
    }
    case IC_CLOCK:
        return sd_min(sd_ring(u, v, 0.5f, 0.5f, 0.36f, T),
                      sd_min(sd_seg(u, v, 0.5f, 0.5f, 0.5f, 0.28f, T), sd_seg(u, v, 0.5f, 0.5f, 0.66f, 0.58f, T)));
    case IC_PEOPLE:
        return sd_min(sd_len(u - 0.5f, v - 0.3f) - 0.17f, sd_box(u, v, 0.5f, 0.78f, 0.3f, 0.16f, 0.15f));
    case IC_FLAME: {
        float d = sd_min(sd_len(u - 0.5f, v - 0.64f) - 0.26f, sd_seg(u, v, 0.5f, 0.12f, 0.5f, 0.6f, 0.04f));
        const float a = (u - 0.5f) * 0.94f + (v - 0.14f) * 0.34f, b = -(u - 0.5f) * 0.94f + (v - 0.14f) * 0.34f;
        float tri = a > b ? a : b;
        tri = tri > (v - 0.66f) ? tri : (v - 0.66f);
        return sd_min(d, tri - 0.02f);
    }
    case IC_GRID: {
        float d = 9;
        for (int k = 0; k < 4; k++) {
            d = sd_min(d, sd_box(u, v, 0.3f + (k & 1) * 0.4f, 0.3f + (k >> 1) * 0.4f, 0.15f, 0.15f, 0.05f));
        }
        return d;
    }
    case IC_GLOBE: {
        float d = sd_ring(u, v, 0.5f, 0.5f, 0.36f, T * 0.8f);
        d = sd_min(d, sd_seg(u, v, 0.14f, 0.5f, 0.86f, 0.5f, T * 0.7f));
        const float e = sd_len((u - 0.5f) * 2.4f, v - 0.5f) - 0.36f;
        d = sd_min(d, (e < 0 ? -e : e) * 0.45f - T * 0.6f);
        return d;
    }
    case IC_BKSP: {
        float d = sd_box(u, v, 0.58f, 0.5f, 0.3f, 0.24f, 0.06f);
        const float a = (u - 0.08f) * 0.6f - (v - 0.5f) * 0.8f, b = (u - 0.08f) * 0.6f + (v - 0.5f) * 0.8f;
        float tri = -a > -b ? -a : -b;
        tri = tri > (u - 0.4f) ? tri : (u - 0.4f);
        d = sd_min(d, tri);
        d = (d < 0 ? -d : d) - T * 0.7f;
        d = sd_min(d, sd_seg(u, v, 0.5f, 0.38f, 0.7f, 0.62f, T * 0.7f));
        return sd_min(d, sd_seg(u, v, 0.7f, 0.38f, 0.5f, 0.62f, T * 0.7f));
    }
    case IC_TRASH: {
        float d = sd_box(u, v, 0.5f, 0.6f, 0.26f, 0.28f, 0.05f);
        d = (d < 0 ? -d : d) - T * 0.8f;
        d = sd_min(d, sd_seg(u, v, 0.14f, 0.24f, 0.86f, 0.24f, T));
        return sd_min(d, sd_seg(u, v, 0.4f, 0.12f, 0.6f, 0.12f, T));
    }
    case IC_CHEV_L:
        return sd_min(sd_seg(u, v, 0.62f, 0.2f, 0.34f, 0.5f, T * 1.3f),
                      sd_seg(u, v, 0.34f, 0.5f, 0.62f, 0.8f, T * 1.3f));
    case IC_CHEV_R:
        return sd_min(sd_seg(u, v, 0.38f, 0.2f, 0.66f, 0.5f, T * 1.3f),
                      sd_seg(u, v, 0.66f, 0.5f, 0.38f, 0.8f, T * 1.3f));
    default:
        return 1;
    }
}
typedef struct {
    uint8_t *a;  // s x s alpha 0..32
    int s;
} icon_t;
#define ICON_SIZES 4
static icon_t s_icon[IC_N][ICON_SIZES];
static void icons_free(void)
{
    for (int i = 0; i < IC_N; i++) {
        for (int k = 0; k < ICON_SIZES; k++) {
            heap_caps_free(s_icon[i][k].a);
        }
    }
    memset(s_icon, 0, sizeof s_icon);
}
static const icon_t *icon_mask(int id, int s)
{
    for (int k = 0; k < ICON_SIZES; k++) {
        icon_t *ic = &s_icon[id][k];
        if (ic->a && ic->s == s) {
            return ic;
        }
        if (!ic->a) {
            ic->a = heap_caps_malloc((size_t)s * s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            if (!ic->a) {
                return NULL;
            }
            ic->s = s;
            const float px = 1.0f / s;
            for (int y = 0; y < s; y++) {
                for (int x = 0; x < s; x++) {
                    // a soft edge of one px
                    const float d = icon_sd(id, (x + 0.5f) * px, (y + 0.5f) * px) / px;
                    float c = 0.5f - d;
                    c = c < 0 ? 0 : c > 1 ? 1 : c;
                    ic->a[y * s + x] = (uint8_t)(c * 32.0f + 0.5f);
                }
            }
            return ic;
        }
    }
    return NULL;
}
// an icon of size s, centred at (cx, cy)
static void icon(int id, int cx, int cy, int s, uint16_t col)
{
    const icon_t *ic = icon_mask(id, s);
    if (!ic) {
        return;
    }
    const int x0 = cx - s / 2, y0 = cy - s / 2;
    for (int y = 0; y < s; y++) {
        const int yy = y0 + y;
        if (yy < s_cy0 || yy >= s_cy1) {
            continue;
        }
        uint16_t *row = g_fb + (size_t)yy * gfx_w;
        const uint8_t *a = ic->a + y * s;
        for (int x = 0; x < s; x++) {
            const int xx = x0 + x;
            if (a[x] && xx >= s_cx0 && xx < s_cx1) {
                row[xx] = a[x] >= 32 ? col : px_blend(row[xx], col, a[x]);
            }
        }
    }
}

// ---------------------------------------------------------------- the buttons
typedef struct {
    int16_t x, y, w, h;
} box_t;
static inline bool in_box(const box_t *b, int x, int y, int pad)
{
    return x >= b->x - pad && x < b->x + b->w + pad && y >= b->y - pad && y < b->y + b->h + pad;
}
static inline box_t bx(int x, int y, int w, int h)
{
    box_t b = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
    return b;
}
#ifdef RC_PROBE
// (the PC test: the touch targets of the last frame, for the fat-finger probe)
#define TGT_MAX 160
static box_t s_tgt[TGT_MAX];
static int s_ntgt;
static void tgt_add(const box_t *b)
{
    // (the part in the clip box: a touch outside the view of a list does not reach the list)
    const int x0 = b->x > s_cx0 ? b->x : s_cx0, y0 = b->y > s_cy0 ? b->y : s_cy0;
    const int x1 = b->x + b->w < s_cx1 ? b->x + b->w : s_cx1, y1 = b->y + b->h < s_cy1 ? b->y + b->h : s_cy1;
    if (s_ntgt < TGT_MAX && x1 - x0 > 4 && y1 - y0 > 4 && b->x > -400) {
        s_tgt[s_ntgt++] = bx(x0, y0, x1 - x0, y1 - y0);
    }
}
#else
#define tgt_add(b) ((void)0)
#endif
// the finger on a button now (it lights while the finger is down on it)
static int s_fx = -1000, s_fy = -1000;
static bool s_fdown;
static inline bool pressed(const box_t *b)
{
    return s_fdown && in_box(b, s_fx, s_fy, 0);
}
// a round button with an icon and an optional label (under the icon, or at its left when wide)
static void btn(const box_t *b, int ic, const char *label, uint16_t fill, uint16_t ink, const kfont_t *f)
{
    tgt_add(b);
    const bool p = pressed(b);
    const int r = b->h < b->w ? b->h / 2 : b->w / 2;
    rr(b->x, b->y + 2, b->w, b->h, r > 22 ? 22 : r, C_DARK);
    rr(b->x, b->y, b->w, b->h, r > 22 ? 22 : r, p ? ui_mix(fill, C_INK, 70) : fill);
    const int is = b->h * 11 / 20;
    if (!label || !*label) {
        icon(ic, b->x + b->w / 2, b->y + b->h / 2, is, ink);
        return;
    }
    if (ic < 0) {
        tx_line(f, b->x + b->w / 2, b->y + b->h / 2 + f->asc * 2 / 5, label, ink, 1);
        return;
    }
    // the icon at the right end, the label at its left (a Hebrew row)
    const int lw = tx_width(f, label), gap = 8;
    const int tot = is + gap + lw;
    const int xr = b->x + (b->w + tot) / 2;
    icon(ic, xr - is / 2, b->y + b->h / 2, is, ink);
    tx_line(f, xr - is - gap, b->y + b->h / 2 + f->asc * 2 / 5, label, ink, 0);
}
// a button with a label under its icon (a tall button of a side column)
static void btn_tall(const box_t *b, int ic, const char *label, uint16_t fill, uint16_t ink, const kfont_t *f)
{
    tgt_add(b);
    const bool p = pressed(b);
    rr(b->x, b->y + 2, b->w, b->h, 16, C_DARK);
    rr(b->x, b->y, b->w, b->h, 16, p ? ui_mix(fill, C_INK, 70) : fill);
    const int is = b->h * 9 / 20;
    icon(ic, b->x + b->w / 2, b->y + b->h * 2 / 5, is, ink);
    tx_line(f, b->x + b->w / 2, b->y + b->h - 8, label, ink, 1);
}
// a small round badge with a number (the count of the shop list)
static void badge(int cx, int cy, int n)
{
    char b[8];
    snprintf(b, sizeof b, "%d", n);
    const int w = tx_width(&RF_S, b) + 12;
    rr(cx - w / 2, cy - 10, w < 20 ? 20 : w, 20, 10, C_RED);
    tx_line(&RF_S, cx + (w < 20 ? 20 - w : 0) / 2, cy + 5, b, C_INK, 1);
}
// a hold ring: the part of the circle of a long press (t 0..1)
static void hold_ring(int cx, int cy, int r, float t)
{
    const int segs = 48, on = (int)(t * segs);
    for (int i = 0; i < on; i++) {
        const float a = -1.5708f + 6.2832f * i / segs;
        circ(cx + (int)(fcos(a) * r), cy + (int)(fsin(a) * r), 4, C_ACC, 32);
    }
}
