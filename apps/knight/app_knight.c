// KNIGHT: a sideways platform game on the upright board (172 x 640).
//
// The knight is big: he fills about a third of the width, so you see only a
// little of what comes next. But the view is tall, so the levels go up: towers
// to climb, springs to high ledges, bats that dive from above, rocks that fall.
// On the CoreS3 the game is landscape (320 x 240): the level is the same, but
// the screen shows only a part of its height, so a camera follows the knight up
// and down too.
//
// Tilt the board left or right to run. Touch to jump; hold the finger for a
// higher jump. Jump on slimes and bats, or touch again in the air: the SWORD (it
// also cuts falling rocks). A monster hit costs a heart. Spikes and pits also cost
// a heart and send the knight back to the last flag. Each 3rd level ends with a
// boss: the SLIME KING guards the door.
// Warnings: a red "!" at the side of the screen shows a monster that comes, an
// orange arrow shows a pit. A growl gets louder when a monster is near.
// Find the door at the end of each level.
//
// The pixel art is in text rows (one letter = one colour of the palette, '.' =
// clear), drawn 3x. The drawing writes into the frame buffer directly (both
// orientations of the app) because many small rectangles are too slow.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/tunes.h"
#include "tfn/gfx.h"
#include "tfn/mfont.h"
#include "tfn/imu.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#include "tfn/board.h"

#if BOARD_BAR_SCREEN
#define SCR_W  172
#define SCR_H  640
#define LAND   false  // portrait
#define CAM_Y  0      // the full level height is on the screen
#define BG_OFF 0      // background row of the screen row 0
#elif BOARD_UI_TABLET
// (the Tab5: the frame 640 x 360, landscape as on the CoreS3. The art keeps its scale: the screen shows more of the
// level (26 tiles wide, 15 rows high), and the camera follows the knight up and down. KX, KY put the boxes of the
// CoreS3 text in the middle of the frame)
#define SCR_W    640
#define SCR_H    360
#define LAND     true
#define CAM_Y    ((int)s_camy)
#define BG_OFF   s_bg_off
#define CAM_FEET 300.0f
#define KX       160
#define KY       60
#elif BOARD_ROUND
// THE ROUND LAYOUT (APP_ROUND_HI: the 466 frame of the AMOLED-1.75C, the 412 frame of the Watcher; all
// sizes from gfx_w): the level fills the whole circle at the same art scale (19 tiles wide, 19 rows high on the
// 1.75C), and the camera follows the knight up and down as on the CoreS3. The HUD is in the top segment of the
// circle, the warnings at the edge of the circle, the title in the middle. KX, KY put the boxes of the CoreS3 text in
// the middle of the circle. SCR_MAX: the size of the arrays of a row (the widest round frame and more).
#define SCR_W    gfx_w
#define SCR_H    gfx_h
#define SCR_MAX  480
#define LAND     true
#define CAM_Y    ((int)s_camy)
#define BG_OFF   s_bg_off
#define CAM_FEET (gfx_h * 0.64f)
#define KX       ((gfx_w - 320) / 2)
#define KY       ((gfx_h - 240) / 2)
#define CAM_HEAD (gfx_h * 15 / 100)  // the head of the knight under the HUD of the top segment
#define CAM_LOW  (gfx_h * 7 / 100)   // the feet at least this far above the bottom (the circle is narrow there)
#else
#define SCR_W    320
#define SCR_H    240
#define LAND     true  // landscape: a side view
#define CAM_Y    ((int)s_camy)
#define BG_OFF   s_bg_off
#define CAM_FEET 210.0f  // the camera keeps the feet of the knight about here
#endif
#ifndef KX
#define KX 0
#define KY 0
#endif
#ifndef SCR_MAX
#define SCR_MAX SCR_W
#endif
#ifndef CAM_HEAD
#define CAM_HEAD 30
#define CAM_LOW  8
#endif
#define WORLD_H 640  // level height in px (a 16 px top and 26 rows of 24 px)
#define AP      3    // screen pixels for each art pixel
#define TS      24   // tile: 8 x 8 art pixels
#define MAP_H   26
#define MAP_TOP (WORLD_H - MAP_H * TS)  // 16
#define MAX_W   256                     // tiles in a level
#define MAX_ENT 128
#define NPART   64
#define HUD_H   24

#define HB_W         26  // box of the knight (the picture is 48 x 60)
#define HB_H         52
#define BODY_CX      10  // art column of the body center (facing right)
#define GRAV         1800.0f
#define JUMP_V       740.0f   // about 150 px high with the finger held
#define JUMP_CUT     0.45f    // speed factor when the finger comes off in a rise
#define SPRING_V     1150.0f  // about 15 rows high
#define STOMP_V      520.0f
#define RUN_V        250.0f
#define MAX_FALL     950.0f
#define COYOTE       0.10f  // s: a jump is still possible just after the edge
#define JUMP_BUF     0.13f  // s: a touch just before landing jumps at landing
#define STEP         (1.0f / 240.0f)
#define START_HEARTS 3
#define HURT_TIME    1.6f  // s without damage after a hit
#define WARN_DIST    240   // px beyond the screen edge
#define GROWL_DIST   320.0f

// tiles
enum {
    T_EMPTY,
    T_GROUND,
    T_STONE,
    T_PLAT,
    T_SPIKE,
    T_SPRING,
    T_WALL,
    T_WINDOW,
    T_TORCH,
    T_BANNER
};
// things in the level
enum {
    E_NONE,
    E_COIN,
    E_GEM,
    E_HEART,
    E_FLAG,
    E_DOOR,
    E_SLIME,
    E_BAT,
    E_ROCK,
    E_BOSS
};
enum {
    S_IDLE,
    S_ACTIVE,
    S_RETURN,
    S_DEAD,
    S_WARN
};

typedef struct {
    float x, y;  // center x; bottom y (pickups: center y)
    float vx, vy;
    float t;       // timer of the state
    float hx, hy;  // home (bats), target (dives)
    float tx, ty;
    uint8_t kind, state;
    bool hang;  // bat under a ceiling
} ent_t;

#define BG_P 1024  // period of the mountain and hill profiles (px)

typedef struct {
    uint8_t map[MAP_H][MAX_W];
    uint8_t pit[MAX_W];
    ent_t ent[MAX_ENT];
    uint8_t mtn[BG_P], hill[BG_P];  // tops: mountains 270 + v, hills 440 + v
} level_t;

typedef struct {
    float x, y, vx, vy, life;
    uint16_t c;
} part_t;
typedef enum {
    ST_TITLE,
    ST_PLAY,
    ST_DYING,
    ST_CLEAR,
    ST_OVER
} knight_state_t;

typedef struct {
    uint8_t sky_top[3], sky_low[3], mtn[3], snow[3], castle[3], hill[3], hill_top[3];
} theme_t;

static const theme_t THEMES[4] = {
        // night
        {{8, 10, 34}, {64, 52, 120}, {56, 60, 108}, {150, 160, 210}, {40, 30, 70}, {22, 34, 50}, {40, 64, 76}},
        // dusk
        {{30, 14, 52}, {230, 110, 90}, {96, 52, 96}, {240, 170, 170}, {60, 26, 60}, {34, 24, 44}, {70, 44, 70}},
        // moon fog
        {{6, 20, 36}, {70, 130, 140}, {40, 80, 96}, {170, 220, 220}, {24, 50, 62}, {16, 36, 40}, {36, 72, 70}},
        // red night
        {{20, 6, 20}, {150, 40, 60}, {80, 30, 54}, {220, 140, 150}, {50, 14, 36}, {30, 12, 24}, {64, 30, 44}},
};

static level_t *L;
static int s_w;  // level width in tiles
static int s_nent;
static part_t s_part[NPART];
static knight_state_t s_state;
static float s_px, s_py;  // knight: box center x, bottom y
static float s_vx, s_vy;
static bool s_ground, s_hold;
static float s_coyote, s_jbuf;
static int s_face = 1;
static float s_run_dist;
static float s_inv;         // no damage while > 0
static float s_cam;         // screen left edge in the level
static float s_cpx, s_cpy;  // last flag
static int s_hearts, s_coins, s_level, s_combo;
static uint32_t s_score, s_best;
static bool s_new_best;
static float s_acc, s_state_t, s_spring_t;
static int s_spring_c = -1, s_spring_r = -1;
static int64_t s_last, s_start_at;
static uint16_t s_pal[128];
static uint16_t s_sky[WORLD_H];
#if !BOARD_BAR_SCREEN
static float s_camy;     // level row at the top of the screen
static float s_cam_ref;  // the feet at the last landing (the camera follows this)
static int s_bg_off;
#endif
static const theme_t *s_theme;
static uint16_t c_mtn, c_snow, c_castle, c_hill, c_hill_top, c_text, c_accent;
static uint32_t s_rng;
static int s_gc, s_gg;  // level builder: column, ground row
// the sword, the shake, the hit stop, the look-ahead
static float s_slash_t;  // s left of a sword swing
static float s_shake, s_shake_t, s_freeze, s_lead;
#define SLASH_T     0.22f
#define SLASH_REACH 56  // px in front of the body centre
#define BOSS_HW     30
#define BOSS_H      52
static void update_boss(ent_t *e, float dt);
static void boss_hit(ent_t *e);

// ---------------------------------------------------------------- palette and art

typedef struct {
    char ch;
    uint8_t r, g, b;
} pal_t;
static const pal_t PAL[] = {
        {'k', 22, 18, 34},     // outline
        {'K', 50, 44, 70},     // deep shadow
        {'w', 255, 250, 240},  // white
        {'l', 214, 222, 238},  // steel, light
        {'m', 150, 162, 192},  // steel
        {'n', 88, 98, 134},    // steel, dark
        {'r', 232, 44, 64},    // red
        {'R', 142, 22, 52},    // red, dark
        {'p', 255, 130, 120},  // red, light
        {'y', 255, 212, 64},   // gold
        {'Y', 186, 124, 28},   // gold, dark
        {'b', 150, 92, 52},    // wood
        {'B', 96, 56, 36},     // wood, dark
        {'f', 196, 132, 76},   // wood, light
        {'g', 104, 204, 76},   // grass
        {'G', 44, 132, 64},    // grass, dark
        {'h', 190, 246, 120},  // grass, light
        {'d', 124, 80, 56},    // dirt
        {'D', 84, 52, 40},     // dirt, dark
        {'e', 164, 110, 72},   // dirt, light
        {'s', 158, 160, 186},  // stone, light
        {'t', 106, 108, 138},  // stone
        {'u', 68, 68, 96},     // stone, dark
        {'x', 38, 36, 56},     // mortar
        {'W', 54, 52, 78},     // back wall
        {'X', 34, 32, 50},     // back wall, dark
        {'z', 80, 216, 168},   // slime
        {'Z', 30, 138, 118},   // slime, dark
        {'q', 200, 255, 234},  // slime, light
        {'v', 136, 92, 186},   // bat
        {'V', 78, 46, 118},    // bat, dark
        {'o', 255, 158, 40},   // flame
        {'O', 226, 72, 28},    // flame, dark
        {'c', 255, 240, 160},  // warm light
        {'a', 134, 216, 255},  // gem, light
        {'A', 48, 134, 234},   // gem
        {'Q', 26, 62, 152},    // gem, dark
        {'j', 116, 120, 136},  // rock
        {'J', 70, 72, 88},     // rock, dark
        {'i', 170, 174, 186},  // rock, light
};

#define ART(name, w, h) static const char *const name[h]

// The knight, 16 x 20, facing right.
ART(K_IDLE0, 16, 20) = {
        ".......prr......", ".....rrrrpr.....", "...rrRr.kkkkk...", "..rR...klllllk..", "..R...kllwllmmk.",
        "......kllllmmmk.", "......kllkkkkkk.", "......klmmmkmmk.", "......kmmmmkmnk.", ".......knnnnnk..",
        "....rrkkllmmkk..", "...rrRklwllmnkk.", "...rRRkllllmnkmk", "..rrRRkyyYyyykmk", "..rRRRkmmmmmnkk.",
        "..rRRRkknnkknnk.", "..RRRR.kmmk.kmk.", "...RR..kmnk.kmnk", ".......kKKk.kKKk", ".......kkkk.kkkk",
};
ART(K_IDLE1, 16, 20) = {
        ".......prr......", ".....rrrrpr.....", "...rrRr.kkkkk...", "..rR...klllllk..", "..R...kllwllmmk.",
        "......kllllmmmk.", "......kllkkkkkk.", "......klmmmkmmk.", "......kmmmmkmnk.", ".......knnnnnk..",
        "....rrkkllmmkk..", "...rrRklwllmnkk.", "..rrRRkllllmnkmk", "..rRRRkyyYyyykmk", ".rrRRRkmmmmmnkk.",
        ".rRRR.kknnkknnk.", ".RRR...kmmk.kmk.", "..R....kmnk.kmnk", ".......kKKk.kKKk", ".......kkkk.kkkk",
};
ART(K_RUN0, 16, 20) = {
        "......prr.......", "...rrrrrpr......", ".rrRRr..kkkkk...", "rR.....klllllk..", "......kllwllmmk.",
        "......kllllmmmk.", "......kllkkkkkk.", "......klmmmkmmk.", "......kmmmmkmnk.", ".......knnnnnk..",
        "..rrrrkkllmmkk..", ".rrRRRklwllmnkkk", "rrRRRRkllllmnkmk", "rRRR..kyyYyyykk.", "RR....kmmmmmnk..",
        "......kknnkknnk.", ".....kmmk...kmnk", ".....kmnk...kmmk", "....kKKk.....kKK", "....kkk......kkk",
};
ART(K_RUN1, 16, 20) = {
        "......prr.......", "...rrrrrpr......", ".rrRRr..kkkkk...", "rR.....klllllk..", "......kllwllmmk.",
        "......kllllmmmk.", "......kllkkkkkk.", "......klmmmkmmk.", "......kmmmmkmnk.", ".......knnnnnk..",
        "...rrrkkllmmkk..", "..rrRRklwllmnkkk", ".rrRRRkllllmnkmk", "rrRRR.kyyYyyykk.", "rRR...kmmmmmnk..",
        "R......knnkknk..", ".......kmmkmmk..", "........kmnmk...", "........kKKKKk..", "........kkkkkk..",
};
ART(K_RUN2, 16, 20) = {
        "......prr.......", "...rrrrrpr......", ".rrRRr..kkkkk...", "rR.....klllllk..", "......kllwllmmk.",
        "......kllllmmmk.", "......kllkkkkkk.", "......klmmmkmmk.", "......kmmmmkmnk.", ".......knnnnnk..",
        "..rrrrkkllmmkk..", ".rrRRRklwllmnkkk", "rrRRRRkllllmnkmk", "rRRR..kyyYyyykk.", "RR....kmmmmmnk..",
        "......kknnkknnk.", "......kmnk..kmmk", ".....kmmk....kmk", ".....kKKk....kKK", ".....kkk.....kkk",
};
ART(K_RUN3, 16, 20) = {
        "......prr.......", "...rrrrrpr......", ".rrRRr..kkkkk...", "rR.....klllllk..", "......kllwllmmk.",
        "......kllllmmmk.", "......kllkkkkkk.", "......klmmmkmmk.", "......kmmmmkmnk.", ".......knnnnnk..",
        "...rrrkkllmmkk..", "..rrRRklwllmnkkk", ".rrRRRkllllmnkmk", "rrRRR.kyyYyyykk.", "rRR...kmmmmmnk..",
        "R......knnkknk..", "........kmmmk...", "........kmnmk...", ".......kKKkKKk..", ".......kkkkkkk..",
};
ART(K_JUMP, 16, 20) = {
        "........prr.....", "......rrrrpr....", "....rrRr.kkkkk..", "...rR...klllllk.", "...R...kllwllmmk",
        ".......kllllmmmk", ".......kllkkkkkk", ".......klmmmkmmk", ".......kmmmmkmnk", "........knnnnnk.",
        ".....rkkllmmkkk.", "....rrklwllmnkmk", "...rrRkllllmnkmk", "...rRRkyyYyyykk.", "...rRRkmmmmmnk..",
        "..rRRRkknnkknnk.", "..rRR.kmmkkmmk..", "..RR..kmnkkmnk..", "..R....kKKkKKk..", ".......kkk.kkk..",
};
ART(K_FALL, 16, 20) = {
        ".......prr......", "..r..rrrrpr.....", "..rrRRr.kkkkk...", "...R...klllllk..", "......kllwllmmk.",
        "......kllllmmmk.", "......kllkkkkkk.", "......klmmmkmmk.", ".rr...kmmmmkmnk.", ".rRr...knnnnnk..",
        "..rRrrkkllmmkkk.", "...rRRklwllmnkmk", "...rRRkllllmnkmk", "....RRkyyYyyykk.", ".....RkmmmmmnkK.",
        "......kknnkknnk.", "......kmmk..kmmk", ".....kmnk....kmk", ".....kKKk....kKK", ".....kkk.....kkk",
};
static const char *const *const K_RUN[4] = {K_RUN0, K_RUN1, K_RUN2, K_RUN3};

// tiles, 8 x 8
ART(T_GRASS_ART, 8, 8) = {
        "hghhghgh", "gggGgghg", "GgGdGgGG", "dGddDdGd", "ddeddDdd", "dDdddedd", "dddDdddD", "deddddDd",
};
// the castle wall under the path (stone blocks in place of the dirt)
ART(T_DIRT_ART, 8, 8) = {
        "tttxuttt", "tuuxtuut", "uuuxuuuu", "xxxxxxxx", "ttuttxtt", "uuuutxuu", "uuuuuxuK", "xxxxxxxx",
};
ART(T_DIRT2_ART, 8, 8) = {
        "tttxuGtt", "tuuxGGut", "uuuxuuuu", "xxxxxxxx", "ttuttxtt", "uukutxuu", "ukuuuxuu", "xxxxxxxx",
};
ART(T_STONE_ART, 8, 8) = {
        "sssssxss", "sttttxst", "tttuuxtu", "xxxxxxxx", "sxssssss", "txsttttt", "uxttttuu", "xxxxxxxx",
};
ART(T_CAP_ART, 8, 8) = {
        "ssssssss", "stttsxst", "sttttxst", "xxxxxxxx", "sxssssss", "txsttttt", "uxttttuu", "xxxxxxxx",
};
ART(T_PLAT_ART, 8, 8) = {
        "ffeffffe", "bbbBbbbB", "kBkkkBkk", ".k....k.", "........", "........", "........", "........",
};
ART(T_SPIKE_ART, 8, 8) = {
        "........", "..w...w.", "..l...l.", ".klk.klk", ".lmk.lmk", "klmnklmn", "kmnnkmnn", "xxxxxxxx",
};
ART(T_SPRING_ART, 8, 8) = {
        "prrrrrrp", "RRRRRRRR", ".kmmmmk.", "..klnk..", ".kmmmmk.", "..klnk..", "kuuuuuuk", "dddDdddd",
};
ART(T_SPRING2_ART, 8, 8) = {
        "........", "........", "........", "prrrrrrp", "RRRRRRRR", ".kmnnmk.", "kuuuuuuk", "dddDdddd",
};
ART(T_WALL_ART, 8, 8) = {
        "WWWWWXWW", "WKKKKXWK", "KKKKKXKK", "XXXXXXXX", "WXWWWWWW", "KXWKKKKK", "KXKKKKKK", "XXXXXXXX",
};
ART(T_WINDOW_ART, 8, 8) = {
        "WWWXWWWW", "WKkkkkKW", "KkoccokX", "XkcccckX", "WkoccokW", "KkookokX", "KkkkkkkX", "XXXXXXXX",
};
ART(TORCH0, 8, 8) = {
        "...o....", "..oco...", "..ocoO..", "...OO...", "..kbbk..", "...bb...", "...bB...", "........",
};
ART(TORCH1, 8, 8) = {
        "....o...", "...oco..", "..Oocco.", "...OO...", "..kbbk..", "...bb...", "...bB...", "........",
};
ART(TORCH2, 8, 8) = {
        "..o.....", "..oco...", "..occo..", "..OOO...", "..kbbk..", "...bb...", "...bB...", "........",
};
static const char *const *const TORCH[3] = {TORCH0, TORCH1, TORCH2};
ART(BANNER_ART, 8, 8) = {
        "kyyyyyyk", ".kRrrRk.", ".kryyrk.", ".kyrryk.", ".kryyrk.", ".kRrrRk.", "..kRRk..", "...kk...",
};

// monsters and things
ART(SLIME0, 12, 9) = {
        "....kkkk....", "..kkqqzzkk..", ".kqqzzzzzzk.", ".kqzwkzzwkk.", "kzzzwkzzwkzk",
        "kzzzzzzzzzZk", "kzzZzzzzzZZk", "kZZZZZZZZZZk", ".kkkkkkkkkk.",
};
ART(SLIME1, 12, 9) = {
        "............", "............", "...kkkkkk...", ".kkqqzzzzkk.", "kqqzwkzzwkzk",
        "kqzzwkzzwkzk", "kzzZzzzzzZZk", "kZZZZZZZZZZk", "kkkkkkkkkkkk",
};
ART(BAT0, 14, 8) = {
        "Vk..........kV", "vVk..k..k..kVv", "vvVkkvkkvkkVvv", ".vvVvvvvvvVvv.",
        "..vvvcvvcvvv..", "....vvvvvv....", ".....vwwv.....", "......vv......",
};
ART(BAT1, 14, 8) = {
        "..............", ".....k..k.....", "....kvkkvk....", "...vvvvvvvv...",
        ".vvVvcvvcvVvv.", "vvVVvvvvvvVVvv", "vV..vvwwvv..Vv", "V.....vv.....V",
};
ART(BAT_HANG, 14, 8) = {
        "......kk......", ".....kVVk.....", "....VVvvVV....", "...VVvvvvVV...",
        "...VvvvvvvV...", "....vcvvcv....", ".....vwwv.....", "....v....v....",
};
ART(ROCK_ART, 8, 8) = {
        "..kkkk..", ".kiijjk.", "kiijjjJk", "kijjjJJk", "kjjjJJJk", "kjjJJJJk", ".kJJJJk.", "..kkkk..",
};
ART(COIN0, 8, 8) = {
        "..kkkk..", ".kyyyyk.", "kyywyyYk", "kywyyyYk", "kyyyyyYk", "kyyyyYYk", ".kYYYYk.", "..kkkk..",
};
ART(COIN1, 8, 8) = {
        "...kk...", "..kyyk..", ".kywyYk.", ".kyyyYk.", ".kyyyYk.", ".kyyYYk.", "..kYYk..", "...kk...",
};
ART(COIN2, 8, 8) = {
        "...kk...", "...kyk..", "...kwk..", "...kyk..", "...kyk..", "...kYk..", "...kYk..", "...kk...",
};
static const char *const *const COIN[4] = {COIN0, COIN1, COIN2, COIN1};
ART(GEM_ART, 8, 8) = {
        "........", ".kkkkkk.", "kawaaAAk", "kAaaAAQk", ".kAAAQk.", "..kAQk..", "...kk...", "........",
};
ART(HEART_ART, 7, 7) = {
        ".kk.kk.", "kpwkrrk", "kprrrrk", "krrrrRk", ".krrRk.", "..kRk..", "...k...",
};
ART(HEART_OFF, 7, 7) = {
        ".kk.kk.", "kKKkKKk", "kKKKKKk", "kKKKKKk", ".kKKKk.", "..kKk..", "...k...",
};
ART(FLAG_OFF, 6, 5) = {
        "nnnnn.", "nmmmnn", "nmllmn", "nmmmnn", "nnnn..",
};
ART(FLAG_ON0, 6, 5) = {
        "rrrrrr", "rpyyrr", "ryyyyR", "rryyrr", "RRRRR.",
};
ART(FLAG_ON1, 6, 5) = {
        "rrrrr.", "rpyyrr", "ryyyyr", "rryyRR", "RRRRRR",
};
ART(DOOR_ART, 12, 16) = {
        "....kkkk....", "..kssssssk..", ".kssttttsk..", ".kstkkkktsk.", "kstkBbbfBktk", "kstkbBbfbktk",
        "kstkBbufBktk", "kstkbbbfbktk", "kstkbBbfbktk", "kstkBbbfbktk", "kstkbbbyyktk", "kstkbBbfbktk",
        "kstkBbufBktk", "kstkbbbfbktk", "kstkBbbfBktk", "kuukkkkkkkuk",
};

static void pal_init(void)
{
    for (size_t i = 0; i < sizeof(PAL) / sizeof(PAL[0]); i++) {
        s_pal[(uint8_t)PAL[i].ch] = rgb(PAL[i].r, PAL[i].g, PAL[i].b);
    }
}

// ---------------------------------------------------------------- direct drawing

// First pixel of a logical row. The frame buffer has the logical layout in both
// portrait orientations (the LCD task turns it for ORIENT_PORTRAIT_FLIP).
static inline uint16_t *row_ptr(int y)
{
    return g_fb + y * SCR_W;
}
#if BOARD_ROUND
// the half width of the circle at the row y (0: out of the circle)
static int rd_half(int y)
{
    const float r = SCR_W * 0.5f, d = y + 0.5f - SCR_H * 0.5f, q = r * r - d * d;
    return q > 0 ? (int)sqrtf(q) : 0;
}
#endif

// Pixel art: each art pixel becomes sc x sc screen pixels. mirror: left-right.
static void art(const char *const *rows, int w, int h, int x, int y, int sc, bool mirror)
{
    static uint16_t line[SCR_MAX + 16];  // static: the main task has a small stack
    static bool on[SCR_MAX + 16];
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w * sc > SCR_W ? SCR_W : x + w * sc;
    if (x0 >= x1 || y >= SCR_H || y + h * sc <= 0) {
        return;
    }
    int c0 = (x0 - x) / sc, c1 = (x1 - 1 - x) / sc;  // visible art columns
    int n = x1 - x0;
    int skip = x0 - (x + c0 * sc);  // pixels of the first art column left of the screen
    for (int r = 0; r < h; r++) {
        int ya = y + r * sc, yb = ya + sc;
        if (yb <= 0 || ya >= SCR_H) {
            continue;
        }
        if (ya < 0) {
            ya = 0;
        }
        if (yb > SCR_H) {
            yb = SCR_H;
        }
        const char *src = rows[r];
        // one row of screen pixels, from lx = x + c0 * sc
        int solid = 0, k = 0;
        for (int c = c0; c <= c1; c++) {
            char ch = src[mirror ? w - 1 - c : c];
            bool o = ch != '.';
            uint16_t col = s_pal[(uint8_t)ch];
            for (int j = 0; j < sc; j++, k++) {
                line[k] = col;
                on[k] = o;
            }
            solid += o;
        }
        if (solid == 0) {
            continue;
        }
        const uint16_t *ln = line + skip;
        const bool *onp = on + skip;
        if (solid == c1 - c0 + 1) {
            // no clear pixel: copy the row
            for (int yy = ya; yy < yb; yy++) {
                memcpy(row_ptr(yy) + x0, ln, (size_t)n * sizeof(uint16_t));
            }
            continue;
        }
        for (int yy = ya; yy < yb; yy++) {
            uint16_t *p = row_ptr(yy) + x0;
            for (int i = 0; i < n; i++) {
                if (onp[i]) {
                    p[i] = ln[i];
                }
            }
        }
    }
}

// ---------------------------------------------------------------- helpers

static uint32_t rnd(void)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}

static int rndi(int a, int b)  // a..b
{
    return a + (int)(rnd() % (uint32_t)(b - a + 1));
}

static float rndf(void)
{
    return (float)(rnd() & 0xFFFF) / 65535.0f;
}

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() & 0xFFFF) / 65535.0f;
}

static int clampi(int v, int a, int b)
{
    return v < a ? a : v > b ? b : v;
}

static float row_y(int r)
{
    return (float)(MAP_TOP + r * TS);
}

static float col_cx(int c)
{
    return (float)(c * TS + TS / 2);
}

// Tile at a column and row. Out of the level: stone walls at the two ends,
// open sky above, nothing below.
static int tile(int c, int r)
{
    if (r < 0 || r >= MAP_H) {
        return T_EMPTY;
    }
    if (c < 0 || c >= s_w) {
        return T_STONE;
    }
    return L->map[r][c];
}

static bool is_solid(int t)
{
    return t == T_GROUND || t == T_STONE || t == T_SPRING;
}

static int tile_at(float x, float y)
{
    int c = (int)floorf(x / TS);
    int r = (int)floorf((y - MAP_TOP) / TS);
    return tile(c, r);
}

static void particles(float x, float y, int n, uint16_t c, float spread, float up)
{
    for (int i = 0; i < NPART && n > 0; i++) {
        if (s_part[i].life <= 0) {
            s_part[i] = (part_t){x, y, frand(-spread, spread), -frand(up * 0.3f, up), frand(0.3f, 0.7f), c};
            n--;
        }
    }
}

static void shake(float a)
{
    if (a > s_shake) {
        s_shake = a;
    }
}

static bool boss_alive(void)
{
    for (int i = 0; i < s_nent; i++) {
        if (L->ent[i].kind == E_BOSS && L->ent[i].state != S_DEAD) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- level builder

static void set_tile(int c, int r, uint8_t t)
{
    if (c >= 0 && c < MAX_W && r >= 0 && r < MAP_H) {
        L->map[r][c] = t;
    }
}

static void ground_col(int c, int g)
{
    for (int r = g; r < MAP_H; r++) {
        set_tile(c, r, T_GROUND);
    }
}

static ent_t *add_ent(int kind, float x, float y)
{
    if (s_nent >= MAX_ENT) {
        return NULL;
    }
    ent_t *e = &L->ent[s_nent++];
    memset(e, 0, sizeof(*e));
    e->kind = (uint8_t)kind;
    e->x = e->hx = x;
    e->y = e->hy = y;
    return e;
}

// coins on an arc over n columns; lift = rows at the top of the arc
static void coin_arc(int c0, int n, int base_row, int lift)
{
    for (int i = 0; i < n; i++) {
        float t = n > 1 ? (float)i / (float)(n - 1) : 0.5f;
        float up = (float)lift * 4.0f * t * (1.0f - t);
        add_ent(E_COIN, col_cx(c0 + i), row_y(base_row) + TS / 2 - up * TS);
    }
}

static void add_slime(int c, float d)
{
    ent_t *e = add_ent(E_SLIME, col_cx(c), row_y(s_gg));
    if (e) {
        e->vx = (rnd() & 1 ? 1 : -1) * (30.0f + 40.0f * d);
    }
}

static void seg_flat(int w, float d, bool monsters)
{
    for (int i = 0; i < w; i++) {
        ground_col(s_gc + i, s_gg);
    }
    if (monsters && w >= 5 && rndf() < 0.35f + 0.4f * d) {
        add_slime(s_gc + w / 2, d);
    }
    if (w >= 4 && rndf() < 0.5f) {
        coin_arc(s_gc + 1, w - 2, s_gg - 1, 2);
    }
    s_gc += w;
}

static void seg_step(float d)
{
    int ng = clampi(s_gg + rndi(1, 3) * (rnd() & 1 ? 1 : -1), 15, 22);
    if (ng == s_gg) {
        ng = s_gg > 18 ? s_gg - 2 : s_gg + 2;
    }
    if (ng < s_gg) {
        // a climb: the step face is stone
        for (int r = ng; r < s_gg; r++) {
            set_tile(s_gc, r, T_STONE);
        }
        ground_col(s_gc, s_gg);
        s_gc++;
    }
    s_gg = ng;
    seg_flat(rndi(3, 5), d, true);
}

static void seg_pit(float d)
{
    int w = rndi(2, 2 + (int)(2.0f * d + 0.5f));
    for (int i = 0; i < w; i++) {
        set_tile(s_gc + i, MAP_H - 1, T_SPIKE);
        L->pit[s_gc + i] = 1;
    }
    coin_arc(s_gc, w, s_gg - 1, 3);
    s_gc += w;
    s_gg = clampi(s_gg + rndi(-1, 1), 15, 22);
    seg_flat(rndi(3, 4), d, false);
}

static void seg_bridge(float d)
{
    int w = rndi(5, 7);
    for (int i = 0; i < w; i++) {
        set_tile(s_gc + i, MAP_H - 1, T_SPIKE);
        L->pit[s_gc + i] = 1;
    }
    int step = d > 0.6f ? 4 : 3;
    int h = s_gg - 2;
    for (int c = s_gc + 1; c + 1 < s_gc + w; c += step) {
        set_tile(c, h, T_PLAT);
        set_tile(c + 1, h, T_PLAT);
        add_ent(E_COIN, (float)((c + 1) * TS), row_y(h - 1) + TS / 2);
        h = s_gg - rndi(1, 4);
    }
    s_gc += w;
    s_gg = clampi(s_gg + rndi(-1, 1), 15, 22);
    seg_flat(3, d, false);
}

// A stone tower: climb the wooden steps on its left side.
static void seg_tower(float d)
{
    int top = clampi(s_gg - rndi(6, 7 + (int)(4.0f * d)), 4, 20);
    for (int i = 0; i < 2; i++) {
        ground_col(s_gc + i, s_gg);
    }
    for (int r = s_gg - 3; r > top + 1; r -= 3) {
        set_tile(s_gc, r, T_PLAT);
        set_tile(s_gc + 1, r, T_PLAT);
    }
    for (int i = 2; i < 5; i++) {
        for (int r = top; r < s_gg; r++) {
            set_tile(s_gc + i, r, T_STONE);
        }
        ground_col(s_gc + i, s_gg);
    }
    if (s_gg - top >= 5) {
        set_tile(s_gc + 3, top + 2, T_WINDOW);
    }
    coin_arc(s_gc + 2, 3, top - 1, 1);
    if (rndf() < 0.5f) {
        add_ent(E_GEM, col_cx(s_gc + 3), row_y(top - 3) + TS / 2);
    }
    if (d > 0.3f && rndf() < d) {
        // a bat hovers high over the tower top (not in the way down)
        ent_t *b = add_ent(E_BAT, col_cx(s_gc + 3), row_y(top - 5));
        if (b) {
            b->hang = false;
        }
    }
    s_gc += 5;
    seg_flat(2, d, false);
}

// A spring throws the knight up to a high ledge with a reward.
static void seg_spring(float d)
{
    for (int i = 0; i < 12; i++) {
        ground_col(s_gc + i, s_gg);
    }
    set_tile(s_gc + 1, s_gg, T_SPRING);
    int lr = clampi(s_gg - rndi(10, 13), 3, 20);
    for (int i = 3; i < 12; i++) {
        set_tile(s_gc + i, lr, T_PLAT);
    }
    for (int i = 4; i < 11; i++) {
        if (i == 7) {
            add_ent(rndf() < 0.35f ? E_HEART : E_GEM, col_cx(s_gc + i), row_y(lr - 1) + TS / 2);
        } else {
            add_ent(E_COIN, col_cx(s_gc + i), row_y(lr - 1) + TS / 2);
        }
    }
    s_gc += 12;
    (void)d;
}

// A castle hall: a stone roof, a back wall with windows and torches, bats under the roof.
static void seg_hall(float d)
{
    int w = rndi(6, 8);
    int ceil = s_gg - 7;
    for (int i = 0; i < w; i++) {
        int c = s_gc + i;
        ground_col(c, s_gg);
        set_tile(c, ceil, T_STONE);
        if ((i & 1) == 0) {
            set_tile(c, ceil - 1, T_STONE);
        }
        for (int r = ceil + 1; r < s_gg; r++) {
            uint8_t t = T_WALL;
            if (i % 3 == 1 && r == ceil + 2) {
                t = T_WINDOW;
            }
            if (i % 3 == 2 && r == ceil + 3) {
                t = T_TORCH;
            }
            if (i == w / 2 && r == ceil + 1) {
                t = T_BANNER;
            }
            set_tile(c, r, t);
        }
    }
    ent_t *b = add_ent(E_BAT, col_cx(s_gc + 2), row_y(ceil + 1));
    if (b) {
        b->hang = true;
    }
    if (d > 0.5f) {
        b = add_ent(E_BAT, col_cx(s_gc + w - 2), row_y(ceil + 1));
        if (b) {
            b->hang = true;
        }
    }
    if (rndf() < d) {
        add_slime(s_gc + w - 3, d);
    }
    coin_arc(s_gc + 1, w - 2, s_gg - 1, 1);
    s_gc += w;
}

// A ledge above the path with a rock under it: it falls when the knight comes.
static void seg_rock(float d)
{
    for (int i = 0; i < 6; i++) {
        ground_col(s_gc + i, s_gg);
    }
    int lr = s_gg - 8;
    set_tile(s_gc + 2, lr, T_STONE);
    set_tile(s_gc + 3, lr, T_STONE);
    add_ent(E_ROCK, (float)((s_gc + 3) * TS), row_y(lr + 1) + 20);
    coin_arc(s_gc + 1, 4, s_gg - 1, 1);
    s_gc += 6;
    (void)d;
}

static void seg_flag(void)
{
    for (int i = 0; i < 4; i++) {
        ground_col(s_gc + i, s_gg);
    }
    add_ent(E_FLAG, col_cx(s_gc + 2), row_y(s_gg));
    s_gc += 4;
}

// The door is in the last column: a knight that runs to the end wall is in the door.
static void seg_door(void)
{
    for (int i = 0; i < 7; i++) {
        ground_col(s_gc + i, s_gg);
    }
    for (int i = 4; i < 7; i++) {
        for (int r = s_gg - 4; r < s_gg; r++) {
            set_tile(s_gc + i, r, T_WALL);
        }
    }
    set_tile(s_gc + 4, s_gg - 3, T_TORCH);
    add_ent(E_DOOR, col_cx(s_gc + 6), row_y(s_gg));
    s_gc += 7;
}

// The arena of a boss level: a flat floor with two torches, the SLIME KING in the middle.
static void seg_arena(int n)
{
    int w = 14;
    for (int i = 0; i < w; i++) {
        ground_col(s_gc + i, s_gg);
    }
    ent_t *b = add_ent(E_BOSS, col_cx(s_gc + 9), row_y(s_gg));
    if (b) {
        b->hx = (float)(3 + n / 3);  // the HP
        b->hy = 0;                   // the flash timer of a hit (add_ent put the home y here)
        b->tx = col_cx(s_gc + 1);    // the arena
        b->ty = col_cx(s_gc + w - 1);
        b->vx = -1;
        b->state = S_IDLE;
    }
    s_gc += w;
}

static void build_level(int n)
{
    memset(L, 0, sizeof(*L));
    s_nent = 0;
    s_rng = 0x9E3779B9u ^ (uint32_t)(n * 7919 + 17);
    float d = n / 7.0f;
    if (d > 1) {
        d = 1;
    }
    s_gc = 0;
    s_gg = 21;
    seg_flat(6, 0, false);
    int nseg = 10 + 2 * n;
    if (nseg > 24) {
        nseg = 24;
    }
    for (int i = 0; i < nseg && s_gc < MAX_W - 40; i++) {
        if (i > 0 && i % 4 == 0) {
            seg_flag();
        }
        int w_flat = 20, w_step = 15, w_pit = 15 + (int)(10 * d), w_tower = 12, w_spring = 9;
        int w_bridge = (int)(12 * d), w_hall = n >= 1 ? 6 + (int)(8 * d) : 0, w_rock = (int)(10 * d);
        int total = w_flat + w_step + w_pit + w_tower + w_spring + w_bridge + w_hall + w_rock;
        int k = rndi(0, total - 1);
        if ((k -= w_flat) < 0) {
            seg_flat(rndi(5, 8), d, true);
        } else if ((k -= w_step) < 0) {
            seg_step(d);
        } else if ((k -= w_pit) < 0) {
            seg_pit(d);
        } else if ((k -= w_tower) < 0) {
            seg_tower(d);
        } else if ((k -= w_spring) < 0) {
            seg_spring(d);
        } else if ((k -= w_bridge) < 0) {
            seg_bridge(d);
        } else if ((k -= w_hall) < 0) {
            seg_hall(d);
        } else {
            seg_rock(d);
        }
    }
    seg_flat(3, d, false);
    if (n % 3 == 2) {
        seg_arena(n);  // each 3rd level: a boss before the door
    }
    seg_door();
    s_w = s_gc;
    s_theme = &THEMES[n % 4];
    // background profiles: sums of sines that repeat each BG_P px
    for (int x = 0; x < BG_P; x++) {
        float a = x * (6.2831853f / BG_P);
        float m = 90 + 44 * sinf(2 * a) + 26 * sinf(5 * a + 1.3f) + 12 * sinf(13 * a + 0.7f);
        float h = 30 + 16 * sinf(3 * a) + 10 * sinf(8 * a + 2.1f);
        L->mtn[x] = (uint8_t)m;
        L->hill[x] = (uint8_t)h;
    }
}

// ---------------------------------------------------------------- game flow

static void set_theme(const theme_t *t)
{
    s_theme = t;
    for (int y = 0; y < WORLD_H; y++) {
        float k = y < 460 ? y / 460.0f : 1.0f;
        k = k * k;
        s_sky[y] = rgb((uint8_t)(t->sky_top[0] + (t->sky_low[0] - t->sky_top[0]) * k),
                       (uint8_t)(t->sky_top[1] + (t->sky_low[1] - t->sky_top[1]) * k),
                       (uint8_t)(t->sky_top[2] + (t->sky_low[2] - t->sky_top[2]) * k));
    }
    c_mtn = rgb(t->mtn[0], t->mtn[1], t->mtn[2]);
    c_snow = rgb(t->snow[0], t->snow[1], t->snow[2]);
    c_castle = rgb(t->castle[0], t->castle[1], t->castle[2]);
    c_hill = rgb(t->hill[0], t->hill[1], t->hill[2]);
    c_hill_top = rgb(t->hill_top[0], t->hill_top[1], t->hill_top[2]);
}

static void place_at_start(void)
{
    s_px = col_cx(2);
    s_py = row_y(21);
    s_cpx = s_px;
    s_cpy = s_py;
    s_vx = s_vy = 0;
    s_face = 1;
    s_cam = 0;
}

static void start_level(int n, int64_t now)
{
    s_level = n;
    build_level(n);
    set_theme(s_theme);
    place_at_start();
    s_inv = 0;
    s_combo = 0;
    s_acc = 0;
    s_jbuf = s_coyote = 0;
    s_start_at = now;
    s_state = ST_PLAY;
    imu_set_level();
}

static void new_game(int64_t now)
{
    s_hearts = START_HEARTS;
    s_coins = 0;
    s_score = 0;
    start_level(0, now);
    tune_play(TUNE_KNIGHT);
}

static void game_over(void)
{
    s_state = ST_OVER;
    s_state_t = 0;
    audio_drone(0, 0, 0, W_SAW);
    sfx_play(SFX_GAME_OVER);
    s_new_best = s_score > s_best;
    if (s_new_best) {
        s_best = s_score;
        store_set("knight_best", s_best);
    }
}

// A monster or a rock hits the knight: a heart and a knock back.
static void hurt(float from_x)
{
    if (s_inv > 0 || s_state != ST_PLAY) {
        return;
    }
    s_hearts--;
    s_combo = 0;
    particles(s_px, s_py - HB_H / 2, 10, rgb(255, 80, 90), 150, 250);
    if (s_hearts <= 0) {
        s_hearts = 0;
        s_state = ST_DYING;
        s_state_t = 0;
        s_vy = -500;
        sfx_play(SFX_DIE);
        return;
    }
    s_inv = HURT_TIME;
    shake(5);
    s_freeze = 0.08f;
    s_vx = (s_px < from_x ? -1.0f : 1.0f) * 220.0f;
    s_vy = -380;
    s_ground = false;
    sfx_play(SFX_SHIELD_HIT);
}

// Spikes or a pit: a heart, then back to the last flag.
static void fall_death(bool pit)
{
    if (s_state != ST_PLAY) {
        return;
    }
    s_hearts--;
    s_combo = 0;
    s_state = ST_DYING;
    s_state_t = 0;
    s_vy = pit ? 0 : -420;
    s_vx = 0;
    sfx_play(pit ? SFX_FALL : SFX_DIE);
    if (!pit) {
        particles(s_px, s_py - 20, 12, rgb(255, 80, 90), 150, 300);
    }
}

static void respawn(void)
{
    s_px = s_cpx;
    s_py = s_cpy;
    s_vx = s_vy = 0;
    s_inv = 1.5f;
    s_state = ST_PLAY;
    s_jbuf = 0;
    s_cam = s_px - SCR_W / 2;
#if !BOARD_BAR_SCREEN
    s_cam_ref = s_py;
    s_camy = s_py - CAM_FEET;
#endif
}

// ---------------------------------------------------------------- physics

static float target_vx(void)
{
    if (!imu_ok()) {
        return 0;
    }
    float tx, ty;
    imu_tilt_logical(&tx, &ty);
    // a small tilt is enough (full speed at about 0.13 g, 7.5 degrees), so the
    // screen stays easy to see
    float a = fabsf(tx) - 0.03f;
    if (a <= 0) {
        return 0;
    }
    float k = a / 0.10f;
    if (k > 1) {
        k = 1;
    }
    return (tx > 0 ? 1.0f : -1.0f) * k * RUN_V;
}

static void collide_x(void)
{
    float top = s_py - HB_H, bot = s_py;
    float ys[4] = {top + 1, top + 18, top + 36, bot - 1};
    if (s_vx > 0) {
        float xr = s_px + HB_W / 2;
        for (int i = 0; i < 4; i++) {
            if (is_solid(tile_at(xr, ys[i]))) {
                s_px = floorf(xr / TS) * TS - HB_W / 2 - 0.01f;
                s_vx = 0;
                return;
            }
        }
    } else if (s_vx < 0) {
        float xl = s_px - HB_W / 2;
        for (int i = 0; i < 4; i++) {
            if (is_solid(tile_at(xl, ys[i]))) {
                s_px = (floorf(xl / TS) + 1) * TS + HB_W / 2 + 0.01f;
                s_vx = 0;
                return;
            }
        }
    }
}

static void land(float y, float vy_before)
{
    s_py = y;
    s_vy = 0;
    if (!s_ground && vy_before > 600) {
        sfx_tone(140, 60, 70, W_TRI, 45);
        particles(s_px, s_py, 10, rgb(200, 190, 170), 110, 80);
        shake(2);
    } else if (!s_ground && vy_before > 300) {
        particles(s_px, s_py, 4, rgb(180, 170, 160), 70, 50);  // a small dust puff
    }
    s_ground = true;
    s_combo = 0;
}

static void collide_y(float old_bot)
{
    bool was_ground = s_ground;
    s_ground = false;
    float xs[3] = {s_px - HB_W / 2 + 1, s_px, s_px + HB_W / 2 - 1};
    if (s_vy >= 0) {
        for (int i = 0; i < 3; i++) {
            int c = (int)floorf(xs[i] / TS);
            int r = (int)floorf((s_py - MAP_TOP) / TS);
            int t = tile(c, r);
            float top = row_y(r);
            bool hit = is_solid(t) || (t == T_PLAT && old_bot <= top + 0.5f);
            if (hit) {
                float vy = s_vy;
                s_ground = was_ground;
                land(top, vy);
                if (t == T_SPRING) {
                    s_vy = -SPRING_V;
                    s_ground = false;
                    s_spring_t = 0.3f;
                    s_spring_c = c;
                    s_spring_r = r;
                    sfx_play(SFX_SPRING);
                }
                return;
            }
        }
    } else {
        float top = s_py - HB_H;
        for (int i = 0; i < 3; i++) {
            if (is_solid(tile_at(xs[i], top))) {
                int r = (int)floorf((top - MAP_TOP) / TS);
                s_py = row_y(r + 1) + HB_H + 0.01f;
                s_vy = 0;
                return;
            }
        }
    }
}

static void player_step(float dt, float want)
{
    float acc = s_ground ? 2000.0f : 1300.0f;
    if (s_inv > HURT_TIME - 0.35f) {
        acc = 300;  // the knock back wins for a moment
    }
    if (s_vx < want) {
        s_vx += acc * dt;
        if (s_vx > want) {
            s_vx = want;
        }
    } else if (s_vx > want) {
        s_vx -= acc * dt;
        if (s_vx < want) {
            s_vx = want;
        }
    }
    if (s_coyote > 0) {
        s_coyote -= dt;
    }
    if (s_jbuf > 0) {
        s_jbuf -= dt;
    }
    if (s_jbuf > 0 && (s_ground || s_coyote > 0)) {
        s_vy = -JUMP_V;
        s_ground = false;
        s_coyote = 0;
        s_jbuf = 0;
        sfx_play(SFX_JUMP);
        if (!s_hold) {
            s_vy *= 0.75f;  // a short tap: a lower jump
        }
    }
    s_vy += GRAV * dt;
    if (s_vy > MAX_FALL) {
        s_vy = MAX_FALL;
    }

    s_px += s_vx * dt;
    collide_x();
    bool was_ground = s_ground;
    float old_bot = s_py;
    s_py += s_vy * dt;
    collide_y(old_bot);
    if (was_ground && !s_ground && s_vy >= 0) {
        s_coyote = COYOTE;
    }
    if (fabsf(s_vx) > 10) {
        s_face = s_vx > 0 ? 1 : -1;
    }
    if (s_ground) {
        s_run_dist += fabsf(s_vx) * dt;
    }

    // spikes: the lower part of the box in a spike tile
    for (int i = 0; i < 2; i++) {
        float x = s_px + (i ? HB_W / 2 - 3 : -HB_W / 2 + 3);
        int c = (int)floorf(x / TS), r = (int)floorf((s_py - 1 - MAP_TOP) / TS);
        if (tile(c, r) == T_SPIKE && s_py - row_y(r) > 9) {
            fall_death(false);
            return;
        }
    }
    if (s_py - HB_H > WORLD_H + 20) {
        fall_death(true);
    }
}

// ---------------------------------------------------------------- things

static bool overlap(float ax0, float ay0, float ax1, float ay1, float bx0, float by0, float bx1, float by1)
{
    return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
}

// box of a monster
static void ent_box(const ent_t *e, float *x0, float *y0, float *x1, float *y1)
{
    float hw = 14, h = 24;
    if (e->kind == E_BAT) {
        hw = 13;
        h = 16;
    }
    if (e->kind == E_ROCK) {
        hw = 11;
        h = 22;
    }
    *x0 = e->x - hw;
    *x1 = e->x + hw;
    *y1 = e->y;
    *y0 = e->y - h;
}

static void kill(ent_t *e)
{
    e->state = S_DEAD;
    e->t = 0;
    e->vy = -150;
    s_combo++;
    s_score += 25u * (uint32_t)s_combo;
    shake(2.5f);
    s_freeze = 0.05f;
    particles(e->x, e->y - 10, 8, e->kind == E_SLIME ? rgb(120, 240, 190) : rgb(170, 120, 220), 140, 200);
    sfx_play(SFX_STOMP);
}

static void update_monster(ent_t *e, float dt)
{
    float pcx = s_px, pby = s_py;
    switch (e->kind) {
    case E_SLIME: {
        if (e->state == S_DEAD) {
            break;
        }
        e->t += dt;
        float dir = e->vx > 0 ? 1.0f : -1.0f;
        float ahead = e->x + dir * 16;
        bool wall = is_solid(tile_at(ahead, e->y - 12));
        int below = tile_at(ahead, e->y + 4);
        if (wall || !(is_solid(below) || below == T_PLAT)) {
            e->vx = -e->vx;
        } else {
            e->x += e->vx * dt;
        }
        break;
    }
    case E_BAT: {
        if (e->state == S_DEAD) {
            break;
        }
        e->t += dt;
        float spd = 1.0f + 0.08f * (s_level > 8 ? 8 : s_level);
        if (e->state == S_IDLE) {
            e->x = e->hx;
            e->y = e->hy + (e->hang ? 0 : 4 * fsin(e->t * 3));
            // the knight is below and near: first a warning (a drop and a squeak)
            if (e->t > 1.2f && fabsf(pcx - e->hx) < 110 && pby - HB_H > e->hy - 10 && s_state == ST_PLAY) {
                e->state = S_WARN;
                e->t = 0;
                e->hang = false;
                sfx_tone(2300, 1700, 90, W_SQUARE, 22);
            }
        } else if (e->state == S_WARN) {
            e->y = e->hy + 12 * (e->t / 0.4f);
            if (e->t > 0.4f) {
                // dive to the place of the knight now: a change of speed gets away
                e->state = S_ACTIVE;
                e->t = 0;
                e->tx = pcx;
                e->ty = pby - HB_H / 2 + 10;
                sfx_tone(1500, 500, 320, W_TRI, 28);
            }
        } else if (e->state == S_ACTIVE) {
            // a swoop: down to the knight, then up on the far side
            float k = e->t * spd / 1.3f;
            if (k >= 1) {
                e->state = S_RETURN;
                e->t = 0;
                e->tx = e->x;
                e->ty = e->y;
                break;
            }
            float side = e->tx > e->hx ? 1.0f : -1.0f;
            float xe = e->tx + side * 70;
            float y0 = e->hy + 12;  // the dive starts where the warning ends
            e->x = e->hx + (xe - e->hx) * k;
            float sn = fsin(k * 3.14159f);
            e->y = y0 + (e->ty - y0) * sn * sn;  // high for longer, low only at the target
        } else if (e->state == S_RETURN) {
            float k = e->t / 0.9f;
            if (k >= 1) {
                e->state = S_IDLE;
                e->t = 0;
                e->x = e->hx;
                e->y = e->hy;
                break;
            }
            if (e->hang) {
                e->hang = false;
            }
            e->x = e->tx + (e->hx - e->tx) * k;
            e->y = e->ty + (e->hy - e->ty) * k;
        }
        break;
    }
    case E_ROCK:
        if (e->state == S_DEAD) {
            break;
        }
        e->t += dt;
        if (e->state == S_IDLE) {
            if (fabsf(pcx - e->x) < 44 && pby > e->y && s_state == ST_PLAY) {
                e->state = S_RETURN;  // shakes first
                e->t = 0;
                sfx_tone(90, 60, 380, W_NOISE, 40);
            }
        } else if (e->state == S_RETURN) {
            if (e->t > 0.45f) {
                e->state = S_ACTIVE;
                e->vy = 0;
            }
        } else if (e->state == S_ACTIVE) {
            e->vy += GRAV * dt;
            e->y += e->vy * dt;
            if (is_solid(tile_at(e->x, e->y)) || e->y > WORLD_H + 40) {
                e->state = S_DEAD;
                e->t = 0;
                if (e->y < WORLD_H) {
                    particles(e->x, e->y - 8, 12, rgb(130, 132, 150), 160, 260);
                    sfx_play(SFX_CRUMBLE);
                }
            }
        }
        break;
    default:
        break;
    }
    if (e->state == S_DEAD) {
        e->t += dt;
    }
}

static void update_things(float dt, int64_t now)
{
    float bx0 = s_px - HB_W / 2, bx1 = s_px + HB_W / 2, by0 = s_py - HB_H, by1 = s_py;
    for (int i = 0; i < s_nent; i++) {
        ent_t *e = &L->ent[i];
        if (e->kind == E_NONE) {
            continue;
        }
        if (e->x < s_cam - 400 || e->x > s_cam + SCR_W + 400) {
            continue;
        }
        switch (e->kind) {
        case E_COIN:
        case E_GEM:
        case E_HEART:
            if (s_state == ST_PLAY && overlap(bx0, by0, bx1, by1, e->x - 10, e->y - 10, e->x + 10, e->y + 10)) {
                if (e->kind == E_COIN) {
                    s_coins++;
                    s_score += 10;
                    sfx_play(SFX_COIN);
                } else if (e->kind == E_GEM) {
                    s_score += 50;
                    sfx_play(SFX_POWERUP);
                } else {
                    if (s_hearts < START_HEARTS) {
                        s_hearts++;
                    } else {
                        s_score += 50;
                    }
                    sfx_play(SFX_POWERUP);
                }
                particles(e->x, e->y, 6, e->kind == E_COIN ? rgb(255, 220, 80) : rgb(140, 220, 255), 90, 160);
                e->kind = E_NONE;
            }
            break;
        case E_FLAG:
            if (e->state == S_IDLE && s_state == ST_PLAY && fabsf(s_px - e->x) < 20 && by1 > e->y - 60) {
                e->state = S_ACTIVE;
                e->t = 0;
                s_cpx = e->x;
                s_cpy = e->y;
                s_score += 20;
                sfx_play(SFX_CHECKPOINT);
            }
            e->t += dt;
            break;
        case E_DOOR:
            e->t += dt;
            if (boss_alive()) {
                break;  // the bars stay until the boss is beaten
            }
            if (s_state == ST_PLAY && fabsf(s_px - e->x) < 16 && s_py > e->y - 48 && s_py <= e->y + 1) {
                s_state = ST_CLEAR;
                s_state_t = 0;
                s_score += 200 + 100u * (uint32_t)s_hearts;
                sfx_play(SFX_WIN);
                audio_drone(0, 0, 0, W_SAW);
            }
            break;
        case E_BOSS: {
            update_boss(e, dt);
            if (e->state == S_DEAD || s_state != ST_PLAY) {
                break;
            }
            if (!overlap(bx0, by0, bx1, by1, e->x - BOSS_HW, e->y - BOSS_H, e->x + BOSS_HW, e->y)) {
                break;
            }
            if (s_vy > 50 && by1 - (e->y - BOSS_H) < 24) {
                boss_hit(e);  // a stomp on its crown
                s_vy = -STOMP_V * 1.2f;
                s_ground = false;
            } else {
                hurt(e->x);
            }
            break;
        }
        default:
            update_monster(e, dt);
            if (e->state == S_DEAD) {
                if (e->t > 1.0f) {
                    e->kind = E_NONE;
                }
                break;
            }
            if (s_state != ST_PLAY) {
                break;
            }
            float x0, y0, x1, y1;
            ent_box(e, &x0, &y0, &x1, &y1);
            if (!overlap(bx0, by0, bx1, by1, x0, y0, x1, y1)) {
                break;
            }
            if (e->kind == E_ROCK) {
                if (e->state == S_ACTIVE) {
                    hurt(e->x);
                }
                break;
            }
            // a stomp: falling, with the feet in the upper part of the monster
            if (s_vy > 50 && by1 - y0 < 18) {
                kill(e);
                s_vy = -(s_hold ? STOMP_V * 1.3f : STOMP_V);
                s_ground = false;
            } else {
                hurt(e->x);
            }
            break;
        }
    }
    (void)now;
}

// The sword: a swing in front of the knight cuts the monsters (and the falling rocks) in its reach.
static void boss_hit(ent_t *e);
static void slash(void)
{
    s_slash_t = SLASH_T;
    sfx_tone(1800, 500, 110, W_NOISE, 26);
    float x0 = s_face > 0 ? s_px - 8 : s_px - SLASH_REACH, x1 = s_face > 0 ? s_px + SLASH_REACH : s_px + 8;
    float y0 = s_py - HB_H - 14, y1 = s_py + 14;
    for (int i = 0; i < s_nent; i++) {
        ent_t *e = &L->ent[i];
        if (e->state == S_DEAD) {
            continue;
        }
        if (e->kind != E_SLIME && e->kind != E_BAT && e->kind != E_ROCK && e->kind != E_BOSS) {
            continue;
        }
        float ex0, ey0, ex1, ey1;
        if (e->kind == E_BOSS) {
            ex0 = e->x - BOSS_HW;
            ex1 = e->x + BOSS_HW;
            ey0 = e->y - BOSS_H;
            ey1 = e->y;
        } else {
            ent_box(e, &ex0, &ey0, &ex1, &ey1);
        }
        if (!overlap(x0, y0, x1, y1, ex0, ey0, ex1, ey1)) {
            continue;
        }
        particles(e->x, e->y - 14, 6, rgb(255, 240, 180), 160, 120);  // sparks
        if (e->kind == E_BOSS) {
            boss_hit(e);
        } else if (e->kind == E_ROCK) {
            e->state = S_DEAD;
            e->t = 0;
            s_score += 30;
            particles(e->x, e->y - 10, 12, rgb(130, 132, 150), 160, 220);
            sfx_play(SFX_CRUMBLE);
            shake(2);
        } else {
            kill(e);
        }
    }
}

// a hit on the boss: the HP goes down; at 0 it bursts, and the door opens
static void boss_hit(ent_t *e)
{
    if (e->hy > 0) {
        return;  // (it flashes: no second hit in 0.5 s)
    }
    e->hx -= 1;
    e->hy = 0.5f;
    shake(4);
    s_freeze = 0.08f;
    sfx_tone(220, 90, 160, W_SQUARE, 34);
    if (e->hx <= 0) {
        e->state = S_DEAD;
        e->t = 0;
        s_score += 500;
        shake(8);
        s_freeze = 0.15f;
        for (int k = 0; k < 4; k++) {
            particles(e->x, e->y - 26, 10, k & 1 ? rgb(120, 240, 190) : rgb(255, 212, 64), 260, 320);
        }
        sfx_play(SFX_WIN);
    }
}

// the boss: it hops toward the knight in its arena; a hop lands with a shake
static void update_boss(ent_t *e, float dt)
{
    if (e->state == S_DEAD) {
        e->t += dt;
        return;
    }
    e->t += dt;
    if (e->hy > 0) {
        e->hy -= dt;
    }
    if (e->state == S_IDLE) {
        if (fabsf(s_px - e->x) < SCR_W * 0.7f && s_state == ST_PLAY) {
            e->state = S_ACTIVE;  // it sees the knight: a roar
            e->t = 0;
            sfx_tone(90, 50, 600, W_SAW, 50);
            shake(3);
        }
        return;
    }
    bool ground = e->vy == 0;
    if (ground && e->t > 1.1f) {
        e->t = 0;
        e->vy = -560;
        e->vx = (s_px < e->x ? -1.0f : 1.0f) * 130.0f;
    }
    if (!ground) {
        e->vy += GRAV * dt;
        e->x += e->vx * dt;
        e->y += e->vy * dt;
        if (e->x < e->tx) {
            e->x = e->tx;
        }
        if (e->x > e->ty) {
            e->x = e->ty;
        }
        int r = (int)floorf((e->y - MAP_TOP) / TS);
        if (e->vy > 0 && is_solid(tile((int)floorf(e->x / TS), r))) {
            e->y = row_y(r);
            e->vy = 0;
            e->vx = 0;
            shake(3);
            particles(e->x, e->y, 10, rgb(80, 216, 168), 140, 90);
            sfx_tone(80, 40, 160, W_TRI, 50);
        }
    }
}

// the growl of the nearest monster
static void update_growl(int64_t now)
{
    float best = GROWL_DIST;
    int kind = 0;
    for (int i = 0; i < s_nent; i++) {
        const ent_t *e = &L->ent[i];
        if ((e->kind != E_SLIME && e->kind != E_BAT) || e->state == S_DEAD) {
            continue;
        }
        float d = fabsf(e->x - s_px);
        if (d < best) {
            best = d;
            kind = e->kind;
        }
    }
    if (kind == 0 || s_state != ST_PLAY) {
        audio_drone(0, 0, 0, W_SAW);
        return;
    }
    float k = 1.0f - best / GROWL_DIST;
    float hz = (kind == E_SLIME ? 58.0f : 120.0f) + 8.0f * fsin(now * 0.02f);
    audio_drone(0, hz, (int)(24 * k * k), W_SAW);
}

// ---------------------------------------------------------------- app

static void knight_init(void)
{
    pal_init();
    L = heap_caps_malloc(sizeof(level_t), MALLOC_CAP_SPIRAM);
    if (!L) {
        L = heap_caps_malloc(sizeof(level_t), MALLOC_CAP_8BIT);
    }
    s_best = store_get("knight_best", 0);
    c_text = rgb(255, 255, 255);
    c_accent = rgb(255, 212, 64);
    s_state = ST_TITLE;
    if (L) {
        build_level(0);
        set_theme(s_theme);
        place_at_start();
    }
}

// the settings panel: RESTART (a hold of 1 s, only in a game: the game is lost)
static const pitem_t KNT_ITEMS[] = {
        {PI_ACT2, 0, 0, 0, {"RESTART", "מחדש"}, NULL, NULL},
};
static bool knt_item_shown(int id)
{
    (void)id;
    return s_state == ST_PLAY || s_state == ST_DYING;
}
static void knt_item_set(int id, int v)
{
    (void)id;
    (void)v;
    new_game(s_last);
}
// the panel went away: the board can be in another position now: take it as level
static void knt_panel_resume(void)
{
    if (s_state == ST_PLAY) {
        imu_set_level();
    }
}
static const pitems_t KNT_PANEL = {KNT_ITEMS, 1, knt_item_shown, NULL, knt_item_set, NULL, knt_panel_resume};

static void knight_enter(int64_t now)
{
    sysui_panel_items(&KNT_PANEL);
    s_last = now;
    s_hold = false;
    if (s_state == ST_PLAY) {
        // back from the menu: the level goes on; the new pose is level
        s_start_at = now;
        imu_set_level();
    }
}

static void knight_leave(void)
{
    audio_drone(0, 0, 0, W_SAW);
}

static void knight_input(const input_event_t *ev)
{
    if (!L) {
        return;
    }
    switch (ev->kind) {
    case IN_DOWN:
        s_hold = true;
        if (s_state == ST_PLAY) {
            // in the air (not just before a landing): the sword; else a jump (buffered)
            bool air = !s_ground && s_coyote <= 0;
            if (air) {
                float ground = WORLD_H + 100;
                int c = (int)floorf(s_px / TS);
                for (int r = (int)floorf((s_py - MAP_TOP) / TS); r < MAP_H; r++) {
                    if (r < 0) {
                        continue;
                    }
                    int t = tile(c, r);
                    if (is_solid(t) || t == T_PLAT) {
                        ground = row_y(r);
                        break;
                    }
                }
                float t = JUMP_BUF, fall = s_vy * t + 0.5f * GRAV * t * t;
                if (s_vy > 0 && ground - s_py <= fall) {
                    air = false;  // it lands in 0.13 s: a jump
                }
            }
            if (air && s_slash_t <= 0) {
                slash();
            } else {
                s_jbuf = JUMP_BUF;
            }
        }
        break;
    case IN_UP:
        s_hold = false;
        if (s_state == ST_PLAY && s_vy < 0) {
            s_vy *= JUMP_CUT;
        }
        break;
    case IN_TAP:
        if (s_state == ST_TITLE || (s_state == ST_OVER && s_state_t > 0.8f)) {
            new_game(ev->t_ms);
        } else if (s_state == ST_CLEAR && s_state_t > 0.8f) {
            if (s_hearts < START_HEARTS) {
                s_hearts++;
            }
            start_level(s_level + 1, ev->t_ms);
            sfx_play(SFX_CLICK);
        }
        break;
    default:
        break;
    }
}

static void knight_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }
    if (!L) {
        return;
    }

    for (int i = 0; i < NPART; i++) {
        part_t *p = &s_part[i];
        if (p->life > 0) {
            p->life -= dt;
            p->vy += 700 * dt;
            p->x += p->vx * dt;
            p->y += p->vy * dt;
        }
    }
    if (s_spring_t > 0) {
        s_spring_t -= dt;
    }
    s_state_t += dt;
    s_shake_t += dt;
    if (s_shake > 0) {
        s_shake -= dt * 14;
        if (s_shake < 0) {
            s_shake = 0;
        }
    }
    // embers from the torches near the screen
    if ((s_state == ST_PLAY || s_state == ST_CLEAR) && rndf() < dt * 6) {
        int c0 = (int)floorf(s_cam / TS), c1 = (int)floorf((s_cam + SCR_W) / TS);
        int c = rndi(c0, c1);
        for (int r = 0; r < MAP_H; r++) {
            if (tile(c, r) == T_TORCH) {
                particles(col_cx(c), row_y(r) + 6, 1, rgb(255, 170, 60), 20, 120);
                break;
            }
        }
    }

    switch (s_state) {
    case ST_PLAY: {
        if (now - s_start_at < 400) {
            imu_set_level();  // the hand still moves after the tap
        }
        if (s_freeze > 0) {
            s_freeze -= dt;  // the hit stop: the world waits
            break;
        }
        if (s_slash_t > 0) {
            s_slash_t -= dt;
        }
        if (s_inv > 0) {
            s_inv -= dt;
        }
        float want = target_vx();
        s_acc += dt;
        while (s_acc >= STEP && s_state == ST_PLAY) {
            player_step(STEP, want);
            s_acc -= STEP;
        }
        s_acc = s_state == ST_PLAY ? s_acc : 0;
        update_things(dt, now);
        update_growl(now);
        break;
    }
    case ST_DYING:
        s_vy += GRAV * dt;
        s_py += s_vy * dt;
        audio_drone(0, 0, 0, W_SAW);
        if (s_state_t > 1.0f) {
            if (s_hearts <= 0) {
                game_over();
            } else {
                respawn();
            }
        }
        break;
    case ST_CLEAR:
        update_things(dt, now);
        if (s_state_t > 3.5f) {
            if (s_hearts < START_HEARTS) {
                s_hearts++;
            }
            start_level(s_level + 1, now);
        }
        break;
    case ST_TITLE:
    case ST_OVER:
        s_cam += 18 * dt;
        if (s_cam > s_w * TS - SCR_W) {
            s_cam = 0;
        }
        update_things(dt, now);
        break;
    }

    // the camera leads a little in the run direction
    if (s_state == ST_PLAY || s_state == ST_CLEAR) {
        // the look-ahead: a quarter of the width in the run direction (a slow spring: no jump at a turn)
        float target = fabsf(s_vx) > 40 ? (s_vx > 0 ? 1.0f : -1.0f) * SCR_W * 0.22f : s_lead * 0.98f;
        s_lead += (target - s_lead) * (dt * 2.5f > 1 ? 1 : dt * 2.5f);
        float want = s_px - SCR_W / 2 + s_lead;
        float k = dt * 6 > 1 ? 1 : dt * 6;
        s_cam += (want - s_cam) * k;
    }
    float max_cam = (float)(s_w * TS - SCR_W);
    if (s_cam > max_cam) {
        s_cam = max_cam;
    }
    if (s_cam < 0) {
        s_cam = 0;
    }

#if !BOARD_BAR_SCREEN
    // Up and down: the camera follows the feet at the last landing (a jump does
    // not move it), and a fall below that line. The knight always stays on the
    // screen: the head at least 30 px below the top, the feet 8 px above the bottom.
    if (s_ground || s_py > s_cam_ref) {
        s_cam_ref = s_py;
    }
    if (s_state == ST_TITLE || s_state == ST_OVER) {
        s_cam_ref = row_y(21);
    }
    float ky = dt * 5 > 1 ? 1 : dt * 5;
    s_camy += (s_cam_ref - CAM_FEET - s_camy) * ky;
    if (s_state == ST_PLAY || s_state == ST_CLEAR) {
        if (s_camy > s_py - 60 - CAM_HEAD) {
            s_camy = s_py - 60 - CAM_HEAD;
        }
        if (s_camy < s_py - SCR_H + CAM_LOW) {
            s_camy = s_py - SCR_H + CAM_LOW;
        }
    }
    if (s_camy > WORLD_H - SCR_H) {
        s_camy = WORLD_H - SCR_H;
    }
    if (s_camy < 0) {
        s_camy = 0;
    }
    // the background moves less than the level (it is far): blocks of 3 rows
#if BOARD_UI_TABLET || BOARD_ROUND
    // (the Tab5 and the round frame: a taller screen, so less offset; the last sky row stays inside s_sky[])
    s_bg_off = ((int)(s_camy * 0.7f) + 60) / 3 * 3;
    if (s_bg_off > WORLD_H - SCR_H) {
        s_bg_off = (WORLD_H - SCR_H) / 3 * 3;
    }
#else
    s_bg_off = ((int)(s_camy * 0.7f) + 100) / 3 * 3;
#endif
#endif
}

// ---------------------------------------------------------------- drawing

// Far mountains, a castle and hills, in blocks of 3 x 3 pixels (like the art):
// each block row is made once and copied to 3 screen rows.
#define BG_B    3
#define BG_N    ((SCR_W + BG_B - 1) / BG_B)
#define BG_NMAX ((SCR_MAX + BG_B - 1) / BG_B)

static int castle_at(int bx)
{
    int m = bx % 360;
    if (m < 0) {
        m += 360;
    }
    if (m >= 30 && m < 66) {
        return 250 - (((m - 30) / 6) % 2 == 0 ? 8 : 0);
    }
    if (m >= 150 && m < 178) {
        int a = m - 164;
        return 296 - (14 - (a < 0 ? -a : a)) * 4;  // a pointed roof
    }
    if (m >= 250 && m < 290) {
        return 282 - (((m - 250) / 6) % 2 == 0 ? 8 : 0);
    }
    return 392 - ((m / 8) % 2 ? 6 : 0);
}

// the near castle wall of the background: crenels each 12 px, a tower each 300 px (its top row)
static int wall_at(int bx)
{
    int m = bx % 300;
    if (m < 0) {
        m += 300;
    }
    if (m >= 120 && m < 168) {
        return 372 - (((m - 120) / 8) % 2 == 0 ? 8 : 0);  // a tower
    }
    return 414 - ((m / 12) % 2 ? 6 : 0);
}

// a warm light: the pixels in the circle get brighter toward the colour (screen coordinates)
static void glow(int cx, int cy, int r, int R, int G, int B, int strength)
{
    if (cy + r < 0 || cy - r >= SCR_H || cx + r < 0 || cx - r >= SCR_W) {
        return;
    }
    for (int y = cy - r; y <= cy + r; y++) {
        if ((unsigned)y >= (unsigned)SCR_H) {
            continue;
        }
        uint16_t *row = row_ptr(y);
        int dy = y - cy;
        for (int x = cx - r; x <= cx + r; x++) {
            if ((unsigned)x >= (unsigned)SCR_W) {
                continue;
            }
            int dx = x - cx, d2 = dx * dx + dy * dy;
            if (d2 >= r * r) {
                continue;
            }
            float k = 1 - sqrtf((float)d2) / (float)r;
            int a = (int)((float)strength * k * k);
            if (a < 6) {
                continue;
            }
            uint16_t n = (uint16_t)((row[x] >> 8) | (row[x] << 8));
            int rr = (n >> 11) << 3, gg = ((n >> 5) & 63) << 2, bb = (n & 31) << 3;
            rr += R * a / 255;
            gg += G * a / 255;
            bb += B * a / 255;
            row[x] =
                    rgb((uint8_t)(rr > 255 ? 255 : rr), (uint8_t)(gg > 255 ? 255 : gg), (uint8_t)(bb > 255 ? 255 : bb));
        }
    }
}

static void draw_background(int64_t now)
{
    static int16_t mt[BG_NMAX], ct[BG_NMAX], ht[BG_NMAX], wt[BG_NMAX];
    static uint16_t row[SCR_MAX];
    int min_top = SCR_H, max_hill = 0;
    int om = (int)(s_cam * 0.12f), oc = (int)(s_cam * 0.3f), oh = (int)(s_cam * 0.55f), ow = (int)(s_cam * 0.42f);
    uint16_t c_wall = rgb((uint8_t)((s_theme->castle[0] + s_theme->hill[0]) / 2 + 10),
                          (uint8_t)((s_theme->castle[1] + s_theme->hill[1]) / 2 + 10),
                          (uint8_t)((s_theme->castle[2] + s_theme->hill[2]) / 2 + 14));
    uint16_t c_wall_top = rgb((uint8_t)(s_theme->castle[0] + 40), (uint8_t)(s_theme->castle[1] + 40),
                              (uint8_t)(s_theme->castle[2] + 50));
    for (int g = 0; g < BG_N; g++) {
        int x = g * BG_B + 1;
        int m = 270 + L->mtn[(x + om) & (BG_P - 1)] - BG_OFF;
        int c = castle_at(x + oc) - BG_OFF;
        int h = 440 + L->hill[(x + oh) & (BG_P - 1)] - BG_OFF;
        int wl = wall_at(x + ow) - BG_OFF;
        mt[g] = (int16_t)(m / BG_B * BG_B);
        ct[g] = (int16_t)(c / BG_B * BG_B);
        ht[g] = (int16_t)(h / BG_B * BG_B);
        wt[g] = (int16_t)(wl / BG_B * BG_B);
        int t = mt[g] < ct[g] ? mt[g] : ct[g];
        if (wt[g] < t) {
            t = wt[g];
        }
        if (t < min_top) {
            min_top = t;
        }
        if (ht[g] > max_hill) {
            max_hill = ht[g];
        }
    }
    for (int y = 0; y < SCR_H; y += BG_B) {
        int n = SCR_H - y < BG_B ? SCR_H - y : BG_B;
        uint16_t sky = s_sky[y + BG_OFF];
        if (y + BG_B <= min_top || y >= max_hill + BG_B) {
            uint16_t c = y >= max_hill + BG_B ? c_hill : sky;
            for (int x = 0; x < SCR_W; x++) {
                row[x] = c;
            }
        } else {
            for (int g = 0; g < BG_N; g++) {
                uint16_t c = sky;
                if (y >= ht[g]) {
                    c = y < ht[g] + BG_B ? c_hill_top : c_hill;
                } else if (y >= wt[g]) {
                    c = y < wt[g] + BG_B ? c_wall_top : c_wall;
                } else if (y >= ct[g]) {
                    c = c_castle;
                } else if (y >= mt[g]) {
                    c = (y < mt[g] + 2 * BG_B && mt[g] + BG_OFF < 340) ? c_snow : c_mtn;
                }
                int x = g * BG_B;
                for (int j = 0; j < BG_B && x + j < SCR_W; j++) {
                    row[x + j] = c;
                }
            }
        }
#if BOARD_ROUND
        // (the round frame: the part of each row in the circle; black out of it, the panel does not show it)
        for (int k = 0; k < n; k++) {
            const int h = rd_half(y + k), x0 = SCR_W / 2 - h, x1 = SCR_W / 2 + h;
            uint16_t *d = row_ptr(y + k);
            memset(d, 0, (size_t)x0 * sizeof(uint16_t));
            memset(d + x1, 0, (size_t)(SCR_W - x1) * sizeof(uint16_t));
            if (h) {
                memcpy(d + x0, row + x0, (size_t)(2 * h) * sizeof(uint16_t));
            }
        }
#else
        for (int k = 0; k < n; k++) {
            memcpy(row_ptr(y + k), row, (size_t)SCR_W * sizeof(uint16_t));
        }
#endif
    }
    // stars with a little twinkle, and the moon
    for (int i = 0; i < 44; i++) {
        uint32_t h = (uint32_t)i * 2654435761u;
#if BOARD_UI_TABLET || BOARD_ROUND
        int sx = (int)(h % 700) - (int)(s_cam * 0.05f) % 700;
        if (sx < 0) {
            sx += 700;
        }
#else
        int sx = (int)(h % 420) - (int)(s_cam * 0.05f) % 420;
        if (sx < 0) {
            sx += 420;
        }
#endif
#if BOARD_BAR_SCREEN
        int sy = 26 + (int)((h >> 12) % 300);
#elif BOARD_ROUND
        int sy = 28 + (int)((h >> 12) % (uint32_t)(SCR_H / 2));
#else
        int sy = 28 + (int)((h >> 12) % 190);  // the stars and the moon are far: fixed on the screen
#endif
        if (sx >= SCR_W || sy >= min_top) {
            continue;
        }
        int tw = (int)((now / 200 + i) % 7);
        int v = tw == 0 ? 120 : 230;
        gfx_fill_rect(sx, sy, (i % 5 == 0) ? 2 : 1, (i % 5 == 0) ? 2 : 1,
                      rgb((uint8_t)v, (uint8_t)v, (uint8_t)(v + 20 > 255 ? 255 : v + 20)));
    }
#if BOARD_BAR_SCREEN
    if (s_state != ST_TITLE) {
        gfx_fill_circle(124, 96, 22, rgb(250, 240, 214));
        gfx_fill_circle(116, 90, 5, rgb(222, 210, 186));
        gfx_fill_circle(131, 104, 4, rgb(222, 210, 186));
        gfx_fill_circle(128, 86, 2, rgb(222, 210, 186));
    }
#else
    // (the round frame: the moon in the circle, at the upper right)
    const int my = BOARD_ROUND ? SCR_H * 26 / 100 : 62;
    if (s_state != ST_TITLE && min_top > my + 8) {
        const int mx = BOARD_ROUND ? SCR_W * 72 / 100 : SCR_W - 58;  // (the CoreS3: 262)
        gfx_fill_circle(mx, my, 18, rgb(250, 240, 214));
        gfx_fill_circle(mx - 7, my - 5, 4, rgb(222, 210, 186));
        gfx_fill_circle(mx + 6, my + 7, 3, rgb(222, 210, 186));
        gfx_fill_circle(mx + 4, my - 9, 2, rgb(222, 210, 186));
    }
#endif
    // torches on the near wall (each 150 px), with a flicker and a warm glow
    for (int k = ow / 150 - 1; k <= (ow + SCR_W) / 150 + 1; k++) {
        int tx = k * 150 + 70 - ow, ty = wall_at(k * 150 + 70) + 22 - BG_OFF;
        if (tx < -40 || tx > SCR_W + 40 || ty < 0 || ty > SCR_H) {
            continue;
        }
        int fl = (int)((now / 90 + k * 7) % 3);
        glow(tx, ty, 26 + fl * 2, 120, 70, 20, 150);
        gfx_fill_rect(tx - 1, ty, 3, 8, rgb(70, 50, 40));
        gfx_fill_rect(tx - 2, ty - 5 - fl, 5, 5 + fl, rgb(255, 158, 40));
        gfx_fill_rect(tx - 1, ty - 3 - fl, 3, 3, rgb(255, 240, 160));
    }
    // lit windows in the castle towers
    int off = (int)(s_cam * 0.3f);
    for (int k = off / 360 - 1; k <= (off + SCR_W) / 360 + 1; k++) {
        static const int16_t WIN[][2] = {{44, 270}, {52, 300}, {160, 316}, {164, 350}, {262, 300}, {276, 330}};
        for (int w = 0; w < 6; w++) {
            int wx = k * 360 + WIN[w][0] - off;
            if (wx > -4 && wx < SCR_W) {
                gfx_fill_rect(wx, WIN[w][1] - BG_OFF, 4, 7,
                              ((now / 1500 + w + k) % 5) ? rgb(255, 214, 120) : rgb(120, 90, 60));
            }
        }
    }
}

static void draw_tiles(int64_t now)
{
    int c0 = (int)floorf(s_cam / TS), c1 = (int)floorf((s_cam + SCR_W - 1) / TS);
    for (int c = c0; c <= c1; c++) {
        int sx = c * TS - (int)s_cam;
        for (int r = 0; r < MAP_H; r++) {
            int t = tile(c, r);
            if (t == T_EMPTY) {
                continue;
            }
            int sy = MAP_TOP + r * TS - CAM_Y;
            uint32_t hh = (uint32_t)c * 73856093u ^ (uint32_t)r * 19349663u;
            hh ^= hh >> 13;
            hh *= 0x5bd1e995u;
            hh ^= hh >> 15;
            switch (t) {
            case T_GROUND: {
                int up = tile(c, r - 1);
                if (up == T_GROUND || up == T_STONE) {
                    art(hh % 7 == 0 ? T_DIRT2_ART : T_DIRT_ART, 8, 8, sx, sy, AP, hh & 1);
                } else {
                    art(T_GRASS_ART, 8, 8, sx, sy, AP, hh & 1);
                }
                break;
            }
            case T_STONE: {
                int up = tile(c, r - 1);
                art(is_solid(up) || r == 0 ? T_STONE_ART : T_CAP_ART, 8, 8, sx, sy, AP, false);
                break;
            }
            case T_PLAT:
                art(T_PLAT_ART, 8, 8, sx, sy, AP, false);
                break;
            case T_SPIKE:
                art(T_SPIKE_ART, 8, 8, sx, sy, AP, false);
                break;
            case T_SPRING:
                art(s_spring_t > 0 && c == s_spring_c && r == s_spring_r ? T_SPRING2_ART : T_SPRING_ART, 8, 8, sx, sy,
                    AP, false);
                break;
            case T_WALL:
                art(T_WALL_ART, 8, 8, sx, sy, AP, false);
                break;
            case T_WINDOW:
                art(T_WINDOW_ART, 8, 8, sx, sy, AP, false);
                break;
            case T_TORCH:
                art(T_WALL_ART, 8, 8, sx, sy, AP, false);
                glow(sx + TS / 2, sy + 6, 40 + (int)((now / 110 + c) % 3) * 2, 140, 80, 20, 170);
                art(TORCH[(now / 110 + c) % 3], 8, 8, sx, sy, AP, false);
                break;
            case T_BANNER:
                art(T_WALL_ART, 8, 8, sx, sy, AP, false);
                art(BANNER_ART, 8, 8, sx, sy, AP, false);
                break;
            }
        }
    }
}

static void draw_things(int64_t now)
{
    for (int i = 0; i < s_nent; i++) {
        const ent_t *e = &L->ent[i];
        if (e->kind == E_NONE) {
            continue;
        }
        int sx = (int)(e->x - s_cam), sy = (int)e->y - CAM_Y;
        if (sx < -60 || sx > SCR_W + 60) {
            continue;
        }
        switch (e->kind) {
        case E_COIN:
            art(COIN[(now / 110 + i) % 4], 8, 8, sx - 12, sy - 12, AP, (now / 110 + i) % 4 == 3);
            break;
        case E_GEM: {
            int b = (int)(3 * fsin(now * 0.005f + e->x));
            art(GEM_ART, 8, 8, sx - 12, sy - 12 + b, AP, false);
            if ((now / 150 + i) % 9 == 0) {
                gfx_fill_rect(sx - 7, sy - 8 + b, 3, 3, rgb(255, 255, 255));
            }
            break;
        }
        case E_HEART: {
            int b = (int)(3 * fsin(now * 0.006f + e->x));
            art(HEART_ART, 7, 7, sx - 10, sy - 10 + b, AP, false);
            break;
        }
        case E_FLAG: {
            gfx_fill_rect(sx - 2, sy - 66, 4, 66, rgb(96, 56, 36));
            gfx_fill_rect(sx - 1, sy - 66, 1, 66, rgb(196, 132, 76));
            gfx_fill_rect(sx - 4, sy - 72, 8, 6, rgb(255, 212, 64));
            if (e->state == S_IDLE) {
                art(FLAG_OFF, 6, 5, sx + 2, sy - 30, AP, false);
            } else {
                float up = e->t * 3 > 1 ? 1 : e->t * 3;
                art((now / 200) & 1 ? FLAG_ON1 : FLAG_ON0, 6, 5, sx + 2, sy - 30 - (int)(34 * up), AP, false);
            }
            break;
        }
        case E_DOOR:
            art(DOOR_ART, 12, 16, sx - 18, sy - 48, AP, false);
            if (boss_alive()) {
                for (int k = 0; k < 4; k++) {
                    gfx_fill_rect(sx - 15 + k * 9, sy - 46, 3, 46, rgb(90, 96, 120));  // the bars
                }
                gfx_fill_rect(sx - 17, sy - 30, 34, 3, rgb(90, 96, 120));
            }
            break;
        case E_BOSS: {
            if (e->state == S_DEAD) {
                if (e->t < 0.6f) {
                    gfx_fill_rect(sx - 30, sy - 6, 60, 6, rgb(30, 138, 118));
                }
                break;
            }
            if (e->hy > 0 && ((int)(e->hy * 20) & 1)) {
                break;  // the flash of a hit
            }
            float sq = e->vy == 0 && e->t < 0.15f ? 1 : 0;  // a squash at the landing
            art(((int)(e->t * 3)) & 1 ? SLIME1 : SLIME0, 12, 9, sx - 36, sy - 54 + (int)(sq * 4), 6, s_px < e->x);
            // the crown and the HP bar
            gfx_spike(sx - 16, sy - 64, 10, 12, rgb(255, 212, 64));
            gfx_spike(sx - 5, sy - 68, 10, 16, rgb(255, 212, 64));
            gfx_spike(sx + 6, sy - 64, 10, 12, rgb(255, 212, 64));
            gfx_fill_rect(sx - 16, sy - 54, 32, 5, rgb(186, 124, 28));
            gfx_fill_rect(sx - 2, sy - 53, 4, 3, rgb(232, 44, 64));
            int hp = (int)e->hx, w = hp * 10;
            gfx_fill_rect(sx - w / 2 - 1, sy - 84, w + 2, 6, rgb(22, 18, 34));
            for (int k = 0; k < hp; k++) {
                gfx_fill_rect(sx - w / 2 + k * 10, sy - 83, 8, 4, rgb(232, 44, 64));
            }
            break;
        }
        case E_SLIME:
            if (e->state == S_DEAD) {
                gfx_fill_rect(sx - 16, sy - 4, 32, 4, rgb(30, 138, 118));
                gfx_fill_rect(sx - 12, sy - 7, 24, 3, rgb(80, 216, 168));
            } else {
                art(((int)(e->t * 4)) & 1 ? SLIME1 : SLIME0, 12, 9, sx - 18, sy - 27, AP, e->vx < 0);
            }
            break;
        case E_BAT: {
            int dy = e->state == S_DEAD ? (int)(e->t * e->t * 400) : 0;
            if (e->hang && e->state == S_IDLE) {
                art(BAT_HANG, 14, 8, sx - 21, sy - 2, AP, false);
            } else {
                int rate = e->state == S_WARN ? 45 : 90;
                art(((now / rate) & 1) ? BAT1 : BAT0, 14, 8, sx - 21, sy - 22 + dy, AP, false);
            }
            break;
        }
        case E_ROCK: {
            int shake = e->state == S_RETURN ? (int)((now / 30) % 3) - 1 : 0;
            if (e->state != S_DEAD) {
                art(ROCK_ART, 8, 8, sx - 12 + shake * 2, sy - 24, AP, false);
            }
            break;
        }
        }
    }
}

static void draw_knight_at(int cx, int bottom, int sc, int face, const char *const *frame)
{
    int body = face > 0 ? BODY_CX : 16 - BODY_CX;
    art(frame, 16, 20, cx - body * sc, bottom - 20 * sc, sc, face < 0);
}

static const char *const *knight_frame(int64_t now)
{
    if (s_state == ST_DYING) {
        return K_FALL;
    }
    if (!s_ground) {
        return s_vy < -60 ? K_JUMP : K_FALL;
    }
    if (fabsf(s_vx) > 20) {
        return K_RUN[(int)(s_run_dist / 16) & 3];
    }
    return ((now / 450) & 1) ? K_IDLE1 : K_IDLE0;
}

// warnings for monsters and pits beyond the screen edges
static void draw_warnings(int64_t now)
{
    for (int i = 0; i < s_nent; i++) {
        const ent_t *e = &L->ent[i];
        if ((e->kind != E_SLIME && e->kind != E_BAT && e->kind != E_ROCK) || e->state == S_DEAD) {
            continue;
        }
        float sx = e->x - s_cam;
        int side;
        float dist;
        if (sx > SCR_W + 4) {
            side = 1;
            dist = sx - SCR_W;
        } else if (sx < -4) {
            side = -1;
            dist = -sx;
        } else {
            continue;
        }
        if (dist > WARN_DIST) {
            continue;
        }
        bool near = dist < 110;
        if (near && ((now / 150) & 1)) {
            continue;
        }
#if BOARD_ROUND
        int wy = clampi((int)e->y - 30 - CAM_Y, SCR_H * 22 / 100, SCR_H * 78 / 100 - 22);
        const int hw = rd_half(wy + 11) - 6;
        int wx = side > 0 ? SCR_W / 2 + hw - 12 : SCR_W / 2 - hw;  // (at the edge of the circle at that height)
#else
        int wy = clampi((int)e->y - 30 - CAM_Y, HUD_H + 4, SCR_H - 28);
        int wx = side > 0 ? SCR_W - 13 : 1;
#endif
        uint16_t bg = e->kind == E_ROCK ? rgb(230, 130, 30) : rgb(210, 30, 50);
        gfx_fill_rect(wx, wy, 12, 22, bg);
        gfx_frame_rect(wx, wy, 12, 22, 1, rgb(40, 0, 10));
        gfx_text(wx + 4, wy + 4, "!", 1, rgb(255, 255, 255));
        gfx_fill_rect(wx + 4, wy + 12, 4, 1, rgb(255, 255, 255));
    }
    // pits: an arrow down at the edge, at the height of the ground before the pit
    int edge_r = (int)floorf((s_cam + SCR_W) / TS), edge_l = (int)floorf(s_cam / TS);
    for (int side = -1; side <= 1; side += 2) {
        for (int k = 1; k <= 3; k++) {
            int c = side > 0 ? edge_r + k : edge_l - k;
            if (c < 0 || c >= s_w || !L->pit[c]) {
                continue;
            }
            if (side != s_face && fabsf(s_vx) > 20) {
                break;
            }
            int g = 21;
            int cc = c - side;
            for (int r = 0; r < MAP_H; r++) {
                if (is_solid(tile(cc, r))) {
                    g = r;
                    break;
                }
            }
            int ay = (int)row_y(g) - 34 - CAM_Y;
#if BOARD_ROUND
            ay = clampi(ay, SCR_H * 22 / 100, SCR_H * 78 / 100 - 14);
            const int hw = rd_half(ay + 7) - 6;
            int ax = side > 0 ? SCR_W / 2 + hw - 12 : SCR_W / 2 - hw;
#else
            int ax = side > 0 ? SCR_W - 14 : 2;
#endif
            if ((now / 250) & 1) {
                gfx_fill_rect(ax + 4, ay, 4, 8, rgb(255, 160, 40));
                for (int j = 0; j < 6; j++) {
                    gfx_fill_rect(ax + j, ay + 8 + j, 12 - 2 * j, 1, rgb(255, 160, 40));
                }
            }
            break;
        }
    }
}

static void draw_hud(void)
{
#if BOARD_ROUND
    {
        // the round frame: the hearts and the coins in a row at the top of the circle, the score and the level under
        // them (outlined words over the level; no bar)
        char b[24], lv[16];
        snprintf(b, sizeof b, "%d", s_coins);
        const int R = SCR_W / 2, y1 = SCR_H * 4 / 100, w1 = START_HEARTS * 17 + 8 + 18 + mf_width(&MF_LABEL, b, 1),
                  x1 = R - w1 / 2;
        for (int i = 0; i < START_HEARTS; i++) {
            art(i < s_hearts ? HEART_ART : HEART_OFF, 7, 7, x1 + i * 17, y1 + 1, 2, false);
        }
        art(COIN0, 8, 8, x1 + START_HEARTS * 17 + 8, y1, 2, false);
        mf_text_o(&MF_LABEL, x1 + START_HEARTS * 17 + 8 + 18, y1 + 13, b, c_text, rgb(0, 0, 0), 1, 1);
        snprintf(b, sizeof b, "%lu", (unsigned long)s_score);
        snprintf(lv, sizeof lv, "LEVEL %d", s_level + 1);
        const int y2 = y1 + 34;
        mf_text_o(&MF_LABEL, R - 8 - mf_width(&MF_LABEL, b, 1), y2, b, c_text, rgb(0, 0, 0), 1, 1);
        mf_text_o(&MF_LABEL, R + 8, y2, lv, c_accent, rgb(0, 0, 0), 1, 1);
        return;
    }
#endif
    gfx_darken_rect(0, 0, SCR_W, HUD_H, 1);
    for (int i = 0; i < START_HEARTS; i++) {
        art(i < s_hearts ? HEART_ART : HEART_OFF, 7, 7, 4 + i * 17, 5, 2, false);
    }
    char buf[24];
    art(COIN0, 8, 8, 58, 4, 2, false);
    snprintf(buf, sizeof(buf), "%d", s_coins);
    mf_text(&MF_LABEL, 76, 17, buf, c_text, 255, 1);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
    mf_text(&MF_LABEL, SCR_W - 4 - mf_width(&MF_LABEL, buf, 1), 17, buf, c_text, 255, 1);
    // the level: under the bar, at the right (an outline: it is over the level)
    snprintf(buf, sizeof(buf), "LEVEL %d", s_level + 1);
    mf_text_o(&MF_LABEL, SCR_W - 5 - mf_width(&MF_LABEL, buf, 1), HUD_H + 15, buf, c_accent, rgb(0, 0, 0), 1, 1);
}

static void knight_render(int64_t now)
{
    if (orient_is_landscape(gfx_orient()) != LAND || !L) {
        gfx_fill(rgb(0, 0, 0));
        gfx_text_center(70, L ? (LAND ? "TURN THE BOARD" : "TURN THE BOARD UP") : "NO MEMORY", 2, rgb(255, 255, 255));
        return;
    }
    // a smooth shake (two sines) moves the level; the HUD stays
    float cam_save = s_cam;
    s_cam += s_shake * fsin(s_shake_t * 57);
#if !BOARD_BAR_SCREEN
    float camy_save = s_camy;
    s_camy += s_shake * 0.6f * fsin(s_shake_t * 43 + 1);
#endif
    draw_background(now);
    draw_tiles(now);
    draw_things(now);

    char buf[32];
#if BOARD_BAR_SCREEN
    if (s_state == ST_TITLE) {
        gfx_darken_rect(0, 60, SCR_W, 440, 1);
        gfx_text_center(84, "KNIGHT", 4, c_accent);
        mf_text_c(&MF_LABEL, SCR_W / 2, 132, "OF THE NARROW WAY", c_text, 255, 1);
        // a big knight on a stone block
        art(T_CAP_ART, 8, 8, 38, 380, 6, false);
        art(((now / 450) & 1) ? K_IDLE1 : K_IDLE0, 16, 20, 86 - BODY_CX * 6, 380 - 120, 6, false);
        gfx_text_center(150, "TILT TO RUN", 2, c_text);
        gfx_text_center(172, "TAP TO JUMP", 2, c_text);
        mf_text_c(&MF_LABEL, SCR_W / 2, 204, "HOLD = HIGHER", c_text, 255, 1);
        mf_text_c(&MF_LABEL, SCR_W / 2, 222, "TAP IN AIR = SWORD", c_text, 255, 1);
        mf_text_c(&MF_LABEL, SCR_W / 2, 240, "RED ! = MONSTER", rgb(255, 120, 120), 255, 1);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
        gfx_text_center(440, buf, 2, c_accent);
        if (((now / 450) & 1) == 0) {
            gfx_text_center(474, "TAP TO START", 2, c_text);
        }
        return;
    }
#elif BOARD_ROUND
    if (s_state == ST_TITLE) {
        // the round title: a dark disc in the middle of the circle, the words in the smooth faces, the knight on a
        // stone at the bottom of the disc
        const int R = SCR_W / 2, Rd = SCR_W * 40 / 100;
        for (int y = R - Rd; y < R + Rd; y++) {
            const float d = y + 0.5f - R;
            const int h = (int)sqrtf((float)(Rd * Rd) - d * d);
            gfx_darken_rect(R - h, y, 2 * h, 1, 1);
        }
        int y = R - Rd + 50;
        mf_text_o(&MF_N34, R - mf_width(&MF_N34, "KNIGHT", 2) / 2, y, "KNIGHT", c_accent, rgb(0, 0, 0), 2, 2);
        mf_text_c(&MF_LABEL, R, y + 22, "OF THE NARROW WAY", c_text, 255, 1);
        static const char *const HOW[] = {"TILT TO RUN", "TAP TO JUMP", "HOLD = HIGHER", "TAP IN AIR = SWORD"};
        y += 52;
        for (int i = 0; i < 4; i++) {
            mf_text_c(i < 2 ? &MF_N16 : &MF_LABEL, R, y + i * 22, HOW[i], c_text, 255, 1);
        }
        mf_text_c(&MF_LABEL, R, y + 4 * 22, "RED ! = MONSTER", rgb(255, 120, 120), 255, 1);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
        mf_text_c(&MF_N16, R, y + 5 * 22 + 6, buf, c_accent, 255, 1);
        // the knight on his stone at the left of TAP TO START
        const int sy = R + Rd - 62;
        art(T_CAP_ART, 8, 8, R - 92, sy, 4, false);
        art(((now / 450) & 1) ? K_IDLE1 : K_IDLE0, 16, 20, R - 76 - BODY_CX * 4, sy - 80, 4, false);
        if (((now / 450) & 1) == 0) {
            mf_text_o(&MF_N20, R - 30, sy + 24, "TAP TO START", c_accent, rgb(0, 0, 0), 1, 1);
        }
        return;
    }
#else
    if (s_state == ST_TITLE) {
        gfx_darken_rect(0, KY + 26, SCR_W, 210, 1);
        gfx_text(KX + 14, KY + 36, "KNIGHT", 4, c_accent);
        mf_text(&MF_LABEL, KX + 16, KY + 81, "OF THE NARROW WAY", c_text, 255, 1);
        // a big knight on a stone block
        art(T_CAP_ART, 8, 8, KX + 222, KY + 168, 5, false);
        art(((now / 450) & 1) ? K_IDLE1 : K_IDLE0, 16, 20, KX + 242 - BODY_CX * 5, KY + 168 - 100, 5, false);
        gfx_text(KX + 14, KY + 90, "TILT TO RUN", 2, c_text);
        gfx_text(KX + 14, KY + 110, "TAP TO JUMP", 2, c_text);
        mf_text(&MF_LABEL, KX + 14, KY + 141, "HOLD = HIGHER", c_text, 255, 1);
        mf_text(&MF_LABEL, KX + 14, KY + 158, "TAP IN AIR = SWORD", c_text, 255, 1);
        mf_text(&MF_LABEL, KX + 14, KY + 175, "RED ! = MONSTER", rgb(255, 120, 120), 255, 1);
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
        gfx_text_center(KY + 184, buf, 2, c_accent);
        if (((now / 450) & 1) == 0) {
            gfx_text_center(KY + 210, "TAP TO START", 2, c_text);
        }
        return;
    }
#endif

    if (s_state != ST_OVER && !(s_inv > 0 && s_state == ST_PLAY && ((now / 70) & 1))) {
        draw_knight_at((int)(s_px - s_cam), (int)s_py - CAM_Y, AP, s_face, knight_frame(now));
    }
    if (s_slash_t > 0 && s_state == ST_PLAY) {
        // the sword swing: a bright arc in front of the knight, from high to low
        float u = 1 - s_slash_t / SLASH_T;
        int cx = (int)(s_px - s_cam), cy = (int)s_py - CAM_Y - HB_H / 2;
        for (int k = 0; k < 14; k++) {
            float a = -1.3f + 2.4f * (float)k / 13.0f;
            if ((float)k / 13.0f > u * 1.4f) {
                break;
            }
            for (int rr = 0; rr < 3; rr++) {
                float rad = 34.0f + rr * 7;
                int x = cx + (int)(s_face * rad * fcos(a)), y = cy + (int)(rad * fsin(a));
                gfx_fill_rect(x - 2, y - 2, 4, 4, rr == 1 ? rgb(255, 255, 255) : rgb(150, 210, 255));
            }
        }
    }
    for (int i = 0; i < NPART; i++) {
        const part_t *p = &s_part[i];
        if (p->life > 0) {
            gfx_fill_rect((int)(p->x - s_cam) - 1, (int)p->y - 1 - CAM_Y, 3, 3, p->c);
        }
    }
    s_cam = cam_save;
#if !BOARD_BAR_SCREEN
    s_camy = camy_save;
#endif
    if (s_state == ST_PLAY) {
        draw_warnings(now);
    }
    draw_hud();

#if BOARD_BAR_SCREEN
    if (s_state == ST_CLEAR) {
        gfx_darken_rect(0, 170, SCR_W, 170, 1);
        snprintf(buf, sizeof(buf), "LEVEL %d", s_level + 1);
        gfx_text_center(190, buf, 3, c_text);
        gfx_text_center(222, "CLEAR!", 4, c_accent);
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
        gfx_text_center(268, buf, 2, c_text);
        if (s_state_t > 0.8f && ((now / 450) & 1) == 0) {
            mf_text_c(&MF_LABEL, SCR_W / 2, 312, "TAP: NEXT LEVEL", c_text, 255, 1);
        }
    } else if (s_state == ST_OVER) {
        gfx_darken_rect(0, 170, SCR_W, 200, 1);
        gfx_text_center(190, "GAME", 4, rgb(255, 110, 110));
        gfx_text_center(226, "OVER", 4, rgb(255, 110, 110));
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
        gfx_text_center(272, buf, 3, c_text);
        snprintf(buf, sizeof(buf), "LEVEL %d  %d COINS", s_level + 1, s_coins);
        mf_text_c(&MF_LABEL, SCR_W / 2, 312, buf, c_text, 255, 1);
        if (s_new_best) {
            gfx_text_center(322, "NEW BEST!", 2, c_accent);
        } else {
            snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
            gfx_text_center(322, buf, 2, c_text);
        }
        if (s_state_t > 0.8f && ((now / 450) & 1) == 0) {
            gfx_text_center(348, "TAP TO PLAY", 2, c_accent);
        }
    }
#else
    if (s_state == ST_CLEAR) {
        gfx_darken_rect(KX + 40, KY + 54, SCR_W - 2 * KX - 80, 132, 1);
        snprintf(buf, sizeof(buf), "LEVEL %d", s_level + 1);
        gfx_text_center(KY + 66, buf, 3, c_text);
        gfx_text_center(KY + 96, "CLEAR!", 4, c_accent);
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
        gfx_text_center(KY + 136, buf, 2, c_text);
        if (s_state_t > 0.8f && ((now / 450) & 1) == 0) {
            mf_text_c(&MF_LABEL, SCR_W / 2, KY + 174, "TAP: NEXT LEVEL", c_text, 255, 1);
        }
    } else if (s_state == ST_OVER) {
        gfx_darken_rect(KX + 30, KY + 44, SCR_W - 2 * KX - 60, 158, 1);
        gfx_text_center(KY + 54, "GAME OVER", 4, rgb(255, 110, 110));
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
        gfx_text_center(KY + 92, buf, 3, c_text);
        snprintf(buf, sizeof(buf), "LEVEL %d  %d COINS", s_level + 1, s_coins);
        mf_text_c(&MF_LABEL, SCR_W / 2, KY + 131, buf, c_text, 255, 1);
        if (s_new_best) {
            gfx_text_center(KY + 142, "NEW BEST!", 2, c_accent);
        } else {
            snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best);
            gfx_text_center(KY + 142, buf, 2, c_text);
        }
        if (s_state_t > 0.8f && ((now / 450) & 1) == 0) {
            gfx_text_center(KY + 170, "TAP TO PLAY", 2, c_accent);
        }
    }
#endif
}

// ---------------------------------------------------------------- icon

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void kni_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void kni_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        kni_row(y, l, r, c, al);
    }
}
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void kni_cvx(const float *p, int n, uint16_t c, int al)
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
        kni_row(y, l, r, c, al);
    }
}
// an oval turned by the angle a (radians): in each row of samples the two ends come from a quadratic equation
TFD_FN void kni_roval(float cx, float cy, float rx, float ry, float a, uint16_t c, int al)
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
        kni_row(y, l, r, c, al);
    }
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void kni_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    kni_cvx(p, 4, c, al);
}
// THE ICON: the little knight runs on the castle wall at night, jumps and swings the sword at a bat - a white arc and
// a puff - and lands; a new bat flies in. A loop of 3 s.
static void knight_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 3.0f);
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(30, 26, 80), rgb(90, 60, 150));
    for (int k = 0; k < 6; k++) {
        tfd_disc(x + (8 + k * 16) * u, y + (6 + (k * 11) % 20) * u, 0.7f * u + 0.3f, rgb(255, 250, 220), 200);
    }
    tfd_disc(x + 78 * u, y + 20 * u, 11 * u, rgb(250, 244, 214), 256);
    tfd_disc(x + 74 * u, y + 17 * u, 2.5f * u, rgb(226, 220, 190), 256);
    tfd_disc(x + 82 * u, y + 25 * u, 1.8f * u, rgb(226, 220, 190), 256);
    // the wall: stones and the battlements, then the grass
    tfd_rect(x, y + (int)(82 * u), s, s - (int)(82 * u), rgb(70, 72, 110), 256);
    for (int k = 0; k < 6; k++) {
        tfd_rect(x + (int)((k * 20 - 4) * u), y + (int)(76 * u), (int)(12 * u), (int)(7 * u), rgb(70, 72, 110), 256);
        tfd_rect(x + (int)((k * 20 - 4) * u), y + (int)(76 * u), (int)(12 * u), (int)(1.4f * u + 0.5f),
                 rgb(120, 124, 170), 256);
    }
    for (int r = 0; r < 2; r++) {
        for (int k = 0; k < 6; k++) {
            tfd_rect(x + (int)((k * 20 + r * 10 - 8) * u), y + (int)((88 + r * 7) * u), (int)(18 * u),
                     (int)(1 * u + 0.5f), rgb(46, 46, 80), 256);
        }
    }
    // the jump: up from 0.8 s to 1.6 s
    float jy = 0;
    if (p >= 0.8f && p < 1.6f) {
        float q = (p - 0.8f) / 0.8f;
        jy = 4 * q * (1 - q) * 24;
    }
    float run = p < 0.8f || p >= 1.6f ? fsin(t * 18.85f) : 0;  // (the steps)
    float kx = x + 34 * u, ky = y + (76 - jy) * u;             // (the feet)
    // the sword: back, a fast swing at 1.05 .. 1.3 s, then down
    float sa = -2.3f;
    if (p >= 0.9f && p < 1.05f) {
        sa = -2.3f - (p - 0.9f) / 0.15f * 0.5f;
    } else if (p >= 1.05f && p < 1.3f) {
        sa = -2.8f + (p - 1.05f) / 0.25f * 3.4f;
    } else if (p >= 1.3f && p < 1.8f) {
        sa = 0.6f - (p - 1.3f) / 0.5f * 2.9f;
    }
    float hx = kx + 9 * u, hy = ky - 16 * u;
    if (p >= 1.05f && p < 1.45f) {
        float f = (p - 1.05f) / 0.4f;
        for (int k = 0; k < 7; k++) {
            float a = -2.6f + k * 0.5f;
            if (a > sa) {
                break;
            }
            tfd_disc(hx + fcos(a) * 20 * u, hy + fsin(a) * 20 * u, (2.6f - k * 0.1f) * u, rgb(240, 250, 255),
                     (int)(220 * (1 - f)));
        }
    }
    kni_bar(hx, hy, hx + fcos(sa) * 24 * u, hy + fsin(sa) * 24 * u, 3.2f * u, rgb(220, 230, 245), 256);
    kni_bar(hx + fcos(sa + 1.5708f) * 4 * u, hy + fsin(sa + 1.5708f) * 4 * u, hx - fcos(sa + 1.5708f) * 4 * u,
            hy - fsin(sa + 1.5708f) * 4 * u, 2 * u, rgb(240, 190, 60), 256);
    // the knight: the cape, the legs, the blue body, the big silver helmet with its slit, the red plume
    float cp[6] = {kx - 2 * u, ky - 20 * u, kx - 15 * u - run * 2 * u, ky - 4 * u, kx - 2 * u, ky - 6 * u};
    kni_cvx(cp, 3, rgb(200, 40, 60), 256);
    kni_bar(kx - 3 * u, ky - 8 * u, kx - 3 * u + run * 3 * u, ky, 4 * u, rgb(50, 54, 80), 256);
    kni_bar(kx + 3 * u, ky - 8 * u, kx + 3 * u - run * 3 * u, ky, 4 * u, rgb(50, 54, 80), 256);
    tfd_rrect((int)(kx - 7 * u), (int)(ky - 21 * u), (int)(14 * u), (int)(14 * u), (int)(3 * u), rgb(50, 110, 220),
              256);
    tfd_rect((int)(kx - 7 * u), (int)(ky - 12 * u), (int)(14 * u), (int)(2 * u), rgb(240, 190, 60), 256);
    tfd_disc(hx, hy, 2.6f * u, rgb(220, 224, 236), 256);
    float pl = fsin(t * 9) * 0.15f;
    kni_roval(kx - 6 * u, ky - 42 * u, 8 * u, 3.4f * u, -0.5f + pl, rgb(220, 40, 60), 256);
    kni_roval(kx - 11 * u, ky - 39 * u, 6 * u, 2.8f * u, -0.1f + pl, rgb(240, 70, 80), 256);
    kni_oval(kx, ky - 31 * u, 13 * u, 12 * u, rgb(60, 64, 90), 256);
    kni_oval(kx, ky - 31 * u, 11.8f * u, 10.8f * u, rgb(176, 184, 204), 256);
    kni_oval(kx - 4 * u, ky - 35 * u, 5 * u, 3.6f * u, rgb(236, 240, 250), 256);
    tfd_rrect((int)(kx - 1 * u), (int)(ky - 32 * u), (int)(12 * u), (int)(3.2f * u), (int)(1.5f * u), rgb(24, 24, 40),
              256);
    tfd_rect((int)(kx + 4 * u), (int)(ky - 28 * u), (int)(1.4f * u), (int)(6 * u), rgb(120, 126, 150), 256);
    // the bat: it waits and flaps; the swing hits it (a puff), and a new one flies in from the right
    float bx = x + 64 * u, by = y + 40 * u + fsin(t * 6.2832f) * 2 * u, bs = 1;
    bool gone = p >= 1.2f && p < 2.0f;
    if (p >= 2.0f) {
        bx += (1 - (p - 2.0f)) * 50 * u;
    }
    if (p >= 1.2f && p < 1.6f) {
        float f = (p - 1.2f) / 0.4f;
        for (int k = 0; k < 8; k++) {
            float a = k * 0.785f;
            tfd_disc(bx + fcos(a) * (3 + f * 12) * u, by + fsin(a) * (3 + f * 12) * u, (3 - 2.4f * f) * u,
                     rgb(220, 200, 255), (int)(240 * (1 - f)));
        }
    }
    if (!gone) {
        float fl = fsin(t * 25) * 0.6f;
        for (int sd = -1; sd <= 1; sd += 2) {
            float w[6] = {bx, by - 1 * u, bx + sd * 12 * bs * u, by - (4 + fl * 6) * u, bx + sd * 6 * u, by + 3 * u};
            kni_cvx(w, 3, rgb(90, 50, 130), 256);
        }
        kni_oval(bx, by, 4.5f * u, 4 * u, rgb(70, 36, 100), 256);
        tfd_disc(bx - 1.5f * u, by - 0.6f * u, 1 * u, rgb(255, 230, 90), 256);
        tfd_disc(bx + 1.5f * u, by - 0.6f * u, 1 * u, rgb(255, 230, 90), 256);
    }
    tfd_noclip();
}

const app_t app_knight = {
        .name = "KNIGHT",
        .landscape = LAND,
        .needs = APP_NEEDS_IMU,  // tilt to run
        .round = APP_ROUND_HI,   // (the round boards: the level in the whole circle)
        .init = knight_init,
        .enter = knight_enter,
        .leave = knight_leave,
        .input = knight_input,
        .update = knight_update,
        .render = knight_render,
        .draw_icon = knight_icon,
};
