// THE ROUND VIEW OF PONG (the round panels: app_t.round = APP_ROUND_HI; the AMOLED-1.75C 466 x 466, the Watcher
// 412 x 412). The game draws its court in the frame of the CoreS3 (SCR_W x SCR_H) into a PSRAM buffer: rv_begin()
// points g_fb, gfx_w and gfx_h to it, rv_end() points them back and puts the frame in the middle of the circle at the
// scale of a square view of RV_S px (1.29 times on the 1.75C: the nearest source pixel). The frame is as wide as the
// circle lets it be (only its far corners, the dark goal strips, are out of it); out of the frame the circle shows
// the nearest edge pixel of the frame, at half its light (the court goes on to the edge of the glass).
// rv_pt() changes a touch point of the panel frame to a point of the frame of the game.
#if BOARD_ROUND
// the round court of the play (pong_rc.inc): its circle in the frame of the game; the play draws it on the panel
#define RC_CX 160
#define RC_CY 120
#define RC_R  120
static bool rv_court;  // true while the panel shows the round court (the touch goes to the court)
#define RV_S    360
#define RV_MAXD 480
#define RV_OX   ((RV_S - SCR_W) / 2)  // the frame in the square view
#define RV_OY   ((RV_S - SCR_H) / 2)
static uint16_t *rv_fb, *rv_real;  // the frame of the game (PSRAM); the frame of the panel while the game draws
static int rv_rw, rv_rh;           // the size of the frame of the panel
static int rv_d;                   // the size of the tables below (0 = none yet)
static int16_t rv_xi[RV_MAXD], rv_yi[RV_MAXD], rv_x0[RV_MAXD], rv_x1[RV_MAXD];  // the source; the circle span

// the scale of the view on the panel (x 256)
static inline int rv_k(void)
{
    int d = rv_real ? rv_rw : gfx_w;
    return d * 256 / RV_S;
}

// a point of the panel frame (a touch) to a point of the frame of the game
static inline void rv_pt(int *x, int *y)
{
    if (rv_court && gfx_w > 0) {
        *x = *x * 2 * RC_R / gfx_w + RC_CX - RC_R;
        *y = *y * 2 * RC_R / gfx_w + RC_CY - RC_R;
        return;
    }
    int k = rv_k();
    if (k <= 0) {
        return;
    }
    *x = *x * 256 / k - RV_OX;
    *y = *y * 256 / k - RV_OY;
}

// a point of the frame of the game to a point of the panel frame
static inline int rv_fx(int x)
{
    return (x + RV_OX) * rv_k() / 256;
}
static inline int rv_fy(int y)
{
    return (y + RV_OY) * rv_k() / 256;
}

// the game draws into its frame now (false: no memory: the frame is dark)
static bool rv_begin(void)
{
    if (!rv_fb) {
        rv_fb = heap_caps_malloc((size_t)SCR_W * SCR_H * 2, MALLOC_CAP_SPIRAM);
    }
    if (!rv_fb) {
        gfx_fill(0);
        return false;
    }
    rv_real = g_fb;
    rv_rw = gfx_w;
    rv_rh = gfx_h;
    g_fb = rv_fb;
    gfx_w = SCR_W;
    gfx_h = SCR_H;
    gfx_clip_reset();
    return true;
}

static void rv_tables(int d)
{
    for (int i = 0; i < d; i++) {
        int s = i * RV_S / d;
        rv_xi[i] = (int16_t)(s - RV_OX);  // (out of the frame: < 0 or >= SCR_W)
        rv_yi[i] = (int16_t)(s - RV_OY);
    }
    float r = d * 0.5f + 1;  // (+1: each pixel that shows is painted)
    for (int y = 0; y < d; y++) {
        float dy = y + 0.5f - d * 0.5f, h = r * r - dy * dy;
        float hw = h > 0 ? sqrtf(h) : 0;
        int x0 = (int)floorf(d * 0.5f - hw), x1 = (int)ceilf(d * 0.5f + hw);
        rv_x0[y] = (int16_t)(x0 < 0 ? 0 : x0);
        rv_x1[y] = (int16_t)(x1 > d ? d : x1);
    }
    rv_d = d;
}

// the frame of the panel again; the frame of the game in the circle, its edge pixels round it
static void rv_end(void)
{
    if (!rv_real) {
        return;
    }
    g_fb = rv_real;
    gfx_w = rv_rw;
    gfx_h = rv_rh;
    rv_real = NULL;
    gfx_clip_reset();
    int d = gfx_w < gfx_h ? gfx_w : gfx_h;
    if (d > RV_MAXD) {
        d = RV_MAXD;
    }
    if (d != rv_d) {
        rv_tables(d);
    }
    for (int y = 0; y < d; y++) {
        uint16_t *dst = g_fb + (size_t)y * gfx_w;
        int sy = rv_yi[y], x0 = rv_x0[y], x1 = rv_x1[y];
        bool out = sy < 0 || sy >= SCR_H;
        const uint16_t *a = rv_fb + (size_t)(sy < 0 ? 0 : sy >= SCR_H ? SCR_H - 1 : sy) * SCR_W;
        for (int x = x0; x < x1; x++) {
            int sx = rv_xi[x];
            if (!out && sx >= 0 && sx < SCR_W) {
                dst[x] = a[sx];
            } else {
                uint16_t c = a[sx < 0 ? 0 : sx >= SCR_W ? SCR_W - 1 : sx];
                c = (uint16_t)((c >> 8) | (c << 8));
                c = (uint16_t)((c & 0xF7DE) >> 1);
                dst[x] = (uint16_t)((c >> 8) | (c << 8));
            }
        }
    }
}

// the memory of the frame back (at the leave of the app)
static void rv_free(void)
{
    if (rv_real) {
        rv_end();
    }
    heap_caps_free(rv_fb);
    rv_fb = NULL;
}
#endif
