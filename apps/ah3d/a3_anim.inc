// AFTER HOURS 3D: the gentle animation of each shot. The kinds: a soft band of light moves down each monitor, the lights of the city twinkle in the windows, the LEDs of
// the racks blink, the red beacons of the fire drill turn, the amber work lights of the service mode flicker, a coffee
// machine steams, the sprinklers of the drill spray, dust floats in the sun. The spots come from the Blender places (the
// bake projects them into each shot: A3_ANIM). Each tile draws them into its words (the picture) BEFORE the actors, so
// the hero is in front of them. Included by app_ah3d.c (after the tile type of the engine).

static float s_an_t;
static uint32_t s_an_rnd = 12345;
#define AN_NPT 96
static int16_t s_an_pt[AN_NPT][2];  // the lights of the city (TWINKLE) and the LEDs (BLINK) of the shot now
static uint8_t s_an_ptk[AN_NPT];
static uint16_t s_an_dark[AN_NPT];
static int s_an_npt, s_an_shot = -1;

static float an_rand(void)
{
    s_an_rnd = s_an_rnd * 1664525u + 1013904223u;
    return (s_an_rnd >> 8) * (1.0f / 16777216.0f);
}
static inline int an_floor(float v)
{
    const int i = (int)v;
    return i - (v < (float)i);
}
static inline int an_lum565(uint32_t w)
{
    const uint16_t v = (uint16_t)w;
    return (v >> 11) * 2 + ((v >> 5) & 63) + (v & 31) * 2;  // (0 .. 187)
}
static bool an_here(const a3_anim_t *A)
{
    return A->shot == s_shot && (A->mmask >> T.mode & 1);
}
// the lights of the city and the LEDs of the shot now (a light pixel with darker pixels round it)
static void anim_enter(void)
{
    const shot_t *S = shot_now();
    s_an_npt = 0;
    s_an_shot = s_shot;
    if (!S || !PL) {
        return;
    }
    for (int i = PL->n0; i < PL->n0 + PL->nn && s_an_npt < AN_NPT; i++) {
        const a3_anim_t *A = &A3_ANIM[i];
        if (!an_here(A) || (A->kind != TA_TWINKLE && A->kind != TA_BLINK)) {
            continue;
        }
        const bool led = A->kind == TA_BLINK;
        int got = 0;
        const int y0 = A->b > 3 ? A->b : 3, y1 = A->d < S->h - 3 ? A->d : S->h - 3;
        const int x0 = A->a > 3 ? A->a : 3, x1 = A->c < S->w - 3 ? A->c : S->w - 3;
        for (int y = y0 + 1; y < y1 - 1 && s_an_npt < AN_NPT && got < 24; y++) {
            for (int x = x0 + 1; x < x1 - 1 && s_an_npt < AN_NPT && got < 24; x++) {
                const uint32_t *p = S->px + y * S->w + x;
                const int l = an_lum565(p[0]);
                const int dl = an_lum565(p[-3]) < an_lum565(p[3]) ? an_lum565(p[-3]) : an_lum565(p[3]);
                const bool ok = l > (led ? 55 : 75) && l >= an_lum565(p[-1]) && l >= an_lum565(p[1]) &&
                                l >= an_lum565(p[-S->w]) && l >= an_lum565(p[S->w]) && l > dl + 28;
                if (!ok || an_rand() < 0.3f) {
                    continue;
                }
                s_an_pt[s_an_npt][0] = (int16_t)x;
                s_an_pt[s_an_npt][1] = (int16_t)y;
                s_an_ptk[s_an_npt] = led;
                s_an_dark[s_an_npt] = (uint16_t)(an_lum565(p[-3]) < an_lum565(p[3]) ? p[-3] : p[3]);
                s_an_npt++;
                got++;
                x += 4;
            }
        }
    }
}

// ---------------------------------------------------------------- the drawing into a tile (picture coordinates)
typedef struct {
    tile_t *t;
    int ox, oy;
} an_ctx_t;  // the tile, the view of the frame (picture = screen + (ox, oy))
static inline void an_blend(const an_ctx_t *ac, int px, int py, uint16_t c, int a)
{
    const int x = px - ac->ox, y = py - ac->oy;
    if (a <= 0 || x < ac->t->x0 || x >= ac->t->x1 || y < ac->t->y0 || y >= ac->t->y1) {
        return;
    }
    if (a > 255) {
        a = 255;
    }
    uint32_t *w = &ac->t->p[(y - ac->t->y0) * TLW + (x - ac->t->x0)];
    const uint16_t d = (uint16_t)*w;
    const int r = ((d >> 11) * (256 - a) + (c >> 11) * a) >> 8;
    const int g = (((d >> 5) & 63) * (256 - a) + ((c >> 5) & 63) * a) >> 8;
    const int b = ((d & 31) * (256 - a) + (c & 31) * a) >> 8;
    *w = (*w & 0xFFFF0000u) | (uint32_t)(r << 11 | g << 5 | b);
}
static inline void an_tone(const an_ctx_t *ac, int px, int py, int k)
{
    const int x = px - ac->ox, y = py - ac->oy;
    if (x < ac->t->x0 || x >= ac->t->x1 || y < ac->t->y0 || y >= ac->t->y1) {
        return;
    }
    uint32_t *w = &ac->t->p[(y - ac->t->y0) * TLW + (x - ac->t->x0)];
    const uint16_t v = (uint16_t)*w;
    int r = v >> 11, g = (v >> 5) & 63, b = v & 31;
    if (k > 0) {
        r += ((31 - r) * k) >> 8;
        g += ((63 - g) * k) >> 8;
        b += ((31 - b) * k) >> 8;
    } else {
        r = (r * (256 + k)) >> 8;
        g = (g * (256 + k)) >> 8;
        b = (b * (256 + k)) >> 8;
    }
    *w = (*w & 0xFFFF0000u) | (uint32_t)(r << 11 | g << 5 | b);
}
static inline uint16_t c565(int r, int g, int b)
{
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}
static void an_dot(const an_ctx_t *ac, float px, float py, uint16_t c, int a)
{
    const int x = an_floor(px), y = an_floor(py);
    const float fx = px - x, fy = py - y;
    an_blend(ac, x, y, c, (int)(a * (1 - fx) * (1 - fy)));
    an_blend(ac, x + 1, y, c, (int)(a * fx * (1 - fy)));
    an_blend(ac, x, y + 1, c, (int)(a * (1 - fx) * fy));
    an_blend(ac, x + 1, y + 1, c, (int)(a * fx * fy));
}
// a soft round spot of light (the colour c565, the alpha a at the middle)
static void an_disc(const an_ctx_t *ac, int cx, int cy, int r, uint16_t c, int a)
{
    if (r < 1 || a <= 0) {
        return;
    }
    const int x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
    if (x1 - ac->ox < ac->t->x0 || x0 - ac->ox >= ac->t->x1 || y1 - ac->oy < ac->t->y0 || y0 - ac->oy >= ac->t->y1) {
        return;
    }
    const float ir2 = 1.0f / (float)(r * r);
    // (only the part of the disc in this tile: a big glow near a camera has a radius of hundreds of px, and a full disc took
    // 5.8 s for a frame)
    const int ya = y0 > ac->t->y0 + ac->oy ? y0 : ac->t->y0 + ac->oy,
              yb = y1 < ac->t->y1 - 1 + ac->oy ? y1 : ac->t->y1 - 1 + ac->oy;
    const int xa = x0 > ac->t->x0 + ac->ox ? x0 : ac->t->x0 + ac->ox,
              xb = x1 < ac->t->x1 - 1 + ac->ox ? x1 : ac->t->x1 - 1 + ac->ox;
    for (int y = ya; y <= yb; y++) {
        for (int x = xa; x <= xb; x++) {
            const float d = ((x - cx) * (x - cx) + (y - cy) * (y - cy)) * ir2;
            if (d < 1) {
                an_blend(ac, x, y, c, (int)(a * (1 - d) * (1 - d)));
            }
        }
    }
}
static bool an_box_in(const an_ctx_t *ac, int a, int b, int c, int d)
{
    return !(c - ac->ox < ac->t->x0 || a - ac->ox >= ac->t->x1 || d - ac->oy < ac->t->y0 || b - ac->oy >= ac->t->y1);
}
static void an_screen(const an_ctx_t *ac, const a3_anim_t *A, int k)
{
    const int h = A->d - A->b;
    if (h < 3 || !an_box_in(ac, A->a, A->b, A->c, A->d)) {
        return;
    }
    const float sp = 0.18f + (k % 5) * 0.04f;
    float u = s_an_t * sp + k * 0.37f;
    u -= an_floor(u);
    const int band = A->b + (int)(u * (h + 8)) - 4;
    for (int y = band - 3; y <= band + 3; y++) {
        if (y < A->b || y >= A->d) {
            continue;
        }
        const int dy = y - band, k2 = 40 - dy * dy * 4;
        if (k2 <= 0) {
            continue;
        }
        for (int x = A->a; x < A->c; x++) {
            an_tone(ac, x, y, k2);
        }
    }
}
static void an_points(const an_ctx_t *ac)
{
    for (int i = 0; i < s_an_npt; i++) {
        const int x = s_an_pt[i][0], y = s_an_pt[i][1];
        if (x + 2 - ac->ox < ac->t->x0 || x - 1 - ac->ox >= ac->t->x1 || y + 2 - ac->oy < ac->t->y0 ||
            y - 1 - ac->oy >= ac->t->y1) {
            continue;
        }
        const uint16_t dark = s_an_dark[i];
        if (s_an_ptk[i]) {
            const float v = fsin(s_an_t * (2.0f + (i % 7) * 0.9f) + i * 2.3f);
            if (v > 0.45f) {
                for (int k = 0; k < 4; k++) {
                    an_blend(ac, x + (k & 1), y + (k >> 1), dark, 200);
                }
            }
        } else {
            const float v = fsin(s_an_t * (0.6f + (i % 5) * 0.27f) + i * 1.7f);
            if (v < -0.5f) {
                for (int k = 0; k < 4; k++) {
                    an_blend(ac, x + (k & 1), y + (k >> 1), dark, 170);
                }
            } else if (v > 0.75f) {
                an_blend(ac, x - 1, y, c565(255, 240, 210), 110);
                an_blend(ac, x + 1, y, c565(255, 240, 210), 110);
                an_blend(ac, x, y - 1, c565(255, 240, 210), 80);
            }
        }
    }
}
static void an_beacon(const an_ctx_t *ac, int x, int y, int r)
{
    float ph = s_an_t * 1.6f + x * 0.01f;
    ph -= an_floor(ph);
    const float p = ph < 0.5f ? ph * 2 : (1 - ph) * 2;
    const int a = (int)(p * p * 160);
    an_disc(ac, x, y, r * 3, c565(255, 40, 30), a / 3);
    an_disc(ac, x, y, r, c565(255, 70, 50), a);
}
static void an_work(const an_ctx_t *ac, int x, int y, int r)
{
    const float f = 0.6f + 0.25f * fsin(s_an_t * 7.3f + x) + 0.15f * fsin(s_an_t * 13.1f + y);
    an_disc(ac, x, y, (int)(r * 1.6f * (1.0f + 0.08f * f)), c565(255, 170, 70), (int)(26 + 26 * f));
}
static void an_motes(const an_ctx_t *ac, const a3_anim_t *A)
{
    if (!an_box_in(ac, A->a, A->b, A->c, A->d)) {
        return;
    }
    for (int k = 0; k < 14; k++) {
        const float ph = k * 1.93f;
        const float fx = 0.5f + 0.45f * fsin(s_an_t * (0.05f + k * 0.006f) + ph) + 0.05f * fsin(s_an_t * 0.7f + ph * 2);
        const float fy =
                0.5f + 0.45f * fsin(s_an_t * (0.043f + k * 0.005f) + ph * 1.7f) + 0.05f * fsin(s_an_t * 0.6f + ph);
        const float tw = 0.5f + 0.5f * fsin(s_an_t * 1.1f + ph * 3);
        an_dot(ac, A->a + (A->c - A->a) * fx, A->b + (A->d - A->b) * fy, c565(255, 244, 214), (int)(50 + 130 * tw));
    }
}
static void an_steam(const an_ctx_t *ac, int x, int y, int r)
{
    for (int k = 0; k < 7; k++) {
        float a = s_an_t * 0.22f + k / 7.0f;
        a -= an_floor(a);
        const int px = x + (int)(fsin(a * 5 + k) * r * 0.3f), py = y - (int)(a * r * 4);
        an_disc(ac, px, py, (int)(2 + a * r * 0.7f), c565(230, 230, 236),
                (int)(70 * (1 - a) * (a < 0.15f ? a * 6.6f : 1)));
    }
}
static void an_spray(const an_ctx_t *ac, const a3_anim_t *A)
{
    if (!an_box_in(ac, A->a, A->b, A->c, A->d)) {
        return;
    }
    for (int k = 0; k < 40; k++) {
        float u = s_an_t * (0.7f + (k % 5) * 0.08f) + k * 0.137f;
        u -= an_floor(u);
        const float x = A->a + (A->c - A->a) * (0.5f + 0.5f * fsin(k * 12.9898f));
        const float y = A->b + (A->d - A->b) * u;
        an_dot(ac, x, y, c565(200, 220, 255), 150);
        an_dot(ac, x, y - 1, c565(200, 220, 255), 70);
    }
}
// all of the animation of the shot now, into tile t (the view ox, oy)
static void anim_tile(tile_t *t, int ox, int oy)
{
    if (!PL || s_gm == GM_TITLE || s_an_shot != s_shot) {
        return;
    }
    const an_ctx_t ctx = {t, ox, oy};
    const an_ctx_t *ac = &ctx;
    int ks = 0;
    for (int i = PL->n0; i < PL->n0 + PL->nn; i++) {
        const a3_anim_t *A = &A3_ANIM[i];
        if (!an_here(A)) {
            continue;
        }
        switch (A->kind) {
        case TA_SCREEN:
            an_screen(ac, A, ks++);
            break;
        case TA_BEACON:
            an_beacon(ac, A->a, A->b, A->c);
            break;
        case TA_WORK:
            an_work(ac, A->a, A->b, A->c);
            break;
        case TA_GLOW:
            an_disc(ac, A->a, A->b, A->c * 2, c565(255, 230, 190), (int)(30 + 20 * fsin(s_an_t * 1.2f + A->a * 0.01f)));
            break;
        case TA_STEAM:
            an_steam(ac, A->a, A->b, A->c);
            break;
        case TA_SPRAY:
            an_spray(ac, A);
            break;
        case TA_MOTES:
            an_motes(ac, A);
            break;
        default:
            break;
        }
    }
    an_points(&ctx);
}
