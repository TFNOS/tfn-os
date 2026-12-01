// BUBBLE: a bubble shooter on the portrait screen (172 x 640).
//
// - Touch the field: an aim guide shows the path (with up to 2 wall bounces) and
//   the place where the bubble will stick. Move the finger to aim; let go to shoot.
//   A short tap shoots at once toward the tap point.
// - Tap the launcher (bottom left) to swap the bubble with the next one.
// - 3 or more of one colour that touch pop. Bubbles that then hang free fall
//   (more points for more). Pops in shots after each other give a combo.
// - After some shots with no pop, the ceiling comes down one row (it shakes
//   first). A bubble below the red line: game over. No colour bubble left: the
//   level is clear.
// - Specials: a STONE does not pop, it only falls; a STAR pops all bubbles of the
//   colour that touches it; a BOMB (earned with a big drop) pops the area; a
//   RAINBOW (earned with a combo) matches any colour.
// - 20 levels with 3 stars each (by the number of shots). A level opens when the
//   level before it is clear.
//
// The field is a hex grid of 8 bubbles (20 px) in the even rows and 7 in the odd
// rows (moved half a bubble to the right). The ceiling comes down; the rows do not move.
//
// CoreS3 (240 x 320, portrait): the bubbles are 16 px, so that the short field has
// about 18 rows. A panel at the right has the score, the shots, the dragon and the
// next bubble (tap the panel to swap). The levels keep their shapes (the level
// pictures use the 3.49 sizes, LV_K), and no level starts with a lower ceiling.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/tunes.h"
#include "tfn/gfx.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#if BOARD_ROUND
#include "tfn/mfont.h"
#include "tfn/uikit.h"
// the size of the pixel font -> a smooth face of about 1.5 times that size (the round frame); the box of the pixel
// text (y = its top, 7 * sc px high) keeps its place
static int rnd_text_width(const char *s, int sc)
{
    return sc >= 4 ? mf_width(&MF_N34, s, 0) : ui_text_w(sc <= 1 ? &KF_NAME : sc == 2 ? &KF_BIG : &KF_TITLE, s);
}
static void rnd_text_c(int cx, int y, const char *s, int sc, uint16_t c)
{
    if (sc >= 4) {
        mf_text_c(&MF_N34, cx, y + (7 * sc + 35) / 2, s, c, 255, 0);
        return;
    }
    const kfont_t *f = sc <= 1 ? &KF_NAME : sc == 2 ? &KF_BIG : &KF_TITLE;
    ui_text_c(f, cx, y + (7 * sc + f->asc) / 2, s, c);
}
#define gfx_text_width(s, sc)                 rnd_text_width(s, sc)
#define gfx_text(x, y, s, sc, c)              rnd_text_c((x) + rnd_text_width(s, sc) / 2, y, s, sc, c)
#define gfx_text_center_in(x, w, y, s, sc, c) rnd_text_c((x) + (w) / 2, y, s, sc, c)
#define gfx_text_center(y, s, sc, c)          rnd_text_c(gfx_w / 2, y, s, sc, c)
#endif

#if BOARD_BAR_SCREEN
#define SCR_W      172
#define SCR_H      640
#define FX         6         // field: left edge
#define FW         160       // field: width (8 bubbles)
#define D          20        // bubble size
#define R          10        // bubble radius
#define ROW_H      17.3205f  // row distance (D * sqrt(3) / 2)
#define NCOL       8
#define MAX_ROWS   32
#define HUD_H      24
#define CEIL0      30   // the ceiling line at the start of a level
#define DANGER_Y   552  // a bubble below this line: game over
#define LX         86   // the launcher (the bubble to shoot)
#define LY         598
#define NX         36  // the next bubble
#define NY         622
#define SWAP_Y     576      // touches below this line at the left: swap
#define SPEED      1150.0f  // px/s
#define HIT_D      16.4f    // a flying bubble sticks at this distance (a little less than D)
#define PATH_STEP  11       // px between the dots of the aim guide
#define JIG_R      45       // px: a new bubble shakes the bubbles this near
#define DRAGON_X   138
#define DRAGON_Y   608
#define LOOK_Y     300  // the dragon looks here when there is no aim
#define CLEAR_Y    200  // the top of the CLEAR and the OH NO panels
#define OVER_Y     220
#define LV_PRE(lv) (LEVELS[lv].pre)
#elif BOARD_UI_TABLET
// The Tab5 (portrait 360 x 640): the layout of the CoreS3, with bubbles of 24 px (1.5 times) and a field two times
// taller (about 26 rows); the panel at the right is 144 px wide.
#define SCR_W      360
#define SCR_H      640
#define FX         9
#define FW         192  // 8 bubbles
#define D          24
#define R          12
#define ROW_H      20.7846f  // D * sqrt(3) / 2
#define NCOL       8
#define MAX_ROWS   32
#define HUD_H      0
#define CEIL0      9
#define DANGER_Y   560
#define LX         105
#define LY         600
#define NX         288
#define NY         (SWAP_Y + 62)
#define PANEL_X    216
#define SWAP_Y     470
#define SPEED      1230.0f
#define HIT_D      19.65f
#define PATH_STEP  13
#define JIG_R      54
#define DRAGON_X   288
#define DRAGON_Y   250
#define LOOK_Y     300
#define CLEAR_Y    200
#define OVER_Y     220
#define MSG_Y      300  // the message in the field
#define NXT_T1     112  // the words under the next bubble (from the top of its box)
#define NXT_T2     126
#define TOX        60  // the title: the letters of BUBBLE move to the middle
#define LV_PRE(lv) 0
#elif BOARD_ROUND
// THE ROUND LAYOUT (APP_ROUND_HI: the 466 frame of the AMOLED-1.75C, the 412 frame of the Watcher; WU(n) = n px at
// 466). The field (8 bubbles wide, about 18 rows high, as on the CoreS3) stands on the vertical middle line of the
// circle, where the circle is highest; its corners touch the circle. The panel of the CoreS3 is in the two side parts
// of the circle: the level, the score, the stars and the ceiling at the left; the dragon and the NEXT box (tap =
// swap) at the right. The launcher is in the bottom cap.
#define WU(n) (gfx_w * (n) / 466)
#define SCR_W gfx_w
#define SCR_H gfx_h
#if BOARD_ROUND_HI >= 466
#define D 24  // (the bubble size is a number of the build: the sprites are arrays)
#define R 12
#else
#define D 21
#define R 10
#endif
#define FW         (8 * D)
#define FX         (gfx_w / 2 - FW / 2)
#define ROW_H      (D * 0.8660254f)
#define NCOL       8
#define MAX_ROWS   32
#define HUD_H      0
#define CEIL0      WU(30)
#define DANGER_Y   WU(392)
#define LX         (gfx_w / 2)
#define LY         WU(420)
#define PANEL_X    (FX + FW + 4)
#define NX         (PANEL_X + WU(42))
#define NY         WU(318)
#define SWAP_Y     WU(266)
#define SPEED      (gfx_w * 1128.0f / 466)
#define HIT_D      (D * 0.82f)
#define PATH_STEP  13
#define JIG_R      (D * 9 / 4)
#define DRAGON_X   (PANEL_X + WU(44))
#define DRAGON_Y   WU(196)
#define LOOK_Y     WU(240)
#define CLEAR_Y    WU(92)
#define OVER_Y     WU(128)
#define MSG_Y      WU(240)
#define NXT_T1     0
#define NXT_T2     0
#define TOX        0
#define PLAT_W     SCR_W          // the platform of the launcher: all the width
#define PY(v)      ((v) * 7 / 5)  // the CLEAR and the OH NO cards: the rows 1.4 times apart (the bigger faces)
#define LV_PRE(lv) 0
#else
#define SCR_W      240
#define SCR_H      320
#define FX         6
#define FW         128  // 8 bubbles
#define D          16
#define R          8
#define ROW_H      13.8564f  // D * sqrt(3) / 2
#define NCOL       8
#define MAX_ROWS   32
#define HUD_H      0  // no top bar: the score is in the panel
#define CEIL0      6
#define DANGER_Y   272
#define LX         70  // the launcher: below the middle of the field
#define LY         298
#define NX         190  // the next bubble, in the panel
#define NY         250
#define PANEL_X    140     // the panel at the right of the field
#define SWAP_Y     212     // a touch on the panel below this line: swap
#define SPEED      820.0f  // the field is shorter: about the same time to the top
#define HIT_D      13.1f
#define PATH_STEP  9
#define JIG_R      36
#define DRAGON_X   190
#define DRAGON_Y   176
#define LOOK_Y     150
#define CLEAR_Y    52
#define OVER_Y     80
#define LV_PRE(lv) 0  // the field is short: no level starts with a lower ceiling
#endif
#ifndef PLAT_W
#define PLAT_W (PANEL_X - 2)
#endif
#ifndef PY
#define PY(v) (v)
#endif
#ifndef MSG_Y
#define MSG_Y  150
#define NXT_T1 62
#define NXT_T2 74
#define TOX    0
#endif
// The level pictures use the sizes of the 3.49 field (bubbles of 20 px).
#define LV_K     (20.0f / D)
#define LV_ROW_H 17.3205f
#define N_LEVELS 20
#define N_COLORS 7
#define N_FX     96
#define N_PART   120
#define N_SHAPES 10
#define N_PATH   90
#define PI       3.14159265f
#define TAU      6.2831853f

// bubble kinds: 0..6 colours, then the specials
enum {
    K_STONE = N_COLORS,
    K_STAR,
    K_BOMB,
    K_RAINBOW,
    N_KINDS
};
#define EMPTY (-1)

typedef enum {
    ST_TITLE,
    ST_PLAY,
    ST_CLEAR,
    ST_OVER
} bub_state_t;
enum {
    SH_FULL,
    SH_HEART,
    SH_CIRCLE,
    SH_DIAMOND,
    SH_FUNNEL,
    SH_CHECK,
    SH_TWIN,
    SH_STAIRS,
    SH_ARCH
};
enum {
    RU_ROWS,
    RU_ROWS2,
    RU_COLS,
    RU_DIAG,
    RU_CLUSTER,
    RU_RINGS,
    RU_RAINBOW,
    RU_FACE
};

typedef struct {
    uint8_t shape, rule, ncol, rows, drop, pre, stones, stars;
} level_t;

// The first levels are easy: few colours, few rows, a slow ceiling.
static const level_t LEVELS[N_LEVELS] = {
        {SH_FULL, RU_ROWS, 3, 4, 12, 0, 0, 0},      {SH_FULL, RU_COLS, 3, 5, 12, 0, 0, 0},
        {SH_HEART, RU_RINGS, 3, 9, 11, 0, 0, 0},    {SH_FULL, RU_CLUSTER, 3, 6, 11, 0, 0, 0},
        {SH_DIAMOND, RU_DIAG, 4, 9, 10, 0, 0, 0},   {SH_CHECK, RU_CLUSTER, 4, 8, 10, 0, 0, 0},
        {SH_CIRCLE, RU_RAINBOW, 4, 9, 10, 0, 0, 1}, {SH_FULL, RU_CLUSTER, 4, 8, 9, 0, 2, 0},
        {SH_FUNNEL, RU_COLS, 4, 9, 9, 0, 0, 0},     {SH_CIRCLE, RU_FACE, 4, 10, 9, 0, 0, 0},
        {SH_TWIN, RU_RINGS, 5, 9, 9, 0, 0, 1},      {SH_STAIRS, RU_DIAG, 5, 10, 8, 0, 0, 0},
        {SH_FULL, RU_CLUSTER, 5, 9, 8, 0, 3, 0},    {SH_HEART, RU_RAINBOW, 5, 10, 8, 0, 0, 1},
        {SH_ARCH, RU_ROWS2, 5, 10, 8, 0, 2, 0},     {SH_DIAMOND, RU_CLUSTER, 5, 11, 7, 0, 2, 1},
        {SH_CHECK, RU_RAINBOW, 6, 10, 7, 0, 0, 0},  {SH_CIRCLE, RU_RINGS, 6, 11, 7, 0, 3, 1},
        {SH_FULL, RU_CLUSTER, 6, 11, 7, 2, 3, 2},   {SH_TWIN, RU_CLUSTER, 6, 12, 6, 2, 4, 2},
};

static const char *const LEVEL_NAMES[N_LEVELS] = {
        "WARM UP", "COLUMNS", "HEART",     "PATCHES", "DIAMOND", "CHECKERS", "COLOUR WHEEL",
        "STONES",  "FUNNEL",  "SMILE",     "TWINS",   "STAIRS",  "ROCKY",    "RAINBOW HEART",
        "ARCH",    "GEM",     "PINWHEELS", "TARGET",  "CROWDED", "THE END",
};

typedef struct {
    float x, y, vx, vy, t, delay;
    int8_t kind;
    uint8_t mode;  // FX_POP: wait, then burst; FX_FALL: a falling bubble
    bool bounced;
} fx_t;
enum {
    FX_NONE,
    FX_POP,
    FX_FALL
};

typedef struct {
    float x, y, vx, vy, life;
    uint16_t c;
    uint8_t size;
} part_t;
typedef struct {
    float x, y, r, v, hue;
} shape_t;
typedef struct {
    float x, y;
} pt_t;

// colours: red, orange, yellow, green, cyan, blue, purple
static const uint8_t PAL[N_COLORS][3] = {
        {245, 55, 70}, {255, 150, 40}, {255, 220, 50}, {70, 205, 90}, {40, 200, 240}, {70, 100, 255}, {190, 80, 240},
};

// sprites: 20 x 20, one row of opaque pixels for each sprite row
static uint16_t s_spr[N_KINDS][D * D];
static int8_t s_span0[D], s_span1[D];

static int8_t s_grid[MAX_ROWS][NCOL];
static float s_jig[MAX_ROWS][NCOL];
static bub_state_t s_state;
static int s_level;  // 0..N_LEVELS-1
static uint8_t s_stars[N_LEVELS];
static uint32_t s_best;
static uint32_t s_score, s_level_start_score;
static int s_shots, s_par, s_miss, s_combo, s_best_combo;
static int s_cur, s_next;
static bool s_earn_bomb, s_earn_rainbow;
static float s_ceil, s_ceil_target;
static bool s_fly;
static float s_bx, s_by, s_bvx, s_bvy;
static bool s_aiming, s_swap_down;
static bool s_swap_near;        // the touch came down in the band round the SWAP box: a short touch swaps
static int s_down_x, s_down_y;  // the first point of the touch
static int64_t s_down_t;
static float s_ax, s_ay;
static fx_t s_fx[N_FX];
static part_t s_part[N_PART];
static shape_t s_shapes[N_SHAPES];
static float s_shake, s_warn, s_cheer, s_worry, s_wing, s_new_star_t;
static int s_ox, s_oy;
static int64_t s_last, s_state_at;
static uint32_t s_rng = 12345;
static int s_theme;
static char s_msg[24];
static float s_msg_t;
static bool s_new_best;

// ---------------------------------------------------------------- helpers

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() % 10007) / 10006.0f;
}

// a small repeatable random for the level patterns
static uint32_t lrand(void)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}

static float clampf(float v, float a, float b)
{
    return v < a ? a : v > b ? b : v;
}

static int row_cols(int r)
{
    return (r & 1) ? NCOL - 1 : NCOL;
}

static bool valid(int r, int c)
{
    return r >= 0 && r < MAX_ROWS && c >= 0 && c < row_cols(r);
}

static float cell_x(int r, int c)
{
    return FX + R + D * c + ((r & 1) ? R : 0);
}

static float cell_y(float ceil, int r)
{
    return ceil + R + r * ROW_H;
}

static bool is_colour(int k)
{
    return k >= 0 && k < N_COLORS;
}

// the 6 neighbours of a cell (fewer at the edges). Returns the count.
static int neighbours(int r, int c, int *nr, int *nc)
{
    int n = 0;
    // even rows: the rows above and below use c - 1 and c; odd rows: c and c + 1
    int a = (r & 1) ? c : c - 1;
    const int dr[6] = {0, 0, -1, -1, 1, 1};
    const int dc[6] = {c - 1, c + 1, a, a + 1, a, a + 1};
    for (int i = 0; i < 6; i++) {
        int rr = r + dr[i], cc = dc[i];
        if (valid(rr, cc)) {
            nr[n] = rr;
            nc[n] = cc;
            n++;
        }
    }
    return n;
}

static uint16_t kind_colour(int k, int v)
{
    if (is_colour(k)) {
        return rgb((uint8_t)(PAL[k][0] * v / 255), (uint8_t)(PAL[k][1] * v / 255), (uint8_t)(PAL[k][2] * v / 255));
    }
    switch (k) {
    case K_STONE:
        return rgb((uint8_t)(150 * v / 255), (uint8_t)(150 * v / 255), (uint8_t)(160 * v / 255));
    case K_STAR:
        return rgb((uint8_t)(255 * v / 255), (uint8_t)(215 * v / 255), (uint8_t)(60 * v / 255));
    case K_BOMB:
        return rgb((uint8_t)(90 * v / 255), (uint8_t)(90 * v / 255), (uint8_t)(100 * v / 255));
    default:
        return hsv((int)(s_wing * 60) % 360, 200, v);
    }
}

static uint16_t mix(uint8_t r1, uint8_t g1, uint8_t b1, uint8_t r2, uint8_t g2, uint8_t b2, float k)
{
    k = clampf(k, 0, 1);
    return rgb((uint8_t)(r1 + (r2 - r1) * k), (uint8_t)(g1 + (g2 - g1) * k), (uint8_t)(b1 + (b2 - b1) * k));
}

// ---------------------------------------------------------------- sprites

// a lit sphere: base colour, a soft light from the upper left, a sharp highlight
static void make_sphere(uint16_t *out, int kind)
{
    const float lx = -0.45f, ly = -0.6f, lz = 0.66f;
    const float hl = sqrtf(lx * lx + ly * ly + (lz + 1) * (lz + 1));
    const float hx = lx / hl, hy = ly / hl, hz = (lz + 1) / hl;
    for (int j = 0; j < D; j++) {
        for (int i = 0; i < D; i++) {
            float dx = (i + 0.5f - R) / R, dy = (j + 0.5f - R) / R;
            float d2 = dx * dx + dy * dy;
            uint16_t *p = &out[j * D + i];
            if (d2 > 1.0f) {
                *p = 0;
                continue;
            }
            float nz = sqrtf(1.0f - d2);
            float diff = dx * lx + dy * ly + nz * lz;
            if (diff < 0) {
                diff = 0;
            }
            float spec = dx * hx + dy * hy + nz * hz;
            spec = spec > 0 ? powf(spec, 28) : 0;
            float br, bg, bb;
            if (is_colour(kind)) {
                br = PAL[kind][0];
                bg = PAL[kind][1];
                bb = PAL[kind][2];
            } else if (kind == K_STONE) {
                br = 140;
                bg = 138;
                bb = 150;
                spec *= 0.25f;
                // cracks
#if BOARD_BAR_SCREEN
                if ((i == 6 && j > 4 && j < 11) || (j == 10 && i > 5 && i < 12) || (i == 13 && j > 9 && j < 15) ||
                    (j == 6 && i > 10 && i < 15)) {
#else
                int ci = i * 20 / D, cj = j * 20 / D;  // the crack lines are for a 20 px bubble
                if ((ci == 6 && cj > 4 && cj < 11) || (cj == 10 && ci > 5 && ci < 12) ||
                    (ci == 13 && cj > 9 && cj < 15) || (cj == 6 && ci > 10 && ci < 15)) {
#endif
                    br *= 0.45f;
                    bg *= 0.45f;
                    bb *= 0.45f;
                }
            } else if (kind == K_STAR) {
                br = 255;
                bg = 200;
                bb = 50;
                // a white star inside: radius by the angle
                float a = atan2f(dy, dx) + PI / 2;
                float f = fmodf(a + 10 * TAU, TAU / 5) / (TAU / 5);
                float rs = 0.26f + 0.36f * fabsf(f - 0.5f) * 2;  // 0.62 at a point, 0.26 between
                if (sqrtf(d2) < rs) {
                    br = 255;
                    bg = 255;
                    bb = 230;
                }
            } else if (kind == K_BOMB) {
                br = 40;
                bg = 40;
                bb = 55;
            } else {
                // rainbow: the hue goes round
                float a = atan2f(dy, dx);
                uint16_t c = hsv((int)((a + PI) / TAU * 360), 190, 255);
                uint16_t s = (uint16_t)((c >> 8) | (c << 8));
                br = (float)(((s >> 11) & 31) << 3);
                bg = (float)(((s >> 5) & 63) << 2);
                bb = (float)((s & 31) << 3);
            }
            float k = 0.38f + 0.72f * diff;
            float cr = br * k + 255 * spec * 0.95f, cg = bg * k + 255 * spec * 0.95f, cb = bb * k + 255 * spec * 0.95f;
            // a soft reflection at the lower right, and a dark edge
            if (dx > 0.15f && dy > 0.3f && d2 > 0.45f && d2 < 0.75f) {
                cr += 40;
                cg += 40;
                cb += 40;
            }
            if (d2 > 0.8f) {
                cr *= 0.62f;
                cg *= 0.62f;
                cb *= 0.62f;
            }
            *p = rgb((uint8_t)clampf(cr, 0, 255), (uint8_t)clampf(cg, 0, 255), (uint8_t)clampf(cb, 0, 255));
            if (*p == 0) {
                *p = rgb(8, 8, 8);  // 0 marks a clear pixel
            }
        }
    }
}

static void make_sprites(void)
{
    for (int j = 0; j < D; j++) {
        float dy = (j + 0.5f - R) / R;
        float w = sqrtf(clampf(1.0f - dy * dy, 0, 1)) * R;
        int a = (int)floorf(R - w + 0.5f), b = (int)ceilf(R + w - 0.5f);
        if (a < 0) {
            a = 0;
        }
        if (b > D) {
            b = D;
        }
        s_span0[j] = (int8_t)a;
        s_span1[j] = (int8_t)b;
    }
    for (int k = 0; k < N_KINDS; k++) {
        make_sphere(s_spr[k], k);
    }
}

// Draw a bubble sprite with its centre at (cx, cy). It writes rows into the frame
// buffer (logical layout) and clips to the screen.
static void blit(int kind, int cx, int cy)
{
    if (kind < 0 || kind >= N_KINDS) {
        return;
    }
    const uint16_t *spr = s_spr[kind];
    int x0 = cx - R, y0 = cy - R;
    for (int j = 0; j < D; j++) {
        int y = y0 + j;
        if (y < 0 || y >= gfx_h) {
            continue;
        }
        int a = x0 + s_span0[j], b = x0 + s_span1[j];
        if (a < 0) {
            a = 0;
        }
        if (b > gfx_w) {
            b = gfx_w;
        }
        if (b <= a) {
            continue;
        }
        uint16_t *dst = g_fb + y * gfx_w + a;
        const uint16_t *src = spr + j * D + (a - x0);
        for (int i = 0; i < b - a; i++) {
            if (src[i]) {
                dst[i] = src[i];
            }
        }
    }
}

// a soft round shadow: darker pixels under a bubble
static void shadow(int cx, int cy)
{
    for (int j = 1; j < D - 1; j++) {
        int y = cy - R + j;
        if (y < 0 || y >= gfx_h) {
            continue;
        }
        int a = cx - R + s_span0[j] + 1, b = cx - R + s_span1[j] - 1;
        if (a < 0) {
            a = 0;
        }
        if (b > gfx_w) {
            b = gfx_w;
        }
        uint16_t *p = g_fb + y * gfx_w;
        for (int x = a; x < b; x++) {
            uint16_t c = (uint16_t)((p[x] >> 8) | (p[x] << 8));
            c = (uint16_t)((c >> 1) & 0x7BEF);
            p[x] = (uint16_t)((c >> 8) | (c << 8));
        }
    }
}

// a filled polygon (even-odd rule), for stars and wings
static void fill_poly(const pt_t *v, int n, uint16_t col)
{
    float ymin = v[0].y, ymax = v[0].y;
    for (int i = 1; i < n; i++) {
        if (v[i].y < ymin) {
            ymin = v[i].y;
        }
        if (v[i].y > ymax) {
            ymax = v[i].y;
        }
    }
    int y0 = (int)ceilf(ymin), y1 = (int)floorf(ymax);
    if (y0 < 0) {
        y0 = 0;
    }
    if (y1 >= gfx_h) {
        y1 = gfx_h - 1;
    }
    for (int y = y0; y <= y1; y++) {
        float xs[16];
        int nx = 0;
        float fy = y + 0.5f;
        for (int i = 0; i < n && nx < 16; i++) {
            const pt_t *a = &v[i], *b = &v[(i + 1) % n];
            if ((a->y <= fy && b->y > fy) || (b->y <= fy && a->y > fy)) {
                xs[nx++] = a->x + (fy - a->y) * (b->x - a->x) / (b->y - a->y);
            }
        }
        for (int i = 1; i < nx; i++) {
            float t = xs[i];
            int k = i - 1;
            while (k >= 0 && xs[k] > t) {
                xs[k + 1] = xs[k];
                k--;
            }
            xs[k + 1] = t;
        }
        for (int i = 0; i + 1 < nx; i += 2) {
            int xa = (int)ceilf(xs[i] - 0.5f), xb = (int)floorf(xs[i + 1] - 0.5f);
            if (xb >= xa) {
                gfx_fill_rect(xa, y, xb - xa + 1, 1, col);
            }
        }
    }
}

static void draw_star(float cx, float cy, float ro, uint16_t col)
{
    pt_t v[10];
    for (int i = 0; i < 10; i++) {
        float a = -PI / 2 + i * PI / 5;
        float r = (i & 1) ? ro * 0.45f : ro;
        v[i] = (pt_t){cx + fcos(a) * r, cy + fsin(a) * r};
    }
    fill_poly(v, 10, col);
}

// ---------------------------------------------------------------- sound

static void tone(uint32_t delay_ms, uint32_t ms, float f0, float f1, uint8_t wave, uint8_t vol, uint8_t lp)
{
    audio_voice_t v = {
            .delay = delay_ms * AUDIO_SAMPLE_RATE / 1000,
            .dur = ms * AUDIO_SAMPLE_RATE / 1000,
            .f0 = f0,
            .f1 = f1,
            .wave = wave,
            .vol = vol,
            .attack_ms = 2,
            .shape = AUDIO_PERC,
            .lp = lp,
    };
    audio_play(&v);
}

static void snd_shoot(void)
{
    tone(0, 90, 300, 820, W_TRI, 34, 0);
    tone(0, 120, 3200, 1400, W_NOISE, 10, 140);
}

static void snd_stick(void)
{
    tone(0, 25, 1500, 1100, W_PULSE, 14, 0);
}

static void snd_pops(int n)
{
    for (int i = 0; i < n && i < 16; i++) {
        float f = 480.0f + i * 55.0f;
        tone((uint32_t)(i * 32), 70, f, f * 0.55f, W_SINE, 42, 0);
    }
}

static void snd_drop(int n)
{
    static const float NOTES[5] = {523, 659, 784, 1047, 1319};
    int k = n < 3 ? 3 : n > 5 ? 5 : n;
    for (int i = 0; i < k; i++) {
        tone((uint32_t)(250 + i * 70), 120, NOTES[i], NOTES[i], W_PULSE, 20, 0);
    }
}

static void snd_rumble(void)
{
    tone(0, 450, 90, 40, W_NOISE, 34, 40);
    tone(0, 400, 60, 38, W_TRI, 60, 0);
}

static void snd_bomb(void)
{
    sfx_play(SFX_CRASH);
    tone(0, 500, 120, 30, W_NOISE, 40, 70);
}

// ---------------------------------------------------------------- effects

static void burst(float x, float y, int n, uint16_t c, float v0, float v1)
{
    for (int k = 0; k < n; k++) {
        int best = 0;
        for (int i = 1; i < N_PART; i++) {
            if (s_part[i].life < s_part[best].life) {
                best = i;
            }
        }
        float a = frand(0, TAU), v = frand(v0, v1);
        s_part[best] = (part_t){x, y, fcos(a) * v, fsin(a) * v - 40, 1.0f, c, (uint8_t)(2 + esp_random() % 2)};
    }
}

static fx_t *new_fx(void)
{
    int best = 0;
    for (int i = 0; i < N_FX; i++) {
        if (s_fx[i].mode == FX_NONE) {
            return &s_fx[i];
        }
        if (s_fx[i].t > s_fx[best].t) {
            best = i;
        }
    }
    return &s_fx[best];
}

static void add_pop(float x, float y, int kind, float delay)
{
    fx_t *f = new_fx();
    *f = (fx_t){x, y, 0, 0, 0, delay, (int8_t)kind, FX_POP, false};
}

static void add_fall(float x, float y, int kind)
{
    fx_t *f = new_fx();
    *f = (fx_t){x, y, frand(-40, 40), frand(-60, 10), 0, 0, (int8_t)kind, FX_FALL, false};
}

static void message(const char *m)
{
    snprintf(s_msg, sizeof(s_msg), "%s", m);
    s_msg_t = 1.4f;
}

// ---------------------------------------------------------------- levels

// is the cell in the shape? fx, fy: the cell centre relative to the field (row 0 = 0)
static bool in_shape(const level_t *L, int r, int c, float fx, float fy)
{
    float H = (L->rows - 1) * LV_ROW_H;
    if (H < 1) {
        H = 1;
    }
    switch (L->shape) {
    case SH_HEART: {
        float u = (fx - 80) / 64.0f, v = 1.1f - 2.2f * fy / H;
        float a = u * u + v * v - 1;
        return a * a * a - u * u * v * v * v <= 0;
    }
    case SH_CIRCLE: {
        float u = (fx - 80) / 82.0f, v = (fy - H / 2) / (H / 2 + 7);
        return u * u + v * v <= 1;
    }
    case SH_DIAMOND:
        return fabsf(fx - 80) / 84.0f + fabsf(fy - H / 2) / (H / 2 + 8) <= 1;
    case SH_FUNNEL:
        return fabsf(fx - 80) + 12 >= fy / H * 66;
    case SH_CHECK:
        return ((r / 2) + (c / 2)) % 2 == 0;
    case SH_TWIN: {
        float v = (fy - H / 2) / (H / 2 + 6);
        float u1 = (fx - 42) / 42.0f, u2 = (fx - 118) / 42.0f;
        return u1 * u1 + v * v <= 1 || u2 * u2 + v * v <= 1;
    }
    case SH_STAIRS:
        return r < 2 || fx >= fy / H * 120 - 12;
    case SH_ARCH:
        return !(fabsf(fx - 80) < 38 && fy > H * 0.45f);
    default:
        return true;
    }
}

static int rule_colour(const level_t *L, int rule, int n, int r, int c, float fx, float fy, const float *sx,
                       const float *sy, int ns)
{
    float H = (L->rows - 1) * LV_ROW_H;
    switch (rule) {
    case RU_ROWS:
        return r % n;
    case RU_ROWS2:
        return (r / 2) % n;
    case RU_COLS:
        return (int)(fx / (160.0f / n)) % n;
    case RU_DIAG:
        return (int)((fx + fy * 0.9f) / 34.0f) % n;
    case RU_RINGS: {
        float dx = fx - 80, dy = fy - H / 2;
        return (int)(sqrtf(dx * dx + dy * dy) / 21.0f) % n;
    }
    case RU_RAINBOW: {
        float a = atan2f(fy - H / 2, fx - 80) + PI;
        int k = (int)(a / TAU * n);
        return k >= n ? n - 1 : k;
    }
    case RU_FACE: {
        // a smiley: eyes, a mouth, an outer ring; the rest is the face
        float dx = fx - 80, dy = fy - H / 2;
        float d = sqrtf(dx * dx + dy * dy);
        float ex = fabsf(dx) - 30, ey = dy + H * 0.18f;
        if (ex * ex + ey * ey < 13 * 13) {
            return 1;
        }
        if (dy > H * 0.08f && dy < H * 0.32f && fabsf(dx) < 42 && d > H * 0.18f) {
            return 2;
        }
        if (d > 70) {
            return 3;
        }
        return 0;
    }
    default: {
        // clusters: the colour of the nearest seed
        int best = 0;
        float bd = 1e9f;
        for (int i = 0; i < ns; i++) {
            float dx = fx - sx[i], dy = fy - sy[i];
            float dd = dx * dx + dy * dy;
            if (dd < bd) {
                bd = dd;
                best = i;
            }
        }
        (void)r;
        (void)c;
        return best % n;
    }
    }
}

// A picture level fills the whole rectangle: the shape has its own colours and
// the rest has two other colours in patches. So the bubbles hang on the full
// ceiling, and one pop near the top does not drop the whole level.
static bool is_picture(int shape)
{
    return shape == SH_HEART || shape == SH_CIRCLE || shape == SH_DIAMOND || shape == SH_TWIN || shape == SH_CHECK;
}

static void build_level(int lv)
{
    const level_t *L = &LEVELS[lv];
    s_rng = 0x9E3779B9u * (uint32_t)(lv + 7);
    memset(s_grid, EMPTY, sizeof(s_grid));
    memset(s_jig, 0, sizeof(s_jig));
    // the colours of this level: a part of the palette (the face has fixed colours)
    int map[N_COLORS];
    int start = (lv * 3) % N_COLORS;
    for (int i = 0; i < N_COLORS; i++) {
        map[i] = (start + i * 3) % N_COLORS;
    }
    if (L->rule == RU_FACE) {
        static const int FACE[N_COLORS] = {2, 5, 0, 1, 3, 6, 4};
        memcpy(map, FACE, sizeof(map));
    }
    bool picture = is_picture(L->shape);
    int n_in = L->ncol, n_out = 0;
    if (picture) {
        if (L->rule == RU_FACE) {
            n_in = 4;
            n_out = 1;
        } else {
            // checkers: two colours for the other squares, so that they do not make one big group
            n_in = L->ncol - (L->shape == SH_CHECK ? 2 : 1);
            n_out = L->ncol - n_in;
        }
    }
    float sx[12], sy[12];
    int ns = L->ncol * 2;
    float H = (L->rows - 1) * LV_ROW_H;
    for (int i = 0; i < ns; i++) {
        sx[i] = (float)(lrand() % 160);
        sy[i] = (float)(lrand() % (uint32_t)(H + 1));
    }
    int filled = 0;
    for (int r = 0; r < L->rows; r++) {
        for (int c = 0; c < row_cols(r); c++) {
            float fx = (cell_x(r, c) - FX) * LV_K, fy = r * LV_ROW_H;
            bool inside = in_shape(L, r, c, fx, fy);
            int k;
            if (inside) {
                k = map[rule_colour(L, L->rule, n_in, r, c, fx, fy, sx, sy, ns) % n_in];
            } else if (picture) {
                k = map[n_in + rule_colour(L, RU_CLUSTER, n_out, r, c, fx, fy, sx, sy, ns) % n_out];
            } else if (r < 2) {
                // structure levels: the top two rows are full
                k = map[rule_colour(L, L->rule, L->ncol, r, c, fx, fy, sx, sy, ns) % L->ncol];
            } else {
                continue;
            }
            s_grid[r][c] = (int8_t)k;
            filled++;
        }
    }
    // the specials: stones low in the shape, stars in the middle rows
    for (int k = 0; k < L->stones + L->stars; k++) {
        bool stone = k < L->stones;
        for (int tries = 0; tries < 200; tries++) {
            int r = stone ? L->rows / 2 + (int)(lrand() % (uint32_t)(L->rows - L->rows / 2))
                          : 1 + (int)(lrand() % (uint32_t)(L->rows > 2 ? L->rows - 2 : 1));
            int c = (int)(lrand() % (uint32_t)row_cols(r));
            if (r < L->rows && is_colour(s_grid[r][c])) {
                s_grid[r][c] = (int8_t)(stone ? K_STONE : K_STAR);
                break;
            }
        }
    }
    s_par = (int)(filled * 0.42f) + 2;
}

// ---------------------------------------------------------------- the grid

static int count_colour(int k)
{
    int n = 0;
    for (int r = 0; r < MAX_ROWS; r++) {
        for (int c = 0; c < NCOL; c++) {
            if (s_grid[r][c] == k) {
                n++;
            }
        }
    }
    return n;
}

static bool any_colour(void)
{
    for (int r = 0; r < MAX_ROWS; r++) {
        for (int c = 0; c < NCOL; c++) {
            if (is_colour(s_grid[r][c])) {
                return true;
            }
        }
    }
    return false;
}

// a colour that is in the field (the ammo is always useful)
static int random_present(void)
{
    int have[N_COLORS], n = 0;
    for (int k = 0; k < N_COLORS; k++) {
        if (count_colour(k)) {
            have[n++] = k;
        }
    }
    if (!n) {
        return (int)(esp_random() % 3);
    }
    return have[esp_random() % (uint32_t)n];
}

static int new_ammo(void)
{
    if (s_earn_bomb) {
        s_earn_bomb = false;
        return K_BOMB;
    }
    if (s_earn_rainbow) {
        s_earn_rainbow = false;
        return K_RAINBOW;
    }
    return random_present();
}

// colours that left the field: change the ammo
static void fix_ammo(void)
{
    if (is_colour(s_cur) && !count_colour(s_cur)) {
        s_cur = random_present();
    }
    if (is_colour(s_next) && !count_colour(s_next)) {
        s_next = random_present();
    }
}

// the lowest bubble (by its row) as a y on the screen, after the ceiling moves
static float lowest_y(float ceil)
{
    for (int r = MAX_ROWS - 1; r >= 0; r--) {
        for (int c = 0; c < row_cols(r); c++) {
            if (s_grid[r][c] != EMPTY) {
                return cell_y(ceil, r) + R;
            }
        }
    }
    return 0;
}

// does a bubble at (x, y) touch the field (a bubble or the ceiling)?
static bool touches(float x, float y)
{
    if (y - R <= s_ceil + 0.5f) {
        return true;
    }
    int r0 = (int)((y - s_ceil - R) / ROW_H);
    for (int r = r0 - 1; r <= r0 + 1; r++) {
        if (r < 0 || r >= MAX_ROWS) {
            continue;
        }
        float cy = cell_y(s_ceil, r);
        for (int c = 0; c < row_cols(r); c++) {
            if (s_grid[r][c] == EMPTY) {
                continue;
            }
            float dx = x - cell_x(r, c), dy = y - cy;
            if (dx * dx + dy * dy < HIT_D * HIT_D) {
                return true;
            }
        }
    }
    return false;
}

static bool has_neighbour(int r, int c)
{
    if (r == 0) {
        return true;
    }
    int nr[6], nc[6];
    int n = neighbours(r, c, nr, nc);
    for (int i = 0; i < n; i++) {
        if (s_grid[nr[i]][nc[i]] != EMPTY) {
            return true;
        }
    }
    return false;
}

// the empty cell where a bubble at (x, y) sticks: the nearest one that hangs on
// something (the ceiling or a bubble)
static bool find_snap(float x, float y, int *rr, int *cc)
{
    int r0 = (int)lroundf((y - s_ceil - R) / ROW_H);
    if (r0 < 0) {
        r0 = 0;
    }
    if (r0 >= MAX_ROWS) {
        r0 = MAX_ROWS - 1;
    }
    float bd = 1e9f;
    bool found = false;
    for (int pass = 0; pass < 2 && !found; pass++) {
        int span = pass ? 2 : 1;
        for (int r = r0 - span; r <= r0 + span; r++) {
            if (r < 0 || r >= MAX_ROWS) {
                continue;
            }
            for (int c = 0; c < row_cols(r); c++) {
                if (s_grid[r][c] != EMPTY) {
                    continue;
                }
                if (!pass && !has_neighbour(r, c)) {
                    continue;
                }
                float dx = x - cell_x(r, c), dy = y - cell_y(s_ceil, r);
                float d = dx * dx + dy * dy;
                if (d < bd) {
                    bd = d;
                    *rr = r;
                    *cc = c;
                    found = true;
                }
            }
        }
    }
    return found;
}

// Move a bubble by dist px in small steps, with wall bounces. Returns true when it
// touches the field (then x, y is the touch point).
static bool advance(float *x, float *y, float *vx, float *vy, float dist, int *bounces, pt_t *path, int *np)
{
    const float lo = FX + R, hi = FX + FW - R;
    static float travel;
    if (np && *np == 0) {
        travel = 0;
    }
    while (dist > 0) {
        float st = dist < 3 ? dist : 3;
        dist -= st;
        *x += *vx * st;
        *y += *vy * st;
        if (*x < lo) {
            *x = 2 * lo - *x;
            *vx = -*vx;
            if (bounces) {
                (*bounces)++;
            }
        } else if (*x > hi) {
            *x = 2 * hi - *x;
            *vx = -*vx;
            if (bounces) {
                (*bounces)++;
            }
        }
        if (path && np) {
            travel += st;
            if (travel >= PATH_STEP && *np < N_PATH && (!bounces || *bounces <= 2)) {
                travel = 0;
                path[*np] = (pt_t){*x, *y};
                (*np)++;
            }
        }
        if (touches(*x, *y)) {
            return true;
        }
        if (*y < -40) {
            return true;
        }
        if (path && bounces && *bounces > 2) {
            return false;  // the guide shows 2 bounces only
        }
    }
    return false;
}

// the aim: a unit direction toward the finger (always up, not too flat)
static bool aim_dir(float ax, float ay, float *dx, float *dy)
{
    if (ay > LY - 12) {
        return false;
    }
    float a = atan2f(LY - ay, ax - LX);
    a = clampf(a, 0.13f, PI - 0.13f);
    *dx = cosf(a);
    *dy = -sinf(a);
    return true;
}

// Follow a shot without changing the field: the dots of the path (to 2 bounces) and
// the cell where it sticks. Returns false if it needs more than 2 bounces.
static bool trace(float dx, float dy, pt_t *path, int *np, int *rr, int *cc)
{
    float x = LX, y = LY, vx = dx, vy = dy;
    int bounces = 0;
    *np = 0;
    bool hit = advance(&x, &y, &vx, &vy, 2400, &bounces, path, np);
    if (!hit || bounces > 2) {
        return false;
    }
    return find_snap(x, y, rr, cc);
}

// ---------------------------------------------------------------- the shot

static int flood(int r, int c, int k, int8_t *mark, int *qr, int *qc)
{
    int n = 0, head = 0;
    qr[n] = r;
    qc[n] = c;
    mark[r * NCOL + c] = 1;
    n++;
    while (head < n) {
        int cr = qr[head], cc = qc[head];
        head++;
        int nr[6], nc[6];
        int m = neighbours(cr, cc, nr, nc);
        for (int i = 0; i < m; i++) {
            int a = nr[i], b = nc[i];
            if (mark[a * NCOL + b] || s_grid[a][b] != k) {
                continue;
            }
            mark[a * NCOL + b] = 1;
            qr[n] = a;
            qc[n] = b;
            n++;
        }
    }
    return n;
}

static void jiggle_around(int r, int c)
{
    for (int a = r - 2; a <= r + 2; a++) {
        if (a < 0 || a >= MAX_ROWS) {
            continue;
        }
        for (int b = 0; b < row_cols(a); b++) {
            if (s_grid[a][b] == EMPTY) {
                continue;
            }
            float dx = cell_x(a, b) - cell_x(r, c), dy = (a - r) * ROW_H;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < JIG_R) {
                s_jig[a][b] = 2.6f * (1.0f - d / (float)JIG_R) + 0.6f;
            }
        }
    }
}

static void pop_cell(int r, int c, float delay)
{
    add_pop(cell_x(r, c), cell_y(s_ceil, r), s_grid[r][c], delay);
    s_grid[r][c] = EMPTY;
}

// bubbles that do not hang on the ceiling any more fall. Returns the count.
static int drop_free(void)
{
    static int8_t mark[MAX_ROWS * NCOL];
    static int qr[MAX_ROWS * NCOL], qc[MAX_ROWS * NCOL];
    memset(mark, 0, sizeof(mark));
    int n = 0, head = 0;
    for (int c = 0; c < NCOL; c++) {
        if (s_grid[0][c] != EMPTY) {
            mark[c] = 1;
            qr[n] = 0;
            qc[n] = c;
            n++;
        }
    }
    while (head < n) {
        int cr = qr[head], cc = qc[head];
        head++;
        int nr[6], nc[6];
        int m = neighbours(cr, cc, nr, nc);
        for (int i = 0; i < m; i++) {
            int a = nr[i], b = nc[i];
            if (mark[a * NCOL + b] || s_grid[a][b] == EMPTY) {
                continue;
            }
            mark[a * NCOL + b] = 1;
            qr[n] = a;
            qc[n] = b;
            n++;
        }
    }
    int fell = 0;
    for (int r = 0; r < MAX_ROWS; r++) {
        for (int c = 0; c < row_cols(r); c++) {
            if (s_grid[r][c] != EMPTY && !mark[r * NCOL + c]) {
                add_fall(cell_x(r, c), cell_y(s_ceil, r), s_grid[r][c]);
                s_grid[r][c] = EMPTY;
                fell++;
            }
        }
    }
    return fell;
}

static void add_score(uint32_t pts, float x, float y)
{
    s_score += pts;
    char t[16];
    snprintf(t, sizeof(t), "+%lu", (unsigned long)pts);
    (void)x;
    (void)y;
    if (pts >= 60) {
        message(t);
    }
}

static void level_clear(int64_t now);
static void game_over(int64_t now);

// The bubble stuck at (r, c): pops, drops, the ceiling, the end of the level.
static void resolve(int r, int c, int64_t now)
{
    static int8_t mark[MAX_ROWS * NCOL];
    static int qr[MAX_ROWS * NCOL], qc[MAX_ROWS * NCOL];
    int k = s_grid[r][c];
    int popped = 0;
    float px = cell_x(r, c), py = cell_y(s_ceil, r);
    jiggle_around(r, c);

    if (k == K_BOMB) {
        // the area around it pops, stones too
        for (int a = r - 3; a <= r + 3; a++) {
            if (a < 0 || a >= MAX_ROWS) {
                continue;
            }
            for (int b = 0; b < row_cols(a); b++) {
                if (s_grid[a][b] == EMPTY) {
                    continue;
                }
                float dx = cell_x(a, b) - px, dy = (a - r) * ROW_H;
                float d = sqrtf(dx * dx + dy * dy);
                if (d <= 2.05f * D) {
                    pop_cell(a, b, d / 400.0f);
                    popped++;
                }
            }
        }
        snd_bomb();
        s_shake = 1.0f;
        burst(px, py, 30, rgb(255, 200, 80), 60, 260);
    } else {
        if (k == K_RAINBOW) {
            // take the colour that makes the biggest group
            int nr[6], nc[6];
            int m = neighbours(r, c, nr, nc);
            int best = -1, best_n = 0;
            for (int i = 0; i < m; i++) {
                int nk = s_grid[nr[i]][nc[i]];
                if (!is_colour(nk)) {
                    continue;
                }
                s_grid[r][c] = (int8_t)nk;
                memset(mark, 0, sizeof(mark));
                int n = flood(r, c, nk, mark, qr, qc);
                if (n > best_n) {
                    best_n = n;
                    best = nk;
                }
            }
            k = best >= 0 ? best : random_present();
            s_grid[r][c] = (int8_t)k;
        }
        // a star next to the bubble: all bubbles of this colour pop
        int nr[6], nc[6];
        int m = neighbours(r, c, nr, nc);
        bool star = false;
        for (int i = 0; i < m; i++) {
            if (s_grid[nr[i]][nc[i]] == K_STAR) {
                star = true;
                pop_cell(nr[i], nc[i], 0);
                popped++;
            }
        }
        if (star) {
            int i = 0;
            for (int a = 0; a < MAX_ROWS; a++) {
                for (int b = 0; b < row_cols(a); b++) {
                    if (s_grid[a][b] == k) {
                        pop_cell(a, b, 0.05f + (i++) * 0.025f);
                        popped++;
                    }
                }
            }
            message("STAR POWER!");
            sfx_play(SFX_STAR);
            add_score(50, px, py);
        } else {
            memset(mark, 0, sizeof(mark));
            int n = flood(r, c, k, mark, qr, qc);
            if (n >= 3) {
                for (int i = 0; i < n; i++) {
                    float dx = cell_x(qr[i], qc[i]) - px, dy = (qr[i] - r) * ROW_H;
                    pop_cell(qr[i], qc[i], sqrtf(dx * dx + dy * dy) / 600.0f);
                }
                popped = n;
            }
        }
    }

    int fell = popped ? drop_free() : 0;
    if (popped) {
        s_combo++;
        if (s_combo > s_best_combo) {
            s_best_combo = s_combo;
        }
        int mult = s_combo > 5 ? 5 : s_combo;
        add_score((uint32_t)(popped * 10 * mult), px, py);
        if (k != K_BOMB) {
            snd_pops(popped);
        }
        s_miss = 0;
        s_cheer = 1.0f;
        if (s_combo >= 3) {
            char t[20];
            snprintf(t, sizeof(t), "COMBO X%d", mult);
            message(t);
            if (s_combo == 3 || s_combo % 4 == 0) {
                s_earn_rainbow = true;
            }
        }
    } else {
        snd_stick();
        s_combo = 0;
        s_miss++;
    }
    if (fell) {
        add_score((uint32_t)(20 * fell + 10 * fell * fell / 4), px, py);
        snd_drop(fell);
        if (fell >= 6) {
            s_earn_bomb = true;
            message("BIG DROP! BOMB");
        } else if (fell >= 3 && s_msg_t <= 0) {
            message("DROP!");
        }
    }

    if (!any_colour()) {
        // stones and stars that are left fall too
        for (int a = 0; a < MAX_ROWS; a++) {
            for (int b = 0; b < row_cols(a); b++) {
                if (s_grid[a][b] != EMPTY) {
                    add_fall(cell_x(a, b), cell_y(s_ceil, a), s_grid[a][b]);
                    s_grid[a][b] = EMPTY;
                }
            }
        }
        level_clear(now);
        return;
    }
    // the ceiling comes down after some shots with no pop
    int limit = LEVELS[s_level].drop;
    if (s_miss >= limit) {
        s_miss = 0;
        s_ceil_target += ROW_H;
        snd_rumble();
        s_shake = 0.8f;
    }
    if (lowest_y(s_ceil_target) > DANGER_Y) {
        game_over(now);
        return;
    }
    fix_ammo();
}

static void shoot(float dx, float dy)
{
    if (s_fly || s_ceil < s_ceil_target - 0.5f) {
        return;
    }
    s_fly = true;
    s_bx = LX;
    s_by = LY;
    s_bvx = dx;
    s_bvy = dy;
    s_shots++;
    snd_shoot();
}

static void swap_ammo(void)
{
    if (s_fly) {
        return;
    }
    int t = s_cur;
    s_cur = s_next;
    s_next = t;
    sfx_play(SFX_TICK);
}

// ---------------------------------------------------------------- states

static void save_progress(void)
{
    uint32_t a = 0, b = 0;
    for (int i = 0; i < N_LEVELS; i++) {
        uint32_t v = s_stars[i] & 3;
        if (i < 16) {
            a |= v << (2 * i);
        } else {
            b |= v << (2 * (i - 16));
        }
    }
    store_set("bub_st0", a);
    store_set("bub_st1", b);
}

static bool level_open(int lv)
{
    return lv == 0 || (lv < N_LEVELS && s_stars[lv - 1] > 0);
}

static void start_level(int lv, int64_t now)
{
    s_level = lv;
    build_level(lv);
    s_ceil = s_ceil_target = CEIL0 + LV_PRE(lv) * ROW_H;
    s_shots = 0;
    s_miss = 0;
    s_combo = 0;
    s_fly = false;
    s_aiming = false;
    s_swap_down = false;
    s_earn_bomb = s_earn_rainbow = false;
    s_level_start_score = s_score;
    s_theme = lv % 5;
    for (int i = 0; i < N_FX; i++) {
        s_fx[i].mode = FX_NONE;
    }
    s_cur = random_present();
    s_next = random_present();
    s_state = ST_PLAY;
    s_state_at = now;
    s_msg_t = 0;
    message(LEVEL_NAMES[lv]);
}

static void level_clear(int64_t now)
{
    int stars = s_shots <= s_par ? 3 : (s_shots <= s_par * 3 / 2 ? 2 : 1);
    s_new_star_t = 0;
    if (stars > s_stars[s_level]) {
        s_stars[s_level] = (uint8_t)stars;
        save_progress();
    }
    add_score((uint32_t)(stars * 100), 86, 300);
    if (s_score > s_best) {
        s_best = s_score;
        s_new_best = true;
        store_set("bub_best", s_best);
    }
    s_fly = false;
    s_state = ST_CLEAR;
    s_state_at = now;
    s_cheer = 2.0f;
    sfx_play(SFX_WIN);
#if BOARD_BAR_SCREEN
    for (int i = 0; i < 4; i++) {
        burst(frand(20, 150), frand(120, 300), 20, hsv((int)frand(0, 360), 200, 255), 50, 220);
    }
#else
    for (int i = 0; i < 4; i++) {
        burst(frand(FX + 12, FX + FW - 12), frand(40, 200), 20, hsv((int)frand(0, 360), 200, 255), 50, 220);
    }
#endif
}

static void game_over(int64_t now)
{
    s_fly = false;
    s_state = ST_OVER;
    s_state_at = now;
    if (s_score > s_best) {
        s_best = s_score;
        s_new_best = true;
        store_set("bub_best", s_best);
    }
    sfx_play(SFX_GAME_OVER);
    s_shake = 1.0f;
}

// ---------------------------------------------------------------- app

static void bub_init(void)
{
    make_sprites();
    s_best = store_get("bub_best", 0);
    uint32_t a = store_get("bub_st0", 0), b = store_get("bub_st1", 0);
    for (int i = 0; i < N_LEVELS; i++) {
        s_stars[i] = (uint8_t)((i < 16 ? a >> (2 * i) : b >> (2 * (i - 16))) & 3);
    }
    for (int i = 0; i < N_SHAPES; i++) {
        s_shapes[i] = (shape_t){frand(0, SCR_W), frand(0, SCR_H), frand(8, 24), frand(6, 18), frand(0, 360)};
    }
    s_state = ST_TITLE;
}

// The settings panel (sysui.h): THE TITLE (the level grid). In a level it is a hold of 1 s (PI_ACT2:
// the level is lost); on the CLEAR and the OH NO cards it is one tap (PI_ACT).
enum {
    BI_TITLE_RUN,
    BI_TITLE
};
static const pitem_t BUB_ITEMS[] = {
        {PI_ACT2, BI_TITLE_RUN, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT, BI_TITLE, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
};
static bool bub_item_shown(int id)
{
    if (s_state == ST_TITLE) {
        return false;
    }
    return (id == BI_TITLE_RUN) == (s_state == ST_PLAY);
}
static void go_title(void)
{
    s_state = ST_TITLE;
    s_fly = false;
    s_aiming = false;
    s_swap_down = false;
    s_swap_near = false;
    s_msg_t = 0;
    s_warn = 0;
    build_level(0);  // the title shows level 1 behind the menu
    s_ceil = s_ceil_target = CEIL0;
    s_theme = 0;
    for (int i = 0; i < N_FX; i++) {
        s_fx[i].mode = FX_NONE;
    }
}
static void bub_item_set(int id, int v)
{
    (void)id;
    (void)v;
    go_title();
    sfx_play(SFX_BACK);
}
static const pitems_t BUB_PANEL = {
        BUB_ITEMS, sizeof BUB_ITEMS / sizeof BUB_ITEMS[0], bub_item_shown, NULL, bub_item_set, NULL, NULL};

static void bub_enter(int64_t now)
{
    sysui_panel_items(&BUB_PANEL);
    s_last = now;
    s_state_at = now;
    s_aiming = false;
    s_swap_down = false;
    for (int i = 0; i < N_PART; i++) {
        s_part[i].life = 0;
    }
    if (s_state != ST_PLAY) {
        s_state = ST_TITLE;
        build_level(0);  // the title shows level 1 behind the menu
        s_ceil = s_ceil_target = CEIL0;
        for (int i = 0; i < N_FX; i++) {
            s_fx[i].mode = FX_NONE;
        }
    }
    s_new_best = false;
}

static void bub_leave(void)
{
}

// title: the NEW GAME button and the level grid
// (the thumb: cells of 42 x 48 px on the 3.49 = 5.6 x 6.4 mm, 44 x 44 px on the 320 frame = 4.9 mm on the
// AMOLED; the corner cells of the bottom row stay in the circle that the Watcher shows)
#if BOARD_BAR_SCREEN
#define NG_X      16
#define NG_W      140
#define NG_Y      240
#define NG_H      52
#define GRID_X    2
#define GRID_Y    318
#define GRID_COLS 4
#define CELL_W    42
#define CELL_H    48
#elif BOARD_UI_TABLET
#define NG_X      60
#define NG_W      240
#define NG_Y      110
#define NG_H      60
#define GRID_X    30
#define GRID_Y    230
#define GRID_COLS 5
#define CELL_W    60
#define CELL_H    60
#elif BOARD_ROUND
#define NG_X      (gfx_w / 2 - WU(100))
#define NG_W      WU(200)
#define NG_Y      WU(122)
#define NG_H      WU(56)
#define GRID_X    (gfx_w / 2 - 5 * CELL_W / 2)
#define GRID_Y    WU(206)
#define GRID_COLS 5
#define CELL_W    WU(60)
#define CELL_H    WU(50)
#else
#define NG_X      40
#define NG_W      160
#define NG_Y      70
#define NG_H      48
#define GRID_X    10
#define GRID_Y    132
#define GRID_COLS 5
#define CELL_W    44
#define CELL_H    44
#endif
#define GRID_ROWS (N_LEVELS / GRID_COLS)

static void title_tap(int x, int y, int64_t now)
{
    if (y >= NG_Y && y < NG_Y + NG_H && x >= NG_X && x < NG_X + NG_W) {
        s_score = 0;
        s_new_best = false;
        start_level(0, now);
        tune_play(TUNE_BUBBLE);
        return;
    }
    if (y >= GRID_Y && y < GRID_Y + GRID_ROWS * CELL_H && x >= GRID_X && x < GRID_X + GRID_COLS * CELL_W) {
        int lv = ((y - GRID_Y) / CELL_H) * GRID_COLS + (x - GRID_X) / CELL_W;
        if (lv < N_LEVELS && level_open(lv)) {
            s_score = 0;
            s_new_best = false;
            start_level(lv, now);
            tune_play(TUNE_BUBBLE);
        } else {
            sfx_play(SFX_BUMP);
        }
    }
}

// The SWAP box and its band (for the thumb): the box is at the bottom left (3.49) or the bottom of the panel
// (the 320 frame); a short touch in the band round it swaps too (a thumb aimed at SWAP must never shoot).
#if BOARD_BAR_SCREEN
#define SWAP_X0 0
#define SWAP_X1 64
#else
#define SWAP_X0 PANEL_X
#define SWAP_X1 SCR_W
#endif
#define SWAP_BAND   (BOARD_BAR_SCREEN ? 40 : 32)  // px round the box: 5.3 mm on the 3.49, 3.6-4.1 mm on the 320 frame
#define SWAP_MOVE   32   // px: a touch that moves more aims (a thumb rolls about 1 mm in a tap)
#define SWAP_TAP_MS 350  // a touch in the band that is this short swaps

// how far (px) a point is from the SWAP box (0 = in it)
static int swap_dist(int x, int y)
{
    int dx = x < SWAP_X0 ? SWAP_X0 - x : x >= SWAP_X1 ? x - SWAP_X1 + 1 : 0;
    int dy = y < SWAP_Y ? SWAP_Y - y : 0;
    return dx > dy ? dx : dy;
}

static void bub_input(const input_event_t *ev)
{
    int x = ev->x, y = ev->y;
    int64_t now = ev->t_ms;
    switch (s_state) {
    case ST_TITLE:
        if (ev->kind == IN_TAP) {
            title_tap(x, y, now);
        }
        break;
    case ST_CLEAR:
        if (ev->kind == IN_TAP && now - s_state_at > 900) {
            if (s_level + 1 < N_LEVELS) {
                start_level(s_level + 1, now);
                sfx_play(SFX_LEVEL_UP);
            } else {
                go_title();
            }
        }
        break;
    case ST_OVER:
        if (ev->kind == IN_TAP && now - s_state_at > 900) {
            s_score = s_level_start_score;
            start_level(s_level, now);  // play again
            tune_play(TUNE_BUBBLE);
        }
        break;
    case ST_PLAY:
#if BOARD_BAR_SCREEN
        if (ev->kind == IN_DOWN) {
            int d = swap_dist(x, y);
            s_down_x = x;
            s_down_y = y;
            s_down_t = now;
            s_swap_near = d > 0 && d <= SWAP_BAND;
            if (d == 0) {
                s_swap_down = true;
                s_aiming = false;
            } else {
                s_aiming = true;
                s_ax = (float)x;
                s_ay = (float)y;
            }
        } else if (ev->kind == IN_MOVE) {
            if (s_swap_near && (abs(x - s_down_x) > SWAP_MOVE || abs(y - s_down_y) > SWAP_MOVE)) {
                s_swap_near = false;
            }
            if (s_aiming) {
                s_ax = (float)x;
                s_ay = (float)y;
            }
        } else if (ev->kind == IN_UP) {
            if (s_swap_near && now - s_down_t <= SWAP_TAP_MS) {
                // a short touch next to the box: the thumb aimed at SWAP (no shot)
                swap_ammo();
                s_swap_near = false;
                s_aiming = false;
            } else if (s_swap_down) {
                if (swap_dist(x, y) <= 16) {
                    swap_ammo();
                }
                s_swap_down = false;
            } else if (s_aiming) {
                s_aiming = false;
                s_ax = (float)x;
                s_ay = (float)y;
                float dx, dy;
                if (aim_dir(s_ax, s_ay, &dx, &dy)) {
                    shoot(dx, dy);
                }
            }
        }
#else
        // A tap on the NEXT box swaps. A finger that moves aims, also on the panel:
        // the flat shots to the right need a finger at the right of the field.
        if (ev->kind == IN_DOWN) {
            int d = swap_dist(x, y);
            s_down_x = x;
            s_down_y = y;
            s_down_t = now;
            s_swap_down = d == 0;
            s_swap_near = d > 0 && d <= SWAP_BAND;
            s_aiming = !s_swap_down;
            s_ax = (float)x;
            s_ay = (float)y;
        } else if (ev->kind == IN_MOVE) {
            if ((s_swap_down || s_swap_near) && (abs(x - s_down_x) > SWAP_MOVE || abs(y - s_down_y) > SWAP_MOVE)) {
                s_swap_down = false;  // a drag from the box aims (the flat shots at the right)
                s_swap_near = false;
                s_aiming = true;
            }
            if (s_aiming) {
                s_ax = (float)x;
                s_ay = (float)y;
            }
        } else if (ev->kind == IN_UP) {
            if (s_swap_down || (s_swap_near && now - s_down_t <= SWAP_TAP_MS)) {
                swap_ammo();
                s_swap_down = false;
                s_swap_near = false;
                s_aiming = false;
            } else if (s_aiming) {
                s_aiming = false;
                s_ax = (float)x;
                s_ay = (float)y;
                float dx, dy;
                if (aim_dir(s_ax, s_ay, &dx, &dy)) {
                    shoot(dx, dy);
                }
            }
        }
#endif
        break;
    }
}

static void update_fx(float dt)
{
    for (int i = 0; i < N_FX; i++) {
        fx_t *f = &s_fx[i];
        if (f->mode == FX_NONE) {
            continue;
        }
        f->t += dt;
        if (f->mode == FX_POP) {
            if (f->t >= f->delay) {
                burst(f->x, f->y, 7, kind_colour(f->kind, 255), 40, 150);
                f->mode = FX_NONE;
            }
        } else {
            f->vy += 900 * dt;
            f->x += f->vx * dt;
            f->y += f->vy * dt;
            if (f->x < FX + R || f->x > FX + FW - R) {
                f->vx = -f->vx;
            }
            if (!f->bounced && f->y > SCR_H - R - 4) {
                f->bounced = true;
                f->y = SCR_H - R - 4;
                f->vy = -f->vy * 0.45f;
                burst(f->x, f->y + R, 3, kind_colour(f->kind, 200), 20, 80);
            }
            if (f->y > SCR_H + 30 || f->t > 2.5f) {
                f->mode = FX_NONE;
            }
        }
    }
    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        p->life -= dt * 1.6f;
        p->vy += 300 * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
    }
}

static void bub_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }

    for (int i = 0; i < N_SHAPES; i++) {
        shape_t *s = &s_shapes[i];
        s->y -= s->v * dt;
        s->x += fsin(now / 1500.0f + i) * 4 * dt;
        if (s->y < -30) {
            s->y = SCR_H + 30;
            s->x = frand(0, SCR_W);
        }
    }
    for (int r = 0; r < MAX_ROWS; r++) {
        for (int c = 0; c < NCOL; c++) {
            if (s_jig[r][c] > 0) {
                s_jig[r][c] -= dt * 9;
                if (s_jig[r][c] < 0) {
                    s_jig[r][c] = 0;
                }
            }
        }
    }
    update_fx(dt);
    s_wing += dt * 6;
    s_cheer -= dt;
    if (s_cheer < 0) {
        s_cheer = 0;
    }
    s_shake -= dt * 2.5f;
    if (s_shake < 0) {
        s_shake = 0;
    }
    if (s_msg_t > 0) {
        s_msg_t -= dt;
    }
    s_new_star_t += dt;

    if (s_state == ST_PLAY) {
        // the ceiling slides down
        if (s_ceil < s_ceil_target) {
            s_ceil += 80 * dt;
            if (s_ceil > s_ceil_target) {
                s_ceil = s_ceil_target;
            }
        }
        int limit = LEVELS[s_level].drop;
        s_warn = (s_miss == limit - 1) ? 1.0f : 0;
        float low = lowest_y(s_ceil);
        s_worry = clampf((low - (DANGER_Y - 4 * ROW_H)) / (4 * ROW_H), 0, 1);
        if (s_fly) {
            int bounces = 0;
            if (advance(&s_bx, &s_by, &s_bvx, &s_bvy, SPEED * dt, &bounces, NULL, NULL)) {
                s_fly = false;
                int r, c;
                if (find_snap(s_bx, s_by, &r, &c)) {
                    s_grid[r][c] = (int8_t)s_cur;
                    s_cur = s_next;
                    s_next = new_ammo();
                    resolve(r, c, now);
                } else {
                    game_over(now);
                }
            } else if (bounces) {
                tone(0, 18, 900, 700, W_TRI, 16, 0);
            }
        }
    }
    float sh = s_shake * 3 + (s_state == ST_PLAY ? s_warn * 1.0f : 0);
    s_ox = sh > 0.4f ? (int)frand(-sh, sh) : 0;
    s_oy = sh > 0.4f ? (int)frand(-sh * 0.6f, sh * 0.6f) : 0;
}

// ---------------------------------------------------------------- drawing

static const uint8_t THEMES[5][6] = {
        {44, 22, 96, 20, 110, 140}, {70, 20, 70, 220, 110, 70}, {12, 36, 80, 40, 170, 160},
        {30, 12, 56, 120, 50, 180}, {16, 50, 34, 110, 170, 90},
};

static void draw_background(void)
{
    const uint8_t *t = THEMES[s_theme];
    for (int y = 0; y < SCR_H; y += 16) {
        float k = (float)y / SCR_H;
        gfx_fill_rect(0, y, SCR_W, 16, mix(t[0], t[1], t[2], t[3] / 2, t[4] / 2, t[5] / 2, k));
    }
    for (int i = 0; i < N_SHAPES; i++) {
        const shape_t *s = &s_shapes[i];
        float k = s->y / SCR_H;
        gfx_fill_circle((int)s->x, (int)s->y, (int)s->r,
                        mix((uint8_t)(t[0] + 22), (uint8_t)(t[1] + 22), (uint8_t)(t[2] + 30), (uint8_t)(t[3] / 2 + 22),
                            (uint8_t)(t[4] / 2 + 22), (uint8_t)(t[5] / 2 + 26), k));
    }
}

static void draw_field_frame(void)
{
    // the walls glow a little
    gfx_fill_rect(FX - 3, HUD_H, 2, DANGER_Y - HUD_H + 10, rgb(120, 200, 255));
    gfx_fill_rect(FX + FW + 1, HUD_H, 2, DANGER_Y - HUD_H + 10, rgb(120, 200, 255));
    // above the ceiling: the pusher with stripes
    int cy = (int)s_ceil + s_oy;
    for (int y = HUD_H; y < cy - 6; y += 6) {
        gfx_fill_rect(FX - 1, y, FW + 2, 6, ((y / 6) & 1) ? rgb(48, 44, 70) : rgb(40, 36, 60));
    }
    gfx_fill_rect(FX - 1, cy - 6, FW + 2, 6, rgb(170, 180, 200));
    gfx_fill_rect(FX - 1, cy - 6, FW + 2, 2, rgb(230, 235, 245));
    for (int x = FX + 8; x < FX + FW; x += 26) {
        gfx_fill_rect(x, cy - 4, 2, 2, rgb(90, 90, 110));
    }
    // the danger line: dashes, red when bubbles are near
    uint16_t dc = s_worry > 0.3f ? rgb(255, 60, 60) : rgb(200, 90, 110);
    for (int x = FX; x < FX + FW; x += 10) {
        gfx_fill_rect(x, DANGER_Y, 6, 2, dc);
    }
}

static void draw_grid(int64_t now)
{
    int cy0 = (int)s_ceil + s_oy;
    // shadows first, so that they show only in the gaps and around the bubbles
    for (int r = 0; r < MAX_ROWS; r++) {
        int y = cy0 + R + (int)(r * ROW_H);
        if (y - R > SCR_H) {
            break;
        }
        for (int c = 0; c < row_cols(r); c++) {
            if (s_grid[r][c] == EMPTY) {
                continue;
            }
            shadow((int)cell_x(r, c) + s_ox + 2, y + 3);
        }
    }
    for (int r = 0; r < MAX_ROWS; r++) {
        int y = cy0 + R + (int)(r * ROW_H);
        if (y - R > SCR_H) {
            break;
        }
        for (int c = 0; c < row_cols(r); c++) {
            int k = s_grid[r][c];
            if (k == EMPTY) {
                continue;
            }
            int jx = 0, jy = 0;
            if (s_jig[r][c] > 0) {
                jx = (int)(fsin(now / 18.0f + c) * s_jig[r][c]);
                jy = (int)(fcos(now / 21.0f + r) * s_jig[r][c]);
            }
            int x = (int)cell_x(r, c) + s_ox + jx;
            blit(k, x, y + jy);
            if (k == K_STAR && ((now / 300 + r + c) % 4) == 0) {
                gfx_fill_rect(x + 4, y - 6, 2, 2, rgb(255, 255, 255));
            }
        }
    }
}

static void draw_aim(int64_t now)
{
    if (!s_aiming || s_fly || s_state != ST_PLAY) {
        return;
    }
    float dx, dy;
    if (!aim_dir(s_ax, s_ay, &dx, &dy)) {
        return;
    }
    static pt_t path[N_PATH];
    int np = 0, r = 0, c = 0;
    bool ok = trace(dx, dy, path, &np, &r, &c);
    uint16_t col = kind_colour(is_colour(s_cur) ? s_cur : K_STAR, 255);
    int phase = (int)(now / 60) % 3;
    for (int i = 0; i < np; i++) {
        int sz = (i % 3 == phase) ? 3 : 2;
        gfx_fill_rect((int)path[i].x - sz / 2 + s_ox, (int)path[i].y - sz / 2 + s_oy, sz, sz,
                      i % 3 == phase ? rgb(255, 255, 255) : col);
    }
    if (ok) {
        int gx = (int)cell_x(r, c) + s_ox, gy = (int)cell_y(s_ceil, r) + s_oy;
        gfx_ring(gx, gy, R, R - 2, rgb(255, 255, 255));
        gfx_ring(gx, gy, R - 3, R - 4, col);
    }
}

static void draw_fx(void)
{
    for (int i = 0; i < N_FX; i++) {
        const fx_t *f = &s_fx[i];
        if (f->mode == FX_NONE) {
            continue;
        }
        if (f->mode == FX_POP) {
            // the bubble stays a moment, then a white ring as it pops
            blit(f->kind, (int)f->x + s_ox, (int)f->y + s_oy);
        } else {
            blit(f->kind, (int)f->x, (int)f->y);
        }
    }
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        gfx_fill_rect((int)p->x, (int)p->y, p->size, p->size, p->c);
    }
}

// the little dragon at the launcher: it looks at the aim, cheers and worries
static void draw_dragon(int64_t now)
{
    int x = DRAGON_X, y = DRAGON_Y + (int)(fsin(now / 400.0f) * 2);
    if (s_cheer > 0) {
        y -= (int)(fabsf(fsin(s_cheer * 9)) * 7);
    }
    uint16_t body = rgb(150, 80, 220), belly = rgb(220, 180, 255), dark = rgb(90, 40, 140);
    // wings: flap when it cheers
    float fl = s_cheer > 0 ? fsin(s_wing * 4) * 6 : fsin(s_wing * 0.6f) * 2;
    pt_t wl[3] = {{(float)x - 8, (float)y - 6}, {(float)x - 24, (float)y - 18 - fl}, {(float)x - 14, (float)y + 2}};
    pt_t wr[3] = {{(float)x + 8, (float)y - 6}, {(float)x + 24, (float)y - 18 - fl}, {(float)x + 14, (float)y + 2}};
    fill_poly(wl, 3, dark);
    fill_poly(wr, 3, dark);
    gfx_fill_circle(x, y, 13, body);
    gfx_fill_ellipse(x, y + 5, 8, 6, belly);
    gfx_fill_rect(x - 9, y - 16, 3, 5, rgb(255, 220, 120));  // horns
    gfx_fill_rect(x + 6, y - 16, 3, 5, rgb(255, 220, 120));
    // eyes look toward the aim point (or the flying bubble)
    float tx = s_aiming ? s_ax : (s_fly ? s_bx : LX), ty = s_aiming ? s_ay : (s_fly ? s_by : LOOK_Y);
    float dx = tx - x, dy = ty - (y - 4);
    float dl = sqrtf(dx * dx + dy * dy);
    if (dl < 1) {
        dl = 1;
    }
    int px = (int)(dx / dl * 2), py = (int)(dy / dl * 2);
    for (int e = -1; e <= 1; e += 2) {
        gfx_fill_circle(x + e * 5, y - 4, 4, rgb(255, 255, 255));
        gfx_fill_circle(x + e * 5 + px, y - 4 + py, 2, rgb(20, 10, 40));
    }
    // the mouth: a smile, an O when bubbles are near the line, a frown at the end
    if (s_state == ST_OVER) {
        gfx_fill_rect(x - 4, y + 6, 8, 2, dark);
        gfx_fill_rect(x - 5, y + 7, 2, 2, dark);
        gfx_fill_rect(x + 3, y + 7, 2, 2, dark);
    } else if (s_worry > 0.5f) {
        gfx_ring(x, y + 6, 3, 1, dark);
    } else {
        gfx_fill_rect(x - 4, y + 6, 8, 2, dark);
        gfx_fill_rect(x - 5, y + 4, 2, 2, dark);
        gfx_fill_rect(x + 3, y + 4, 2, 2, dark);
    }
}

#if BOARD_BAR_SCREEN
static void draw_launcher(int64_t now)
{
    // the platform
    gfx_fill_rect(0, DANGER_Y + 8, SCR_W, SCR_H - DANGER_Y - 8, rgb(24, 20, 44));
    gfx_fill_rect(0, DANGER_Y + 8, SCR_W, 2, rgb(80, 70, 130));
    // the barrel turns to the aim
    float dx = 0, dy = -1;
    if (s_aiming) {
        aim_dir(s_ax, s_ay, &dx, &dy);
    }
    for (int i = 0; i < 5; i++) {
        float d = 14 + i * 5;
        gfx_fill_circle(LX + (int)(dx * d), LY + (int)(dy * d), 4 - i / 2, rgb(200, 205, 225));
    }
    gfx_fill_circle(LX, LY + 14, 22, rgb(70, 74, 100));
    gfx_fill_circle(LX, LY + 14, 18, rgb(50, 52, 76));
    gfx_ring(LX, LY, R + 3, R + 1, rgb(255, 255, 255));
    if (!s_fly) {
        blit(s_cur, LX, LY);
    }
    if (s_cur == K_BOMB && !s_fly && ((now / 90) & 1)) {
        gfx_fill_rect(LX + 2, LY - R - 4, 3, 3, rgb(255, 220, 80));
    }
    // the next bubble
    gfx_text(NX - 23, NY - 32, "NEXT", 2, rgb(190, 190, 230));
    gfx_ring(NX, NY, R + 3, R + 1, s_swap_down ? rgb(255, 230, 80) : rgb(120, 120, 170));
    blit(s_next, NX, NY);
    draw_dragon(now);
}

static void draw_hud(void)
{
    gfx_fill_rect(0, 0, SCR_W, HUD_H, rgb(16, 12, 34));
    gfx_fill_rect(0, HUD_H - 2, SCR_W, 2, rgb(90, 70, 160));
    char t[24];
    snprintf(t, sizeof(t), "LV%d", s_level + 1);
    gfx_text(4, 5, t, 2, rgb(255, 220, 120));
    snprintf(t, sizeof(t), "%lu", (unsigned long)s_score);
    if (s_score < 100000) {
        gfx_text_center(4, t, 2, rgb(255, 255, 255));
    } else {
        gfx_text_center(8, t, 1, rgb(255, 255, 255));
    }
    // shots before the ceiling comes down
    int limit = LEVELS[s_level].drop, left = limit - s_miss;
    int n = limit > 12 ? 12 : limit;
    for (int i = 0; i < n; i++) {
        bool on = i < left;
        uint16_t c = on ? (left <= 1 ? rgb(255, 70, 70) : rgb(120, 220, 255)) : rgb(50, 50, 80);
        gfx_fill_rect(SCR_W - 4 - (n - i) * 4, 9, 3, 6, c);
    }
}

static void draw_message(void)
{
    if (s_msg_t <= 0) {
        return;
    }
    int y = 250 - (int)((1.4f - s_msg_t) * 20);
    uint16_t c = s_msg_t > 0.3f ? rgb(255, 240, 140) : rgb(160, 150, 100);
    gfx_text_center(y + 2, s_msg, 2, rgb(0, 0, 0));
    gfx_text_center(y, s_msg, 2, c);
}

static void draw_title(int64_t now)
{
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
    // the name: each letter in its own bubble
    const char *name = "BUBBLE";
    for (int i = 0; i < 6; i++) {
        int x = 22 + i * 26, y = 70 + (int)(fsin(now / 260.0f + i * 0.9f) * 5);
        blit(i % N_COLORS, x, y);
        blit(i % N_COLORS, x, y + 1);
        char ch[2] = {name[i], 0};
        gfx_text(x - 5 + 1, y - 6 + 1, ch, 2, rgb(0, 0, 0));
        gfx_text(x - 5, y - 6, ch, 2, rgb(255, 255, 255));
    }
    gfx_text_center(108, "SHOOTER", 2, rgb(255, 230, 150));
    char t[32];
    snprintf(t, sizeof(t), "BEST %lu", (unsigned long)s_best);
    // (the size-2 font, not size 1; at most 14 letters in a line of the 172 px frame)
    gfx_text_center(136, t, 2, rgb(200, 210, 255));
    gfx_text_center(164, "TOUCH TO AIM", 2, rgb(230, 230, 255));
    gfx_text_center(182, "LET GO: SHOOT", 2, rgb(230, 230, 255));
    gfx_text_center(208, "TAP NEXT: SWAP", 2, rgb(170, 180, 220));

    // NEW GAME
    int pulse = (int)(fabsf(fsin(now / 400.0f)) * 30);
    gfx_fill_rect(NG_X, NG_Y, NG_W, NG_H, rgb((uint8_t)(220 + pulse / 2), 70, (uint8_t)(120 + pulse)));
    gfx_fill_rect(NG_X, NG_Y, NG_W, 6, rgb(255, 150, 190));
    gfx_frame_rect(NG_X, NG_Y, NG_W, NG_H, 2, rgb(255, 255, 255));
    gfx_text_center(NG_Y + 20, "NEW GAME", 2, rgb(255, 255, 255));

    // the levels
    gfx_text_center(GRID_Y - 18, "LEVELS", 2, rgb(255, 230, 150));
    for (int lv = 0; lv < N_LEVELS; lv++) {
        int x = GRID_X + (lv % GRID_COLS) * CELL_W, y = GRID_Y + (lv / GRID_COLS) * CELL_H;
        bool open = level_open(lv);
        gfx_fill_rect(x + 2, y + 2, CELL_W - 4, CELL_H - 4, open ? rgb(40, 50, 100) : rgb(26, 26, 44));
        gfx_frame_rect(x + 2, y + 2, CELL_W - 4, CELL_H - 4, 1, open ? rgb(120, 160, 255) : rgb(60, 60, 80));
        snprintf(t, sizeof(t), "%d", lv + 1);
        gfx_text_center_in(x, CELL_W, y + 10, t, 2, open ? rgb(255, 255, 255) : rgb(90, 90, 110));
        for (int s = 0; s < 3; s++) {
            uint16_t c = s < s_stars[lv] ? rgb(255, 220, 60) : rgb(60, 60, 80);
            gfx_fill_rect(x + (CELL_W - 21) / 2 + s * 8, y + 33, 5, 5, c);
        }
    }
    gfx_text_center(GRID_Y + GRID_ROWS * CELL_H + 8, "CLEAR A LEVEL", 2, rgb(170, 180, 220));
    gfx_text_center(GRID_Y + GRID_ROWS * CELL_H + 26, "TO OPEN NEXT", 2, rgb(170, 180, 220));
}
#else
// a big shiny bubble for a letter of the title
static void title_bubble(int cx, int cy, int r, int kind)
{
    gfx_fill_circle(cx, cy, r, kind_colour(kind, 150));
    gfx_fill_circle(cx - 1, cy - 1, r - 2, kind_colour(kind, 255));
    gfx_fill_circle(cx - r / 2, cy - r / 2, r / 4 + 1, rgb(255, 255, 255));
}

// CoreS3: the platform and the launcher below the field (the panel has the next bubble)
static void draw_launcher(int64_t now)
{
    gfx_fill_rect(0, DANGER_Y + 8, PLAT_W, SCR_H - DANGER_Y - 8, rgb(24, 20, 44));
    gfx_fill_rect(0, DANGER_Y + 8, PLAT_W, 2, rgb(80, 70, 130));
    // the barrel turns to the aim
    float dx = 0, dy = -1;
    if (s_aiming) {
        aim_dir(s_ax, s_ay, &dx, &dy);
    }
    for (int i = 0; i < 5; i++) {
        float d = 12 + i * 4;
        gfx_fill_circle(LX + (int)(dx * d), LY + (int)(dy * d), 3 - i / 3, rgb(200, 205, 225));
    }
    gfx_fill_circle(LX, LY + 12, 18, rgb(70, 74, 100));
    gfx_fill_circle(LX, LY + 12, 14, rgb(50, 52, 76));
    gfx_ring(LX, LY, R + 3, R + 1, rgb(255, 255, 255));
    if (!s_fly) {
        blit(s_cur, LX, LY);
    }
    if (s_cur == K_BOMB && !s_fly && ((now / 90) & 1)) {
        gfx_fill_rect(LX + 2, LY - R - 4, 3, 3, rgb(255, 220, 80));
    }
}

#if BOARD_ROUND
// the round frame: the left side part of the circle (the level, the score, the stars, the shots, the ceiling) and
// the right side part (the dragon, the NEXT box: a tap on it swaps)
static void draw_side(int64_t now)
{
    const int lx = WU(28), lw = FX - 4 - lx;  // the left part, in the circle from y 110 to 350
    char t[24];
    snprintf(t, sizeof(t), "LV %d", s_level + 1);
    gfx_text_center_in(lx, lw, WU(108), t, 2, rgb(255, 220, 120));
    ui_text_c(ui_text_w(&KF_NAME, LEVEL_NAMES[s_level]) <= lw ? &KF_NAME : &KF_LABEL, lx + lw / 2, WU(150),
              LEVEL_NAMES[s_level], rgb(200, 190, 255));
    gfx_text_center_in(lx, lw, WU(166), "SCORE", 1, rgb(150, 150, 200));
    snprintf(t, sizeof(t), "%lu", (unsigned long)s_score);
    gfx_text_center_in(lx, lw, WU(186), t, s_score < 100000 ? 2 : 1, rgb(255, 255, 255));
    int got = s_shots <= s_par ? 3 : (s_shots <= s_par * 3 / 2 ? 2 : 1);
    for (int i = 0; i < 3; i++) {
        draw_star((float)(lx + lw / 2 - 26 + i * 26), WU(230), 10, i < got ? rgb(255, 220, 60) : rgb(70, 70, 90));
    }
    snprintf(t, sizeof(t), "SHOTS %d/%d", s_shots, s_par);
    gfx_text_center_in(lx, lw, WU(250), t, 1, rgb(200, 210, 255));
    gfx_text_center_in(lx, lw, WU(280), "CEILING", 1, s_warn > 0 ? rgb(255, 120, 120) : rgb(150, 150, 200));
    int limit = LEVELS[s_level].drop, left = limit - s_miss;
    int n = limit > 12 ? 12 : limit;
    int px = lx + (lw - n * 8) / 2;
    for (int i = 0; i < n; i++) {
        bool on = i < left;
        uint16_t c = on ? (left <= 1 ? rgb(255, 70, 70) : rgb(120, 220, 255)) : rgb(50, 50, 80);
        gfx_fill_rect(px + i * 8, WU(310), 6, 10, c);
    }
    draw_dragon(now);
    // the NEXT box: a tap on it swaps the next bubble with the bubble in the launcher
    int bx = PANEL_X + 2, by = SWAP_Y, bw = WU(80), bh = WU(96);
    gfx_fill_rect(bx, by, bw, bh, s_swap_down ? rgb(70, 60, 120) : rgb(36, 30, 70));
    gfx_frame_rect(bx, by, bw, bh, 2, s_swap_down ? rgb(255, 230, 80) : rgb(120, 120, 170));
    gfx_text_center_in(bx, bw, by + 4, "NEXT", 1, rgb(190, 190, 230));
    gfx_ring(NX, NY, R + 5, R + 3, rgb(150, 150, 200));
    blit(s_next, NX, NY);
    gfx_text_center_in(bx, bw, by + bh - 20, "SWAP", 1, rgb(170, 180, 220));
}

#else
// CoreS3: the panel at the right: the level, the score, the stars that the shots give
// now, the shots before the ceiling comes down, the dragon, and the next bubble
static void draw_side(int64_t now)
{
    const int x = PANEL_X, w = SCR_W - PANEL_X;
    gfx_darken_rect(x, 0, w, SCR_H, 1);
    gfx_fill_rect(x - 2, 0, 2, SCR_H, rgb(90, 70, 160));
    char t[24];
    snprintf(t, sizeof(t), "LV %d", s_level + 1);
    gfx_text_center_in(x, w, 6, t, 2, rgb(255, 220, 120));
    gfx_text_center_in(x, w, 24, LEVEL_NAMES[s_level], 1, rgb(200, 190, 255));
    gfx_text_center_in(x, w, 40, "SCORE", 1, rgb(150, 150, 200));
    snprintf(t, sizeof(t), "%lu", (unsigned long)s_score);
    gfx_text_center_in(x, w, 50, t, s_score < 1000000 ? 2 : 1, rgb(255, 255, 255));
    int got = s_shots <= s_par ? 3 : (s_shots <= s_par * 3 / 2 ? 2 : 1);
    for (int i = 0; i < 3; i++) {
        draw_star((float)(x + w / 2 - 22 + i * 22), 80, 8, i < got ? rgb(255, 220, 60) : rgb(70, 70, 90));
    }
    snprintf(t, sizeof(t), "SHOTS %d/%d", s_shots, s_par);
    gfx_text_center_in(x, w, 94, t, 1, rgb(200, 210, 255));
    gfx_text_center_in(x, w, 112, "CEILING", 1, s_warn > 0 ? rgb(255, 120, 120) : rgb(150, 150, 200));
    int limit = LEVELS[s_level].drop, left = limit - s_miss;
    int n = limit > 12 ? 12 : limit;
    int px = x + (w - n * 7) / 2;
    for (int i = 0; i < n; i++) {
        bool on = i < left;
        uint16_t c = on ? (left <= 1 ? rgb(255, 70, 70) : rgb(120, 220, 255)) : rgb(50, 50, 80);
        gfx_fill_rect(px + i * 7, 124, 5, 8, c);
    }
    draw_dragon(now);
    // the next bubble: a tap on this box swaps it with the bubble in the launcher
    int bx = x + 6, by = SWAP_Y, bw = w - 12, bh = SCR_H - SWAP_Y - 6;
    gfx_fill_rect(bx, by, bw, bh, s_swap_down ? rgb(70, 60, 120) : rgb(36, 30, 70));
    gfx_frame_rect(bx, by, bw, bh, 2, s_swap_down ? rgb(255, 230, 80) : rgb(120, 120, 170));
    gfx_text_center_in(x, w, by + 8, "NEXT", 1, rgb(190, 190, 230));
    gfx_ring(NX, NY, R + 5, R + 3, rgb(150, 150, 200));
    blit(s_next, NX, NY);
    gfx_text_center_in(x, w, by + NXT_T1, "TAP TO", 1, rgb(170, 180, 220));
    gfx_text_center_in(x, w, by + NXT_T2, "SWAP", 1, rgb(170, 180, 220));
}

#endif

// CoreS3: the message in the middle of the field (small letters if it is too wide)
static void draw_message(void)
{
    if (s_msg_t <= 0) {
        return;
    }
    int y = MSG_Y - (int)((1.4f - s_msg_t) * 20);
    uint16_t c = s_msg_t > 0.3f ? rgb(255, 240, 140) : rgb(160, 150, 100);
    int sc = gfx_text_width(s_msg, 2) <= FW + 8 ? 2 : 1;
    gfx_text_center_in(FX, FW, y + 2, s_msg, sc, rgb(0, 0, 0));
    gfx_text_center_in(FX, FW, y, s_msg, sc, c);
}

#if BOARD_ROUND
// the round title: the name in the top cap, NEW GAME, the level grid in the wide middle
static void draw_title(int64_t now)
{
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
    const char *name = "BUBBLE";
    for (int i = 0; i < 6; i++) {
        int x = gfx_w / 2 - WU(110) + i * WU(44), y = WU(50) + (int)(fsin(now / 260.0f + i * 0.9f) * 3);
        title_bubble(x, y, WU(20), i % N_COLORS);
        char ch[2] = {name[i], 0};
        gfx_text(x - 7 + 1, y - 9 + 1, ch, 2, rgb(0, 0, 0));
        gfx_text(x - 7, y - 9, ch, 2, rgb(255, 255, 255));
    }
    char t[32];
    snprintf(t, sizeof(t), "SHOOTER  BEST %lu", (unsigned long)s_best);
    gfx_text_center(WU(88), t, 1, rgb(255, 230, 150));
    int pulse = (int)(fabsf(fsin(now / 400.0f)) * 30);
    gfx_fill_rect(NG_X, NG_Y, NG_W, NG_H, rgb((uint8_t)(220 + pulse / 2), 70, (uint8_t)(120 + pulse)));
    gfx_fill_rect(NG_X, NG_Y, NG_W, 6, rgb(255, 150, 190));
    gfx_frame_rect(NG_X, NG_Y, NG_W, NG_H, 2, rgb(255, 255, 255));
    gfx_text_center(NG_Y + 12, "NEW GAME", 2, rgb(255, 255, 255));
    gfx_text_center(GRID_Y - 22, "LEVELS", 1, rgb(255, 230, 150));
    for (int lv = 0; lv < N_LEVELS; lv++) {
        int x = GRID_X + (lv % GRID_COLS) * CELL_W, y = GRID_Y + (lv / GRID_COLS) * CELL_H;
        bool open = level_open(lv);
        gfx_fill_rect(x + 2, y + 2, CELL_W - 4, CELL_H - 4, open ? rgb(40, 50, 100) : rgb(26, 26, 44));
        gfx_frame_rect(x + 2, y + 2, CELL_W - 4, CELL_H - 4, 1, open ? rgb(120, 160, 255) : rgb(60, 60, 80));
        snprintf(t, sizeof(t), "%d", lv + 1);
        gfx_text_center_in(x, CELL_W, y + 8, t, 2, open ? rgb(255, 255, 255) : rgb(90, 90, 110));
        for (int s = 0; s < 3; s++) {
            uint16_t c = s < s_stars[lv] ? rgb(255, 220, 60) : rgb(60, 60, 80);
            gfx_fill_rect(x + (CELL_W - 27) / 2 + s * 10, y + CELL_H - 13, 7, 6, c);
        }
    }
    gfx_text_center(GRID_Y + GRID_ROWS * CELL_H + 4, "AIM, LET GO: SHOOT", 1, rgb(230, 230, 255));
}
#else
static void draw_title(int64_t now)
{
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
    const char *name = "BUBBLE";
    for (int i = 0; i < 6; i++) {
        int x = TOX + 40 + i * 32, y = 22 + (int)(fsin(now / 260.0f + i * 0.9f) * 3);
        title_bubble(x, y, 14, i % N_COLORS);
        char ch[2] = {name[i], 0};
        gfx_text(x - 5 + 1, y - 7 + 1, ch, 2, rgb(0, 0, 0));
        gfx_text(x - 5, y - 7, ch, 2, rgb(255, 255, 255));
    }
    gfx_text_center(44, "SHOOTER", 2, rgb(255, 230, 150));
    char t[32];
    snprintf(t, sizeof(t), "BEST %lu", (unsigned long)s_best);
    gfx_text_center(62, t, 1, rgb(200, 210, 255));

    // NEW GAME
    int pulse = (int)(fabsf(fsin(now / 400.0f)) * 30);
    gfx_fill_rect(NG_X, NG_Y, NG_W, NG_H, rgb((uint8_t)(220 + pulse / 2), 70, (uint8_t)(120 + pulse)));
    gfx_fill_rect(NG_X, NG_Y, NG_W, 6, rgb(255, 150, 190));
    gfx_frame_rect(NG_X, NG_Y, NG_W, NG_H, 2, rgb(255, 255, 255));
    gfx_text_center(NG_Y + 12, "NEW GAME", 2, rgb(255, 255, 255));
    gfx_text_center(NG_Y + 33, "FROM LEVEL 1", 1, rgb(255, 220, 230));

    // the levels: 4 rows of 5
    gfx_text_center(GRID_Y - 12, "LEVELS", 1, rgb(255, 230, 150));
    for (int lv = 0; lv < N_LEVELS; lv++) {
        int x = GRID_X + (lv % GRID_COLS) * CELL_W, y = GRID_Y + (lv / GRID_COLS) * CELL_H;
        bool open = level_open(lv);
        gfx_fill_rect(x + 2, y + 2, CELL_W - 4, CELL_H - 4, open ? rgb(40, 50, 100) : rgb(26, 26, 44));
        gfx_frame_rect(x + 2, y + 2, CELL_W - 4, CELL_H - 4, 1, open ? rgb(120, 160, 255) : rgb(60, 60, 80));
        snprintf(t, sizeof(t), "%d", lv + 1);
        gfx_text_center_in(x, CELL_W, y + 8, t, 2, open ? rgb(255, 255, 255) : rgb(90, 90, 110));
        for (int s = 0; s < 3; s++) {
            uint16_t c = s < s_stars[lv] ? rgb(255, 220, 60) : rgb(60, 60, 80);
            gfx_fill_rect(x + (CELL_W - 21) / 2 + s * 8, y + 30, 5, 5, c);
        }
    }
    gfx_text_center(GRID_Y + GRID_ROWS * CELL_H + 5, "TOUCH TO AIM, LET GO TO SHOOT", 1, rgb(230, 230, 255));
}
#endif
#endif

static void draw_panel(int y, int h)
{
#if BOARD_ROUND
    const int x = gfx_w / 2 - WU(170), w = WU(340);  // (in the middle of the circle)
#else
    const int x = 10, w = SCR_W - 20;
#endif
    gfx_fill_rect(x, y, w, h, rgb(20, 16, 44));
    gfx_frame_rect(x, y, w, h, 2, rgb(200, 180, 255));
}

static void draw_clear(int64_t now)
{
    const int y0 = CLEAR_Y;
    draw_panel(y0, PY(210));
    char t[32];
    snprintf(t, sizeof(t), "LEVEL %d", s_level + 1);
    gfx_text_center(y0 + PY(8), t, 2, rgb(255, 255, 255));
    gfx_text_center(y0 + PY(26), LEVEL_NAMES[s_level], BOARD_BAR_SCREEN ? 2 : 1, rgb(200, 190, 255));
    gfx_text_center(y0 + PY(44), "CLEAR!", 3, hsv((int)(now / 6) % 360, 180, 255));
    int stars = s_stars[s_level];
    int got = s_shots <= s_par ? 3 : (s_shots <= s_par * 3 / 2 ? 2 : 1);
    for (int s = 0; s < 3; s++) {
        bool on = s < got && s_new_star_t > 0.3f + s * 0.3f;
        float pop = on ? clampf((s_new_star_t - 0.3f - s * 0.3f) * 6, 0, 1) : 1;
        draw_star(SCR_W / 2 - 40 + s * 40, y0 + PY(90), (on ? 14 : 12) * (0.6f + 0.4f * pop),
                  on ? rgb(255, 220, 60) : rgb(70, 70, 90));
    }
    (void)stars;
#if BOARD_BAR_SCREEN
    // (the size-2 font on the 172 px frame)
    snprintf(t, sizeof(t), "SHOTS %d/%d", s_shots, s_par);
    gfx_text_center(y0 + PY(114), t, 2, rgb(200, 210, 255));
    snprintf(t, sizeof(t), "SCORE %lu", (unsigned long)s_score);
    gfx_text_center(y0 + PY(134), t, 2, rgb(255, 255, 255));
    if (s_new_best) {
        gfx_text_center(y0 + PY(156), "NEW BEST!", 2, rgb(255, 220, 80));
    }
    if (now - s_state_at > 900 && ((now / 400) & 1)) {
        gfx_text_center(y0 + PY(182), s_level + 1 < N_LEVELS ? "TAP FOR NEXT" : "ALL 20 DONE!", 2, rgb(230, 230, 255));
    }
#else
    snprintf(t, sizeof(t), "SHOTS %d  (PAR %d)", s_shots, s_par);
    gfx_text_center(y0 + PY(118), t, 1, rgb(200, 210, 255));
    snprintf(t, sizeof(t), "SCORE %lu", (unsigned long)s_score);
    gfx_text_center(y0 + PY(134), t, 2, rgb(255, 255, 255));
    if (s_new_best) {
        gfx_text_center(y0 + PY(156), "NEW BEST!", 2, rgb(255, 220, 80));
    }
    if (now - s_state_at > 900 && ((now / 400) & 1)) {
        gfx_text_center(y0 + PY(182), s_level + 1 < N_LEVELS ? "TAP: NEXT LEVEL" : "YOU BEAT ALL 20!", 2,
                        rgb(230, 230, 255));
    }
#endif
}

static void draw_over(int64_t now)
{
    const int y0 = OVER_Y;
    draw_panel(y0, PY(150));
    gfx_text_center(y0 + PY(16), "OH NO!", 3, rgb(255, 100, 110));
    gfx_text_center(y0 + PY(46), "THE BUBBLES", 2, rgb(230, 230, 255));
    gfx_text_center(y0 + PY(64), "CAME TOO LOW", 2, rgb(230, 230, 255));
    char t[32];
    snprintf(t, sizeof(t), "SCORE %lu", (unsigned long)s_score);
    gfx_text_center(y0 + PY(86), t, 2, rgb(255, 255, 255));
    if (s_new_best) {
        gfx_text_center(y0 + PY(106), "NEW BEST!", 2, rgb(255, 220, 80));
    }
    if (now - s_state_at > 900 && ((now / 400) & 1)) {
        gfx_text_center(y0 + PY(128), "TAP: TRY AGAIN", 2, rgb(230, 230, 255));
    }
}

static void bub_render(int64_t now)
{
    draw_background();
    draw_field_frame();
    draw_grid(now);
    draw_aim(now);
    if (s_fly) {
        blit(s_cur, (int)s_bx + s_ox, (int)s_by + s_oy);
    }
    draw_fx();
    // (the title has no launcher and no HUD: the title text would be on top of them)
    if (s_state != ST_TITLE) {
        draw_launcher(now);
    }
#if BOARD_BAR_SCREEN
    if (s_state != ST_TITLE) {
        draw_hud();
    }
#else
    if (s_state != ST_TITLE) {
        draw_side(now);  // (the title has no panel text under the level grid)
    }
#endif
    switch (s_state) {
    case ST_TITLE:
        draw_title(now);
        break;
    case ST_CLEAR:
        draw_clear(now);
        break;
    case ST_OVER:
        draw_over(now);
        break;
    default:
        draw_message();
#if BOARD_BAR_SCREEN
        if (s_warn > 0 && ((now / 250) & 1)) {
            gfx_text_center(DANGER_Y - 20, "CEILING DROPS!", 2, rgb(255, 120, 120));
        }
#else
        if (s_warn > 0 && ((now / 250) & 1)) {
            gfx_text_center_in(FX, FW, DANGER_Y - 14, "THE CEILING COMES!", 1, rgb(255, 120, 120));
        }
#endif
        break;
    }
}

// ---------------------------------------------------------------- icon

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
// (the size D of this file is also a name in tfdraw.h)
#pragma push_macro("D")
#undef D
#include "tfdraw/tfdraw.h"
#pragma pop_macro("D")

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void bbi_row(int y, const float *l, const float *r, uint16_t c, int al)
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
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void bbi_cvx(const float *p, int n, uint16_t c, int al)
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
        bbi_row(y, l, r, c, al);
    }
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void bbi_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    bbi_cvx(p, 4, c, al);
}

// one glossy bubble of the icon (c: its colour as r, g, b; a: the alpha; sc: its scale)
static void bub_icon_ball(float cx, float cy, float r, const uint8_t *c, int a)
{
    tfd_disc(cx, cy, r, tfd_rgb(c[0] / 2, c[1] / 2, c[2] / 2), a);
    tfd_disc(cx - r * 0.08f, cy - r * 0.1f, r * 0.86f, tfd_rgb(c[0], c[1], c[2]), a);
    tfd_disc(cx - r * 0.32f, cy - r * 0.36f, r * 0.3f, rgb(255, 255, 255), a * 220 / 256);
}
// the place of the shot bubble at f (0..1): from the shooter up to the left wall, then up and right to its place
static void bub_icon_path(float f, float x, float y, float u, float *bx, float *by)
{
    if (f < 0.5f) {
        float k = f / 0.5f;
        *bx = x + (50 - 40 * k) * u;
        *by = y + (86 - 24 * k) * u;
    } else {
        float k = (f - 0.5f) / 0.5f;
        *bx = x + (10 + 40 * k) * u;
        *by = y + (62 - 18.8f * k) * u;
    }
}
// THE ICON: the shooter aims along a dotted line that bounces on the left wall; the yellow bubble flies, joins two
// yellow bubbles, and the three pop; they come back and a new bubble waits. A loop of 2 s.
static void bub_icon(int x, int y, int s)
{
    static const uint8_t COL[5][3] = {{240, 60, 70}, {255, 206, 40}, {50, 140, 250}, {70, 200, 90}, {170, 80, 230}};
    // the bubbles at the top (the column, the row, the colour); the two yellow ones are next to the place of the shot
    static const int8_t B[9][3] = {{0, 0, 0}, {1, 0, 2}, {2, 0, 3}, {3, 0, 4}, {4, 0, 0},
                                   {0, 1, 3}, {1, 1, 1}, {2, 1, 1}, {3, 1, 2}};
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f), r = 8.6f * u;
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(46, 30, 96), rgb(20, 70, 110));
    tfd_rect(x, y, (int)(3 * u), s, rgb(120, 100, 200), 256);
    tfd_rect(x + s - (int)(3 * u), y, (int)(3 * u), s, rgb(120, 100, 200), 256);
    // the shot: at f = 1 it is in its place (row 2, under the two yellow bubbles)
    float f = p < 0.25f ? 0 : p < 0.75f ? (p - 0.25f) / 0.5f : 1;
    bool popped = p >= 0.75f;
    float pop = popped ? (p - 0.75f) / 0.4f : 0, back = p > 1.5f ? (p - 1.5f) / 0.5f : 0;
    for (int i = 0; i < 9; i++) {
        float cx = x + (14 + B[i][0] * 18 + (B[i][1] & 1) * 9) * u, cy = y + (12 + B[i][1] * 15.6f) * u;
        if (B[i][2] == 1 && popped) {
            if (pop < 1) {
                if (pop < 0.3f) {
                    bub_icon_ball(cx, cy, r * (1 + pop), COL[1], 256);
                }
                for (int k = 0; k < 6; k++) {
                    float a = k * 1.047f + i, d = r * 0.6f + pop * 14 * u;
                    tfd_disc(cx + fcos(a) * d, cy + fsin(a) * d, (2.2f - 1.8f * pop) * u + 0.3f,
                             k & 1 ? rgb(255, 255, 255) : rgb(255, 220, 80), 256);
                }
            } else if (back > 0) {
                bub_icon_ball(cx, cy, r * back, COL[1], 256);
            }
            continue;
        }
        bub_icon_ball(cx, cy, r, COL[B[i][2]], 256);
    }
    // the aim line (dots that run along it) before the shot
    if (p < 0.3f || p > 1.6f) {
        float run = fmodf(t * 1.5f, 1.0f) * 0.1f;
        for (int k = 0; k < 10; k++) {
            float bx, by;
            bub_icon_path(k * 0.1f + run, x, y, u, &bx, &by);
            tfd_disc(bx, by, 1.1f * u, rgb(255, 255, 255), 200);
        }
    }
    // the shot bubble (a little trail behind it), then the pop of the three
    if (p >= 0.25f && p < 0.75f) {
        for (int k = 3; k >= 1; k--) {
            float bx, by;
            bub_icon_path(fmaxf(0, f - k * 0.06f), x, y, u, &bx, &by);
            tfd_disc(bx, by, r * (1 - k * 0.2f), rgb(255, 230, 120), 90 - k * 20);
        }
        float bx, by;
        bub_icon_path(f, x, y, u, &bx, &by);
        bub_icon_ball(bx, by, r, COL[1], 256);
    } else if (popped && pop < 1) {
        float bx = x + 50 * u, by = y + 43.2f * u;
        if (pop < 0.3f) {
            bub_icon_ball(bx, by, r * (1 + pop), COL[1], 256);
        }
        for (int k = 0; k < 6; k++) {
            float a = k * 1.047f + 0.5f, d = r * 0.6f + pop * 14 * u;
            tfd_disc(bx + fcos(a) * d, by + fsin(a) * d, (2.2f - 1.8f * pop) * u + 0.3f,
                     k & 1 ? rgb(255, 255, 255) : rgb(255, 220, 80), 256);
        }
    }
    // the shooter: a base, the arrow that points along the aim, and the next bubble in it
    tfd_disc(x + 50 * u, y + 96 * u, 14 * u, rgb(70, 60, 130), 256);
    float aim = -2.57f;
    bbi_bar(x + 50 * u, y + 88 * u, x + 50 * u + fcos(aim) * 16 * u, y + 88 * u + fsin(aim) * 16 * u, 3 * u,
            rgb(230, 230, 250), 256);
    float nb = p < 0.25f || p > 0.9f ? 1 : 0;
    if (p > 0.9f) {
        nb = fminf(1, (p - 0.9f) / 0.3f);
    }
    if (nb > 0) {
        bub_icon_ball(x + 50 * u, y + 88 * u, r * nb, COL[1], 256);
    }
    tfd_noclip();
}

const app_t app_bubble = {
        .name = "BUBBLE",
        .landscape = false,
        .round = APP_ROUND_HI,  // (the round boards: the round layout, see BOARD_ROUND above)
        .needs = 0,
        .init = bub_init,
        .enter = bub_enter,
        .leave = bub_leave,
        .input = bub_input,
        .update = bub_update,
        .render = bub_render,
        .draw_icon = bub_icon,
};
