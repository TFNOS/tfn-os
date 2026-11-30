// KABOOM: hot potato with short tasks, for 1 to 4 players, landscape (640 x 172, or
// 320 x 240 on the CoreS3).
//
// 1 PLAYER (SURVIVAL): the fuse is VISIBLE (20 s at the start). Each task that you
// do adds time (5 s at first, 1.5 s from task 44, 30 s at most); a fail takes 3 s away.
// The tasks get a little shorter as the score goes up. Score = tasks done.
//
// A cartoon bomb has a HIDDEN timer. The player who holds the board does a short
// task (tilt, shout, hum, be quiet, shake, hold still, flip, snap, knock, tap,
// trace, swipe...), then passes the board to the next player, who taps to start
// the next task. The bomb ticks all the time, also during the pass.
// - A failed task (or no success in time): the fuse jumps (the timer loses time).
// - The bomb explodes at the hidden time: the player who holds it loses a life.
// - 3 lives. The last player with lives wins.
// The fuse on the screen does not show the real time. The ticks get faster near
// the end, and a heartbeat comes in the last seconds.
//
// Mic rules (as in CROAK): the game measures the room noise at the start, does not
// listen for 300 ms after its own sounds, and has no ticks during a mic task.
// A board with no IMU (the CoreS3-SE) gets no motion tasks, as a board with no mic gets
// no voice tasks.
//
// CoreS3 (320 x 240): a narrow panel with the bomb at the left, the task text in two
// lines over the scene, and smaller scenes (the buttons in a 2 x 2 grid).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/tunes.h"
#include "tfn/gfx.h"
#include "tfn/imu.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#include "tfn/mfont.h"

#if BOARD_BAR_SCREEN
#define SCR_W   640
#define SCR_H   172
#define PANEL_W 150  // the bomb and the lives at the left
#define SX      150  // the task scene
#define SW      490
#define SY      26
#define SH      140
#define BAR_Y   166
#define BOMB_CX (PANEL_W / 2 - 4)  // the bomb in the panel (6 px lower, a flat fuse: the fuse
#define BOMB_CY 82                 // stays out of the name bar)
#define BOMB_R  34
#define SPARK_X (PANEL_W / 2 + 36)  // the sparks of a fake-out
#define SPARK_Y 36
#define BOOM_Y  86  // the centre of the fire ball
#elif BOARD_UI_TABLET
// Tab5 (640 x 360): the CoreS3 layout 1.5 times bigger (K); the scene gets the rest of the width.
#define SCR_W   640
#define SCR_H   360
#define PANEL_W 126
#define SX      126
#define SW      514
#define SY      54
#define SH      282
#define BAR_Y   336
#define BOMB_CX (PANEL_W / 2 - 12)
#define BOMB_CY 165
#define BOMB_R  42
#define SPARK_X (PANEL_W / 2 + 21)
#define SPARK_Y 93
#define BOOM_Y  165
#elif BOARD_ROUND
// THE ROUND LAYOUT (APP_ROUND_HI: the 466 frame of the AMOLED-1.75C, the 412 frame of the Watcher; all sizes from
// gfx_w). The task scene is the CoreS3 scene, KR times bigger (1.45 at 466), in the middle of the circle (its corners
// touch the circle). The task text is in the top cap; the bomb, the lives (or the time and the score) and the time bar
// are in the bottom cap.
#define KR      (gfx_w * 1.45f / 466.0f)
#define KU(n)   (gfx_w * (n) / 466)  // a size of the round frame, in px at 466
#define SCR_W   gfx_w
#define SCR_H   gfx_h
#define PANEL_W gfx_w  // (the fire ball and the sparks of a boom: in the middle)
#define SW      ((int)(236 * KR))
#define SH      ((int)(188 * KR))
#define SX      (gfx_w / 2 - SW / 2)
#define SY      KU(84)
#define BAR_Y   (SY + SH + 2)
#define BAR_H   KU(10)
#define BOMB_CX (gfx_w / 2)
#define BOMB_CY KU(410)
#define BOMB_R  KU(28)
#define SPARK_X (BOMB_CX + BOMB_R * 22 / 28)
#define SPARK_Y (BOMB_CY - BOMB_R * 48 / 28)
#define BOOM_Y  (gfx_h / 2)
#include "tfn/uikit.h"
// the size of the pixel font -> a smooth face of about 1.5 times that size (the round frame); the box of the pixel
// text (y = its top, 7 * sc px high) keeps its place
static int rnd_text_width(const char *s, int sc)
{
    return sc >= 4 ? mf_width(&MF_N34, s, 0) : ui_text_w(sc <= 1 ? &KF_TEXT : sc == 2 ? &KF_BIG : &KF_TITLE, s);
}
static void rnd_text_c(int cx, int y, const char *s, int sc, uint16_t c)
{
    if (sc >= 4) {
        mf_text_c(&MF_N34, cx, y + (7 * sc + 35) / 2, s, c, 255, 0);
        return;
    }
    const kfont_t *f = sc <= 1 ? &KF_TEXT : sc == 2 ? &KF_BIG : &KF_TITLE;
    ui_text_c(f, cx, y + (7 * sc + f->asc) / 2, s, c);
}
#define gfx_text_width(s, sc)                 rnd_text_width(s, sc)
#define gfx_text(x, y, s, sc, c)              rnd_text_c((x) + rnd_text_width(s, sc) / 2, y, s, sc, c)
#define gfx_text_center_in(x, w, y, s, sc, c) rnd_text_c((x) + (w) / 2, y, s, sc, c)
#define gfx_text_center(y, s, sc, c)          rnd_text_c(gfx_w / 2, y, s, sc, c)
#else
#define SCR_W   320
#define SCR_H   240
#define PANEL_W 84
#define SX      84
#define SW      236
#define SY      36  // two lines of task text above the scene
#define SH      188
#define BAR_Y   224  // the time bar: from the end of the scene to the bottom
#define BOMB_CX (PANEL_W / 2 - 8)
#define BOMB_CY 110
#define BOMB_R  28
#define SPARK_X (PANEL_W / 2 + 14)
#define SPARK_Y 62
#define BOOM_Y  110
#endif

// The places in the task scenes (the 3.49 values, then the CoreS3 values)
#if BOARD_BAR_SCREEN
#define TILT_X0    60  // the ball starts here; the cup is in TILT_TX0 .. + TILT_TXR
#define TILT_TX0   260
#define TILT_TXR   190
#define TILT_ACC   1300  // px/s2 for 1 g of tilt
#define TILT_LINE  82
#define COUNT_H    SH   // the dots move in this height of the scene
#define COUNT_X0   100  // the dots move from SX + COUNT_X0 to SX + COUNT_X1 (OK is at their left)
#define COUNT_XR   164
#define COUNT_X1   280
#define CNT_X      (SX + 300)  // the answers (round 3, the thumb): 2 x 2 of 92 x 66 px (12.2 x 8.8 mm)
#define CNT_Y      (SY + 2)
#define CNT_W      92
#define CNT_H      66
#define CNT_G      4
#define CNT_OKX    (SX + 6)  // OK: far from the answers (the confirm of the lit number)
#define CNT_OKY    (SY + 30)
#define CNT_OKW    84
#define CNT_OKH    80
#define STILL_X0   40  // the fly starts here
#define STILL_Y0   20
#define STILL_GX   245  // and lands here
#define STILL_GY   72
#define TR_X0      180  // the path of the trace task, x from TR_X0 to TR_X1
#define TR_X1      612
#define TR_TOL     22          // a finger further than this from the path starts again
#define SW_ROPE_X  (SX + 245)  // the swipe task: the rope, the candy, the end of the fall
#define SW_ROPE_H  70
#define SW_CANDY_Y 78
#define SW_EAT_Y   112
#elif BOARD_UI_TABLET
#define TILT_X0    45
#define TILT_TX0   165
#define TILT_TXR   300
#define TILT_ACC   1500
#define TILT_LINE  86
#define COUNT_H    105
#define COUNT_X0   18
#define CNT_X      (SX + 162)  // the answers: 2 x 2 of 168 x 81 px (28 x 14 mm)
#define CNT_Y      (SY + COUNT_H + 9)
#define CNT_W      168
#define CNT_H      81
#define CNT_G      6
#define CNT_OKX    (SX + 6)
#define CNT_OKY    (SY + COUNT_H + 9)
#define CNT_OKW    120
#define CNT_OKH    168
#define COUNT_XR   (SW - 60)
#define COUNT_X1   (SW - 18)
#define STILL_X0   30
#define STILL_Y0   27
#define STILL_GX   (SW / 2 + 30)
#define STILL_GY   162
#define TR_X0      (SX + 30)
#define TR_X1      (SX + SW - 18)
#define TR_TOL     36
#define SW_ROPE_X  (SX + SW / 2)
#define SW_ROPE_H  135
#define SW_CANDY_Y 147
#define SW_EAT_Y   222
#elif BOARD_ROUND
// (the round frame: the CoreS3 values, KR times)
#define TILT_X0    K(30)
#define TILT_TX0   K(110)
#define TILT_TXR   K(96)
#define TILT_ACC   K(1000)
#define TILT_LINE  K(40)
#define COUNT_H    K(70)
#define COUNT_X0   K(12)
#define CNT_X      (SX + K(108))
#define CNT_Y      (SY + COUNT_H + K(6))
#define CNT_W      K(62)
#define CNT_H      K(54)
#define CNT_G      K(4)
#define CNT_OKX    (SX + K(4))
#define CNT_OKY    (SY + COUNT_H + K(6))
#define CNT_OKW    K(60)
#define CNT_OKH    K(112)
#define COUNT_XR   (SW - K(40))
#define COUNT_X1   (SW - K(12))
#define STILL_X0   K(20)
#define STILL_Y0   K(18)
#define STILL_GX   (SW / 2 + K(20))
#define STILL_GY   K(108)
#define TR_X0      (SX + K(20))
#define TR_X1      (SX + SW - K(12))
#define TR_TOL     K(24)
#define SW_ROPE_X  (SX + SW / 2)
#define SW_ROPE_H  K(90)
#define SW_CANDY_Y K(98)
#define SW_EAT_Y   K(148)
#else
#define TILT_X0    30
#define TILT_TX0   110
#define TILT_TXR   96
#define TILT_ACC   1000  // a smaller field: a little less speed
#define TILT_LINE  40
#define COUNT_H    70  // the dots at the top, OK and the 4 buttons below them
#define COUNT_X0   12
#define CNT_X      (SX + 108)  // the answers (round 3, the thumb): 2 x 2 of 62 x 54 px (7.9 x 6.9 mm; AMOLED 6.9 x 6.0)
#define CNT_Y      (SY + COUNT_H + 6)
#define CNT_W      62
#define CNT_H      54
#define CNT_G      4
#define CNT_OKX    (SX + 4)  // OK: far from the answers (the confirm of the lit number)
#define CNT_OKY    (SY + COUNT_H + 6)
#define CNT_OKW    60
#define CNT_OKH    112
#define COUNT_XR   (SW - 40)
#define COUNT_X1   (SW - 12)
#define STILL_X0   20
#define STILL_Y0   18
#define STILL_GX   (SW / 2 + 20)
#define STILL_GY   108
#define TR_X0      (SX + 20)
#define TR_X1      (SX + SW - 12)
#define TR_TOL     24
#define SW_ROPE_X  (SX + SW / 2)
#define SW_ROPE_H  90
#define SW_CANDY_Y 98
#define SW_EAT_Y   148
#endif
// K(v): a CoreS3 length on the Tab5 (1.5 times); KX(v): a CoreS3 x of a full-screen layout on the Tab5 (2 times);
// TS(s): a CoreS3 text scale on the Tab5 (1 becomes 2). On the other boards they do not change the value.
#if BOARD_UI_TABLET
#define K(v)  ((v) * 3 / 2)
#define KX(v) ((v) * 2)
#define TS(s) ((s) == 1 ? 2 : (s) * 3 / 2)
#elif BOARD_ROUND
#define K(v)  ((int)((v) * KR))
#define KX(v) K(v)
#define TS(s) (s)  // (the gfx_text names go to the smooth fonts)
#else
#define K(v)  (v)
#define KX(v) (v)
#define TS(s) (s)
#endif
// the colour buttons of WORD (2 x 2 under the word): x, width, step; y, height, step (from SX, SY)
#if BOARD_UI_TABLET
#define WB_X  10
#define WB_W  243
#define WB_S  250
#define WB_Y  105
#define WB_H  81
#define WB_SY 90
#elif BOARD_ROUND
#define WB_X  K(8)
#define WB_W  K(106)
#define WB_S  K(114)
#define WB_Y  K(72)
#define WB_H  K(52)
#define WB_SY K(58)
#else
#define WB_X  8
#define WB_W  106
#define WB_S  114
#define WB_Y  72
#define WB_H  52
#define WB_SY 58
#endif
#define MAX_PL        4
#define LIVES         3
#define N_PART        72
#define DEAF_MS       300
#define TAU           6.2831853f
#define FAIL_JUMP_MIN 3.0f  // a fail: the hidden timer loses 3..5 s
#define FAIL_JUMP_MAX 5.0f
#define RESULT_OK_S   0.8f
#define SOLO_START    20.0f  // 1 PLAYER: seconds on the fuse at the start
#define SOLO_CAP      30.0f  // and at most
#define SOLO_FAIL     3.0f   // a fail takes this away
#define RESULT_BAD_S  1.2f

typedef enum {
    ST_TITLE,
    ST_CALIB,
    ST_PASS,
    ST_TASK,
    ST_RESULT,
    ST_BOOM,
    ST_ROUND,
    ST_OVER
} kab_state_t;

enum {
    T_TILT,
    T_SHOUT,
    T_HUM,
    T_QUIET,
    T_SHAKE,
    T_STILL,
    T_FLIP,
    T_SNAP,
    T_KNOCK,
    T_WORD,
    T_COUNT,
    T_TRACE,
    T_SIDE,
    T_FROGS,
    T_SWIPE,
    N_TASKS
};

static const char *const TASK_TEXT[N_TASKS] = {
        "TILT THE BALL INTO THE CUP",   "SHOUT! POP THE BALLOON",   "HUM TO TURN THE WINDMILL",
        "SHHH! DO NOT WAKE THE CAT",    "SHAKE THE SODA!",          "HOLD STILL FOR THE FLY",
        "FLIP IT FACE DOWN AND BACK",   "SNAP IT UP: POP THE CORK", "KNOCK TWICE ON THE BOARD",
        "TAP THE COLOUR THE WORD SAYS", "HOW MANY DOTS? THEN OK",   "TRACE THE PATH",
        "TURN THE BOARD ON ITS SIDE",   "TAP ONLY THE GREEN FROGS", "SWIPE TO CUT THE ROPE",
};
static const bool TASK_MIC[N_TASKS] = {
        [T_SHOUT] = true,
        [T_HUM] = true,
        [T_QUIET] = true,
};
static const bool TASK_IMU[N_TASKS] = {
        [T_TILT] = true, [T_SHAKE] = true, [T_STILL] = true, [T_FLIP] = true,
        [T_SNAP] = true, [T_KNOCK] = true, [T_SIDE] = true,
};

typedef struct {
    float x, y, vx, vy, life;
    uint16_t c;
    uint8_t size;
} part_t;

// State of the task that runs now. The fields have a different use in each task.
typedef struct {
    int kind;
    float t, limit;      // time in the task, time limit
    float prog;          // 0..1
    float x, y, vx, vy;  // ball, fly, blade angle...
    float tx, ty;        // target (cup)
    float a;             // spare value
    int phase, n, answer, need;
    int8_t opt[4];           // colours or numbers on the buttons
    int16_t px[10], py[10];  // dots, frogs
    float pvx[10], pvy[10], ft[10];
    uint8_t pk[10];  // frog kind: 0 hole, 1 green, 2 red
    bool touch, armed;
    int8_t pick;               // COUNT: the lit answer + 1 (0: none); a second tap on it counts
    int16_t lx, ly, dx0, dy0;  // last touch point, start of the stroke
    int result;                // 0 runs, 1 success, -1 fail
    const char *why;           // the reason for a fail
} task_t;

static kab_state_t s_state;
static int s_np = 2;  // players
static int s_lives[MAX_PL];
static int s_holder;  // the player who holds the bomb
static int s_loser;
static float s_bomb_left, s_bomb_total;  // hidden timer (s)
static float s_fake_rate;                // the burn speed that the fuse shows
static float s_fuse;                     // fuse on the screen, 1..0
static bool s_running;                   // the hidden timer runs
static int s_round_tasks;                // tasks in this round
static int s_score;                      // 1 PLAYER: tasks done
static uint32_t s_best1;                 // 1 PLAYER: the best score
static bool s_new_best;
static float s_change;  // 1 PLAYER: the time that the last task added (or took)
static float s_st;      // time in the state
static float s_tick_t, s_beat_t, s_fake_t, s_spark_t;
static int s_last_tasks[3] = {-1, -1, -1};
static task_t s_task;
static part_t *s_part;  // in PSRAM
static int64_t s_last, s_now;
static int64_t s_deaf_until;
static float s_time;      // for animations
static float s_shake_px;  // screen shake after the blast

// mic
static bool s_mic_ok;
static float s_lvl, s_th = 0.03f, s_floor_sum;
static int s_floor_n;

static uint16_t c_text, c_dim, c_shadow, c_accent;

static const char *const PL_NAME[MAX_PL] = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"};

static uint16_t pl_color(int p, int v)
{
    static const int16_t HUE[MAX_PL] = {190, 330, 50, 120};
    return hsv(HUE[p & 3], p == 2 ? 230 : 200, v < 0 ? 0 : v > 255 ? 255 : v);
}

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() % 10007) / 10006.0f;
}

static int irand(int n)
{
    return n > 0 ? (int)(esp_random() % (uint32_t)n) : 0;
}

static bool solo(void)
{
    return s_np == 1;
}

// 1 PLAYER: the time that a task adds: 5 s at first, then less, 1.5 s from task 44
static float solo_add(void)
{
    float a = 5.0f - 0.08f * (float)s_score;
    return a < 1.5f ? 1.5f : a;
}

static void text_shadow(int x, int y, const char *s, int sc, uint16_t c)
{
    gfx_text(x + (sc > 2 ? 2 : 1), y + (sc > 2 ? 2 : 1), s, sc, c_shadow);
    gfx_text(x, y, s, sc, c);
}

static void center_shadow_in(int x, int w, int y, const char *s, int sc, uint16_t c)
{
    text_shadow(x + (w - gfx_text_width(s, sc)) / 2, y, s, sc, c);
}

// ---------------------------------------------------------------- sounds

// Each sound makes the mic deaf for a short time, so it does not hear the game.
static void deafen(void)
{
    s_deaf_until = s_now + DEAF_MS;
}

static void snd(sfx_t s)
{
    sfx_play(s);
    deafen();
}

// The start tune, after the measure of the room noise. The microphone does not
// listen to it.
static void start_tune(void)
{
    tune_play(TUNE_KABOOM);
    s_deaf_until = s_now + tune_ms(TUNE_KABOOM) + DEAF_MS;
}

static void tone(uint16_t f0, uint16_t f1, uint16_t ms, wave_t w, uint8_t vol)
{
    sfx_tone(f0, f1, ms, w, vol);
    deafen();
}

static void voice(float f0, float f1, uint32_t ms, uint8_t wave, uint8_t vol, uint8_t lp)
{
    audio_voice_t v = {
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
    deafen();
}

static void snd_blast(void)
{
    sfx_play(SFX_CRASH);
    voice(2500, 300, 1400, W_NOISE, 60, 90);
    voice(70, 28, 900, W_SINE, 90, 0);
    deafen();
}

static bool mic_task_now(void)
{
    return s_state == ST_TASK && TASK_MIC[s_task.kind];
}

// ---------------------------------------------------------------- particles

static void spawn(float x, float y, float vx, float vy, float life, uint16_t c, int size)
{
    if (!s_part) {
        return;
    }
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
    s_part[best] = (part_t){x, y, vx, vy, life, c, (uint8_t)size};
}

static void burst(float x, float y, int n, float speed, uint16_t c0, uint16_t c1)
{
    for (int i = 0; i < n; i++) {
        float a = frand(0, TAU), v = frand(0.3f, 1.0f) * speed;
        spawn(x, y, fcos(a) * v, fsin(a) * v, frand(0.4f, 1.0f), (i & 1) ? c0 : c1, 1 + irand(3));
    }
}

static void parts_update(float dt)
{
    if (!s_part) {
        return;
    }
    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 260 * dt;
        p->vx *= 1.0f - dt;
    }
}

static void parts_draw(int ox, int oy)
{
    if (!s_part) {
        return;
    }
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        int s = p->size;
        gfx_fill_rect((int)p->x - s / 2 + ox, (int)p->y - s / 2 + oy, s + 1, s + 1, p->c);
    }
}

// ---------------------------------------------------------------- the bomb

static int next_alive(int p)
{
    for (int k = 1; k <= s_np; k++) {
        int q = (p + k) % s_np;
        if (s_lives[q] > 0) {
            return q;
        }
    }
    return p;
}

static int alive_count(void)
{
    int n = 0;
    for (int p = 0; p < s_np; p++) {
        n += s_lives[p] > 0;
    }
    return n;
}

static void new_round(int first)
{
    s_bomb_total = frand(25.0f, 50.0f);
    s_bomb_left = s_bomb_total;
    s_fake_rate = frand(0.8f, 1.3f);
    s_fuse = 1.0f;
    if (solo()) {
        s_bomb_total = SOLO_CAP;
        s_bomb_left = SOLO_START;
        s_fuse = SOLO_START / SOLO_CAP;
        s_score = 0;
        s_new_best = false;
    }
    s_running = false;
    s_round_tasks = 0;
    s_holder = first;
    s_tick_t = 0;
    s_beat_t = 0;
    s_fake_t = frand(4, 9);
    s_state = ST_PASS;
    s_st = 0;
}

// The fuse on the screen burns at a speed that changes, so it does not tell the real time.
static void fuse_update(float dt)
{
    if (!s_running) {
        return;
    }
    if (solo()) {
        // 1 PLAYER: the fuse shows the real time
        s_fuse = s_bomb_left / SOLO_CAP;
        if (s_fuse < 0.02f) {
            s_fuse = 0.02f;
        }
        if (s_fuse > 1) {
            s_fuse = 1;
        }
        return;
    }
    s_fake_rate += frand(-0.4f, 0.4f) * dt;
    if (s_fake_rate < 0.6f) {
        s_fake_rate = 0.6f;
    }
    if (s_fake_rate > 1.5f) {
        s_fake_rate = 1.5f;
    }
    s_fuse -= dt * s_fake_rate / s_bomb_total;
    if (s_fuse < 0.04f) {
        s_fuse = 0.04f;
    }
}

// ticks, heartbeat, hiss and fake-outs while the bomb runs
static void bomb_sounds(float dt)
{
    bool quiet = mic_task_now();
    if (!s_running || quiet) {
        audio_drone(0, 0, 0, W_NOISE);
        return;
    }
    float frac = s_bomb_left / s_bomb_total;
    audio_drone(0, 2600 + 900 * fsin(s_time * 7), 4 + (frac < 0.3f ? 3 : 0), W_NOISE);
    float interval = frac > 0.3f ? 1.0f : frac > 0.15f ? 0.5f : 0.25f;
    s_tick_t += dt;
    if (s_tick_t >= interval) {
        s_tick_t = 0;
        tone(1900, 1900, 12, W_PULSE, 12);
    }
    if (s_bomb_left < 5.0f) {
        s_beat_t += dt;
        if (s_beat_t >= 0.7f) {
            s_beat_t = 0;
            voice(80, 45, 90, W_SINE, 70, 0);
            voice(70, 40, 80, W_SINE, 50, 0);
        }
    }
    s_fake_t -= dt;
    if (s_fake_t <= 0) {
        // a fake-out: a burst of sparks and a hiss
        s_fake_t = frand(5, 10);
        s_spark_t = 0.5f;
        voice(6000, 2000, 300, W_NOISE, 25, 0);
    }
}

// ---------------------------------------------------------------- tasks

static void pick_colors(int8_t *o)
{
    for (int i = 0; i < 4; i++) {
        o[i] = (int8_t)i;
    }
    for (int i = 3; i > 0; i--) {
        int j = irand(i + 1);
        int8_t t = o[i];
        o[i] = o[j];
        o[j] = t;
    }
}

static const char *const WORDS[4] = {"RED", "BLUE", "GREEN", "YELLOW"};

static uint16_t word_color(int i)
{
    switch (i) {
    case 0:
        return rgb(255, 60, 60);
    case 1:
        return rgb(70, 130, 255);
    case 2:
        return rgb(60, 220, 90);
    default:
        return rgb(255, 220, 40);
    }
}

static float trace_y(float x)
{
#if BOARD_BAR_SCREEN
    return 98 + 36 * fsin((x - 180) / 430.0f * TAU * 1.25f + s_task.a);
#else
    // one wave over the short path: not too steep for a finger
    return SY + SH / 2 + K(34) * fsin((x - TR_X0) / (float)(TR_X1 - TR_X0) * TAU + s_task.a);
#endif
}

static int choose_task(void)
{
    for (int tries = 0; tries < 50; tries++) {
        int k = irand(N_TASKS);
        if (TASK_MIC[k] && !s_mic_ok) {
            continue;
        }
        if (TASK_IMU[k] && !(app_board_caps() & APP_NEEDS_IMU)) {
            continue;
        }
        if (k == s_last_tasks[0] || k == s_last_tasks[1] || k == s_last_tasks[2]) {
            continue;
        }
        return k;
    }
    return T_WORD;
}

static void start_task(int kind)
{
    task_t *t = &s_task;
    memset(t, 0, sizeof(*t));
    t->kind = kind;
    // shorter tasks as the round goes on
    t->limit = 6.0f - 0.35f * (float)s_round_tasks;
    if (solo()) {
        t->limit = 7.0f - 0.12f * (float)s_score;  // a gentle rise in 1 PLAYER
    }
    if (t->limit < 3.5f) {
        t->limit = 3.5f;
    }
    s_last_tasks[2] = s_last_tasks[1];
    s_last_tasks[1] = s_last_tasks[0];
    s_last_tasks[0] = kind;
    imu_hits_clear();
    imu_snaps_clear();
    imu_shake_ticks(kind == T_SHAKE);
    switch (kind) {
    case T_TILT:
        imu_set_level();
        t->x = SX + TILT_X0;
        t->y = SY + SH / 2;
        t->tx = SX + TILT_TX0 + frand(0, TILT_TXR);
        t->ty = SY + K(25) + frand(0, SH - K(50));
        break;
    case T_WORD:
        t->answer = irand(4);
        t->n = (t->answer + 1 + irand(3)) % 4;  // the ink colour is a different one
        pick_colors(t->opt);
        break;
    case T_COUNT: {
        t->limit += 0.6f;  // (the second tap on the answer)
        t->answer = 3 + irand(7);
        for (int i = 0; i < t->answer; i++) {
            t->px[i] = (int16_t)(SX + COUNT_X0 + K(8) + irand(COUNT_XR));
            t->py[i] = (int16_t)(SY + K(14) + irand(COUNT_H - K(28)));
            float a = frand(0, TAU);
            t->pvx[i] = fcos(a) * K(45);
            t->pvy[i] = fsin(a) * K(45);
        }
        // the right number and three near numbers, in a random order
        int d[4] = {0, -1, 1, 2};
        if (t->answer <= 3) {
            d[1] = 3;
        }
        pick_colors(t->opt);
        int8_t o[4];
        for (int i = 0; i < 4; i++) {
            o[i] = (int8_t)(t->answer + d[t->opt[i]]);
        }
        memcpy(t->opt, o, sizeof(o));
        break;
    }
    case T_TRACE:
        t->a = frand(0, TAU);
        t->x = TR_X0;
        break;
    case T_FROGS:
        t->need = 4;
        t->a = 0.3f;
        break;
    case T_FLIP:
    case T_SIDE:
        t->armed = false;
        break;
    case T_STILL:
        t->x = SX + STILL_X0;
        t->y = SY + STILL_Y0;
        break;
    default:
        break;
    }
    s_round_tasks++;
    s_state = ST_TASK;
    s_st = 0;
}

static void task_done(int result, const char *why)
{
    if (s_task.result) {
        return;
    }
    s_task.result = result;
    s_task.why = why;
}

static void frogs_update(float dt)
{
    task_t *t = &s_task;
    t->a -= dt;
    for (int i = 0; i < 8; i++) {
        if (!t->pk[i]) {
            continue;
        }
        t->ft[i] -= dt;
        if (t->ft[i] <= 0) {
            t->pk[i] = 0;
        }
    }
    if (t->a <= 0) {
        t->a = frand(0.3f, 0.55f);
        int h = irand(8);
        if (!t->pk[h]) {
            t->pk[h] = irand(10) < 6 ? 1 : 2;
            t->ft[h] = 0.95f - 0.03f * (float)s_round_tasks;
            if (t->ft[h] < 0.6f) {
                t->ft[h] = 0.6f;
            }
        }
    }
}

static void frog_hole(int i, int *x, int *y)
{
#if BOARD_BAR_SCREEN
    *x = SX + 60 + (i % 4) * 118;
    *y = SY + 44 + (i / 4) * 62;
#elif BOARD_UI_TABLET
    *x = SX + 70 + (i % 4) * 124;
    *y = SY + 81 + (i / 4) * 129;
#else
    *x = SX + 30 + (i % 4) * 58;
    *y = SY + 54 + (i / 4) * 86;
#endif
}

static void task_update(float dt)
{
    task_t *t = &s_task;
    t->t += dt;
    bool deaf = s_now < s_deaf_until;
    float lvl = deaf ? 0 : s_lvl;
    bool warm = t->t > 0.25f;  // the tap that started the task also shakes the board
    switch (t->kind) {
    case T_TILT: {
        float tx, ty;
        imu_tilt_logical(&tx, &ty);
        t->vx += tx * TILT_ACC * dt;
        t->vy += ty * TILT_ACC * dt;
        t->vx *= 1.0f - 1.2f * dt;
        t->vy *= 1.0f - 1.2f * dt;
        t->x += t->vx * dt;
        t->y += t->vy * dt;
        if (t->x < SX + K(10)) {
            t->x = SX + K(10);
            t->vx = -t->vx * 0.5f;
        }
        if (t->x > SX + SW - K(10)) {
            t->x = SX + SW - K(10);
            t->vx = -t->vx * 0.5f;
        }
        if (t->y < SY + K(10)) {
            t->y = SY + K(10);
            t->vy = -t->vy * 0.5f;
        }
        if (t->y > SY + SH - K(10)) {
            t->y = SY + SH - K(10);
            t->vy = -t->vy * 0.5f;
        }
        float dx = t->x - t->tx, dy = t->y - t->ty;
        if (dx * dx + dy * dy < K(12) * K(12)) {
            task_done(1, NULL);
        }
        break;
    }
    case T_SHOUT:
        if (lvl > 2.5f * s_th) {
            t->prog += (lvl / (2.5f * s_th)) * dt * 0.9f;
        } else {
            t->prog -= 0.15f * dt;
        }
        if (t->prog < 0) {
            t->prog = 0;
        }
        if (t->prog >= 1) {
            voice(3000, 500, 250, W_NOISE, 60, 0);
            burst(SX + SW / 2, SY + 60, 18, 180, rgb(255, 80, 120), rgb(255, 255, 255));
            task_done(1, NULL);
        }
        break;
    case T_HUM:
        if (lvl > s_th) {
            t->prog += dt / 1.8f;
        } else {
            t->prog -= 0.25f * dt;
        }
        if (t->prog < 0) {
            t->prog = 0;
        }
        t->x += (lvl > s_th ? 3 + 6 * lvl / s_th : 0.3f) * dt;  // blade angle
        if (t->prog >= 1) {
            task_done(1, NULL);
        }
        break;
    case T_QUIET:
        if (!deaf) {
            if (s_lvl > 2.2f * s_th) {
                task_done(-1, "YOU WOKE IT UP!");
            } else if (s_lvl < s_th) {
                t->prog += dt / 2.0f;
            }
        }
        if (t->prog >= 1) {
            task_done(1, NULL);
        }
        break;
    case T_SHAKE: {
        float sh = imu_shake();
        if (sh > 1.0f) {
            t->prog += (sh - 1.0f) * dt * 0.8f;
        } else {
            t->prog -= 0.1f * dt;
        }
        if (t->prog < 0) {
            t->prog = 0;
        }
        if (t->prog >= 1) {
            voice(2500, 800, 300, W_NOISE, 50, 0);
            for (int i = 0; i < 24; i++) {
                spawn(SX + SW / 2, SY + 40, frand(-120, 120), frand(-260, -120), frand(0.5f, 1.0f),
                      i & 1 ? rgb(255, 255, 255) : rgb(200, 240, 255), 3);
            }
            task_done(1, NULL);
        }
        break;
    }
    case T_STILL: {
        float ax, ay, az;
        imu_linear_logical(&ax, &ay, &az);
        float m = sqrtf(ax * ax + ay * ay + az * az);
        if (m > 0.18f && warm) {
            if (t->prog > 0.1f) {
                tone(300, 500, 120, W_SAW, 10);  // the fly goes away
            }
            t->prog = 0;
        } else if (m < 0.08f && warm) {
            t->prog += dt / 1.8f;
        }
        // the fly comes nearer with the progress
        float goal_x = SX + STILL_GX, goal_y = SY + STILL_GY;
        float fx = SX + STILL_X0 + (goal_x - SX - STILL_X0) * t->prog,
              fy = SY + STILL_Y0 + (goal_y - SY - STILL_Y0) * t->prog;
        t->x = fx + K(10) * fsin(s_time * 13) * (1 - t->prog);
        t->y = fy + K(8) * fcos(s_time * 17) * (1 - t->prog);
        if (t->prog >= 1) {
            task_done(1, NULL);
        }
        break;
    }
    case T_FLIP: {
        float gx, gy, gz;
        imu_gravity_phys(&gx, &gy, &gz);
        if (!t->armed) {
            if (gz > 0.0f) {
                t->armed = true;
            }
        } else if (t->phase == 0 && gz < -0.4f) {
            t->phase = 1;
            voice(500, 1400, 180, W_NOISE, 30, 0);
        } else if (t->phase == 1 && gz > 0.3f) {
            task_done(1, NULL);
        }
        t->x += (t->phase ? 9.0f : 0) * dt;  // pancake turn
        break;
    }
    case T_SNAP: {
        imu_snap_t sn;
        while (imu_pop_snap(&sn)) {
            if (!warm) {
                continue;
            }
            if (fabsf(sn.y) > fabsf(sn.x) && sn.y < 0) {
                voice(900, 3000, 120, W_SQUARE, 25, 0);
                t->vy = -700;
                task_done(1, NULL);
            } else {
                t->a = 0.4f;  // wrong way: the bottle shakes
            }
        }
        if (t->a > 0) {
            t->a -= dt;
        }
        t->y += t->vy * dt;
        break;
    }
    case T_KNOCK: {
        imu_hit_t h;
        while (imu_pop_hit(&h)) {
            if (!warm) {
                continue;
            }
            t->n++;
            t->a = 0.25f;
            voice(180, 120, 60, W_TRI, 70, 0);
            if (t->n >= 2) {
                task_done(1, NULL);
            }
        }
        if (t->a > 0) {
            t->a -= dt;
        }
        break;
    }
    case T_COUNT:
        for (int i = 0; i < t->answer; i++) {
            float x = t->px[i] + t->pvx[i] * dt, y = t->py[i] + t->pvy[i] * dt;
            if (x < SX + COUNT_X0 || x > SX + COUNT_X1) {
                t->pvx[i] = -t->pvx[i];
            }
            if (y < SY + K(12) || y > SY + COUNT_H - K(12)) {
                t->pvy[i] = -t->pvy[i];
            }
            t->px[i] = (int16_t)(x < SX + COUNT_X0 ? SX + COUNT_X0 : x > SX + COUNT_X1 ? SX + COUNT_X1 : x);
            t->py[i] = (int16_t)(y < SY + K(12) ? SY + K(12) : y > SY + COUNT_H - K(12) ? SY + COUNT_H - K(12) : y);
        }
        break;
    case T_SIDE: {
        float gx, gy;
        imu_gravity_logical(&gx, &gy);
        if (!t->armed) {
            if (fabsf(gx) < 0.5f) {
                t->armed = true;
            }
        } else if (fabsf(gx) > 0.75f) {
            task_done(1, NULL);
        }
        t->x = gx;
        break;
    }
    case T_FROGS:
        frogs_update(dt);
        break;
    default:
        break;
    }
    if (!t->result && t->t >= t->limit) {
        task_done(-1, "TOO SLOW!");
    }
}

static void task_input(const input_event_t *ev)
{
    task_t *t = &s_task;
    if (t->result) {
        return;
    }
    int x = ev->x, y = ev->y;
    switch (t->kind) {
    case T_WORD:
#if BOARD_BAR_SCREEN
        if (ev->kind == IN_DOWN && y >= SY + 78) {
            int i = (x - SX - 10) / 118;
            if (i >= 0 && i < 4 && x >= SX + 10) {
                if (t->opt[i] == t->answer) {
                    task_done(1, NULL);
                } else {
                    task_done(-1, "WRONG COLOUR!");
                }
            }
        }
#else
        // CoreS3: 2 x 2 buttons of 106 x 52 under the word
        if (ev->kind == IN_DOWN && y >= SY + WB_Y - 2 && x >= SX + WB_X) {
            int c = (x - SX - WB_X) / WB_S, r = (y - SY - WB_Y + 2) / WB_SY;
            if (c < 2 && r < 2) {
                int i = r * 2 + c;
                if (t->opt[i] == t->answer) {
                    task_done(1, NULL);
                } else {
                    task_done(-1, "WRONG COLOUR!");
                }
            }
        }
#endif
        break;
    case T_COUNT:
        // round 3 (the thumb): a tap acts at the lift (the mean point). A tap on a number lights it; OK (far from the
        // numbers) counts the lit number. A thumb that lands on the next number only moves the light. A gap: nothing.
        if (ev->kind == IN_UP && t->pick && x >= CNT_OKX - 4 && x < CNT_OKX + CNT_OKW + 4 && y >= CNT_OKY - 4 &&
            y < CNT_OKY + CNT_OKH + 4) {
            if (t->opt[t->pick - 1] == t->answer) {
                task_done(1, NULL);
            } else {
                task_done(-1, "WRONG NUMBER!");
            }
        } else if (ev->kind == IN_UP && x >= CNT_X && y >= CNT_Y) {
            const int c = (x - CNT_X) / (CNT_W + CNT_G), r = (y - CNT_Y) / (CNT_H + CNT_G);
            const int ix = (x - CNT_X) % (CNT_W + CNT_G), iy = (y - CNT_Y) % (CNT_H + CNT_G);
            if (c < 2 && r < 2 && ix < CNT_W && iy < CNT_H) {
                const int i = r * 2 + c;
                if (t->pick != i + 1) {
                    t->pick = (int8_t)(i + 1);
                    tone(1300, 1300, 30, W_SQUARE, 40);
                }
            }
        }
        break;
    case T_TRACE:
        if (ev->kind == IN_DOWN) {
            float dx = x - (float)TR_X0, dy = y - trace_y(TR_X0);
            t->touch = dx * dx + dy * dy < K(26) * K(26);
            if (t->touch) {
                t->x = TR_X0;
            }
        } else if (ev->kind == IN_MOVE && t->touch) {
            if (fabsf(y - trace_y((float)x)) > TR_TOL || x < t->x - K(40)) {
                t->touch = false;  // off the path: start again
                t->x = TR_X0;
                tone(300, 200, 80, W_SQUARE, 12);
            } else if (x > t->x) {
                t->x = (float)x;
                if (x >= TR_X1 - K(12)) {
                    task_done(1, NULL);
                }
            }
        } else if (ev->kind == IN_UP) {
            if (t->touch && t->x < TR_X1 - K(12)) {
                t->x = TR_X0;
            }
            t->touch = false;
        }
        break;
    case T_FROGS:
        if (ev->kind == IN_DOWN) {
            for (int i = 0; i < 8; i++) {
                int hx, hy;
                frog_hole(i, &hx, &hy);
#if BOARD_BAR_SCREEN
                if (!t->pk[i] || abs(x - hx) > 40 || abs(y - hy) > 30) {
                    continue;
                }
#else
                if (!t->pk[i] || abs(x - hx) > K(29) + (K(2) - 2) * 14 || abs(y - hy) > K(40)) {
                    continue;
                }
#endif
                if (t->pk[i] == 1) {
                    t->n++;
                    burst((float)hx, (float)hy, 8, 120, rgb(80, 230, 90), rgb(255, 255, 255));
                    tone(600, 1200, 60, W_TRI, 50);
                    t->pk[i] = 0;
                    if (t->n >= t->need) {
                        task_done(1, NULL);
                    }
                } else {
                    task_done(-1, "NOT THE RED ONE!");
                }
                break;
            }
        }
        break;
    case T_SWIPE:
        if (ev->kind == IN_DOWN) {
            t->touch = true;
            t->lx = t->dx0 = (int16_t)x;
            t->ly = t->dy0 = (int16_t)y;
        } else if (ev->kind == IN_MOVE && t->touch) {
            int rope_x = SW_ROPE_X;
            bool cross = (t->lx < rope_x) != (x < rope_x);
            int my = (t->ly + y) / 2;
            if (cross && my > SY && my < SY + SW_ROPE_H && abs(x - t->dx0) + abs(y - t->dy0) > K(40)) {
                t->phase = 1;
                t->vy = 0;
                t->y = SY + SW_CANDY_Y;
                voice(4000, 1500, 90, W_NOISE, 40, 0);
            }
            t->lx = (int16_t)x;
            t->ly = (int16_t)y;
        } else if (ev->kind == IN_UP) {
            t->touch = false;
        }
        break;
    default:
        break;
    }
}

// the swipe task: the candy falls into the mouth after the cut
static void swipe_update(float dt)
{
    task_t *t = &s_task;
    if (t->kind != T_SWIPE || t->phase != 1) {
        return;
    }
    t->vy += K(900) * dt;
    t->y += t->vy * dt;
    if (t->y > SY + SW_EAT_Y) {
        t->phase = 2;
        tone(400, 200, 150, W_TRI, 60);
        task_done(1, NULL);
    }
}

// ---------------------------------------------------------------- task scenes

// the 4 answers of COUNT and OK; the lit number blinks, OK shows it (round 3, the thumb)
static void count_answers(const task_t *t)
{
    char b[8];
    const bool blink = ((int)(s_time * 6)) & 1;
    for (int i = 0; i < 4; i++) {
        const int x = CNT_X + (i % 2) * (CNT_W + CNT_G), y = CNT_Y + (i / 2) * (CNT_H + CNT_G);
        const bool lit = t->pick == i + 1;
        gfx_fill_rect(x, y, CNT_W, CNT_H, lit ? rgb(230, 170, 40) : rgb(70, 70, 140));
        if (lit) {
            gfx_frame_rect(x, y, CNT_W, CNT_H, 3, blink ? rgb(255, 255, 255) : rgb(255, 220, 120));
        }
        snprintf(b, sizeof(b), "%d", t->opt[i]);
        center_shadow_in(x, CNT_W, y + CNT_H / 2 - (7 * TS(3) + 1) / 2, b, TS(3), rgb(255, 255, 255));
    }
    const bool on = t->pick != 0;
    gfx_fill_rect(CNT_OKX, CNT_OKY, CNT_OKW, CNT_OKH, on ? rgb(60, 170, 70) : rgb(50, 55, 80));
    gfx_frame_rect(CNT_OKX, CNT_OKY, CNT_OKW, CNT_OKH, 2, on ? rgb(200, 255, 200) : rgb(90, 90, 120));
    center_shadow_in(CNT_OKX, CNT_OKW, CNT_OKY + CNT_OKH / 2 - (on ? K(22) : (7 * TS(3) + 1) / 2), "OK", TS(3),
                     on ? rgb(255, 255, 255) : rgb(120, 120, 150));
    if (on) {
        snprintf(b, sizeof(b), "= %d", t->opt[t->pick - 1]);
        center_shadow_in(CNT_OKX, CNT_OKW, CNT_OKY + CNT_OKH / 2 + K(6), b, TS(2), rgb(255, 255, 255));
    }
}

static void scene_bg(uint16_t top, uint16_t bottom)
{
    gfx_fill_rect(SX, SY, SW, SH / 2, top);
    gfx_fill_rect(SX, SY + SH / 2, SW, SH - SH / 2, bottom);
}

static void draw_meter(float p, uint16_t c)
{
    // a progress bar on the right edge of the scene
    int h = (int)((p < 0 ? 0 : p > 1 ? 1 : p) * (SH - K(8)));
    gfx_fill_rect(SX + SW - K(12), SY + K(4), K(8), SH - K(8), rgb(20, 20, 30));
    gfx_fill_rect(SX + SW - K(12), SY + SH - K(4) - h, K(8), h, c);
}

static void draw_cat(int x, int y, bool awake)
{
    uint16_t fur = rgb(240, 150, 60), dark = rgb(170, 90, 30);
    gfx_fill_ellipse(x, y + K(20), K(70), K(26), fur);         // body
    gfx_fill_ellipse(x - K(60), y + K(4), K(30), K(24), fur);  // head
    gfx_spike(x - K(84), y - K(30), K(20), K(20), fur);
    gfx_spike(x - K(56), y - K(30), K(20), K(20), fur);
    for (int i = 0; i < 3; i++) {
        gfx_fill_rect(x - K(20) + i * K(22), y + K(2), K(6), K(30), dark);  // stripes
    }
    gfx_fill_ellipse(x + K(76), y + K(30), K(22), K(7), fur);  // tail
    if (awake) {
        gfx_fill_circle(x - K(70), y + K(2), K(7), rgb(255, 255, 255));
        gfx_fill_circle(x - K(50), y + K(2), K(7), rgb(255, 255, 255));
        gfx_fill_circle(x - K(70), y + K(2), K(3), rgb(0, 0, 0));
        gfx_fill_circle(x - K(50), y + K(2), K(3), rgb(0, 0, 0));
    } else {
        gfx_fill_rect(x - K(76), y + K(2), K(12), K(2), rgb(60, 30, 10));
        gfx_fill_rect(x - K(56), y + K(2), K(12), K(2), rgb(60, 30, 10));
    }
    gfx_fill_circle(x - K(60), y + K(12), K(3), rgb(255, 120, 150));
}

#if BOARD_BAR_SCREEN
static void draw_task(void)
{
    const task_t *t = &s_task;
    char buf[24];
    switch (t->kind) {
    case T_TILT: {
        scene_bg(rgb(20, 110, 60), rgb(16, 96, 52));
        for (int i = 0; i < 6; i++) {
            gfx_fill_rect(SX + i * 82, SY, 2, SH, rgb(26, 124, 70));
        }
        gfx_fill_circle((int)t->tx, (int)t->ty + 3, 20, rgb(10, 40, 20));
        gfx_ring((int)t->tx, (int)t->ty, 20, 15, rgb(90, 160, 255));
        gfx_fill_circle((int)t->tx, (int)t->ty, 15, rgb(10, 20, 50));
        gfx_fill_circle((int)t->x + 2, (int)t->y + 3, 9, rgb(10, 50, 25));
        gfx_fill_circle((int)t->x, (int)t->y, 9, rgb(240, 60, 60));
        gfx_fill_circle((int)t->x - 3, (int)t->y - 3, 3, rgb(255, 200, 200));
        break;
    }
    case T_SHOUT: {
        scene_bg(rgb(80, 170, 255), rgb(120, 200, 255));
        int r = 16 + (int)(t->prog * 46);
        int cx = SX + SW / 2, cy = SY + 64 - (int)(t->prog * 10);
        if (!t->result) {
            gfx_fill_rect(cx, cy + r, 1, SY + SH - cy - r, rgb(60, 60, 60));
            gfx_fill_ellipse(cx, cy, r, r + r / 6, rgb(240, 50, 110));
            gfx_fill_ellipse(cx - r / 3, cy - r / 3, r / 4, r / 3, rgb(255, 170, 200));
            gfx_spike(cx - 5, cy + r + r / 6 - 2, 10, 7, rgb(200, 40, 90));
        } else {
            center_shadow_in(SX, SW, SY + 50, "POP!", 5, rgb(255, 255, 255));
        }
        draw_meter(t->prog, rgb(240, 50, 110));
        float lv = s_lvl / (2.5f * s_th);
        gfx_fill_rect(SX + 10, SY + SH - 12, (int)((lv > 1.5f ? 1.5f : lv) * 150), 6, rgb(255, 255, 255));
        gfx_fill_rect(SX + 110, SY + SH - 14, 2, 10, rgb(20, 20, 20));
        break;
    }
    case T_HUM: {
        scene_bg(rgb(120, 190, 255), rgb(90, 190, 90));
        int cx = SX + SW / 2, cy = SY + 52;
        gfx_fill_rect(cx - 6, cy, 12, SY + SH - cy, rgb(230, 230, 230));
        for (int b = 0; b < 4; b++) {
            float a = t->x + b * (TAU / 4);
            for (int k = 6; k < 46; k += 4) {
                gfx_fill_circle(cx + (int)(fcos(a) * k), cy + (int)(fsin(a) * k), 3 + k / 12,
                                b & 1 ? rgb(255, 90, 90) : rgb(255, 255, 255));
            }
        }
        gfx_fill_circle(cx, cy, 6, rgb(250, 200, 40));
        draw_meter(t->prog, rgb(250, 200, 40));
        break;
    }
    case T_QUIET: {
        scene_bg(rgb(30, 20, 60), rgb(60, 40, 90));
        gfx_fill_circle(SX + SW - 60, SY + 30, 16, rgb(250, 240, 180));
        gfx_fill_ellipse(SX + SW / 2, SY + 110, 120, 16, rgb(120, 60, 140));  // basket
        draw_cat(SX + SW / 2, SY + 70, t->result < 0);
        if (!t->result) {
            int z = (int)(s_time * 2) % 3;
            for (int i = 0; i <= z; i++) {
                text_shadow(SX + SW / 2 - 110 + i * 14, SY + 30 - i * 10, "Z", 2, rgb(200, 200, 255));
            }
        }
        draw_meter(t->prog, rgb(160, 140, 255));
        float lv = s_lvl / (2.2f * s_th);
        gfx_fill_rect(SX + 10, SY + SH - 12, (int)((lv > 1.2f ? 1.2f : lv) * 150), 6,
                      lv > 0.45f ? rgb(255, 90, 90) : rgb(120, 240, 140));
        break;
    }
    case T_SHAKE: {
        scene_bg(rgb(255, 200, 80), rgb(240, 150, 60));
        int j = (int)(imu_shake() * 3);
        int cx = SX + SW / 2 + (j ? irand(j + 1) - j / 2 : 0), cy = SY + 80;
        gfx_fill_rect(cx - 26, cy - 44, 52, 88, rgb(220, 30, 40));
        gfx_fill_rect(cx - 26, cy - 44, 52, 6, rgb(200, 200, 210));
        gfx_fill_rect(cx - 26, cy + 38, 52, 6, rgb(200, 200, 210));
        gfx_fill_rect(cx - 20, cy - 10, 40, 20, rgb(255, 255, 255));
        gfx_text_center_in(cx - 26, 52, cy - 3, "FIZZ", 1, rgb(220, 30, 40));
        for (int i = 0; i < 6; i++) {
            int by = cy + 36 - (int)fmodf(s_time * 60 * (1 + t->prog * 3) + i * 13, 70);
            gfx_fill_circle(cx - 18 + i * 7, by, 2, rgb(255, 240, 240));
        }
        draw_meter(t->prog, rgb(220, 30, 40));
        break;
    }
    case T_STILL: {
        scene_bg(rgb(250, 220, 190), rgb(245, 205, 170));
        int fx = SX + SW / 2 - 30, fy = SY + 60;
        gfx_fill_circle(fx, fy, 48, rgb(255, 210, 170));  // a face
        gfx_fill_circle(fx - 18, fy - 12, 7, rgb(255, 255, 255));
        gfx_fill_circle(fx + 18, fy - 12, 7, rgb(255, 255, 255));
        int lx = (int)((t->x - fx) / 20), ly = (int)((t->y - fy) / 20);
        gfx_fill_circle(fx - 18 + lx, fy - 12 + ly, 3, rgb(0, 0, 0));
        gfx_fill_circle(fx + 18 + lx, fy - 12 + ly, 3, rgb(0, 0, 0));
        gfx_fill_ellipse(fx, fy + 6, 8, 10, rgb(240, 150, 130));  // nose
        gfx_fill_rect(fx - 14, fy + 26, 28, 3, rgb(160, 60, 60));
        // the fly
        int x = (int)t->x, y = (int)t->y;
        gfx_fill_ellipse(x - 4, y - 5, 5, 3, rgb(210, 230, 255));
        gfx_fill_ellipse(x + 4, y - 5, 5, 3, rgb(210, 230, 255));
        gfx_fill_circle(x, y, 4, rgb(30, 30, 30));
        draw_meter(t->prog, rgb(80, 80, 80));
        break;
    }
    case T_FLIP: {
        scene_bg(rgb(255, 230, 190), rgb(240, 200, 150));
        int cx = SX + SW / 2, cy = SY + 96;
        gfx_fill_ellipse(cx, cy, 70, 14, rgb(50, 50, 60));  // pan
        gfx_fill_rect(cx + 66, cy - 4, 70, 8, rgb(40, 40, 50));
        float a = t->x;
        int h = (int)(fabsf(fcos(a)) * 10) + 2;
        int up = t->phase ? (int)(fabsf(fsin(a)) * 40) : 0;
        gfx_fill_ellipse(cx, cy - 10 - up, 50, h, fcos(a) > 0 ? rgb(240, 190, 90) : rgb(200, 130, 50));
        text_shadow(SX + 16, SY + 30, t->phase ? "NOW BACK UP!" : "FACE DOWN...", 2, rgb(120, 60, 20));
        break;
    }
    case T_SNAP: {
        scene_bg(rgb(40, 20, 60), rgb(60, 30, 80));
        int wob = t->a > 0 ? (int)(fsin(s_time * 60) * 5) : 0;
        int cx = SX + SW / 2 + wob, by = SY + SH;
        gfx_fill_rect(cx - 22, by - 70, 44, 70, rgb(40, 130, 70));
        gfx_fill_rect(cx - 10, by - 100, 20, 32, rgb(40, 130, 70));
        gfx_fill_rect(cx - 22, by - 50, 44, 22, rgb(250, 230, 180));
        gfx_text_center_in(cx - 22, 44, by - 43, "FIZZ", 1, rgb(120, 40, 40));
        int cork_y = by - 112 + (int)t->y;
        gfx_fill_rect(cx - 8, cork_y, 16, 14, rgb(200, 150, 90));
        if (t->result > 0) {
            for (int i = 0; i < 5; i++) {
                gfx_fill_circle(cx - 12 + i * 6, by - 104 - (int)(fsin(s_time * 20 + i) * 6) - i * 3, 3,
                                rgb(255, 250, 220));
            }
        }
        gfx_spike(SX + 40, SY + 30, 30, 40, rgb(255, 220, 60));  // an arrow up
        gfx_fill_rect(SX + 49, SY + 68, 12, 40, rgb(255, 220, 60));
        break;
    }
    case T_KNOCK: {
        scene_bg(rgb(120, 170, 220), rgb(110, 90, 70));
        int shake = t->a > 0 ? (int)(fsin(s_time * 90) * 4) : 0;
        int dx = SX + SW / 2 - 40 + shake, dy = SY + 14;
        if (t->result > 0) {
            gfx_fill_rect(dx, dy, 80, SH - 14, rgb(250, 240, 200));
            gfx_fill_circle(dx + 40, dy + 50, 20, rgb(255, 220, 60));  // a smile
            gfx_fill_rect(dx + 30, dy + 56, 20, 4, rgb(120, 60, 0));
        } else {
            gfx_fill_rect(dx, dy, 80, SH - 14, rgb(150, 80, 40));
            gfx_frame_rect(dx + 8, dy + 10, 64, 44, 3, rgb(120, 60, 30));
            gfx_frame_rect(dx + 8, dy + 64, 64, 44, 3, rgb(120, 60, 30));
            gfx_fill_circle(dx + 66, dy + 64, 5, rgb(250, 210, 60));
        }
        for (int i = 0; i < 2; i++) {
            gfx_fill_circle(SX + 60 + i * 30, SY + SH - 24, 10, i < t->n ? rgb(255, 220, 60) : rgb(70, 60, 50));
        }
        if (t->a > 0) {
            text_shadow(dx + 90, dy + 20, "KNOCK!", 2, rgb(255, 255, 255));
        }
        break;
    }
    case T_WORD: {
        scene_bg(rgb(245, 245, 250), rgb(235, 235, 245));
        center_shadow_in(SX, SW, SY + 14, WORDS[t->answer], 6, word_color(t->n));
        for (int i = 0; i < 4; i++) {
            int x = SX + 10 + i * 118;
            gfx_fill_rect(x, SY + 80, 110, 50, word_color(t->opt[i]));
            gfx_frame_rect(x, SY + 80, 110, 50, 2, rgb(40, 40, 40));
        }
        break;
    }
    case T_COUNT: {
        scene_bg(rgb(30, 30, 70), rgb(30, 30, 70));
        gfx_fill_rect(CNT_X - 6, SY, 2, SH, rgb(90, 90, 150));
        for (int i = 0; i < t->answer; i++) {
            gfx_fill_circle(t->px[i], t->py[i], 9, hsv(i * 40, 200, 255));
        }
        count_answers(t);
        break;
    }
    case T_TRACE: {
        scene_bg(rgb(20, 30, 50), rgb(20, 30, 50));
        for (int x = 180; x < 612; x += 3) {
            int y = (int)trace_y((float)x);
            uint16_t c = x <= (int)t->x ? pl_color(s_holder, 230) : rgb(70, 80, 120);
            gfx_fill_rect(x, y - 16, 3, 32, c);
        }
        for (int x = 180; x < 612; x += 12) {
            gfx_fill_rect(x, (int)trace_y((float)x) - 1, 6, 2, rgb(240, 240, 255));
        }
        gfx_ring(180, (int)trace_y(180), 22, 18, rgb(120, 240, 140));
        gfx_fill_circle(606, (int)trace_y(606), 14, rgb(255, 220, 60));
        if (!t->touch && t->x <= 180) {
            text_shadow(SX + 4, SY + SH - 18, "START HERE", 2, rgb(120, 240, 140));
        }
        break;
    }
    case T_SIDE: {
        scene_bg(rgb(60, 40, 90), rgb(60, 40, 90));
        int cx = SX + SW / 2, cy = SY + 70;
        float a = t->x * 1.5708f;
        // a phone picture that turns with the board, and a curved arrow
        for (int k = -30; k <= 30; k += 3) {
            int px = cx + (int)(fcos(a) * k), py = cy + (int)(fsin(a) * k);
            gfx_fill_circle(px, py, 12, rgb(200, 200, 230));
        }
        for (int k = 0; k < 12; k++) {
            float b = -1.2f + k * 0.2f;
            gfx_fill_circle(cx + (int)(fcos(b) * 70), cy + (int)(fsin(b) * 50), 4, rgb(255, 220, 60));
        }
        gfx_spike(cx + 60, cy + 36, 20, 16, rgb(255, 220, 60));
        break;
    }
    case T_FROGS: {
        scene_bg(rgb(80, 170, 90), rgb(60, 150, 70));
        for (int i = 0; i < 8; i++) {
            int x, y;
            frog_hole(i, &x, &y);
            gfx_fill_ellipse(x, y + 16, 34, 10, rgb(40, 60, 90));
            if (!t->pk[i]) {
                continue;
            }
            uint16_t c = t->pk[i] == 1 ? rgb(90, 230, 80) : rgb(220, 50, 60);
            gfx_fill_ellipse(x, y + 4, 26, 16, c);
            gfx_fill_circle(x - 12, y - 10, 8, c);
            gfx_fill_circle(x + 12, y - 10, 8, c);
            gfx_fill_circle(x - 12, y - 11, 4, rgb(255, 255, 255));
            gfx_fill_circle(x + 12, y - 11, 4, rgb(255, 255, 255));
            gfx_fill_circle(x - 12, y - 11, 2, rgb(0, 0, 0));
            gfx_fill_circle(x + 12, y - 11, 2, rgb(0, 0, 0));
            gfx_fill_rect(x - 10, y + 6, 20, 2, rgb(30, 60, 30));
        }
        snprintf(buf, sizeof(buf), "%d/%d", t->n, t->need);
        text_shadow(SX + SW - 70, SY + 4, buf, 2, rgb(255, 255, 255));
        break;
    }
    case T_SWIPE: {
        scene_bg(rgb(190, 230, 255), rgb(160, 210, 140));
        int rx = SX + 245;
        int cy = t->phase ? (int)t->y : SY + 78;
        if (!t->phase) {
            gfx_fill_rect(rx - 1, SY, 3, 70, rgb(140, 100, 60));
        }
        if (t->phase < 2) {
            gfx_fill_circle(rx, cy, 10, rgb(255, 80, 160));
            gfx_fill_rect(rx - 16, cy - 3, 6, 6, rgb(255, 200, 230));
            gfx_fill_rect(rx + 10, cy - 3, 6, 6, rgb(255, 200, 230));
        }
        // the hungry monster
        int my = SY + SH - 12;
        gfx_fill_ellipse(rx, my, 40, 26, rgb(90, 200, 100));
        gfx_fill_ellipse(rx, my - 6, 22, t->phase == 2 ? 4 : 12, rgb(60, 20, 30));
        gfx_fill_circle(rx - 16, my - 26, 7, rgb(255, 255, 255));
        gfx_fill_circle(rx + 16, my - 26, 7, rgb(255, 255, 255));
        gfx_fill_circle(rx - 16, my - 26, 3, rgb(0, 0, 0));
        gfx_fill_circle(rx + 16, my - 26, 3, rgb(0, 0, 0));
        if (t->phase == 2) {
            text_shadow(rx + 50, my - 40, "YUM!", 2, rgb(255, 255, 255));
        }
        break;
    }
    default:
        break;
    }
}
#else
// CoreS3: the same scenes in 236 x 188, with the buttons in a 2 x 2 grid
static void draw_task(void)
{
    const task_t *t = &s_task;
    char buf[24];
    switch (t->kind) {
    case T_TILT: {
        scene_bg(rgb(20, 110, 60), rgb(16, 96, 52));
        for (int i = 0; i < 6; i++) {
            gfx_fill_rect(SX + i * TILT_LINE, SY, K(2), SH, rgb(26, 124, 70));
        }
        gfx_fill_circle((int)t->tx, (int)t->ty + K(3), K(20), rgb(10, 40, 20));
        gfx_ring((int)t->tx, (int)t->ty, K(20), K(15), rgb(90, 160, 255));
        gfx_fill_circle((int)t->tx, (int)t->ty, K(15), rgb(10, 20, 50));
        gfx_fill_circle((int)t->x + K(2), (int)t->y + K(3), K(9), rgb(10, 50, 25));
        gfx_fill_circle((int)t->x, (int)t->y, K(9), rgb(240, 60, 60));
        gfx_fill_circle((int)t->x - K(3), (int)t->y - K(3), K(3), rgb(255, 200, 200));
        break;
    }
    case T_SHOUT: {
        scene_bg(rgb(80, 170, 255), rgb(120, 200, 255));
        int r = K(16) + (int)(t->prog * K(46));
        int cx = SX + SW / 2, cy = SY + K(84) - (int)(t->prog * K(10));
        if (!t->result) {
            gfx_fill_rect(cx, cy + r, 1, SY + SH - cy - r, rgb(60, 60, 60));
            gfx_fill_ellipse(cx, cy, r, r + r / 6, rgb(240, 50, 110));
            gfx_fill_ellipse(cx - r / 3, cy - r / 3, r / 4, r / 3, rgb(255, 170, 200));
            gfx_spike(cx - K(5), cy + r + r / 6 - K(2), K(10), K(7), rgb(200, 40, 90));
        } else {
            center_shadow_in(SX, SW, SY + K(70), "POP!", TS(5), rgb(255, 255, 255));
        }
        draw_meter(t->prog, rgb(240, 50, 110));
        float lv = s_lvl / (2.5f * s_th);
        gfx_fill_rect(SX + K(10), SY + SH - K(12), (int)((lv > 1.5f ? 1.5f : lv) * K(100)), K(6), rgb(255, 255, 255));
        gfx_fill_rect(SX + K(77), SY + SH - K(14), K(2), K(10), rgb(20, 20, 20));
        break;
    }
    case T_HUM: {
        scene_bg(rgb(120, 190, 255), rgb(90, 190, 90));
        int cx = SX + SW / 2, cy = SY + K(72);
        gfx_fill_rect(cx - K(6), cy, K(12), SY + SH - cy, rgb(230, 230, 230));
        for (int b = 0; b < 4; b++) {
            float a = t->x + b * (TAU / 4);
            for (int k = K(6); k < K(52); k += K(4)) {
                gfx_fill_circle(cx + (int)(fcos(a) * k), cy + (int)(fsin(a) * k), K(3) + k / 12,
                                b & 1 ? rgb(255, 90, 90) : rgb(255, 255, 255));
            }
        }
        gfx_fill_circle(cx, cy, K(6), rgb(250, 200, 40));
        draw_meter(t->prog, rgb(250, 200, 40));
        break;
    }
    case T_QUIET: {
        scene_bg(rgb(30, 20, 60), rgb(60, 40, 90));
        gfx_fill_circle(SX + SW - K(34), SY + K(24), K(14), rgb(250, 240, 180));
        gfx_fill_ellipse(SX + SW / 2, SY + K(138), K(104), K(14), rgb(120, 60, 140));  // basket
        draw_cat(SX + SW / 2 + K(4), SY + K(98), t->result < 0);
        if (!t->result) {
            int z = (int)(s_time * 2) % 3;
            for (int i = 0; i <= z; i++) {
                text_shadow(SX + K(10) + i * K(14), SY + K(50) - i * K(12), "Z", TS(2), rgb(200, 200, 255));
            }
        }
        draw_meter(t->prog, rgb(160, 140, 255));
        float lv = s_lvl / (2.2f * s_th);
        gfx_fill_rect(SX + K(10), SY + SH - K(12), (int)((lv > 1.2f ? 1.2f : lv) * K(100)), K(6),
                      lv > 0.45f ? rgb(255, 90, 90) : rgb(120, 240, 140));
        break;
    }
    case T_SHAKE: {
        scene_bg(rgb(255, 200, 80), rgb(240, 150, 60));
        int j = (int)(imu_shake() * K(3));
        int cx = SX + SW / 2 + (j ? irand(j + 1) - j / 2 : 0), cy = SY + K(96);
        gfx_fill_rect(cx - K(26), cy - K(44), K(52), K(88), rgb(220, 30, 40));
        gfx_fill_rect(cx - K(26), cy - K(44), K(52), K(6), rgb(200, 200, 210));
        gfx_fill_rect(cx - K(26), cy + K(38), K(52), K(6), rgb(200, 200, 210));
        gfx_fill_rect(cx - K(20), cy - K(10), K(40), K(20), rgb(255, 255, 255));
        gfx_text_center_in(cx - K(26), K(52), cy - K(3), "FIZZ", TS(1), rgb(220, 30, 40));
        for (int i = 0; i < 6; i++) {
            int by = cy + K(36) - (int)fmodf(s_time * 60 * (1 + t->prog * 3) + i * K(13), K(70));
            gfx_fill_circle(cx - K(18) + i * K(7), by, K(2), rgb(255, 240, 240));
        }
        draw_meter(t->prog, rgb(220, 30, 40));
        break;
    }
    case T_STILL: {
        scene_bg(rgb(250, 220, 190), rgb(245, 205, 170));
        int fx = SX + SW / 2 - K(10), fy = SY + K(96);
        gfx_fill_circle(fx, fy, K(48), rgb(255, 210, 170));  // a face
        gfx_fill_circle(fx - K(18), fy - K(12), K(7), rgb(255, 255, 255));
        gfx_fill_circle(fx + K(18), fy - K(12), K(7), rgb(255, 255, 255));
        int lx = (int)((t->x - fx) / 20), ly = (int)((t->y - fy) / 20);
        gfx_fill_circle(fx - K(18) + lx, fy - K(12) + ly, K(3), rgb(0, 0, 0));
        gfx_fill_circle(fx + K(18) + lx, fy - K(12) + ly, K(3), rgb(0, 0, 0));
        gfx_fill_ellipse(fx, fy + K(6), K(8), K(10), rgb(240, 150, 130));  // nose
        gfx_fill_rect(fx - K(14), fy + K(26), K(28), K(3), rgb(160, 60, 60));
        // the fly
        int x = (int)t->x, y = (int)t->y;
        gfx_fill_ellipse(x - K(4), y - K(5), K(5), K(3), rgb(210, 230, 255));
        gfx_fill_ellipse(x + K(4), y - K(5), K(5), K(3), rgb(210, 230, 255));
        gfx_fill_circle(x, y, K(4), rgb(30, 30, 30));
        draw_meter(t->prog, rgb(80, 80, 80));
        break;
    }
    case T_FLIP: {
        scene_bg(rgb(255, 230, 190), rgb(240, 200, 150));
        int cx = SX + SW / 2 - K(34), cy = SY + K(130);
        gfx_fill_ellipse(cx, cy, K(70), K(14), rgb(50, 50, 60));  // pan
        gfx_fill_rect(cx + K(66), cy - K(4), K(70), K(8), rgb(40, 40, 50));
        float a = t->x;
        int h = (int)(fabsf(fcos(a)) * K(10)) + K(2);
        int up = t->phase ? (int)(fabsf(fsin(a)) * K(40)) : 0;
        gfx_fill_ellipse(cx, cy - K(10) - up, K(50), h, fcos(a) > 0 ? rgb(240, 190, 90) : rgb(200, 130, 50));
        text_shadow(SX + K(10), SY + K(26), t->phase ? "NOW BACK UP!" : "FACE DOWN...", TS(2), rgb(120, 60, 20));
        break;
    }
    case T_SNAP: {
        scene_bg(rgb(40, 20, 60), rgb(60, 30, 80));
        int wob = t->a > 0 ? (int)(fsin(s_time * 60) * K(5)) : 0;
        int cx = SX + SW / 2 + K(20) + wob, by = SY + SH;
        gfx_fill_rect(cx - K(22), by - K(70), K(44), K(70), rgb(40, 130, 70));
        gfx_fill_rect(cx - K(10), by - K(100), K(20), K(32), rgb(40, 130, 70));
        gfx_fill_rect(cx - K(22), by - K(50), K(44), K(22), rgb(250, 230, 180));
        gfx_text_center_in(cx - K(22), K(44), by - K(43), "FIZZ", TS(1), rgb(120, 40, 40));
        int cork_y = by - K(112) + (int)t->y;
        gfx_fill_rect(cx - K(8), cork_y, K(16), K(14), rgb(200, 150, 90));
        if (t->result > 0) {
            for (int i = 0; i < 5; i++) {
                gfx_fill_circle(cx - K(12) + i * K(6), by - K(104) - (int)(fsin(s_time * 20 + i) * K(6)) - i * K(3),
                                K(3), rgb(255, 250, 220));
            }
        }
        gfx_spike(SX + K(40), SY + K(40), K(30), K(40), rgb(255, 220, 60));  // an arrow up
        gfx_fill_rect(SX + K(49), SY + K(78), K(12), K(50), rgb(255, 220, 60));
        break;
    }
    case T_KNOCK: {
        scene_bg(rgb(120, 170, 220), rgb(110, 90, 70));
        int shake = t->a > 0 ? (int)(fsin(s_time * 90) * K(4)) : 0;
        int dx = SX + SW / 2 - K(50) + shake, dy = SY + K(14);
        if (t->result > 0) {
            gfx_fill_rect(dx, dy, K(80), SH - K(14), rgb(250, 240, 200));
            gfx_fill_circle(dx + K(40), dy + K(70), K(20), rgb(255, 220, 60));  // a smile
            gfx_fill_rect(dx + K(30), dy + K(76), K(20), K(4), rgb(120, 60, 0));
        } else {
            gfx_fill_rect(dx, dy, K(80), SH - K(14), rgb(150, 80, 40));
            gfx_frame_rect(dx + K(8), dy + K(12), K(64), K(68), K(3), rgb(120, 60, 30));
            gfx_frame_rect(dx + K(8), dy + K(92), K(64), K(68), K(3), rgb(120, 60, 30));
            gfx_fill_circle(dx + K(66), dy + K(86), K(5), rgb(250, 210, 60));
        }
        for (int i = 0; i < 2; i++) {
            gfx_fill_circle(SX + K(22) + i * K(26), SY + SH - K(24), K(10),
                            i < t->n ? rgb(255, 220, 60) : rgb(70, 60, 50));
        }
        if (t->a > 0) {
            text_shadow(dx + K(84), dy + K(20), "KNOCK!", TS(2), rgb(255, 255, 255));
        }
        break;
    }
    case T_WORD: {
        scene_bg(rgb(245, 245, 250), rgb(235, 235, 245));
        center_shadow_in(SX, SW, SY + K(14), WORDS[t->answer], TS(6), word_color(t->n));
        for (int i = 0; i < 4; i++) {
            int x = SX + WB_X + (i % 2) * WB_S, y = SY + WB_Y + (i / 2) * WB_SY;
            gfx_fill_rect(x, y, WB_W, WB_H, word_color(t->opt[i]));
            gfx_frame_rect(x, y, WB_W, WB_H, K(2), rgb(40, 40, 40));
        }
        break;
    }
    case T_COUNT: {
        scene_bg(rgb(30, 30, 70), rgb(30, 30, 70));
        gfx_fill_rect(SX, SY + COUNT_H + 1, SW, K(2), rgb(90, 90, 150));
        for (int i = 0; i < t->answer; i++) {
            gfx_fill_circle(t->px[i], t->py[i], K(9), hsv(i * 40, 200, 255));
        }
        count_answers(t);
        break;
    }
    case T_TRACE: {
        scene_bg(rgb(20, 30, 50), rgb(20, 30, 50));
        for (int x = TR_X0; x < TR_X1; x += K(3)) {
            int y = (int)trace_y((float)x);
            uint16_t c = x <= (int)t->x ? pl_color(s_holder, 230) : rgb(70, 80, 120);
            gfx_fill_rect(x, y - K(16), K(3), K(32), c);
        }
        for (int x = TR_X0; x < TR_X1; x += K(12)) {
            gfx_fill_rect(x, (int)trace_y((float)x) - 1, K(6), K(2), rgb(240, 240, 255));
        }
        gfx_ring(TR_X0, (int)trace_y(TR_X0), K(22), K(18), rgb(120, 240, 140));
        gfx_fill_circle(TR_X1 - K(6), (int)trace_y(TR_X1 - K(6)), K(14), rgb(255, 220, 60));
        if (!t->touch && t->x <= TR_X0) {
            text_shadow(SX + K(8), SY + SH - K(14), "START HERE", TS(1), rgb(120, 240, 140));
        }
        break;
    }
    case T_SIDE: {
        scene_bg(rgb(60, 40, 90), rgb(60, 40, 90));
        int cx = SX + SW / 2 - K(10), cy = SY + K(96);
        float a = t->x * 1.5708f;
        // a phone picture that turns with the board, and a curved arrow
        for (int k = -K(30); k <= K(30); k += K(3)) {
            int px = cx + (int)(fcos(a) * k), py = cy + (int)(fsin(a) * k);
            gfx_fill_circle(px, py, K(12), rgb(200, 200, 230));
        }
        for (int k = 0; k < 12; k++) {
            float b = -1.2f + k * 0.2f;
            gfx_fill_circle(cx + (int)(fcos(b) * K(70)), cy + (int)(fsin(b) * K(56)), K(4), rgb(255, 220, 60));
        }
        gfx_spike(cx + K(60), cy + K(40), K(20), K(16), rgb(255, 220, 60));
        break;
    }
    case T_FROGS: {
        scene_bg(rgb(80, 170, 90), rgb(60, 150, 70));
        for (int i = 0; i < 8; i++) {
            int x, y;
            frog_hole(i, &x, &y);
            gfx_fill_ellipse(x, y + K(14), K(27), K(9), rgb(40, 60, 90));
            if (!t->pk[i]) {
                continue;
            }
            uint16_t c = t->pk[i] == 1 ? rgb(90, 230, 80) : rgb(220, 50, 60);
            gfx_fill_ellipse(x, y + K(4), K(22), K(14), c);
            gfx_fill_circle(x - K(10), y - K(9), K(7), c);
            gfx_fill_circle(x + K(10), y - K(9), K(7), c);
            gfx_fill_circle(x - K(10), y - K(10), K(4), rgb(255, 255, 255));
            gfx_fill_circle(x + K(10), y - K(10), K(4), rgb(255, 255, 255));
            gfx_fill_circle(x - K(10), y - K(10), K(2), rgb(0, 0, 0));
            gfx_fill_circle(x + K(10), y - K(10), K(2), rgb(0, 0, 0));
            gfx_fill_rect(x - K(8), y + K(6), K(16), K(2), rgb(30, 60, 30));
        }
        snprintf(buf, sizeof(buf), "%d/%d", t->n, t->need);
        text_shadow(SX + SW - K(40), SY + SH - K(14), buf, TS(1), rgb(255, 255, 255));
        break;
    }
    case T_SWIPE: {
        scene_bg(rgb(190, 230, 255), rgb(160, 210, 140));
        int rx = SW_ROPE_X;
        int cy = t->phase ? (int)t->y : SY + SW_CANDY_Y;
        if (!t->phase) {
            gfx_fill_rect(rx - 1, SY, K(3), SW_ROPE_H, rgb(140, 100, 60));
        }
        if (t->phase < 2) {
            gfx_fill_circle(rx, cy, K(10), rgb(255, 80, 160));
            gfx_fill_rect(rx - K(16), cy - K(3), K(6), K(6), rgb(255, 200, 230));
            gfx_fill_rect(rx + K(10), cy - K(3), K(6), K(6), rgb(255, 200, 230));
        }
        // the hungry monster
        int my = SY + SH - K(12);
        gfx_fill_ellipse(rx, my, K(40), K(26), rgb(90, 200, 100));
        gfx_fill_ellipse(rx, my - K(6), K(22), t->phase == 2 ? K(4) : K(12), rgb(60, 20, 30));
        gfx_fill_circle(rx - K(16), my - K(26), K(7), rgb(255, 255, 255));
        gfx_fill_circle(rx + K(16), my - K(26), K(7), rgb(255, 255, 255));
        gfx_fill_circle(rx - K(16), my - K(26), K(3), rgb(0, 0, 0));
        gfx_fill_circle(rx + K(16), my - K(26), K(3), rgb(0, 0, 0));
        if (t->phase == 2) {
            text_shadow(rx + K(44), my - K(40), "YUM!", TS(2), rgb(255, 255, 255));
        }
        // a hint: the way to swipe
        if (!t->phase) {
            text_shadow(SX + K(8), SY + K(40), "SWIPE", TS(1), rgb(60, 90, 130));
        }
        break;
    }
    default:
        break;
    }
}
#endif

// ---------------------------------------------------------------- drawing: bomb, panel

// The 3.49 panel: the fuse goes up 1 px for each 2 px to the right (not 2 px), so it does not cross the name bar.
static bool s_flat_fuse;

// A cartoon bomb with a face. fuse: 1..0. mood: 0 calm .. 1 panic.
static void draw_bomb(int cx, int cy, int r, float fuse, float mood, bool sparks)
{
    int wob = (int)(fsin(s_time * (6 + mood * 30)) * (1 + mood * K(3)));
    cx += wob;
    gfx_fill_circle(cx + K(3), cy + K(4), r, rgb(10, 10, 16));
    gfx_fill_circle(cx, cy, r, rgb(38, 38, 52));
    gfx_fill_circle(cx - r / 3, cy - r / 3, r / 3, rgb(80, 80, 100));
    gfx_fill_circle(cx - r / 3 - K(2), cy - r / 3 - K(2), r / 8, rgb(170, 170, 190));
    // cap
    gfx_fill_rect(cx + r / 3, cy - r - K(4), r / 2, r / 3, rgb(90, 90, 110));
    // the fuse: a curve that gets shorter (shorter on the CoreS3: it stays in the narrow panel)
#if BOARD_BAR_SCREEN
    int n = (int)(fuse * 22) + 1;
#else
    int n = (int)(fuse * 16) + 1;
#endif
    int fx = cx + r / 3 + r / 4, fy = cy - r - K(4);
    int tipx = fx, tipy = fy;
    for (int i = 0; i < n; i++) {
        float a = i * 0.28f;
        tipx = fx + i * K(2) + (int)(fsin(a) * K(4));
        tipy = fy - i * (s_flat_fuse ? 1 : K(2));
        gfx_fill_rect(tipx - 1, tipy - 1, K(3), K(3), rgb(200, 160, 100));
    }
    if (sparks) {
        for (int i = 0; i < 5; i++) {
            float a = s_time * 23 + i * 1.3f;
            int sx = tipx + (int)(fcos(a) * (K(3) + (i * K(7)) % 6)),
                sy = tipy + (int)(fsin(a) * (K(3) + (i * K(5)) % 6));
            gfx_fill_rect(sx, sy, K(2), K(2), i & 1 ? rgb(255, 240, 120) : rgb(255, 140, 40));
        }
        gfx_fill_circle(tipx, tipy, K(3), rgb(255, 255, 200));
        if (s_part && irand(3) == 0) {
            spawn((float)tipx, (float)tipy, frand(-K(60), K(60)), frand(-K(90), -K(20)), frand(0.2f, 0.5f),
                  irand(2) ? rgb(255, 220, 80) : rgb(255, 120, 30), K(2));
        }
    }
    // the face: eyes look up at the fuse; wide eyes and sweat when it is near
    int ex = r / 3, ey = cy + r / 8;
    int ew = K(5) + (int)(mood * K(3));
    gfx_fill_circle(cx - ex, ey, ew, rgb(255, 255, 255));
    gfx_fill_circle(cx + ex, ey, ew, rgb(255, 255, 255));
    gfx_fill_circle(cx - ex + 1, ey - K(2), K(2) + (int)(mood * 1), rgb(0, 0, 0));
    gfx_fill_circle(cx + ex + 1, ey - K(2), K(2) + (int)(mood * 1), rgb(0, 0, 0));
    if (mood > 0.5f) {
        gfx_fill_rect(cx - r / 4, cy + r / 2, r / 2, K(3), rgb(0, 0, 0));
        int dy = (int)fmodf(s_time * 40, K(20));
        gfx_fill_circle(cx - r + K(8), cy - r / 3 + dy, K(3), rgb(120, 200, 255));
    } else {
        gfx_fill_rect(cx - r / 5, cy + r / 2, r / 3, K(2), rgb(0, 0, 0));
    }
}

static float bomb_mood(void)
{
    if (!s_running) {
        return 0.1f;
    }
    if (solo()) {
        float m = 1.0f - s_bomb_left / 10.0f;
        return m < 0 ? 0 : m > 1 ? 1 : m;
    }
    float f = 1.0f - s_fuse;
    return f < 0 ? 0 : f > 1 ? 1 : f;
}

static void draw_lives(int x, int y)
{
    for (int p = 0; p < s_np; p++) {
        int yy = y + p * K(10);
        char tag[4];
        snprintf(tag, sizeof(tag), "P%d", p + 1);
        gfx_text(x - K(8), yy + 1, tag, TS(1), pl_color(p, s_lives[p] > 0 ? 255 : 90));
        for (int l = 0; l < LIVES; l++) {
            bool on = l < s_lives[p];
            gfx_fill_circle(x + K(14) + l * K(12), yy + K(4), K(4), on ? rgb(40, 40, 55) : rgb(30, 30, 30));
            if (on) {
                gfx_fill_rect(x + K(16) + l * K(12), yy - 1, K(2), K(2), pl_color(p, 255));
            }
        }
    }
}

#if BOARD_BAR_SCREEN
static void draw_panel(void)
{
    uint16_t base = pl_color(s_holder, 60);
    gfx_fill_rect(0, 0, PANEL_W, SCR_H, base);
    gfx_fill_rect(0, 0, PANEL_W, 22, pl_color(s_holder, 150));
    center_shadow_in(0, PANEL_W, 4, solo() ? "SURVIVAL" : PL_NAME[s_holder], 2, rgb(255, 255, 255));
    s_flat_fuse = true;
    draw_bomb(BOMB_CX, BOMB_CY, BOMB_R, s_fuse, bomb_mood(), s_running);
    s_flat_fuse = false;
    if (solo()) {
        // the real time on the fuse, and the score (all three in the size-2 font)
        char buf[24];
        float left = s_bomb_left < 0 ? 0 : s_bomb_left;
        snprintf(buf, sizeof(buf), "%d.%d S", (int)left, (int)(left * 10) % 10);
        uint16_t c = left > 8 ? rgb(255, 255, 255) : left > 4 ? c_accent : rgb(255, 90, 80);
        center_shadow_in(0, PANEL_W, 121, buf, 2, c);
        snprintf(buf, sizeof(buf), "SCORE %d", s_score);
        center_shadow_in(0, PANEL_W, 138, buf, 2, c_accent);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best1);
        center_shadow_in(0, PANEL_W, 155, buf, 2, c_dim);
        return;
    }
    // the lives: one column for each player (P1 in the size-2 font, 3 dots under it)
    int cw = (PANEL_W - 8) / s_np;
    for (int p = 0; p < s_np; p++) {
        int x0 = 4 + p * cw;
        char tag[4];
        snprintf(tag, sizeof(tag), "P%d", p + 1);
        center_shadow_in(x0, cw, 128, tag, 2, pl_color(p, s_lives[p] > 0 ? 255 : 90));
        for (int l = 0; l < LIVES; l++) {
            bool on = l < s_lives[p];
            int lx = x0 + cw / 2 - 11 + l * 11;
            gfx_fill_circle(lx, 157, 5, on ? pl_color(p, 255) : rgb(30, 30, 30));
            if (on) {
                gfx_fill_circle(lx - 1, 156, 2, rgb(255, 255, 255));
            }
        }
    }
}
#endif

static void frame_color(uint16_t c)
{
#if BOARD_ROUND
    gfx_ring(gfx_w / 2, gfx_h / 2, gfx_w / 2, gfx_w / 2 - 4, c);  // (the round frame: a ring at the edge)
#else
    gfx_frame_rect(0, 0, SCR_W, SCR_H, 3, c);
#endif
}

// ---------------------------------------------------------------- states

static void start_game(int np)
{
    s_np = np;
    s_score = 0;
    for (int p = 0; p < MAX_PL; p++) {
        s_lives[p] = LIVES;
    }
    s_state = ST_CALIB;
    s_st = 0;
    s_floor_sum = 0;
    s_floor_n = 0;
    store_set("kab_games", store_get("kab_games", 0) + 1);
    // a short sound only: the room noise is measured next
    snd(SFX_CLICK);
}

static void kab_init(void)
{
    c_text = rgb(255, 255, 255);
    c_dim = rgb(170, 175, 210);
    c_shadow = rgb(0, 0, 0);
    c_accent = rgb(255, 220, 60);
    s_part = heap_caps_calloc(N_PART, sizeof(part_t), MALLOC_CAP_SPIRAM);
    s_best1 = store_get("kab_best1", 0);
}

// The settings panel (sysui.h): THE TITLE. In a game (the room test, the pass, a task, a blast, the card between the
// rounds) it is a hold of 1 s (PI_ACT2: the game is lost); on the end card it is one tap (PI_ACT). The player buttons
// stay on the title (each one starts a game).
enum {
    KI_TITLE_RUN,
    KI_TITLE
};
static const pitem_t KB_ITEMS[] = {
        {PI_ACT2, KI_TITLE_RUN, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT, KI_TITLE, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
};
static bool kab_item_shown(int id)
{
    if (id == KI_TITLE_RUN) {
        return s_state != ST_TITLE && s_state != ST_OVER;
    }
    return s_state == ST_OVER;
}
static void kab_item_set(int id, int v)
{
    (void)id;
    (void)v;
    s_state = ST_TITLE;
    s_st = 0;
    s_running = false;
    s_spark_t = 0;
    s_shake_px = 0;
    memset(&s_task, 0, sizeof s_task);
    audio_drone(0, 0, 0, W_NOISE);
    audio_tune_stop();
}
static const pitems_t KB_PANEL = {
        KB_ITEMS, sizeof KB_ITEMS / sizeof KB_ITEMS[0], kab_item_shown, NULL, kab_item_set, NULL, NULL};

static void kab_enter(int64_t now)
{
    s_last = now;
    s_now = now;
    s_state = ST_TITLE;
    s_st = 0;
    s_running = false;
    s_mic_ok = audio_mic_start();
    if (s_part) {
        memset(s_part, 0, N_PART * sizeof(part_t));
    }
    sysui_panel_items(&KB_PANEL);
}

static void kab_leave(void)
{
    audio_drone(0, 0, 0, W_NOISE);
    audio_mic_stop();
}

static void boom(void)
{
    s_running = false;
    s_loser = s_holder;
    if (solo()) {
        s_new_best = (uint32_t)s_score > s_best1;
        if (s_new_best) {
            s_best1 = (uint32_t)s_score;
            store_set("kab_best1", s_best1);
        }
    } else if (s_lives[s_loser] > 0) {
        s_lives[s_loser]--;
    }
    s_state = ST_BOOM;
    s_st = 0;
    s_shake_px = 10;
    audio_drone(0, 0, 0, W_NOISE);
    snd_blast();
    for (int i = 0; i < 50; i++) {
        float a = frand(0, TAU), v = frand(80, 420);
        uint16_t c = i % 3 == 0 ? rgb(255, 240, 120) : i % 3 == 1 ? rgb(255, 120, 30) : rgb(90, 90, 100);
        spawn(PANEL_W / 2, BOMB_CY, fcos(a) * v, fsin(a) * v - 80, frand(0.6f, 1.4f), c, 2 + irand(4));
    }
}

#if !BOARD_BAR_SCREEN
static int title_button(int x, int y);
#endif

static void kab_input(const input_event_t *ev)
{
    int x = ev->x, y = ev->y;
    switch (s_state) {
    case ST_TITLE:
#if BOARD_BAR_SCREEN
        if (ev->kind == IN_TAP && y >= 82 && y < 130) {
            if (x >= 250 && x < 390) {
                start_game(2);
            } else if (x >= 396 && x < 510) {
                start_game(3);
            } else if (x >= 516) {
                start_game(4);
            }
        } else if (ev->kind == IN_TAP && y >= 130 && x >= 250 && x < 390) {
            start_game(1);
        }
#else
        if (ev->kind == IN_TAP) {
            int b = title_button(x, y);
            if (b) {
                start_game(b);
            }
        }
#endif
        break;
    case ST_PASS:
        if (ev->kind == IN_TAP && s_st > 0.4f) {
            s_running = true;  // the first task starts the timer
            snd(SFX_CLICK);
            start_task(choose_task());
        }
        break;
    case ST_TASK:
        task_input(ev);
        break;
    case ST_ROUND:
        if (ev->kind == IN_TAP && s_st > 1.2f) {
            // the player who lost a life starts the next round (if still in the game)
            new_round(s_lives[s_loser] > 0 ? s_loser : next_alive(s_loser));
        }
        break;
    case ST_OVER:
        // (the card says TAP TO PLAY AGAIN: a new game with the same players; THE TITLE is in the panel)
        if (ev->kind == IN_TAP && s_st > 1.5f) {
            start_game(s_np);
        }
        break;
    default:
        break;
    }
}

static void kab_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    s_now = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }
    s_st += dt;
    s_time += dt;
    if (s_time > 3600) {
        s_time -= 3600;
    }
    s_lvl = s_mic_ok ? audio_mic_level() : 0;
    parts_update(dt);
    if (s_shake_px > 0) {
        s_shake_px -= dt * 14;
    }
    if (s_spark_t > 0) {
        s_spark_t -= dt;
        spawn(SPARK_X, SPARK_Y, frand(-120, 120), frand(-160, -30), frand(0.3f, 0.7f),
              irand(2) ? rgb(255, 230, 90) : rgb(255, 120, 40), 2);
    }

    // the hidden timer runs in the pass, the task and the result
    if (s_running && (s_state == ST_PASS || s_state == ST_TASK || s_state == ST_RESULT)) {
        s_bomb_left -= dt;
        fuse_update(dt);
        if (s_bomb_left <= 0) {
            boom();
            return;
        }
    }
    bomb_sounds(dt);

    switch (s_state) {
    case ST_CALIB:
        // measure the room noise: 1 s after the start sound
        if (!s_mic_ok || (!audio_mic_on() && s_st > 2.5f)) {
            s_mic_ok = false;
            new_round(0);
            start_tune();
        } else if (audio_mic_on() && now >= s_deaf_until) {
            s_floor_sum += s_lvl;
            s_floor_n++;
            if (s_st > 1.3f && s_floor_n > 10) {
                s_th = 3.0f * s_floor_sum / (float)s_floor_n;
                if (s_th < 0.02f) {
                    s_th = 0.02f;
                }
                if (s_th > 0.35f) {
                    s_th = 0.35f;
                }
                new_round(0);
                start_tune();
            }
        }
        break;
    case ST_TASK:
        task_update(dt);
        swipe_update(dt);
        if (s_task.result) {
            if (s_task.result > 0 && solo()) {
                snd(irand(2) ? SFX_COIN : SFX_STAR);
                burst(SX + SW / 2, SY + SH / 2, 16, 200, pl_color(s_holder, 255), rgb(255, 255, 255));
                s_change = solo_add();
                s_score++;
                s_bomb_left += s_change;
                if (s_bomb_left > SOLO_CAP) {
                    s_bomb_left = SOLO_CAP;
                }
            } else if (solo()) {
                snd(SFX_BUMP);
                tone(400, 150, 250, W_SQUARE, 20);
                s_change = -SOLO_FAIL;
                s_bomb_left -= SOLO_FAIL;
                s_spark_t = 0.4f;
                if (s_bomb_left <= 0) {
                    s_bomb_left = 0.05f;
                }
            } else if (s_task.result > 0) {
                snd(irand(2) ? SFX_COIN : SFX_STAR);
                burst(SX + SW / 2, SY + SH / 2, 16, 200, pl_color(s_holder, 255), rgb(255, 255, 255));
            } else {
                snd(SFX_BUMP);
                tone(400, 150, 250, W_SQUARE, 20);
                // the fuse jumps: the hidden timer loses some seconds
                float jump = frand(FAIL_JUMP_MIN, FAIL_JUMP_MAX);
                s_bomb_left -= jump;
                s_fuse -= jump / s_bomb_total;
                if (s_fuse < 0.04f) {
                    s_fuse = 0.04f;
                }
                s_spark_t = 0.4f;
                if (s_bomb_left <= 0) {
                    s_bomb_left = 0.05f;
                }
            }
            s_state = ST_RESULT;
            s_st = 0;
        }
        break;
    case ST_RESULT:
        if (s_st >= (s_task.result > 0 ? RESULT_OK_S : RESULT_BAD_S)) {
            if (solo()) {
                // 1 PLAYER: no pass, the next task follows at once
                start_task(choose_task());
                tone(500, 900, 90, W_TRI, 40);
                break;
            }
            s_holder = next_alive(s_holder);
            s_state = ST_PASS;
            s_st = 0;
            tone(500, 900, 90, W_TRI, 40);
        }
        break;
    case ST_BOOM:
        if (s_st > 2.6f) {
            if (solo()) {
                s_state = ST_OVER;
                s_st = 0;
                if (s_new_best) {
                    snd(SFX_WIN);
                }
            } else if (alive_count() <= 1) {
                s_state = ST_OVER;
                s_st = 0;
                snd(SFX_WIN);
            } else {
                s_state = ST_ROUND;
                s_st = 0;
            }
        }
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- render

#if BOARD_BAR_SCREEN
static void render_title(int64_t now)
{
    for (int y = 0; y < SCR_H; y += 4) {
        gfx_fill_rect(0, y, SCR_W, 4, rgb((uint8_t)(40 + y / 6), (uint8_t)(12 + y / 10), (uint8_t)(50 + y / 5)));
    }
    // rays behind the bomb
    for (int i = 0; i < 12; i++) {
        float a = s_time * 0.4f + i * (TAU / 12);
        for (int k = 50; k < 140; k += 10) {
            gfx_fill_circle(110 + (int)(fcos(a) * k), 86 + (int)(fsin(a) * k), 2 + k / 40, rgb(90, 40, 90));
        }
    }
    draw_bomb(110, 94, 56, 0.6f + 0.3f * fsin(s_time), 0.2f + 0.2f * fsin(s_time * 0.7f), true);
    parts_draw(0, 0);
    int bounce = (int)(fabsf(fsin(s_time * 3)) * 6);
    center_shadow_in(230, 410, 8 - bounce / 2, "KABOOM!", 5, c_accent);
    // (the text of the title in the size-2 font, not size 1)
    center_shadow_in(230, 410, 47, "DO THE TASK, THEN PASS THE BOARD.", 2, c_text);
    center_shadow_in(230, 410, 65, "THE BOMB HAS A HIDDEN TIMER!", 2, rgb(255, 150, 120));
    static const char *const LBL[3] = {"2 PLAYERS", "3", "4"};
    static const int BX[3] = {250, 396, 516}, BW[3] = {140, 114, 118};
    for (int i = 0; i < 3; i++) {
        gfx_fill_rect(BX[i], 84, BW[i], 44, pl_color(i == 0 ? 0 : i + 1, 150));
        gfx_frame_rect(BX[i], 84, BW[i], 44, 2, rgb(255, 255, 255));
        center_shadow_in(BX[i], BW[i], 99, LBL[i], i == 0 ? 2 : 3, c_text);
    }
    center_shadow_in(396, 238, 134, "PLAYERS", 2, c_dim);
    // 1 PLAYER: SURVIVAL (round 3: 38 px high, the zone 42 px)
    gfx_fill_rect(250, 132, 140, 38, rgb(150, 80, 20));
    gfx_frame_rect(250, 132, 140, 38, 2, rgb(255, 220, 120));
    center_shadow_in(250, 140, 134, "1 PLAYER", 2, c_text);
    center_shadow_in(250, 140, 151, "SURVIVAL", 2, c_accent);
    if (s_best1) {
        char b[24];
        snprintf(b, sizeof(b), "BEST %lu", (unsigned long)s_best1);
        text_shadow(150, 155, b, 2, c_accent);
    }
    // (only when it changes the game: a board with no mic gets no voice tasks)
    if (!s_mic_ok) {
        center_shadow_in(396, 238, 154, "NO MIC: NO VOICE", 2, c_dim);
    }
    (void)now;
}

static void render_pass(void)
{
    uint16_t c = pl_color(s_holder, 255);
    draw_panel();
    gfx_fill_rect(SX, 0, SW, SCR_H, pl_color(s_holder, 40));
    // arrows that move to the right
    for (int i = 0; i < 6; i++) {
        int x = SX + ((int)(s_time * 120) + i * 90) % SW;
        gfx_spike(x, 70, 20, 30, pl_color(s_holder, 90));
    }
    char buf[32];
    if (solo()) {
        center_shadow_in(SX, SW, 26, "SURVIVAL", 2, c_text);
        center_shadow_in(SX, SW, 50, "READY?", 5, c);
        center_shadow_in(SX, SW, 140, "EACH TASK ADDS TIME. A FAIL TAKES TIME.", 2, rgb(255, 150, 120));
        if (s_st > 0.4f && ((int)(s_time * 3) & 1) == 0) {
            center_shadow_in(SX, SW, 112, "TAP TO START", 2, c_accent);
        }
        parts_draw(0, 0);
        frame_color(c);
        return;
    }
    snprintf(buf, sizeof(buf), "%s", PL_NAME[s_holder]);
    center_shadow_in(SX, SW, 26, s_running ? "PASS THE BOMB TO" : "FIRST BOMB FOR", 2, c_text);
    center_shadow_in(SX, SW, 50, buf, 5, c);
    if (s_st > 0.4f && ((int)(s_time * 3) & 1) == 0) {
        center_shadow_in(SX, SW, 112, "TAP TO START YOUR TASK", 2, c_accent);
    }
    if (s_running) {
        center_shadow_in(SX, SW, 140, "HURRY: IT STILL TICKS!", 2, rgb(255, 150, 120));
    }
    parts_draw(0, 0);
    frame_color(c);
}

static void render_task(void)
{
    const task_t *t = &s_task;
    uint16_t c = pl_color(s_holder, 255);
    draw_panel();
    gfx_fill_rect(SX, 0, SW, SY, rgb(18, 18, 30));
    draw_task();
    text_shadow(SX + 8, 5, TASK_TEXT[t->kind], 2, c_accent);
    // time bar
    float left = 1.0f - t->t / t->limit;
    if (left < 0) {
        left = 0;
    }
    gfx_fill_rect(SX, BAR_Y, SW, SCR_H - BAR_Y, rgb(20, 20, 30));
    gfx_fill_rect(SX, BAR_Y, (int)(SW * left), SCR_H - BAR_Y, left < 0.3f ? rgb(255, 80, 60) : c);
    parts_draw(0, 0);
    if (solo() && s_state == ST_TASK && t->t < 0.45f && s_score > 0) {
        center_shadow_in(SX, SW, 70, "NEXT!", 4, c_accent);
    }
    frame_color(c);
}

static void render_result(void)
{
    render_task();
    const task_t *t = &s_task;
    if (solo()) {
        char buf[24];
        if (t->result > 0) {
            int sc = s_st < 0.15f ? 3 : 5;
            center_shadow_in(SX, SW, 46, "NICE!", sc, rgb(120, 255, 140));
            snprintf(buf, sizeof(buf), "+%d.%d S", (int)s_change, (int)(s_change * 10) % 10);
            center_shadow_in(SX, SW, 100, buf, 3, c_accent);
        } else {
            gfx_darken_rect(SX, SY, SW, SH, 1);
            center_shadow_in(SX, SW, 44, t->why ? t->why : "FAIL!", 3, rgb(255, 90, 80));
            snprintf(buf, sizeof(buf), "-%d S", (int)SOLO_FAIL);
            center_shadow_in(SX, SW, 90, buf, 3, c_accent);
        }
        return;
    }
    if (t->result > 0) {
        int sc = s_st < 0.15f ? 3 : 5;
        center_shadow_in(SX, SW, 60, "NICE! PASS IT!", sc, rgb(120, 255, 140));
    } else {
        gfx_darken_rect(SX, SY, SW, SH, 1);
        center_shadow_in(SX, SW, 44, t->why ? t->why : "FAIL!", 3, rgb(255, 90, 80));
        center_shadow_in(SX, SW, 90, "THE FUSE JUMPS!", 2, c_accent);
    }
}

static void render_boom(void)
{
    int ox = s_shake_px > 0 ? irand((int)s_shake_px * 2 + 1) - (int)s_shake_px : 0;
    int oy = s_shake_px > 0 ? irand((int)s_shake_px + 1) - (int)s_shake_px / 2 : 0;
    if (s_st < 0.12f) {
        gfx_fill(rgb(255, 255, 255));
        return;
    }
    gfx_fill(rgb(40, 10, 10));
    // a fire ball that grows and fades
    float k = s_st < 1.0f ? s_st : 1.0f;
    int r = (int)(K(40) + k * K(260));
    gfx_fill_circle(PANEL_W / 2 + ox, 86 + oy, r, rgb((uint8_t)(200 - k * 120), (uint8_t)(60 - k * 40), 10));
    gfx_fill_circle(PANEL_W / 2 + ox, 86 + oy, r * 2 / 3, rgb(255, (uint8_t)(140 - k * 80), 20));
    gfx_fill_circle(PANEL_W / 2 + ox, 86 + oy, r / 3, rgb(255, 230, (uint8_t)(120 - k * 100)));
    parts_draw(ox, oy);
    int sc = s_st < 0.3f ? 4 : 7;
    center_shadow_in(ox, SCR_W, 22 + oy, "KABOOM!", sc, rgb(255, 240, 80));
    if (s_st > 0.6f && solo()) {
        char buf[40];
        snprintf(buf, sizeof(buf), "SCORE %d", s_score);
        center_shadow_in(0, SCR_W, 110, buf, 3, rgb(255, 255, 255));
    } else if (s_st > 0.6f) {
        char buf[40];
        snprintf(buf, sizeof(buf), "%s LOSES A LIFE", PL_NAME[s_loser]);
        center_shadow_in(0, SCR_W, 110, buf, 2, pl_color(s_loser, 255));
    }
}

static void render_round(void)
{
    gfx_fill(rgb(20, 16, 34));
    center_shadow_in(0, SCR_W, 10, "LIVES", 2, c_dim);
    int cw = SCR_W / s_np;
    for (int p = 0; p < s_np; p++) {
        int x0 = p * cw;
        center_shadow_in(x0, cw, 38, PL_NAME[p], 2, pl_color(p, s_lives[p] ? 255 : 90));
        for (int l = 0; l < LIVES; l++) {
            int bx = x0 + cw / 2 - 30 + l * 30, by = 86;
            if (l < s_lives[p]) {
                draw_bomb(bx, by, 11, 0.4f, 0.1f, false);
            } else {
                gfx_ring(bx, by, 11, 9, rgb(80, 60, 60));
            }
        }
        if (!s_lives[p]) {
            center_shadow_in(x0, cw, 108, "OUT", 2, rgb(255, 90, 80));
        }
        if (p == s_loser && s_lives[p]) {
            center_shadow_in(x0, cw, 108, "-1", 2, rgb(255, 150, 120));
        }
    }
    if (s_st > 1.2f && ((int)(s_time * 3) & 1) == 0) {
        center_shadow_in(0, SCR_W, 142, "TAP FOR THE NEXT ROUND", 2, c_accent);
    }
}

static void render_over(void)
{
    if (solo()) {
        gfx_fill(rgb(40, 16, 30));
        if (s_new_best && irand(4) == 0) {
            burst(frand(40, 600), frand(20, 90), 14, 160, pl_color(irand(4), 255), rgb(255, 255, 255));
        }
        parts_draw(0, 0);
        char buf[32];
        center_shadow_in(0, SCR_W, 12, "TIME IS UP!", 3, c_accent);
        snprintf(buf, sizeof(buf), "%d", s_score);
        center_shadow_in(0, SCR_W, 44, buf, 6, rgb(255, 255, 255));
        center_shadow_in(0, SCR_W, 92, s_score == 1 ? "TASK DONE" : "TASKS DONE", 2, c_dim);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best1);
        center_shadow_in(0, SCR_W, 116, buf, 2, c_accent);
        if (s_new_best && ((int)(s_time * 3) & 1)) {
            center_shadow_in(0, SCR_W, 136, "NEW BEST!", 2, rgb(120, 255, 140));
        }
        if (s_st > 1.5f) {
            center_shadow_in(0, SCR_W, 155, "TAP TO PLAY AGAIN", 2, c_dim);
        }
        return;
    }
    int w = 0;
    for (int p = 0; p < s_np; p++) {
        if (s_lives[p] > 0) {
            w = p;
        }
    }
    gfx_fill(pl_color(w, 50));
    // fireworks
    if (irand(4) == 0) {
        burst(frand(40, 600), frand(20, 90), 14, 160, pl_color(irand(4), 255), rgb(255, 255, 255));
    }
    parts_draw(0, 0);
    center_shadow_in(0, SCR_W, 30, PL_NAME[w], 5, pl_color(w, 255));
    center_shadow_in(0, SCR_W, 80, "WINS! THE BOMB NEVER GOT YOU.", 2, c_text);
    if (s_st > 1.5f) {
        center_shadow_in(0, SCR_W, 140, "TAP TO PLAY AGAIN", 2, c_dim);
    }
}

static void render_calib(void)
{
    gfx_fill(rgb(16, 20, 40));
    draw_bomb(90, 90, 44, 1.0f, 0.1f, false);
    center_shadow_in(170, 470, 40, "QUIET PLEASE...", 3, c_text);
    center_shadow_in(170, 470, 78, "THE BOMB LISTENS TO THE ROOM", 2, c_dim);
    int w = (int)(s_st / 1.3f * 300);
    gfx_fill_rect(255, 110, w > 300 ? 300 : w, 8, c_accent);
    gfx_frame_rect(253, 108, 304, 12, 1, c_dim);
}
#elif BOARD_ROUND
// ---- the round frame (APP_ROUND_HI): the screens in the circle (KU(n) = n px at 466)

// a y of the CoreS3 scene (from its top at 36) in the round scene
#define RY(v) (SY + K((v) - 36))

static bool has_imu(void)
{
    return (app_board_caps() & APP_NEEDS_IMU) != 0;
}

// the title buttons: 2 PLAYERS, 3, 4 in one row; 1 PLAYER under them (in the middle)
static void title_box(int b, int *x, int *y, int *w, int *h)
{
    static const int16_t X[4] = {-180, -12, 88, -90}, W[4] = {160, 92, 92, 180};
    *x = gfx_w / 2 + KU(X[b]);
    *w = KU(W[b]);
    *y = b < 3 ? KU(232) : KU(316);
    *h = KU(54);
}

static void render_title(int64_t now)
{
    (void)now;
    for (int y = 0; y < SCR_H; y += 4) {
        gfx_fill_rect(0, y, SCR_W, 4, rgb((uint8_t)(40 + y / 10), (uint8_t)(12 + y / 18), (uint8_t)(50 + y / 9)));
    }
    const int cx = gfx_w / 2, by = KU(122);
    for (int i = 0; i < 12; i++) {
        float a = s_time * 0.4f + i * (TAU / 12);
        for (int k = K(40); k < K(100); k += K(10)) {
            gfx_fill_circle(cx + (int)(fcos(a) * k), by - K(6) + (int)(fsin(a) * k), K(2) + k / 40, rgb(90, 40, 90));
        }
    }
    draw_bomb(cx, by, K(26), 0.6f + 0.3f * fsin(s_time), 0.2f + 0.2f * fsin(s_time * 0.7f), true);
    parts_draw(0, 0);
    int bounce = (int)(fabsf(fsin(s_time * 3)) * K(5));
    center_shadow_in(0, SCR_W, KU(24) - bounce / 2, "KABOOM!", 4, c_accent);
    center_shadow_in(0, SCR_W, KU(176), "DO THE TASK, THEN PASS THE BOARD.", 1, c_text);
    center_shadow_in(0, SCR_W, KU(200), "THE BOMB HAS A HIDDEN TIMER!", 1, rgb(255, 150, 120));
    static const char *const LBL[3] = {"2 PLAYERS", "3", "4"};
    int x, y, w, h;
    for (int i = 0; i < 3; i++) {
        title_box(i, &x, &y, &w, &h);
        gfx_fill_rect(x, y, w, h, pl_color(i == 0 ? 0 : i + 1, 150));
        gfx_frame_rect(x, y, w, h, 2, rgb(255, 255, 255));
        center_shadow_in(x, w, y + h / 2 - (i == 0 ? 7 : 10), LBL[i], i == 0 ? 2 : 3, c_text);
    }
    center_shadow_in(gfx_w / 2 - KU(12), KU(192), KU(290), "PLAYERS", 1, c_dim);
    // 1 PLAYER: SURVIVAL
    title_box(3, &x, &y, &w, &h);
    gfx_fill_rect(x, y, w, h, rgb(150, 80, 20));
    gfx_frame_rect(x, y, w, h, 2, rgb(255, 220, 120));
    center_shadow_in(x, w, y + KU(4), "1 PLAYER", 1, c_text);
    center_shadow_in(x, w, y + KU(26), "SURVIVAL", 2, c_accent);
    char b[48];
    const char *uses = s_mic_ok ? (has_imu() ? "MIC, TILT, SHAKE, TOUCH" : "MIC AND TOUCH TASKS")
                                : (has_imu() ? "NO MIC: NO VOICE TASKS" : "TOUCH TASKS ONLY");
    if (s_best1) {
        snprintf(b, sizeof(b), "BEST %lu", (unsigned long)s_best1);
        center_shadow_in(0, SCR_W, KU(380), b, 1, c_accent);
    }
    center_shadow_in(0, SCR_W, KU(404), uses, 1, c_dim);
}

// the 2 .. 4 PLAYERS button under a tap, or 0; the 1 PLAYER button gives 1
static int title_button(int x, int y)
{
    for (int b = 0; b < 4; b++) {
        int bx, by, bw, bh;
        title_box(b, &bx, &by, &bw, &bh);
        if (x >= bx - 3 && x < bx + bw + 3 && y >= by - 4 && y < by + bh + 4) {
            return b < 3 ? b + 2 : 1;
        }
    }
    return 0;
}

// the bottom cap: the bomb in the middle, the name (or the time) at its left, the lives (or the score) at its right
static void draw_panel(void)
{
    const int cx = gfx_w / 2, top = BAR_Y + BAR_H;
    gfx_fill_rect(0, top, SCR_W, SCR_H - top, pl_color(s_holder, 60));
    draw_bomb(BOMB_CX, BOMB_CY, BOMB_R, s_fuse, bomb_mood(), s_running);
    char buf[24];
    if (solo()) {
        // the real time on the fuse, and the score
        float left = s_bomb_left < 0 ? 0 : s_bomb_left;
        snprintf(buf, sizeof(buf), "%d.%d S", (int)left, (int)(left * 10) % 10);
        uint16_t c = left > 8 ? rgb(255, 255, 255) : left > 4 ? c_accent : rgb(255, 90, 80);
        center_shadow_in(cx - KU(150), KU(110), KU(386), buf, 2, c);
        snprintf(buf, sizeof(buf), "SCORE %d", s_score);
        center_shadow_in(cx + KU(40), KU(110), KU(384), buf, 1, c_accent);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best1);
        center_shadow_in(cx + KU(40), KU(100), KU(406), buf, 1, c_dim);
        return;
    }
    center_shadow_in(cx - KU(150), KU(110), KU(386), PL_NAME[s_holder], 2, pl_color(s_holder, 255));
    // the lives: one row for each player (its name, 3 dots)
    for (int p = 0; p < s_np; p++) {
        int yy = KU(378) + p * KU(18), x = cx + KU(44);
        snprintf(buf, sizeof(buf), "P%d", p + 1);
        ui_text_c(&KF_LABEL, x + ui_text_w(&KF_LABEL, buf) / 2, yy + KU(13), buf,
                  pl_color(p, s_lives[p] > 0 ? 255 : 90));
        for (int l = 0; l < LIVES; l++) {
            bool on = l < s_lives[p];
            int lx = x + KU(36) + l * KU(16);
            gfx_fill_circle(lx, yy + KU(8), KU(6), on ? pl_color(p, 255) : rgb(30, 30, 30));
            if (on) {
                gfx_fill_circle(lx - 1, yy + KU(7), KU(2), rgb(255, 255, 255));
            }
        }
    }
}

static void render_pass(void)
{
    uint16_t c = pl_color(s_holder, 255);
    gfx_fill(pl_color(s_holder, 40));
    // arrows that move to the right
    for (int i = 0; i < 3; i++) {
        int x = ((int)(s_time * K(120)) + i * K(110)) % SCR_W;
        gfx_spike(x, KU(216), K(20), K(30), pl_color(s_holder, 90));
    }
    draw_panel();
    char buf[32];
    if (solo()) {
        center_shadow_in(0, SCR_W, KU(70), "SURVIVAL", 2, c_text);
        center_shadow_in(0, SCR_W, KU(110), "READY?", 5, c);
        center_shadow_in(0, SCR_W, KU(282), "EACH TASK ADDS TIME.", 1, rgb(255, 150, 120));
        center_shadow_in(0, SCR_W, KU(306), "A FAIL TAKES TIME.", 1, rgb(255, 150, 120));
        if (s_st > 0.4f && ((int)(s_time * 3) & 1) == 0) {
            center_shadow_in(0, SCR_W, KU(236), "TAP TO START", 2, c_accent);
        }
        parts_draw(0, 0);
        frame_color(c);
        return;
    }
    snprintf(buf, sizeof(buf), "%s", PL_NAME[s_holder]);
    center_shadow_in(0, SCR_W, KU(70), s_running ? "PASS THE BOMB TO" : "FIRST BOMB FOR", 2, c_text);
    center_shadow_in(0, SCR_W, KU(110), buf, 4, c);
    if (s_st > 0.4f && ((int)(s_time * 3) & 1) == 0) {
        center_shadow_in(0, SCR_W, KU(236), "TAP TO START YOUR TASK", 2, c_accent);
    }
    if (s_running) {
        center_shadow_in(0, SCR_W, KU(300), "HURRY: IT STILL TICKS!", 1, rgb(255, 150, 120));
    }
    parts_draw(0, 0);
    frame_color(c);
}

// the task text in up to two lines of 22 letters in the top cap (a break at a space)
static void task_text(const char *s)
{
    char line[2][28];
    int n = (int)strlen(s), cut = n;
    if (n > 22) {
        cut = 22;
        while (cut > 0 && s[cut] != ' ') {
            cut--;
        }
        if (cut == 0) {
            cut = 22;
        }
    }
    snprintf(line[0], sizeof(line[0]), "%.*s", cut, s);
    snprintf(line[1], sizeof(line[1]), "%.22s", cut < n ? s + cut + (s[cut] == ' ') : "");
    bool two = line[1][0] != 0;
    center_shadow_in(0, SCR_W, two ? KU(32) : KU(46), line[0], 1, c_accent);
    if (two) {
        center_shadow_in(0, SCR_W, KU(56), line[1], 1, c_accent);
    }
}

static void render_task(void)
{
    const task_t *t = &s_task;
    uint16_t c = pl_color(s_holder, 255);
    gfx_fill_rect(0, 0, SCR_W, SY, rgb(18, 18, 30));
    gfx_fill_rect(0, SY, SX, SH, rgb(18, 18, 30));
    gfx_fill_rect(SX + SW, SY, SCR_W - SX - SW, SH, rgb(18, 18, 30));
    gfx_fill_rect(0, SY + SH, SCR_W, BAR_Y + BAR_H - SY - SH, rgb(18, 18, 30));  // (the row of the time bar)
    draw_task();
    draw_panel();
    task_text(TASK_TEXT[t->kind]);
    // time bar under the scene
    float left = 1.0f - t->t / t->limit;
    if (left < 0) {
        left = 0;
    }
    gfx_fill_rect(SX, BAR_Y, SW, BAR_H, rgb(20, 20, 30));
    gfx_fill_rect(SX, BAR_Y, (int)(SW * left), BAR_H, left < 0.3f ? rgb(255, 80, 60) : c);
    parts_draw(0, 0);
    if (solo() && s_state == ST_TASK && t->t < 0.45f && s_score > 0) {
        center_shadow_in(SX, SW, SY + SH / 2 - 14, "NEXT!", 4, c_accent);
    }
    frame_color(c);
}

static void render_result(void)
{
    render_task();
    const task_t *t = &s_task;
    gfx_darken_rect(SX, SY, SW, SH, 1);
    if (solo()) {
        char buf[24];
        if (t->result > 0) {
            center_shadow_in(SX, SW, RY(76), "NICE!", s_st < 0.15f ? 3 : 5, rgb(120, 255, 140));
            snprintf(buf, sizeof(buf), "+%d.%d S", (int)s_change, (int)(s_change * 10) % 10);
            center_shadow_in(SX, SW, RY(136), buf, 3, c_accent);
        } else {
            center_shadow_in(SX, SW, RY(86), t->why ? t->why : "FAIL!", 2, rgb(255, 90, 80));
            snprintf(buf, sizeof(buf), "-%d S", (int)SOLO_FAIL);
            center_shadow_in(SX, SW, RY(124), buf, 3, c_accent);
        }
        return;
    }
    if (t->result > 0) {
        center_shadow_in(SX, SW, RY(72), "NICE!", s_st < 0.15f ? 3 : 5, rgb(120, 255, 140));
        center_shadow_in(SX, SW, RY(130), "PASS IT!", 3, rgb(120, 255, 140));
    } else {
        center_shadow_in(SX, SW, RY(86), t->why ? t->why : "FAIL!", 2, rgb(255, 90, 80));
        center_shadow_in(SX, SW, RY(124), "THE FUSE JUMPS!", 2, c_accent);
    }
}

static void render_boom(void)
{
    int ox = s_shake_px > 0 ? irand((int)s_shake_px * 2 + 1) - (int)s_shake_px : 0;
    int oy = s_shake_px > 0 ? irand((int)s_shake_px + 1) - (int)s_shake_px / 2 : 0;
    if (s_st < 0.12f) {
        gfx_fill(rgb(255, 255, 255));
        return;
    }
    gfx_fill(rgb(40, 10, 10));
    // a fire ball that grows and fades
    float k = s_st < 1.0f ? s_st : 1.0f;
    int r = (int)(K(40) + k * K(180));
    gfx_fill_circle(gfx_w / 2 + ox, BOOM_Y + oy, r, rgb((uint8_t)(200 - k * 120), (uint8_t)(60 - k * 40), 10));
    gfx_fill_circle(gfx_w / 2 + ox, BOOM_Y + oy, r * 2 / 3, rgb(255, (uint8_t)(140 - k * 80), 20));
    gfx_fill_circle(gfx_w / 2 + ox, BOOM_Y + oy, r / 3, rgb(255, 230, (uint8_t)(120 - k * 100)));
    parts_draw(ox, oy);
    center_shadow_in(ox, SCR_W, KU(196) + oy, "KABOOM!", s_st < 0.3f ? 4 : 7, rgb(255, 240, 80));
    char buf[40];
    if (s_st > 0.6f && solo()) {
        snprintf(buf, sizeof(buf), "SCORE %d", s_score);
        center_shadow_in(0, SCR_W, KU(300), buf, 3, rgb(255, 255, 255));
    } else if (s_st > 0.6f) {
        snprintf(buf, sizeof(buf), "%s LOSES A LIFE", PL_NAME[s_loser]);
        center_shadow_in(0, SCR_W, KU(300), buf, 2, pl_color(s_loser, 255));
    }
}

static void render_round(void)
{
    gfx_fill(rgb(20, 16, 34));
    center_shadow_in(0, SCR_W, KU(70), "LIVES", 2, c_dim);
    int x0 = gfx_w / 2 - KU(196), cw = KU(392) / s_np;
    int gap = s_np <= 2 ? K(30) : K(20), br = s_np <= 2 ? K(11) : K(8);
    for (int p = 0; p < s_np; p++) {
        int xx = x0 + p * cw;
        center_shadow_in(xx, cw, KU(150), PL_NAME[p], s_np <= 2 ? 2 : 1, pl_color(p, s_lives[p] ? 255 : 90));
        for (int l = 0; l < LIVES; l++) {
            int bx = xx + cw / 2 - gap + l * gap, by = KU(226);
            if (l < s_lives[p]) {
                draw_bomb(bx, by, br, 0.4f, 0.1f, false);
            } else {
                gfx_ring(bx, by, br, br - 2, rgb(80, 60, 60));
            }
        }
        if (!s_lives[p]) {
            center_shadow_in(xx, cw, KU(276), "OUT", 2, rgb(255, 90, 80));
        }
        if (p == s_loser && s_lives[p]) {
            center_shadow_in(xx, cw, KU(276), "-1", 2, rgb(255, 150, 120));
        }
    }
    if (s_st > 1.2f && ((int)(s_time * 3) & 1) == 0) {
        center_shadow_in(0, SCR_W, KU(340), "TAP FOR THE NEXT ROUND", 2, c_accent);
    }
}

static void render_over(void)
{
    if (solo()) {
        gfx_fill(rgb(40, 16, 30));
        if (s_new_best && irand(4) == 0) {
            burst(frand(KU(80), SCR_W - KU(80)), frand(KU(80), KU(240)), 14, K(160), pl_color(irand(4), 255),
                  rgb(255, 255, 255));
        }
        parts_draw(0, 0);
        char buf[32];
        center_shadow_in(0, SCR_W, KU(66), "TIME IS UP!", 3, c_accent);
        snprintf(buf, sizeof(buf), "%d", s_score);
        center_shadow_in(0, SCR_W, KU(116), buf, 6, rgb(255, 255, 255));
        center_shadow_in(0, SCR_W, KU(190), s_score == 1 ? "TASK DONE" : "TASKS DONE", 2, c_dim);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best1);
        center_shadow_in(0, SCR_W, KU(226), buf, 2, c_accent);
        if (s_new_best && ((int)(s_time * 3) & 1)) {
            center_shadow_in(0, SCR_W, KU(264), "NEW BEST!", 2, rgb(120, 255, 140));
        }
        if (s_st > 1.5f) {
            center_shadow_in(0, SCR_W, KU(334), "TAP TO PLAY AGAIN", 2, c_dim);
        }
        return;
    }
    int w = 0;
    for (int p = 0; p < s_np; p++) {
        if (s_lives[p] > 0) {
            w = p;
        }
    }
    gfx_fill(pl_color(w, 50));
    // fireworks
    if (irand(4) == 0) {
        burst(frand(KU(80), SCR_W - KU(80)), frand(KU(80), KU(240)), 14, K(160), pl_color(irand(4), 255),
              rgb(255, 255, 255));
    }
    parts_draw(0, 0);
    center_shadow_in(0, SCR_W, KU(110), PL_NAME[w], 5, pl_color(w, 255));
    center_shadow_in(0, SCR_W, KU(176), "WINS!", 3, c_text);
    center_shadow_in(0, SCR_W, KU(226), "THE BOMB NEVER GOT YOU.", 2, c_text);
    if (s_st > 1.5f) {
        center_shadow_in(0, SCR_W, KU(334), "TAP TO PLAY AGAIN", 2, c_dim);
    }
}

static void render_calib(void)
{
    gfx_fill(rgb(16, 20, 40));
    draw_bomb(gfx_w / 2, KU(320), K(34), 1.0f, 0.1f, false);
    center_shadow_in(0, SCR_W, KU(110), "QUIET PLEASE...", 2, c_text);
    center_shadow_in(0, SCR_W, KU(152), "THE BOMB LISTENS TO THE ROOM", 1, c_dim);
    int bw = KU(260), bx = gfx_w / 2 - bw / 2;
    int w = (int)(s_st / 1.3f * bw);
    gfx_fill_rect(bx, KU(196), w > bw ? bw : w, K(8), c_accent);
    gfx_frame_rect(bx - 2, KU(194), bw + 4, K(8) + 4, 1, c_dim);
}
#else
// ---- CoreS3 (320 x 240) screens

// The title buttons: 2, 3 and 4 PLAYERS in a row, 1 PLAYER under them
#define TB_Y K(112)
#define TB_H K(46)
#define T1_Y K(172)
#define T1_H K(44)
static const int TB_X[3] = {KX(8), KX(134), KX(228)}, TB_W[3] = {KX(120), KX(88), KX(84)};

static bool has_imu(void)
{
    return (app_board_caps() & APP_NEEDS_IMU) != 0;
}

static void render_title(int64_t now)
{
    for (int y = 0; y < SCR_H; y += 4) {
        gfx_fill_rect(0, y, SCR_W, 4, rgb((uint8_t)(40 + y / 8), (uint8_t)(12 + y / 14), (uint8_t)(50 + y / 7)));
    }
    // rays behind the bomb
    for (int i = 0; i < 12; i++) {
        float a = s_time * 0.4f + i * (TAU / 12);
        for (int k = K(40); k < K(110); k += K(10)) {
            gfx_fill_circle(KX(54) + (int)(fcos(a) * k), K(70) + (int)(fsin(a) * k), K(2) + k / 40, rgb(90, 40, 90));
        }
    }
    draw_bomb(KX(54), K(76), K(30), 0.6f + 0.3f * fsin(s_time), 0.2f + 0.2f * fsin(s_time * 0.7f), true);
    parts_draw(0, 0);
    int bounce = (int)(fabsf(fsin(s_time * 3)) * K(5));
    center_shadow_in(KX(120), KX(200), K(8) - bounce / 2, "KABOOM!", TS(4), c_accent);
    center_shadow_in(KX(120), KX(200), K(46), "DO THE TASK,", TS(1), c_text);
    center_shadow_in(KX(120), KX(200), K(58), "THEN PASS THE BOARD.", TS(1), c_text);
    center_shadow_in(KX(120), KX(200), K(76), "THE BOMB HAS A", TS(1), rgb(255, 150, 120));
    center_shadow_in(KX(120), KX(200), K(88), "HIDDEN TIMER!", TS(1), rgb(255, 150, 120));
    static const char *const LBL[3] = {"2 PLAYERS", "3", "4"};
    for (int i = 0; i < 3; i++) {
        gfx_fill_rect(TB_X[i], TB_Y, TB_W[i], TB_H, pl_color(i == 0 ? 0 : i + 1, 150));
        gfx_frame_rect(TB_X[i], TB_Y, TB_W[i], TB_H, 2, rgb(255, 255, 255));
        center_shadow_in(TB_X[i], TB_W[i], TB_Y + (i == 0 ? K(16) : K(12)), LBL[i], i == 0 ? TS(2) : TS(3), c_text);
    }
    center_shadow_in(TB_X[1], TB_X[2] + TB_W[2] - TB_X[1], TB_Y + TB_H + K(4), "PLAYERS", TS(1), c_dim);
    // 1 PLAYER: SURVIVAL
    gfx_fill_rect(TB_X[0], T1_Y, TB_W[0], T1_H, rgb(150, 80, 20));
    gfx_frame_rect(TB_X[0], T1_Y, TB_W[0], T1_H, 2, rgb(255, 220, 120));
    center_shadow_in(TB_X[0], TB_W[0], T1_Y + K(9), "1 PLAYER", TS(1), c_text);
    center_shadow_in(TB_X[0], TB_W[0], T1_Y + K(25), "SURVIVAL", TS(2), c_accent);
    if (s_best1) {
        char b[24];
        snprintf(b, sizeof(b), "BEST %lu", (unsigned long)s_best1);
        gfx_text(TB_X[1], T1_Y + K(6), b, TS(1), c_accent);
    }
    const char *uses = s_mic_ok ? (has_imu() ? "MIC, TILT, SHAKE, TOUCH" : "MIC AND TOUCH TASKS")
                                : (has_imu() ? "NO MIC: NO VOICE TASKS" : "TOUCH TASKS ONLY");
    gfx_text(TB_X[1], T1_Y + K(24), uses, TS(1), c_dim);
    (void)now;
}

// the 2 .. 4 PLAYERS button under a tap, or 0; the 1 PLAYER button gives 1
static int title_button(int x, int y)
{
    if (y >= TB_Y && y < TB_Y + TB_H) {
        for (int i = 0; i < 3; i++) {
            if (x >= TB_X[i] - 3 && x < TB_X[i] + TB_W[i] + 3) {
                return i + 2;
            }
        }
    }
    if (y >= T1_Y - K(4) && y < T1_Y + T1_H + K(8) && x >= TB_X[0] - 3 && x < TB_X[0] + TB_W[0] + 3) {
        return 1;
    }
    return 0;
}

static void draw_panel(void)
{
    uint16_t base = pl_color(s_holder, 60);
    gfx_fill_rect(0, 0, PANEL_W, SCR_H, base);
    gfx_fill_rect(0, 0, PANEL_W, K(22), pl_color(s_holder, 150));
    center_shadow_in(0, PANEL_W, K(8) - (TS(1) - 1) * 2, solo() ? "SURVIVAL" : PL_NAME[s_holder], TS(1),
                     rgb(255, 255, 255));
    draw_bomb(BOMB_CX, BOMB_CY, BOMB_R, s_fuse, bomb_mood(), s_running);
    if (solo()) {
        // the real time on the fuse, and the score
        char buf[24];
        float left = s_bomb_left < 0 ? 0 : s_bomb_left;
        snprintf(buf, sizeof(buf), "%d.%d S", (int)left, (int)(left * 10) % 10);
        uint16_t c = left > 8 ? rgb(255, 255, 255) : left > 4 ? c_accent : rgb(255, 90, 80);
        center_shadow_in(0, PANEL_W, K(156), buf, TS(2), c);
        snprintf(buf, sizeof(buf), "SCORE %d", s_score);
        center_shadow_in(0, PANEL_W, K(184), buf, TS(1), c_accent);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best1);
        center_shadow_in(0, PANEL_W, K(198), buf, TS(1), c_dim);
        return;
    }
    int y0 = SCR_H - K(4) - s_np * K(10);
    draw_lives(K(30), y0);
}

static void render_pass(void)
{
    uint16_t c = pl_color(s_holder, 255);
    draw_panel();
    gfx_fill_rect(SX, 0, SW, SCR_H, pl_color(s_holder, 40));
    // arrows that move to the right
    for (int i = 0; i < 3; i++) {
        int x = SX + ((int)(s_time * K(120)) + i * K(90)) % SW;
        gfx_spike(x, K(118), K(20), K(30), pl_color(s_holder, 90));
    }
    char buf[32];
    if (solo()) {
        center_shadow_in(SX, SW, K(30), "SURVIVAL", TS(2), c_text);
        center_shadow_in(SX, SW, K(60), "READY?", TS(5), c);
        center_shadow_in(SX, SW, K(196), "EACH TASK ADDS TIME.", TS(1), rgb(255, 150, 120));
        center_shadow_in(SX, SW, K(208) + (TS(1) - 1) * 2, "A FAIL TAKES TIME.", TS(1), rgb(255, 150, 120));
        if (s_st > 0.4f && ((int)(s_time * 3) & 1) == 0) {
            center_shadow_in(SX, SW, K(160), "TAP TO START", TS(2), c_accent);
        }
        parts_draw(0, 0);
        frame_color(c);
        return;
    }
    snprintf(buf, sizeof(buf), "%s", PL_NAME[s_holder]);
    center_shadow_in(SX, SW, K(30), s_running ? "PASS THE BOMB TO" : "FIRST BOMB FOR", TS(2), c_text);
    center_shadow_in(SX, SW, K(62), buf, TS(4), c);
    if (s_st > 0.4f && ((int)(s_time * 3) & 1) == 0) {
        center_shadow_in(SX, SW, K(152), "TAP TO START", TS(2), c_accent);
        center_shadow_in(SX, SW, K(170) + (TS(1) - 1) * 3, "YOUR TASK", TS(2), c_accent);
    }
    if (s_running) {
        center_shadow_in(SX, SW, K(206), "HURRY: IT STILL TICKS!", TS(1), rgb(255, 150, 120));
    }
    parts_draw(0, 0);
    frame_color(c);
}

// the task text in up to two lines of 18 letters over the scene (a break at a space)
static void task_text(const char *s)
{
    char line[2][24];
    int n = (int)strlen(s), cut = n;
    if (n > 18) {
        cut = 18;
        while (cut > 0 && s[cut] != ' ') {
            cut--;
        }
        if (cut == 0) {
            cut = 18;
        }
    }
    snprintf(line[0], sizeof(line[0]), "%.*s", cut, s);
    snprintf(line[1], sizeof(line[1]), "%.18s", cut < n ? s + cut + (s[cut] == ' ') : "");
    bool two = line[1][0] != 0;
    text_shadow(SX + K(6), two ? K(3) : K(11), line[0], TS(2), c_accent);
    if (two) {
        text_shadow(SX + K(6), K(19), line[1], TS(2), c_accent);
    }
}

static void render_task(void)
{
    const task_t *t = &s_task;
    uint16_t c = pl_color(s_holder, 255);
    draw_panel();
    gfx_fill_rect(SX, 0, SW, SY, rgb(18, 18, 30));
    draw_task();
    task_text(TASK_TEXT[t->kind]);
    // time bar
    float left = 1.0f - t->t / t->limit;
    if (left < 0) {
        left = 0;
    }
    gfx_fill_rect(SX, BAR_Y, SW, SCR_H - BAR_Y, rgb(20, 20, 30));
    gfx_fill_rect(SX, BAR_Y, (int)(SW * left), SCR_H - BAR_Y, left < 0.3f ? rgb(255, 80, 60) : c);
    parts_draw(0, 0);
    if (solo() && s_state == ST_TASK && t->t < 0.45f && s_score > 0) {
        center_shadow_in(SX, SW, K(100), "NEXT!", TS(4), c_accent);
    }
    frame_color(c);
}

static void render_result(void)
{
    render_task();
    const task_t *t = &s_task;
    if (solo()) {
        char buf[24];
        if (t->result > 0) {
            int sc = s_st < 0.15f ? TS(3) : TS(5);
            gfx_darken_rect(SX, SY, SW, SH, 1);  // the small scene: the text must stand out
            center_shadow_in(SX, SW, K(76), "NICE!", sc, rgb(120, 255, 140));
            snprintf(buf, sizeof(buf), "+%d.%d S", (int)s_change, (int)(s_change * 10) % 10);
            center_shadow_in(SX, SW, K(136), buf, TS(3), c_accent);
        } else {
            gfx_darken_rect(SX, SY, SW, SH, 1);
            center_shadow_in(SX, SW, K(86), t->why ? t->why : "FAIL!", TS(2), rgb(255, 90, 80));
            snprintf(buf, sizeof(buf), "-%d S", (int)SOLO_FAIL);
            center_shadow_in(SX, SW, K(124), buf, TS(3), c_accent);
        }
        return;
    }
    if (t->result > 0) {
        int sc = s_st < 0.15f ? TS(3) : TS(5);
        gfx_darken_rect(SX, SY, SW, SH, 1);
        center_shadow_in(SX, SW, K(72), "NICE!", sc, rgb(120, 255, 140));
        center_shadow_in(SX, SW, K(130), "PASS IT!", TS(3), rgb(120, 255, 140));
    } else {
        gfx_darken_rect(SX, SY, SW, SH, 1);
        center_shadow_in(SX, SW, K(86), t->why ? t->why : "FAIL!", TS(2), rgb(255, 90, 80));
        center_shadow_in(SX, SW, K(124), "THE FUSE JUMPS!", TS(2), c_accent);
    }
}

static void render_boom(void)
{
    int ox = s_shake_px > 0 ? irand((int)s_shake_px * 2 + 1) - (int)s_shake_px : 0;
    int oy = s_shake_px > 0 ? irand((int)s_shake_px + 1) - (int)s_shake_px / 2 : 0;
    if (s_st < 0.12f) {
        gfx_fill(rgb(255, 255, 255));
        return;
    }
    gfx_fill(rgb(40, 10, 10));
    // a fire ball that grows and fades
    float k = s_st < 1.0f ? s_st : 1.0f;
    int r = (int)(K(40) + k * K(260));
    gfx_fill_circle(PANEL_W / 2 + ox, BOOM_Y + oy, r, rgb((uint8_t)(200 - k * 120), (uint8_t)(60 - k * 40), 10));
    gfx_fill_circle(PANEL_W / 2 + ox, BOOM_Y + oy, r * 2 / 3, rgb(255, (uint8_t)(140 - k * 80), 20));
    gfx_fill_circle(PANEL_W / 2 + ox, BOOM_Y + oy, r / 3, rgb(255, 230, (uint8_t)(120 - k * 100)));
    parts_draw(ox, oy);
    int sc = s_st < 0.3f ? TS(4) : TS(7);
    center_shadow_in(ox, SCR_W, K(40) + oy, "KABOOM!", sc, rgb(255, 240, 80));
    if (s_st > 0.6f && solo()) {
        char buf[40];
        snprintf(buf, sizeof(buf), "SCORE %d", s_score);
        center_shadow_in(0, SCR_W, K(150), buf, TS(3), rgb(255, 255, 255));
    } else if (s_st > 0.6f) {
        char buf[40];
        snprintf(buf, sizeof(buf), "%s LOSES A LIFE", PL_NAME[s_loser]);
        center_shadow_in(0, SCR_W, K(156), buf, TS(2), pl_color(s_loser, 255));
    }
}

static void render_round(void)
{
    gfx_fill(rgb(20, 16, 34));
    center_shadow_in(0, SCR_W, K(16), "LIVES", TS(2), c_dim);
    int cw = SCR_W / s_np;
    int sc = s_np <= 2 ? TS(2) : TS(1);
    int gap = s_np <= 2 ? K(30) : K(24), br = s_np <= 2 ? K(11) : K(9);
    for (int p = 0; p < s_np; p++) {
        int x0 = p * cw;
        center_shadow_in(x0, cw, K(60), PL_NAME[p], sc, pl_color(p, s_lives[p] ? 255 : 90));
        for (int l = 0; l < LIVES; l++) {
            int bx = x0 + cw / 2 - gap + l * gap, by = K(110);
            if (l < s_lives[p]) {
                draw_bomb(bx, by, br, 0.4f, 0.1f, false);
            } else {
                gfx_ring(bx, by, br, br - 2, rgb(80, 60, 60));
            }
        }
        if (!s_lives[p]) {
            center_shadow_in(x0, cw, K(144), "OUT", TS(2), rgb(255, 90, 80));
        }
        if (p == s_loser && s_lives[p]) {
            center_shadow_in(x0, cw, K(144), "-1", TS(2), rgb(255, 150, 120));
        }
    }
    if (s_st > 1.2f && ((int)(s_time * 3) & 1) == 0) {
        center_shadow_in(0, SCR_W, K(196), "TAP FOR THE NEXT ROUND", TS(2), c_accent);
    }
}

static void render_over(void)
{
    if (solo()) {
        gfx_fill(rgb(40, 16, 30));
        if (s_new_best && irand(4) == 0) {
            burst(frand(30, SCR_W - 30), frand(20, K(140)), 14, K(160), pl_color(irand(4), 255), rgb(255, 255, 255));
        }
        parts_draw(0, 0);
        char buf[32];
        center_shadow_in(0, SCR_W, K(18), "TIME IS UP!", TS(3), c_accent);
        snprintf(buf, sizeof(buf), "%d", s_score);
        center_shadow_in(0, SCR_W, K(54), buf, TS(6), rgb(255, 255, 255));
        center_shadow_in(0, SCR_W, K(108), s_score == 1 ? "TASK DONE" : "TASKS DONE", TS(2), c_dim);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best1);
        center_shadow_in(0, SCR_W, K(138), buf, TS(2), c_accent);
        if (s_new_best && ((int)(s_time * 3) & 1)) {
            center_shadow_in(0, SCR_W, K(166), "NEW BEST!", TS(2), rgb(120, 255, 140));
        }
        if (s_st > 1.5f) {
            center_shadow_in(0, SCR_W, K(208), "TAP TO PLAY AGAIN", TS(2), c_dim);
        }
        return;
    }
    int w = 0;
    for (int p = 0; p < s_np; p++) {
        if (s_lives[p] > 0) {
            w = p;
        }
    }
    gfx_fill(pl_color(w, 50));
    // fireworks
    if (irand(4) == 0) {
        burst(frand(30, SCR_W - 30), frand(20, K(140)), 14, K(160), pl_color(irand(4), 255), rgb(255, 255, 255));
    }
    parts_draw(0, 0);
    center_shadow_in(0, SCR_W, K(44), PL_NAME[w], TS(5), pl_color(w, 255));
    center_shadow_in(0, SCR_W, K(100), "WINS!", TS(3), c_text);
    center_shadow_in(0, SCR_W, K(136), "THE BOMB NEVER GOT YOU.", TS(2), c_text);
    if (s_st > 1.5f) {
        center_shadow_in(0, SCR_W, K(196), "TAP TO PLAY AGAIN", TS(2), c_dim);
    }
}

static void render_calib(void)
{
    gfx_fill(rgb(16, 20, 40));
    draw_bomb(KX(52), K(128), K(34), 1.0f, 0.1f, false);
    center_shadow_in(KX(100), KX(220), K(64), "QUIET PLEASE...", TS(2), c_text);
    center_shadow_in(KX(100), KX(220), K(96), "THE BOMB LISTENS", TS(1), c_dim);
    center_shadow_in(KX(100), KX(220), K(108) + (TS(1) - 1) * 2, "TO THE ROOM", TS(1), c_dim);
    int w = (int)(s_st / 1.3f * KX(180));
    gfx_fill_rect(KX(120), K(136), w > KX(180) ? KX(180) : w, K(8), c_accent);
    gfx_frame_rect(KX(118), K(134), KX(184), K(12), 1, c_dim);
}
#endif

static void kab_render(int64_t now)
{
    switch (s_state) {
    case ST_TITLE:
        render_title(now);
        break;
    case ST_CALIB:
        render_calib();
        break;
    case ST_PASS:
        render_pass();
        break;
    case ST_TASK:
        render_task();
        break;
    case ST_RESULT:
        render_result();
        break;
    case ST_BOOM:
        render_boom();
        break;
    case ST_ROUND:
        render_round();
        break;
    default:
        render_over();
        break;
    }
}

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void kbi_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void kbi_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        kbi_row(y, l, r, c, al);
    }
}
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void kbi_cvx(const float *p, int n, uint16_t c, int al)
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
        kbi_row(y, l, r, c, al);
    }
}
// a box of w x h with its middle at cx, cy, turned by the angle a (radians)
TFD_FN void kbi_box(float cx, float cy, float w, float h, float a, uint16_t c, int al)
{
    float ca = fcos(a) / 2, sa = fsin(a) / 2;
    float p[8] = {cx - w * ca + h * sa, cy - w * sa - h * ca, cx + w * ca + h * sa, cy + w * sa - h * ca,
                  cx + w * ca - h * sa, cy + w * sa + h * ca, cx - w * ca - h * sa, cy - w * sa + h * ca};
    kbi_cvx(p, 4, c, al);
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void kbi_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    kbi_cvx(p, 4, c, al);
}
// a point on the fuse of the icon bomb (f = 0 at the cap, 1 at the free end)
static void kab_icon_fuse(float f, float cx, float cy, float u, float *fx, float *fy)
{
    *fx = cx + (22 + 12 * f) * u;
    *fy = cy - (22 + 24 * f - 10 * f * f) * u + fsin(f * 5.0f) * 3 * u;
}
// THE ICON: the little bomb looks around in fear while the spark runs down its fuse and it shakes more and more; then
// KABOOM (a flash and a burst), and a new bomb pops up. A loop of 3 s.
static void kab_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 3.0f);
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(96, 28, 86), rgb(36, 10, 40));
    // two soft rings of light behind the bomb; they pulse faster when the spark is near the end
    float pl = fsin(p * p * 6.0f) * 0.5f + 0.5f;
    // (plain discs: their soft colours need no smooth edge, and they cost less)
    gfx_fill_circle(x + (int)(46 * u), y + (int)(58 * u), (int)((44 + 3 * pl) * u), rgb(126, 40, 110));
    gfx_fill_circle(x + (int)(46 * u), y + (int)(58 * u), (int)((36 + 2 * pl) * u), rgb(156, 54, 128));
    float cx = x + 46 * u, cy = y + 58 * u, r = 27 * u;
    if (p < 2.4f) {
        float burn = p / 2.4f, shake = burn * burn * 2.2f * u;
        float jx = fsin(t * 70) * shake, jy = fcos(t * 53) * shake * 0.6f;
        cx += jx;
        cy += jy;
        // the fuse: the part that is still there, and the spark at its end
        float px, py;
        kab_icon_fuse(0, cx, cy, u, &px, &py);
        for (int k = 1; k <= 8; k++) {
            float f = k / 8.0f;
            if (f > 1 - burn + 0.125f) {
                break;
            }
            float nx, ny;
            kab_icon_fuse(fminf(f, 1 - burn), cx, cy, u, &nx, &ny);
            kbi_bar(px, py, nx, ny, 2.6f * u, rgb(214, 176, 120), 256);
            px = nx;
            py = ny;
        }
        float sx, sy;
        kab_icon_fuse(1 - burn, cx, cy, u, &sx, &sy);
        float fl = 1 + 0.25f * fsin(t * 40);
        tfd_glow(sx, sy, 11 * u * fl, rgb(255, 150, 40), 220);
        tfd_disc(sx, sy, 3 * u * fl, rgb(255, 230, 140), 256);
        for (int k = 0; k < 5; k++) {
            float a = k * 1.2566f + t * 9, d = (3 + fmodf(t * 30 + k * 7, 8)) * u;
            tfd_disc(sx + fcos(a) * d, sy + fsin(a) * d, 0.9f * u, rgb(255, 240, 160), 230);
        }
        // the cap and the body: a dark edge, the body, a shade on the right, the soft light and the shine
        tfd_disc(cx, cy, r + 1.5f * u, rgb(14, 12, 22), 256);
        gfx_fill_circle((int)cx, (int)cy, (int)r, rgb(44, 44, 64));  // (inside the dark edge: plain discs)
        gfx_fill_circle((int)(cx - 4 * u), (int)(cy - 5 * u), (int)(r * 0.8f), rgb(60, 60, 84));
        kbi_oval(cx - 11 * u, cy - 12 * u, 8 * u, 5 * u, rgb(140, 140, 170), 200);
        tfd_disc(cx - 13 * u, cy - 14 * u, 2.2f * u, rgb(255, 255, 255), 230);
        kbi_box(cx + 19 * u, cy - 19 * u, 12 * u, 8 * u, -0.785f, rgb(30, 30, 44), 256);
        kbi_box(cx + 19.4f * u, cy - 19.4f * u, 10 * u, 6 * u, -0.785f, rgb(130, 132, 156), 256);
        kbi_box(cx + 18 * u, cy - 21 * u, 7 * u, 1.6f * u, -0.785f, rgb(220, 222, 240), 256);
        // the face: worried brows, eyes that look from side to side, a small mouth, a drop of sweat
        float look = fsin(p * 4.2f) * 2.4f * u;
        for (int sd = -1; sd <= 1; sd += 2) {
            float ex = cx + sd * 8.5f * u, ey = cy + 2 * u;
            kbi_oval(ex, ey, 5 * u, 6 * u, rgb(255, 255, 255), 256);
            tfd_disc(ex + look, ey + 1 * u, 2.6f * u, rgb(10, 10, 16), 256);
            tfd_disc(ex + look - 0.9f * u, ey, 0.9f * u, rgb(255, 255, 255), 256);
            kbi_box(ex - sd * 0.5f * u, ey - 9 * u, 8 * u, 1.8f * u, sd * 0.35f, rgb(10, 10, 16), 256);
        }
        kbi_oval(cx, cy + 14 * u, 3.5f * u, 2.2f * u + burn * 1.5f * u, rgb(10, 10, 16), 256);
        float dy = fmodf(p * 1.4f, 1.0f);
        kbi_oval(cx - 22 * u, cy - 6 * u + dy * 10 * u, 2.2f * u, 3 * u, rgb(120, 200, 255), (int)(230 * (1 - dy)));
    } else if (p < 2.75f) {
        // KABOOM: a white flash, then a burst of orange and yellow points
        float f = (p - 2.4f) / 0.35f;
        for (int layer = 0; layer < 3; layer++) {
            float rr = (14 + 40 * f) * u * (1 - layer * 0.28f);
            uint16_t c = layer == 0 ? rgb(255, 120, 30) : layer == 1 ? rgb(255, 210, 60) : rgb(255, 255, 230);
            for (int k = 0; k < 9; k++) {
                float a = k * 0.6981317f + layer * 0.35f;
                float tri[6] = {cx + fcos(a - 0.3f) * rr * 0.5f,
                                cy + fsin(a - 0.3f) * rr * 0.5f,
                                cx + fcos(a) * rr,
                                cy + fsin(a) * rr,
                                cx + fcos(a + 0.3f) * rr * 0.5f,
                                cy + fsin(a + 0.3f) * rr * 0.5f};
                kbi_cvx(tri, 3, c, 256);
            }
            tfd_disc(cx, cy, rr * 0.55f, c, 256);
        }
        if (f < 0.3f) {
            tfd_rect(x, y, s, s, rgb(255, 255, 255), (int)(200 * (1 - f / 0.3f)));
        }
    } else {
        // a new bomb pops up (it grows with a small bounce)
        float f = (p - 2.75f) / 0.25f, sc = f < 0.7f ? f / 0.7f * 1.1f : 1.1f - (f - 0.7f) / 0.3f * 0.1f;
        tfd_disc(cx, cy, (r + 1.5f * u) * sc, rgb(14, 12, 22), 256);
        tfd_disc(cx, cy, r * sc, rgb(44, 44, 64), 256);
        kbi_oval(cx - 11 * u * sc, cy - 12 * u * sc, 8 * u * sc, 5 * u * sc, rgb(140, 140, 170), 200);
    }
    tfd_noclip();
}

const app_t app_kaboom = {
        .name = "KABOOM",
        .landscape = true,
        .round = APP_ROUND_HI,  // (the round boards: the round layout, see BOARD_ROUND above)
        .needs = 0,             // the motion tasks only come when the board has an IMU
        .init = kab_init,
        .enter = kab_enter,
        .leave = kab_leave,
        .input = kab_input,
        .update = kab_update,
        .render = kab_render,
        .draw_icon = kab_icon,
};
