// ZAP: a ball of lightning between two Tesla towers, for two players on the
// landscape screen (640 x 172; 320 x 240 on the CoreS3). Player 0 has the LEFT end
// button, player 1 the RIGHT.
//
// - The ball comes to you: push your button while the ball is INSIDE your ring
//   = a catch. A push before the ball is in the ring is lost for this ball (so you
//   cannot hold the button and wait). No push: the ball hits your tower.
// - Hold the button: the ball charges on your tower (bigger, a new colour, louder).
//   Let go: the ball flies back. More charge = a faster ball = less time for the
//   other player to catch it, and a curve in its path.
// - Hold too long: the ball explodes on your tower. The limit is different for
//   each catch; sparks, arcs, a shake and a rising sound warn you. A release just
//   before the limit is a SUPER ZAP (extra fast).
// - Each catch leaves some heat in the ball, so long exchanges get more dangerous.
// - A point for each explosion or tower hit of the other player. First to 5 wins.
// Title: 2 PLAYERS, or 1 PLAYER against the computer (EASY, MEDIUM, HARD).
// The settings panel has THE TITLE and RESTART (a game on one board).
// CoreS3: the towers are nearer and the ball is slower in px/s, so the flight times are
// the same. The catch rings are a little larger for their speed (the screen is small).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_log.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/tunes.h"
#include "tfn/duo.h"
#include "tfn/gfx.h"
#include "tfn/input.h"
#include "tfn/settings.h"
#include "tfn/net2.h"
#include "tfn/sysui.h"
#include "tfn/mfont.h"
#if BOARD_ROUND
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
#define SCR_W      640
#define SCR_H      172
#define OFS_Y      0  // the scene goes down by this (see Y())
#define TOWER_X0   114
#define TOWER_X1   526
#define RING_X0    166
#define RING_X1    474
#define HIT_X0     130  // the ball hits the left tower here
#define HIT_X1     510
#define RING_R     26         // catch radius of a ball with no charge
#define RING_GROW  6.0f       // the catch radius grows this much with a full charge
#define V_MIN      110.0f     // px/s, a ball with no charge
#define V_MAX      440.0f     // px/s, a ball with full charge
#define NEAR_PX    300.0f     // a ring gets bright when the ball is nearer than this
#define ARC_PX     90.0f      // a flying ball sends arcs to a tower nearer than this
#define FIELD_L    DUO_BTN_W  // the texts stay between FIELD_L and FIELD_R
#define FIELD_R    (SCR_W - DUO_BTN_W)
#define MID_L      DUO_BTN_W  // the middle, away from the end buttons
#define MID_R      (SCR_W - DUO_BTN_W)
#define BOLT_X0    120  // the far bolts in the clouds
#define BOLT_X1    520
#define CLOUD_W(i) (56 + ((i) * 23) % 40)
#define SHINE_X(i) (110 + (i) * 73)
#elif BOARD_UI_TABLET
// Tab5 (640 x 360): the CoreS3 scene, x 2 times and y 1.5 times (see Y()). The art (the towers, the ball) is 1.5
// times bigger (K()). The rings are 2 times bigger and the ball 2 times faster: the flight and catch times stay the
// same as on the CoreS3.
#define SCR_W      640
#define SCR_H      360
#define OFS_Y      36
#define TOWER_X0   80
#define TOWER_X1   560
#define RING_X0    152
#define RING_X1    488
#define HIT_X0     100
#define HIT_X1     540
#define RING_R     34
#define RING_GROW  8.0f
#define V_MIN      120.0f
#define V_MAX      480.0f
#define NEAR_PX    330.0f
#define ARC_PX     100.0f
#define FIELD_L    4
#define FIELD_R    (SCR_W - 4)
#define MID_L      INPUT_END_PX  // the end buttons touch the left and the right 120 px
#define MID_R      (SCR_W - INPUT_END_PX)
#define BOLT_X0    80
#define BOLT_X1    560
#define CLOUD_W(i) (48 + ((i) * 23) % 36)
#define SHINE_X(i) (60 + (i) * 90)
#elif BOARD_ROUND
// THE ROUND LAYOUT (APP_ROUND_HI: the 466 frame of the AMOLED-1.75C, the 412 frame of the Watcher; all sizes from
// gfx_w). The CoreS3 scene, 1.3 times bigger at 466 (ZRS), with the ball path on the middle line of the circle; the
// towers stand inside the round pads of libs/duo (the side parts of the circle). The score is in the top cap, the
// ground fills the bottom cap. The speeds follow the distance of the rings, so the flight and catch times stay.
#define ZRS        (gfx_w * 1.3f / 466.0f)  // the art scale (and the scale of Y())
#define ZU(n)      (gfx_w * (n) / 466)      // a size of the round frame, in px at 466
#define SCR_W      gfx_w
#define SCR_H      gfx_h
#define TOWER_X0   ZU(101)
#define TOWER_X1   (gfx_w - ZU(101))
#define RING_X0    ZU(148)
#define RING_X1    (gfx_w - ZU(148))
#define HIT_X0     ZU(114)
#define HIT_X1     (gfx_w - ZU(114))
#define RING_R     (17.0f * (RING_X1 - RING_X0) / 168.0f)
#define RING_GROW  (4.0f * (RING_X1 - RING_X0) / 168.0f)
#define V_MIN      (60.0f * (RING_X1 - RING_X0) / 168.0f)
#define V_MAX      (V_MIN * 4.0f)
#define NEAR_PX    (165.0f * (RING_X1 - RING_X0) / 168.0f)
#define ARC_PX     (gfx_w * 65.0f / 466.0f)
#define FIELD_L    ZU(79)  // (the drawn round pads of libs/duo: 17 % of the width)
#define FIELD_R    (SCR_W - FIELD_L)
#define MID_L      FIELD_L
#define MID_R      FIELD_R
#define BOLT_X0    TOWER_X0
#define BOLT_X1    TOWER_X1
#define CLOUD_W(i) K(32 + ((i) * 23) % 24)
#define SHINE_X(i) ZU(80 + (i) * 56)
#else
#define SCR_W      320
#define SCR_H      240
#define OFS_Y      24
#define TOWER_X0   40
#define TOWER_X1   280
#define RING_X0    76
#define RING_X1    244
#define HIT_X0     50
#define HIT_X1     270
#define RING_R     17
#define RING_GROW  4.0f
#define V_MIN      60.0f
#define V_MAX      240.0f
#define NEAR_PX    165.0f
#define ARC_PX     50.0f
#define FIELD_L    4
#define FIELD_R    (SCR_W - 4)
#define MID_L      120  // the end buttons touch the left and the right 120 px
#define MID_R      200
#define BOLT_X0    40
#define BOLT_X1    280
#define CLOUD_W(i) (32 + ((i) * 23) % 24)
#define SHINE_X(i) (30 + (i) * 45)
#endif
#if BOARD_UI_TABLET
#define Y(v)   ((v) * 3 / 2 + OFS_Y)
#define K(v)   ((v) * 3 / 2)                 // the size of the art
#define SX(v)  ((v) * 2)                     // the title and the end card: the CoreS3 numbers, x 2 times
#define SY(v)  ((v) * 3 / 2)                 // and y 1.5 times
#define TS(s)  ((s) == 1 ? 2 : (s) * 3 / 2)  // the text: 1.5 times (scale 1 becomes 2)
#define N_RAIN 96
#elif BOARD_ROUND
#define Y(v)   ((int)(gfx_h * 113 / 466 + (v) * ZRS))  // the ball path Y(92) on the middle line of the circle
#define K(v)   ((int)((v) * ZRS))
#define SX(v)  K(v)
#define SY(v)  K(v)
#define TS(s)  (s)  // (the gfx_text names below go to the smooth fonts of the round frame)
#define N_RAIN 64
#else
#define Y(v)   ((v) + OFS_Y)
#define K(v)   (v)
#define SX(v)  (v)
#define SY(v)  (v)
#define TS(s)  (s)
#define N_RAIN 48
#endif
#define GROUND_Y    Y(150)
#define PATH_Y      Y(92)  // the ball path (and the ring centres)
#define TERM_Y      Y(52)  // the top ball of each tower
#define SUPER_K     1.3f
#define CHARGE_RATE 0.42f  // charge per second of hold
#define HEAT_STEP   0.07f
#define HEAT_MAX    0.55f
#define LIMIT_MIN   0.62f
#define LIMIT_MAX   0.95f
#define SUPER_AT    0.9f  // part of the limit for a SUPER ZAP
#define WIN_POINTS  5
#define SERVE_S     1.2f
#define POINT_S     1.8f
#define N_TRAIL     16
#define N_PART      120
#define N_POP       4
#define PI_F        3.14159265f

typedef enum {
    ST_SERVE,
    ST_FLY,
    ST_HOLD,
    ST_POINT,
    ST_WIN
} zap_state_t;
enum {
    P_SPARK,
    P_SMOKE,
    P_EMBER
};

typedef struct {
    float x, y, v;
    int dir;       // +1 to the right player, -1 to the left player
    float charge;  // 0..1
    bool super;
    float from_x;  // where this flight started
    float size;    // 0..1 while it appears
} ball_t;

typedef struct {
    float x, y, vx, vy, life, decay;
    uint16_t col;
    uint8_t kind, size;
} part_t;

typedef struct {
    char text[14];
    float x, y, life;
    uint16_t col;
    uint8_t scale;
} pop_t;

// computer player: timing error (s), chance of nerves (a very early push),
// release point (warning level) with its noise, and the reaction time
typedef struct {
    const char *name;
    float sigma, nerves, risk, risk_noise, react;
} cpu_t;

static const cpu_t CPU[4] = {
        {"EASY", 0.110f, 0.10f, 0.15f, 0.12f, 0.22f},
        {"MEDIUM", 0.070f, 0.05f, 0.50f, 0.15f, 0.15f},
        {"HARD", 0.045f, 0.02f, 0.72f, 0.09f, 0.10f},
        {"DEMO", 0.040f, 0.00f, 0.55f, 0.35f, 0.12f},  // the title animation
};

static zap_state_t s_state;
static bool s_title;          // the title screen, with a demo game behind it
static int s_cpu_level = -1;  // -1 = two players, else the CPU level of player 1
static duo_btn_t s_btn[2];
static int s_score[2];
static ball_t s_ball;
static float s_heat, s_limit;
static int s_holder, s_serve_to, s_point_to, s_winner;
static int64_t s_hold_start;
static bool s_wasted[2];
static float s_state_t, s_flash, s_shake, s_bg_flash, s_bg_bolt_t, s_shock_r, s_shock_life;
static float s_shock_x, s_shock_y;
static float s_ring_hot[2], s_ring_bad[2], s_tower_dark[2], s_catch_glow[2];
static int s_ox, s_oy;
static int16_t s_tx[N_TRAIL], s_ty[N_TRAIL];
static uint8_t s_tc[N_TRAIL];
static int s_ntrail;
static part_t *s_part;
static pop_t s_pop[N_POP];
static uint32_t s_rng = 0x2545F491u;
static uint32_t s_wins[3];
static int64_t s_last;
static float s_bg_bolt_x;
// computer
static bool s_cpu_planned[2];
static float s_cpu_err[2], s_cpu_th[2];
static int64_t s_cpu_rel_at[2];

// ---------------------------------------------------------------- helpers

static uint32_t rnd(void)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}

static float frand(float a, float b)
{
    return a + (b - a) * (float)(rnd() % 10007u) / 10006.0f;
}

// about a normal distribution: -1.5 .. 1.5, sigma 0.5
static float gauss(void)
{
    return frand(-0.5f, 0.5f) + frand(-0.5f, 0.5f) + frand(-0.5f, 0.5f);
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static float fall(float v, float d)
{
    return v > d ? v - d : 0;
}

static float ring_x(int p)
{
    return p ? RING_X1 : RING_X0;
}

static float ring_r(float charge)
{
    return RING_R + RING_GROW * charge;
}

// the ball colour for a charge: blue, violet, white, red
static void charge_rgb(float c, int *r, int *g, int *b)
{
    static const float K[4] = {0.0f, 0.35f, 0.6f, 0.85f};
    static const uint8_t C[4][3] = {{60, 140, 255}, {180, 90, 255}, {240, 240, 255}, {255, 70, 60}};
    c = clampf(c, 0, 1);
    int i = 0;
    while (i < 2 && c > K[i + 1]) {
        i++;
    }
    float t = clampf((c - K[i]) / (K[i + 1] - K[i]), 0, 1);
    *r = (int)(C[i][0] + (C[i + 1][0] - C[i][0]) * t);
    *g = (int)(C[i][1] + (C[i + 1][1] - C[i][1]) * t);
    *b = (int)(C[i][2] + (C[i + 1][2] - C[i][2]) * t);
}

static uint16_t charge_col(float c, int k)  // k: 256 = full colour
{
    int r, g, b;
    charge_rgb(c, &r, &g, &b);
    r = r * k >> 8;
    g = g * k >> 8;
    b = b * k >> 8;
    return rgb((uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b));
}

// warning level while a player holds the ball: 0 below half of the limit, 1 at the limit
static float warn_level(void)
{
    if (s_state != ST_HOLD || s_limit <= 0) {
        return 0;
    }
    return clampf((s_ball.charge - 0.5f * s_limit) / (0.5f * s_limit), 0, 1);
}

// 2 BOARDS: the CLIENT runs the effects of the HOST with no sound (the sounds come as events)
static bool s_mute;
static int s_net;  // 0 off, 1 lobby, 2 the HOST, 3 the CLIENT (as n2_role_t)
enum {
    EVZ_VOICE = 16,
    EVZ_TUNE,
    EVZ_EXPLODE,
    EVZ_HIT,
    EVZ_THROW,
    EVZ_CATCH,
    EVZ_EARLY
};
static void zsfx(sfx_t id)
{
    if (!s_mute) {
        net2_sfx(id);
    }
}
// 2 BOARDS: a log line for the tests (only in a game with two boards, on the HOST)
#define DUEL_LOG(...)                                                                                                  \
    do {                                                                                                               \
        if ((s_net == N2_HOST || (s_net == N2_OFF && s_cpu_level < 0)) && !s_title)                                    \
            ESP_LOGI("duel", __VA_ARGS__);                                                                             \
    } while (0)
static void log_flight(void)
{
    int r = s_ball.dir > 0 ? 1 : 0;
    float v = s_ball.v > 1 ? s_ball.v : 1;
    DUEL_LOG("zap fly to %d in %d ms ring %d ms", r, (int)(fabsf(ring_x(r) - s_ball.x) / v * 1000),
             (int)(ring_r(s_ball.charge) / v * 1000));
}
#define sfx_play zsfx
static void ztune(tune_t t)
{
    tune_play(t);
    uint8_t b[2] = {EVZ_TUNE, (uint8_t)t};
    net2_ev(b, 2);
}
static void ev2(int type, int a, int c, int d)
{
    uint8_t b[4] = {(uint8_t)type, (uint8_t)a, (uint8_t)c, (uint8_t)d};
    net2_ev(b, 4);
}

static void voice(float f0, float f1, int ms, wave_t w, int vol, uint8_t lp, uint8_t hp)
{
    if (s_mute) {
        return;
    }
    uint16_t a = (uint16_t)f0, c = (uint16_t)f1, d = (uint16_t)ms;
    uint8_t b[11] = {EVZ_VOICE};
    memcpy(b + 1, &a, 2);
    memcpy(b + 3, &c, 2);
    memcpy(b + 5, &d, 2);
    b[7] = (uint8_t)w;
    b[8] = (uint8_t)vol;
    b[9] = lp;
    b[10] = hp;
    net2_ev(b, 11);
    audio_voice_t v = {
            .dur = (uint32_t)ms * AUDIO_SAMPLE_RATE / 1000,
            .f0 = f0,
            .f1 = f1,
            .wave = (uint8_t)w,
            .vol = (uint8_t)(vol > 100 ? 100 : vol),
            .attack_ms = 2,
            .shape = AUDIO_PERC,
            .lp = lp,
            .hp = hp,
    };
    audio_play(&v);
}

static void pop(const char *t, float x, float y, uint16_t col, int scale)
{
    int best = 0;
    for (int i = 1; i < N_POP; i++) {
        if (s_pop[i].life < s_pop[best].life) {
            best = i;
        }
    }
    pop_t *p = &s_pop[best];
    snprintf(p->text, sizeof(p->text), "%s", t);
    p->x = x;
    p->y = y;
    p->life = 1.0f;
    p->col = col;
    p->scale = (uint8_t)scale;
}

static void spawn(int kind, float x, float y, float vx, float vy, float life, uint16_t col, int size)
{
    if (!s_part) {
        return;
    }
    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life <= 0) {
            *p = (part_t){x, y, vx, vy, 1.0f, 1.0f / life, col, (uint8_t)kind, (uint8_t)size};
            return;
        }
    }
}

static void sparks(float x, float y, int n, float speed, float c)
{
    for (int i = 0; i < n; i++) {
        float a = frand(0, 2 * PI_F), s = frand(0.3f, 1.0f) * speed;
        uint16_t col = (i % 3 == 0) ? rgb(255, 255, 255) : charge_col(clampf(c + frand(-0.2f, 0.2f), 0, 1), 256);
        spawn(P_SPARK, x, y, fcos(a) * s, fsin(a) * s - speed * 0.2f, frand(0.3f, 0.8f), col, 2);
    }
}

// ---------------------------------------------------------------- additive light

// Add light to a pixel of the frame buffer (RGB565, bytes swapped for the SPI bus).
static inline void px_add(int x, int y, int r, int g, int b)
{
    if ((unsigned)x >= (unsigned)gfx_w || (unsigned)y >= (unsigned)gfx_h) {
        return;
    }
    uint16_t *p = g_fb + y * gfx_w + x;
    uint16_t c = (uint16_t)((*p >> 8) | (*p << 8));
    int cr = ((c >> 11) & 31) + (r >> 3);
    int cg = ((c >> 5) & 63) + (g >> 2);
    int cb = (c & 31) + (b >> 3);
    if (cr > 31) {
        cr = 31;
    }
    if (cg > 63) {
        cg = 63;
    }
    if (cb > 31) {
        cb = 31;
    }
    c = (uint16_t)((cr << 11) | (cg << 5) | cb);
    *p = (uint16_t)((c >> 8) | (c << 8));
}

// a round light that falls off to its edge
static void glow(int cx, int cy, int rad, int r, int g, int b)
{
    if (rad < 1) {
        return;
    }
    int r2 = rad * rad;
    int inv = 65536 / r2;
    for (int dy = -rad; dy <= rad; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= gfx_h) {
            continue;
        }
        for (int dx = -rad; dx <= rad; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 >= r2) {
                continue;
            }
            int k = 256 - ((d2 * inv) >> 8);
            k = (k * k) >> 8;
            px_add(cx + dx, y, (r * k) >> 8, (g * k) >> 8, (b * k) >> 8);
        }
    }
}

// one straight part of a bolt: a bright line with a soft edge
static void bolt_seg(int x0, int y0, int x1, int y1, int r, int g, int b)
{
    int dx = abs(x1 - x0), dy = abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (int n = 0; n < 800; n++) {
        px_add(x0, y0, r, g, b);
        px_add(x0 + 1, y0, r / 3, g / 3, b / 3);
        px_add(x0 - 1, y0, r / 3, g / 3, b / 3);
        px_add(x0, y0 + 1, r / 3, g / 3, b / 3);
        px_add(x0, y0 - 1, r / 3, g / 3, b / 3);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

// a jagged bolt from (x0, y0) to (x1, y1)
static void bolt(float x0, float y0, float x1, float y1, int segs, float amp, int r, int g, int b)
{
    float nx = -(y1 - y0), ny = x1 - x0;
    float len = sqrtf(nx * nx + ny * ny);
    if (len < 1) {
        return;
    }
    nx /= len;
    ny /= len;
    int px = (int)x0, py = (int)y0;
    for (int i = 1; i <= segs; i++) {
        float u = (float)i / segs;
        float off = i == segs ? 0 : frand(-1, 1) * amp * fsin(u * PI_F);
        int qx = (int)(x0 + (x1 - x0) * u + nx * off);
        int qy = (int)(y0 + (y1 - y0) * u + ny * off);
        bolt_seg(px, py, qx, qy, r, g, b);
        px = qx;
        py = qy;
    }
}

// ---------------------------------------------------------------- sound

static void sound_update(float dt)
{
    float w = warn_level();
    switch (s_state) {
    case ST_HOLD: {
        float c = s_ball.charge;
        audio_drone(0, 80 + 260 * c, (int)(18 + 30 * w), W_SAW);
        audio_drone(1, 2000 + (float)(rnd() % 5000), (int)(rnd() % (unsigned)(8 + 30 * w)), W_NOISE);
        break;
    }
    case ST_FLY:
        audio_drone(0, 70 + s_ball.v * 0.25f, (int)(8 + 16 * s_ball.charge), W_SAW);
        audio_drone(1, 3000 + (float)(rnd() % 3000), (int)(rnd() % 8), W_NOISE);
        break;
    case ST_SERVE:
        audio_drone(0, 60 + 60 * s_ball.size, (int)(10 * s_ball.size), W_SAW);
        audio_drone(1, 0, 0, W_NOISE);
        break;
    default:
        audio_drone(0, 0, 0, W_SAW);
        audio_drone(1, 0, 0, W_NOISE);
        break;
    }
    (void)dt;
}

static void drones_off(void)
{
    audio_drone(0, 0, 0, W_SAW);
    audio_drone(1, 0, 0, W_NOISE);
}

// ---------------------------------------------------------------- game

static bool demo(void)
{
    return s_title;
}

static void serve(int to)
{
    s_state = ST_SERVE;
    s_state_t = 0;
    s_serve_to = to;
    s_heat = 0;
    s_ball = (ball_t){.x = SCR_W / 2, .y = PATH_Y, .v = 0, .dir = to ? 1 : -1, .from_x = SCR_W / 2};
    s_wasted[0] = s_wasted[1] = false;
    s_ntrail = 0;
    if (!demo()) {
        voice(100, 600, 600, W_SAW, 16, 160, 0);
    }
}

static void start_fly(void)
{
    s_state = ST_FLY;
    s_state_t = 0;
    s_ball.v = V_MIN;
    s_ball.size = 1;
    s_wasted[0] = s_wasted[1] = false;
    s_cpu_planned[0] = s_cpu_planned[1] = false;
    log_flight();
}

static void point_for(int p)
{
    s_point_to = p;
    if (!demo()) {
        s_score[p]++;
        sfx_play(SFX_BEEP);
    }
    DUEL_LOG("zap point %d %d:%d", p, s_score[0], s_score[1]);
    s_state = ST_POINT;
    s_state_t = 0;
}

static void explode_fx(int p)
{
    float x = ring_x(p), y = PATH_Y;
    s_flash = 1.0f;
    s_shake = 8;
    s_shock_x = x;
    s_shock_y = y;
    s_shock_r = 8;
    s_shock_life = 1;
    s_tower_dark[p] = 1.2f;
    sparks(x, y, 50, 260, 0.9f);
    for (int i = 0; i < 8; i++) {
        spawn(P_SMOKE, x + frand(-14, 14), y + frand(-10, 10), frand(-20, 20), frand(-40, -10), frand(1.0f, 1.8f),
              rgb(70, 72, 90), (int)frand(6, 12));
    }
    for (int i = 0; i < 14; i++) {
        spawn(P_EMBER, x, y, frand(-120, 120), frand(-200, -40), frand(0.8f, 1.4f), rgb(255, 160, 60), 3);
    }
    if (!demo()) {
        pop("BOOM!", x, y - K(30), rgb(255, 120, 60), 3);
        voice(1200, 80, 1400, W_NOISE, 70, 60, 0);
        voice(5000, 500, 300, W_NOISE, 60, 0, 0);
        sfx_play(SFX_CRASH);
    } else {
        voice(900, 80, 700, W_NOISE, 25, 60, 0);
    }
}
static void explode(int p)
{
    explode_fx(p);
    ev2(EVZ_EXPLODE, p, 0, 0);
    s_serve_to = p;
    s_ntrail = 0;
    point_for(1 - p);
}

static void tower_hit_fx(int p)
{
    float x = p ? TOWER_X1 : TOWER_X0;
    s_flash = 0.6f;
    s_shake = 5;
    s_tower_dark[p] = 1.0f;
    sparks(x, TERM_Y + K(20), 30, 200, s_ball.charge);
    s_shock_x = x;
    s_shock_y = TERM_Y + K(20);
    s_shock_r = 6;
    s_shock_life = 0.7f;
    if (!demo()) {
        pop("ZAPPED!", x + (p ? -K(30) : K(30)), TERM_Y + K(4), duo_color(1 - p, 255), 2);
        voice(4000, 300, 500, W_NOISE, 50, 0, 40);
        sfx_play(SFX_SHIELD_HIT);
    }
}
static void tower_hit(int p)
{
    tower_hit_fx(p);
    ev2(EVZ_HIT, p, 0, 0);
    s_serve_to = p;
    s_ntrail = 0;
    point_for(1 - p);
}

static void throw_fx(int p, float c, bool super);
static void throw_ball(int p, float c)
{
    bool super = c >= SUPER_AT * s_limit;
    float v = V_MIN + (V_MAX - V_MIN) * powf(clampf(c, 0, 1), 1.1f);
    if (super) {
        v *= SUPER_K;
    }
    s_ball.v = v;
    s_ball.dir = p == 0 ? 1 : -1;
    s_ball.charge = c;
    s_ball.super = super;
    s_ball.from_x = ring_x(p);
    s_ball.x = ring_x(p);
    s_ball.y = PATH_Y;
    s_state = ST_FLY;
    s_state_t = 0;
    s_wasted[0] = s_wasted[1] = false;
    s_cpu_planned[0] = s_cpu_planned[1] = false;
    throw_fx(p, c, super);
    ev2(EVZ_THROW, p, (int)(c * 255), super);
    log_flight();
}
static void throw_fx(int p, float c, bool super)
{
    s_catch_glow[p] = 0;
    s_flash = fmaxf(s_flash, super ? 0.7f : 0.15f + 0.3f * c);
    sparks(s_ball.x, s_ball.y, super ? 30 : 10, super ? 240 : 140, c);
    if (demo()) {
        return;
    }
    if (super) {
        pop("SUPER ZAP!", SCR_W / 2, Y(40), rgb(255, 255, 140), 2);
        voice(8000, 1200, 350, W_NOISE, 60, 0, 60);
        voice(2400, 150, 320, W_SAW, 35, 200, 0);
        s_shake = fmaxf(s_shake, 4);
    } else {
        voice(7000, 1500, 180, W_NOISE, 30 + (int)(20 * c), 0, 60);
        voice(900, 120, 200, W_SAW, 15 + (int)(15 * c), 180, 0);
    }
}

static void catch_fx(int p, float heat);
static void do_catch(int p)
{
    s_state = ST_HOLD;
    s_state_t = 0;
    s_holder = p;
    s_heat = fminf(s_heat + HEAT_STEP, HEAT_MAX);
    s_limit = frand(LIMIT_MIN, LIMIT_MAX);
    s_hold_start = s_btn[p].down_ms;
    s_ball.charge = s_heat;
    s_ball.super = false;
    s_ntrail = 0;
    catch_fx(p, s_heat);
    ev2(EVZ_CATCH, p, (int)(s_heat * 255), 0);
    DUEL_LOG("zap catch %d limit %d", p, (int)(s_limit * 100));
    // the computer picks when to let go: a warning level, with noise
    const cpu_t *L = &CPU[demo() ? 3 : (s_cpu_level < 0 ? 1 : s_cpu_level)];
    s_cpu_th[p] = clampf(L->risk + gauss() * L->risk_noise, 0, 0.98f);
    s_cpu_rel_at[p] = 0;
}
static void catch_fx(int p, float heat)
{
    s_ring_hot[p] = 1;
    s_catch_glow[p] = 1;
    sparks(ring_x(p), PATH_Y, 12, 120, heat);
    if (!demo()) {
        voice(1400, 500, 30, W_SQUARE, 40, 0, 0);
        voice(8000, 8000, 20, W_NOISE, 35, 0, 120);
    }
}

// ---------------------------------------------------------------- computer

static void cpu_think(int p, int64_t now)
{
    duo_btn_t *b = &s_btn[p];
    if (!b->cpu) {
        return;
    }
    if (!demo() && s_cpu_level < 0) {
        return;
    }
    const cpu_t *L = &CPU[demo() ? 3 : s_cpu_level];
    int toward = s_ball.dir > 0 ? 1 : 0;
    if (s_state == ST_FLY && toward == p && !s_wasted[p]) {
        if (!s_cpu_planned[p]) {
            s_cpu_planned[p] = true;
            s_cpu_err[p] = gauss() * 2.0f * L->sigma;  // + early, - late
            if (frand(0, 1) < L->nerves) {
                s_cpu_err[p] = frand(0.25f, 0.5f);
            }
        }
        float d = (ring_x(p) - s_ball.x) * (float)s_ball.dir;
        float t_to = d / (s_ball.v > 1 ? s_ball.v : 1);
        if (!b->down && t_to <= s_cpu_err[p]) {
            duo_cpu_press(b, now);
        }
    } else if (s_state == ST_HOLD && s_holder == p) {
        if (!s_cpu_rel_at[p] && warn_level() >= s_cpu_th[p]) {
            s_cpu_rel_at[p] = now + (int64_t)(L->react * 1000 * frand(0.7f, 1.3f));
        }
        // a hold with no warning at all (the easy player) ends after a short time
        if (!s_cpu_rel_at[p] && s_cpu_th[p] < 0.05f && now - s_hold_start > 250) {
            s_cpu_rel_at[p] = now;
        }
        if (s_cpu_rel_at[p] && now >= s_cpu_rel_at[p]) {
            duo_cpu_release(b, now);
        }
    } else if (b->down) {
        duo_cpu_release(b, now);
    }
}

// ---------------------------------------------------------------- update

static void to_title(int64_t now);
static void early_fx(int r)
{
    s_ring_bad[r] = 1;
    if (!demo()) {
        pop("TOO EARLY", ring_x(r), PATH_Y - K(44), rgb(255, 90, 90), 1);
        voice(300, 120, 140, W_SQUARE, 28, 120, 0);
    }
}

static void fly_update(int64_t now, float dt)
{
    int r = s_ball.dir > 0 ? 1 : 0;  // the player that the ball goes to
    s_ball.x += (float)s_ball.dir * s_ball.v * dt;
    // the path: straight for a soft ball, a wave for a strong one
    float span = fabsf(ring_x(r) - s_ball.from_x);
    float u = span > 1 ? clampf(fabsf(s_ball.x - s_ball.from_x) / span, 0, 1) : 1;
    float amp = K(34.0f) * clampf((s_ball.charge - 0.45f) / 0.55f, 0, 1) + (s_ball.super ? K(10.0f) : 0.0f);
    s_ball.y = PATH_Y + amp * fsin(PI_F * u) * fsin(3.0f * PI_F * u);

    float d = (ring_x(r) - s_ball.x) * (float)s_ball.dir;  // > 0: before the ring centre
    float R = ring_r(s_ball.charge);
    s_ring_hot[r] = fabsf(d) <= R ? 1.0f : fmaxf(s_ring_hot[r], 0.0f);
    duo_btn_t *b = &s_btn[r];
    if (b->pressed && !s_wasted[r]) {
        // where the ball was at the moment of the push (the touch task has the exact time)
        float late = (float)(now - b->down_ms) / 1000.0f;
        float back = s_ball.v * clampf(late, 0, 0.06f);
        float dp = d + back;
        if (fabsf(dp) <= R) {
            do_catch(r);
            return;
        }
        if (dp > R) {
            s_wasted[r] = true;
            early_fx(r);
            ev2(EVZ_EARLY, r, 0, 0);
        }
    }
    bool hit = r == 0 ? s_ball.x <= HIT_X0 : s_ball.x >= HIT_X1;
    if (hit) {
        tower_hit(r);
    }
}

// sparks and a shake of the picture warn the player who holds the ball
static void hold_fx(void)
{
    float w = warn_level();
    if (frand(0, 1) < 0.1f + 0.9f * w) {
        sparks(s_ball.x, s_ball.y, 1 + (int)(3 * w), 80 + 160 * w, s_ball.charge);
    }
    s_shake = fmaxf(s_shake, 3.5f * w * w);
}

static void hold_update(int64_t now, float dt)
{
    int p = s_holder;
    duo_btn_t *b = &s_btn[p];
    float xc = ring_x(p);
    int64_t end = b->down ? now : b->up_ms;
    float held = (float)(end - s_hold_start) / 1000.0f;
    float c = s_heat + CHARGE_RATE * (held > 0 ? held : 0);
    if (!b->down) {
        if (c >= s_limit) {
            s_ball.charge = s_limit;
            explode(p);
        } else {
            throw_ball(p, c);
        }
        return;
    }
    s_ball.charge = c;
    if (c >= s_limit) {
        explode(p);
        return;
    }
    // the ball shakes on the tower
    float w = warn_level();
    s_ball.x = xc + frand(-1, 1) * (1 + 3 * w);
    s_ball.y = PATH_Y + frand(-1, 1) * (1 + 3 * w);
    hold_fx();
    (void)dt;
}

static void effects_update(float dt)
{
    s_flash = fall(s_flash, dt * 2.5f);
    s_bg_flash = fall(s_bg_flash, dt * 3.0f);
    s_shake = fall(s_shake, dt * 14);
    for (int p = 0; p < 2; p++) {
        s_ring_hot[p] = fall(s_ring_hot[p], dt * 4);
        s_ring_bad[p] = fall(s_ring_bad[p], dt * 1.2f);
        s_tower_dark[p] = fall(s_tower_dark[p], dt);
        s_catch_glow[p] = fall(s_catch_glow[p], dt * 3);
    }
    if (s_shock_life > 0) {
        s_shock_life = fall(s_shock_life, dt * 2.2f);
        s_shock_r += dt * 260;
    }
    s_ox = s_shake > 0.5f ? (int)frand(-s_shake, s_shake) : 0;
    s_oy = s_shake > 0.5f ? (int)frand(-s_shake * 0.6f, s_shake * 0.6f) : 0;
    for (int i = 0; i < N_POP; i++) {
        if (s_pop[i].life > 0) {
            s_pop[i].life = fall(s_pop[i].life, dt * 0.8f);
            s_pop[i].y -= dt * 18;
        }
    }
    if (s_part) {
        for (int i = 0; i < N_PART; i++) {
            part_t *p = &s_part[i];
            if (p->life <= 0) {
                continue;
            }
            p->life -= p->decay * dt;
            p->x += p->vx * dt;
            p->y += p->vy * dt;
            if (p->kind == P_SMOKE) {
                p->vx *= 1 - dt;
                p->vy -= 10 * dt;
            } else {
                p->vy += 320 * dt;
                if (p->y > GROUND_Y + 8 && p->vy > 0) {
                    p->vy *= -0.3f;
                    p->y = GROUND_Y + 8;
                }
            }
        }
    }
    // a far bolt in the clouds now and then, with a dull thunder
    s_bg_bolt_t -= dt;
    if (s_bg_bolt_t <= 0) {
        s_bg_bolt_t = frand(3.5f, 8.0f);
        s_bg_bolt_x = frand(BOLT_X0, BOLT_X1);
        s_bg_flash = 1;
        if (!demo()) {
            voice(300, 50, 1100, W_NOISE, 16, 40, 0);
        }
    }
    // the trail follows the ball in flight
    if (s_state == ST_FLY) {
        memmove(s_tx + 1, s_tx, sizeof(s_tx[0]) * (N_TRAIL - 1));
        memmove(s_ty + 1, s_ty, sizeof(s_ty[0]) * (N_TRAIL - 1));
        memmove(s_tc + 1, s_tc, sizeof(s_tc[0]) * (N_TRAIL - 1));
        s_tx[0] = (int16_t)s_ball.x;
        s_ty[0] = (int16_t)s_ball.y;
        s_tc[0] = (uint8_t)(s_ball.charge * 255);
        if (s_ntrail < N_TRAIL) {
            s_ntrail++;
        }
    } else if (s_ntrail > 0 && s_state != ST_HOLD) {
        s_ntrail--;
    }
}

static void start_game(int cpu_level, int64_t now)
{
    s_cpu_level = cpu_level;
    s_btn[0].cpu = false;
    s_btn[1].cpu = cpu_level >= 0;
    duo_reset(s_btn, now);
    s_score[0] = s_score[1] = 0;
    s_title = false;
    serve((int)(rnd() & 1));
    ztune(TUNE_ZAP);
}

// ---------------------------------------------------------------- 2 BOARDS
#define NET_ID  'Z'
#define K_AGAIN N2_K_APP
#define QX      8192.0f  // x: parts of the half span (the centre to a ring) x 8192

typedef struct __attribute__((packed)) {
    uint8_t state, flags, sc0, sc1, holder, serve_to, point_to, winner;
    uint8_t charge, heat, limit, size, hot0, hot1, bad0, bad1;
    int16_t bx, by, from_x, v;  // by: px from the path (the same on both screens)
    int8_t dir;
    uint16_t state_t;  // ms
} zstate_t;

static float span(void)
{
    return RING_X1 - SCR_W / 2.0f;
}
static int16_t qx(float x)
{
    return (int16_t)lrintf(clampf((x - SCR_W / 2.0f) / span() * QX, -32767, 32767));
}
static float ux(int16_t q)
{
    return SCR_W / 2.0f + q / QX * span();
}
static uint8_t q255(float v)
{
    return (uint8_t)lrintf(clampf(v, 0, 1) * 255);
}

static void net_off(void)
{
    net2_close();
    s_net = N2_OFF;
    duo_set_local(-1);
    s_mute = false;
}

// both boards: a new game of 2 BOARDS (the HOST is player 1, the CLIENT player 2)
static void net_game(int64_t now)
{
    bool host = s_net == N2_HOST;
    duo_set_local(host ? 0 : 1);
    start_game(-1, now);
    s_btn[0].cpu = !host;  // the button of the other board comes by radio
    s_btn[1].cpu = host;
    duo_reset(s_btn, now);
}

static void host_send(int64_t now)
{
    zstate_t st = {
            (uint8_t)s_state,
            (uint8_t)((s_btn[0].down ? 1 : 0) | (s_btn[1].down ? 2 : 0) | (s_wasted[0] ? 4 : 0) |
                      (s_wasted[1] ? 8 : 0) | (s_ball.super ? 16 : 0)),
            (uint8_t)s_score[0],
            (uint8_t)s_score[1],
            (uint8_t)s_holder,
            (uint8_t)s_serve_to,
            (uint8_t)s_point_to,
            (uint8_t)s_winner,
            q255(s_ball.charge),
            q255(s_heat),
            q255(s_limit),
            q255(s_ball.size),
            q255(s_ring_hot[0]),
            q255(s_ring_hot[1]),
            q255(s_ring_bad[0]),
            q255(s_ring_bad[1]),
            qx(s_ball.x),
            (int16_t)lrintf(clampf((s_ball.y - PATH_Y) * 16, -32767, 32767)),
            qx(s_ball.from_x),
            (int16_t)lrintf(clampf(s_ball.v / span() * 1000, -32767, 32767)),
            (int8_t)s_ball.dir,
            (uint16_t)clampf(s_state_t * 1000, 0, 65535),
    };
    net2_send_state(&st, sizeof st, now);
}

static void client_rx(uint8_t kind, const uint8_t *d, int len)
{
    if (kind != N2_K_STATE || len < (int)sizeof(zstate_t)) {
        return;
    }
    zstate_t st;
    memcpy(&st, d, sizeof st);
    if (st.state > ST_WIN) {
        return;
    }
    zap_state_t old = s_state;
    s_state = (zap_state_t)st.state;
    s_btn[0].down = st.flags & 1;  // the button of the HOST (this board has its own)
    s_wasted[0] = (st.flags & 4) != 0;
    s_wasted[1] = (st.flags & 8) != 0;
    s_ball.super = (st.flags & 16) != 0;
    s_score[0] = st.sc0;
    s_score[1] = st.sc1;
    s_holder = st.holder & 1;
    s_serve_to = st.serve_to & 1;
    s_point_to = st.point_to & 1;
    s_winner = st.winner & 1;
    s_ball.charge = st.charge / 255.0f;
    s_heat = st.heat / 255.0f;
    s_limit = st.limit / 255.0f;
    s_ball.size = st.size / 255.0f;
    s_ring_hot[0] = st.hot0 / 255.0f;
    s_ring_hot[1] = st.hot1 / 255.0f;
    s_ring_bad[0] = st.bad0 / 255.0f;
    s_ring_bad[1] = st.bad1 / 255.0f;
    s_ball.x = ux(st.bx);
    s_ball.y = PATH_Y + st.by / 16.0f;
    s_ball.from_x = ux(st.from_x);
    s_ball.v = st.v / 1000.0f * span();
    s_ball.dir = st.dir < 0 ? -1 : 1;
    s_state_t = st.state_t / 1000.0f;
    if (s_state == ST_WIN && old != ST_WIN) {
        drones_off();
    }
}

// the CLIENT: an effect of the HOST (with no sound: the sounds are events too)
static void client_ev(const uint8_t *b, int len)
{
    if (b[0] == EVZ_VOICE && len >= 11) {
        uint16_t a, c, d;
        memcpy(&a, b + 1, 2);
        memcpy(&c, b + 3, 2);
        memcpy(&d, b + 5, 2);
        audio_voice_t v = {
                .dur = (uint32_t)d * AUDIO_SAMPLE_RATE / 1000,
                .f0 = a,
                .f1 = c,
                .wave = b[7],
                .vol = b[8],
                .attack_ms = 2,
                .shape = AUDIO_PERC,
                .lp = b[9],
                .hp = b[10],
        };
        audio_play(&v);
        return;
    }
    if (b[0] == EVZ_TUNE && len >= 2) {
        tune_play((tune_t)b[1]);
        return;
    }
    if (len < 4) {
        return;
    }
    int p = b[1] & 1;
    s_mute = true;
    switch (b[0]) {
    case EVZ_EXPLODE:
        explode_fx(p);
        s_ntrail = 0;
        break;
    case EVZ_HIT:
        tower_hit_fx(p);
        s_ntrail = 0;
        break;
    case EVZ_THROW:
        throw_fx(p, b[2] / 255.0f, b[3] != 0);
        break;
    case EVZ_CATCH:
        catch_fx(p, b[2] / 255.0f);
        s_ntrail = 0;
        break;
    case EVZ_EARLY:
        early_fx(p);
        break;
    default:
        break;
    }
    s_mute = false;
}

static void host_rx(uint8_t kind, const uint8_t *d, int len)
{
    (void)d;
    (void)len;
    if (kind == K_AGAIN && s_state == ST_WIN && s_state_t > 1.2f) {
        net_game(s_last);
    }
}

// once per frame; returns true when the CLIENT has done its frame (no game logic here)
static bool net_update(int64_t now, float dt)
{
    if (s_net == N2_OFF) {
        return false;
    }
    n2_event_t e = net2_poll(now, s_net == N2_CLIENT ? client_rx : host_rx, client_ev);
    s_net = net2_role();
    if (e == N2_EV_LOST) {
        net_off();
        to_title(now);
        return true;
    }
    if (e == N2_EV_PEER_LOBBY) {
        // the other board left the game: this board looks for it again
        s_net = N2_LOBBY;
        if (net2_role() != N2_LOBBY) {
            net2_close();
            net2_open(NET_ID, SCR_W);
        }
        duo_set_local(-1);
        to_title(now);
        return true;
    }
    if (e == N2_EV_PAIRED) {
        net_game(now);
        return s_net == N2_CLIENT;
    }
    if (s_net == N2_LOBBY) {
        return false;
    }
    if (s_net == N2_HOST) {
        net2_rec(true);
        return false;
    }
    // the CLIENT: its button goes to the HOST; the effects go on here
    s_state_t += dt;
    duo_poll(s_btn, now);
    net2_duo_send(&s_btn[1]);
    if (s_state == ST_HOLD) {
        hold_fx();
    }
    if (s_state == ST_WIN && frand(0, 1) < 0.08f) {
        s_bg_flash = 1;
        s_bg_bolt_x = s_winner ? TOWER_X1 : TOWER_X0;
    }
    s_mute = true;
    effects_update(dt);
    s_mute = false;
    sound_update(dt);
    return true;
}

// ---------------------------------------------------------------- title buttons
static void to_title(int64_t now)
{
    s_title = true;
    s_btn[0].cpu = s_btn[1].cpu = true;
    duo_reset(s_btn, now);
    s_score[0] = s_score[1] = 0;
    serve(0);
}

static void zap_init(void)
{
    s_part = heap_caps_malloc(sizeof(part_t) * N_PART, MALLOC_CAP_SPIRAM);
    if (s_part) {
        memset(s_part, 0, sizeof(part_t) * N_PART);
    }
    s_wins[0] = store_get("zap_w0", 0);
    s_wins[1] = store_get("zap_w1", 0);
    s_wins[2] = store_get("zap_w2", 0);
    s_rng ^= esp_random() | 1u;
}

// ---- the items of the settings panel (sysui.h): THE TITLE (a hold of 1 s in a game; one tap after the game) and
// RESTART (a hold of 1 s: a new game of the same mode, on one board)
enum {
    ZI_TITLE2,
    ZI_TITLE,
    ZI_RESTART
};
static const pitem_t ZAP_ITEMS[] = {
        {PI_ACT2, ZI_TITLE2, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT, ZI_TITLE, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT2, ZI_RESTART, 0, 0, {"RESTART", "מההתחלה"}, NULL, NULL},
};

static bool zap_item_shown(int id)
{
    if (s_title) {
        return false;  // (the title shows the choice of the mode)
    }
    if (id == ZI_RESTART) {
        return s_net == N2_OFF && s_state != ST_WIN;
    }
    return (id == ZI_TITLE) == (s_state == ST_WIN);
}

static void zap_item_set(int id, int v)
{
    (void)v;
    if (id == ZI_RESTART) {
        drones_off();
        start_game(s_cpu_level, s_last);
        return;
    }
    // THE TITLE; 2 BOARDS: the link ends (BYE) as in the leave of the app
    if (s_net != N2_OFF) {
        net_off();
    }
    drones_off();
    to_title(s_last);
    sfx_play(SFX_BACK);
}

static const pitems_t ZAP_PANEL = {
        ZAP_ITEMS, sizeof ZAP_ITEMS / sizeof ZAP_ITEMS[0], zap_item_shown, NULL, zap_item_set, NULL, NULL};

static void zap_enter(int64_t now)
{
    sysui_panel_items(&ZAP_PANEL);
    s_last = now;
    memset(s_pop, 0, sizeof(s_pop));
    if (s_part) {
        memset(s_part, 0, sizeof(part_t) * N_PART);
    }
    s_flash = s_shake = s_shock_life = 0;
    s_bg_bolt_t = 2;
    to_title(now);
    // the invite notice of a friend (lan.c: the argument "friends"): the 2 BOARDS lobby at once, as a tap on 2 BOARDS
    if (s_net == N2_OFF && !strcmp(app_launch_arg(), "friends")) {
        net2_open(NET_ID, SCR_W);
        s_net = N2_LOBBY;
    }
}

static void zap_leave(void)
{
    net_off();
    drones_off();
    s_btn[0].cpu = s_btn[1].cpu = false;
}

// title buttons
// (for the thumb: the buttons are 40 px high on the 3.49 = 5.3 mm and 44 px on the 320 frame = 4.9 mm on the
// AMOLED; the WINS count is inside each CPU button)
#if BOARD_BAR_SCREEN
#define LOGO_Y 0
#define B2P_X  150
#define B2P_Y  56
#define B2P_W  200
#define B2P_H  40
#define BNET_X 360  // 2 BOARDS
#define BNET_W 130
#define BCPU_Y 102
#define BCPU_H 40
static const int16_t BCPU_X[3] = {150, 270, 390};
#define BCPU_W 100
#elif BOARD_ROUND
// (the round frame: the logo in the top cap, the buttons in the middle between the round pads)
#define LOGO_Y     ZU(50)
#define B2P_X      ZU(95)
#define B2P_Y      ZU(140)
#define B2P_W      ZU(134)
#define B2P_H      ZU(54)
#define BNET_X     ZU(237)
#define BNET_W     ZU(134)
#define BCPU_Y     ZU(238)
#define BCPU_H     ZU(54)
#define BCPU_XI(i) ZU(90 + 97 * (i))
#define BCPU_W     ZU(92)
#else
// (the Tab5: the same, with SX/SY)
#define LOGO_Y SY(4)
#define B2P_X  SX(12)
#define B2P_Y  SY(58)
#define B2P_W  SX(144)
#define B2P_H  SY(44)
#define BNET_X SX(164)  // 2 BOARDS
#define BNET_W SX(144)
#define BCPU_Y SY(116)
#define BCPU_H SY(44)
static const int16_t BCPU_X[3] = {SX(12), SX(112), SX(212)};
#define BCPU_W SX(96)
#endif
#ifndef BCPU_XI
#define BCPU_XI(i) BCPU_X[i]
#endif

static void zap_input(const input_event_t *ev)
{
    if (ev->kind != IN_TAP) {
        return;
    }
    int x = ev->x, y = ev->y;
    if (s_net == N2_LOBBY) {  // a tap in the lobby: a friend, or stop looking
        if (net2_lobby_tap(x, y)) {
            return;
        }
        net_off();
        sfx_play(SFX_BACK);
        return;
    }
    if (s_title && x >= BNET_X && x < BNET_X + BNET_W && y >= B2P_Y && y < B2P_Y + B2P_H) {
        net2_open(NET_ID, SCR_W);
        s_net = N2_LOBBY;
        sfx_play(SFX_TICK);
        return;
    }
    if (s_net >= N2_HOST && s_state == ST_WIN && s_state_t > 1.2f && x >= MID_L && x < MID_R) {
        sfx_play(SFX_CLICK);
        if (s_net == N2_HOST) {
            net_game(ev->t_ms);
        } else {
            net2_send(K_AGAIN, NULL, 0);
        }
        return;
    }
    if (s_net >= N2_HOST) {
        return;
    }
    if (s_title) {
        if (x >= B2P_X && x < B2P_X + B2P_W && y >= B2P_Y && y < B2P_Y + B2P_H) {
            start_game(-1, ev->t_ms);
            return;
        }
        for (int i = 0; i < 3; i++) {
            if (x >= BCPU_XI(i) && x < BCPU_XI(i) + BCPU_W && y >= BCPU_Y && y < BCPU_Y + BCPU_H) {
                start_game(i, ev->t_ms);
                return;
            }
        }
    } else if (s_state == ST_WIN && s_state_t > 1.2f && x >= MID_L && x < MID_R) {
        sfx_play(SFX_CLICK);
        to_title(ev->t_ms);
    }
}

static void zap_update(int64_t now)
{
    float dt = (float)(now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }
    if (net_update(now, dt)) {
        return;
    }
    s_state_t += dt;
    duo_poll(s_btn, now);
    if (s_net == N2_HOST) {
        net2_duo_feed(&s_btn[1], now);
    }
    cpu_think(0, now);
    cpu_think(1, now);

    switch (s_state) {
    case ST_FLY:
        fly_update(now, dt);
        break;
    case ST_SERVE:
        s_ball.size = fminf(1, s_state_t / SERVE_S);
        if (s_state_t >= SERVE_S) {
            start_fly();
        }
        break;
    case ST_HOLD:
        hold_update(now, dt);
        break;
    case ST_POINT:
        if (s_state_t >= POINT_S) {
            if (!demo() && s_score[s_point_to] >= WIN_POINTS) {
                s_state = ST_WIN;
                s_state_t = 0;
                s_winner = s_point_to;
                drones_off();
                DUEL_LOG("zap won %d %d:%d", s_winner, s_score[0], s_score[1]);
                if (s_cpu_level >= 0 && s_winner == 0) {
                    s_wins[s_cpu_level]++;
                    static const char *const KEYS[3] = {"zap_w0", "zap_w1", "zap_w2"};
                    store_set(KEYS[s_cpu_level], s_wins[s_cpu_level]);
                }
                sfx_play(s_cpu_level >= 0 && s_winner == 1 ? SFX_GAME_OVER : SFX_WIN);
            } else {
                serve(s_serve_to);
            }
        }
        break;
    case ST_WIN:
        if (frand(0, 1) < 0.08f) {
            s_bg_flash = 1;
            s_bg_bolt_x = s_winner ? TOWER_X1 : TOWER_X0;
        }
        break;
    }
    effects_update(dt);
    if (demo()) {
        drones_off();
    } else {
        sound_update(dt);
    }
    if (s_net == N2_HOST) {
        host_send(now);
    }
}

// ---------------------------------------------------------------- drawing

static void draw_sky(int64_t now)
{
    int f = (int)(90 * s_flash + 60 * s_bg_flash);
    for (int y = 0; y < GROUND_Y; y += 4) {
        int k = y * 32 / GROUND_Y;
        int r = 8 + k / 2 + f / 2, g = 10 + k / 4 + f / 2, b = 24 + k / 2 + f;
        gfx_fill_rect(0, y, SCR_W, 4,
                      rgb((uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b)));
    }
    // far clouds that drift
    float t = (float)now / 1000.0f;
    for (int i = 0; i < 7; i++) {
        float x = fmodf(i * 113.0f + t * (6 + i * 2), SCR_W + 140.0f) - 70;
        int y = K(8 + (i * 37) % 34);
        int v = 22 + (i % 3) * 5 + (int)(80 * s_bg_flash * (i % 2 ? 0.6f : 1.0f)) + (int)(60 * s_flash);
        gfx_fill_ellipse((int)x, y, CLOUD_W(i), K(10 + (i * 7) % 8),
                         rgb((uint8_t)(v > 255 ? 255 : v), (uint8_t)(v + 2 > 255 ? 255 : v + 2),
                             (uint8_t)(v + 20 > 255 ? 255 : v + 20)));
    }
    // a far bolt in the clouds
    if (s_bg_flash > 0.55f) {
        uint32_t keep = s_rng;
        s_rng = (uint32_t)(s_bg_bolt_x * 977) | 1u;  // the same bolt for its short life
        int k = (int)(160 * s_bg_flash);
        bolt(s_bg_bolt_x, 0, s_bg_bolt_x + frand(-40, 40), K(frand(40, 70)), 7, 10, k / 2, k / 2, k);
        s_rng = keep;
    }
}

static void draw_rain(int64_t now)
{
    float t = (float)now / 1000.0f;
    uint16_t c = s_flash > 0.3f ? rgb(150, 160, 210) : rgb(62, 70, 110);
    for (int i = 0; i < N_RAIN; i++) {
        uint32_t h = (uint32_t)i * 2654435761u;
        float y = fmodf((float)(h >> 20) + t * (380 + (h & 63)), SCR_H + 18.0f) - 10;
        float x = fmodf((float)((h >> 8) & 1023) - y * 0.3f + (SCR_W + 60), SCR_W + 60.0f) - 30;
        gfx_fill_rect((int)x, (int)y, 1, 3, c);
        gfx_fill_rect((int)x - 1, (int)y + 3, 1, 3, c);
    }
}

static void draw_ground(void)
{
    int f = (int)(50 * s_flash);
    for (int y = GROUND_Y; y < SCR_H; y += 2) {
        int k = (y - GROUND_Y);
        gfx_fill_rect(0, y, SCR_W, 2,
                      rgb((uint8_t)(14 + f / 2 + k / 3), (uint8_t)(16 + f / 2 + k / 3), (uint8_t)(28 + f + k / 2)));
    }
    // wet shine lines
    for (int i = 0; i < 6; i++) {
        int x = SHINE_X(i), y = GROUND_Y + K(4 + (i * 5) % 14);
        gfx_fill_rect(x, y, K(24 + (i * 11) % 20), 1, rgb(40, 46, 70));
    }
}

static void draw_tower(int p)
{
    int cx = (p ? TOWER_X1 : TOWER_X0) + s_ox, oy = s_oy;
    bool dark = s_tower_dark[p] > 0 && ((int)(s_tower_dark[p] * 20) & 1);
    // base
    for (int j = 0; j < K(22); j++) {
        int w = K(34) - j / 2;
        gfx_fill_rect(cx - w / 2, GROUND_Y - j + oy, w, 1, rgb(36, 38, 52));
    }
    gfx_fill_rect(cx - K(18), GROUND_Y - 2 + oy, K(36), 2, rgb(70, 74, 96));
    // the coil: copper windings
    for (int y = TERM_Y + K(6); y < GROUND_Y - K(22); y += 2) {
        bool a = (y >> 1) & 1;
        uint16_t c = dark ? rgb(60, 40, 30) : (a ? rgb(196, 118, 56) : rgb(128, 66, 32));
        gfx_fill_rect(cx - K(7), y + oy, K(14), 2, c);
    }
    gfx_fill_rect(cx - K(4), TERM_Y + K(6) + oy, K(2), GROUND_Y - K(28) - TERM_Y,
                  dark ? rgb(80, 60, 40) : rgb(240, 180, 110));
    // the top ball (a torus seen from the side)
    bool active = (s_state == ST_HOLD && s_holder == p) || s_catch_glow[p] > 0;
    uint16_t rim = active ? duo_color(p, 255) : rgb(120, 130, 160);
    gfx_fill_ellipse(cx, TERM_Y + oy, K(17), K(8), dark ? rgb(40, 40, 50) : rgb(90, 98, 124));
    gfx_fill_ellipse(cx, TERM_Y - K(2) + oy, K(13), K(4), dark ? rgb(50, 50, 60) : rgb(170, 180, 210));
    gfx_fill_rect(cx - K(17), TERM_Y + oy, K(34), 1, rim);
    // light on the top: the player colour, bright when it holds the ball
    int k = active ? 200 : 50;
    if (!dark) {
        int r = p ? 255 : 40, g = p ? 60 : 200, b = p ? 180 : 255;
        glow(cx, TERM_Y + oy, active ? K(24) : K(14), r * k >> 8, g * k >> 8, b * k >> 8);
    }
}

static void draw_ring(int p)
{
    int x = (int)ring_x(p) + s_ox, y = PATH_Y + s_oy;
    int R = (int)ring_r(s_state == ST_FLY ? s_ball.charge : 0);
    bool toward = s_state == ST_FLY && (s_ball.dir > 0 ? 1 : 0) == p;
    uint16_t c;
    if (s_wasted[p] && toward) {
        c = rgb(150, 40, 50);
    } else if (s_ring_hot[p] > 0 && toward) {
        c = rgb(255, 255, 255);
    } else if (toward) {
        // brighter when the ball comes near
        float d = fabsf(ring_x(p) - s_ball.x);
        int v = 120 + (int)(135 * clampf(1 - d / NEAR_PX, 0, 1));
        c = duo_color(p, v);
    } else {
        c = duo_color(p, 70);
    }
    gfx_ring(x, y, R + 1, R - 2, c);
    if (toward && !s_wasted[p]) {
        // four small marks that point in
        gfx_fill_rect(x - R - 6, y - 1, 4, 3, c);
        gfx_fill_rect(x + R + 3, y - 1, 4, 3, c);
        gfx_fill_rect(x - 1, y - R - 6, 3, 4, c);
        gfx_fill_rect(x - 1, y + R + 3, 3, 4, c);
    }
    if (s_wasted[p] && toward) {
        for (int i = -8; i <= 8; i++) {
            gfx_fill_rect(x + i - 1, y + i - 1, 3, 3, rgb(255, 70, 80));
            gfx_fill_rect(x + i - 1, y - i - 1, 3, 3, rgb(255, 70, 80));
        }
    }
    if (s_ring_hot[p] > 0 && toward && !s_wasted[p]) {
        gfx_ring(x, y, R + 4, R + 2, duo_color(p, 200));
    }
}

static void draw_ball(int64_t now)
{
    if (s_state == ST_POINT || s_state == ST_WIN) {
        return;
    }
    float c = s_ball.charge;
    int r, g, b;
    charge_rgb(c, &r, &g, &b);
    int bx = (int)s_ball.x + s_ox, by = (int)s_ball.y + s_oy;
    float sz = s_ball.size > 0 ? s_ball.size : 1;
    // trail
    for (int i = s_ntrail - 1; i >= 1; i--) {
        int k = 256 * (N_TRAIL - i) / N_TRAIL;
        int tr, tg, tb;
        charge_rgb(s_tc[i] / 255.0f, &tr, &tg, &tb);
        int rad = (int)(K(3 + 6 * c) * (N_TRAIL - i) / N_TRAIL) + (s_ball.super ? 2 : 0);
        if (s_ball.super && !(i & 1)) {
            glow(s_tx[i] + s_ox, s_ty[i] + s_oy, rad + 3, (255 * k) >> 8, (230 * k) >> 8, (120 * k) >> 8);
        } else {
            gfx_fill_circle(s_tx[i] + s_ox, s_ty[i] + s_oy, rad,
                            rgb((uint8_t)((tr * k) >> 9), (uint8_t)((tg * k) >> 9), (uint8_t)((tb * k) >> 9)));
        }
    }
    int rad = (int)(K(6 + 8 * c) * sz);
    // arcs from the ball: short ones all the time, one to the ground or to a near tower
    int narcs = 2 + (int)(3 * c) + (s_state == ST_HOLD ? (int)(4 * warn_level()) : 0);
    for (int i = 0; i < narcs; i++) {
        float a = frand(0, 2 * PI_F), l = K(frand(10, 20 + 20 * c));
        bolt((float)bx, (float)by, bx + fcos(a) * l, by + fsin(a) * l, 3, 4, r, g, b);
    }
    if (s_state == ST_HOLD) {
        int tx = (s_holder ? TOWER_X1 : TOWER_X0) + s_ox;
        int n = 1 + (int)(3 * warn_level());
        for (int i = 0; i < n; i++) {
            bolt((float)tx, (float)(TERM_Y + s_oy), (float)bx, (float)by, 6, 9, r, g, b);
        }
    } else if (s_state == ST_FLY) {
        if ((rnd() % 100) < 18) {
            bolt((float)bx, (float)by, bx + frand(-30, 30), (float)GROUND_Y + 6, 6, 8, r * 3 / 4, g * 3 / 4, b);
        }
        for (int p = 0; p < 2; p++) {
            int tx = p ? TOWER_X1 : TOWER_X0;
            if (fabsf((float)tx - s_ball.x) < ARC_PX && (rnd() % 100) < 30) {
                bolt((float)(tx + s_ox), (float)(TERM_Y + s_oy), (float)bx, (float)by, 6, 8, r, g, b);
            }
        }
    }
    glow(bx, by, rad * 2 + 2, r / 2, g / 2, b / 2);
    gfx_fill_circle(bx, by, rad, charge_col(c, 200));
    gfx_fill_circle(bx, by, rad * 2 / 3 + 1, charge_col(fminf(c + 0.25f, 0.6f), 256));
    gfx_fill_circle(bx, by, rad / 3 + 1, rgb(255, 255, 255));
    // a reflection on the wet ground
    glow(bx, GROUND_Y + K(12), 6 + rad, r / 4, g / 4, b / 4);
    (void)now;
}

static void draw_particles(void)
{
    if (!s_part) {
        return;
    }
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        int x = (int)p->x + s_ox, y = (int)p->y + s_oy;
        if (p->kind == P_SMOKE) {
            int rad = p->size + (int)((1 - p->life) * 14);
            int v = (int)(20 + 50 * p->life);
            gfx_fill_circle(x, y, rad, rgb((uint8_t)v, (uint8_t)v, (uint8_t)(v + 14)));
        } else if (p->life > 0.15f || (i & 1)) {
            gfx_fill_rect(x, y, p->size, p->size, p->col);
        }
    }
}

static void draw_shock(void)
{
    if (s_shock_life <= 0) {
        return;
    }
    int r = (int)s_shock_r;
    int k = (int)(255 * s_shock_life);
    gfx_ring((int)s_shock_x + s_ox, (int)s_shock_y + s_oy, r + 3, r,
             rgb((uint8_t)k, (uint8_t)(k * 3 / 4), (uint8_t)(k / 3)));
}

static void draw_pops(void)
{
    for (int i = 0; i < N_POP; i++) {
        const pop_t *p = &s_pop[i];
        if (p->life <= 0) {
            continue;
        }
        int w = gfx_text_width(p->text, p->scale);
        int x = (int)p->x - w / 2, y = (int)p->y;
        if (x < FIELD_L + 2) {
            x = FIELD_L + 2;
        }
        if (x + w > FIELD_R - 2) {
            x = FIELD_R - 2 - w;
        }
        if (p->life > 0.2f || (i & 1)) {
            gfx_text(x + 1, y + 1, p->text, p->scale, rgb(0, 0, 0));
            gfx_text(x, y, p->text, p->scale, p->col);
        }
    }
}

// The small text: the anti-aliased MF_SMALL face (capitals of about 9 px), y is the top as for the 7 px pixel font
// (no size-1 pixel text). The Tab5: the pixel font, size 2.
static void sm(int x, int y, const char *s, uint16_t c)
{
#if BOARD_UI_TABLET
    gfx_text(x, y, s, 2, c);
#elif BOARD_ROUND
    ui_text_c(&KF_TEXT, x + ui_text_w(&KF_TEXT, s) / 2, y + 16, s, c);  // (the round frame: a Rubik face)
#else
    mf_text(&MF_SMALL, x, y + 9, s, c, 255, 0);
#endif
}

static void sm_in(int x, int w, int y, const char *s, uint16_t c)
{
#if BOARD_UI_TABLET
    gfx_text_center_in(x, w, y, s, 2, c);
#elif BOARD_ROUND
    ui_text_c(&KF_TEXT, x + w / 2, y + 16, s, c);
#else
    mf_text_c(&MF_SMALL, x + w / 2, y + 9, s, c, 255, 0);
#endif
}

static int sm_w(const char *s)
{
#if BOARD_UI_TABLET
    return gfx_text_width(s, 2);
#elif BOARD_ROUND
    return ui_text_w(&KF_TEXT, s);
#else
    return mf_width(&MF_SMALL, s, 0);
#endif
}

static void draw_score(void)
{
    char buf[8];
    int cx = SCR_W / 2;
#if BOARD_ROUND
    // the top cap: the points over the names, then FIRST TO 5
    const int sy = ZU(30), ny = ZU(66), nx = ZU(96);
#else
    const int sy = K(6), ny = K(6);
#endif
    snprintf(buf, sizeof(buf), "%d", s_score[0]);
    gfx_text(cx - K(30) - gfx_text_width(buf, TS(4)) + 2, sy + 2, buf, TS(4), rgb(0, 0, 0));
    gfx_text(cx - K(32) - gfx_text_width(buf, TS(4)), sy, buf, TS(4), duo_color(0, 255));
    gfx_text(cx - K(5), sy + K(4), ":", TS(3), rgb(200, 200, 230));
    snprintf(buf, sizeof(buf), "%d", s_score[1]);
    gfx_text(cx + K(32) + 2, sy + 2, buf, TS(4), rgb(0, 0, 0));
    gfx_text(cx + K(32), sy, buf, TS(4), duo_color(1, 255));
    const char *n0 = s_cpu_level >= 0 ? "YOU" : "P1";
    const char *n1 = s_cpu_level >= 0 ? CPU[s_cpu_level].name : "P2";
    if (s_net >= N2_HOST) {
        n0 = s_net == N2_HOST ? "YOU" : "OTHER";
        n1 = s_net == N2_HOST ? "OTHER" : "YOU";
    }
#if BOARD_ROUND
    sm_in(cx - nx - 40, 80, ny, n0, duo_color(0, 220));
    sm_in(cx + nx - 40, 80, ny, n1, duo_color(1, 220));
    sm_in(0, SCR_W, ZU(92), "FIRST TO 5", rgb(130, 136, 180));
#else
    sm(FIELD_L + 8, ny, n0, duo_color(0, 220));
    sm(FIELD_R - 8 - sm_w(n1), ny, n1, duo_color(1, 220));
    sm_in(0, SCR_W, K(40), "FIRST TO 5", rgb(130, 136, 180));
#endif
}

static void draw_title(int64_t now)
{
    // the logo: electric letters with a glow
    const char *logo = "ZAP";
    int w = gfx_text_width(logo, TS(7));
    int x = (SCR_W - w) / 2, y = LOGO_Y;
    gfx_fill_ellipse(SCR_W / 2, y + TS(7) * 7 / 2, SX(110), SY(26), rgb(20, 26, 64));
    gfx_text(x + 3, y + 3, logo, TS(7), rgb(10, 20, 60));
    gfx_text(x, y, logo, TS(7), rgb(120, 200, 255));
    gfx_text(x + 2, y + 1, logo, TS(7), rgb(220, 240, 255));
    if ((now / 180) % 3 == 0) {
        bolt((float)x - K(20), (float)(y + K(8)), (float)x + K(10), (float)(y + K(40)), 5, 6, 150, 180, 255);
        bolt((float)(x + w + K(20)), (float)(y + K(6)), (float)(x + w - K(8)), (float)(y + K(44)), 5, 6, 255, 120, 220);
    }
    // buttons
    gfx_fill_rect(B2P_X, B2P_Y, B2P_W, B2P_H, rgb(40, 50, 110));
    gfx_frame_rect(B2P_X, B2P_Y, B2P_W, B2P_H, 2, rgb(150, 200, 255));
    gfx_text_center_in(B2P_X, B2P_W, B2P_Y + B2P_H / 2 - TS(2) * 7 / 2, "2 PLAYERS", TS(2), rgb(255, 255, 255));
    gfx_fill_rect(BNET_X, B2P_Y, BNET_W, B2P_H, rgb(20, 60, 44));
    gfx_frame_rect(BNET_X, B2P_Y, BNET_W, B2P_H, 2, rgb(90, 230, 160));
    gfx_text_center_in(BNET_X, BNET_W, B2P_Y + B2P_H / 2 - TS(2) * 7 / 2, "2 BOARDS", TS(2), rgb(255, 255, 255));
#if BOARD_BAR_SCREEN
    // (on a dark plate: the ring of the left tower is behind it)
    gfx_fill_rect(BCPU_XI(0) - 62, BCPU_Y + BCPU_H / 2 - 9, 58, 18, rgb(10, 12, 30));
    sm(BCPU_XI(0) - 58, BCPU_Y + BCPU_H / 2 - 5, "VS CPU", rgb(190, 196, 240));
#elif BOARD_ROUND
    gfx_fill_rect(FIELD_L, BCPU_Y - ZU(36), FIELD_R - FIELD_L, ZU(32), rgb(10, 12, 30));
    sm_in(0, SCR_W, BCPU_Y - ZU(32), "1 PLAYER VS CPU:", rgb(190, 196, 240));
#else
    sm_in(0, SCR_W, BCPU_Y - SY(12), "1 PLAYER VS CPU:", rgb(190, 196, 240));
#endif
    for (int i = 0; i < 3; i++) {
        uint16_t c = i == 0 ? rgb(60, 200, 120) : i == 1 ? rgb(240, 180, 40) : rgb(240, 70, 80);
        gfx_fill_rect(BCPU_XI(i), BCPU_Y, BCPU_W, BCPU_H, rgb(26, 28, 56));
        gfx_frame_rect(BCPU_XI(i), BCPU_Y, BCPU_W, BCPU_H, 2, c);
        // the name, and under it (in the button) the wins against this CPU
        gfx_text_center_in(BCPU_XI(i), BCPU_W, BCPU_Y + (s_wins[i] ? SY(6) : BCPU_H / 2 - TS(2) * 7 / 2), CPU[i].name,
                           TS(2), c);
        if (s_wins[i]) {
            char buf[20];
            snprintf(buf, sizeof(buf), "WINS %lu", (unsigned long)s_wins[i]);
            sm_in(BCPU_XI(i), BCPU_W, BCPU_Y + BCPU_H - SY(14), buf, rgb(160, 166, 210));
        }
    }
#if BOARD_BAR_SCREEN
    sm_in(0, SCR_W, 146, "PUSH WHEN THE BALL IS IN YOUR RING. HOLD TO CHARGE, LET GO TO SEND.", rgb(200, 206, 240));
    if (!duo_multitouch()) {
        sm_in(0, SCR_W, 159, "LIFT YOUR THUMB WHEN IT IS NOT YOUR TURN", rgb(255, 200, 90));
    } else {
        sm_in(0, SCR_W, 159, "HOLD TOO LONG AND IT EXPLODES!", rgb(255, 150, 120));
    }
#elif BOARD_UI_TABLET
    // the lines stay between the corner pads at the bottom; the frame is wide, so 3 long lines
    gfx_fill_rect(DUO_BTN_W, 250, SCR_W - 2 * DUO_BTN_W, 100, rgb(10, 12, 30));
    gfx_text_center(260, "PUSH WHEN THE BALL IS IN YOUR RING.", 2, rgb(200, 206, 240));
    gfx_text_center(286, "HOLD TO CHARGE, LET GO TO SEND.", 2, rgb(200, 206, 240));
    if (!duo_multitouch()) {
        gfx_text_center(318, "LIFT YOUR THUMB WHEN IT IS NOT YOUR TURN", 2, rgb(255, 200, 90));
    } else {
        gfx_text_center(318, "HOLD TOO LONG AND IT EXPLODES!", 2, rgb(255, 150, 120));
    }
#elif BOARD_ROUND
    // the lines in the middle, between the round pads, under the buttons
    gfx_fill_rect(FIELD_L, ZU(304), FIELD_R - FIELD_L, ZU(74), rgb(10, 12, 30));
    sm_in(0, SCR_W, ZU(308), "PUSH: BALL IN RING", rgb(200, 206, 240));
    sm_in(0, SCR_W, ZU(330), "HOLD, THEN LET GO", rgb(200, 206, 240));
    sm_in(0, SCR_W, ZU(352), duo_multitouch() ? "HOLD TOO LONG: BOOM!" : "LIFT YOUR THUMB",
          duo_multitouch() ? rgb(255, 150, 120) : rgb(255, 200, 90));
#else
    // the lines stay between the corner pads at the bottom
    gfx_fill_rect(DUO_BTN_W, 160, SCR_W - 2 * DUO_BTN_W, 64, rgb(10, 12, 30));
    sm_in(0, SCR_W, 162, "PUSH: BALL IN RING", rgb(200, 206, 240));
    sm_in(0, SCR_W, 175, "HOLD, THEN LET GO", rgb(200, 206, 240));
    if (!duo_multitouch()) {
        sm_in(0, SCR_W, 194, "LIFT YOUR THUMB WHEN", rgb(255, 200, 90));
        sm_in(0, SCR_W, 207, "IT IS NOT YOUR TURN", rgb(255, 200, 90));
    } else {
        sm_in(0, SCR_W, 194, "HOLD TOO LONG", rgb(255, 150, 120));
        sm_in(0, SCR_W, 207, "AND IT EXPLODES!", rgb(255, 150, 120));
    }
#endif
}

static void draw_win(int64_t now)
{
    int p = s_winner;
    // bolts from the sky to the tower of the winner
    int tx = p ? TOWER_X1 : TOWER_X0;
    if ((now / 90) % 2 == 0) {
        int r = p ? 255 : 90, g = p ? 90 : 220, b = 255;
        bolt((float)(tx + (int)frand(-60, 60)), 0, (float)tx, (float)TERM_Y, 8, 16, r, g, b);
    }
#if BOARD_BAR_SCREEN
    const char *t =
            s_cpu_level >= 0 ? (p == 0 ? "YOU WIN!" : "CPU WINS") : (p == 0 ? "PLAYER 1 WINS!" : "PLAYER 2 WINS!");
    if (s_net >= N2_HOST) {
        t = p == (s_net == N2_HOST ? 0 : 1) ? "YOU WIN!" : "THE OTHER BOARD WINS";
    }
#else
    const char *t = s_cpu_level >= 0 ? (p == 0 ? "YOU WIN!" : "CPU WINS") : (p == 0 ? "P1 WINS!" : "P2 WINS!");
    if (s_net >= N2_HOST) {
        t = p == (s_net == N2_HOST ? 0 : 1) ? "YOU WIN!" : "OTHER WINS";
    }
#endif
#if BOARD_BAR_SCREEN
    int y = 54, bx = DUO_BTN_W + 20, bw = SCR_W - 2 * DUO_BTN_W - 40;
#elif BOARD_ROUND
    int y = Y(54), bx = FIELD_L + 8, bw = FIELD_R - FIELD_L - 16;
#else
    int y = Y(54), bx = SX(12), bw = SCR_W - SX(24);
#endif
    gfx_fill_rect(bx, y - SY(8), bw, SY(58), rgb(12, 12, 30));
    gfx_frame_rect(bx, y - SY(8), bw, SY(58), 2, duo_color(p, 255));
    gfx_text_center(y + SY(2), t, TS(3), duo_color(p, 255));
    char buf[24];
    snprintf(buf, sizeof(buf), "%d : %d", s_score[0], s_score[1]);
    gfx_text_center(y + SY(30), buf, TS(2), rgb(230, 230, 255));
    if (s_state_t > 1.2f && ((now / 400) & 1)) {
        gfx_text_center(y + SY(60), "TAP THE MIDDLE", TS(2), rgb(200, 200, 230));
    }
}

static void zap_render(int64_t now)
{
    draw_sky(now);
    draw_rain(now);
    draw_ground();
    draw_tower(0);
    draw_tower(1);
    if (s_state != ST_WIN) {
        draw_ring(0);
        draw_ring(1);
    }
    draw_ball(now);
    draw_particles();
    draw_shock();
    // the end buttons: the charge shows on the button of the player that holds the ball
    for (int p = 0; p < 2; p++) {
        float g = (s_state == ST_HOLD && s_holder == p) ? s_ball.charge : 0;
        const char *label = s_title ? (p ? "P2 / CPU" : "P1") : (s_btn[p].cpu ? "CPU" : (p ? "P2" : "P1"));
        if (s_net >= N2_HOST && !s_title) {
            // 2 BOARDS: both ends are the button of this board
            int me = s_net == N2_HOST ? 0 : 1;
            float gm = (s_state == ST_HOLD && s_holder == me) ? s_ball.charge : 0;
            duo_draw_net(me, &s_btn[me], "YOU", gm);
            break;
        }
        duo_draw_button(p, &s_btn[p], label, g);
    }
    if (s_title) {
        draw_title(now);
    } else {
        draw_score();
        if (s_state == ST_SERVE) {
            gfx_text_center(PATH_Y + K(30), "READY", TS(2), rgb(255, 255, 255));
        }
        if (s_state == ST_WIN) {
            draw_win(now);
        }
    }
    draw_pops();
    if (s_net == N2_LOBBY) {
        net2_draw_lobby("ZAP");
    }
    net2_draw_lost(now);
    // a full-screen flash on big zaps and explosions
    if (s_flash > 0.6f) {
        int k = (int)((s_flash - 0.6f) * 120);
        glow(s_shock_life > 0 ? (int)s_shock_x : SCR_W / 2, PATH_Y, K(56), k, k, k + 20);
    }
}

// ---------------------------------------------------------------- icon

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void zpi_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void zpi_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        zpi_row(y, l, r, c, al);
    }
}
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void zpi_cvx(const float *p, int n, uint16_t c, int al)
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
        zpi_row(y, l, r, c, al);
    }
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void zpi_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    zpi_cvx(p, 4, c, al);
}
// one Tesla tower of the icon: a copper coil (stripes), a base and a ring on the top (c: the colour of its player)
static void zap_icon_tower(float cx, float u, float y0, float y1, uint16_t c, float glow)
{
    tfd_rrect((int)(cx - 9 * u), (int)(y1 - 4 * u), (int)(18 * u), (int)(5 * u), (int)(2 * u), rgb(70, 70, 90), 256);
    tfd_rect((int)(cx - 4.5f * u), (int)y0, (int)(9 * u), (int)(y1 - y0 - 3 * u), rgb(150, 76, 30), 256);
    for (float yy = y0 + 2 * u; yy < y1 - 5 * u; yy += 3 * u) {
        tfd_rect((int)(cx - 4.5f * u), (int)yy, (int)(9 * u), (int)(1.3f * u + 0.5f), rgb(236, 150, 70), 256);
    }
    tfd_rect((int)(cx - 4.5f * u), (int)y0, (int)(2 * u), (int)(y1 - y0 - 3 * u), rgb(110, 50, 20), 150);
    if (glow > 0) {
        tfd_glow(cx, y0 - 2 * u, 14 * u, c, (int)(200 * glow));
    }
    zpi_oval(cx, y0 - 2 * u, 9.5f * u, 4 * u, rgb(60, 64, 80), 256);
    zpi_oval(cx, y0 - 2.6f * u, 8.5f * u, 3.2f * u, c, 256);
    zpi_oval(cx - 2 * u, y0 - 3.6f * u, 4 * u, 1.2f * u, rgb(255, 255, 255), 200);
}
// a bolt of the icon: a zig-zag of 5 steps from a to b (the seed k gives its shape)
static void zap_icon_bolt(float ax, float ay, float bx, float by, float u, uint32_t k, uint16_t c)
{
    float px = ax, py = ay;
    for (int i = 1; i <= 5; i++) {
        k = k * 1103515245u + 12345u;
        float f = i / 5.0f, j = i < 5 ? ((int)((k >> 16) % 13) - 6) * u : 0;
        float nx = ax + (bx - ax) * f, ny = ay + (by - ay) * f + j;
        zpi_bar(px, py, nx, ny, 2.6f * u, c, 120);
        zpi_bar(px, py, nx, ny, 1.1f * u, rgb(255, 255, 255), 255);
        px = nx;
        py = ny;
    }
}
// THE ICON: the ball of lightning flies between the two Tesla towers (to the pink one in 1 s, back in 1 s); bolts
// crack from it to the near tower, whose ring flashes when the ball comes.
static void zap_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f);
    float q = p < 1 ? p : 2 - p, e = q * q * (3 - 2 * q);
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(36, 22, 74), rgb(8, 8, 26));
    for (int k = 0; k < 8; k++) {
        tfd_disc(x + (7 + k * 12.3f) * u, y + (6 + (k * 29) % 30) * u, 0.7f * u + 0.3f, rgb(200, 200, 255), 150);
    }
    tfd_rect(x, (int)(y + 86 * u), s, s - (int)(86 * u), rgb(26, 20, 44), 256);
    tfd_rect(x, (int)(y + 86 * u), s, (int)(u + 0.5f), rgb(80, 60, 140), 256);
    float near_l = 1 - e, near_r = e;
    zap_icon_tower(x + 14 * u, u, y + 34 * u, y + 88 * u, rgb(60, 230, 240), near_l > 0.8f ? (near_l - 0.8f) * 5 : 0);
    zap_icon_tower(x + 86 * u, u, y + 34 * u, y + 88 * u, rgb(255, 80, 190), near_r > 0.8f ? (near_r - 0.8f) * 5 : 0);
    // the ball: a soft glow, a violet halo, a white core; a small wobble
    float bx = x + (24 + 52 * e) * u, by = y + (36 - 10 * fsin(q * 3.14159f)) * u;
    uint32_t seed = (uint32_t)(p * 10) * 2654435761u + 7u;  // (new bolts each 0.1 s, the same in each loop)
    bool left = e < 0.5f;
    zap_icon_bolt(bx, by, left ? x + 14 * u : x + 86 * u, y + 32 * u, u, seed,
                  left ? rgb(80, 220, 255) : rgb(255, 110, 210));
    if ((seed >> 7) & 1) {
        zap_icon_bolt(bx, by, bx + (left ? 14 : -14) * u, by + 20 * u, u, seed ^ 0x5bd1e995u, rgb(180, 120, 255));
    }
    float pulse = 1 + 0.1f * fsin(t * 6.2832f * 3);
    tfd_glow(bx, by, 17 * u * pulse, rgb(160, 90, 255), 230);
    tfd_disc(bx, by, 7 * u * pulse, rgb(190, 140, 255), 256);
    tfd_disc(bx, by, 4.6f * u * pulse, rgb(250, 240, 255), 256);
    tfd_disc(bx - 1.6f * u, by - 1.6f * u, 1.8f * u, rgb(255, 255, 255), 256);
    tfd_noclip();
}

const app_t app_zap = {
        .name = "ZAP",
        .landscape = true,
        .round = APP_ROUND_HI,  // (the round boards: the round layout, see BOARD_ROUND above)
        .needs = 0,
        .init = zap_init,
        .enter = zap_enter,
        .leave = zap_leave,
        .input = zap_input,
        .update = zap_update,
        .render = zap_render,
        .draw_icon = zap_icon,
};
