// WINE HELPER: the art that the app draws: a glass of each kind with the wine (its colour, a swirl, bubbles), a bottle
// of each shape, the pictures of the answers that have no photo (the colour, the weight, the sweetness, the price),
// the pictures of the tasting steps and the small icons.

typedef struct {
    float bh, rr, mr, tm, sc;  // the bowl height, the rim, the widest half width, its place, the size (of H)
} wn_gshape_t;
static const wn_gshape_t WN_GS[WN_NGLASS] = {
        {0.58f, 0.17f, 0.22f, 0.55f, 1.0f},    // BORDEAUX
        {0.52f, 0.16f, 0.30f, 0.62f, 1.0f},    // BURGUNDY
        {0.48f, 0.135f, 0.17f, 0.55f, 0.92f},  // WHITE
        {0.50f, 0.16f, 0.23f, 0.58f, 0.95f},   // BIGWHITE
        {0.62f, 0.085f, 0.12f, 0.42f, 1.0f},   // TULIP
        {0.42f, 0.11f, 0.15f, 0.55f, 0.78f},   // DESSERT
        {0.46f, 0.085f, 0.14f, 0.72f, 0.80f},  // COPITA
};

static float wn_clampf(float v, float a, float b)
{
    return v < a ? a : v > b ? b : v;
}
static float wn_sqrt(float v)
{
    return v > 0 ? sqrtf(v) : 0;
}
// the half width of the bowl at the depth t (0 = the rim, 1 = the bottom), in parts of H
static float wn_hw(const wn_gshape_t *g, float t)
{
    if (t < g->tm) {
        float u = t / g->tm;
        return g->rr + (g->mr - g->rr) * fsin(u * 1.5707963f);
    }
    float u = (t - g->tm) / (1.0f - g->tm);
    return g->mr * wn_sqrt(1.0f - u * u);
}
static uint16_t wn_shade(const uint8_t *c, float k)  // the colour c times k (0..2)
{
    float r = c[0] * k, g = c[1] * k, b = c[2] * k;
    return rgb((uint8_t)wn_clampf(r, 0, 255), (uint8_t)wn_clampf(g, 0, 255), (uint8_t)wn_clampf(b, 0, 255));
}

// a glass of the kind gl: the foot at (cx, base), the height H; wine = its colour (NULL: empty), fill = the depth of
// the wine surface in the bowl (0..1), swirl = 0..1, spark = bubbles, t = the time (s)
static void wn_glass(int cx, int base, int H, int gl, const uint8_t *wine, float fill, float swirl, bool spark, float t)
{
    const wn_gshape_t *g = &WN_GS[gl];
    float h = H * g->sc;
    int top = (int)(base - h), bh = (int)(h * g->bh);
    int stem_y = top + bh, foot_w = (int)(h * 0.20f);
    // the shadow on the table
    for (int j = -3; j <= 3; j++) {
        int w = (int)(foot_w * 1.3f * wn_sqrt(1.0f - j * j / 9.0f));
        wn_hspan(cx - w, cx + w, base + 2 + j, rgb(0, 0, 0), 60);
    }
    float sy = top + bh * fill;  // the surface (at rest)
    float ph = t * 3.2f, amp = swirl * bh * 0.10f, ibh = 1.0f / (float)bh;
    // the tables of one call: the surface over u = -1..1 (65 steps) and 64 shades of the wine (k = 0..2)
    float sur[66];
    float s1 = fsin(ph);
    for (int i = 0; i <= 65; i++) {
        float u = i / 32.0f - 1.0f;
        sur[i] = sy + amp * u * s1 + amp * 0.4f * fsin(ph * 2.0f + u * 3.0f);
    }
    uint16_t lut[64];
    if (wine) {
        for (int i = 0; i < 64; i++) {
            lut[i] = wn_shade(wine, i / 32.0f);
        }
    }
    const uint16_t GL = rgb(235, 240, 250);
    for (int y = top; y < stem_y; y++) {
        float dt = (float)(y - top) * ibh;
        float hwf = wn_hw(g, dt) * h;
        int hw = (int)hwf;
        if (hw < 1 || (unsigned)y >= (unsigned)gfx_h) {
            continue;
        }
        float frac = hwf - hw, ihw = 1.0f / hwf;  // (one division a row: a float division is a call in an app file)
        uint16_t *row = g_fb + y * gfx_w;
        for (int x = -hw; x <= hw; x++) {
            int px = cx + x;
            if ((unsigned)px >= (unsigned)gfx_w) {
                continue;
            }
            float u = (float)x * ihw;
            int si = (int)((u + 1.0f) * 32.0f);
            float surf = sur[si < 0 ? 0 : si > 65 ? 65 : si];
            if (wine && y >= surf) {
                // the wine: darker at the edges and at the bottom, a light streak on the left
                float k = 0.55f + 0.55f * (1.0f - u * u) - 0.25f * (y - surf) * ibh;
                float sp = u + 0.55f;
                k += 0.45f * (sp * sp < 0.012f ? 1.0f - sp * sp * 83.3f : 0);
                if (y < surf + 1.5f) {
                    k += 0.6f;  // the bright line of the surface
                }
                int ki = (int)(k * 32.0f);
                row[px] = lut[ki < 0 ? 0 : ki > 63 ? 63 : ki];
            } else {
                float sp = u + 0.6f;  // the light on the glass: a streak at the left (the faint fill only near it)
                if (sp * sp < 0.04f) {
                    int a = 14 + (sp * sp < 0.01f ? (int)(80 * (1.0f - sp * sp * 100.0f)) : 0);
                    row[px] = wn_blend(row[px], GL, a);
                }
            }
        }
        // the edges of the glass (soft)
        wn_px(cx - hw - 1, y, rgb(230, 236, 245), (int)(150 * frac));
        wn_px(cx + hw + 1, y, rgb(230, 236, 245), (int)(150 * frac));
        wn_px(cx - hw, y, rgb(230, 236, 245), 150);
        wn_px(cx + hw, y, rgb(230, 236, 245), 150);
    }
    // the rim
    int rw = (int)(g->rr * h);
    for (int x = -rw; x <= rw; x++) {
        float u = (float)x / (float)(rw + 1);
        int dy = (int)(1.5f * wn_sqrt(1.0f - u * u));
        wn_px(cx + x, top - dy, rgb(240, 244, 250), 120);
        wn_px(cx + x, top + dy, rgb(240, 244, 250), 70);
    }
    // the bubbles
    if (spark && wine) {
        for (int i = 0; i < 14; i++) {
            float ph2 = (i * 0.618f + t * (0.35f + 0.05f * (i % 4)));
            ph2 -= (int)ph2;
            float yy = stem_y - 2 - ph2 * (stem_y - sy - 4);
            float dt = (yy - top) / (float)bh;
            float hx = wn_hw(g, dt) * h * 0.7f;
            float xx = cx + hx * fsin(i * 2.399f);
            ui_circle((int)xx, (int)yy, i % 3 ? 1 : 2, rgb(255, 250, 225), 150);
        }
    }
    // the stem and the foot
    for (int y = stem_y; y < base - 2; y++) {
        wn_hspan(cx - 1, cx + 2, y, rgb(225, 230, 240), 120);
        wn_px(cx - 2, y, rgb(225, 230, 240), 40);
        wn_px(cx + 2, y, rgb(225, 230, 240), 40);
    }
    for (int j = -2; j <= 1; j++) {
        int w = (int)(foot_w * wn_sqrt(1.0f - j * j / 6.0f));
        wn_hspan(cx - w, cx + w, base - 2 + j, rgb(225, 230, 240), j == -2 ? 70 : 130);
    }
}

// a bottle of the shape bt: the bottom at (cx, base), the height H; wine = the colour of the wine
static void wn_bottle(int cx, int base, int H, int bt, const uint8_t *wine)
{
    // the body height, the shoulder height, the neck radius (of R), R (of H), the waist (Provence), the neck bulb
    static const float S[7][5] = {
            {0.60f, 0.08f, 0.30f, 0.15f, 0}, {0.50f, 0.22f, 0.28f, 0.16f, 0}, {0.46f, 0.26f, 0.26f, 0.11f, 0},
            {0.52f, 0.20f, 0.32f, 0.17f, 0}, {0.55f, 0.07f, 0.34f, 0.15f, 1}, {0.55f, 0.15f, 0.30f, 0.15f, 2},
            {0.48f, 0.10f, 0.30f, 0.12f, 0},
    };
    const float *s = S[bt];
    float R = H * s[3];
    int body = (int)(H * s[0]), sh = (int)(H * s[1]);
    bool red = wine[0] > 2 * wine[2] && wine[1] < 90;
    bool pink = !red && wine[1] < 200;
    static const uint8_t GREEN[3] = {34, 62, 38}, PALE[3] = {150, 170, 110};
    const uint8_t *gc = red ? GREEN : pink ? wine : PALE;
    for (int y = 0; y < H; y++) {
        float r;
        if (y < body) {
            r = R;
            if (s[4] == 2) {  // the Provence waist
                float u = (float)y / body;
                r = R * (1.0f - 0.10f * fsin(u * 3.14159f));
            }
        } else if (y < body + sh) {
            float u = (float)(y - body) / sh;
            r = R * s[2] + (R - R * s[2]) * (0.5f + 0.5f * fcos(u * 3.14159f));
        } else {
            r = R * s[2];
            if (s[4] == 1 && y > body + sh + (H - body - sh) * 0.3f && y < body + sh + (H - body - sh) * 0.5f) {
                r *= 1.18f;  // the bulb of the Port neck
            }
        }
        if (y < 3) {
            r *= 0.94f;
        }
        int yy = base - y, hw = (int)r;
        float ir = 1.0f / (r + 0.5f);
        bool cap = y > H - (bt == WN_BT_CHAMPAGNE ? H * 0.20f : H * 0.12f);
        for (int x = -hw; x <= hw; x++) {
            float u = (float)x * ir;
            float k = 0.35f + 0.75f * (1.0f - u * u);
            float sp = u + 0.45f;
            k += sp * sp < 0.01f ? 0.9f * (1.0f - sp * sp * 100.0f) : 0;
            uint16_t c;
            if (cap) {
                static const uint8_t GOLD[3] = {200, 160, 70}, DARK[3] = {120, 20, 30};
                c = wn_shade(bt == WN_BT_CHAMPAGNE ? GOLD : red ? DARK : GOLD, k);
            } else {
                c = wn_shade(gc, k);
            }
            wn_px(cx + x, yy, c, 255);
        }
        wn_px(cx - hw - 1, yy, wn_shade(gc, 0.5f), 120);
        wn_px(cx + hw + 1, yy, wn_shade(gc, 0.5f), 120);
    }
    // the label
    int lw = (int)(R * 1.55f), lh = (int)(body * 0.42f), ly = base - (int)(body * 0.30f) - lh;
    gfx_fill_rect(cx - lw / 2, ly, lw, lh, rgb(236, 226, 200));
    gfx_fill_rect(cx - lw / 2, ly + lh / 5, lw, lh / 7 + 1, rgb(wine[0], wine[1], wine[2]));
    gfx_fill_rect(cx - lw / 3, ly + lh / 2, lw * 2 / 3, 1 + lh / 14, rgb(90, 70, 60));
    gfx_fill_rect(cx - lw / 4, ly + lh * 2 / 3 + 1, lw / 2, 1 + lh / 18, rgb(130, 110, 90));
    gfx_darken_rect(cx + lw / 4, ly, lw / 4, lh, 1);
}

// small icons (s = the size, about 16..24 px)
enum {
    IC_TEMP,
    IC_GLASS,
    IC_LABEL,
    IC_GRAPE,
    IC_PIN,
    IC_CHECK,
    IC_NOTE,
    IC_BACK,
    IC_HOME,
    IC_NEXT,
    IC_BOOK
};
static void wn_icon(int kind, int cx, int cy, int s, uint16_t c)
{
    float q = s / 16.0f;
    switch (kind) {
    case IC_TEMP:
        ui_ring(cx, cy + (int)(4 * q), (int)(3.5f * q), (int)(1.5f * q + 0.5f), c, 255);
        ui_circle(cx, cy + (int)(4 * q), (int)(2 * q), rgb(220, 60, 60), 255);
        wn_line(cx, cy + 1.0f * q, cx, cy - 6 * q, 1.0f * q, c, 255);
        break;
    case IC_GLASS: {
        static const uint8_t W[3] = {150, 20, 40};
        wn_glass(cx, cy + (int)(8 * q), (int)(17 * q), WN_GL_BURGUNDY, W, 0.5f, 0, false, 0);
        break;
    }
    case IC_LABEL:
        ui_rbox(cx - (int)(6 * q), cy - (int)(5 * q), (int)(12 * q), (int)(10 * q), (int)(2 * q), rgb(0, 0, 0), c,
                (int)(1.5f * q + 0.5f));
        wn_line(cx - 3 * q, cy - 1 * q, cx + 3 * q, cy - 1 * q, 0.7f * q, c, 255);
        wn_line(cx - 3 * q, cy + 2 * q, cx + 1 * q, cy + 2 * q, 0.7f * q, c, 255);
        break;
    case IC_GRAPE:
        for (int i = 0; i < 6; i++) {
            static const int8_t P[6][2] = {{-3, -3}, {0, -3}, {3, -3}, {-1, 0}, {2, 0}, {0, 3}};
            ui_circle(cx + (int)(P[i][0] * q * 1.1f), cy + (int)(P[i][1] * q * 1.1f), (int)(2.2f * q), c, 255);
        }
        wn_line(cx, cy - 5 * q, cx + 2 * q, cy - 8 * q, 0.8f * q, c, 255);
        break;
    case IC_PIN:
        ui_circle(cx, cy - (int)(2 * q), (int)(5 * q), c, 255);
        ui_circle(cx, cy - (int)(2 * q), (int)(2 * q), rgb(30, 14, 20), 255);
        wn_line(cx - 3 * q, cy + 1 * q, cx, cy + 7 * q, 1.2f * q, c, 255);
        wn_line(cx + 3 * q, cy + 1 * q, cx, cy + 7 * q, 1.2f * q, c, 255);
        break;
    case IC_CHECK:
        ui_circle(cx, cy, (int)(7 * q), c, 255);
        wn_line(cx - 3.5f * q, cy, cx - 1 * q, cy + 3 * q, 1.0f * q, rgb(30, 14, 20), 255);
        wn_line(cx - 1 * q, cy + 3 * q, cx + 4 * q, cy - 3 * q, 1.0f * q, rgb(30, 14, 20), 255);
        break;
    case IC_NOTE:
        ui_circle(cx, cy, (int)(7 * q), c, 255);
        wn_line(cx, cy - 4 * q, cx, cy + 1 * q, 1.1f * q, rgb(40, 20, 10), 255);
        ui_circle(cx, cy + (int)(4 * q), (int)(1.2f * q), rgb(40, 20, 10), 255);
        break;
    case IC_BACK:
    case IC_NEXT: {
        float d = (kind == IC_BACK) != s_he ? 1.0f : -1.0f;  // Hebrew: the back arrow points to the right
        wn_line(cx - d * 3 * q, cy, cx + d * 3 * q, cy - 6 * q, 1.4f * q, c, 255);
        wn_line(cx - d * 3 * q, cy, cx + d * 3 * q, cy + 6 * q, 1.4f * q, c, 255);
        break;
    }
    case IC_HOME:
        wn_line(cx - 7 * q, cy, cx, cy - 7 * q, 1.2f * q, c, 255);
        wn_line(cx, cy - 7 * q, cx + 7 * q, cy, 1.2f * q, c, 255);
        ui_rbox(cx - (int)(5 * q), cy - (int)(1 * q), (int)(10 * q), (int)(8 * q), 1, rgb(0, 0, 0), c,
                (int)(1.6f * q + 0.5f));
        break;
    default:  // IC_BOOK
        ui_rbox(cx - (int)(7 * q), cy - (int)(6 * q), (int)(14 * q), (int)(12 * q), (int)(2 * q), rgb(0, 0, 0), c,
                (int)(1.5f * q + 0.5f));
        wn_line(cx, cy - 6 * q, cx, cy + 6 * q, 0.9f * q, c, 255);
        break;
    }
}

static const uint8_t WN_RED[3] = {128, 12, 34}, WN_WHITE[3] = {236, 214, 120}, WN_ROSE[3] = {242, 146, 138};
static const uint8_t WN_SPK[3] = {240, 226, 150};

static void wn_coin(int cx, int cy, int r)
{
    for (int j = 0; j < 4; j++) {
        gfx_fill_ellipse(cx, cy + j, r, r / 3, rgb(150, 105, 30));
    }
    gfx_fill_ellipse(cx, cy, r, r / 3, rgb(232, 186, 70));
    gfx_fill_ellipse(cx, cy, r * 2 / 3, r / 5, rgb(245, 210, 110));
}
static void wn_cube(int cx, int cy, int s)
{
    ui_rrect(cx - s / 2, cy - s / 2, s, s, s / 5, rgb(205, 205, 212));
    ui_rrect(cx - s / 2, cy - s / 2, s - s / 6, s - s / 6, s / 5, rgb(250, 250, 252));
}

// the art of an answer with no photo: question q, answer i, in the box (x, y, w, h); t = the time
static void wn_answer_art(int q, int i, int x, int y, int w, int h, float t)
{
    int cx = x + w / 2, base = y + h - 6, H = h - 12;
    if (H > w * 2) {
        H = w * 2;
    }
    if (q == WN_Q_COL) {
        static const uint8_t *const C[4] = {WN_RED, WN_WHITE, WN_ROSE, WN_SPK};
        if (i < 4) {
            wn_glass(cx, base, H, i == 3 ? WN_GL_TULIP : WN_GL_BURGUNDY, C[i], i == 3 ? 0.22f : 0.55f, 0.25f, i == 3,
                     t);
        } else {
            for (int k = 0; k < 3; k++) {
                wn_glass(cx + (k - 1) * w / 4, base, H * 3 / 4, WN_GL_WHITE, C[k], 0.5f, 0, false, t);
            }
        }
    } else if (q == WN_Q_BODY) {
        static const uint8_t B[3][3] = {{176, 44, 54}, {118, 14, 34}, {58, 4, 28}};
        if (i < 3) {
            wn_glass(cx, base, H, WN_GL_BURGUNDY, B[i], 0.62f - 0.08f * i, 0.15f, false, t + i);
        } else {
            for (int k = 0; k < 3; k++) {
                wn_glass(cx + (k - 1) * w / 4, base, H * 3 / 4, WN_GL_WHITE, B[k], 0.5f, 0, false, t);
            }
        }
    } else if (q == WN_Q_SWEET) {
        int s = H / 5 < 8 ? 8 : H / 5;
        wn_glass(cx - w / 6, base, H, WN_GL_WHITE, WN_WHITE, 0.5f, 0.1f, false, t);
        int bx = cx + w / 5, by = base - s / 2 - 2;
        if (i == 0) {  // a lemon slice: dry
            ui_circle(bx, by - s / 2, s, rgb(236, 206, 40), 255);
            ui_circle(bx, by - s / 2, s - 3, rgb(250, 240, 150), 255);
            for (int k = 0; k < 6; k++) {
                wn_line((float)bx, (float)(by - s / 2), bx + (s - 4) * fcos(k * 1.047f),
                        by - s / 2 + (s - 4) * fsin(k * 1.047f), 0.6f, rgb(236, 206, 40), 255);
            }
        } else if (i == 1) {
            wn_cube(bx, by, s);
        } else if (i == 2) {
            wn_cube(bx - s / 2 - 1, by, s);
            wn_cube(bx + s / 2 + 1, by, s);
            wn_cube(bx, by - s - 1, s);
        } else {
            wn_cube(bx, by, s);
            mf_text_c(&MF_N20, bx, by - s - 2, "?", rgb(240, 220, 170), 255, 1);
        }
    } else {  // WN_Q_BUDGET: coins
        int r = H / 4 < 9 ? 9 : H / 4;
        if (r > w / 4) {
            r = w / 4;
        }
        int n = i < 3 ? i + 1 : 2;
        for (int k = 0; k < n; k++) {
            for (int j = 0; j <= k; j++) {
                wn_coin(cx + (k - (n - 1) * 0.5f) * r * 2.1f, base - r / 2 - j * (r / 3 + 3), r);
            }
        }
        if (i == 3) {
            mf_text_c(&MF_N20, cx, y + h / 3, "?", rgb(240, 220, 170), 255, 1);
        }
    }
}

// the picture of a tasting step k in the box; t = the time (s)
static void wn_taste_art(int k, int x, int y, int w, int h, float t)
{
    int cx = x + w / 2, base = y + h - 10, H = h - 24 < w * 2 ? h - 24 : w * 2;
    if (k == 0) {  // LOOK: a white card behind the glass, and the colour at its edge
        ui_rrect(cx - H / 3, y + 8, H * 2 / 3, H * 3 / 5, 6, rgb(236, 232, 224));
        wn_glass(cx, base, H, WN_GL_BORDEAUX, WN_RED, 0.5f, 0.1f, false, t);
    } else if (k == 1) {  // SWIRL: a big swirl and arrows round the foot
        wn_glass(cx, base, H, WN_GL_BURGUNDY, WN_RED, 0.58f, 1.0f, false, t * 1.6f);
        for (int i = 0; i < 10; i++) {
            float a = t * 3.0f + i * 0.3f;
            int ax = cx + (int)(H * 0.28f * fcos(a)), ay = base - 4 + (int)(H * 0.06f * fsin(a));
            ui_circle(ax, ay, 2, rgb(240, 200, 120), 40 + i * 20);
        }
    } else if (k == 2) {  // SMELL: the smell rises from the glass
        wn_glass(cx, base, H, WN_GL_BURGUNDY, WN_RED, 0.58f, 0.2f, false, t);
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 28; j++) {
                float u = j / 28.0f, ph = t * 1.4f + i * 2.1f;
                float wx = cx + (i - 1) * H * 0.09f + H * 0.06f * fsin(ph + u * 6.0f);
                float wy = base - H * 0.95f - u * H * 0.30f;
                ui_circle((int)wx, (int)wy, 1 + (j % 9 == 0), rgb(250, 220, 200), (int)(200 * (1.0f - u)));
            }
        }
    } else if (k == 3) {  // SIP: the glass and a drop
        wn_glass(cx - w / 8, base, H, WN_GL_BURGUNDY, WN_RED, 0.58f, 0.3f, false, t);
        float ph = t * 0.8f - (int)(t * 0.8f);
        int dx = cx + w / 5, dy = y + 10 + (int)(ph * (H * 0.7f));
        ui_circle(dx, dy, 5, wn_shade(WN_RED, 1.3f), 255);
        ui_circle(dx - 1, dy - 2, 1, rgb(255, 200, 200), 200);
    } else {  // FINISH: count the seconds
        int r = H / 3 < w / 3 ? H / 3 : w / 3, cy = y + h / 2;
        float sec = t - 8.0f * (int)(t / 8.0f);
        ui_ring(cx, cy, r, 6, rgb(70, 40, 50), 255);
        for (int i = 0; i < 60; i++) {
            float a = -1.5708f + i * 0.10472f;
            if (i * 8.0f / 60.0f > sec) {
                break;
            }
            ui_circle(cx + (int)((r - 3) * fcos(a)), cy + (int)((r - 3) * fsin(a)), 3, rgb(200, 60, 80), 255);
        }
        char b[4];
        snprintf(b, sizeof b, "%d", (int)sec + 1);
        mf_text_c(&MF_N34, cx, cy + 17, b, rgb(250, 230, 200), 255, 1);
    }
}
