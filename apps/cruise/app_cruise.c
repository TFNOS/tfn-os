// CRUISE: a bike ride on a beach promenade during one sunset, in pixel art.
//
// The beach (cruise_tlv.c, made by an art export script): TEL AVIV (the
// Tayelet). Only this beach is in the firmware, to save flash. One ride is one
// sunset, about 5.5 minutes: golden hour, sunset, civil, nautical and astronomical twilight. The
// art uses palette indexes. Each frame blends two phase palettes and turns the colour cycles (the
// sun glitter, the waves, the foam, the warning lights), as the art test does. The lamps and the
// windows come on at dusk, and the stars come out at nautical twilight. The art is inflated into
// PSRAM.
//
// Controls (a board with an IMU; the position at the start is the middle):
// - turn the board like a steering wheel: left = to the far side of the promenade, right = to
//   the near side;
// - tilt the top away = faster, toward you = slower;
// - a tap = the bell; hold a finger on the screen = brake.
// No IMU (the CoreS3-SE): drag up and down = steer, hold the left or the right half = slower or
// faster, a tap = the bell.
//
// TOKENS (batch A): about every 25 s a glowing token lies on the path. Ride over it (steer into its
// lane): TIME FLIES (the sunset jumps ahead), RAIN, A DANCE PARTY, THE JUGGLERS, AN ELEPHANT (it
// sprays the rider), A SPEED BOAT (it slides up onto the sand), FLAMINGOS, DISCO (a disco ball under
// each lamp, coloured lights, the people hop). In the side view, two or more people in the way give
// a short zoom-in on the rider.
//
// CHILL (not points): a smooth ride, a good bell and a clean pass make it grow; a hit, a hard
// brake and a long stop make it go down. There are no coins, no pits and no timer.
//
// MISSIONS (first person, optional): the first mission comes after 16 to 21 s of the ride, the next
// one 36 to 52 s after a played mission (22 to 32 s after a missed one). A
// chime and a marker at the screen edge announce it (the icon, the name and the distance), the
// camera shows the place, the rider slows down, and a big bubble "TAP TO PLAY" shows for about
// 5 s: a tap anywhere starts it. If the player does not tap, the ride goes on and the mission
// can come back later. Each ride gets the missions in a new random order (matkot, footvolley,
// beach volleyball, a blue chair, fishing, the seagulls and the fries, skimming stones, a
// coconut, a human tower); THE GREEN FLASH comes at sunset and THE FIRST STAR at the end. The
// missions use a few engines: RALLY (tap when the ball comes to you), FRAME (tilt to frame a
// photo), FISH, SWIPE, FLICK, SWEEP and BALANCE.
//
// The camera: pixel-perfect zoom levels (1 art pixel = 1, 2, 3 or 4 screen pixels) and a
// director that zooms in and out about every 3 to 5 s: punch-ins on the people that the rider
// passes, slow push-ins to the rider, look-ahead shots, short wide reveals of the sky, and
// events (a bell, a clean pass, a near miss, a low gull, the lamps, a new light phase, a
// mission). The moves use springs (no jumps); only during a move the zoom is not a whole number
// (nearest-neighbour scaling).
//
// The renderer makes one art row at a time in internal RAM (all the layers, the people, their
// long shadows, the lamp glow), then puts it z times on the screen.
//
// THE VIEWS (step 4): the side view and BEHIND THE BIKE. The 3D view is a second camera on the same
// world (see "the 3D view"). The game goes behind the bike for short parts of the ride by itself
// (about 25 s: in the golden hour, when the lights come on, and the last part at night), then back
// to the side view. A two-finger tap changes the view by hand: side <-> behind the bike (it does not
// ring the bell). A change dissolves from one view to the other while the camera moves; a small sign
// shows the view. There is one 3D view only (no first person view).
//
// The light: the sun sets into the sea. (The code still knows a sun that sets behind hills
// (set_alt) or behind the viewer (CRU_F_SUN_BEHIND), as at the old beaches.)

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "miniz.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/gfx.h"
#include "tfn/imu.h"
#include "tfn/input.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#include "tfn/tunes.h"
#include "midi_bg/midi_bg.h"
#include "cruise_music.h"
#include "sunset_music.h"
#include "cruise_tlv.h"
#include "sunset_hd.inc"

// The memory of the app is in PSRAM (linker.lf). The small state that each frame reads goes to
// internal RAM: the display DMA reads the frame from PSRAM at the same time.
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_attr.h"
#include "sdkconfig.h"
#define HOT DRAM_ATTR
#else
#define HOT
#endif

static const char *TAG = "cruise";

#if BOARD_BAR_SCREEN
#define SCR_W 640
#define SCR_H 172
#elif BOARD_UI_TABLET
// (the Tab5: the ride uses the whole frame of 640 x 360 with the art of the CoreS3, each zoom step one more than on the
// CoreS3 (ZK): zoom 2 shows 320 x 180 art px, zoom 3 the ride view (213 x 120). A mission draws the CoreS3 layout
// (320 x 240) into its own frame, and t5_show() puts that frame on the screen 1.5 times as big: one art pixel of the
// first-person view (2 x 2 CoreS3 px) is then 3 x 3 screen px. SCR_W and SCR_H give the frame that is in use now.)
static int s_scr_w = 640, s_scr_h = 360;
#define SCR_W    s_scr_w
#define SCR_H    s_scr_h
#define SCR_WMAX 640
#define ZK       1
#elif BOARD_ROUND
// (the round panels: SUNSET (app_t.round = APP_ROUND_HI) uses the frame of the panel, 466 x 466 on the
// AMOLED-1.75C and 412 x 412 on the Watcher. Its picture is drawn at half that size (q_low_begin: SCR_W = gfx_w / 2)
// and doubled into the circle; its text and buttons are drawn at the full size. CRUISE (APP_ROUND_HI too, s_crnd)
// draws all of its square frame at half the size of the panel (233 x 233, the zooms of the CoreS3: an art pixel is
// 4 px of the panel, as in SUNSET), and libs/rndout doubles it into the circle; a mission uses the CoreS3 frame
// (320 x 240) and rd_show() puts it in the middle of the circle.)
static int s_scr_w = 320, s_scr_h = 240;
static bool s_crnd;  // CRUISE runs on a round panel (the square frame of half the size)
#define SCR_W    s_scr_w
#define SCR_H    s_scr_h
#define SCR_WMAX 480
#else
#define SCR_W 320
#define SCR_H 240
#endif
#ifndef SCR_WMAX
#define SCR_WMAX SCR_W  // (the arrays of one screen row)
#endif
#ifndef ZK
#define ZK 0  // (the zoom steps over those of the CoreS3)
#endif
// the zoom of the wide shots: 1 (the round frame of CRUISE: 1.5, else the square view is taller than the art)
#if BOARD_ROUND
#define ZW1 (s_crnd ? 1.5f : 1.0f)
#else
#define ZW1 1.0f
#endif
// the CHILL bar of size 2 ends at y 37: the banner of a light phase and the offer plates of the
// square frame go under it (the 3.49 and the Tab5 have the room at the side of it)
#if BOARD_BAR_SCREEN
#define BANNER_Y 18
#define HUD_B    16
#elif BOARD_UI_TABLET
#define BANNER_Y 24
#define HUD_B    40
#elif BOARD_ROUND
#define BANNER_Y 44  // (the round frame of CRUISE: under the CHILL bar at the top of the circle)
#define HUD_B    44
#else
#define BANNER_Y 40
#define HUD_B    40
#endif
#define ART_MAX (SCR_WMAX + 8)
#define PI_F    3.14159265f

#define RIDE_S 330.0f  // the length of one sunset (s of ride time)
#if BOARD_BAR_SCREEN
#define RIDER_X ((float)CRU_VIEW_W * 0.32f)  // the rider in the ride view (art x)
#else
#define RIDER_X ((float)CRU_VIEW_W * 0.25f)  // (more of the path ahead on the small view)
#endif
#define Y_MIN      100.5f  // the feet rows that the rider can use
#define Y_MAX      117.5f
#define V_CRUISE   42.0f  // art px/s (about 3 m/s)
#define V_MIN      16.0f
#define V_MAX      80.0f
#define PX_PER_M   14.0f                                // art px for each metre (for the distances on the screen)
#define SUN_VIEW_X ((float)(CRU_SUN_X - CRU_WIDE_OFF))  // the sun in the ride view (art x)
#define SET_T      1.25f                                // the phase when the sun is at its anchor (the far strip)
#define N_PEOPLE   24
#define N_GULLS    5
#define N_PART     40

// ---------------------------------------------------------------- the state

enum {
    ST_TITLE,
    ST_RIDE,
    ST_MISSION,
    ST_END
};
enum {
    SH_WIDE,
    SH_RIDE,
    SH_LEAD,
    SH_CLOSE,
    SH_EVENT,
    SH_HEAD,
    SH_CALM,
    SH_PUNCH,
    SH_PUSH,
    SH_REVEAL,
    SH_SKY,
    SH_CROWD,
    SH_N
};
enum {
    K_COUPLE,
    K_TOURIST,
    K_WALKER,
    K_KID,
    K_JOGGER,
    K_SKATER,
    K_SCOOTER,
    K_DANCER_A,
    K_DANCER_B,
    K_JUGGLER,
    K_ELEPHANT,
    K_BIKER,
    K_QADAM,
    K_QNOA,
    K_QTOUR,
    K_QMAYA,
    K_N
};  // (the last four: the cast of ONE MORE SUNSET)
#define IS_GROUP(k)  ((k) >= K_DANCER_A && (k) <= K_ELEPHANT)
#define ON_WHEELS(k) ((k) == K_SCOOTER || (k) == K_BIKER || (k) == K_SKATER)
// the player types: on a bike, running, on a scooter, with a dog (the token SWAP changes it)
enum {
    PT_BIKE,
    PT_RUN,
    PT_SCOOT,
    PT_DOG,
    PT_N
};
static const float PV[PT_N][3] = {
        {42, 16, 80}, {28, 12, 44}, {50, 20, 86}, {16, 6, 24}};  // cruise, min, max (art px/s)
enum {
    EM_NONE,
    EM_BANG,
    EM_Q,
    EM_HEART
};

// the missions, their engines, the kind of place in the side view, and the icons
enum {
    MI_NONE,
    MI_MATKOT,
    MI_FOOT,
    MI_VOLLEY,
    MI_FLASH,
    MI_CHAIR,
    MI_STAR,
    MI_FISH,
    MI_FRIES,
    MI_SKIM,
    MI_COCO,
    MI_CASTELL,
    MI_N
};
enum {
    EN_RALLY,
    EN_FRAME,
    EN_FISH,
    EN_SWIPE,
    EN_FLICK,
    EN_SWEEP,
    EN_BALANCE
};
enum {
    PL_SAND,
    PL_PROM,
    PL_WALL,
    PL_SUN,
    PL_SKY
};
enum {
    IC_PADDLE,
    IC_CAMERA,
    IC_BALL,
    IC_FISH,
    IC_GULL,
    IC_STONE,
    IC_COCO,
    IC_STAR,
    IC_TOWER,
    IC_CHAIR,
    IC_N
};

typedef struct {
    const char *name;  // on the marker and the bubble
    uint8_t engine, place, icon;
    int8_t set;     // the place sprite set (-1 = none)
    float t0, t1;   // the phase window of the offer
    uint8_t plays;  // the times that it can be played in one ride
} mission_t;

static const mission_t MISSION[MI_N] = {
        [MI_MATKOT] = {"MATKOT", EN_RALLY, PL_SAND, IC_PADDLE, CRU_SET_MATKOT, 0.05f, 2.7f, 2},
        [MI_FOOT] = {"FOOTVOLLEY", EN_RALLY, PL_SAND, IC_BALL, CRU_SET_KICK, 0.05f, 2.8f, 2},
        [MI_VOLLEY] = {"BEACH VOLLEY", EN_RALLY, PL_SAND, IC_BALL, CRU_SET_VOLLEY, 0.05f, 2.4f, 2},
        [MI_FLASH] = {"THE GREEN FLASH", EN_FRAME, PL_SUN, IC_CAMERA, -1, 1.02f, 1.42f, 1},
        [MI_CHAIR] = {"A BLUE CHAIR", EN_FRAME, PL_SAND, IC_CHAIR, CRU_SET_CHAIR, 0.05f, 1.2f, 1},
        [MI_STAR] = {"THE FIRST STAR", EN_FRAME, PL_SKY, IC_STAR, -1, 3.0f, 3.9f, 1},
        [MI_FISH] = {"FISHING", EN_FISH, PL_WALL, IC_FISH, CRU_SET_FISHER, 1.4f, 3.5f, 1},
        [MI_FRIES] = {"THE GULLS AND THE FRIES", EN_SWIPE, PL_PROM, IC_GULL, CRU_SET_STAND, 0.05f, 2.4f, 2},
        [MI_SKIM] = {"SKIM STONES", EN_FLICK, PL_SAND, IC_STONE, CRU_SET_SKIMMER, 0.05f, 2.6f, 2},
        [MI_COCO] = {"A COCONUT", EN_SWEEP, PL_PROM, IC_COCO, CRU_SET_KIOSK, 0.6f, 3.4f, 1},
        [MI_CASTELL] = {"A HUMAN TOWER", EN_BALANCE, PL_SAND, IC_TOWER, CRU_SET_TOWER, 0.05f, 1.9f, 1},
};

// the missions of the ride: plan_shuffle() puts the first N_FREE in a new random order at each
// start; THE GREEN FLASH and THE FIRST STAR come when their light comes (pinned())
#define N_PLAN 11
#define N_FREE 9
static uint8_t s_plan[N_PLAN];

typedef struct {
    uint8_t set;
    float v;     // art px/s
    float step;  // art px for each animation frame (0 = by time)
    float hw;    // the half width for a hit
} kind_t;

static const kind_t KIND[K_N] = {
        {CRU_SET_COUPLE, 9, 1.6f, 9},
        {CRU_SET_TOURIST, 7, 1.6f, 3},
        {CRU_SET_WALKER, 9, 1.6f, 3},
        {CRU_SET_KID, 10, 1.4f, 3},
        {CRU_SET_JOGGER, 26, 3.5f, 3},
        {CRU_SET_SKATER, 34, 5.0f, 3},
        {CRU_SET_SCOOTER, 70, 0, 5},
        {CRU_SET_DANCER_A, 0, 0, 3},
        {CRU_SET_DANCER_B, 0, 0, 3},
        {CRU_SET_JUGGLER, 0, 0, 3},
        {CRU_SET_ELEPHANT, 6, 2.0f, 13},
        {CRU_SET_BIKER, 60, 4.0f, 6},  // (its own colours, not the rider of the player)
        {CRU_SET_Q_ADAM, 0, 0, 3},
        {CRU_SET_Q_NOA, 0, 0, 3},
        {CRU_SET_Q_TOURIST, 0, 0, 3},
        {CRU_SET_Q_MAYA, 0, 0, 3},
};

typedef struct {
    bool on;
    uint8_t kind, emote;
    int8_t dir;          // +1 = walks the same way as the rider, -1 = toward the rider
    float x, y, ty, y0;  // world x (the centre), the feet row, the target row, the lane
    float v, anim, ph;
    float react;  // > 0: the time to the reaction to the bell
    float jump, stumble, emote_t, stop_t, cool;
    float dx, dy, dty;  // the dog of a walker (world x, the feet row, the target row)
    float cross;        // > 0: walks across the promenade (to the beach)
    bool rung, moved, near, hit, passed, belled;
    bool aware;  // sees a bike that comes toward it (and steps aside)
    bool noticed, flinched;
    bool was_close;  // it was in the rider's way (ahead, near the rider's row)
    bool punched;    // the camera punched in on it
    float fast;      // > 0: a fast step aside (the last moment)
    float rel0;      // the side of the rider at the last frame
    float spray;     // the elephant: > 0 = it sprays (it stands still)
    bool sprayed;
    bool bumped;  // the demo: a hit that the demo turned into a near miss (counted)
} person_t;

typedef struct {
    float x, y, vx, ph;
    bool glide, low;
} gull_t;

typedef struct {
    float x, y, vx, vy, life;
    uint16_t c;
    bool world;  // x is a world x (else a view x)
} part_t;

typedef struct {
    float z, cx, cy, vz, vx, vy;
} cam_t;

static int s_state;
static int64_t s_last;
static bool s_imu;
static uint32_t s_rng = 0x9E3779B9u;
static int s_beach;  // the beach of the ride (CRU_B_*)
static const cru_beach_t *B = &cru_beach[0];
static uint8_t *s_blob;  // the inflated art of the beach (PSRAM)
static bool s_blob_ok;
static int s_blob_beach = -1;  // the beach of s_blob
static float s_sel_t;          // the title: the time since the last beach change

// the ride
static float s_ride;                       // ride time (s)
static float s_t;                          // the phase 0 (golden) .. 4 (astro)
static float s_scroll;                     // world x at the view x 0
static float s_v, s_vt;                    // the speed and its target (art px/s)
static float s_ry = (float)CRU_FEET_BIKE;  // the rider's feet row
static float s_pedal, s_wobble, s_bell_t, s_stop_t;
static float s_anim_t;  // the time of the colour cycling and the drift
static float s_ts = 1;  // time scale (slow motion)
static float s_slow_t;
static bool s_brake, s_down;
static int64_t s_down_at;
static int s_down_x, s_down_y, s_drag_y0;
static float s_drag_ry0;
static int s_hold_side;  // no IMU: -1 = slower, +1 = faster (a held half)
static float s_chill = 60, s_chill_sum, s_chill_n;
static int s_near_n, s_hit_n, s_pass_n, s_bell_n;
static float s_next_spawn, s_next_scooter;
// the difficulty: EASY, NORMAL, HARD (saved: "cru_diff"); after a hit, a time with no new person in
// the rider's lane (s_mercy)
enum {
    DIFF_EASY,
    DIFF_NORMAL,
    DIFF_HARD,
    DIFF_N
};
static int s_diff;  // (cruise_enter reads it: NORMAL when nothing is saved)
// the difficulty of the next ride: the key (the title and the settings panel write it; a change in a ride waits for the
// next ride)
static void diff_load(void)
{
    s_diff = (int)store_get("cru_diff", DIFF_NORMAL);
    if (s_diff < 0 || s_diff >= DIFF_N) {
        s_diff = DIFF_NORMAL;
    }
}
static float s_mercy;
static person_t s_p[N_PEOPLE];
static gull_t s_gull[N_GULLS];
static part_t s_part[N_PART];
static float s_far_off;  // the far strip: its offset (the sun anchor at sunset)
static float s_banner_t;
static const char *s_banner;
static int s_phase_shown;
static float s_msg_t;
static char s_msg[64];

// the tokens (batch A): the things to ride over, and the surprises that they bring
enum {
    TK_TIME,
    TK_RAIN,
    TK_DANCE,
    TK_JUGGLE,
    TK_ELEPHANT,
    TK_BOAT,
    TK_FLAMINGO,
    TK_DISCO,
    TK_SWAP,
    TK_N
};
static const char *const TK_NAME[TK_N] = {"TIME FLIES",   "RAIN!",         "A DANCE PARTY",
                                          "THE JUGGLERS", "AN ELEPHANT?!", "A SPEED BOAT",
                                          "FLAMINGOS",    "DISCO!",        "A NEW WAY TO GO"};
static int s_pt;                  // the player type (PT_*)
static float s_pl_anim;           // the steps of the runner and the walker
static float s_dog_dy, s_dog_ty;  // the dog of the player: its row from the player's row
static float s_next_biker;        // the next cyclist of the promenade (not on the bike)
// ONE MORE SUNSET (sunset_quest.inc): the quest mode, the facing of the player (+1 right, -1 left),
// the dog when it runs free (world x, the feet row, its facing)
static bool s_quest;
static bool s_side_only;  // ONE MORE SUNSET: the side view only (no 3D copies, no dissolve picture)
static bool s_noplayer;   // SUNSET VIEW: no rider and no walker
static float s_quest_px;  // the quest: the world x of the player (the camera is free)
static int s_face = 1, s_dogface = 1;
static bool s_dogfree;
static float s_dogx, s_dogy;
static void quest_draws(void);
typedef struct {
    bool on;
    uint8_t kind;
    float x, y;  // world x, the feet row
} token_t;
#define N_TOK 2
static token_t s_tok[N_TOK];
static float s_next_tok;  // the ride time of the next token
static bool s_tok_used[TK_N];
static int s_tok_got[TK_N];     // the tokens taken (the test reads it)
static float s_ff;              // TIME FLIES: the ride seconds still to add
static float s_rain, s_rain_t;  // the rain: its level 0 .. 1, and its time left
static float s_hiss_t;
static float s_disco, s_disco_t;  // DISCO: its level 0 .. 1, and its time left
static float s_beat_t;
static struct {
    int st;          // 0 none, 1 on the sea, 2 to the shore, 3 on the sand
    float x, y, sx;  // a view x, the feet row, the sand x (on the sand)
} s_boat;
static float s_fl_t = -1;               // the flamingos: the time of the flight (-1 = none)
static int s_jug_a = -1, s_jug_b = -1;  // the two jugglers who throw the balls over the path
static float s_crowd_last = -100, s_crowd_z = 3 + ZK;
static int s_crowd_i = -1;  // the person that the crowd shot frames with the rider
static int s_crowd_n;       // the crowd shots (the test reads it)

// the demo, the fail, the saved ride
static bool s_demo;  // the demo ride: an autopilot, all the surprises, the views
static float s_demo_t;
static int s_demo_k;     // the next surprise of the demo
static bool s_failed;    // the ride ended with CHILL 0
static bool s_has_save;  // a ride was saved when the app closed (CONTINUE)
static int s_save_beach;
static int s_demo_bumps;  // the hits that the autopilot could not avoid (the test reads it)
#define HIT_D 1.8f        // a hit: the rows between the rider and the person (easy: a near contact)

// the missions of the ride: the plan, the offer, the place in the side view
enum {
    OF_NONE,
    OF_ANNOUNCE,
    OF_READY
};
static uint8_t s_plays[MI_N];   // the times played in this ride
static uint8_t s_offers[MI_N];  // the times offered
static float s_next_offer;      // the ride time of the next offer
static float s_last_offer_end = -100;
static int s_of, s_of_m;  // the offer state and its mission
static float s_of_t;      // the time in the offer state
static float s_place_x;   // the place: world x (sand: in sand units, x 0.5 parallax)
static int s_mis_done_n, s_mis_offer_n, s_mis_missed_n, s_mis_start_n;
static const char *s_last_mis_state = "-";
static int s_results[MI_N];  // the best result of each mission (for the end card)

// the camera
HOT static cam_t s_cam;
static float s_tz = 1, s_tcx, s_tcy;  // the soft targets: they follow the shot, the camera follows them
static int s_shot;
static float s_shot_t, s_shot_len, s_ev_x, s_ev_y, s_calm_mark;
static int s_shots_n;     // the shot changes (the test counts them)
static int s_zoom_moves;  // the changes of the zoom target (the test counts them)
static float s_zoom_target = 1;
static int s_cam_clamps;    // the hard stops at the limits (the test counts them)
static bool s_drone;        // the drone shot at the start of a ride
static int s_punch_i = -1;  // the person of a punch-in

// the first person missions
static int s_mission, s_tr;  // the mission, and the transition (1 in, 2 out)
static float s_tr_t;
static int s_tr_from_pov;
static float s_mis_t;      // the time in the mission
static float s_card_t;     // > 0: the result card shows
static int s_grade;        // the result: 0 .. 3 (see the engines)
static char s_result[40];  // the result line
// RALLY (matkot, footvolley, beach volley)
static float s_m_t, s_m_T;  // the ball: the time on its way, and the length of the way
static int s_m_dirb;        // 1 = to you, 0 = to the partner, 2 = missed (falls)
static int s_m_rally, s_m_best, s_m_miss, s_m_pose, s_m_my;
static float s_m_pose_t, s_m_my_t, s_m_word_t;
static bool s_m_tapped;
static const char *s_m_word;
// FRAME (the green flash, the wheel lights, the blue chair, the Peix, the first star)
static float s_f_t, s_f_ox, s_f_oy, s_f_in, s_f_shot_t, s_f_card_t, s_f_hold;
static int s_f_grade;  // -1 = not yet, 0 missed, 1 too late, 2 good, 3 the best
static int s_f_best;
static float s_f_dragx, s_f_dragy, s_f_dx0, s_f_dy0;
static float s_f_tx, s_f_ty;    // the target in the scene (art px)
static float s_f_lvx, s_f_lvy;  // the last view offset (the steadiness)
static float s_f_steady;        // the time that the view is steady
static uint16_t *s_photo;       // the photo (RGB565, art px)
static int s_photo_w, s_photo_h;
static bool s_photo_ok;
static int s_photo_mission;

// the end
static float s_end_t;
static int s_best_chill;

// the lines of the renderer (internal RAM)
HOT static uint8_t s_idx[ART_MAX];
HOT static uint16_t s_art[ART_MAX];
HOT static uint16_t s_line[SCR_WMAX] __attribute__((aligned(4)));  // (4-byte aligned: the 3D rows write it as pairs)
HOT static int16_t s_colx[SCR_WMAX];
HOT static uint8_t s_colh[SCR_WMAX];  // the half (0, 1) of its art pixel that each screen column shows
// HD sprites (ONE MORE SUNSET; 2x the art): in each art row, the sprite that owns each column (its box),
// the one under it, the pixel under them, and the pixel that the owning sprite left (a change = a front layer)
typedef struct {
    uint8_t own[ART_MAX], own2[ART_MAX];
    uint16_t under[ART_MAX], val[ART_MAX];
    int16_t cols[SCR_WMAX];
    int ncols;
} hdrow_t;
static hdrow_t *s_hdr[2];                           // one for each core (PSRAM; NULL: no HD)
static uint8_t *s_hd_px;                            // the inflated HD art (sunset_hd.inc)
static bool s_hd_on;                                // this frame draws the HD art
HOT static uint16_t s_lut_bg[256], s_lut_spr[256];  // in the byte order of the screen (swap16)
static uint16_t s_lut_pov[256];                     // the first-person palette

// The side view draws on two cores: core 0 (the app task) the even art rows, a worker on core 1
// the odd art rows. Each core has its own lines: s_rc[0] = the lines above, s_rc[1] = internal
// RAM from enter (NULL: one core).
typedef struct {
    uint8_t *idx;
    uint16_t *art, *line;
} rctx_t;
static rctx_t s_rc[2] = {{s_idx, s_art, s_line}, {NULL, NULL, NULL}};
static float s_pal_f[256][3];

// ---------------------------------------------------------------- helpers

static float frand(float a, float b)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return a + (b - a) * (float)(s_rng % 10000) / 10000.0f;
}

static int irand(int n)
{
    return (int)frand(0, (float)n) % (n > 0 ? n : 1);
}

static float clampf(float v, float a, float b)
{
    return v < a ? a : (v > b ? b : v);
}

static int pmod(int a, int m)
{
    int r = a % m;
    return r < 0 ? r + m : r;
}

static float lerpf(float a, float b, float t)
{
    return a + (b - a) * t;
}

// the 4 x 4 ordered dither of the art (layer.py): on if t > BAYER4[y & 3][x & 3]
static const uint8_t BAYER4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static bool dith(float t, int x, int y)
{
    return t > ((float)BAYER4[y & 3][x & 3] + 0.5f) / 16.0f;
}

// the RGB565 rounding of pal.to565 (round, then 5/6/5 bits), and back to 8 bits
static uint16_t to565(float r, float g, float b)
{
    int R = (int)nearbyintf(clampf(r, 0, 255)), G = (int)nearbyintf(clampf(g, 0, 255)),
        B = (int)nearbyintf(clampf(b, 0, 255));
    int r5 = (R * 31 + 127) / 255, g6 = (G * 63 + 127) / 255, b5 = (B * 31 + 127) / 255;
    return (uint16_t)((r5 << 11) | (g6 << 5) | b5);
}

static void from565(uint16_t c, float *r, float *g, float *b)
{
    int r5 = c >> 11, g6 = (c >> 5) & 63, b5 = c & 31;
    *r = (float)((r5 * 255 + 15) / 31);
    *g = (float)((g6 * 255 + 31) / 63);
    *b = (float)((b5 * 255 + 15) / 31);
}

static inline uint16_t swap16(uint16_t c)
{
    return (uint16_t)((c >> 8) | (c << 8));
}

static void text_sh(int x, int y, const char *s, int sc, uint16_t c)
{
    gfx_text(x + sc, y + sc, s, sc, rgb(20, 14, 34));
    gfx_text(x, y, s, sc, c);
}

static void text_center_sh(int y, const char *s, int sc, uint16_t c)
{
    text_sh((SCR_W - gfx_text_width(s, sc)) / 2, y, s, sc, c);
}

// the size of a text: 2 when it fits in w, else 1 (no text of size 1 where size 2 fits)
static int fit_sc(const char *s, int w)
{
    return gfx_text_width(s, 2) <= w ? 2 : 1;
}

// a line in the middle of the screen at size 2 when it fits (else 1); y is the top of a line of size 1, and a line at the
// bottom (up = true) grows up
static void text_plate_sh(int y, const char *s, int sc, uint16_t c)
{
    // a soft dark plate under a light text (light text is hard to read on the bright sky of SUNSET)
    int w = gfx_text_width(s, sc);
    gfx_darken_rect((SCR_W - w) / 2 - 4, y - 2, w + 8, 7 * sc + 4 + sc, 1);
    text_center_sh(y, s, sc, c);
}
#if BOARD_ROUND
#define RS(v) ((v) * SCR_W / 233)  // (a size of the round layout of CRUISE: the numbers are for the 1.75C, 233 px)
// the round frame of CRUISE: the half width of the circle of the square frame at the rows y0 .. y1 (the narrower end)
static int rd_half(int y0, int y1)
{
    float c = SCR_H * 0.5f, R = SCR_W * 0.5f, a = fabsf(y0 - c), b = fabsf(y1 - c), dy = a > b ? a : b;
    return dy >= R ? 0 : (int)sqrtf(R * R - dy * dy);
}
#endif
// (the round frame: the lines stay inside the circle)
#define FIT_W (SCR_W - 8 - (BOARD_ROUND ? 22 : 0))
static void text_fit_sh(int y, const char *s, uint16_t c, bool up)
{
    int sc = fit_sc(s, FIT_W);
    if (sc == 1) {
        // too wide for one line of size 2: two lines of size 2, cut at the space nearest the middle
        int n = (int)strlen(s), cut = -1;
        for (int i = 0; i < n; i++) {
            if (s[i] == ' ' && (cut < 0 || abs(i - n / 2) < abs(cut - n / 2))) {
                cut = i;
            }
        }
        char a[64], b[64];
        if (cut > 0 && cut < 63 && n - cut - 1 < 63) {
            memcpy(a, s, (size_t)cut);
            a[cut] = 0;
            while (cut > 0 && a[cut - 1] == ' ') {
                a[--cut] = 0;  // (no space at the end of the first line)
            }
            const char *r = s + cut;
            while (*r == ' ') {
                r++;
            }
            snprintf(b, sizeof b, "%s", r);
            if (fit_sc(a, FIT_W) == 2 && fit_sc(b, FIT_W) == 2) {
                int y0 = up ? y - 7 - 17 : y;
                text_plate_sh(y0, a, 2, c);
                text_plate_sh(y0 + 17, b, 2, c);
                return;
            }
        }
    }
    text_plate_sh(sc == 2 && up ? y - 7 : y, s, sc, c);
}

static const uint8_t *img_px(int i)
{
    return s_blob + B->img[i].off;
}

static const cru_frame_t *frame_of(int set, int f)
{
    int n = cru_set_n[set];
    return &cru_frame[cru_set_first[set] + pmod(f, n)];
}

// ---------------------------------------------------------------- sounds

static void music_duck(void);

static void voice(float f0, float f1, int ms, uint8_t wave, uint8_t vol, uint8_t lp, uint8_t hp, int delay_ms,
                  int attack)
{
    audio_voice_t v = {
            .delay = (uint32_t)delay_ms * AUDIO_SAMPLE_RATE / 1000,
            .dur = (uint32_t)ms * AUDIO_SAMPLE_RATE / 1000,
            .f0 = f0,
            .f1 = f1,
            .wave = wave,
            .vol = vol,
            .attack_ms = (uint16_t)attack,
            .shape = AUDIO_PERC,
            .lp = lp,
            .hp = hp,
    };
    audio_play(&v);
}

static void snd_bell(void)
{
    music_duck();
    voice(2637, 2637, 520, W_SINE, 26, 0, 0, 0, 1);
    voice(3951, 3951, 300, W_SINE, 12, 0, 0, 0, 1);
    voice(2637, 2637, 420, W_SINE, 18, 0, 0, 120, 1);
}

static void snd_shout(bool big)
{
    music_duck();
    float f = frand(330, 480);
    voice(f, f * 0.72f, big ? 220 : 140, W_SAW, big ? 20 : 12, 110, 0, 0, 8);
    voice(f * 2.1f, f * 1.4f, big ? 160 : 90, W_SQUARE, big ? 8 : 5, 90, 0, 10, 8);
}

static void snd_tok(bool far)
{
    if (!far) {
        music_duck();
    }
    voice(far ? 900 : 1150, far ? 640 : 700, 26, W_TRI, far ? 18 : 42, 0, 0, 0, 0);
    voice(6000, 3000, 8, W_NOISE, far ? 6 : 14, 0, 140, 0, 0);
}

static void snd_wave(void)
{
    voice(900, 500, 1900, W_NOISE, (uint8_t)(8 + irand(5)), 26, 0, 0, 800);
}

static void snd_gull(void)
{
    float f = frand(1500, 1900);
    voice(f, f * 0.7f, 120, W_SQUARE, 5, 120, 0, 0, 10);
    voice(f * 1.05f, f * 0.75f, 110, W_SQUARE, 4, 120, 0, 170, 10);
}

static void snd_shutter(void)
{
    music_duck();
    voice(5000, 2000, 14, W_NOISE, 26, 0, 180, 0, 0);
    voice(4000, 1500, 18, W_NOISE, 20, 0, 160, 60, 0);
}

static void snd_chime(int n)
{
    static const float N[] = {523.3f, 659.3f, 784.0f, 1046.5f, 1318.5f};
    for (int i = 0; i < n && i < 5; i++) {
        voice(N[i], N[i], 380, W_SINE, 18, 0, 0, i * 90, 4);
    }
}

// ---------------------------------------------------------------- the music
// The own MIDI pieces of the composer (cruise_music.c, NOTICE.md), a playlist for each light phase (midi_bg.c): the
// start tune plays first, then the music fades in. A mission holds the piece that plays (it
// loops) at a lower level; a sound effect ducks the music for a short time.

#define MUSIC_VOL     72    // the master volume of the music in the ride
#define MUSIC_POV_VOL 48    // in a first-person mission
#define MUSIC_END_VOL 40    // under the end card
#define MUSIC_VOICES  24    // of the 32 synth voices; the rest are for the sounds
#define MUSIC_WAIT_S  2.4f  // the start tune, then the music

static float s_mus_wait = -1;  // > 0: the start tune plays; the music starts after it
static bool s_mus_on;
static int s_mus_phase;
static float s_mus_vol, s_mus_target = MUSIC_VOL;

static void music_reset(void)
{
    midi_bg_end();
    s_mus_on = false;
    s_mus_wait = -1;
    s_mus_phase = 0;
    s_mus_vol = 0;
    s_mus_target = MUSIC_VOL;
}

static void cruise_music_phase(float phase)
{
    int p = (int)phase;
    s_mus_phase = p < 0 ? 0 : p > 4 ? 4 : p;
    if (s_mus_on) {
        midi_bg_set_phase(s_mus_phase);
    }
}

static void cruise_music_mission(bool on)
{
    if (s_mus_on) {
        midi_bg_hold(on);
    }
    s_mus_target = on ? MUSIC_POV_VOL : MUSIC_VOL;
}

static void music_duck(void)
{
    if (s_mus_on) {
        midi_bg_duck(55, 350);
    }
}

static void music_update(float rdt)
{
    if (s_mus_wait > 0) {
        s_mus_wait -= rdt;
        if (s_mus_wait <= 0) {
            s_mus_wait = -1;
            s_mus_vol = 0;
            midi_bg_volume(0);
            midi_bg_set_phase(s_mus_phase);
            midi_bg_hold(false);
            midi_bg_start();
            s_mus_on = true;
        }
    }
    if (!s_mus_on) {
        return;
    }
    // the fade: in about 3 s, down a little faster
    float d = s_mus_target - s_mus_vol;
    s_mus_vol += clampf(d, -rdt * 30, rdt * 25);
    midi_bg_volume((int)(s_mus_vol + 0.5f));
    midi_bg_service();  // loads the next piece before it is needed
}

// ---------------------------------------------------------------- the art

// The span tables of the sparse layers: for each row, the runs of solid pixels. The renderer
// reads only these pixels from PSRAM (the near palms, the far coast and the clouds are mostly
// clear: a full row read would cost about 5 times more PSRAM time).
typedef struct {
    uint16_t a, n;  // the first pixel and the length of a run
} span_t;
typedef struct {
    int img;
    uint32_t *row;  // h + 1 entries: the first span of each row
    span_t *sp;
} spans_t;
enum {
    SP_CLOUDS,
    SP_FAR,
    SP_SAND,
    SP_PROM,
    SP_FORE,
    SP_COUNT
};
static spans_t s_spans[SP_COUNT];

static void free_spans(void)
{
    for (int i = 0; i < SP_COUNT; i++) {
        heap_caps_free(s_spans[i].row);
        heap_caps_free(s_spans[i].sp);
        s_spans[i].row = NULL;
        s_spans[i].sp = NULL;
    }
}

static bool make_spans(int k, int img)
{
    const cru_img_t *im = &B->img[img];
    const uint8_t *px = s_blob + im->off;
    uint32_t n = 0;
    for (int y = 0; y < im->h; y++) {
        const uint8_t *r = px + (size_t)y * im->w;
        for (int x = 0; x < im->w; x++) {
            if (r[x] && (x == 0 || !r[x - 1])) {
                n++;
            }
        }
    }
    spans_t *t = &s_spans[k];
    t->img = img;
    t->row = heap_caps_malloc(sizeof(uint32_t) * (size_t)(im->h + 1), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    t->sp = heap_caps_malloc(sizeof(span_t) * (size_t)(n ? n : 1), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!t->row || !t->sp) {
        return false;
    }
    n = 0;
    for (int y = 0; y < im->h; y++) {
        t->row[y] = n;
        const uint8_t *r = px + (size_t)y * im->w;
        int x = 0;
        while (x < im->w) {
            if (!r[x]) {
                x++;
                continue;
            }
            int a = x;
            while (x < im->w && r[x]) {
                x++;
            }
            t->sp[n++] = (span_t){(uint16_t)a, (uint16_t)(x - a)};
        }
    }
    t->row[im->h] = n;
    return true;
}

// The art of the beach s_beach: inflate its blob into PSRAM (once for each beach), then the span
// tables. The old beach is freed first.
static bool lod_build(void);
static void lod_free(void);

static bool load_art(void)
{
    if (s_blob_ok && s_blob_beach == s_beach) {
        return true;
    }
    free_spans();
    lod_free();
    heap_caps_free(s_blob);
    s_blob = NULL;
    s_blob_ok = false;
    B = &cru_beach[s_beach];
    s_blob = heap_caps_malloc(B->blob_len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_blob) {
        s_blob = malloc(B->blob_len);
    }
    if (!s_blob) {
        return false;
    }
    // tinfl_decompress_mem_to_mem() keeps its 11 KB state on the stack: too much for the app
    // task. This one keeps it on the heap.
    // The buffer = the sprite frames (cru_spr_z, the same for all beaches), then the blob of the beach
    // (its images and its 3 palettes).
    tinfl_decompressor *d = heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_8BIT);
    if (!d) {
        return false;
    }
    tinfl_init(d);
    size_t in = cru_spr_zlen, out = cru_spr_len;
    tinfl_status st = tinfl_decompress(d, cru_spr_z, &in, s_blob, s_blob, &out,
                                       TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    s_blob_ok = st == TINFL_STATUS_DONE && out == cru_spr_len;
    if (s_blob_ok) {
        uint8_t *b2 = s_blob + cru_spr_len;
        tinfl_init(d);
        in = B->blob_zlen;
        out = B->blob_len - cru_spr_len;
        st = tinfl_decompress(d, B->blob_z, &in, b2, b2, &out,
                              TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        s_blob_ok = st == TINFL_STATUS_DONE && out == B->blob_len - cru_spr_len;
    }
    heap_caps_free(d);
    if (!s_blob_ok) {
        ESP_LOGE(TAG, "art inflate failed (%d, %u bytes)", (int)st, (unsigned)out);
        return false;
    }
    static const int SP_IMG[SP_COUNT] = {CRU_IMG_CLOUDS, CRU_IMG_FAR, CRU_IMG_SAND, CRU_IMG_PROM, CRU_IMG_FORE};
    for (int i = 0; i < SP_COUNT; i++) {
        if (!make_spans(i, SP_IMG[i])) {
            free_spans();
            s_blob_ok = false;
            return false;
        }
    }
    s_blob_beach = s_beach;
    if (!s_side_only && !lod_build()) {
        ESP_LOGW(TAG, "no memory for the near copies of the people (3D view)");
    }
    return true;
}

// a blended palette of the phase t (no colour cycling) into p
static void blend_pal(const uint8_t (*pal)[256][3], float t, float (*p)[3])
{
    t = clampf(t, 0, (float)(CRU_PHASES - 1));
    int i = (int)t;
    if (i > CRU_PHASES - 2) {
        i = CRU_PHASES - 2;
    }
    float u = t - (float)i;
    for (int k = 0; k < 256; k++) {
        for (int c = 0; c < 3; c++) {
            p[k][c] = (float)pal[i][k][c] * (1 - u) + (float)pal[i + 1][k][c] * u;
        }
    }
}

// the colour cycling of the art (tlv.py): the glitter, the waves, the foam, the warning lights
static void cycle_pal(float (*p)[3], int step)
{
    float gb[3], wb[3], fb[3];
    static const float GF[4] = {1.0f, 0.45f, 0.12f, 0.0f}, WF[4] = {1.0f, 0.6f, 0.2f, 0.6f};
    static const float FF[6] = {1.0f, 0.7f, 0.35f, 0.1f, 0.0f, 0.0f};
    memcpy(gb, p[CRU_I_GL0], sizeof(gb));
    memcpy(wb, p[CRU_I_WV0], sizeof(wb));
    memcpy(fb, p[CRU_I_FOAM0], sizeof(fb));
    for (int k = 0; k < 4; k++) {
        float f = GF[(k + step) % 4];
        float w = WF[(k + step / 2) % 4];
        float o = FF[pmod(step / 2 - k, 6)];
        for (int c = 0; c < 3; c++) {
            p[CRU_I_GL0 + k][c] = gb[c] * f + p[CRU_I_SEA_M0][c] * (1 - f);
            p[CRU_I_WV0 + k][c] = wb[c] * w + p[CRU_I_SEA_N0][c] * (1 - w);
            p[CRU_I_FOAM0 + k][c] = fb[c] * o + p[CRU_I_WET][c] * (1 - o);
        }
    }
    if ((step / 6) % 2) {
        memcpy(p[CRU_I_WARN], p[CRU_I_FAR_DARK], sizeof(p[0]));
    }
}

// the palettes of the phase t: a blend of two phases, then the colour cycling. The first-person
// palette only in a mission (or its transition).
// the rain: a darker, bluer light (not on the glowing colours of the tokens)
static void rain_tint(float (*p)[3], bool spr)
{
    float r = s_rain;
    if (r <= 0) {
        return;
    }
    for (int k = 0; k < 256; k++) {
        if (spr && k >= CRU_S_GLOW_R && k <= CRU_S_GLOW_C) {
            continue;
        }
        float g = (p[k][0] + p[k][1] + p[k][2]) / 3;
        for (int c = 0; c < 3; c++) {
            float v = lerpf(p[k][c], g, 0.35f * r);  // less colour
            p[k][c] = v * (1 - 0.32f * r) + (c == 2 ? 26.0f : 12.0f) * r;
        }
    }
}

// the 3 palettes of the beach (k: 0 the scene, 1 the people, 2 the first person) are at the end of its buffer
typedef const uint8_t (*beach_pal_t)[256][3];
static beach_pal_t beach_pal(int k)
{
    return (beach_pal_t)(s_blob + B->blob_len - (size_t)(3 - k) * CRU_PHASES * 256 * 3);
}

static void make_palettes(float t, int step)
{
    if (!s_blob_ok) {
        return;
    }
    blend_pal(beach_pal(0), t, s_pal_f);
    cycle_pal(s_pal_f, step);
    rain_tint(s_pal_f, false);
    for (int k = 0; k < 256; k++) {
        s_lut_bg[k] = swap16(to565(s_pal_f[k][0], s_pal_f[k][1], s_pal_f[k][2]));
    }
    blend_pal(beach_pal(1), t, s_pal_f);
    rain_tint(s_pal_f, true);
    for (int k = 0; k < 256; k++) {
        s_lut_spr[k] = swap16(to565(s_pal_f[k][0], s_pal_f[k][1], s_pal_f[k][2]));
    }
    if (s_state == ST_MISSION || s_tr) {
        blend_pal(beach_pal(2), t, s_pal_f);
        cycle_pal(s_pal_f, step);
        for (int k = 0; k < 256; k++) {
            s_lut_pov[k] = swap16(to565(s_pal_f[k][0], s_pal_f[k][1], s_pal_f[k][2]));
        }
    }
}

static float sun_alt(float t)
{
    return t <= 1 ? 24 - 24 * t : -8 * (t - 1);
}

static float shadow_k(float t)
{
    return t < 2.2f ? fmaxf(0, 1 - t * 0.45f) : 0;
}

static float lamp_k(float t)
{
    static const float L[5] = {0, 0.15f, 1, 1, 1};
    t = clampf(t, 0, 4);
    int i = (int)t;
    if (i > 3) {
        i = 3;
    }
    return lerpf(L[i], L[i + 1], t - (float)i);
}

// ---------------------------------------------------------------- the renderer: drawables

typedef struct {
    const uint8_t *px;
    int16_t x, top;  // the left column and the top row (view art)
    uint8_t w, h;
    bool mirror;
    int16_t feet;
    // the long shadow
    int8_t ln;
    float scx, sk;
    uint8_t cmin, cmax;
    bool sand;           // drawn before the promenade layer (on the sand)
    const uint8_t *hpx;  // the HD frame (2x; NULL: none) and its size
    uint8_t hw, hh;
} draw_t;

#define N_DRAW 48
static draw_t s_draw[N_DRAW];
static int s_ndraw;

// the leashes: from the walker's hand to the dog's collar, with a sag (view art)
#define N_LEASH 8
typedef struct {
    float x0, y0, x1, y1;
} leash_t;
static leash_t s_leash[N_LEASH];
static int s_nleash;

static void leash_row(const rctx_t *rc, int Y, int X0, int n)
{
    uint16_t *s_art = rc->art;
    if (s_hd_on) {
        return;  // (the HD art: the quest draws the leash on the screen)
    }
    for (int i = 0; i < s_nleash; i++) {
        const leash_t *l = &s_leash[i];
        float top = fminf(l->y0, l->y1), bot = fmaxf(l->y0, l->y1) + 2.6f;
        if ((float)Y < top - 1 || (float)Y > bot + 1) {
            continue;
        }
        float len = fabsf(l->x1 - l->x0) + fabsf(l->y1 - l->y0);
        int ns = (int)(len * 1.5f) + 2;
        for (int k = 0; k <= ns; k++) {
            float t = (float)k / (float)ns;
            float x = lerpf(l->x0, l->x1, t), y = lerpf(l->y0, l->y1, t) + 2.5f * sinf(PI_F * t);
            if ((int)floorf(y) != Y) {
                continue;
            }
            int c = (int)floorf(x) - X0;
            if (c >= 0 && c < n) {
                s_art[c] = s_lut_spr[CRU_S_LEASH];
            }
        }
    }
}

// the HD frame of a sprite, if the HD art has its set
static void hd_attach(draw_t *d, int set, int f)
{
    for (int i = 0; i < (int)(sizeof SHD_SET / sizeof SHD_SET[0]); i++) {
        if (SHD_SET[i].set != set) {
            continue;
        }
        const shd_frame_t *h = &SHD_FRAME[SHD_SET[i].first + pmod(f, SHD_SET[i].n)];
        if (h->w != d->w * 2 || h->h != d->h * 2) {
            return;
        }
        d->hpx = s_hd_px + h->off;
        d->hw = h->w;
        d->hh = h->h;
        return;
    }
}

static void add_draw(int set, int f, float view_x, int feet, bool mirror, bool shadow, bool sand)
{
    if (s_ndraw >= N_DRAW) {
        return;
    }
    const cru_frame_t *fr = frame_of(set, f);
    draw_t *d = &s_draw[s_ndraw++];
    d->px = s_blob + fr->off;
    d->w = fr->w;
    d->h = fr->h;
    d->x = (int16_t)((int)view_x - fr->w / 2);
    d->feet = (int16_t)feet;
    d->top = (int16_t)(feet - fr->h + 1);
    d->mirror = mirror;
    d->sand = sand;
    d->cmin = mirror ? (uint8_t)(fr->w - 1 - fr->cmax) : fr->cmin;
    d->cmax = mirror ? (uint8_t)(fr->w - 1 - fr->cmin) : fr->cmax;
    d->sk = shadow ? shadow_k(s_t) : 0;
    d->ln = (int8_t)(d->sk > 0 ? (int)nearbyintf(3 + 6 * d->sk) : 0);
    d->scx = (float)d->x + (float)(d->cmin + d->cmax) / 2.0f + 0.5f;
    d->hpx = NULL;
    if (s_hd_on) {
        hd_attach(d, set, f);
    }
}

static int cmp_draw(const void *a, const void *b)
{
    const draw_t *p = a, *q = b;
    return p->feet - q->feet;
}

// a pixel through the long shadow: img * (1 - 0.4 sk) + amb * 0.4 sk * 0.3 (render.py)
static uint16_t shade_px(uint16_t c, float sk)
{
    float r, g, b;
    from565(swap16(c), &r, &g, &b);
    float k = 1 - 0.40f * sk, a = 0.40f * sk * 0.3f;
    return swap16(to565(r * k + 74 * a, g * k + 74 * a, b * k + 138 * a));
}

static void draw_row_sprites(const rctx_t *rc, int Y, int X0, int n, bool sand)
{
    uint16_t *s_art = rc->art;
    hdrow_t *hr = s_hd_on ? s_hdr[rc == &s_rc[1]] : NULL;
    for (int i = 0; i < s_ndraw; i++) {
        const draw_t *d = &s_draw[i];
        if (d->sand != sand) {
            continue;
        }
        // the shadow: toward us, a little to the left, thinner at its end (Barcelona: the sun is
        // behind us, the shadow falls away, up the screen; the body is drawn over it)
        bool away = (B->flags & CRU_F_SUN_BEHIND) != 0;
        if (d->ln > 0 && (away ? (Y < d->feet && Y >= d->feet - d->ln) : (Y > d->feet && Y <= d->feet + d->ln))) {
            int r = away ? d->feet - 1 - Y : Y - d->feet - 1;
            float half = fmaxf(0.6f, (float)(d->cmax - d->cmin) * 0.32f * (1 - (float)r / (float)(d->ln + 2)));
            float xc = d->scx - (float)r * 0.45f;
            int a = (int)floorf(xc - half), b = (int)ceilf(xc + half);
            for (int x = a; x < b; x++) {
                int k = x - X0;
                if (k < 0 || k >= n) {
                    continue;
                }
                if (r < d->ln - 2 || dith(0.5f, x, Y)) {
                    s_art[k] = shade_px(s_art[k], d->sk);
                }
            }
        }
        if (Y < d->top || Y >= d->top + d->h) {
            continue;
        }
        const uint8_t *row = d->px + (size_t)(Y - d->top) * d->w;
        int a = d->x - X0;
        int h0 = a < 0 ? 0 : a, h1 = a + d->w > n ? n : a + d->w;
        if (hr && d->hpx) {
            for (int k = h0; k < h1; k++) {
                if (hr->own[k]) {
                    hr->own2[k] = hr->own[k];  // (a third sprite: the lowest one goes)
                } else {
                    hr->under[k] = s_art[k];
                }
                hr->own[k] = (uint8_t)(i + 1);
            }
        }
        for (int c = 0; c < d->w; c++) {
            int k = a + c;
            if (k < 0 || k >= n) {
                continue;
            }
            uint8_t v = row[d->mirror ? d->w - 1 - c : c];
            if (v) {
                s_art[k] = s_lut_spr[v];
            }
        }
        if (hr && d->hpx) {
            for (int k = h0; k < h1; k++) {
                hr->val[k] = s_art[k];
            }
        }
    }
}

// ---------------------------------------------------------------- the renderer: the side view

// a sparse strip through its spans: on s_idx (art == false) or on the colour line
static void span_row(const rctx_t *rc, int k, int Y, int X0, int n, int ox, bool art)
{
    uint8_t *s_idx = rc->idx;
    uint16_t *s_art = rc->art;
    const spans_t *t = &s_spans[k];
    const cru_img_t *im = &B->img[t->img];
    int r = Y - im->y0;
    if (r < 0 || r >= im->h) {
        return;
    }
    const uint8_t *row = img_px(t->img) + (size_t)r * im->w;
    int start = pmod(X0 + ox, im->w);
    for (uint32_t s = t->row[r]; s < t->row[r + 1]; s++) {
        int a = t->sp[s].a, len = t->sp[s].n;
        // the run shows at the view index a - start (and one strip width before or after)
        for (int rep = -1; rep <= 1; rep++) {
            int k0 = a - start + rep * im->w;
            int lo = k0 < 0 ? 0 : k0, hi = k0 + len > n ? n : k0 + len;
            if (lo >= hi) {
                continue;
            }
            const uint8_t *src = row + a + (lo - k0);
            if (art) {
                for (int i = lo; i < hi; i++) {
                    s_art[i] = s_lut_bg[*src++];
                }
            } else {
                memcpy(s_idx + lo, src, (size_t)(hi - lo));
            }
        }
    }
}

// a fixed layer (the sky, the sea): the view x 0 is at CRU_WIDE_OFF; out of the image, the edge
// pixels repeat
static void fixed_row(const rctx_t *rc, int img, int Y, int X0, int n)
{
    uint8_t *s_idx = rc->idx;
    const cru_img_t *im = &B->img[img];
    int r = Y - im->y0;
    if (r < 0) {
        r = 0;
    }
    if (r >= im->h) {
        r = im->h - 1;
    }
    const uint8_t *row = img_px(img) + (size_t)r * im->w;
    int x0 = X0 + CRU_WIDE_OFF, i = 0;
    for (; i < n && x0 + i < 0; i++) {
        s_idx[i] = row[0];
    }
    int m = n - i;
    if (x0 + i + m > im->w) {
        m = im->w - (x0 + i);
    }
    if (m > 0) {
        memcpy(s_idx + i, row + x0 + i, (size_t)m);
        i += m;
    }
    for (; i < n; i++) {
        s_idx[i] = row[im->w - 1];
    }
}

// the sun disc on the sky row (tlv.draw_sun); alt = the rows of its centre over the horizon
static void sun_row(const rctx_t *rc, int Y, int X0, int n, float alt)
{
    uint8_t *s_idx = rc->idx;
    if (alt <= -6 || (B->flags & CRU_F_SUN_BEHIND)) {
        return;
    }
    float sx = (float)(CRU_SUN_X - CRU_WIDE_OFF);
    float cy = (float)CRU_HORIZON - alt;
    if (Y < (int)(cy - 10) || Y >= (int)(cy + 11) || Y < 0 || Y >= CRU_HORIZON) {
        return;
    }
    float r = 5.0f, ry = r * (0.72f + 0.28f * clampf(alt / 8.0f, 0, 1));
    for (int x = (int)(sx - 10); x < (int)(sx + 11); x++) {
        int k = x - X0;
        if (k < 0 || k >= n) {
            continue;
        }
        float dx = ((float)x + 0.5f - sx) / r, dy = ((float)Y + 0.5f - cy) / ry;
        float d = sqrtf(dx * dx + dy * dy);
        if (d <= 0.55f) {
            s_idx[k] = CRU_I_SUN_CORE;
        } else if (d <= 0.85f) {
            s_idx[k] = CRU_I_SUN_MID;
        } else if (d <= 1.0f) {
            s_idx[k] = CRU_I_SUN_EDGE;
        } else if (d <= 1.22f) {
            s_idx[k] = CRU_I_SUN_HALO;
        } else if (d <= 1.6f && dith(0.25f, x, Y)) {
            s_idx[k] = CRU_I_SUN_HALO;
        }
    }
}

// the lamps glow at dusk: stepped rings (render.py), added to the colour
static void glow_row(const rctx_t *rc, int Y, int X0, int n, float lk)
{
    uint16_t *s_art = rc->art;
    if (lk <= 0) {
        return;
    }
    for (int l = 0; l < B->lamps; l++) {
        float ly = B->lamp_y[l];
        if ((float)Y < ly - 10 || (float)Y > ly + 10) {
            continue;
        }
        float base = fmodf(B->lamp_x[l] - s_scroll, (float)CRU_PROM_W);
        if (base < 0) {
            base += (float)CRU_PROM_W;
        }
        for (int inst = -1; inst <= 1; inst++) {
            float cx = base + (float)CRU_PROM_W * (float)inst;
            if (cx + 13 < (float)X0 || cx - 13 > (float)(X0 + n)) {
                continue;
            }
            for (int x = (int)(cx - 12); x < (int)(cx + 13); x++) {
                int k = x - X0;
                if (k < 0 || k >= n) {
                    continue;
                }
                float dx = (float)x + 0.5f - cx, dy = ((float)Y + 0.5f - ly) * 1.1f;
                float d = sqrtf(dx * dx + dy * dy), a = 0;
                if (d < 3.5f) {
                    a = 0;
                } else if (d < 6) {
                    a = 0.28f;
                } else if (d < 9) {
                    a = dith(0.75f, x, Y) ? 0.14f : 0.07f;
                } else if (d < 12) {
                    a = dith(0.4f, x, Y) ? 0.07f : 0;
                }
                if (a > 0) {
                    float r, g, b;
                    from565(swap16(s_art[k]), &r, &g, &b);
                    a *= lk;
                    s_art[k] = swap16(to565(fminf(255, r + 255 * a), fminf(255, g + 200 * a), fminf(255, b + 120 * a)));
                }
            }
        }
    }
}

// the gulls (the people palette), in the view
static void gulls_row(const rctx_t *rc, int Y, int X0, int n)
{
    uint16_t *s_art = rc->art;
    for (int i = 0; i < N_GULLS; i++) {
        const gull_t *g = &s_gull[i];
        int gy = (int)g->y;
        if (Y < gy || Y >= gy + 3) {
            continue;
        }
        int f = g->glide ? 4 : (int)g->ph % 4;
        const cru_frame_t *fr = frame_of(CRU_SET_GULL, f);
        const uint8_t *row = s_blob + fr->off + (size_t)(Y - gy) * fr->w;
        int gx = (int)g->x;
        for (int c = 0; c < fr->w; c++) {
            int k = gx + c - X0;
            if (k < 0 || k >= n) {
                continue;
            }
            if (row[c]) {
                s_art[k] = s_lut_spr[row[c]];
            }
        }
    }
}

// the flamingos (the people palette), in the view: a V that rises from the shore into the sky
#define N_FLAM 9
static bool flam_pos(int k, float *x, float *y)
{
    if (s_fl_t < 0) {
        return false;
    }
    int row = (k + 1) / 2, side = k % 2 ? -1 : 1;
    *x = -30.0f + s_fl_t * 42.0f - (float)row * 11.0f;
    *y = (float)CRU_SHORE + 6 - s_fl_t * 9.0f + (float)(row * side) * 4.0f + 1.5f * sinf(s_fl_t * 2 + (float)k);
    return true;
}

static void flamingo_row(const rctx_t *rc, int Y, int X0, int n)
{
    if (s_fl_t < 0) {
        return;
    }
    uint16_t *s_art = rc->art;
    for (int k = 0; k < N_FLAM; k++) {
        float fx, fy;
        flam_pos(k, &fx, &fy);
        const cru_frame_t *fr = frame_of(CRU_SET_FLAMINGO, (int)(s_fl_t * 9) + k);
        int gy = (int)fy - fr->h / 2;
        if (Y < gy || Y >= gy + fr->h) {
            continue;
        }
        const uint8_t *row = s_blob + fr->off + (size_t)(Y - gy) * fr->w;
        int gx = (int)fx;
        for (int c = 0; c < fr->w; c++) {
            int x = gx + c - X0;
            if (x >= 0 && x < n && row[c]) {
                s_art[x] = s_lut_spr[row[c]];
            }
        }
    }
}

// DISCO: coloured light spots that sweep over the promenade (added to the colour)
static void disco_row(const rctx_t *rc, int Y, int X0, int n)
{
    if (s_disco <= 0 || Y < CRU_FEET_FAR - 12 || Y > CRU_FEET_NEAR + 2) {
        return;
    }
    static const uint8_t COL[5][3] = {{255, 60, 200}, {60, 230, 255}, {255, 230, 60}, {90, 255, 120}, {170, 110, 255}};
    uint16_t *s_art = rc->art;
    for (int k = 0; k < 5; k++) {
        float cx = fmodf((float)k * 137.0f + s_anim_t * (k % 2 ? 46.0f : -38.0f), (float)CRU_VIEW_W + 40);
        if (cx < 0) {
            cx += (float)CRU_VIEW_W + 40;
        }
        cx -= 20;
        float cy = (float)CRU_FEET_BIKE - 2 + 8.0f * sinf(s_anim_t * 1.3f + (float)k * 1.7f);
        float dy = ((float)Y + 0.5f - cy) / 3.2f;
        if (fabsf(dy) >= 1) {
            continue;
        }
        float half = 9.0f * sqrtf(1 - dy * dy);
        for (int x = (int)(cx - half); x <= (int)(cx + half); x++) {
            int c = x - X0;
            if (c < 0 || c >= n) {
                continue;
            }
            float a = 0.42f * s_disco * (dith(0.7f, x, Y) ? 1.0f : 0.6f), r, g, b;
            from565(swap16(s_art[c]), &r, &g, &b);
            s_art[c] = swap16(
                    to565(fminf(255, r + COL[k][0] * a), fminf(255, g + COL[k][1] * a), fminf(255, b + COL[k][2] * a)));
        }
    }
}

// one art row of the side view into rc->art (X0 .. X0 + n - 1)
static void compose_row(const rctx_t *rc, int Y, int X0, int n)
{
    uint8_t *s_idx = rc->idx;
    uint16_t *s_art = rc->art;
    hdrow_t *hr = s_hd_on ? s_hdr[rc == &s_rc[1]] : NULL;
    if (hr) {
        memset(hr->own, 0, (size_t)n);
        memset(hr->own2, 0, (size_t)n);
    }
    int oc = (int)floorf(s_scroll * 0.03f + floorf(s_anim_t * 10) * 0.15f);
    int of = (int)floorf(s_scroll * 0.08f + s_far_off);
    if (Y < CRU_HORIZON) {
        fixed_row(rc, CRU_IMG_SKY, Y, X0, n);
        sun_row(rc, Y, X0, n, sun_alt(s_t));
        span_row(rc, SP_CLOUDS, Y, X0, n, oc, false);
        span_row(rc, SP_FAR, Y, X0, n, of, false);
    } else if (Y < CRU_SHORE) {
        fixed_row(rc, CRU_IMG_SEA, Y, X0, n);
    } else {
        memset(s_idx, 0, (size_t)n);
    }
    span_row(rc, SP_SAND, Y, X0, n, (int)floorf(s_scroll * 0.5f), false);
    for (int i = 0; i < n; i++) {
        s_art[i] = s_lut_bg[s_idx[i]];
    }
    draw_row_sprites(rc, Y, X0, n, true);
    span_row(rc, SP_PROM, Y, X0, n, (int)floorf(s_scroll), true);
    draw_row_sprites(rc, Y, X0, n, false);
    leash_row(rc, Y, X0, n);
    gulls_row(rc, Y, X0, n);
    flamingo_row(rc, Y, X0, n);
    span_row(rc, SP_FORE, Y, X0, n, (int)floorf(s_scroll * 1.6f), true);
    glow_row(rc, Y, X0, n, lamp_k(s_t));
    disco_row(rc, Y, X0, n);
    if (hr) {
        for (int k = 0; k < n; k++) {
            if (hr->own[k] && s_art[k] != hr->val[k]) {
                hr->own[k] = 0;
            }
        }
    }
}

// the view limits of the camera: the wide sky must cover the view
static void cam_limits(float z, float *x0, float *x1, float *y0, float *y1)
{
    const cru_img_t *sky = &B->img[CRU_IMG_SKY];
    float hw = (float)SCR_W / (2 * z), hh = (float)SCR_H / (2 * z);
    *x0 = (float)(-CRU_WIDE_OFF) + hw;
    *x1 = (float)(sky->w - CRU_WIDE_OFF) - hw;
    *y0 = (float)CRU_SKY_TOP + hh;
    *y1 = (float)CRU_SCENE_H - hh;
    if (*x0 > *x1) {
        *x0 = *x1 = ((float)sky->w * 0.5f - (float)CRU_WIDE_OFF);
    }
    if (*y0 > *y1) {
        *y0 = *y1 = ((float)CRU_SKY_TOP + (float)CRU_SCENE_H) * 0.5f;
    }
}

// the columns of the screen in the art: returns X0 and the count
static int make_cols(float z, float cx, int *x0)
{
    int lo = 1 << 30, hi = -(1 << 30);
    for (int sx = 0; sx < SCR_W; sx++) {
        float fx = cx + ((float)sx + 0.5f - SCR_W * 0.5f) / z;
        int X = (int)floorf(fx);
        s_colx[sx] = (int16_t)X;
        s_colh[sx] = fx - (float)X >= 0.5f;
        if (X < lo) {
            lo = X;
        }
        if (X > hi) {
            hi = X;
        }
    }
    int n = hi - lo + 1;
    if (n > ART_MAX) {
        n = ART_MAX;
    }
    for (int sx = 0; sx < SCR_W; sx++) {
        int k = s_colx[sx] - lo;
        s_colx[sx] = (int16_t)(k < n ? k : n - 1);
    }
    *x0 = lo;
    return n;
}

static void collect_draws(void);

// the frame of the side view (set by render_side, read by the two cores)
static int s_rX0, s_rn;
static float s_rz, s_rcy;
static bool s_rident;  // zoom 1: each screen column is its art column

// the screen rows whose art row has this parity (part 0 or 1 of 2), or all (parts 1)
// the dissolve of a view change into the side view (16 = all pixels)
static int s_side_mask = 16;
// the dissolve: the kept picture of the old view (NULL: the frame has the old view already)
static const uint16_t *s_dis_snap;

static void put_row(uint16_t *dst, const uint16_t *src, int sy)
{
    if (s_side_mask >= 16) {
        memcpy(dst, src, SCR_W * sizeof(uint16_t));
        return;
    }
    const uint8_t *bay = BAYER4[(sy >> 1) & 3];
    if (s_dis_snap) {
        const uint16_t *old = s_dis_snap + (size_t)sy * SCR_W;
        for (int sx = 0; sx < SCR_W; sx++) {
            dst[sx] = bay[(sx >> 1) & 3] < s_side_mask ? src[sx] : old[sx];
        }
        return;
    }
    for (int sx = 0; sx < SCR_W; sx++) {
        if (bay[(sx >> 1) & 3] < s_side_mask) {
            dst[sx] = src[sx];
        }
    }
}

// the HD pixel of an owned art column k, at the screen column sx (half hy of the art row Y)
static inline uint16_t hd_px(const hdrow_t *hr, int k, int sx, int Y, int hy)
{
    for (int lev = 0; lev < 2; lev++) {
        int o = lev ? hr->own2[k] : hr->own[k];
        if (!o) {
            break;
        }
        const draw_t *d = &s_draw[o - 1];
        int u = (s_rX0 + k - d->x) * 2 + s_colh[sx], v = (Y - d->top) * 2 + hy;
        if (d->mirror) {
            u = d->hw - 1 - u;
        }
        if ((unsigned)u < d->hw && (unsigned)v < d->hh) {
            uint8_t c = d->hpx[v * d->hw + u];
            if (c) {
                return s_lut_spr[c];
            }
        }
    }
    return hr->under[k];
}

static void render_rows(const rctx_t *rc, int part, int parts)
{
    int prev = 1 << 30;
    hdrow_t *hr = s_hd_on ? s_hdr[rc == &s_rc[1]] : NULL;
    for (int sy = 0; sy < SCR_H; sy++) {
        float fy = s_rcy + ((float)sy + 0.5f - SCR_H * 0.5f) / s_rz;
        int Y = (int)floorf(fy);
        if (parts > 1 && (Y & 1) != part) {
            continue;
        }
        if (s_rident) {
            // zoom 1: the art row is the screen row
            compose_row(rc, Y, s_rX0, s_rn);
            put_row(g_fb + (size_t)sy * SCR_W, rc->art, sy);
            continue;
        }
        if (Y != prev) {
            compose_row(rc, Y, s_rX0, s_rn);
            for (int sx = 0; sx < SCR_W; sx++) {
                rc->line[sx] = rc->art[s_colx[sx]];
            }
            prev = Y;
            if (hr) {
                hr->ncols = 0;
                for (int sx = 0; sx < SCR_W; sx++) {
                    if (hr->own[s_colx[sx]]) {
                        hr->cols[hr->ncols++] = (int16_t)sx;
                    }
                }
            }
        }
        if (hr && hr->ncols) {
            // (each screen row of the art row: the HD columns again, for its half of the art row)
            int hy = fy - (float)Y >= 0.5f;
            for (int i = 0; i < hr->ncols; i++) {
                int sx = hr->cols[i];
                rc->line[sx] = hd_px(hr, s_colx[sx], sx, Y, hy);
            }
        }
        put_row(g_fb + (size_t)sy * SCR_W, rc->line, sy);
    }
}

static void render3_rows(const rctx_t *rc, int part, int parts);

#ifdef ESP_PLATFORM
static TaskHandle_t s_rw_task;
static SemaphoreHandle_t s_rw_go, s_rw_done;
static volatile bool s_rw_quit;
static volatile int s_rw_job;  // the job of the second core: 0 side rows, 1 3D rows
static int64_t s_prof_us;      // the time of render_side (the log)
static int64_t s_prof3_rows;   // the rows of the 3D view (both cores), for the log
static int s_prof3_n;
static int s_prof_n;

static void render_worker(void *arg)
{
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_rw_go, portMAX_DELAY);
        if (s_rw_quit) {
            break;
        }
        if (s_rw_job == 1) {
            render3_rows(&s_rc[1], 1, 2);
        } else {
            render_rows(&s_rc[1], 1, 2);
        }
        xSemaphoreGive(s_rw_done);
    }
    xSemaphoreGive(s_rw_done);
    vTaskDelete(NULL);
}
#endif

// the lines of the second core and its worker (if there is no memory: one core)
static void two_cores_start(void)
{
    if (!s_rc[1].art) {
        s_rc[1].idx = heap_caps_malloc(ART_MAX, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        s_rc[1].art = heap_caps_malloc(ART_MAX * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        s_rc[1].line = heap_caps_malloc(SCR_WMAX * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!s_rc[1].idx || !s_rc[1].art || !s_rc[1].line) {
            heap_caps_free(s_rc[1].idx);
            heap_caps_free(s_rc[1].art);
            heap_caps_free(s_rc[1].line);
            s_rc[1] = (rctx_t){NULL, NULL, NULL};
            return;
        }
    }
#ifdef ESP_PLATFORM
    if (s_rw_task) {
        return;
    }
    s_rw_go = xSemaphoreCreateBinary();
    s_rw_done = xSemaphoreCreateBinary();
    s_rw_quit = false;
    // under the audio (8), the LCD (7), the touch (5) and the IMU (4) tasks of core 1
    if (!s_rw_go || !s_rw_done ||
        xTaskCreatePinnedToCore(render_worker, "cruise", 3072, NULL, 3, &s_rw_task, 1) != pdPASS) {
        s_rw_task = NULL;
        ESP_LOGW(TAG, "no second core: one core draws");
    }
#endif
}

static void two_cores_stop(void)
{
#ifdef ESP_PLATFORM
    if (s_rw_task) {
        s_rw_quit = true;
        xSemaphoreGive(s_rw_go);
        xSemaphoreTake(s_rw_done, pdMS_TO_TICKS(500));
        vTaskDelay(pdMS_TO_TICKS(2));  // the worker deletes itself
        s_rw_task = NULL;
    }
    if (s_rw_go) {
        vSemaphoreDelete(s_rw_go);
    }
    if (s_rw_done) {
        vSemaphoreDelete(s_rw_done);
    }
    s_rw_go = s_rw_done = NULL;
#endif
    heap_caps_free(s_rc[1].idx);
    heap_caps_free(s_rc[1].art);
    heap_caps_free(s_rc[1].line);
    s_rc[1] = (rctx_t){NULL, NULL, NULL};
}

static void render_side(void)
{
#ifdef ESP_PLATFORM
    int64_t t0 = esp_timer_get_time();
#endif
    s_rz = s_cam.z;
    s_rcy = s_cam.cy;
    s_rn = make_cols(s_rz, s_cam.cx, &s_rX0);
    s_rident = s_rn == SCR_W;
    for (int sx = 0; sx < SCR_W && s_rident; sx++) {
        s_rident = s_colx[sx] == sx;
    }
    s_hd_on = s_hd_px && s_hdr[0] && s_rz >= 1.5f && !s_rident && (!s_rc[1].art || s_hdr[1]);
    collect_draws();
#ifdef ESP_PLATFORM
    if (s_rw_task) {
        s_rw_job = 0;
        xSemaphoreGive(s_rw_go);
        render_rows(&s_rc[0], 0, 2);
        if (xSemaphoreTake(s_rw_done, pdMS_TO_TICKS(500)) != pdTRUE) {
            ESP_LOGE(TAG, "the second core did not end its rows");
        }
    } else {
        render_rows(&s_rc[0], 0, 1);
    }
    s_prof_us += esp_timer_get_time() - t0;
    s_prof_n++;
#else
    // the host: the two parts one after the other (the same rows as on the board)
    if (s_rc[1].art) {
        render_rows(&s_rc[0], 0, 2);
        render_rows(&s_rc[1], 1, 2);
    } else {
        render_rows(&s_rc[0], 0, 1);
    }
#endif
}

// the art x of a view point on the screen
static float scr_x(float X)
{
    return (X - s_cam.cx) * s_cam.z + SCR_W * 0.5f;
}

static float scr_y(float Y)
{
    return (Y - s_cam.cy) * s_cam.z + SCR_H * 0.5f;
}

// ---------------------------------------------------------------- the people

static float rider_wx(void)
{
    return s_scroll + RIDER_X;
}

// The difficulty ramp (at first the player can cruise almost freely, then a bit more people get in the way, and so
// on). The promenade has the same crowd all the ride (about 20 new
// people a minute); the level decides how many of them get into the bike lane, the way of the rider. Level 1: no
// new person in the bike lane, nobody walks across, every person sees the bike and steps aside, the dog of a
// walker stays on the outer side of its owner, the cyclists (for the other player types) keep to the side lanes
// and go around the dog walker. Level 4 = the base crowd of the promenade. Level 5: more than that.
// EASY: level 1 all the ride. NORMAL: level 1 in the first 33 s, then up to level 4 at nautical twilight. HARD:
// level 2 up to level 5. The values blend between two levels (one table, easy to tune).
#ifdef CRUISE_TEST
float cruise_test_level;  // > 0: the test holds the level (the host tests include this file)
#endif
static float level_now(void)
{
#ifdef CRUISE_TEST
    if (cruise_test_level > 0) {
        return cruise_test_level;
    }
#endif
    int d = s_demo ? DIFF_NORMAL : s_diff;  // (the demo shows the normal ride)
    if (d == DIFF_EASY) {
        return 1;
    }
    if (d == DIFF_HARD) {
        return 2 + clampf(s_t * 0.85f, 0, 3);
    }
    return 1 + clampf(s_t - 0.4f, 0, 3);
}

//                                        L1     L2     L3     L4     L5
static const float LV_LANE[5] = {0, 0.06f, 0.09f, 0.12f, 0.16f};   // new people in the bike lane
static const float LV_PULL[5] = {0, 0, 0.6f, 1, 1.2f};             // the skaters, the tourists drawn to it
static const float LV_CROSS[5] = {0, 0.03f, 0.06f, 0.10f, 0.12f};  // walk across the promenade
static const float LV_WRONG[5] = {0, 0, 0.10f, 0.25f, 0.30f};      // kids that step the wrong way
static const float LV_SEE[5] = {1, 1, 0, 0, 0};                    // 1: all see the bike (0: AWARE[])
static const float LV_ZIG[5] = {1.0f, 1.5f, 2.0f, 2.5f, 2.5f};     // the zigzag of a kid (rows)
static const float LV_SCOOT_LO[5] = {35, 26, 21, 18, 15};          // the time to the next scooter (s)
static const float LV_SCOOT_HI[5] = {50, 42, 38, 35, 28};

static float lv(const float *t)
{
    float l = clampf(level_now(), 1, 5) - 1;
    int i = (int)l;
    if (i > 3) {
        i = 3;
    }
    return lerpf(t[i], t[i + 1], l - (float)i);
}

// the lane of the rider now (0 the far lane, 1 the bike lane, 2 the near lane)
static int rider_lane(void)
{
    return s_ry < 105.0f ? 0 : s_ry < 113.0f ? 1 : 2;
}

// a new row for the dog of a walker: up to 7 rows from its owner; in the low levels only on the outer side (the
// leash never goes over the middle of the promenade)
static float dog_row(const person_t *p)
{
    float lo = -7, hi = 7;
    if (level_now() < 2.5f) {
        if (p->y < (float)CRU_FEET_BIKE - 2) {
            hi = 0;
        } else if (p->y > (float)CRU_FEET_BIKE + 2) {
            lo = 0;
        }
    }
    return clampf(p->y + frand(lo, hi), Y_MIN, Y_MAX);
}

static person_t *spawn(int kind, float x, float y, int dir)
{
    for (int i = 0; i < N_PEOPLE; i++) {
        person_t *p = &s_p[i];
        if (p->on) {
            continue;
        }
        memset(p, 0, sizeof(*p));
        p->on = true;
        p->kind = (uint8_t)kind;
        p->dir = (int8_t)dir;
        p->x = x;
        p->y = p->ty = p->y0 = y;
        p->v = KIND[kind].v * frand(0.85f, 1.15f);
        if (kind == K_SKATER && dir > 0) {
            p->v = frand(47, 55);  // faster than a cruising bike
        }
        p->ph = frand(0, 6.28f);
        p->anim = frand(0, 6);
        p->rel0 = x - rider_wx();
        if (kind == K_WALKER) {
            p->dx = x + 14 * (float)dir;
            p->dy = p->dty = dog_row(p);
        }
        if ((kind == K_COUPLE || kind == K_WALKER || kind == K_KID) && frand(0, 1) < lv(LV_CROSS)) {
            p->cross = 1;
        }
        static const float AWARE[K_N] = {0.92f, 0.5f, 0.92f, 0.7f, 0.95f, 0.95f, 0};
        p->aware = frand(0, 1) < lerpf(AWARE[kind], 1, lv(LV_SEE));
        return p;
    }
    return NULL;
}

static float lane_y(int lane)
{
    return lane == 0   ? (float)CRU_FEET_FAR + frand(-0.5f, 1.0f)
           : lane == 1 ? (float)CRU_FEET_BIKE + frand(-1, 1)
                       : (float)CRU_FEET_NEAR - frand(0, 1.0f);
}

static void spawn_ahead(void)
{
    float ahead = (float)CRU_VIEW_W + 260;
    if (s_next_spawn > s_scroll + ahead) {
        return;
    }
    float r = frand(0, 1);
    int kind = r < 0.22f   ? K_COUPLE
               : r < 0.36f ? K_TOURIST
               : r < 0.52f ? K_WALKER
               : r < 0.64f ? K_KID
               : r < 0.84f ? K_JOGGER
                           : K_SKATER;
    // the bike lane by the level (1.0.32: 12 %, plus half of the skaters and 30 % of the tourists: 23 % in all);
    // the far and the near lane as before
    int lane = frand(0, 1) < lv(LV_LANE) ? 1 : frand(0, 1) < 0.45f / 0.88f ? 0 : 2;
    float pull = lv(LV_PULL);
    if (kind == K_SKATER && frand(0, 1) < 0.5f * pull) {
        lane = 1;
    }
    if (kind == K_TOURIST && frand(0, 1) < 0.3f * pull) {
        lane = 1;  // the photo on the bike path
    }
    // after a hit: no new person in the lane of the rider for a while
    int rl = rider_lane();
    if (s_mercy > 0 && lane == rl) {
        lane = rl == 0 ? 2 : rl == 2 ? 0 : (frand(0, 1) < 0.5f ? 0 : 2);
    }
    int dir = frand(0, 1) < 0.5f ? 1 : -1;
    spawn(kind, s_next_spawn, lane_y(lane), dir);
    // (the same crowd all the ride)
    s_next_spawn += frand(75, 160);
}

static void emote(person_t *p, int e)
{
    p->emote = (uint8_t)e;
    p->emote_t = 1.2f;
}

static void add_chill(float d)
{
    s_chill = clampf(s_chill + d, 0, 100);
}

static void message(const char *m)
{
    snprintf(s_msg, sizeof(s_msg), "%s", m);
    s_msg_t = 2.0f;
}

static void near_event(const person_t *p);
static void event_person(const person_t *p, float len);
#ifdef CRUISE_TEST
void cruise_test_hit(const person_t *p);
#endif

static void ring_bell(void)
{
    if (s_bell_t > 0.25f) {
        return;
    }
    if (s_pt == PT_BIKE) {
        snd_bell();
    } else if (s_pt == PT_SCOOT) {
        voice(3520, 3520, 160, W_SINE, 16, 0, 0, 0, 1);
        voice(3520, 3520, 160, W_SINE, 16, 0, 0, 140, 1);
    } else if (s_pt == PT_RUN) {
        voice(520, 380, 180, W_SAW, 16, 100, 0, 0, 10);  // "HEY!"
        voice(1040, 760, 140, W_SQUARE, 6, 90, 0, 10, 10);
    } else {
        voice(700, 500, 90, W_SQUARE, 16, 100, 0, 0, 3);  // the dog barks
        voice(760, 520, 90, W_SQUARE, 16, 100, 0, 160, 3);
    }
    s_bell_t = 0.5f;
    s_bell_n++;
    float rx = rider_wx();
    const person_t *first = NULL;
    for (int i = 0; i < N_PEOPLE; i++) {
        person_t *p = &s_p[i];
        if (!p->on || (p->kind == K_SCOOTER && p->dir > 0)) {
            continue;
        }
        float rel = p->x - rx;
        if (rel > 6 && rel < 170 && fabsf(p->y - s_ry) < 7.5f && !p->rung) {
            p->rung = true;
            p->react = frand(0.25f, 0.6f);
            if (!first || p->x < first->x) {
                first = p;
            }
        }
    }
    // the camera looks at the person who hears the bell
    if (first) {
        event_person(first, 1.5f);
    }
}

static void react(person_t *p)
{
    if (IS_GROUP(p->kind)) {
        // the groups do not step aside: they wave (the elephant lifts its trunk)
        emote(p, EM_HEART);
        if (p->kind == K_ELEPHANT) {
            p->spray = fmaxf(p->spray, 0.6f);
        }
        return;
    }
    if (p->kind == K_TOURIST) {
        emote(p, EM_Q);  // the tourists do not hear the bell
        return;
    }
    float up = s_ry - 6.5f, dn = s_ry + 6.5f;
    bool go_up = p->y <= s_ry;
    if (go_up && up < Y_MIN) {
        go_up = false;
    }
    if (!go_up && dn > Y_MAX) {
        go_up = true;
    }
    if (p->kind == K_KID && frand(0, 1) < lv(LV_WRONG)) {
        p->ty = s_ry;  // the wrong way
        emote(p, EM_Q);
        return;
    }
    p->ty = clampf(go_up ? up : dn, Y_MIN, Y_MAX);
    p->y0 = p->ty;
    p->moved = true;
}

static void part_add(bool world, float x, float y, float vx, float vy, float life, uint16_t c)
{
    for (int i = 0; i < N_PART; i++) {
        part_t *q = &s_part[i];
        if (q->life > 0) {
            continue;
        }
        *q = (part_t){x, y, vx, vy, life, c, world};
        return;
    }
}

// the elephant: near the rider it stops, lifts its trunk and sprays water at the rider
static void elephant_update(person_t *p, float dt, float rx)
{
    float rel = p->x - rx;
    if (!p->sprayed && rel > 16 && rel < 64 && fabsf(p->y - s_ry) < 14) {
        p->sprayed = true;
        p->spray = 1.8f;
        voice(240, 860, 480, W_SAW, 22, 110, 0, 0, 30);  // the trumpet
        voice(250, 900, 420, W_SQUARE, 8, 90, 0, 40, 30);
        event_person(p, 1.8f);
    }
    if (p->spray > 0) {
        p->spray -= dt;
        // the water from the trunk tip (it faces the rider), in an arc to the rider
        float tip = p->x + (p->dir < 0 ? -15.0f : 15.0f), dir = rx < p->x ? -1.0f : 1.0f;
        for (int k = 0; k < 2; k++) {
            part_add(true, tip, p->y - 23, dir * frand(40, 62), frand(-34, -18), frand(0.6f, 0.9f),
                     frand(0, 1) < 0.5f ? rgb(170, 220, 255) : rgb(235, 245, 255));
        }
        // the rider gets wet (once): a laugh, not a hit
        if (fabsf(rel) < 40 && fabsf(p->y - s_ry) < 14 && p->spray < 1.2f && !p->belled) {
            p->belled = true;  // (the elephant: the rider got wet)
            message("SPLASH!");
            add_chill(3);
            voice(4000, 1200, 260, W_NOISE, 18, 0, 90, 0, 10);
        }
    }
}

static void update_people(float dt)
{
    float rx = rider_wx();
    if (s_mercy > 0) {
        s_mercy -= dt;
    }
    for (int i = 0; i < N_PEOPLE; i++) {
        person_t *p = &s_p[i];
        if (!p->on) {
            continue;
        }
        const kind_t *k = &KIND[p->kind];
        float v = p->v;
        if (p->stumble > 0) {
            p->stumble -= dt;
            v *= 0.2f;
        }
        if (p->kind == K_TOURIST) {
            // the tourists stop for a photo
            if (p->stop_t > 0) {
                p->stop_t -= dt;
                v = 0;
            } else if (frand(0, 1) < dt * 0.12f && (level_now() >= 3 || fabsf(p->y - (float)CRU_FEET_BIKE) > 4)) {
                p->stop_t = frand(1.5f, 3.5f);  // (the low levels: no photo stop in the bike lane)
            }
        }
        if (p->kind == K_ELEPHANT && p->spray > 0) {
            v = 0;
        }
        if (s_rain > 0.4f) {
            v *= 1.0f + 0.7f * s_rain;  // the rain: everyone hurries
        }
        p->x += v * (float)p->dir * dt;
        if (k->step > 0) {
            p->anim += v * dt / k->step;
        } else {
            p->anim += dt * 6;
        }
        // the depth: to the target row; the kids zigzag; some people walk across
        if (p->cross > 0) {
            p->ty = p->y0 < 109 ? Y_MAX : Y_MIN;
            if (fabsf(p->y - p->ty) < 0.5f) {
                p->cross = 0, p->y0 = p->ty;
            }
        } else if (p->kind == K_KID && !p->moved) {
            p->ty = clampf(p->y0 + lv(LV_ZIG) * sinf(s_ride * 1.3f + p->ph), Y_MIN, Y_MAX);
        }
        float rate = p->fast > 0 ? 16.0f : p->cross > 0 ? 3.0f : (p->kind == K_SCOOTER ? 9.0f : 6.0f);
        float dy = p->ty - p->y;
        p->y += clampf(dy, -rate * dt, rate * dt);
        // the people who come toward the rider see the bike and step aside (most of them)
        if (p->aware && !p->noticed && p->dir < 0 && p->react <= 0 && !p->moved) {
            float rel = p->x - rx;
            if (rel > 0 && rel < 130 && fabsf(p->y - s_ry) < 7.0f) {
                p->noticed = true;
                p->react = frand(0.2f, 0.45f);
            }
        }
        if (p->react > 0) {
            p->react -= dt;
            if (p->react <= 0) {
                react(p);
            }
        }
        if ((p->aware || p->noticed) && !p->flinched && p->kind != K_SCOOTER) {
            float rel = p->x - rx, dyr = p->y - s_ry;
            if (rel > -4 && rel < 22 && fabsf(dyr) < 3.0f) {
                p->flinched = true;
                float side = dyr != 0 ? (dyr > 0 ? 1.0f : -1.0f) : (s_ry < 109 ? 1.0f : -1.0f);
                if (p->y + side * 5 < Y_MIN || p->y + side * 5 > Y_MAX) {
                    side = -side;
                }
                p->ty = clampf(p->y + side * 5, Y_MIN, Y_MAX);
                p->fast = 0.35f;
            }
        }
        if (p->fast > 0) {
            p->fast -= dt;
        }
        if (p->jump > 0) {
            p->jump -= dt;
        }
        if (p->emote_t > 0) {
            p->emote_t -= dt;
        }
        if (p->cool > 0) {
            p->cool -= dt;
        }
        if (p->kind == K_ELEPHANT) {
            elephant_update(p, dt, rx);
        }
        // the dog trots around its owner (the leash is 14 px at most)
        if (p->kind == K_WALKER) {
            if (frand(0, 1) < dt * 0.5f) {
                p->dty = dog_row(p);
            }
            float tx = p->x + 13 * (float)p->dir;
            p->dx += (tx - p->dx) * clampf(dt * 2, 0, 1);
            p->dy += clampf(p->dty - p->dy, -5 * dt, 5 * dt);
        }
        // the scooters: a bell from behind, then they go around the rider
        if (p->kind == K_SCOOTER || p->kind == K_BIKER) {
            float rel = p->x - rx, dyr = p->y - s_ry;
            // (a cyclist from ahead rings 1.5 s before it comes, from level 3 for the dog walker)
            bool ring_ahead = s_pt == PT_DOG && p->dir < 0 && rel > 0 && rel < 1.5f * (p->v + s_v) && fabsf(dyr) < 5 &&
                              level_now() >= 2.5f;
            if (((rel < -10 && rel > -80 && fabsf(dyr) < 5 && p->dir > 0) || ring_ahead) && !p->belled) {
                p->belled = true;
                voice(3520, 3520, 160, W_SINE, 10, 0, 0, 0, 1);
                voice(3520, 3520, 160, W_SINE, 10, 0, 0, 140, 1);
            }
            if (s_pt == PT_DOG && level_now() < 2.5f && rel > -90 && rel < 140 && (p->dir > 0 ? rel < 14 : rel > -14)) {
                // the low levels: the cyclists keep out of the band of the dog walker and the dog (4.5 rows from
                // both): a cyclist in it goes to its nearer edge
                float dog = s_ry + s_dog_dy, lo = fminf(s_ry, dog) - 4.5f, hi = fmaxf(s_ry, dog) + 4.5f;
                if (p->ty > lo && p->ty < hi) {
                    bool up = p->y - lo < hi - p->y;
                    if (up && lo < Y_MIN) {
                        up = false;
                    }
                    if (!up && hi > Y_MAX) {
                        up = true;
                    }
                    p->ty = clampf(up ? lo : hi, Y_MIN, Y_MAX);
                }
            }
            // (the dog walker: from level 3 the bikes and the scooters do not go around; only the bark moves them)
            if (rel > -90 && rel < 14 && s_pt != PT_DOG && p->dir > 0) {
                // keep away from the rider: stay on the own side, or take the side with room
                int side = fabsf(dyr) > 0.5f ? (dyr > 0 ? 1 : -1) : (s_ry < 109 ? 1 : -1);
                float want = s_ry + 7.0f * (float)side;
                if (want < Y_MIN || want > Y_MAX) {
                    side = -side, want = s_ry + 7.0f * (float)side;
                }
                p->ty = clampf(want, Y_MIN, Y_MAX);
                // no room yet: wait behind the rider
                if (fabsf(dyr) < 4.5f && rel < -6) {
                    p->x -= (p->v - fmaxf(0, s_v - 6)) * dt;
                }
            }
        }
        // the rider: a hit, a near miss, a clean pass
        float rel = p->x - rx;
        float hw = k->hw + 6;
        // who can hit the player: on the bike, the runner, the scooter: the people (the bikes and the
        // scooters swerve); the dog walker: only the wheels (and the elephant); the people walk around
        bool can_hit = p->kind == K_ELEPHANT ||
                       (s_pt == PT_DOG ? ON_WHEELS(p->kind) : (p->kind != K_SCOOTER && p->kind != K_BIKER));
        if (s_pt == PT_DOG && ON_WHEELS(p->kind) && p->cool <= 0 && s_state == ST_RIDE && !s_demo &&
            fabsf(p->x - (rx + 14)) < k->hw + 4 && fabsf(p->y - (s_ry + s_dog_dy)) < 1.6f) {
            // a bike over the dog
            p->cool = 2.0f;
            p->hit = true;
            emote(p, EM_BANG);
            voice(700, 500, 90, W_SQUARE, 14, 100, 0, 0, 3);
            voice(760, 520, 90, W_SQUARE, 14, 100, 0, 150, 3);
            s_hit_n++;
            s_mercy = 15;
            add_chill(-10);
            message("THE DOG!");
        }
        if (fabsf(rel) < hw && p->cool <= 0 && s_state == ST_RIDE && can_hit) {
            float d = fabsf(p->y - s_ry);
            if (d < HIT_D && s_demo && !p->bumped) {
                p->bumped = true, s_demo_bumps++;
            }
            if (d < HIT_D && !p->hit && !s_demo) {  // (the demo: a near miss, the person jumps aside)
#ifdef CRUISE_TEST
                cruise_test_hit(p);
#endif
                p->hit = true;
                p->cool = 2.0f;
                p->stumble = 0.8f;
                emote(p, EM_BANG);
                snd_shout(true);
                s_wobble = 0.8f;
                s_v *= 0.4f;
                s_hit_n++;
                s_mercy = 15;
                add_chill(-10);
                message(s_pt == PT_DOG ? "WATCH THE BIKES!" : "SORRY!");
            } else if (d < 5.2f && !p->near && !p->hit) {
                p->near = true;
                p->jump = 0.3f;
                emote(p, EM_BANG);
                snd_shout(false);
                s_near_n++;
                near_event(p);
            }
        }
        // the leash between a walker and the dog is an obstacle
        if (p->kind == K_WALKER && p->cool <= 0 && s_state == ST_RIDE && !s_demo && s_pt != PT_DOG) {
            float a = fminf(p->x, p->dx), b = fmaxf(p->x, p->dx);
            if (rx + 8 > a && rx - 8 < b && fabsf(b - a) > 1) {
                float u = (rx - p->x) / (p->dx - p->x);
                float ly = lerpf(p->y, p->dy, clampf(u, 0, 1));
                if (fabsf(ly - s_ry) < 1.1f) {
                    p->cool = 2.5f;
                    p->hit = true;
                    emote(p, EM_BANG);
                    voice(700, 500, 90, W_SQUARE, 12, 100, 0, 0, 3);  // the dog barks
                    voice(760, 520, 90, W_SQUARE, 12, 100, 0, 160, 3);
                    s_wobble = 0.9f;
                    s_v *= 0.2f;
                    s_hit_n++;
                    s_mercy = 15;
                    add_chill(-10);
                    message("THE LEASH!");
                }
            }
        }
        if (rel > 0 && rel < 60 && fabsf(p->y - s_ry) < 3.5f) {
            p->was_close = true;
        }
        // a pass: the person goes to the other side of the rider
        if ((p->rel0 > 0) != (rel > 0) && fabsf(rel) < 40) {
            if (!p->passed && !p->hit) {
                p->passed = true;
                s_pass_n++;
                // only a pass around a person that was in the way counts
                if (p->was_close) {
                    add_chill(1.5f);
                    event_person(p, 1.3f);
                }
                if (p->rung && p->moved) {
                    add_chill(3);
                    emote(p, EM_HEART);
                }
            }
        }
        p->rel0 = rel;
        // gone: far behind, or far ahead
        if (rel < -320 || rel > 900) {
            p->on = false;
        }
    }
    // the cyclists of the promenade (when the player is not on the bike): from behind and toward the
    // player; for the dog walker more often, in the player's row
    if (s_pt != PT_BIKE && s_ride > s_next_biker && s_state == ST_RIDE) {
        // (the dog walker: in the low levels in a side lane, away from the walker; level 3 in the walker's row each
        // 8 to 12 s (with the bell); level 4 = 1.0.32: in the walker's row each 4.5 to 8 s)
        float L = level_now();
        s_next_biker = s_ride + (s_pt != PT_DOG ? frand(9, 15)
                                 : L < 2.5f     ? frand(6, 10)
                                 : L < 3.5f     ? frand(8, 12)
                                                : frand(4.5f, 8));
        bool behind = frand(0, 1) < 0.5f;
        float y = s_pt == PT_DOG ? clampf(s_ry + frand(-2.5f, 2.5f), Y_MIN, Y_MAX) : lane_y(1);
        if (s_pt == PT_DOG && (L < 2.5f || s_mercy > 0)) {
            y = lane_y(s_ry < (float)CRU_FEET_BIKE ? 2 : 0);
        }
        person_t *b = spawn(K_BIKER, behind ? rx - 280 : rx + (float)CRU_VIEW_W - RIDER_X + 60, y, behind ? 1 : -1);
        if (b) {
            b->v = behind ? frand(PV[s_pt][0] + 20, PV[s_pt][0] + 34) : frand(40, 55);
        }
    }
    // the scooters come from behind
    if (s_ride > s_next_scooter && s_state == ST_RIDE) {
        s_next_scooter = s_ride + frand(lv(LV_SCOOT_LO), lv(LV_SCOOT_HI));
        float y = clampf(s_ry + frand(-3, 3), Y_MIN, Y_MAX);
        if (s_pt == PT_DOG && (level_now() < 2.5f || s_mercy > 0)) {
            y = lane_y(s_ry < (float)CRU_FEET_BIKE ? 2 : 0);
        }
        spawn(K_SCOOTER, rx - 275, y, 1);
    }
    spawn_ahead();
}

static bool place_view(float *x, float *y, int *sand);

static void collect_draws(void)
{
    s_ndraw = 0;
    s_nleash = 0;
    if (s_state == ST_MISSION && s_tr == 0) {
        return;
    }
    // the place of the mission that is offered (players on the sand, a stand, a fisherman ...)
    float px, py;
    int sand;
    if (place_view(&px, &py, &sand)) {
        const mission_t *m = &MISSION[s_of_m];
        int f = (int)(s_anim_t * 4);
        if (s_of_m == MI_MATKOT) {
            add_draw(CRU_SET_MATKOT, f, px - 9, (int)py, false, true, true);
            add_draw(CRU_SET_MATKOT, f + 2, px + 9, (int)py, true, true, true);
        } else if (m->set >= 0) {
            add_draw(m->set, f, px, (int)py, false, true, sand != 0);
        }
    }
    for (int i = 0; i < N_PEOPLE; i++) {
        const person_t *p = &s_p[i];
        if (!p->on) {
            continue;
        }
        float X = p->x - s_scroll;
        if (X < -300 || X > 900) {
            continue;
        }
        if (p->stumble > 0) {
            X += (float)((int)(p->stumble * 30) % 3 - 1);
        }
        int feet = (int)(p->y - (p->jump > 0 ? 2 : 0));
        int f = (int)p->anim;
        if (p->kind == K_TOURIST && p->stop_t > 0) {
            f = 0;
        }
        if (p->kind == K_ELEPHANT) {
            f = p->spray > 0 ? 4 : (f & 3);
        }
        bool mir = p->dir < 0;
        add_draw(KIND[p->kind].set, f, X, feet, mir, true, false);
        if (p->kind == K_WALKER) {
            float dX = p->dx - s_scroll;
            add_draw(CRU_SET_DOG, (int)(p->anim * 1.5f), dX, (int)p->dy, mir, true, false);
            if (s_nleash < N_LEASH) {
                // the hand: column 10.5 of the 14 px walker (3 when mirrored), row 9.5 of 19;
                // the collar: column 7 of the 10 px dog (2 when mirrored), row 2 of 6
                leash_t *l = &s_leash[s_nleash++];
                l->x0 = (float)((int)X - 7) + (mir ? 3.0f : 10.5f);
                l->y0 = (float)(feet - 18) + 9.5f;
                l->x1 = (float)((int)dX - 5) + (mir ? 2.5f : 7.5f);
                l->y1 = (float)((int)p->dy - 5) + 2.5f;
            }
        }
    }
    if (s_quest) {
        quest_draws();
    }
    // the tokens (they bob a little), the speed boat, the disco balls under the lamps
    for (int i = 0; i < N_TOK; i++) {
        const token_t *t = &s_tok[i];
        if (!t->on) {
            continue;
        }
        int bob = sinf(s_anim_t * 4 + (float)i) > 0 ? 1 : 0;
        add_draw(CRU_SET_TOKEN, t->kind, t->x - s_scroll, (int)t->y - 1 - bob, false, true, false);
    }
    if (s_boat.st) {
        add_draw(CRU_SET_BOAT, s_boat.st < 3 ? (int)(s_anim_t * 8) : 0, s_boat.x, (int)s_boat.y, true, false, true);
    }
    if (s_disco > 0.05f) {
        for (int l = 0; l < B->lamps; l++) {
            float base = fmodf(B->lamp_x[l] - s_scroll, (float)CRU_PROM_W);
            if (base < 0) {
                base += (float)CRU_PROM_W;
            }
            for (int inst = -1; inst <= 1; inst++) {
                float cx = base + (float)CRU_PROM_W * (float)inst;
                if (cx < -20 || cx > (float)CRU_VIEW_W + 20) {
                    continue;
                }
                add_draw(CRU_SET_DISCO, (int)(s_anim_t * 6) + l, cx, (int)B->lamp_y[l] + 13, false, false, false);
            }
        }
    }
    // the rider (SUNSET VIEW: none)
    if (s_noplayer) {
        qsort(s_draw, (size_t)s_ndraw, sizeof(draw_t), cmp_draw);
        return;
    }
    float rX = (s_quest ? s_quest_px - s_scroll : RIDER_X) + (s_wobble > 0 ? (float)((int)(s_wobble * 40) % 3 - 1) : 0);
    if (s_pt == PT_RUN) {
        add_draw(CRU_SET_PL_RUN, (int)s_pl_anim, rX, (int)s_ry, false, true, false);
    } else if (s_pt == PT_SCOOT) {
        add_draw(CRU_SET_PL_SCOOT, (int)(s_anim_t * 5), rX, (int)s_ry, false, true, false);
    } else if (s_pt == PT_DOG) {
        // the walker, the dog ahead on the leash (the quest: the player faces left too, and the dog
        // can run free: it goes on the sand and into the sea)
        bool m = s_face < 0;
        add_draw(CRU_SET_PL_WALK, (int)s_pl_anim, rX, (int)s_ry, m, true, false);
        if (s_dogfree) {
            add_draw(CRU_SET_DOG, (int)(s_pl_anim * 1.5f), s_dogx - s_scroll, (int)s_dogy, s_dogface < 0,
                     s_dogy >= Y_MIN - 4, s_dogy < Y_MIN - 4);
        } else {
            float dX = rX + 14 * (float)s_face, dy = s_ry + s_dog_dy;
            add_draw(CRU_SET_DOG, (int)(s_pl_anim * 1.5f), dX, (int)dy, m, true, false);
            if (s_nleash < N_LEASH) {
                leash_t *l = &s_leash[s_nleash++];
                l->x0 = (float)((int)rX - 7) + (m ? 3.0f : 10.5f);
                l->y0 = (float)((int)s_ry - 18) + 9.5f;
                l->x1 = (float)((int)dX - 5) + (m ? 2.5f : 7.5f);
                l->y1 = (float)((int)dy - 5) + 2.5f;
            }
        }
    } else if (s_bell_t > 0.25f) {
        add_draw(CRU_SET_RIDER_BELL, 0, rX, (int)s_ry, false, true, false);
    } else {
        add_draw(CRU_SET_RIDER, (int)s_pedal, rX, (int)s_ry, false, true, false);
    }
    qsort(s_draw, (size_t)s_ndraw, sizeof(draw_t), cmp_draw);
}

// ---------------------------------------------------------------- the 3D view
//
// BEHIND THE BIKE (like the arcade road games). It is a camera on the same world as the side view:
// the ride, the people, the offers and the missions do not change; only the picture does.
// - The world: the axis along the ride (the side-view x, PX_PER_M art px for each metre) and the
//   lateral axis X (metres; 0 = the middle of the promenade, - = to the sea). A feet row y of the
//   side view is the lateral place X = (y - Y_MID) * X_PER_ROW.
// - The ground: each art row under the horizon is one distance z. The ground texture of the
//   beach (G3_T0..2: the side-view promenade layer turned flat, the sand, the shore, the city
//   side) gives the colour; index 0 is the sea (its colour comes from the distance, with the
//   warm part and the glitter under the sun). The far rows use the smaller texture levels.
// - Over the horizon: the wide sky of the side view (its glow at the sun), the sun, the clouds
//   and the far strip of the coast with its landmarks (the far strip turns with the bends of
//   the promenade; at sunset its sun anchor is under the sun, as in the side view).
// - Things: the building fronts (on the city side, with windows that light at dusk), and the
//   billboards from far to near: the palms, the lamps, the parasols, the lifeguard posts, the
//   landmark of the beach (the Santa Monica pier, the Negresco), the people (2 and 4 times
//   bigger copies made with Scale2x, so that the near people stay clean), the place of an offer,
//   and the rider seen from behind.
// - The people show their front (they come toward the camera) or their back (they go away), and
//   their side only when they walk across the promenade (the sets *_F and *_B).
// - The promenade bends: a gentle S (c * z^2 to the side at the distance z).
// The art goes into a frame in PSRAM (with margins), then to the screen at 2 x, with the dissolve
// of a view change. Two cores make the rows.

enum {
    V_SIDE,
    V_BACK,
    V_N
};

#if BOARD_UI_TABLET
// (the Tab5: 320 x 180 art px at 2x = the whole frame; the horizon row and the focal length of the CoreS3 times 1.5)
#define V3_W  320
#define V3_H  180
#define V3_HY 78
#define V3_F  138.0f
#else
#define V3_W  CRU_V3_W
#define V3_H  CRU_V3_H
#define V3_HY CRU_V3_HY
#define V3_F  CRU_V3_F
#endif
#define V3_MX      8  // the margins of the frame (the billboards clip there)
#define V3_MY      10
#define F3_W       (V3_W + 2 * V3_MX)
#define F3_H       (V3_H + 2 * V3_MY)
#define Y_MID      105.8f  // the feet row of the lateral middle X = 0
#define X_PER_ROW  0.333f  // metres for each feet row
#define Z_FAR      190.0f  // the things farther than this are not drawn
#define Z_FAR_LM   460.0f  // (the landmark of the beach: seen from far)
#define Z_NEAR     0.9f
#define CURVE_C0   0.0011f  // the bends of the promenade (1 / m)
#define CURVE_L    300.0f   // the length of one S (m)
#define N_BB       140
#define N_FAC      24
#define RIDER_MPP  0.0633f  // metres for each pixel of the rider seen from behind
#define PEOPLE_MPP 0.105f

// the look of each beach in 3D
typedef struct {
    float bx;                              // the building line (X, m)
    float hmin, hmax;                      // the building heights (m)
    float wmin, wmax, gap;                 // the building widths along the ride, and the gap after each
    float palm_r, palm_dr;                 // the palms on the city side: X and the spacing (0 = none)
    float palm_l, palm_dl;                 // the palms on the sea side
    float palm_h, lamp_h, umb_h, tower_h;  // the heights (m) of the billboards
    float umb_p;                           // the parasols: the part of the 6 m slots that have one
    float tower_d;                         // the spacing of the lifeguard posts (m)
    float sun_fx;                          // the sun in the view: the part of the width
} style3_t;

// (only Tel Aviv)
static const style3_t STYLE3[CRU_BEACHES] = {
        [CRU_B_TLV] = {22, 22, 58, 14, 24, 6, 5.6f, 11, 0, 0, 11, 5.2f, 2.4f, 4.5f, 0.5f, 150, 0.30f},
};

// the camera of the 3D view: the height, the distance behind the rider, the focal length, the
// side offset, the turn (yaw, rad) and the pitch (rows); and their speeds
typedef struct {
    float h, d, f, x, yaw, pitch;
    float vh, vd, vf, vx, vyaw, vpitch;
} cam3_t;
static cam3_t s_c3;
static float s_c3t[6];  // the soft targets
static int s_shot3;     // the 3D shot
static float s_shot3_t, s_shot3_len;
static int s_shots3_n;     // the shot changes (the test counts them)
static float s_punch3;     // > 0: a quick punch-in (an event)
static float s_swing = 1;  // the side of the SWING shot

// the view
static int s_view = V_SIDE, s_view_from = -1;
static float s_view_t, s_view_icon_t;
static float s_manual_t = -100;  // the ride time of the last change by hand
static int s_auto_i;             // the next automatic stretch
static bool s_auto_on;           // the view now is an automatic stretch
static float s_auto_end;
static int s_view_changes;  // the test counts them

// the frame of the 3D views (PSRAM) and the rows of this frame
// the dissolve of a view change: the last picture of the old view (PSRAM, the whole screen)
static uint16_t *s_snap;
static bool s_snap_ok;
static float s_3cx, s_3hy, s_3sun, s_3yawpx, s_3camx, s_3c, s_3f;
static float s_3camw;  // the camera along the ride (world art px)
static float s_3h;     // the camera height (m)
static int s_3hy_i;
static int s_3mask = 16;  // the dissolve of this frame (16 = all)

// the copies of the people frames at 2 x and 4 x (Scale2x), PSRAM; only for the sets that the 3D view draws
static uint8_t *s_lod2, *s_lod4;
static uint32_t s_lod_off2[CRU_FRAMES], s_lod_off4[CRU_FRAMES];
static uint8_t s_lod_lv[CRU_FRAMES];  // the copies of each frame: 0 none, 1 the 2 x copy, 2 the 2 x and the 4 x

// The span sets of the billboard images: for each image row, the runs of solid pixels (a pool
// of runs and, for each image, the first run of each row). [0..2]: the frames at 1, 2 and 4 x;
// [3]: the billboard images of the beach (B3_PALM .. B3_LM).
typedef struct {
    uint16_t a, n;
} run_t;
typedef struct {
    uint32_t *row;    // the first run of each row (h + 1 entries for each image)
    uint32_t *first;  // the first row entry of each image
    run_t *run;
} spanset_t;
#define N_B3 (CRU_IMG_B3_LM - CRU_IMG_B3_PALM + 1)
static spanset_t s_ss[4];

static void spanset_free(spanset_t *ss)
{
    heap_caps_free(ss->row);
    heap_caps_free(ss->first);
    heap_caps_free(ss->run);
    ss->row = ss->first = NULL;
    ss->run = NULL;
}

// the runs of n images (px[i], w[i] x h[i]) into one span set
static bool spanset_make(spanset_t *ss, int n, const uint8_t *const *px, const int *w, const int *h)
{
    size_t nrow = 0, nrun = 0;
    for (int i = 0; i < n; i++) {
        nrow += (size_t)h[i] + 1;
        for (int y = 0; y < h[i]; y++) {
            const uint8_t *r = px[i] + (size_t)y * (size_t)w[i];
            for (int x = 0; x < w[i]; x++) {
                if (r[x] && (x == 0 || !r[x - 1])) {
                    nrun++;
                }
            }
        }
    }
    ss->row = heap_caps_malloc(sizeof(uint32_t) * nrow, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    ss->first = heap_caps_malloc(sizeof(uint32_t) * (size_t)(n ? n : 1), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    ss->run = heap_caps_malloc(sizeof(run_t) * (nrun ? nrun : 1), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!ss->row || !ss->first || !ss->run) {
        spanset_free(ss);
        return false;
    }
    size_t ir = 0, iu = 0;
    for (int i = 0; i < n; i++) {
        ss->first[i] = (uint32_t)ir;
        for (int y = 0; y < h[i]; y++) {
            ss->row[ir++] = (uint32_t)iu;
            const uint8_t *r = px[i] + (size_t)y * (size_t)w[i];
            int x = 0;
            while (x < w[i]) {
                if (!r[x]) {
                    x++;
                    continue;
                }
                int a = x;
                while (x < w[i] && r[x]) {
                    x++;
                }
                ss->run[iu++] = (run_t){(uint16_t)a, (uint16_t)(x - a)};
            }
        }
        ss->row[ir++] = (uint32_t)iu;
    }
    return true;
}

static float x_of_y(float y)
{
    return (y - Y_MID) * X_PER_ROW;
}

static float curve_c(float along_m)
{
    return CURVE_C0 * sinf(2 * PI_F * along_m / CURVE_L);
}

// the turn of the view from the bends (rad): the integral of 2 c over the ride (bounded)
static float bend_yaw(float along_m)
{
    return -(CURVE_C0 * CURVE_L / PI_F) * cosf(2 * PI_F * along_m / CURVE_L);
}

// ---- the Scale2x copies of the people frames (the sets that walk on the promenade)
static void scale2x(const uint8_t *src, int w, int h, uint8_t *dst)
{
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t E = src[y * w + x];
            uint8_t B_ = y > 0 ? src[(y - 1) * w + x] : E, H_ = y < h - 1 ? src[(y + 1) * w + x] : E;
            uint8_t D = x > 0 ? src[y * w + x - 1] : E, F_ = x < w - 1 ? src[y * w + x + 1] : E;
            uint8_t e0 = E, e1 = E, e2 = E, e3 = E;
            if (B_ != H_ && D != F_) {
                e0 = D == B_ ? D : E;
                e1 = B_ == F_ ? F_ : E;
                e2 = D == H_ ? D : E;
                e3 = H_ == F_ ? F_ : E;
            }
            uint8_t *o = dst + (size_t)(2 * y) * (size_t)(2 * w) + 2 * x;
            o[0] = e0;
            o[1] = e1;
            o[2 * w] = e2;
            o[2 * w + 1] = e3;
        }
    }
}

static void lod_free(void)
{
    heap_caps_free(s_lod2);
    heap_caps_free(s_lod4);
    s_lod2 = s_lod4 = NULL;
    for (int i = 0; i < 4; i++) {
        spanset_free(&s_ss[i]);
    }
}

// The Scale2x copies that the 3D view needs (only the copies that a set needs):
// 2 = the 2 x and the 4 x copy (the people that come and go, the places on the promenade, the tokens);
// 1 = the 2 x copy only (the rider and the player from behind: never nearer than the camera distance; the
// places on the sand and the people that walk across: rare, far to a side; when one is nearer, its 2 x copy
// is scaled); 0 = none (the sets of the side view only)
static int lod_level(int set)
{
    switch (set) {
    case CRU_SET_DOG_F:
    case CRU_SET_DOG_B:
    case CRU_SET_WALKER_F:
    case CRU_SET_WALKER_B:
    case CRU_SET_BIKER_F:
    case CRU_SET_BIKER_B:
    case CRU_SET_SCOOTER_B:
    case CRU_SET_JOGGER_F:
    case CRU_SET_JOGGER_B:
    case CRU_SET_COUPLE_F:
    case CRU_SET_COUPLE_B:
    case CRU_SET_KID_F:
    case CRU_SET_KID_B:
    case CRU_SET_TOURIST_F:
    case CRU_SET_TOURIST_B:
    case CRU_SET_SKATER_F:
    case CRU_SET_SKATER_B:
    case CRU_SET_DANCER_A_F:
    case CRU_SET_DANCER_B_F:
    case CRU_SET_JUGGLER_F:
    case CRU_SET_ELEPHANT_F:
    case CRU_SET_STAND:
    case CRU_SET_KIOSK:
    case CRU_SET_FISHER:
    case CRU_SET_TOKEN:
        return 2;
    case CRU_SET_RIDER_BACK:
    case CRU_SET_PL_RUN_BACK:
    case CRU_SET_PL_SCOOT_BACK:
    case CRU_SET_PL_WALK_BACK:
    case CRU_SET_MATKOT:
    case CRU_SET_KICK:
    case CRU_SET_VOLLEY:
    case CRU_SET_SKIMMER:
    case CRU_SET_CHAIR:
    case CRU_SET_TOWER:
    case CRU_SET_COUPLE:  // (the side sets of the kinds that walk across)
    case CRU_SET_WALKER:
    case CRU_SET_KID:
    case CRU_SET_DOG:
        return 1;
    default:
        return 0;
    }
}

static bool lod_build(void)
{
    lod_free();
    size_t n2 = 0, n4 = 0;
    for (int s = 0; s < CRU_SET_COUNT; s++) {
        int lv = lod_level(s);
        for (int i = cru_set_first[s]; i < cru_set_first[s] + cru_set_n[s]; i++) {
            size_t px = (size_t)cru_frame[i].w * cru_frame[i].h;
            s_lod_lv[i] = (uint8_t)lv;
            if (lv >= 1) {
                n2 += px * 4;
            }
            if (lv >= 2) {
                n4 += px * 16;
            }
        }
    }
    s_lod2 = heap_caps_malloc(n2 ? n2 : 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_lod4 = heap_caps_malloc(n4 ? n4 : 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_lod2 || !s_lod4) {
        lod_free();
        return false;
    }
    size_t o2 = 0, o4 = 0;
    for (int i = 0; i < CRU_FRAMES; i++) {
        const cru_frame_t *f = &cru_frame[i];
        s_lod_off2[i] = (uint32_t)o2;
        s_lod_off4[i] = (uint32_t)o4;
        if (s_lod_lv[i] < 1) {
            continue;
        }
        scale2x(s_blob + f->off, f->w, f->h, s_lod2 + o2);
        if (s_lod_lv[i] >= 2) {
            scale2x(s_lod2 + o2, f->w * 2, f->h * 2, s_lod4 + o4);
            o4 += (size_t)f->w * f->h * 16;
        }
        o2 += (size_t)f->w * f->h * 4;
    }
    ESP_LOGI(TAG, "the near copies of the people (3D view): %u bytes", (unsigned)(n2 + n4));
    // the span sets: the frames at 1, 2 and 4 x, and the billboard images of the beach
    static const uint8_t *px[CRU_FRAMES > N_B3 ? CRU_FRAMES : N_B3];
    static int w[CRU_FRAMES > N_B3 ? CRU_FRAMES : N_B3], h[CRU_FRAMES > N_B3 ? CRU_FRAMES : N_B3];
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i < CRU_FRAMES; i++) {
            const cru_frame_t *f = &cru_frame[i];
            int m = 1 << k;
            px[i] = k == 0 ? s_blob + f->off : k == 1 ? s_lod2 + s_lod_off2[i] : s_lod4 + s_lod_off4[i];
            w[i] = f->w * m;
            h[i] = s_lod_lv[i] < k ? 0 : f->h * m;
        }
        if (!spanset_make(&s_ss[k], CRU_FRAMES, px, w, h)) {
            lod_free();
            return false;
        }
    }
    for (int i = 0; i < N_B3; i++) {
        const cru_img_t *im = &B->img[CRU_IMG_B3_PALM + i];
        px[i] = s_blob + im->off;
        w[i] = im->w;
        h[i] = im->h;
    }
    if (!spanset_make(&s_ss[3], N_B3, px, w, h)) {
        lod_free();
        return false;
    }
    return true;
}

// ---- the camera
static const struct {
    float h, d, f;
} CAM3[V_N] = {
        [V_SIDE] = {0, 0, 0},
#if BOARD_BAR_SCREEN
        [V_BACK] = {3.17f, 9.5f, V3_F},
#else
        [V_BACK] = {3.92f, 5.82f, V3_F},
#endif
};

enum {
    S3_CHASE,
    S3_HIGH,
    S3_LOW,
    S3_WIDE,
    S3_SWING,
    S3_N
};

static void shot3(int sh, float len)
{
    if (sh != s_shot3) {
        s_shots3_n++;
    }
    s_shot3 = sh;
    s_shot3_t = 0;
    s_shot3_len = len;
}

// the targets of the shot (h, d, f, x, yaw, pitch)
static void cam3_targets(int view, float *t)
{
    float h = CAM3[view].h, d = CAM3[view].d, f = CAM3[view].f;
    t[0] = h, t[1] = d, t[2] = f, t[3] = 0, t[4] = 0, t[5] = 0;
    switch (s_shot3) {
    case S3_HIGH:
        t[0] = h * 1.9f, t[1] = d * 1.35f, t[2] = f * 0.92f;
        break;
    case S3_LOW:
        t[0] = h * 0.58f, t[1] = d * 0.8f;
        break;
    case S3_WIDE:
        t[2] = f * 0.74f, t[1] = d * 0.85f;
        break;
    case S3_SWING:
        t[3] = s_swing * 2.3f, t[4] = -t[3] / (d + 18);
        break;
    default:
        break;
    }
    if (s_punch3 > 0) {
        // a punch-in goes to the rider, never to a side: no side offset, no look to a side. The
        // camera also comes down, so the rider keeps its place on the screen and only gets bigger:
        // the row of the rider is f (h - 1) / d.
        t[0] = 1 + (t[0] - 1) * 0.86f / 1.32f;
        t[1] *= 0.86f;
        t[2] *= 1.32f;
        t[3] = t[4] = 0;
    }
    // the rider's feet (the row HY + pitch + h f / d) stay over the bottom edge: a high camera
    // looks down a little
    float feet = (float)V3_HY + t[5] + t[0] * t[2] / fmaxf(t[1], 0.5f);
    float lim = (float)V3_H - 6;
    if (feet > lim) {
        t[5] -= feet - lim;
    }
}

static void cam3_set(int view)
{
    float t[6];
    cam3_targets(view, t);
    s_c3 = (cam3_t){t[0], t[1], t[2], t[3], t[4], t[5], 0, 0, 0, 0, 0, 0};
    memcpy(s_c3t, t, sizeof(s_c3t));
}

static void spring(float *x, float *v, float target, float w, float h)
{
    float a = w * w * (target - *x) - 2 * w * *v;
    *v += a * h;
    *x += *v * h;
}

// the 3D director: shots that change every 4 to 7 s (the height, the distance, the focal
// length, a side offset), and the punch-ins of the events. All moves use springs.
static void director3(float dt)
{
    s_shot3_t += dt;
    if (s_punch3 > 0) {
        s_punch3 -= dt;
    }
    if (s_shot3_t > s_shot3_len) {
        int sh = s_shot3 == S3_CHASE ? (int[]){S3_HIGH, S3_LOW, S3_WIDE, S3_SWING}[irand(4)] : S3_CHASE;
        if (sh == S3_SWING) {
            s_swing = frand(0, 1) < 0.5f ? -1.0f : 1.0f;
        }
        shot3(sh, sh == S3_CHASE ? frand(4.5f, 6.5f) : frand(3.5f, 5.0f));
    }
    float t[6];
    cam3_targets(V_BACK, t);
    float h = dt;
    int steps = 1;
    while (h > 0.01f) {
        h *= 0.5f, steps *= 2;
    }
    float ks = 1 - expf(-h / 0.12f);
    // a punch-in is quick, and all its parts move together (so the rider stays in the frame)
    float wp = s_punch3 > 0 ? 9.0f : 0;
    for (int i = 0; i < steps; i++) {
        for (int k = 0; k < 6; k++) {
            s_c3t[k] += (t[k] - s_c3t[k]) * (wp > 0 ? 1.0f : ks);
        }
        spring(&s_c3.h, &s_c3.vh, s_c3t[0], wp > 0 ? wp : 3.2f, h);
        spring(&s_c3.d, &s_c3.vd, s_c3t[1], wp > 0 ? wp : 3.2f, h);
        spring(&s_c3.f, &s_c3.vf, s_c3t[2], wp > 0 ? wp : 3.6f, h);
        spring(&s_c3.x, &s_c3.vx, s_c3t[3], wp > 0 ? wp : 2.4f, h);
        spring(&s_c3.yaw, &s_c3.vyaw, s_c3t[4], wp > 0 ? wp : 2.6f, h);
        spring(&s_c3.pitch, &s_c3.vpitch, s_c3t[5], wp > 0 ? wp : 3.0f, h);
    }
    if (s_c3.h < 0.6f) {
        s_c3.h = 0.6f, s_c3.vh = 0;
    }
    if (s_c3.f < 40) {
        s_c3.f = 40, s_c3.vf = 0;
    }
    if (s_c3.d < 0) {
        s_c3.d = 0, s_c3.vd = 0;
    }
}

static void punch3(void)
{
    if (s_view != V_SIDE && s_punch3 <= 0) {
        s_punch3 = 0.7f;
    }
}

// ---- the frame: the camera now, the billboards and the building fronts
typedef struct {
    const uint8_t *px;
    uint16_t w, h;
    float x0, y0, inv;           // the top left (art px of the view) and the image px for each view px
    int16_t sx0, sx1, sy0, sy1;  // the rectangle on the view (clipped)
    bool mirror, spr;            // spr: the people palette
    float z;
    const uint32_t *srow;  // the span rows of the image (NULL: draw all its pixels)
    const run_t *runs;
} bb_t;
static bb_t s_bb[N_BB];
static int s_nbb;

typedef struct {
    float z0, z1, hb;  // the near and the far end (m from the camera), the height (m)
    float x0, x1;      // the view x of the near and the far end
    float bx;          // the lateral X of the front
    uint32_t seed;
} fac_t;
static fac_t s_fac[N_FAC];
static int s_nfac;

// the leash points of this frame (view art)
#define N_LP 96
static int16_t s_lpx[N_LP], s_lpy[N_LP];
static int s_nlp;

static float proj_x(float X, float z)
{
    return s_3cx + (X - s_3camx + s_3c * z * z) * s_3f / z + s_3yawpx;
}

static float proj_y(float hgt, float z)
{
    return s_3hy + (s_3h - hgt) * s_3f / z;
}

// a billboard: the image px (w x h), its base column ax at the lateral X and the distance z,
// mpp = metres for each image px
static bb_t *add_bb(const uint8_t *px, int w, int h, float ax, float X, float z, float mpp, bool mirror, bool spr)
{
    if (s_nbb >= N_BB || z < Z_NEAR || z > Z_FAR_LM) {
        return NULL;
    }
    float k = s_3f / z * mpp;  // view px for each image px
    if (k * (float)h < 1.0f) {
        return NULL;
    }
    float bx = proj_x(X, z), by = proj_y(0, z);
    bb_t *b = &s_bb[s_nbb];
    b->px = px;
    b->w = (uint16_t)w;
    b->h = (uint16_t)h;
    b->inv = 1.0f / k;
    b->x0 = bx - (mirror ? (float)(w - ax) : (float)ax) * k;
    b->y0 = by - (float)h * k;
    float x1 = b->x0 + (float)w * k, y1 = by;
    if (x1 < -V3_MX || b->x0 > V3_W + V3_MX || y1 < -V3_MY || b->y0 > V3_H + V3_MY) {
        return NULL;
    }
    b->sx0 = (int16_t)clampf(floorf(b->x0), -V3_MX, V3_W + V3_MX);
    b->sx1 = (int16_t)clampf(ceilf(x1), -V3_MX, V3_W + V3_MX);
    b->sy0 = (int16_t)clampf(floorf(b->y0), -V3_MY, V3_H + V3_MY);
    b->sy1 = (int16_t)clampf(ceilf(y1), -V3_MY, V3_H + V3_MY);
    b->mirror = mirror;
    b->spr = spr;
    b->z = z;
    b->srow = NULL;
    b->runs = NULL;
    s_nbb++;
    return b;
}

static void bb_spans(bb_t *b, const spanset_t *ss, int image)
{
    if (!b || !ss->row) {
        return;
    }
    b->srow = ss->row + ss->first[image];
    b->runs = ss->run;
}

// a people frame with its level of detail (Scale2x copies when it is near)
static void add_person_bb(int set, int f, float X, float z, bool mirror, float mpp)
{
    const cru_frame_t *fr = frame_of(set, f);
    int idx = (int)(fr - cru_frame);
    float k = s_3f / fmaxf(z, Z_NEAR) * mpp;
    int ax = (fr->cmin + fr->cmax + 1) / 2;
    int lv = s_lod2 && s_lod4 ? s_lod_lv[idx] : 0;
    if (k > 2.6f && lv >= 2) {
        bb_spans(add_bb(s_lod4 + s_lod_off4[idx], fr->w * 4, fr->h * 4, (float)ax * 4, X, z, mpp * 0.25f, mirror, true),
                 &s_ss[2], idx);
    } else if (k > 1.3f && lv >= 1) {
        bb_spans(add_bb(s_lod2 + s_lod_off2[idx], fr->w * 2, fr->h * 2, (float)ax * 2, X, z, mpp * 0.5f, mirror, true),
                 &s_ss[1], idx);
    } else {
        bb_spans(add_bb(s_blob + fr->off, fr->w, fr->h, (float)ax, X, z, mpp, mirror, true), &s_ss[0], idx);
    }
}

static void add_img_bb(int img, float X, float z, float hgt_m, bool mirror)
{
    const cru_img_t *im = &B->img[img];
    if (!im->w) {
        return;
    }
    bb_spans(add_bb(img_px(img), im->w, im->h, (float)im->x0, X, z, hgt_m / (float)im->h, mirror, false), &s_ss[3],
             img - CRU_IMG_B3_PALM);
}

static int cmp_bb(const void *a, const void *b)
{
    float p = ((const bb_t *)a)->z, q = ((const bb_t *)b)->z;
    return p < q ? 1 : p > q ? -1 : 0;
}

static uint32_t hash32(uint32_t n)
{
    n = (n ^ 61) ^ (n >> 16);
    n *= 9;
    n ^= n >> 4;
    n *= 0x27d4eb2d;
    n ^= n >> 15;
    return n;
}

static float hashf(uint32_t n)
{
    return (float)(hash32(n) & 0xFFFF) / 65535.0f;
}

static bool place_world(float *along_rel, float *X, int *sand);

// The 3D view looks along the ride, so the people that walk along it show their front (they come toward the
// camera) or their back (they go away): the sets *_F and *_B. The side set stays for the people that walk across the promenade and for
// the kinds with no such art (-1). big: the set is at the size of the rider from behind (RIDER_MPP).
static const struct {
    int16_t front, back;
    bool big;
} VIEW3[K_N] = {
        [K_COUPLE] = {CRU_SET_COUPLE_F, CRU_SET_COUPLE_B, false},
        [K_TOURIST] = {CRU_SET_TOURIST_F, CRU_SET_TOURIST_B, false},
        [K_WALKER] = {CRU_SET_WALKER_F, CRU_SET_WALKER_B, false},
        [K_KID] = {CRU_SET_KID_F, CRU_SET_KID_B, false},
        [K_JOGGER] = {CRU_SET_JOGGER_F, CRU_SET_JOGGER_B, false},
        [K_SKATER] = {CRU_SET_SKATER_F, CRU_SET_SKATER_B, false},
        [K_SCOOTER] = {-1, CRU_SET_SCOOTER_B, true},                     // (the scooters come from behind)
        [K_DANCER_A] = {CRU_SET_DANCER_A_F, CRU_SET_DANCER_A_F, false},  // (the groups face the path)
        [K_DANCER_B] = {CRU_SET_DANCER_B_F, CRU_SET_DANCER_B_F, false},
        [K_JUGGLER] = {CRU_SET_JUGGLER_F, CRU_SET_JUGGLER_F, false},
        [K_ELEPHANT] = {CRU_SET_ELEPHANT_F, CRU_SET_ELEPHANT_F, false},
        [K_BIKER] = {CRU_SET_BIKER_F, CRU_SET_BIKER_B, true},
        [K_QADAM] = {-1, -1, false},  // (the cast of ONE MORE SUNSET: the side view only)
        [K_QNOA] = {-1, -1, false},
        [K_QTOUR] = {-1, -1, false},
        [K_QMAYA] = {-1, -1, false},
};

// the set, the frame and the mirror of a person in the 3D view; false: the side set (across the promenade)
static bool person3(const person_t *p, int *set, int *f, bool *mir, float *mpp)
{
    bool across = p->cross > 0 && fabsf(p->ty - p->y) > 0.5f;
    int s = across ? -1 : p->dir < 0 ? VIEW3[p->kind].front : VIEW3[p->kind].back;
    *mpp = PEOPLE_MPP;
    if (s >= 0) {
        // the 4-frame cycle of the front and the back, at the speed of the 6-frame side cycle; frame 4: the
        // photo of a tourist, the spray of the elephant
        *set = s;
        *f = ((int)(p->anim * 4.0f / 6.0f)) & 3;
        if ((p->kind == K_TOURIST && p->stop_t > 0) || (p->kind == K_ELEPHANT && p->spray > 0)) {
            *f = 4;
        }
        *mir = false;
        if (VIEW3[p->kind].big) {
            *mpp = RIDER_MPP;
        }
        return true;
    }
    *set = KIND[p->kind].set;
    *f = (int)p->anim;
    if (p->kind == K_TOURIST && p->stop_t > 0) {
        *f = 0;
    }
    if (p->kind == K_ELEPHANT) {
        *f = p->spray > 0 ? 4 : (*f & 3);
    }
    // across the promenade it faces the way that it walks (the rows grow to the right of the view)
    *mir = across ? p->ty < p->y : p->dir < 0;
    return false;
}

// the people, the place of an offer, the rider: the same objects as the side view
static void collect3_people(void)
{
    float cam_m = s_3camw / PX_PER_M;
    s_nlp = 0;
    for (int i = 0; i < N_PEOPLE; i++) {
        const person_t *p = &s_p[i];
        if (!p->on) {
            continue;
        }
        float z = p->x / PX_PER_M - cam_m;
        if (z < Z_NEAR || z > 120) {
            continue;
        }
        float X = x_of_y(p->y);
        int set, f;
        bool mir;
        float mpp;
        bool fb = person3(p, &set, &f, &mir, &mpp);
        add_person_bb(set, f, X + (p->stumble > 0 ? 0.08f * (float)((int)(p->stumble * 30) % 3 - 1) : 0), z, mir, mpp);
        if (p->kind == K_WALKER) {
            float dz = p->dx / PX_PER_M - cam_m, dX = x_of_y(p->dy);
            if (dz < Z_NEAR) {
                continue;
            }
            // the dog: its front or its back like the walker (it walks ahead of the walker), or its side
            int dset = fb ? (p->dir < 0 ? CRU_SET_DOG_F : CRU_SET_DOG_B) : CRU_SET_DOG;
            add_person_bb(dset, (int)(p->anim * 1.5f), dX, dz, fb ? false : mir, PEOPLE_MPP);
            // the leash: from the hand (1 m up; at the right in the front and the back views) to the collar
            // (0.4 m up), with a sag
            float hX = X + (fb ? 0.3f : 0);
            for (int k = 0; k <= 12 && s_nlp < N_LP; k++) {
                float u = (float)k / 12.0f;
                float zz = lerpf(z, dz, u), XX = lerpf(hX, dX, u), hh = lerpf(1.0f, 0.4f, u) - 0.25f * sinf(PI_F * u);
                if (zz < Z_NEAR) {
                    continue;
                }
                s_lpx[s_nlp] = (int16_t)proj_x(XX, zz);
                s_lpy[s_nlp] = (int16_t)proj_y(hh, zz);
                s_nlp++;
            }
        }
    }
    // the place of the offered mission (the players, a fisherman, a stand ...)
    float ar, X;
    int sand;
    if (place_world(&ar, &X, &sand)) {
        const mission_t *m = &MISSION[s_of_m];
        float z = ar + (rider_wx() - s_3camw) / PX_PER_M;
        int f = (int)(s_anim_t * 4);
        if (s_of_m == MI_MATKOT) {
            add_person_bb(CRU_SET_MATKOT, f, X + 1.4f, z, false, PEOPLE_MPP);
            add_person_bb(CRU_SET_MATKOT, f + 2, X - 1.4f, z + 0.4f, true, PEOPLE_MPP);
        } else if (m->set >= 0) {
            add_person_bb(m->set, f, X, z, false, PEOPLE_MPP);
        }
    }
    // the tokens on the path
    for (int i = 0; i < N_TOK; i++) {
        const token_t *t = &s_tok[i];
        if (!t->on) {
            continue;
        }
        float z = t->x / PX_PER_M - cam_m, X = x_of_y(t->y);
        if (z < Z_NEAR || z > 120) {
            continue;
        }
        add_person_bb(CRU_SET_TOKEN, t->kind, X, z, false, PEOPLE_MPP);
    }
    // the rider seen from behind (the distance of the camera)
    {
        float z = s_c3.d;
        if (s_pt == PT_DOG) {
            // the dog ahead of the player, and the leash from the hand
            float dz = z + 1.3f, dX = x_of_y(s_ry + s_dog_dy), hX = x_of_y(s_ry) + 0.45f;
            add_person_bb(CRU_SET_DOG_B, (int)(s_pl_anim * 1.5f), dX, dz, false, PEOPLE_MPP);
            for (int k = 0; k <= 12 && s_nlp < N_LP; k++) {
                float u = (float)k / 12.0f, zz = lerpf(fmaxf(z, Z_NEAR + 0.2f), dz, u);
                float XX = lerpf(hX, dX, u), hh = lerpf(1.0f, 0.4f, u) - 0.2f * sinf(PI_F * u);
                s_lpx[s_nlp] = (int16_t)proj_x(XX, zz);
                s_lpy[s_nlp] = (int16_t)proj_y(hh, zz);
                s_nlp++;
            }
        }
        if (z > 3.0f) {
            int set = s_pt == PT_RUN     ? CRU_SET_PL_RUN_BACK
                      : s_pt == PT_SCOOT ? CRU_SET_PL_SCOOT_BACK
                      : s_pt == PT_DOG   ? CRU_SET_PL_WALK_BACK
                                         : CRU_SET_RIDER_BACK;
            int f = s_pt == PT_BIKE    ? ((int)(s_pedal * 4.0f / 6.0f)) & 3
                    : s_pt == PT_SCOOT ? (int)(s_anim_t * 4) & 3
                                       : ((int)(s_pl_anim * 4.0f / 6.0f)) & 3;
            float X = x_of_y(s_ry) + (s_wobble > 0 ? 0.06f * (float)((int)(s_wobble * 40) % 3 - 1) : 0);
            float k = s_3f / z * RIDER_MPP;
            const cru_frame_t *fr = frame_of(set, f);
            int idx = (int)(fr - cru_frame);
            int ax = fr->w / 2;
            if (k > 1.3f && s_lod2 && s_lod_lv[idx] >= 1) {
                bb_spans(add_bb(s_lod2 + s_lod_off2[idx], fr->w * 2, fr->h * 2, (float)ax * 2, X, z, RIDER_MPP * 0.5f,
                                false, true),
                         &s_ss[1], idx);
            } else {
                bb_spans(add_bb(s_blob + fr->off, fr->w, fr->h, (float)ax, X, z, RIDER_MPP, false, true), &s_ss[0],
                         idx);
            }
        }
    }
}

static void collect3_world(void)
{
    const style3_t *st = &STYLE3[s_beach];
    float cam_m = s_3camw / PX_PER_M;
    float a0 = cam_m + Z_NEAR, a1 = cam_m + Z_FAR;
    // the palms on the city side and on the sea side
    if (st->palm_dr > 0) {
        for (int i = (int)floorf(a0 / st->palm_dr); i <= (int)(a1 / st->palm_dr); i++) {
            float al = ((float)i + 0.25f * hashf((uint32_t)i * 7 + 1)) * st->palm_dr;
            add_img_bb(CRU_IMG_B3_PALM, st->palm_r + 0.6f * hashf((uint32_t)i * 7 + 2), al - cam_m,
                       st->palm_h * (0.85f + 0.3f * hashf((uint32_t)i * 7 + 3)), (hash32((uint32_t)i) & 1) != 0);
        }
    }
    if (st->palm_dl > 0) {
        for (int i = (int)floorf(a0 / st->palm_dl); i <= (int)(a1 / st->palm_dl); i++) {
            float al = ((float)i + 0.5f) * st->palm_dl;
            add_img_bb(CRU_IMG_B3_PALM, st->palm_l, al - cam_m, st->palm_h * (0.8f + 0.3f * hashf((uint32_t)i * 5 + 9)),
                       (hash32((uint32_t)i * 3) & 1) != 0);
        }
    }
    // the lamps: at the places of the lamps of the side view (with their pools of light)
    for (int l = 0; l < B->lamps; l++) {
        float lx = B->lamp_x[l];
        int k0 = (int)floorf((s_3camw + Z_NEAR * PX_PER_M - lx) / (float)CRU_PROM_W);
        for (int k = k0; k <= k0 + (int)(Z_FAR * PX_PER_M / CRU_PROM_W) + 1; k++) {
            float al = (lx + (float)k * (float)CRU_PROM_W) / PX_PER_M;
            add_img_bb(CRU_IMG_B3_LAMP, -3.6f, al - cam_m, st->lamp_h, false);
        }
    }
    // the parasols and the lifeguard posts on the sand
    for (int i = (int)floorf(a0 / 6.0f); i <= (int)(a1 / 6.0f); i++) {
        if (hashf((uint32_t)i * 13 + 5) > st->umb_p) {
            continue;
        }
        float al = ((float)i + 0.6f * hashf((uint32_t)i * 13 + 6)) * 6.0f;
        add_img_bb(CRU_IMG_B3_UMB, -6.0f - 6.0f * hashf((uint32_t)i * 13 + 7), al - cam_m, st->umb_h, false);
    }
    for (int i = (int)floorf(a0 / st->tower_d); i <= (int)(a1 / st->tower_d); i++) {
        float al = ((float)i + 0.4f) * st->tower_d;
        add_img_bb(CRU_IMG_B3_TOWER, -9.0f, al - cam_m, st->tower_h, false);
    }
    // the building fronts on the city side
    s_nfac = 0;
    float slot = st->wmax + st->gap;
    for (int i = (int)floorf((a0 - st->wmax) / slot); i <= (int)(a1 / slot) && s_nfac < N_FAC; i++) {
        uint32_t sd = hash32((uint32_t)i * 2654435761u + (uint32_t)s_beach);
        float w = st->wmin + (st->wmax - st->wmin) * hashf(sd);
        float al0 = (float)i * slot + st->gap * 0.5f * hashf(sd + 1);
        float z0 = al0 - cam_m, z1 = z0 + w;
        if (z1 < Z_NEAR || z0 > Z_FAR) {
            continue;
        }
        fac_t *f = &s_fac[s_nfac++];
        f->z0 = fmaxf(z0, Z_NEAR);
        f->z1 = fminf(z1, Z_FAR);
        f->hb = st->hmin + (st->hmax - st->hmin) * hashf(sd + 2);
        f->bx = st->bx;
        f->x0 = proj_x(f->bx, f->z0);
        f->x1 = proj_x(f->bx, f->z1);
        f->seed = sd;
    }
}

static void fac3_columns(void);

// the frame setup: the camera, the things in view (core 0, before the rows)
static void frame3_setup(void)
{
    s_3f = s_c3.f;
    s_3h = s_c3.h;
    s_3cx = (float)V3_W * 0.5f;
    s_3hy = (float)V3_HY + s_c3.pitch;
    s_3hy_i = (int)floorf(s_3hy);
    s_3camw = rider_wx() - s_c3.d * PX_PER_M;
    float cam_m = s_3camw / PX_PER_M;
    s_3c = curve_c(cam_m);
    s_3camx = x_of_y(s_ry) + s_c3.x;
    s_3yawpx = -s_c3.yaw * s_3f;
    s_3sun = STYLE3[s_beach].sun_fx * (float)V3_W + s_3yawpx + bend_yaw(cam_m) * s_3f;
    s_nbb = 0;
    collect3_world();
    collect3_people();
    qsort(s_bb, (size_t)s_nbb, sizeof(bb_t), cmp_bb);
    fac3_columns();
}

// ---- one art row of the 3D view (y in -V3_MY .. V3_H + V3_MY - 1) into rc->art (F3_W colours)
static void sea3_row(uint8_t *idx, int y, float z, int x0, int n)
{
    uint8_t c = z > 140  ? CRU_I_SEA_H
                : z > 90 ? CRU_I_SEA_F0
                : z > 55 ? CRU_I_SEA_F1
                : z > 35 ? CRU_I_SEA_M0
                : z > 22 ? CRU_I_SEA_M1
                : z > 14 ? CRU_I_SEA_N0
                         : CRU_I_SEA_N1;
    uint8_t g = z > 140  ? CRU_I_SEA_H
                : z > 90 ? CRU_I_SEA_F0G
                : z > 55 ? CRU_I_SEA_F1G
                : z > 35 ? CRU_I_SEA_M0G
                : z > 22 ? CRU_I_SEA_M1G
                : z > 14 ? CRU_I_SEA_N0G
                         : CRU_I_SEA_N1G;
    bool sun = !(B->flags & CRU_F_SUN_BEHIND) && sun_alt(s_t) > -8;
    float dy = (float)y - s_3hy;
    float gw = 20 + dy * 2.0f, gl = 1.5f + dy * 0.9f;
    float pw = 0.05f + dy * 0.002f;
    for (int i = 0; i < n; i++) {
        if (idx[i]) {
            continue;
        }
        int x = x0 + i;
        float d = fabsf((float)x - s_3sun);
        uint8_t v = sun && d < gw ? g : c;
        uint32_t hs = hash32((uint32_t)(x * 7919 + y * 104729));
        float r = (float)(hs & 0xFFFF) / 65535.0f;
        if (sun && d < gl && r < 0.5f) {
            v = (uint8_t)(CRU_I_GL0 + ((x + 2 * y) & 3));
        } else if (r < pw) {
            v = (uint8_t)(CRU_I_WV0 + ((x / 7 + y) & 3));
        }
        idx[i] = v;
    }
}

static void ground3_row(const rctx_t *rc, int y)
{
    uint8_t *idx = rc->idx;
    float dy = fmaxf((float)y + 0.5f - s_3hy, 0.25f);  // (the rows at the horizon: very far)
    float z = fminf(s_3h * s_3f / dy, 3000.0f);
    float W = s_3camw + z * PX_PER_M;  // the world along (art px)
    float vf = fmodf(W, (float)CRU_PROM_W);
    if (vf < 0) {
        vf += (float)CRU_PROM_W;
    }
    int v = (int)(vf * (float)CRU_TEX_H / (float)CRU_PROM_W);
    float du = z / (s_3f * CRU_TEX_DX);
    int lvl = du < 1.6f ? 0 : du < 3.2f ? 1 : 2;
    const cru_img_t *T = &B->img[CRU_IMG_G3_T0 + lvl];
    const uint8_t *row = img_px(CRU_IMG_G3_T0 + lvl) + (size_t)((v >> lvl) < T->h ? (v >> lvl) : T->h - 1) * T->w;
    // X at the left column, and its step
    float X0 = s_3camx - s_3c * z * z + ((float)(-V3_MX) + 0.5f - s_3cx - s_3yawpx) * z / s_3f;
    float u0 = clampf((X0 - CRU_TEX_X0) / CRU_TEX_DX / (float)(1 << lvl), -20000, 20000);
    float dU = clampf(du / (float)(1 << lvl), 0, 30);
    int32_t uf = (int32_t)(u0 * 65536.0f), duf = (int32_t)(dU * 65536.0f);
    int tw = T->w;
    bool sea = false;
    for (int i = 0; i < F3_W; i++, uf += duf) {
        int u = uf >> 16;
        uint8_t c;
        if (uf < 0) {
            c = 0;
        } else {
            c = row[u < tw ? u : tw - 1];
        }
        idx[i] = c;
        sea |= c == 0;
    }
    if (sea) {
        sea3_row(idx, y, z, -V3_MX, F3_W);
    }
}

// The building fronts: for each column of the frame, the front that covers it (they do not
// overlap: one plane, from far to near), its distance, its top and bottom rows, the hash of its
// window column (or no window column). The rows then need only the height of the pixel.
static int8_t s_fcol_f[F3_W];  // the front of the column (-1 = none)
static float s_fcol_z[F3_W], s_fcol_y0[F3_W], s_fcol_y1[F3_W];
static uint32_t s_fcol_win[F3_W];  // 0 = not a window column, else the hash seed of the column

static void fac3_columns(void)
{
    memset(s_fcol_f, -1, sizeof(s_fcol_f));
    float cam_m = s_3camw / PX_PER_M;
    for (int k = s_nfac - 1; k >= 0; k--) {
        const fac_t *f = &s_fac[k];
        float xa = f->x0, xb = f->x1;
        int a = (int)ceilf(fminf(xa, xb) - 0.5f), b = (int)floorf(fmaxf(xa, xb) - 0.5f);
        if (a < -V3_MX) {
            a = -V3_MX;
        }
        if (b > V3_W + V3_MX - 1) {
            b = V3_W + V3_MX - 1;
        }
        float iz0 = 1.0f / f->z0, iz1 = 1.0f / f->z1, dxi = xb == xa ? 0 : 1.0f / (xb - xa);
        for (int x = a; x <= b; x++) {
            float u = ((float)x + 0.5f - xa) * dxi;
            float z = 1.0f / ((1 - u) * iz0 + u * iz1);  // perspective correct
            int c = x + V3_MX;
            s_fcol_f[c] = (int8_t)k;
            s_fcol_z[c] = z;
            s_fcol_y0[c] = proj_y(f->hb, z);
            s_fcol_y1[c] = proj_y(0, z);
            float al = cam_m + z, cl = al - 3.0f * floorf(al * (1.0f / 3.0f));
            s_fcol_win[c] = (cl > 0.7f && cl < 2.2f) ? (f->seed + (uint32_t)(al * (1.0f / 3.0f)) * 131u) | 1u : 0;
        }
    }
}

// the building fronts on this row (the bg colours on rc->art)
static void fac3_row(const rctx_t *rc, int y)
{
    uint16_t *art = rc->art;
    float yc = (float)y + 0.5f;
    float dyf = (yc - s_3hy) / s_3f;
    for (int c = 0; c < F3_W; c++) {
        int k = s_fcol_f[c];
        if (k < 0 || yc < s_fcol_y0[c] || yc >= s_fcol_y1[c]) {
            continue;
        }
        const fac_t *f = &s_fac[k];
        float hgt = s_3h - dyf * s_fcol_z[c];  // the height of this pixel on the front
        uint8_t col = CRU_I_BLD_LIT;
        if (hgt > f->hb - 0.45f) {
            col = CRU_I_BLD_RIM;
        } else if (hgt < 2.6f) {
            col = CRU_I_BLD_SH;  // the ground floor in shade
        } else if (s_fcol_win[c]) {
            float fl = hgt * 0.3125f;
            int fi = (int)fl;
            float fr = fl - (float)fi;
            if (fr > 0.31f && fr < 0.69f) {
                uint32_t hs = hash32(s_fcol_win[c] + (uint32_t)fi * 977u);
                int r = (int)(hs % 9);
                col = r < 2   ? CRU_I_WIN_A
                      : r < 3 ? CRU_I_WIN_B
                      : r < 4 ? CRU_I_WIN_C
                      : r < 7 ? CRU_I_BLD_MID
                              : CRU_I_BLD_DARK;
            }
        }
        art[c] = s_lut_bg[col];
    }
    // the near ends of the buildings (in shade), from the front back to the city
    float dy = yc - s_3hy;
    for (int k = s_nfac - 1; k >= 0; k--) {
        const fac_t *f = &s_fac[k];
        if (f->z0 <= Z_NEAR + 0.05f) {
            continue;
        }
        float ya = proj_y(f->hb, f->z0), yb = proj_y(0, f->z0);
        if (yc < ya || yc >= yb) {
            continue;
        }
        float e0 = proj_x(f->bx, f->z0), e1 = proj_x(f->bx + 14.0f, f->z0);
        int ea = (int)ceilf(fminf(e0, e1) - 0.5f), eb = (int)floorf(fmaxf(e0, e1) - 0.5f);
        if (ea < -V3_MX) {
            ea = -V3_MX;
        }
        if (eb > V3_W + V3_MX - 1) {
            eb = V3_W + V3_MX - 1;
        }
        float hgt = s_3h - dy * f->z0 / s_3f;
        float fl = hgt * 0.3125f, fr = fl - floorf(fl);
        bool wrow = fr > 0.31f && fr < 0.69f && hgt > 2.5f && hgt < f->hb - 0.6f;
        for (int x = ea; x <= eb; x++) {
            uint8_t c = CRU_I_BLD_SH;
            if (wrow && ((x - ea) / 3) % 2 == 0) {
                c = (hash32(f->seed + (uint32_t)x * 31u + (uint32_t)fl) % 3) ? CRU_I_BLD_DARK : CRU_I_WIN_B;
            }
            art[x + V3_MX] = s_lut_bg[c];
        }
    }
}

static void bb3_row(const rctx_t *rc, int y)
{
    uint16_t *art = rc->art;
    for (int k = 0; k < s_nbb; k++) {
        const bb_t *b = &s_bb[k];
        if (y < b->sy0 || y >= b->sy1) {
            continue;
        }
        int iy = (int)(((float)y + 0.5f - b->y0) * b->inv);
        if (iy < 0 || iy >= b->h) {
            continue;
        }
        const uint8_t *row = b->px + (size_t)iy * b->w;
        const uint16_t *lut = b->spr ? s_lut_spr : s_lut_bg;
        float k1 = 1.0f / b->inv;  // view px for each image px
        int32_t duf = (int32_t)(b->inv * 65536.0f);
        if (b->srow) {
            for (uint32_t r = b->srow[iy]; r < b->srow[iy + 1]; r++) {
                int a = b->runs[r].a, n = b->runs[r].n;
                if (b->mirror) {
                    a = b->w - (a + n);
                }
                // the view columns whose middle falls in the run
                int x0 = (int)ceilf(b->x0 + (float)a * k1 - 0.5f), x1 = (int)ceilf(b->x0 + (float)(a + n) * k1 - 0.5f);
                if (x0 < b->sx0) {
                    x0 = b->sx0;
                }
                if (x1 > b->sx1) {
                    x1 = b->sx1;
                }
                if (x0 >= x1) {
                    continue;
                }
                int32_t uf = (int32_t)((((float)x0 + 0.5f) - b->x0) * b->inv * 65536.0f);
                for (int x = x0; x < x1; x++, uf += duf) {
                    int ix = uf >> 16;
                    if (ix < 0) {
                        ix = 0;
                    }
                    if (ix >= b->w) {
                        ix = b->w - 1;
                    }
                    uint8_t v = row[b->mirror ? b->w - 1 - ix : ix];
                    if (v) {
                        art[x + V3_MX] = lut[v];
                    }
                }
            }
            continue;
        }
        float fx = ((float)b->sx0 + 0.5f - b->x0) * b->inv;
        int32_t uf = (int32_t)(fx * 65536.0f);
        for (int x = b->sx0; x < b->sx1; x++, uf += duf) {
            int ix = uf >> 16;
            if (ix < 0 || ix >= b->w) {
                continue;
            }
            uint8_t v = row[b->mirror ? b->w - 1 - ix : ix];
            if (v) {
                art[x + V3_MX] = lut[v];
            }
        }
    }
    for (int i = 0; i < s_nlp; i++) {
        if (s_lpy[i] == y && s_lpx[i] >= -V3_MX && s_lpx[i] < V3_W + V3_MX) {
            art[s_lpx[i] + V3_MX] = s_lut_spr[CRU_S_LEASH];
        }
    }
}

// the sky part of a row (over the horizon): the wide sky, the sun, the clouds, the far strip
static void sky3_row(const rctx_t *rc, int y)
{
    uint8_t *idx = rc->idx;
    int Y = CRU_HORIZON - s_3hy_i + y;  // the scene row of the side view
    int glow = B->glow_x[BOARD_BAR_SCREEN ? 0 : 1];
    int X0 = (int)floorf((float)glow - s_3sun - (float)CRU_WIDE_OFF) - V3_MX;
    if (Y < CRU_SKY_TOP) {
        Y = CRU_SKY_TOP;
    }
    fixed_row(rc, CRU_IMG_SKY, Y, X0, F3_W);
    // the sun (as the side view, at the sun of this view; at Barcelona the 3D views look along the
    // beach to Montjuic, so the sun is ahead there and sets behind the hill)
    {
        float alt = sun_alt(s_t);
        float cy = s_3hy - alt;
        if (alt > -6 && (float)y >= cy - 10 && (float)y < cy + 11) {
            float r = 5.0f, ry = r * (0.72f + 0.28f * clampf(alt / 8.0f, 0, 1));
            for (int x = (int)(s_3sun - 10); x < (int)(s_3sun + 11); x++) {
                int i = x + V3_MX;
                if (i < 0 || i >= F3_W) {
                    continue;
                }
                float dx = ((float)x + 0.5f - s_3sun) / r, dyy = ((float)y + 0.5f - cy) / ry;
                float d = sqrtf(dx * dx + dyy * dyy);
                if (d <= 0.55f) {
                    idx[i] = CRU_I_SUN_CORE;
                } else if (d <= 0.85f) {
                    idx[i] = CRU_I_SUN_MID;
                } else if (d <= 1.0f) {
                    idx[i] = CRU_I_SUN_EDGE;
                } else if (d <= 1.22f) {
                    idx[i] = CRU_I_SUN_HALO;
                } else if (d <= 1.6f && dith(0.25f, x, y)) {
                    idx[i] = CRU_I_SUN_HALO;
                }
            }
        }
    }
    // the clouds and the far strip: the column under the sun of the side view is under this sun
    int Xs = (int)floorf(SUN_VIEW_X - s_3sun) - V3_MX;
    int oc = (int)floorf(s_scroll * 0.03f + floorf(s_anim_t * 10) * 0.15f);
    int of = (int)floorf(s_scroll * 0.08f + s_far_off);
    span_row(rc, SP_CLOUDS, Y, Xs, F3_W, oc, false);
    span_row(rc, SP_FAR, Y, Xs, F3_W, of, false);
}

static void gulls3_row(const rctx_t *rc, int y)
{
    uint16_t *art = rc->art;
    for (int i = 0; i < N_GULLS; i++) {
        const gull_t *g = &s_gull[i];
        int gy = (int)g->y - (CRU_HORIZON - s_3hy_i);
        if (y < gy || y >= gy + 3) {
            continue;
        }
        int f = g->glide ? 4 : (int)g->ph % 4;
        const cru_frame_t *fr = frame_of(CRU_SET_GULL, f);
        const uint8_t *row = s_blob + fr->off + (size_t)(y - gy) * fr->w;
        int gx = (int)(g->x - SUN_VIEW_X + s_3sun);
        for (int c = 0; c < fr->w; c++) {
            int k = gx + c + V3_MX;
            if (k >= 0 && k < F3_W && row[c]) {
                art[k] = s_lut_spr[row[c]];
            }
        }
    }
}

static void compose3_row(const rctx_t *rc, int y)
{
    if (y < s_3hy_i) {
        sky3_row(rc, y);
    } else {
        ground3_row(rc, y);
    }
    for (int i = 0; i < F3_W; i++) {
        rc->art[i] = s_lut_bg[rc->idx[i]];
    }
    if (y < s_3hy_i) {
        gulls3_row(rc, y);
    }
    fac3_row(rc, y);
    bb3_row(rc, y);
}

// two screen rows from one art row of the view (V3_W colours), with the dissolve mask; rc->line
// (internal RAM, SCR_W) holds the doubled row (not the stack: the worker has a small stack)
static void put3_rows(const rctx_t *rc, const uint16_t *src, int ar)
{
    uint32_t *line = (uint32_t *)rc->line;
    for (int x = 0; x < SCR_W / 2; x++) {
        line[x] = (uint32_t)src[x] * 0x10001u;
    }
    const uint16_t *l16 = rc->line;
    for (int k = 0; k < 2; k++) {
        int sy = 2 * ar + k;
        if (sy >= SCR_H) {
            return;
        }
        uint16_t *dst = g_fb + (size_t)sy * SCR_W;
        if (s_3mask >= 16) {
            memcpy(dst, line, SCR_W * sizeof(uint16_t));
        } else if (s_dis_snap) {
            const uint8_t *bay = BAYER4[(sy >> 1) & 3];
            const uint16_t *old = s_dis_snap + (size_t)sy * SCR_W;
            for (int sx = 0; sx < SCR_W; sx++) {
                dst[sx] = bay[(sx >> 1) & 3] < s_3mask ? l16[sx] : old[sx];
            }
        } else {
            for (int sx = 0; sx < SCR_W; sx++) {
                if (BAYER4[(sy >> 1) & 3][(sx >> 1) & 3] < s_3mask) {
                    dst[sx] = l16[sx];
                }
            }
        }
    }
}

// The rows of the view: part 0/1 of 2 (the even and the odd rows), or all
static void render3_rows(const rctx_t *rc, int part, int parts)
{
    for (int y = 0; y < V3_H; y++) {
        if (parts > 1 && (y & 1) != part) {
            continue;
        }
        compose3_row(rc, y);
        put3_rows(rc, rc->art + V3_MX, y);
    }
}

// the screen point of a world point (along_rel = metres ahead of the rider, X, the height):
// false = not on the screen (behind the camera)
static bool scr3(float along_rel, float X, float hgt, int *sx, int *sy)
{
    float z = along_rel + (rider_wx() - s_3camw) / PX_PER_M;
    if (z < Z_NEAR) {
        return false;
    }
    *sx = (int)(proj_x(X, z) * 2);
    *sy = (int)(proj_y(hgt, z) * 2);
    return true;
}

// the screen point of a point over the horizon (the view x in art px, the rows over the horizon)
static void scr3_sky(float x, float up, int *sx, int *sy)
{
    *sx = (int)(x * 2);
    *sy = (int)((s_3hy - up) * 2);
}

static void render_3d(void)
{
    frame3_setup();
#ifdef ESP_PLATFORM
    int64_t t0 = esp_timer_get_time();
    if (s_rw_task) {
        s_rw_job = 1;
        xSemaphoreGive(s_rw_go);
        render3_rows(&s_rc[0], 0, 2);
        if (xSemaphoreTake(s_rw_done, pdMS_TO_TICKS(500)) != pdTRUE) {
            ESP_LOGE(TAG, "the second core did not end its rows");
        }
    } else {
        render3_rows(&s_rc[0], 0, 1);
    }
    s_prof3_rows += esp_timer_get_time() - t0;
    s_prof3_n++;
    s_prof_us += esp_timer_get_time() - t0;
    s_prof_n++;
#else
    if (s_rc[1].art) {
        render3_rows(&s_rc[0], 0, 2);
        render3_rows(&s_rc[1], 1, 2);
    } else {
        render3_rows(&s_rc[0], 0, 1);
    }
#endif
}
// ---------------------------------------------------------------- the camera director
//
// The ride has a rhythm: a base shot (RIDE or LEAD, zoom 2) and an accent shot (a punch-in on a
// person near the rider, a slow push-in to the rider, a wide reveal of the sky, a close shot)
// one after the other, so the zoom goes in and out about every 3 to 5 s. Events start an accent
// at once (with a short cooldown): a near miss, a bell, a clean pass, a low gull, the lamps, a
// new light phase, a mission. No shot holds one zoom for more than about 5 s.

#define BASE_MIN 4.4f
#define BASE_MAX 5.0f
#define EV_COOL  2.0f  // the near miss
#define ACC_COOL 9.0f  // the other events

static float s_ev_last = -100;    // the ride time of the last near-miss shot
static float s_acc_last = -100;   // the ride time of the last event accent
static float s_ptx, s_pty;        // the place of a SH_PUNCH or SH_REVEAL (view art)
static int s_punch_kind;          // 0 = a person, 1 = a gull, 2 = a lamp, 3 = the mission place
static float s_punch_z = 4 + ZK;  // the zoom of the SH_PUNCH now (the point must fit with the rider)
static float s_ev_z = 4 + ZK;     // the zoom of the SH_EVENT now

// the round frame of CRUISE: the target of the camera (cyt) and the place of the rider (c)
static void rd_cam_target(float zt, float *cyt)
{
#if BOARD_ROUND
    if (s_crnd) {
        // (the round frame: the square view shows fewer rows of the sky than the zoom 1 of the CoreS3: the horizon
        // stays in the view, no more than 0.55 of the half height under the middle)
        float lim = (float)CRU_HORIZON - (float)SCR_H / (2 * zt) * 0.55f;
        *cyt = *cyt < lim ? lim : *cyt;
    }
#else
    (void)zt;
    (void)cyt;
#endif
}
static void rd_cam_rider(cam_t *c, float dt)
{
#if BOARD_ROUND
    if (s_crnd && s_state == ST_RIDE && s_view == V_SIDE && s_shot != SH_SKY) {
        // (the round frame: the rider stays in the circle at the row of the feet, which is low in the circle)
        float sy = SCR_H * 0.5f + (s_ry - c->cy) * c->z, rx = SCR_W * 0.5f + (RIDER_X - c->cx) * c->z;
        float m = (float)rd_half((int)sy - 24, (int)sy) - 20;
        m = m < 0 ? 0 : m;
        float k = fminf(1, 10 * dt);  // (a soft pull, as the pull of a zoom-in in the director)
        if (rx < SCR_W * 0.5f - m) {
            c->cx -= (SCR_W * 0.5f - m - rx) / c->z * k;
        } else if (rx > SCR_W * 0.5f + m) {
            c->cx += (rx - SCR_W * 0.5f - m) / c->z * k;
        }
    }
#else
    (void)c;
    (void)dt;
#endif
}
static float shot_zoom(int sh)
{
    switch (sh) {
    case SH_WIDE:
    case SH_CALM:
    case SH_SKY:
        return ZW1 + ZK;
    case SH_CLOSE:
    case SH_PUSH:
        return 3 + ZK;
    case SH_PUNCH:
        return s_punch_z;
    case SH_EVENT:
        return s_ev_z;
    case SH_CROWD:
        return s_crowd_z;
    case SH_HEAD:
        return 6 + ZK;
    case SH_REVEAL:
        return (s_punch_kind == 3 && fabsf(s_ptx - RIDER_X) < (float)CRU_VIEW_W * 0.42f ? 2 : ZW1) + ZK;
    default:
        return 2 + ZK;
    }
}

static int s_shot_hist[SH_N];  // the shots started (the test reads it)

static void shot(int sh, float len)
{
    if (sh != s_shot) {
        s_shots_n++;
    }
    s_shot_hist[sh]++;
    s_shot = sh;
    s_shot_t = 0;
    s_shot_len = len;
    float z = shot_zoom(sh);
    if (z != s_zoom_target) {
        s_zoom_moves++;
    }
    s_zoom_target = z;
}

static void punch3(void);

// The rule of the zoom-ins: the camera zooms in ON THE RIDER. The rider stays fully in the frame
// and near the middle (at most 0.38 of the half width from the centre); a point of interest (a
// person, a gull, a lamp) shows only if it fits in that frame. frame_rider() gives the centre for
// the zoom z, and false if the point at (X, Y) does not fit.
#define RIDER_HW 13  // the half width of the rider box (art px)
#define RIDER_H  25  // the height of the rider box over the feet

static bool frame_rider(float z, float X, float Y, float *cx, float *cy)
{
    float hw = (float)SCR_W / (2 * z), hh = (float)SCR_H / (2 * z);
    float band = hw * 0.38f;
    *cx = RIDER_X + clampf((X - RIDER_X) * 0.5f, -band, band);
    float y0 = s_ry - hh + 3, y1 = s_ry - RIDER_H + hh - 3;  // the rider box stays in the frame
    float mid = s_ry - RIDER_H * 0.5f;
    *cy = y0 <= y1 ? clampf((Y + mid) * 0.5f, y0, y1) : mid;
    return fabsf(X - *cx) <= hw * 0.85f && fabsf(Y - *cy) <= hh * 0.85f;
}

// the highest zoom (from z_max down to 2) that shows the point with the rider; 0 = none
static float fit_zoom(float z_max, float X, float Y)
{
    float cx, cy;
    for (float z = z_max; z >= 2 + ZK; z -= 1) {
        if (frame_rider(z, X, Y, &cx, &cy)) {
            return z;
        }
    }
    return 0;
}

static void near_event(const person_t *p)
{
    punch3();
    // a punch-in at most each 2 s (the near miss still counts)
    if (s_ride - s_ev_last < EV_COOL || s_shot == SH_REVEAL || s_shot == SH_HEAD) {
        return;
    }
    // not during another accent (the camera is already close): the rhythm stays calm
    if (s_shot == SH_PUNCH || s_shot == SH_PUSH || s_shot == SH_CLOSE || s_shot == SH_EVENT) {
        return;
    }
    float X = p->x - s_scroll, Y = p->y - 9;
    float z = fit_zoom(4 + ZK, X, Y);
    if (z < 3 + ZK) {
        z = 3 + ZK;  // a near miss is close to the rider: frame the rider anyway
    }
    s_ev_last = s_ride;
    s_ev_z = z;
    frame_rider(z, X, Y, &s_ev_x, &s_ev_y);
    shot(SH_EVENT, 0.9f);
    s_slow_t = 0.55f;
}

static bool obstacle_ahead(float dist)
{
    float rx = rider_wx();
    for (int i = 0; i < N_PEOPLE; i++) {
        const person_t *p = &s_p[i];
        if (!p->on) {
            continue;
        }
        float rel = p->x - rx;
        if (rel > 0 && rel < dist && fabsf(p->y - s_ry) < 4) {
            return true;
        }
    }
    return false;
}

// a punch-in on person i (it must be near: the rider stays in the frame)
static bool punch_person(int i, float len)
{
    const person_t *p = &s_p[i];
    float X = p->x - s_scroll;
    float z = fit_zoom(BOARD_BAR_SCREEN ? 4 : 3 + ZK, X, p->y - 9);
    if (z < 3 + ZK) {
        return false;  // too far from the rider for a zoom-in
    }
    s_punch_z = z;
    s_punch_i = i;
    s_punch_kind = 0;
    s_ptx = X;
    s_pty = p->y - 9;
    shot(SH_PUNCH, len);
    return true;
}

// an accent from an event (a bell, a pass, a gull, a lamp): only on a base shot, and not too often
static bool accent_ok(void)
{
    return s_state == ST_RIDE && s_tr == 0 && !s_drone && s_of != OF_READY &&
           (s_shot == SH_RIDE || s_shot == SH_LEAD || s_shot == SH_CLOSE) && s_ride - s_acc_last > ACC_COOL &&
           s_ride - s_ev_last > EV_COOL;
}

static void event_person(const person_t *p, float len)
{
    if (s_view != V_SIDE) {
        punch3();
    }
    if (!accent_ok()) {
        return;
    }
    if (punch_person((int)(p - s_p), len)) {
        s_acc_last = s_ride;
    }
}

static void event_point(int kind, float x, float y, float len)
{
    if (!accent_ok()) {
        return;
    }
    float z = fit_zoom(3 + ZK, x, y);
    if (z < 2 + ZK) {
        return;  // it does not fit with the rider: no zoom
    }
    s_punch_z = z;
    s_acc_last = s_ride;
    s_punch_i = -1;
    s_punch_kind = kind;
    s_ptx = x;
    s_pty = y;
    shot(SH_PUNCH, len);
}

// the next accent after a base shot
static void next_accent(void)
{
    float rx = rider_wx();
    // 1. a punch-in on a person near the rider that the camera did not show yet
    if (frand(0, 1) < 0.55f) {
        int best = -1;
        float bd = 1e9f;
        for (int i = 0; i < N_PEOPLE; i++) {
            const person_t *p = &s_p[i];
            if (!p->on || p->punched || p->kind == K_SCOOTER) {
                continue;
            }
            float rel = p->x - rx;
            if (rel < 20 || rel > 110) {
                continue;
            }
            if (fabsf(rel) < bd) {
                bd = fabsf(rel), best = i;
            }
        }
        if (best >= 0 && punch_person(best, frand(2.0f, 2.8f))) {
            s_p[best].punched = true;
            return;
        }
    }
    // 2. the others: a slow push-in to the rider, a wide reveal of the sky, a close shot
    for (int tries = 0; tries < 6; tries++) {
        float r = frand(0, 10);
        int sh = r < 3.5f ? SH_PUSH : r < 6.5f ? SH_SKY : r < 8.5f ? SH_CLOSE : SH_WIDE;
        if ((sh == SH_PUSH || sh == SH_CLOSE) && obstacle_ahead(90)) {
            continue;
        }
        if (sh == s_shot) {
            continue;
        }
        float len = sh == SH_PUSH    ? frand(3.5f, 4.6f)
                    : sh == SH_SKY   ? frand(3.5f, 4.5f)
                    : sh == SH_CLOSE ? frand(2.8f, 3.8f)
                                     : frand(3.5f, 4.5f);
        shot(sh, len);
        return;
    }
    shot(SH_LEAD, frand(BASE_MIN, BASE_MAX));
}

static void next_shot(void)
{
    bool base = s_shot == SH_RIDE || s_shot == SH_LEAD;
    if (base) {
        next_accent();
    } else {
        shot(frand(0, 1) < 0.65f ? SH_RIDE : SH_LEAD, frand(BASE_MIN, BASE_MAX));
    }
}

// Two or more people in the way (ahead, near the row of the rider): a short zoom-in on the rider
// (side view), with the people as much in the frame as the rider rule lets; then back out.
static void crowd_check(void)
{
    float rx = rider_wx();
    int a = -1, b = -1;
    float da = 1e9f, db = 1e9f;
    for (int i = 0; i < N_PEOPLE; i++) {
        const person_t *p = &s_p[i];
        if (!p->on || p->kind == K_SCOOTER) {
            continue;
        }
        float rel = p->x - rx;
        if (rel < 10 || rel > 130 || fabsf(p->y - s_ry) > 4) {
            continue;
        }
        if (rel < da) {
            db = da, b = a, da = rel, a = i;
        } else if (rel < db) {
            db = rel, b = i;
        }
    }
    if (b < 0) {
        return;
    }
    int zmax = BOARD_BAR_SCREEN ? 4 : 3 + ZK, pick = b;
    float z = fit_zoom((float)zmax, s_p[b].x - s_scroll, s_p[b].y - 9);
    if (z < 3 + ZK) {
        pick = a;
        z = fit_zoom((float)zmax, s_p[a].x - s_scroll, s_p[a].y - 9);
        if (z < 3 + ZK) {
            z = 3 + ZK;
        }
    }
    s_crowd_z = z;
    s_crowd_i = pick;
    s_crowd_last = s_ride;
    s_crowd_n++;
    shot(SH_CROWD, 1.9f);
}

static void director(float dt)
{
    s_shot_t += dt;
    if (s_state == ST_RIDE && s_tr == 0) {
        // the calm moments: the sun on the sea, the lights, the first stars (a wide reveal)
        static const float CALM[4] = {0.9f, 1.8f, 2.8f, 3.7f};
        for (int i = 0; i < 4; i++) {
            if (s_calm_mark < CALM[i] && s_t >= CALM[i]) {
                s_calm_mark = CALM[i];
                if (s_shot != SH_EVENT && s_shot != SH_REVEAL && s_of != OF_READY) {
                    shot(i == 2 ? SH_SKY : SH_CALM, 4.5f);
                }
            }
        }
        if (s_view == V_SIDE && !s_drone && s_of == OF_NONE && s_ride - s_crowd_last > 6.0f &&
            s_ride - s_ev_last > EV_COOL &&
            (s_shot == SH_RIDE || s_shot == SH_LEAD || s_shot == SH_WIDE || s_shot == SH_PUSH || s_shot == SH_CLOSE)) {
            crowd_check();
        }
        if (s_shot_t > s_shot_len && s_shot != SH_HEAD) {
            if (s_shot == SH_EVENT || s_shot == SH_CROWD || s_drone) {
                shot(SH_RIDE, frand(BASE_MIN, BASE_MAX));
                s_drone = false;
            } else {
                next_shot();
            }
        }
        // safety: a close shot hides the people ahead; cut to the lead shot
        if ((s_shot == SH_CLOSE || s_shot == SH_PUSH) && obstacle_ahead(80)) {
            shot(SH_LEAD, frand(BASE_MIN, BASE_MAX));
        }
        // a punch-in follows its person; it ends when the person goes
        if (s_shot == SH_PUNCH && s_punch_kind == 0) {
            const person_t *p = s_punch_i >= 0 ? &s_p[s_punch_i] : NULL;
            float fx, fy;
            if (!p || !p->on || !frame_rider(s_punch_z, p->x - s_scroll, p->y - 9, &fx, &fy)) {
                shot(SH_RIDE, frand(BASE_MIN, BASE_MAX));
            } else {
                s_ptx = p->x - s_scroll;
                s_pty = p->y - 9;
            }
        }
    }
    float zt = s_zoom_target, cxt, cyt, w;
    float ride_cy = (float)CRU_VIEW_TOP + (float)CRU_VIEW_H * 0.5f;
    switch (s_shot) {
    case SH_WIDE:
    case SH_CALM:
        cxt = (float)CRU_VIEW_W * 0.5f;
        cyt = ride_cy;
        w = s_shot == SH_CALM ? 1.4f : 2.2f;
        break;
    case SH_SKY:
        // the wide view to the sun side
        cxt = SUN_VIEW_X;
        cyt = (float)CRU_SKY_TOP;
        w = 1.8f;
        break;
    case SH_LEAD:
        cxt = (float)CRU_VIEW_W * 0.62f;
        cyt = ride_cy;
        w = 2.5f;
        break;
    case SH_CLOSE:
        cxt = RIDER_X + 14;
        cyt = s_ry - 11;
        w = 3.0f;
        break;
    case SH_PUSH:
        // a slow push-in to the rider
        cxt = RIDER_X + 10;
        cyt = s_ry - 10;
        w = 1.6f;
        break;
    case SH_PUNCH:
        // a quick punch-in on the rider, with the person (or the gull, the lamp) in the frame
        frame_rider(s_punch_z, s_ptx, s_pty, &cxt, &cyt);
        w = 5.0f;
        break;
    case SH_REVEAL:
        // the mission place: at zoom 2 framed with the rider; at zoom 1 a wide reveal
        if (zt >= 2 + ZK) {
            frame_rider(zt, s_ptx, s_pty, &cxt, &cyt);
        } else {
            cxt = s_punch_kind == 3 ? (s_ptx + RIDER_X) * 0.5f : s_ptx;
            cyt = s_punch_kind == 3 ? (s_pty + s_ry) * 0.5f - 6 : s_pty;
        }
        w = 3.0f;
        break;
    case SH_EVENT:
        cxt = s_ev_x;
        cyt = s_ev_y;
        w = 5.2f;
        break;
    case SH_CROWD: {
        // it follows the person (while the person is on the screen), with the rider in the frame
        const person_t *p = s_crowd_i >= 0 && s_p[s_crowd_i].on ? &s_p[s_crowd_i] : NULL;
        frame_rider(zt, p ? p->x - s_scroll : RIDER_X + 30, p ? p->y - 9 : s_ry - 10, &cxt, &cyt);
        w = 4.6f;
        break;
    }
    case SH_HEAD:
        cxt = RIDER_X + 3;
        cyt = s_ry - 19;
        w = 5.5f;
        break;
    default:
        cxt = (float)CRU_VIEW_W * 0.5f;
        cyt = ride_cy;
        w = 3.0f;
        break;
    }
    rd_cam_target(zt, &cyt);
    // the soft targets (a time constant of 0.06 .. 0.15 s), then damped springs in small steps (a soft start)
    cam_t *c = &s_cam;
    float h = dt;
    int steps = 1;
    while (h > 0.01f) {
        h *= 0.5f, steps *= 2;
    }
    float tau = s_shot == SH_EVENT ? 0.13f : s_shot == SH_PUSH ? 0.4f : 0.15f;
    float ks = 1 - expf(-h / tau);
    for (int i = 0; i < steps; i++) {
        s_tz += (zt - s_tz) * ks;
        s_tcx += (cxt - s_tcx) * ks;
        s_tcy += (cyt - s_tcy) * ks;
        float lx0, lx1, ly0, ly1;
        cam_limits(fminf(s_tz, zt), &lx0, &lx1, &ly0, &ly1);
        s_tcx = clampf(s_tcx, lx0, lx1);
        s_tcy = clampf(s_tcy, ly0, ly1);
        float az = w * w * (s_tz - c->z) - 2 * w * c->vz;
        c->vz += az * h;
        c->z += c->vz * h;
        float ax = w * w * (s_tcx - c->cx) - 2 * w * c->vx;
        c->vx += ax * h;
        c->cx += c->vx * h;
        float ay = w * w * (s_tcy - c->cy) - 2 * w * c->vy;
        c->vy += ay * h;
        c->cy += c->vy * h;
    }
    c->z = clampf(c->z, ZW1, 6 + ZK);
    // pixel-perfect at rest: a whole zoom
    if (fabsf(c->z - zt) < 0.004f && fabsf(c->vz) < 0.02f && fabsf(s_tz - zt) < 0.004f) {
        c->z = s_tz = zt, c->vz = 0;
    }
    // a zoom-in keeps the whole rider in the frame, also in a fast steer (the springs lag a little)
    if (zt >= 2 + ZK && s_shot != SH_HEAD && s_state == ST_RIDE && fabsf(c->z - zt) < 0.3f) {
        float hw = (float)SCR_W / (2 * c->z), hh = (float)SCR_H / (2 * c->z);
        float k = fminf(1, 10 * dt);  // a soft pull (no jump)
        float lo = s_ry - hh + 1, hi = s_ry - RIDER_H + hh - 1;
        if (lo <= hi) {
            c->cy += (clampf(c->cy, lo, hi) - c->cy) * k;
        }
        float xl = RIDER_X + RIDER_HW - hw + 1, xh = RIDER_X - RIDER_HW + hw - 1;
        if (xl <= xh) {
            c->cx += (clampf(c->cx, xl, xh) - c->cx) * k;
        }
    }
    rd_cam_rider(c, dt);
    float x0, x1, y0, y1;
    cam_limits(c->z, &x0, &x1, &y0, &y1);
    if (c->cx < x0 - 0.01f || c->cx > x1 + 0.01f || c->cy < y0 - 0.01f || c->cy > y1 + 0.01f) {
        s_cam_clamps++;
    }
    if (c->cx < x0) {
        c->cx = x0, c->vx = fmaxf(c->vx, 0);
    }
    if (c->cx > x1) {
        c->cx = x1, c->vx = fminf(c->vx, 0);
    }
    if (c->cy < y0) {
        c->cy = y0, c->vy = fmaxf(c->vy, 0);
    }
    if (c->cy > y1) {
        c->cy = y1, c->vy = fminf(c->vy, 0);
    }
}

static void cam_set(float z, float cx, float cy)
{
    s_cam = (cam_t){z, cx, cy, 0, 0, 0};
    float x0, x1, y0, y1;
    cam_limits(z, &x0, &x1, &y0, &y1);
    s_cam.cx = clampf(cx, x0, x1);
    s_cam.cy = clampf(cy, y0, y1);
    s_tz = z;
    s_tcx = s_cam.cx;
    s_tcy = s_cam.cy;
    s_zoom_target = z;
}

// ---------------------------------------------------------------- the ride

static void reset_offers(void);
static void views_reset(void);
static void banner(const char *b);
static char s_banner_buf[48];

// The far strip: the sun must set at the right place of each beach (into open sea at Tel Aviv,
// Santa Monica and Nice; behind Dois Irmaos at Rio and behind Montjuic at Barcelona). The strip
// moves at 0.08 of the ride; its offset goes slowly (2 far px/s at most) to the value that puts
// the sun anchor of the beach under the sun at the scroll of now.
static float anchor_t(void)
{
    // the land at the anchor hides the sun when its top goes under the land (sun_alt + 4.5)
    return B->set_alt > 0 ? clampf((28.5f - (float)B->set_alt) / 24.0f, 0.2f, 1.6f) : SET_T;
}

static float far_need(float scroll)
{
    float o = (float)B->sun_anchor - SUN_VIEW_X - scroll * 0.08f;
    o = fmodf(o, (float)CRU_FAR_W);
    return o < 0 ? o + (float)CRU_FAR_W : o;
}

static void update_far(float dt)
{
    float ta = anchor_t();
    if (s_t < 0.05f || s_t > ta + 0.5f) {
        return;
    }
    float d = far_need(s_scroll) - s_far_off;
    d = fmodf(d + (float)CRU_FAR_W * 1.5f, (float)CRU_FAR_W) - (float)CRU_FAR_W * 0.5f;
    s_far_off += clampf(d, -5.0f * dt, 5.0f * dt);
}

static void reset_ride(void)
{
    memset(s_p, 0, sizeof(s_p));
    memset(s_part, 0, sizeof(s_part));
    s_ride = 0;
    s_t = 0;
    s_scroll = 0;
    s_v = s_vt = V_CRUISE;
    s_ry = (float)CRU_FEET_BIKE;
    s_pedal = s_wobble = s_bell_t = s_stop_t = 0;
    s_chill = 60;
    s_chill_sum = s_chill_n = 0;
    s_near_n = s_hit_n = s_pass_n = s_bell_n = 0;
    s_next_spawn = (float)CRU_VIEW_W * 0.6f;
    s_next_scooter = frand(20, 30) * (s_diff == DIFF_EASY ? 1.5f : 1.0f);
    s_mercy = 0;
    s_m_best = 0;
    s_f_best = -1;
    s_photo_ok = false;
    s_calm_mark = 0;
    s_phase_shown = -1;
    s_banner_t = 0;
    s_msg_t = 0;
    s_mission = MI_NONE;
    s_tr = 0;
    s_ts = 1;
    s_slow_t = 0;
    s_shots_n = 0;
    s_zoom_moves = 0;
    s_end_t = 0;
    s_ev_last = -100;
    s_acc_last = -100;
    s_punch_i = -1;
    memset(s_tok, 0, sizeof(s_tok));
    memset(s_tok_used, 0, sizeof(s_tok_used));
    memset(s_tok_got, 0, sizeof(s_tok_got));
    s_next_tok = frand(14, 20);
    s_ff = s_rain = s_rain_t = s_disco = s_disco_t = 0;
    s_boat.st = 0;
    s_fl_t = -1;
    s_jug_a = s_jug_b = -1;
    s_crowd_last = -100;
    s_crowd_i = -1;
    s_crowd_n = 0;
    s_demo = s_failed = false;
    s_demo_t = 0;
    s_demo_k = 0;
    s_demo_bumps = 0;
    s_pt = PT_BIKE;
    s_pl_anim = s_dog_dy = s_dog_ty = 0;
    s_next_biker = 0;
    // the far strip: the sun anchor at the predicted scroll of the sunset
    s_far_off = far_need(V_CRUISE * RIDE_S * anchor_t() / 4.0f);
    views_reset();
    reset_offers();
    // the first people on the promenade
    while (s_next_spawn < (float)CRU_VIEW_W + 200) {
        spawn_ahead();
    }
    for (int i = 0; i < N_GULLS; i++) {
        s_gull[i] = (gull_t){frand(-100, (float)CRU_VIEW_W + 100),
                             frand(26, 50),
                             frand(5, 11) * (frand(0, 1) < 0.5f ? 1 : -1),
                             frand(0, 4),
                             false,
                             false};
    }
}

static bool load_art(void);

static void start_ride(void)
{
    if (!load_art()) {
        return;
    }
    diff_load();  // (a change in the panel during the last ride)
    music_reset();
    tune_play(TUNE_CRUISE);
    s_mus_wait = MUSIC_WAIT_S;
    reset_ride();
    s_state = ST_RIDE;
    if (s_imu) {
        imu_set_level();
    }
    cam_set(ZW1 + ZK, (float)CRU_VIEW_W * 0.5f, 0);
    shot(SH_WIDE, 3.5f);  // the drone shot at the start
    s_drone = true;
    cruise_music_phase(0);
    snprintf(s_banner_buf, sizeof(s_banner_buf), "%s - %s", B->name, B->place);
    banner(s_banner_buf);
    s_phase_shown = 0;
}

static void banner(const char *b)
{
    s_banner = b;
    s_banner_t = 3.2f;
}

static void phase_banners(void)
{
    static const float AT[5] = {0.0f, 0.9f, 1.8f, 2.8f, 3.7f};
    static const char *const NM[5] = {"GOLDEN HOUR", "SUNSET", "CIVIL TWILIGHT", "NAUTICAL TWILIGHT", "NIGHT"};
    for (int i = 4; i >= 0; i--) {
        if (s_t >= AT[i]) {
            if (s_phase_shown < i) {
                s_phase_shown = i;
                banner(NM[i]);
                cruise_music_phase((float)i);
            }
            break;
        }
    }
}

static void update_offers(float dt);

// the lamps come on: the camera looks at a lamp on the screen (once a ride)
static void lamp_event(void)
{
    static float s_lk_prev;
    float lk = lamp_k(s_t);
    bool cross = s_lk_prev < 0.5f && lk >= 0.5f;
    s_lk_prev = lk;
    if (!cross) {
        return;
    }
    for (int l = 0; l < B->lamps; l++) {
        float X = fmodf(B->lamp_x[l] - s_scroll, (float)CRU_PROM_W);
        if (X < 0) {
            X += (float)CRU_PROM_W;
        }
        if (X > RIDER_X + 10 && X < (float)CRU_VIEW_W - 10) {
            event_point(2, X, B->lamp_y[l] + 4, 2.2f);
            return;
        }
    }
}

// the ride is saved when the app closes in the middle of a ride (CONTINUE on the title). "cru_sv" =
// SAVE_V + the beach + 1 (an older save does not load)
#define SAVE_V 0x100
static void save_clear(void)
{
    if (s_has_save) {
        store_set("cru_sv", 0);
    }
    s_has_save = false;
}

static void save_ride(void)
{
    int avg = (int)(s_chill_n > 0 ? s_chill_sum / s_chill_n : s_chill);
    uint32_t plays = 0, r0 = 0, r1 = 0, used = 0;
    for (int m = 0; m < MI_N; m++) {
        plays |= (uint32_t)(s_plays[m] & 3) << (2 * m);
        uint32_t r = (uint32_t)(s_results[m] + 1) & 7;
        if (m < 10) {
            r0 |= r << (3 * m);
        } else {
            r1 |= r << (3 * (m - 10));
        }
    }
    for (int k = 0; k < TK_N; k++) {
        used |= (uint32_t)s_tok_used[k] << k;
    }
    used |= (uint32_t)(s_tok_got[TK_TIME] & 3) << 12 | (uint32_t)(s_tok_got[TK_SWAP] & 3) << 14 | (uint32_t)s_pt << 16;
    store_set("cru_sr", (uint32_t)(s_ride * 10));
    store_set("cru_sc", (uint32_t)(s_chill * 10) | (uint32_t)avg << 16);
    store_set("cru_sn",
              (uint32_t)(s_pass_n & 1023) | (uint32_t)(s_near_n & 1023) << 10 | (uint32_t)(s_hit_n & 1023) << 20);
    store_set("cru_sp", plays);
    store_set("cru_sq0", r0);
    store_set("cru_sq1", r1);
    store_set("cru_st", used);
    store_set("cru_sv", SAVE_V + (uint32_t)s_beach + 1);
}

static void view_set(int v, bool by_hand);

// the demo: the rider steers to the token, or to the lane with the most room; rings the bell
static void demo_drive(float dt)
{
    s_demo_t += dt;
    s_vt = PV[s_pt][0] * 1.2f;
    float rx = rider_wx(), target = -1, near = 1e9f;
    for (int i = 0; i < N_TOK; i++) {
        float rel = s_tok[i].x - rx;
        if (s_tok[i].on && rel > -6 && rel < 260 && rel < near) {
            target = s_tok[i].y, near = rel;
        }
    }
    // each row of the path: the room ahead (the people, the dogs, the leashes), the pull of a token
    float best = 1e9f, goal = s_ry, block = 1e9f;
    for (float row = Y_MIN; row <= Y_MAX + 0.01f; row += 1) {
        float pull = near < 70 ? 60 : 6;  // the token pulls hard when it is near
        float c = fabsf(row - s_ry) * 0.8f + (target >= 0 ? fabsf(row - target) * pull : 0);
        for (int i = 0; i < N_PEOPLE; i++) {
            const person_t *p = &s_p[i];
            if (!p->on) {
                continue;
            }
            float pts[3][2] = {{p->x, p->y}, {p->dx, p->dy}, {(p->x + p->dx) * 0.5f, (p->y + p->dy) * 0.5f}};
            int np = p->kind == K_WALKER ? 3 : 1;
            float hw = KIND[p->kind].hw;
            for (int k = 0; k < np; k++) {
                float rel = pts[k][0] - rx, d = fabsf(pts[k][1] - row);
                if (rel < -hw - 4 || rel > 100 || d >= 6) {
                    continue;
                }
                c += (6 - d) * (110 - fmaxf(rel, 0)) * 1.5f;
                if (fabsf(row - s_ry) < 0.6f && d < 3 && rel > 0 && rel < block) {
                    block = rel;
                }
            }
        }
        if (c < best) {
            best = c, goal = row;
        }
    }
    if (!(target >= 0 && near < 70)) {
        target = goal;  // near a token: straight to it
    }
    // a person close ahead on this row: slow down (and the bell)
    if (block < 30) {
        s_vt = PV[s_pt][1] + 4;
    }
    s_ry += clampf(target - s_ry, -18 * dt, 18 * dt);
    // the bell for a person in the way (now and then)
    for (int i = 0; i < N_PEOPLE; i++) {
        const person_t *p = &s_p[i];
        float rel = p->x - rx;
        if (p->on && !p->rung && p->kind < K_SCOOTER && rel > 30 && rel < 70 && fabsf(p->y - s_ry) < 4 &&
            s_bell_t <= 0 && frand(0, 1) < dt * 2) {
            ring_bell();
        }
    }
    // the views: the side view and behind the bike
    static const struct {
        float t;
        int v;
    } DV[] = {{34, V_BACK}, {48, V_SIDE}, {80, V_BACK}, {90, V_SIDE}, {124, V_BACK}, {136, V_SIDE}};
    for (unsigned i = 0; i < sizeof DV / sizeof DV[0]; i++) {
        if (s_demo_t >= DV[i].t && s_demo_t - dt < DV[i].t && s_tr == 0) {
            view_set(DV[i].v, true);
        }
    }
}

static void snd_pickup(void)
{
    music_duck();
    static const float N[4] = {784.0f, 987.8f, 1174.7f, 1568.0f};
    for (int i = 0; i < 4; i++) {
        voice(N[i], N[i], 160, W_SQUARE, 12, 60, 0, i * 60, 2);
    }
    voice(1568, 1568, 420, W_SINE, 14, 0, 0, 240, 2);
}

// the next token: each surprise once in a ride (TIME FLIES twice); DISCO only after the sunset
static int tok_pick(void)
{
    if (s_demo) {
        // the demo: all the surprises in a fixed order
        static const uint8_t DEMO[] = {TK_TIME, TK_SWAP, TK_DANCE,    TK_ELEPHANT, TK_SWAP, TK_JUGGLE, TK_RAIN,
                                       TK_SWAP, TK_BOAT, TK_FLAMINGO, TK_SWAP,     TK_TIME, TK_DISCO};
        if (s_demo_k >= (int)sizeof DEMO) {
            return -1;
        }
        int k = DEMO[s_demo_k];
        if ((k == TK_DISCO && s_rain_t > 0) || (k == TK_BOAT && s_boat.st)) {
            return -1;
        }
        s_demo_k++;
        return k;
    }
    static const uint8_t ORDER[] = {TK_DANCE,  TK_SWAP, TK_TIME,     TK_ELEPHANT, TK_RAIN,  TK_SWAP,
                                    TK_JUGGLE, TK_BOAT, TK_FLAMINGO, TK_SWAP,     TK_DISCO, TK_TIME};
    const int NO = (int)sizeof ORDER;
    int start = irand(3);
    for (int j = 0; j < NO; j++) {
        int i = (start + j) % NO, k = ORDER[i];
        bool used = k == TK_TIME ? s_tok_got[TK_TIME] >= 2 : k == TK_SWAP ? false : s_tok_used[k];
        if (used) {
            continue;
        }
        if (k == TK_DISCO && s_t < 1.4f) {
            continue;
        }
        if (k == TK_RAIN && (s_rain_t > 0 || s_disco_t > 0)) {
            continue;
        }
        if (k == TK_DISCO && s_rain_t > 0) {
            continue;
        }
        if (k == TK_BOAT && s_boat.st) {
            continue;
        }
        if (k == TK_FLAMINGO && (s_fl_t >= 0 || s_t > 3.0f)) {
            continue;
        }
        if (k == TK_SWAP && s_tok_got[TK_SWAP] >= 3) {
            continue;
        }
        for (int t = 0; t < N_TOK; t++) {
            if (s_tok[t].on && s_tok[t].kind == k) {
                used = true;
            }
        }
        if (used) {
            continue;
        }
        return k;
    }
    return -1;
}

// a group of people (or the elephant) ahead, just out of the view
static void spawn_group(int k)
{
    float gx = rider_wx() + (float)CRU_VIEW_W - RIDER_X + 50;
    if (k == TK_DANCE) {
        // (wide gaps: a way through for a normal player)
        static const float DX[5] = {0, 34, 70, 104, 140};
        // (the low levels: the middle dancer goes to the near lane, the bike lane stays free)
        float DY[5] = {CRU_FEET_FAR + 1, CRU_FEET_NEAR - 1, CRU_FEET_BIKE, CRU_FEET_FAR + 2, CRU_FEET_NEAR - 2};
        if (level_now() < 2.5f) {
            DY[2] = (float)CRU_FEET_NEAR - 0.5f;
        }
        for (int i = 0; i < 5; i++) {
            spawn(i % 2 ? K_DANCER_B : K_DANCER_A, gx + DX[i], DY[i], frand(0, 1) < 0.5f ? 1 : -1);
        }
    } else if (k == TK_JUGGLE) {
        person_t *a = spawn(K_JUGGLER, gx, (float)CRU_FEET_FAR + 1, 1);
        person_t *b = spawn(K_JUGGLER, gx + 4, (float)CRU_FEET_NEAR - 1, -1);
        spawn(K_JUGGLER, gx + 90, level_now() < 2.5f ? (float)CRU_FEET_FAR + 1 : (float)CRU_FEET_BIKE - 2, -1);
        s_jug_a = a ? (int)(a - s_p) : -1;
        s_jug_b = b ? (int)(b - s_p) : -1;
    } else if (k == TK_ELEPHANT) {
        // (the low levels: in the side lane away from the rider; it still sprays the rider)
        float ey = level_now() < 2.5f
                           ? (s_ry <= (float)CRU_FEET_BIKE ? (float)CRU_FEET_NEAR - 1 : (float)CRU_FEET_FAR + 1)
                           : clampf(s_ry + frand(-2, 2), Y_MIN, Y_MAX);
        spawn(K_ELEPHANT, gx + 30, ey, -1);
        voice(240, 860, 480, W_SAW, 16, 110, 0, 300, 30);
    }
}

static void tok_effect(const token_t *t)
{
    int k = t->kind;
    s_tok_got[k]++;
    s_tok_used[k] = true;
    snd_pickup();
    banner(TK_NAME[k]);
    add_chill(2);
    for (int i = 0; i < 14; i++) {
        part_add(true, t->x, t->y - 6, frand(-30, 30), frand(-50, -15), frand(0.4f, 0.8f), rgb(255, 220, 90));
    }
    bool cam = s_view == V_SIDE && s_shot != SH_REVEAL && s_shot != SH_HEAD && s_of == OF_NONE;
    switch (k) {
    case TK_TIME:
        s_ff = fmaxf(0, fminf(36.0f, RIDE_S - 20 - s_ride));
        if (cam) {
            shot(SH_SKY, 3.5f);
        }
        break;
    case TK_RAIN:
        s_rain_t = 26;
        voice(160, 50, 1700, W_NOISE, 34, 14, 0, 250, 40);  // the thunder
        for (int i = 0; i < N_PEOPLE; i++) {
            person_t *p = &s_p[i];
            if (p->on && p->kind < K_SCOOTER && frand(0, 1) < 0.5f) {
                emote(p, EM_BANG);
            }
        }
        break;
    case TK_DANCE:
    case TK_JUGGLE:
    case TK_ELEPHANT:
        spawn_group(k);
        break;
    case TK_BOAT:
        s_boat.st = 1;
        s_boat.x = (float)CRU_VIEW_W + 40;
        s_boat.y = (float)CRU_SHORE - 4;
        voice(110, 160, 2500, W_SAW, 10, 40, 0, 0, 400);  // the motor
        break;
    case TK_FLAMINGO:
        s_fl_t = 0;
        for (int i = 0; i < 4; i++) {
            voice(560, 470, 110, W_SQUARE, 7, 110, 0, 300 + i * 170, 3);
        }
        break;
    case TK_DISCO:
        s_disco_t = 22;
        s_beat_t = 0;
        break;
    case TK_SWAP: {
        // the next way to go: a puff of dust, a new speed range
        static const char *const NM[PT_N] = {"BACK ON THE BIKE", "NOW YOU RUN", "NOW: A SCOOTER",
                                             "NOW YOU WALK THE DOG"};
        s_pt = (s_pt + 1) % PT_N;
        banner(NM[s_pt]);
        s_v = clampf(s_v, PV[s_pt][1], PV[s_pt][2]);
        s_dog_dy = s_dog_ty = 3;
        s_next_biker = s_ride + 3;
        for (int i = 0; i < 16; i++) {
            part_add(true, rider_wx() + frand(-8, 8), s_ry - frand(0, 6), frand(-25, 25), frand(-30, -5),
                     frand(0.4f, 0.8f), rgb(240, 225, 200));
        }
        // (the low levels of the ramp: the cyclists go around the dog walker)
        if (s_pt == PT_DOG) {
            message(level_now() < 2.5f ? "TAP: THE DOG BARKS" : "THE BIKES DO NOT GO AROUND YOU. TAP: THE DOG BARKS");
        }
        break;
    }
    }
}

static void update_tokens(float dt, float rdt)
{
    float rx = rider_wx();
    // a new token, just out of the view ahead (not during an offer, not near the end)
    // (one token at a time; none while TIME FLIES races the clock)
    bool any = false;
    for (int i = 0; i < N_TOK; i++) {
        any |= s_tok[i].on;
    }
    if (s_state == ST_RIDE && s_of == OF_NONE && !any && s_ff <= 0 && s_ride > s_next_tok && s_ride < RIDE_S - 30) {
        s_next_tok = s_ride + (s_demo ? frand(9, 12) : frand(22, 30));
        int k = tok_pick();
        for (int i = 0; i < N_TOK && k >= 0; i++) {
            if (s_tok[i].on) {
                continue;
            }
            float tx = rx + (float)CRU_VIEW_W - RIDER_X + 30;
            int lane = irand(3);
            if (s_demo) {
                // the demo: the lane with the most room around the token
                float bc = 1e9f;
                for (int l = 0; l < 3; l++) {
                    float ly = l == 0   ? (float)CRU_FEET_FAR
                               : l == 1 ? (float)CRU_FEET_BIKE
                                        : (float)CRU_FEET_NEAR,
                          c = 0;
                    for (int j = 0; j < N_PEOPLE; j++) {
                        const person_t *p = &s_p[j];
                        if (p->on && fabsf(p->x - tx) < 120 && fabsf(p->y - ly) < 6) {
                            c += 1;
                        }
                    }
                    if (c < bc) {
                        bc = c, lane = l;
                    }
                }
            }
            s_tok[i] = (token_t){true, (uint8_t)k, tx, clampf(lane_y(lane), Y_MIN + 1, Y_MAX - 1)};
            break;
        }
    }
    for (int i = 0; i < N_TOK; i++) {
        token_t *t = &s_tok[i];
        if (!t->on) {
            continue;
        }
        float rel = t->x - rx;
        if (s_state == ST_RIDE && fabsf(rel) < 8 && fabsf(t->y - s_ry) < 4.5f) {
            t->on = false;
            tok_effect(t);
        } else if (rel < -80 || s_state != ST_RIDE) {
            t->on = false;
        }
    }
    // TIME FLIES: the sunset goes fast for a few seconds
    // RAIN: in and out softly; the hiss
    s_rain_t = fmaxf(0, s_rain_t - dt);
    float rt = s_rain_t > 3 ? 1 : s_rain_t / 3;
    s_rain += clampf(rt - s_rain, -dt / 2.5f, dt / 2.0f);
    if (s_rain > 0.05f) {
        s_hiss_t -= rdt;
        if (s_hiss_t <= 0) {
            s_hiss_t = 0.4f;
            voice(5200, 4800, 620, W_NOISE, (uint8_t)(3 + 5 * s_rain), 0, 120, 0, 200);
        }
    }
    // DISCO: the people hop on the beat
    s_disco_t = fmaxf(0, s_disco_t - dt);
    float dtg = s_disco_t > 2 ? 1 : s_disco_t / 2;
    s_disco += clampf(dtg - s_disco, -dt, dt * 2);
    if (s_disco > 0.3f) {
        s_beat_t -= dt;
        if (s_beat_t <= 0) {
            s_beat_t = 0.5f;
            for (int i = 0; i < N_PEOPLE; i++) {
                person_t *p = &s_p[i];
                if (p->on && p->kind != K_SCOOTER && p->kind != K_ELEPHANT && fabsf(p->x - rx) < 300) {
                    p->jump = 0.16f;
                }
            }
        }
    }
    // the speed boat: along the sea, then up onto the sand (where it stays)
    if (s_boat.st == 1) {
        s_boat.x -= 58 * dt;
        if (frand(0, 1) < 0.6f) {
            part_add(false, s_boat.x + 14, s_boat.y - 1, frand(10, 24), frand(-8, -2), 0.5f, rgb(240, 248, 255));
        }
        if (s_boat.x < RIDER_X + 80) {
            s_boat.st = 2;
        }
    } else if (s_boat.st == 2) {
        s_boat.x -= 30 * dt;
        s_boat.y += 7 * dt;
        for (int k = 0; k < 2; k++) {
            part_add(false, s_boat.x - 14, s_boat.y - 2, frand(-26, -8), frand(-22, -8), 0.5f, rgb(240, 248, 255));
        }
        if (s_boat.y >= (float)CRU_SHORE + 7) {
            s_boat.st = 3;
            s_boat.sx = s_boat.x + s_scroll * 0.5f;
            voice(900, 200, 500, W_NOISE, 16, 60, 0, 0, 20);  // the sand
        }
    } else if (s_boat.st == 3) {
        s_boat.x = s_boat.sx - s_scroll * 0.5f;
        if (s_boat.x < -60) {
            s_boat.st = 0;
        }
    }
    // the flamingos
    if (s_fl_t >= 0) {
        s_fl_t += dt;
        if (s_fl_t > 14) {
            s_fl_t = -1;
        }
    }
    // the particles (the water of the elephant, the wake, the sparks of a token)
    for (int i = 0; i < N_PART; i++) {
        part_t *q = &s_part[i];
        if (q->life <= 0) {
            continue;
        }
        q->life -= dt;
        q->vy += 80 * dt;
        q->x += q->vx * dt;
        q->y += q->vy * dt;
    }
}

static void add_px(int x, int y, float r, float g, float b, float a);

// the effects on the screen: the rain (all views); in the side view the juggling balls, the glow
// of the tokens and the particles
static void fx_overlay(void)
{
    bool side = s_view == V_SIDE && s_view_from < 0;
    float z = s_cam.z;
    int sz = z < 2.5f ? 2 : (int)z;  // (the balls and the drops: at least 2 x 2 dots)
    if (side) {
        // the glow of the tokens: soft gold rings
        for (int i = 0; i < N_TOK; i++) {
            const token_t *t = &s_tok[i];
            if (!t->on) {
                continue;
            }
            float cx = scr_x(t->x - s_scroll), cy = scr_y(t->y - 6.5f), r = 9 * z, k = 0.5f + 0.5f * sinf(s_anim_t * 5);
            if (cx < -r || cx > SCR_W + r) {
                continue;
            }
            for (int y = (int)(cy - r); y <= (int)(cy + r); y += 1) {
                for (int x = (int)(cx - r); x <= (int)(cx + r); x += 1) {
                    float d = hypotf((float)x - cx, (float)y - cy) / r;
                    if (d < 0.55f || d > 1) {
                        continue;
                    }
                    if (((x + y) & 1) && z >= 2) {
                        continue;
                    }
                    add_px(x, y, 255, 200, 80, (1 - d) * (0.25f + 0.25f * k));
                }
            }
        }
        // the juggling balls: a cascade over each juggler; the pair throws over the path
        const uint16_t BALL[3] = {rgb(255, 90, 150), rgb(90, 200, 255), rgb(255, 225, 50)};
        for (int i = 0; i < N_PEOPLE; i++) {
            const person_t *p = &s_p[i];
            if (!p->on || p->kind != K_JUGGLER || i == s_jug_b) {
                continue;
            }
            float X = p->x - s_scroll;
            if (X < -40 || X > (float)CRU_VIEW_W + 40) {
                continue;
            }
            for (int b = 0; b < 3; b++) {
                float bx, by;
                if (i == s_jug_a && s_jug_b >= 0 && s_p[s_jug_b].on) {
                    // over the bike path, to the partner and back
                    const person_t *q = &s_p[s_jug_b];
                    float u = fmodf(s_anim_t * 0.55f + (float)b / 3.0f, 1.0f), v = u < 0.5f ? u * 2 : 2 - u * 2;
                    bx = lerpf(X + 2, q->x - s_scroll - 2, v);
                    by = lerpf(p->y - 11, q->y - 11, v) - 16.0f * 4 * v * (1 - v);
                } else {
                    float u = fmodf(s_anim_t * 1.4f + (float)b / 3.0f, 1.0f);
                    bx = X + (u < 0.5f ? lerpf(-2, 2, u * 2) : lerpf(2, -2, u * 2 - 1));
                    by = p->y - 11 - 40.0f * u * (1 - u);
                }
                int sx = (int)scr_x(bx), sy = (int)scr_y(by);
                gfx_fill_rect(sx, sy, sz, sz, BALL[b]);
            }
        }
        // the particles
        for (int i = 0; i < N_PART; i++) {
            const part_t *q = &s_part[i];
            if (q->life <= 0) {
                continue;
            }
            float X = q->world ? q->x - s_scroll : q->x;
            int sx = (int)scr_x(X), sy = (int)scr_y(q->y);
            if (sx < -4 || sx > SCR_W || sy < -4 || sy > SCR_H) {
                continue;
            }
            gfx_fill_rect(sx, sy, sz, sz, q->c);
        }
    }
    // the rain: slanted streaks over the whole picture
    if (s_rain > 0.02f) {
        int n = (int)(s_rain * (BOARD_BAR_SCREEN ? 120 : 90));
        float t = s_anim_t;
        for (int i = 0; i < n; i++) {
            float hx = hashf((uint32_t)i * 7919u + 1), hy = hashf((uint32_t)i * 104729u + 7),
                  sp = 0.8f + 0.4f * hashf((uint32_t)i * 31u);
            float y = fmodf(hy * (SCR_H + 20) + t * 330 * sp, (float)(SCR_H + 20)) - 10;
            float x = fmodf(hx * (SCR_W + 40) - t * 70 * sp - y * 0.22f, (float)(SCR_W + 40));
            if (x < 0) {
                x += (float)(SCR_W + 40);
            }
            x -= 20;
            for (int k = 0; k < 6; k++) {
                add_px((int)(x - (float)k * 0.3f), (int)y + k, 150, 170, 200, 0.10f + 0.05f * (float)k);
            }
        }
    }
}

static void update_ride(float dt, float rdt)
{
    // TIME FLIES: the sunset goes ahead fast for a few seconds
    if (s_ff > 0) {
        float a = fminf(s_ff, 14.0f * dt);
        s_ff -= a;
        s_ride += a;
    }
    // the time of the sunset (it waits during a mission)
    s_ride += dt;
    s_t = clampf(4.0f * s_ride / RIDE_S, 0, 4);
    phase_banners();
    update_far(dt);
    // the speed
    if (s_demo && s_state == ST_RIDE) {
        demo_drive(dt);
    } else if (s_imu && s_state == ST_RIDE) {
        float tx, ty;
        imu_tilt_logical(&tx, &ty);
        // the top away (ty < 0) = faster
        // a small tilt is enough: no change in 1.5 degrees, the full speed at about 7 degrees
        float a = -ty, k = 0;
        if (fabsf(a) > 0.025f) {
            k = clampf((fabsf(a) - 0.025f) / (0.12f - 0.025f), 0, 1) * (a > 0 ? 1.0f : -1.0f);
        }
        s_vt = k >= 0 ? lerpf(PV[s_pt][0], PV[s_pt][2], k) : lerpf(PV[s_pt][0], PV[s_pt][1], -k);
        // the steering: the speed across is the turn of the board (a dead zone for the noise)
        float st = fabsf(tx) < 0.03f ? 0 : (tx - (tx > 0 ? 0.03f : -0.03f));
        s_ry += clampf(st * 75.0f, -15, 15) * dt;
    } else if (s_state == ST_RIDE) {
        s_vt = s_hold_side < 0 ? PV[s_pt][1] : s_hold_side > 0 ? PV[s_pt][2] : PV[s_pt][0];
    }
    // near a mission place the rider slows down a little
    if (s_of == OF_READY && s_vt > 24) {
        s_vt = 24;
    }
    if (s_state == ST_END) {
        s_vt = 0;
    }
    s_ry = clampf(s_ry, Y_MIN, Y_MAX);
    float vt = s_brake ? 0 : s_vt;
    float acc = vt > s_v ? 40.0f : (s_brake ? 70.0f : 36.0f);
    s_v += clampf(vt - s_v, -acc * dt, acc * dt);
    if (s_brake && s_v > 30) {
        add_chill(-3.0f * dt);
    }
    s_scroll += s_v * dt;
    s_pedal += s_v * dt / 4.0f;
    s_pl_anim += s_v * dt / (s_pt == PT_RUN ? 3.5f : 1.6f);
    if (s_pt == PT_DOG) {
        // the dog goes a little to the left and to the right of the player's row
        if (frand(0, 1) < dt * 0.6f) {
            s_dog_ty = frand(-4, 4);
        }
        float lo = Y_MIN - s_ry, hi = Y_MAX - s_ry;
        s_dog_dy += clampf(clampf(s_dog_ty, lo, hi) - s_dog_dy, -5 * dt, 5 * dt);
    }
    if (s_v < 3 && s_state == ST_RIDE) {
        s_stop_t += dt;
        if (s_stop_t > 3) {
            add_chill(-1.0f * dt);
        }
    } else {
        s_stop_t = 0;
    }
    // a smooth ride makes the chill grow
    if (s_wobble <= 0 && s_v > 20 && !s_brake) {
        add_chill(0.3f * dt);
    }
    if (s_wobble > 0) {
        s_wobble -= dt;
    }
    if (s_bell_t > 0) {
        s_bell_t -= dt;
    }
    s_chill_sum += s_chill * dt;
    s_chill_n += dt;
    // CHILL 0: the ride fails (TRY AGAIN starts the beach again)
    if (s_state == ST_RIDE && !s_demo && s_tr == 0 && s_chill < 0.5f) {
        s_state = ST_END;
        s_failed = true;
        s_end_t = 0;
        s_of = OF_NONE;
        shot(SH_WIDE, 1e9f);
        if (s_mus_on) {
            midi_bg_hold(true);
        }
        s_mus_target = MUSIC_END_VOL;
        voice(392, 330, 260, W_SQUARE, 14, 80, 0, 0, 4);
        voice(330, 262, 260, W_SQUARE, 14, 80, 0, 260, 4);
        voice(262, 196, 600, W_SQUARE, 14, 80, 0, 520, 4);
        save_clear();
    }
    // the chain clicks softly
    static float s_tick;
    s_tick += s_v * dt;
    if (s_pt == PT_BIKE && s_tick > 36) {
        s_tick = 0;
        voice(3000, 2000, 5, W_NOISE, 3, 0, 160, 0, 0);
    } else if ((s_pt == PT_RUN || s_pt == PT_DOG) && s_tick > (s_pt == PT_RUN ? 10.5f : 8.0f)) {
        s_tick = 0;
        voice(900, 300, 12, W_NOISE, s_pt == PT_RUN ? 5 : 3, 40, 0, 0, 0);  // a step
    } else if (s_pt == PT_SCOOT && s_tick > 70) {
        s_tick = 0;
        voice(1800, 1200, 8, W_NOISE, 3, 0, 120, 0, 0);  // the seam of a tile under the wheels
    }
    update_people(dt);
    update_tokens(dt, rdt);
    if (s_state == ST_RIDE && !s_demo) {
        update_offers(dt);
    }
    // the gulls; sometimes one flies low over the beach, near the rider (the camera looks)
    bool low = false;
    for (int i = 0; i < N_GULLS; i++) {
        low |= s_gull[i].low;
    }
    for (int i = 0; i < N_GULLS; i++) {
        gull_t *g = &s_gull[i];
        g->x += g->vx * dt;
        g->ph += dt * (g->glide ? 0 : 7);
        if (frand(0, 1) < dt * 0.3f) {
            g->glide = !g->glide;
        }
        if (g->low) {
            g->y += (g->y < 64 ? 9.0f : 0) * dt;
        }
        if (g->x < -(float)CRU_WIDE_OFF - 20 || g->x > (float)(CRU_VIEW_W + CRU_WIDE_OFF) + 20) {
            g->vx = frand(5, 11) * (frand(0, 1) < 0.5f ? 1 : -1);
            g->x = g->vx > 0 ? -(float)CRU_WIDE_OFF - 10 : (float)(CRU_VIEW_W + CRU_WIDE_OFF) + 10;
            g->y = frand(24, 52);
            g->low = false;
            if (s_t < 3.2f && frand(0, 1) < 0.5f) {
                snd_gull();
            }
        } else if (!low && s_t < 3.0f && s_state == ST_RIDE && frand(0, 1) < dt / 30.0f) {
            // a low pass: from ahead, toward the rider
            low = true;
            g->low = true;
            g->x = RIDER_X + frand(90, 140);
            g->vx = -frand(14, 20);
            g->y = 52;
            g->glide = true;
            snd_gull();
            event_point(1, g->x - 20, 60, 1.8f);
        }
    }
    lamp_event();
    static float s_wave_t;
    s_wave_t -= rdt;
    if (s_wave_t <= 0) {
        s_wave_t = frand(5, 8);
        snd_wave();
    }
    if (s_banner_t > 0) {
        s_banner_t -= rdt;
    }
    if (s_msg_t > 0) {
        s_msg_t -= rdt;
    }
    // the end of the sunset: the ride ends at the port of the beach
    if (s_state == ST_RIDE && s_ride >= RIDE_S && s_of == OF_NONE) {
        s_state = ST_END;
        if (!s_demo) {
            save_clear();
        }
        s_end_t = 0;
        shot(SH_WIDE, 1e9f);
        // the night piece goes on (it loops) at a low level under the card
        if (s_mus_on) {
            midi_bg_hold(true);
        }
        s_mus_target = MUSIC_END_VOL;
        int avg = (int)(s_chill_n > 0 ? s_chill_sum / s_chill_n : s_chill);
        if (avg > s_best_chill) {
            s_best_chill = avg;
            char key[12];
            snprintf(key, sizeof(key), "cru_c%d", s_beach);
            store_set(key, (uint32_t)avg);
        }
        snd_chime(5);
    }
}

// ---------------------------------------------------------------- the views: the changes
//
// A change between the side view and the 3D view dissolves in VIEW_TR_S (both views are drawn,
// the new one through the Bayer mask), while each camera moves: into 3D the camera comes down
// from high and far behind; back to the side view it starts close on the rider and goes out.
//
// By hand: a two-finger tap (both fingers down and up again within 0.9 s) changes the view:
// side <-> behind the bike. While two fingers touch, the bell and the brake do not work, and the
// taps of the next 0.3 s are not a bell.
// By itself: three stretches of a ride behind the bike (the golden hour, the lights come on, the
// night), each about 25 s, then back to the side view. After a change by hand there is no stretch
// for 30 s, and a stretch never starts on a waiting offer.

#define VIEW_TR_S 0.7f
#define N_AUTO    3

static const struct {
    float t, len;
    int view;
} AUTO3[N_AUTO] = {
        {0.30f, 24, V_BACK},
        {1.95f, 26, V_BACK},
        {3.58f, 24, V_BACK},
};

static bool s_two_lock;  // two fingers touch now
static float s_two_t, s_two_quiet;

static void view_set(int v, bool by_hand)
{
    if (v == s_view || v < 0 || v >= V_N) {
        return;
    }
    int from = s_view;
    s_view = v;
    s_view_t = 0;
    s_snap_ok = false;  // a new dissolve keeps a new picture of the old view
    s_view_icon_t = 1.3f;
    s_view_changes++;
    if (by_hand) {
        s_manual_t = s_ride;
        s_auto_on = false;
    }
    if (from == V_SIDE) {
        // into a 3D view: the camera starts high and far behind the rider, then comes down
        cam3_set(v);
        s_c3.h = CAM3[V_BACK].h * 2.0f;
        s_c3.d = CAM3[V_BACK].d * 1.6f;
        shot3(S3_CHASE, frand(4.5f, 6.0f));
        s_view_from = V_SIDE;
    } else if (v == V_SIDE) {
        // back to the side view: close on the rider, then out to the ride shot
        cam_set(3 + ZK, RIDER_X + 14, s_ry - 11);
        shot(SH_RIDE, frand(3.5f, 4.5f));
        s_view_from = from;
    }
}

static void two_finger_poll(float rdt)
{
    int16_t px[INPUT_MAX_POINTS], py[INPUT_MAX_POINTS];
    int n = input_points(px, py, INPUT_MAX_POINTS);
    if (s_two_quiet > 0) {
        s_two_quiet -= rdt;
    }
    if (n >= 2) {
        if (!s_two_lock) {
            s_two_lock = true;
            s_two_t = 0;
            s_brake = false;
            s_down = false;
            s_hold_side = 0;
        }
    } else if (n == 0 && s_two_lock) {
        s_two_lock = false;
        s_two_quiet = 0.3f;
        if (s_two_t < 0.9f && s_state == ST_RIDE && s_tr == 0) {
            view_set((s_view + 1) % V_N, true);
        }
    }
    if (s_two_lock) {
        s_two_t += rdt;
    }
}

static void views_update(float rdt)
{
    if (s_view_from >= 0) {
        s_view_t += rdt;
        if (s_view_t >= VIEW_TR_S) {
            s_view_from = -1;
        }
    }
    if (s_view_icon_t > 0) {
        s_view_icon_t -= rdt;
    }
    if (s_state == ST_RIDE && s_tr == 0) {
        if (s_auto_on) {
            if (s_view == V_SIDE) {
                s_auto_on = false;
            } else if (s_ride >= s_auto_end && s_of != OF_READY && s_view_from < 0) {
                s_auto_on = false;
                view_set(V_SIDE, false);
            }
        } else if (s_auto_i < N_AUTO && s_t >= AUTO3[s_auto_i].t) {
            if (s_view == V_SIDE && s_view_from < 0 && s_of != OF_READY && s_ride - s_manual_t > 30) {
                view_set(AUTO3[s_auto_i].view, false);
                s_auto_on = true;
                s_auto_end = s_ride + AUTO3[s_auto_i].len;
                s_auto_i++;
            } else if (s_t > AUTO3[s_auto_i].t + 0.25f) {
                s_auto_i++;  // missed: the next one
            }
        }
    }
    // the end card is on the side view
    if (s_state == ST_END && s_view != V_SIDE) {
        s_auto_on = false;
        view_set(V_SIDE, false);
    }
    if (s_view != V_SIDE || s_view_from > V_SIDE) {
        director3(rdt);
    }
}

static void views_reset(void)
{
    s_view = V_SIDE;
    s_view_from = -1;
    s_view_t = s_view_icon_t = 0;
    s_manual_t = -100;
    s_auto_i = 0;
    s_auto_on = false;
    s_two_lock = false;
    s_two_quiet = 0;
    s_punch3 = 0;
    cam3_set(V_BACK);
    shot3(S3_CHASE, 5);
}

static void render_side(void);
static void render_3d(void);

static void render_view(int v, int mask)
{
    if (v == V_SIDE) {
        s_side_mask = mask;
        render_side();
        s_side_mask = 16;
    } else {
        s_3mask = mask;
        render_3d();
        s_3mask = 16;
    }
}

// the ride picture: the view now, or the dissolve of a change
static void render_world(void)
{
    if (s_view_from >= 0 && s_view_t < VIEW_TR_S) {
        int m = (int)(s_view_t / VIEW_TR_S * 16);
        // the old view is drawn one time and kept: then each frame of the dissolve draws only
        // the new view over that picture (two views in each frame were too slow)
        // (the new view writes each pixel: the new one or the kept old one, in one pass)
        size_t bytes = (size_t)SCR_W * SCR_H * sizeof(uint16_t);
        if (!s_snap) {
            render_view(s_view_from, 16);
        } else if (!s_snap_ok) {
            render_view(s_view_from, 16);
            memcpy(s_snap, g_fb, bytes);
            s_snap_ok = true;
        } else {
            s_dis_snap = s_snap;
        }
        render_view(s_view, m < 1 ? 1 : m);
        s_dis_snap = NULL;
    } else {
        s_snap_ok = false;
        render_view(s_view, 16);
    }
}

// the sign of the view for a short time after a change: an icon and the name
static void draw_view_icon(void)
{
    if (s_view_icon_t <= 0) {
        return;
    }
    static const char *const NM[V_N] = {"SIDE VIEW", "BEHIND THE BIKE"};
    int w = gfx_text_width(NM[s_view], 1) + 30, h = 18;
#if BOARD_ROUND
    int x = (SCR_W - w) / 2, y = SCR_H - h - 30;  // (the Watcher: inside its circle)
#else
    int x = SCR_W - w - 8, y = SCR_H - h - 8;
#endif
    gfx_fill_rect(x, y, w, h, rgb(28, 20, 44));
    uint16_t c = rgb(255, 214, 140);
    gfx_fill_rect(x, y, w, 1, c);
    gfx_fill_rect(x, y + h - 1, w, 1, c);
    // the icon: a bike from behind, a bike from the side
    int ix = x + 12, iy = y + h / 2;
    if (s_view == V_BACK) {
        gfx_fill_rect(ix - 1, iy - 6, 3, 13, rgb(40, 30, 60));
        gfx_fill_rect(ix - 6, iy - 4, 13, 2, rgb(200, 200, 210));
        gfx_fill_rect(ix - 2, iy - 2, 5, 4, rgb(248, 138, 56));
    } else {
        gfx_ring(ix - 4, iy + 2, 4, 3, rgb(200, 200, 210));
        gfx_ring(ix + 5, iy + 2, 4, 3, rgb(200, 200, 210));
        gfx_fill_rect(ix - 4, iy - 2, 9, 1, rgb(60, 184, 102));
    }
    gfx_text(x + 24, y + 6, NM[s_view], 1, rgb(255, 255, 255));
}
// ---------------------------------------------------------------- the mission offers
//
// The plan of the ride (s_plan, a new random order at each start) gives the order of the missions.
// A mission is offered after 16 to 21 s of the ride, then 36 to 52 s after a played mission and 22 to
// 32 s after a missed one (offer_end, end_mission). The
// missions with a fixed time (the green flash, the first star) come when their light comes. An offer: ANNOUNCE (a chime, the marker at the screen edge, the camera shows the place)
// then READY (the rider slows down; the big bubble "TAP TO PLAY" for 5 s; a tap anywhere starts
// the mission). A missed mission stays in the plan and can come back later.

#define READY_S     5.0f
#define FIRST_OFFER 18.0f

static void start_mission(int m);

static bool pinned(int m)
{
    return m == MI_FLASH || m == MI_STAR;
}

// the first-person art of the mission is in the blob of the beach
static bool mission_art(int m)
{
    static const uint8_t ROLE[MI_N] = {
            [MI_MATKOT] = CRU_IMG_R_BG, [MI_FOOT] = CRU_IMG_RF_BG,    [MI_VOLLEY] = CRU_IMG_RV_BG,
            [MI_FLASH] = CRU_IMG_FL_BG, [MI_CHAIR] = CRU_IMG_PH_BG,   [MI_STAR] = CRU_IMG_ST_BG,
            [MI_FISH] = CRU_IMG_FI_BG,  [MI_FRIES] = CRU_IMG_SW_BG,   [MI_SKIM] = CRU_IMG_FK_BG,
            [MI_COCO] = CRU_IMG_CO_BG,  [MI_CASTELL] = CRU_IMG_CA_BG,
    };
    return m > MI_NONE && m < MI_N && B->img[ROLE[m]].w > 0;
}

// a new random order of the free missions for the ride (the two pinned ones stay at the end)
static void plan_shuffle(void)
{
    static const uint8_t ALL[N_PLAN] = {MI_MATKOT, MI_FOOT, MI_VOLLEY,  MI_CHAIR, MI_FISH, MI_FRIES,
                                        MI_SKIM,   MI_COCO, MI_CASTELL, MI_FLASH, MI_STAR};
    memcpy(s_plan, ALL, sizeof(s_plan));
    for (int i = N_FREE - 1; i > 0; i--) {
        int j = (int)frand(0, (float)(i + 1));
        if (j > i) {
            j = i;
        }
        uint8_t t = s_plan[i];
        s_plan[i] = s_plan[j];
        s_plan[j] = t;
    }
}

static bool mission_ok(int m, float t_at)
{
    const mission_t *mm = &MISSION[m];
    if (m <= MI_NONE || m >= MI_N || s_plays[m] >= mm->plays) {
        return false;
    }
    if (t_at < mm->t0 || t_at > mm->t1) {
        return false;
    }
    if (!mission_art(m)) {
        return false;
    }
    if (m == MI_FLASH && B->set_alt > 0) {
        return false;  // no green flash over land
    }
    return true;
}

static void reset_offers(void)
{
    memset(s_plays, 0, sizeof(s_plays));
    memset(s_offers, 0, sizeof(s_offers));
    for (int i = 0; i < MI_N; i++) {
        s_results[i] = -1;
    }
    s_next_offer = FIRST_OFFER + frand(-2, 3);
    s_last_offer_end = -100;
    s_of = OF_NONE;
    s_of_m = MI_NONE;
    s_of_t = 0;
    s_mis_done_n = s_mis_offer_n = s_mis_missed_n = s_mis_start_n = 0;
    s_last_mis_state = "-";
    plan_shuffle();
}

// the view x of the far strip point fx (the instance nearest to the view)
static float far_view_x(float fx)
{
    float of = floorf(s_scroll * 0.08f + s_far_off);
    float X = fx - of;
    X = fmodf(X - (float)CRU_VIEW_W * 0.5f, (float)CRU_FAR_W);
    if (X < -(float)CRU_FAR_W * 0.5f) {
        X += (float)CRU_FAR_W;
    }
    if (X > (float)CRU_FAR_W * 0.5f) {
        X -= (float)CRU_FAR_W;
    }
    return X + (float)CRU_VIEW_W * 0.5f;
}

// the place of the offered mission in the view (art x, the feet row); sand = drawn on the sand
static bool place_view(float *x, float *y, int *sand)
{
    *sand = 0;
    if (s_of == OF_NONE || s_state != ST_RIDE) {
        return false;
    }
    const mission_t *m = &MISSION[s_of_m];
    switch (m->place) {
    case PL_SAND:
        *x = s_place_x - s_scroll * 0.5f;
        *y = s_of_m == MI_SKIM ? (float)CRU_SHORE + 4 : (float)CRU_WALL - 3;
        *sand = 1;
        return true;
    case PL_PROM:
        *x = s_place_x - s_scroll;
        *y = (float)CRU_WALL + 5;
        return true;
    case PL_WALL:
        *x = s_place_x - s_scroll;
        *y = (float)CRU_WALL - 1;
        return true;
    default:
        return false;
    }
}

// the place of the offered mission in the world of the 3D views: the metres ahead of the rider
// and the lateral X (the same place as in the side view)
static bool place_world(float *along_rel, float *X, int *sand)
{
    float x, y;
    if (!place_view(&x, &y, sand)) {
        return false;
    }
    const mission_t *m = &MISSION[s_of_m];
    if (m->place == PL_SAND) {
        *along_rel = (x - RIDER_X) / PX_PER_M * 2.0f;
        *X = s_of_m == MI_SKIM ? -12.4f : -8.5f;
    } else {
        *along_rel = (x - RIDER_X) / PX_PER_M;
        *X = m->place == PL_WALL ? -3.9f : -2.6f;
    }
    return true;
}

// the point that the marker and the bubble show (view art), and if it is on the screen
static void offer_point(float *x, float *y)
{
    const mission_t *m = &MISSION[s_of_m];
    int sand;
    if (m->place == PL_SAND || m->place == PL_PROM || m->place == PL_WALL) {
        place_view(x, y, &sand);
        *y -= 22;
    } else if (m->place == PL_SUN) {
        *x = SUN_VIEW_X;
        *y = (float)CRU_HORIZON - fmaxf(4, sun_alt(s_t)) - 12;
    } else {
        *x = (float)CRU_VIEW_W * 0.55f;
        *y = 14;
    }
}

static void offer(int m)
{
    s_of = OF_ANNOUNCE;
    s_of_m = m;
    s_of_t = 0;
    s_offers[m]++;
    s_mis_offer_n++;
    s_last_mis_state = "OFFERED";
    const mission_t *mm = &MISSION[m];
    if (mm->place == PL_SAND) {
        s_place_x = s_scroll * 0.5f + RIDER_X + (BOARD_BAR_SCREEN ? 150 : 110);
    } else {
        s_place_x = s_scroll + RIDER_X + (BOARD_BAR_SCREEN ? 250 : 200);
    }
    snd_chime(2);
    // the camera shows the place (or the sky)
    float x, y;
    offer_point(&x, &y);
    s_punch_kind = mm->place == PL_SAND || mm->place == PL_PROM || mm->place == PL_WALL ? 3 : 4;
    s_ptx = s_punch_kind == 3 ? fminf(x, RIDER_X + (float)CRU_VIEW_W * 0.6f) : x;
    s_pty = s_punch_kind == 3 ? y + 22 : y;
    shot(SH_REVEAL, s_punch_kind == 3 ? 2.6f : 3.0f);
}

static void offer_end(bool played)
{
    s_of = OF_NONE;
    s_last_offer_end = s_ride;
    s_next_offer = s_ride + (played ? frand(36, 52) : frand(22, 32));
}

// the next mission of the plan for the phase t_at (not a pinned one)
static int plan_next(float t_at)
{
    // keep the time before a pinned mission free
    for (int i = 0; i < N_PLAN; i++) {
        int m = s_plan[i];
        if (m && pinned(m) && s_plays[m] < MISSION[m].plays && MISSION[m].t0 > s_t && MISSION[m].t0 - s_t < 0.28f &&
            mission_ok(m, MISSION[m].t0)) {
            return -1;
        }
    }
    int best = MI_NONE, best_off = 99;
    for (int i = 0; i < N_PLAN; i++) {
        int m = s_plan[i];
        if (!m || pinned(m) || !mission_ok(m, t_at)) {
            continue;
        }
        // the first one in the order that was offered the least
        if (s_offers[m] < best_off) {
            best = m, best_off = s_offers[m];
        }
    }
    return best;
}

static void update_offers(float dt)
{
    s_of_t += dt;
    switch (s_of) {
    case OF_NONE: {
        if (s_tr || s_ride > RIDE_S - 12) {
            return;
        }
        // a mission with a fixed time: when its light comes
        for (int i = 0; i < N_PLAN; i++) {
            int m = s_plan[i];
            if (m && pinned(m) && s_offers[m] < 2 && mission_ok(m, s_t) && s_ride - s_last_offer_end > 10) {
                offer(m);
                return;
            }
        }
        if (s_ride < s_next_offer) {
            return;
        }
        int m = plan_next(s_t + 0.07f);
        if (m > MI_NONE) {
            offer(m);
        } else {
            s_next_offer = s_ride + 5;
        }
        break;
    }
    case OF_ANNOUNCE: {
        float x, y;
        offer_point(&x, &y);
        const mission_t *mm = &MISSION[s_of_m];
        bool near = (mm->place == PL_SAND || mm->place == PL_PROM || mm->place == PL_WALL) ? x < RIDER_X + 120
                                                                                           : s_of_t > 2.2f;
        if (near || s_of_t > 8) {
            s_of = OF_READY;
            s_of_t = 0;
            s_last_mis_state = "READY";
            voice(1568, 1568, 160, W_SINE, 14, 0, 0, 0, 2);
            voice(2093, 2093, 260, W_SINE, 12, 0, 0, 110, 2);
            if (s_shot == SH_REVEAL && s_punch_kind == 3) {
                shot(SH_RIDE, READY_S + 0.5f);
            }
        }
        break;
    }
    case OF_READY: {
        float x, y;
        offer_point(&x, &y);
        const mission_t *mm = &MISSION[s_of_m];
        bool gone = (mm->place == PL_SAND || mm->place == PL_PROM || mm->place == PL_WALL) && x < RIDER_X - 50;
        if (s_of_t > READY_S || gone) {
            s_mis_missed_n++;
            s_last_mis_state = "MISSED";
            offer_end(false);
        }
        break;
    }
    }
}

// a tap during READY starts the mission
static bool offer_tap(void)
{
    if (s_of != OF_READY || s_tr || s_state != ST_RIDE) {
        return false;
    }
    int m = s_of_m;
    s_of = OF_NONE;
    s_mis_start_n++;
    s_last_mis_state = "STARTED";
    start_mission(m);
    return true;
}

// ---------------------------------------------------------------- the missions: the common part
//
// A mission: the zoom to the rider's face and a dissolve to the first person, the play, a result
// card (2.8 s), then the dissolve back to the ride. Each engine has a start, an update, an input,
// a row renderer (one first-person art row into s_idx) and a screen overlay.

#define CARD_S 2.8f

static void rally_start(void);
static void frame_start(void);
static void fish_start(void);
static void swipe_start(void);
static void flick_start(void);
static void sweep_start(void);
static void balance_start(void);
static void photo_capture(void);
static bool mission_art(int m);

static int engine(void)
{
    return MISSION[s_mission].engine;
}

static void start_mission(int m)
{
    if (s_tr || s_state != ST_RIDE || m <= MI_NONE || m >= MI_N) {
        return;
    }
    if (!mission_art(m)) {
        return;
    }
    s_mission = m;
    s_tr = 1;
    s_tr_t = 0;
    s_tr_from_pov = 0;
    s_brake = false;
    s_down = false;  // the mission needs its own touches
    s_hold_side = 0;
    s_mis_t = 0;
    s_card_t = 0;
    s_grade = -1;
    s_result[0] = 0;
    shot(SH_HEAD, 1e9f);
    cruise_music_mission(true);
    if (s_imu) {
        imu_set_level();
    }
    switch (engine()) {
    case EN_RALLY:
        rally_start();
        break;
    case EN_FRAME:
        frame_start();
        break;
    case EN_FISH:
        fish_start();
        break;
    case EN_SWIPE:
        swipe_start();
        break;
    case EN_FLICK:
        flick_start();
        break;
    case EN_SWEEP:
        sweep_start();
        break;
    default:
        balance_start();
        break;
    }
}

// the end of the play: the result card shows, then the mission ends
static void mission_result(int grade, const char *text)
{
    if (s_card_t > 0) {
        return;
    }
    s_grade = grade < 0 ? 0 : grade > 3 ? 3 : grade;
    snprintf(s_result, sizeof(s_result), "%s", text);
    s_card_t = 0.001f;
    if (s_grade == 3) {
        snd_chime(5);
    } else if (s_grade == 2) {
        snd_chime(3);
    } else {
        voice(500, 330, 300, W_TRI, 14, 0, 0, 0, 6);
    }
}

static void end_mission(void)
{
    s_tr = 2;
    s_tr_t = 0;
    s_card_t = 0;
    s_down = false;  // a finger from the mission is not a brake in the ride
    s_brake = false;
    cruise_music_mission(false);
    cam_set(3 + ZK, RIDER_X + 14, s_ry - 11);
    shot(SH_RIDE, frand(3, 4.5f));
    int g = s_grade < 0 ? 0 : s_grade;
    static const float GC[4] = {0, 3, 10, 20};
    add_chill(GC[g]);
    if (s_result[0]) {
        message(s_result);
    }
    if (g > s_results[s_mission]) {
        s_results[s_mission] = g;
    }
    s_plays[s_mission]++;
    s_mis_done_n++;
    s_last_mis_state = "DONE";
    s_last_offer_end = s_ride;
    s_next_offer = s_ride + frand(36, 52);
    if (s_mission == MI_MATKOT || s_mission == MI_FOOT || s_mission == MI_VOLLEY) {
        int best = (int)store_get("cru_rally", 0);
        if (s_m_best > best) {
            store_set("cru_rally", (uint32_t)s_m_best);
        }
    }
    if (engine() == EN_FRAME) {
        int best = (int)store_get("cru_flash", 0);
        if (s_mission == MI_FLASH && g > best) {
            store_set("cru_flash", (uint32_t)g);
        }
    }
}

// ---------------------------------------------------------------- RALLY: matkot, footvolley, beach volley
// The partner hits the ball to you (an arc); tap when the ball comes to the ring at your paddle,
// your foot or your arms. The window is +- 190 ms; the rally gets a little faster. 3 balls.

typedef struct {
    float ax, ay;        // the partner's hit point (from the feet point of the partner art)
    float arc;           // the height of the arc (art px)
    float T0, Tmin, dT;  // the time of the way: the first, the shortest, the step for each hit
    float r0, r1;        // the ball radius far and near
    float fx, fy;        // your hit point in your image R_M0 (a part of its box)
    int max;
    const char *ok, *best;
} rally_cfg_t;

static const rally_cfg_t RALLY_MATKOT = {10,   -47,   16,    1.3f, 0.7f,   0.045f,   1.1f,
                                         4.2f, 0.42f, 0.32f, 15,   "NICE", "PERFECT"};
static const rally_cfg_t RALLY_FOOT = {4,    -34,   30,    1.5f, 0.95f,       0.04f,    1.2f,
                                       4.8f, 0.82f, 0.10f, 12,   "GOOD KICK", "PERFECT"};
static const rally_cfg_t RALLY_VOLLEY = {8,    -54,  8,     1.1f, 0.8f,   0.025f,       1.2f,
                                         5.0f, 0.5f, 0.35f, 10,   "DIG!", "PERFECT DIG"};

static const rally_cfg_t *rally_cfg(void)
{
    return s_mission == MI_FOOT ? &RALLY_FOOT : s_mission == MI_VOLLEY ? &RALLY_VOLLEY : &RALLY_MATKOT;
}

// the art role of the rally of this mission: an R_ role (MATKOT) + the offset of its set
static int rally_img(int r)
{
    return r + (s_mission == MI_FOOT     ? CRU_IMG_RF_BG - CRU_IMG_R_BG
                : s_mission == MI_VOLLEY ? CRU_IMG_RV_BG - CRU_IMG_R_BG
                                         : 0);
}

static void rally_start(void)
{
    s_m_rally = 0;
    s_m_miss = 0;
    s_m_dirb = 0;
    s_m_t = 0;
    s_m_T = rally_cfg()->T0;
    s_m_pose = 0;
    s_m_my = 0;
    s_m_tapped = false;
    s_m_word_t = 0;
}

// the hit points (POV art)
static void matkot_points(float *ax, float *ay, float *bx, float *by)
{
    const rally_cfg_t *c = rally_cfg();
    *ax = (float)CRU_POV_PX + c->ax;
    *ay = (float)CRU_POV_FEET + c->ay;
    const cru_img_t *m = &B->img[rally_img(CRU_IMG_R_M0)];
    *bx = (float)m->x0 + (float)m->w * c->fx;
    *by = (float)m->y0 + (float)m->h * c->fy;
}

static void snd_hit(bool far)
{
    if (s_mission == MI_MATKOT) {
        snd_tok(far);
    } else {
        // a ball: a soft thump
        if (!far) {
            music_duck();
        }
        voice(far ? 160 : 210, far ? 110 : 120, 70, W_TRI, far ? 20 : 40, 0, 0, 0, 0);
        voice(1200, 500, 18, W_NOISE, far ? 6 : 12, 0, 120, 0, 0);
    }
}

static void matkot_serve(void)
{
    const rally_cfg_t *c = rally_cfg();
    s_m_dirb = 1;
    s_m_t = 0;
    s_m_T = fmaxf(c->Tmin, c->T0 - c->dT * (float)s_m_rally);
    s_m_tapped = false;
    s_m_pose = 2;
    s_m_pose_t = 0.25f;
    snd_hit(true);
}

static void matkot_word(const char *w)
{
    s_m_word = w;
    s_m_word_t = 0.9f;
}

static void rally_end(void)
{
    const rally_cfg_t *c = rally_cfg();
    char b[40];
    snprintf(b, sizeof(b), "%s: RALLY %d", MISSION[s_mission].name, s_m_best);
    int g = s_m_best >= c->max ? 3 : s_m_best >= c->max / 2 ? 2 : s_m_best >= 2 ? 1 : 0;
    mission_result(g, b);
}

static void rally_update(float dt)
{
    if (s_m_pose_t > 0) {
        s_m_pose_t -= dt;
        if (s_m_pose_t <= 0) {
            s_m_pose = s_m_pose == 2 ? 3 : 0, s_m_pose_t = s_m_pose ? 0.2f : 0;
        }
    }
    if (s_m_my_t > 0) {
        s_m_my_t -= dt;
        if (s_m_my_t <= 0) {
            s_m_my = s_m_my == 1 ? 2 : 0, s_m_my_t = s_m_my ? 0.18f : 0;
        }
    }
    if (s_m_word_t > 0) {
        s_m_word_t -= dt;
    }
    s_m_t += dt;
    if (s_m_dirb == 0) {
        // the ball goes to the partner; the partner swings back, then hits
        if (s_m_t > s_m_T * 0.85f * 0.55f && s_m_pose == 0) {
            s_m_pose = 1;
        }
        if (s_m_t >= s_m_T * 0.85f) {
            matkot_serve();
        }
    } else if (s_m_dirb == 1) {
        // the ball comes to you: a miss if it goes past the window
        if (s_m_t > s_m_T + 0.19f && !s_m_tapped) {
            s_m_dirb = 2;
            s_m_t = 0;
            s_m_miss++;
            matkot_word("OOPS");
            voice(400, 200, 260, W_TRI, 16, 0, 0, 0, 5);
        }
    } else {
        // the missed ball falls; a new rally, or the end
        if (s_m_t > 1.1f) {
            if (s_m_miss >= 3 || s_m_rally >= rally_cfg()->max) {
                rally_end();
                return;
            }
            s_m_rally = 0;
            s_m_dirb = 0;
            s_m_t = s_m_T * 0.85f * 0.3f;
            s_m_pose = 0;
        }
    }
}

static void matkot_tap(void)
{
    if (s_m_dirb != 1 || s_m_tapped) {
        return;
    }
    const rally_cfg_t *c = rally_cfg();
    float d = s_m_t - s_m_T;
    if (d < -0.45f) {
        return;  // too early to count: no swing
    }
    s_m_tapped = true;
    s_m_my = 1;
    s_m_my_t = 0.08f;
    if (fabsf(d) <= 0.19f) {
        s_m_rally++;
        if (s_m_rally > s_m_best) {
            s_m_best = s_m_rally;
        }
        snd_hit(false);
        matkot_word(fabsf(d) < 0.07f ? c->best : c->ok);
        s_m_dirb = 0;
        s_m_t = 0;
        if (s_m_rally >= c->max) {
            matkot_word("CHAMPION!");
            s_m_dirb = 2;
            s_m_t = 0;
            snd_chime(4);
        }
    } else {
        // too early: the ball goes past
        s_m_dirb = 2;
        s_m_t = 0;
        s_m_miss++;
        matkot_word("TOO EARLY");
        voice(400, 200, 260, W_TRI, 16, 0, 0, 0, 5);
    }
}

static void rally_input(const input_event_t *ev)
{
    if (ev->kind == IN_DOWN) {
        matkot_tap();
    }
}

// the ball at the time u (0 = the partner, 1 = you)
static void ball_at(float u, float *x, float *y, float *r)
{
    const rally_cfg_t *c = rally_cfg();
    float ax, ay, bx, by;
    matkot_points(&ax, &ay, &bx, &by);
    *x = lerpf(ax, bx, u);
    *y = lerpf(ay, by, u) - c->arc * sinf(PI_F * clampf(u, 0, 1));
    *r = lerpf(c->r0, c->r1, u * u);
}

static void matkot_ball(float *u, bool *show)
{
    *show = true;
    if (s_m_dirb == 1) {
        *u = clampf(s_m_t / s_m_T, 0, 1.2f);
    } else if (s_m_dirb == 0) {
        *u = clampf(1 - s_m_t / (s_m_T * 0.85f), 0, 1);
    } else {
        *u = 1 + s_m_t * 0.9f;
        *show = s_m_t < 0.8f;
    }
}

static void pov_img_row(int img, int Y, int dx, int dy);
static void disc_row(int Y, float cx, float cy, float r, uint8_t c);

static void rally_row(int Y)
{
    const cru_img_t *bg = &B->img[rally_img(CRU_IMG_R_BG)];
    memcpy(s_idx, img_px(rally_img(CRU_IMG_R_BG)) + (size_t)Y * bg->w, CRU_POV_W);
    // the ball's shadow on the sand, and the ring where it meets you
    float u;
    bool show;
    matkot_ball(&u, &show);
    float ax, ay, bx, by;
    matkot_points(&ax, &ay, &bx, &by);
    if (show && u <= 1.05f) {
        float shx = lerpf(ax, bx, u), shy = lerpf((float)CRU_POV_FEET, by + 18, u);
        disc_row(Y, shx, shy, 1.2f + 1.8f * u, CRU_I_SAND_SHADE);
    }
    pov_img_row(rally_img(CRU_IMG_R_P0) + s_m_pose, Y, CRU_POV_PX, CRU_POV_FEET);
    if (show) {
        float x, y, r;
        ball_at(fminf(u, 1.0f), &x, &y, &r);
        if (u > 1) {
            y += (u - 1) * 60, x += (u - 1) * 20, r += (u - 1) * 3;
        }
        // the trail: 3 old places
        if (s_m_dirb != 2) {
            for (int i = 3; i >= 1; i--) {
                float uu = s_m_dirb == 1 ? u - 0.05f * (float)i : u + 0.05f * (float)i;
                float tx, ty, tr;
                ball_at(clampf(uu, 0, 1), &tx, &ty, &tr);
                disc_row(Y, tx, ty, tr * 0.5f, CRU_P_BALL_TRAIL);
            }
        }
        disc_row(Y, x, y, r, CRU_P_BALL);
    }
    pov_img_row(rally_img(CRU_IMG_R_M0) + s_m_my, Y, 0, 0);
}

static void text_center_sh(int y, const char *s, int sc, uint16_t c);

static void rally_hud(void)
{
    char b[48];
    snprintf(b, sizeof(b), "RALLY %d", s_m_rally);
    text_plate_sh(6, b, 2, rgb(255, 244, 220));
    snprintf(b, sizeof(b), "BEST %d   BALLS %d", s_m_best, 3 - s_m_miss < 0 ? 0 : 3 - s_m_miss);
    text_fit_sh(26, b, rgb(255, 230, 200), false);
    if (s_m_word_t > 0 && s_m_word) {
        text_center_sh(SCR_H / 2 - 20, s_m_word, 2, rgb(255, 255, 255));
    }
    // the ring where the ball meets you: it lights up when the ball is near
    float ax, ay, bx, by;
    matkot_points(&ax, &ay, &bx, &by);
    if (s_m_dirb == 1) {
        float u = s_m_t / s_m_T;
        if (u > 0.4f) {
            int r = (int)(lerpf(16, 9, clampf((u - 0.4f) / 0.6f, 0, 1)));
            uint16_t c = u > 0.82f ? rgb(255, 250, 160) : rgb(255, 210, 140);
            gfx_ring((int)(bx * 2), (int)(by * 2), r + 2, r, c);
        }
    }
}

// ---------------------------------------------------------------- FRAME: a photo in the viewfinder
// The scene is bigger than the screen: the hand drifts, and the tilt (or a drag) pans it. Frame
// the target in the box, then tap at the right moment:
// - THE GREEN FLASH: the sun sinks into the sea; tap at the short green top of the sun;
// - A BLUE CHAIR: hold still, then tap (a steady photo is the best);
// - THE FIRST STAR: find Venus in the dark sky and hold it in the circle (no tap).
// The target of PH_BG and ST_BG is in the x0, y0 fields of the image (export_all.py).

#define FL_DUR       13.0f  // the green flash: the sun sinks in 13 s, +7 .. -8 rows
#define FL_R         7.0f
#define FR_TIMEOUT   15.0f
#define STAR_HOLD    1.2f
#define STAR_TIMEOUT 22.0f

static int frame_bg(void)
{
    return s_mission == MI_FLASH ? CRU_IMG_FL_BG : s_mission == MI_STAR ? CRU_IMG_ST_BG : CRU_IMG_PH_BG;
}

static float flash_alt(void)
{
    return 7 - 15 * clampf(s_f_t / FL_DUR, 0, 1);
}

static float flash_ry(float alt)
{
    return FL_R * (0.72f + 0.28f * clampf(alt / 8.0f, 0, 1));
}

static bool flash_green(void)
{
    float alt = flash_alt(), top = alt + flash_ry(alt);
    return top > -0.2f && top < 1.8f;
}

// the target in the scene (art px)
static void frame_target(float *x, float *y)
{
    if (s_mission == MI_FLASH) {
        *x = (float)CRU_FL_SUN_X;
        *y = (float)CRU_FL_HY - flash_alt();
    } else {
        const cru_img_t *im = &B->img[frame_bg()];
        *x = (float)im->x0;
        *y = (float)im->y0;
    }
}

// the view offset in the scene: a drift of the hand, the tilt (or a drag) corrects it
static void flash_view(float *ox, float *oy)
{
    const cru_img_t *bg = &B->img[frame_bg()];
    float tx, ty;
    frame_target(&tx, &ty);
    if (s_mission == MI_FLASH) {
        ty = (float)CRU_FL_HY;  // the view stays on the sea line
    }
    float bx = tx - (float)CRU_POV_W * 0.5f;
    float by = ty - (float)CRU_POV_H * 0.55f;
    float t = s_f_t, k = s_mission == MI_STAR ? 0.4f : 1.0f;
    float drift_x = k * (14 * sinf(t * 0.61f) + 7 * sinf(t * 1.37f + 1.1f));
    float drift_y = k * (7 * sinf(t * 0.83f + 0.4f) + 3 * sinf(t * 1.9f));
    if (s_mission == MI_STAR) {
        // the view starts low and to the side: the player looks for the star
        bx += s_f_tx;
        by += s_f_ty;
    } else if (s_mission != MI_FLASH) {
        bx += s_f_tx * clampf(1 - t / 2.5f, 0, 1);  // the start is a little off; then the drift only
        by += s_f_ty * clampf(1 - t / 2.5f, 0, 1);
    }
    float cx = 0, cy = 0, range = s_mission == MI_STAR ? 260.0f : 140.0f;
    if (s_imu) {
        float tlx, tly;
        imu_tilt_logical(&tlx, &tly);
        cx = tlx * range;
        cy = tly * range * 0.65f;
    } else {
        cx = s_f_dragx;
        cy = s_f_dragy;
    }
    *ox = clampf(bx + drift_x + cx, 0, (float)(bg->w - CRU_POV_W));
    *oy = clampf(by + drift_y + cy, 0, (float)(bg->h - CRU_POV_H));
}

// the viewfinder box (art, in the view)
static void flash_box(int *x, int *y, int *w, int *h)
{
#if BOARD_BAR_SCREEN
    *w = 100;
    *h = 56;
#else
    *w = 90;
    *h = 64;
#endif
    *x = (CRU_POV_W - *w) / 2;
    *y = (CRU_POV_H - *h) / 2;
}

static bool flash_sun_in(void)
{
    float tx, ty;
    frame_target(&tx, &ty);
    float sx = tx - s_f_ox, sy = ty - s_f_oy;
    int x, y, w, h;
    flash_box(&x, &y, &w, &h);
    float cx = (float)x + (float)w * 0.5f, cy = (float)y + (float)h * 0.5f;
    float k = s_mission == MI_STAR ? 0.18f : 0.3f;
    return fabsf(sx - cx) < (float)w * k && fabsf(sy - cy) < (float)h * k;
}

static void frame_start(void)
{
    s_f_t = 0;
    s_f_grade = -1;
    s_f_shot_t = 0;
    s_f_card_t = 0;
    s_f_in = 0;
    s_f_hold = 0;
    s_f_steady = 0;
    s_f_dragx = s_f_dragy = 0;
    if (s_mission == MI_STAR) {
        // start on the horizon, away from the star
        const cru_img_t *bg = &B->img[CRU_IMG_ST_BG];
        float tx = (float)bg->x0, ty = (float)bg->y0;
        float sx = frand(0, 1) < 0.5f ? -1 : 1;
        s_f_tx = sx * frand(60, 110);
        s_f_ty = clampf((float)bg->h - (float)CRU_POV_H * 0.5f - ty, 20, 200);
        if (tx + s_f_tx < (float)CRU_POV_W * 0.5f || tx + s_f_tx > (float)bg->w - (float)CRU_POV_W * 0.5f) {
            s_f_tx = -s_f_tx;
        }
    } else {
        s_f_tx = frand(0, 1) < 0.5f ? -frand(30, 50) : frand(30, 50);
        s_f_ty = frand(-12, 12);
    }
    flash_view(&s_f_ox, &s_f_oy);
    s_f_lvx = s_f_ox;
    s_f_lvy = s_f_oy;
}

static void frame_grade(int g)
{
    static const char *const T[MI_N][4] = {
            [MI_FLASH] = {"NO SUN IN THE PHOTO", "TOO LATE", "A GOLDEN PHOTO", "GREEN FLASH!"},
            [MI_CHAIR] = {"NO CHAIR IN THE PHOTO", "TOO LATE", "A SHAKY PHOTO", "A CALM PHOTO"},
            [MI_STAR] = {"NOT FOUND", "NOT FOUND", "A STAR", "VENUS, THE FIRST STAR!"},
    };
    s_f_grade = g;
    s_f_card_t = 0;
    if (s_f_grade > s_f_best && s_mission == MI_FLASH) {
        s_f_best = s_f_grade;
    }
    photo_capture();
    mission_result(g, T[s_mission][g] ? T[s_mission][g] : "A PHOTO");
}

static void frame_update(float dt)
{
    if (s_f_grade >= 0) {
        return;
    }
    s_f_t += dt;
    flash_view(&s_f_ox, &s_f_oy);
    // the steadiness: the view moves less than 0.6 art px in 0.1 s
    float mv = fabsf(s_f_ox - s_f_lvx) + fabsf(s_f_oy - s_f_lvy);
    s_f_lvx = s_f_ox;
    s_f_lvy = s_f_oy;
    if (mv < 6.0f * dt + 0.05f) {
        s_f_steady += dt;
    } else {
        s_f_steady = 0;
    }
    bool in = flash_sun_in();
    if (in) {
        s_f_in += dt;
    }
    if (s_mission == MI_FLASH) {
        float alt = flash_alt();
        if (alt + flash_ry(alt) < -1.5f && s_f_t > FL_DUR * 0.9f) {
            frame_grade(1);
        }
    } else if (s_mission == MI_STAR) {
        s_f_hold = in ? s_f_hold + dt : fmaxf(0, s_f_hold - dt * 2);
        if (s_f_hold >= STAR_HOLD) {
            snd_shutter();
            frame_grade(3);
        } else if (s_f_t > STAR_TIMEOUT) {
            frame_grade(1);
        }
    } else if (s_f_t > FR_TIMEOUT) {
        frame_grade(1);
    }
}

static void flash_shoot(void)
{
    if (s_f_grade >= 0 || s_mission == MI_STAR) {
        return;
    }
    snd_shutter();
    bool in = flash_sun_in();
    int g;
    if (!in) {
        g = 0;
    } else if (s_mission == MI_FLASH) {
        float alt = flash_alt();
        bool gone = alt + flash_ry(alt) < -0.2f;
        g = gone ? 1 : flash_green() ? 3 : 2;
    } else {
        g = s_f_steady > 0.7f ? 3 : 2;
    }
    s_f_shot_t = 0.15f;
    frame_grade(g);
}

static void frame_input(const input_event_t *ev)
{
    int x = ev->x, y = ev->y;
    if (ev->kind == IN_DOWN) {
        s_down = true;
        s_down_x = x;
        s_down_y = y;
        s_f_dx0 = s_f_dragx;
        s_f_dy0 = s_f_dragy;
        if (s_imu) {
            flash_shoot();
        }
    } else if (ev->kind == IN_MOVE && !s_imu && s_down) {
        s_f_dragx = s_f_dx0 - (float)(x - s_down_x) * 0.5f;
        s_f_dragy = s_f_dy0 - (float)(y - s_down_y) * 0.5f;
    } else if (ev->kind == IN_UP) {
        s_down = false;
    } else if (ev->kind == IN_TAP && !s_imu) {
        flash_shoot();
    }
}

static void frame_row(int Y)
{
    const cru_img_t *bg = &B->img[frame_bg()];
    int ox = (int)s_f_ox, oy = (int)s_f_oy;
    int r = Y + oy;
    if (r < 0) {
        r = 0;
    }
    if (r >= bg->h) {
        r = bg->h - 1;
    }
    memcpy(s_idx, img_px(frame_bg()) + (size_t)r * bg->w + ox, CRU_POV_W);
    if (s_mission == MI_FLASH) {
        // the sun: it sinks behind the sea line; at the end its top goes green
        float alt = flash_alt(), ry = flash_ry(alt);
        float sx = (float)CRU_FL_SUN_X - (float)ox, sy = (float)CRU_FL_HY - alt - (float)oy;
        int hy = CRU_FL_HY - oy;
        if (Y < hy && (float)Y + 0.5f > sy - ry - 2 && (float)Y + 0.5f < sy + ry + 2) {
            bool green = flash_green();
            for (int x = (int)(sx - FL_R - 3); x <= (int)(sx + FL_R + 3); x++) {
                if (x < 0 || x >= CRU_POV_W) {
                    continue;
                }
                float dx = ((float)x + 0.5f - sx) / FL_R, dy = ((float)Y + 0.5f - sy) / ry;
                float d = sqrtf(dx * dx + dy * dy);
                uint8_t c = 0;
                if (d <= 0.6f) {
                    c = green ? CRU_P_FLASH_E : CRU_I_SUN_CORE;
                } else if (d <= 1.0f) {
                    c = green ? CRU_P_FLASH_G : CRU_I_SUN_MID;
                } else if (d <= 1.25f && !green) {
                    c = CRU_I_SUN_HALO;
                }
                if (c) {
                    s_idx[x] = c;
                }
            }
        }
    } else if (s_mission == MI_STAR) {
        // Venus: a bright point with a small cross that twinkles
        float vx = (float)bg->x0 - (float)ox, vy = (float)bg->y0 - (float)oy;
        int ix = (int)vx, iy = (int)vy;
        bool tw = ((int)(s_f_t * 7)) % 3 == 0;
        if (Y == iy || Y == iy + 1) {
            for (int x = ix; x <= ix + 1; x++) {
                if (x >= 0 && x < CRU_POV_W) {
                    s_idx[x] = CRU_P_VENUS;
                }
            }
            int a = tw ? 3 : 2;
            for (int x = ix - a; x <= ix + 1 + a; x++) {
                if (x >= 0 && x < CRU_POV_W && (x < ix || x > ix + 1) && Y == iy) {
                    s_idx[x] = CRU_P_VENUS_H;
                }
            }
        } else if (abs(Y - iy) <= (tw ? 3 : 2) && Y != iy + 1) {
            if (ix >= 0 && ix < CRU_POV_W) {
                s_idx[ix] = CRU_P_VENUS_H;
            }
        }
    }
}

static void text_sh(int x, int y, const char *s, int sc, uint16_t c);

static void frame_hud(void)
{
    int x, y, w, h;
    flash_box(&x, &y, &w, &h);
    x *= 2, y *= 2, w *= 2, h *= 2;
    uint16_t c = rgb(255, 255, 255);
    if (s_f_grade >= 0) {
        return;
    }
    if (s_mission == MI_STAR) {
        // a circle in the middle; it fills while the star is in it
        int mx = SCR_W / 2, my = SCR_H / 2, r = BOARD_BAR_SCREEN ? 24 : 26;
        gfx_ring(mx, my, r + 1, r, c);
        if (s_f_hold > 0) {
            int n = (int)(s_f_hold / STAR_HOLD * 24);
            for (int i = 0; i < n; i++) {
                float a = (float)i / 24.0f * 2 * PI_F - PI_F / 2;
                gfx_fill_rect(mx + (int)((float)(r + 4) * cosf(a)) - 1, my + (int)((float)(r + 4) * sinf(a)) - 1, 3, 3,
                              rgb(255, 240, 150));
            }
        }
        text_center_sh(SCR_H - 14, s_imu ? "TILT THE BOARD TO FIND THE FIRST STAR" : "DRAG TO FIND THE FIRST STAR", 1,
                       rgb(220, 230, 255));
        return;
    }
    // the viewfinder: the corners, the middle and a level line
    int L = 12;
    gfx_fill_rect(x, y, L, 2, c);
    gfx_fill_rect(x, y, 2, L, c);
    gfx_fill_rect(x + w - L, y, L, 2, c);
    gfx_fill_rect(x + w - 2, y, 2, L, c);
    gfx_fill_rect(x, y + h - 2, L, 2, c);
    gfx_fill_rect(x, y + h - L, 2, L, c);
    gfx_fill_rect(x + w - L, y + h - 2, L, 2, c);
    gfx_fill_rect(x + w - 2, y + h - L, 2, L, c);
    int mx = x + w / 2, my = y + h / 2;
    gfx_fill_rect(mx - 6, my, 4, 1, c);
    gfx_fill_rect(mx + 3, my, 4, 1, c);
    gfx_fill_rect(mx, my - 6, 1, 4, c);
    gfx_fill_rect(mx, my + 3, 1, 4, c);
    bool in = flash_sun_in();
    static const char *const WHAT[MI_N] = {[MI_FLASH] = "SUN", [MI_CHAIR] = "CHAIR"};
    char b[24];
    snprintf(b, sizeof(b), in ? "%s IN" : "FIND THE %s", WHAT[s_mission] ? WHAT[s_mission] : "");
    gfx_fill_circle(x + 10, y + 10, 3, in ? rgb(110, 240, 130) : rgb(240, 80, 70));
    text_sh(x + 18, y + 4, b, 2, c);
    if (s_mission == MI_CHAIR && in && s_f_steady > 0.7f) {
        text_sh(x + 18, y + 21, "STEADY", 2, rgb(150, 255, 170));
    }
    const char *how = s_mission == MI_FLASH ? "TAP AT THE GREEN FLASH" : "HOLD STILL AND TAP";
    char line[64];
    snprintf(line, sizeof(line), "%s TO FRAME  -  %s", s_imu ? "TILT" : "DRAG", how);
    text_fit_sh(SCR_H - 14, line, rgb(255, 236, 210), true);
}

// ---------------------------------------------------------------- FISH: the rod and the bobber
// The bobber floats on the water. Small nibbles move it a little (do not tap); a bite pulls it
// under: tap in 0.9 s to hook the fish. Then the fish jumps out. 3 fish, or 3 misses, or 40 s.

enum {
    FS_CAST,
    FS_WAIT,
    FS_BITE,
    FS_HOOK,
    FS_MISS
};
#define FISH_N 3
#define BITE_S 0.9f

static int s_fs, s_fish_n, s_fish_miss, s_fish_size, s_fish_best;
static float s_fs_t, s_fs_len, s_nib_t, s_nib_next;
static bool s_bob_under;

static void fish_wait(void)
{
    s_fs = FS_WAIT;
    s_fs_t = 0;
    s_fs_len = frand(1.6f, 4.5f);
    s_nib_t = 0;
    s_nib_next = frand(0.5f, 1.2f);
    s_bob_under = false;
}

static void fish_start(void)
{
    s_fs = FS_CAST;
    s_fs_t = 0;
    s_fish_n = s_fish_miss = 0;
    s_fish_best = -1;
    voice(1800, 600, 300, W_NOISE, 8, 0, 120, 0, 40);  // the line goes out
}

static void fish_end(void)
{
    static const char *const SZ[3] = {"A SMALL ONE", "A NICE ONE", "A BIG ONE"};
    char b[40];
    if (s_fish_n == 0) {
        snprintf(b, sizeof(b), "NO FISH TODAY");
    } else {
        snprintf(b, sizeof(b), "%d FISH - BEST: %s", s_fish_n, SZ[s_fish_best < 0 ? 0 : s_fish_best]);
    }
    mission_result(s_fish_n >= 3 ? 3 : s_fish_n == 2 ? 2 : s_fish_n == 1 ? 1 : 0, b);
}

static void snd_splash(float k)
{
    voice(1400, 500, (int)(160 + 120 * k), W_NOISE, (uint8_t)(10 + 14 * k), 60, 0, 0, 2);
}

static void fish_update(float dt)
{
    s_fs_t += dt;
    switch (s_fs) {
    case FS_CAST:
        if (s_fs_t > 0.8f) {
            snd_splash(0.4f);
            fish_wait();
        }
        break;
    case FS_WAIT:
        // the nibbles: a small dip of the bobber
        s_nib_next -= dt;
        if (s_nib_next <= 0 && s_fs_t < s_fs_len - 0.6f) {
            s_nib_t = 0.25f;
            s_nib_next = frand(0.8f, 1.6f);
            voice(900, 700, 40, W_TRI, 6, 0, 0, 0, 0);
        }
        if (s_nib_t > 0) {
            s_nib_t -= dt;
        }
        if (s_fs_t > s_fs_len) {
            s_fs = FS_BITE;
            s_fs_t = 0;
            s_bob_under = true;
            snd_splash(0.8f);
        }
        break;
    case FS_BITE:
        if (s_fs_t > BITE_S) {
            s_fs = FS_MISS;
            s_fs_t = 0;
            s_fish_miss++;
            matkot_word("TOO LATE");
            s_bob_under = false;
        }
        break;
    case FS_HOOK:
        if (s_fs_t > 1.6f) {
            s_fish_n++;
            if (s_fish_size > s_fish_best) {
                s_fish_best = s_fish_size;
            }
            if (s_fish_n >= FISH_N) {
                fish_end();
            } else {
                fish_wait();
            }
        }
        break;
    case FS_MISS:
        if (s_fs_t > 0.9f) {
            if (s_fish_miss >= 3) {
                fish_end();
            } else {
                fish_wait();
            }
        }
        break;
    }
    if (s_m_word_t > 0) {
        s_m_word_t -= dt;
    }
    if (s_mis_t > 40 && s_card_t <= 0) {
        fish_end();
    }
}

static void fish_input(const input_event_t *ev)
{
    if (ev->kind != IN_DOWN) {
        return;
    }
    if (s_fs == FS_BITE) {
        s_fs = FS_HOOK;
        s_fs_t = 0;
        float r = frand(0, 1);
        s_fish_size = r < 0.5f ? 0 : r < 0.85f ? 1 : 2;
        matkot_word(s_fish_size == 2 ? "A BIG ONE!" : "HOOKED!");
        music_duck();
        voice(600, 1200, 240, W_SAW, 14, 90, 0, 0, 4);
        snd_splash(1);
    } else if (s_fs == FS_WAIT) {
        // too early: the fish goes away; wait again
        matkot_word("TOO EARLY");
        voice(400, 260, 200, W_TRI, 12, 0, 0, 0, 4);
        s_fish_miss++;
        if (s_fish_miss >= 3) {
            fish_end();
        } else {
            fish_wait();
        }
    }
}

// the points: the rod base (the bottom right), its tip (it bends when a fish pulls), the bobber
static void fish_points(float *rx, float *ry, float *tx, float *ty, float *bx, float *by)
{
    *rx = (float)CRU_POV_W - 6;
    *ry = (float)CRU_POV_H + 6;
    float bend = s_fs == FS_HOOK   ? 8 * sinf(fminf(1, s_fs_t / 0.3f) * PI_F * 0.5f) * (s_fs_t < 1.0f ? 1 : 0)
                 : s_fs == FS_BITE ? 3
                                   : 0;
    *tx = (float)CRU_FI_TIP_X - bend * 0.6f;
    *ty = (float)CRU_FI_TIP_Y + bend;
    float bob = sinf(s_anim_t * 2.6f) * 0.6f + (s_nib_t > 0 ? 1.0f : 0);
    *bx = (float)CRU_FI_BOB_X;
    *by = (float)CRU_FI_BOB_Y + bob;
    if (s_fs == FS_CAST) {
        float u = clampf(s_fs_t / 0.8f, 0, 1);
        *bx = lerpf(*tx, (float)CRU_FI_BOB_X, u);
        *by = lerpf(*ty, (float)CRU_FI_BOB_Y, u) - 22 * sinf(PI_F * u);
    }
}

// a curve of points through the row Y (a line with a sag)
static void curve_row(int Y, float x0, float y0, float x1, float y1, float sag, int width, uint8_t c)
{
    if (!c) {
        return;
    }
    float top = fminf(y0, y1) - 1, bot = fmaxf(y0, y1) + sag + 1;
    if ((float)Y < top || (float)Y > bot) {
        return;
    }
    float len = fabsf(x1 - x0) + fabsf(y1 - y0) + sag;
    int n = (int)(len * 1.6f) + 2;
    for (int k = 0; k <= n; k++) {
        float t = (float)k / (float)n;
        float x = lerpf(x0, x1, t), y = lerpf(y0, y1, t) + sag * sinf(PI_F * t);
        if ((int)floorf(y) != Y) {
            continue;
        }
        for (int w = 0; w < width; w++) {
            int xi = (int)floorf(x) + w;
            if (xi >= 0 && xi < CRU_POV_W) {
                s_idx[xi] = c;
            }
        }
    }
}

// a splash ring on the water (an ellipse ring)
static void ring_row(int Y, float cx, float cy, float r, uint8_t c)
{
    float ry = r * 0.32f;
    float dy = (float)Y + 0.5f - cy;
    if (fabsf(dy) > ry + 0.6f || r <= 0) {
        return;
    }
    float q = 1 - (dy * dy) / (ry * ry + 0.01f);
    if (q < 0) {
        q = 0;
    }
    float hw = r * sqrtf(q);
    int a = (int)floorf(cx - hw), b = (int)floorf(cx + hw);
    if (a >= 0 && a < CRU_POV_W) {
        s_idx[a] = c;
    }
    if (b >= 0 && b < CRU_POV_W) {
        s_idx[b] = c;
    }
    if (fabsf(dy) > ry - 0.8f) {
        for (int x = a; x <= b; x++) {
            if (x >= 0 && x < CRU_POV_W && (x & 1)) {
                s_idx[x] = c;
            }
        }
    }
}

static void img_center_row(int img, int Y, float cx, float cy)
{
    const cru_img_t *im = &B->img[img];
    if (!im->w) {
        return;
    }
    pov_img_row(img, Y, (int)floorf(cx) - im->w / 2 - im->x0, (int)floorf(cy) - im->h / 2 - im->y0);
}

static void fish_row(int Y)
{
    const cru_img_t *bg = &B->img[CRU_IMG_FI_BG];
    memcpy(s_idx, img_px(CRU_IMG_FI_BG) + (size_t)Y * bg->w, CRU_POV_W);
    float rx, ry, tx, ty, bx, by;
    fish_points(&rx, &ry, &tx, &ty, &bx, &by);
    // the splash rings
    if (s_fs == FS_BITE || (s_fs == FS_HOOK && s_fs_t < 0.6f)) {
        float k = s_fs == FS_BITE ? s_fs_t / BITE_S : s_fs_t / 0.6f;
        ring_row(Y, bx, by + 1, 3 + 9 * k, CRU_P_SPLASH);
        ring_row(Y, bx, by + 1, 1 + 5 * k, CRU_P_SPLASH_D);
    } else if (s_nib_t > 0) {
        ring_row(Y, bx, by + 1, 2 + (0.25f - s_nib_t) * 12, CRU_P_SPLASH_D);
    } else if (s_fs == FS_WAIT && s_fs_t < 0.5f) {
        ring_row(Y, bx, by + 1, 2 + s_fs_t * 14, CRU_P_SPLASH);
    }
    // the bobber (under the water in a bite), and the fish that jumps out
    if (s_fs == FS_HOOK && s_fs_t > 0.35f) {
        float u = clampf((s_fs_t - 0.35f) / 1.1f, 0, 1);
        float fx = lerpf(bx, tx - 6, u), fy = lerpf(by, ty + 14, u) - 26 * sinf(PI_F * u);
        img_center_row(CRU_IMG_FI_FISH0 + s_fish_size, Y, fx, fy);
        curve_row(Y, tx, ty, fx, fy - 2, 0, 1, B->pi[CRU_PI_LINE]);
    } else {
        if (!(s_fs == FS_BITE && s_bob_under)) {
            img_center_row(CRU_IMG_FI_BOB0, Y, bx, by - 1);
        } else {
            img_center_row(CRU_IMG_FI_BOB1, Y, bx, by + 1);
        }
        curve_row(Y, tx, ty, bx, by - 3, s_fs == FS_WAIT ? 4.0f : 1.0f, 1, B->pi[CRU_PI_LINE]);
    }
    // the rod: 2 px from the hands to the tip
    curve_row(Y, rx, ry, tx, ty, 0, 2, B->pi[CRU_PI_ROD]);
}

static void fish_hud(void)
{
    char b[48];
    snprintf(b, sizeof(b), "FISH %d OF %d", s_fish_n, FISH_N);
    text_plate_sh(6, b, 2, rgb(255, 244, 220));
    text_fit_sh(26, s_fs == FS_BITE ? "NOW!" : "WAIT FOR THE BITE - THEN TAP",
                s_fs == FS_BITE ? rgb(255, 250, 140) : rgb(255, 230, 200), false);
    if (s_m_word_t > 0 && s_m_word) {
        text_center_sh(SCR_H / 2 - 20, s_m_word, 2, rgb(255, 255, 255));
    }
}

// ---------------------------------------------------------------- SWIPE: the gulls and the fries
// You hold a box of fries on the Tayelet. The gulls dive at it from the sky: touch a gull (or wipe a
// finger through it) before it gets to the box. 22 s; the fries that stay are the score.

#define N_SG     4
#define SW_TIME  22.0f
#define SW_FRIES 12

typedef struct {
    bool on, flee;
    float x, y, vx, vy, sx, sy, ph;
} sgull_t;

static sgull_t s_sg[N_SG];
static int s_fries, s_shoo;
static float s_sg_next;

static void swipe_start(void)
{
    memset(s_sg, 0, sizeof(s_sg));
    s_fries = SW_FRIES;
    s_shoo = 0;
    s_sg_next = 1.0f;
}

// the place where the gulls want to go: the top of the box
static void swipe_target(float *x, float *y)
{
    const cru_img_t *b = &B->img[CRU_IMG_SW_BOX0];
    *x = (float)b->x0 + (float)b->w * 0.5f;
    *y = (float)b->y0 + 3;
}

static void snd_squawk(void)
{
    float f = frand(1300, 1700);
    voice(f, f * 0.6f, 160, W_SQUARE, 10, 110, 0, 0, 8);
    voice(f * 1.1f, f * 0.7f, 120, W_SQUARE, 7, 110, 0, 140, 8);
}

static void swipe_end(void)
{
    char b[40];
    snprintf(b, sizeof(b), s_fries > 0 ? "%d FRIES LEFT FOR YOU" : "THE GULLS WON", s_fries);
    mission_result(s_fries >= 9 ? 3 : s_fries >= 5 ? 2 : s_fries > 0 ? 1 : 0, b);
}

static void swipe_update(float dt)
{
    float tx, ty;
    swipe_target(&tx, &ty);
    s_sg_next -= dt;
    if (s_sg_next <= 0 && s_mis_t < SW_TIME - 2) {
        s_sg_next = lerpf(1.7f, 0.9f, clampf(s_mis_t / SW_TIME, 0, 1));
        for (int i = 0; i < N_SG; i++) {
            sgull_t *g = &s_sg[i];
            if (g->on) {
                continue;
            }
            memset(g, 0, sizeof(*g));
            g->on = true;
            float side = frand(0, 1);
            if (side < 0.5f) {
                g->x = frand(10, (float)CRU_POV_W - 10);
                g->y = -6;
            } else {
                g->x = side < 0.75f ? -10 : (float)CRU_POV_W + 10;
                g->y = frand(6, (float)CRU_POV_H * 0.4f);
            }
            g->sx = g->x;
            g->sy = g->y;
            g->ph = frand(0, 6);
            snd_squawk();
            break;
        }
    }
    float speed = lerpf(26, 44, clampf(s_mis_t / SW_TIME, 0, 1));
    for (int i = 0; i < N_SG; i++) {
        sgull_t *g = &s_sg[i];
        if (!g->on) {
            continue;
        }
        g->ph += dt * 9;
        if (g->flee) {
            g->x += g->vx * dt;
            g->y += g->vy * dt;
            g->vy -= 30 * dt;
            if (g->y < -20 || g->x < -30 || g->x > (float)CRU_POV_W + 30) {
                g->on = false;
            }
            continue;
        }
        float dx = tx - g->x, dy = ty - g->y, d = sqrtf(dx * dx + dy * dy);
        if (d < 6) {
            // a fry is gone
            s_fries--;
            g->flee = true;
            g->vx = g->x < tx ? -40 : 40;
            g->vy = -55;
            voice(2200, 1500, 60, W_NOISE, 10, 0, 100, 0, 0);
            snd_squawk();
            if (s_fries <= 0) {
                s_fries = 0;
                swipe_end();
                return;
            }
            continue;
        }
        // a dive with a small side wave
        g->vx = dx / d * speed + 10 * sinf(g->ph * 0.3f);
        g->vy = dy / d * speed;
        g->x += g->vx * dt;
        g->y += g->vy * dt;
    }
    if (s_mis_t >= SW_TIME && s_card_t <= 0) {
        swipe_end();
    }
}

static void swipe_touch(int sx, int sy)
{
    float x = (float)sx * 0.5f, y = (float)sy * 0.5f;
    for (int i = 0; i < N_SG; i++) {
        sgull_t *g = &s_sg[i];
        if (!g->on || g->flee) {
            continue;
        }
        if (fabsf(g->x - x) < 16 && fabsf(g->y - y) < 14) {
            g->flee = true;
            g->vx = g->x < x ? -60 : 60;
            g->vy = -70;
            s_shoo++;
            snd_squawk();
            matkot_word(s_shoo % 5 == 0 ? "SHOO!" : "GO AWAY!");
        }
    }
}

static void swipe_input(const input_event_t *ev)
{
    if (ev->kind == IN_DOWN || (ev->kind == IN_MOVE && s_down)) {
        swipe_touch(ev->x, ev->y);
    }
    if (ev->kind == IN_DOWN) {
        s_down = true;
    }
    if (ev->kind == IN_UP) {
        s_down = false;
    }
}

static void swipe_row(int Y)
{
    const cru_img_t *bg = &B->img[CRU_IMG_SW_BG];
    memcpy(s_idx, img_px(CRU_IMG_SW_BG) + (size_t)Y * bg->w, CRU_POV_W);
    int box = s_fries > 8 ? 0 : s_fries > 3 ? 1 : 2;
    pov_img_row(CRU_IMG_SW_BOX0 + box, Y, 0, 0);
    for (int i = 0; i < N_SG; i++) {
        const sgull_t *g = &s_sg[i];
        if (!g->on) {
            continue;
        }
        // the frames: 0, 1 = the wings, 2 = the dive, 3 = the flight away
        int f = g->flee ? 3 : (g->y > 20 && fabsf(g->vy) > fabsf(g->vx)) ? 2 : ((int)g->ph) % 2;
        img_center_row(CRU_IMG_SW_GULL0 + f, Y, g->x, g->y);
    }
}

static void swipe_hud(void)
{
    char b[48];
    snprintf(b, sizeof(b), "FRIES %d", s_fries);
    text_plate_sh(6, b, 2, rgb(255, 244, 220));
    int left = (int)(SW_TIME - s_mis_t + 0.99f);
    snprintf(b, sizeof(b), "TOUCH THE GULLS!   %d S", left < 0 ? 0 : left);
    text_fit_sh(26, b, rgb(255, 230, 200), false);
    if (s_m_word_t > 0 && s_m_word) {
        text_center_sh(SCR_H / 2 - 30, s_m_word, 2, rgb(255, 255, 255));
    }
}

// ---------------------------------------------------------------- FLICK: skim stones
// Flick a finger up the screen, fast and straight: the stone skips on the water. 3 stones; the
// best count is the score.

#define FK_THROWS   3
#define FK_SKIP_MAX 12

static int s_fk_left, s_fk_best, s_fk_skips, s_fk_seen;
static float s_fk_t, s_fk_gap[FK_SKIP_MAX + 1];
static bool s_fk_fly;
static int64_t s_fk_down_t;
static int s_fk_x0, s_fk_y0;

static void flick_start(void)
{
    s_fk_left = FK_THROWS;
    s_fk_best = 0;
    s_fk_fly = false;
    s_fk_t = 0;
}

// the depth d (0 = your hand, 1 = far) to the view point
static void flick_point(float d, float *x, float *y, float *r)
{
    float hx = (float)CRU_POV_W * 0.66f, hy = (float)CRU_POV_H - 6;
    float fx = (float)CRU_POV_W * 0.48f, fy = (float)CRU_FK_HY + 2;
    float e = 1 - (1 - d) * (1 - d);
    *x = lerpf(hx, fx, e);
    *y = lerpf(hy, fy, e);
    *r = lerpf(3.2f, 0.6f, e);
}

// the stone at the time t: its depth, its height over the water, and the skips so far
static float flick_state(float t, float *h, int *skip)
{
    // the first part goes in the air to d = 0.22; then the skips, shorter each time
    float d = 0, tt = t;
    float seg_t = 0.45f;
    if (tt < seg_t) {
        float u = tt / seg_t;
        *h = 10 * sinf(PI_F * u) * (1 - u) + (1 - u) * 6;
        *skip = 0;
        return 0.22f * u;
    }
    tt -= seg_t;
    d = 0.22f;
    for (int i = 0; i < s_fk_skips; i++) {
        float g = s_fk_gap[i], st = 0.15f + g * 1.2f;
        if (tt < st) {
            float u = tt / st;
            *h = g * 30 * sinf(PI_F * u);
            *skip = i + 1;
            return d + g * u;
        }
        tt -= st;
        d += g;
    }
    *h = -tt * 6;  // it sinks
    *skip = s_fk_skips + 1;
    return d;
}

static void flick_throw(float speed, float straight)
{
    float s = clampf((speed - 350) / 1100, 0, 1), a = clampf(straight, 0, 1);
    int n = (int)nearbyintf(1 + 10 * s * a + frand(-1, 1));
    if (speed < 300) {
        n = 0;
    }
    s_fk_skips = n < 0 ? 0 : n > FK_SKIP_MAX ? FK_SKIP_MAX : n;
    float g = 0.11f;
    for (int i = 0; i < s_fk_skips; i++) {
        s_fk_gap[i] = g;
        g *= 0.8f;
    }
    s_fk_fly = true;
    s_fk_t = 0;
    s_fk_seen = 0;
    s_fk_left--;
    voice(700, 300, 120, W_NOISE, 8, 0, 80, 0, 4);
    if (s_fk_skips == 0) {
        matkot_word(speed < 300 ? "TOO SLOW" : "TOO STEEP");
    }
}

static void flick_update(float dt)
{
    if (s_m_word_t > 0) {
        s_m_word_t -= dt;
    }
    if (!s_fk_fly) {
        if (s_mis_t > 40 && s_card_t <= 0) {
            char b[40];
            snprintf(b, sizeof(b), "BEST: %d SKIPS", s_fk_best);
            mission_result(s_fk_best >= 8 ? 3 : s_fk_best >= 5 ? 2 : s_fk_best >= 1 ? 1 : 0, b);
        }
        return;
    }
    s_fk_t += dt;
    float h;
    int skip;
    flick_state(s_fk_t, &h, &skip);
    // a splash sound for each new touch of the water
    while (s_fk_seen < skip && s_fk_seen <= s_fk_skips) {
        s_fk_seen++;
        if (s_fk_seen <= s_fk_skips) {
            voice(2200, 900, 60, W_NOISE, (uint8_t)(16 - s_fk_seen), 0, 100, 0, 0);
        } else {
            snd_splash(0.3f);
        }
    }
    if (skip > s_fk_skips && h < -6) {
        s_fk_fly = false;
        if (s_fk_skips > s_fk_best) {
            s_fk_best = s_fk_skips;
        }
        char b[24];
        snprintf(b, sizeof(b), "%d SKIPS", s_fk_skips);
        matkot_word(s_fk_skips >= 8 ? "WOW!" : s_fk_skips ? "" : "PLOP");
        if (s_fk_skips) {
            static char w[24];
            snprintf(w, sizeof(w), "%s", b);
            matkot_word(w);
        }
        if (s_fk_left <= 0) {
            snprintf(b, sizeof(b), "BEST: %d SKIPS", s_fk_best);
            mission_result(s_fk_best >= 8 ? 3 : s_fk_best >= 5 ? 2 : s_fk_best >= 1 ? 1 : 0, b);
        }
    }
}

static void flick_input(const input_event_t *ev)
{
    if (s_fk_fly || s_fk_left <= 0) {
        return;
    }
    if (ev->kind == IN_DOWN) {
        s_fk_down_t = ev->t_ms;
        s_fk_x0 = ev->x;
        s_fk_y0 = ev->y;
        s_down = true;
    } else if (ev->kind == IN_UP && s_down) {
        s_down = false;
        float dy = (float)(s_fk_y0 - ev->y), dx = (float)(ev->x - s_fk_x0);
        float t = (float)(ev->t_ms - s_fk_down_t) / 1000.0f;
        if (dy < 24) {
            return;  // not a flick up
        }
        if (t < 0.03f) {
            t = 0.03f;
        }
        float speed = sqrtf(dx * dx + dy * dy) / t;
        float straight = 1 - fabsf(dx) / dy / 0.7f;
        flick_throw(speed, straight);
    }
}

static void flick_row(int Y)
{
    const cru_img_t *bg = &B->img[CRU_IMG_FK_BG];
    memcpy(s_idx, img_px(CRU_IMG_FK_BG) + (size_t)Y * bg->w, CRU_POV_W);
    uint8_t sc = B->pi[CRU_PI_STONE] ? B->pi[CRU_PI_STONE] : CRU_I_DARK;
    if (!s_fk_fly) {
        if (s_fk_left > 0) {
            float x, y, r;
            flick_point(0, &x, &y, &r);
            img_center_row(CRU_IMG_FK_STONE, Y, x, y - 2);
        }
        return;
    }
    float h;
    int skip;
    float d = flick_state(s_fk_t, &h, &skip);
    // the splash rings of the skips so far (they grow and go)
    float dd = 0.22f, tt = s_fk_t - 0.45f;
    for (int i = 0; i < skip && i <= s_fk_skips; i++) {
        float x, y, r;
        flick_point(dd, &x, &y, &r);
        float age = tt;
        if (age > 0) {
            ring_row(Y, x, y, r * (1.2f + age * 3), age < 0.4f ? CRU_P_SPLASH : CRU_P_SPLASH_D);
        }
        if (i < s_fk_skips) {
            float st = 0.15f + s_fk_gap[i] * 1.2f;
            tt -= st;
            dd += s_fk_gap[i];
        }
    }
    float x, y, r;
    flick_point(d, &x, &y, &r);
    if (h > -2) {
        disc_row(Y, x, y - h * (r / 3.2f) - r * 0.4f, fmaxf(0.7f, r * 0.55f), sc);
    }
}

static void flick_hud(void)
{
    char b[48];
    snprintf(b, sizeof(b), "STONES %d   BEST %d", s_fk_left, s_fk_best);
    text_plate_sh(6, b, 2, rgb(255, 244, 220));
    if (!s_fk_fly) {
        text_fit_sh(26, "FLICK UP - FAST AND STRAIGHT", rgb(255, 230, 200), false);
    }
    if (s_m_word_t > 0 && s_m_word && s_m_word[0]) {
        text_center_sh(SCR_H / 2 - 30, s_m_word, 2, rgb(255, 255, 255));
    }
}

// ---------------------------------------------------------------- SWEEP: a coconut at the kiosk
// The marker goes left and right over the coconut; tap when it is in the green part: the knife
// cuts. 3 cuts open the coconut. 6 swings at most.

#define CO_PERIOD 2.2f
#define CO_ZONE   0.12f

static int s_co_cuts, s_co_swings, s_co_miss;
static float s_co_chop, s_co_wob, s_co_done_t;

static void sweep_start(void)
{
    s_co_cuts = s_co_swings = s_co_miss = 0;
    s_co_chop = s_co_wob = 0;
    s_co_done_t = 0;
}

static float sweep_pos(void)
{
    // a triangle wave 0 .. 1 .. 0 (a constant speed)
    float u = s_mis_t / CO_PERIOD;
    u -= floorf(u);
    return u < 0.5f ? u * 2 : 2 - u * 2;
}

static void sweep_update(float dt)
{
    if (s_co_chop > 0) {
        s_co_chop -= dt;
    }
    if (s_co_wob > 0) {
        s_co_wob -= dt;
    }
    if (s_m_word_t > 0) {
        s_m_word_t -= dt;
    }
    if (s_co_cuts >= 3) {
        s_co_done_t += dt;
        if (s_co_done_t > 1.6f && s_card_t <= 0) {
            mission_result(s_co_miss == 0   ? 3
                           : s_co_miss <= 2 ? 2
                                            : 1,
                           s_co_miss == 0 ? "TODA! A PERFECT COCONUT" : "TODA! A COLD COCONUT");
        }
    } else if ((s_co_swings >= 6 || s_mis_t > 30) && s_card_t <= 0) {
        mission_result(0, "THE COCONUT WON");
    }
}

static void sweep_input(const input_event_t *ev)
{
    if (ev->kind != IN_DOWN || s_co_cuts >= 3 || s_co_swings >= 6 || s_co_chop > 0) {
        return;
    }
    s_co_swings++;
    s_co_chop = 0.22f;
    if (fabsf(sweep_pos() - 0.5f) <= CO_ZONE) {
        s_co_cuts++;
        matkot_word(s_co_cuts == 3 ? "OPEN!" : "CHOP!");
        voice(300, 150, 60, W_TRI, 30, 0, 0, 0, 0);
        voice(2500, 1200, 30, W_NOISE, 12, 0, 120, 0, 0);
        if (s_co_cuts == 3) {
            voice(700, 1100, 250, W_SINE, 12, 0, 0, 300, 20);  // the straw, a sip
        }
    } else {
        s_co_miss++;
        s_co_wob = 0.4f;
        matkot_word("WHOOSH");
        voice(900, 300, 120, W_NOISE, 8, 0, 80, 0, 6);
    }
}

static void sweep_row(int Y)
{
    const cru_img_t *bg = &B->img[CRU_IMG_CO_BG];
    memcpy(s_idx, img_px(CRU_IMG_CO_BG) + (size_t)Y * bg->w, CRU_POV_W);
    int st = s_co_cuts > 3 ? 3 : s_co_cuts;
    int wob = s_co_wob > 0 ? (((int)(s_co_wob * 30)) % 2 ? 1 : -1) : 0;
    pov_img_row(CRU_IMG_CO_NUT0 + st, Y, wob, 0);
    // the knife: up over the coconut, down in a chop
    const cru_img_t *nut = &B->img[CRU_IMG_CO_NUT0];
    const cru_img_t *bl = &B->img[CRU_IMG_CO_BLADE];
    if (bl->w && s_co_cuts < 3) {
        float down = s_co_chop > 0 ? sinf((0.22f - s_co_chop) / 0.22f * PI_F) : 0;
        float bx = (float)nut->x0 + (float)nut->w * 0.5f + (sweep_pos() - 0.5f) * (float)nut->w * 1.6f;
        float by = (float)nut->y0 - 16 + down * 14;
        img_center_row(CRU_IMG_CO_BLADE, Y, bx, by);
    }
}

static void sweep_hud(void)
{
    char b[48];
    snprintf(b, sizeof(b), "CUTS %d OF 3", s_co_cuts);
    text_plate_sh(6, b, 2, rgb(255, 244, 220));
    // the bar with the green part and the marker
    int bw = BOARD_BAR_SCREEN ? 220 : 200, bh = 10;
    int bx = (SCR_W - bw) / 2, by = 30;
    gfx_fill_rect(bx - 2, by - 2, bw + 4, bh + 4, rgb(30, 22, 44));
    gfx_fill_rect(bx, by, bw, bh, rgb(120, 80, 70));
    int zw = (int)(CO_ZONE * 2 * (float)bw);
    gfx_fill_rect(bx + bw / 2 - zw / 2, by, zw, bh, rgb(90, 200, 110));
    if (s_co_cuts < 3) {
        int mx = bx + (int)(sweep_pos() * (float)bw);
        gfx_fill_rect(mx - 2, by - 4, 5, bh + 8, rgb(255, 255, 255));
    }
    if (s_m_word_t > 0 && s_m_word) {
        text_center_sh(SCR_H / 2 - 24, s_m_word, 2, rgb(255, 255, 255));
    }
}

// ---------------------------------------------------------------- BALANCE: a human tower
// The tower grows over you, one level after the other, and the child climbs to the top. Keep it
// straight: tilt the board against its lean (or drag). Too much lean: it falls (2 tries).

#define CA_LEVELS 5
#define CA_LIMIT  0.30f

static float s_ca_a, s_ca_v, s_ca_t, s_ca_fall, s_ca_noise;
static int s_ca_try, s_ca_levels_best;
static float s_ca_dragx0, s_ca_drag;

static void balance_start(void)
{
    s_ca_a = s_ca_v = 0;
    s_ca_t = 0;
    s_ca_fall = 0;
    s_ca_try = 1;
    s_ca_levels_best = 0;
    s_ca_drag = 0;
    s_ca_noise = 0;
}

static int balance_levels(void)
{
    int n = 2 + (int)(s_ca_t / 1.6f);
    return n > CA_LEVELS ? CA_LEVELS : n;
}

static void balance_update(float dt)
{
    if (s_m_word_t > 0) {
        s_m_word_t -= dt;
    }
    if (s_card_t > 0) {
        return;
    }
    if (s_ca_fall > 0) {
        s_ca_fall += dt;
        if (s_ca_fall > 1.4f) {
            if (s_ca_try >= 2) {
                mission_result(s_ca_levels_best >= 4 ? 1 : 0, "THE TOWER FELL");
                return;
            }
            s_ca_try++;
            s_ca_fall = 0;
            s_ca_a = s_ca_v = 0;
            s_ca_t = 0;
            matkot_word("TRY AGAIN");
        }
        return;
    }
    s_ca_t += dt;
    int lv = balance_levels();
    if (lv > s_ca_levels_best) {
        s_ca_levels_best = lv;
    }
    // the lean: a taller tower falls faster; the noise of the people; the control
    float ctl;
    if (s_imu) {
        float tx, ty;
        imu_tilt_logical(&tx, &ty);
        ctl = tx;
    } else {
        ctl = s_ca_drag;
    }
    s_ca_noise += (frand(-1, 1) * 0.9f - s_ca_noise) * clampf(dt * 2, 0, 1);
    float k = 1.6f + 0.35f * (float)lv;
    float acc = k * s_ca_a + s_ca_noise * 0.30f - ctl * 9.0f - 1.6f * s_ca_v;
    s_ca_v += acc * dt;
    s_ca_a += s_ca_v * dt;
    if (fabsf(s_ca_a) > CA_LIMIT) {
        s_ca_fall = 0.001f;
        voice(300, 80, 600, W_NOISE, 14, 40, 0, 0, 20);
        matkot_word("OH NO!");
        return;
    }
    if (s_ca_t > 1.6f * (CA_LEVELS - 2) + 3.0f) {
        voice(523, 784, 600, W_SINE, 14, 0, 0, 0, 20);
        mission_result(s_ca_try == 1 ? 3 : 2, s_ca_try == 1 ? "BRAVO! THE TOWER STANDS" : "THE TOWER STANDS");
    }
}

static void balance_input(const input_event_t *ev)
{
    if (s_imu) {
        return;
    }
    if (ev->kind == IN_DOWN) {
        s_down = true;
        s_ca_dragx0 = (float)ev->x;
    } else if (ev->kind == IN_MOVE && s_down) {
        s_ca_drag = clampf(((float)ev->x - s_ca_dragx0) / (float)(SCR_W / 3) * 0.25f, -0.25f, 0.25f);
    } else if (ev->kind == IN_UP) {
        s_down = false;
        s_ca_drag = 0;
    }
}

static void balance_row(int Y)
{
    const cru_img_t *bg = &B->img[CRU_IMG_CA_BG];
    memcpy(s_idx, img_px(CRU_IMG_CA_BG) + (size_t)Y * bg->w, CRU_POV_W);
    const cru_img_t *tier = &B->img[CRU_IMG_CA_TIER0];
    if (!tier->w) {
        return;
    }
    int lv = balance_levels();
    float base_x = (float)CRU_CA_BASE_X, base_y = (float)CRU_CA_BASE_Y;
    // a level stands on the shoulders of the one under it: the levels overlap
    float th = (float)tier->h * 0.70f;
    int f = ((int)(s_anim_t * 3)) % 2;
    float fall = s_ca_fall > 0 ? s_ca_fall : 0;
    float a = s_ca_a + (s_ca_a >= 0 ? 1 : -1) * fall * fall * 0.8f;
    // from the top down: the lower (nearer) levels cover the feet of the upper ones
    for (int i = lv - 1; i >= 0; i--) {
        float hgt = (float)i * th;
        float x = base_x + sinf(a) * hgt * 1.15f;
        float y = base_y - hgt + fall * fall * 30 * (float)i / (float)lv;
        img_center_row(CRU_IMG_CA_TIER0 + ((f + i) & 1), Y, x, y - th * 0.5f);
    }
    if (lv >= CA_LEVELS) {
        float hgt = (float)lv * th;
        float x = base_x + sinf(a) * hgt * 1.15f, y = base_y - hgt;
        bool up = s_ca_t > 1.6f * (CA_LEVELS - 2) + 1.8f;
        const cru_img_t *top = &B->img[CRU_IMG_CA_TOP0];
        img_center_row(CRU_IMG_CA_TOP0 + (up ? 1 : 0), Y, x, y - (float)top->h * 0.5f + 2);
    }
}

static void balance_hud(void)
{
    char b[48];
    snprintf(b, sizeof(b), "LEVEL %d OF %d", balance_levels() + (balance_levels() >= CA_LEVELS ? 1 : 0), CA_LEVELS + 1);
    text_plate_sh(6, b, 2, rgb(255, 244, 220));
    text_fit_sh(26, s_imu ? "TILT TO KEEP THE TOWER STRAIGHT" : "DRAG TO KEEP THE TOWER STRAIGHT", rgb(255, 230, 200),
                false);
    // the lean meter
    int mw = BOARD_BAR_SCREEN ? 160 : 140, mx = (SCR_W - mw) / 2, my = SCR_H - 16;
    gfx_fill_rect(mx - 2, my - 2, mw + 4, 10, rgb(30, 22, 44));
    gfx_fill_rect(mx, my, mw, 6, rgb(90, 70, 80));
    gfx_fill_rect(mx + mw / 2 - mw / 6, my, mw / 3, 6, rgb(90, 200, 110));
    int px = mx + mw / 2 + (int)(clampf(s_ca_a / CA_LIMIT, -1, 1) * (float)mw * 0.5f);
    gfx_fill_rect(px - 2, my - 3, 5, 12, rgb(255, 255, 255));
    if (s_m_word_t > 0 && s_m_word) {
        text_center_sh(SCR_H / 2 - 24, s_m_word, 2, rgb(255, 255, 255));
    }
}

// ---------------------------------------------------------------- the first person renderer

static void pov_img_row(int img, int Y, int dx, int dy)
{
    // an image at (x0 + dx, y0 + dy) in the view: its pixels on s_idx (0 = clear)
    const cru_img_t *im = &B->img[img];
    if (!im->w) {
        return;
    }
    int r = Y - (im->y0 + dy);
    if (r < 0 || r >= im->h) {
        return;
    }
    const uint8_t *row = img_px(img) + (size_t)r * im->w;
    int x = im->x0 + dx;
    for (int c = 0; c < im->w; c++) {
        int k = x + c;
        if (k < 0 || k >= CRU_POV_W) {
            continue;
        }
        if (row[c]) {
            s_idx[k] = row[c];
        }
    }
}

static void disc_row(int Y, float cx, float cy, float r, uint8_t c)
{
    if ((float)Y + 0.5f < cy - r || (float)Y + 0.5f > cy + r) {
        return;
    }
    float dy = (float)Y + 0.5f - cy;
    float hw = sqrtf(fmaxf(0, r * r - dy * dy));
    int a = (int)floorf(cx - hw + 0.5f), b = (int)floorf(cx + hw - 0.5f);
    for (int x = a; x <= b; x++) {
        if (x >= 0 && x < CRU_POV_W) {
            s_idx[x] = c;
        }
    }
}

// one first-person art row Y into s_art (the colours)
static void pov_row(int Y)
{
    switch (engine()) {
    case EN_RALLY:
        rally_row(Y);
        break;
    case EN_FRAME:
        frame_row(Y);
        break;
    case EN_FISH:
        fish_row(Y);
        break;
    case EN_SWIPE:
        swipe_row(Y);
        break;
    case EN_FLICK:
        flick_row(Y);
        break;
    case EN_SWEEP:
        sweep_row(Y);
        break;
    default:
        balance_row(Y);
        break;
    }
    for (int i = 0; i < CRU_POV_W; i++) {
        s_art[i] = s_lut_pov[s_idx[i]];
    }
}

// the first person view (art px = 2 screen px). mask: 0..16 = the part of the dissolve
static void render_pov(int mask)
{
    for (int sy = 0; sy < SCR_H; sy++) {
        int Y = sy / 2;
        if (Y >= CRU_POV_H) {
            Y = CRU_POV_H - 1;
        }
        if ((sy & 1) == 0 || mask < 16) {
            pov_row(Y);
        }
        uint16_t *dst = g_fb + (size_t)sy * SCR_W;
        if (mask >= 16) {
            for (int sx = 0; sx < SCR_W; sx++) {
                s_line[sx] = s_art[sx / 2 < CRU_POV_W ? sx / 2 : CRU_POV_W - 1];
            }
            memcpy(dst, s_line, (size_t)SCR_W * sizeof(uint16_t));
        } else {
            for (int sx = 0; sx < SCR_W; sx++) {
                if (BAYER4[(sy >> 1) & 3][(sx >> 1) & 3] < mask) {
                    dst[sx] = s_art[sx / 2 < CRU_POV_W ? sx / 2 : CRU_POV_W - 1];
                }
            }
        }
    }
}

// the photo of a FRAME mission: the viewfinder box (or the circle part of the sky for the star)
static void photo_capture(void)
{
    int x, y, w, h;
    flash_box(&x, &y, &w, &h);
    if (!s_photo) {
        s_photo = heap_caps_malloc((size_t)w * (size_t)h * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!s_photo) {
        return;
    }
    s_photo_w = w;
    s_photo_h = h;
    for (int r = 0; r < h; r++) {
        pov_row(y + r);
        for (int c = 0; c < w; c++) {
            s_photo[r * w + c] = s_art[x + c];
        }
    }
    s_photo_ok = true;
    s_photo_mission = s_mission;
}

// ---------------------------------------------------------------- the overlay (screen space)

static void bubble(int x, int y, int w, int h, uint16_t bg, uint16_t edge)
{
    gfx_fill_rect(x - w / 2 + 1, y - h / 2, w - 2, h, edge);
    gfx_fill_rect(x - w / 2, y - h / 2 + 1, w, h - 2, edge);
    gfx_fill_rect(x - w / 2 + 2, y - h / 2 + 1, w - 4, h - 2, bg);
    gfx_fill_rect(x - w / 2 + 1, y - h / 2 + 2, w - 2, h - 4, bg);
    // the tail
    gfx_fill_rect(x - 2, y + h / 2, 5, 2, edge);
    gfx_fill_rect(x - 1, y + h / 2 + 2, 3, 2, edge);
}

static void draw_emotes(void)
{
    if (s_state == ST_MISSION) {
        return;
    }
    int z = (int)(s_cam.z + 0.5f);
    for (int i = 0; i < N_PEOPLE; i++) {
        const person_t *p = &s_p[i];
        if (!p->on || p->emote == EM_NONE || p->emote_t <= 0) {
            continue;
        }
        float X = p->x - s_scroll;
        int sx = (int)scr_x(X), sy = (int)scr_y(p->y - 22);
        if (s_view != V_SIDE && !scr3((p->x - rider_wx()) / PX_PER_M, x_of_y(p->y), 2.3f, &sx, &sy)) {
            continue;
        }
        if (sx < 8 || sx > SCR_W - 8 || sy < 8 || sy > SCR_H) {
            continue;
        }
        uint16_t ink = rgb(30, 22, 44);
        bubble(sx, sy, 7 + 2 * z, 9 + 2 * z, rgb(255, 248, 232), ink);
        if (p->emote == EM_BANG) {
            gfx_text(sx - 2, sy - 3, "!", 1, rgb(220, 40, 50));
        } else if (p->emote == EM_Q) {
            gfx_text(sx - 2, sy - 3, "?", 1, ink);
        } else {
            uint16_t c = rgb(236, 72, 96);
            gfx_fill_rect(sx - 3, sy - 2, 2, 2, c);
            gfx_fill_rect(sx + 1, sy - 2, 2, 2, c);
            gfx_fill_rect(sx - 3, sy, 6, 1, c);
            gfx_fill_rect(sx - 2, sy + 1, 4, 1, c);
            gfx_fill_rect(sx - 1, sy + 2, 2, 1, c);
        }
    }
}

// ---- the mission icons (16 x 16 screen px around the centre x, y)
static void draw_icon(int ic, int x, int y, uint16_t ink, uint16_t acc)
{
    switch (ic) {
    case IC_PADDLE:
        gfx_fill_circle(x - 2, y - 2, 5, rgb(176, 112, 60));
        gfx_fill_rect(x + 2, y + 2, 2, 5, ink);
        gfx_fill_circle(x + 5, y - 5, 2, rgb(250, 230, 90));
        break;
    case IC_CAMERA:
        gfx_fill_rect(x - 8, y - 4, 16, 10, ink);
        gfx_fill_rect(x - 3, y - 7, 6, 3, ink);
        gfx_fill_circle(x, y + 1, 3, acc);
        break;
    case IC_BALL:
        gfx_fill_circle(x, y, 6, rgb(250, 220, 70));
        gfx_fill_rect(x - 6, y - 1, 13, 2, rgb(40, 90, 200));
        gfx_fill_rect(x - 1, y - 6, 2, 13, rgb(40, 90, 200));
        break;
    case IC_FISH:
        gfx_fill_ellipse(x - 1, y, 6, 3, rgb(170, 190, 210));
        gfx_fill_rect(x + 5, y - 3, 2, 7, rgb(170, 190, 210));
        gfx_fill_rect(x - 4, y - 1, 1, 1, ink);
        break;
    case IC_GULL:
        gfx_fill_rect(x - 7, y - 3, 4, 2, ink);
        gfx_fill_rect(x - 4, y - 1, 3, 2, ink);
        gfx_fill_rect(x - 1, y, 2, 2, ink);
        gfx_fill_rect(x + 1, y - 1, 3, 2, ink);
        gfx_fill_rect(x + 4, y - 3, 4, 2, ink);
        gfx_fill_rect(x - 3, y + 3, 7, 3, rgb(240, 190, 60));
        break;
    case IC_STONE:
        gfx_fill_ellipse(x - 2, y + 3, 5, 2, rgb(150, 150, 160));
        gfx_ring(x + 3, y - 2, 5, 4, acc);
        break;
    case IC_COCO:
        gfx_fill_circle(x, y + 1, 6, rgb(90, 150, 60));
        gfx_fill_rect(x + 1, y - 8, 2, 6, rgb(240, 120, 160));
        break;
    case IC_STAR:
        gfx_fill_rect(x - 1, y - 6, 3, 13, acc);
        gfx_fill_rect(x - 6, y - 1, 13, 3, acc);
        gfx_fill_rect(x - 2, y - 2, 5, 5, rgb(255, 255, 255));
        break;
    case IC_TOWER:
        gfx_fill_rect(x - 6, y + 3, 12, 4, rgb(210, 50, 50));
        gfx_fill_rect(x - 4, y - 2, 8, 4, rgb(210, 50, 50));
        gfx_fill_rect(x - 2, y - 6, 4, 3, rgb(210, 50, 50));
        gfx_fill_rect(x - 1, y - 8, 2, 2, rgb(240, 200, 160));
        break;
    case IC_CHAIR:
        gfx_fill_rect(x - 6, y - 6, 2, 8, rgb(50, 120, 220));
        gfx_fill_rect(x - 6, y, 11, 2, rgb(50, 120, 220));
        gfx_fill_rect(x - 5, y + 2, 2, 5, rgb(50, 120, 220));
        gfx_fill_rect(x + 3, y + 2, 2, 5, rgb(50, 120, 220));
        break;
    default:
        gfx_fill_circle(x, y, 5, acc);
        break;
    }
}

// ---- the glow of an offer: an additive halo, a pulsing border, a bob, an arrow and a sparkle
static void add_px(int x, int y, float r, float g, float b, float a)
{
    if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H) {
        return;
    }
    uint16_t *p = g_fb + (size_t)y * SCR_W + x;
    float R, G, Bc;
    from565(swap16(*p), &R, &G, &Bc);
    *p = swap16(to565(fminf(255, R + r * a), fminf(255, G + g * a), fminf(255, Bc + b * a)));
}

// the accent colour of the offers: a warm gold in the day, a cyan white at dusk and at night
static void offer_accent(float *r, float *g, float *b)
{
    float k = clampf((s_t - 1.2f) / 0.6f, 0, 1);
    *r = lerpf(255, 130, k);
    *g = lerpf(214, 244, k);
    *b = lerpf(80, 255, k);
}

static void glow_box(int x, int y, int w, int h, float breathe)
{
    float r, g, b;
    offer_accent(&r, &g, &b);
    // 3 stepped rings outside the box, each 2 px (hard pixel steps, no blur)
    static const float A[3] = {0.55f, 0.30f, 0.14f};
    for (int ring = 0; ring < 3; ring++) {
        int d = 2 + ring * 2;
        float a = A[ring] * breathe;
        for (int k = 0; k < 2; k++) {
            int o = d + k;
            for (int i = x - o + 2; i < x + w + o - 2; i++) {
                add_px(i, y - o, r, g, b, a);
                add_px(i, y + h - 1 + o, r, g, b, a);
            }
            for (int j = y - o + 2; j < y + h + o - 2; j++) {
                add_px(x - o, j, r, g, b, a);
                add_px(x + w - 1 + o, j, r, g, b, a);
            }
            // the round corners
            add_px(x - o + 1, y - o + 1, r, g, b, a);
            add_px(x + w - 2 + o, y - o + 1, r, g, b, a);
            add_px(x - o + 1, y + h - 2 + o, r, g, b, a);
            add_px(x + w - 2 + o, y + h - 2 + o, r, g, b, a);
        }
    }
}

static void glow_border(int x, int y, int w, int h, float pulse)
{
    float r, g, b;
    offer_accent(&r, &g, &b);
    uint16_t c = rgb((uint8_t)(r * pulse + 255 * (1 - pulse) * 0.3f), (uint8_t)(g * pulse + 255 * (1 - pulse) * 0.3f),
                     (uint8_t)(b * pulse + 255 * (1 - pulse) * 0.3f));
    gfx_fill_rect(x + 1, y, w - 2, 2, c);
    gfx_fill_rect(x + 1, y + h - 2, w - 2, 2, c);
    gfx_fill_rect(x, y + 1, 2, h - 2, c);
    gfx_fill_rect(x + w - 2, y + 1, 2, h - 2, c);
}

static void sparkle(int cx, int cy, int w, int h, float age)
{
    if (age > 0.7f) {
        return;
    }
    float r, g, b;
    offer_accent(&r, &g, &b);
    uint16_t c = rgb(255, 255, 255);
    for (int i = 0; i < 8; i++) {
        float a = (float)i / 8.0f * 2 * PI_F + 0.4f;
        float d = 1.05f + age * 0.9f;
        int x = cx + (int)(cosf(a) * ((float)w * 0.5f + 6) * d), y = cy + (int)(sinf(a) * ((float)h * 0.5f + 6) * d);
        int s = age < 0.35f ? 2 : 1;
        gfx_fill_rect(x - s, y, 2 * s + 1, 1, c);
        gfx_fill_rect(x, y - s, 1, 2 * s + 1, c);
        add_px(x, y, r, g, b, 0.5f);
    }
}

// the bubble of a READY offer at the screen point (sx, sy): the icon, the name, TAP TO PLAY,
// and a bar of the time that is left
static void offer_bubble(int sx, int sy, const mission_t *m, float age, float left)
{
    float breathe = 0.6f + 0.4f * (0.5f + 0.5f * sinf(age * 2 * PI_F));
    float pulse = 0.65f + 0.35f * (0.5f + 0.5f * sinf(age * 2 * PI_F * 1.5f));
    int bob = (int)nearbyintf(2.0f * sinf(age * 2 * PI_F * 0.9f));
    const char *l2 = "TAP TO PLAY";
    int sc = fit_sc(m->name, SCR_W - 12 - 38 - (BOARD_ROUND ? 30 : 0));  // (size 2 when the bubble fits)
    int tw = gfx_text_width(m->name, sc), t2 = gfx_text_width(l2, sc);
    int w = 38 + (tw > t2 ? tw : t2), h = sc == 2 ? 40 : 30;
    int x = sx - w / 2, y = sy - h - 12 + bob;
    if (x < 6) {
        x = 6;
    }
    if (x + w > SCR_W - 6) {
        x = SCR_W - 6 - w;
    }
    // under the CHILL bar, and under the banner of a new light phase
    int ymin = s_banner_t > 0 ? BANNER_Y + 20 : HUD_B;
    if (y < ymin) {
        y = ymin;
    }
    if (y + h > SCR_H - 16) {
        y = SCR_H - 16 - h;
    }
#if BOARD_ROUND
    {
        // (the round frame: the bubble in the circle at its rows)
        int hw = rd_half(y, y + h);
        if (x < SCR_W / 2 - hw + 4) {
            x = SCR_W / 2 - hw + 4;
        }
        if (x + w > SCR_W / 2 + hw - 4) {
            x = SCR_W / 2 + hw - 4 - w;
        }
    }
#endif
    float r, g, b;
    offer_accent(&r, &g, &b);
    glow_box(x, y, w, h, breathe);
    gfx_fill_rect(x + 1, y + 1, w - 2, h - 2, rgb(28, 20, 44));
    glow_border(x, y, w, h, pulse);
    uint16_t acc = rgb((uint8_t)r, (uint8_t)g, (uint8_t)b);
    draw_icon(m->icon, x + 13, y + h / 2, rgb(225, 225, 236), acc);
    gfx_text(x + 25, y + (sc == 2 ? 5 : 6), m->name, sc, rgb(255, 255, 255));
    gfx_text(x + 25, y + (sc == 2 ? 21 : 17), l2, sc, acc);
    // the time that is left
    int bw = (int)((float)(w - 8) * clampf(left / READY_S, 0, 1));
    gfx_fill_rect(x + 4, y + h - 4, bw, 1, acc);
    // the arrow down to the place (it bobs)
    int ax = sx < x + 8 ? x + 8 : sx > x + w - 8 ? x + w - 8 : sx;
    int ay = y + h + 3 + (bob > 0 ? 1 : 0);
    if (ay + 6 < SCR_H) {
        for (int i = 0; i < 4; i++) {
            gfx_fill_rect(ax - 4 + i, ay + i, 9 - 2 * i, 1, acc);
        }
    }
    sparkle(x + w / 2, y + h / 2, w, h, age);
}

// the marker at the screen edge: the mission ahead (the right edge) or in the sky (the top)
static void offer_marker(const mission_t *m, float dist_m, bool top, float age)
{
    float breathe = 0.6f + 0.4f * (0.5f + 0.5f * sinf(age * 2 * PI_F));
    float pulse = 0.65f + 0.35f * (0.5f + 0.5f * sinf(age * 2 * PI_F * 1.5f));
    char b[48];
    if (dist_m > 0) {
        snprintf(b, sizeof(b), "%s %d M", m->name, (int)dist_m);
    } else {
        snprintf(b, sizeof(b), "%s", m->name);
    }
    int sc = fit_sc(b, SCR_W - 34 - (BOARD_ROUND ? 40 : 24));
    int tw = gfx_text_width(b, sc);
    int w = tw + 34, h = sc == 2 ? 24 : 20;
    int nudge = (int)nearbyintf(3.0f * sinf(age * 2 * PI_F * 0.9f));
    int x = top ? (SCR_W - w) / 2 : SCR_W - w - (BOARD_ROUND ? 40 : 12) + nudge;  // (the Watcher: inside its circle)
    int y = top ? 6 + nudge / 2 : (BOARD_BAR_SCREEN ? 22 : HUD_B);
    if (top && !BOARD_BAR_SCREEN) {
        y = HUD_B + nudge / 2;  // (under the CHILL bar)
    }
    if (top && s_banner_t > 0) {
        y = BANNER_Y + 24;
    }
#if BOARD_ROUND
    if (!top) {
        x = SCR_W / 2 + rd_half(y, y + h) - w - 10 + nudge;  // (the round frame: at the right arc of the circle)
    }
#endif
    float r, g, bl;
    offer_accent(&r, &g, &bl);
    uint16_t acc = rgb((uint8_t)r, (uint8_t)g, (uint8_t)bl);
    glow_box(x, y, w, h, breathe);
    gfx_fill_rect(x + 1, y + 1, w - 2, h - 2, rgb(28, 20, 44));
    glow_border(x, y, w, h, pulse);
    draw_icon(m->icon, x + 12, y + h / 2, rgb(225, 225, 236), acc);
    gfx_text(x + 24, y + (h - 7 * sc) / 2, b, sc, rgb(255, 255, 255));
    // the chevron to the side of the place
    if (!top) {
        int cx = x + w + 3, cy = y + h / 2;
        for (int i = 0; i < 4; i++) {
            gfx_fill_rect(cx + i, cy - 3 + i, 1, 7 - 2 * i, acc);
        }
    } else {
        int cx = x + w / 2, cy = y + h + 2;
        for (int i = 0; i < 4; i++) {
            gfx_fill_rect(cx - 3 + i, cy + i, 7 - 2 * i, 1, acc);
        }
    }
    sparkle(x + w / 2, y + h / 2, w, h, age);
}

// the screen point of the offer in the 3D views (false: behind the camera)
static bool offer_screen3(const mission_t *m, int *sx, int *sy)
{
    float ar, X;
    int sand;
    if (place_world(&ar, &X, &sand)) {
        return scr3(ar, X, 3.6f, sx, sy);
    }
    if (m->place == PL_SUN) {
        scr3_sky(s_3sun, fmaxf(4, sun_alt(s_t)) + 12, sx, sy);
    } else {
        *sx = SCR_W * 55 / 100;
        *sy = 28;
    }
    return true;
}

static void draw_offer(void)
{
    if (s_of == OF_NONE || s_state != ST_RIDE || s_tr) {
        return;
    }
    const mission_t *m = &MISSION[s_of_m];
    float x, y;
    offer_point(&x, &y);
    int sx = (int)scr_x(x), sy = (int)scr_y(y);
    bool vis = true;
    if (s_view != V_SIDE) {
        vis = offer_screen3(m, &sx, &sy);
    }
    bool sky = m->place == PL_SUN || m->place == PL_SKY;
    bool on_screen = vis && sx > 16 && sx < SCR_W - 16 && sy > 8 && sy < SCR_H - 8;
    float dist = (x - RIDER_X) / PX_PER_M * (m->place == PL_SAND ? 2.0f : 1.0f);
    if (s_of == OF_READY) {
        if (on_screen || sky) {
            if (sky && !on_screen) {
                sx = SCR_W / 2, sy = SCR_H / 3 + 30;
            }
            offer_bubble(sx, sy, m, s_of_t, READY_S - s_of_t);
        } else {
            offer_marker(m, fmaxf(0, dist), false, s_of_t);
        }
    } else {
        offer_marker(m, sky ? 0 : fmaxf(0, dist), sky, s_of_t);
    }
}

static void draw_hud(void)
{
    if (s_state != ST_RIDE && s_state != ST_END) {
        return;
    }
    if (s_state == ST_RIDE && s_tr == 0) {
        // CHILL: a wave and a bar
        // (size 2; the round frame: size 1 at the top of the circle)
        int x = BOARD_ROUND ? SCR_W / 2 - 46 : 6, y = BOARD_ROUND ? 16 : 5;
        const int ts = BOARD_ROUND ? 1 : 2, rh = 8 * ts, bh = 7 + 3 * (ts - 1);
        uint16_t ink = rgb(255, 240, 220);
        text_sh(x, y, "CHILL", ts, ink);
        int bw = 54, bx = x + gfx_text_width("SPEED", ts) + 4;
        gfx_fill_rect(bx - 1, y, bw + 2, bh, rgb(30, 22, 44));
        int f = (int)(s_chill * (float)bw / 100.0f);
        uint16_t c = s_chill > 66 ? rgb(120, 230, 170) : s_chill > 33 ? rgb(255, 200, 90) : rgb(255, 110, 90);
        gfx_fill_rect(bx, y + 1, f, bh - 2, c);
        // SPEED: a bar with a mark at the cruise speed (the tilt shows here at once)
        text_sh(x, y + rh + 2, "SPEED", ts, ink);
        gfx_fill_rect(bx - 1, y + rh + 2, bw + 2, bh, rgb(30, 22, 44));
        float vlo = PV[s_pt][1], vhi = PV[s_pt][2];
        int fs = (int)((s_v - vlo) / (vhi - vlo) * (float)bw);
        gfx_fill_rect(bx, y + rh + 3, fs < 0 ? 0 : fs > bw ? bw : fs, bh - 2, rgb(120, 200, 255));
        gfx_fill_rect(bx + (int)((PV[s_pt][0] - vlo) / (vhi - vlo) * (float)bw), y + rh + 2, 1, bh, rgb(255, 255, 255));
        draw_offer();
    }
    if (s_banner_t > 0 && s_state == ST_RIDE && s_tr == 0) {
        // (the round frame: the size that fits the circle at the row)
        text_center_sh(BANNER_Y, s_banner, BOARD_ROUND ? fit_sc(s_banner, FIT_W - 40) : 2, rgb(255, 236, 200));
    }
    if (s_msg_t > 0 && s_state == ST_RIDE && s_tr == 0) {
        text_fit_sh(BANNER_Y + 22, s_msg, rgb(255, 255, 255), false);
    }
    if (s_demo && ((int)(s_anim_t * 1.5f) & 1)) {
        const char *d = "DEMO - TAP TO END";
        if (BOARD_ROUND) {
            text_sh((SCR_W - gfx_text_width(d, 1)) / 2, SCR_H - 36, d, 1, rgb(255, 214, 140));
        } else if (BOARD_BAR_SCREEN) {
            text_sh(SCR_W - gfx_text_width(d, 2) - 8, 5, d, 2, rgb(255, 214, 140));
        } else {
            text_center_sh(SCR_H - 22, d, 2, rgb(255, 214, 140));  // (the square frame: the CHILL bar is at the top)
        }
    }
}

// the result card of a mission: the photo (FRAME), the result line, the stars
static void draw_stars(int cx, int y, int g)
{
    for (int i = 0; i < 3; i++) {
        int x = cx - 24 + i * 24;
        uint16_t c = i < g ? rgb(255, 214, 90) : rgb(80, 70, 100);
        gfx_fill_rect(x - 1, y - 6, 3, 13, c);
        gfx_fill_rect(x - 6, y - 1, 13, 3, c);
        gfx_fill_rect(x - 3, y - 3, 7, 7, c);
    }
}

static void draw_card(void)
{
    if (s_card_t <= 0) {
        return;
    }
    if (engine() == EN_FRAME && s_f_shot_t > 0) {
        gfx_fill(rgb(255, 255, 255));
        return;
    }
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
    int y = BOARD_BAR_SCREEN ? 14 : 30;
    if (engine() == EN_FRAME && s_photo_ok && s_photo_mission == s_mission) {
        int pw = s_photo_w * 2, ph = s_photo_h * 2;
        if (BOARD_BAR_SCREEN) {
            pw = s_photo_w, ph = s_photo_h;  // the bar screen: 1:1, room for the text
        }
        int px = (SCR_W - pw) / 2, py = y;
        gfx_fill_rect(px - 5, py - 5, pw + 10, ph + 10, rgb(250, 246, 236));
        int k = pw / s_photo_w;
        for (int r = 0; r < ph; r++) {
            uint16_t *d = g_fb + (size_t)(py + r) * SCR_W + px;
            const uint16_t *s = s_photo + (r / k) * s_photo_w;
            for (int i = 0; i < pw; i++) {
                d[i] = s[i / k];
            }
        }
        y = py + ph + 10;
    } else {
        y += BOARD_BAR_SCREEN ? 20 : 50;
    }
    text_center_sh(y, s_result, BOARD_BAR_SCREEN ? 1 : 2, s_grade == 3 ? rgb(150, 255, 170) : rgb(255, 236, 200));
    draw_stars(SCR_W / 2, y + (BOARD_BAR_SCREEN ? 22 : 34), s_grade);
}

static void mission_hud(void)
{
    if (s_card_t > 0) {
        draw_card();
        return;
    }
    switch (engine()) {
    case EN_RALLY:
        rally_hud();
        break;
    case EN_FRAME:
        frame_hud();
        break;
    case EN_FISH:
        fish_hud();
        break;
    case EN_SWIPE:
        swipe_hud();
        break;
    case EN_FLICK:
        flick_hud();
        break;
    case EN_SWEEP:
        sweep_hud();
        break;
    default:
        balance_hud();
        break;
    }
}

// ---- the title: the beach, the arrows to change it, TAP TO RIDE
static int s_btn_y, s_btn_h, s_btn_w;

// the title buttons: CONTINUE (when a ride of this beach was saved), RIDE (or NEW RIDE), DEMO, and the switch of
// the difficulty EASY / NORMAL / HARD
enum {
    TB_CONT,
    TB_RIDE,
    TB_DEMO,
    TB_EASY,
    TB_NORMAL,
    TB_HARD,
    TB_N
};
typedef struct {
    int x, y, w, h;
    bool on;
} tbtn_t;

// (for the thumb) the first tap on NEW RIDE with a saved ride: the time of the title (s_sel_t); a second tap
// 0.25-2.5 s later clears the save and starts a new ride
static float s_new_arm = -99;
#define NEW_ARM_S 2.5f
static bool title_cont(void)
{
    return s_has_save && s_save_beach == s_beach;
}
static bool new_armed(void)
{
    float d = s_sel_t - s_new_arm;
    return title_cont() && d >= 0 && d < NEW_ARM_S;
}

static void title_btns(tbtn_t *b)
{
    bool cont = title_cont();
    for (int i = 0; i < TB_N; i++) {
        b[i].on = false;
    }
#if BOARD_BAR_SCREEN
    // one row: CONTINUE (big), DEMO, NEW RIDE (away from CONTINUE), then the switch; 16 px or more between them
    int y = 94, h = 44, x, sw;
    if (cont) {
        x = 12;
        sw = 76;
        b[TB_CONT] = (tbtn_t){x, y - 2, 140, h + 4, true};
        x += 140 + 16;
        b[TB_DEMO] = (tbtn_t){x, y, 80, h, true};
        x += 80 + 16;
        b[TB_RIDE] = (tbtn_t){x, y, 116, h, true};
        x += 116 + 20;
    } else {
        x = 59;
        sw = 80;
        b[TB_RIDE] = (tbtn_t){x, y - 2, 150, h + 4, true};
        x += 150 + 16;
        b[TB_DEMO] = (tbtn_t){x, y, 96, h, true};
        x += 96 + 20;
    }
    for (int i = 0; i < 3; i++) {
        b[TB_EASY + i] = (tbtn_t){x + i * sw, y, sw, h, true};
    }
#elif BOARD_UI_TABLET
    // (the Tab5: the CoreS3 order in the middle of the frame, bigger boxes for the thumb)
    if (cont) {
        b[TB_CONT] = (tbtn_t){200, 116, 240, 56, true};
        b[TB_DEMO] = (tbtn_t){150, 192, 150, 50, true};
        b[TB_RIDE] = (tbtn_t){340, 192, 150, 50, true};
    } else {
        b[TB_RIDE] = (tbtn_t){200, 116, 240, 56, true};
        b[TB_DEMO] = (tbtn_t){230, 192, 180, 50, true};
    }
    for (int i = 0; i < 3; i++) {
        b[TB_EASY + i] = (tbtn_t){185 + i * 90, 264, 90, 48, true};
    }
#elif BOARD_ROUND
    // (the round frame of CRUISE, 233 x 233: CONTINUE (or RIDE) big, the switch under it in the wide middle of the
    // circle, then DEMO and NEW RIDE; the hint line under them)
    // (the numbers are for 233 px: the Watcher frame (206) scales them)
    int c = SCR_W / 2;
    if (cont) {
        b[TB_CONT] = (tbtn_t){c - RS(70), RS(80), RS(140), RS(34), true};
        b[TB_DEMO] = (tbtn_t){c - RS(84), RS(162), RS(80), RS(30), true};
        b[TB_RIDE] = (tbtn_t){c + RS(4), RS(162), RS(80), RS(30), true};
    } else {
        b[TB_RIDE] = (tbtn_t){c - RS(70), RS(80), RS(140), RS(34), true};
        b[TB_DEMO] = (tbtn_t){c - RS(60), RS(162), RS(120), RS(30), true};
    }
    for (int i = 0; i < 3; i++) {
        b[TB_EASY + i] = (tbtn_t){c - RS(108) + i * RS(72), RS(122), RS(72), RS(30), true};
    }
#else
    // (the round Watcher shows this frame zoomed: all of it stays inside the circle)
    // CONTINUE (big); below it DEMO at the left and NEW RIDE at the right (away from the middle of CONTINUE)
    if (cont) {
        b[TB_CONT] = (tbtn_t){60, 82, 200, 44, true};
        b[TB_DEMO] = (tbtn_t){40, 152, 128, 40, true};
        b[TB_RIDE] = (tbtn_t){188, 152, 96, 40, true};
    } else {
        b[TB_RIDE] = (tbtn_t){60, 82, 200, 44, true};
        b[TB_DEMO] = (tbtn_t){90, 152, 140, 40, true};
    }
    for (int i = 0; i < 3; i++) {
        b[TB_EASY + i] = (tbtn_t){52 + i * 72, 198, 72, 36, true};
    }
#endif
}

static int title_btn_at(int x, int y)
{
    tbtn_t b[TB_N];
    title_btns(b);
    // a box that holds the point wins; the margins only when no box holds it (the switch boxes touch each other)
    for (int i = 0; i < TB_N; i++) {
        if (b[i].on && x >= b[i].x && x < b[i].x + b[i].w && y >= b[i].y && y < b[i].y + b[i].h) {
            return i;
        }
    }
    for (int i = 0; i < TB_N; i++) {
        if (b[i].on && x >= b[i].x - 4 && x < b[i].x + b[i].w + 4 && y >= b[i].y - 6 && y < b[i].y + b[i].h + 6) {
            return i;
        }
    }
    return -1;
}

static void draw_title_btns(void)
{
    tbtn_t b[TB_N];
    title_btns(b);
    static const char *const NM[TB_N] = {"CONTINUE", "RIDE", "DEMO", "EASY", "NORMAL", "HARD"};
    const uint16_t BG[TB_N] = {rgb(240, 130, 80), rgb(80, 70, 130), rgb(40, 110, 120), 0, 0, 0};
    for (int i = 0; i < TB_N; i++) {
        if (!b[i].on) {
            continue;
        }
        bool warn = i == TB_RIDE && new_armed();
        const char *t = warn ? "TAP AGAIN" : i == TB_RIDE && b[TB_CONT].on ? "NEW RIDE" : NM[i];
        bool sw = i >= TB_EASY, sel = sw && i - TB_EASY == s_diff;
        // the switch: the chosen difficulty is lit, the others are dark
        uint16_t bg = warn ? rgb(170, 52, 36) : !sw ? BG[i] : sel ? rgb(255, 214, 140) : rgb(46, 38, 66);
        gfx_fill_rect(b[i].x, b[i].y, b[i].w, b[i].h, bg);
        if (warn) {  // the time that is left for the second tap
            int bw = (int)((float)(b[i].w - 12) * (1 - (s_sel_t - s_new_arm) / NEW_ARM_S));
            if (bw > 1) {
                gfx_fill_rect(b[i].x + 6, b[i].y + b[i].h - 5, bw, 2, rgb(255, 236, 200));
            }
        }
        gfx_fill_rect(b[i].x, b[i].y, b[i].w, 1, rgb(255, 236, 200));
        gfx_fill_rect(b[i].x, b[i].y + b[i].h - 1, b[i].w, 1, rgb(255, 236, 200));
        if (sw && i > TB_EASY) {
            gfx_fill_rect(b[i].x, b[i].y, 1, b[i].h, rgb(255, 236, 200));
        }
        int tx = b[i].x + (b[i].w - gfx_text_width(t, 2)) / 2, ty = b[i].y + (b[i].h - 14) / 2;
        if (BOARD_ROUND && !warn && gfx_text_width(t, 2) > b[i].w - 2) {
            // (the round frame: a narrow button: the name of size 1)
            text_sh(b[i].x + (b[i].w - gfx_text_width(t, 1)) / 2, b[i].y + (b[i].h - 7) / 2, t, 1,
                    sel ? rgb(40, 26, 50) : rgb(255, 255, 255));
        } else if (warn && gfx_text_width(t, 2) > b[i].w - 4) {  // (a narrow button: TAP / AGAIN on two lines)
            text_sh(b[i].x + (b[i].w - gfx_text_width("TAP", 2)) / 2, b[i].y + b[i].h / 2 - 17, "TAP", 2,
                    rgb(255, 255, 255));
            text_sh(b[i].x + (b[i].w - gfx_text_width("AGAIN", 2)) / 2, b[i].y + b[i].h / 2 - 1, "AGAIN", 2,
                    rgb(255, 255, 255));
        } else if (sel) {
            gfx_text(tx, ty, t, 2, rgb(40, 26, 50));
        } else {
            text_sh(tx, ty, t, 2, sw ? rgb(220, 206, 236) : rgb(255, 255, 255));
        }
    }
    if (b[TB_EASY].on) {
        gfx_fill_rect(b[TB_EASY].x, b[TB_EASY].y, 1, b[TB_EASY].h, rgb(255, 236, 200));
        gfx_fill_rect(b[TB_HARD].x + b[TB_HARD].w - 1, b[TB_HARD].y, 1, b[TB_HARD].h, rgb(255, 236, 200));
    }
}

static void draw_title(void)
{
    // (the CoreS3 frame: the title of size 5, so that the lines below are size 2)
    int sc = BOARD_BAR_SCREEN ? 5 : ZK ? 7 : BOARD_ROUND ? (SCR_W >= 233 ? 4 : 3) : 5;
    int y = BOARD_BAR_SCREEN ? 14 : ZK ? 16 : BOARD_ROUND ? 22 : 8;  // (the round frame: in the top of the circle)
    text_center_sh(y, "CRUISE", sc, rgb(255, 214, 140));
    char b[64];
    y += 7 * sc + (BOARD_BAR_SCREEN ? 8 : ZK ? 10 : 4);
    const cru_beach_t *sel = &cru_beach[s_beach];
    snprintf(b, sizeof(b), "%s  -  %s", sel->name, sel->place);
    text_center_sh(y, b, BOARD_BAR_SCREEN || ZK ? 2 : fit_sc(b, SCR_W - 8), rgb(255, 240, 220));
    if (ZK) {
        y += 8;  // (the Tab5: the line above is 2 times as high)
    }
    draw_title_btns();
    const bool ask = new_armed();
#if BOARD_BAR_SCREEN
    snprintf(b, sizeof(b), "BEST CHILL %d%%", s_best_chill);
    text_center_sh(y + 20, b, 2, rgb(255, 230, 200));
    const char *h =
            s_imu ? "TURN: STEER  TILT: FASTER  TAP: BELL  HOLD: BRAKE" : "DRAG: STEER  HOLD A SIDE: SPEED  TAP: BELL";
    gfx_darken_rect(0, SCR_H - 24, SCR_W, 24, 1);  // (a dark band: the line is on the bright promenade)
    if (ask) {
        text_fit_sh(SCR_H - 14, "TAP NEW RIDE AGAIN: THE SAVED RIDE GOES", rgb(255, 150, 120), true);
    } else {
        text_fit_sh(SCR_H - 14, h, rgb(255, 230, 200), true);
    }
#elif BOARD_UI_TABLET
    // (the switch is near the bottom: the hint is in the line of BEST CHILL)
    snprintf(b, sizeof(b), "BEST CHILL %d%%  %s", s_best_chill,
             s_imu ? "TURN = STEER  TAP = BELL" : "DRAG = STEER  TAP = BELL");
    if (ask) {
        text_center_sh(y + 12, "TAP AGAIN: THE SAVED RIDE GOES", 1, rgb(255, 150, 120));
    } else {
        text_center_sh(y + 12, b, 1, rgb(255, 230, 200));
    }
#elif BOARD_ROUND
    // the round frame: BEST CHILL (or the question of NEW RIDE) under the place; the hint under the buttons
    snprintf(b, sizeof(b), "BEST CHILL %d%%", s_best_chill);
    text_plate_sh(y + 12, ask ? "TAP AGAIN: THE SAVE GOES" : b, 1, ask ? rgb(255, 150, 120) : rgb(255, 230, 200));
    {
        const char *h = s_imu ? "TURN = STEER  TAP = BELL" : "DRAG = STEER  TAP = BELL";
        if (gfx_text_width(h, 1) + 10 > 2 * rd_half(RS(198), RS(198) + 8)) {
            h = "TAP = BELL";  // (the narrow circle of the Watcher)
        }
        text_plate_sh(RS(198), h, 1, rgb(255, 230, 200));
    }
#else
    // the square frame: BEST CHILL (or the question of NEW RIDE) under the place; the hint between the rows of buttons
    // (size 2 where it fits)
    snprintf(b, sizeof(b), "BEST CHILL %d%%", s_best_chill);
    if (ask) {
        text_fit_sh(y + 15, "TAP AGAIN: THE SAVE GOES", rgb(255, 150, 120), false);
    } else {
        text_fit_sh(y + 15, b, rgb(255, 230, 200), false);
    }
    {
        // (one line between the rows of buttons; near the middle the Watcher circle is wide enough)
        const char *h = s_imu ? "TURN = STEER  TAP = BELL" : "DRAG = STEER  TAP = BELL";
        text_plate_sh(131, h, fit_sc(h, SCR_W - 8), rgb(255, 230, 200));
    }
#endif
}

// ---- the end card: the port of the beach, CHILL, the missions with their stars
// the two buttons of the end cards: the first one (left), MENU (right)
static void end_btns(const char *first)
{
#if BOARD_ROUND
    // (the round frame: the buttons in the circle, a name of size 1 when size 2 is too wide)
    s_btn_y = SCR_H - RS(82);
    s_btn_h = RS(32);
    s_btn_w = RS(86);
#endif
    int gap = 12, x0 = SCR_W / 2 - s_btn_w - gap / 2, x1 = SCR_W / 2 + gap / 2;
    gfx_fill_rect(x0, s_btn_y, s_btn_w, s_btn_h, rgb(240, 130, 80));
    gfx_fill_rect(x1, s_btn_y, s_btn_w, s_btn_h, rgb(80, 70, 130));
    int ts = BOARD_ROUND && gfx_text_width(first, 2) > s_btn_w - 6 ? 1 : 2;
    int ty = BOARD_ROUND ? (s_btn_h - 7 * ts) / 2 : ZK ? 21 : 13, my = BOARD_ROUND ? (s_btn_h - 14) / 2 : ZK ? 21 : 13;
    text_sh(x0 + (s_btn_w - gfx_text_width(first, ts)) / 2, s_btn_y + ty, first, ts, rgb(255, 255, 255));
    text_sh(x1 + (s_btn_w - gfx_text_width("MENU", 2)) / 2, s_btn_y + my, "MENU", 2, rgb(255, 255, 255));
}
// CHILL 0: the fail card, with TRY AGAIN (this beach from its start) and MENU
static void draw_fail(void)
{
    if (s_end_t < 2.0f) {
        if (s_end_t > 0.3f) {
            text_center_sh(BOARD_BAR_SCREEN ? 20 : 30, "TOO MUCH STRESS!", 2, rgb(255, 150, 120));
        }
        return;
    }
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
    text_center_sh(BOARD_BAR_SCREEN ? 16
                   : ZK             ? 50
                                    : 40,
                   "CHILL 0% - WIPED OUT",
                   ZK            ? 3
                   : BOARD_ROUND ? fit_sc("CHILL 0% - WIPED OUT", FIT_W)
                                 : 2,
                   rgb(255, 150, 120));
    char b[64];
    snprintf(b, sizeof(b), "PASSES %d   NEAR %d   HITS %d", s_pass_n, s_near_n, s_hit_n);
    text_center_sh(BOARD_BAR_SCREEN ? 42 : ZK ? 100 : 72, b, ZK ? 2 : fit_sc(b, SCR_W - 8), rgb(255, 240, 220));
#if BOARD_BAR_SCREEN
    text_fit_sh(64, "RIDE AROUND THE PEOPLE AND RING THE BELL. TRY AGAIN!", rgb(255, 240, 220), false);
#elif BOARD_UI_TABLET
    text_center_sh(140, "RIDE AROUND THE PEOPLE AND", 2, rgb(255, 240, 220));
    text_center_sh(164, "RING THE BELL. TRY AGAIN!", 2, rgb(255, 240, 220));
#else
    text_fit_sh(96, "RIDE AROUND THE PEOPLE AND", rgb(255, 240, 220), false);
    text_fit_sh(114, "RING THE BELL. TRY AGAIN!", rgb(255, 240, 220), false);
#endif
#if BOARD_BAR_SCREEN
    s_btn_y = SCR_H - 46;
    s_btn_h = 40;
    s_btn_w = 200;
#elif BOARD_UI_TABLET
    s_btn_y = SCR_H - 84;
    s_btn_h = 56;
    s_btn_w = 200;
#else
    // (higher and narrower: on the round Watcher the corners of wide buttons are out of the circle)
    s_btn_y = SCR_H - 72;
    s_btn_h = 42;
    s_btn_w = 124;
#endif
    end_btns("TRY AGAIN");
}

static void draw_end(void)
{
    if (s_failed) {
        draw_fail();
        return;
    }
    if (s_end_t < 2.5f) {
        if (s_end_t > 0.4f) {
            text_center_sh(BOARD_BAR_SCREEN ? 20 : 30, B->night,
                           BOARD_BAR_SCREEN || ZK ? 2 : fit_sc(B->night, SCR_W - 8), rgb(255, 236, 200));
        }
        return;
    }
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
    char b[64];
    int avg = (int)(s_chill_n > 0 ? s_chill_sum / s_chill_n : s_chill);
    uint16_t ink = rgb(255, 240, 220), hi = rgb(255, 214, 140);
#if BOARD_BAR_SCREEN
    text_sh(16, 8, B->port, 2, hi);
    static const char *const DN[DIFF_N] = {"EASY", "NORMAL", "HARD"};
    snprintf(b, sizeof(b), "CHILL %d%%   BEST %d%%   PASSES %d   NEAR %d   HITS %d   %s", avg, s_best_chill, s_pass_n,
             s_near_n, s_hit_n, DN[s_demo ? DIFF_NORMAL : s_diff]);
    text_sh(16, 30, b, 1, ink);
    int y = 44, x = 16, col = 0;
#elif BOARD_UI_TABLET
    text_center_sh(14, B->port, 3, hi);
    static const char *const DN[DIFF_N] = {"EASY", "NORMAL", "HARD"};
    snprintf(b, sizeof(b), "CHILL %d%%  BEST %d%%  %s", avg, s_best_chill, DN[s_demo ? DIFF_NORMAL : s_diff]);
    text_center_sh(48, b, 2, ink);
    snprintf(b, sizeof(b), "PASSES %d  NEAR %d  HITS %d", s_pass_n, s_near_n, s_hit_n);
    text_center_sh(70, b, 2, ink);
    int y = 104, x = 40, col = 0;
#else
    const int ry = BOARD_ROUND ? 16 : 0;  // (the round frame: down into the circle)
    text_center_sh(8 + ry, B->port, BOARD_ROUND ? fit_sc(B->port, FIT_W - 40) : 2, hi);
    static const char *const DN[DIFF_N] = {"EASY", "NORMAL", "HARD"};
    snprintf(b, sizeof(b), "CHILL %d%%  BEST %d%%  %s", avg, s_best_chill, DN[s_demo ? DIFF_NORMAL : s_diff]);
    text_center_sh(28 + ry, b, 1, ink);
    snprintf(b, sizeof(b), "PASSES %d  NEAR %d  HITS %d", s_pass_n, s_near_n, s_hit_n);
    text_center_sh(40 + ry, b, 1, ink);
    int y = 56 + ry, x = BOARD_ROUND ? 22 : 24, col = 0;  // (x 24: inside the circle of the Watcher)
#endif
    // the missions of this ride (the played ones first, then the offered ones; 6 at most): the stars
    // of the best result
    int shown = 0;
    for (int i = 0; i < 2 * N_PLAN && shown < 6; i++) {
        int m = s_plan[i % N_PLAN];
        bool played = s_results[m] >= 0;
        if (i < N_PLAN ? !played : (played || s_offers[m] == 0)) {
            continue;
        }
        shown++;
        int g = s_results[m];
        snprintf(b, sizeof(b), "%s", MISSION[m].name);
        int cx = x + col * (BOARD_BAR_SCREEN ? 200 : 150);
        const int ts = ZK ? 2 : 1;  // (the Tab5: the lines 2 times as big)
        text_sh(cx, y, b, ts, g >= 0 ? ink : rgb(150, 140, 170));
        for (int k = 0; k < 3; k++) {
            uint16_t c = k < g ? rgb(255, 214, 90) : rgb(80, 70, 100);
            int sx = cx + gfx_text_width(b, ts) + 8 + k * 9 * ts;
            gfx_fill_rect(sx, y, 7 * ts, 7 * ts, c);
        }
        if (++col >= (BOARD_BAR_SCREEN ? 2 : 1)) {
            col = 0, y += 12 * ts;  // (square: one column, for the long names)
        }
    }
    if (s_photo_ok) {
#if BOARD_BAR_SCREEN
        int px = SCR_W - s_photo_w - 20, py = 12;
#elif BOARD_UI_TABLET
        int px = SCR_W - s_photo_w - 40, py = 108;
#elif BOARD_ROUND
        int px = SCR_W / 2 + 14, py = 74;  // (the round frame: right of the middle, over the buttons)
#else
        int px = SCR_W - s_photo_w / 2 - 14, py = 100;
#endif
        int k = BOARD_BAR_SCREEN || ZK ? 1 : 2;
        int pw = s_photo_w / k, ph = s_photo_h / k;
        gfx_fill_rect(px - 3, py - 3, pw + 6, ph + 6, rgb(250, 246, 236));
        for (int r = 0; r < ph; r++) {
            uint16_t *d = g_fb + (size_t)(py + r) * SCR_W + px;
            const uint16_t *s = s_photo + (size_t)(r * k) * (size_t)s_photo_w;
            for (int i = 0; i < pw; i++) {
                d[i] = s[i * k];
            }
        }
    }
#if BOARD_BAR_SCREEN
    s_btn_y = SCR_H - 46;
    s_btn_h = 40;
    s_btn_w = 200;
#elif BOARD_UI_TABLET
    s_btn_y = SCR_H - 84;
    s_btn_h = 56;
    s_btn_w = 200;
#else
    // (higher and narrower: on the round Watcher the corners of wide buttons are out of the circle)
    s_btn_y = SCR_H - 72;
    s_btn_h = 42;
    s_btn_w = 124;
#endif
    // the buttons: RIDE AGAIN (left: the missions come in a new order), MENU (right)
    end_btns("RIDE AGAIN");
}

// ---------------------------------------------------------------- the app

static void set_beach(int b)
{
    // (B changes in load_art(): the table must match the art that is in memory)
    s_beach = (b % CRU_BEACHES + CRU_BEACHES) % CRU_BEACHES;
    char key[12];
    snprintf(key, sizeof(key), "cru_c%d", s_beach);
    s_best_chill = (int)store_get(key, 0);
}

#if BOARD_UI_TABLET
// ---- the Tab5: the frame of the missions (the CoreS3 layout, 320 x 240), shown 1.5 times as big (480 x 360) in the
// middle of the screen. The 80 px at each side show the first and the last column of each row, darker (more of the
// sky, the sea and the sand; no black bands).
#define T5_VW 320
#define T5_VH 240
#define T5_X0 80             // the left edge of the mission frame on the screen
static uint16_t *s_vfb;      // the mission frame (PSRAM)
static uint16_t *s_t5_real;  // the screen frame while the mission frame is in use
// the frame for the code that follows: the mission frame (true) or the screen (false)
static void t5_dims(bool mission)
{
    s_scr_w = mission ? T5_VW : 640;
    s_scr_h = mission ? T5_VH : 360;
}
// start to draw into the mission frame; copy = it starts as the screen picture now (for a dissolve). false = no memory
static bool t5_begin(bool copy)
{
    if (!s_vfb) {
        s_vfb = heap_caps_malloc((size_t)T5_VW * T5_VH * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!s_vfb) {
        return false;
    }
    if (copy) {
        for (int y = 0; y < T5_VH; y++) {
            const uint16_t *src = g_fb + (size_t)(y * 3 / 2) * gfx_w + T5_X0;
            uint16_t *dst = s_vfb + (size_t)y * T5_VW;
            for (int x = 0; x < T5_VW; x++) {
                dst[x] = src[x * 3 / 2];
            }
        }
    }
    s_t5_real = g_fb;
    g_fb = s_vfb;
    gfx_w = T5_VW;
    gfx_h = T5_VH;
    gfx_clip_reset();
    t5_dims(true);
    return true;
}
// a colour at k / 256 of its light (the LCD byte order)
static inline uint16_t t5_dim(uint16_t p, int k)
{
    uint16_t v = (uint16_t)((p >> 8) | (p << 8));
    int r = ((v >> 11) & 31) * k >> 8, g = ((v >> 5) & 63) * k >> 8, b = (v & 31) * k >> 8;
    v = (uint16_t)((r << 11) | (g << 5) | b);
    return (uint16_t)((v >> 8) | (v << 8));
}
// put the mission frame on the screen (1.5x: the source pixels 2 and 3 of each 3 screen pixels are the same)
static void t5_show(void)
{
    g_fb = s_t5_real;
    gfx_w = 640;
    gfx_h = 360;
    gfx_clip_reset();
    t5_dims(false);
    uint16_t row[640];
    for (int y = 0; y < 360; y++) {
        const uint16_t *src = s_vfb + (size_t)(y * 2 / 3) * T5_VW;
        for (int x = 0; x < 480; x++) {
            row[T5_X0 + x] = src[x * 2 / 3];
        }
        uint16_t l = t5_dim(src[0], 150), r = t5_dim(src[T5_VW - 1], 150);
        for (int x = 0; x < T5_X0; x++) {
            row[x] = l, row[640 - 1 - x] = r;
        }
        memcpy(g_fb + (size_t)y * 640, row, sizeof row);
    }
}
#endif

#if BOARD_ROUND
// ---- the round panels: CRUISE draws its square frame at half the size of the panel (s_crr: 233 x 233 on the 1.75C),
// rndo_out() doubles it into the circle. A mission draws the CoreS3 layout (320 x 240) into its own frame (s_mfb), and
// rd_show() puts it RD_K times as big in the middle of the circle (its corners on the circle); the rows above and below
// it and the columns at its sides repeat its edge pixels, darker (more of the sky and the sand; no black bands).
#include "rndout/rndout.h"
static rndo_t s_crr;
#define RD_MW 320
#define RD_MH 240
static uint16_t *s_mfb;                             // the mission frame (PSRAM)
static int16_t s_mcol[RNDO_MAX], s_mrow[RNDO_MAX];  // each column (row) of the panel: its column (row) of the mission
static int s_md;                                    // the panel size of the tables, 0: none yet
static int s_mx0, s_my0, s_mw, s_mh;                // the place of the mission frame in the panel
// the frame for the code that follows: the mission frame (true) or the square frame (false)
static void rd_dims(bool mission)
{
    if (s_crnd) {
        s_scr_w = mission ? RD_MW : s_crr.s;
        s_scr_h = mission ? RD_MH : s_crr.s;
    }
}
// a colour at k / 256 of its light (the LCD byte order)
static inline uint16_t rd_dim(uint16_t p, int k)
{
    uint16_t v = (uint16_t)((p >> 8) | (p << 8));
    int r = ((v >> 11) & 31) * k >> 8, g = ((v >> 5) & 63) * k >> 8, b = (v & 31) * k >> 8;
    v = (uint16_t)((r << 11) | (g << 5) | b);
    return (uint16_t)((v >> 8) | (v << 8));
}
static void rd_tables(int d)
{
    // the mission frame 1.41 times as big on the 1.75C (452 x 339): as wide as the circle, its corners out of the circle
    // (only the sky and the sand are there; the lines of the missions are near the middle), small bands above and below
    float k = (float)d / 330.0f;
    s_mw = (int)(RD_MW * k);
    s_mh = (int)(RD_MH * k);
    s_mx0 = (d - s_mw) / 2;
    s_my0 = (d - s_mh) / 2;
    for (int i = 0; i < d; i++) {
        int c = (int)((i - s_mx0) / k), r = (int)((i - s_my0) / k);
        s_mcol[i] = (int16_t)(c < 0 ? 0 : c >= RD_MW ? RD_MW - 1 : c);
        s_mrow[i] = (int16_t)(r < 0 ? 0 : r >= RD_MH ? RD_MH - 1 : r);
    }
    s_md = d;
}
// the mission frame into the circle of the panel (g_fb, gfx_w x gfx_h)
static void rd_show(void)
{
    int d = gfx_w < RNDO_MAX ? gfx_w : RNDO_MAX;
    if (d != s_md) {
        rd_tables(d);
    }
    float r = d * 0.5f + 1;
    for (int y = 0; y < d; y++) {
        float dy = y + 0.5f - d * 0.5f, hh = r * r - dy * dy;
        int hw = hh > 0 ? (int)sqrtf(hh) + 1 : 0, x0 = d / 2 - hw, x1 = d / 2 + hw;
        x0 = x0 < 0 ? 0 : x0;
        x1 = x1 > d ? d : x1;
        const uint16_t *src = s_mfb + (size_t)s_mrow[y] * RD_MW;
        uint16_t *dst = g_fb + (size_t)y * gfx_w;
        bool band = y < s_my0 || y >= s_my0 + s_mh;  // (above or below the frame: darker)
        for (int x = x0; x < x1; x++) {
            uint16_t v = src[s_mcol[x]];
            dst[x] = band || x < s_mx0 || x >= s_mx0 + s_mw ? rd_dim(v, 150) : v;
        }
    }
}
// a point of the panel to a point of the mission frame
static void rd_point(int *x, int *y)
{
    if (s_md > 0 && s_mw > 0 && s_mh > 0) {
        int mx = (*x - s_mx0) * RD_MW / s_mw, my = (*y - s_my0) * RD_MH / s_mh;
        *x = mx < 0 ? 0 : mx >= RD_MW ? RD_MW - 1 : mx;
        *y = my < 0 ? 0 : my >= RD_MH ? RD_MH - 1 : my;
    }
}
// the mission frame is on the screen now (a mission, or the change into a mission)
static bool rd_mission_now(void)
{
    return s_state == ST_MISSION || (s_state == ST_RIDE && s_tr == 1 && s_tr_t > 0.7f);
}
#endif

static void cruise_enter(int64_t now)
{
    s_quest = false;
    s_last = now;
    midi_bg_init(CRUISE_TRACKS, CRUISE_TRACK_COUNT, MUSIC_VOICES);
    s_mus_on = false;
    s_mus_wait = -1;
    s_imu = (app_board_caps() & APP_NEEDS_IMU) != 0;
    s_rng = esp_random() | 1;
    set_beach((int)store_get("cru_beach", 0));
    s_diff = (int)store_get("cru_diff", DIFF_NORMAL);
    if (s_diff < 0 || s_diff >= DIFF_N) {
        s_diff = DIFF_NORMAL;
    }
    // a saved ride: its beach, and CONTINUE on the title
    int sv = (int)store_get("cru_sv", 0) - SAVE_V;
    s_has_save = sv > 0 && sv <= CRU_BEACHES;
    s_save_beach = sv - 1;
    if (s_has_save) {
        set_beach(sv - 1);
    }
#ifdef ESP_PLATFORM
    int64_t t0 = esp_timer_get_time();
#endif
    load_art();
    two_cores_start();
    if (!s_snap && !s_side_only) {
        s_snap = heap_caps_malloc((size_t)SCR_W * SCR_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!s_snap && !s_side_only) {
        ESP_LOGW(TAG, "no memory for the dissolve picture (the dissolve draws two views)");
    }
    s_snap_ok = false;
#ifdef ESP_PLATFORM
    ESP_LOGI(TAG, "art of %s: %u bytes inflated in %d ms", B->name, (unsigned)B->blob_len,
             (int)((esp_timer_get_time() - t0) / 1000));
#endif
    reset_ride();
    s_state = ST_TITLE;
    s_anim_t = 0;
    s_sel_t = 0;
    s_new_arm = -99;
    cam_set(ZW1 + ZK, (float)CRU_VIEW_W * 0.5f, 0);
    s_shot = SH_WIDE;
    s_shot_len = 1e9f;
    s_down = s_brake = false;
    s_hold_side = 0;
    if (s_blob_ok) {
        make_palettes(0.15f, 0);
    }
}

static void cruise_leave(void)
{
    if ((s_state == ST_RIDE || s_state == ST_MISSION) && !s_demo && !s_quest && s_ride > 5 && s_ride < RIDE_S - 5) {
        save_ride();
    }
    music_reset();
    two_cores_stop();
    free_spans();
    lod_free();
    heap_caps_free(s_snap);
    s_snap = NULL;
    s_snap_ok = false;
    s_view = V_SIDE;
    s_view_from = -1;
    heap_caps_free(s_blob);
    s_blob = NULL;
    s_blob_ok = false;
    s_blob_beach = -1;
    heap_caps_free(s_photo);
    s_photo = NULL;
    s_photo_ok = false;
#if BOARD_UI_TABLET
    heap_caps_free(s_vfb);
    s_vfb = NULL;
#endif
}

// ---------------------------------------------------------------- the log and the self-test

static int s_tel_frames;  // frames drawn since the last log line
#ifdef ESP_PLATFORM
static float s_tel_t;

// One line each second while a ride goes on: the beach, the phase, the shot, the zoom, the frame
// rate, CHILL, the mission offer and the music (the piece, the bar, its voices, the load).
static void telemetry(float rdt)
{
    s_tel_t += rdt;
    if (s_tel_t < 1.0f) {
        return;
    }
    if (s_state != ST_TITLE) {
        static const char *const SH[SH_N] = {"WIDE", "RIDE",  "LEAD", "CLOSE",  "EVENT", "HEAD",
                                             "CALM", "PUNCH", "PUSH", "REVEAL", "SKY",   "CROWD"};
        static const char *const STN[] = {"TITLE", "RIDE", "MISSION", "END"};
        midi_bg_state_t m;
        midi_bg_state(&m);
        const char *what = s_state == ST_MISSION ? MISSION[s_mission].name : SH[s_shot];
        const char *mis = s_of != OF_NONE ? MISSION[s_of_m].name : "-";
        static const char *const VN[V_N] = {"SIDE", "BACK"};
        static const char *const S3N[S3_N] = {"CHASE", "HIGH", "LOW", "WIDE", "SWING"};
        if (s_view != V_SIDE && s_state == ST_RIDE) {
            what = S3N[s_shot3];
        }
        ESP_LOGI(TAG,
                 "%s t %.2f lv %.1f %s %s %s%s z %.2f %.1f fps (draw %d us, 3d rows %d us) chill %d | offer %s %s next "
                 "%.0f s (%d offered, %d played, %d missed) "
                 "| music %s bar %d voices %d audio %d%% | int %u",
                 B->name, (double)s_t, (double)level_now(), STN[s_state], VN[s_view], s_auto_on ? "AUTO " : "", what,
                 (double)(s_view == V_SIDE ? s_cam.z : s_c3.f / V3_F), (double)(s_tel_frames / s_tel_t),
                 s_prof_n ? (int)(s_prof_us / s_prof_n) : 0, s_prof3_n ? (int)(s_prof3_rows / s_prof3_n) : 0,
                 (int)s_chill, mis, s_last_mis_state, (double)(s_next_offer - s_ride), s_mis_offer_n, s_mis_done_n,
                 s_mis_missed_n, m.track >= 0 ? m.name : "-", m.bar, m.voices, audio_load(),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    }
    s_tel_t = 0;
    s_tel_frames = 0;
    s_prof_us = 0;
    s_prof_n = 0;
    s_prof3_rows = 0;
    s_prof3_n = 0;
}
#endif

// 1: the self-test bench of the views runs in each ride also without the self-test (a speed test)
#ifndef CRUISE_BENCH
#define CRUISE_BENCH 0
#endif

#if (defined(CONFIG_TFN_SELFTEST) && CONFIG_TFN_SELFTEST) || CRUISE_BENCH
// The self-test (24 s in CRUISE, see main.c): after the drone shot, each shot and two missions of
// the beach, so the log lines show the frame rate of each.
static float s_bench_t;

static void selftest_bench(float rdt)
{
    if (s_state == ST_TITLE) {
        s_bench_t = 0;
        return;
    }
    float t0 = s_bench_t;
    s_bench_t += rdt;
#define AT(x) (t0 < (x) && s_bench_t >= (x))
    // about 11 s behind the bike (two or three 3D shots and a punch-in), so the 1-second log lines
    // show the view (the first second of a view has its dissolve)
    if (AT(3.0f)) {
        shot(SH_RIDE, 100);
    }
    if (AT(4.5f)) {
        view_set(V_BACK, true);
    }
    if (AT(10.0f)) {
        punch3();
    }
    if (AT(15.5f)) {
        view_set(V_SIDE, true);
    }
    if (AT(16.2f)) {
        shot(SH_CLOSE, 100);
    }
    if (AT(16.3f)) {
        s_ev_x = RIDER_X + 10;
        s_ev_y = s_ry - 10;
        shot(SH_EVENT, 100);
    }
    if (AT(17.0f)) {
        start_mission(s_plan[0]);
    }
    if (AT(20.0f) && s_state == ST_MISSION && s_tr == 0) {
        end_mission();
    }
    if (AT(20.5f)) {
        start_mission(MI_STAR);
    }
    if (AT(23.5f) && s_state == ST_MISSION && s_tr == 0) {
        end_mission();
    }
#undef AT
}
#endif

static void mission_input(const input_event_t *ev)
{
    if (s_card_t > 0) {
        return;
    }
    switch (engine()) {
    case EN_RALLY:
        rally_input(ev);
        break;
    case EN_FRAME:
        frame_input(ev);
        break;
    case EN_FISH:
        fish_input(ev);
        break;
    case EN_SWIPE:
        swipe_input(ev);
        break;
    case EN_FLICK:
        flick_input(ev);
        break;
    case EN_SWEEP:
        sweep_input(ev);
        break;
    default:
        balance_input(ev);
        break;
    }
}

static void mission_update(float dt)
{
    if (s_card_t > 0) {
        s_card_t += dt;
        if (s_f_shot_t > 0) {
            s_f_shot_t -= dt;
        }
        if (s_card_t > CARD_S) {
            end_mission();
        }
        return;
    }
    s_mis_t += dt;
    switch (engine()) {
    case EN_RALLY:
        rally_update(dt);
        break;
    case EN_FRAME:
        frame_update(dt);
        break;
    case EN_FISH:
        fish_update(dt);
        break;
    case EN_SWIPE:
        swipe_update(dt);
        break;
    case EN_FLICK:
        flick_update(dt);
        break;
    case EN_SWEEP:
        sweep_update(dt);
        break;
    default:
        balance_update(dt);
        break;
    }
    // a mission ends by itself at the latest after 60 s (no input)
    if (s_mis_t > 60 && s_card_t <= 0) {
        mission_result(0, "TIME IS UP");
    }
}

// back to the title (the end of the demo)
static void to_title(void)
{
    diff_load();
    music_reset();
    s_mus_on = false;
    s_mus_wait = -1;
    reset_ride();
    s_state = ST_TITLE;
    s_sel_t = 0;
    s_new_arm = -99;
    cam_set(ZW1 + ZK, (float)CRU_VIEW_W * 0.5f, 0);
    s_shot = SH_WIDE;
    s_shot_len = 1e9f;
    s_down = s_brake = false;
    s_hold_side = 0;
}

// CONTINUE: the saved ride, from its time (the people and the light of that time)
static void continue_ride(void)
{
    start_ride();
    if (s_state != ST_RIDE) {
        return;
    }
    s_ride = clampf((float)store_get("cru_sr", 0) / 10.0f, 0, RIDE_S - 10);
    s_t = clampf(4.0f * s_ride / RIDE_S, 0, 4);
    uint32_t c = store_get("cru_sc", 600);
    s_chill = clampf((float)(c & 0xFFFF) / 10.0f, 5, 100);
    s_chill_n = s_ride;
    s_chill_sum = (float)(c >> 16) * s_ride;
    uint32_t n = store_get("cru_sn", 0);
    s_pass_n = (int)(n & 1023);
    s_near_n = (int)(n >> 10 & 1023);
    s_hit_n = (int)(n >> 20 & 1023);
    uint32_t plays = store_get("cru_sp", 0), r0 = store_get("cru_sq0", 0), r1 = store_get("cru_sq1", 0),
             used = store_get("cru_st", 0);
    for (int m = 0; m < MI_N; m++) {
        s_plays[m] = (uint8_t)(plays >> (2 * m) & 3);
        s_offers[m] = s_plays[m];
        s_results[m] = (int)((m < 10 ? r0 >> (3 * m) : r1 >> (3 * (m - 10))) & 7) - 1;
    }
    for (int k = 0; k < TK_N; k++) {
        s_tok_used[k] = used >> k & 1;
    }
    s_tok_got[TK_TIME] = (int)(used >> 12 & 3);
    s_tok_got[TK_SWAP] = (int)(used >> 14 & 3);
    s_pt = (int)(used >> 16 & 3);
    s_v = s_vt = PV[s_pt][0];
    // the world at that time: the scroll, the people, the next events
    s_scroll = V_CRUISE * s_ride;
    memset(s_p, 0, sizeof(s_p));
    s_next_spawn = s_scroll + (float)CRU_VIEW_W * 0.6f;
    while (s_next_spawn < s_scroll + (float)CRU_VIEW_W + 200) {
        spawn_ahead();
    }
    s_next_scooter = s_ride + frand(10, 20);
    s_next_tok = s_ride + frand(8, 14);
    s_next_offer = s_ride + 12;
    static const float AT[5] = {0.0f, 0.9f, 1.8f, 2.8f, 3.7f};
    int ph = 0;
    for (int i = 0; i < 5; i++) {
        if (s_t >= AT[i]) {
            ph = i;
        }
    }
    s_phase_shown = ph;
    cruise_music_phase((float)ph);
    s_calm_mark = s_t;
    while (s_auto_i < N_AUTO && AUTO3[s_auto_i].t < s_t) {
        s_auto_i++;
    }
    snprintf(s_banner_buf, sizeof(s_banner_buf), "%s - CONTINUE", B->name);
    banner(s_banner_buf);
    save_clear();
}

static void start_demo(void)
{
    start_ride();
    if (s_state != ST_RIDE) {
        return;
    }
    s_demo = true;
    s_next_scooter = s_ride + frand(20, 30);  // (the DEMO rides NORMAL: not the scooter time of the saved difficulty)
    s_next_tok = s_ride + 6;
    s_next_offer = 1e9f;
    banner("DEMO");
}

static void cruise_input(const input_event_t *ev)
{
    if (!s_blob_ok && s_state != ST_TITLE) {
        return;
    }
    int x = ev->x, y = ev->y;
    switch (s_state) {
    case ST_TITLE:
        if (ev->kind == IN_TAP) {
            int b = title_btn_at(x, y);
            if (b >= TB_EASY) {
                // the difficulty (saved); a short tick
                s_diff = b - TB_EASY;
                store_set("cru_diff", (uint32_t)s_diff);
                voice(1320 + 220 * (float)s_diff, 1320 + 220 * (float)s_diff, 60, W_SQUARE, 8, 60, 0, 0, 2);
            } else if (b >= 0) {
                if (b == TB_RIDE && title_cont()) {
                    // (for the thumb) NEW RIDE with a saved ride: the first tap asks (TAP AGAIN), a second
                    // tap 0.25-2.5 s later clears the save
                    if (!new_armed()) {
                        s_new_arm = s_sel_t;
                        voice(660, 520, 90, W_SQUARE, 8, 60, 0, 0, 2);
                        return;
                    }
                    if (s_sel_t - s_new_arm < 0.25f) {
                        return;
                    }
                }
                s_new_arm = -99;
                store_set("cru_beach", (uint32_t)s_beach);
                if (b == TB_CONT) {
                    continue_ride();
                } else if (b == TB_DEMO) {
                    start_demo();
                } else {
                    save_clear();
                    start_ride();
                }
            }
        }
        return;
    case ST_END:
        if (s_demo) {
            if (ev->kind == IN_TAP) {
                to_title();
            }
            return;
        }
        if (ev->kind == IN_TAP && s_end_t > (s_failed ? 2.0f : 2.5f) && y >= s_btn_y - 6 && y < s_btn_y + s_btn_h + 6) {
            if (x < SCR_W / 2 && s_failed) {
                start_ride();
            } else if (x < SCR_W / 2) {
                start_ride();
            } else {
                app_open(&app_menu);
            }
        }
        return;
    case ST_MISSION:
        if (s_tr) {
            return;
        }
#if BOARD_UI_TABLET
        {
            // (the touch in the mission frame: 1.5 times smaller, from its left edge)
            input_event_t e = *ev;
            e.x = (int16_t)((ev->x - T5_X0) * 2 / 3);
            e.y = (int16_t)(ev->y * 2 / 3);
            if (e.x < 0) {
                e.x = 0;
            }
            if (e.x > T5_VW - 1) {
                e.x = T5_VW - 1;
            }
            t5_dims(true);
            mission_input(&e);
            t5_dims(false);
        }
#elif BOARD_ROUND
        rd_dims(true);
        mission_input(ev);  // (the round frame: cruise_app_input gave the point of the mission frame)
        rd_dims(false);
#else
        mission_input(ev);
#endif
        return;
    default:
        break;
    }
    // the ride
    if (s_demo) {
        if (ev->kind == IN_TAP) {
            to_title();
        }
        return;
    }
    if (s_tr) {
        return;
    }
    // two fingers on the screen (a view change): no bell, no brake, no steering
    if (s_two_lock || s_two_quiet > 0) {
        if (ev->kind == IN_UP) {
            s_down = false, s_brake = false, s_hold_side = 0;
        }
        return;
    }
    switch (ev->kind) {
    case IN_DOWN:
        s_down = true;
        s_down_at = ev->t_ms;
        s_down_x = x;
        s_down_y = y;
        s_drag_y0 = y;
        s_drag_ry0 = s_ry;
        if (!s_imu) {
            s_hold_side = 0;
        }
        break;
    case IN_MOVE:
        if (!s_imu && s_down && s_view == V_SIDE && abs(y - s_down_y) > 6) {
            // no IMU: the drag steers (1 screen px = 1 / z art row)
            input_tap_cancel();  // (the drag wins: no bell and no mission at the lift)
            s_ry = clampf(s_drag_ry0 + (float)(y - s_drag_y0) / s_cam.z, Y_MIN, Y_MAX);
            s_hold_side = 0;
            s_down_at = ev->t_ms + 100000;
        } else if (!s_imu && s_down && s_view != V_SIDE && abs(x - s_down_x) > 6) {
            // the 3D views: the drag to the left or the right steers (the sea is to the left)
            input_tap_cancel();
            s_ry = clampf(s_drag_ry0 + (float)(x - s_down_x) * (BOARD_BAR_SCREEN ? 0.07f : 0.1f), Y_MIN, Y_MAX);
            s_hold_side = 0;
            s_down_at = ev->t_ms + 100000;
        }
        break;
    case IN_UP:
        s_down = false;
        s_brake = false;
        s_hold_side = 0;
        break;
    case IN_TAP:
        // a tap anywhere starts a mission that waits (the big bubble); else the bell
        if (!offer_tap()) {
            ring_bell();
        }
        break;
    default:
        break;
    }
}

static void cruise_update(int64_t now)
{
    float rdt = (float)(now - s_last) / 1000.0f;
    s_last = now;
    if (rdt > 0.1f) {
        rdt = 0.1f;
    }
    if (rdt < 0) {
        rdt = 0;
    }
    if (s_state == ST_TITLE) {
        // a new beach on the title: its art after a short wait (the arrows can go on)
        s_sel_t += rdt;
        if (s_blob_beach != s_beach && s_sel_t > 0.35f) {
            load_art();
            reset_ride();
        }
    }
    if (!s_blob_ok) {
        return;
    }
    music_update(rdt);
    two_finger_poll(rdt);
#ifdef ESP_PLATFORM
    telemetry(rdt);
#endif
#if (defined(CONFIG_TFN_SELFTEST) && CONFIG_TFN_SELFTEST) || CRUISE_BENCH
    selftest_bench(rdt);
#endif
    // the slow motion of a near miss
    if (s_slow_t > 0) {
        s_slow_t -= rdt;
        s_ts = s_slow_t > 0.25f ? 0.35f : lerpf(1, 0.35f, clampf(s_slow_t / 0.25f, 0, 1));
    } else {
        s_ts = 1;
    }
    float dt = rdt * s_ts;
    s_anim_t += dt;
    // the hold: brake (IMU), or slower / faster (no IMU)
    if (s_down && s_state == ST_RIDE && s_tr == 0 && (int64_t)(now - s_down_at) > 180) {
        if (s_imu) {
            s_brake = true;
        } else {
            s_hold_side = s_down_x < SCR_W / 2 ? -1 : 1;
        }
    }
    switch (s_state) {
    case ST_TITLE:
        s_scroll += 8 * dt;
        s_t = 0.15f;
        for (int i = 0; i < N_GULLS; i++) {
            gull_t *g = &s_gull[i];
            g->x += g->vx * dt;
            g->ph += dt * 7;
            if (g->x < -(float)CRU_WIDE_OFF - 20) {
                g->x = (float)(CRU_VIEW_W + CRU_WIDE_OFF);
            }
            if (g->x > (float)(CRU_VIEW_W + CRU_WIDE_OFF) + 20) {
                g->x = -(float)CRU_WIDE_OFF;
            }
        }
        break;
    case ST_RIDE:
        if (s_tr == 1) {
            // the zoom to the rider's face, then the dissolve to the first person
            s_tr_t += rdt;
            if (s_tr_t > 1.05f) {
                s_state = ST_MISSION;
                s_tr = 0;
                if (engine() == EN_RALLY) {
                    s_m_dirb = 0;
                    s_m_t = s_m_T * 0.85f * 0.3f;
                }
            }
        } else {
            update_ride(dt, rdt);
        }
        break;
    case ST_MISSION:
        if (s_tr == 2) {
            s_tr_t += rdt;
            if (s_tr_t > 0.4f) {
                s_state = ST_RIDE;
                s_tr = 0;
                s_mission = MI_NONE;
                s_v = 10;
                if (s_imu) {
                    imu_set_level();  // the hold of the ride is the middle again
                }
            }
        } else {
#if BOARD_UI_TABLET
            t5_dims(true);
            mission_update(dt);
            t5_dims(false);
#elif BOARD_ROUND
            rd_dims(true);
            mission_update(dt);
            rd_dims(false);
#else
            mission_update(dt);
#endif
        }
        break;
    case ST_END:
        s_end_t += rdt;
        update_ride(dt, rdt);
        if (s_demo && s_end_t > 8) {
            to_title();
        }
        break;
    }
    director(rdt);
    views_update(rdt);
    make_palettes(s_t, (int)floorf(s_anim_t * 10));
}

static void cruise_render(int64_t now)
{
    (void)now;
    s_tel_frames++;
    if (!s_blob_ok) {
        gfx_fill(rgb(30, 20, 40));
        text_center_sh(SCR_H / 2 - 4, s_state == ST_TITLE ? cru_beach[s_beach].name : "NOT ENOUGH MEMORY FOR THE ART",
                       1, rgb(255, 220, 200));
        return;
    }
    gfx_clip_reset();
    if (s_state == ST_MISSION) {
        if (s_tr == 2) {
            // the dissolve back to the ride (the view of the ride)
            render_world();
            int m = 16 - (int)(s_tr_t / 0.4f * 16);
#if BOARD_UI_TABLET
            if (!t5_begin(true)) {
                return;
            }
            render_pov(m < 0 ? 0 : m);
            t5_show();
#else
            render_pov(m < 0 ? 0 : m);
#endif
        } else {
#if BOARD_UI_TABLET
            if (!t5_begin(false)) {
                return;
            }
            render_pov(16);
            mission_hud();
            t5_show();
#else
            render_pov(16);
            mission_hud();
#endif
        }
        return;
    }
    if (s_state == ST_TITLE) {
        render_side();
    } else {
        render_world();
    }
    if (s_state == ST_RIDE || s_state == ST_END) {
        fx_overlay();
    }
    if (s_state == ST_RIDE && s_tr == 1 && s_tr_t > 0.7f) {
        int m = (int)((s_tr_t - 0.7f) / 0.35f * 16);
#if BOARD_UI_TABLET
        if (!t5_begin(true)) {
            return;
        }
        render_pov(m > 16 ? 16 : m);
        t5_show();
#else
        render_pov(m > 16 ? 16 : m);
#endif
        return;
    }
    draw_emotes();
    if (s_state == ST_TITLE) {
        draw_title();
    } else if (s_state == ST_END) {
        draw_end();
    }
    draw_hud();
    if (s_state == ST_RIDE && s_tr == 0) {
        draw_view_icon();
    }
}

// ---------------------------------------------------------------- the menu icons of CRUISE and SUNSET (tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void cic_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void cic_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        cic_row(y, l, r, c, al);
    }
}
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void cic_cvx(const float *p, int n, uint16_t c, int al)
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
        cic_row(y, l, r, c, al);
    }
}
// an oval turned by the angle a (radians): in each row of samples the two ends come from a quadratic equation
TFD_FN void cic_roval(float cx, float cy, float rx, float ry, float a, uint16_t c, int al)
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
        cic_row(y, l, r, c, al);
    }
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void cic_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    cic_cvx(p, 4, c, al);
}
// a palm of the icons (the foot of the trunk at px, py; h = its height; c = its colour), leaves that move a little
static void cruise_icon_palm(float px, float py, float h, float u, float t, uint16_t trunk, uint16_t leaf)
{
    float tx = px + 4 * u, ty = py - h;
    cic_bar(px, py, px + 2.5f * u, py - h * 0.5f, 2.6f * u, trunk, 256);
    cic_bar(px + 2.5f * u, py - h * 0.5f, tx, ty, 2.2f * u, trunk, 256);
    for (int k = 0; k < 4; k++) {
        float a = -2.75f + k * 0.8f + fsin(t * 2.0f + k) * 0.05f, l = (k == 0 || k == 3 ? 10 : 11) * u;
        cic_roval(tx + fcos(a) * l * 0.55f, ty + fsin(a) * l * 0.55f + (k == 0 || k == 3 ? 2 : 0) * u, l * 0.6f,
                  2.2f * u, a, leaf, 256);
    }
}
// a wheel of the bike: the tyre, the spokes that turn
static void cruise_icon_wheel(float cx, float cy, float r, float a, float u)
{
    tfd_disc(cx, cy, r, rgb(30, 26, 40), 256);
    tfd_disc(cx, cy, r - 1.8f * u, rgb(250, 190, 130), 256);
    for (int k = 0; k < 3; k++) {
        float b = a + k * 1.0471976f;
        cic_bar(cx - fcos(b) * (r - 2 * u), cy - fsin(b) * (r - 2 * u), cx + fcos(b) * (r - 2 * u),
                cy + fsin(b) * (r - 2 * u), 0.9f * u, rgb(120, 110, 130), 256);
    }
    tfd_disc(cx, cy, 1.6f * u, rgb(60, 56, 70), 256);
}
// THE ICON of CRUISE: a bike ride on the promenade of Tel Aviv at sunset. The tiles and the palms go by, the wheels
// and the pedals turn, the sun shines on the sea; the bell rings once. A loop of 2 s.
static void cruise_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f), ph = p / 2.0f;
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    static const uint8_t SKY[6][3] = {{70, 90, 170},  {130, 110, 180}, {214, 126, 146},
                                      {246, 150, 96}, {255, 188, 104}, {255, 218, 150}};
    for (int i = 0; i < 6; i++) {
        tfd_rect(x, y + (int)(i * 8.5f * u), s, (int)(8.5f * u + 1), tfd_rgb(SKY[i][0], SKY[i][1], SKY[i][2]), 256);
    }
    tfd_disc(x + 66 * u, y + 51 * u, 10 * u, rgb(255, 240, 190), 256);
    // the sea and the road of light on it
    tfd_vgrad(x, y + (int)(51 * u), s, (int)(17 * u), rgb(80, 80, 140), rgb(60, 70, 120));
    for (int k = 0; k < 4; k++) {
        float w = (14 - k * 3) * u + fsin(t * 3.14159f * 2 + k) * 2 * u;
        tfd_rect((int)(x + 66 * u - w / 2), (int)(y + (53 + k * 3.5f) * u), (int)w, (int)(1.2f * u + 0.5f),
                 rgb(255, 220, 160), 220);
    }
    // the sand, then the promenade: tiles that go by (one tile each 0.5 s)
    tfd_rect(x, y + (int)(68 * u), s, (int)(8 * u), rgb(236, 200, 150), 256);
    tfd_rect(x, y + (int)(76 * u), s, s - (int)(76 * u), rgb(206, 128, 110), 256);
    tfd_rect(x, y + (int)(76 * u), s, (int)(1.4f * u + 0.5f), rgb(246, 220, 190), 256);
    for (int k = -1; k < 6; k++) {
        float tx = x + (k * 20 - fmodf(p * 40, 20)) * u;
        tfd_rect((int)tx, y + (int)(77 * u), (int)(1.2f * u + 0.5f), s, rgb(170, 96, 86), 256);
    }
    tfd_rect(x, y + (int)(90 * u), s, (int)(1.2f * u + 0.5f), rgb(170, 96, 86), 256);
    // the palms go by (one each loop)
    for (int k = 0; k < 2; k++) {
        float px = x + (k * 100 + 80 - ph * 100) * u;
        if (px < x - 20 * u) {
            px += 200 * u;
        }
        cruise_icon_palm(px, y + 72 * u, 40 * u, u, t, rgb(90, 56, 60), rgb(46, 100, 70));
    }
    // the bike and the rider (the pedals turn once each second)
    float bx = x + 44 * u, wy = y + 84 * u, wr = 10 * u, crank = p * 6.2831853f;
    float rw = -crank * 1.8f;
    cruise_icon_wheel(bx - 15 * u, wy, wr, rw, u);
    cruise_icon_wheel(bx + 17 * u, wy, wr, rw, u);
    float px0 = bx, py0 = wy - 1 * u;  // (the crank axle)
    float sx = bx - 6 * u, sy = wy - 17 * u, hx = bx + 13 * u, hy = wy - 19 * u;
    cic_bar(bx - 15 * u, wy, px0, py0, 1.8f * u, rgb(40, 150, 200), 256);
    cic_bar(px0, py0, sx, sy, 1.8f * u, rgb(40, 150, 200), 256);
    cic_bar(sx, sy + 2 * u, hx - 2 * u, hy + 3 * u, 1.8f * u, rgb(40, 150, 200), 256);
    cic_bar(px0, py0, hx - 2 * u, hy + 3 * u, 1.8f * u, rgb(40, 150, 200), 256);
    cic_bar(hx - 2 * u, hy + 3 * u, bx + 17 * u, wy, 1.8f * u, rgb(40, 150, 200), 256);
    cic_bar(hx - 3 * u, hy, hx + 2 * u, hy - 1 * u, 1.6f * u, rgb(40, 40, 50), 256);
    cic_bar(sx - 3 * u, sy - 0.5f * u, sx + 2.5f * u, sy - 0.5f * u, 2 * u, rgb(40, 40, 50), 256);
    // the rider: the legs to the pedals, the body, the arms, the head with a cap
    float hipx = sx, hipy = sy - 3 * u, shx = bx + 4 * u, shy = wy - 33 * u;
    for (int sd = 0; sd < 2; sd++) {
        float a = crank + sd * 3.14159f, pdx = px0 + fcos(a) * 4.5f * u, pdy = py0 + fsin(a) * 4.5f * u;
        float kx = (hipx + pdx) / 2 + 5 * u, ky = (hipy + pdy) / 2 - 3 * u;
        uint16_t lc = sd ? rgb(40, 50, 90) : rgb(60, 70, 120);
        cic_bar(hipx, hipy, kx, ky, 3 * u, lc, 256);
        cic_bar(kx, ky, pdx, pdy, 2.6f * u, rgb(230, 180, 150), 256);
        cic_bar(pdx - 1.5f * u, pdy, pdx + 2.5f * u, pdy, 1.8f * u, rgb(250, 250, 250), 256);
    }
    cic_bar(hipx, hipy, shx, shy, 5 * u, rgb(250, 110, 90), 256);
    cic_bar(shx, shy + 1 * u, hx, hy, 2 * u, rgb(230, 180, 150), 256);
    tfd_disc(shx + 2 * u, shy - 5.5f * u, 4 * u, rgb(230, 180, 150), 256);
    cic_oval(shx + 1.5f * u, shy - 8.4f * u, 4.4f * u, 2 * u, rgb(250, 230, 90), 256);
    tfd_rect((int)(shx + 3 * u), (int)(shy - 8 * u), (int)(4 * u), (int)(1.2f * u + 0.5f), rgb(250, 230, 90), 256);
    // the bell rings once in the loop: small rings of sound at the handlebar
    if (p > 1.2f && p < 1.7f) {
        float f = (p - 1.2f) / 0.5f;
        for (int k = 0; k < 2; k++) {
            float rr = (3 + f * 8 + k * 3) * u;
            for (int d = -2; d <= 2; d++) {
                float a = -0.9f + d * 0.25f;
                tfd_disc(hx + 2 * u + fcos(a) * rr, hy - 2 * u + fsin(a) * rr, 0.8f * u, rgb(255, 255, 230),
                         (int)(230 * (1 - f)));
            }
        }
    }
    tfd_noclip();
}

// the screen stays on while the board steers (no touch for a long time)
static bool cruise_awake(void)
{
    return s_state == ST_RIDE || s_state == ST_MISSION;
}

// The settings panel (sysui.h; CRUISE only, not the quest): DIFFICULTY (the key cru_diff: the same as the EASY, NORMAL
// and HARD keys of the title) and THE TITLE. In a ride DIFFICULTY has the name NEXT RIDE: the ride goes on at its level,
// and the new difficulty starts with the next ride. THE TITLE in a ride is a hold of 1 s (PI_ACT2); it keeps the ride as
// the leave of the app does (CONTINUE on the title). In the DEMO and on the end card it is one tap (PI_ACT).
enum {
    CI_DIFF,
    CI_DIFF_NEXT,
    CI_TITLE_RUN,
    CI_TITLE
};
static const char *const CV_DIFF[] = {"EASY", "קל", "NORMAL", "רגיל", "HARD", "קשה"};
static const pitem_t CR_ITEMS[] = {
        {PI_PICK, CI_DIFF, DIFF_N, DIFF_NORMAL, {"DIFFICULTY", "קושי"}, CV_DIFF, "cru_diff"},
        {PI_PICK, CI_DIFF_NEXT, DIFF_N, DIFF_NORMAL, {"NEXT RIDE", "בנסיעה הבאה"}, CV_DIFF, "cru_diff"},
        {PI_ACT2, CI_TITLE_RUN, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT, CI_TITLE, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
};
static bool cr_riding(void)
{
    return (s_state == ST_RIDE || s_state == ST_MISSION) && !s_demo;
}
static bool cr_item_shown(int id)
{
    switch (id) {
    case CI_DIFF:
        return s_state == ST_TITLE;
    case CI_DIFF_NEXT:
        return s_state != ST_TITLE;
    case CI_TITLE_RUN:
        return s_blob_ok && cr_riding();
    default:
        return s_blob_ok && s_state != ST_TITLE && !cr_riding();
    }
}
static void cr_item_set(int id, int v)
{
    if (id == CI_DIFF || id == CI_DIFF_NEXT) {
        if (s_state == ST_TITLE && v >= 0 && v < DIFF_N) {
            s_diff = v;
        }
        return;
    }
    if (cr_riding() && !s_quest && s_ride > 5 && s_ride < RIDE_S - 5) {
        save_ride();  // (as cruise_leave: CONTINUE on the title)
        s_has_save = true;
        s_save_beach = s_beach;
    }
    to_title();
}
static const pitems_t CR_PANEL = {
        CR_ITEMS, sizeof CR_ITEMS / sizeof CR_ITEMS[0], cr_item_shown, NULL, cr_item_set, NULL, NULL};

static void cruise_app_enter(int64_t now)
{
    s_side_only = false;
#if BOARD_ROUND
    // (the round panels: the square frame of half the size; cruise_enter takes the buffers of the larger mission
    // frame: s_scr_w x s_scr_h is 320 x 240 while it runs)
    s_crnd = rndo_open(&s_crr, gfx_w / 2);
    // (no square frame (no memory): CRUISE draws the frame of the panel, so the buffers of cruise_enter take that size;
    // the copy of the view for the dissolve was too small for it)
    s_scr_w = s_crnd ? RD_MW : gfx_w;
    s_scr_h = s_crnd ? RD_MH : gfx_h;
    cruise_enter(now);
    s_scr_w = s_scr_h = s_crnd ? s_crr.s : gfx_w;
    s_md = 0;
#else
    cruise_enter(now);
#endif
    sysui_panel_items(&CR_PANEL);
}
#if BOARD_ROUND
static void cruise_app_leave(void)
{
    cruise_leave();
    rndo_close(&s_crr);
    heap_caps_free(s_mfb);
    s_mfb = NULL;
    s_crnd = false;
}
static void cruise_app_input(const input_event_t *ev)
{
    if (!s_crnd) {
        cruise_input(ev);
        return;
    }
    input_event_t e = *ev;
    int x = e.x, y = e.y;
    if (s_state == ST_MISSION) {
        rd_point(&x, &y);
    } else {
        rndo_point(&s_crr, &x, &y);
    }
    e.x = (int16_t)x;
    e.y = (int16_t)y;
    rndo_enter(&s_crr, false);
    cruise_input(&e);
    rndo_leave(&s_crr);
}
static void cruise_app_update(int64_t now)
{
    if (!s_crnd) {
        cruise_update(now);
        return;
    }
    rndo_enter(&s_crr, false);
    cruise_update(now);
    rndo_leave(&s_crr);
}
static void cruise_app_render(int64_t now)
{
    if (!s_crnd) {
        cruise_render(now);
        return;
    }
    if (rd_mission_now()) {
        if (!s_mfb) {
            s_mfb = heap_caps_malloc((size_t)RD_MW * RD_MH * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        }
        if (s_mfb) {
            uint16_t *keep = g_fb;
            int kw = gfx_w, kh = gfx_h;
            g_fb = s_mfb;
            gfx_w = RD_MW;
            gfx_h = RD_MH;
            rd_dims(true);
            gfx_clip_reset();
            cruise_render(now);
            g_fb = keep;
            gfx_w = kw;
            gfx_h = kh;
            rd_dims(false);
            gfx_clip_reset();
            rd_show();
            return;
        }
    }
    rndo_enter(&s_crr, true);
    gfx_clip_reset();
    cruise_render(now);
    rndo_leave(&s_crr);
    gfx_clip_reset();
    rndo_out(&s_crr);
}
#else
#define cruise_app_leave  cruise_leave
#define cruise_app_input  cruise_input
#define cruise_app_update cruise_update
#define cruise_app_render cruise_render
#endif

// ---------------------------------------------------------------- ONE MORE SUNSET (the quest)
#include "sunset_quest.inc"
#include "sunset_view.inc"  // SUNSET VIEW: the promenade of SUNSET as a view, no story

const app_t app_cruise = {
        .name = "CRUISE",
        .landscape = true,
        .needs = 0,  // no IMU (the SE): touch steering
        .enter = cruise_app_enter,
        .leave = cruise_app_leave,
        .input = cruise_app_input,
        .update = cruise_app_update,
        .render = cruise_app_render,
        .draw_icon = cruise_icon,
        .awake = cruise_awake,
        .round = APP_ROUND_HI,  // (a round panel: the square frame in the whole circle, s_crnd)
};
