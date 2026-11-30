// qeng, the quest engine of the 2D quests (one copy of the code that they share): the sky and the far city: a cache
// bigger than the screen, drawn one time for each place, time and line of roofs; each frame copies a window of it.
// Memory: the cache s_bg (BG_W x BG_H x 2 bytes, PSRAM, from the first use) and 40 stars.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The
// names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its
// own copy with its own values.
#define BG_MX 64
#define BG_MY 24
#define BG_W  (SW + 2 * BG_MX)
#define BG_H  (SH + 2 * BG_MY)
static uint16_t *s_bg;
static int s_bg_key = -1;  // the key of the cache now (-1: none)
static bool s_bg_lcd;      // the cache is in the LCD byte order
typedef struct {
    float u, v, b;
} star_t;
static star_t s_star[40];
static void far_row(float base, float hmin, float hmax, float seed, kc_t c, kc_t win, int wina, bool roofs)
{
    float x = -10;
    for (int i = 0; x < BG_W + 10; i++) {
        float w = 26 + hashf(seed + i * 1.37f) * 46, h = hmin + hashf(seed + i * 2.11f) * (hmax - hmin);
        rect(x, base - h, w + 1, h + SH, c);
        if (roofs) {
            // the roof things of the city: water heaters and their panels, antennas
            float r = hashf(seed + i * 3.3f);
            if (r < 0.45f) {
                rect(x + w * 0.3f, base - h - 6, 9, 5, c);
                ell(x + w * 0.3f, base - h - 3.5f, 2.5f, 2.5f, c);
                float pn[8] = {x + w * 0.5f,      base - h,     x + w * 0.5f + 12, base - h - 7,
                               x + w * 0.5f + 14, base - h - 5, x + w * 0.5f + 2,  base - h + 1};
                poly(pn, 4, c);
            } else if (r < 0.65f) {
                seg(x + w * 0.7f, base - h, x + w * 0.7f, base - h - 14, 1.2f, c);
                seg(x + w * 0.7f - 4, base - h - 10, x + w * 0.7f + 4, base - h - 10, 1, c);
            }
        }
        if (wina > 0) {
            for (float wy = base - h + 6; wy < base - 4; wy += 7) {
                for (float wx = x + 4; wx < x + w - 4; wx += 6) {
                    if (hashf(wx * 0.37f + wy * 1.91f + seed) < 0.33f) {
                        set_pm(PM_ALPHA, win, wina);
                        float p[8] = {wx, wy, wx + 2, wy, wx + 2, wy + 2, wx, wy + 2};
                        fill_s(p, 4);
                    }
                }
            }
        }
        x += w + 2 + hashf(seed + i * 5.7f) * 10;
    }
}
static void bg_make(float horizon, bool indoor)
{
    if (!s_bg) {
        s_bg = heap_caps_malloc(BG_W * BG_H * 2, MALLOC_CAP_SPIRAM);
    }
    if (!s_bg) {
        return;
    }
    uint16_t *fb = s_fb;
    bool rec = s_rec;
    int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1, r0 = s_row0, sh = s_sh;
    mat_t m = M;
    s_rec = false;
    s_row0 = 0;
    s_sh = 0;
    s_fb = s_bg;
    s_st = BG_W;
    s_cx0 = 0;
    s_cy0 = 0;
    s_cx1 = BG_W;
    s_cy1 = BG_H;
    M = (mat_t){1, 0, 0, 1, 0, 0};
    float night = clampf(s_tod - 1, 0, 1), dusk = s_tod <= 1 ? s_tod : 2 - s_tod;
    for (int y = 0; y < BG_H; y++) {
        float t = clampf((float)(y - BG_MY) / (horizon + 8), 0, 1);
        set_pm(PM_SOLID, mix(C_SKY, C_SKY2, (uint32_t)(powf(t, 1.4f) * 255)), 255);
        span(RC, y, 0, BG_W);
    }
    float hy = horizon + BG_MY;
    // the sun: high in the afternoon, low and big at dusk; the moon at night
    if (night < 0.5f) {
        float sx = BG_MX + SW * lerpf(0.8f, 0.66f, dusk), sy = lerpf(hy * 0.32f, hy * 0.86f, dusk),
              sr = SH * lerpf(0.085f, 0.13f, dusk);
        r_glow_s(RC, sx, sy, sr * lerpf(4.5f, 7, dusk), C_SUN, (int)lerpf(70, 150, dusk));
        ell(sx, sy, sr, sr, C_SUN);
        ell_a(sx - sr * 0.3f, sy - sr * 0.3f, sr * 0.55f, sr * 0.55f, C_WHITE, (int)lerpf(90, 30, dusk));
        if (dusk > 0.3f) {  // the haze bands across a low sun
            for (int k = 0; k < 3; k++) {
                float y = sy - sr * 0.4f + k * sr * 0.45f;
                rect(sx - sr * 2.4f, y, sr * 4.8f, 1.6f + k * 0.6f, mix(C_SUN, C_SKY2, 120));
            }
        }
    } else {
        float mx = BG_MX + SW * 0.24f, my = hy * 0.28f, mr = SH * 0.05f;
        r_glow_s(RC, mx, my, mr * 5, C_SUN, 60);
        ell(mx, my, mr, mr, C_SUN);
        ell(mx + mr * 0.45f, my - mr * 0.15f, mr * 0.85f, mr * 0.85f, mix(C_SKY, C_SUN, 60));
        for (int i = 0; i < 40; i++) {
            const star_t *st = &s_star[i];
            float x = st->u * BG_W, y = st->v * hy * 0.8f;
            set_pm(PM_ALPHA, C_WHITE, (int)(200 * st->b));
            float p[8] = {x, y, x + 1.2f, y, x + 1.2f, y + 1.2f, x, y + 1.2f};
            fill_s(p, 4);
        }
    }
    if (!indoor) {
        // flat clouds: paper in the afternoon, lit from below at dusk, dark blue at night
        kc_t cc = night > 0.5f ? mix(C_SKY, C_SHADE, 90) : mix(C_PAPER, C_CORAL, (uint32_t)(dusk * 110));
        int ca = night > 0.5f ? 150 : (int)lerpf(150, 200, dusk);
        for (int i = 0; i < 4; i++) {
            float cx = BG_W * (0.12f + 0.27f * i + 0.08f * hashf(i * 3.1f)),
                  cy = hy * (0.18f + 0.22f * hashf(i * 7.3f)), w = 40 + 50 * hashf(i * 1.7f);
            ell_a(cx, cy, w, 6 + 3 * hashf(i), cc, ca);
            ell_a(cx - w * 0.3f, cy - 5, w * 0.45f, 7, cc, ca);
            ell_a(cx + w * 0.25f, cy - 4, w * 0.35f, 6, cc, ca);
        }
        // the far towers (round, triangle, square) and the cranes, in the haze
        kc_t far = mix(C_SHADE, C_SKY2, 170), near = mix(C_SHADE, C_SKY2, 100);
        if (night > 0.5f) {
            far = mix(C_DEEP, C_SKY2, 70);
            near = mix(C_DEEP, C_SKY2, 30);
        }
        float tx = BG_MX + SW * 0.86f;
        float tw0 = 9, th0 = 64;
        ell(tx, hy - th0, tw0, 3, far);
        rect(tx - tw0, hy - th0, tw0 * 2, th0 + 30, far);
        float tri[6] = {tx + 16, hy - 70, tx + 30, hy + 10, tx + 2, hy + 10};
        poly(tri, 3, far);
        rect(tx + 34, hy - 58, 16, 80, far);
        seg(BG_MX + SW * 0.2f, hy - 2, BG_MX + SW * 0.2f, hy - 52, 2, far);
        seg(BG_MX + SW * 0.2f - 14, hy - 50, BG_MX + SW * 0.2f + 30, hy - 50, 1.6f, far);
        seg(BG_MX + SW * 0.2f + 30, hy - 50, BG_MX + SW * 0.2f + 30, hy - 40, 0.8f, far);
        far_row(hy - 6, 6, 22, 11, far, C_WIN, night > 0.5f ? 150 : 0, false);
        far_row(hy + 4, 4, 26, 37, near, C_WIN, night > 0.5f ? 190 : (int)(dusk * 60), true);
    }
    s_fb = fb;
    s_st = SW;
    s_rec = rec;
    s_row0 = r0;
    s_sh = sh;
    M = m;
    s_cx0 = c0;
    s_cy0 = c1;
    s_cx1 = c2;
    s_cy1 = c3;
}
static void r_bg(rc_t *RC, int dx, int dy)
{
    if (s_cx1 <= s_cx0 || s_cy1 <= s_cy0) {
        return;  // (a window that is off the screen)
    }
    for (int y = s_cy0; y < s_cy1; y++) {
        memcpy(PX(s_cx0, y), &s_bg[(y + BG_MY - dy) * BG_W + BG_MX - dx + s_cx0], (size_t)(s_cx1 - s_cx0) * 2);
    }
}
static void r_sky(rc_t *RC, kc_t c0, kc_t c1)
{
    for (int y = s_cy0; y < s_cy1; y++) {
        set_pm(PM_SOLID, mix(c0, c1, (uint32_t)(y * 255 / SH)), 255);
        span(RC, y, s_cx0, s_cx1);
    }
}
static void sky_bg(int key, float horizon, bool indoor, float skyline)
{
    // the roofs of the place cover all below its sky line: copy only the rows above it
    int cy1 = s_cy1;
    if (skyline < 0) {
        float sx, sy;
        bool w = s_warp;
        s_warp = false;
        layer(1);
        xf(0, skyline, &sx, &sy);
        s_warp = w;
        int lim = (int)ceilf(sy) + 2;
        if (lim < s_cy1) {
            s_cy1 = lim < s_cy0 ? s_cy0 : lim;
        }
    }
    key = key * 64 + (int)(s_tod * 10) * 2 + (indoor ? 1 : 0);
    if (s_bg_key != key || s_bg_lcd != s_lcdo) {
        bg_make(horizon, indoor);
        s_bg_key = key;
        s_bg_lcd = s_lcdo;
    }
    if (!s_bg) {
        if (!s_rec) {
            r_sky(RC, C_SKY, C_SKY2);
            s_cy1 = cy1;
            return;
        }
        dl_t *d = dl_new(DL_SKY, 0, (float)s_cy0, (float)s_cy1);
        if (d) {
            d->i[0] = C_SKY;
            d->i[1] = C_SKY2;
        }
        s_cy1 = cy1;
        return;
    }
    int dx = (int)clampf(-0.12f * C_s0 * (C.x - C_ax), -BG_MX, BG_MX),
        dy = (int)clampf(-0.12f * C_s0 * (C.y - C_ay), -BG_MY, BG_MY);
    if (!s_rec) {
        r_bg(RC, dx, dy);
        s_cy1 = cy1;
        return;
    }
    if (s_cy1 > s_cy0) {
        dl_t *d = dl_new(DL_BG, 0, (float)s_cy0, (float)s_cy1);
        if (d) {
            d->i[0] = dx;
            d->i[1] = dy;
        }
    }
    s_cy1 = cy1;
}
