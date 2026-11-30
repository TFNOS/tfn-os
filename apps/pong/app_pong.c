// PONG: neon pong against the computer, on the landscape screen (640 x 172, or
// 320 x 240 on the CoreS3).
//
// Put a finger on the left part of the screen and move it: your paddle follows.
// The ball goes faster with each hit in a rally. The point on the paddle that
// hits the ball sets the angle. A paddle that moves at the hit gives the ball
// spin (it curves), and a fast swing is a SMASH (a very fast ball).
// Seven opponents with more skill each time, from PIP (for a child) to VOID.
// The first to 7 points wins.
//
// The paddles are about 14 mm from the ends of the screen, so a thumb at the end does
// not hide its paddle. The thumb rests in the dark "goal" strip behind the paddle, and
// the ball scores when it gets to the end of the screen.
//
// 2 PLAYERS: the players sit side by side. The LEFT player (cyan) moves the left
// paddle with a finger on the left half of the screen, the RIGHT player (pink)
// moves the right paddle with a finger on the right half. The touch events give
// only one finger, so in this mode the game reads all the touch points in each
// frame (input_points). Both paddles have the same physics: angle, spin, SMASH.
//
// 2 BOARDS: two boards play one match by radio (ESP-NOW). Each player sees their paddle at the
// left and moves it with a finger anywhere on the screen. The board with the lower MAC is the
// HOST: it runs the physics as in 2 PLAYERS. The other board (the CLIENT) sends its paddle in
// each frame and draws the state that the HOST sends, mirrored. Positions go in parts of the
// court, so a 3.49 and a CoreS3 can play together; both use the same paddle height in parts
// of the court (LINK_FRAC).
//
// CoreS3 (320 x 240): the same game on a court of 200 x 226 px. The paddles are about 7 mm
// from the ends, and the title, the cards and the end screens have their own layout.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/tunes.h"
#include "tfn/duo.h"
#include "tfn/gfx.h"
#include "tfn/input.h"
#include "tfn/settings.h"
#include "tfn/link.h"
#include "tfn/net2.h"
#include "tfn/friends.h"
#include "tfn/wifi.h"
#include "esp_log.h"
#include "tfn/sysui.h"
#include "tfn/mfont.h"
#if BOARD_ROUND
#include "tfn/kfont.h"
#include "tfn/uikit.h"
#endif

#if BOARD_BAR_SCREEN
#define SCR_W 640
#define SCR_H 172
#define TOP   7  // the ball stays between TOP and BOT
#define BOT   165
#elif BOARD_UI_TABLET
// Tab5 (640 x 360): the CoreS3 layout on the full frame. SX/SY/TS change the CoreS3 numbers of the title, the end
// screens and the lobby: x 2 times, y 1.5 times, text 1.5 times (scale 1 becomes 2).
#define SCR_W 640
#define SCR_H 360
#define TOP   10
#define BOT   350
#else
#define SCR_W 320
#define SCR_H 240
#define TOP   7
#define BOT   233
#endif
#define MID_Y ((TOP + BOT) / 2)
// THE ROUND PANELS (APP_ROUND_HI): the game draws the court of the CoreS3 (320 x 240) into its own buffer, and the
// court is put in the middle of the circle, as wide as the circle lets it be (pong_rv.inc); out of the court the
// circle shows its edge, darker. The touch points go to the court.
#if BOARD_ROUND
#define K_RND 1
#else
#define K_RND 0
#endif
#include "esp_heap_caps.h"
#include "pong_rv.inc"
// the title words of the round panels: a little in from the corner of the court (the circle)
#define T_DX (K_RND ? 10 : 0)
#define T_DY (K_RND ? 3 : 0)
#if BOARD_UI_TABLET
#define SX(v) ((v) * 2)
#define SY(v) ((v) * 3 / 2)
#define TS(s) ((s) == 1 ? 2 : (s) * 3 / 2)
#define AVK   2  // the avatar is 2 times bigger
#else
#define SX(v) (v)
#define SY(v) (v)
#define TS(s) (s)
#define AVK   1
#endif
#define PW 8  // paddle width
#if BOARD_BAR_SCREEN
#define PH 50  // paddle height (40 was hard to control)
// The paddles are 104 px (about 14 mm) from the ends: a thumb at the end covers about
// 0 .. 100 px, and the glow of the paddle starts at 95 px. Thus the thumb is behind the
// paddle and the paddle stays in view.
#define P_X 104  // your paddle (left)
#elif BOARD_UI_TABLET
// Tab5: a thumb is about 58 px. The goal strip is 72 px wide and the paddle is 84 px (about 14 mm) long.
#define PH  84
#define P_X 80
#elif BOARD_ROUND
// THE ROUND COURT (the round panels): a circle of radius RC_R round (RC_CX, RC_CY) in the frame of the game; the
// circle of the panel shows it (pong_rc.inc). The ball bounces off the round wall between the two paddle lines; the
// arcs behind the paddle lines are the goals. The paddles move up and down on their lines in the chord of the
// circle, and they are about 7 mm from the edge (the thumb rests in the goal arc behind).
#define PH      48
#define P_X     76  // (RC_CX, RC_CY, RC_R: pong_rv.inc)
#define RC_WALL 3   // the wall band in the circle
#define RC_PADY 81  // the half chord at the back of a paddle (sqrt(117 * 117 - 84 * 84)): the paddle stays in it
#else
// CoreS3: the court is taller (226 px), so the paddle is a little longer. The screen is
// only 41 mm wide: the paddles are 52 px (about 7 mm) from the ends, the thumb rests in the
// 44 px goal strip at the end, and the court between the paddles stays 200 px long.
#define PH  58
#define P_X 52
#endif
#define C_X       (SCR_W - P_X - PW)
#define GOAL_W    (P_X - 8)         // the goal strip behind each paddle: the thumb rests here
#define COURT_LEN (C_X - P_X - PW)  // from paddle face to paddle face: 416 px (CoreS3: 200)
// The court was 592 px long when the paddles were at the ends. The ball must cross the
// shorter court in the same time, so the horizontal speed is SERVE_V .. SMASH_MAX times
// COURT_K. The vertical speed and the spin do not change: the paddles have the same time
// and the same distance to go, as before. On the CoreS3 the same rule gives the same time
// to cross the court of 200 px.
#define COURT_K (COURT_LEN / 592.0f)
#if BOARD_BAR_SCREEN
#define TITLE_PX 16  // the demo game on the title keeps the paddles at the ends
#else
#define TITLE_PX SX(8)
#endif
#define TITLE_CX (SCR_W - TITLE_PX - PW)
#if BOARD_UI_TABLET
#define BR 7  // ball radius
#else
#define BR 5  // ball radius
#endif
#define STEP       (1.0f / 240.0f)
#define SERVE_V    320.0f
#define RAMP_V     20.0f  // more speed for each hit in a rally
#define MAX_V      660.0f
#define SMASH_K    1.45f
#define SMASH_MAX  950.0f
#define SMASH_PV   450.0f  // paddle speed for a smash, px/s
#define SPIN_K     1.5f
#define SPIN_TAU   0.7f
#define MAX_VY     700.0f
#define WIN_POINTS 7
#if BOARD_BAR_SCREEN
#define TOUCH_W 288  // a touch here moves your paddle
#else
#define TOUCH_W (SCR_W / 2)
#endif
#define N_TRAIL  12
#define N_PART   96
#define N_LEVELS 7
#define TAU      6.2831853f

// the cards on the title screen: 1 PLAYER (the opponent) and 2 PLAYERS
#if BOARD_BAR_SCREEN
#define CARD_X  356
#define CARD_Y  12
#define CARD_W  270
#define CARD_H  134
#define TWO_X   226
#define TWO_W   116
#define ARROW_W 50  // the < and > touch areas at the ends of the card
#define NET_X   44  // the 2 BOARDS button
#define NET_Y   122
#define NET_W   172
#define NET_H   42
#else
// CoreS3: the title at the top, then the two cards side by side (the Tab5: the same, with SX/SY)
#define CARD_X  SX(116)
#define CARD_Y  SY(82)
#define CARD_W  SX(198)
#define CARD_H  SY(120)
#define TWO_X   SX(6)
#define TWO_W   SX(104)
#define ARROW_W SX(50)  // (the thumb: 5.5 mm on the AMOLED)
#define NET_X   SX(166)
#define NET_Y   SY(38)
#define NET_W   SX(148)
#define NET_H   SY(42)  // (the touch zone is 4 px bigger on each side: 50 px)
#endif

typedef struct {
    const char *name;
    uint8_t r, g, b;
    float speed;      // top paddle speed, px/s
    float react;      // time before it moves to the ball, s
    float err;        // small aim error, px (it still hits)
    float miss;       // chance to read the ball wrong, at the top rally speed
    float spin_read;  // 0 = a curve can trick it, 1 = it sees all of the curve
    float aim;        // 0 = random angles, 1 = it aims away from your paddle
    float power;      // chance of a power shot in a long rally (0 = never)
    bool replan;      // a second look at the ball when it is near (it sees the curve)
} level_t;

// BLIP .. OMEGA have the values of the first version. PIP is for a beginner or a child:
// a slow paddle that is late and often reads the ball wrong. VOID is a step above OMEGA,
// but it still misses a fast, steep or curved ball sometimes.
static const level_t LEVELS[N_LEVELS] = {
        //  name     colour          speed react   err  miss    spin   aim    power  replan
        {"PIP", 190, 150, 255, 90, 0.55f, 14, 0.75f, 0.0f, 0.0f, 0.0f, false},
        {"BLIP", 80, 255, 120, 170, 0.34f, 8, 0.24f, 0.0f, 0.0f, 0.0f, false},
        {"ZAP", 255, 160, 40, 210, 0.28f, 7, 0.17f, 0.2f, 0.3f, 0.0f, false},
        {"VOLT", 255, 230, 50, 260, 0.22f, 6, 0.12f, 0.5f, 0.5f, 0.08f, true},
        {"NOVA", 255, 60, 200, 320, 0.16f, 5, 0.085f, 0.7f, 0.7f, 0.16f, true},
        {"OMEGA", 255, 50, 60, 400, 0.10f, 4, 0.06f, 0.9f, 0.85f, 0.24f, true},
        {"VOID", 235, 235, 255, 470, 0.07f, 3, 0.045f, 0.97f, 0.95f, 0.30f, true},
};

// the two players in 2 PLAYERS (only the name and the colour are used)
static const level_t P1 = {"LEFT", 40, 230, 255, 0, 0, 0, 0, 0, 0, 0, false};
static const level_t P2 = {"RIGHT", 255, 60, 160, 0, 0, 0, 0, 0, 0, 0, false};
static const level_t NETME = {"YOU", 40, 230, 255, 0, 0, 0, 0, 0, 0, 0, false};  // 2 BOARDS
static const level_t NETP = {"OTHER", 255, 60, 160, 0, 0, 0, 0, 0, 0, 0, false};

typedef enum {
    ST_TITLE,
    ST_SERVE,
    ST_PLAY,
    ST_POINT,
    ST_WON,
    ST_LOST,
    ST_LINK
} pong_state_t;
typedef struct {
    float x, y, vx, vy, spin;
} ball_t;
typedef struct {
    float x, y, vx, vy, life, decay;
    uint8_t r, g, b, size;
} part_t;

static pong_state_t s_state;
static int s_level, s_open;       // opponent now; opponents you can pick
static uint32_t s_best, s_champ;  // best rally; matches won against the last opponent
static bool s_new_best;
static int s_score[2];  // 0 = you, 1 = the computer
static ball_t s_ball;
static bool s_smash;
static int s_rally;
static float s_py, s_pvy, s_target;  // your paddle: centre, speed, finger
static bool s_touch;
static float s_cy, s_cvy, s_ctarget, s_cthink, s_cmiss_off;
static bool s_cmiss;
static bool s_cplanned, s_creplan;
static float s_tx[N_TRAIL], s_ty[N_TRAIL];
static bool s_tsmash[N_TRAIL];
static part_t s_part[N_PART];
static float s_acc, s_timer, s_shake, s_flash, s_phit, s_chit, s_smash_txt, s_spin_ang;
static float s_title_t, s_confetti;
static int s_serve_dir, s_count, s_flash_side;
static bool s_quiet_count;  // the first serve of a match: the start tune is the count
static int64_t s_last, s_end_at, s_wall_at;
static int s_ox, s_oy;   // screen shake offset
static bool s_two;       // 2 PLAYERS: a person moves the right paddle too
static float s_rtarget;  // 2 PLAYERS: the finger of the right player
enum {
    NET_OFF,
    NET_LOBBY,
    NET_HOST,
    NET_CLIENT
};
static int s_net;                   // 2 BOARDS: the part of this board
static float s_ph = PH;             // the paddle height now (2 BOARDS: LINK_FRAC of the court)
static float s_rvy;                 // 2 BOARDS, the HOST: the speed of the paddle of the other board
static int s_winner, s_match_best;  // 2 PLAYERS: 0 = LEFT, 1 = RIGHT; longest rally

// ---------------------------------------------------------------- helpers

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() % 10007u) / 10006.0f;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

// a timer that goes down to 0 and stays there
static float fall(float v, float d)
{
    return v > d ? v - d : 0;
}

static uint16_t lvl_col(int l, int k)  // k: 256 = full colour
{
    const level_t *L = &LEVELS[l];
    int r = L->r * k / 256, g = L->g * k / 256, b = L->b * k / 256;
    return rgb((uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b));
}

// the right side: the computer opponent, or the RIGHT player in 2 PLAYERS
static const level_t *rival(void)
{
    return s_net >= NET_HOST ? &NETP : s_two ? &P2 : &LEVELS[s_level];
}

static uint16_t rival_col(int k)
{
    const level_t *L = rival();
    int r = L->r * k / 256, g = L->g * k / 256, b = L->b * k / 256;
    return rgb((uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b));
}

static void spawn(float x, float y, int n, float v0, float v1, uint8_t r, uint8_t g, uint8_t b)
{
    for (int i = 0; i < N_PART && n > 0; i++) {
        part_t *p = &s_part[i];
        if (p->life > 0) {
            continue;
        }
        float a = frand(0, TAU), v = frand(v0, v1);
        *p = (part_t){
                x, y, fcos(a) * v, fsin(a) * v, 1.0f, frand(1.2f, 2.4f), r, g, b, (uint8_t)(2 + (esp_random() & 1))};
        n--;
    }
}

// sparks from a paddle, into the field (dir = +1 to the right)
static void sparks(float x, float y, int dir, int n, uint8_t r, uint8_t g, uint8_t b)
{
    for (int i = 0; i < N_PART && n > 0; i++) {
        part_t *p = &s_part[i];
        if (p->life > 0) {
            continue;
        }
        float a = frand(-1.1f, 1.1f), v = frand(90, 360);
        *p = (part_t){x, y, dir * fcos(a) * v, fsin(a) * v, 1.0f, frand(2.0f, 3.5f), r, g, b, 2};
        n--;
    }
}

static void trail_reset(void)
{
    for (int i = 0; i < N_TRAIL; i++) {
        s_tx[i] = s_ball.x;
        s_ty[i] = s_ball.y;
        s_tsmash[i] = false;
    }
}

static void trail_push(void)
{
    for (int i = N_TRAIL - 1; i > 0; i--) {
        s_tx[i] = s_tx[i - 1];
        s_ty[i] = s_ty[i - 1];
        s_tsmash[i] = s_tsmash[i - 1];
    }
    s_tx[0] = s_ball.x;
    s_ty[0] = s_ball.y;
    s_tsmash[0] = s_smash;
}

// ---------------------------------------------------------------- sound

static void voice(uint32_t ms, float f0, float f1, uint8_t wave, uint8_t vol, uint8_t lp)
{
    audio_voice_t v = {
            .dur = (uint32_t)(AUDIO_SAMPLE_RATE * ms / 1000),
            .f0 = f0,
            .f1 = f1,
            .wave = wave,
            .vol = vol,
            .attack_ms = 1,
            .shape = AUDIO_PERC,
            .lp = lp,
    };
    audio_play(&v);
}

static void hit_sound(bool you, bool smash)
{
    // one semitone up for each hit in the rally
    int semis = s_rally < 18 ? s_rally : 18;
    float f = (you ? 392.0f : 294.0f) * powf(2.0f, semis / 12.0f);
    voice(80, f, f * 0.98f, W_PULSE, 34, 190);
    voice(35, f * 2, f * 2, W_SINE, 20, 0);
    if (smash) {
        voice(260, 3500, 700, W_NOISE, 40, 150);
        voice(240, 130, 45, W_SINE, 90, 0);
    }
}

// ---------------------------------------------------------------- ball

#if BOARD_ROUND
// The round wall: between the two paddle lines the ball bounces off the circle (a mirror at the normal). The ball
// keeps its way to a goal (the sign of vx, at least half of its old vx) and its speed. Behind a paddle line there is
// no wall: the ball goes out through the goal arc. Returns true on a wall.
static bool rc_wall(ball_t *b)
{
    float dx = b->x - RC_CX, dy = b->y - RC_CY, lim = RC_R - RC_WALL - BR;
    float d2 = dx * dx + dy * dy;
    if (d2 <= lim * lim || fabsf(dx) >= RC_CX - P_X) {
        return false;
    }
    float d = sqrtf(d2), nx = dx / d, ny = dy / d;
    b->x = RC_CX + nx * lim;
    b->y = RC_CY + ny * lim;
    float vn = b->vx * nx + b->vy * ny;
    if (vn <= 0) {
        return false;
    }
    float ox = b->vx, sp2 = b->vx * b->vx + b->vy * b->vy;
    float vx = b->vx - 2 * vn * nx, vy = b->vy - 2 * vn * ny;
    if (vx * ox <= 0 || fabsf(vx) < 0.5f * fabsf(ox)) {
        vx = ox * 0.5f;
        float r = sp2 - vx * vx;
        vy = (dy > 0 ? -1.0f : 1.0f) * (r > 0 ? sqrtf(r) : 0);
    }
    b->vx = vx;
    b->vy = vy;
    b->spin *= -0.6f;
    return true;
}
#define PAD_LO(h) (RC_CY - RC_PADY + (h) / 2.0f)
#define PAD_HI(h) (RC_CY + RC_PADY - (h) / 2.0f)
#else
#define PAD_LO(h) (TOP + (h) / 2.0f)
#define PAD_HI(h) (BOT - (h) / 2.0f)
#endif

// One physics step: spin curves the ball, the walls turn it back. Returns true on a wall.
static bool move_ball(ball_t *b, float dt, float spin_k)
{
    b->vy += b->spin * spin_k * dt;
    b->spin *= 1.0f - dt / SPIN_TAU;
    b->vy = clampf(b->vy, -MAX_VY, MAX_VY);
    b->x += b->vx * dt;
    b->y += b->vy * dt;
#if BOARD_ROUND
    if (s_state != ST_TITLE) {
        return rc_wall(b);  // (the round court; the title keeps the straight walls of its demo)
    }
#endif
    if (b->y < TOP + BR) {
        b->y = TOP + BR;
        b->vy = fabsf(b->vy);
        b->spin *= -0.6f;
        return true;
    }
    if (b->y > BOT - BR) {
        b->y = BOT - BR;
        b->vy = -fabsf(b->vy);
        b->spin *= -0.6f;
        return true;
    }
    return false;
}

// Where the ball meets the line x_to. The computer sees only a part of the curve.
static float predict_y(float x_to, float spin_read)
{
    ball_t b = s_ball;
    for (int i = 0; i < 4000 && b.vx > 0 && b.x < x_to; i++) {
        move_ball(&b, STEP, SPIN_K * spin_read);
    }
    return b.y;
}

// The computer finds where to go. Sometimes it reads the ball wrong: more often
// for a fast ball, a steep ball, and a curve that it cannot see well.
static void cpu_plan(bool first)
{
    const level_t *L = &LEVELS[s_level];
    float y = predict_y(C_X - BR, 1.0f);
    float y_read = predict_y(C_X - BR, L->spin_read);
    if (first) {
        float fast = (fabsf(s_ball.vx) / COURT_K - SERVE_V) / (MAX_V - SERVE_V);  // 1 at the top rally speed
        float p = L->miss * (0.2f + 0.8f * clampf(fast, 0, 1.7f));
        if (fabsf(s_ball.vy) > 350) {
            p += 0.04f;
        }
        s_cmiss = frand(0, 1) < p;
        s_cmiss_off = (frand(0, 1) < 0.5f ? -1.0f : 1.0f) * frand(PH / 2.0f + BR + 3, PH / 2.0f + BR + 14);
    }
    if (s_cmiss) {
        s_ctarget = y + s_cmiss_off;
    } else {
        // the point on the paddle sets the angle back: aim away from your paddle
        float away = s_py < MID_Y ? 1.0f : -1.0f;
        float o = away * 0.6f * L->aim + frand(-0.4f, 0.4f) * (1.0f - L->aim);
        s_ctarget = y_read + frand(-L->err, L->err) - o * (PH / 2.0f);
    }
    s_cplanned = true;
}

static void duel_log_ball(void);
static void paddle_hit(bool you, float pad_y, float pad_vy, int64_t now)
{
    float off = clampf((s_ball.y - pad_y) / (s_ph / 2.0f + BR), -1, 1);
    s_rally++;
    float v = SERVE_V + RAMP_V * s_rally;
    if (v > MAX_V) {
        v = MAX_V;
    }
    bool smash = fabsf(pad_vy) > SMASH_PV;
    if (smash) {
        v *= SMASH_K;
        if (v > SMASH_MAX) {
            v = SMASH_MAX;
        }
    }
    s_ball.vx = (you ? v : -v) * COURT_K;  // the shorter court: the same time to cross
    s_ball.vy = clampf(v * 0.75f * off + pad_vy * 0.3f, -MAX_VY, MAX_VY);
    s_ball.spin = clampf(pad_vy * 0.8f, -500, 500);
    s_smash = smash;
    hit_sound(you, smash);
    if (you) {
        s_phit = 1;
        sparks(s_ball.x - BR, s_ball.y, 1, smash ? 26 : 12, 120, 240, 255);
        // the computer waits, then looks where the ball goes
        s_cthink = LEVELS[s_level].react;
        s_cplanned = false;
        s_creplan = LEVELS[s_level].replan;
    } else {
        const level_t *L = rival();
        s_chit = 1;
        sparks(s_ball.x + BR, s_ball.y, -1, smash ? 26 : 12, L->r, L->g, L->b);
    }
    if (smash) {
        s_shake = 5;
        s_smash_txt = 0.7f;
        spawn(s_ball.x, s_ball.y, 14, 60, 220, 255, 170, 40);
    }
    if (s_two) {
        // no best scores in 2 PLAYERS: only the longest rally of this match
        if (s_rally > s_match_best) {
            s_match_best = s_rally;
        }
    } else if ((uint32_t)s_rally > s_best) {
        s_best = (uint32_t)s_rally;
        s_new_best = true;
    }
    duel_log_ball();
    (void)now;
}

// 2 BOARDS, the HOST: a log line for the tests: where (parts of the court height) and when the ball reaches
// the paddle of the player it goes to (0: the left paddle, the HOST; 1: the right paddle, the other board)
static void duel_log_ball(void)
{
    if (!(s_net == NET_HOST || (s_net == NET_OFF && s_two)) || s_ball.vx == 0) {
        return;
    }
    ball_t b = s_ball;
    int to = b.vx > 0 ? 1 : 0;
    float x_to = to ? C_X - BR : P_X + PW + BR;
    int i = 0;
    for (; i < 4000 && (to ? b.x < x_to : b.x > x_to); i++) {
        move_ball(&b, STEP, SPIN_K);
    }
    ESP_LOGI("duel", "pong ball to %d at %d in %d ms", to, (int)((b.y - TOP) / (float)(BOT - TOP) * 1000),
             (int)(i * STEP * 1000));
}

// the computer can hit a power shot (VOLT and up, in a long rally)
static float cpu_hit_vy(void)
{
    if (LEVELS[s_level].power > 0 && s_rally >= 4 && frand(0, 1) < LEVELS[s_level].power) {
        return (frand(0, 1) < 0.5f ? -1.0f : 1.0f) * (SMASH_PV + 60);
    }
    return s_cvy;
}

// ---------------------------------------------------------------- match

static void start_serve(int dir)
{
    s_state = ST_SERVE;
    s_timer = 1.5f;
    s_count = 4;
    s_quiet_count = false;
    s_serve_dir = dir;
    s_ball = (ball_t){SCR_W / 2.0f, MID_Y, 0, 0, 0};
    s_rally = 0;
    s_smash = false;
    s_acc = 0;
    trail_reset();
}

static void new_match(void)
{
    s_score[0] = s_score[1] = 0;
    s_py = s_cy = s_target = MID_Y;
    s_rtarget = MID_Y;
    s_pvy = s_cvy = 0;
    s_touch = false;
    s_new_best = false;
    s_match_best = 0;
    memset(s_part, 0, sizeof(s_part));
    // 1 PLAYER: the first ball goes to the computer. 2 PLAYERS: to a random side.
    start_serve(s_two ? ((esp_random() & 1) ? 1 : -1) : 1);
    // the start tune: the count shows its numbers with no beeps, and the ball
    // goes after the tune
    tune_play(TUNE_PONG);
    s_quiet_count = true;
    float t = tune_ms(TUNE_PONG) / 1000.0f + 0.1f;
    if (s_timer < t) {
        s_timer = t;
    }
}

static void to_title(void)
{
    s_state = ST_TITLE;
    s_ball = (ball_t){SCR_W / 2.0f, MID_Y, 260, 120, 0};
    trail_reset();
}

// 2 PLAYERS: no best scores and no new opponents
static void end_match_two(int who, int64_t now)
{
    if (s_net == NET_HOST || s_net == NET_OFF) {
        ESP_LOGI("duel", "pong won %d %d:%d", who, s_score[0], s_score[1]);
    }
    s_end_at = now;
    s_confetti = 0;
    s_winner = who;
    s_state = ST_WON;
    sfx_play(SFX_WIN);
}

static void end_match(bool won, int64_t now)
{
    s_end_at = now;
    s_confetti = 0;
    if (s_new_best) {
        store_set("pong_best", s_best);
    }
    if (won) {
        s_state = ST_WON;
        sfx_play(SFX_WIN);
        if (s_level + 1 < N_LEVELS && s_open < s_level + 1) {
            s_open = s_level + 1;
            store_set("pong_open7", (uint32_t)s_open);
        }
        if (s_level == N_LEVELS - 1) {
            s_champ++;
            store_set("pong_champ7", s_champ);
        }
    } else {
        s_state = ST_LOST;
        sfx_play(SFX_GAME_OVER);
    }
}

static void point(int who, int64_t now)
{
    s_score[who]++;
    if (s_net == NET_HOST || (s_net == NET_OFF && s_two)) {
        ESP_LOGI("duel", "pong point %d %d:%d", who, s_score[0], s_score[1]);
    }
    const level_t *L = rival();
    float x = who == 0 ? SCR_W - 4.0f : 4.0f;
    if (who == 0) {
        spawn(x, s_ball.y, 40, 40, 300, 120, 240, 255);
        sfx_tone(400, 1300, 260, W_SQUARE, 30);
    } else {
        spawn(x, s_ball.y, 40, 40, 300, L->r, L->g, L->b);
        if (s_two && s_net == NET_OFF) {
            sfx_tone(300, 1000, 260, W_SQUARE, 30);  // a point for a person: a happy sound
        } else {
            sfx_tone(700, 140, 380, W_SAW, 34);
        }
    }
    s_shake = 7;
    s_flash = 1;
    s_flash_side = who;
    s_smash = false;
    if (s_score[who] >= WIN_POINTS) {
        if (s_two) {
            end_match_two(who, now);
        } else {
            end_match(who == 0, now);
        }
    } else {
        s_state = ST_POINT;
        s_timer = 0.9f;
        s_serve_dir = who == 0 ? 1 : -1;  // the ball goes to the side that lost the point
    }
}

// ---------------------------------------------------------------- paddles

// a paddle that a finger moves: it follows the finger fast, and keeps its speed
// for the spin and the smash
static void move_finger_paddle(float *py, float *pvy, float target, float dt)
{
    float old = *py;
    *py = target;  // no smoothing: the paddle is where the finger is (less delay)
    *py = clampf(*py, PAD_LO(s_ph), PAD_HI(s_ph));
    if (dt > 0) {
        *pvy += ((*py - old) / dt - *pvy) * 0.6f;
    }
}

// 1 PLAYER: read the finger now (not the queue of events, which is a little late)
static void read_you(void)
{
    int16_t px[2], py[2];
    int n = input_points(px, py, 2);
    for (int i = 0; i < n; i++) {
        int x, y;
        gfx_touch_to_logical(px[i], py[i], &x, &y);
#if K_RND
        rv_pt(&x, &y);
#endif
        if (x < TOUCH_W || s_net != NET_OFF) {
            s_target = (float)y;
            s_touch = true;
        }  // 2 BOARDS: anywhere
    }
}

static void move_you(float dt)
{
    move_finger_paddle(&s_py, &s_pvy, s_target, dt);
}

// 2 PLAYERS: each finger on the panel moves the paddle of its half of the screen.
// A half with no finger keeps its last position. If the panel sees only one
// finger, that finger still moves the paddle of its half.
static void read_fingers(void)
{
    int16_t px[2], py[2];
    int n = input_points(px, py, 2);
    for (int i = 0; i < n; i++) {
        int x, y;
        gfx_touch_to_logical(px[i], py[i], &x, &y);
#if K_RND
        rv_pt(&x, &y);
#endif
        if (x < SCR_W / 2) {
            s_target = (float)y;
        } else {
            s_rtarget = (float)y;
        }
    }
}

static void move_cpu(float dt)
{
    const level_t *L = &LEVELS[s_level];
    float target = MID_Y, speed = L->speed * 0.5f;
    if (s_state == ST_PLAY && s_ball.vx > 0) {
        if (s_cthink > 0) {
            s_cthink -= dt;
            target = s_cy;
        } else {
            if (!s_cplanned) {
                cpu_plan(true);
            }
            // a second look when the ball is near: the curve is clearer now
            if (s_creplan && s_ball.x > P_X + PW + 0.55f * COURT_LEN) {
                s_creplan = false;
                cpu_plan(false);
            }
            target = s_ctarget;
            speed = L->speed;
        }
    }
    float old = s_cy;
    float d = clampf(target - s_cy, -speed * dt, speed * dt);
    s_cy = clampf(s_cy + d, PAD_LO(PH), PAD_HI(PH));
    if (dt > 0) {
        s_cvy += ((s_cy - old) / dt - s_cvy) * 0.6f;
    }
}

// the right paddle: the computer, or the finger of the RIGHT player
static void move_rival(float dt)
{
    if (s_net == NET_HOST) {
        // the paddle of the other board: its place and its speed come by radio
        s_cy = clampf(s_rtarget, PAD_LO(s_ph), PAD_HI(s_ph));
        s_cvy = s_rvy;
    } else if (s_two) {
        move_finger_paddle(&s_cy, &s_cvy, s_rtarget, dt);
    } else {
        move_cpu(dt);
    }
}

// both paddles; in 2 PLAYERS, read the fingers first
static void move_paddles(float dt)
{
    if (s_two && s_net == NET_OFF) {
        read_fingers();
    } else {
        read_you();
    }
    move_you(dt);
    move_rival(dt);
}

// ---------------------------------------------------------------- physics

// The paddles at this physics step: the frame moves them once, so the steps of the frame see
// them move from the old to the new place in a straight line (a jump would let a ball pass).
static float s_step_py, s_step_cy;

// True when the ball touches the paddle (x0 = its left edge, cy = its centre): the paddle has a
// width of PW, so a ball that is in that band at a step cannot pass between two steps (a step is
// at most about 4 px). A paddle that moves onto the ball from the side also hits it.
static bool touches(float x0, float cy)
{
    return s_ball.x + BR > x0 && s_ball.x - BR < x0 + PW && fabsf(s_ball.y - cy) <= s_ph / 2.0f + BR;
}

static void play_step(int64_t now)
{
    if (move_ball(&s_ball, STEP, SPIN_K) && now - s_wall_at > 60) {
        s_wall_at = now;
        sfx_tone(1600, 1500, 15, W_TRI, 20);
    }
    // the ball must still be in front of the back of the paddle (its centre not past the back)
    if (s_ball.vx < 0 && s_ball.x > P_X - 0.5f * BR && touches(P_X, s_step_py)) {
        s_ball.x = P_X + PW + BR;
        paddle_hit(true, s_step_py, s_pvy, now);
        return;
    }
    if (s_ball.vx > 0 && s_ball.x < C_X + PW + 0.5f * BR && touches(C_X, s_step_cy)) {
        s_ball.x = C_X - BR;
        paddle_hit(false, s_step_cy, s_two ? s_cvy : cpu_hit_vy(), now);
        return;
    }
#if BOARD_ROUND
    // the round court: out through a goal arc
    float ox = s_ball.x - RC_CX, oy = s_ball.y - RC_CY;
    if (ox * ox + oy * oy > (RC_R + 3 * BR) * (RC_R + 3 * BR)) {
        point(ox < 0 ? 1 : 0, now);
        return;
    }
#endif
    if (s_ball.x < -3 * BR) {
        point(1, now);
    } else if (s_ball.x > SCR_W + 3 * BR) {
        point(0, now);
    }
}

// the title screen: the two paddles play by themselves
static void attract(float dt)
{
    s_acc += dt;
    while (s_acc >= STEP) {
        s_acc -= STEP;
        move_ball(&s_ball, STEP, SPIN_K);
        if (s_ball.vx < 0 && s_ball.x - BR < TITLE_PX + PW) {
            s_ball.x = TITLE_PX + PW + BR;
            s_ball.vx = 260;
            s_ball.vy = frand(-220, 220);
            s_ball.spin = frand(-200, 200);
        } else if (s_ball.vx > 0 && s_ball.x + BR > TITLE_CX) {
            s_ball.x = TITLE_CX - BR;
            s_ball.vx = -260;
            s_ball.vy = frand(-220, 220);
            s_ball.spin = frand(-200, 200);
        }
    }
    float k = dt * 7;
    if (k > 1) {
        k = 1;
    }
    s_py = clampf(s_py + (s_ball.y - s_py) * k, TOP + PH / 2.0f, BOT - PH / 2.0f);
    s_cy = clampf(s_cy + (s_ball.y - s_cy) * k, TOP + PH / 2.0f, BOT - PH / 2.0f);
    trail_push();
}

// ---------------------------------------------------------------- 2 BOARDS (radio)

#define NET_ID 'P'
enum {
    K_HELLO = 1,
    K_STATE,
    K_PAD,
    K_AGAIN,
    K_BYE
};
#define LINK_FRAC 0.30f  // the paddle height in parts of the court height
#if BOARD_ROUND
#define LINK_SPAN (2 * RC_PADY)  // (the round court: parts of the chord of the paddles)
#else
#define LINK_SPAN (BOT - TOP)
#endif
#define NET_LOST_MS 3000     // no packet for this time: the other board is gone
#define Q_POS       8192.0f  // positions: parts of the court x 8192
#define Q_VEL       2048.0f  // speeds: parts of the court each second x 2048

typedef struct __attribute__((packed)) {
    uint8_t match, state, sc0, sc1, count, timer, flags, rally;
    int16_t bx, by, bvx, bvy, py, cy;
    int16_t spin;  // the spin of the ball (parts of the court height each second, x Q_VEL)
    uint16_t seq;  // the number of the state (the HOST counts): an older state is dropped
} net_state_t;
typedef struct __attribute__((packed)) {
    int16_t y, vy;
    uint16_t ms;  // the time of the CLIENT (ms): an older packet is dropped
} net_pad_t;
#define CL_AHEAD 0.15f  // the CLIENT moves the ball of a state on for this long at most (s)
#define CL_EASE  0.06f  // a jump at a new state goes away with this time constant (s)
#define RP_AHEAD 0.10f  // the HOST moves a late paddle of the CLIENT on for this long at most (s) ...
#define RP_TAU   0.04f  // ... with a speed that goes down with this time constant (s)

static uint8_t s_peer[6];
static int64_t s_peer_seen, s_lobby_at, s_hello_at, s_hop_at, s_lost_at;
static int s_hop_ch;
static bool s_link_fail;
static uint8_t s_match_id;              // the HOST: the number of the match
static bool s_cl_have;                  // the CLIENT: a state came for this match
static net_state_t s_cl;                // the CLIENT: the last state
static int64_t s_cl_ms;                 // the CLIENT: the time when the last state came
static ball_t s_cl_ball;                // the ball of that state, in the coordinates of this board
static float s_cl_ox, s_cl_oy;          // the CLIENT: the shown ball minus the moved ball (it goes to 0)
static uint16_t s_tx_seq;               // the HOST: the number of the last state
static float s_rp_y, s_rp_per = 0.03f;  // the HOST: the last paddle of the CLIENT, the mean time between two (s)
static int64_t s_rp_at;                 // the HOST: the time of the last paddle packet
static uint16_t s_rp_ms;                // its time on the CLIENT
static bool s_rp_have;

static int16_t q16(float v)
{
    v = clampf(v, -32767, 32767);
    return (int16_t)lrintf(v);
}
static float u_of(float x)
{
    return (x - (P_X + PW)) / COURT_LEN;
}
static float v_of(float y)
{
    return (y - TOP) / (float)(BOT - TOP);
}
static float y_of(float v)
{
    return TOP + v * (BOT - TOP);
}

static void net_off(void)
{
    if (s_net != NET_OFF) {
        if (s_net != NET_LOBBY) {
            link_send(NET_ID, K_BYE, NULL, 0);
        }
        link_stop();
    }
    s_net = NET_OFF;
    s_ph = PH;
}

static void net_lobby_open(int64_t now)
{
    s_net = NET_LOBBY;
    s_state = ST_LINK;
    s_link_fail = !link_start();
    s_lobby_at = s_hop_at = now;
    s_hello_at = 0;
    s_hop_ch = link_channel();
    s_lost_at = 0;
    sfx_play(SFX_TICK);
}

// the other board left or the radio lost it: the title, with a short message
static void net_lost(int64_t now)
{
    ESP_LOGI("pong", "2 BOARDS: the link ended");
    net_off();
    s_two = false;
    to_title();
    s_lost_at = now > 0 ? now : 1;
    sfx_play(SFX_BACK);
}

// The CLIENT: the effects of a hit and of a point (the HOST makes them in paddle_hit and point)
static void net_hit_fx(bool you, bool smash)
{
    hit_sound(you, smash);
    if (you) {
        s_phit = 1;
        sparks(s_ball.x - BR, s_ball.y, 1, smash ? 26 : 12, 120, 240, 255);
    } else {
        const level_t *L = rival();
        s_chit = 1;
        sparks(s_ball.x + BR, s_ball.y, -1, smash ? 26 : 12, L->r, L->g, L->b);
    }
    if (smash) {
        s_shake = 5;
        s_smash_txt = 0.7f;
        spawn(s_ball.x, s_ball.y, 14, 60, 220, 255, 170, 40);
    }
}

static void net_point_fx(int who)
{
    const level_t *L = rival();
    float x = who == 0 ? SCR_W - 4.0f : 4.0f;
    if (who == 0) {
        spawn(x, s_ball.y, 40, 40, 300, 120, 240, 255);
        sfx_tone(400, 1300, 260, W_SQUARE, 30);
    } else {
        spawn(x, s_ball.y, 40, 40, 300, L->r, L->g, L->b);
        sfx_tone(700, 140, 380, W_SAW, 34);
    }
    s_shake = 7;
    s_flash = 1;
    s_flash_side = who;
}

// The CLIENT: the ball of the last state at the time now: it moves on with the walls and the spin (CL_AHEAD at most),
// and it waits at the paddle lines (the HOST decides each hit and each point)
static void cl_ball_at(int64_t now, ball_t *o)
{
    *o = s_cl_ball;
    float age = clampf((now - s_cl_ms) / 1000.0f, 0, CL_AHEAD);
    for (; age >= STEP; age -= STEP) {
        move_ball(o, STEP, SPIN_K);
    }
    if (age > 0) {
        move_ball(o, age, SPIN_K);
    }
    o->x = clampf(o->x, P_X + PW + BR, C_X - BR);
}

// The CLIENT: a state from the HOST. Its left side is the right side here.
static void net_client_state(const link_msg_t *m, int64_t now)
{
    if (m->len < sizeof(net_state_t)) {
        return;
    }
    net_state_t st;
    memcpy(&st, m->data, sizeof(st));
    if (st.state < ST_SERVE || st.state > ST_LOST) {
        return;
    }
    // a late copy of an older state (the LAN path): drop it (the next state has its changes)
    if (s_cl_have && (int16_t)(st.seq - s_cl.seq) <= 0) {
        return;
    }
    ball_t b = {C_X - st.bx / Q_POS * COURT_LEN, y_of(st.by / Q_POS), -st.bvx / Q_VEL * COURT_LEN,
                st.bvy / Q_VEL * (BOT - TOP), st.spin / Q_VEL * (BOT - TOP)};
    // the time when it came
    int64_t at = m->rx_ms;
    if (at <= 0 || at > now || at < now - 1000) {
        at = now;
    }
    bool fresh = !s_cl_have || st.match != s_cl.match;
    if (fresh) {
        // a new match: the start tune, and no effects for the changes from the last match
        s_cl_have = true;
        memset(s_part, 0, sizeof(s_part));
        s_match_best = 0;
        trail_reset();
        tune_play(TUNE_PONG);
    }
    net_state_t old = fresh ? st : s_cl;
    // the shown ball now (the last state, moved on), and the new one: the jump between them goes away (a big one: at once)
    bool live = !fresh && st.state == ST_PLAY && old.state == ST_PLAY;
    ball_t shown;
    cl_ball_at(now, &shown);
    s_cl = st;
    s_cl_ms = at;
    s_cl_ball = b;
    if (live) {
        cl_ball_at(now, &s_ball);
        s_cl_ox = shown.x + s_cl_ox - s_ball.x;
        s_cl_oy = shown.y + s_cl_oy - s_ball.y;
        if (s_cl_ox * s_cl_ox + s_cl_oy * s_cl_oy > 40.0f * 40.0f) {
            s_cl_ox = s_cl_oy = 0;
        }
        s_ball.x += s_cl_ox;
        s_ball.y += s_cl_oy;
    } else {
        s_ball = b;
        s_cl_ox = s_cl_oy = 0;
    }
    s_cy = y_of(st.py / Q_POS);  // the paddle of the HOST is at the right here
    s_score[0] = st.sc1;
    s_score[1] = st.sc0;
    s_rally = st.rally;
    if (s_rally > s_match_best) {
        s_match_best = s_rally;
    }
    s_count = st.count;
    s_timer = st.timer / 50.0f;
    s_quiet_count = (st.flags & 4) != 0;
    bool smash = (st.flags & 1) != 0;
    s_smash = smash;
    s_state = (pong_state_t)st.state;
    if (st.rally > old.rally && st.state == ST_PLAY) {
        net_hit_fx(b.vx > 0, smash);
    }
    if (st.sc1 > old.sc1) {
        net_point_fx(0);
    }
    if (st.sc0 > old.sc0) {
        net_point_fx(1);
    }
    if (st.state != old.state) {
        if (st.state == ST_PLAY && old.state == ST_SERVE) {
            sfx_play(SFX_GO);
        }
        if (st.state == ST_SERVE) {
            trail_reset();
        }
        if (st.state == ST_WON) {
            s_end_at = now;
            s_confetti = 0;
            s_winner = (st.flags & 2) ? 0 : 1;  // the HOST: 1 = its right side = this board
            sfx_play(SFX_WIN);
        }
    }
    if (st.state == ST_SERVE && st.count != old.count && st.count >= 1 && st.count <= 3 && !s_quiet_count) {
        sfx_play(SFX_BEEP);
    }
    // a wall: the up-down speed turns near a wall, with no hit
    bool near_wall = st.by < Q_POS / 10 || st.by > Q_POS * 9 / 10;
    if (st.state == ST_PLAY && st.rally == old.rally && near_wall && old.bvy != 0 && (st.bvy > 0) != (old.bvy > 0)) {
        sfx_tone(1600, 1500, 15, W_TRI, 20);
    }
}

static void net_pair(const uint8_t *mac, bool host, int64_t now)
{
    ESP_LOGI("pong", "2 BOARDS: %s, the other board %02X:%02X:%02X, channel %d", host ? "HOST" : "CLIENT", mac[3],
             mac[4], mac[5], link_channel());
    memcpy(s_peer, mac, 6);
    s_peer_seen = now;
    s_two = true;
    s_ph = LINK_FRAC * LINK_SPAN;
    s_rvy = 0;
    s_rtarget = MID_Y;
    s_rp_have = false;
    s_cl_ox = s_cl_oy = 0;
    if (host) {
        s_net = NET_HOST;
        s_match_id++;
        new_match();
    } else {
        s_net = NET_CLIENT;
        s_cl_have = false;
        s_state = ST_SERVE;
        s_score[0] = s_score[1] = 0;
        s_count = 4;
        s_timer = 0;
        s_rally = 0;
        s_ball = (ball_t){SCR_W / 2.0f, MID_Y, 0, 0, 0};
        s_py = s_cy = s_target = MID_Y;
        s_pvy = 0;
        trail_reset();
        memset(s_part, 0, sizeof(s_part));
    }
    sfx_play(SFX_GO);
}

static bool from_peer(const link_msg_t *m)
{
    return !memcmp(m->mac, s_peer, 6);
}

// HELLO: a version byte, then the boards that this board accepts (FRIENDS)
static void net_hello(void)
{
    uint8_t h[1 + FRIENDS_HELLO_MAX] = {1};
    link_send(NET_ID, K_HELLO, h, 1 + friends_hello_list(h + 1));
}

// The lobby: a HELLO each 250 ms. The first PONG board that answers is the other board.
static void net_lobby(int64_t now)
{
    if (s_link_fail) {
        return;
    }
    if (now - s_hello_at > 250) {
        s_hello_at = now;
        net_hello();
    }
    friends_beacon(now);  // FRIENDS: the name, for the ADD badge
    friends_invite(now);  // (a notice on the boards of the friends that are not in the app)
    // a board that is not on a WiFi network looks on each channel (the other board can be on
    // the channel of its network); first it waits on its own channel
    if (wifi_state() != WIFI_CONNECTED && now - s_lobby_at > 1500 && now - s_hop_at > 260) {
        s_hop_at = now;
        s_hop_ch = 1 + (int)(esp_random() % 13);  // (a random channel: two boards that stepped in order did not meet)
        link_set_channel(s_hop_ch);
    }
    uint8_t me[6];
    link_my_mac(me);
    link_msg_t m;
    int guard = 0;
    while (guard++ < 32 && link_recv(&m)) {
        if (m.app != NET_ID || (m.kind != K_HELLO && m.kind != K_STATE) || !memcmp(m.mac, me, 6)) {
            continue;
        }
        if (m.kind == K_HELLO) {
            s_lobby_at = now;  // the other board is on this channel: stay
        }
        if (!net2_lobby_accept(m.mac)) {
            continue;  // FRIENDS
        }
        if (m.kind == K_HELLO && (m.len < 1 || !friends_hello_ok(m.data + 1, m.len - 1))) {
            continue;
        }
        // the lower MAC is the HOST; a board that sends states already plays as the HOST
        bool host = m.kind == K_HELLO && memcmp(me, m.mac, 6) < 0;
        net_pair(m.mac, host, now);
        if (!host && m.kind == K_STATE) {
            net_client_state(&m, now);
        }
        return;
    }
}

// The HOST: the paddle of the other board, AGAIN and BYE.
static void net_host_poll(int64_t now)
{
    link_msg_t m;
    int guard = 0;
    while (guard++ < 32 && link_recv(&m)) {
        if (m.app != NET_ID || !from_peer(&m)) {
            continue;
        }
        if (m.rx_ms > s_peer_seen) {
            s_peer_seen = m.rx_ms;  // the receive time: old packets in the queue are old
        }
        if (m.kind == K_HELLO) {
            // the other board is in the lobby again (it lost this match): a new match; it
            // takes the part of the CLIENT when it sees the states
            s_match_id++;
            new_match();
        } else if (m.kind == K_PAD && m.len >= sizeof(net_pad_t)) {
            net_pad_t p;
            memcpy(&p, m.data, sizeof(p));
            if (s_rp_have && (int16_t)(p.ms - s_rp_ms) <= 0) {
                continue;  // a late copy of an older packet
            }
            if (s_rp_have) {
                s_rp_per += 0.1f * (clampf((now - s_rp_at) / 1000.0f, 0, 0.25f) - s_rp_per);
            }
            s_rp_y = s_rtarget = y_of(p.y / Q_POS);
            s_rvy = p.vy / Q_VEL * (BOT - TOP);
            s_rp_ms = p.ms;
            s_rp_at = now;
            s_rp_have = true;
        } else if (m.kind == K_AGAIN) {
            if (s_state == ST_WON && now - s_end_at > 800) {
                s_match_id++;
                new_match();
            }
        } else if (m.kind == K_BYE) {
            net_lost(now);
            return;
        }
    }
    if (now - s_peer_seen > NET_LOST_MS) {
        net_lost(now);
        return;
    }
    if (s_rp_have) {
        // its paddle packet is late (a lost packet): the paddle goes on with its last speed for RP_AHEAD at most, slower
        // and slower (a hand stops or turns)
        float late = clampf((now - s_rp_at) / 1000.0f - s_rp_per, 0, RP_AHEAD);
        s_rtarget = s_rp_y + s_rvy * RP_TAU * (1 - expf(-late / RP_TAU));
    }
}

static void net_host_send(void)
{
    net_state_t st = {
            .match = s_match_id,
            .state = (uint8_t)s_state,
            .sc0 = (uint8_t)s_score[0],
            .sc1 = (uint8_t)s_score[1],
            .count = (uint8_t)s_count,
            .timer = (uint8_t)clampf(s_timer * 50, 0, 255),
            .flags = (uint8_t)((s_smash ? 1 : 0) | (s_winner ? 2 : 0) | (s_quiet_count ? 4 : 0)),
            .rally = (uint8_t)(s_rally > 255 ? 255 : s_rally),
            .bx = q16(u_of(s_ball.x) * Q_POS),
            .by = q16(v_of(s_ball.y) * Q_POS),
            .bvx = q16(s_ball.vx / COURT_LEN * Q_VEL),
            .bvy = q16(s_ball.vy / (BOT - TOP) * Q_VEL),
            .py = q16(v_of(s_py) * Q_POS),
            .cy = q16(v_of(s_cy) * Q_POS),
            .spin = q16(s_ball.spin / (BOT - TOP) * Q_VEL),
            .seq = ++s_tx_seq,
    };
    link_send(NET_ID, K_STATE, &st, sizeof(st));
}

// The CLIENT: send the paddle, read the states, and move the ball on between two states.
static void net_client(float dt, int64_t now)
{
    read_you();
    move_finger_paddle(&s_py, &s_pvy, s_target, dt);
    // until the first state: HELLO each 250 ms (the HOST can miss the HELLO of the lobby: this
    // board can hear the HOST before the HOST hears it)
    if (!s_cl_have && now - s_hello_at > 250) {
        s_hello_at = now;
        net_hello();
    }
    net_pad_t p = {q16(v_of(s_py) * Q_POS), q16(s_pvy / (BOT - TOP) * Q_VEL), (uint16_t)now};
    link_send(NET_ID, K_PAD, &p, sizeof(p));
    link_msg_t m;
    int guard = 0;
    while (guard++ < 32 && link_recv(&m)) {
        if (m.app != NET_ID || !from_peer(&m)) {
            continue;
        }
        if (m.rx_ms > s_peer_seen) {
            s_peer_seen = m.rx_ms;  // the receive time: old packets in the queue are old
        }
        if (m.kind == K_STATE) {
            net_client_state(&m, now);
        } else if (m.kind == K_HELLO) {
            // the HOST is in the lobby again (it lost this match): look for it again
            s_net = NET_LOBBY;
            s_state = ST_LINK;
            s_lobby_at = s_hop_at = now;
            s_hello_at = 0;
            return;
        } else if (m.kind == K_BYE) {
            net_lost(now);
            return;
        }
    }
    if (now - s_peer_seen > NET_LOST_MS) {
        net_lost(now);
        return;
    }
    if (s_state == ST_PLAY && s_cl_have) {
        // between two states: the ball moves on (cl_ball_at), and the jump of the last state goes away
        cl_ball_at(now, &s_ball);
        float k = expf(-dt / CL_EASE);
        s_cl_ox *= k;
        s_cl_oy *= k;
        s_ball.x += s_cl_ox;
        s_ball.y = clampf(s_ball.y + s_cl_oy, TOP + BR, BOT - BR);
        trail_push();
    }
}

// ---------------------------------------------------------------- app

// The opponents you can pick. "pong_open7" is the index in the list of 7 (0 = PIP).
// The first version kept the index in the list of 5 (0 = BLIP) in "pong_open": at the
// first start after the update, the index moves up by one, so the same opponents stay
// open, and PIP is open for all. A win against OMEGA (old "pong_champ") opens VOID.
#define NO_KEY 0xFFFFFFFFu

static int load_open(void)
{
    uint32_t v = store_get("pong_open7", NO_KEY);
    if (v == NO_KEY) {
        uint32_t old = store_get("pong_open", NO_KEY);
        if (old > 4) {
            v = 1;  // a new player (or a bad value): PIP and BLIP
        } else {
            v = old + 1;  // the same opponents (BLIP was open for all)
            if (old == 4 && store_get("pong_champ", 0) > 0) {
                v = 6;
            }
        }
        store_set("pong_open7", v);
    }
    return v < N_LEVELS ? (int)v : 1;  // a bad value: PIP and BLIP, as at the start
}

static void pong_init(void)
{
    s_open = load_open();
    s_best = store_get("pong_best", 0);
    s_champ = store_get("pong_champ7", 0);  // wins against VOID, the last opponent now
    s_level = s_open;
    s_state = ST_TITLE;
    s_ball = (ball_t){SCR_W / 2.0f, MID_Y, 260, 120, 0};
    s_py = s_cy = MID_Y;
    trail_reset();
}

// ---------------------------------------------------------------- the settings panel (sysui.h)
// THE TITLE: in a match a hold of 1 s (the match is lost); on an end card or in the lobby a tap. In 2 BOARDS it ends the
// link (BYE: the other board goes to its title), as a leave of the app.
enum {
    PG_I_TITLE2,
    PG_I_TITLE
};
static const pitem_t PG_ITEMS[] = {
        {PI_ACT2, PG_I_TITLE2, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT, PG_I_TITLE, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
};
static bool pg_item_shown(int id)
{
    bool match = s_state == ST_SERVE || s_state == ST_PLAY || s_state == ST_POINT;
    return id == PG_I_TITLE2 ? match : (s_state == ST_WON || s_state == ST_LOST || s_state == ST_LINK);
}
static void pg_item_set(int id, int v)
{
    (void)id;
    (void)v;
    net_off();  // 2 BOARDS: BYE; the lobby: stop looking
    s_two = false;
    s_touch = false;
    s_lost_at = 0;
    to_title();
    sfx_play(SFX_BACK);
}
static const pitems_t PG_PANEL = {
        PG_ITEMS, sizeof PG_ITEMS / sizeof PG_ITEMS[0], pg_item_shown, NULL, pg_item_set, NULL, NULL};

static void pong_leave(void)
{
#if K_RND
    rv_free();
#endif
    if (s_net != NET_OFF) {
        net_off();
        s_two = false;
        to_title();
    }
}

static void pong_enter(int64_t now)
{
    s_last = now;
    s_touch = false;
    // each open shows the title: the person chooses 1 PLAYER, 2 PLAYERS or 2 BOARDS again (a mode must not
    // stay after a quit)
    if (s_state != ST_TITLE) {
        s_two = false;
        to_title();
    }
    if (s_state == ST_TITLE && s_ball.vx == 0) {
        s_ball = (ball_t){SCR_W / 2.0f, MID_Y, 260, 120, 0};
    }
    sysui_panel_items(&PG_PANEL);
    // the invite notice of a friend (lan.c: the argument "friends"): the 2 BOARDS lobby at once, as a tap on 2 BOARDS
    if (s_state == ST_TITLE && s_net == NET_OFF && !strcmp(app_launch_arg(), "friends")) {
        s_two = false;
        net_lobby_open(now);
    }
}

static void pong_input_v(const input_event_t *ev);
static void pong_input(const input_event_t *ev)
{
#if K_RND
    input_event_t e = *ev;  // (the round panels: the point in the court)
    int ex = e.x, ey = e.y;
    rv_pt(&ex, &ey);
    e.x = (int16_t)ex;
    e.y = (int16_t)ey;
    pong_input_v(&e);
#else
    pong_input_v(ev);
#endif
}
static void pong_input_v(const input_event_t *ev)
{
    bool playing = s_state == ST_SERVE || s_state == ST_PLAY || s_state == ST_POINT;
    switch (ev->kind) {
    case IN_DOWN:
        // 2 PLAYERS: read_fingers() moves the paddles, not the events
        if (playing && !s_two && ev->x < TOUCH_W) {
            s_touch = true;
            s_target = ev->y;
        }
        break;
    case IN_MOVE:
        if (playing && s_touch) {
            s_target = ev->y;
        }
        break;
    case IN_UP:
        s_touch = false;
        break;
    case IN_TAP:
        if (s_state == ST_LINK) {
            if (net2_lobby_tap(ev->x, ev->y)) {
                break;  // a friend
            }
            net_off();  // a tap in the lobby: stop looking
            to_title();
            sfx_play(SFX_BACK);
        } else if (s_state == ST_TITLE && ev->x >= NET_X - 4 && ev->x < NET_X + NET_W + 4 && ev->y >= NET_Y - 4 &&
                   ev->y < NET_Y + NET_H + 4) {
            s_two = false;
            net_lobby_open(ev->t_ms);
        } else if (s_state == ST_TITLE) {
            bool in_card = ev->y >= CARD_Y && ev->y < CARD_Y + CARD_H;
            bool in_two = ev->y >= CARD_Y && ev->x >= TWO_X - 6 && ev->x < TWO_X + TWO_W + 6;
            if (in_two) {
                s_two = true;
                new_match();
            } else if (in_card && ev->x >= CARD_X && ev->x < CARD_X + ARROW_W) {
                if (s_level > 0) {
                    s_level--;
                    sfx_play(SFX_TICK);
                }
            } else if (in_card && ev->x >= CARD_X + CARD_W - ARROW_W && ev->x < CARD_X + CARD_W) {
                if (s_level < s_open) {
                    s_level++;
                    sfx_play(SFX_TICK);
                }
            } else {
                s_two = false;
                new_match();
            }
        } else if (s_net >= NET_HOST && s_state == ST_WON && ev->t_ms - s_end_at > 800) {
            // 2 BOARDS: the next match (the HOST starts it)
            sfx_play(SFX_TICK);
            if (s_net == NET_HOST) {
                s_match_id++;
                new_match();
            } else {
                link_send(NET_ID, K_AGAIN, NULL, 0);
            }
        } else if (s_two && s_state == ST_WON && ev->t_ms - s_end_at > 800) {
            sfx_play(SFX_TICK);
            to_title();  // 2 PLAYERS: back to the title, to choose 1 or 2 players
        } else if (s_state == ST_WON && ev->t_ms - s_end_at > 800) {
            if (s_level + 1 < N_LEVELS) {
                s_level++;
            }
            to_title();
        } else if (s_state == ST_LOST && ev->t_ms - s_end_at > 800) {
            sfx_play(SFX_TICK);
            to_title();  // the title: the same opponent waits on the card (a tap plays it), or 2 PLAYERS, 2 BOARDS
        }
        break;
    default:
        break;
    }
}

static void pong_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }
    s_title_t += dt;

    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        p->life -= p->decay * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vx *= 1.0f - 2.0f * dt;
        p->vy *= 1.0f - 2.0f * dt;
    }
    s_shake = fall(s_shake, dt * 30);
    s_flash = fall(s_flash, dt * 2.5f);
    s_phit = fall(s_phit, dt * 4);
    s_chit = fall(s_chit, dt * 4);
    s_smash_txt = fall(s_smash_txt, dt);
    s_spin_ang = fmodf(s_spin_ang + s_ball.spin * 0.04f * dt, TAU);
    if (s_title_t > 1884.96f) {
        s_title_t -= 1884.96f;  // 600 pi: the title pulse does not jump
    }
    if (s_shake > 0) {
        s_ox = (int)frand(-s_shake, s_shake);
        s_oy = (int)frand(-s_shake, s_shake) / 2;
    } else {
        s_ox = s_oy = 0;
    }

    if (s_net == NET_LOBBY) {
        net_lobby(now);
        return;
    }
    if (s_net == NET_CLIENT) {
        net_client(dt, now);
        if (s_state != ST_WON) {
            return;  // ST_WON: the fireworks below
        }
    }
    if (s_net == NET_HOST) {
        net_host_poll(now);
        if (s_net != NET_HOST) {
            return;
        }
    }
    switch (s_state) {
    case ST_TITLE:
        attract(dt);
        break;
    case ST_SERVE:
        move_paddles(dt);
        s_timer -= dt;
        {
            int c = (int)ceilf(s_timer / 0.5f);
            if (c < s_count && c > 0) {
                s_count = c;
                if (!s_quiet_count) {
                    sfx_play(SFX_BEEP);
                }
            }
        }
        if (s_timer <= 0) {
            s_state = ST_PLAY;
            s_ball.vx = s_serve_dir * SERVE_V * COURT_K;
            s_ball.vy = frand(-120, 120);
            duel_log_ball();
            if (s_serve_dir > 0) {
                s_cthink = LEVELS[s_level].react;
                s_cplanned = false;
                s_creplan = LEVELS[s_level].replan;
            }
            sfx_play(SFX_GO);
        }
        break;
    case ST_PLAY: {
        float py0 = s_py, cy0 = s_cy;
        move_paddles(dt);
        s_acc += dt;
        int n = (int)(s_acc / STEP), i = 0;
        while (s_acc >= STEP && s_state == ST_PLAY) {
            s_acc -= STEP;
            i++;
            float a = n > 0 ? (float)i / n : 1.0f;
            s_step_py = py0 + (s_py - py0) * a;
            s_step_cy = cy0 + (s_cy - cy0) * a;
            play_step(now);
        }
        trail_push();
        break;
    }
    case ST_POINT:
        move_paddles(dt);
        s_timer -= dt;
        if (s_timer <= 0) {
            start_serve(s_serve_dir);
        }
        break;
    case ST_WON:
        // fireworks
        s_confetti -= dt;
        if (s_confetti <= 0) {
            s_confetti = 0.28f;
            const level_t *L = s_two ? (s_winner ? &P2 : &P1) : &LEVELS[(int)(esp_random() % N_LEVELS)];
            spawn(frand(60, SCR_W - 60), frand(30, SCR_H - 30), 22, 60, 260, L->r, L->g, L->b);
        }
        break;
    case ST_LOST:
    case ST_LINK:
        break;
    }
    if (s_net == NET_HOST) {
        net_host_send();
    }
}

// ---------------------------------------------------------------- drawing

// A small label in the anti-aliased MF_LABEL face (capitals of about 11 px), y is its top: the size-1 pixel font (7 px)
// is too small to read. lbl_in centres it in the band x .. x+w.
static void lbl(int x, int y, const char *s, uint16_t c)
{
    mf_text(&MF_LABEL, x, y + 12, s, c, 255, 0);
}

static void lbl_in(int x, int w, int y, const char *s, uint16_t c)
{
    mf_text_c(&MF_LABEL, x + w / 2, y + 12, s, c, 255, 0);
}

static int lbl_w(const char *s)
{
    return mf_width(&MF_LABEL, s, 0);
}

// The small text of the shared code: MF_LABEL (MF_SMALL when small is true); the Tab5: the pixel font, size 2
static void sm_in(int x, int w, int y, const char *s, uint16_t c, bool small)
{
#if BOARD_UI_TABLET
    (void)small;
    gfx_text_center_in(x, w, y, s, 2, c);
#else
    if (small) {
        mf_text_c(&MF_SMALL, x + w / 2, y + 10, s, c, 255, 0);
    } else {
        lbl_in(x, w, y, s, c);
    }
#endif
}

static void sm(int x, int y, const char *s, uint16_t c)
{
#if BOARD_UI_TABLET
    gfx_text(x, y, s, 2, c);
#else
    lbl(x, y, s, c);
#endif
}

static int sm_w(const char *s)
{
#if BOARD_UI_TABLET
    return gfx_text_width(s, 2);
#else
    return lbl_w(s);
#endif
}

static void draw_background(void)
{
    int f = (int)(s_flash * 60);
    uint8_t fr = 0, fg = 0, fb = 0;
    if (f > 0) {
        if (s_flash_side == 0) {
            fr = 10;
            fg = (uint8_t)(f * 3 / 4);
            fb = (uint8_t)f;
        } else {
            const level_t *L = rival();
            fr = (uint8_t)(L->r * f / 255);
            fg = (uint8_t)(L->g * f / 255);
            fb = (uint8_t)(L->b * f / 255);
        }
    }
    gfx_fill(rgb((uint8_t)(6 + fr), (uint8_t)(5 + fg), (uint8_t)(20 + fb)));
    // neon grid: lines across, and dots on the lines. A full-width line costs much
    // time in landscape (each of its pixels is in a different row of the frame buffer).
    uint16_t grid = rgb(22, 18, 58), dot = rgb(60, 44, 130);
    for (int x = 0; x < SCR_W; x += 40) {
        gfx_fill_rect(x, TOP, 1, BOT - TOP, grid);
        for (int y = TOP + 26; y < BOT; y += 26) {
            gfx_fill_rect(x - 1, y - 1, 3, 3, dot);
        }
    }
    // walls: a dark band with a bright edge
    gfx_fill_rect(0, 0, SCR_W, TOP - 2, rgb(24, 12, 60));
    gfx_fill_rect(0, TOP - 2, SCR_W, 1, rgb(90, 60, 220));
    gfx_fill_rect(0, TOP - 1, SCR_W, 1, rgb(170, 140, 255));
    gfx_fill_rect(0, BOT + 2, SCR_W, SCR_H - BOT - 2, rgb(24, 12, 60));
    gfx_fill_rect(0, BOT + 1, SCR_W, 1, rgb(90, 60, 220));
    gfx_fill_rect(0, BOT, SCR_W, 1, rgb(170, 140, 255));
}

static void draw_scores(void)
{
    char buf[4];
#if BOARD_BAR_SCREEN
    const int y = 47;
#else
    const int y = MID_Y - TS(11) * 7 / 2;  // the digits are 77 px high: in the middle of the court
#endif
    snprintf(buf, sizeof(buf), "%d", s_score[0]);
    gfx_text_center_in(0, SCR_W / 2, y, buf, TS(11), rgb(18, 44, 70));
    snprintf(buf, sizeof(buf), "%d", s_score[1]);
    gfx_text_center_in(SCR_W / 2, SCR_W / 2, y, buf, TS(11), rival_col(70));
}

static void draw_center_line(void)
{
    for (int y = TOP + 3; y < BOT - 4; y += 16) {
        gfx_fill_rect(SCR_W / 2 - 1 + s_ox, y + s_oy, 2, 8, rgb(60, 70, 140));
    }
}

static void draw_net_button(int64_t now)
{
    gfx_fill_rect(NET_X, NET_Y, NET_W, NET_H, rgb(12, 10, 32));
    gfx_frame_rect(NET_X, NET_Y, NET_W, NET_H, 2, rgb(80, 220, 150));
    // two small boards with radio waves between them
    int cy = NET_Y + NET_H / 2;
    gfx_frame_rect(NET_X + SX(8), cy - SY(9), SX(9), SY(18), 1, rgb(150, 240, 200));
    gfx_frame_rect(NET_X + SX(28), cy - SY(9), SX(9), SY(18), 1, rgb(150, 240, 200));
    int k = (int)(now / 200) % 3;
    gfx_fill_rect(NET_X + SX(19 + k * 2), cy - 1, 2, 2, rgb(120, 255, 170));
    gfx_text(NET_X + SX(46), cy - TS(2) * 7 / 2, "2 BOARDS", TS(2), rgb(255, 255, 255));
}

static void draw_lost(int64_t now)
{
    if (s_lost_at && now - s_lost_at < 3000) {
        gfx_fill_rect(0, 0, SCR_W, SY(11) + 4, rgb(60, 10, 20));
        sm_in(0, SCR_W, 2, "THE OTHER BOARD IS GONE", rgb(255, 160, 160), false);
    }
}

// 2 BOARDS: look for the other board
static void draw_lobby(int64_t now)
{
    draw_background();
    if (net2_lobby_choosing()) {
        net2_draw_lobby("PONG");  // FRIENDS: which friend
        return;
    }
    float t = (now % 1500) / 1500.0f;
    for (int i = 0; i < 3; i++) {
        float r = fmodf(t + i / 3.0f, 1.0f);
        int rr = 10 + (int)(r * (BOARD_BAR_SCREEN ? 80 : SY(100)));
        int v = (int)(160 * (1 - r));
        for (int a = 0; a < 48; a++) {
            float an = a * TAU / 48;
            gfx_fill_rect(SCR_W / 2 + (int)(fcos(an) * rr), MID_Y + (int)(fsin(an) * rr), 2, 2,
                          rgb(0, (uint8_t)v, (uint8_t)(v / 2)));
        }
    }
    char buf[48];
#if BOARD_BAR_SCREEN
    gfx_text_center(14, "2 BOARDS", 4, rgb(120, 240, 170));
    sm_in(0, SCR_W, 54, "OPEN PONG ON THE OTHER BOARD AND TAP 2 BOARDS", rgb(220, 230, 255), false);
    int y = 76;
#else
    gfx_text_center(SY(24), "2 BOARDS", TS(4), rgb(120, 240, 170));
    sm_in(0, SCR_W, SY(62), "OPEN PONG ON THE OTHER BOARD", rgb(220, 230, 255), false);
    sm_in(0, SCR_W, SY(77), "AND TAP 2 BOARDS THERE", rgb(220, 230, 255), false);
    int y = SY(104);
#endif
    if (s_link_fail) {
        gfx_text_center(y, "THE RADIO DID NOT START", TS(2), rgb(255, 120, 120));
    } else {
        int dots = (int)(now / 400) % 4;
        snprintf(buf, sizeof(buf), "LOOKING%.*s", dots, "...");
        gfx_text_center(y, buf, TS(2), rgb(255, 255, 255));
        snprintf(buf, sizeof(buf), "CHANNEL %d", link_channel());
        sm_in(0, SCR_W, y + SY(22), buf, rgb(150, 160, 210), false);
    }
    sm_in(0, SCR_W, SCR_H - SY(36), "NOT FOUND? BOTH BOARDS ON ONE WIFI", rgb(150, 160, 200), false);
    sm_in(0, SCR_W, SCR_H - SY(20), "TAP TO STOP", rgb(255, 210, 120), false);
}

// a paddle with a glow; hot = 0..1 after a hit
static void draw_paddle(int x, float cy, uint8_t r, uint8_t g, uint8_t b, float hot)
{
    int ph = (int)(s_ph + 0.5f);
    int y = (int)cy - ph / 2 + s_oy;
    x += s_ox;
    int gw = 5 + (int)(hot * 4);
    int k1 = 36 + (int)(hot * 50), k2 = 80 + (int)(hot * 60);
    gfx_fill_rect(x - gw, y - gw + 2, PW + 2 * gw, ph + 2 * gw - 4,
                  rgb((uint8_t)(r * k1 / 256), (uint8_t)(g * k1 / 256), (uint8_t)(b * k1 / 256)));
    gfx_fill_rect(x - 3, y - 2, PW + 6, ph + 4,
                  rgb((uint8_t)(r * k2 / 256), (uint8_t)(g * k2 / 256), (uint8_t)(b * k2 / 256)));
    gfx_fill_rect(x, y, PW, ph, rgb(r, g, b));
    uint8_t wr = (uint8_t)((r + 255 * 2) / 3), wg = (uint8_t)((g + 255 * 2) / 3), wb = (uint8_t)((b + 255 * 2) / 3);
    gfx_fill_rect(x + 2, y + 3, PW - 4, ph - 6, rgb(wr, wg, wb));
}

static void draw_ball(bool dim)
{
    // the trail: old points are small and dark
    for (int i = N_TRAIL - 1; i >= 1; i--) {
        int k = 256 * (N_TRAIL - i) / N_TRAIL;
        if (dim) {
            k /= 3;
        }
        int rad = 1 + (BR - 1) * (N_TRAIL - i) / N_TRAIL;
        uint16_t c;
        if (s_tsmash[i]) {
            // flame: yellow, orange, red
            int t = i * 3 / N_TRAIL;
            c = t == 0 ? rgb(255, (uint8_t)(200 * k / 256 + 40), 60)
                       : (t == 1 ? rgb((uint8_t)(255 * k / 256 + 40), (uint8_t)(100 * k / 256), 10)
                                 : rgb((uint8_t)(200 * k / 256 + 30), (uint8_t)(20 * k / 256), 0));
        } else {
            c = rgb((uint8_t)(60 * k / 256), (uint8_t)(200 * k / 256), (uint8_t)(255 * k / 256));
        }
        gfx_fill_circle((int)s_tx[i] + s_ox, (int)s_ty[i] + s_oy, rad, c);
    }
    int bx = (int)s_ball.x + s_ox, by = (int)s_ball.y + s_oy;
    if (dim) {
        gfx_fill_circle(bx, by, BR, rgb(70, 90, 120));
        return;
    }
    gfx_fill_circle(bx, by, BR + 4, s_smash ? rgb(90, 30, 0) : rgb(10, 50, 70));
    gfx_fill_circle(bx, by, BR + 2, s_smash ? rgb(230, 110, 20) : rgb(40, 150, 200));
    gfx_fill_circle(bx, by, BR, s_smash ? rgb(255, 230, 120) : rgb(235, 250, 255));
    // spin: two dots that turn round the ball
    if (fabsf(s_ball.spin) > 60) {
        for (int k = 0; k < 2; k++) {
            float a = s_spin_ang + k * 3.14159f;
            gfx_fill_rect(bx + (int)(fcos(a) * 9) - 1, by + (int)(fsin(a) * 9) - 1, 3, 3, rgb(255, 120, 230));
        }
    }
}

static void draw_parts(void)
{
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        int k = (int)(p->life * 256);
        gfx_fill_rect((int)p->x + s_ox, (int)p->y + s_oy, p->size, p->size,
                      rgb((uint8_t)(p->r * k / 256), (uint8_t)(p->g * k / 256), (uint8_t)(p->b * k / 256)));
    }
}

static void draw_hud(int64_t now)
{
    const level_t *L = rival();
    sm(P_X + PW + 10, TOP + 3, s_two && s_net == NET_OFF ? P1.name : "YOU", rgb(40, 150, 180));
    sm(C_X - 10 - sm_w(L->name), TOP + 3, L->name, rival_col(160));
    if (s_two && s_net == NET_OFF && s_state == ST_SERVE && s_score[0] + s_score[1] == 0) {
        // the first serve of a 2 PLAYERS match: where each player puts a finger
#if BOARD_BAR_SCREEN
        sm_in(0, SCR_W / 2, 28, "A FINGER ON THIS HALF", rgb(120, 240, 255), false);
        sm_in(SCR_W / 2, SCR_W / 2, 28, "A FINGER ON THIS HALF", rgb(255, 140, 200), false);
#else
        // (the names LEFT and RIGHT are above it)
        sm_in(0, SCR_W / 2, SY(30), "A FINGER HERE", rgb(120, 240, 255), false);
        sm_in(SCR_W / 2, SCR_W / 2, SY(30), "A FINGER HERE", rgb(255, 140, 200), false);
#endif
    }
    char buf[24];
    if (s_state == ST_PLAY && s_rally >= 3) {
        snprintf(buf, sizeof(buf), "RALLY %d", s_rally);
        sm_in(0, SCR_W, BOT - SY(14), buf, s_rally >= 10 ? rgb(255, 220, 60) : rgb(140, 150, 210), false);
    }
    if (s_smash_txt > 0) {
        uint16_t c = ((now / 80) & 1) ? rgb(255, 230, 80) : rgb(255, 110, 20);
        int x = s_ball.vx > 0 ? P_X + PW + 30 : C_X - 30 - gfx_text_width("SMASH!", TS(3));
#if BOARD_BAR_SCREEN
        gfx_text(x, 70, "SMASH!", 3, c);
#else
        gfx_text(x, MID_Y - TS(3) * 7 / 2, "SMASH!", TS(3), c);
#endif
    }
    if (s_state == ST_SERVE && s_count >= 1 && s_count <= 3) {
        snprintf(buf, sizeof(buf), "%d", s_count);
        float t = s_timer - (s_count - 1) * 0.5f;  // 0.5 .. 0
        int sc = TS(5 + (int)(t * 4));
        gfx_text_center(MID_Y - sc * 7 / 2, buf, sc, rgb(255, 255, 255));
    }
}

static void draw_avatar(int x, int y, int l, int64_t now)
{
#define A(v) ((v) * AVK)  // (the Tab5: 2 times bigger)
    const level_t *L = &LEVELS[l];
    gfx_fill_rect(x - A(5), y - A(5), A(26), A(58), lvl_col(l, 50));
    gfx_fill_rect(x - A(2), y - A(2), A(20), A(52), lvl_col(l, 110));
    gfx_fill_rect(x, y, A(16), A(48), rgb(L->r, L->g, L->b));
    // eyes that look at the ball, and a mouth that is less happy for the strong ones
    int look = (int)(fsin(now * 0.002f) * 2);
    gfx_fill_rect(x + A(3), y + A(10), A(4), A(6), rgb(255, 255, 255));
    gfx_fill_rect(x + A(10), y + A(10), A(4), A(6), rgb(255, 255, 255));
    gfx_fill_rect(x + A(4 + look / 2), y + A(12), A(2), A(3), rgb(0, 0, 0));
    gfx_fill_rect(x + A(11 + look / 2), y + A(12), A(2), A(3), rgb(0, 0, 0));
    if (l == 0) {
        // PIP: pink cheeks
        gfx_fill_rect(x + A(1), y + A(19), A(3), A(2), rgb(255, 120, 170));
        gfx_fill_rect(x + A(12), y + A(19), A(3), A(2), rgb(255, 120, 170));
    }
    if (l >= 4) {
        // angry eyebrows
        gfx_fill_rect(x + A(2), y + A(7), A(5), A(2), rgb(0, 0, 0));
        gfx_fill_rect(x + A(10), y + A(7), A(5), A(2), rgb(0, 0, 0));
    }
    if (l == N_LEVELS - 1) {
        // VOID: red eyes that glow
        gfx_fill_rect(x + A(4 + look / 2), y + A(12), A(2), A(3), rgb(255, 30, 40));
        gfx_fill_rect(x + A(11 + look / 2), y + A(12), A(2), A(3), rgb(255, 30, 40));
    }
    int m = 3 - l;  // +3 = smile .. -3 = frown
    for (int i = 0; i < 8; i++) {
        int d = i < 4 ? i : 7 - i;
        gfx_fill_rect(x + A(4 + i), y + A(26 + d * m / 2), A(1), A(2), rgb(0, 0, 0));
    }
#undef A
}

#if BOARD_BAR_SCREEN
static void draw_title(int64_t now)
{
    draw_background();
    // the demo game behind, dark
    draw_paddle(TITLE_PX, s_py, 20, 70, 90, 0);
    draw_paddle(TITLE_CX, s_cy, (uint8_t)(LEVELS[s_level].r / 3), (uint8_t)(LEVELS[s_level].g / 3),
                (uint8_t)(LEVELS[s_level].b / 3), 0);
    draw_ball(true);

    // title with a glow that pulses
    int pulse = (int)(fsin(s_title_t * 3) * 40);
    gfx_text(44, 16, "NEON", 3, rgb(255, (uint8_t)(60 + pulse / 2), 200));
    gfx_text(47, 43, "PONG", 7, rgb(10, 40, 90));
    gfx_text(44, 40, "PONG", 7, rgb((uint8_t)(40 + pulse), (uint8_t)(200 + pulse / 2), 255));
    lbl(44, 94, "A FINGER ON THE LEFT", rgb(200, 210, 240));
    lbl(44, 108, "SWING: SPIN, SMASH", rgb(200, 210, 240));
    char buf[48];
    if (s_champ > 0) {
        snprintf(buf, sizeof(buf), "CHAMPION X%lu", (unsigned long)s_champ);
        lbl(128, 18, buf, rgb(255, 215, 60));
    }
    draw_net_button(now);
    draw_lost(now);

    // the opponent card
    const level_t *L = &LEVELS[s_level];
    gfx_fill_rect(CARD_X, CARD_Y, CARD_W, CARD_H, rgb(12, 10, 32));
    gfx_frame_rect(CARD_X, CARD_Y, CARD_W, CARD_H, 2, lvl_col(s_level, 220));
    snprintf(buf, sizeof(buf), "1 PLAYER - OPPONENT %d OF %d", s_level + 1, N_LEVELS);
    lbl_in(CARD_X, CARD_W, CARD_Y + 5, buf, rgb(160, 170, 210));
    draw_avatar(CARD_X + 64, CARD_Y + 28, s_level, now);
    gfx_text(CARD_X + 100, CARD_Y + 36, L->name, 4, rgb(L->r, L->g, L->b));
    for (int i = 0; i < N_LEVELS; i++) {
        gfx_fill_rect(CARD_X + 100 + i * 16, CARD_Y + 72, 12, 6,
                      i <= s_level ? lvl_col(s_level, 256) : rgb(40, 40, 70));
    }
    snprintf(buf, sizeof(buf), "BEST RALLY %lu", (unsigned long)s_best);
    lbl_in(CARD_X, CARD_W, CARD_Y + 90, buf, rgb(255, 220, 60));
    if (s_open > 0) {
        lbl_in(CARD_X, CARD_W, CARD_Y + 108, "TAP < > TO CHOOSE", rgb(140, 150, 190));
    }
    if (s_level > 0) {
        gfx_text(CARD_X + 10, CARD_Y + 52, "<", 3, rgb(255, 255, 255));
    }
    if (s_level < s_open) {
        gfx_text(CARD_X + CARD_W - 25, CARD_Y + 52, ">", 3, rgb(255, 255, 255));
    }
    if (((now / 450) & 1) == 0) {
        gfx_text_center_in(CARD_X, CARD_W, CARD_Y + CARD_H + 8, "TAP TO PLAY", 2, rgb(255, 255, 255));
    }

    // the 2 PLAYERS card: a cyan paddle and a pink paddle
    gfx_fill_rect(TWO_X, CARD_Y, TWO_W, CARD_H, rgb(12, 10, 32));
    gfx_frame_rect(TWO_X, CARD_Y, TWO_W / 2, CARD_H, 2, duo_color(0, 200));
    gfx_frame_rect(TWO_X + TWO_W / 2, CARD_Y, TWO_W - TWO_W / 2, CARD_H, 2, duo_color(1, 200));
    gfx_fill_rect(TWO_X + TWO_W / 2 - 2, CARD_Y + 2, 4, CARD_H - 4, rgb(12, 10, 32));
    lbl_in(TWO_X, TWO_W, CARD_Y + 3, "2 PLAYERS", rgb(160, 170, 210));
    int bob = (int)(fsin(s_title_t * 4) * 6);
    draw_paddle(TWO_X + 18, CARD_Y + 48 + bob, P1.r, P1.g, P1.b, 0);
    draw_paddle(TWO_X + TWO_W - 18 - PW, CARD_Y + 48 - bob, P2.r, P2.g, P2.b, 0);
    gfx_text_center_in(TWO_X, TWO_W, CARD_Y + 40, "VS", 2, rgb(255, 255, 255));
    lbl(TWO_X + 8, CARD_Y + 76, "LEFT", duo_color(0, 255));
    lbl(TWO_X + TWO_W - 8 - lbl_w("RIGHT"), CARD_Y + 76, "RIGHT", duo_color(1, 255));
    if (input_multitouch()) {
        lbl_in(TWO_X, TWO_W, CARD_Y + 94, "ONE FINGER", rgb(200, 210, 240));
        lbl_in(TWO_X, TWO_W, CARD_Y + 108, "ON EACH HALF", rgb(200, 210, 240));
    } else {
        // the panel has not shown two fingers at once yet: it may see only one
        lbl_in(TWO_X, TWO_W, CARD_Y + 90, "LIFT A FINGER", rgb(255, 210, 120));
        lbl_in(TWO_X, TWO_W, CARD_Y + 103, "WHEN THE BALL", rgb(255, 210, 120));
        lbl_in(TWO_X, TWO_W, CARD_Y + 116, "GOES AWAY", rgb(255, 210, 120));
    }
    if (((now / 450) & 1) == 0) {
        gfx_text_center_in(TWO_X, TWO_W, CARD_Y + CARD_H + 8, "TAP HERE", 2, rgb(255, 255, 255));
    }
}

// 2 PLAYERS: the winner, the score and the longest rally
static void draw_end_two(int64_t now)
{
    draw_background();
    draw_parts();
    const level_t *W = s_winner ? rival() : s_net >= NET_HOST ? &NETME : &P1;
    // the paddle of the winner glows at its side, the other one is dark
    float glow = 0.5f + 0.5f * fsin(s_title_t * 6);
    draw_paddle(P_X, MID_Y, s_winner ? 20 : 40, s_winner ? 70 : 230, s_winner ? 90 : 255, s_winner ? 0 : glow);
    draw_paddle(C_X, MID_Y, s_winner ? P2.r : 90, s_winner ? P2.g : 20, s_winner ? P2.b : 56, s_winner ? glow : 0);
    char buf[32];
    snprintf(buf, sizeof(buf), W == &NETME ? "%s WIN!" : "%s WINS!", W->name);
    int bounce = (int)(fabsf(fsin(s_title_t * 5)) * 4);
    gfx_text_center(22 - bounce, buf, 6, rgb(40, 20, 60));
    gfx_text_center(19 - bounce, buf, 6, rgb(W->r, W->g, W->b));
    // the score in the colours of the two players
    char a[4], b[4];
    snprintf(a, sizeof(a), "%d", s_score[0]);
    snprintf(b, sizeof(b), "%d", s_score[1]);
    int wa = gfx_text_width(a, 4), wd = gfx_text_width("-", 4);
    int x = SCR_W / 2 - wd / 2 - 16 - wa;
    gfx_text(x, 74, a, 4, rgb(P1.r, P1.g, P1.b));
    gfx_text(SCR_W / 2 - wd / 2, 74, "-", 4, rgb(255, 255, 255));
    gfx_text(SCR_W / 2 + wd / 2 + 16, 74, b, 4, rgb(P2.r, P2.g, P2.b));
    snprintf(buf, sizeof(buf), "LONGEST RALLY %d", s_match_best);
    gfx_text_center(108, buf, 2, rgb(255, 220, 60));
    if (now - s_end_at > 800 && ((now / 450) & 1) == 0) {
        gfx_text_center(132, s_net >= NET_HOST ? "TAP TO PLAY AGAIN" : "TAP TO CHOOSE A GAME", 2, rgb(220, 230, 255));
    }
}

static void draw_end(int64_t now)
{
    if (s_two) {
        draw_end_two(now);
        return;
    }
    draw_background();
    draw_parts();
    const level_t *L = &LEVELS[s_level];
    char buf[32];
    if (s_state == ST_WON) {
        bool champ = s_level == N_LEVELS - 1;
        const char *t = champ ? "CHAMPION!" : "YOU WIN!";
        uint16_t c = hsv((int)(s_title_t * 200) % 360, 200, 255);
        gfx_text_center(22, t, 6, rgb(40, 20, 60));
        gfx_text_center(19, t, 6, c);
        snprintf(buf, sizeof(buf), "%d - %d  AGAINST %s", s_score[0], s_score[1], L->name);
        gfx_text_center(72, buf, 2, rgb(255, 255, 255));
        if (!champ) {
            snprintf(buf, sizeof(buf), "NEXT: %s", LEVELS[s_level + 1].name);
            gfx_text_center(92, buf, 3, lvl_col(s_level + 1, 256));
        } else {
            gfx_text_center(94, "NOBODY CAN STOP YOU", 2, rgb(255, 215, 60));
        }
    } else {
        gfx_text_center(22, "YOU LOSE", 6, rgb(60, 10, 20));
        gfx_text_center(19, "YOU LOSE", 6, lvl_col(s_level, 256));
        snprintf(buf, sizeof(buf), "%s WINS %d - %d", L->name, s_score[1], s_score[0]);
        gfx_text_center(76, buf, 2, rgb(255, 255, 255));
        draw_avatar(112, 16, s_level, now);  // (at the left of YOU LOSE: no text on it)
    }
    if (s_new_best) {
        snprintf(buf, sizeof(buf), "NEW BEST RALLY %lu", (unsigned long)s_best);
        gfx_text_center(120, buf, 2, rgb(255, 220, 60));
    }
    if (now - s_end_at > 800 && ((now / 450) & 1) == 0) {
        gfx_text_center(144, s_state == ST_WON ? "TAP FOR THE NEXT ONE" : "TAP FOR THE TITLE", 2, rgb(220, 230, 255));
    }
}

#else
// ---- CoreS3 (320 x 240): the title at the top, the 2 PLAYERS card at the left and
// the opponent card at the right; the end screens with smaller text

static void draw_title(int64_t now)
{
    draw_background();
    // the demo game behind, dark
    draw_paddle(TITLE_PX, s_py, 20, 70, 90, 0);
    draw_paddle(TITLE_CX, s_cy, (uint8_t)(LEVELS[s_level].r / 3), (uint8_t)(LEVELS[s_level].g / 3),
                (uint8_t)(LEVELS[s_level].b / 3), 0);
    draw_ball(true);

    // title with a glow that pulses, and the help at its right
    int pulse = (int)(fsin(s_title_t * 3) * 40);
    gfx_text(SX(14) + T_DX, SY(8) + T_DY, "NEON", TS(3), rgb(255, (uint8_t)(60 + pulse / 2), 200));
    gfx_text(SX(17) + T_DX, SY(35) + T_DY, "PONG", TS(6), rgb(10, 40, 90));
    gfx_text(SX(14) + T_DX, SY(32) + T_DY, "PONG", TS(6), rgb((uint8_t)(40 + pulse), (uint8_t)(200 + pulse / 2), 255));
#if BOARD_UI_TABLET
    const int hy = 4, hd = 17;  // (the Tab5: more space between the lines of the help)
    gfx_text(SX(166), hy, "MOVE A FINGER ON THE LEFT", TS(1), rgb(200, 210, 240));
    gfx_text(SX(166), hy + hd, "SWING: SPIN AND SMASH", TS(1), rgb(200, 210, 240));
    gfx_text(SX(166), hy + 2 * hd, "FIRST TO 7 POINTS WINS", TS(1), rgb(200, 210, 240));
#else
    // (MF_LABEL: two lines fit over the 2 BOARDS button)
    lbl(166 - T_DX, 6 + T_DY, "FINGER ON THE LEFT", rgb(200, 210, 240));
    lbl(166 - T_DX, 20 + T_DY, "SWING: SPIN, SMASH", rgb(200, 210, 240));
#endif
    char buf[48];
    draw_net_button(now);
    draw_lost(now);

    // the opponent card
    const level_t *L = &LEVELS[s_level];
    gfx_fill_rect(CARD_X, CARD_Y, CARD_W, CARD_H, rgb(12, 10, 32));
    gfx_frame_rect(CARD_X, CARD_Y, CARD_W, CARD_H, 2, lvl_col(s_level, 220));
#if BOARD_UI_TABLET
    snprintf(buf, sizeof(buf), "1 PLAYER - OPPONENT %d OF %d", s_level + 1, N_LEVELS);
#else
    snprintf(buf, sizeof(buf), "OPPONENT %d OF %d", s_level + 1, N_LEVELS);
#endif
    sm_in(CARD_X, CARD_W, CARD_Y + SY(4), buf, rgb(160, 170, 210), false);
#if BOARD_UI_TABLET
    // the Tab5: the avatar is 2 times bigger, so it goes to the left and up, and the two lines below go down
    const int av_x = 60, av_y = 37, best_y = 144, pick_y = 160;
#else
    const int av_x = 44, av_y = 26, best_y = 86, pick_y = 102;
#endif
    draw_avatar(CARD_X + av_x, CARD_Y + av_y, s_level, now);
    gfx_text(CARD_X + SX(72), CARD_Y + SY(32), L->name, TS(3), rgb(L->r, L->g, L->b));
    for (int i = 0; i < N_LEVELS; i++) {
        gfx_fill_rect(CARD_X + SX(72 + i * 12), CARD_Y + SY(60), SX(10), SY(5),
                      i <= s_level ? lvl_col(s_level, 256) : rgb(40, 40, 70));
    }
    if (s_champ > 0) {
        snprintf(buf, sizeof(buf), "BEST %lu  CHAMPION X%lu", (unsigned long)s_best, (unsigned long)s_champ);
    } else {
        snprintf(buf, sizeof(buf), "BEST RALLY %lu", (unsigned long)s_best);
    }
    sm_in(CARD_X, CARD_W, CARD_Y + best_y - 2, buf, rgb(255, 220, 60), false);
    if (s_open > 0) {
        sm_in(CARD_X, CARD_W, CARD_Y + pick_y, "TAP < > TO CHOOSE", rgb(140, 150, 190), false);
    }
    if (s_level > 0) {
        gfx_text(CARD_X + SX(10), CARD_Y + SY(44), "<", TS(3), rgb(255, 255, 255));
    }
    if (s_level < s_open) {
        gfx_text(CARD_X + CARD_W - SX(25), CARD_Y + SY(44), ">", TS(3), rgb(255, 255, 255));
    }
    if (((now / 450) & 1) == 0) {
        gfx_text_center_in(CARD_X, CARD_W, CARD_Y + CARD_H + SY(8), "TAP TO PLAY", TS(2), rgb(255, 255, 255));
    }

    // the 2 PLAYERS card: a cyan paddle and a pink paddle
    gfx_fill_rect(TWO_X, CARD_Y, TWO_W, CARD_H, rgb(12, 10, 32));
    gfx_frame_rect(TWO_X, CARD_Y, TWO_W / 2, CARD_H, 2, duo_color(0, 200));
    gfx_frame_rect(TWO_X + TWO_W / 2, CARD_Y, TWO_W - TWO_W / 2, CARD_H, 2, duo_color(1, 200));
    gfx_fill_rect(TWO_X + TWO_W / 2 - 2, CARD_Y + 2, 4, CARD_H - 4, rgb(12, 10, 32));
    sm_in(TWO_X, TWO_W, CARD_Y + SY(4), "2 PLAYERS", rgb(160, 170, 210), false);
    int bob = (int)(fsin(s_title_t * 4) * 6);
    draw_paddle(TWO_X + SX(16), CARD_Y + SY(44) + bob, P1.r, P1.g, P1.b, 0);
    draw_paddle(TWO_X + TWO_W - SX(16) - PW, CARD_Y + SY(44) - bob, P2.r, P2.g, P2.b, 0);
    gfx_text_center_in(TWO_X, TWO_W, CARD_Y + SY(38), "VS", TS(2), rgb(255, 255, 255));
    sm(TWO_X + SX(6), CARD_Y + SY(76), "LEFT", duo_color(0, 255));
    sm(TWO_X + TWO_W - SX(6) - sm_w("RIGHT"), CARD_Y + SY(76), "RIGHT", duo_color(1, 255));
    if (input_multitouch()) {
        sm_in(TWO_X, TWO_W, CARD_Y + SY(90), "A FINGER", rgb(200, 210, 240), false);
        sm_in(TWO_X, TWO_W, CARD_Y + SY(103), "EACH SIDE", rgb(200, 210, 240), false);
    } else {
        // the panel has not shown two fingers at once yet: it may see only one (MF_SMALL: 3 lines fit)
        sm_in(TWO_X, TWO_W, CARD_Y + SY(88), "LIFT YOUR FINGER", rgb(255, 210, 120), true);
        sm_in(TWO_X, TWO_W, CARD_Y + SY(98), "WHEN THE BALL", rgb(255, 210, 120), true);
        sm_in(TWO_X, TWO_W, CARD_Y + SY(108), "GOES AWAY", rgb(255, 210, 120), true);
    }
    if (((now / 450) & 1) == 0) {
        gfx_text_center_in(TWO_X, TWO_W, CARD_Y + CARD_H + SY(8), "TAP HERE", TS(2), rgb(255, 255, 255));
    }
}

// 2 PLAYERS: the winner, the score and the longest rally
static void draw_end_two(int64_t now)
{
    draw_background();
    draw_parts();
    const level_t *W = s_winner ? rival() : s_net >= NET_HOST ? &NETME : &P1;
    // the paddle of the winner glows at its side, the other one is dark
    float glow = 0.5f + 0.5f * fsin(s_title_t * 6);
    draw_paddle(P_X, MID_Y, s_winner ? 20 : 40, s_winner ? 70 : 230, s_winner ? 90 : 255, s_winner ? 0 : glow);
    draw_paddle(C_X, MID_Y, s_winner ? P2.r : 90, s_winner ? P2.g : 20, s_winner ? P2.b : 56, s_winner ? glow : 0);
    char buf[32];
    snprintf(buf, sizeof(buf), W == &NETME ? "%s WIN!" : "%s WINS!", W->name);
    int bounce = (int)(fabsf(fsin(s_title_t * 5)) * 4);
    gfx_text_center(SY(36) - bounce, buf, TS(4), rgb(40, 20, 60));
    gfx_text_center(SY(33) - bounce, buf, TS(4), rgb(W->r, W->g, W->b));
    // the score in the colours of the two players
    char a[4], b[4];
    snprintf(a, sizeof(a), "%d", s_score[0]);
    snprintf(b, sizeof(b), "%d", s_score[1]);
    int wa = gfx_text_width(a, TS(4)), wd = gfx_text_width("-", TS(4));
    int x = SCR_W / 2 - wd / 2 - SX(16) - wa;
    gfx_text(x, SY(92), a, TS(4), rgb(P1.r, P1.g, P1.b));
    gfx_text(SCR_W / 2 - wd / 2, SY(92), "-", TS(4), rgb(255, 255, 255));
    gfx_text(SCR_W / 2 + wd / 2 + SX(16), SY(92), b, TS(4), rgb(P2.r, P2.g, P2.b));
    snprintf(buf, sizeof(buf), "LONGEST RALLY %d", s_match_best);
    gfx_text_center(SY(140), buf, TS(2), rgb(255, 220, 60));
    if (now - s_end_at > 800 && ((now / 450) & 1) == 0) {
        gfx_text_center(SY(170), s_net >= NET_HOST ? "TAP TO PLAY AGAIN" : "TAP TO CHOOSE A GAME", TS(2),
                        rgb(220, 230, 255));
    }
}

#if BOARD_UI_TABLET
#define END_AV_Y   178  // (the Tab5: the avatar is 2 times bigger)
#define END_BEST_Y 290
#else
#define END_AV_Y   126
#define END_BEST_Y 188
#endif
static void draw_end(int64_t now)
{
    if (s_two) {
        draw_end_two(now);
        return;
    }
    draw_background();
    draw_parts();
    const level_t *L = &LEVELS[s_level];
    char buf[32];
    if (s_state == ST_WON) {
        bool champ = s_level == N_LEVELS - 1;
        const char *t = champ ? "CHAMPION!" : "YOU WIN!";
        int sc = gfx_text_width(t, TS(6)) <= SCR_W - 8 ? TS(6) : TS(5);
        uint16_t c = hsv((int)(s_title_t * 200) % 360, 200, 255);
        gfx_text_center(SY(34), t, sc, rgb(40, 20, 60));
        gfx_text_center(SY(31), t, sc, c);
        snprintf(buf, sizeof(buf), "%d - %d  AGAINST %s", s_score[0], s_score[1], L->name);
        gfx_text_center(SY(96), buf, TS(2), rgb(255, 255, 255));
        if (!champ) {
            snprintf(buf, sizeof(buf), "NEXT: %s", LEVELS[s_level + 1].name);
            gfx_text_center(SY(130), buf, TS(3), lvl_col(s_level + 1, 256));
        } else {
            gfx_text_center(SY(134), "NOBODY CAN STOP YOU", TS(2), rgb(255, 215, 60));
        }
    } else {
        gfx_text_center(SY(34), "YOU LOSE", TS(6), rgb(60, 10, 20));
        gfx_text_center(SY(31), "YOU LOSE", TS(6), lvl_col(s_level, 256));
        snprintf(buf, sizeof(buf), "%s WINS %d - %d", L->name, s_score[1], s_score[0]);
        gfx_text_center(SY(96), buf, TS(2), rgb(255, 255, 255));
        draw_avatar(SCR_W / 2 - 8 * AVK, END_AV_Y, s_level, now);
    }
    if (s_new_best) {
        snprintf(buf, sizeof(buf), "NEW BEST RALLY %lu", (unsigned long)s_best);
        gfx_text_center(END_BEST_Y, buf, TS(2), rgb(255, 220, 60));
    }
    if (now - s_end_at > 800 && ((now / 450) & 1) == 0) {
        gfx_text_center(SY(208), s_state == ST_WON ? "TAP FOR THE NEXT ONE" : "TAP FOR THE TITLE", TS(2),
                        rgb(220, 230, 255));
    }
}
#endif

// A hint in a goal strip at the serve: the thumb rests here and moves up and down.
static void thumb_hint(int cx, uint16_t c)
{
    // (the CoreS3 strip is 44 px: the MF_SMALL face fits in it)
    sm_in(cx - 40, 80, MID_Y - SY(14), "THUMB", c, !BOARD_BAR_SCREEN);
    sm_in(cx - 40, 80, MID_Y + SY(1), "HERE", c, !BOARD_BAR_SCREEN);
    for (int j = 0; j < 5; j++) {
        gfx_fill_rect(cx - j, MID_Y - 26 + j, 2 * j + 1, 1, c);
        gfx_fill_rect(cx - j, MID_Y + 26 - j, 2 * j + 1, 1, c);
    }
}

// The goal strips behind the paddles. They are darker, with a thin line in the colour of
// the side. The ball scores at the end of the screen.
static void draw_goals(void)
{
    gfx_fill_rect(0, TOP, GOAL_W, BOT - TOP, rgb(2, 8, 12));
    gfx_fill_rect(SCR_W - GOAL_W, TOP, GOAL_W, BOT - TOP, rival_col(14));
    gfx_fill_rect(GOAL_W - 1, TOP, 1, BOT - TOP, rgb(30, 110, 130));
    gfx_fill_rect(SCR_W - GOAL_W, TOP, 1, BOT - TOP, rival_col(120));
    if (s_state == ST_SERVE) {
        thumb_hint(GOAL_W / 2, rgb(120, 220, 240));
        if (s_two && s_net == NET_OFF) {
            thumb_hint(SCR_W - GOAL_W / 2, rgb(255, 140, 200));
        }
    }
}

#include "pong_rc.inc"

static void pong_draw(int64_t now);
// the frame (the round panels: the play on the round court, straight on the panel; the other screens in their own
// buffer, then into the circle)
static void pong_render(int64_t now)
{
#if K_RND
    rv_court = s_state == ST_SERVE || s_state == ST_PLAY || s_state == ST_POINT;
    if (rv_court) {
        rc_draw(now);
        return;
    }
    if (!rv_begin()) {
        return;
    }
    pong_draw(now);
    rv_end();
#else
    pong_draw(now);
#endif
}
static void pong_draw(int64_t now)
{
    if (s_state == ST_LINK) {
        draw_lobby(now);
        return;
    }
    if (s_state == ST_TITLE) {
        draw_title(now);
        return;
    }
    if (s_state == ST_WON || s_state == ST_LOST) {
        draw_end(now);
        return;
    }
    draw_background();
    draw_goals();
    draw_scores();
    draw_center_line();
    const level_t *L = rival();
    draw_paddle(P_X, s_py, 40, 230, 255, s_phit);
    draw_paddle(C_X, s_cy, L->r, L->g, L->b, s_chit);
    draw_parts();
    if (s_state != ST_POINT) {
        draw_ball(false);
    }
    draw_hud(now);
}

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// the place of the icon ball at the time t (a loop of 2 s): it goes to the right paddle in 1 s and back in 1 s, and
// it bounces once on a wall on each way (u = the unit: 1/100 of the icon)
static void pong_icon_ball(float t, float x, float y, float u, float *bx, float *by)
{
    float p = fmodf(t, 2.0f), q = p < 1 ? p : 2 - p;
    *bx = x + (19 + 62 * q) * u;
    float v = fmodf(p * 60 + 48, 120);  // (the way along y, folded at the walls 15 .. 75)
    *by = y + (15 + (v < 60 ? v : 120 - v)) * u;
}
static void pong_icon_paddle(float cx, float cy, float u, uint16_t c, uint16_t core, float hit)
{
    tfd_rrect((int)(cx - 6 * u), (int)(cy - 17 * u), (int)(12 * u), (int)(34 * u), (int)(6 * u), c,
              50 + (int)(80 * hit));
    tfd_rrect((int)(cx - 4 * u), (int)(cy - 14.5f * u), (int)(8 * u), (int)(29 * u), (int)(4 * u), c, 256);
    tfd_rrect((int)(cx - 1.4f * u), (int)(cy - 11 * u), (int)(2.8f * u + 1), (int)(22 * u), (int)(1.4f * u), core, 230);
}
// THE ICON: neon pong. The ball flies from paddle to paddle with a trail of light and bounces on the walls; the paddle
// that hits flashes. A loop of 2 s.
static void pong_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f);
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(22, 12, 58), rgb(6, 4, 22));
    for (int k = 1; k < 8; k++) {
        tfd_rect(x + (int)(k * 12.5f * u), y, 1, s, rgb(90, 60, 200), 40);
        tfd_rect(x, y + (int)(k * 12.5f * u), s, 1, rgb(90, 60, 200), 40);
    }
    // the walls (top and bottom) and the dashed middle line
    tfd_rect(x, y + (int)(6 * u), s, (int)(2.4f * u + 1), rgb(190, 160, 255), 256);
    tfd_rect(x, y + s - (int)(8.4f * u) - 1, s, (int)(2.4f * u + 1), rgb(190, 160, 255), 256);
    for (int k = 0; k < 8; k++) {
        tfd_rrect(x + (int)(49 * u), y + (int)((11 + k * 10.5f) * u), (int)(2 * u + 1), (int)(5 * u), 1,
                  rgb(110, 100, 210), 200);
    }
    // the paddles: each one stays near the place of its next hit, and flashes when it hits
    float b0x, b0y, b1x, b1y;
    pong_icon_ball(0, x, y, u, &b0x, &b0y);
    pong_icon_ball(1, x, y, u, &b1x, &b1y);
    float sway = fsin(p * 3.14159f) * 9 * u;
    float hl = p < 0.25f ? 1 - p / 0.25f : p > 1.9f ? (p - 1.9f) / 0.1f : 0;
    float hr = fabsf(p - 1) < 0.25f ? 1 - fabsf(p - 1) / 0.25f : 0;
    float ly = fminf(fmaxf(b0y + sway, y + 26 * u), y + 74 * u), ry = fminf(fmaxf(b1y - sway, y + 26 * u), y + 74 * u);
    pong_icon_paddle(x + 10 * u, ly, u, rgb(40, 230, 255), rgb(220, 255, 255), hl);
    pong_icon_paddle(x + 90 * u, ry, u, rgb(255, 60, 200), rgb(255, 220, 245), hr);
    // the trail of the ball and the ball with its glow
    for (int k = 7; k >= 1; k--) {
        float tx, ty;
        pong_icon_ball(t + 2 - k * 0.035f, x, y, u, &tx, &ty);
        tfd_disc(tx, ty, (5.2f - k * 0.5f) * u, rgb(255, 170 + k * 8, 60), 200 - k * 24);
    }
    float bx, by;
    pong_icon_ball(t, x, y, u, &bx, &by);
    tfd_glow(bx, by, 12 * u, rgb(255, 200, 90), 170);
    tfd_disc(bx, by, 5.2f * u, rgb(255, 236, 160), 256);
    tfd_disc(bx - 1.4f * u, by - 1.4f * u, 2.4f * u, rgb(255, 255, 255), 230);
    // the ring of a hit
    float hr2 = p < 0.3f ? p / 0.3f : fabsf(p - 1) < 0.3f && p >= 1 ? (p - 1) / 0.3f : -1;
    if (hr2 >= 0) {
        bool left = p < 0.5f;
        tfd_ring(left ? x + 14 * u : x + 86 * u, left ? b0y : b1y, (4 + hr2 * 14) * u, 2 * u,
                 left ? rgb(140, 250, 255) : rgb(255, 140, 220), (int)(220 * (1 - hr2)));
    }
    tfd_noclip();
}

const app_t app_pong = {
        .name = "PONG",
        .landscape = true,
        .round = APP_ROUND_HI,  // (a round panel: the court in the circle, pong_rv.inc)
        .needs = 0,             // touch only: a layout for the bar and for 320 x 240
        .init = pong_init,
        .enter = pong_enter,
        .leave = pong_leave,
        .input = pong_input,
        .update = pong_update,
        .render = pong_render,
        .draw_icon = pong_icon,
};
