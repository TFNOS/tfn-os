// RIM RUNNER (GAMES): the hero runs on the INSIDE of a big wheel, and the gravity pulls him to the rim.
// The core rule that only a circle gives: a jump goes ACROSS the middle and lands on the far side of the wheel. It is a
// shortcut past the danger, but a risk too: the hero lands on the part of the rim that is there when he comes down,
// and things live in the middle. A tap = a hop along the rim; a hold = the hero hangs, slows and aims (a soft arc shows
// the landing); the release = the jump across. A tilt of the board changes the speed of the wheel (gently). Five
// wheels (DAWN, ORBIT, FLIP, TWIN, SHRINK), five short levels each: gems open the gate; the stars of each level stay.
//
// The files: rr_levels.inc (the 25 levels), rr_view.inc (the camera, the dirty tiles of the frame, the drawing
// primitives), rr_game.inc (the rules: the run, the hop, the jump across, the gems, the hits), rr_draw.inc (the wheel,
// the things, the hero, the particles), rr_bot.inc (the planner of the demo and of the PC test), rr_ui.inc (the title,
// the level cards, the HUD, the input). rr_sfx.c (CC0 effects, tools/mk_sfx.py), rr_music.c (the music,
// tools/rr_music.py).
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// sqrtf is a call into the firmware in an app file (about 1 us): the drawing (also the header tfdraw.h) uses this
// inline root (a fast inverse root and two Newton steps: an error of about 5e-6 of the value)
static inline float rr_sqrtf(float x)
{
    if (x <= 0) {
        return 0;
    }
    union {
        float f;
        uint32_t i;
    } u = {x};
    u.i = 0x5f3759dfu - (u.i >> 1);
    float y = u.f;
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    return x * y;
}
#define sqrtf rr_sqrtf
#include "esp_log.h"
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/gfx.h"
#include "tfn/imu.h"
#include "tfn/input.h"
#include "tfn/kfont.h"
#include "tfn/mfont.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#include "tfn/uikit.h"
#include "slowtap/slowtap.h"
#include "jingle/jingle.h"
#include "midi_bg/midi_bg.h"
#include "tfdraw/tfdraw.h"
#include "tfsfx/tfsfx.h"
#include "rr_music.h"
#include "rr_sfx.h"
// The vibration (tfn/haptic.h) is in a firmware with the vibration service. With an older SDK, the app has no
// vibration.
#if __has_include("tfn/haptic.h")
#include "tfn/haptic.h"
#define RR_HAPTIC 1
#else
#define RR_HAPTIC 0
#endif

// ---------------------------------------------------------------- the numbers of the play (design px)
#define RIM       155.0f  // the radius of the rim in design px (the hero is 24 px high)
#define HERO_H    24.0f   // the height of the hero
#define BODY_C    12.0f   // the middle of the body above the feet
#define VH0       270.0f  // the speed of a hop (px a second)
#define GRAV      700.0f  // the gravity to the surface
#define HANG_G    0.22f   // the gravity while the finger holds (the hero hangs)
#define HOLD_SLOW 0.45f   // the speed of the run while the finger holds
#define HOLD_MIN  0.22f   // a hold longer than this aims a jump across (s)
#define CROSS_A   0.31f   // the jump across lands this far ahead of the opposite point (rad, 18 degrees)
#define CROSS_T   0.80f   // the time of a jump across (s)
#define HUB_T     0.46f   // the time of a jump between the rim and the hub (s)
#define WIN_T1    0.55f   // the time from the launch to the window of a twin wheel (s)
#define WIN_T2    0.70f   // the time from the window to the far side of the other wheel (s)
#define GEM_R     19.0f   // the hero takes a gem nearer than this
#define GEM_LOW   14.0f   // the height of a low gem
#define GEM_HIGH  54.0f   // the height of a high gem (a hop takes it)
#define SPIKE_H   15.0f   // the height of a spike
#define INV_T     1.4f    // no new hit for this time after a hit (s)
#define FALL_T    0.75f   // the fall through a gap (s)
#define HEARTS    3
#define D2R       0.017453293f
#define PI_F      3.14159265f
#define TWO_PI    6.28318531f
#define NLEV      25
#define NWORLD    5

// ---------------------------------------------------------------- the levels
enum {
    T_GEM,    // a gem (p: 0 low, 1 high; S_MID: p = the distance from the middle in % of the rim)
    T_SPIKE,  // spikes (p: the width in degrees; one tooth is about 5 degrees)
    T_GAP,    // a gap in the rim (p: the width in degrees)
    T_GATE,   // the gate: it opens after the gems of the level
    T_BAR,    // a bar on the inner ring (p: the width in degrees)
    T_WIN,    // the window where the two wheels touch (wheel 0; wheel 1 has it at the opposite angle)
    T_FLIP    // a flip pad on the rim: the gravity turns and the hero falls to the hub
};
enum {
    S_RIM,
    S_HUB,
    S_MID,
    S_RING
};
typedef struct {
    uint8_t type, surf, wheel;
    int16_t deg;
    int8_t p;
} fdef_t;
typedef struct {
    const char *name[2];
    uint8_t world;     // 0..4: the look and the music
    uint8_t need;      // the gems that open the gate
    uint8_t speed;     // the run speed (design px a second)
    int8_t ring_w;     // the turn of the inner ring (degrees a second; 0 = no ring)
    uint8_t ring_r;    // the radius of the inner ring (% of the rim)
    uint8_t hub_r;     // the radius of the hub (% of the rim; 0 = no hub)
    uint8_t shrink;    // the smallest size of the wheel (% ; 0 = it does not shrink)
    uint8_t shrink_s;  // the time to the smallest size (s)
    int16_t start;     // the start angle of the hero (degrees)
    const fdef_t *f;
    uint8_t nf;
} ldef_t;

#define MAXF 64
typedef struct {
    uint8_t type, surf, wheel;
    float a;  // the angle (rad)
    float p;
} feat_t;

// ---------------------------------------------------------------- the play state (all of it: the bot copies it)
enum {
    PS_RUN,
    PS_CLEAR,
    PS_FAIL
};
typedef struct {
    float t;                             // the time in the level (s)
    uint8_t wh;                          // the wheel of the hero (0, or 1 in a twin level)
    uint8_t surf;                        // S_RIM or S_HUB
    float a, h, vh;                      // the angle on the surface, the height above it, the speed of the height
    bool ground;                         // on the surface
    float stag, inv;                     // the stagger and the time with no hit after a hit
    bool held;                           // the finger is down
    float hold;                          // the time of the hold
    bool charge;                         // the hold aims a jump
    bool fly;                            // a jump across (or to the hub, or through a window)
    float ft, fT;                        // the time in the flight, the time of the flight
    float p0x, p0y, pcx, pcy, p1x, p1y;  // the curve of the flight (coordinates of the wheel wh)
    uint8_t to_surf, to_w;               // the end of the flight
    float to_a;
    bool via_win;   // the flight goes on into the other wheel at the window
    float win_off;  // (the landing offset after the window)
    float fall;     // > 0: the hero falls out through a gap
    float safe_a;   // the last safe place on the rim
    uint8_t safe_surf;
    uint8_t safe_w;
    uint64_t taken;  // the gems that the hero has (one bit for each thing)
    uint8_t gems, hearts, hits, state;
    bool open;      // the gate is open
    bool bar_hit;   // a bar hit the hero in this flight
    float ring_a;   // the turn of the inner ring (rad)
    float sc;       // the size of the wheel (1 = full; a shrink level makes it smaller)
    float speed_k;  // the speed of the wheel from the tilt (1 = no tilt)
    float face_t;   // the turn of the hero in a flight (0..1)
    uint32_t ev;    // the events of the last step (EV_*: the sounds and the effects)
} play_t;
enum {
    EV_HOP = 1,
    EV_LAND = 2,
    EV_GEM = 4,
    EV_OPEN = 8,
    EV_HIT = 16,
    EV_FALL = 32,
    EV_LAUNCH = 64,
    EV_CLEAR = 128,
    EV_FAIL = 256,
    EV_FLIP = 512,
    EV_WIN = 1024,
    EV_CHARGE = 2048,
    EV_RESPAWN = 4096,
    EV_HUB = 8192
};

static play_t W;        // the play
static feat_t F[MAXF];  // the things of the level
static int s_nf;
static int s_lv;                  // the level (0..24)
static int s_ngems;               // the gems in the level
static int s_need;                // the gems that open the gate
static float s_wcx[2], s_wcy[2];  // the middles of the wheels in the world (design px)
static int s_nwheel;
static float s_win_a[2];         // the angle of the window in each wheel
static float s_ring_r, s_hub_r;  // in % of the rim (0 = none)
static float s_ring_w;           // rad a second
static float s_speed;            // design px a second
static float s_shrink, s_shrink_s;
static bool s_sim;  // the bot plays in its head: no effects, no sounds

// ---------------------------------------------------------------- the settings and the saves
static bool s_he;  // Hebrew
static bool s_music = true;
static bool s_tilt_on = true;
static bool s_turn_view = true;  // the view turns with the hero (else the wheel stays and the hero goes round)
static int s_unlocked;           // the levels that are open (1..25)
static uint8_t s_stars[NLEV];    // the best stars of each level (0..3)
static bool s_auto;              // a test on a board (store key rimrun_auto = 1): the bot plays
static int s_dbg;                // a test on a board (store key rimrun_dbg = 1): the cost of each part of a frame

static float frand(void)
{
    return (float)(esp_random() & 0xFFFFFF) * (1.0f / 16777216.0f);
}
static float frange(float a, float b)
{
    return a + (b - a) * frand();
}
static inline float clampf(float v, float a, float b)
{
    return v < a ? a : v > b ? b : v;
}
static inline float absf(float v)
{
    return v < 0 ? -v : v;
}
// (floorf, fminf and fmaxf are calls into the firmware in an app file: these are inline)
static inline float fmn(float a, float b)
{
    return a < b ? a : b;
}
static inline float fmx(float a, float b)
{
    return a > b ? a : b;
}
static inline float sqrf(float v)
{
    return v * v;
}
// an angle into -PI .. PI
static inline float wrapf(float a)
{
    while (a > PI_F) {
        a -= TWO_PI;
    }
    while (a < -PI_F) {
        a += TWO_PI;
    }
    return a;
}
static inline float smooth01(float t)
{
    t = clampf(t, 0, 1);
    return t * t * (3 - 2 * t);
}
// the angle of a point (x, y) of a wheel (0 = down, the run turns it up)
static inline float ang_of(float x, float y)
{
    return atan2f(x, y);
}

// ---------------------------------------------------------------- the sounds
enum {
    FX_HOP,
    FX_LAUNCH,
    FX_LAND,
    FX_GEM,
    FX_OPEN,
    FX_HIT,
    FX_FALL,
    FX_FLIP,
    FX_WIN,
    FX_CHARGE,
    FX_CLICK,
    FX_STAR,
    FX_N
};
static const char *const FX_NAMES[FX_N] = {"hop",  "launch", "land", "gem",    "open",  "hit",
                                           "fall", "flip",   "win",  "charge", "click", "star"};
static bool s_sfx_on;
static int s_music_track = -1;
static float s_jingle_t;
// The vibration of each effect: -1 = none (a hop, a charge and a flip come often).
#if RR_HAPTIC
static const int8_t FX_HAP[FX_N] = {-1,          HAPTIC_TAP, HAPTIC_BUMP,    HAPTIC_TICK, HAPTIC_TAP,  HAPTIC_HIT,
                                    HAPTIC_FAIL, -1,         HAPTIC_SUCCESS, -1,          HAPTIC_TICK, HAPTIC_TICK};
#endif
static void sfx(int id, int vol, float rate)
{
    if (s_sim) {
        return;
    }
    // a soft landing (a low volume) does not vibrate
#if RR_HAPTIC
    if (id >= 0 && id < FX_N && FX_HAP[id] >= 0 && (id != FX_LAND || vol >= 50)) {
        haptic_play((haptic_t)FX_HAP[id]);
    }
#endif
    if (!s_sfx_on) {
        return;
    }
    tfsfx_play(id, vol * 6 / 10, rate);  // (the mix: the effects and the music stay under the limiter)
}
static void music_play(int track, bool loop)
{
    if (!s_music) {
        return;
    }
    if (track == s_music_track && loop) {
        return;
    }
    s_music_track = track;
    midi_bg_play_track(track, 0, loop);
    if (!loop) {
        s_jingle_t = (track == RRM_CLEAR ? RR_CLEAR_MS : RR_FAIL_MS) / 1000.0f;
    }
}
static void music_off(void)
{
    s_music_track = -1;
    midi_bg_stop(300);
}

static void ui_music(void);
static void level_load(int lv);
static void save_progress(void);

#include "rr_levels.inc"
#include "rr_view.inc"
#include "rr_game.inc"
#include "rr_draw.inc"
#include "rr_bot.inc"
#include "rr_ui.inc"

// ---------------------------------------------------------------- the panel
static void it_set(int id, int v);
static void it_resume(void);
static const char *const LANG_VALS[] = {"ENGLISH", "אנגלית", "HEBREW", "עברית"};
static const char *const ONOFF_VALS[] = {"ON", "פועלת", "OFF", "כבויה"};
// the view of the start: STILL on a circle (the whole wheel stays: the far side reads well; on the 1.75C the flush
// sends fewer rows), TURNS on the 3.49 (on the long ellipse the hero stays at the flat bottom)
#define VIEW_DEF (BOARD_BAR_SCREEN ? 0 : 1)
static const char *const VIEW_VALS[] = {"TURNS", "מסתובב", "STILL", "קבוע"};
enum {
    IT_LANG,
    IT_MUSIC,
    IT_TILT,
    IT_VIEW,
    IT_LEVELS,
    IT_RESTART
};
static const pitem_t ITEMS[] = {
        {PI_PICK, IT_LANG, 2, 0, {"LANGUAGE", "שפה"}, LANG_VALS, "rimrun_lang"},
        {PI_PICK, IT_MUSIC, 2, 0, {"MUSIC", "מוזיקה"}, ONOFF_VALS, "rimrun_music"},
        {PI_PICK, IT_TILT, 2, 0, {"TILT", "הטיה"}, ONOFF_VALS, "rimrun_tilt"},
        {PI_PICK, IT_VIEW, 2, VIEW_DEF, {"VIEW", "תצוגה"}, VIEW_VALS, "rimrun_view"},
        {PI_ACT, IT_LEVELS, 0, 0, {"LEVELS", "שלבים"}, NULL, NULL},
        {PI_ACT2, IT_RESTART, 0, 0, {"RESTART", "מחדש"}, NULL, NULL},
};
static bool it_shown(int id)
{
    return (id != IT_RESTART && id != IT_LEVELS) || ui_in_level();
}
static const pitems_t PANEL = {ITEMS, 6, it_shown, NULL, it_set, NULL, it_resume};
static void it_set(int id, int v)
{
    if (id == IT_LANG) {
        s_he = v == 1;
    } else if (id == IT_MUSIC) {
        s_music = v == 0;
        if (!s_music) {
            music_off();
        } else {
            midi_bg_start();
            ui_music();
        }
    } else if (id == IT_TILT) {
        s_tilt_on = v == 0;
    } else if (id == IT_VIEW) {
        s_turn_view = v == 0;
    } else if (id == IT_LEVELS) {
        ui_title(s_lv);
    } else if (id == IT_RESTART) {
        ui_start_level(s_lv);
    }
}
static void it_resume(void)
{
    view_full();     // (the panel drew over the frame)
    ui_tilt_zero();  // (the hand is at another place after the panel)
}

// ---------------------------------------------------------------- the saves
static void load_saves(void)
{
    s_he = store_get("rimrun_lang", 0) == 1;
    s_music = store_get("rimrun_music", 0) == 0;
    s_tilt_on = store_get("rimrun_tilt", 0) == 0;
    s_turn_view = store_get("rimrun_view", VIEW_DEF) == 0;
    s_unlocked = (int)store_get("rimrun_lv", 1);
    if (s_unlocked < 1 || s_unlocked > NLEV) {
        s_unlocked = 1;
    }
    uint32_t a = store_get("rimrun_st0", 0), b = store_get("rimrun_st1", 0);
    for (int i = 0; i < NLEV; i++) {
        uint32_t v = i < 16 ? (a >> (2 * i)) & 3 : (b >> (2 * (i - 16))) & 3;
        s_stars[i] = (uint8_t)v;
    }
    s_auto = store_get("rimrun_auto", 0) == 1;
    s_dbg = (int)store_get("rimrun_dbg", 0);  // (2: only the rings: the floor of the frame time)
}
static void save_progress(void)
{
    uint32_t a = 0, b = 0;
    for (int i = 0; i < NLEV; i++) {
        if (i < 16) {
            a |= (uint32_t)(s_stars[i] & 3) << (2 * i);
        } else {
            b |= (uint32_t)(s_stars[i] & 3) << (2 * (i - 16));
        }
    }
    if (store_get("rimrun_st0", 0) != a) {
        store_set("rimrun_st0", a);
    }
    if (store_get("rimrun_st1", 0) != b) {
        store_set("rimrun_st1", b);
    }
    if (store_get("rimrun_lv", 1) != (uint32_t)s_unlocked) {
        store_set("rimrun_lv", (uint32_t)s_unlocked);
    }
}

// ---------------------------------------------------------------- the app
static void enter(int64_t now)
{
    load_saves();
    view_init();
    sysui_panel_items(&PANEL);
    tfsfx_load_mem(RR_SFX_DATA, RR_SFX_LEN, FX_NAMES, FX_N < RR_SFX_N ? FX_N : RR_SFX_N, 47);
    s_sfx_on = true;
    s_music_track = -1;
    midi_bg_init(RR_TRACKS, RR_TRACK_COUNT, RR_MUSIC_VOICES);
    midi_bg_volume(48);
    if (s_music) {
        midi_bg_start();
    }
    ui_enter(now);
}

static void leave(void)
{
    save_progress();
    midi_bg_end();
    tfsfx_free();
    s_sfx_on = false;
    view_free();
    rings_free(s_rs, 4);
}

static void input_ev(const input_event_t *ev)
{
    ui_input(ev);
}
// a slow tap (a press of 350 - 900 ms) on the title and the cards acts as a tap (libs/slowtap)
static slowtap_t s_slowtap;
static void input(const input_event_t *ev)
{
    input_event_t tap;
    const bool slow = st_slow(&s_slowtap, ev, &tap);
    input_ev(ev);
    if (slow && (s_mode != M_PLAY)) {
        input_ev(&tap);
    }
}

static void update(int64_t now)
{
    ui_update(now);
}

static void render(int64_t now)
{
    (void)now;
    ui_render();
}

static void icon(int x, int y, int s)
{
    icon_draw(x, y, s);
}

const app_t app_rimrun = {
        .name = "RIM RUNNER",
        .landscape = !BOARD_ROUND,  // (the round panels: the frame is not turned, the flush reads it along its rows)
        .enter = enter,
        .leave = leave,
        .input = input,
        .update = update,
        .render = render,
        .draw_icon = icon,
        .wheel = BOARD_WHEEL,   // the Watcher: a push of the wheel is the finger (it has no motion sensor)
        .round = APP_ROUND_HI,  // the round panels: the wheel fills the circle, at the panel resolution
};
