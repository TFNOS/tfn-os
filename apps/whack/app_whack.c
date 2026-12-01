// WHACK: whack-a-frog in a pond at sunset, on the landscape screen (640 x 172).
//
// - 2 rows of 6 lily pads. Frogs jump up out of the water, look around, and dive back.
//   Tap a frog to bonk it. A tap on the water breaks the combo.
// - Frog types (a new one comes with each level, with a short banner):
//   green: 1 tap. Helmet: 2 taps (the helmet flies off first). Golden: fast, big bonus.
//   Bomb frog: do NOT tap it (a tap costs a heart); it dives and the bomb fizzles.
//   Prince: do NOT bonk it (a heart), but a LONG touch kisses it: a big bonus.
//   Fly frog: tap it for a 4 s FRENZY (frogs everywhere, double points).
//   Sleepy frog: bonk it only when its eyes are open.
// - Hits in a row give a combo multiplier (x1 to x3). A frog that goes away breaks it.
// - Levels: 45 s, a target score for 1 to 3 stars, 3 hearts. 1 star opens the next level.
//   The first levels are slow and easy; the speed goes up gently.
// - CoreS3 (320 x 240): 3 rows of 4 lily pads (the same 12 holes and the same levels).
// - 2 PLAYERS on one board: the screen splits into a left half (player 1) and a right half (player 2), side by side
//   (both people see the pond the right way up). Each half has 6 holes (the 3.49: 2 rows of 3; the 320 frame: 3 rows
//   of 2) and its own frogs from the same seed: the same frog types at the same times in the mirrored holes (a faster
//   player gets the next frog sooner). A score each, no hearts (a bomb or a prince costs 25 points), 45 s, the higher
//   score wins. A band in the middle (40 px on the 3.49, 60 px on the 320 frame) takes no touch, so a thumb that aims
//   near the middle never acts in the other half. The game reads the touch points (input_points): two people tap at
//   the same time, and each half has its own touch (the first point bonks; a hold of 350 ms on a prince kisses it).
// The settings panel has THE TITLE and RESTART.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/tunes.h"
#include "tfn/gfx.h"
#include "tfn/board.h"
#include "tfn/input.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#if BOARD_ROUND
#include "tfn/kfont.h"
#include "tfn/mfont.h"
#include "tfn/uikit.h"
#endif

#if BOARD_ROUND
// THE ROUND LAYOUT: the round frame of the panel (app_t.round = APP_ROUND_HI: D = 466 on the AMOLED-1.75C,
// 412 on the Watcher) is a round pond: the far shore and the sunset on the top arc, 3 rows of 4 lily pads in the wide
// middle of the circle (the CoreS3 rows, RF = D / 345 times bigger: the same sizes in mm). The HUD is on the top arc,
// the cards are in the middle; the texts use the smooth fonts.
#define RF      (gfx_w / 345.0f)
#define SCR_W   gfx_w
#define SCR_H   gfx_h
#define COLS    4
#define ROWS    3
#define HUD_H   (gfx_h * 15 / 100)
#define WATER_Y (gfx_h * 30 / 100)
#define SUN_X   (gfx_w * 68 / 100)
#define PAD_RX  35
#elif BOARD_BAR_SCREEN
#define SCR_W   640
#define SCR_H   172
#define COLS    6
#define ROWS    2
#define HUD_H   20
#define WATER_Y 48  // the far shore ends here
#define SUN_X   520
#define PAD_RX  44  // lily pad half width at scale 1
#elif BOARD_UI_TABLET
// The Tab5 (640 x 360): the CoreS3 pond (3 rows of 4), 2 times wider and 1.5 times higher; the frogs 1.5 times bigger
#define SCR_W   640
#define SCR_H   360
#define COLS    4
#define ROWS    3
#define HUD_H   33
#define WATER_Y 78
#define SUN_X   520
#define PAD_RX  52  // the pads are 160 px apart
#else
#define SCR_W   320
#define SCR_H   240
#define COLS    4
#define ROWS    3
#define HUD_H   22
#define WATER_Y 52
#define SUN_X   260
#define PAD_RX  35  // the pads are 80 px apart
#endif
// K(v): a CoreS3 length on the Tab5 (1.5 times); KX(v): a CoreS3 x on the Tab5 (2 times); TS(s): a CoreS3 text
// scale on the Tab5 (1 becomes 2). On the other boards they do not change the value.
#if BOARD_UI_TABLET
#define K(v)  ((v) * 3 / 2)
#define KX(v) ((v) * 2)
#define TS(s) ((s) == 1 ? 2 : (s) * 3 / 2)
#elif BOARD_ROUND
#define K(v)  ((int)((v) * RF))
#define KX(v) ((int)((v) * RF))
#define TS(s) (s)
#else
#define K(v)  (v)
#define KX(v) (v)
#define TS(s) (s)
#endif
#define N_HOLES    12  // COLS x ROWS
#define ROUND_S    45.0f
#define N_LEVELS   15
#define N_PART     90
#define N_POP      6
#define N_FIRE     14
#define N_REED     28
#define RISE_S     0.16f  // out of the water
#define DIVE_S     0.20f  // back into the water
#define BONK_S     0.60f
#define KISS_S     0.90f
#define BOOM_S     0.60f
#define FRENZY_S   4.0f
#define SLEEP_P    1.6f   // sleepy frog: one eye cycle
#define SLEEP_OPEN 0.65f  // ... with the eyes open this long at the end
#define INTRO_S    2.6f
#define TAU        6.2831853f

typedef enum {
    F_GREEN,
    F_HELMET,
    F_GOLD,
    F_BOMB,
    F_SLEEPY,
    F_PRINCE,
    F_FLY,
    F_TYPES
} ftype_t;
typedef enum {
    H_EMPTY,
    H_RISE,
    H_UP,
    H_DIVE,
    H_BONK,
    H_KISS,
    H_BOOM
} hstate_t;
typedef enum {
    ST_TITLE,
    ST_INTRO,
    ST_PLAY,
    ST_END
} wstate_t;

typedef struct {
    uint8_t state, type;
    bool helmet;          // the helmet is still on
    bool demo;            // a frog of the title screen
    float t;              // time in this state, s
    float age;            // time since it came up, s
    float stay;           // time it stays up
    float look, look_to;  // pupils: -1 left .. 1 right
    float blink;          // time to the next blink
    float sleep_ph;       // sleepy frog: the start of its eye cycle
    float cool;           // empty hole: the time before a new frog can come
} hole_t;

typedef struct {
    float x, y, vx, vy, life, decay, grav;
    uint16_t c;
    uint8_t size;
} part_t;
typedef struct {
    char text[24];
    float x, y, life;
    uint16_t c;
    uint8_t scale;
} pop_t;

static wstate_t s_state;
static hole_t s_h[N_HOLES];
static part_t s_part[N_PART];
static pop_t s_pop[N_POP];
static int s_level = 1, s_sel = 1, s_unlocked = 1;
static uint32_t s_best[N_LEVELS + 1];
static int s_score, s_hearts, s_combo, s_best_combo, s_hits, s_end_stars;
static bool s_end_fail, s_new_best;
static float s_time_left, s_spawn_t, s_frenzy, s_state_t, s_t, s_shake, s_heart_flash;
static float s_mallet_t = 9, s_mx, s_my;
static int s_ox, s_oy;
static int s_press_hole = -1;  // a touch that started on a prince: a tap or a kiss
static int64_t s_last;
static bool s_hiss_on;
static float s_croak_t;
// 2 PLAYERS: the values of each player; the globals above hold the values of player s_cur while it acts
// (pl_load / pl_save), so the rules of one player are the same code as the rules of 1 PLAYER.
typedef struct {
    int score, combo, best_combo, hits, press_hole;
    float frenzy, spawn_t, croak_t, heart_flash, mallet_t, mx, my;
    uint32_t rng;    // the frogs of this half: the same seed for both
    bool down;       // the touch of this half (the touch points)
    float tx0, ty0;  // where it came down
    int64_t t0;
} pl_t;
static bool s_two;  // 2 PLAYERS on one board
static pl_t s_pl[2];
static int s_cur;       // the player whose values are in the globals now
static uint32_t s_rng;  // (the rng of player s_cur)

// ---------------------------------------------------------------- helpers

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() % 10007) / 10006.0f;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

// the random numbers of the frogs (spawn): 2 PLAYERS takes them from the seed of the player (the same frogs in both
// halves); 1 PLAYER from esp_random as before
static uint32_t frog_rnd(void)
{
    if (!s_two) {
        return esp_random();
    }
    s_rng = s_rng * 1664525u + 1013904223u;
    return s_rng >> 8;
}
static float gfrand(float a, float b)
{
    return a + (b - a) * (float)(frog_rnd() % 10007) / 10006.0f;
}
static int girand(int n)
{
    return (int)(frog_rnd() % (uint32_t)n);
}

// 2 PLAYERS: the player who has a hole (0 = the left half, 1 = the right half); -1 = any player
static int hole_owner(int i)
{
    return (i % COLS) >= COLS / 2;
}
#if BOARD_BAR_SCREEN
#define BAND_L 300  // 2 PLAYERS: a touch at x < BAND_L is player 1, at x >= BAND_R player 2
#define BAND_R 340
#elif BOARD_ROUND
#define BAND_L (SCR_W * 42 / 100)
#define BAND_R (SCR_W * 58 / 100)
#else
#define BAND_L KX(130)
#define BAND_R KX(190)
#endif
static int half_of(int x)
{
    return x < BAND_L ? 0 : (x >= BAND_R ? 1 : -1);
}

// the middle x of the half of player p (2 PLAYERS), or of the screen
static int half_mid(int p)
{
    return s_two ? (p ? SCR_W * 3 / 4 : SCR_W / 4) : SCR_W / 2;
}

#if BOARD_BAR_SCREEN
// 2 PLAYERS: 3 columns in each half, 70 px apart; the outer ones 110 px from the short ends (the hands hold them), the
// inner ones 70 px from the middle (with the band, 90 px = 4.8 sd of a thumb from the other half)
static const int16_t X2[COLS] = {110, 180, 250, 390, 460, 530};
static int hole_x(int i)
{
    return s_two ? X2[i % COLS] : 66 + (i % COLS) * 102;
}

// the water line of the hole (the frog comes out here)
static int hole_y(int i)
{
    return i < COLS ? 90 : 148;
}

// far row: a little smaller (the far frog is 52 x 50 px to touch = 6.9 x 6.7 mm, the near one 64 x 64)
static float hole_s(int i)
{
    return i < COLS ? 0.82f : 1.0f;
}
#elif BOARD_ROUND
// the round pond: 3 rows of 4 pads in the wide middle of the circle, 0.2 D apart (2 PLAYERS: 2 in each half)
static int hole_x(int i)
{
    static const int8_t X1[COLS] = {20, 40, 60, 80}, X2[COLS] = {15, 33, 67, 85};
    return SCR_W * (s_two ? X2[i % COLS] : X1[i % COLS]) / 100;
}
static int hole_y(int i)
{
    static const int8_t Y[ROWS] = {43, 58, 73};
    return SCR_H * Y[i / COLS] / 100;
}
static float hole_s(int i)
{
    static const float S[ROWS] = {0.72f, 0.84f, 0.95f}, S2[ROWS] = {0.80f, 0.88f, 0.96f};
    return s_two ? S2[i / COLS] * RF * 0.84f : S[i / COLS] * RF * 0.92f;  // (2 PLAYERS: closer pads, smaller)
}
#else
// 3 rows of 4: a frog is 46 (far) to 61 px (near) wide, the pads are 80 px apart
// 2 PLAYERS: 2 columns in each half, 56 px apart; the inner ones 60 px from the middle (with the band, 90 px = 4 sd of
// a thumb on the AMOLED); the frogs at least 0.8 (51 px to touch = 5.7 mm on the AMOLED)
static const int16_t X2[COLS] = {KX(44), KX(100), KX(220), KX(276)};
static int hole_x(int i)
{
    return s_two ? X2[i % COLS] : KX(40) + (i % COLS) * KX(80);
}

static int hole_y(int i)
{
    static const int16_t Y[ROWS] = {K(104), K(160), K(220)};
    return Y[i / COLS];
}

static float hole_s(int i)
{
    static const float S[ROWS] = {0.72f, 0.84f, 0.95f}, S2[ROWS] = {0.80f, 0.88f, 0.96f};
    return (s_two ? S2[i / COLS] : S[i / COLS]) * K(2) / 2;
}
#endif
static int pad_rx(void)
{
    return s_two ? K(30) : PAD_RX;
}
#if BOARD_ROUND
static void hud_round(bool two);
#endif

// 2 PLAYERS: the values of player p into the globals, and back
static void pl_load(int p)
{
    const pl_t *q = &s_pl[p];
    s_cur = p;
    s_score = q->score;
    s_combo = q->combo;
    s_best_combo = q->best_combo;
    s_hits = q->hits;
    s_press_hole = q->press_hole;
    s_frenzy = q->frenzy;
    s_spawn_t = q->spawn_t;
    s_croak_t = q->croak_t;
    s_heart_flash = q->heart_flash;
    s_mallet_t = q->mallet_t;
    s_mx = q->mx;
    s_my = q->my;
    s_rng = q->rng;
}

static void pl_save(void)
{
    pl_t *q = &s_pl[s_cur];
    q->score = s_score;
    q->combo = s_combo;
    q->best_combo = s_best_combo;
    q->hits = s_hits;
    q->press_hole = s_press_hole;
    q->frenzy = s_frenzy;
    q->spawn_t = s_spawn_t;
    q->croak_t = s_croak_t;
    q->heart_flash = s_heart_flash;
    q->mallet_t = s_mallet_t;
    q->mx = s_mx;
    q->my = s_my;
    q->rng = s_rng;
}

// level settings: the time between frogs, the time a frog stays, frogs up at once
static float lv_interval(int L)
{
    float v = 1.25f * powf(0.93f, (float)(L - 1));
    return v < 0.42f ? 0.42f : v;
}

static float lv_stay(int L)
{
    float v = 2.0f * powf(0.94f, (float)(L - 1));
    return v < 0.75f ? 0.75f : v;
}

static int lv_max_up(int L)
{
    return L <= 1 ? 2 : L <= 3 ? 3 : L <= 6 ? 4 : 5;
}

// the frog type that a level adds (F_GREEN = none)
static int lv_new_type(int L)
{
    static const int8_t NEW[8] = {0, F_GREEN, F_HELMET, F_GOLD, F_BOMB, F_SLEEPY, F_PRINCE, F_FLY};
    return L >= 1 && L <= 7 ? NEW[L] : -1;
}

// Target scores for 1, 2 and 3 stars. From test bots: 1 star is 35% (level 1) to 100%
// (level 15) of the score of a casual player (reaction 350-450 ms); 3 stars is 75% of the
// score of a very fast player. The frog types of a level change what is possible.
static const uint16_t STARS[N_LEVELS][3] = {
        {250, 480, 710},    {410, 760, 1110},   {690, 1100, 1510},  {460, 740, 1020},   {540, 960, 1380},
        {770, 1390, 2020},  {1840, 2810, 3780}, {1350, 2390, 3430}, {1900, 2880, 3860}, {1750, 3120, 4500},
        {2200, 3300, 4400}, {2590, 3540, 4500}, {2510, 3960, 5400}, {2580, 4650, 6730}, {2790, 4820, 6850},
};

static int lv_star(int L, int stars)
{
    if (L < 1) {
        L = 1;
    }
    if (L > N_LEVELS) {
        L = N_LEVELS;
    }
    return stars < 1 ? 0 : STARS[L - 1][(stars > 3 ? 3 : stars) - 1];
}

static int stars_for(int L, int score)
{
    int s = 0;
    while (s < 3 && score >= lv_star(L, s + 1)) {
        s++;
    }
    return s;
}

static bool sleepy_open(const hole_t *h)
{
    return fmodf(h->age + h->sleep_ph, SLEEP_P) > SLEEP_P - SLEEP_OPEN;
}

static void pop(const char *t, float x, float y, uint16_t c, int scale)
{
    int k = 0;
    for (int i = 1; i < N_POP; i++) {
        if (s_pop[i].life < s_pop[k].life) {
            k = i;
        }
    }
    pop_t *p = &s_pop[k];
    snprintf(p->text, sizeof(p->text), "%s", t);
    p->x = x;
    p->y = y;
    p->life = 1.0f;
    p->c = c;
    p->scale = (uint8_t)(BOARD_BAR_SCREEN && scale < 2 ? 2 : scale);  // (no size-1 text on the 3.49)
}

static void burst(float x, float y, int n, float v0, float v1, float grav, uint16_t c, int size)
{
    for (int k = 0; k < n; k++) {
        int best = 0;
        for (int i = 0; i < N_PART; i++) {
            if (s_part[i].life <= 0) {
                best = i;
                break;
            }
            if (s_part[i].life < s_part[best].life) {
                best = i;
            }
        }
        float a = frand(0, TAU), v = frand(v0, v1);
        s_part[best] =
                (part_t){x, y, fcos(a) * v, fsin(a) * v - v * 0.4f, 1.0f, frand(1.4f, 2.4f), grav, c, (uint8_t)size};
    }
}

static void splash(float x, float y, float k)
{
    burst(x, y, (int)(10 * k), 30, 110 * k, 380, rgb(210, 235, 255), 2);
    burst(x, y, (int)(5 * k), 20, 70 * k, 380, rgb(120, 190, 240), 3);
}

// ---------------------------------------------------------------- sound

static void voice(float f0, float f1, int ms, uint8_t wave, uint8_t vol, uint8_t lp, uint8_t hp, int delay_ms)
{
    audio_voice_t v = {
            .delay = (uint32_t)delay_ms * (AUDIO_SAMPLE_RATE / 1000),
            .dur = (uint32_t)ms * (AUDIO_SAMPLE_RATE / 1000),
            .f0 = f0,
            .f1 = f1,
            .wave = wave,
            .vol = vol,
            .attack_ms = 2,
            .shape = AUDIO_PERC,
            .lp = lp,
            .hp = hp,
    };
    audio_play(&v);
}

static void snd_bonk(void)
{
    voice(190, 55, 130, W_TRI, 85, 0, 0, 0);
    voice(2600, 700, 60, W_NOISE, 28, 160, 0, 0);
}

static void snd_croak(float pitch)
{
    voice(150 * pitch, 105 * pitch, 110, W_PULSE, 26, 110, 0, 0);
    voice(140 * pitch, 95 * pitch, 90, W_PULSE, 22, 100, 0, 130);
}

static void snd_splash(float k)
{
    voice(4200, 1200, (int)(160 * k), W_NOISE, (uint8_t)(18 + 10 * k), 200, 60, 0);
}

static void snd_plip(void)
{
    voice(950, 380, 70, W_SINE, 30, 0, 0, 0);
}

static void snd_clank(void)
{
    voice(1300, 1250, 160, W_SQUARE, 14, 0, 120, 0);
    voice(1950, 1900, 120, W_SQUARE, 10, 0, 140, 0);
}

static void snd_fizz(void)
{
    voice(3000, 300, 380, W_NOISE, 16, 140, 0, 0);
}

static void snd_kiss(void)
{
    voice(420, 900, 140, W_TRI, 50, 0, 0, 0);
    voice(900, 1200, 120, W_SINE, 30, 0, 0, 120);
}

// ---------------------------------------------------------------- frogs

static int frogs_up(int owner)
{
    int n = 0;
    for (int i = 0; i < N_HOLES; i++) {
        if (s_h[i].state != H_EMPTY && (owner < 0 || hole_owner(i) == owner)) {
            n++;
        }
    }
    return n;
}

static int pick_type(int L)
{
    static const float W[F_TYPES] = {1.0f, 0.25f, 0.12f, 0.18f, 0.18f, 0.12f, 0.08f};
    static const int8_t FROM[F_TYPES] = {1, 2, 3, 4, 5, 6, 7};
    float w[F_TYPES], sum = 0;
    for (int k = 0; k < F_TYPES; k++) {
        w[k] = L >= FROM[k] ? W[k] : 0;
        if (k == lv_new_type(L) && k != F_GREEN) {
            w[k] *= 2.2f;  // show the new frog often
        }
        if (k == F_FLY && s_frenzy > 0) {
            w[k] = 0;
        }
        sum += w[k];
    }
    float r = gfrand(0, sum);
    for (int k = 0; k < F_TYPES; k++) {
        if (r < w[k]) {
            return k;
        }
        r -= w[k];
    }
    return F_GREEN;
}

static void spawn(bool demo)
{
    int free[N_HOLES], n = 0;
    for (int k = 0; k < N_HOLES; k++) {
        // 2 PLAYERS: only the holes of player s_cur, player 2 in the mirrored order (the same pick = the mirror hole)
        int i = k;
        if (s_two) {
            int r = k / COLS, c = k % COLS;
            if (c >= COLS / 2) {
                continue;
            }
            i = r * COLS + (s_cur ? COLS - 1 - c : c);
        }
        if (s_h[i].state == H_EMPTY && s_h[i].cool <= 0) {
            free[n++] = i;
        }
    }
    if (!n) {
        return;
    }
    int i = free[girand(n)];
    hole_t *h = &s_h[i];
    int L = demo ? 3 : s_level;
    memset(h, 0, sizeof(*h));
    h->state = H_RISE;
    h->demo = demo;
    h->type = (uint8_t)(demo ? (girand(5) == 0 ? F_GOLD : F_GREEN) : pick_type(L));
    h->stay = lv_stay(L) * gfrand(0.85f, 1.15f);
    if (h->type == F_GOLD) {
        h->stay *= 0.6f;
    }
    if (h->type == F_SLEEPY && h->stay < 2.4f) {
        h->stay = 2.4f;  // at least one open time
    }
    if (h->type == F_PRINCE && h->stay < 1.8f) {
        h->stay = 1.8f;  // time for a kiss
    }
    if (s_frenzy > 0) {
        h->stay *= 0.85f;
    }
    h->helmet = h->type == F_HELMET;
    h->look = h->look_to = gfrand(-1, 1);
    h->blink = gfrand(0.8f, 2.5f);
    h->sleep_ph = gfrand(0, SLEEP_P - SLEEP_OPEN);
    if (!demo && girand(3) == 0) {
        snd_croak(h->type == F_GOLD ? 1.6f : gfrand(0.85f, 1.15f));
    }
}

static float frog_rise(const hole_t *h)
{
    switch (h->state) {
    case H_RISE:
        return clampf(h->t / RISE_S, 0, 1);
    case H_UP:
        return 1;
    case H_DIVE:
        return 1 - clampf(h->t / DIVE_S, 0, 1);
    case H_BONK:
        return h->t < 0.35f ? 1 : 1 - clampf((h->t - 0.35f) / (BONK_S - 0.35f), 0, 1);
    case H_KISS:
        return h->t < 0.6f ? 1 : 1 - clampf((h->t - 0.6f) / (KISS_S - 0.6f), 0, 1);
    case H_BOOM:
        return h->t < 0.25f ? 1 : 1 - clampf((h->t - 0.25f) / (BOOM_S - 0.25f), 0, 1);
    default:
        return 0;
    }
}

// a frog that can take a tap now
static bool frog_live(const hole_t *h)
{
    return (h->state == H_RISE || h->state == H_UP || h->state == H_DIVE) && frog_rise(h) > 0.35f && !h->demo;
}

// the frog under a touch, or -1: the near row first (it is drawn on top); owner >= 0: only the holes of that player
static int frog_at(int x, int y, int owner)
{
    for (int row = ROWS - 1; row >= 0; row--) {
        for (int c = 0; c < COLS; c++) {
            int i = row * COLS + c;
            const hole_t *h = &s_h[i];
            if (!frog_live(h) || (owner >= 0 && hole_owner(i) != owner)) {
                continue;
            }
            float s = hole_s(i), r = frog_rise(h);
            int cx = hole_x(i), by = hole_y(i);
            int top = by - (int)(48 * s * r) - K(6);
            if (x >= cx - 32 * s && x <= cx + 32 * s && y >= top && y <= by + K(10)) {
                return i;
            }
        }
    }
    return -1;
}

static float combo_mult(void)
{
    int c = s_combo > 10 ? 10 : s_combo;
    return 1.0f + c * 0.2f;
}

static void add_points(int base, float x, float y, uint16_t c)
{
    int pts = (int)(base * combo_mult() * (s_frenzy > 0 ? 2 : 1) + 0.5f);
    s_score += pts;
    char t[16];
    snprintf(t, sizeof(t), "+%d", pts);
    pop(t, x, y, c, s_combo >= 5 ? 2 : 1);
}

static void lose_heart(float x, float y)
{
    if (s_two) {
        // 2 PLAYERS has no hearts: the bomb or the prince costs 25 points
        s_score = s_score > 25 ? s_score - 25 : 0;
        pop("-25", x, y - 14, rgb(255, 110, 90), 2);
    } else if (s_hearts > 0) {
        s_hearts--;
    }
    s_heart_flash = 1.0f;
    s_combo = 0;
    s_shake = 1.0f;
    sfx_play(SFX_SHIELD_HIT);
}

static void start_end(bool fail)
{
    s_state = ST_END;
    s_state_t = 0;
    if (s_two) {
        s_end_fail = false;
        s_new_best = false;
        audio_drone(0, 0, 0, W_NOISE);
        s_hiss_on = false;
        sfx_play(SFX_WIN);
        return;
    }
    s_end_fail = fail;
    s_end_stars = fail ? 0 : stars_for(s_level, s_score);
    if (!fail && s_end_stars == 0) {
        s_end_fail = true;
    }
    s_new_best = false;
    if (s_level <= N_LEVELS && (uint32_t)s_score > s_best[s_level]) {
        s_best[s_level] = (uint32_t)s_score;
        s_new_best = true;
        char key[20];
        snprintf(key, sizeof(key), "whk_b%d", s_level);
        store_set(key, (uint32_t)s_score);
    }
    if (!s_end_fail && s_level + 1 > s_unlocked && s_level < N_LEVELS) {
        s_unlocked = s_level + 1;
        store_set("whk_lvl", (uint32_t)s_unlocked);
    }
    audio_drone(0, 0, 0, W_NOISE);
    s_hiss_on = false;
    sfx_play(s_end_fail ? SFX_GAME_OVER : SFX_WIN);
}

static void bonk(int i, int base, uint16_t col)
{
    hole_t *h = &s_h[i];
    float s = hole_s(i);
    int cx = hole_x(i), hy = hole_y(i) - (int)(36 * s);
    h->state = H_BONK;
    h->t = 0;
    add_points(base, cx, hy - 20, col);  // the multiplier counts the hits before this one
    s_combo++;
    s_hits++;
    if (s_combo > s_best_combo) {
        s_best_combo = s_combo;
    }
    burst(cx, hy - 6, 8, 40, 130, 200, rgb(255, 240, 120), 2);
    s_shake = 0.5f;
    snd_bonk();
    if (s_combo == 5 || s_combo == 10 || s_combo == 20) {
        char t[16];
        snprintf(t, sizeof(t), "COMBO %d!", s_combo);
        pop(t, half_mid(s_cur), 40, rgb(255, 220, 90), 2);
        sfx_play(SFX_COIN);
    }
}

// a short touch on a frog (or a tap that is not on a frog: the water)
static void whack(int i, int x, int y)
{
    hole_t *h = &s_h[i];
    float s = hole_s(i);
    int cx = hole_x(i), hy = hole_y(i) - (int)(36 * s);
    switch (h->type) {
    case F_HELMET:
        if (h->helmet) {
            h->helmet = false;
            if (h->state == H_DIVE) {
                h->state = H_UP;
                h->t = 0;
            }
            h->stay += 0.6f;
            add_points(5, cx, hy - 26, rgb(200, 210, 230));
            s_combo++;
            pop("CLANK!", cx, hy - 40, rgb(220, 230, 255), 1);
            burst(cx, hy - 14, 10, 60, 160, 300, rgb(180, 190, 210), 3);
            snd_clank();
            s_shake = 0.3f;
        } else {
            bonk(i, 15, rgb(160, 255, 140));
        }
        break;
    case F_GOLD:
        bonk(i, 40, rgb(255, 230, 80));
        burst(cx, hy, 16, 40, 180, 60, rgb(255, 220, 60), 2);
        sfx_play(SFX_STAR);
        break;
    case F_BOMB:
        h->state = H_BOOM;
        h->t = 0;
        lose_heart(cx, hy);
        burst(cx + 14 * s, hy + 12 * s, 24, 60, 260, 120, rgb(255, 160, 60), 3);
        burst(cx + 14 * s, hy + 12 * s, 14, 30, 140, -40, rgb(90, 90, 100), 4);
        pop("BOOM!", cx, hy - 30, rgb(255, 120, 60), 2);
        sfx_play(SFX_CRASH);
        break;
    case F_SLEEPY:
        if (sleepy_open(h)) {
            bonk(i, 20, rgb(160, 255, 220));
        } else {
            s_combo = 0;
            pop("SHH!", cx, hy - 30, rgb(190, 220, 255), 1);
            snd_plip();
        }
        break;
    case F_PRINCE:
        // a bonk on a prince: a heart
        h->state = H_BONK;
        h->t = 0;
        lose_heart(cx, hy);
        pop("NOT THE PRINCE!", cx, hy - 34, rgb(255, 120, 160), 1);
        snd_bonk();
        break;
    case F_FLY:
        bonk(i, 10, rgb(220, 255, 120));
        s_frenzy = FRENZY_S;
        pop("FRENZY x2!", half_mid(s_cur), 40, rgb(255, 120, 220), 2);
        sfx_play(SFX_POWERUP);
        break;
    default:
        bonk(i, 10, rgb(170, 255, 150));
        break;
    }
    (void)x;
    (void)y;
}

static void kiss(int i)
{
    hole_t *h = &s_h[i];
    float s = hole_s(i);
    int cx = hole_x(i), hy = hole_y(i) - (int)(36 * s);
    h->state = H_KISS;
    h->t = 0;
    add_points(50, cx, hy - 26, rgb(255, 150, 200));
    s_combo++;
    s_hits++;
    if (s_combo > s_best_combo) {
        s_best_combo = s_combo;
    }
    pop("MWAH!", cx, hy - 42, rgb(255, 120, 180), 2);
    burst(cx, hy - 10, 18, 20, 90, -60, rgb(255, 110, 170), 3);
    burst(cx, hy - 10, 10, 30, 120, 0, rgb(255, 240, 160), 2);
    snd_kiss();
}

static void water_tap(int x, int y)
{
    s_combo = 0;
    if (y > WATER_Y) {
        splash((float)x, (float)y, 0.6f);
    }
    snd_plip();
}

// ---------------------------------------------------------------- game flow

static void clear_holes(void)
{
    memset(s_h, 0, sizeof(s_h));
}

static void start_level(int L)
{
    s_level = L < 1 ? 1 : L > N_LEVELS ? N_LEVELS : L;
    s_state = ST_INTRO;
    s_state_t = 0;
    s_score = 0;
    s_hearts = 3;
    s_combo = s_best_combo = s_hits = 0;
    s_time_left = ROUND_S;
    s_spawn_t = 0.3f;
    s_frenzy = 0;
    s_press_hole = -1;
    s_mallet_t = 9;
    s_heart_flash = 0;
    s_croak_t = 0;
    clear_holes();
    if (s_two) {
        // the same seed for both halves: the same frogs at the same times
        uint32_t seed = esp_random() | 1u;
        s_rng = seed;
        s_cur = 0;
        pl_save();
        s_cur = 1;
        pl_save();
        s_pl[0].down = s_pl[1].down = false;
        pl_load(0);
    }
}

// the holes of owner (-1: all) for dt; returns true while a bomb frog of them is up (its hiss)
static bool update_holes(float dt, int owner)
{
    bool hiss = false;
    for (int i = 0; i < N_HOLES; i++) {
        hole_t *h = &s_h[i];
        if (owner >= 0 && hole_owner(i) != owner) {
            continue;
        }
        if (h->state == H_EMPTY) {
            if (h->cool > 0) {
                h->cool -= dt;
            }
            continue;
        }
        h->t += dt;
        h->age += dt;
        // eyes: blink and look around
        h->blink -= dt;
        if (h->blink < -0.12f) {
            h->blink = frand(1.2f, 3.0f);
        }
        h->look += (h->look_to - h->look) * clampf(dt * 10, 0, 1);
        if (frand(0, 1) < dt * 1.4f) {
            h->look_to = frand(-1, 1);
        }
        float s = hole_s(i);
        int cx = hole_x(i), by = hole_y(i);
        switch (h->state) {
        case H_RISE:
            if (h->t >= RISE_S) {
                h->state = H_UP;
                h->t = 0;
                splash(cx, by, 0.5f * s);
            }
            break;
        case H_UP:
            if (h->t >= h->stay) {
                h->state = H_DIVE;
                h->t = 0;
            }
            break;
        case H_DIVE:
            if (h->t >= DIVE_S) {
                // it went away
                splash(cx, by, 0.8f * s);
                snd_splash(0.6f);
                if (!h->demo) {
                    if (h->type == F_BOMB) {
                        burst(cx, by - 4, 8, 10, 50, -50, rgb(140, 140, 150), 3);
                        snd_fizz();
                    } else if (h->type != F_PRINCE) {
                        if (s_combo >= 3) {
                            pop("MISSED", cx, by - 40, rgb(160, 170, 200), 1);
                        }
                        s_combo = 0;
                    }
                }
                h->state = H_EMPTY;
                h->cool = 0.4f;
            }
            break;
        case H_BONK:
            if (h->t >= BONK_S) {
                splash(cx, by, s);
                snd_splash(0.8f);
                h->state = H_EMPTY;
                h->cool = 0.35f;
            }
            break;
        case H_KISS:
            if (h->t >= KISS_S) {
                h->state = H_EMPTY;
                h->cool = 0.35f;
            }
            break;
        case H_BOOM:
            if (h->t >= BOOM_S) {
                splash(cx, by, s);
                h->state = H_EMPTY;
                h->cool = 0.5f;
            }
            break;
        default:
            break;
        }
        if (h->type == F_BOMB && !h->demo && (h->state == H_RISE || h->state == H_UP || h->state == H_DIVE)) {
            hiss = true;
        }
    }
    return hiss;
}

static void hiss_set(bool hiss)
{
    if (hiss != s_hiss_on) {
        s_hiss_on = hiss;
        audio_drone(0, hiss ? 7000 : 0, hiss ? 5 : 0, W_NOISE);
    }
}

static void update_looks(float dt)
{
    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        p->life -= p->decay * dt;
        p->vy += p->grav * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
    }
    for (int i = 0; i < N_POP; i++) {
        if (s_pop[i].life > 0) {
            s_pop[i].life -= dt * 0.9f;
            s_pop[i].y -= dt * 18;
        }
    }
    s_shake -= dt * 4;
    if (s_shake < 0) {
        s_shake = 0;
    }
    s_ox = s_shake > 0 ? (int)frand(-2.5f * s_shake, 2.5f * s_shake) : 0;
    s_oy = s_shake > 0 ? (int)frand(-1.5f * s_shake, 1.5f * s_shake) : 0;
    s_heart_flash -= dt * 2;
    if (s_heart_flash < 0) {
        s_heart_flash = 0;
    }
    s_mallet_t += dt;
    for (int q = 0; q < 2 && s_two; q++) {
        s_pl[q].heart_flash = s_pl[q].heart_flash > dt * 2 ? s_pl[q].heart_flash - dt * 2 : 0;
        s_pl[q].mallet_t += dt;
    }
}

static void whack_init(void)
{
    s_unlocked = (int)store_get("whk_lvl", 1);
    if (s_unlocked < 1) {
        s_unlocked = 1;
    }
    if (s_unlocked > N_LEVELS) {
        s_unlocked = N_LEVELS;
    }
    for (int L = 1; L <= N_LEVELS; L++) {
        char key[20];
        snprintf(key, sizeof(key), "whk_b%d", L);
        s_best[L] = store_get(key, 0);
    }
    // (the level of the title is saved, so a start does not always show LEVEL 1)
    s_sel = (int)store_get("whk_sel", 1);
    if (s_sel < 1) {
        s_sel = 1;
    }
    if (s_sel > s_unlocked) {
        s_sel = s_unlocked;
    }
    s_state = ST_TITLE;
}

// back to the title (the choice of the mode and the level): from the end card and the panel
static void go_title(void)
{
    s_state = ST_TITLE;
    s_two = false;
    s_sel = s_level < s_unlocked ? s_level : s_unlocked;
    s_press_hole = -1;
    s_frenzy = 0;
    clear_holes();
    audio_drone(0, 0, 0, W_NOISE);  // (the hiss of a bomb frog stops)
    s_hiss_on = false;
}

// ---- the items of the settings panel (sysui.h): THE TITLE (a hold of 1 s in a level; one tap on the end card) and
// RESTART (a hold of 1 s: the level again, in the same mode)
enum {
    KI_TITLE2,
    KI_TITLE,
    KI_RESTART
};
static const pitem_t WHACK_ITEMS[] = {
        {PI_ACT2, KI_TITLE2, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT, KI_TITLE, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT2, KI_RESTART, 0, 0, {"RESTART", "מההתחלה"}, NULL, NULL},
};

static bool whack_item_shown(int id)
{
    if (s_state == ST_TITLE) {
        return false;  // (the title shows the choice of the mode)
    }
    if (id == KI_RESTART) {
        return s_state != ST_END;
    }
    return (id == KI_TITLE) == (s_state == ST_END);
}

static void whack_item_set(int id, int v)
{
    (void)v;
    if (id == KI_RESTART) {
        start_level(s_level);
        return;
    }
    go_title();
    sfx_play(SFX_BACK);
}

static const pitems_t WHACK_PANEL = {
        WHACK_ITEMS, sizeof WHACK_ITEMS / sizeof WHACK_ITEMS[0], whack_item_shown, NULL, whack_item_set, NULL, NULL};

static void whack_enter(int64_t now)
{
    sysui_panel_items(&WHACK_PANEL);
    s_last = now;
    s_two = false;
    s_state = ST_TITLE;
    s_state_t = 0;
    s_press_hole = -1;
    s_mallet_t = 9;
    s_frenzy = 0;
    s_hiss_on = false;
    clear_holes();
    for (int i = 0; i < N_PART; i++) {
        s_part[i].life = 0;
    }
    for (int i = 0; i < N_POP; i++) {
        s_pop[i].life = 0;
    }
}

static void whack_leave(void)
{
    audio_drone(0, 0, 0, W_NOISE);
    s_hiss_on = false;
}

#if BOARD_BAR_SCREEN
// title: the buttons (PLAY and 2 PLAYERS side by side, 44 px = 5.9 mm high)
#define PLAY_X 182  // (the self-test point 320, 110 of main/apps.json is on PLAY)
#define PLAY_Y 106
#define PLAY_W 140
#define PLAY_H 44
#define TWO_X  330
#define SEL_Y  64
#define SEL_T  6  // the touch areas of < and >: SEL_Y - SEL_T .. SEL_Y + SEL_B (42 px = 5.6 mm)
#define SEL_B  36
#define SEL_L0 170
#define SEL_R0 400
#define SEL_TW 70
// end screen: the buttons
#define END_Y  118
#define END_H  44
#define END_X0 150  // RETRY, NEXT, MENU
#define END_X1 285
#define END_X2 420
#define END_W  120
#elif BOARD_UI_TABLET
#define PLAY_X 64
#define PLAY_Y 192
#define PLAY_W 260
#define PLAY_H 75
#define TWO_X  340
#define SEL_Y  135
#define SEL_T  15
#define SEL_B  48
#define SEL_L0 48
#define SEL_R0 432
#define SEL_TW 160
#define END_Y  264
#define END_H  66
#define END_X0 88
#define END_X1 248
#define END_X2 408
#define END_W  144
#elif BOARD_ROUND
// title: < LEVEL n > and its stars, PLAY and 2 PLAYERS side by side (0.30 D x 0.12 D = 13 x 5.3 mm on the 1.75C);
// the end card: RETRY, NEXT, MENU in one row (0.22 D x 0.11 D)
#define PLAY_X (SCR_W * 19 / 100)
#define PLAY_Y (SCR_H * 49 / 100)
#define PLAY_W (SCR_W * 30 / 100)
#define PLAY_H (SCR_H * 12 / 100)
#define TWO_X  (SCR_W * 51 / 100)
#define SEL_Y  (SCR_H * 31 / 100)
#define SEL_T  (SCR_H * 2 / 100)
#define SEL_B  (SCR_H * 11 / 100)
#define SEL_L0 (SCR_W * 12 / 100)
#define SEL_R0 (SCR_W * 64 / 100)
#define SEL_TW (SCR_W * 24 / 100)
#define END_Y  (SCR_H * 62 / 100)
#define END_H  (SCR_H * 11 / 100)
#define END_X0 (SCR_W * 13 / 100)
#define END_X1 (SCR_W * 39 / 100)
#define END_X2 (SCR_W * 65 / 100)
#define END_W  (SCR_W * 22 / 100)
#else
// title: PLAY and 2 PLAYERS side by side, 50 px high (5.6 mm on the AMOLED), in the circle of the Watcher zoom
#define PLAY_X 32  // (the self-test point 160, 152 of main/apps.json is on PLAY)
#define PLAY_Y 128
#define PLAY_W 130
#define PLAY_H 50
#define TWO_X  170
#define SEL_Y  90
#define SEL_T  10  // the touch areas of < and > (42 px = 4.7 mm on the AMOLED)
#define SEL_B  32
#define SEL_L0 24
#define SEL_R0 216
#define SEL_TW 80
// end screen: in the circle of the Watcher zoom
#define END_Y  176
#define END_H  44
#define END_X0 44
#define END_X1 124
#define END_X2 204
#define END_W  72
#endif

// a touch comes down at (x, y) for player s_cur (2 PLAYERS: only the frogs of its half): a bonk at the first point
static void press_down(int x, int y)
{
    s_mx = (float)x;
    s_my = (float)y;
    s_mallet_t = 0;
    int i = frog_at(x, y, s_two ? s_cur : -1);
    s_press_hole = -1;
    if (i < 0) {
        water_tap(x, y);
    } else if (s_h[i].type == F_PRINCE) {
        s_press_hole = i;  // wait: a tap bonks, a long touch kisses
    } else {
        whack(i, x, y);
    }
}

// the end of a touch that came down on a prince: a short one bonks it, a long one (350 ms, still) kisses it
static void press_end(bool long_touch)
{
    if (s_press_hole < 0) {
        return;
    }
    int i = s_press_hole;
    s_press_hole = -1;
    if (!frog_live(&s_h[i]) || s_h[i].type != F_PRINCE) {
        return;
    }
    if (long_touch) {
        kiss(i);
    } else {
        whack(i, (int)s_mx, (int)s_my);
    }
}

// 2 PLAYERS: the touch points, each in its half (the band in the middle takes none). Each half has its own touch: a
// new point bonks at once; a lift or a hold ends a touch on a prince. Two people can tap at the same time.
static void read_halves(int64_t now)
{
    int16_t px[INPUT_MAX_POINTS], py[INPUT_MAX_POINTS];
    int n = input_points(px, py, INPUT_MAX_POINTS);
    bool got[2] = {false, false};
    int gx[2] = {0, 0}, gy[2] = {0, 0};
    for (int k = 0; k < n; k++) {
        int x, y;
        gfx_touch_to_logical(px[k], py[k], &x, &y);
        int h = half_of(x);
        if (h < 0 || y < HUD_H || got[h]) {
            continue;  // (two fingers in one half: the first one)
        }
        got[h] = true;
        gx[h] = x;
        gy[h] = y;
    }
    for (int q = 0; q < 2; q++) {
        pl_t *pl = &s_pl[q];
        pl_load(q);
        if (got[q] && !pl->down) {
            pl->down = true;
            pl->tx0 = (float)gx[q];
            pl->ty0 = (float)gy[q];
            pl->t0 = now;
            press_down(gx[q], gy[q]);
        } else if (got[q]) {
            if (s_press_hole >= 0 && now - pl->t0 >= LONG_PRESS_MS && fabsf(gx[q] - pl->tx0) < 16 &&
                fabsf(gy[q] - pl->ty0) < 16) {
                press_end(true);
            }
        } else if (pl->down) {
            pl->down = false;
            press_end(false);
        }
        pl_save();
    }
}

static void whack_input(const input_event_t *ev)
{
    int x = ev->x, y = ev->y;
    if (s_state == ST_TITLE) {
        if (ev->kind != IN_TAP) {
            return;
        }
        if (y >= PLAY_Y && y < PLAY_Y + PLAY_H &&
            ((x >= PLAY_X && x < PLAY_X + PLAY_W) || (x >= TWO_X && x < TWO_X + PLAY_W))) {
            s_two = x >= TWO_X;
            clear_holes();
            if (store_get("whk_sel", 1) != (uint32_t)s_sel) {
                store_set("whk_sel", (uint32_t)s_sel);
            }
            start_level(s_sel);
            tune_play(TUNE_WHACK);
        } else if (y >= SEL_Y - SEL_T && y < SEL_Y + SEL_B) {
            if (x >= SEL_L0 && x < SEL_L0 + SEL_TW && s_sel > 1) {
                s_sel--;
                sfx_play(SFX_TICK);
            } else if (x >= SEL_R0 && x < SEL_R0 + SEL_TW && s_sel < s_unlocked) {
                s_sel++;
                sfx_play(SFX_TICK);
            }
        }
        return;
    }
    if (s_state == ST_END) {
        if (ev->kind != IN_TAP || s_state_t < 0.8f || y < END_Y - 4) {
            return;
        }
        if (x >= END_X0 && x < END_X0 + END_W) {
            start_level(s_level);  // play again
            tune_play(TUNE_WHACK);
        } else if (x >= END_X1 && x < END_X1 + END_W && !s_two && !s_end_fail && s_level < N_LEVELS) {
            s_sel = s_level + 1;
            store_set("whk_sel", (uint32_t)s_sel);
            start_level(s_level + 1);
            sfx_play(SFX_GO);
        } else if (x >= END_X2 && x < END_X2 + END_W) {
            go_title();
            sfx_play(SFX_CLICK);
        }
        return;
    }
    if (s_state != ST_PLAY || s_two) {
        return;  // (2 PLAYERS reads the touch points: read_halves)
    }
    switch (ev->kind) {
    case IN_DOWN:
        if (y < HUD_H) {
            return;
        }
        press_down(x, y);
        break;
    case IN_TAP:
        press_end(false);
        break;
    case IN_LONG:
        press_end(true);
        break;
    case IN_UP:
        break;
    default:
        break;
    }
}

// the frogs of player s_cur come up (1 PLAYER: all of them); the frenzy and its croaks
static void play_tick(float dt)
{
    if (s_frenzy > 0) {
        s_frenzy -= dt;
    }
    s_spawn_t -= dt * (s_frenzy > 0 ? 3.0f : 1.0f);
    int max_up = lv_max_up(s_level);
    if (s_two && max_up > 3) {
        max_up = 3;  // (6 holes in a half)
    }
    max_up += s_frenzy > 0 ? 2 : 0;
    if (s_spawn_t <= 0 && frogs_up(s_two ? s_cur : -1) < max_up) {
        spawn(false);
        s_spawn_t = lv_interval(s_level) * gfrand(0.8f, 1.2f);
    }
    if (s_frenzy > 0) {
        s_croak_t -= dt;
        if (s_croak_t <= 0) {
            s_croak_t = 0.3f;
            snd_croak(frand(0.8f, 1.5f));
        }
    }
}

static void whack_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }
    s_t += dt;
    s_state_t += dt;

    switch (s_state) {
    case ST_TITLE:
        // frogs for the look: they come and go
        s_spawn_t -= dt;
        if (s_spawn_t <= 0) {
            s_spawn_t = frand(0.6f, 1.4f);
            if (frogs_up(-1) < 3) {
                spawn(true);
            }
        }
        hiss_set(update_holes(dt, -1));
        break;
    case ST_INTRO:
        if (s_state_t >= INTRO_S) {
            s_state = ST_PLAY;
            s_state_t = 0;
        }
        break;
    case ST_PLAY: {
        s_time_left -= dt;
        if (s_two) {
            read_halves(now);
            bool hiss = false;
            for (int q = 0; q < 2; q++) {
                pl_load(q);
                play_tick(dt);
                hiss |= update_holes(dt, q);
                pl_save();
            }
            hiss_set(hiss);
        } else {
            play_tick(dt);
            hiss_set(update_holes(dt, -1));
        }
        if (s_hearts <= 0) {
            start_end(true);
        } else if (s_time_left <= 0) {
            s_time_left = 0;
            start_end(false);
        }
        break;
    }
    case ST_END:
        hiss_set(update_holes(dt, -1));
        break;
    }
    update_looks(dt);
}

// ---------------------------------------------------------------- drawing: the pond

static void line(float x0, float y0, float x1, float y1, int t, uint16_t c)
{
    float dx = x1 - x0, dy = y1 - y0;
    int n = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy)) / 2 + 1;
    for (int i = 0; i <= n; i++) {
        float f = (float)i / n;
        gfx_fill_rect((int)(x0 + dx * f) - t / 2, (int)(y0 + dy * f) - t / 2, t, t, c);
    }
}

static uint16_t mix(int r0, int g0, int b0, int r1, int g1, int b1, int k, int n)
{
    return rgb((uint8_t)(r0 + (r1 - r0) * k / n), (uint8_t)(g0 + (g1 - g0) * k / n), (uint8_t)(b0 + (b1 - b0) * k / n));
}

// the colour of the water at a row (the same as draw_pond)
static uint16_t water_col(int y)
{
    int k = y - WATER_Y;
    k = k < 0 ? 0 : k > SCR_H - WATER_Y ? SCR_H - WATER_Y : k;
    return mix(190, 110, 120, 18, 62, 78, k, SCR_H - WATER_Y);
}

static void draw_pond(void)
{
    // sky: sunset
    for (int y = 0; y < WATER_Y; y += 4) {
        gfx_fill_rect(0, y, SCR_W, 4, mix(70, 36, 110, 255, 150, 90, y, WATER_Y));
    }
    gfx_fill_circle(SUN_X, WATER_Y - K(8), K(20), rgb(255, 180, 110));
    gfx_fill_circle(SUN_X, WATER_Y - K(8), K(15), rgb(255, 225, 150));
    // the far shore with reeds
    for (int x = 0; x < SCR_W; x += 8) {
        int top = WATER_Y - K(10) + (int)(fsin(x * 0.021f) * K(3) + fsin(x * 0.07f) * 2);
        gfx_fill_rect(x, top, 8, WATER_Y + 2 - top, rgb(36, 58, 52));
    }
    for (int i = 0; i < N_REED; i++) {
        int x = 10 + i * 23 + (i * 37) % 11;
        int h = K(14 + (i * 13) % 12);
        int sway = (int)(fsin(s_t * 1.3f + i) * 1.5f);
        gfx_fill_rect(x, WATER_Y - h, 2, h, rgb(40, 70, 50));
        if (i % 3 != 1) {
            gfx_fill_rect(x - 1 + sway, WATER_Y - h - K(6), K(4), K(8), rgb(110, 70, 40));
        }
    }
    // water: the sky in it near the shore, darker in front
    for (int y = WATER_Y; y < SCR_H; y += 4) {
        int k = y - WATER_Y;
        gfx_fill_rect(0, y, SCR_W, 4, mix(190, 110, 120, 18, 62, 78, k, SCR_H - WATER_Y));
    }
    // the sun on the water
    for (int j = 0; j < 9; j++) {
        int y = WATER_Y + 3 + j * K(5);
        int w = K(22 - j * 2) + (int)(fsin(s_t * 3 + j) * 4);
        if (w > 2) {
            gfx_fill_rect(SUN_X - w / 2 + (int)(fsin(s_t * 2 + j * 1.7f) * 3), y, w, 2, rgb(255, 200, 140));
        }
    }
    // ripples that move slowly
    for (int i = 0; i < 26; i++) {
        float fx = fmodf(i * 97.0f + s_t * (6 + (i % 4) * 3), (float)SCR_W + 40) - 20;
        int y = WATER_Y + 8 + (i * 29) % (SCR_H - WATER_Y - 12);
        gfx_fill_rect((int)fx, y, 10 + i % 7, 1, rgb(120, 170, 190));
    }
    // fireflies
    for (int i = 0; i < N_FIRE; i++) {
        float x = 30 + i * 44 + fsin(s_t * 0.7f + i * 2.1f) * 18;
        float y = WATER_Y - K(30) + K((i * 17) % 40) + fsin(s_t * 1.1f + i) * 8;
        float g = fsin(s_t * 2.3f + i * 1.9f);
        if (g > 0.2f) {
            gfx_fill_rect((int)x - 1, (int)y - 1, 4, 4, rgb(120, 110, 40));
            gfx_fill_rect((int)x, (int)y, 2, 2, rgb(255, 250, 150));
        }
    }
}

static void draw_pad(int i)
{
    float s = hole_s(i);
    int cx = hole_x(i) + s_ox, by = hole_y(i) + s_oy;
    int rx = (int)(pad_rx() * s), ry = (int)(12 * s);
    gfx_fill_ellipse(cx + 3, by + 4, rx, ry, rgb(16, 46, 50));  // shadow
    gfx_fill_ellipse(cx, by + 2, rx, ry, rgb(60, 150, 70));     // the pad
    gfx_fill_ellipse(cx - (int)(10 * s), by - 1, (int)(24 * s), (int)(5 * s), rgb(100, 190, 90));
    // the notch of the lily pad: a small V from its front edge
    int ny = by + 2 + ry - (int)(9 * s);
    gfx_spike(cx + rx / 2 - (int)(4 * s), ny, (int)(9 * s), (int)(9 * s), water_col(ny + (int)(5 * s)));
    // the dark water where the frog comes out
    gfx_fill_ellipse(cx, by, (int)(27 * s), (int)(7 * s), rgb(14, 40, 52));
}

// the front lip of the hole, over the bottom of the frog
static void draw_lip(int i)
{
    float s = hole_s(i);
    int cx = hole_x(i) + s_ox, by = hole_y(i) + s_oy;
    int rx = (int)(27 * s), ry = (int)(7 * s);
    for (int dy = 0; dy <= ry; dy++) {
        float f = 1.0f - (float)(dy * dy) / (float)(ry * ry);
        int w = f > 0 ? (int)(rx * sqrtf(f)) : 0;
        gfx_fill_rect(cx - w, by + dy, 2 * w + 1, 1, rgb(14, 40, 52));
    }
    gfx_fill_rect(cx - rx + 4, by, 2 * rx - 8, 1, rgb(150, 200, 220));  // the water line
}

// ---------------------------------------------------------------- drawing: frogs

typedef struct {
    uint16_t body, dark, belly;
} fcol_t;

static fcol_t frog_colors(int type)
{
    switch (type) {
    case F_GOLD:
        return (fcol_t){rgb(255, 205, 50), rgb(200, 130, 20), rgb(255, 245, 190)};
    case F_BOMB:
        return (fcol_t){rgb(80, 160, 80), rgb(40, 100, 50), rgb(180, 220, 150)};
    case F_SLEEPY:
        return (fcol_t){rgb(100, 180, 165), rgb(50, 120, 110), rgb(200, 235, 220)};
    case F_PRINCE:
        return (fcol_t){rgb(120, 210, 90), rgb(60, 140, 50), rgb(215, 245, 170)};
    case F_FLY:
        return (fcol_t){rgb(160, 215, 60), rgb(95, 150, 30), rgb(225, 250, 160)};
    default:
        return (fcol_t){rgb(90, 200, 70), rgb(40, 125, 40), rgb(200, 240, 150)};
    }
}

static void small_star(int x, int y, uint16_t c)
{
    gfx_fill_rect(x - 3, y, 7, 1, c);
    gfx_fill_rect(x, y - 3, 1, 7, c);
    gfx_fill_rect(x - 1, y - 1, 3, 3, c);
}

// fx, fy: the bottom middle of the frog; s: scale
static void draw_frog_at(int fx, int fy, float s, const hole_t *h, int type, bool helmet, int64_t now)
{
    fcol_t c = frog_colors(type);
    bool bonked = h && (h->state == H_BONK || h->state == H_BOOM);
    bool kissed = h && h->state == H_KISS;
    int hy = fy - (int)(30 * s);  // head middle
    // body and legs
    gfx_fill_ellipse(fx, fy - (int)(14 * s), (int)(22 * s), (int)(16 * s), c.body);
    gfx_fill_ellipse(fx, fy - (int)(10 * s), (int)(14 * s), (int)(10 * s), c.belly);
    gfx_fill_ellipse(fx - (int)(17 * s), fy - (int)(4 * s), (int)(6 * s), (int)(4 * s), c.dark);
    gfx_fill_ellipse(fx + (int)(17 * s), fy - (int)(4 * s), (int)(6 * s), (int)(4 * s), c.dark);
    // head
    gfx_fill_ellipse(fx, hy, (int)(21 * s), (int)(12 * s), c.body);
    // eyes on top
    int ey = hy - (int)(9 * s), ex = (int)(10 * s);
    int er = (int)(7 * s), wr = (int)(5 * s);
    for (int k = -1; k <= 1; k += 2) {
        int x = fx + k * ex;
        gfx_fill_circle(x, ey, er, c.body);
        gfx_fill_circle(x, ey, wr, rgb(255, 255, 255));
        if (bonked) {
            // dizzy eyes: an X
            for (int d = -3; d <= 3; d++) {
                gfx_fill_rect(x + (int)(d * s) - 1, ey + (int)(d * s) - 1, 2, 2, rgb(30, 30, 40));
                gfx_fill_rect(x + (int)(d * s) - 1, ey - (int)(d * s) - 1, 2, 2, rgb(30, 30, 40));
            }
            continue;
        }
        if (kissed) {
            // happy eyes: closed arcs
            gfx_fill_rect(x - wr + 1, ey, 2 * wr - 1, (int)(2 * s) + 1, rgb(40, 40, 50));
            continue;
        }
        float look = h ? h->look : 0;
        int pr = (int)(2.5f * s) + 1;
        gfx_fill_circle(x + (int)(look * 2.4f * s), ey + (int)(1 * s), pr, rgb(25, 25, 35));
        gfx_fill_rect(x + (int)(look * 2.4f * s) - 1, ey - 1, 1, 1, rgb(255, 255, 255));
        // lids: a blink, or a sleepy frog
        int lid = 0;
        if (h && h->blink < 0) {
            lid = 2 * wr;
        }
        if (type == F_SLEEPY && h && !sleepy_open(h)) {
            lid = 2 * wr;
        } else if (type == F_SLEEPY) {
            lid = (int)(wr * 0.6f);
        }
        if (type == F_BOMB) {
            lid = lid > wr - 1 ? lid : wr - 1;  // a grumpy look
        }
        if (lid > 0) {
            gfx_fill_rect(x - wr, ey - wr, 2 * wr + 1, lid, c.body);
        }
    }
    // mouth
    if (bonked) {
        gfx_fill_ellipse(fx, hy + (int)(4 * s), (int)(4 * s), (int)(3 * s), rgb(80, 20, 30));
    } else if (kissed) {
        // a heart for a mouth
        gfx_fill_circle(fx - (int)(2 * s), hy + (int)(3 * s), (int)(2 * s) + 1, rgb(255, 80, 120));
        gfx_fill_circle(fx + (int)(2 * s), hy + (int)(3 * s), (int)(2 * s) + 1, rgb(255, 80, 120));
    } else {
        int w = (int)(11 * s);
        for (int i = -w; i <= w; i++) {
            int y = hy + (int)(4 * s) - (i * i) / (int)(14 * s + 1);
            gfx_fill_rect(fx + i, y, 1, 2, c.dark);
        }
    }
    // cheeks
    gfx_fill_ellipse(fx - (int)(14 * s), hy + (int)(3 * s), (int)(3 * s) + 1, (int)(2 * s), rgb(255, 150, 150));
    gfx_fill_ellipse(fx + (int)(14 * s), hy + (int)(3 * s), (int)(3 * s) + 1, (int)(2 * s), rgb(255, 150, 150));

    // things that some frogs have
    if (helmet) {
        gfx_fill_ellipse(fx, hy - (int)(12 * s), (int)(12 * s), (int)(7 * s), rgb(150, 160, 175));
        gfx_fill_rect(fx - (int)(13 * s), hy - (int)(9 * s), (int)(26 * s), (int)(3 * s) + 1, rgb(110, 120, 135));
        gfx_spike(fx - (int)(2 * s), hy - (int)(26 * s), (int)(5 * s) + 1, (int)(8 * s), rgb(200, 205, 215));
        gfx_fill_rect(fx - (int)(6 * s), hy - (int)(16 * s), (int)(4 * s), (int)(2 * s), rgb(230, 235, 245));
    }
    if (type == F_PRINCE) {
        int cy = hy - (int)(15 * s);
        uint16_t gold = rgb(255, 210, 60);
        gfx_fill_rect(fx - (int)(9 * s), cy, (int)(18 * s), (int)(5 * s), gold);
        for (int k = -1; k <= 1; k++) {
            gfx_spike(fx + k * (int)(7 * s) - (int)(3 * s), cy - (int)(7 * s), (int)(6 * s), (int)(7 * s), gold);
        }
        gfx_fill_rect(fx - 1, cy + (int)(2 * s) - 1, 3, 3, rgb(230, 40, 80));
    }
    if (type == F_BOMB && !(h && h->state == H_BOOM)) {
        int bx = fx + (int)(18 * s), by = fy - (int)(14 * s);
        gfx_fill_circle(bx, by, (int)(9 * s), rgb(30, 30, 40));
        gfx_fill_circle(bx - (int)(3 * s), by - (int)(3 * s), (int)(2 * s), rgb(120, 120, 140));
        gfx_fill_rect(bx + (int)(3 * s), by - (int)(12 * s), 2, (int)(5 * s), rgb(160, 120, 70));
        if ((now / 70) & 1) {
            small_star(bx + (int)(4 * s), by - (int)(14 * s), rgb(255, 220, 80));
        } else {
            gfx_fill_rect(bx + (int)(3 * s), by - (int)(15 * s), 3, 3, rgb(255, 120, 40));
        }
        // the frog holds it
        gfx_fill_ellipse(fx + (int)(10 * s), fy - (int)(12 * s), (int)(5 * s), (int)(4 * s), c.dark);
    }
    if (type == F_FLY && !bonked) {
        float a = now / 1000.0f;
        int x = fx + (int)(fcos(a * 7) * 24 * s), y = hy - (int)(18 * s) + (int)(fsin(a * 11) * 7 * s);
        gfx_fill_circle(x, y, 2, rgb(20, 20, 20));
        if ((now / 40) & 1) {
            gfx_fill_rect(x - 4, y - 3, 3, 2, rgb(220, 240, 255));
            gfx_fill_rect(x + 2, y - 3, 3, 2, rgb(220, 240, 255));
        }
    }
    if (type == F_GOLD && !bonked) {
        float a = now / 300.0f;
        small_star(fx + (int)(fcos(a) * 24 * s), hy - (int)(4 * s) + (int)(fsin(a) * 12 * s), rgb(255, 255, 200));
    }
    if (type == F_SLEEPY && h && !sleepy_open(h) && !bonked) {
        int zy = hy - (int)(22 * s) - (int)(fmodf(h->age, 1.0f) * 10);
        gfx_text(fx + (int)(14 * s), zy, "Z", 1, rgb(220, 230, 255));
    }
    if (bonked) {
        // stars around the head, and a bump
        gfx_fill_circle(fx + (int)(4 * s), hy - (int)(13 * s), (int)(4 * s), rgb(255, 150, 140));
        float a = now / 120.0f;
        for (int k = 0; k < 3; k++) {
            float b = a + k * TAU / 3;
            small_star(fx + (int)(fcos(b) * 18 * s), hy - (int)(18 * s) + (int)(fsin(b) * 5 * s), rgb(255, 235, 90));
        }
    }
}

static void draw_frog(int i, int64_t now)
{
    const hole_t *h = &s_h[i];
    float r = frog_rise(h);
    if (r <= 0) {
        return;
    }
    float s = hole_s(i);
    int cx = hole_x(i) + s_ox, by = hole_y(i) + s_oy;
    int full = (int)(50 * s);
    int fy = by + (int)(full * (1 - r));
    // a bonked frog shakes a little
    if (h->state == H_BONK && h->t < 0.3f) {
        cx += (int)(fsin(h->t * 60) * 2);
    }
    gfx_clip_bottom(by + 1);
    draw_frog_at(cx, fy, s, h, h->type, h->helmet, now);
    if (h->state == H_BOOM && h->t < 0.3f) {
        int rr = (int)((10 + h->t * 120) * s);
        gfx_fill_circle(cx + (int)(14 * s), by - (int)(26 * s), rr, rgb(255, 200, 90));
        gfx_fill_circle(cx + (int)(14 * s), by - (int)(26 * s), rr * 2 / 3, rgb(255, 250, 200));
    }
    gfx_clip_reset();
}

// ---------------------------------------------------------------- drawing: the rest

static void draw_parts(void)
{
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        gfx_fill_rect((int)p->x + s_ox, (int)p->y + s_oy, K(p->size), K(p->size), p->c);
    }
}

static void draw_pops(void)
{
    for (int i = 0; i < N_POP; i++) {
        const pop_t *p = &s_pop[i];
        if (p->life <= 0) {
            continue;
        }
#if BOARD_ROUND
        {
            const kfont_t *f = p->scale >= 3 ? &KF_TITLE : p->scale == 2 ? &KF_BIG : &KF_TEXT;
            int tw = ui_text_w(f, p->text), cx = (int)p->x;
            if (cx - tw / 2 < SCR_W / 8) {
                cx = SCR_W / 8 + tw / 2;
            }
            if (cx + tw / 2 > SCR_W * 7 / 8) {
                cx = SCR_W * 7 / 8 - tw / 2;
            }
            int by = (int)p->y + f->asc;
            ui_text_c(f, cx + 1, by + 1, p->text, rgb(0, 0, 0));
            ui_text_c(f, cx, by, p->text, p->life > 0.3f ? p->c : rgb(150, 150, 160));
            continue;
        }
#endif
        int w = gfx_text_width(p->text, TS(p->scale));
        int x = (int)p->x - w / 2;
        if (x < 2) {
            x = 2;
        }
        if (x + w > SCR_W - 2) {
            x = SCR_W - 2 - w;
        }
        gfx_text(x + 1, (int)p->y + 1, p->text, TS(p->scale), rgb(0, 0, 0));
        gfx_text(x, (int)p->y, p->text, TS(p->scale), p->life > 0.3f ? p->c : rgb(150, 150, 160));
    }
}

static void draw_mallet(float mx, float my, float mt)
{
    if (mt > 0.22f) {
        return;
    }
    float k = clampf(mt / 0.07f, 0, 1);  // fast down, then it stays a moment
    int x = (int)mx, y = (int)my - K(6) - (int)((1 - k) * K(22));
    line((float)x + K(6), (float)y - K(6), (float)x + K(30), (float)y - K(40), K(4), rgb(150, 100, 50));
    gfx_fill_rect(x - K(16), y - K(12), K(32), K(14), rgb(180, 110, 60));
    gfx_fill_rect(x - K(16), y - K(12), K(32), K(3), rgb(220, 160, 100));
    gfx_fill_rect(x - K(18), y - K(13), K(4), K(16), rgb(120, 70, 40));
    gfx_fill_rect(x + K(14), y - K(13), K(4), K(16), rgb(120, 70, 40));
    if (k >= 1 && mt < 0.15f) {
        for (int j = 0; j < 6; j++) {
            float a = j * TAU / 6;
            gfx_fill_rect(x + (int)(fcos(a) * K(22)) - 1, y + K(4) + (int)(fsin(a) * K(8)) - 1, K(3), K(3),
                          rgb(255, 255, 220));
        }
    }
}

// a five-point star: a scan-line fill of its 10 corners
static void fill_star(int cx, int cy, int r, uint16_t c)
{
    float px[10], py[10];
    for (int k = 0; k < 10; k++) {
        float a = -TAU / 4 + k * TAU / 10;
        float rr = (k & 1) ? r * 0.45f : (float)r;
        px[k] = cx + fcos(a) * rr;
        py[k] = cy + fsin(a) * rr;
    }
    for (int y = cy - r; y <= cy + r; y++) {
        float xs[10];
        int n = 0;
        float fy = y + 0.5f;
        for (int k = 0; k < 10; k++) {
            int j = (k + 1) % 10;
            if ((py[k] <= fy && py[j] > fy) || (py[j] <= fy && py[k] > fy)) {
                xs[n++] = px[k] + (fy - py[k]) / (py[j] - py[k]) * (px[j] - px[k]);
            }
        }
        for (int a = 1; a < n; a++) {
            for (int b = a; b > 0 && xs[b] < xs[b - 1]; b--) {
                float t = xs[b];
                xs[b] = xs[b - 1];
                xs[b - 1] = t;
            }
        }
        for (int a = 0; a + 1 < n; a += 2) {
            int x0 = (int)(xs[a] + 0.5f), x1 = (int)(xs[a + 1] + 0.5f);
            if (x1 > x0) {
                gfx_fill_rect(x0, y, x1 - x0, 1, c);
            }
        }
    }
}

static void heart(int x, int y, uint16_t c)
{
    gfx_fill_circle(x - 3, y, 3, c);
    gfx_fill_circle(x + 3, y, 3, c);
    for (int j = 0; j < 6; j++) {
        gfx_fill_rect(x - 6 + j, y + 1 + j, 13 - 2 * j, 1, c);
    }
}

#if BOARD_BAR_SCREEN
static void draw_hud(void)
{
    gfx_darken_rect(0, 0, SCR_W, HUD_H, 1);
    char t[32];
    snprintf(t, sizeof(t), "%d", s_score);
    gfx_text(6, 3, t, 2, rgb(255, 255, 255));
    if (s_combo >= 2) {
        snprintf(t, sizeof(t), "x%.1f COMBO %d", (double)combo_mult(), s_combo);
        gfx_text(6 + gfx_text_width("00000", 2) + 6, 3, t, 2, rgb(255, 220, 90));
    }
    int sec = (int)ceilf(s_time_left);
    snprintf(t, sizeof(t), "LEVEL %d  %d:%02d", s_level, sec / 60, sec % 60);
    gfx_text_center_in(236, 200, 3, t, 2, sec <= 10 ? rgb(255, 120, 100) : rgb(230, 235, 255));
    // stars that this score has
    int st = stars_for(s_level, s_score);
    for (int k = 0; k < 3; k++) {
        small_star(452 + k * 12, 9, k < st ? rgb(255, 220, 60) : rgb(90, 90, 110));
    }
    for (int k = 0; k < 3; k++) {
        bool on = k < s_hearts;
        uint16_t c = on ? rgb(255, 70, 90) : rgb(70, 60, 80);
        if (!on && s_heart_flash > 0 && k == s_hearts) {
            c = rgb(255, 255, 255);
        }
        heart(572 + k * 22, 8, c);
    }
    // the time bar
    int w = (int)(SCR_W * clampf(s_time_left / ROUND_S, 0, 1));
    gfx_fill_rect(0, HUD_H - 2, w, 2, sec <= 10 ? rgb(255, 90, 80) : rgb(120, 220, 140));
    if (s_frenzy > 0) {
        uint16_t c = ((int)(s_t * 10) & 1) ? rgb(255, 110, 220) : rgb(255, 220, 80);
        gfx_frame_rect(0, HUD_H, SCR_W, SCR_H - HUD_H, 3, c);
        gfx_text_center_in(0, SCR_W, HUD_H + 4, "FRENZY x2", 2, c);
    }
}
#else
static void draw_hud(void)
{
#if BOARD_ROUND
    hud_round(false);
    return;
#endif
    gfx_darken_rect(0, 0, SCR_W, HUD_H, 1);
    char t[32];
    snprintf(t, sizeof(t), "%d", s_score);
    gfx_text(K(6), K(4), t, TS(2), rgb(255, 255, 255));
    if (s_combo >= 2) {
        snprintf(t, sizeof(t), "x%.1f", (double)combo_mult());
        gfx_text(K(6) + gfx_text_width("00000", TS(2)) + K(6), K(8), t, TS(1), rgb(255, 220, 90));
    }
    int sec = (int)ceilf(s_time_left);
    snprintf(t, sizeof(t), "L%d %d:%02d", s_level, sec / 60, sec % 60);
    gfx_text_center_in(KX(116), KX(92), K(8), t, TS(1), sec <= 10 ? rgb(255, 120, 100) : rgb(230, 235, 255));
    int st = stars_for(s_level, s_score);
    for (int k = 0; k < 3; k++) {
        small_star(KX(214) + k * K(12), K(10), k < st ? rgb(255, 220, 60) : rgb(90, 90, 110));
    }
    for (int k = 0; k < 3; k++) {
        bool on = k < s_hearts;
        uint16_t c = on ? rgb(255, 70, 90) : rgb(70, 60, 80);
        if (!on && s_heart_flash > 0 && k == s_hearts) {
            c = rgb(255, 255, 255);
        }
        heart(SCR_W - K(54) + k * K(20), K(8), c);
    }
    int w = (int)(SCR_W * clampf(s_time_left / ROUND_S, 0, 1));
    gfx_fill_rect(0, HUD_H - K(2), w, K(2), sec <= 10 ? rgb(255, 90, 80) : rgb(120, 220, 140));
    if (s_frenzy > 0) {
        uint16_t c = ((int)(s_t * 10) & 1) ? rgb(255, 110, 220) : rgb(255, 220, 80);
        gfx_frame_rect(0, HUD_H, SCR_W, SCR_H - HUD_H, 3, c);
        gfx_text_center_in(0, SCR_W, HUD_H + K(4), "FRENZY x2", TS(1), c);
    }
}
#endif

// 2 PLAYERS: the colors of the players, the middle band, the HUD
static uint16_t pcol(int q)
{
    return q ? rgb(255, 150, 210) : rgb(120, 220, 255);
}

#if BOARD_ROUND
// the round HUD on the top arc: the score in the middle, the stars at its left, the hearts at its right, the level and
// the time under it, the time bar at the lower edge of the arc; the frenzy: a ring of light round the pond
static void rtext(const kfont_t *f, int cx, int base, const char *t, uint16_t c)
{
    ui_text_c(f, cx + 1, base + 1, t, rgb(0, 0, 0));
    ui_text_c(f, cx, base, t, c);
}
static void hud_round(bool two)
{
    int D = SCR_W, cx = D / 2;
    gfx_darken_rect(0, 0, SCR_W, HUD_H, 1);
    char t[32];
    int sec = (int)ceilf(s_time_left);
    if (two) {
        for (int q = 0; q < 2; q++) {
            snprintf(t, sizeof(t), "%d", s_pl[q].score);
            mf_text_oc(&MF_N28, q ? D * 66 / 100 : D * 34 / 100, D * 105 / 1000, t, pcol(q), rgb(0, 0, 0), 1, 0);
            if (s_pl[q].frenzy > 0) {
                uint16_t c = ((int)(s_t * 10) & 1) ? rgb(255, 110, 220) : rgb(255, 220, 80);
                rtext(&KF_TEXT, q ? D * 70 / 100 : D * 30 / 100, D * 21 / 100, "FRENZY x2", c);
            }
        }
        snprintf(t, sizeof(t), "L%d %d:%02d", s_level, sec / 60, sec % 60);
        rtext(&KF_LABEL, cx, D * 9 / 100, t, sec <= 10 ? rgb(255, 120, 100) : rgb(230, 235, 255));
    } else {
        snprintf(t, sizeof(t), "%d", s_score);
        mf_text_oc(&MF_N28, cx, D * 95 / 1000, t, rgb(255, 255, 255), rgb(0, 0, 0), 1, 0);
        int st = stars_for(s_level, s_score);
        for (int k = 0; k < 3; k++) {
            fill_star(D * 26 / 100 + k * K(15), D * 10 / 100, K(6), k < st ? rgb(255, 220, 60) : rgb(90, 90, 110));
        }
        for (int k = 0; k < 3; k++) {
            bool on = k < s_hearts;
            uint16_t c = on ? rgb(255, 70, 90) : rgb(70, 60, 80);
            if (!on && s_heart_flash > 0 && k == s_hearts) {
                c = rgb(255, 255, 255);
            }
            heart(D * 66 / 100 + k * K(15), D * 10 / 100, c);
        }
        snprintf(t, sizeof(t), s_combo >= 2 ? "L%d  %d:%02d  x%.1f" : "L%d  %d:%02d", s_level, sec / 60, sec % 60,
                 (double)combo_mult());
        rtext(&KF_LABEL, cx, D * 135 / 1000, t, sec <= 10 ? rgb(255, 120, 100) : rgb(230, 235, 255));
        if (s_frenzy > 0) {
            uint16_t c = ((int)(s_t * 10) & 1) ? rgb(255, 110, 220) : rgb(255, 220, 80);
            ui_ring(cx, SCR_H / 2, D / 2 - 4, 6, c, 220);
            rtext(&KF_BIG, cx, D * 22 / 100, "FRENZY x2", c);
        }
    }
    int bw = D * 70 / 100, w = (int)(bw * clampf(s_time_left / ROUND_S, 0, 1));
    gfx_fill_rect(cx - bw / 2, HUD_H - K(2), w, K(2), sec <= 10 ? rgb(255, 90, 80) : rgb(120, 220, 140));
}
#endif

static void draw_band(void)
{
    gfx_darken_rect(BAND_L, WATER_Y, BAND_R - BAND_L, SCR_H - WATER_Y, 1);
    for (int y = WATER_Y + 4; y < SCR_H; y += 10) {
        gfx_fill_rect(SCR_W / 2 - 1, y, 2, 5, rgb(150, 200, 220));
    }
}

static void draw_hud2(void)
{
#if BOARD_ROUND
    hud_round(true);
    return;
#endif
    gfx_darken_rect(0, 0, SCR_W, HUD_H, 1);
    char t[32];
#if BOARD_BAR_SCREEN
    const int sx0 = 6, sx1 = SCR_W - 6;
#elif BOARD_UI_TABLET
    const int sx0 = 9, sx1 = SCR_W - 9;
#else
    const int sx0 = 56, sx1 = 264;  // (in the circle of the Watcher zoom)
#endif
    for (int q = 0; q < 2; q++) {
        const pl_t *pl = &s_pl[q];
        snprintf(t, sizeof(t), "%d", pl->score);
        int w = gfx_text_width(t, TS(2)), x = q ? sx1 - w : sx0;
        gfx_text(x, BOARD_BAR_SCREEN ? 3 : K(4), t, TS(2), pcol(q));
#if BOARD_BAR_SCREEN
        if (pl->combo >= 2) {
            snprintf(t, sizeof(t), "x%.1f", (double)(1.0f + (pl->combo > 10 ? 10 : pl->combo) * 0.2f));
            int cw = gfx_text_width(t, 2);
            gfx_text(q ? x - 8 - cw : x + w + 8, 3, t, 2, rgb(255, 220, 90));
        }
#endif
        if (pl->frenzy > 0) {
            uint16_t c = ((int)(s_t * 10) & 1) ? rgb(255, 110, 220) : rgb(255, 220, 80);
            gfx_frame_rect(q ? SCR_W / 2 : 0, HUD_H, SCR_W / 2, SCR_H - HUD_H, 3, c);
            gfx_text_center_in(q ? SCR_W / 2 : 0, SCR_W / 2, HUD_H + K(4), "FRENZY x2", BOARD_BAR_SCREEN ? 2 : TS(1),
                               c);
        }
    }
    int sec = (int)ceilf(s_time_left);
#if BOARD_BAR_SCREEN
    snprintf(t, sizeof(t), "LEVEL %d  %d:%02d", s_level, sec / 60, sec % 60);
    gfx_text_center_in(220, 200, 3, t, 2, sec <= 10 ? rgb(255, 120, 100) : rgb(230, 235, 255));
#else
    snprintf(t, sizeof(t), "L%d %d:%02d", s_level, sec / 60, sec % 60);
    gfx_text_center_in(KX(116), KX(92), K(8), t, TS(1), sec <= 10 ? rgb(255, 120, 100) : rgb(230, 235, 255));
#endif
    int w = (int)(SCR_W * clampf(s_time_left / ROUND_S, 0, 1));
    gfx_fill_rect(0, HUD_H - K(2), w, K(2), sec <= 10 ? rgb(255, 90, 80) : rgb(120, 220, 140));
}

static void button(int x, int y, int w, int h, const char *label, uint16_t c);

// the end card of 2 PLAYERS: the winner, the two scores (each under its half), RETRY and MENU
static void draw_end2(int x0, int y0, int w, int h)
{
    int s0 = s_pl[0].score, s1 = s_pl[1].score, win = s0 > s1 ? 0 : (s1 > s0 ? 1 : -1);
    gfx_darken_rect(x0, y0, w, h, 2);
    gfx_frame_rect(x0, y0, w, h, 2, win < 0 ? rgb(255, 220, 80) : pcol(win));
    gfx_text_center_in(x0, w, y0 + K(8), win == 0 ? "PLAYER 1 WINS!" : (win == 1 ? "PLAYER 2 WINS!" : "DRAW!"), TS(3),
                       win < 0 ? rgb(255, 230, 90) : pcol(win));
    char t[40];
    for (int q = 0; q < 2; q++) {
        int hx = q ? x0 + w / 2 : x0, hw = w / 2;
        gfx_text_center_in(hx, hw, y0 + (BOARD_BAR_SCREEN ? 36 : K(44)), q ? "PLAYER 2" : "PLAYER 1",
                           BOARD_BAR_SCREEN ? 2 : TS(1), pcol(q));
        snprintf(t, sizeof(t), "%d", s_pl[q].score);
        gfx_text_center_in(hx, hw, y0 + (BOARD_BAR_SCREEN ? 54 : K(58)), t, TS(3),
                           q == win ? rgb(255, 255, 255) : pcol(q));
        snprintf(t, sizeof(t), "HITS %d", s_pl[q].hits);
        gfx_text_center_in(hx, hw, y0 + (BOARD_BAR_SCREEN ? 78 : K(90)), t, BOARD_BAR_SCREEN ? 2 : TS(1),
                           rgb(190, 200, 230));
    }
    if (s_state_t > 0.8f) {
        button(END_X0, END_Y, END_W, END_H, "RETRY", rgb(60, 80, 140));
        button(END_X2, END_Y, END_W, END_H, "MENU", rgb(90, 60, 110));
    }
}

static const char *type_name(int t)
{
    static const char *const N[F_TYPES] = {"GREEN FROG",  "HELMET FROG", "GOLDEN FROG", "BOMB FROG",
                                           "SLEEPY FROG", "PRINCE FROG", "FLY FROG"};
    return N[t % F_TYPES];
}

static const char *type_rule(int t)
{
    static const char *const R[F_TYPES] = {
            "TAP THE FROGS!",         "TAP IT TWICE",         "FAST - A BIG BONUS",  "DO NOT TAP IT!",
            "TAP WHEN EYES ARE OPEN", "NO TAP! HOLD TO KISS", "TAP IT FOR A FRENZY",
    };
    return R[t % F_TYPES];
}

static void button(int x, int y, int w, int h, const char *label, uint16_t c)
{
#if BOARD_ROUND
    ui_rbox(x, y, w, h, h / 3, c, rgb(255, 255, 255), 2);
    ui_text_c(ui_text_w(&KF_BIG, label) <= w - 10 ? &KF_BIG : &KF_TEXT, x + w / 2, y + h / 2 + 9, label,
              rgb(255, 255, 255));
    return;
#endif
    gfx_fill_rect(x, y, w, h, c);
    gfx_frame_rect(x, y, w, h, 2, rgb(255, 255, 255));
    gfx_text_center_in(x, w, y + (h - 7 * TS(2)) / 2, label, TS(2), rgb(255, 255, 255));
}

// the title: PLAY (1 PLAYER) and 2 PLAYERS (one board, two halves: a blue and a pink frog face on the button)
static void draw_play_buttons(int64_t now)
{
    int pulse = (int)(fabsf(fsin(now / 300.0f)) * 30);
    button(PLAY_X, PLAY_Y, PLAY_W, PLAY_H, "PLAY", rgb(40, (uint8_t)(140 + pulse), 70));
#if BOARD_ROUND
    {
        // (a blue and a pink half with a straight seam in the middle)
        int r = PLAY_H / 3, hw = PLAY_W / 2;
        ui_rbox(TWO_X, PLAY_Y, PLAY_W, PLAY_H, r, rgb(150, 50, 110), rgb(255, 255, 255), 2);
        ui_rrect(TWO_X + 2, PLAY_Y + 2, 2 * r, PLAY_H - 4, r - 2, rgb(40, 90, 150));
        gfx_fill_rect(TWO_X + 2 + r, PLAY_Y + 2, hw - r - 2, PLAY_H - 4, rgb(40, 90, 150));
        ui_text_c(ui_text_w(&KF_BIG, "2 PLAYERS") <= PLAY_W - 10 ? &KF_BIG : &KF_TEXT, TWO_X + hw,
                  PLAY_Y + PLAY_H / 2 + 9, "2 PLAYERS", rgb(255, 255, 255));
        return;
    }
#endif
    gfx_fill_rect(TWO_X, PLAY_Y, PLAY_W / 2, PLAY_H, rgb(40, 90, 150));
    gfx_fill_rect(TWO_X + PLAY_W / 2, PLAY_Y, PLAY_W - PLAY_W / 2, PLAY_H, rgb(150, 50, 110));
    gfx_frame_rect(TWO_X, PLAY_Y, PLAY_W, PLAY_H, 2, rgb(255, 255, 255));
    gfx_text_center_in(TWO_X, PLAY_W, PLAY_Y + (PLAY_H - 7 * TS(2)) / 2, "2 PLAYERS", TS(2), rgb(255, 255, 255));
}

#if BOARD_BAR_SCREEN
static void draw_intro(int64_t now)
{
    gfx_darken_rect(120, 30, 400, 120, 2);
    gfx_frame_rect(120, 30, 400, 120, 2, rgb(120, 220, 140));
    char t[24];
    snprintf(t, sizeof(t), "LEVEL %d", s_level);
    gfx_text_center_in(120, 400, 40, t, 3, rgb(255, 255, 255));
    int nt = lv_new_type(s_level);
    if (nt > F_GREEN) {
        hole_t demo = {0};
        demo.look = fsin(now / 400.0f);
        demo.blink = 1;
        demo.age = now / 1000.0f;
        draw_frog_at(176, 140, 1.0f, &demo, nt, nt == F_HELMET, now);
        gfx_text(222, 74, "NEW:", 2, rgb(140, 255, 160));
        gfx_text(222 + gfx_text_width("NEW: ", 2), 74, type_name(nt), 2, rgb(255, 230, 120));
        gfx_text(222, 96, type_rule(nt), 2, rgb(255, 255, 255));
    } else {
        snprintf(t, sizeof(t), "1 STAR: %d", lv_star(s_level, 1));
        gfx_text_center_in(120, 400, 78, t, 2, rgb(255, 230, 120));
        gfx_text_center_in(120, 400, 100, s_level == 1 ? "TAP THE FROGS!" : "FASTER FROGS NOW", 2, rgb(255, 255, 255));
    }
    float left = INTRO_S - s_state_t;
    const char *go = left > 1.6f ? "" : left > 0.6f ? "READY" : "GO!";
    if (go[0]) {
        gfx_text_center_in(120, 400, 128, go, 2, rgb(120, 255, 140));
    }
    if (s_two) {
        // 2 PLAYERS: the name of each player on its half (out of the box)
        gfx_text_center_in(0, 120, 60, "P1", 4, pcol(0));
        gfx_text_center_in(520, 120, 60, "P2", 4, pcol(1));
        gfx_text_center_in(0, 120, 100, "LEFT", 2, pcol(0));
        gfx_text_center_in(520, 120, 100, "RIGHT", 2, pcol(1));
    }
}

static void draw_end(int64_t now)
{
    if (s_two) {
        draw_end2(120, 24, 400, 140);
        return;
    }
    gfx_darken_rect(120, 24, 400, 140, 2);
    gfx_frame_rect(120, 24, 400, 140, 2, s_end_fail ? rgb(255, 110, 100) : rgb(255, 220, 80));
    const char *title = s_hearts <= 0 ? "NO HEARTS LEFT" : (s_end_fail ? "TRY AGAIN" : "LEVEL CLEAR!");
    gfx_text_center_in(120, 400, 29, title, 3, s_end_fail ? rgb(255, 140, 120) : rgb(255, 230, 90));
    // the stars, big
    for (int k = 0; k < 3; k++) {
        bool on = k < s_end_stars && s_state_t > 0.3f + k * 0.25f;
        int x = 288 + k * 32, y = 66;
        fill_star(x + 1, y + 1, 13, rgb(0, 0, 0));
        fill_star(x, y, 13, on ? rgb(255, 220, 60) : rgb(80, 80, 100));
    }
    char t[40];
    snprintf(t, sizeof(t), "SCORE %d%s", s_score, s_new_best ? "  NEW BEST!" : "");
    gfx_text_center_in(120, 400, 84, t, 2, rgb(255, 255, 255));
    snprintf(t, sizeof(t), "HITS %d   BEST COMBO %d", s_hits, s_best_combo);
    gfx_text_center_in(120, 400, 101, t, 2, rgb(190, 200, 230));
    if (s_state_t > 0.8f) {
        button(END_X0, END_Y, END_W, END_H, "RETRY", rgb(60, 80, 140));
        if (!s_end_fail && s_level < N_LEVELS) {
            button(END_X1, END_Y, END_W, END_H, "NEXT", rgb(50, 150, 80));
        }
        button(END_X2, END_Y, END_W, END_H, "MENU", rgb(90, 60, 110));
    }
    (void)now;
}

static void draw_title(int64_t now)
{
    gfx_darken_rect(150, 4, 340, 166, 1);
    // the name: letters that jump like frogs
    const char *name = "WHACK";
    int w = gfx_text_width(name, 5), x0 = 320 - w / 2;
    for (int i = 0; name[i]; i++) {
        char ch[2] = {name[i], 0};
        float ph = fmodf(now / 700.0f + i * 0.35f, 1.0f);
        int jump = ph < 0.25f ? (int)(fsin(ph / 0.25f * 3.1416f) * 6) : 0;
        gfx_text(x0 + i * 30 + 2, 10 - jump + 2, ch, 5, rgb(0, 0, 0));
        gfx_text(x0 + i * 30, 10 - jump, ch, 5, hsv(90 + i * 18, 200, 240));
    }
    gfx_text_center_in(150, 340, 46, "BONK THE FROGS!", 2, rgb(255, 230, 200));
    // the level
    char t[32];
    snprintf(t, sizeof(t), "LEVEL %d", s_sel);
    gfx_text_center_in(240, 160, SEL_Y + 2, t, 2, rgb(255, 255, 255));
    if (s_sel > 1) {
        gfx_text(196, SEL_Y + 2, "<", 2, rgb(255, 230, 120));
    }
    if (s_sel < s_unlocked) {
        gfx_text(434, SEL_Y + 2, ">", 2, rgb(255, 230, 120));
    }
    int st = stars_for(s_sel, (int)s_best[s_sel]);
    for (int k = 0; k < 3; k++) {
        small_star(306 + k * 14, SEL_Y + 22, k < st ? rgb(255, 220, 60) : rgb(90, 90, 110));
    }
    // PLAY and 2 PLAYERS
    draw_play_buttons(now);
    if (s_best[s_sel]) {
        snprintf(t, sizeof(t), "BEST %lu", (unsigned long)s_best[s_sel]);
        gfx_text_center_in(150, 340, 154, t, 2, rgb(255, 230, 150));
    }
}
#else
#if BOARD_ROUND
static void intro_round(int64_t now)
{
    int D = SCR_W, cx = D / 2, x0 = D * 12 / 100, y0 = D * 24 / 100, w = D * 76 / 100, h = D * 48 / 100;
    gfx_darken_rect(x0, y0, w, h, 2);
    gfx_frame_rect(x0, y0, w, h, 2, rgb(120, 220, 140));
    char t[24];
    snprintf(t, sizeof(t), "LEVEL %d", s_level);
    rtext(&KF_TITLE, cx, D * 33 / 100, t, rgb(255, 255, 255));
    int nt = lv_new_type(s_level);
    if (nt > F_GREEN) {
        hole_t demo = {0};
        demo.look = fsin(now / 400.0f);
        demo.blink = 1;
        demo.age = now / 1000.0f;
        draw_frog_at(D * 27 / 100, D * 59 / 100, 0.9f * RF, &demo, nt, nt == F_HELMET, now);
        int tx = D * 61 / 100;
        rtext(&KF_LABEL, tx, D * 41 / 100, "NEW:", rgb(140, 255, 160));
        rtext(ui_text_w(&KF_BIG, type_name(nt)) < D * 44 / 100 ? &KF_BIG : &KF_TEXT, tx, D * 47 / 100, type_name(nt),
              rgb(255, 230, 120));
        rtext(ui_text_w(&KF_TEXT, type_rule(nt)) < D * 44 / 100 ? &KF_TEXT : &KF_LABEL, tx, D * 53 / 100, type_rule(nt),
              rgb(255, 255, 255));
    } else {
        snprintf(t, sizeof(t), "1 STAR: %d", lv_star(s_level, 1));
        rtext(&KF_BIG, cx, D * 45 / 100, t, rgb(255, 230, 120));
        rtext(&KF_TEXT, cx, D * 52 / 100, s_level == 1 ? "TAP THE FROGS!" : "FASTER FROGS NOW", rgb(255, 255, 255));
    }
    float left = INTRO_S - s_state_t;
    const char *go = left > 1.6f ? "" : left > 0.6f ? "READY" : "GO!";
    if (go[0]) {
        rtext(&KF_TITLE, cx, D * 69 / 100, go, rgb(120, 255, 140));
    }
    if (s_two) {
        rtext(&KF_TEXT, D * 31 / 100, D * 585 / 1000, "< PLAYER 1", pcol(0));
        rtext(&KF_TEXT, D * 69 / 100, D * 585 / 1000, "PLAYER 2 >", pcol(1));
    }
}
static void end_round(void)
{
    int D = SCR_W, cx = D / 2, x0 = D * 10 / 100, y0 = D * 20 / 100, w = D * 80 / 100, h = D * 56 / 100;
    char t[40];
    if (s_two) {
        int s0 = s_pl[0].score, s1 = s_pl[1].score, win = s0 > s1 ? 0 : (s1 > s0 ? 1 : -1);
        gfx_darken_rect(x0, y0, w, h, 2);
        gfx_frame_rect(x0, y0, w, h, 2, win < 0 ? rgb(255, 220, 80) : pcol(win));
        const char *wt = win == 0 ? "PLAYER 1 WINS!" : (win == 1 ? "PLAYER 2 WINS!" : "DRAW!");
        rtext(ui_text_w(&KF_TITLE, wt) < w - 20 ? &KF_TITLE : &KF_BIG, cx, D * 31 / 100, wt,
              win < 0 ? rgb(255, 230, 90) : pcol(win));
        for (int q = 0; q < 2; q++) {
            int hx = q ? D * 68 / 100 : D * 32 / 100;
            rtext(&KF_TEXT, hx, D * 39 / 100, q ? "PLAYER 2" : "PLAYER 1", pcol(q));
            snprintf(t, sizeof(t), "%d", s_pl[q].score);
            mf_text_oc(&MF_N34, hx, D * 48 / 100, t, q == win ? rgb(255, 255, 255) : pcol(q), rgb(0, 0, 0), 1, 0);
            snprintf(t, sizeof(t), "HITS %d", s_pl[q].hits);
            rtext(&KF_LABEL, hx, D * 545 / 1000, t, rgb(190, 200, 230));
        }
        if (s_state_t > 0.8f) {
            button(END_X0, END_Y, END_W, END_H, "RETRY", rgb(60, 80, 140));
            button(END_X2, END_Y, END_W, END_H, "MENU", rgb(90, 60, 110));
        }
        return;
    }
    gfx_darken_rect(x0, y0, w, h, 2);
    gfx_frame_rect(x0, y0, w, h, 2, s_end_fail ? rgb(255, 110, 100) : rgb(255, 220, 80));
    const char *title = s_hearts <= 0 ? "NO HEARTS LEFT" : (s_end_fail ? "TRY AGAIN" : "LEVEL CLEAR!");
    rtext(ui_text_w(&KF_TITLE, title) < w - 20 ? &KF_TITLE : &KF_BIG, cx, D * 30 / 100, title,
          s_end_fail ? rgb(255, 140, 120) : rgb(255, 230, 90));
    for (int k = 0; k < 3; k++) {
        bool on = k < s_end_stars && s_state_t > 0.3f + k * 0.25f;
        int x = D * 40 / 100 + k * D * 10 / 100, y = D * 39 / 100;
        fill_star(x + 1, y + 1, K(13), rgb(0, 0, 0));
        fill_star(x, y, K(13), on ? rgb(255, 220, 60) : rgb(80, 80, 100));
    }
    snprintf(t, sizeof(t), "SCORE %d%s", s_score, s_new_best ? "  NEW BEST!" : "");
    rtext(&KF_BIG, cx, D * 50 / 100, t, rgb(255, 255, 255));
    snprintf(t, sizeof(t), "HITS %d   BEST COMBO %d", s_hits, s_best_combo);
    rtext(&KF_LABEL, cx, D * 56 / 100, t, rgb(190, 200, 230));
    if (s_state_t > 0.8f) {
        button(END_X0, END_Y, END_W, END_H, "RETRY", rgb(60, 80, 140));
        if (!s_end_fail && s_level < N_LEVELS) {
            button(END_X1, END_Y, END_W, END_H, "NEXT", rgb(50, 150, 80));
        }
        button(END_X2, END_Y, END_W, END_H, "MENU", rgb(90, 60, 110));
    }
}
static void title_round(int64_t now)
{
    int D = SCR_W, cx = D / 2;
    gfx_darken_rect(0, D * 7 / 100, SCR_W, D * 80 / 100, 1);
    static const char *const NM[5] = {"W", "H", "A", "C", "K"};
    int tw = 0;
    for (int i = 0; i < 5; i++) {
        tw += ui_text_w(&KF_TITLE, NM[i]) + 4;
    }
    int x = cx - tw / 2;
    for (int i = 0; i < 5; i++) {
        int w = ui_text_w(&KF_TITLE, NM[i]);
        float ph = fmodf(now / 700.0f + i * 0.35f, 1.0f);
        int jump = ph < 0.25f ? (int)(fsin(ph / 0.25f * 3.1416f) * K(6)) : 0;
        ui_text_c(&KF_TITLE, x + w / 2 + 2, D * 18 / 100 - jump + 2, NM[i], rgb(0, 0, 0));
        ui_text_c(&KF_TITLE, x + w / 2, D * 18 / 100 - jump, NM[i], hsv(90 + i * 18, 200, 240));
        x += w + 4;
    }
    rtext(&KF_TEXT, cx, D * 245 / 1000, "BONK THE FROGS!", rgb(255, 230, 200));
    char t[32];
    snprintf(t, sizeof(t), "LEVEL %d", s_sel);
    rtext(&KF_BIG, cx, SEL_Y + D * 5 / 100, t, rgb(255, 255, 255));
    if (s_sel > 1) {
        rtext(&KF_TITLE, SEL_L0 + SEL_TW / 2, SEL_Y + D * 55 / 1000, "<", rgb(255, 230, 120));
    }
    if (s_sel < s_unlocked) {
        rtext(&KF_TITLE, SEL_R0 + SEL_TW / 2, SEL_Y + D * 55 / 1000, ">", rgb(255, 230, 120));
    }
    int st = stars_for(s_sel, (int)s_best[s_sel]);
    for (int k = 0; k < 3; k++) {
        small_star(cx - K(14) + k * K(14), SEL_Y + D * 9 / 100, k < st ? rgb(255, 220, 60) : rgb(90, 90, 110));
    }
    draw_play_buttons(now);
    if (s_best[s_sel]) {
        snprintf(t, sizeof(t), "BEST %lu", (unsigned long)s_best[s_sel]);
        rtext(&KF_TEXT, cx, D * 67 / 100, t, rgb(255, 230, 150));
    }
    rtext(&KF_LABEL, cx, D * 73 / 100, "TAP FROGS - NOT BOMBS", rgb(200, 210, 240));
    rtext(&KF_LABEL, cx, D * 775 / 1000, "HOLD ON A PRINCE", rgb(200, 210, 240));
}
#endif

static void draw_intro(int64_t now)
{
#if BOARD_ROUND
    intro_round(now);
    return;
#endif
    gfx_darken_rect(KX(20), K(36), KX(280), K(168), 2);
    gfx_frame_rect(KX(20), K(36), KX(280), K(168), 2, rgb(120, 220, 140));
    char t[24];
    snprintf(t, sizeof(t), "LEVEL %d", s_level);
    gfx_text_center_in(KX(20), KX(280), K(46), t, TS(3), rgb(255, 255, 255));
    int nt = lv_new_type(s_level);
    if (nt > F_GREEN) {
        hole_t demo = {0};
        demo.look = fsin(now / 400.0f);
        demo.blink = 1;
        demo.age = now / 1000.0f;
        draw_frog_at(KX(62), K(150), 0.9f * K(2) / 2, &demo, nt, nt == F_HELMET, now);
        gfx_text(KX(100), K(86), "NEW:", TS(1), rgb(140, 255, 160));
        gfx_text(KX(100), K(98), type_name(nt), TS(2), rgb(255, 230, 120));
        gfx_text(KX(100), K(120), type_rule(nt), TS(1), rgb(255, 255, 255));
    } else {
        snprintf(t, sizeof(t), "1 STAR: %d", lv_star(s_level, 1));
        gfx_text_center_in(KX(20), KX(280), K(90), t, TS(2), rgb(255, 230, 120));
        gfx_text_center_in(KX(20), KX(280), K(116), s_level == 1 ? "TAP THE FROGS!" : "FASTER FROGS NOW", TS(1),
                           rgb(255, 255, 255));
    }
    float left = INTRO_S - s_state_t;
    const char *go = left > 1.6f ? "" : left > 0.6f ? "READY" : "GO!";
    if (go[0]) {
        gfx_text_center_in(KX(20), KX(280), K(172), go, TS(2), rgb(120, 255, 140));
    }
    if (s_two) {
        // 2 PLAYERS: who plays where
        gfx_text_center_in(KX(20), KX(140), K(150), "< PLAYER 1", TS(1), pcol(0));
        gfx_text_center_in(KX(160), KX(140), K(150), "PLAYER 2 >", TS(1), pcol(1));
    }
}

static void draw_end(int64_t now)
{
#if BOARD_ROUND
    (void)now;
    end_round();
    return;
#endif
    if (s_two) {
        draw_end2(KX(8), K(28), KX(304), K(206));
        return;
    }
    gfx_darken_rect(KX(8), K(28), KX(304), K(206), 2);
    gfx_frame_rect(KX(8), K(28), KX(304), K(206), 2, s_end_fail ? rgb(255, 110, 100) : rgb(255, 220, 80));
    const char *title = s_hearts <= 0 ? "NO HEARTS LEFT" : (s_end_fail ? "TRY AGAIN" : "LEVEL CLEAR!");
    gfx_text_center_in(KX(8), KX(304), K(38), title, TS(3), s_end_fail ? rgb(255, 140, 120) : rgb(255, 230, 90));
    for (int k = 0; k < 3; k++) {
        bool on = k < s_end_stars && s_state_t > 0.3f + k * 0.25f;
        int x = KX(128) + k * KX(32), y = K(82);
        fill_star(x + 1, y + 1, K(13), rgb(0, 0, 0));
        fill_star(x, y, K(13), on ? rgb(255, 220, 60) : rgb(80, 80, 100));
    }
    char t[40];
    snprintf(t, sizeof(t), "SCORE %d%s", s_score, s_new_best ? "  NEW BEST!" : "");
    gfx_text_center_in(KX(8), KX(304), K(104), t, TS(2), rgb(255, 255, 255));
    snprintf(t, sizeof(t), "HITS %d   BEST COMBO %d", s_hits, s_best_combo);
    gfx_text_center_in(KX(8), KX(304), K(128), t, TS(1), rgb(190, 200, 230));
    if (s_state_t > 0.8f) {
        button(END_X0, END_Y, END_W, END_H, "RETRY", rgb(60, 80, 140));
        if (!s_end_fail && s_level < N_LEVELS) {
            button(END_X1, END_Y, END_W, END_H, "NEXT", rgb(50, 150, 80));
        }
        button(END_X2, END_Y, END_W, END_H, "MENU", rgb(90, 60, 110));
    }
    (void)now;
}

static void draw_title(int64_t now)
{
#if BOARD_ROUND
    title_round(now);
    return;
#endif
    gfx_darken_rect(KX(16), K(24), KX(288), K(188) + (K(2) - 2) * 12, 1);
    const char *name = "WHACK";
    int w = gfx_text_width(name, TS(5)), x0 = SCR_W / 2 - w / 2;
    for (int i = 0; name[i]; i++) {
        char ch[2] = {name[i], 0};
        float ph = fmodf(now / 700.0f + i * 0.35f, 1.0f);
        int jump = ph < 0.25f ? (int)(fsin(ph / 0.25f * 3.1416f) * K(6)) : 0;
        gfx_text(x0 + i * K(30) + 2, K(30) - jump + 2, ch, TS(5), rgb(0, 0, 0));
        gfx_text(x0 + i * K(30), K(30) - jump, ch, TS(5), hsv(90 + i * 18, 200, 240));
    }
    gfx_text_center(K(74), "BONK THE FROGS!", TS(1), rgb(255, 230, 200));
    char t[32];
    snprintf(t, sizeof(t), "LEVEL %d", s_sel);
    gfx_text_center(SEL_Y + 2, t, TS(2), rgb(255, 255, 255));
    if (s_sel > 1) {
        gfx_text(SEL_L0 + KX(30), SEL_Y + 2, "<", TS(2), rgb(255, 230, 120));
    }
    if (s_sel < s_unlocked) {
        gfx_text(SEL_R0 + KX(38), SEL_Y + 2, ">", TS(2), rgb(255, 230, 120));
    }
    int st = stars_for(s_sel, (int)s_best[s_sel]);
    for (int k = 0; k < 3; k++) {
        small_star(SCR_W / 2 - K(14) + k * K(14), SEL_Y + K(24), k < st ? rgb(255, 220, 60) : rgb(90, 90, 110));
    }
    draw_play_buttons(now);
    if (s_best[s_sel]) {
        snprintf(t, sizeof(t), "BEST %lu", (unsigned long)s_best[s_sel]);
        gfx_text_center(K(186), t, TS(1), rgb(255, 230, 150));
    }
    gfx_text_center(K(198) + (TS(1) - 1) * 2, "TAP FROGS - NOT BOMBS", TS(1), rgb(200, 210, 240));
    gfx_text_center(K(208) + (TS(1) - 1) * 4, "HOLD ON A PRINCE", TS(1), rgb(200, 210, 240));
}
#endif

static void whack_render(int64_t now)
{
    draw_pond();
    for (int i = 0; i < N_HOLES; i++) {
        draw_pad(i);
        draw_frog(i, now);
        draw_lip(i);
    }
    if (s_two && s_state != ST_TITLE) {
        draw_band();
    }
    draw_parts();
    switch (s_state) {
    case ST_TITLE:
        draw_title(now);
        break;
    case ST_INTRO:
        s_two ? draw_hud2() : draw_hud();
        draw_intro(now);
        break;
    case ST_PLAY:
        if (s_two) {
            for (int q = 0; q < 2; q++) {
                draw_mallet(s_pl[q].mx, s_pl[q].my, s_pl[q].mallet_t);
            }
        } else {
            draw_mallet(s_mx, s_my, s_mallet_t);
        }
        draw_pops();
        s_two ? draw_hud2() : draw_hud();
        break;
    case ST_END:
        draw_pops();
        s_two ? draw_hud2() : draw_hud();
        draw_end(now);
        break;
    }
}

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void whi_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void whi_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        whi_row(y, l, r, c, al);
    }
}
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void whi_cvx(const float *p, int n, uint16_t c, int al)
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
        whi_row(y, l, r, c, al);
    }
}
// a box of w x h with its middle at cx, cy, turned by the angle a (radians)
TFD_FN void whi_box(float cx, float cy, float w, float h, float a, uint16_t c, int al)
{
    float ca = fcos(a) / 2, sa = fsin(a) / 2;
    float p[8] = {cx - w * ca + h * sa, cy - w * sa - h * ca, cx + w * ca + h * sa, cy + w * sa - h * ca,
                  cx + w * ca - h * sa, cy + w * sa + h * ca, cx - w * ca - h * sa, cy - w * sa + h * ca};
    whi_cvx(p, 4, c, al);
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void whi_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    whi_cvx(p, 4, c, al);
}
// THE ICON: a frog pops up from its lily pad in the pond at sunset; the mallet comes down - BONK - the frog goes flat
// with crossed eyes and stars, then it goes back down and the mallet goes up. A loop of 2 s.
static void whack_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f);
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    // the sky, the sun on the water line, the pond with lines of light
    tfd_vgrad(x, y, s, (int)(44 * u), rgb(246, 150, 110), rgb(250, 200, 140));
    tfd_disc(x + 78 * u, y + 44 * u, 11 * u, rgb(255, 236, 170), 256);
    tfd_vgrad(x, y + (int)(44 * u), s, s - (int)(44 * u), rgb(150, 110, 150), rgb(70, 60, 110));
    for (int k = 0; k < 4; k++) {
        float lw = (16 - k * 3) * u + fsin(t * 3.14159f + k) * 2 * u;
        tfd_rect((int)(x + 78 * u - lw / 2), (int)(y + (47 + k * 3.5f) * u), (int)lw, (int)(1.2f * u + 0.5f),
                 rgb(255, 220, 160), 200);
    }
    // the lily pad (a notch cut by a wedge of water colour) and the frog
    whi_oval(x + 44 * u, y + 82 * u, 34 * u, 10 * u, rgb(30, 90, 50), 256);
    whi_oval(x + 44 * u, y + 80.5f * u, 33 * u, 9 * u, rgb(80, 170, 80), 256);
    whi_oval(x + 38 * u, y + 79 * u, 20 * u, 4 * u, rgb(120, 200, 100), 200);
    float up = p < 0.4f ? p / 0.4f : p < 1.4f ? 1 : p < 1.8f ? 1 - (p - 1.4f) / 0.4f : 0;
    up = up * (2 - up);
    float bonk = p >= 0.75f && p < 1.4f ? 1 : 0,
          sq = p >= 0.75f && p < 0.95f ? 1 - (p - 0.75f) / 0.2f * 0.5f : bonk * 0.5f;
    float fx = x + 44 * u, fbase = y + 80 * u, fh = 30 * u * up;
    if (fh > 1) {
        float hy = fbase - fh * (1 - 0.35f * sq);
        float rx = 17 * u * (1 + 0.25f * sq), ry = 13 * u * (1 - 0.3f * sq);
        whi_oval(fx, hy + ry * 0.5f, rx + 1.2f * u, ry + 1.2f * u, rgb(26, 80, 30), 256);
        whi_oval(fx, hy + ry * 0.5f, rx, ry, rgb(96, 196, 70), 256);
        whi_oval(fx, hy + ry * 0.9f, rx * 0.65f, ry * 0.5f, rgb(200, 236, 150), 256);
        for (int sd = -1; sd <= 1; sd += 2) {
            float ex = fx + sd * 8 * u, ey = hy - ry * 0.25f;
            tfd_disc(ex, ey, 6.2f * u, rgb(26, 80, 30), 256);
            tfd_disc(ex, ey, 5.2f * u, rgb(250, 252, 240), 256);
            if (bonk > 0) {  // (crossed eyes)
                whi_box(ex, ey, 6 * u, 1.4f * u, 0.785f, rgb(20, 20, 20), 256);
                whi_box(ex, ey, 6 * u, 1.4f * u, -0.785f, rgb(20, 20, 20), 256);
            } else {
                tfd_disc(ex + sd * 0.6f * u, ey + 0.6f * u, 2.6f * u, rgb(20, 20, 20), 256);
                tfd_disc(ex + sd * 0.6f * u - 0.8f * u, ey - 0.4f * u, 0.9f * u, rgb(255, 255, 255), 256);
            }
        }
        whi_oval(fx - 10 * u, hy + ry * 0.55f, 3 * u, 1.8f * u, rgb(250, 140, 150), 200);
        whi_oval(fx + 10 * u, hy + ry * 0.55f, 3 * u, 1.8f * u, rgb(250, 140, 150), 200);
        whi_oval(fx, hy + ry * 0.62f, 5 * u, 1.2f * u + bonk * u, rgb(30, 60, 26), 256);
        // the stars that go round its head
        if (bonk > 0) {
            for (int k = 0; k < 3; k++) {
                float a = (p - 0.75f) * 9 + k * 2.094f;
                float sx = fx + fcos(a) * 16 * u, sy = hy - 14 * u + fsin(a) * 4 * u;
                whi_box(sx, sy, 5 * u, 1.6f * u, 0, rgb(255, 230, 80), 256);
                whi_box(sx, sy, 1.6f * u, 5 * u, 0, rgb(255, 230, 80), 256);
            }
        }
    }
    // the mallet: up and to the right, then it swings down onto the head (it turns round its handle end)
    float sw = p < 0.55f ? 0 : p < 0.75f ? (p - 0.55f) / 0.2f : p < 1.2f ? 1 : p < 1.7f ? 1 - (p - 1.2f) / 0.5f : 0;
    sw = sw * sw;
    float ang = -1.2f + sw * 1.05f, hx = x + 96 * u, hy2 = y + 70 * u, len = 44 * u;
    float mx = hx - fcos(ang) * len, my = hy2 + fsin(ang) * len;
    whi_bar(hx, hy2, mx, my, 4 * u, rgb(150, 96, 50), 256);
    whi_bar(hx, hy2 - 1 * u, mx, my - 1 * u, 1.4f * u, rgb(220, 170, 110), 256);
    float ma = -ang + 1.5708f;
    whi_box(mx, my, 22 * u, 13 * u, ma, rgb(120, 60, 30), 256);
    whi_box(mx - 1 * u, my - 0.8f * u, 18 * u, 10 * u, ma, rgb(200, 110, 60), 256);
    if (p >= 0.75f && p < 0.95f) {  // (the BONK flash)
        float f = (p - 0.75f) / 0.2f;
        for (int k = 0; k < 7; k++) {
            float a = 3.6f + k * 0.42f;
            whi_bar(fx + fcos(a) * (12 + f * 6) * u, y + 40 * u + fsin(a) * (12 + f * 6) * u,
                    fx + fcos(a) * (18 + f * 10) * u, y + 40 * u + fsin(a) * (18 + f * 10) * u, 2 * u,
                    rgb(255, 255, 220), (int)(255 * (1 - f)));
        }
    }
    tfd_noclip();
}

const app_t app_whack = {
        .name = "WHACK",
        .landscape = true,
        .round = APP_ROUND_HI,  // the round frame of the panel: a round pond
        .needs = 0,
        .init = whack_init,
        .enter = whack_enter,
        .leave = whack_leave,
        .input = whack_input,
        .update = whack_update,
        .render = whack_render,
        .draw_icon = whack_icon,
};
