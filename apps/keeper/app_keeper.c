// KEEPER (THE KEEPER OF SELA): a quest on the last lighthouse of a mining moon.
// NOGA keeps the lamp with PIP, a small robot that talks in notes. The design and the art test are
// use the style "paper cut".
//
// The look: the board draws all the art live from shapes, as layers of colored paper with a soft
// shadow at their edges. A camera with parallax zooms in and out (close shots of the faces, wide
// shots of the place) and always keeps NOGA in the frame. Low gravity: slow, floaty steps.
// Controls: tap the ground to walk; tap a thing to do its usual action; tap an action button (LOOK,
// TAKE, USE, TALK) and then a thing; open the bag and tap or drag an item onto a thing. MAP: the
// known places (one tap goes there) and the KEEPER'S LOG (the goal now). TALK to PIP for a hint.
// A small tilt moves the camera a little (the level is the board position at the start).
// Batch 1: the engine and the five places of night 1, with LOOK lines, two items and two talks.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/gfx.h"
#include "tfn/imu.h"
#include "tfn/input.h"
#include "tfn/settings.h"
#include "tfn/tunes.h"
#include "midi_bg/midi_bg.h"
#include "keeper_music.h"
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#endif
#ifdef ESP_PLATFORM
#include "esp_cpu.h"
#define CYC() ((uint32_t)esp_cpu_get_cycle_count())
#else
#define CYC() 0u
#endif

static const char *TAG = "keeper";

// ---------------------------------------------------------------- the screen
// K_BAR: the layout of the 3.49 (the buttons at the sides, the dialog box at the top). The Tab5 (640 x 360) uses it
// too, with more rows: K_TAB5.
#if BOARD_UI_TABLET
#define K_TAB5 1
#else
#define K_TAB5 0
#endif
#if BOARD_BAR_SCREEN || K_TAB5
#define K_BAR 1
#else
#define K_BAR 0
#endif
// K_RND: the round panels (app_t.round = APP_ROUND_HI: the AMOLED-1.75C 466 x 466, the Watcher 412 x 412).
// The game draws a square frame of K_RS x K_RS px (about the size of the CoreS3 frame) into a PSRAM buffer with one
// core, then rnd_out() scales it out to the frame of the panel (gfx_w x gfx_h: 1.5 times on the 1.75C, 1.32 on the
// Watcher), only inside the circle. The scene fills the circle; the dialog is the cap at the top of the circle, the
// buttons are on the arc at the bottom. (466 x 466 drawn live: 2.8 times the pixels of the CoreS3 frame, too slow.)
#if BOARD_ROUND && !K_BAR
#define K_RND 1
#else
#define K_RND 0
#endif
#if K_RND
#define K_RS    311
#define SW      K_RS
#define SH      K_RS
#define BTN     40      // (6 mm on the 1.75C, 4.7 mm on the Watcher)
#define VIEW_CY 140.0f  // the screen y of the camera point
#define FLOOR_Y 230.0f  // the floor in the play framing (the buttons are on the arc under it)
#define DLG_H   112     // the bottom of the dialog cap (for the talk shot)
#define K_DY    35      // the panels of the CoreS3 layout (240 rows) go down to the middle of the circle
#define K_DX    (-4)    // (and 4 px to the left: 311 columns, not 320)
#elif K_TAB5
#define SW      640
#define SH      360
#define BTN     56
#define VIEW_CY 200.0f            // the screen y of the camera point
#define FLOOR_Y 330.0f            // the floor in the play framing (the play zoom is about 2: SP_IN, SP_OUT)
#define DLG_H   76                // the dialog box at the top (three lines)
#define K_DY    ((SH - 172) / 2)  // the panels of the 3.49 layout (172 rows) go down to the middle of the frame
#elif K_BAR
#define SW      640
#define SH      172
#define BTN     44
#define VIEW_CY 96.0f   // the screen y of the camera point
#define FLOOR_Y 150.0f  // the floor in the play framing
#define DLG_H   50      // the dialog box at the top (two lines)
#else
#define SW      320
#define SH      240
#define BTN     46
#define VIEW_CY 100.0f
#define FLOOR_Y 182.0f
#define DLG_H   92  // the dialog box at the top: the name, then up to three lines
#endif
#ifndef K_DY
#define K_DY 0
#endif
#ifndef K_DX
#define K_DX 0
#endif
#define K_RY (K_RND ? K_DY : 0)  // (the round frame: the CoreS3 rows down to the middle of the circle)
#if K_RND
// the half width of the circle at the rows y0..y1 (the narrower end), in px of the frame
static float rnd_hw(float y0, float y1)
{
    float c = SH / 2.0f, R = SW / 2.0f, dy = fmaxf(fabsf(y0 - c), fabsf(y1 - c));
    return dy >= R ? 0 : sqrtf(R * R - dy * dy);
}
#endif
#include "qeng/qe_base.inc"

// ---------------------------------------------------------------- the text
#include "tfn/kfont.h"  // the Rubik fonts, English + Hebrew: one copy for all quests (kfont.c)
// (kglyph_t, kfont_t and KF_LABEL, KF_TEXT, KF_NAME, KF_BIG, KF_TITLE are in kfont.h)
#include "keeper_text.inc"
#define X_ENUM(id, en, he) id,
#define X_TAB(id, en, he)  {en, he},
enum {
    KLINES(X_ENUM) L_N
};
static const struct {
    const char *en, *he;
} LINES[L_N] = {KLINES(X_TAB)};
static int s_lang;  // 0 English, 1 Hebrew
static const char *tr(int line)
{
    return s_lang ? LINES[line].he : LINES[line].en;
}

// ---------------------------------------------------------------- the colors (paper, night)
#define C_SKY0     KC(0x060a1a)
#define C_SKY1     KC(0x18204b)
#define C_SKY2     KC(0x3a3367)
#define C_FAR      KC(0x272c55)
#define C_MID      KC(0x36365f)
#define C_GROUND   KC(0x4f4672)
#define C_CRATER   KC(0x3b3459)
#define C_CRATERL  KC(0x6c629a)
#define C_ROCK     KC(0x2a2440)
#define C_TOWER    KC(0xece4d2)
#define C_TOWERD   KC(0xc9bfa8)
#define C_STRIPE   KC(0xc8463b)
#define C_STRIPED  KC(0xa13a31)
#define C_IRON     KC(0x2c3040)
#define C_IRONL    KC(0x596078)
#define C_BRASS    KC(0xd9a441)
#define C_BRASSD   KC(0xa8772a)
#define C_GLASS    KC(0xffe2a0)
#define C_GLASSD   KC(0xd6ae62)
#define C_ROOF     KC(0xc8463b)
#define C_HOUSE    KC(0xcfc4ae)
#define C_HOUSED   KC(0xb2a68f)
#define C_ROOFH    KC(0x594a6b)
#define C_WINDOW   KC(0xffbe5c)
#define C_DOOR     KC(0x3b2f40)
#define C_RAIL     KC(0x8c8fa3)
#define C_SLEEPER  KC(0x4a3d4f)
#define C_CART     KC(0xd8573f)
#define C_SIGN     KC(0xebe1c8)
#define C_SIGNT    KC(0x2b2338)
#define C_MINE     KC(0x20244a)
#define C_SHADOW   KC(0x04050e)
#define C_COAT     KC(0x2f7682)
#define C_COATD    KC(0x235a63)
#define C_TROUSERS KC(0x3a3346)
#define C_BOOT     KC(0x231d26)
#define C_BELT     KC(0x5b3b2e)
#define C_SCARF    KC(0xe3553e)
#define C_HAT      KC(0xf1bf45)
#define C_HATD     KC(0xc49529)
#define C_SKIN     KC(0xf2c49c)
#define C_SKIND    KC(0xd99f78)
#define C_HAIR     KC(0x3a2722)
#define C_WHITE    KC(0xfbf7ee)
#define C_PUPIL    KC(0x1d1622)
#define C_MOUTH    KC(0x8a3a3a)
#define C_BLUSH    KC(0xec9c8c)
#define C_LENSG    KC(0x8fd3e6)
#define C_GLOVE    KC(0x5b3b2e)
#define C_PIP      KC(0xcfd8e1)
#define C_PIPD     KC(0x7d8a99)
#define C_PIPRIM   KC(0x3a4150)
#define C_PIPEYE   KC(0xffd166)
#define C_RED      KC(0xff5a4a)
#define C_AMB      KC(0xffba58)
#define C_WARM     KC(0xfff4dc)
#define C_BLUEL    KC(0x78beff)
#define C_UI       KC(0x080c1a)
#define C_UIT      KC(0xf4ecdc)
#define C_UIA      KC(0xffb84d)
#define C_UIP      KC(0x8fd0e1)

// ---------------------------------------------------------------- pixels and the raster
// the raster state: one context for each CPU core (core 1 draws half of the bands). The names s_fb,
// s_cx0 ... are the fields of the context RC: the global RC (core 0) in most code, and the parameter
// RC in the leaf draws, which can run on either core.
#define EMAX 700
#if K_TAB5 || K_RND
#define RMAX 420  // the most rows of a buffer (the Tab5: the sky cache has 408; the round frame 359)
#else
#define RMAX 260  // the most rows of a buffer (the sky cache is taller than the screen)
#endif
typedef struct {
    float x, dx;
    int16_t y1, next;
} edge_t;
typedef struct {
    uint16_t *fb;                 // the buffer (the frame, a band or a cache)
    int st, row0;                 // its row stride, and the screen row of its first row
    int cx0, cy0, cx1, cy1;       // the clip rectangle (screen)
    int pm, pa;                   // the paint mode and its strength
    uint16_t pc;                  // the paint color
    float bx, by, bux, buy, bil;  // the beam (PM_BEAM): the start and the axis
    float ea, eb;                 // the span edges before the clip (for PM_BEAM)
    edge_t ed[EMAX];
    int16_t head[RMAX + 1], act[EMAX];
    float xs[128];
} rc_t;
// no start values here: an initialized array goes into .data, the INTERNAL RAM (21.8 KB there took the
// RAM of the WiFi on the AMOLED: a crash). In .bss it goes to PSRAM (linker.lf); k_init sets it.
#include "qeng/qe_raster.inc"

#include "qeng/qe_mix.inc"

enum {
    PM_SOLID,
    PM_ALPHA,
    PM_ADD,
    PM_BEAM
};
#include "qeng/qe_dlist.inc"

static void span(rc_t *RC, int y, int x0, int x1)  // [x0, x1)
{
    uint16_t *p = PX(x0, y);
    int n = x1 - x0;
    if (s_pm == PM_SOLID) {
        uint16_t v = WRV(s_pc);
        if (((uintptr_t)p & 2) && n > 0) {
            *p++ = v;
            n--;
        }
        uint32_t vv = v | ((uint32_t)v << 16), *q = (uint32_t *)p;
        for (; n >= 2; n -= 2) {
            *q++ = vv;
        }
        if (n) {
            *(uint16_t *)q = v;
        }
    } else if (s_pm == PM_ALPHA) {
        uint32_t a5 = ((uint32_t)s_pa + 4) >> 3, ss = (s_pc | ((uint32_t)s_pc << 16)) & 0x07E0F81F;
        for (; n > 0; n--, p++) {
            uint16_t d = RDP(p);
            uint32_t dd = (d | ((uint32_t)d << 16)) & 0x07E0F81F, r = (dd + (((ss - dd) * a5) >> 5)) & 0x07E0F81F;
            *p = WRV(r | (r >> 16));
        }
    } else if (s_pm == PM_ADD) {
        int cr = s_pc >> 11, cg = (s_pc >> 5) & 63, cb = s_pc & 31, f = s_pa;
        for (; n > 0; n--, p++) {
            *p = WRV(addc(RDP(p), cr, cg, cb, f));
        }
    } else {
        // the beam: t goes along it (0 at the lamp, 1 at the end), s across it (-1 .. 1 between the edges)
        int cr = s_pc >> 11, cg = (s_pc >> 5) & 63, cb = s_pc & 31;
        float dy = y + 0.5f - s_by, w = s_eb - s_ea;
        if (w < 0.5f) {
            return;
        }
        float t0 = ((x0 + 0.5f - s_bx) * s_bux + dy * s_buy) * s_bil, dt = s_bux * s_bil;
        float s0 = -1 + 2 * (x0 + 0.5f - s_ea) / w, ds = 2 / w;
        int32_t T = (int32_t)(t0 * 65536), DT = (int32_t)(dt * 65536), S = (int32_t)(s0 * 32768),
                DS = (int32_t)(ds * 32768);
        for (; n > 0; n--, p++, T += DT, S += DS) {
            if (T <= 0 || T >= 65536) {
                continue;
            }
            int32_t s2 = (S * S) >> 15;  // s * s, 0 .. 32768
            if (s2 >= 32768) {
                continue;
            }
            int32_t f = ((65536 - T) >> 8) * ((32768 - s2) >> 7) >> 8;  // 0 .. 256
            f = f * s_pa >> 8;
            if (f > 2) {
                *p = WRV(addc(RDP(p), cr, cg, cb, f));
            }
        }
    }
}

// a polygon in screen coordinates (even-odd), with an edge table: each edge starts in the bucket of
// its first row and goes into the active list, so a row costs only its active edges
static void r_fill_s(rc_t *RC, const float *p, int n)
{
    if (n < 3) {
        return;
    }
    float y0f = p[1], y1f = p[1];
    for (int i = 1; i < n; i++) {
        float y = p[i * 2 + 1];
        if (y < y0f) {
            y0f = y;
        }
        if (y > y1f) {
            y1f = y;
        }
    }
    y0f = clampf(y0f, -4, s_cy1 + 4);
    y1f = clampf(y1f, -4, s_cy1 + 4);
    int ya = (int)ceilf(y0f - 0.5f), yb = (int)ceilf(y1f - 0.5f);
    if (ya < s_cy0) {
        ya = s_cy0;
    }
    if (yb > s_cy1) {
        yb = s_cy1;
    }
    if (ya >= yb) {
        return;
    }
    for (int y = ya; y < yb; y++) {
        s_head[y] = -1;
    }
    int ne = 0;
    const float *q = p + (n - 1) * 2;
    for (int i = 0; i < n && ne < EMAX; i++) {
        const float *r = p + i * 2;
        float ax = q[0], ay = q[1], bx = r[0], by = r[1];
        q = r;
        if (ay == by) {
            continue;
        }
        if (ay > by) {
            float t = ax;
            ax = bx;
            bx = t;
            t = ay;
            ay = by;
            by = t;
        }
        int rs = (int)ceilf(clampf(ay, -8, s_cy1 + 8) - 0.5f), re = (int)ceilf(clampf(by, -8, s_cy1 + 8) - 0.5f);
        if (rs < ya) {
            rs = ya;
        }
        if (re > yb) {
            re = yb;
        }
        if (rs >= re) {
            continue;
        }
        float dx = (bx - ax) / (by - ay);
        edge_t *e = &s_ed[ne];
        e->x = ax + (rs + 0.5f - ay) * dx;
        e->dx = dx;
        e->y1 = (int16_t)re;
        e->next = s_head[rs];
        s_head[rs] = (int16_t)ne;
        ne++;
    }
    int na = 0;
    for (int y = ya; y < yb; y++) {
        for (int e = s_head[y]; e >= 0; e = s_ed[e].next) {
            s_act[na++] = (int16_t)e;
        }
        int k = 0;
        for (int i = 0; i < na && k < 128; i++) {
            s_xs[k++] = s_ed[s_act[i]].x;
        }
        for (int i = 1; i < k; i++) {
            float v = s_xs[i];
            int j = i - 1;
            while (j >= 0 && s_xs[j] > v) {
                s_xs[j + 1] = s_xs[j];
                j--;
            }
            s_xs[j + 1] = v;
        }
        for (int m = 0; m + 1 < k; m += 2) {
            s_ea = s_xs[m];
            s_eb = s_xs[m + 1];
            int xa = (int)ceilf(clampf(s_ea, -8, s_cx1 + 8) - 0.5f),
                xb = (int)ceilf(clampf(s_eb, -8, s_cx1 + 8) - 0.5f);
            if (xa < s_cx0) {
                xa = s_cx0;
            }
            if (xb > s_cx1) {
                xb = s_cx1;
            }
            if (xb > xa) {
                span(RC, y, xa, xb);
            }
        }
        // the edges that end here go out, the others step
        int w = 0;
        for (int i = 0; i < na; i++) {
            edge_t *e = &s_ed[s_act[i]];
            if (y + 1 < e->y1) {
                e->x += e->dx;
                s_act[w++] = s_act[i];
            }
        }
        na = w;
    }
}
static void fill_s(const float *p, int n)
{
    if (!s_rec) {
        r_fill_s(RC, p, n);
        return;
    }
    if (n < 3) {
        return;
    }
    float y0 = p[1], y1 = p[1];
    for (int i = 1; i < n; i++) {
        float y = p[i * 2 + 1];
        if (y < y0) {
            y0 = y;
        }
        if (y > y1) {
            y1 = y;
        }
    }
    int nf = n * 2 + (s_pm == PM_BEAM ? 5 : 0);
    dl_t *d = dl_new(DL_POLY, nf, y0, y1);
    if (!d) {
        return;
    }
    float *f = s_dlf + d->off;
    memcpy(f, p, (size_t)n * 2 * sizeof(float));
    if (s_pm == PM_BEAM) {
        f[n * 2] = s_bx;
        f[n * 2 + 1] = s_by;
        f[n * 2 + 2] = s_bux;
        f[n * 2 + 3] = s_buy;
        f[n * 2 + 4] = s_bil;
    }
    d->i[0] = n;
}

#define PMAX 160
static float s_pt[PMAX * 2], s_sp[PMAX * 4], s_ep[100];
static int s_sh;  // the paper shadow of the next shapes, in screen pixels (0: none)
static inline void xf(float x, float y, float *ox, float *oy)
{
    *ox = M.a * x + M.c * y + M.e;
    *oy = M.b * x + M.d * y + M.f;
}
static inline float unit(void)
{
    return sqrtf(fabsf(M.a * M.d - M.b * M.c));
}
static int xfp(const float *xy, int n)
{
    if (n > PMAX) {
        n = PMAX;
    }
    for (int i = 0; i < n; i++) {
        xf(xy[i * 2], xy[i * 2 + 1], &s_pt[i * 2], &s_pt[i * 2 + 1]);
    }
    return n;
}
static void shadow_of(int n)
{
    // two soft steps down and to the right: the sheet stands a little above the one behind it
    static const float K[1][3] = {{0.6f, 1.1f, 72}};
    for (int k = 0; k < 1; k++) {
        float dx = s_sh * K[k][0], dy = s_sh * K[k][1];
        for (int i = 0; i < n; i++) {
            s_sp[i * 2] = s_pt[i * 2] + dx;
            s_sp[i * 2 + 1] = s_pt[i * 2 + 1] + dy;
        }
        set_pm(PM_ALPHA, C_SHADOW, (int)K[k][2]);
        fill_s(s_sp, n);
    }
}
static void poly(const float *xy, int n, kc_t c)
{
    n = xfp(xy, n);
    if (s_sh) {
        shadow_of(n);
    }
    set_pm(PM_SOLID, c, 255);
    fill_s(s_pt, n);
}
static void poly_a(const float *xy, int n, kc_t c, int a)
{
    if (a <= 0) {
        return;
    }
    n = xfp(xy, n);
    set_pm(a >= 255 ? PM_SOLID : PM_ALPHA, c, a);
    fill_s(s_pt, n);
}
#include "qeng/qe_ell.inc"
#include "qeng/qe_shapes.inc"
#include "qeng/qe_glow.inc"
static void glow_s(float cx, float cy, float r, kc_t col, int a)
{
    if (!s_rec) {
        r_glow_s(RC, cx, cy, r, col, a);
        return;
    }
    if (r < 1 || a <= 0 || cx + r < s_cx0 || cx - r > s_cx1) {
        return;
    }
    int pm = s_pm, pa = s_pa;
    kc_t pc = s_pc;
    set_pm(PM_ADD, col, a);
    dl_t *d = dl_new(DL_GLOW, 3, cy - r, cy + r);
    s_pm = pm;
    s_pa = pa;
    s_pc = pc;
    if (!d) {
        return;
    }
    float *f = s_dlf + d->off;
    f[0] = cx;
    f[1] = cy;
    f[2] = r;
}
#include "qeng/qe_text.inc"
static void text_out(const kfont_t *f, const char *s, float cx, int base, kc_t col, int a)
{
    int n = (int)strlen(s), w = text_w(f, s, n);
    float x = clampf(cx - w / 2.0f, 2, SW - 2 - w);
    static const int8_t O[4][2] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};
    for (int k = 0; k < 4; k++) {
        text_line(f, s, n, x + O[k][0], base + O[k][1], KC(0x05060c), a * 3 / 4);
    }
    text_line(f, s, n, x, base, col, a);
}
#include "qeng/qe_wrap.inc"

// ---------------------------------------------------------------- rounded boxes (screen)
#include "qeng/qe_box.inc"

// ---------------------------------------------------------------- the camera
#include "qeng/qe_camera.inc"

// ---------------------------------------------------------------- the giant planet (made once, a sprite with alpha)
#if K_BAR
#define PL_R 104
#else
#define PL_R 80
#endif
#define PL_W ((int)(PL_R * 3.9f))
#define PL_H ((int)(PL_R * 2.3f))
static uint16_t *s_pl;  // native colors
static uint8_t *s_pla;  // alpha
static void planet_make(void)
{
    if (s_pl) {
        return;
    }
    s_pl = heap_caps_malloc(PL_W * PL_H * 2, MALLOC_CAP_SPIRAM);
    s_pla = heap_caps_malloc(PL_W * PL_H, MALLOC_CAP_SPIRAM);
    if (!s_pl || !s_pla) {
        free(s_pl);
        free(s_pla);
        s_pl = NULL;
        s_pla = NULL;
        return;
    }
    static const uint32_t BAND[] = {0xe6b47a, 0xc98256, 0xe6b47a, 0xf2d7a8, 0xe6b47a, 0xa8624a,
                                    0xe6b47a, 0xc98256, 0xf2d7a8, 0xe6b47a, 0xa8624a, 0xc98256};
    static const float BY[] = {-1.0f, -0.62f, -0.49f, -0.3f, -0.14f, -0.05f, 0.02f,
                               0.18f, 0.33f,  0.45f,  0.54f, 0.68f,  1.1f};
    float R = PL_R, cx = PL_W / 2.0f, cy = PL_H / 2.0f, rot = -0.22f, cs = cosf(rot), sn = sinf(rot);
    float rx = 1.88f * R, ry = 0.42f * R;
    for (int y = 0; y < PL_H; y++) {
        for (int x = 0; x < PL_W; x++) {
            float px = x + 0.5f - cx, py = y + 0.5f - cy;
            float u = px * cs + py * sn, v = -px * sn + py * cs;  // the frame of the bands and the ring
            float r, g, b, a = 0;
            float d = sqrtf(px * px + py * py);
            // the ring: behind the planet (v < 0) or in front of it
            float e = sqrtf((u / rx) * (u / rx) + (v / ry) * (v / ry));
            float ra = 0;
            if (e > 0.8f && e < 1.0f) {
                ra = (e > 0.86f && e < 0.88f) ? 0.15f : 0.62f;
            }
            if (e > 0.79f && e <= 0.8f) {
                ra = 0.62f * (e - 0.79f) / 0.01f;
            }
            float pa = clampf(R + 0.5f - d, 0, 1);  // the planet coverage
            if (pa > 0) {
                float vv = v / R;
                int bi = 0;
                while (bi < 11 && vv > BY[bi + 1]) {
                    bi++;
                }
                uint32_t c = BAND[bi];
                r = (c >> 16) & 255;
                g = (c >> 8) & 255;
                b = c & 255;
                float sx = u / R - 0.28f, sy = vv - 0.27f;  // a storm spot
                if (sx * sx / 0.017f + sy * sy / 0.0036f < 1) {
                    r = 0x94;
                    g = 0x52;
                    b = 0x3e;
                }
                // the night side: soft, from the upper right light
                float lx = (px - R * 0.45f) / R, ly = (py + R * 0.3f) / R, ld = sqrtf(lx * lx + ly * ly);
                float sh = clampf((ld - 0.55f) / 0.85f, 0, 1);
                sh = sh * sh * 0.9f;
                r = r * (1 - sh) + 4 * sh;
                g = g * (1 - sh) + 5 * sh;
                b = b * (1 - sh) + 16 * sh;
                a = pa;
                if (ra > 0 && v > 0) {
                    r = lerpf(r, 0xec, ra * 0.9f);
                    g = lerpf(g, 0xdc, ra * 0.9f);
                    b = lerpf(b, 0xb9, ra * 0.9f);
                }
            } else {
                r = 0xec;
                g = 0xdc;
                b = 0xb9;
                a = ra * 0.85f;
            }
            int i = y * PL_W + x;
            s_pl[i] = KC(((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b);
            s_pla[i] = (uint8_t)(clampf(a, 0, 1) * 255);
        }
    }
}
static void r_planet_blit(rc_t *RC, float cx, float cy, int fade)
{
    if (!s_pl) {
        return;
    }
    int x0 = (int)(cx - PL_W / 2.0f), y0 = (int)(cy - PL_H / 2.0f);
    for (int j = 0; j < PL_H; j++) {
        int y = y0 + j;
        if (y < s_cy0 || y >= s_cy1) {
            continue;
        }
        int i0 = 0, i1 = PL_W;
        if (x0 + i0 < s_cx0) {
            i0 = s_cx0 - x0;
        }
        if (x0 + i1 > s_cx1) {
            i1 = s_cx1 - x0;
        }
        const uint16_t *c = &s_pl[j * PL_W];
        const uint8_t *al = &s_pla[j * PL_W];
        uint16_t *p = PX(0, y) + x0;
        for (int i = i0; i < i1; i++) {
            int a = al[i] * fade >> 8;
            if (!a) {
                continue;
            }
            p[i] = WRV(a >= 250 ? c[i] : mix(RDP(&p[i]), c[i], (uint32_t)a));
        }
    }
}

static void planet_blit(float cx, float cy, int fade)
{
    if (!s_rec) {
        r_planet_blit(RC, cx, cy, fade);
        return;
    }
    dl_t *d = dl_new(DL_PLANET, 2, cy - PL_H / 2.0f, cy + PL_H / 2.0f);
    if (!d) {
        return;
    }
    s_dlf[d->off] = cx;
    s_dlf[d->off + 1] = cy;
    d->i[0] = fade;
}

// ---------------------------------------------------------------- the sky
typedef struct {
    float u, v, b, tw;
} star_t;
static star_t s_star[70];
static void r_sky(rc_t *RC, kc_t c0, kc_t c1, kc_t c2)
{
    for (int y = s_cy0; y < s_cy1; y++) {
        float t = (float)y / SH;
        kc_t c = t < 0.62f ? mix(c0, c1, (uint32_t)(t / 0.62f * 255))
                           : mix(c1, c2, (uint32_t)((t - 0.62f) / 0.38f * 255));
        set_pm(PM_SOLID, c, 255);
        span(RC, y, s_cx0, s_cx1);
    }
}
static void sky(kc_t c0, kc_t c1, kc_t c2)
{
    if (!s_rec) {
        r_sky(RC, c0, c1, c2);
        return;
    }
    dl_t *d = dl_new(DL_SKY, 0, (float)s_cy0, (float)s_cy1);
    if (d) {
        d->i[0] = c0;
        d->i[1] = c1;
        d->i[2] = c2;
    }
}
static void stars(float t, int a)
{
    float off = C.x * C.s * 0.03f;
    for (int i = 0; i < 70; i++) {
        const star_t *s = &s_star[i];
        float x = fmodf(s->u * SW * 1.3f - off, (float)SW);
        if (x < 0) {
            x += SW;
        }
        int al = (int)(a * s->b * (0.6f + 0.4f * sinf(t * s->tw + s->u * 40)));
        plot((int)x, (int)(s->v * SH * 0.8f), C_WHITE, al);
        if (s->b > 0.85f) {
            plot((int)x + 1, (int)(s->v * SH * 0.8f), C_WHITE, al / 2);
        }
    }
}

// the sky, the stars and the planet of a place, drawn once into a cache that is bigger than the screen;
// each frame copies a window of it (the parallax of the far sky is a shift of whole pixels)
#define BG_MX 64
#define BG_MY 24
#define BG_W  (SW + 2 * BG_MX)
#define BG_H  (SH + 2 * BG_MY)
static uint16_t *s_bg;
static int s_bg_key = -1;  // the place of the cache now (-1: none)
static bool s_bg_lcd;      // the cache is in the LCD byte order
static void bg_make(float plx, float ply, bool storm, bool dawn)
{
    if (!s_bg) {
        s_bg = heap_caps_malloc(BG_W * BG_H * 2, MALLOC_CAP_SPIRAM);
    }
    if (!s_bg) {
        return;
    }
    uint16_t *fb = s_fb;
    bool rec = s_rec;
    int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1, r0 = s_row0;
    s_rec = false;
    s_row0 = 0;
    s_fb = s_bg;
    s_st = BG_W;
    s_cx0 = 0;
    s_cy0 = 0;
    s_cx1 = BG_W;
    s_cy1 = BG_H;
    for (int y = 0; y < BG_H; y++) {
        float t = clampf((float)(y - BG_MY) / SH, 0, 1);
        kc_t k0 = storm ? KC(0x03050c) : C_SKY0, k1 = storm ? KC(0x10162e) : C_SKY1, k2 = storm ? KC(0x262a44) : C_SKY2;
        if (dawn) {
            k0 = KC(0x1c2452);
            k1 = KC(0x7a5a8c);
            k2 = KC(0xf0a070);
        }
        kc_t c = t < 0.62f ? mix(k0, k1, (uint32_t)(t / 0.62f * 255))
                           : mix(k1, k2, (uint32_t)((t - 0.62f) / 0.38f * 255));
        set_pm(PM_SOLID, c, 255);
        span(RC, y, 0, BG_W);
    }
    for (int i = 0; i < (dawn ? 18 : 70); i++) {
        const star_t *st = &s_star[i];
        int x = (int)(st->u * BG_W), y = (int)(st->v * SH * (dawn ? 0.3f : 0.8f)) + BG_MY,
            a = (int)(255 * st->b * (dawn ? 0.5f : 0.8f));
        plot(x, y, C_WHITE, a);
        if (st->b > 0.85f) {
            plot(x + 1, y, C_WHITE, a / 2);
        }
    }
    r_planet_blit(RC, plx * SW + BG_MX, ply * SH + BG_MY, storm ? 70 : dawn ? 200 : 256);
    s_fb = fb;
    s_st = SW;
    s_rec = rec;
    s_row0 = r0;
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
static void sky_bg(int key, float plx, float ply, float t)
{
    if (s_bg_key != key || s_bg_lcd != s_lcdo) {
        bg_make(plx, ply, (key & 16) != 0, (key & 32) != 0);
        s_bg_key = key;
        s_bg_lcd = s_lcdo;
    }
    if (!s_bg) {
        sky(C_SKY0, C_SKY1, C_SKY2);
        stars(t, 255);
        return;
    }
    int dx = (int)clampf(-0.1f * C_s0 * (C.x - C_ax), -BG_MX, BG_MX),
        dy = (int)clampf(-0.1f * C_s0 * (C.y - C_ay), -BG_MY, BG_MY);
    if (!s_rec) {
        r_bg(RC, dx, dy);
        return;
    }
    dl_t *d = dl_new(DL_BG, 0, (float)s_cy0, (float)s_cy1);
    if (d) {
        d->i[0] = dx;
        d->i[1] = dy;
    }
}
// the world x range on the screen now (for loops of many small things)
static float s_vx0, s_vx1;
static void vis_x(void)
{
    float det = M.a * M.d - M.b * M.c;
    s_vx0 = 1e9f;
    s_vx1 = -1e9f;
    for (int k = 0; k < 4; k++) {
        float x = (k & 1 ? s_cx1 : s_cx0) - M.e, y = (k & 2 ? s_cy1 : s_cy0) - M.f, wx = (M.d * x - M.c * y) / det;
        if (wx < s_vx0) {
            s_vx0 = wx;
        }
        if (wx > s_vx1) {
            s_vx1 = wx;
        }
    }
}
static float vstart(float start, float step)
{
    float v = s_vx0 - step;
    return v <= start ? start : start + ceilf((v - start) / step) * step;
}
static float vend(float end, float step)
{
    return fminf(end, s_vx1 + step);
}

// ---------------------------------------------------------------- paper ridges
typedef struct {
    int n;
    float *p;
} ridge_t;  // the top line (n points) + two bottom corners
static ridge_t R_FAR, R_MID, R_GND;
static void ridge_make(ridge_t *r, float x0, float x1, float step, float ytop, float amp, float seed, float ybot,
                       float flat_c, float flat_r)
{
    int n = (int)((x1 - x0) / step) + 1;
    if (n > PMAX - 2) {
        n = PMAX - 2;
    }
    r->n = n;
    r->p = heap_caps_malloc((n + 2) * 2 * sizeof(float), MALLOC_CAP_SPIRAM);
    if (!r->p) {
        r->n = 0;
        return;
    }
    for (int i = 0; i < n; i++) {
        float x = x0 + i * step, env = 1;
        if (flat_r > 0) {
            float d = fabsf(x - flat_c);
            env = d < flat_r ? 0 : fminf(1, (d - flat_r) / 220);
        }
        r->p[i * 2] = x;
        r->p[i * 2 + 1] = ytop - env * amp * (0.6f * noisef(i * 0.37f + seed) + 0.4f * noisef(i * 1.31f + seed * 2.1f));
    }
    r->p[n * 2] = x0 + (n - 1) * step;
    r->p[n * 2 + 1] = ybot;
    r->p[n * 2 + 2] = x0;
    r->p[n * 2 + 3] = ybot;
}
// the ridge, with the paper halo above its edge (the soft shadow on the sheet behind it)
static void ridge_draw(const ridge_t *r, kc_t c)
{
    if (!r->n) {
        return;
    }
    int n = xfp(r->p, r->n + 2), tn = r->n;
    static const float K[2][2] = {{5, 26}, {2.2f, 50}};
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < tn; i++) {
            s_sp[i * 2] = s_pt[i * 2];
            s_sp[i * 2 + 1] = s_pt[i * 2 + 1];
            int j = tn * 2 - 1 - i;
            s_sp[j * 2] = s_pt[i * 2];
            s_sp[j * 2 + 1] = s_pt[i * 2 + 1] - K[k][0];
        }
        set_pm(PM_ALPHA, C_SHADOW, (int)K[k][1]);
        fill_s(s_sp, tn * 2);
    }
    set_pm(PM_SOLID, c, 255);
    fill_s(s_pt, n);
}

// the screen row below which this ridge covers everything (its lowest top point on the screen)
static int ridge_cover(const ridge_t *r, float f)
{
    layer(f);
    float my = -1e9f;
    for (int i = 0; i < r->n; i++) {
        float x, y;
        xf(r->p[i * 2], r->p[i * 2 + 1], &x, &y);
        if (x < -60 || x > SW + 60) {
            continue;
        }
        if (y > my) {
            my = y;
        }
    }
    return my < -1e8f ? SH : (int)clampf(my + 3, 0, SH);
}

// ---------------------------------------------------------------- the strip cache (the still layer)
// In the play framing the zoom is fixed and there is no roll, so the still shapes of layer 1 only slide
// sideways. They are drawn once into a strip as wide as all the camera positions of the place: colors
// (premultiplied: drawn on black) and alpha (from a second drawing on white). Each row is a list of runs:
// copied pixels and blended pixels (the soft paper shadows over the live sky).
typedef struct {
    int16_t x, n;
    uint8_t b;
} srun_t;
static uint16_t *s_sc;          // the colors, premultiplied
static uint8_t *s_sa;           // the alpha
static srun_t *s_sr;            // the runs
static int32_t s_srow[SH + 1];  // the first run of each row
static int s_sw, s_snr, s_strip_place = -1, s_strip_dx;
static float s_strip_s, s_strip_x0, s_strip_y;
static bool s_strip_lcd;  // the strip is in the LCD byte order
static void r_strip(rc_t *RC, int dx)
{
    if (!s_sc) {
        return;
    }
    for (int y = s_cy0; y < s_cy1; y++) {
        uint16_t *dst = PX(0, y);
        const uint16_t *src = &s_sc[y * s_sw + dx];
        const uint8_t *al = &s_sa[y * s_sw + dx];
        for (int r = s_srow[y]; r < s_srow[y + 1]; r++) {
            int x0 = s_sr[r].x - dx, x1 = x0 + s_sr[r].n;
            if (x0 >= s_cx1) {
                break;
            }
            if (x1 <= s_cx0) {
                continue;
            }
            if (x0 < s_cx0) {
                x0 = s_cx0;
            }
            if (x1 > s_cx1) {
                x1 = s_cx1;
            }
            if (!s_sr[r].b) {
                memcpy(dst + x0, src + x0, (size_t)(x1 - x0) * 2);
                continue;
            }
            for (int x = x0; x < x1; x++) {
                kc_t c = s_strip_lcd ? SWP(src[x]) : src[x];
                dst[x] = WRV(addc(mix(RDP(&dst[x]), 0, al[x]), c >> 11, (c >> 5) & 63, c & 31, 256));
            }
        }
    }
}

// ---------------------------------------------------------------- the game state
enum {
    P_RIM,
    P_ROOM,
    P_SHOP,
    P_LAMP,
    P_DOCK,  // night 1 (the lighthouse)
    P_CART,
    P_TOWN,
    P_OFFICE,
    P_GREEN,
    P_CAVES,
    P_DEEP,  // night 2 (the old mine)
    P_RING,
    P_SHIP,
    P_N
};  // night 3 (the ring, the ALBATROSS)
enum {
    W_NOGA,
    W_PIP,
    W_OREN,
    W_AVRAM,
    W_SHTILA,
    W_FILE,
    W_MIRA,
    W_N
};
enum {
    IT_TAPE,
    IT_WRENCH,
    IT_CELL,
    IT_TEA,
    IT_PRISM,
    IT_CRANK,
    IT_KEY,
    IT_FLOWER,
    IT_BIGCELL,
    IT_N
};
enum {
    V_NONE = -1,
    V_LOOK,
    V_TAKE,
    V_USE,
    V_TALK,
    V_GO
};
enum {
    H_TDOOR,
    H_HOUSE,
    H_SHED,
    H_TODOCK,
    H_CART,
    H_DISH,
    H_RDOOR,
    H_PLAYER,
    H_PHOTO,
    H_CLOCK,
    H_BED,
    H_WINDOW,
    H_KETTLE,
    H_TAPES,
    H_SDOOR,
    H_BENCH,
    H_SHELF,
    H_CRANK,
    H_PARTS,
    H_WRENCH,
    H_STAIRS,
    H_LENS,
    H_PRISM,
    H_LOGBOOK,
    H_MOTOR,
    H_VIEW,
    H_TORIM,
    H_OREN,
    H_CRATES,
    H_OFFICE,
    H_PAD,
    H_BOARD,
    H_STATION,
    H_ODOOR,
    H_GDOOR,
    H_MINE,
    H_NOTICE,
    H_HEADFRAME,  // the mine town
    H_OEXIT,
    H_TERMINAL,
    H_GENERATOR,
    H_CABINET,
    H_STAFF,
    H_OWINDOW,  // the company office
    H_GEXIT,
    H_SHTILA,
    H_TORTOISE,
    H_FLOWER,
    H_GLAMPS,  // the greenhouse
    H_CEXIT,
    H_FORK,
    H_ICE,
    H_DRILL,  // the ice caves
    H_DEXIT,
    H_CHART,
    H_LAKE,  // the deep hall
    H_POD,
    H_CONSOLE,
    H_BEACON,
    H_SHIPLOG,
    H_SWINDOW,  // the ALBATROSS
    H_PIP,
    H_N
};
#define F_TAPE      0x0001u  // the tape is in the bag (or was)
#define F_WRENCH    0x0002u
#define F_HEARD     0x0004u  // NOGA heard the tape
#define F_OREN      0x0008u  // NOGA talked to OREN
#define F_OPENED    0x0010u  // the opening: the meteor cracked the prism, the lamp is dark
#define F_CELL      0x0020u  // the cell of the clock is in the bag (or in PIP)
#define F_PIP       0x0040u  // PIP is awake
#define F_TEA       0x0080u
#define F_TEA_GIVEN 0x0100u  // OREN has the tea; NOGA has the spare prism
#define F_LOGREAD   0x0200u  // the note about the spare prisms
#define F_OLDOUT    0x0400u  // the cracked prism is out
#define F_PRISM_IN  0x0800u
#define F_CODE      0x1000u   // the light code is set: the lamp is on
#define F_STORM     0x2000u   // the storm: the motor stopped
#define F_CRANK     0x4000u   // the hand crank is in the bag
#define F_NIGHT1    0x8000u   // the hauler passed: the end of night 1
#define F_ASKED     0x10000u  // NOGA asked OREN for the prism
// night 2
#define F_N2     (1ull << 17)  // the opening of night 2 was played
#define F_KEY    (1ull << 18)  // OREN gave the key of the rail cart
#define F_RIDE   (1ull << 19)  // the first ride to the mine town
#define F_POWER  (1ull << 20)  // the generator gave the town power
#define F_FILES  (1ull << 21)  // NOGA read the search files
#define F_FORK   (1ull << 22)  // NOGA saw the dark fork in the caves
#define F_FLOWER (1ull << 23)  // SHTILA gave the light flower
#define F_DEEP   (1ull << 24)  // the right tunnel: the deep hall
#define F_NIGHT2 (1ull << 25)  // the orbit chart: the end of night 2
// night 3
#define F_N3       (1ull << 26)  // the opening of night 3 was played
#define F_BIGCELL  (1ull << 27)  // OREN gave a ship cell
#define F_PIPCELL  (1ull << 28)  // PIP has the ship cell
#define F_SENT     (1ull << 29)  // PIP flies to the ring
#define F_FLIGHT   (1ull << 30)  // PIP is on the ALBATROSS
#define F_POD      (1ull << 31)  // PIP found MIRA in her pod
#define F_AUTO     (1ull << 32)  // the autopilot needs a guide light
#define F_SHIPCALL (1ull << 33)  // the ship flashed the code to the lighthouse
#define F_GUIDED   (1ull << 34)  // the ship is home (the guide game is done)
#define F_DAWN     (1ull << 35)  // the landing and the talk at dawn are done
#define F_STAY     (1ull << 36)  // the end: NOGA and MIRA stay (else they leave)
#define F_DONE     (1ull << 37)  // the end was played
#define F_MLOG     (1ull << 38)  // PIP played the log of MIRA

typedef struct {
    uint8_t id, place;
    int16_t x, y, w, h;  // the box in the world (y up is negative)
    int16_t walk;        // where NOGA stands for it
    int8_t verb;         // the usual action
    int8_t to;           // V_GO: the place
    int16_t to_x;        // V_GO: where NOGA comes in
    uint16_t name;
} hot_t;

typedef struct {
    float x0, x1;    // the camera limits
    float wx0, wx1;  // where NOGA can walk
    float s_play;    // the play zoom (screen pixels for one unit)
    float top;       // the camera never shows above this world y
    float plx, ply;  // the giant planet: the screen point at the play framing (plx < 0: none)
    uint16_t name;
} place_t;

typedef struct {
    float x, y;  // the feet
    int face;    // +1 right, -1 left
    float tx;    // the walk target
    bool walking;
    bool run;     // a double tap: she runs
    float phase;  // the walk cycle
    float talk;   // > 0: the mouth moves
} hero_t;

static hero_t s_n;  // NOGA
static float s_pipx, s_pipy, s_pipvx, s_pipvy, s_pip_talk;
static int s_pip_face = 1;
static float s_oren_talk, s_shtila_talk, s_mira_talk;
static int s_place = P_RIM;
static uint64_t s_flags;
static uint32_t s_inv, s_seen;
static float s_t;     // seconds since enter
static float s_idle;  // seconds with no input
static bool s_title = true;
static bool s_has_save;
static float s_fade;    // 0..1 the black
static int s_fade_dir;  // +1 to black, -1 from black
static int s_go_place = -1;
static float s_go_x;
static int s_verb = V_NONE;  // the selected action button
static int s_item = -1;      // the selected item
static bool s_bag, s_map;
static int s_label_hot = -1;
static float s_label_t;
static int s_pend_hot = -1, s_pend_verb = V_NONE, s_pend_item = -1;  // the action after the walk
static float s_flash;  // the lamp flash toward the camera (the flare), 0..1
static float s_flash_x, s_flash_y;
static int s_drag_item = -1;
static int s_drag_x, s_drag_y;
static int s_press_btn = -1;
static bool s_long_done;  // a long press acted already (no tap after it)
static float s_step_t;
static float s_tilt;
static int s_fps_n;
static int64_t s_fps_t0;
static int64_t s_last_ms;
static int64_t s_frame_last, s_frame_max;
static int64_t s_mx_upd, s_mx_rec, s_mx_play, s_mx_svc,
        s_mx_gap;  // the slowest parts (us)     // the time between two frames, and the most in a log period

// the queue of actions (talks, walks, waits)
enum {
    OP_SAY,
    OP_WALK,
    OP_WAIT,
    OP_FLAG,
    OP_GIVE,
    OP_FACE,
    OP_EVENT,
    OP_SHOT,
    OP_TAKE,
    OP_FLAGH
};
enum {
    EV_METEORS,
    EV_HIT,
    EV_PIPWAKE,
    EV_STORM,
    EV_CRANK,
    EV_HAULER,
    EV_ANSWER,
    EV_END,
    EV_SFX_UP,
    EV_N2,
    EV_RIDE,
    EV_GEN,
    EV_POWER,
    EV_TUNNELS,
    EV_DEEP,
    EV_SHTILA,
    EV_END2,
    EV_N3,
    EV_PIPCELL,
    EV_FLY,
    EV_SHIP,
    EV_SHIPCALL,
    EV_TOLAMP,
    EV_CODE3,
    EV_GUIDE,
    EV_DAWN,
    EV_LAND,
    EV_MIRA,
    EV_CHOICE,
    EV_LIFTOFF,
    EV_FINAL,
    EV_SHAKE,
    EV_FINALSHOT
};
enum {
    SH_OPEN,
    SH_CRANK,
    SH_RING,
    SH_GEN,
    SH_CHART,
    SH_GUIDE,
    SH_LAND,
    SH_LIFT,
    SH_N
};
enum {
    PANEL_NONE,
    PANEL_CODE,
    PANEL_TUNNEL,
    PANEL_END
};
static int s_shot = -1;                          // a scripted camera shot (SH_*), or -1
static bool s_cam_jump;                          // the camera goes to its target at once (a new place)
static bool s_strip_soon;                        // a new place: make its strip in the black frame
static int s_panel;                              // the code panel is open
static bool s_crank, s_crank_has, s_crank_done;  // the crank game; a finger on it; the end started
static float s_crank_ang, s_crank_knob, s_crank_last, s_crank_acc, s_crank_spd, s_crank_p, s_crank_click;
static bool s_card;  // the end card of the night
static float s_card_t;
static int s_card_night;  // 1, 2: the end of that night; 3: the end of the game (and the credits)
static int s_crank_kind;  // 0 the lamp (the storm), 1 the generator of the office
static bool s_hide_noga;  // NOGA and PIP are not in this view (the crank: they are in the lamp room)
static int s_prev_place;
static float s_meteor_t = -1, s_hit_t = -1, s_answer_t = -1, s_bolt_t, s_storm_t = 3, s_hauler_x;
static bool s_hauler_go;
static int s_goal_last = -1;  // the goal of the last frame (a new one: a note)
static float s_toast_t;
static bool s_mus_on;
static int s_mus_phase = -1;
static float s_mus_wait = -1, s_mus_vol;
#define QE_QMAX     40  // the action queue of KEEPER: 40 actions
#define QE_NO_PLACE 1   // KEEPER has its own places and saves (no qe_place.inc)
#include "qeng/qe_queue.inc"
static int s_qrun;    // the runs of the queue (one more each time it is empty): a talk is in one run
static bool s_hurry;  // a tap hurries the walk of the script now (3 times faster)
#include "qeng/qe_ops.inc"

static void save(void);
#include "keeper_world.inc"

// ---------------------------------------------------------------- the save
static void save(void)
{
    if (s_title) {
        return;
    }
    store_set("k_place", (uint32_t)s_place);
    store_set("k_x", (uint32_t)(int)s_n.x);
    store_set("k_flags", (uint32_t)s_flags);
    store_set("k_flags2", (uint32_t)(s_flags >> 32));
    store_set("k_inv", s_inv);
    store_set("k_seen", s_seen);
    store_set("k_save", 1);
}

// ---------------------------------------------------------------- places and walking
static void cam_snap(void);
static void enter_place(int p, float x)
{
    s_place = p;
    s_seen |= 1u << p;
    const place_t *pl = &PLACES[p];
    s_n.x = clampf(x, pl->wx0, pl->wx1);
    s_n.y = 0;
    s_n.tx = s_n.x;
    s_n.walking = false;
    s_pipx = s_n.x - s_n.face * 28;
    s_pipy = -62;
    s_pipvx = s_pipvy = 0;
    s_pend_hot = -1;
    s_verb = V_NONE;
    s_item = -1;
    s_bag = false;
    s_label_hot = -1;
    cam_snap();
    save();
    s_strip_soon = true;
}
// NOGA walks 109 units a second; she runs by herself to a target farther than RUN_FAR (and
// to an exit), and acts at once when she is ACT_NEAR or nearer to the place of the thing
#define RUN_FAR  350
#define ACT_NEAR 40
static void walk_to(float x)
{
    const place_t *pl = &PLACES[s_place];
    s_n.tx = clampf(x, pl->wx0, pl->wx1);
    if (fabsf(s_n.tx - s_n.x) > 2) {
        s_n.walking = true;
        s_n.face = s_n.tx > s_n.x ? 1 : -1;
    }
    if (fabsf(s_n.tx - s_n.x) > RUN_FAR) {
        s_n.run = true;
    }
}

// ---------------------------------------------------------------- the camera director
static float play_scale(void)
{
    return PLACES[s_place].s_play;
}
static float floor_cam_y(float s)
{
    return (VIEW_CY - FLOOR_Y) / s;
}
static void cam_limits(cam_t *c)
{
    const place_t *pl = &PLACES[s_place];
    float half = SW / 2.0f / c->s;
    if (pl->x1 - pl->x0 <= 2 * half) {
        c->x = (pl->x0 + pl->x1) / 2;
    } else {
        c->x = clampf(c->x, pl->x0 + half, pl->x1 - half);
    }
    float ybot = c->y + (SH - VIEW_CY) / c->s, ytop = c->y - VIEW_CY / c->s;
    if (ybot > 70) {
        c->y -= ybot - 70;
    }
    if (ytop < pl->top) {
        c->y += pl->top - ytop;
    }
}
// A short ease of the camera to the play framing or into a talk shot: into a talk 0.6 s, back to play
// 0.5 s (from the idle film 1 s, from a scene shot 0.8 s). It starts and stops soft and ends exactly on the framing,
// so the strip works at once (a spring camera needs about 3 s to settle, and the still layer is drawn live all that time).
static float s_ease_t, s_ease_len;  // (no start values: .bss is in PSRAM; cam_snap sets s_ease_t and s_cam_kind)
static cam_t s_ease_c0;
static int s_cam_kind;   // the framing of the last frame: 0 another shot (the film, a scene), 1 play, 2 talk
static bool s_film_was;  // the last frame was a shot of the idle film
static void cam_snap(void)
{
    float s = play_scale();
    CT = (cam_t){s_n.x, floor_cam_y(s), s, 0};
    cam_limits(&CT);
    C = CT;
    C_s0 = s;
    C_ax = C.x;
    C_ay = C.y;
    s_bg_key = -1;
    s_ease_t = -1;
    s_cam_kind = 1;
}
// the idle film: a wide shot, NOGA and PIP, the face, a shot of the place
static int s_cine = -1;
static float s_cine_t;
static bool s_cam_play;  // the camera aims at the play framing (no talk shot, no film)
static bool s_cam_talk;  // the camera aims at a talk shot
static void head_pos(int who, float *x, float *y);
static float s_cvx, s_cvy, s_cvs, s_cvr;  // the speeds of the camera (the springs)
static int s_talk_who = -1;               // the one who talks in the talk shot
static int s_talk_pt;                     // the other person of the talk
static float s_talk_hold;
static int s_talk_run;  // the run of the queue of that talk
// The camera zooms in only for a talk with another person: PIP, OREN, SHTILA, MIRA (not her log, not the
// tape of AVRAM, not the files). On a line of NOGA: the person of the talk in this run of the queue, or the next one
// who talks in the queue (before a walk or an event). NOGA's own lines (LOOK, the hints) keep the play framing.
static bool is_partner(int w)
{
    return w == W_PIP || w == W_OREN || w == W_SHTILA || (w == W_MIRA && flag(F_GUIDED));
}
static int talk_partner(void)
{
    if (!(busy() && s_op_on && s_say_who >= 0)) {
        return -1;
    }
    if (is_partner(s_say_who)) {
        return s_say_who;
    }
    if (s_say_who != W_NOGA) {
        return -1;
    }
    if (s_talk_hold > 0 && s_talk_run == s_qrun && s_talk_pt >= 0) {
        return s_talk_pt;
    }
    for (int i = s_qi + 1; i < s_qn; i++) {
        if (s_q[i].op == OP_SAY) {
            if (is_partner(s_q[i].a)) {
                return s_q[i].a;
            }
        } else if (s_q[i].op == OP_WALK || s_q[i].op == OP_EVENT || s_q[i].op == OP_SHOT) {
            break;
        }
    }
    return -1;
}
// the title: a slow pan along the place at the play framing (the strip of the place: the still layer is not drawn live)
static float s_title_t;  // seconds of the title
static float title_x(void)
{
    const place_t *pl = &PLACES[s_place];
    float half = SW / 2.0f / play_scale(), a = pl->x0 + half, b = pl->x1 - half;
    if (b <= a) {
        return (pl->x0 + pl->x1) / 2;
    }
    float u0 = clampf((300 - a) / (b - a), 0, 1);  // (it starts at NOGA: 30 s to one end, 30 s back)
    return a + (b - a) * (0.5f - 0.5f * cosf(acosf(1 - 2 * u0) + s_title_t * 2 * PI_F / 60));
}
static void cam_update(float dt)
{
    float s0 = play_scale();
    // a small tilt looks along the place, as in WHITE CITY (1.5 to 6 degrees, a smooth curve)
    float ta = fabsf(s_tilt), tu = clampf((ta - 0.026f) / (0.105f - 0.026f), 0, 1);
    float look = (s_tilt > 0 ? 1 : -1) * tu * tu * (3 - 2 * tu) * SW / 2.0f / s0 * 0.75f;
    cam_t t = {s_n.x + (s_n.walking ? s_n.face * SW / 2.0f / s0 * 0.35f : 0) + look, floor_cam_y(s0), s0, 0};
    float w = 5.0f;  // the speed of the spring: higher follows faster
    s_cam_play = false;
    s_cam_talk = false;
    // the talk shot stays between the lines of one talk (no zoom out and in between two lines)
    int pt = talk_partner();
    if (pt >= 0) {
        s_talk_pt = pt;
        s_talk_who = s_say_who;
        s_talk_hold = 0.8f;
        s_talk_run = s_qrun;
    } else if (s_talk_hold > 0) {
        s_talk_hold -= dt;
    }
    bool talk = s_talk_hold > 0 && s_talk_who >= 0 && (busy() || s_talk_hold > 0.5f);
    bool film = false;
    if (s_title) {
        t.x = title_x();
        s_cine = -1;
        s_cam_play = true;
    } else if (mode_cam(dt, &t, &w)) {
        s_cine = -1;
        if (K_RND && s_place != P_RING) {
            t.s *= 0.84f;  // (the round frame: the scene shots a little wider)
        }
    } else if (s_shot >= 0) {
        const float *d = SHOTDEF[s_shot];
        t = (cam_t){d[0], d[1], s0 * d[2] * (K_RND ? 0.84f : 1), 0};
        w = 2.4f;
        s_cine = -1;
    } else if (talk && !s_hide_noga) {
        // a close shot of the one who talks: the head and the shoulders fill the free rows (no line count change: mk_room.py)
        float hx, hy, ty0 = DLG_H + 4, ty1 = K_BAR ? SH : SH - BTN - 8;
        head_pos(s_talk_who, &hx, &hy);
        float s = fminf(SW / 120.0f, (ty1 - ty0) / 40.0f), lead = s_talk_who == W_NOGA ? s_n.face * 6.0f : 0;
        t = (cam_t){hx + lead, hy - (((ty0 + ty1) / 2.0f + 4) - VIEW_CY) / s, s, 0};
        w = 3.0f;
        s_cam_talk = true;
        s_cine = -1;
    } else if (s_idle > 8 && !s_n.walking && !s_bag && !s_map && !s_panel && !s_card && !s_crank && s_place != P_SHIP) {
        film = true;
        if (s_cine < 0) {
            s_cine = 0;
            s_cine_t = 0;
        }
        s_cine_t += dt;
        static const float DUR[4] = {5, 4.5f, 4, 4.5f};
        if (s_cine_t > DUR[s_cine]) {
            s_cine = (s_cine + 1) & 3;
            s_cine_t = 0;
        }
        const shot_t *f = &SHOTS[s_place];
        float hx, hy;
        head_pos(W_NOGA, &hx, &hy);
        if (s_cine == 0) {
            t = (cam_t){f->wx, f->wy, s0 * f->wide, 0.02f};
        } else if (s_cine == 1) {
            t = (cam_t){(s_n.x + s_pipx) / 2, (-36 + s_pipy) / 2 + 6, s0 * 1.7f, -0.025f};
        } else if (s_cine == 2) {
            t = (cam_t){hx + s_n.face * 6, hy + 2, fminf(SW / 90.0f, SH / 56.0f), 0.015f};
        } else {
            t = (cam_t){f->fx, f->fy, s0 * f->fz, -0.02f};
        }
        w = 1.6f;
    } else {
        s_cine = -1;
        s_cam_play = true;
    }
    // keep NOGA in the frame (the head first)
    if (s_shot < 0 && !s_hide_noga && !mode_on() && !s_title) {
        float hx, hy;
        head_pos(W_NOGA, &hx, &hy);
#if K_RND
        // the round frame: the head stays in a disc in the middle of the circle (not at the edge, not under the
        // buttons on the arc at the bottom)
        float sx = (hx - t.x) * t.s, sy = VIEW_CY + (hy - t.y) * t.s - (SH / 2.0f - 12), d = sqrtf(sx * sx + sy * sy),
              lim = SW * 0.32f;
        if (d > lim) {
            t.x += sx * (1 - lim / d) / t.s;
            t.y += sy * (1 - lim / d) / t.s;
        }
#else
        float half = SW / 2.0f / t.s - 24 / t.s, vt = VIEW_CY / t.s - 20 / t.s, vb = (SH - VIEW_CY) / t.s - 10 / t.s;
        if (hx < t.x - half) {
            t.x = hx + half;
        }
        if (hx > t.x + half) {
            t.x = hx - half;
        }
        if (hy < t.y - vt) {
            t.y = hy + vt;
        }
        if (hy > t.y + vb) {
            t.y = hy - vb;
        }
#endif
    }
    cam_limits(&t);
    // a new framing (play or talk): the short ease to it
    int kind = s_cam_talk ? 2 : s_cam_play ? 1 : 0;
    if (kind != s_cam_kind) {
        s_ease_t = -1;
        if (kind) {
            s_ease_c0 = C;
            s_ease_t = 0;
            s_ease_len = kind == 2 ? 0.6f : s_cam_kind == 2 ? 0.5f : s_film_was ? 1.0f : 0.8f;
        }
        s_cam_kind = kind;
    }
    s_film_was = film;
    if (s_cam_jump) {
        C = t;
        s_cvx = s_cvy = s_cvs = s_cvr = 0;
        s_cam_jump = false;
        s_ease_t = -1;
    }
    CT = t;
    float sdt = dt;  // (the time of the spring step: none in a frame of the ease)
    if (s_ease_t >= 0) {
        s_ease_t += dt;
        float u = clampf(s_ease_t / s_ease_len, 0, 1), e = u * u * (3 - 2 * u);
        C.x = lerpf(s_ease_c0.x, t.x, e);
        C.y = lerpf(s_ease_c0.y, t.y, e);
        C.roll = lerpf(s_ease_c0.roll, t.roll, e);
        C.s = expf(lerpf(logf(s_ease_c0.s), logf(t.s), e));
        s_cvx = s_cvy = s_cvs = s_cvr = 0;
        if (u >= 1) {
            C = t;
            s_ease_t = -1;
        }
        sdt = 0;
    }
    // a critically damped spring for each value: it starts soft and stops soft; small steps keep it stable
    float px = C.x, ls = logf(C.s), lt = logf(CT.s), wz = w * 0.85f;
    int n = (int)ceilf(sdt / 0.01f);
    if (n < 1) {
        n = 1;
    }
    if (n > 12) {
        n = 12;
    }
    float h = sdt / n;
    for (int i = 0; i < n && h > 0; i++) {
        s_cvx += (w * w * (CT.x - C.x) - 2 * w * s_cvx) * h;
        C.x += s_cvx * h;
        s_cvy += (w * w * (CT.y - C.y) - 2 * w * s_cvy) * h;
        C.y += s_cvy * h;
        s_cvs += (wz * wz * (lt - ls) - 2 * wz * s_cvs) * h;
        ls += s_cvs * h;
    }
    if (h > 0) {
        C.s = expf(ls);  // (no spring step: the zoom stays exact)
    }
    float lean = (s_cam_play || h <= 0) ? 0 : clampf(-(C.x - px) / fmaxf(sdt, 1e-3f) * 0.00012f * C.s, -0.03f, 0.03f);
    for (int i = 0; i < n && h > 0; i++) {
        s_cvr += (w * w * (CT.roll + lean - C.roll) - 2 * w * s_cvr) * h;
        C.roll += s_cvr * h;
    }
    if (s_cam_play) {
        // settle exactly on the play framing (then the strip cache works)
        if (fabsf(C.s - CT.s) < CT.s * 0.003f && fabsf(s_cvs) < 0.03f) {
            C.s = CT.s;
            s_cvs = 0;
        }
        if (fabsf(C.y - CT.y) * C.s < 0.6f && fabsf(s_cvy) * C.s < 3) {
            C.y = CT.y;
            s_cvy = 0;
        }
        if (fabsf(C.roll) < 0.002f && fabsf(s_cvr) < 0.01f) {
            C.roll = 0;
            s_cvr = 0;
        }
    }
    if (s_shake > 0) {
        s_shake = fmaxf(0, s_shake - dt * 6);
        s_shx = (noisef(s_t * 23) - 0.5f) * s_shake * 6;
        s_shy = (noisef(s_t * 29 + 7) - 0.5f) * s_shake * 6;
    } else {
        s_shx = s_shy = 0;
    }
}
// ---------------------------------------------------------------- the strip cache: build and use
static void strip_free(void)
{
    free(s_sc);
    free(s_sa);
    free(s_sr);
    s_sc = NULL;
    s_sa = NULL;
    s_sr = NULL;
    s_strip_place = -1;
}
// The strip is made in chunks of 256 columns: the still layer on black goes straight into the colors, the
// one on white into a buffer of one chunk (no second buffer as big as the strip). With no memory the strip stays
// failed (no colors) until the place, the zoom or the byte order change, and one line in the log gives the free
// PSRAM and the largest block (it does not try again in each frame).
#define CHUNK 256
static bool s_draw_list;  // the frames draw with the display list (each render sets it)
static void strip_fail(const char *what, int w)
{
    strip_free();
    s_strip_place = s_place;
    ESP_LOGW(TAG, "strip of place %d: no memory for the %s (%d x %d, %u KB); PSRAM free %u KB, the largest block %u KB",
             s_place, what, w, SH, (unsigned)((size_t)w * SH * 3 / 1024),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024));
    (void)what;
    (void)w;
}
static void strip_build(void)
{
    strip_free();
    s_strip_place = s_place;
    float s0 = play_scale();
    s_strip_s = s0;
    s_strip_lcd = s_lcdo;
    const place_t *pl = &PLACES[s_place];
    float half = SW / 2.0f / s0, xa = pl->x0 + half, xb = pl->x1 - half;
    if (xb < xa) {
        xa = xb = (pl->x0 + pl->x1) / 2;
    }
    cam_t c = {xa, floor_cam_y(s0), s0, 0};
    cam_limits(&c);
    int w = (int)ceilf((xb - xa) * s0) + SW + 2;
    w = (w + 1) & ~1;
    s_sc = heap_caps_malloc((size_t)w * SH * 2, MALLOC_CAP_SPIRAM);
    s_sa = heap_caps_malloc((size_t)w * SH, MALLOC_CAP_SPIRAM);
    uint16_t *tmp = heap_caps_malloc((size_t)CHUNK * SH * 2, MALLOC_CAP_SPIRAM);
    if (!s_sc || !s_sa || !tmp) {
        free(tmp);
        strip_fail("colors", w);
        return;
    }
    // draw the still layer twice, chunk by chunk: on black (into the colors) and on white (into tmp); then the alpha
    // of the chunk from the green of the two drawings
    cam_t sc = C;
    float ss0 = C_s0, sax = C_ax, say = C_ay, shx = s_shx, shy = s_shy;
    bool rec = s_rec;
    uint16_t *kfb = s_fb;
    int kst = s_st, kr0 = s_row0, k0 = s_cx0, k1 = s_cy0, k2 = s_cx1, k3 = s_cy1, kpm = s_pm, kpa = s_pa;
    kc_t kpc = s_pc;
    C_s0 = s0;
    C_ax = c.x;
    C_ay = c.y;
    s_shx = s_shy = 0;
    s_rec = false;
    for (int x0 = 0; x0 < w; x0 += CHUNK) {
        int n = w - x0 < CHUNK ? w - x0 : CHUNK;
        C = c;
        C.x = xa + x0 / s0;  // (x = x0 of the strip at the left edge of the screen)
        for (int pass = 0; pass < 2; pass++) {
            if (pass) {
                s_fb = tmp;
                s_st = n;
                memset(tmp, 0xFF, (size_t)n * SH * 2);
            } else {
                s_fb = s_sc + x0;
                s_st = w;
                for (int y = 0; y < SH; y++) {
                    memset(&s_sc[(size_t)y * w + x0], 0, (size_t)n * 2);
                }
            }
            s_row0 = 0;
            s_cx0 = 0;
            s_cy0 = 0;
            s_cx1 = n;
            s_cy1 = SH;
            place_still(s_place);
        }
        for (int y = 0; y < SH; y++) {
            const uint16_t *cb = &s_sc[(size_t)y * w + x0], *cw = &tmp[(size_t)y * n];
            uint8_t *al = &s_sa[(size_t)y * w + x0];
            for (int i = 0; i < n; i++) {
                uint16_t b = s_lcdo ? SWP(cb[i]) : cb[i], wh = s_lcdo ? SWP(cw[i]) : cw[i];
                int a = 255 - (((wh >> 5) & 63) - ((b >> 5) & 63)) * 255 / 63;
                al[i] = (uint8_t)(a > 250 ? 255 : a < 5 ? 0 : a);
            }
        }
    }
    C = sc;
    C_s0 = ss0;
    C_ax = sax;
    C_ay = say;
    s_shx = shx;
    s_shy = shy;
    s_rec = rec;
    s_fb = kfb;
    s_st = kst;
    s_row0 = kr0;
    s_cx0 = k0;
    s_cy0 = k1;
    s_cx1 = k2;
    s_cy1 = k3;
    s_pm = kpm;
    s_pa = kpa;
    s_pc = kpc;
    free(tmp);
    // the runs
    int nr = 0;
    for (int pass = 0; pass < 2; pass++) {
        if (pass) {
            s_sr = heap_caps_malloc((size_t)(nr ? nr : 1) * sizeof(srun_t), MALLOC_CAP_SPIRAM);
            if (!s_sr) {
                strip_fail("runs", w);
                return;
            }
        }
        nr = 0;
        for (int y = 0; y < SH; y++) {
            if (pass) {
                s_srow[y] = nr;
            }
            const uint8_t *al = &s_sa[(size_t)y * w];
            int kind = -1, x0 = 0;
            for (int x = 0; x <= w; x++) {
                int k = x < w ? (al[x] == 0 ? 0 : al[x] == 255 ? 1 : 2) : 0;
                if (k != kind) {
                    if (kind > 0) {
                        if (pass) {
                            s_sr[nr] = (srun_t){(int16_t)x0, (int16_t)(x - x0), (uint8_t)(kind == 2)};
                        }
                        nr++;
                    }
                    kind = k;
                    x0 = x;
                }
            }
        }
        if (pass) {
            s_srow[SH] = nr;
        }
    }
    s_sw = w;
    s_snr = nr;
    s_strip_x0 = xa;
    s_strip_y = c.y;
    ESP_LOGI(TAG, "strip of place %d: %d x %d, %d runs", s_place, w, SH, nr);
}
// true when the camera is on the play framing (also on the title) and the strip of the place is ready
static bool strip_ready(void)
{
    if (!s_cam_play) {
        return false;
    }
    float s0 = play_scale();
    if (C.s != s0 || C.roll != 0 || s_shx != 0 || s_shy != 0) {
        return false;
    }
    if (s_strip_place != s_place || s_strip_s != s0 || s_strip_lcd != s_lcdo) {
        strip_build();
    }
    if (!s_sc || fabsf(C.y - s_strip_y) > 0.01f) {
        return false;
    }
    int dx = (int)lroundf((C.x - s_strip_x0) * s0);
    if (dx < 0 || dx > s_sw - SW) {
        return false;
    }
    s_strip_dx = dx;
    return true;
}
static void strip_draw(void)
{
    if (!s_rec) {
        r_strip(RC, s_strip_dx);
        return;
    }
    dl_t *d = dl_new(DL_STRIP, 0, 0, SH);
    if (d) {
        d->i[0] = s_strip_dx;
    }
}
// on the play framing the camera x goes to whole pixels of the strip (the live shapes stay on it)
static void cam_grid(void)
{
    float s0 = play_scale();
    if (!s_cam_play || C.s != s0 || C.roll != 0) {
        return;
    }
    const place_t *pl = &PLACES[s_place];
    float xa = pl->x0 + SW / 2.0f / s0;
    C.x = xa + roundf((C.x - xa) * s0) / s0;
}

// ---------------------------------------------------------------- talk and actions
static void head_pos(int who, float *x, float *y)
{
    if (speaker_pos(who, x, y)) {
        return;
    }
    if (who == W_PIP) {
        *x = s_pipx;
        *y = s_pipy;
        return;
    }
    if (who == W_OREN) {
        *x = OREN_X;
        *y = -48;
        return;
    }
    if (who == W_AVRAM) {
        player_pos(x, y);
        return;
    }
    *x = s_n.x + s_n.face * 1.2f;
    *y = s_n.y - 52;
}
static int u8len(const char *s)
{
    int n = 0;
    for (; *s; s++) {
        if ((*s & 0xC0) != 0x80) {
            n++;
        }
    }
    return n;
}
static void pip_chirp(void)
{
    sfx_tone(880, 1320, 70, W_SINE, 70);
    sfx_tone(1320, 990, 90, W_SINE, 60);
}
static void start_op(const op_t *o)
{
    s_op_on = true;
    s_op_t = 0;
    switch (o->op) {
    case OP_SAY:
        s_say_who = o->a;
        s_say_line = o->b;
        s_op_len = 1.4f + u8len(tr(o->b)) * 0.055f;
        if (o->a == W_PIP) {
            pip_chirp();
        }
        break;
    case OP_WALK:
        walk_to(o->a);
        break;
    case OP_WAIT:
        s_op_len = o->a / 1000.0f;
        break;
    case OP_FLAG:
        s_flags |= (uint32_t)(uint16_t)o->a | ((uint32_t)(uint16_t)o->b << 16);
        save();
        break;
    case OP_FLAGH:
        s_flags |= (uint64_t)((uint32_t)(uint16_t)o->a | ((uint32_t)(uint16_t)o->b << 16)) << 32;
        save();
        break;
    case OP_GIVE:
        s_inv |= 1u << o->a;
        sfx_play(SFX_COIN);
        save();
        break;
    case OP_FACE:
        s_n.face = o->a;
        break;
    case OP_EVENT:
        ev_run(o->a);
        break;
    case OP_SHOT:
        s_shot = o->a;
        break;
    case OP_TAKE:
        s_inv &= ~(1u << o->a);
        save();
        break;
    }
}
static bool op_done(const op_t *o)
{
    switch (o->op) {
    case OP_SAY:
    case OP_WAIT:
        return s_op_t >= s_op_len;
    case OP_WALK:
        return !s_n.walking;
    default:
        return true;
    }
}
static void run_ops(float dt)
{
    for (int guard = 0; guard < 8 && s_qi < s_qn; guard++) {
        op_t *o = &s_q[s_qi];
        if (!s_op_on) {
            start_op(o);
        }
        s_op_t += dt;
        dt = 0;
        if (!op_done(o)) {
            break;
        }
        s_op_on = false;
        s_say_who = -1;
        s_qi++;
        s_hurry = false;
    }
    if (s_qi >= s_qn) {
        s_qi = s_qn = 0;
        s_qrun++;
        s_hurry = false;
    }
    float tk = (s_op_on && s_say_who >= 0) ? 1 : 0;
    s_n.talk = (s_say_who == W_NOGA) ? tk : 0;
    s_pip_talk = (s_say_who == W_PIP) ? tk : 0;
    s_oren_talk = (s_say_who == W_OREN) ? tk : 0;
    s_shtila_talk = (s_say_who == W_SHTILA) ? tk : 0;
    s_mira_talk = (s_say_who == W_MIRA) ? tk : 0;
}

static void act(int verb, int h, int item)
{
    if (item >= 0) {
        if (!use_item(item, h)) {
            say(W_NOGA, L_NO_ITEM);
            if (flag(F_OPENED) && !flag(F_DAWN)) {
                say(W_NOGA, hint_line());
            }
        }
        return;
    }
    if (verb == V_GO) {
        hot_dest(h, &s_go_place, &s_go_x);
        s_fade_dir = 1;
        sfx_play(SFX_CLICK);
        return;
    }
    if (!act_place(verb, h)) {
        if (verb == V_TAKE) {
            say(W_NOGA, L_NO_TAKE);
        } else if (verb == V_USE) {
            say(W_NOGA, L_NO_USE);
        } else if (verb == V_TALK) {
            say(W_NOGA, L_NO_TALK);
        } else {
            say(W_NOGA, look_line(h));
        }
    }
}
static void go_hot(int h, int verb, int item)
{
    const hot_t *ht = &HOTS[h];
    s_label_hot = h;
    s_label_t = 1.8f;
    if (verb == V_NONE) {
        verb = hot_verb(h);
    }
    // near the place of the thing: she acts at once (no small walk)
    if (h == H_PIP || ht->walk < 0 ||
        (fabsf(ht->walk - s_n.x) <= ACT_NEAR && !(h == H_OREN && fabsf(s_n.x - OREN_X) < 24))) {
        s_n.walking = false;
        s_n.run = false;
        s_pend_hot = -1;
        s_n.face = hot_cx(h) > s_n.x ? 1 : -1;
        act(verb, h, item);
        return;
    }
    s_pend_hot = h;
    s_pend_verb = verb;
    s_pend_item = item;
    walk_to(ht->walk);
    if (verb == V_GO) {
        s_n.run = true;  // (to an exit she runs)
    }
    if (!s_n.walking) {
        s_pend_hot = -1;
        s_n.face = hot_cx(h) > s_n.x ? 1 : -1;
        act(verb, h, item);
    }
}

// ---------------------------------------------------------------- the user interface
enum {
    B_MAP,
    B_BAG,
    B_LOOK,
    B_TAKE,
    B_USE,
    B_TALK,
    B_N
};
#if K_RND
// the round frame: the buttons on the arc at the bottom of the circle, left to right MAP, BAG, LOOK, TAKE, USE, TALK.
// Each one is as far out as its outer corner allows (4 px in from the circle), with a gap of 4 px to the next one.
static int16_t s_kbx[B_N], s_kby[B_N];
static bool s_barc;
static float arc_r(float a, float R, float h)
{
    float k = h * (sinf(a) + cosf(a));
    return -k + sqrtf(k * k - 2 * h * h + R * R);
}
static void btn_arc(void)
{
    if (s_barc) {
        return;
    }
    float c = SW / 2.0f, R = SW / 2.0f - 4, h = BTN / 2.0f;
    // TAKE: its left edge 2 px right of the middle (bisect for the angle)
    float lo = 0, hi = 1.4f;
    for (int k = 0; k < 30; k++) {
        float m = (lo + hi) / 2;
        if (arc_r(m, R, h) * sinf(m) < 2 + h) {
            lo = m;
        } else {
            hi = m;
        }
    }
    float a = lo, px = 0, py = 0;
    for (int b = B_TAKE; b < B_N; b++) {
        if (b > B_TAKE) {
            while (a < 1.5f) {
                a += 0.004f;
                float r = arc_r(a, R, h), dx = fabsf(r * sinf(a) - px), dy = fabsf(r * cosf(a) - py);
                if ((dx > dy ? dx : dy) >= BTN + 4) {
                    break;
                }
            }
        }
        float r = arc_r(a, R, h);
        px = r * sinf(a);
        py = r * cosf(a);
        s_kbx[b] = (int16_t)lroundf(c + px - h);
        s_kby[b] = (int16_t)lroundf(c + py - h);
        int m = B_TAKE - 1 - (b - B_TAKE);  // the mirror: USE - BAG, TALK - MAP ...
        s_kbx[m] = (int16_t)(SW - s_kbx[b] - BTN);
        s_kby[m] = s_kby[b];
    }
    s_barc = true;
}
#endif
static void btn_rect(int b, int *x, int *y, int *w, int *h)
{
    *w = *h = BTN;
#if K_RND
    btn_arc();
    *x = s_kbx[b];
    *y = s_kby[b];
    return;
#endif
#if K_BAR
    if (b == B_MAP) {
        *x = 6;
        *y = 48;
    } else if (b == B_BAG) {
        *x = 6;
        *y = 48 + BTN + 6;
    } else {
        int i = b - B_LOOK;
        *x = SW - 6 - 2 * BTN - 6 + (i & 1) * (BTN + 6);
        *y = 48 + (i >> 1) * (BTN + 6);
    }
#else
    *y = SH - BTN - 4;
    if (b == B_MAP) {
        *x = 7;
    } else if (b == B_BAG) {
        *x = 7 + BTN + 6;
    } else {
        *x = SW - 7 - 4 * BTN - 3 * 6 + (b - B_LOOK) * (BTN + 6);
    }
#endif
}
// the button under a finger: each button owns its whole zone (the columns at the ends of the 3.49,
// the bar at the bottom of the CoreS3), so a fat finger never misses it
static int hit_button(int x, int y)
{
    for (int b = 0; b < B_N; b++) {
        int bx, by, bw, bh;
        btn_rect(b, &bx, &by, &bw, &bh);
        if (x >= bx - 5 && x < bx + bw + 5 && y >= by - 5 && y < by + bh + 5) {
            return b;
        }
    }
    return -1;
}
// the icons: big filled shapes (white = the icon, black = a hole), drawn once into masks; s = the half size
static void draw_icon_kind(int b, float x, float y, float s, kc_t c)
{
    screen_mat();
    s_sh = 0;
    kc_t h = 0;
    if (b == B_LOOK) {
        float p[48];
        for (int i = 0; i < 12; i++) {
            float u = -1 + i / 5.5f;
            p[i * 2] = x + u * s * 1.05f;
            p[i * 2 + 1] = y - (1 - u * u) * s * 0.62f;
        }
        for (int i = 0; i < 12; i++) {
            float u = 1 - i / 5.5f;
            p[24 + i * 2] = x + u * s * 1.05f;
            p[24 + i * 2 + 1] = y + (1 - u * u) * s * 0.62f;
        }
        poly(p, 24, c);
        ell(x, y, s * 0.42f, s * 0.42f, h);
        ell(x, y, s * 0.24f, s * 0.24f, c);
    } else if (b == B_TAKE) {
        float palm[] = {x - 0.62f * s, y - 0.05f * s, x + 0.62f * s, y - 0.05f * s, x + 0.55f * s, y + 0.75f * s,
                        x + 0.1f * s,  y + 1.0f * s,  x - 0.35f * s, y + 0.9f * s,  x - 0.62f * s, y + 0.5f * s};
        poly(palm, 6, c);
        float fx[4] = {-0.47f, -0.16f, 0.16f, 0.47f}, fh[4] = {0.62f, 0.95f, 0.9f, 0.62f};
        for (int i = 0; i < 4; i++) {
            seg(x + fx[i] * s, y + 0.1f * s, x + fx[i] * s, y - fh[i] * s, s * 0.27f, c);
        }
        seg(x - 0.55f * s, y + 0.4f * s, x - 0.95f * s, y - 0.05f * s, s * 0.27f, c);
    } else if (b == B_USE) {
        for (int i = 0; i < 8; i++) {
            float a = i * PI_F / 4;
            seg(x + cosf(a) * s * 0.5f, y + sinf(a) * s * 0.5f, x + cosf(a) * s * 0.95f, y + sinf(a) * s * 0.95f,
                s * 0.3f, c);
        }
        ell(x, y, s * 0.7f, s * 0.7f, c);
        ell(x, y, s * 0.28f, s * 0.28f, h);
    } else if (b == B_TALK) {
        float p[] = {x - s,         y - 0.75f * s, x + s,         y - 0.75f * s, x + s,
                     y + 0.45f * s, x + 0.05f * s, y + 0.45f * s, x - 0.55f * s, y + 1.0f * s,
                     x - 0.4f * s,  y + 0.45f * s, x - s,         y + 0.45f * s};
        poly(p, 7, c);
        for (int i = -1; i <= 1; i++) {
            ell(x + i * 0.48f * s, y - 0.15f * s, s * 0.14f, s * 0.14f, h);
        }
    } else if (b == B_MAP) {
        for (int i = 0; i < 3; i++) {
            float x0 = x - s + i * 0.68f * s, x1 = x0 + 0.6f * s, up = (i & 1) ? 0.12f : -0.12f;
            float p[] = {x0, y - 0.8f * s + up * s, x1, y - 0.8f * s - up * s,
                         x1, y + 0.8f * s - up * s, x0, y + 0.8f * s + up * s};
            poly(p, 4, c);
        }
        ell(x + 0.02f * s, y - 0.05f * s, s * 0.16f, s * 0.16f, h);
    } else {
        float p[] = {x - 0.8f * s,  y - 0.35f * s, x + 0.8f * s,  y - 0.35f * s,
                     x + 0.95f * s, y + 0.95f * s, x - 0.95f * s, y + 0.95f * s};
        poly(p, 4, c);
        float q[18];
        for (int i = 0; i < 9; i++) {
            float a = PI_F + i * PI_F / 8;
            q[i * 2] = x + cosf(a) * s * 0.42f;
            q[i * 2 + 1] = y - 0.35f * s + sinf(a) * s * 0.55f;
        }
        pline(q, 9, s * 0.2f, c);
        rect(x - 0.3f * s, y + 0.05f * s, 0.6f * s, 0.12f * s, h);
    }
}
// the icons are drawn once into masks (they have many small shapes)
static uint8_t *s_icon[B_N];
static void r_icon(rc_t *RC, int b, int x, int y, kc_t c)
{
    if (!s_icon[b]) {
        return;
    }
    uint16_t v = WRV(c);
    for (int j = 0; j < BTN; j++) {
        int yy = y + j;
        if (yy < s_cy0 || yy >= s_cy1) {
            continue;
        }
        const uint8_t *m = &s_icon[b][j * BTN];
        uint16_t *p = PX(0, yy);
        for (int i = 0; i < BTN; i++) {
            if (m[i] && x + i >= s_cx0 && x + i < s_cx1) {
                p[x + i] = v;
            }
        }
    }
}
static void icon_blit(int b, int x, int y, kc_t c)
{
    if (!s_icon[b]) {
        uint16_t *tmp = heap_caps_malloc(BTN * BTN * 2, MALLOC_CAP_SPIRAM);
        s_icon[b] = heap_caps_malloc(BTN * BTN, MALLOC_CAP_SPIRAM);
        if (!tmp || !s_icon[b]) {
            free(tmp);
            free(s_icon[b]);
            s_icon[b] = NULL;
            return;
        }
        uint16_t *fb = s_fb;
        bool rec = s_rec;
        int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1, r0 = s_row0;
        mat_t m = M;
        s_rec = false;
        s_row0 = 0;
        s_fb = tmp;
        s_st = BTN;
        s_cx0 = 0;
        s_cy0 = 0;
        s_cx1 = BTN;
        s_cy1 = BTN;
        memset(tmp, 0, BTN * BTN * 2);
        draw_icon_kind(b, BTN / 2.0f, BTN / 2.0f, BTN * 0.31f, C_WHITE);
        for (int i = 0; i < BTN * BTN; i++) {
            s_icon[b][i] = tmp[i] ? 255 : 0;
        }
        s_fb = fb;
        s_st = SW;
        s_rec = rec;
        s_row0 = r0;
        M = m;
        s_cx0 = c0;
        s_cy0 = c1;
        s_cx1 = c2;
        s_cy1 = c3;
        free(tmp);
    }
    if (!s_rec) {
        r_icon(RC, b, x, y, c);
        return;
    }
    dl_t *d = dl_new(DL_ICON, 0, (float)y, (float)(y + BTN));
    if (d) {
        d->i[0] = b;
        d->i[1] = x;
        d->i[2] = y;
        d->i[3] = c;
    }
}
static void draw_button(int b)
{
    int x, y, w, h;
    btn_rect(b, &x, &y, &w, &h);
    bool on =
            (b >= B_LOOK && s_verb == b - B_LOOK) || (b == B_BAG && s_bag) || (b == B_MAP && s_map) || s_press_btn == b;
    bool hint = b == B_TALK && s_say_who == W_PIP && s_op_on;
    rbox(x, y, w, h, 9, on || hint ? C_UIA : KC(0x0c1226), 238);
    rbox_edge(x, y, w, h, 9, on || hint ? KC(0xfff0c8) : C_UIA, 230);
    rbox_edge(x + 1, y + 1, w - 2, h - 2, 8, on || hint ? KC(0xfff0c8) : C_UIA, 120);
    icon_blit(b, x, y, on || hint ? KC(0x1a1206) : KC(0xfff4e0));
}

// the items, drawn as small paper pictures (screen coordinates; s = the half size)
static void draw_item(int it, float x, float y, float s)
{
    screen_mat();
    s_sh = 2;
    float k = s / 10;
    if (it == IT_TAPE) {
        float p[] = {x - 10 * k, y - 6.5f * k, x + 10 * k, y - 6.5f * k,
                     x + 10 * k, y + 6.5f * k, x - 10 * k, y + 6.5f * k};
        poly(p, 4, KC(0x2b2338));
        s_sh = 0;
        rect(x - 7 * k, y - 4.5f * k, 14 * k, 5 * k, KC(0xebe1c8));
        ell(x - 4 * k, y + 2.6f * k, 2.2f * k, 2.2f * k, KC(0xd9a441));
        ell(x + 4 * k, y + 2.6f * k, 2.2f * k, 2.2f * k, KC(0xd9a441));
        rect(x - 6 * k, y - 3.8f * k, 12 * k, 1.2f * k, C_STRIPE);
    } else if (it == IT_WRENCH) {
        float p[] = {x - 9 * k,    y + 5 * k,    x + 5 * k,    y - 5 * k,
                     x + 6.5f * k, y - 3.2f * k, x - 7.5f * k, y + 6.8f * k};
        poly(p, 4, KC(0x9aa3b8));
        s_sh = 0;
        ell(x + 6.5f * k, y - 5 * k, 4 * k, 4 * k, KC(0x9aa3b8));
        ell(x + 8 * k, y - 6.5f * k, 2 * k, 2 * k, C_UI);
        ell(x - 8.2f * k, y + 6 * k, 2.6f * k, 2.6f * k, KC(0x9aa3b8));
    } else if (it == IT_CELL) {
        ell(x, y, 8 * k, 8 * k, KC(0xd9a441));
        s_sh = 0;
        ell(x, y, 5.5f * k, 5.5f * k, KC(0xb8862e));
        rect(x - 1 * k, y - 4 * k, 2 * k, 8 * k, KC(0xfff0c8));
        rect(x - 4 * k, y - 1 * k, 8 * k, 2 * k, KC(0xfff0c8));
    } else if (it == IT_TEA) {
        float p[] = {x - 6 * k, y - 4 * k, x + 5 * k, y - 4 * k, x + 4 * k, y + 7 * k, x - 5 * k, y + 7 * k};
        poly(p, 4, KC(0xece4d2));
        s_sh = 0;
        ell(x + 6 * k, y + 1 * k, 3 * k, 3.5f * k, KC(0xece4d2));
        ell(x + 6 * k, y + 1 * k, 1.5f * k, 2 * k, C_UI);
        rect(x - 5 * k, y - 3 * k, 9 * k, 2 * k, KC(0x8a5a32));
        for (int i = 0; i < 2; i++) {
            seg(x - 2 * k + i * 4 * k, y - 6 * k, x - 1 * k + i * 4 * k, y - 10 * k, 1.2f * k, KC(0xd0d8e8));
        }
    } else if (it == IT_PRISM) {
        float p[] = {x, y - 9 * k, x + 8 * k, y + 6 * k, x - 8 * k, y + 6 * k};
        poly(p, 3, KC(0xbfe8f4));
        s_sh = 0;
        float q[] = {x, y - 9 * k, x + 2 * k, y + 6 * k, x - 8 * k, y + 6 * k};
        poly(q, 3, KC(0x8fd3e6));
        seg(x - 1 * k, y - 5 * k, x - 4 * k, y + 2 * k, 1.2f * k, C_WHITE);
    } else if (it == IT_KEY) {
        ell(x - 5 * k, y, 5 * k, 5 * k, C_BRASS);
        s_sh = 0;
        ell(x - 5 * k, y, 2.2f * k, 2.2f * k, C_UI);
        rect(x - 1 * k, y - 1.3f * k, 10 * k, 2.6f * k, C_BRASS);
        rect(x + 5 * k, y + 1 * k, 2 * k, 4 * k, C_BRASS);
        rect(x + 8 * k, y + 1 * k, 1.6f * k, 3 * k, C_BRASS);
    } else if (it == IT_FLOWER) {
        float p[] = {x - 6 * k, y + 2 * k, x + 6 * k, y + 2 * k, x + 4.5f * k, y + 9 * k, x - 4.5f * k, y + 9 * k};
        poly(p, 4, KC(0xb8643a));
        s_sh = 0;
        seg(x, y + 2 * k, x + 2 * k, y - 4 * k, 1.2f * k, KC(0x4f9a5a));
        ell(x - 2.5f * k, y - 1 * k, 2.6f * k, 1.2f * k, KC(0x5cb06a));
        for (int i = 0; i < 6; i++) {
            float a = i * 1.047f + 0.3f;
            ell(x + 2 * k + cosf(a) * 3 * k, y - 6 * k + sinf(a) * 3 * k, 1.8f * k, 1.8f * k, KC(0xfff0a0));
        }
        ell(x + 2 * k, y - 6 * k, 2 * k, 2 * k, KC(0xffb84d));
    } else if (it == IT_BIGCELL) {
        rect(x - 5 * k, y - 8 * k, 10 * k, 16 * k, KC(0x3e8a9a));
        s_sh = 0;
        rect(x - 2 * k, y - 10 * k, 4 * k, 2 * k, KC(0x9aa3b8));
        rect(x - 3.5f * k, y - 5 * k, 7 * k, 10 * k, KC(0x2c6270));
        float b[] = {x + 1 * k, y - 4 * k,    x - 2.5f * k, y + 1 * k,    x, y + 1 * k,
                     x - 1 * k, y + 4.5f * k, x + 2.5f * k, y - 0.5f * k, x, y - 0.5f * k};
        poly(b, 6, KC(0xfff0a0));
    } else {
        seg(x - 7 * k, y + 7 * k, x - 7 * k, y - 6 * k, 3 * k, KC(0x9aa3b8));
        seg(x - 7 * k, y - 6 * k, x + 6 * k, y - 6 * k, 3 * k, KC(0x9aa3b8));
        s_sh = 0;
        ell(x + 7 * k, y - 6 * k, 3 * k, 3 * k, C_STRIPE);
    }
    s_sh = 0;
}
static const uint16_t ITEM_NAME[IT_N] = {L_I_TAPE,  L_I_WRENCH, L_I_CELL,   L_I_TEA,    L_I_PRISM,
                                         L_I_CRANK, L_I_KEY,    L_I_FLOWER, L_I_BIGCELL};
static int held_items(int *list)
{
    int n = 0;
    for (int i = 0; i < IT_N; i++) {
        if (s_inv >> i & 1) {
            list[n++] = i;
        }
    }
    return n;
}
static void bag_rect(int *x, int *y, int *w, int *h)
{
    int list[IT_N], n = held_items(list);
    int slots = n < 1 ? 1 : n;
    *w = slots * (BTN + 6) + 6;
    *h = BTN + 12;
#if K_RND
    if (n == 0) {
        *w = 170;
    }
    btn_arc();
    *x = SW / 2 - *w / 2;
    *y = s_kby[B_LOOK] - *h - 6;  // (in the middle, over the arc of the buttons)
    return;
#elif K_BAR
    *x = 6 + BTN + 8;
    *y = 48 + BTN + 6 - 6;
#else
    *x = 4;
    *y = SH - BTN - 4 - *h - 6;
#endif
    if (n == 0) {
        *w = 170;
    }
}
static int bag_slot_at(int x, int y)
{
    int bx, by, bw, bh, list[IT_N], n = held_items(list);
    bag_rect(&bx, &by, &bw, &bh);
    if (x < bx || x >= bx + bw || y < by || y >= by + bh) {
        return -2;
    }
    int i = (x - bx - 6) / (BTN + 6);
    return (i >= 0 && i < n) ? list[i] : -1;
}
static void draw_bag(void)
{
    int bx, by, bw, bh, list[IT_N], n = held_items(list);
    bag_rect(&bx, &by, &bw, &bh);
    rbox(bx, by, bw, bh, 9, C_UI, 215);
    rbox_edge(bx, by, bw, bh, 9, C_UIA, 160);
    if (!n) {
        text_at(&KF_LABEL, tr(L_EMPTY), bx + bw / 2.0f, by + bh / 2 + 4, C_UIT, 255);
        return;
    }
    for (int i = 0; i < n; i++) {
        int x = bx + 6 + i * (BTN + 6), y = by + 6;
        bool sel = list[i] == s_item;
        rbox(x, y, BTN, BTN, 7, sel ? C_UIA : KC(0x1d2440), 230);
        if (list[i] != s_drag_item) {
            draw_item(list[i], x + BTN / 2.0f, y + BTN / 2.0f, BTN * 0.36f);
        }
    }
}

#if K_RND
// ---- the round frame: text in the circle
// wrap a text into lines whose widths follow the circle: line i has its base line at base + i * lh (margin: at each end)
static int cap_wrap(const kfont_t *f, const char *s, int base, int lh, int margin, span_t *out, int maxl)
{
    int n = 0;
    while (s && *s && n < maxl) {
        while (*s == ' ') {
            s++;
        }
        if (!*s) {
            break;
        }
        int y = base + n * lh;
        int w = (int)(2 * rnd_hw((float)(y - f->asc), (float)(y + 5))) - 2 * margin;
        if (n == maxl - 1) {
            w += 60;  // (the last line: a word that does not fit goes a little nearer the edge)
        }
        if (w < 40) {
            break;
        }
        if (!wrap(f, s, w, &out[n], 1)) {
            break;
        }
        s = out[n].s + out[n].n;
        n++;
    }
    return n;
}
// the lines of cap_wrap, centred (Hebrew too: each line is laid out by text_line)
static void cap_text(const kfont_t *f, const span_t *L, int n, int base, int lh, kc_t c, int a)
{
    for (int i = 0; i < n; i++) {
        text_line(f, L[i].s, L[i].n, SW / 2.0f - text_w(f, L[i].s, L[i].n) / 2.0f, base + i * lh, c, a);
    }
}
// the cap of the circle over the row y1: a plate of paper with an edge (the dialog, the note of a new goal)
static void draw_cap(int y1, kc_t col, int a, kc_t edge, int ea)
{
    screen_mat();
    s_sh = 0;
    float c = SW / 2.0f, R = SW / 2.0f - 2, dy = c - y1;
    if (dy >= R) {
        return;
    }
    float a0 = acosf(dy / R);  // the half angle of the cap (from straight up)
    float p[2 * 42], q[2 * 84];
    int n = 0;
    for (int i = 0; i <= 40; i++) {
        float t = -a0 + 2 * a0 * i / 40.0f;
        p[n * 2] = c + R * sinf(t);
        p[n * 2 + 1] = c - R * cosf(t);
        n++;
    }
    poly_a(p, n, col, a);
    // the edge: a band of 1.6 px along the arc, and the line at the bottom
    for (int i = 0; i <= 40; i++) {
        float t = -a0 + 2 * a0 * i / 40.0f, r = R - 1.6f;
        q[i * 2] = p[i * 2];
        q[i * 2 + 1] = p[i * 2 + 1];
        q[(81 - i) * 2] = c + r * sinf(t);
        q[(81 - i) * 2 + 1] = c - r * cosf(t);
    }
    poly_a(q, 82, edge, ea);
    float b[8] = {p[0], y1 - 1.6f, p[80], y1 - 1.6f, p[80], (float)y1, p[0], (float)y1};
    poly_a(b, 4, edge, ea);
}
#endif
// the dialog box at the top
static void draw_dialog(void)
{
    if (!(s_op_on && s_say_who >= 0)) {
        return;
    }
    static const uint16_t WHO[W_N] = {L_W_NOGA, L_W_PIP, L_W_OREN, L_W_AVRAM, L_W_SHTILA, L_W_FILE, L_W_MIRA};
    int wl = WHO[s_say_who];
    if (s_say_who == W_NOGA && s_place == P_SHIP) {
        wl = L_W_RADIO;  // NOGA talks to PIP on the radio
    }
    if (s_say_who == W_MIRA && !flag(F_GUIDED)) {
        wl = L_W_MIRALOG;  // her log on the ship
    }
    if (s_say_who == W_FILE && s_place == P_SHIP) {
        wl = L_W_AUTO;
    }
    const char *who = tr(wl), *txt = tr(s_say_line);
#if K_RND
    {
        // the round frame: the cap at the top of the circle; the name in the narrow top, the lines under it as wide as
        // the circle lets them be
        int a = (int)clampf(s_op_t * 8, 0, 1) * 255, lh = 21, nb = 34, tb = nb + 23;
        span_t L[5];
        int nl = cap_wrap(&KF_TEXT, txt, tb, lh, 12, L, 5);
        draw_cap(tb + (nl - 1) * lh + 10, C_UI, a * 205 / 255, C_UIA, a * 110 / 255);
        kc_t wc = s_say_who == W_PIP      ? C_UIP
                  : s_say_who == W_AVRAM  ? KC(0xc9b8ff)
                  : s_say_who == W_OREN   ? KC(0xf08a5d)
                  : s_say_who == W_SHTILA ? KC(0x9ae88a)
                  : s_say_who == W_FILE   ? KC(0x8fd3e6)
                  : s_say_who == W_MIRA   ? KC(0xff9ec0)
                                          : C_UIA;
        text_line(&KF_NAME, who, (int)strlen(who), SW / 2.0f - text_w(&KF_NAME, who, (int)strlen(who)) / 2.0f, nb, wc,
                  a);
        cap_text(&KF_TEXT, L, nl, tb, lh, C_UIT, a);
        return;
    }
#endif
#if K_BAR
    int bx = BTN + 12, bw = SW - BTN - 12 - 2 * BTN - 26, by = 3;
#else
    int bx = 4, bw = SW - 8, by = 4;
    {
        // the CoreS3: the name on its own row, the text in the full width under it
        int lh = 21;
        int a = (int)clampf(s_op_t * 8, 0, 1) * 255;
        span_t L[3];
        int nl = wrap(&KF_TEXT, txt, bw - 16, L, 3);
        int bh = 24 + nl * lh + 6;
        rbox(bx, by, bw, bh, 9, C_UI, a * 205 / 255);
        rbox_edge(bx, by, bw, bh, 9, C_UIA, a * 110 / 255);
        kc_t wc = s_say_who == W_PIP      ? C_UIP
                  : s_say_who == W_AVRAM  ? KC(0xc9b8ff)
                  : s_say_who == W_OREN   ? KC(0xf08a5d)
                  : s_say_who == W_SHTILA ? KC(0x9ae88a)
                  : s_say_who == W_FILE   ? KC(0x8fd3e6)
                  : s_say_who == W_MIRA   ? KC(0xff9ec0)
                                          : C_UIA;
        bool rtl = s_lang == 1;
        int nwid = text_w(&KF_NAME, who, (int)strlen(who));
        text_line(&KF_NAME, who, (int)strlen(who), rtl ? bx + bw - 8 - nwid : bx + 8, by + 19, wc, a);
        for (int i = 0; i < nl; i++) {
            int w = text_w(&KF_TEXT, L[i].s, L[i].n);
            text_line(&KF_TEXT, L[i].s, L[i].n, rtl ? bx + bw - 8 - w : bx + 8, by + 24 + 16 + i * lh, C_UIT, a);
        }
        return;
    }
#endif
    int maxl = 3;
    int a = (int)clampf(s_op_t * 8, 0, 1) * 255;
    int nw0 = text_w(&KF_NAME, who, (int)strlen(who)) + 10;
    span_t L0[3];
    int lh = 21, bh = wrap(&KF_TEXT, txt, bw - nw0 - 16, L0, maxl) * lh + 10;
    rbox(bx, by, bw, bh, 9, C_UI, a * 205 / 255);
    rbox_edge(bx, by, bw, bh, 9, C_UIA, a * 110 / 255);
    kc_t wc = s_say_who == W_PIP      ? C_UIP
              : s_say_who == W_AVRAM  ? KC(0xc9b8ff)
              : s_say_who == W_OREN   ? KC(0xf08a5d)
              : s_say_who == W_SHTILA ? KC(0x9ae88a)
              : s_say_who == W_FILE   ? KC(0x8fd3e6)
              : s_say_who == W_MIRA   ? KC(0xff9ec0)
                                      : C_UIA;
    int nw = text_w(&KF_NAME, who, (int)strlen(who)) + 10;
    span_t L[3];
    int nl = wrap(&KF_TEXT, txt, bw - nw - 16, L, maxl);
    int top = by + (bh - nl * lh) / 2 + 15;
    bool rtl = s_lang == 1;
    if (rtl) {
        text_line(&KF_NAME, who, (int)strlen(who), bx + bw - 8 - (nw - 10), top, wc, a);
    } else {
        text_line(&KF_NAME, who, (int)strlen(who), bx + 8, top, wc, a);
    }
    for (int i = 0; i < nl; i++) {
        int w = text_w(&KF_TEXT, L[i].s, L[i].n);
        float x = rtl ? bx + bw - nw - 8 - w : bx + nw + 8;
        text_line(&KF_TEXT, L[i].s, L[i].n, x, top + i * lh, C_UIT, a);
    }
}

// the exits: a glow and the name where they are, or an arrow at the edge of the screen
// the labels on the screen now (screen boxes): a new label moves up until it touches none of them
#define LAB_MAX 16
static int s_lab_n;
static int16_t s_lab[LAB_MAX][4];
static int16_t s_avoid[4];  // the head of NOGA (labels keep clear of it)
static bool lab_hits(int x0, int y0, int x1, int y1)
{
    if (x0 < s_avoid[2] && x1 > s_avoid[0] && y0 < s_avoid[3] && y1 > s_avoid[1]) {
        return true;
    }
    for (int i = 0; i < s_lab_n; i++) {
        if (x0 < s_lab[i][2] && x1 > s_lab[i][0] && y0 < s_lab[i][3] && y1 > s_lab[i][1]) {
            return true;
        }
    }
    for (int b = 0; b < B_N; b++) {
        int bx, by, bw, bh;
        btn_rect(b, &bx, &by, &bw, &bh);
        if (x0 < bx + bw + 4 && x1 > bx - 4 && y0 < by + bh + 4 && y1 > by - 4) {
            return true;
        }
    }
    return false;
}
// a label of the text s centred at x, with its base line near y: the place that touches no other label
// and no button (up first, then down); it is kept in the list. x stays clear of the button columns.
#if K_RND
static bool lab_in(float x, int y, int w)
{
    return fabsf(x - SW / 2.0f) + w / 2.0f + 4 <= rnd_hw((float)(y - 15), (float)(y + 5));
}
#else
static bool lab_in(float x, int y, int w)
{
    (void)x;
    (void)y;
    (void)w;
    return true;
}
#endif
static void lab_place(const char *s, float *x, int *y)
{
    // (labels show only when nobody talks: the top is under the goal note, not under the dialog)
    int w = text_w(&KF_NAME, s, (int)strlen(s)) + 8, top = K_BAR ? DLG_H + 16 : 72;
#if K_RND
    // the round frame: in the circle at the row of the label (the buttons: lab_hits)
    float hw0 = rnd_hw((float)(*y - 15), (float)(*y + 5));
    float xa = SW / 2.0f - hw0 + 6 + w / 2.0f, xb = SW / 2.0f + hw0 - 6 - w / 2.0f;
    int bot = SH - 40;
    top = 70;
    if (xa > xb) {
        xa = xb = SW / 2.0f;
    }
#elif K_BAR
    float xa = 6 + BTN + 6 + w / 2.0f, xb = SW - 6 - 2 * BTN - 12 - w / 2.0f;
    int bot = SH - 6;
#else
    float xa = 4 + w / 2.0f, xb = SW - 4 - w / 2.0f;
    int bot = SH - BTN - 12;
#endif
    if (*x < xa) {
        *x = xa;
    }
    if (*x > xb) {
        *x = xb;
    }
    int y0 = *y < top ? top : *y > bot ? bot : *y;
    int best = y0;
    float bx = *x;
    bool found = false;
    // up and down first; then a step to the side (to the middle of the screen first)
    for (int sxi = 0; sxi < 5 && !found; sxi++) {
        float dir = *x < SW / 2.0f ? 1 : -1;
        float xx = *x + (sxi == 0 ? 0 : (sxi & 1 ? dir : -dir) * ((sxi + 1) / 2) * (w + 6));
        if (xx < xa || xx > xb) {
            continue;
        }
        for (int k = 0; k < 12; k++) {
            int yy = y0 + (k & 1 ? 1 : -1) * ((k + 1) / 2) * 20;
            if (k == 0) {
                yy = y0;
            }
            if (yy < top || yy > bot) {
                continue;
            }
            bool in = !K_RND || lab_in(xx, yy, w);  // (the round frame: the whole label in the circle)
            if (in && !lab_hits((int)(xx - w / 2.0f), yy - 15, (int)(xx + w / 2.0f), yy + 5)) {
                best = yy;
                bx = xx;
                found = true;
                break;
            }
        }
    }
    *x = bx;
    *y = best;
    if (s_lab_n < LAB_MAX) {
        int16_t *r = s_lab[s_lab_n++];
        r[0] = (int16_t)(*x - w / 2.0f);
        r[1] = (int16_t)(best - 15);
        r[2] = (int16_t)(*x + w / 2.0f);
        r[3] = (int16_t)(best + 5);
    }
}
static void draw_exits(void)
{
    layer(1);
    int nl = 0, nr = 0;   // the arrows at each edge (one above the other)
    int ol = 0, orr = 0;  // the 3.49: the arrows of one edge side by side (x steps)
    // the arrows at the edges first (they do not move), then the labels in the scene (they move clear)
    for (int pass = 0; pass < 2; pass++) {
        for (int h = 0; h < H_N; h++) {
            const hot_t *ht = &HOTS[h];
            if (!hot_on(h) || hot_verb(h) != V_GO) {
                continue;
            }
            int to;
            float tox;
            hot_dest(h, &to, &tox);
            float sx, sy;
            xf(ht->x + ht->w / 2.0f, ht->y - 8, &sx, &sy);
            float pulse = 0.6f + 0.4f * sinf(s_t * 3 + h);
            const char *nm = tr(PLACES[to].name);
            bool goes = h == s_label_hot && s_label_t > 0;  // NOGA goes there: this label lights (no second label)
            bool inside = sx > 50 && sx < SW - (K_BAR ? 130 : 50);  // (the 3.49: not under the buttons)
#if K_RND
            inside = fabsf(sx - SW / 2.0f) < rnd_hw(sy - 10, sy + 10) - 44 &&
                     sy < SH - 60;  // (in the circle, over the buttons)
#endif
            if (inside != (pass == 1)) {
                continue;
            }
            if (inside) {
                glow_s(sx, sy + 6, goes ? 26 : 16, C_AMB, goes ? 200 : (int)(70 * pulse));
                float lx = sx;
                int ly = (int)sy;
                lab_place(nm, &lx, &ly);
                text_out(&KF_NAME, nm, lx, ly, goes ? C_WHITE : KC(0xffe2b0), 255);
            } else {
                bool left = sx <= 50 && sx < SW / 2;
#if K_RND
                // the round frame: at the edge of the circle in its middle rows, one above the other
                int ey = SH / 2 - 4 - 22 * (left ? nl++ : nr++);
                int ex = (int)(left ? SW / 2.0f - rnd_hw(ey - 9.0f, ey + 9.0f) + 15
                                    : SW / 2.0f + rnd_hw(ey - 9.0f, ey + 9.0f) - 15);
                (void)ol;
                (void)orr;
#elif K_BAR
                int ey = SH - 14;
#else
                int ey = SH - BTN - 16;
#endif
#if K_RND
#elif K_BAR
                int ex = left ? 10 + ol : SW - 10 - orr;  // side by side (above them: the buttons)
#else
                ey -= 20 * (left ? nl++ : nr++);  // one above the other (under them: the buttons)
                int ex = left ? 10 : SW - 10;
                (void)ol;
                (void)orr;
#endif
                screen_mat();
                s_sh = 0;
                float d = left ? -1 : 1;
                float p[6] = {ex + d * 6, (float)ey, ex - d * 3, ey - 7.0f, ex - d * 3, ey + 7.0f};
                poly_a(p, 3, C_AMB, (int)(220 * pulse));
                int w = text_w(&KF_NAME, nm, (int)strlen(nm));
                if (left) {
                    ol += w + 30;
                } else {
                    orr += w + 30;
                }
                (void)nl;
                (void)nr;
                text_out(&KF_NAME, nm, left ? ex + 10 + w / 2.0f : ex - 10 - w / 2.0f, ey + 4,
                         goes ? C_WHITE : KC(0xffe2b0), 255);
                if (s_lab_n < LAB_MAX) {
                    int16_t *r = s_lab[s_lab_n++];
                    r[0] = (int16_t)(left ? ex - 6 : ex - 12 - w);
                    r[1] = (int16_t)(ey - 11);
                    r[2] = (int16_t)(left ? ex + 12 + w : ex + 6);
                    r[3] = (int16_t)(ey + 9);
                }
                layer(1);
            }
        }
    }
}

// the map: a paper diagram of the places, and the goal. Two pages: the lighthouse, and the mine town;
// each has a node of the other page (the rail cart). On the ALBATROSS (PIP) the map has no places.
static bool map_town(void)
{
    return s_place >= P_TOWN && s_place <= P_DEEP;
}
static int map_list(int *L)
{
    int n = 0;
    if (s_place == P_SHIP || s_place == P_RING || s_place == P_CART) {
        return 0;
    }
    if (map_town()) {
        static const int T[6] = {P_TOWN, P_OFFICE, P_GREEN, P_CAVES, P_DEEP, P_RIM};
        for (int i = 0; i < 6; i++) {
            L[n++] = T[i];
        }
    } else {
        static const int T[5] = {P_RIM, P_ROOM, P_SHOP, P_LAMP, P_DOCK};
        for (int i = 0; i < 5; i++) {
            L[n++] = T[i];
        }
        if (s_seen >> P_TOWN & 1) {
            L[n++] = P_TOWN;
        }
    }
    return n;
}
static const kfont_t *map_box(int p, int *w, int *h);
static void map_node(int p, float *x, float *y)
{
    bool town = map_town();
#if K_RND
    {
        // the round frame: three rows over the middle of the circle; the side nodes as far out as the circle lets them
        int side = 0, row = 1;
        if (!town) {
            if (p == P_LAMP) {
                row = 0;
            } else if (p == P_TOWN) {
                side = 1;
                row = 0;
            } else if (p == P_DOCK) {
                side = -1;
            } else if (p == P_ROOM) {
                side = 1;
            } else if (p == P_SHOP) {
                row = 2;
            }
        } else {
            if (p == P_OFFICE) {
                row = 0;
            } else if (p == P_DEEP) {
                side = 1;
                row = 0;
            } else if (p == P_RIM) {
                side = -1;
            } else if (p == P_CAVES) {
                side = 1;
            } else if (p == P_GREEN) {
                row = 2;
            }
        }
        int w, h;
        map_box(p, &w, &h);
        float yy = SH / 2.0f - 80 + row * 52;
        float hw = rnd_hw(yy - h / 2.0f, yy + h / 2.0f), off = fminf(104, hw - w / 2.0f - 8);
        *x = SW / 2.0f + side * off;
        *y = yy;
        return;
    }
#endif
#if K_BAR
    float fx = 0.34f, ty = 0;  // ty: 0 the lower row, 1 the upper row
    if (!town) {
        if (p == P_DOCK) {
            fx = 0.14f;
        } else if (p == P_ROOM) {
            fx = 0.52f;
        } else if (p == P_SHOP) {
            fx = 0.70f;
        } else if (p == P_LAMP) {
            ty = 1;
        } else if (p == P_TOWN) {
            fx = 0.70f;
            ty = 1;
        }
    } else {
        if (p == P_RIM) {
            fx = 0.14f;
        } else if (p == P_GREEN) {
            fx = 0.52f;
        } else if (p == P_CAVES) {
            fx = 0.70f;
        } else if (p == P_OFFICE) {
            ty = 1;
        } else if (p == P_DEEP) {
            fx = 0.70f;
            ty = 1;
        }
    }
    *x = SW * fx;
    *y = (ty ? 54 : 97) + K_DY;
#else
    float px = 160, row = 1;  // the rows: 0, 1, 2
    if (!town) {
        if (p == P_LAMP) {
            row = 0;
        } else if (p == P_TOWN) {
            px = 265;
            row = 0;
        } else if (p == P_DOCK) {
            px = 55;
        } else if (p == P_ROOM) {
            px = 265;
        } else if (p == P_SHOP) {
            row = 2;
        }
    } else {
        if (p == P_OFFICE) {
            row = 0;
        } else if (p == P_DEEP) {
            px = 265;
            row = 0;
        } else if (p == P_RIM) {
            px = 55;
        } else if (p == P_CAVES) {
            px = 265;
        } else if (p == P_GREEN) {
            row = 2;
        }
    }
    *x = px;
    *y = 30 + row * 50;  // (rows 50 px apart: the boxes are 40 px)
#endif
}
// the box of a node: its size, and the font of its name
static const kfont_t *map_box(int p, int *w, int *h)
{
    bool known = s_seen >> p & 1;
    const char *s = known ? tr(PLACES[p].name) : "?";
    int maxw = K_BAR ? 112 : 100, minw = K_BAR ? 84 : 72;
    const kfont_t *f = &KF_NAME;
    int tw = text_w(f, s, (int)strlen(s));
    if (tw > maxw - 14) {
        f = &KF_LABEL;
        tw = text_w(f, s, (int)strlen(s));
    }
    *w = tw + 14 < minw ? minw : tw + 14;
    *h = K_BAR ? 34 : 40;  // (a big target for the thumb: 40 px on the CoreS3 frame, the hit 52)
    return f;
}
static int map_hit(int x, int y)
{
    int best = -1;
    float best_d = 1e9f;
    int L[8], n = map_list(L);
    for (int i = 0; i < n; i++) {
        float nx, ny;
        int w, h;
        map_node(L[i], &nx, &ny);
        map_box(L[i], &w, &h);
        // the nearest box wins (the hit zones of two rows can touch): the distance out of the box, then to its middle
        float ox = fabsf(x - nx) - w / 2.0f, oy = fabsf(y - ny) - h / 2.0f;
        if (ox < (K_BAR ? 4 : 6) && oy < 6) {
            float d = (ox > 0 ? ox : 0) + (oy > 0 ? oy : 0) + 0.01f * (fabsf(x - nx) + fabsf(y - ny));
            if (d < best_d) {
                best_d = d;
                best = L[i];
            }
        }
    }
    return best;
}
static void lang_rect(int *x, int *y, int *w, int *h)
{
#if K_RND
    *w = 84;
    *h = 34;
    *x = SW / 2 - 42;
    *y = SH / 2 - 136;  // (the round frame: at the top of the circle)
    return;
#endif
#if K_BAR
    *w = 84;
    *h = 36;
    *x = SW - *w - 8;
    *y = 8;
#else
    *w = 84;
    *h = 36;
    *x = 6;
    *y = 6;
#endif
}
static void draw_map(void)
{
    dim_screen(180);
    screen_mat();
    s_sh = 0;
    int L[8], n = map_list(L);
    // the paths between the places
    static const int8_t LINKS[2][5][2] = {
            {{P_RIM, P_LAMP}, {P_RIM, P_DOCK}, {P_RIM, P_ROOM}, {K_BAR ? P_ROOM : P_RIM, P_SHOP}, {P_RIM, P_TOWN}},
            {{P_TOWN, P_RIM},
             {P_TOWN, P_OFFICE},
             {P_TOWN, P_GREEN},
             {K_BAR ? P_GREEN : P_TOWN, P_CAVES},
             {P_CAVES, P_DEEP}}};
    for (int k = 0; k < 5 && n; k++) {
        int a = LINKS[map_town()][k][0], b = LINKS[map_town()][k][1];
        bool in_a = false, in_b = false;
        for (int i = 0; i < n; i++) {
            if (L[i] == a) {
                in_a = true;
            }
            if (L[i] == b) {
                in_b = true;
            }
        }
        if (!in_a || !in_b) {
            continue;
        }
        float x0, y0, x1, y1;
        map_node(a, &x0, &y0);
        map_node(b, &x1, &y1);
        seg(x0, y0, x1, y1, 3, C_IRONL);
    }
    for (int i = 0; i < n; i++) {
        int p = L[i];
        float nx, ny;
        map_node(p, &nx, &ny);
        bool known = s_seen >> p & 1, here = p == s_place;
        int w, h;
        const kfont_t *f = map_box(p, &w, &h);
        rbox((int)nx - w / 2, (int)ny - h / 2, w, h, 8, here ? C_UIA : known ? KC(0x26304f) : KC(0x161b2c), 240);
        rbox_edge((int)nx - w / 2, (int)ny - h / 2, w, h, 8, C_UIA, known ? 170 : 60);
        text_at(f, known ? tr(PLACES[p].name) : "?", nx, (int)ny + (f == &KF_NAME ? 5 : 4),
                here    ? KC(0x1a1206)
                : known ? C_UIT
                        : KC(0x6a7088),
                255);
    }
    // the log
    const char *lg = tr(L_LOG), *goal = tr(goal_line());
#if K_BAR
    text_line(&KF_NAME, lg, (int)strlen(lg), s_lang ? SW - 12 - text_w(&KF_NAME, lg, (int)strlen(lg)) : 12, 20, C_UIA,
              255);
    span_t G[2];
    int ng = wrap(&KF_TEXT, goal, SW - 24, G, 2);
    for (int i = 0; i < ng; i++) {
        text_line(&KF_TEXT, G[i].s, G[i].n, SW / 2.0f - text_w(&KF_TEXT, G[i].s, G[i].n) / 2.0f,
                  SH - 12 - (ng - 1 - i) * 19, C_UIT, 255);
    }
#elif K_RND
    // the round frame: the log under the map, its lines as wide as the circle lets them be
    text_at(&KF_NAME, lg, SW / 2.0f, SH / 2 + 74, C_UIA, 255);
    span_t G[3];
    int ng = cap_wrap(&KF_TEXT, goal, SH / 2 + 96, 21, 10, G, 3);
    cap_text(&KF_TEXT, G, ng, SH / 2 + 96, 21, C_UIT, 255);
#else
    text_at(&KF_NAME, lg, SW / 2.0f, SH - 60, C_UIA, 255);
    span_t G[2];
    int ng = wrap(&KF_TEXT, goal, SW - 20, G, 2);
    for (int i = 0; i < ng; i++) {
        text_line(&KF_TEXT, G[i].s, G[i].n, SW / 2.0f - text_w(&KF_TEXT, G[i].s, G[i].n) / 2.0f, SH - 40 + i * 19,
                  C_UIT, 255);
    }
#endif
    int lx, lyy, lw, lh;
    lang_rect(&lx, &lyy, &lw, &lh);
    rbox(lx, lyy, lw, lh, 8, C_UI, 230);
    rbox_edge(lx, lyy, lw, lh, 8, C_UIA, 170);
    text_at(&KF_NAME, tr(L_LANG), lx + lw / 2.0f, lyy + lh / 2 + 5, C_UIT, 255);
}

// the title screen
static void title_rect(int i, int *x, int *y, int *w, int *h)
{
    // i: 0 NEW GAME, 1 CONTINUE, 2 the language. Slot 0 is the big button: CONTINUE when a save
    // exists, else NEW GAME. With a save NEW GAME is at the side, away from CONTINUE (two missed taps at CONTINUE do not
    // land on it twice), and it asks for a second tap (NEW_ARMED).
    const int slot = i == 2 ? 2 : (i == 1 || !s_has_save) ? 0 : 1;
#if K_RND
    // the round frame: the big button in the middle of the circle, the row under it (the language, NEW GAME)
    *w = slot == 0 ? 184 : slot == 1 ? 96 : 120;
    *h = slot == 0 ? 48 : 44;
    *y = slot == 0 ? SH / 2 + 2 : SH / 2 + 56;
    *x = slot == 0 ? SW / 2 - 92 : slot == 1 ? SW / 2 + 16 : SW / 2 - 112;
    return;
#endif
#if K_BAR
    *w = slot == 0 ? 184 : slot == 1 ? 150 : 140;
    *h = slot == 0 ? 48 : 44;
    *y = (slot == 0 ? 114 : 116) + K_DY;
    *x = slot == 0 ? 59 : slot == 1 ? 431 : 267;
#else
    // CONTINUE, then a row: the language below it, NEW GAME at the right (all in the circle of the Watcher zoom)
    *w = slot == 0 ? 184 : slot == 1 ? 96 : 132;
    *h = slot == 0 ? 48 : 44;
    *y = slot == 0 ? 100 : 170;
    *x = slot == 0 ? 68 : slot == 1 ? 188 : 40;
#endif
}
// the first tap on NEW GAME (a save exists): the time of the title (s_title_t); a second tap 0.25-2.5 s later starts over
static float s_new_arm = -99;
#define NEW_ARM_S   2.5f
#define NEW_ARMED() (s_has_save && s_title_t - s_new_arm >= 0 && s_title_t - s_new_arm < NEW_ARM_S)
static const char *const NEW_AGAIN[2][2] = {
        {"TAP AGAIN", "הקש שוב"},
        {"TAP NEW GAME AGAIN TO START OVER. THE SAVE GOES.", "הקש שוב על משחק חדש כדי להתחיל מחדש. השמירה תימחק."}};
static void draw_title(void)
{
    // (no dim of the whole screen: the plate keeps the title clear, and the scene stays bright)
    const bool armed = NEW_ARMED();
    const char *t1 = tr(L_TITLE), *t2 = armed ? NEW_AGAIN[1][s_lang ? 1 : 0] : tr(L_SUB);
    const kc_t c2 = armed ? KC(0xffa284) : KC(0xffd89a);  // (the subtitle says that the save goes)
#if K_BAR
    {  // a plate under the title and the subtitle: they stay clear over the signs of the place
        int pw = text_w(&KF_TITLE, t1, (int)strlen(t1)), sw2 = text_w(&KF_TEXT, t2, (int)strlen(t2));
        pw = (pw > sw2 ? pw : sw2) + 36;
        if (pw > SW - 8) {
            pw = SW - 8;
        }
        rbox(SW / 2 - pw / 2, 10, pw, 76, 12, C_UI,
             236);  // (236: the signs of the place do not show through the title)
        rbox_edge(SW / 2 - pw / 2, 10, pw, 76, 12, C_UIA, 100);
    }
    text_at(&KF_TITLE, t1, SW / 2.0f, 50, KC(0xfff1d6), 255);
    text_at(&KF_TEXT, t2, SW / 2.0f, 76, c2, 255);
#elif K_RND
    {
        // the round frame: the cap at the top of the circle (as the dialog), the title and the subtitle in it
        // (a title that is too wide for one line in the cap: two lines)
        span_t SL[3], TL[2];
        int tb = 66, tn = cap_wrap(&KF_BIG, t1, tb, 27, 10, TL, 2), sb = tb + (tn - 1) * 27 + 26;
        int sn = cap_wrap(&KF_TEXT, t2, sb, 20, 12, SL, 3);
        draw_cap(sb + (sn - 1) * 20 + 10, C_UI, 236, C_UIA, 100);
        cap_text(&KF_BIG, TL, tn, tb, 27, KC(0xfff1d6), 255);
        cap_text(&KF_TEXT, SL, sn, sb, 20, c2, 255);
    }
#else
    span_t SL[2];
    int sn = wrap(&KF_TEXT, t2, SW - 16, SL, 2);  // (two lines on the CoreS3)
    {  // a plate under the title and the subtitle: they stay clear over the signs of the place
        int pw = text_w(&KF_BIG, t1, (int)strlen(t1));
        for (int i = 0; i < sn; i++) {
            int lw = text_w(&KF_TEXT, SL[i].s, SL[i].n);
            if (lw > pw) {
                pw = lw;
            }
        }
        pw += 24;
        if (pw > SW - 6) {
            pw = SW - 6;
        }
        rbox(SW / 2 - pw / 2, 13, pw, 64 + (sn - 1) * 19 + 8 - 13, 10, C_UI, 236);
        rbox_edge(SW / 2 - pw / 2, 13, pw, 64 + (sn - 1) * 19 + 8 - 13, 10, C_UIA, 100);
    }
    text_at(&KF_BIG, t1, SW / 2.0f, 42, KC(0xfff1d6), 255);
    for (int i = 0; i < sn; i++) {
        text_line(&KF_TEXT, SL[i].s, SL[i].n, SW / 2.0f - text_w(&KF_TEXT, SL[i].s, SL[i].n) / 2.0f, 64 + i * 19, c2,
                  255);
    }
#endif
    for (int i = 0; i < 3; i++) {
        if (i == 1 && !s_has_save) {
            continue;
        }
        int x, y, w, h;
        title_rect(i, &x, &y, &w, &h);
        const bool big = i == (s_has_save ? 1 : 0), warn = i == 0 && armed;
        rbox(x, y, w, h, 9, warn ? KC(0x96301e) : big ? C_UIA : C_UI, 225);
        if (warn) {  // the time that is left for the second tap
            int bw = (int)((w - 16) * (1 - (s_title_t - s_new_arm) / NEW_ARM_S));
            if (bw > 2) {
                rbox(x + 8, y + h - 7, bw, 3, 1, KC(0xfff1d6), 230);
            }
        }
        rbox_edge(x, y, w, h, 9, warn ? KC(0xffa284) : C_UIA, 180);
        const char *s = warn ? NEW_AGAIN[0][s_lang ? 1 : 0] : tr(i == 0 ? L_NEW : i == 1 ? L_CONT : L_LANG);
        text_at(&KF_NAME, s, x + w / 2.0f, y + h / 2 + 5, big ? KC(0x1a1206) : C_UIT, 255);
    }
}

// ---------------------------------------------------------------- input
// ---------------------------------------------------------------- the light code panel
static void panel_rect(int i, int *x, int *y, int *w, int *h)
{
#if K_RND
    *w = 88;
    *h = 84;
    *x = SW / 2 - 140 + i * 96;
    *y = SH / 2 - 42;  // (the round frame: in the middle of the circle)
#elif K_BAR
    *w = 104;
    *h = 78;
    *x = SW / 2 - 172 + i * 120;
    *y = 60 + K_DY;
#else
    *w = 92;
    *h = 84;
    *x = 12 + i * 102;
    *y = 84;
#endif
}
static void draw_panel(void)
{
    if (s_panel == PANEL_TUNNEL) {
        draw_tunnels();
        return;
    }
    if (s_panel == PANEL_END) {
        draw_choice();
        return;
    }
    dim_screen(170);
    text_out(&KF_BIG, tr(L_CODE), SW / 2.0f, K_BAR ? 42 + K_DY : 60 + K_RY, C_UIA, 255);
    for (int i = 0; i < 3; i++) {
        int x, y, w, h;
        panel_rect(i, &x, &y, &w, &h);
        rbox(x, y, w, h, 10, KC(0x0c1226), 240);
        rbox_edge(x, y, w, h, 10, C_UIA, 220);
        screen_mat();
        s_sh = 0;
        // the dots light one after the other, as the lamp would flash
        float c = fmodf(s_t, 2.2f);
        for (int d = 0; d <= i; d++) {
            float dx = x + w / 2.0f + (d - i / 2.0f) * 24;
            bool on = c > d * 0.35f && c < d * 0.35f + 0.22f;
            ell(dx, y + h / 2.0f, 8, 8, on ? KC(0xfff2c8) : C_AMB);
            if (on) {
                glow_s(dx, y + h / 2.0f, 18, C_AMB, 200);
            }
        }
    }
}
static void panel_tap(int x, int y)
{
    if (s_panel == PANEL_TUNNEL) {
        tunnel_tap(x, y);
        return;
    }
    if (s_panel == PANEL_END) {
        choice_tap(x, y);
        return;
    }
    for (int i = 0; i < 3; i++) {
        int bx, by, bw, bh;
        panel_rect(i, &bx, &by, &bw, &bh);
        if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
            code_choice(i);
            return;
        }
    }
    s_panel = PANEL_NONE;
    sfx_play(SFX_BACK);
}

// ---------------------------------------------------------------- the crank: turn the lamp by hand
#if K_RND
#define CR_X (SW / 2.0f + 64)  // (the round frame: right of the middle, the ring in the circle)
#define CR_Y (SH / 2.0f + 14)
#define CR_R 52.0f
#elif K_BAR
#define CR_X (SW - 112.0f)
#define CR_Y (SH - 72.0f)  // (the Tab5: low at the right, near the thumb)
#define CR_R (K_TAB5 ? 64.0f : 50.0f)
#else
#define CR_X 226.0f
#define CR_Y 128.0f
#define CR_R 52.0f
#endif
#define CRANK_NEED 2.2f  // rad/s: about one turn in 3 s keeps the hauler going
static void crank_input(const input_event_t *ev)
{
    if (ev->kind == IN_UP) {
        s_crank_has = false;
        return;
    }
    if (ev->kind != IN_DOWN && ev->kind != IN_MOVE) {
        return;
    }
    float a = atan2f(ev->y - CR_Y, ev->x - CR_X);
    if (s_crank_has) {
        float d = a - s_crank_last;
        while (d > PI_F) {
            d -= 2 * PI_F;
        }
        while (d < -PI_F) {
            d += 2 * PI_F;
        }
        if (fabsf(d) < 1.2f) {
            s_crank_acc += fabsf(d);
            s_crank_ang += fabsf(d);
        }
    }
    s_crank_last = a;
    s_crank_knob = a;
    s_crank_has = true;
}
static void crank_update(float dt)
{
    if (dt <= 0) {
        return;
    }
    s_crank_spd += (s_crank_acc / dt - s_crank_spd) * (1 - expf(-dt / 0.4f));
    s_crank_acc = 0;
    if (s_crank_spd > CRANK_NEED) {
        s_crank_p += dt / (s_crank_kind ? 7.0f : 14.0f);
    } else {
        s_crank_p = fmaxf(0, s_crank_p - dt / 60.0f);
    }
    while (s_crank_ang > s_crank_click + PI_F / 4) {
        s_crank_click += PI_F / 4;
        sfx_tone(900, 650, 16, W_SQUARE, 26);
    }
    if (s_crank_p >= 1) {
        s_crank_p = 1;
        if (!s_crank_done) {
            s_crank_done = true;
            if (s_crank_kind) {
                power_on();
            } else {
                hauler_safe();
            }
        }
    }
}
static void draw_crank(void)
{
    screen_mat();
    s_sh = 0;
    bool ok = s_crank_spd > CRANK_NEED;
    kc_t rc = ok ? KC(0x8fe0a0) : C_UIA;
    ell_a(CR_X, CR_Y, CR_R + 16, CR_R + 16, C_UI, 150);
    float c[66];
    for (int i = 0; i <= 32; i++) {
        float a = i * 2 * PI_F / 32;
        c[i * 2] = CR_X + cosf(a) * CR_R;
        c[i * 2 + 1] = CR_Y + sinf(a) * CR_R;
    }
    pline(c, 33, 3, rc);
    // an arrow on the ring: turn
    float aa = s_t * 1.5f;
    float ax = CR_X + cosf(aa) * (CR_R + 9), ay = CR_Y + sinf(aa) * (CR_R + 9), tx = -sinf(aa), ty = cosf(aa);
    float tri[6] = {ax + tx * 8,
                    ay + ty * 8,
                    ax - tx * 4 + cosf(aa) * 6,
                    ay - ty * 4 + sinf(aa) * 6,
                    ax - tx * 4 - cosf(aa) * 6,
                    ay - ty * 4 - sinf(aa) * 6};
    poly_a(tri, 3, rc, 200);
    float kx = CR_X + cosf(s_crank_knob) * CR_R, ky = CR_Y + sinf(s_crank_knob) * CR_R;
    seg(CR_X, CR_Y, kx, ky, 6, KC(0x9aa3b8));
    ell(CR_X, CR_Y, 8, 8, C_IRONL);
    ell(kx, ky, 12, 12, C_STRIPE);
    ell(kx - 3, ky - 3, 4, 4, KC(0xff9a8a));
    // the way of the hauler (or the power of the generator)
    float x0 = K_RND ? SW / 2.0f - 90 : 60, x1 = SW - x0, y = K_BAR ? 14 : K_RND ? 46 : 16;
    if (s_crank_kind) {
        seg(x0, y, x1, y, 6, KC(0x232b45));
        seg(x0, y, x0 + (x1 - x0) * s_crank_p, y, 6, ok ? KC(0xfff0a0) : C_UIA);
        float bx = x0 - 18,
              b[] = {bx + 3, y - 8, bx - 4, y + 1, bx, y + 1, bx - 2, y + 8, bx + 5, y - 1, bx + 1, y - 1};
        poly(b, 6, KC(0xfff0a0));
        return;
    }
    seg(x0, y, x1, y, 4, KC(0x232b45));
    seg(x0, y, x0 + (x1 - x0) * s_crank_p, y, 4, rc);
    float hx = x0 + (x1 - x0) * s_crank_p;
    float sh[10] = {hx - 10, y, hx + 8, y - 4, hx + 12, y, hx + 8, y + 4, hx - 10, y + 4};
    poly(sh, 5, KC(0xd0d8e8));
}

// ---------------------------------------------------------------- the note of a new goal
static void draw_toast(void)
{
#if K_RND
    {
        // the round frame: the cap at the top of the circle (as the dialog)
        int a = (int)clampf(s_toast_t * 2, 0, 1) * 255, lh = 21, nb = 34, tb = nb + 23;
        span_t L[3];
        int nl = cap_wrap(&KF_TEXT, tr(goal_line()), tb, lh, 12, L, 3);
        draw_cap(tb + (nl - 1) * lh + 10, KC(0x1a1408), a * 215 / 255, C_UIA, a * 200 / 255);
        text_at(&KF_NAME, tr(L_LOG), SW / 2.0f, nb, C_UIA, a);
        cap_text(&KF_TEXT, L, nl, tb, lh, C_UIT, a);
        return;
    }
#endif
#if K_BAR
    int bx = BTN + 12, bw = SW - BTN - 12 - 2 * BTN - 26, by = 3;
#else
    int bx = 4, bw = SW - 8, by = 4;
#endif
    int a = (int)clampf(s_toast_t * 2, 0, 1) * 255;
    const char *lg = tr(L_LOG), *goal = tr(goal_line());
    span_t L[2];
    int nl = wrap(&KF_TEXT, goal, bw - 16, L, 2), bh = 22 + nl * 21;
    rbox(bx, by, bw, bh, 9, KC(0x1a1408), a * 215 / 255);
    rbox_edge(bx, by, bw, bh, 9, C_UIA, a * 200 / 255);
    text_at(&KF_NAME, lg, bx + bw / 2.0f, by + 18, C_UIA, a);
    for (int i = 0; i < nl; i++) {
        text_line(&KF_TEXT, L[i].s, L[i].n, bx + bw / 2.0f - text_w(&KF_TEXT, L[i].s, L[i].n) / 2.0f, by + 38 + i * 21,
                  C_UIT, a);
    }
}

// ---------------------------------------------------------------- the end card of the night
static void draw_card(void)
{
    if (s_card_night >= 3) {
        draw_credits();
        return;
    }
    dim_screen((int)clampf(s_card_t * 160, 0, 200));
    int a = (int)clampf((s_card_t - 0.6f) * 300, 0, 255);
    text_out(&KF_TITLE, tr(s_card_night == 2 ? L_END2_1 : L_END1), SW / 2.0f, K_BAR ? 78 + K_DY : 100 + K_RY,
             KC(0xfff1d6), a);
    text_out(&KF_TEXT, tr(s_card_night == 2 ? L_END2_2 : L_END2), SW / 2.0f, K_BAR ? 112 + K_DY : 140 + K_RY,
             KC(0xffd89a), a);
    if (s_card_t > 2.5f) {
        text_out(&KF_LABEL, tr(L_TAPON), SW / 2.0f, SH - 10, KC(0xb8b0a0),
                 (int)clampf((s_card_t - 2.5f) * 200, 0, 160));
    }
}
static void end_card(void)
{
    s_card = false;
    s_hide_noga = false;
    s_shot = -1;
    s_answer_t = -1;
    s_hauler_go = false;
    if (s_crank) {
        s_crank = false;
        s_place = s_prev_place;
    }
    int n = s_card_night;
    s_has_save = true;
    if (n == 1) {
        next_night(2);
        return;
    }  // night 2 starts at once
    if (n == 2) {
        next_night(3);
        return;
    }
    save();
    modes_reset();
    s_title = true;
    s_title_t = 0;
    s_new_arm = -99;
    s_place = P_RIM;
    s_n.x = 300;
    cam_snap();
}

// ---------------------------------------------------------------- the music: a piece for each kind of place
// 0 the title (the main theme), 1 the lighthouse (the light theme), 2 the storm (the third motif),
// 3 the dock and the cart (the 4th motif), 4 the mine town, 5 the greenhouse, 6 the ice and the ship,
// 7 the flight in the ring, 8 the guide home (the finale)
static int music_phase(void)
{
    if (s_title) {
        return 0;
    }
    if (s_guide) {
        return 8;
    }
    if (s_dawn_on) {
        return flag(F_DONE) || s_card_night >= 3 ? 0 : 8;
    }
    if ((s_crank && !s_crank_kind) || storm_on()) {
        return 2;
    }
    switch (s_place) {
    case P_DOCK:
    case P_CART:
        return 3;
    case P_TOWN:
    case P_OFFICE:
        return 4;
    case P_GREEN:
        return 5;
    case P_CAVES:
    case P_DEEP:
    case P_SHIP:
        return 6;
    case P_RING:
        return 7;
    default:
        return 1;
    }
}
static int s_mus_next = -1;  // the piece that comes after the fade out
#define MUS_N 9
static float s_mus_beat[MUS_N];  // where each piece stopped (it goes on from there)
static void music_update(float dt)
{
    if (s_mus_wait > 0) {
        s_mus_wait -= dt;
        if (s_mus_wait <= 0) {
            s_mus_wait = -1;
            s_mus_vol = 0;
            s_mus_phase = music_phase();
            s_mus_next = -1;
            midi_bg_volume(0);
            midi_bg_start();
            midi_bg_play_track(s_mus_phase, s_mus_beat[s_mus_phase], true);
            s_mus_on = true;
        }
    }
    if (!s_mus_on) {
        return;
    }
    int ph = music_phase();
    if (ph != s_mus_phase && s_mus_next < 0) {
        s_mus_next = ph;  // first a fade out
    }
    if (s_mus_next >= 0 && s_mus_next == s_mus_phase) {
        s_mus_next = -1;
    }
    static const float VOL[MUS_N] = {62, 68, 66, 70, 90,
                                     64, 66, 66, 82};  // (the town and the finale: at the top of their levels)
    float target = s_mus_next >= 0 ? 0 : s_card ? VOL[s_mus_phase] * 0.6f : VOL[s_mus_phase];
    s_mus_vol += clampf(target - s_mus_vol, -dt * 55, dt * 28);  // out in about 1 s, in in about 2.5 s
    if (s_mus_next >= 0 && s_mus_vol <= 0.5f) {
        midi_bg_state_t st;
        midi_bg_state(&st);
        if (st.track >= 0 && st.track < MUS_N) {
            s_mus_beat[st.track] = st.beat;  // where the old piece stopped
        }
        s_mus_phase = s_mus_next;
        s_mus_next = -1;
        midi_bg_play_track(s_mus_phase, s_mus_beat[s_mus_phase], true);
        ESP_LOGI(TAG, "music: piece %d (loaded in %d ms)", s_mus_phase, midi_bg_load_ms());
    }
    midi_bg_volume((int)(s_mus_vol + 0.5f));
    int64_t m0 = esp_timer_get_time();
    midi_bg_service();
    if (esp_timer_get_time() - m0 > s_mx_svc) {
        s_mx_svc = esp_timer_get_time() - m0;
    }
}
static void start_game(bool fresh)
{
    s_shot = -1;
    s_crank = false;
    s_card = false;
    s_hide_noga = false;
    s_panel = PANEL_NONE;
    s_meteor_t = s_hit_t = s_answer_t = -1;
    s_hauler_go = false;
    s_crank_done = false;
    s_goal_last = -1;
    s_toast_t = 0;
    s_title = false;
    modes_reset();
    if (fresh) {
        s_flags = 0;
        s_inv = 0;
        s_seen = 0;
        s_n.face = 1;
        enter_place(P_RIM, 300);
        opening();
    } else {
        s_flags = store_get("k_flags", 0) | (uint64_t)store_get("k_flags2", 0) << 32;
        s_inv = store_get("k_inv", 0);
        s_seen = store_get("k_seen", 0);
        int p = (int)store_get("k_place", P_RIM);
        if (p < 0 || p >= P_N) {
            p = P_RIM;
        }
        s_n.face = 1;
        resume_game(p, (float)(int32_t)store_get("k_x", 300));
    }
    s_idle = 0;
    imu_set_level();
}
// the thing under a finger: the nearest box within a finger radius (screen pixels); inside two boxes,
// the smaller one. PIP floats near NOGA: he never takes a tap from a thing near him.
#define FINGER_R 30
static int hot_pick(int sx, int sy)
{
    layer(1);
    int best = -1;
    float bd = 1e9f, ba = 1e9f;
    for (int h = 0; h < H_N; h++) {
        if (!hot_on(h)) {
            continue;
        }
        float x, y, w, hh, x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        hot_box(h, &x, &y, &w, &hh);
        for (int k = 0; k < 4; k++) {
            float px, py;
            xf(x + (k & 1) * w, y + (k >> 1) * hh, &px, &py);
            if (px < x0) {
                x0 = px;
            }
            if (px > x1) {
                x1 = px;
            }
            if (py < y0) {
                y0 = py;
            }
            if (py > y1) {
                y1 = py;
            }
        }
        float dx = sx < x0 ? x0 - sx : sx > x1 ? sx - x1 : 0, dy = sy < y0 ? y0 - sy : sy > y1 ? sy - y1 : 0;
        float d = sqrtf(dx * dx + dy * dy), a = (x1 - x0) * (y1 - y0);
        if (h == H_PIP) {
            if (d > 6) {
                continue;
            }
            d += FINGER_R;
        }
        if (d > FINGER_R) {
            continue;
        }
        // the score: the distance to the box, and a part of the distance to its centre (a small thing
        // inside a big one wins the taps near it)
        float cx = (x0 + x1) / 2 - sx, cy = (y0 + y1) / 2 - sy, sc = d + 0.35f * sqrtf(cx * cx + cy * cy);
        if (sc < bd - 0.5f || (fabsf(sc - bd) <= 0.5f && a < ba)) {
            bd = sc;
            ba = a;
            best = h;
        }
    }
    return best;
}

static float s_tap_t = -9;
static int s_tap_x, s_tap_y;
static void scene_tap(int x, int y)
{
    bool dbl = s_t - s_tap_t < 0.45f && abs(x - s_tap_x) < 60 && abs(y - s_tap_y) < 60;
    s_tap_t = s_t;
    s_tap_x = x;
    s_tap_y = y;
    if (dbl && s_n.walking) {
        s_n.run = true;
        return;
    }  // the second tap of a double tap: run
    s_n.run = false;
    float wx, wy;
    to_world((float)x, (float)y, &wx, &wy);
    int h = hot_pick(x, y);
    int verb = s_verb, item = s_item;
    s_verb = V_NONE;
    s_item = -1;
    if (h >= 0) {
        sfx_play(SFX_CLICK);
        go_hot(h, item >= 0 ? V_USE : verb, item);
        return;
    }
    s_pend_hot = -1;
    walk_to(wx);
}
static void tap(int x, int y)
{
    ESP_LOGI(TAG, "tap %d %d (title %d, panel %d, busy %d, fade %d, place %d)", x, y, s_title, s_panel, busy(),
             s_fade_dir, s_place);
    if (s_title) {
        for (int i = 0; i < 3; i++) {
            if (i == 1 && !s_has_save) {
                continue;
            }
            int bx, by, bw, bh;
            title_rect(i, &bx, &by, &bw, &bh);
            if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
                sfx_play(SFX_CLICK);
                if (i == 0 && s_has_save) {
                    // NEW GAME with a save: the first tap asks (TAP AGAIN), a second tap
                    // 0.25-2.5 s later starts over. A tap on CONTINUE or on the language cancels the question.
                    if (!NEW_ARMED()) {
                        s_new_arm = s_title_t;
                    } else if (s_title_t - s_new_arm >= 0.25f) {
                        s_new_arm = -99;
                        start_game(true);
                    }
                    return;
                }
                s_new_arm = -99;
                if (i == 2) {
                    s_lang = !s_lang;
                    store_set("k_lang", (uint32_t)s_lang);
                } else {
                    start_game(i == 0);
                }
                return;
            }
        }
        return;
    }
    if (s_fade_dir) {
        return;
    }
    if (s_panel) {
        panel_tap(x, y);
        return;
    }
    if (busy()) {
        // a tap skips the line, or makes a walk of the script 3 times faster
        if (s_op_on && s_say_who >= 0 && s_op_t > 0.25f) {
            s_op_t = s_op_len;
        } else if (s_op_on && s_q[s_qi].op == OP_WALK) {
            s_hurry = true;
        }
        return;
    }
    if (s_map) {
        int lx, ly, lw, lh;
        lang_rect(&lx, &ly, &lw, &lh);
        if (x >= lx && x < lx + lw && y >= ly && y < ly + lh) {
            s_lang = !s_lang;
            store_set("k_lang", (uint32_t)s_lang);
            sfx_play(SFX_CLICK);
            return;
        }
        int p = map_hit(x, y);
        if (p >= 0 && (s_seen >> p & 1) && p != s_place && (p != P_TOWN || flag(F_RIDE))) {
            s_map = false;
            s_go_place = p;
            s_go_x = ARRIVE_X[p];
            s_fade_dir = 1;
            sfx_play(SFX_CLICK);
            return;
        }
        s_map = false;
        sfx_play(SFX_BACK);
        return;
    }
    int b = hit_button(x, y);
    if (b >= 0) {
        sfx_play(SFX_CLICK);
        if (b == B_MAP) {
            s_map = true;
            s_bag = false;
        } else if (b == B_BAG) {
            s_bag = !s_bag;
            s_item = -1;
        } else {
            s_verb = (s_verb == b - B_LOOK) ? V_NONE : b - B_LOOK;
            s_item = -1;
        }
        return;
    }
    if (s_bag) {
        int sl = bag_slot_at(x, y);
        if (sl >= 0) {
            sfx_play(SFX_CLICK);
            if (s_verb == V_LOOK) {
                s_verb = V_NONE;
                say(W_NOGA, item_look(sl));
                s_bag = false;
            } else {
                s_item = sl;
                s_bag = false;
            }
            return;
        }
        if (sl == -1) {
            return;
        }
        s_bag = false;
    }
    scene_tap(x, y);
}
static void k_input(const input_event_t *ev)
{
#if K_RND
    // the round panels: the points of the panel frame to the frame of the game
    input_event_t e2 = *ev;
    int d = gfx_w > 0 ? gfx_w : K_RS;
    e2.x = (int16_t)(ev->x * K_RS / d);
    e2.y = (int16_t)(ev->y * K_RS / d);
    ev = &e2;
#endif
    s_idle = 0;
    if (s_card) {
        if (ev->kind == IN_TAP && s_card_t > 1.5f) {
            end_card();
        }
        return;
    }
    if (s_crank) {
        crank_input(ev);
        return;
    }
    if (mode_input(ev)) {
        return;
    }
    if (ev->kind == IN_DOWN) {
        s_long_done = false;
        s_press_btn = s_title || s_map ? -1 : hit_button(ev->x, ev->y);
        if (s_bag && !busy()) {
            int sl = bag_slot_at(ev->x, ev->y);
            if (sl >= 0) {
                s_drag_item = sl;
                s_drag_x = ev->x;
                s_drag_y = ev->y;
            }
        }
    } else if (ev->kind == IN_MOVE) {
        if (s_drag_item >= 0) {
            s_drag_x = ev->x;
            s_drag_y = ev->y;
        }
    } else if (ev->kind == IN_UP) {
        s_press_btn = -1;
        if (s_drag_item >= 0) {
            int it = s_drag_item;
            s_drag_item = -1;
            if (bag_slot_at(ev->x, ev->y) == -2) {
                // dropped on the scene: use the item on the thing under it
                int h = hot_pick(ev->x, ev->y);
                s_bag = false;
                if (h >= 0) {
                    sfx_play(SFX_CLICK);
                    go_hot(h, V_USE, it);
                }
                s_drag_x = -1000;
            }
        }
    } else if (ev->kind == IN_TAP) {
        if (s_drag_x == -1000) {
            s_drag_x = 0;
            return;
        }
        if (s_long_done) {
            s_long_done = false;
            return;
        }
        tap(ev->x, ev->y);
    } else if (ev->kind == IN_LONG) {
        if (s_drag_item >= 0) {
            return;  // a drag of an item from the bag
        }
        s_long_done = true;
        tap(ev->x, ev->y);
    }
}

// ---------------------------------------------------------------- update
static void k_update_body(int64_t now);
static int64_t s_upd_end;
static void k_update(int64_t now)
{
#ifdef ESP_PLATFORM
    // a steady frame rate: wait when the last frame came early. The 3.49 waits for 34 ms (29 fps at most). The
    // 320 x 240 boards wait for 34 ms too while their frames take less than about 30 ms, else for 47 ms
    // (21 fps: an even pace looks better than a jump between 21 and 29)
    static int64_t s_pace, s_target;
    static float s_work;  // the time of a frame before its wait (ms), smoothed
    int64_t pn = esp_timer_get_time();
    if (s_pace) {
        s_work += (fminf((pn - s_pace) / 1000.0f, 100) - s_work) * 0.1f;
    }
    if (BOARD_BAR_SCREEN || s_work < 29) {
        s_target = 34000;
    } else if (s_work > 33) {
        s_target = 47000;
    }
    if (s_pace && pn - s_pace < s_target - 1500) {
        vTaskDelay(pdMS_TO_TICKS((s_target - (pn - s_pace)) / 1000));
    }
    s_pace = esp_timer_get_time();
#endif
    int64_t u0 = esp_timer_get_time();
    if (s_upd_end && u0 - s_upd_end > s_mx_gap) {
        s_mx_gap = u0 - s_upd_end;  // the time outside the app (main loop, flush)
    }
    k_update_body(now);
    int64_t u1 = esp_timer_get_time();
    if (u1 - u0 > s_mx_upd) {
        s_mx_upd = u1 - u0;
    }
}
static void k_update_body(int64_t now)
{
    float dt = s_last_ms ? (now - s_last_ms) / 1000.0f : 0.016f;  // now is in ms
    s_last_ms = now;
    dt = clampf(dt, 0, 0.1f);
    s_t += dt;
    s_idle = (busy() || mode_on() || s_card) ? 0 : s_idle + dt;  // (the idle film starts 8 s after the last scene too)
    if (s_title) {
        s_title_t += dt;
    }
    if (s_label_t > 0) {
        s_label_t -= dt;
    }
    // the fade between places: 0.15 s to black, 0.2 s back
    if (s_fade_dir > 0) {
        s_fade += dt / 0.15f;
        if (s_fade >= 1) {
            s_fade = 1;
            s_fade_dir = -1;
            if (s_go_place >= 0) {
                int dir = s_go_x > PLACES[s_go_place].wx1 * 0.5f ? -1 : 1;
                s_n.face = dir;
                enter_place(s_go_place, s_go_x);
                s_go_place = -1;
            }
            // the strip in the black frame, in the byte order of the next render
            if (s_strip_soon) {
                s_strip_soon = false;
                bool lo = s_lcdo;
                s_lcdo = !s_draw_list && !K_RND;
                if (s_strip_place != s_place || s_strip_lcd != s_lcdo || s_strip_s != play_scale()) {
                    strip_build();
                }
                s_lcdo = lo;
            }
        }
    } else if (s_fade_dir < 0) {
        s_fade -= dt / 0.2f;
        if (s_fade <= 0) {
            s_fade = 0;
            s_fade_dir = 0;
        }
    }
    if (!s_title) {
        run_ops(dt);
        if (s_crank) {
            crank_update(dt);
        }
        modes_update(dt);
        if (s_card) {
            s_card_t += dt;
        }
        // NOGA walks: slow, floaty steps in the low gravity
        if (s_n.walking) {
            float sp = (s_n.run ? 190 : 109) * (s_hurry ? 3 : 1), d = s_n.tx - s_n.x;
            float stepd = sp * dt;
            if (s_place == P_SHIP) {
                sp *= 0.8f;  // (a tap hurries a walk of the script 3 times)
            }
            stepd = sp * dt;
            if (fabsf(d) <= stepd) {
                s_n.x = s_n.tx;
                s_n.walking = false;
                s_n.run = false;
                if (s_pend_hot >= 0) {
                    int h = s_pend_hot;
                    s_pend_hot = -1;
                    s_n.face = hot_cx(h) > s_n.x + 2 ? 1 : hot_cx(h) < s_n.x - 2 ? -1 : s_n.face;
                    act(s_pend_verb, h, s_pend_item);
                }
            } else {
                s_n.x += d > 0 ? stepd : -stepd;
                s_n.face = d > 0 ? 1 : -1;
            }
            float ph = s_n.phase;
            s_n.phase += dt * (s_n.run ? 11.5f : 8.7f) * (s_hurry ? 3 : 1);  // (the steps in time with the walk)
            if (floorf(ph / PI_F) != floorf(s_n.phase / PI_F) && s_place != P_SHIP) {
                sfx_tone(140, 90, 30, W_NOISE, 18);  // a soft step
            }
        } else {
            s_n.phase = 0;
        }
        // the tilt moves the camera a little
        float tx, ty;
        imu_tilt_logical(&tx, &ty);
        s_tilt += (tx - s_tilt) * (1 - expf(-dt / 0.12f));
        if (fabsf(s_tilt) > 0.026f) {
            s_idle = 0;  // (a tilt past the dead zone stops the idle film)
        }
        (void)ty;
    } else {
        s_n.x = 300;
        s_n.face = 1;
        s_place = P_RIM;
    }
    // PIP follows NOGA on a soft spring, and looks where she goes (he sleeps on his shelf at first)
    if (!pip_awake()) {
        s_pipx = 465;
        s_pipy = -96;
        s_pipvx = s_pipvy = 0;
    } else if (!pip_here()) {
        s_pipx = s_n.x - 30;
        s_pipy = -64;
        s_pipvx = s_pipvy = 0;
    } else {
        float tx = s_n.x - s_n.face * 30, ty = -64 + 4 * sinf(s_t * 2.3f);
        if (s_pip_talk > 0) {
            ty -= 4;
        }
        float ax = (tx - s_pipx) * 9 - s_pipvx * 4.5f, ay = (ty - s_pipy) * 9 - s_pipvy * 4.5f;
        s_pipvx += ax * dt;
        s_pipvy += ay * dt;
        s_pipx += s_pipvx * dt;
        s_pipy += s_pipvy * dt;
        if (fabsf(s_pipvx) > 6) {
            s_pip_face = s_pipvx > 0 ? 1 : -1;
        } else {
            s_pip_face = s_n.x > s_pipx ? 1 : -1;
        }
    }
    cam_update(dt);
    place_update(dt);
    music_update(dt);
    // a new goal: a note at the top (it waits while a line shows)
    if (!s_title) {
        int g = goal_line();
        if (s_goal_last >= 0 && g != s_goal_last) {
            s_toast_t = 4.5f;
        }
        s_goal_last = g;
        if (s_toast_t > 0 && !(s_op_on && s_say_who >= 0) && !s_crank && !s_card && !mode_on()) {
            s_toast_t -= dt;
        }
    }
    if (s_step_t > 0) {
        s_step_t -= dt;
    }
}

// ---------------------------------------------------------------- render
// draw the list into the rows [b0, b1) of s_fb
static uint32_t s_cyc[14];  // cycles: 0-3 the polygon modes, then the other kinds
static void dl_play(rc_t *RC, int b0, int b1)
{
    for (int i = 0; i < s_dln; i++) {
        const dl_t *d = &s_dl[i];
        if (d->y1 <= b0 || d->y0 >= b1) {
            continue;
        }
        uint32_t c0 = CYC();
        s_cx0 = d->cx0;
        s_cx1 = d->cx1;
        s_cy0 = d->cy0 > b0 ? d->cy0 : b0;
        s_cy1 = d->cy1 < b1 ? d->cy1 : b1;
        if (s_cy0 >= s_cy1) {
            continue;
        }
        s_pm = d->pm;
        s_pa = d->pa;
        s_pc = d->pc;
        const float *f = s_dlf + d->off;
        switch (d->k) {
        case DL_POLY:
            if (d->pm == PM_BEAM) {
                const float *b = f + d->i[0] * 2;
                s_bx = b[0];
                s_by = b[1];
                s_bux = b[2];
                s_buy = b[3];
                s_bil = b[4];
            }
            r_fill_s(RC, f, d->i[0]);
            break;
        case DL_GLOW:
            r_glow_s(RC, f[0], f[1], f[2], d->pc, d->pa);
            break;
        case DL_PLOT:
            r_plot(RC, d->i[0], d->i[1], (kc_t)d->i[2], d->i[3]);
            break;
        case DL_PLANET:
            r_planet_blit(RC, f[0], f[1], d->i[0]);
            break;
        case DL_BG:
            r_bg(RC, d->i[0], d->i[1]);
            break;
        case DL_ICON:
            r_icon(RC, d->i[0], d->i[1], d->i[2], (kc_t)d->i[3]);
            break;
        case DL_TEXT:
            r_text_line(RC, (const kfont_t *)d->p1, (const char *)d->p2, d->i[0], f[0], d->i[1], (kc_t)d->i[2],
                        d->i[3]);
            break;
        case DL_RBOX:
            r_rbox(RC, d->i[0], d->i[1], d->i[2], d->i[3], (int)f[0], d->pc, d->pa);
            break;
        case DL_REDGE:
            r_rbox_edge(RC, d->i[0], d->i[1], d->i[2], d->i[3], (int)f[0], d->pc, d->pa);
            break;
        case DL_SKY:
            r_sky(RC, (kc_t)d->i[0], (kc_t)d->i[1], (kc_t)d->i[2]);
            break;
        case DL_STRIP:
            r_strip(RC, d->i[0]);
            break;
        }
        if (RC == &s_rc[0]) {
            s_cyc[d->k == DL_POLY ? d->pm : 3 + d->k] += CYC() - c0;
        }
    }
}
#if K_BAR
#define BAND_H 12
#else
#define BAND_H 24
#endif
static uint16_t *s_band, *s_band2;  // the bands of core 0 and core 1
// Two cores: measured on the 3.49 with the strip cache, one core gives about the same speed
// (walk 23-25 fps, film 28-31) with fewer long frames, no internal RAM for the stack of the worker and
// less load on the PSRAM (the music of the audio task got stuck in zooms). So one core draws.
// On the CoreS3 (slow PSRAM) two cores are still faster (17 against 14 fps), so it keeps them.
#ifndef KEEPER_TWO_CORES
#define KEEPER_TWO_CORES (!BOARD_BAR_SCREEN && !K_RND)  // (the round panels: core 1 sends the frame to the panel)
#endif
// the display list and the bands pay only with two cores (a band in PSRAM is slow); with one core the
// shapes go straight into the frame buffer
#ifdef ESP_PLATFORM
static bool s_use_list;
#else
static bool s_use_list = !K_RND;  // (the round frame: one core on the board, so no list on the host either)
#endif
// every second band: first = 0 or 1
static void bands(rc_t *rc, uint16_t *buf, int first)
{
    for (int b0 = first * BAND_H; b0 < SH; b0 += 2 * BAND_H) {
        int b1 = b0 + BAND_H > SH ? SH : b0 + BAND_H;
        rc->fb = buf;
        rc->st = SW;
        rc->row0 = b0;
        dl_play(rc, b0, b1);
        // to the LCD byte order, two pixels at a time
        const uint32_t *src = (const uint32_t *)buf;
        uint32_t *dst = (uint32_t *)&g_fb[b0 * SW];
        for (int i = (b1 - b0) * SW / 2; i > 0; i--) {
            uint32_t v = *src++;
            *dst++ = ((v & 0x00FF00FFu) << 8) | ((v >> 8) & 0x00FF00FFu);
        }
    }
}
#ifdef ESP_PLATFORM
static SemaphoreHandle_t s_kgo, s_kdone;
static TaskHandle_t s_kt;
static volatile bool s_kquit;
static void kworker(void *arg)
{
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_kgo, portMAX_DELAY);
        if (s_kquit) {
            break;
        }
        bands(&s_rc[1], s_band2, 1);
        xSemaphoreGive(s_kdone);
    }
    xSemaphoreGive(s_kdone);
    vTaskDelete(NULL);
}
#endif
#if K_RND
// ---- the round panels: the frame of the game (K_RS x K_RS, native colors) scaled out to the frame of the panel
static uint16_t *s_lo;  // the frame of the game (PSRAM)
static int s_rd;        // the size of the tables below (the frame of the panel: gfx_w), 0 = none yet
static int16_t s_rxi[480], s_rx0[480], s_rx1[480];  // each column: its source column; each row: the circle span
static uint8_t s_rxw[480];                          // each column (and row): the part of the next source column, 0..255
static int16_t s_ryi[480];
static uint8_t s_ryw[480];
static uint16_t *s_hl;    // two scaled lines (internal RAM when it has room)
static int64_t s_rnd_us;  // the time of the scale step (the speed log)
// the source pixel of each output pixel and the part of the next one: an output pixel is about 2/3 of a source pixel,
// so it is in one source pixel (a copy: sharp) or on the edge of two (their mix by the area). Not a blur.
static void rnd_axis(int d, int16_t *ix, uint8_t *w)
{
    for (int o = 0; o < d; o++) {
        float a = (float)o * K_RS / d, b = (float)(o + 1) * K_RS / d;
        int i = (int)a;
        if (i > K_RS - 1) {
            i = K_RS - 1;
        }
        float f = b > i + 1 ? (b - (i + 1)) / (b - a) : 0;
        if (i >= K_RS - 1) {
            f = 0;
        }
        ix[o] = (int16_t)i;
        w[o] = (uint8_t)(f * 255 + 0.5f);
    }
}
static void rnd_out(void)
{
    int d = gfx_w < gfx_h ? gfx_w : gfx_h;
    if (d > 480) {
        d = 480;
    }
    if (d != s_rd) {
        rnd_axis(d, s_rxi, s_rxw);
        rnd_axis(d, s_ryi, s_ryw);
        float r = d * 0.5f + 1;  // (+1: each pixel that shows is painted)
        for (int y = 0; y < d; y++) {
            float dy = y + 0.5f - d * 0.5f, h = r * r - dy * dy;
            float hw = h > 0 ? sqrtf(h) : 0;
            int x0 = (int)floorf(d * 0.5f - hw), x1 = (int)ceilf(d * 0.5f + hw);
            s_rx0[y] = (int16_t)(x0 < 0 ? 0 : x0);
            s_rx1[y] = (int16_t)(x1 > d ? d : x1);
        }
        s_rd = d;
    }
    // two lines in internal RAM: each source row scaled across one time (native colors), then each output row is a
    // copy of one line (with the byte swap) or the mix of two (the other sizes; the 1.75C has the 1.5 path above)
    if (!s_hl) {
        s_hl = heap_caps_malloc(2 * 480 * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!s_hl) {
            s_hl = heap_caps_malloc(2 * 480 * 2, MALLOC_CAP_SPIRAM);
        }
        if (!s_hl) {
            return;
        }
    }
    int64_t t0 = esp_timer_get_time();
    if (d == K_RS * 3 / 2) {
        // the 1.75C (466 = 1.5 x 311): 2 source pixels give 3 (a copy, the mean of the two, a copy) on both axes
        // (on the 1.75C the scale step takes 17 ms and the play runs at 19 fps)
        uint16_t *l0 = s_hl, *l1 = s_hl + 480;
        for (int y = 0; y < d; y++) {
            int k = y / 3, m = y - k * 3, x0 = s_rx0[y], x1 = s_rx1[y];
            if (m == 0) {
                // (the two lines of this group of 3 rows: the full width, the next rows can be wider)
                const uint16_t *a = s_lo + (size_t)(2 * k) * K_RS, *b = a + K_RS;
                bool two = 2 * k + 1 < K_RS;
                for (int j = 0, x = 0; x < d; j += 2, x += 3) {
                    uint16_t p = a[j], q = j + 1 < K_RS ? a[j + 1] : p;
                    l0[x] = p;
                    if (x + 1 < d) {
                        l0[x + 1] = (uint16_t)(((p & 0xF7DE) >> 1) + ((q & 0xF7DE) >> 1));
                    }
                    if (x + 2 < d) {
                        l0[x + 2] = q;
                    }
                    if (two) {
                        p = b[j];
                        q = j + 1 < K_RS ? b[j + 1] : p;
                        l1[x] = p;
                        if (x + 1 < d) {
                            l1[x + 1] = (uint16_t)(((p & 0xF7DE) >> 1) + ((q & 0xF7DE) >> 1));
                        }
                        if (x + 2 < d) {
                            l1[x + 2] = q;
                        }
                    }
                }
            }
            uint16_t *dst = g_fb + (size_t)y * gfx_w;
            if (m == 1) {
                for (int x = x0; x < x1; x++) {
                    uint16_t c = (uint16_t)(((l0[x] & 0xF7DE) >> 1) + ((l1[x] & 0xF7DE) >> 1));
                    dst[x] = SWP(c);
                }
            } else {
                const uint16_t *p = m ? l1 : l0;
                for (int x = x0; x < x1; x++) {
                    dst[x] = SWP(p[x]);
                }
            }
        }
        s_rnd_us += esp_timer_get_time() - t0;
        return;
    }
    int hr[2] = {-1, -1};
    for (int y = 0; y < d; y++) {
        int sy = s_ryi[y], wy = s_ryw[y], x0 = s_rx0[y], x1 = s_rx1[y];
        uint16_t *ln[2];
        for (int k = 0; k <= (wy ? 1 : 0); k++) {
            int r = sy + k, slot = r & 1;
            ln[k] = s_hl + slot * 480;
            if (hr[slot] == r) {
                continue;
            }
            hr[slot] = r;
            // (the whole width: the next output row of this source row can have a wider span)
            const uint16_t *a = s_lo + (size_t)r * K_RS;
            uint16_t *o = ln[k];
            for (int x = 0; x < d; x++) {
                int i = s_rxi[x], w = s_rxw[x];
                o[x] = w ? mix(a[i], a[i + 1], (uint32_t)w) : a[i];
            }
        }
        uint16_t *dst = g_fb + (size_t)y * gfx_w;
        const uint16_t *p = ln[0];
        if (wy) {
            const uint16_t *q = ln[1];
            for (int x = x0; x < x1; x++) {
                dst[x] = SWP(mix(p[x], q[x], (uint32_t)wy));
            }
        } else {
            for (int x = x0; x < x1; x++) {
                dst[x] = SWP(p[x]);
            }
        }
    }
    s_rnd_us += esp_timer_get_time() - t0;
}
#endif
static void k_render(int64_t now)
{
#if K_RND
    if (!s_lo) {
        // (no PSRAM for the frame of the game: a dark frame, no crash)
        for (int i = 0; i < gfx_w * gfx_h; i++) {
            g_fb[i] = 0;
        }
        return;
    }
    s_fb = s_lo;
#else
    s_fb = g_fb;
#endif
    s_row0 = 0;
    clip_all();
    bool list = s_use_list && s_dl && s_band;
    s_rec = list;
    s_lcdo = !list && !K_RND;  // (the round frame of the game: native colors, rnd_out turns them)
    s_draw_list = list;
    s_dln = s_dlfn = 0;
    s_sh = 0;
    s_flash = 0;
    s_prof_t = esp_timer_get_time();
    s_prof_t0 = s_prof_t;
    cam_grid();
    draw_place(s_t);
    prof(6);
    // the flare of the lamp, when its beam looks at the camera
    if (s_flash > 0) {
        glow_s(s_flash_x, s_flash_y, SH * 0.9f * s_flash + 6, KC(0xffe2b0), (int)(170 * s_flash));
        glow_s(s_flash_x, s_flash_y, SH * 0.25f * s_flash + 3, C_WHITE, (int)(200 * s_flash));
        set_pm(PM_ADD, KC(0xffd8a0), (int)(90 * s_flash));
        int y = (int)s_flash_y;
        for (int dy = -2; dy <= 2; dy++) {
            float hw = SW * 0.45f * s_flash * (1 - abs(dy) * 0.3f);
            float p[8] = {s_flash_x - hw, (float)(y + dy),     s_flash_x + hw, (float)(y + dy),
                          s_flash_x + hw, (float)(y + dy + 1), s_flash_x - hw, (float)(y + dy + 1)};
            fill_s(p, 4);
        }
    }
    if (s_title) {
        draw_title();
    } else {
        s_lab_n = 0;
        s_avoid[0] = s_avoid[1] = s_avoid[2] = s_avoid[3] = 0;
        if (!s_hide_noga && s_place != P_SHIP && s_place != P_RING) {
            float hx0, hy0, hx1, hy1;
            layer(1);
            xf(s_n.x - 16, s_n.y - 74, &hx0, &hy0);
            xf(s_n.x + 16, s_n.y - 36, &hx1, &hy1);
            s_avoid[0] = (int16_t)fminf(hx0, hx1);
            s_avoid[1] = (int16_t)fminf(hy0, hy1);
            s_avoid[2] = (int16_t)fmaxf(hx0, hx1);
            s_avoid[3] = (int16_t)fmaxf(hy0, hy1);
        }
        bool exits = !s_map && !s_bag && !busy() && s_cine < 0 && !s_crank && !s_card && !s_panel && !mode_on();
        if (exits) {
            draw_exits();
        }
        // the label of a thing that NOGA goes to (an exit lights its own label instead)
        if (s_label_hot >= 0 && s_label_t > 0 && !(s_op_on && s_say_who >= 0) &&
            !(exits && hot_verb(s_label_hot) == V_GO)) {
            float x, y, w, h, sx, sy;
            hot_box(s_label_hot, &x, &y, &w, &h);
            layer(1);
            xf(x + w / 2, y, &sx, &sy);
            const char *nm = tr(HOTS[s_label_hot].name);
            int ly = (int)sy - 4;
            lab_place(nm, &sx, &ly);
            text_out(&KF_NAME, nm, sx, ly, C_UIT, (int)(255 * clampf(s_label_t * 2, 0, 1)));
        }
        draw_dialog();
        if (s_crank) {
            draw_crank();
        } else if (s_card) {
            draw_card();
        } else if (s_panel) {
            draw_panel();
        } else if (mode_on()) {
            draw_mode_ui();
        } else if (!s_map) {
            // (the round frame: no buttons in a talk shot: a tap there only skips the line, and the faces show whole)
            if (!(K_RND && busy() && s_cam_talk)) {
                for (int b = 0; b < B_N; b++) {
                    draw_button(b);
                }
            }
            if (s_bag) {
                draw_bag();
            }
            if (s_item >= 0) {
                // the selected item shows next to the BAG button
                int bx, by, bw, bh;
                btn_rect(B_BAG, &bx, &by, &bw, &bh);
                if (K_RND) {
                    draw_item(s_item, bx + bw / 2.0f + 6, by - 20.0f, 13);  // (the round frame: over the BAG)
                } else {
                    draw_item(s_item, bx + bw + 22.0f, by + bh / 2.0f, 13);
                }
            }
            if (s_drag_item >= 0 && s_drag_x > 0) {
                draw_item(s_drag_item, (float)s_drag_x, (float)s_drag_y - 20, 16);
            }
            if (s_toast_t > 0 && !(s_op_on && s_say_who >= 0)) {
                draw_toast();
            }
            if (!busy() && (s_verb != V_NONE || s_item >= 0)) {
                static const uint16_t VL[4] = {L_LOOK, L_TAKE, L_USE, L_TALK};
                const char *t = s_item >= 0 ? tr(ITEM_NAME[s_item]) : tr(VL[s_verb]);
                text_out(&KF_BIG, t, SW / 2.0f, 28 + K_RY, KC(0xffd89a), 255);
            }
        } else {
            draw_map();
        }
    }
    dim_screen((int)(s_fade * 255));
#if K_RND
    rnd_out();
#endif
    prof(7);
    int64_t r1 = esp_timer_get_time();
    if (r1 - s_prof_t0 > s_mx_rec) {
        s_mx_rec = r1 - s_prof_t0;
    }
    if (s_rec) {
        s_rec = false;
#ifdef ESP_PLATFORM
        if (s_kt && s_band2) {
            xSemaphoreGive(s_kgo);
            bands(&s_rc[0], s_band, 0);
            if (xSemaphoreTake(s_kdone, pdMS_TO_TICKS(500)) != pdTRUE) {
                ESP_LOGE(TAG, "core 1 did not end its bands");
            }
        } else {
            bands(&s_rc[0], s_band, 0);
            bands(&s_rc[0], s_band, 1);
        }
#else
        bands(&s_rc[0], s_band, 0);
        bands(&s_rc[1], s_band2 ? s_band2 : s_band, 1);  // the host: the second context, in turn
#endif
        s_fb = g_fb;
        s_row0 = 0;
        s_lcdo = true;
        clip_all();
        if (s_dl_full) {
            ESP_LOGW(TAG, "display list full (%d, %d)", s_dln, s_dlfn);
            s_dl_full = false;
        }
    }
    if (esp_timer_get_time() - r1 > s_mx_play) {
        s_mx_play = esp_timer_get_time() - r1;
    }
    s_upd_end = esp_timer_get_time();
    prof(5);
    // the speed, in the log each 5 s
    if (s_frame_last && now - s_frame_last > s_frame_max) {
        s_frame_max = now - s_frame_last;
    }
    if (s_frame_last && now - s_frame_last > 75) {
        ESP_LOGW(TAG, "slow frame %d ms at %d ms (draw %d ms, cam %.2f, walk %d)", (int)(now - s_frame_last),
                 (int)(now % 100000), (int)((esp_timer_get_time() - s_prof_t0) / 1000), (double)C.s, s_n.walking);
    }
    s_frame_last = now;
    s_fps_n++;
    if (now - s_fps_t0 > 5000) {
        ESP_LOGI(TAG, "fps %.1f place %d cam %.2f, slowest frame %d ms", (double)(s_fps_n * 1000.0f / (now - s_fps_t0)),
                 s_place, (double)C.s, (int)s_frame_max);
        ESP_LOGI(TAG, "slowest (ms): update %d, record %d, bands %d, music %d, outside the app %d",
                 (int)(s_mx_upd / 1000), (int)(s_mx_rec / 1000), (int)(s_mx_play / 1000), (int)(s_mx_svc / 1000),
                 (int)(s_mx_gap / 1000));
        s_mx_upd = s_mx_rec = s_mx_play = s_mx_svc = s_mx_gap = 0;
        s_frame_max = 0;
        ESP_LOGI(TAG, "ms: planet %.1f far %.1f ground %.1f tower %.1f people %.1f fg %.1f rest %.1f ui %.1f",
                 (double)(s_prof[0] / 1000.0f / s_fps_n), (double)(s_prof[1] / 1000.0f / s_fps_n),
                 (double)(s_prof[2] / 1000.0f / s_fps_n), (double)(s_prof[3] / 1000.0f / s_fps_n),
                 (double)(s_prof[4] / 1000.0f / s_fps_n), (double)(s_prof[5] / 1000.0f / s_fps_n),
                 (double)(s_prof[6] / 1000.0f / s_fps_n), (double)(s_prof[7] / 1000.0f / s_fps_n));
        ESP_LOGI(TAG,
                 "Mcyc: solid %.1f alpha %.1f add %.1f beam %.1f glow %.1f plot %.1f planet %.1f bg %.1f icon %.1f "
                 "text %.1f box %.1f edge %.1f",
                 (double)(s_cyc[0] / 1e6f / s_fps_n), (double)(s_cyc[1] / 1e6f / s_fps_n),
                 (double)(s_cyc[2] / 1e6f / s_fps_n), (double)(s_cyc[3] / 1e6f / s_fps_n),
                 (double)(s_cyc[4] / 1e6f / s_fps_n), (double)(s_cyc[5] / 1e6f / s_fps_n),
                 (double)(s_cyc[6] / 1e6f / s_fps_n), (double)(s_cyc[7] / 1e6f / s_fps_n),
                 (double)(s_cyc[8] / 1e6f / s_fps_n), (double)(s_cyc[9] / 1e6f / s_fps_n),
                 (double)(s_cyc[10] / 1e6f / s_fps_n), (double)(s_cyc[11] / 1e6f / s_fps_n));
        memset(s_cyc, 0, sizeof s_cyc);
        memset(s_prof, 0, sizeof s_prof);
#if K_RND
        ESP_LOGI(TAG, "scale %.1f ms", (double)(s_rnd_us / 1000.0f / s_fps_n));
        s_rnd_us = 0;
#endif
        s_fps_n = 0;
        s_fps_t0 = now;
    }
}

// ---------------------------------------------------------------- the app
static void k_init(void)
{
    for (int i = 0; i < 2; i++) {
        s_rc[i].st = SW;
        s_rc[i].cx0 = 0;
        s_rc[i].cy0 = 0;
        s_rc[i].cx1 = SW;
        s_rc[i].cy1 = SH;
        s_rc[i].pa = 255;
    }
    // (no display list here: k_enter makes it only when core 1 helps, and k_leave frees it)
    for (int i = 0; i < 70; i++) {
        s_star[i] = (star_t){hashf(i * 1.7f), hashf(i * 2.9f + 3) * hashf(i * 0.7f + 1), 0.3f + 0.7f * hashf(i * 4.1f),
                             1 + 3 * hashf(i * 5.3f)};
    }
    world_init();
}
// the display list and the two bands: only for the drawing with two cores (297 KB + 2 bands of PSRAM)
static void list_alloc(void)
{
    if (!s_band) {
        s_band = heap_caps_malloc(SW * BAND_H * 2, MALLOC_CAP_SPIRAM);
    }
    if (!s_band2) {
        s_band2 = heap_caps_malloc(SW * BAND_H * 2, MALLOC_CAP_SPIRAM);
    }
    if (!s_dl) {
        s_dl = heap_caps_malloc(DL_MAX * sizeof(dl_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_dlf) {
        s_dlf = heap_caps_malloc(DLF_MAX * sizeof(float), MALLOC_CAP_SPIRAM);
    }
    if (!s_dl || !s_dlf) {
        free(s_dl);
        free(s_dlf);
        s_dl = NULL;
        s_dlf = NULL;
    }
}
static void list_free(void)
{
    free(s_dl);
    free(s_dlf);
    free(s_band);
    free(s_band2);
    s_dl = NULL;
    s_dlf = NULL;
    s_band = s_band2 = NULL;
}
static void k_enter(int64_t now)
{
    planet_make();
    midi_bg_init(KEEPER_TRACKS, KEEPER_TRACK_COUNT, 20);
    s_mus_on = false;
    s_mus_wait = 0.4f;
    s_mus_phase = -1;
    s_shot = -1;
    s_crank = false;
    s_card = false;
    s_hide_noga = false;
    s_panel = PANEL_NONE;
    s_meteor_t = s_hit_t = s_answer_t = -1;
    s_hauler_go = false;
    modes_reset();
#ifdef ESP_PLATFORM
    // core 1 helps only when the internal RAM has room for its stack and 8 KB more (the WiFi and the
    // web server need it): as FIGHT, the worker is made here and goes in leave. The bands and the display
    // list are in PSRAM (the internal RAM is short in the arcade: the WiFi needs it), and only with the worker.
    if (!s_kt && heap_caps_get_free_size(MALLOC_CAP_INTERNAL) > 3072 + 8000 && KEEPER_TWO_CORES) {
        list_alloc();
        s_kquit = false;
        if (!s_kgo) {
            s_kgo = xSemaphoreCreateBinary();
        }
        if (!s_kdone) {
            s_kdone = xSemaphoreCreateBinary();
        }
        if (!s_dl || !s_band || !s_band2 || !s_kgo || !s_kdone ||
            xTaskCreatePinnedToCore(kworker, "keeper", 3072, NULL, 3, &s_kt, 1) != pdPASS) {
            s_kt = NULL;
        }
        if (!s_kt) {
            list_free();
        }
    }
    s_use_list = s_kt != NULL;
    ESP_LOGI(TAG, "bands: %s, core 1 %s, internal RAM free %u", s_dl ? "ok" : "none", s_kt ? "on" : "off",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
#else
    if (!K_RND) {
        list_alloc();  // (the host: the list is the test of the drawing with two cores)
    }
#endif
#if K_RND
    if (!s_lo) {
        s_lo = heap_caps_malloc((size_t)K_RS * K_RS * 2, MALLOC_CAP_SPIRAM);
    }
    s_rd = 0;
    if (!s_lo) {
        ESP_LOGE(TAG, "no PSRAM for the round frame");
    }
#endif
    s_lang = (int)store_get("k_lang", 1) ? 1 : 0;  // (Hebrew when nothing is saved)
    s_has_save = store_get("k_save", 0) != 0;
    s_title = true;
    s_title_t = 0;
    s_new_arm = -99;
    s_t = 0;
    s_idle = 99;
    s_last_ms = 0;
    s_fade = 1;
    s_fade_dir = -1;
    s_go_place = -1;
    s_qn = s_qi = 0;
    s_op_on = false;
    s_say_who = -1;
    s_map = s_bag = false;
    s_verb = V_NONE;
    s_item = -1;
    s_drag_item = -1;
    s_place = P_RIM;
    s_n.x = 300;
    s_n.face = 1;
    s_n.walking = false;
    s_cine = -1;
    cam_snap();
    s_fps_t0 = now;
    s_fps_n = 0;
}
static void k_leave(void)
{
    if (s_crank || s_card) {
        if (s_crank && !s_crank_kind) {
            s_place = s_prev_place;
        }
        s_crank = false;
        s_card = false;
        s_hide_noga = false;
    }
    modes_leave();
    drain_ops();
    save();  // (drain_ops: keeper_world.inc, the bug sweep Q-01..Q-03)
    midi_bg_end();
    s_mus_on = false;
#ifdef ESP_PLATFORM
    if (s_kt) {
        s_kquit = true;
        xSemaphoreGive(s_kgo);
        bool gone = xSemaphoreTake(s_kdone, pdMS_TO_TICKS(500)) == pdTRUE;
        vTaskDelay(pdMS_TO_TICKS(2));  // the worker deletes itself
        s_kt = NULL;
        if (!gone) {
            s_kgo = s_kdone = NULL;  // (a late worker keeps its semaphores; mk_room.py: this file keeps its line count)
        }
    }
    {
        if (s_kgo) {
            vSemaphoreDelete(s_kgo);
        }
        if (s_kdone) {
            vSemaphoreDelete(s_kdone);
        }
        s_kgo = s_kdone = NULL;
    }  // (the unload does not free them, so k_leave does)
#endif
    list_free();
    strip_free();
#if K_RND
    free(s_lo);
    s_lo = NULL;
    free(s_hl);
    s_hl = NULL;
#endif
}
// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void kpi_row(int y, const float *l, const float *r, uint16_t c, int al)
{
    if (y < tfd_cy0 || y >= tfd_cy1) {
        return;
    }
    float lo = 1e9f, hi = -1e9f, li = -1e9f, ri = 1e9f;
    for (int k = 0; k < 4; k++) {
        if (l[k] > r[k]) {
            li = 1e9f;
            ri = -1e9f;
            continue;
        }
        lo = tfd_min(lo, l[k]);
        hi = tfd_max(hi, r[k]);
        li = tfd_max(li, l[k]);
        ri = tfd_min(ri, r[k]);
    }
    if (lo > hi) {
        return;
    }
    int sa = tfd_ce(li), sb = tfd_fl(ri);
    if (sa < sb) {
        tfd_hspan(sa, sb, y, c, al);
    } else {
        sa = sb = tfd_ce(hi) + 1;
    }
    for (int x = tfd_fl(lo); x < tfd_ce(hi); x++) {
        if (x >= sa && x < sb) {
            x = sb - 1;
            continue;
        }
        float cv = 0;
        for (int k = 0; k < 4; k++) {
            float o = tfd_min(r[k], x + 1.0f) - tfd_max(l[k], (float)x);
            if (o > 0) {
                cv += o;
            }
        }
        tfd_px(x, y, c, (int)(al * cv * 0.25f));
    }
}
// an oval with a smooth edge
TFD_FN void kpi_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        kpi_row(y, l, r, c, al);
    }
}
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void kpi_cvx(const float *p, int n, uint16_t c, int al)
{
    float y0 = p[1], y1 = p[1], l[4], r[4], ey0[16], ey1[16], ex0[16], ek[16];
    int m = 0;
    for (int i = 0, j = n - 1; i < n && i < 16; j = i++) {
        y0 = tfd_min(y0, p[2 * i + 1]);
        y1 = tfd_max(y1, p[2 * i + 1]);
        float ay = p[2 * j + 1], by = p[2 * i + 1];
        if (ay == by) {
            continue;
        }
        int lo = ay < by ? j : i, hi = ay < by ? i : j;
        ey0[m] = p[2 * lo + 1];
        ey1[m] = p[2 * hi + 1];
        ex0[m] = p[2 * lo];
        ek[m++] = (p[2 * hi] - p[2 * lo]) / (p[2 * hi + 1] - p[2 * lo + 1]);
    }
    for (int y = tfd_fl(y0); y < tfd_ce(y1); y++) {
        if (y < tfd_cy0 || y >= tfd_cy1) {
            continue;
        }
        for (int k = 0; k < 4; k++) {
            float sy = y + 0.125f + k * 0.25f;
            l[k] = 1e9f;
            r[k] = -1e9f;
            for (int e = 0; e < m; e++) {
                if (sy < ey0[e] || sy >= ey1[e]) {
                    continue;
                }
                float xx = ex0[e] + (sy - ey0[e]) * ek[e];
                l[k] = tfd_min(l[k], xx);
                r[k] = tfd_max(r[k], xx);
            }
        }
        kpi_row(y, l, r, c, al);
    }
}
// an oval turned by the angle a (radians): in each row of samples the two ends come from a quadratic equation
TFD_FN void kpi_roval(float cx, float cy, float rx, float ry, float a, uint16_t c, int al)
{
    float co = fcos(a), si = fsin(a), ix = 1 / (rx * rx), iy = 1 / (ry * ry);
    float qa = co * co * ix + si * si * iy, qb = 2 * co * si * (ix - iy), qc = si * si * ix + co * co * iy;
    float hy = sqrtf(qa / (qa * qc - qb * qb / 4)), l[4], r[4];
    for (int y = tfd_fl(cy - hy); y < tfd_ce(cy + hy); y++) {
        for (int k = 0; k < 4; k++) {
            float dy = y + 0.125f + k * 0.25f - cy, d = qb * qb * dy * dy - 4 * qa * (qc * dy * dy - 1);
            if (d <= 0) {
                l[k] = 1e9f;
                r[k] = -1e9f;
                continue;
            }
            float sd = sqrtf(d);
            l[k] = cx + (-qb * dy - sd) / (2 * qa);
            r[k] = cx + (-qb * dy + sd) / (2 * qa);
        }
        kpi_row(y, l, r, c, al);
    }
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void kpi_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    kpi_cvx(p, 4, c, al);
}
// THE ICON: the last lighthouse of SELA in paper cut. Its lamp turns (the beam sweeps to each side and gets short when
// it points at you), the ringed planet hangs in the sky, a meteor goes by, PIP the robot blinks at the door. 4 s.
static void k_icon(int x, int y, int size)
{
    float t = icon_time(), u = size / 100.0f, p = fmodf(t, 4.0f);
    tfd_screen();
    tfd_clip(x, y, x + size, y + size);
    tfd_vgrad(x, y, size, size, rgb(6, 10, 26), rgb(58, 51, 103));
    for (int k = 0; k < 9; k++) {
        float tw = fsin(t * 2 + k * 1.9f) * 0.5f + 0.5f;
        tfd_disc(x + (5 + (k * 41) % 90) * u, y + (4 + (k * 23) % 40) * u, (0.5f + 0.5f * tw) * u + 0.3f,
                 rgb(255, 240, 220), 140 + (int)(110 * tw));
    }
    // the ringed planet: the back of the ring, the planet with bands, the front of the ring
    float gx = x + 76 * u, gy = y + 22 * u;
    kpi_roval(gx, gy, 24 * u, 5 * u, -0.3f, rgb(200, 160, 120), 256);
    kpi_roval(gx, gy, 20 * u, 3 * u, -0.3f, rgb(20, 24, 56), 256);
    tfd_disc(gx, gy, 13 * u, rgb(216, 160, 112), 256);
    kpi_roval(gx, gy - 4 * u, 12 * u, 2 * u, -0.3f, rgb(236, 196, 150), 256);
    kpi_roval(gx + 1 * u, gy + 4 * u, 12 * u, 1.8f * u, -0.3f, rgb(184, 120, 84), 256);
    kpi_roval(gx - 13 * u, gy + 4.6f * u, 10 * u, 1.8f * u, -0.3f, rgb(200, 160, 120), 256);
    // the meteor (once in a loop)
    if (p > 1.0f && p < 1.8f) {
        float f = (p - 1.0f) / 0.8f, mx = x + (10 + 50 * f) * u, my = y + (8 + 18 * f) * u;
        kpi_bar(mx - 12 * u, my - 4.3f * u, mx, my, 1.4f * u, rgb(200, 220, 255), (int)(200 * (1 - f)));
        tfd_disc(mx, my, 1.4f * u, rgb(255, 255, 255), (int)(255 * (1 - f)));
    }
    // the paper hills: each sheet with a soft shadow under it
    float h1[10] = {x,          y + 70 * u,  x + 30 * u, y + 62 * u,  x + 60 * u,
                    y + 66 * u, x + 100 * u, y + 60 * u, x + 100 * u, y + 100 * u};
    float h1s[10];
    for (int k = 0; k < 10; k++) {
        h1s[k] = h1[k] + ((k & 1) ? 2 * u : 1 * u);
    }
    kpi_cvx(h1s, 5, rgb(22, 20, 44), 256);
    kpi_cvx(h1, 5, rgb(54, 54, 95), 256);
    // the lighthouse: the tower (white with red stripes), the gallery, the glass with the lamp, the red roof
    float tw4[8] = {x + 40 * u, y + 86 * u, x + 60 * u, y + 86 * u, x + 56 * u, y + 36 * u, x + 44 * u, y + 36 * u};
    kpi_cvx(tw4, 4, rgb(236, 228, 210), 256);
    float tws[8] = {x + 52 * u, y + 86 * u, x + 60 * u, y + 86 * u, x + 56 * u, y + 36 * u, x + 52 * u, y + 36 * u};
    kpi_cvx(tws, 4, rgb(201, 191, 168), 256);
    for (int k = 0; k < 2; k++) {
        float yy = 70 - k * 18, w0 = 10 - (86 - yy) * 0.08f, w1 = 10 - (86 - yy + 8) * 0.08f;
        float st[8] = {x + (50 - w0) * u, y + yy * u,       x + (50 + w0) * u, y + yy * u,
                       x + (50 + w1) * u, y + (yy - 8) * u, x + (50 - w1) * u, y + (yy - 8) * u};
        kpi_cvx(st, 4, rgb(200, 70, 59), 256);
    }
    tfd_rect((int)(x + 42 * u), (int)(y + 34 * u), (int)(16 * u), (int)(3 * u), rgb(44, 48, 64), 256);
    tfd_rect((int)(x + 44 * u), (int)(y + 24 * u), (int)(12 * u), (int)(10 * u), rgb(255, 226, 160), 256);
    float rf[6] = {x + 42 * u, y + 24.5f * u, x + 58 * u, y + 24.5f * u, x + 50 * u, y + 15 * u};
    kpi_cvx(rf, 3, rgb(200, 70, 59), 256);
    tfd_rect((int)(x + 47 * u), (int)(y + 76 * u), (int)(6 * u), (int)(10 * u), rgb(59, 47, 64), 256);
    // the beam: one turn in 4 s; to the right, then short (toward you), to the left, then short (away)
    float a = p * 1.5707963f, cx = fcos(a), tz = fsin(a), L = (8 + 62 * fabsf(cx)) * u;
    float bx = x + 50 * u, by = y + 29 * u, ex = bx + (cx >= 0 ? L : -L), w1 = (5 + 0.1f * L / u) * u;
    float beam[8] = {bx, by - 2 * u, ex, by - w1, ex, by + w1, bx, by + 2 * u};
    kpi_cvx(beam, 4, rgb(255, 214, 120), (int)(90 + 70 * fmaxf(0, tz)));
    tfd_glow(bx, by, 11 * u, rgb(255, 196, 106), 220);
    // PIP: a small robot at the door, its light blinks
    tfd_rrect((int)(x + 62 * u), (int)(y + 80 * u), (int)(7 * u), (int)(6 * u), (int)(1.5f * u), rgb(140, 143, 163),
              256);
    tfd_rect((int)(x + 63.5f * u), (int)(y + 82 * u), (int)(4 * u), (int)(1.6f * u), rgb(30, 34, 50), 256);
    kpi_bar(x + 65.5f * u, y + 80 * u, x + 65.5f * u, y + 77 * u, 0.8f * u, rgb(140, 143, 163), 256);
    if (fmodf(t * 2, 1.0f) < 0.5f) {
        tfd_disc(x + 65.5f * u, y + 76.5f * u, 1.2f * u, rgb(120, 255, 160), 256);
    }
    tfd_noclip();
}

const app_t app_keeper = {
        .name = "KEEPER",
        .landscape = true,
        .needs = 0,
        .init = k_init,
        .enter = k_enter,
        .leave = k_leave,
        .input = k_input,
        .update = k_update,
        .render = k_render,
        .draw_icon = k_icon,
        .round = APP_ROUND_HI,  // (a round panel: the scene in the whole circle, K_RND)
};
