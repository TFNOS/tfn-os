// PRISM: a colour-switch game on the portrait screen (172 x 640, or 240 x 320 on the CoreS3).
//
// Tap to bounce the ball up. The ball can only pass the part of an obstacle
// that has its own colour. Obstacles: turning rings, double rings, turning
// crosses and moving colour bars. A small colour wheel gives the ball a new
// colour. Stars give points.
//
// CoreS3 (240 x 320): the world is smaller (0.7 of all lengths and speeds), so the
// times (the bounce, the turns) stay the same and the view above the ball is about
// the same part of the gap between two obstacles.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/tunes.h"
#include "tfn/gfx.h"
#include "tfn/mfont.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#if BOARD_ROUND
#include "tfn/kfont.h"
#include "tfn/uikit.h"
#endif

#if BOARD_BAR_SCREEN
#define SCR_W      172
#define SCR_H      640
#define BX         86       // ball x
#define BR         7        // ball radius
#define GRAV       1100.0f  // soft: a tap lifts the ball 73 px
#define TAP_V      400.0f
#define THICK      10  // obstacle thickness
#define RING_R     68  // big rings: room to wait inside for the right colour
#define TWIN_R1    76
#define TWIN_R2    52
#define ARM        58   // cross: the arm length
#define CROSS_DX   46   // cross: the centre, to the side of the ball line
#define BAR_W      86   // colour bars: one colour
#define BAR_P      344  // colour bars: the period of the 4 colours
#define BAR_V      40   // bar speed for each unit of turn speed
#define GAP        330  // between obstacles
#define GAP_TWIN   370  // after a double ring
#define GEN_START  180
#define STAR_DH    40   // bars: the star is above the bars
#define SW_DH      165  // the colour wheel above the obstacle
#define SW_DH_TWIN 185
#define PICK       12  // star and wheel pick-up distance
#define SW_R       10  // colour wheel radius
#define STAR_R     7
#define BALL_ROW   300  // the camera keeps the ball at this row or lower
#define AHEAD      300  // the world is made this far above the screen
#define BEHIND     120  // obstacles this far below the screen go away
#define PART_G     400.0f
#define START_H    60
#elif BOARD_UI_TABLET
// Tab5 (360 x 640): the CoreS3 world x 1.5 (the same times). The view is 2 times the
// CoreS3 view, so the player sees more of the way ahead.
#define SCR_W      360
#define SCR_H      640
#define BX         180
#define BR         8
#define GRAV       1155.0f
#define TAP_V      420.0f
#define THICK      11
#define RING_R     72
#define TWIN_R1    80
#define TWIN_R2    54
#define ARM        62
#define CROSS_DX   48
#define BAR_W      90  // 4 x 90 = the screen width
#define BAR_P      360
#define BAR_V      42
#define GAP        346
#define GAP_TWIN   388
#define GEN_START  189
#define STAR_DH    42
#define SW_DH      174
#define SW_DH_TWIN 195
#define PICK       13
#define SW_R       12
#define STAR_R     8
#define BALL_ROW   420
#define AHEAD      315
#define BEHIND     126
#define PART_G     420.0f
#define START_H    63
#elif BOARD_ROUND
// THE ROUND LAYOUT: the round frame of the panel (app_t.round = APP_ROUND_HI: D = 466 on the AMOLED-1.75C,
// 412 on the Watcher). The ball goes up the vertical middle of the circle (its full height); all lengths and speeds
// are those of the CoreS3, RF = D / 345 times bigger (the same times, the same sizes in mm). A slow ring of the four
// colours is the rim of the circle; the texts use the smooth fonts.
#define RF         (gfx_w / 345.0f)
#define SCR_W      gfx_w
#define SCR_H      gfx_h
#define BX         (gfx_w / 2)
#define BR         ((int)(5 * RF + 0.5f))
#define GRAV       (770.0f * RF)
#define TAP_V      (280.0f * RF)
#define THICK      ((int)(7 * RF + 0.5f))
#define RING_R     ((int)(48 * RF))
#define TWIN_R1    ((int)(53 * RF))
#define TWIN_R2    ((int)(36 * RF))
#define ARM        ((int)(41 * RF))
#define CROSS_DX   ((int)(32 * RF))
#define BAR_W      (gfx_w / 4)  // 4 x BAR_W = the width of the circle
#define BAR_P      (BAR_W * 4)
#define BAR_V      (28 * RF)
#define GAP        (231 * RF)
#define GAP_TWIN   (259 * RF)
#define GEN_START  ((float)gfx_h * 0.66f - GAP)  // (the first ring in the view at the start: 1/3 from the top)
#define STAR_DH    (28 * RF)
#define SW_DH      (116 * RF)
#define SW_DH_TWIN (130 * RF)
#define PICK       (9 * RF)
#define SW_R       ((int)(8 * RF))
#define STAR_R     ((int)(5 * RF))
#define BALL_ROW   (gfx_h * 58 / 100)  // (the camera keeps the ball at this row or lower)
#define AHEAD      (210 * RF)
#define BEHIND     (84 * RF)
#define PART_G     (280.0f * RF)
#define START_H    (42 * RF)
#else
// all lengths and speeds x 0.7: the same times on a smaller screen
#define SCR_W      240
#define SCR_H      320
#define BX         120
#define BR         5
#define GRAV       770.0f
#define TAP_V      280.0f
#define THICK      7
#define RING_R     48
#define TWIN_R1    53
#define TWIN_R2    36
#define ARM        41
#define CROSS_DX   32
#define BAR_W      60  // 4 x 60 = the screen width
#define BAR_P      240
#define BAR_V      28
#define GAP        231
#define GAP_TWIN   259
#define GEN_START  (SCR_H * 66 / 100 - GAP)  // (the first ring in the view at the start: 1/3 from the top)
#define STAR_DH    28
#define SW_DH      116
#define SW_DH_TWIN 130
#define PICK       9
#define SW_R       8
#define STAR_R     5
#define BALL_ROW   196
#define AHEAD      210
#define BEHIND     84
#define PART_G     280.0f
#define START_H    42
#endif
#define STEP   (1.0f / 240.0f)
#define HIT_R  (BR * 0.75f)  // a forgiving hit radius
#define N_OBS  8
#define N_PART 60
#define PI     3.14159265f
#define TAU    6.2831853f

enum {
    O_RING,
    O_TWIN,
    O_CROSS,
    O_BARS
};
typedef struct {
    uint8_t type;
    float h;           // centre height (world, up)
    float rot, speed;  // turning obstacles
    float cx;          // cross centre x
    float off;         // bars offset
    bool star, sw;     // the star and the colour wheel are still there
} obs_t;
typedef struct {
    float x, h, vx, vy, life;
    uint16_t c;
} part_t;
typedef enum {
    ST_TITLE,
    ST_PLAY,
    ST_OVER
} prism_state_t;

static const uint8_t COLS[4][3] = {{40, 220, 245}, {255, 50, 150}, {255, 215, 40}, {145, 80, 255}};
static uint16_t s_col[4], s_dim[4];
static const uint16_t *s_rpal = s_col;  // the colours of draw_ring (the rim of the round layout: s_dim)

static obs_t s_obs[N_OBS];
static int s_nobs;
static part_t s_part[N_PART];
static prism_state_t s_state;
static float s_h, s_vy, s_cam, s_gen_h;
static int s_color;
static bool s_started;
static int s_score;
static uint32_t s_best;
static bool s_new_best;
static float s_acc, s_title_rot;
static float s_trail[8];
static int64_t s_last, s_over_at;

// ---------------------------------------------------------------- helpers

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() & 0xFFFF) / 65535.0f;
}

static inline int sy(float h)
{
    return SCR_H - (int)(h - s_cam);
}

static float wrap_angle(float a)
{
    a = fmodf(a, TAU);
    return a < 0 ? a + TAU : a;
}

// colour index of an angle on a turning part (4 quarters)
static int quarter(float angle, float rot)
{
    int q = (int)(wrap_angle(angle - rot) / (PI / 2));
    return q > 3 ? 3 : q;
}

static void burst(float x, float h, int n)
{
    for (int i = 0; i < N_PART && n > 0; i++) {
        if (s_part[i].life <= 0) {
            float a = frand(0, TAU), v = frand(60, 260);
            s_part[i] = (part_t){x, h, fcos(a) * v, fsin(a) * v, frand(0.5f, 1.1f), s_col[esp_random() & 3]};
            n--;
        }
    }
}

// ---------------------------------------------------------------- world

static void add_obstacle(void)
{
    if (s_nobs >= N_OBS) {
        return;
    }
    obs_t *o = &s_obs[s_nobs++];
    memset(o, 0, sizeof(*o));
    int n = s_score;
    float r = frand(0, 1);
    uint8_t type = O_RING;
    if (n >= 4 && r < 0.3f) {
        type = O_BARS;
    }
    if (n >= 8 && r >= 0.3f && r < 0.55f) {
        type = O_CROSS;
    }
    if (n >= 12 && r >= 0.55f && r < 0.75f) {
        type = O_TWIN;
    }
    o->type = type;
    float speed = 0.9f + n * 0.04f;
    if (speed > 2.6f) {
        speed = 2.6f;
    }
    o->speed = (frand(0, 1) < 0.5f ? -1 : 1) * speed * frand(0.85f, 1.15f);
    o->rot = frand(0, TAU);
    o->cx = frand(0, 1) < 0.5f ? BX - CROSS_DX : BX + CROSS_DX;
    o->off = frand(0, BAR_P);
    o->star = true;
    o->sw = true;
    float gap = type == O_TWIN ? GAP_TWIN : GAP;
    o->h = s_gen_h + gap;
    s_gen_h = o->h;
}

static void new_game(void)
{
    s_nobs = 0;
    memset(s_part, 0, sizeof(s_part));
    s_h = START_H;
    s_vy = 0;
    s_cam = 0;
    s_score = 0;
    s_gen_h = GEN_START;
    s_color = (int)(esp_random() & 3);
    s_started = false;
    s_acc = 0;
    for (int i = 0; i < 8; i++) {
        s_trail[i] = s_h;
    }
    for (int i = 0; i < 4; i++) {
        add_obstacle();
    }
    s_state = ST_PLAY;
}

static void game_over(int64_t now)
{
    s_state = ST_OVER;
    s_over_at = now;
    burst(BX, s_h, 40);
    sfx_play(SFX_DIE);
    s_new_best = (uint32_t)s_score > s_best;
    if (s_new_best) {
        s_best = (uint32_t)s_score;
        store_set("prism_best", s_best);
    }
}

// ---------------------------------------------------------------- collisions

// the ball touches a ring: the colour at the touch point must match
static bool ring_ok(float ch, float r, float rot)
{
    float d = fabsf(s_h - ch);
    if (fabsf(d - r) >= THICK / 2.0f + HIT_R) {
        return true;
    }
    float base = s_h > ch ? PI / 2 : 3 * PI / 2;
    return quarter(base, rot) == s_color;
}

static float seg_dist(float px, float py, float ax, float ay, float bx, float by)
{
    float vx = bx - ax, vy = by - ay;
    float t = ((px - ax) * vx + (py - ay) * vy) / (vx * vx + vy * vy);
    if (t < 0) {
        t = 0;
    }
    if (t > 1) {
        t = 1;
    }
    float dx = px - (ax + vx * t), dy = py - (ay + vy * t);
    return sqrtf(dx * dx + dy * dy);
}

static bool obstacle_ok(const obs_t *o)
{
    switch (o->type) {
    case O_RING:
        return ring_ok(o->h, RING_R, o->rot);
    case O_TWIN:
        return ring_ok(o->h, TWIN_R1, o->rot) && ring_ok(o->h, TWIN_R2, -o->rot * 1.3f);
    case O_CROSS:
        for (int k = 0; k < 4; k++) {
            float a = o->rot + k * PI / 2;
            float ex = o->cx + fcos(a) * ARM, eh = o->h + fsin(a) * ARM;
            if (seg_dist(BX, s_h, o->cx, o->h, ex, eh) < THICK / 2.0f + HIT_R && k != s_color) {
                return false;
            }
        }
        return true;
    default: {
        if (fabsf(s_h - o->h) >= THICK / 2.0f + HIT_R) {
            return true;
        }
        float p = fmodf(BX - o->off, BAR_P);
        if (p < 0) {
            p += BAR_P;
        }
        return (int)(p / BAR_W) == s_color;
    }
    }
}

// ---------------------------------------------------------------- physics

static void step(float dt, int64_t now)
{
    for (int i = 0; i < s_nobs; i++) {
        obs_t *o = &s_obs[i];
        o->rot = wrap_angle(o->rot + o->speed * dt);
        if (o->type == O_BARS) {
            o->off = fmodf(o->off + o->speed * BAR_V * dt + BAR_P, BAR_P);
        }
    }
    if (!s_started) {
        return;
    }
    s_vy -= GRAV * dt;
    s_h += s_vy * dt;

    for (int i = 0; i < s_nobs; i++) {
        obs_t *o = &s_obs[i];
        if (!obstacle_ok(o)) {
            game_over(now);
            return;
        }
        // star in the centre of the obstacle, colour wheel half way to the next one
        float star_h = o->h + (o->type == O_BARS ? STAR_DH : 0);
        if (o->star && fabsf(s_h - star_h) < PICK && (o->type != O_CROSS || fabsf(BX - o->cx) > 20)) {
            o->star = false;
            s_score++;
            burst(BX, star_h, 8);
            sfx_play(SFX_STAR);
        }
        float sw_h = o->h + (o->type == O_TWIN ? SW_DH_TWIN : SW_DH);
        if (o->sw && fabsf(s_h - sw_h) < PICK) {
            o->sw = false;
            int c;
            do {
                c = (int)(esp_random() & 3);
            } while (c == s_color);
            s_color = c;
            sfx_play(SFX_SWITCH);
        }
    }

    if (s_h - s_cam > SCR_H - BALL_ROW) {
        s_cam = s_h - (SCR_H - BALL_ROW);
    }
    if (s_h < s_cam - 10) {
        game_over(now);
    }
}

// ---------------------------------------------------------------- app

static void prism_init(void)
{
    s_best = store_get("prism_best", 0);
    for (int i = 0; i < 4; i++) {
        s_col[i] = rgb(COLS[i][0], COLS[i][1], COLS[i][2]);
        s_dim[i] = rgb(COLS[i][0] / 3, COLS[i][1] / 3, COLS[i][2] / 3);
    }
    s_state = ST_TITLE;
}

// the settings panel: RESTART (a hold of 1 s, only in a game: the run is lost)
static const pitem_t PRM_ITEMS[] = {
        {PI_ACT2, 0, 0, 0, {"RESTART", "מחדש"}, NULL, NULL},
};
static bool prm_item_shown(int id)
{
    (void)id;
    return s_state == ST_PLAY;
}
static void prm_item_set(int id, int v)
{
    (void)id;
    (void)v;
    new_game();
}
static const pitems_t PRM_PANEL = {PRM_ITEMS, 1, prm_item_shown, NULL, prm_item_set, NULL, NULL};

static void prism_enter(int64_t now)
{
    sysui_panel_items(&PRM_PANEL);
    s_last = now;
    if (s_state == ST_PLAY) {
        s_state = ST_TITLE;
    }
}

static void prism_input(const input_event_t *ev)
{
    if (ev->kind == IN_DOWN) {
        if (s_state == ST_PLAY) {
            s_started = true;
            s_vy = TAP_V;
            sfx_play(SFX_FLAP);
        }
    } else if (ev->kind == IN_TAP) {
        if (s_state == ST_TITLE || (s_state == ST_OVER && ev->t_ms - s_over_at > 700)) {
            new_game();
            tune_play(TUNE_PRISM);
        }
    }
}

static void prism_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    s_title_rot += dt * 1.2f;

    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life > 0) {
            p->life -= dt;
            p->vy -= PART_G * dt;
            p->x += p->vx * dt;
            p->h += p->vy * dt;
        }
    }
    if (s_state != ST_PLAY) {
        return;
    }
    s_acc += dt;
    while (s_acc >= STEP && s_state == ST_PLAY) {
        step(STEP, now);
        s_acc -= STEP;
    }
    // trail
    for (int i = 7; i > 0; i--) {
        s_trail[i] = s_trail[i - 1];
    }
    s_trail[0] = s_h;
    // new obstacles above, old ones away
    while (s_gen_h < s_cam + SCR_H + AHEAD && s_nobs < N_OBS) {
        add_obstacle();
    }
    int j = 0;
    for (int i = 0; i < s_nobs; i++) {
        if (s_obs[i].h > s_cam - BEHIND) {
            s_obs[j++] = s_obs[i];
        }
    }
    s_nobs = j;
}

// ---------------------------------------------------------------- drawing

// a ring (or a disc if ri = 0) in 4 turning colours; cy is a screen row
static void draw_ring(int cx, int cy, int ri, int ro, float rot)
{
    float cr = fcos(rot), sr = fsin(rot);
    for (int dys = -ro; dys <= ro; dys++) {
        int y = cy + dys;
        if (y < 0 || y >= SCR_H) {
            continue;
        }
        float dy = (float)-dys;  // world up
        int xo = (int)sqrtf((float)(ro * ro - dys * dys));
        int xi = (abs(dys) < ri) ? (int)sqrtf((float)(ri * ri - dys * dys)) : -1;
        // the two lines of the colour borders cross this row at these x offsets
        float cut[2];
        int nc = 0;
        if (fabsf(sr) > 1e-4f) {
            cut[nc++] = dy * cr / sr;  // line at angle rot
        }
        if (fabsf(cr) > 1e-4f) {
            cut[nc++] = -dy * sr / cr;  // line at rot + 90
        }
        int spans[2][2];
        int ns = 0;
        if (xi < 0) {
            spans[ns][0] = -xo;
            spans[ns][1] = xo;
            ns++;
        } else {
            spans[ns][0] = -xo;
            spans[ns][1] = -xi - 1;
            ns++;
            spans[ns][0] = xi + 1;
            spans[ns][1] = xo;
            ns++;
        }
        for (int s = 0; s < ns; s++) {
            float pts[4];
            int np = 0;
            pts[np++] = (float)spans[s][0];
            for (int c = 0; c < nc; c++) {
                if (cut[c] > spans[s][0] && cut[c] < spans[s][1]) {
                    pts[np++] = cut[c];
                }
            }
            if (np == 3 && pts[1] > pts[2]) {
                float t = pts[1];
                pts[1] = pts[2];
                pts[2] = t;
            }
            pts[np++] = (float)spans[s][1] + 1;
            for (int p = 0; p + 1 < np; p++) {
                float mx = (pts[p] + pts[p + 1]) / 2;
                int q = quarter(atan2f(dy, mx), rot);
                int x0 = (int)floorf(pts[p]), x1 = (int)floorf(pts[p + 1]);
                if (x1 > x0) {
                    gfx_fill_rect(cx + x0, y, x1 - x0, 1, s_rpal[q]);
                }
            }
        }
    }
}

static void draw_star(int x, int y, int r, uint16_t c)
{
    gfx_spike(x - r, y - r, 2 * r, r + r / 2, c);
    for (int j = 0; j < r + r / 2; j++) {
        int half = (r + r / 2 - j) * r / (r + r / 2);
        gfx_fill_rect(x - half, y - r / 2 + j, 2 * half, 1, c);
    }
}

// a word in a Bungee face in the middle (big text and numbers look rough in the dot font); top = the top of
// the capitals; a dark outline keeps it clear over the rings
static void pr_word(const mfont_t *f, int top, const char *t, uint16_t c)
{
    mf_text_oc(f, SCR_W / 2, top + f->asc, t, c, rgb(8, 6, 20), 2, 1);
}

// a line of small text (Rubik) in the middle
static void pr_line(int top, const char *t, uint16_t c)
{
    mf_text_oc(&MF_LABEL, SCR_W / 2, top + MF_LABEL.asc, t, c, rgb(8, 6, 20), 1, 0);
}

// the name on the title: each letter in one of the four colours
static void pr_name(int top)
{
    static const char *const L = "PRISM";
    const mfont_t *f = &MF_N34;
    int x = SCR_W / 2 - (mf_width(f, L, 0) + 4 * 3) / 2;
    for (int i = 0; i < 5; i++) {
        char one[2] = {L[i], 0};
        mf_text_o(f, x, top + f->asc, one, s_col[i & 3], rgb(8, 6, 20), 2, 0);
        x += mf_width(f, one, 0) + 3;
    }
}

static void draw_obstacle(const obs_t *o, int64_t now)
{
    int cy = sy(o->h);
    if (cy < -100 || cy > SCR_H + 100) {
        return;
    }
    switch (o->type) {
    case O_RING:
        draw_ring(BX, cy, RING_R - THICK / 2, RING_R + THICK / 2, o->rot);
        break;
    case O_TWIN:
        draw_ring(BX, cy, TWIN_R1 - THICK / 2, TWIN_R1 + THICK / 2, o->rot);
        draw_ring(BX, cy, TWIN_R2 - THICK / 2, TWIN_R2 + THICK / 2, -o->rot * 1.3f);
        break;
    case O_CROSS:
        for (int k = 0; k < 4; k++) {
            float a = o->rot + k * PI / 2;
            for (int t = 0; t <= ARM; t += 3) {
                int px = (int)(o->cx + fcos(a) * t), py = cy - (int)(fsin(a) * t);
                gfx_fill_circle(px, py, THICK / 2, s_col[k]);
            }
        }
        gfx_fill_circle((int)o->cx, cy, THICK / 2 + 1, rgb(240, 240, 250));
        break;
    default:
        for (int k = -1; k < 3; k++) {
            int x0 = (int)o->off + k * BAR_P;
            for (int c = 0; c < 4; c++) {
                gfx_fill_rect(x0 + c * BAR_W, cy - THICK / 2, BAR_W, THICK, s_col[c]);
            }
        }
        break;
    }
    if (o->star) {
        int st = sy(o->h + (o->type == O_BARS ? STAR_DH : 0));
        int pulse = (int)((now / 120) % 4 == 0);
        draw_star(BX, st, STAR_R + pulse, rgb(255, 255, 255));
    }
    if (o->sw) {
        int wy = sy(o->h + (o->type == O_TWIN ? SW_DH_TWIN : SW_DH));
        draw_ring(BX, wy, 0, SW_R, now * 0.004f);
    }
}

static void prism_render(int64_t now)
{
    for (int y = 0; y < SCR_H; y += 16) {
        int g = y * 640 / SCR_H;  // 0..640 on both screens
        gfx_fill_rect(0, y, SCR_W, 16, rgb((uint8_t)(24 - g / 40), (uint8_t)(18 - g / 50), (uint8_t)(44 - g / 25)));
    }
    // drifting dots behind
    for (int i = 0; i < 30; i++) {
        uint32_t h = (uint32_t)(i + 1) * 2654435761u;
        int x = (int)(h % SCR_W);
        int y = (int)(((h >> 9) % 900) + (int)(s_cam * 0.3f)) % SCR_H;
        gfx_fill_rect(x, y, 2, 2, s_dim[i & 3]);
    }

    char buf[24];
#if BOARD_ROUND
    // the rim: a slow ring of the four colours (dim) at the edge of the circle
    s_rpal = s_dim;
    draw_ring(SCR_W / 2, SCR_H / 2, SCR_W / 2 - THICK - 2, SCR_W / 2 - 1, s_title_rot * 0.3f);
    s_rpal = s_col;
    if (s_state == ST_TITLE) {
        int D = SCR_W, cx = D / 2, ry = D * 60 / 100;
        draw_ring(BX, ry, RING_R - THICK / 2, RING_R + THICK / 2, s_title_rot);
        draw_star(BX, ry, STAR_R + 3, rgb(255, 255, 255));
        static const char *const L[5] = {"P", "R", "I", "S", "M"};
        int tw = 0;
        for (int i = 0; i < 5; i++) {
            tw += ui_text_w(&KF_TITLE, L[i]) + 6;
        }
        int x = cx - tw / 2;
        for (int i = 0; i < 5; i++) {
            int w = ui_text_w(&KF_TITLE, L[i]);
            ui_text_c(&KF_TITLE, x + w / 2, D * 19 / 100, L[i], s_col[i & 3]);
            x += w + 6;
        }
        ui_text_c(&KF_TEXT, cx, D * 27 / 100, "TAP TO BOUNCE UP", rgb(255, 255, 255));
        ui_text_c(&KF_TEXT, cx, D * 32 / 100, "PASS ONLY YOUR", rgb(255, 255, 255));
        ui_text_c(&KF_BIG, cx, D * 375 / 1000, "OWN COLOR", s_col[(now / 500) & 3]);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
        ui_text_c(&KF_BIG, cx, D * 80 / 100, buf, rgb(255, 220, 60));
        if (((now / 450) & 1) == 0) {
            ui_text_c(&KF_TEXT, cx, D * 87 / 100, "TAP TO START", rgb(255, 255, 255));
        }
        return;
    }
#endif
    if (s_state == ST_TITLE) {
#if BOARD_BAR_SCREEN
        draw_ring(BX, 330, RING_R - THICK / 2, RING_R + THICK / 2, s_title_rot);
        draw_star(BX, 330, 8, rgb(255, 255, 255));
        pr_name(90);
        pr_line(160, "TAP: BOUNCE UP", rgb(255, 255, 255));
        pr_line(182, "PASS ONLY YOUR", rgb(255, 255, 255));
        pr_word(&MF_N20, 204, "OWN COLOR", s_col[(now / 500) & 3]);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
        pr_word(&MF_N20, 426, buf, rgb(255, 220, 60));
        if (((now / 450) & 1) == 0) {
            pr_word(&MF_N16, 470, "TAP TO START", rgb(255, 255, 255));
        }
#elif BOARD_UI_TABLET
        // Tab5: the CoreS3 title, 1.5 times bigger
        draw_ring(BX, 400, RING_R - THICK / 2, RING_R + THICK / 2, s_title_rot);
        draw_star(BX, 400, 9, rgb(255, 255, 255));
        pr_name(60);
        pr_word(&MF_N20, 140, "TAP TO BOUNCE UP", rgb(255, 255, 255));
        pr_word(&MF_N20, 174, "PASS ONLY YOUR", rgb(255, 255, 255));
        pr_word(&MF_N24, 206, "OWN COLOR", s_col[(now / 500) & 3]);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
        pr_word(&MF_N24, 522, buf, rgb(255, 220, 60));
        if (((now / 450) & 1) == 0) {
            pr_word(&MF_N20, 570, "TAP TO START", rgb(255, 255, 255));
        }
#else
        draw_ring(BX, 196, RING_R - THICK / 2, RING_R + THICK / 2, s_title_rot);
        draw_star(BX, 196, 6, rgb(255, 255, 255));
        pr_name(20);
        pr_line(74, "TAP TO BOUNCE UP", rgb(255, 255, 255));
        pr_line(94, "PASS ONLY YOUR", rgb(255, 255, 255));
        pr_word(&MF_N20, 114, "OWN COLOR", s_col[(now / 500) & 3]);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
        pr_word(&MF_N20, 256, buf, rgb(255, 220, 60));
        if (((now / 450) & 1) == 0) {
            pr_word(&MF_N16, 290, "TAP TO START", rgb(255, 255, 255));
        }
#endif
        return;
    }

    for (int i = 0; i < s_nobs; i++) {
        draw_obstacle(&s_obs[i], now);
    }
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life > 0) {
            gfx_fill_rect((int)p->x, sy(p->h), 3, 3, p->c);
        }
    }
    if (s_state == ST_PLAY) {
        for (int i = 7; i > 0; i -= 2) {
            gfx_fill_circle(BX, sy(s_trail[i]), BR - 1 - i / 2, s_col[s_color]);
            gfx_darken_rect(BX - BR, sy(s_trail[i]) - BR, 2 * BR, 2 * BR, 1);
        }
        gfx_fill_circle(BX, sy(s_h), BR, s_col[s_color]);
        gfx_fill_circle(BX - 2, sy(s_h) - 2, 2, rgb(255, 255, 255));
        if (!s_started) {
#if BOARD_ROUND
            ui_text_c(&KF_BIG, BX, sy(s_h) + BR + 34, "TAP!", rgb(255, 255, 255));
#else
            pr_word(&MF_N16, sy(s_h) + BR + 12, "TAP!", rgb(255, 255, 255));
#endif
        }
    }

    snprintf(buf, sizeof(buf), "%d", s_score);
#if BOARD_ROUND
    // (the score in the upper left part of the circle: out of the way of the rings in the middle)
    mf_text_oc(&MF_N34, SCR_W * 16 / 100, SCR_H * 31 / 100, buf, rgb(255, 255, 255), rgb(0, 0, 0), 1, 0);
    if (s_state == ST_OVER) {
        int D = SCR_W, cx = D / 2;
        gfx_darken_rect(0, D * 27 / 100, SCR_W, D * 46 / 100, 1);
        ui_text_c(&KF_TITLE, cx, D * 38 / 100, "GAME", s_col[1]);
        ui_text_c(&KF_TITLE, cx, D * 48 / 100, "OVER", s_col[0]);
        if (s_new_best) {
            ui_text_c(&KF_BIG, cx, D * 59 / 100, "NEW BEST!", s_col[2]);
        } else {
            snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
            ui_text_c(&KF_BIG, cx, D * 59 / 100, buf, rgb(255, 255, 255));
        }
        if (now - s_over_at > 700 && ((now / 450) & 1) == 0) {
            ui_text_c(&KF_TEXT, cx, D * 68 / 100, "TAP TO PLAY", rgb(255, 255, 255));
        }
    }
    return;
    const int over_y = 0;  // (the code under it is for the other frames)
#elif BOARD_BAR_SCREEN
    pr_word(&MF_N34, 10, buf, rgb(255, 255, 255));
    const int over_y = 200;
#elif BOARD_UI_TABLET
    pr_word(&MF_N34, 14, buf, rgb(255, 255, 255));
    const int over_y = 150;
#else
    pr_word(&MF_N28, 6, buf, rgb(255, 255, 255));
    const int over_y = 70;
#endif
#if BOARD_UI_TABLET
    if (s_state == ST_OVER) {
        // Tab5: the CoreS3 box, 1.5 times bigger
        gfx_darken_rect(0, over_y, SCR_W, 285, 1);
        pr_word(&MF_N34, over_y + 34, "GAME", s_col[1]);
        pr_word(&MF_N34, over_y + 82, "OVER", s_col[0]);
        if (s_new_best) {
            pr_word(&MF_N24, over_y + 154, "NEW BEST!", s_col[2]);
        } else {
            snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
            pr_word(&MF_N24, over_y + 154, buf, rgb(255, 255, 255));
        }
        if (now - s_over_at > 700 && ((now / 450) & 1) == 0) {
            pr_word(&MF_N20, over_y + 216, "TAP TO PLAY", rgb(255, 255, 255));
        }
    }
    return;
#endif
    if (s_state == ST_OVER) {
        gfx_darken_rect(0, over_y, SCR_W, 190, 1);
        pr_word(&MF_N34, over_y + 16, "GAME", s_col[1]);
        pr_word(&MF_N34, over_y + 58, "OVER", s_col[0]);
        if (s_new_best) {
            pr_word(&MF_N20, over_y + 106, "NEW BEST!", s_col[2]);
        } else {
            snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
            pr_word(&MF_N20, over_y + 106, buf, rgb(255, 255, 255));
        }
        if (now - s_over_at > 700 && ((now / 450) & 1) == 0) {
            pr_word(&MF_N16, over_y + 146, "TAP TO PLAY", rgb(255, 255, 255));
        }
    }
}

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void prm_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void prm_cvx(const float *p, int n, uint16_t c, int al)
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
        prm_row(y, l, r, c, al);
    }
}
// the colour of the icon ring at a point (dx, dy from its middle; c0, s0: the turn): its part, with a soft step at a
// seam between two parts
static uint16_t prism_icon_rcol(float dx, float dy, float c0, float s0)
{
    float uu = dx * c0 + dy * s0, vv = dy * c0 - dx * s0;
    int k = uu >= 0 ? (vv >= 0 ? 0 : 3) : (vv >= 0 ? 1 : 2);
    uint16_t c = rgb(COLS[k][0], COLS[k][1], COLS[k][2]);
    float du = uu < 0 ? -uu : uu, dv = vv < 0 ? -vv : vv;
    int n = -1;
    float d = 1;
    if (du < 0.7f) {
        n = uu >= 0 ? (vv >= 0 ? 1 : 2) : (vv >= 0 ? 0 : 3);
        d = du;
    } else if (dv < 0.7f) {
        n = vv >= 0 ? (uu >= 0 ? 3 : 2) : (uu >= 0 ? 0 : 1);
        d = dv;
    }
    if (n >= 0) {
        c = tfd_mix(c, rgb(COLS[n][0], COLS[n][1], COLS[n][2]), (int)((0.7f - d) * 183));
    }
    return c;
}
// the ring of four colours of the icon (the middle at cx, cy, the radii ri < ro, turned by rot): in each row the solid
// runs are spans (cut at the two seam lines); only the pixels at the two edges get a square root
static void prism_icon_ring(float cx, float cy, float ri, float ro, float rot)
{
    float c0 = fcos(rot), s0 = fsin(rot);
    for (int y = tfd_fl(cy - ro - 1); y <= tfd_ce(cy + ro + 1); y++) {
        if (y < tfd_cy0 || y >= tfd_cy1) {
            continue;
        }
        float dy = y + 0.5f - cy, ho2 = (ro + 0.5f) * (ro + 0.5f) - dy * dy;
        if (ho2 <= 0) {
            continue;
        }
        float ho = sqrtf(ho2), hs2 = (ro - 0.5f) * (ro - 0.5f) - dy * dy, hs = hs2 > 0 ? sqrtf(hs2) : -1;
        float hi2 = (ri - 0.5f) * (ri - 0.5f) - dy * dy, hi = hi2 > 0 ? sqrtf(hi2) : -1;
        float hj2 = (ri + 0.5f) * (ri + 0.5f) - dy * dy, hj = hj2 > 0 ? sqrtf(hj2) : -1;
        // the places of the two seam lines in this row (in pixel numbers), in order
        float cut[2];
        int nc = 0;
        if (s0 > 1e-3f || s0 < -1e-3f) {
            cut[nc++] = cx + dy * c0 / s0 - 0.5f;
        }
        if (c0 > 1e-3f || c0 < -1e-3f) {
            cut[nc++] = cx - dy * s0 / c0 - 0.5f;
        }
        if (nc == 2 && cut[0] > cut[1]) {
            float tt = cut[0];
            cut[0] = cut[1];
            cut[1] = tt;
        }
        for (int x = tfd_fl(cx - ho); x <= tfd_ce(cx + ho); x++) {
            float dx = x + 0.5f - cx, adx = dx < 0 ? -dx : dx;
            if (hi > 0 && adx < hi) {  // (the hole: jump to its other side)
                x = tfd_ce(cx + hi) - 1;
                continue;
            }
            if (hs > 0 && adx <= hs && (hj < 0 || adx >= hj)) {
                // a solid run: to the inner edge (left side) or to the outer edge
                int r1 = (dx < 0 && hj > 0) ? tfd_fl(cx - hj - 0.5f) : tfd_fl(cx + hs - 0.5f);
                int xx = x;
                for (int i = 0; i <= nc; i++) {
                    int e = i < nc ? tfd_fl(cut[i]) - 1 : r1;
                    if (e > r1) {
                        e = r1;
                    }
                    if (e >= xx) {
                        tfd_hspan(xx, e + 1, y, prism_icon_rcol((xx + e) * 0.5f + 0.5f - cx, dy, c0, s0), 256);
                        xx = e + 1;
                    }
                    if (i < nc && xx <= r1 && xx == tfd_fl(cut[i])) {
                        tfd_px(xx, y, prism_icon_rcol(xx + 0.5f - cx, dy, c0, s0), 256);
                        xx++;
                    }
                }
                x = r1;
                continue;
            }
            float d = sqrtf(dx * dx + dy * dy), cov = tfd_min(ro + 0.5f - d, d - ri + 0.5f);
            if (cov <= 0) {
                continue;
            }
            tfd_px(x, y, prism_icon_rcol(dx, dy, c0, s0), cov >= 1 ? 256 : (int)(cov * 256));
        }
    }
}
// THE ICON: the ring of four colours turns (one turn in 4 s). Under it the ball hops, and it always has the colour of
// the part of the ring that is at the bottom: it changes with a burst when a new colour comes. The star shines.
static void prism_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 4.0f);
    float cx = x + 50 * u, cy = y + 40 * u, ro = 33 * u, ri = 24 * u;
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(30, 20, 64), rgb(10, 8, 26));
    for (int k = 0; k < 9; k++) {
        float tw = fsin(t * 3.14159f * 0.5f * (1 + k % 3) + k * 2.1f) * 0.5f + 0.5f;
        tfd_disc(x + (6 + (k * 37) % 90) * u, y + (5 + (k * 53) % 92) * u, (0.4f + 0.6f * tw) * u + 0.3f,
                 rgb(220, 220, 255), 90 + (int)(140 * tw));
    }
    // the ring: a quarter turn each second
    float rot = p * 1.5707963f;
    prism_icon_ring(cx, cy, ri, ro, rot);
    // the star in the middle: it turns and shines
    float sa = t * 1.5707963f, sr = 8 * u * (1 + 0.12f * fsin(t * 6.2832f));
    float sp[20];
    for (int k = 0; k < 10; k++) {
        float r = (k & 1) ? sr * 0.42f : sr, a = sa + k * 0.6283185f;
        sp[2 * k] = cx + fsin(a) * r;
        sp[2 * k + 1] = cy - fcos(a) * r;
    }
    tfd_glow(cx, cy, 13 * u, rgb(255, 250, 200), 110);
    for (int k = 0; k < 5; k++) {
        float tri[6] = {sp[(2 * k + 9) % 10 * 2], sp[(2 * k + 9) % 10 * 2 + 1], sp[4 * k], sp[4 * k + 1],
                        sp[(2 * k + 1) * 2],      sp[(2 * k + 1) * 2 + 1]};
        prm_cvx(tri, 3, rgb(255, 255, 255), 256);
    }
    tfd_disc(cx, cy, sr * 0.45f, rgb(255, 255, 255), 256);
    // the ball: the colour of the bottom part of the ring (that part changes each second)
    float bot = 1.5707963f - rot;  // (the angle of the bottom, measured from the start of colour 0)
    int ci = (int)floorf(fmodf(bot + 12.566371f, 6.2831853f) / 1.5707963f) & 3;
    float q1 = fmodf(p, 1.0f), hop = 4 * q1 * (1 - q1);
    float bx = cx, by = y + (90 - 13 * hop) * u, br = 6 * u;
    uint16_t bc = rgb(COLS[ci][0], COLS[ci][1], COLS[ci][2]);
    tfd_glow(bx, by, br * 2.4f, bc, 120);
    tfd_disc(bx, by, br, bc, 256);
    tfd_disc(bx - br * 0.35f, by - br * 0.35f, br * 0.35f, rgb(255, 255, 255), 200);
    if (q1 < 0.3f) {  // (the sparks of the bounce)
        float f = q1 / 0.3f;
        for (int k = 0; k < 6; k++) {
            float an = k * 1.0471976f + 0.5f;
            tfd_disc(bx + fcos(an) * (br + (2 + f * 10) * u), by + fsin(an) * (br + (2 + f * 10) * u),
                     (1.3f - f) * u + 0.3f, bc, (int)(240 * (1 - f)));
        }
    }
    tfd_noclip();
}

const app_t app_prism = {
        .name = "PRISM",
        .landscape = false,
        .round = APP_ROUND_HI,  // the round frame of the panel: the ball goes up the middle of the circle
        .needs = 0,
        .init = prism_init,
        .enter = prism_enter,
        .input = prism_input,
        .update = prism_update,
        .render = prism_render,
        .draw_icon = prism_icon,
};
