// WINE HELPER: the layout of each frame (from gfx_w, gfx_h and the round panel: never a board name), the colours,
// the targets of the touch and the header with the back key.

enum {
    LM_PORT,
    LM_LAND,
    LM_TAB,
    LM_ROUND
};
typedef struct {
    int mode;
    int W, H;
    int hdr;             // the height of the header
    int ax, ay, aw, ah;  // the area of the cards
    int hx, hy, hw, hh;  // the hero box at the side (hw = 0: the hero is the first block of the page)
    int px, py, pw, ph;  // the column of a page
    int backx, backy;    // the centre of the back key
    int bs;              // the size of the back key
    float aspect;        // the best aspect of a card
    int r;               // the radius of the corners
} wn_lay_t;
static wn_lay_t L;

// the colours of the app (a wine bar at night)
static const uint8_t BG0[3] = {26, 10, 18}, BG1[3] = {44, 16, 26};
#define C_TEXT   rgb(244, 234, 220)
#define C_DIM    rgb(190, 170, 160)
#define C_ACCENT rgb(232, 182, 96)
#define C_WINE   rgb(150, 26, 52)
#define C_CARD   rgb(58, 24, 36)
#define C_LINE   rgb(96, 50, 64)
#define C_NOTE   rgb(78, 52, 20)

static void wn_layout(void)
{
    memset(&L, 0, sizeof L);
    L.W = gfx_w;
    L.H = gfx_h;
    L.r = 10;
    if (gfx_round()) {
        int W = gfx_w;  // 466 (the 1.75C) or 412 (the Watcher): the layout of 466, scaled
        L.mode = LM_ROUND;
        L.hdr = W * 100 / 466;
        L.ax = W * 74 / 466;
        L.ay = W * 104 / 466;
        L.aw = W - 2 * L.ax;
        L.ah = W * 272 / 466;
        L.px = W * 72 / 466;
        L.py = W * 92 / 466;
        L.pw = W - 2 * L.px;
        L.ph = W * 314 / 466;
        L.backx = W * 40 / 466;
        L.backy = gfx_h / 2;
        L.bs = 48;
        L.aspect = 1.15f;
        L.r = 14;
    } else if (gfx_w < gfx_h) {  // the bar in portrait (172 x 640)
        L.mode = LM_PORT;
        L.hdr = 104;
        L.ax = 6;
        L.ay = L.hdr + 2;
        L.aw = gfx_w - 12;
        L.ah = gfx_h - L.ay - 8;
        L.px = 0;
        L.py = 48;
        L.pw = gfx_w;
        L.ph = gfx_h - L.py;
        L.backx = 24;
        L.backy = 24;
        L.bs = 46;
        L.aspect = 0.95f;
    } else if (gfx_w >= 600 && gfx_h >= 300) {  // the tablet frame (640 x 360)
        L.mode = LM_TAB;
        L.hdr = 66;
        L.ax = 16;
        L.ay = L.hdr + 4;
        L.aw = gfx_w - 32;
        L.ah = gfx_h - L.ay - 14;
        L.hx = 0;
        L.hy = 56;
        L.hw = 300;
        L.hh = gfx_h - 56;
        L.px = 316;
        L.py = 56;
        L.pw = gfx_w - 316 - 12;
        L.ph = gfx_h - 56;
        L.backx = 32;
        L.backy = 30;
        L.bs = 52;
        L.aspect = 1.0f;
        L.r = 12;
    } else {  // the 320 x 240 frame
        L.mode = LM_LAND;
        L.hdr = 46;
        L.ax = 6;
        L.ay = L.hdr;
        L.aw = gfx_w - 12;
        L.ah = gfx_h - L.ay - 6;
        L.hx = 0;
        L.hy = 44;
        L.hw = 132;
        L.hh = gfx_h - 44;
        L.px = 138;
        L.py = 44;
        L.pw = gfx_w - 138 - 4;
        L.ph = gfx_h - 44;
        L.backx = 23;
        L.backy = 22;
        L.bs = 44;
        L.aspect = 1.45f;
        L.r = 8;
    }
    if (s_he && L.hw) {  // Hebrew: the photo at the right, the text at the left
        L.hx = L.W - L.hw;
        L.px = L.W - L.px - L.pw;
    }
}

// ---- the targets of the touch (made by each render, read by input) ----
#define WN_NHIT 48
typedef struct {
    int16_t x, y, w, h;
    uint8_t act;
    int16_t arg;
} wn_hit_t;
static wn_hit_t s_hit[WN_NHIT];
static int s_nhit;
static int s_press = -1;  // the target under the finger (the press look)
static int s_press_act = -1, s_press_arg;

static void wn_hit(int x, int y, int w, int h, int act, int arg)
{
    if (s_nhit < WN_NHIT) {
        s_hit[s_nhit++] = (wn_hit_t){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (uint8_t)act, (int16_t)arg};
    }
}
static bool wn_pressed(int act, int arg)
{
    return s_press_act == act && s_press_arg == arg;
}
// the target at (x, y): inside a box, or the nearest box within 8 px (a fat finger)
static int wn_hit_at(int x, int y)
{
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < s_nhit; i++) {
        const wn_hit_t *h = &s_hit[i];
        int dx = x < h->x ? h->x - x : x >= h->x + h->w ? x - (h->x + h->w - 1) : 0;
        int dy = y < h->y ? h->y - y : y >= h->y + h->h ? y - (h->y + h->h - 1) : 0;
        int d = dx * dx + dy * dy;
        if (d <= 64 && d <= bd) {  // (the last one wins: the header is drawn after the page)
            bd = d;
            best = i;
        }
    }
    return best;
}

// the background of the app: a dark wine gradient with a soft warm light and dark edges, made once for the frame
// into PSRAM (a fine noise against bands of colour); each frame copies it
static uint16_t *s_bgbuf;
static int s_bgw, s_bgh;
static void wn_bg_free(void)
{
    if (s_bgbuf) {
        heap_caps_free(s_bgbuf);
        s_bgbuf = NULL;
    }
}
static void wn_bg_make(void)
{
    if (s_bgbuf && s_bgw == gfx_w && s_bgh == gfx_h) {
        return;
    }
    wn_bg_free();
    s_bgbuf = heap_caps_malloc((size_t)gfx_w * gfx_h * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_bgbuf) {
        return;
    }
    s_bgw = gfx_w;
    s_bgh = gfx_h;
    float cx = gfx_w * 0.5f, cy = gfx_h * (gfx_w < gfx_h ? 0.25f : 0.35f);
    float R = (gfx_w > gfx_h ? gfx_w : gfx_h) * 0.55f, iR2 = 1.0f / (R * R);
    float ex = 2.0f / gfx_w, ey = 2.0f / gfx_h;
    uint32_t seed = 12345;
    for (int y = 0; y < gfx_h; y++) {
        float v = (float)y / gfx_h;
        for (int x = 0; x < gfx_w; x++) {
            float dx = x - cx, dy = y - cy, d = (dx * dx + dy * dy) * iR2;
            float g = d < 1.0f ? (1.0f - d) * (1.0f - d) : 0;
            float vx = x * ex - 1.0f, vy = y * ey - 1.0f, vg = 1.0f - 0.35f * (vx * vx * 0.6f + vy * vy * 0.4f);
            seed = seed * 1664525u + 1013904223u;
            float n = ((int)(seed >> 24) - 128) * (1.6f / 256.0f);
            float r = (BG1[0] + (BG0[0] - BG1[0]) * v + 64 * g) * vg + n;
            float gg = (BG1[1] + (BG0[1] - BG1[1]) * v + 18 * g) * vg + n * 0.5f;
            float b = (BG1[2] + (BG0[2] - BG1[2]) * v + 30 * g) * vg + n;
            s_bgbuf[y * gfx_w + x] =
                    rgb((uint8_t)wn_clampf(r, 0, 255), (uint8_t)wn_clampf(gg, 0, 255), (uint8_t)wn_clampf(b, 0, 255));
        }
    }
}
static void wn_bg(float t)
{
    (void)t;
    wn_bg_make();
    if (s_bgbuf) {
        memcpy(g_fb, s_bgbuf, (size_t)gfx_w * gfx_h * 2);
    } else {
        wn_vgrad(0, 0, gfx_w, gfx_h, BG1, BG0);
    }
}

// the round panel: the half width of the circle at the row y, less a margin (0 out of the circle)
static int wn_chord(int y, int margin)
{
    float r = L.W * 0.5f - margin, dy = y + 0.5f - L.H * 0.5f, v = r * r - dy * dy;
    return v > 0 ? (int)sqrtf(v) : 0;
}
// the background again in the rows y0 .. y1 - 1 (it covers what a list drew there)
static void wn_bg_rows(int y0, int y1)
{
    if (y0 < 0) {
        y0 = 0;
    }
    if (y1 > gfx_h) {
        y1 = gfx_h;
    }
    if (s_bgbuf && y1 > y0) {
        memcpy(g_fb + y0 * gfx_w, s_bgbuf + y0 * gfx_w, (size_t)gfx_w * (y1 - y0) * 2);
    }
}

// a key with a round box and a text (or an icon)
static void wn_button(int x, int y, int w, int h, const char *txt, int act, int arg, bool main)
{
    bool pr = wn_pressed(act, arg);
    uint16_t fill = main ? (pr ? rgb(180, 44, 70) : C_WINE) : (pr ? rgb(90, 44, 60) : C_CARD);
    ui_rbox(x, y, w, h, h / 2 < 18 ? h / 2 : 18, fill, main ? rgb(220, 120, 130) : C_LINE, 2);
    static const kfont_t *const F[] = {&KF_BIG, &KF_TEXT, &KF_NAME, &KF_LABEL};
    const kfont_t *f = wn_fit(L.mode == LM_LAND ? F + 1 : F, L.mode == LM_LAND ? 3 : 4, txt, w - 16);
    wn_text_c(f, x + w / 2, y + h / 2 + f->asc / 2, txt, C_TEXT);
    wn_hit(x, y, w, h, act, arg);
}
static void wn_iconkey(int cx, int cy, int s, int icon, int act, int arg)
{
    bool pr = wn_pressed(act, arg);
    ui_circle(cx, cy, s / 2 - 2, pr ? rgb(110, 50, 66) : rgb(64, 28, 40), 255);
    ui_ring(cx, cy, s / 2 - 2, 2, C_LINE, 255);
    wn_icon(icon, cx, cy, s * 2 / 5, C_TEXT);
    wn_hit(cx - s / 2, cy - s / 2, s, s, act, arg);
}
