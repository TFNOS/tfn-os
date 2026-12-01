// TILES: piano tiles on the tall portrait screen (172 x 640), or on the portrait screen of
// the CoreS3 (240 x 320). Your taps play the melody.
//
// - 4 columns. Dark tiles come down the screen. Tap each dark tile before it leaves the
//   bottom: each tap plays the next note of the song (and a bass note on strong beats).
// - The height of a tile is the length of its note. A LONG tile (a long note) has a line in
//   the middle: hold it until it passes your finger (more points; an early release is not
//   a fail). A row with two dark tiles is a chord: tap both.
// - A tap on a white tile in the row of the next note, or a dark tile that leaves the
//   bottom, stops the song: "TRY AGAIN". Taps in other rows do nothing.
// - The first tile says START: the song starts with your first tap.
// - SONG: each time the song comes to its end you get a star, and the song plays again a
//   little faster. After 3 stars the song is complete. ENDLESS: no end, faster each time.
// - SPEED (the keys at the top of the list): NORMAL, FAST (x1.3), FASTER (x1.6), TURBO (x2).
//   A faster speed gives more points for each tile (x1 .. x4). Stars count at all speeds.
// - The hit zone is wide for big fingers: a tap counts for the next dark tile also a little
//   outside its column and above or below it (the time window is in ms, so it stays fair at
//   all speeds). A tap fails only when it is in the row of the tile and clearly far from it.
//   A second finger (two fingers at once) also counts, for chords.
// - 10 songs, easy to hard. The first 3 are open; a star on a song opens the next one.
// - MY SONGS: MIDI files from the web page (/data/midi). The first channel with notes is
//   the melody (the tiles); choose another channel on the song card. The other channels
//   play by themselves, in step with your taps. RANDOM picks a file for you.

#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/tunes.h"
#include "drumkit/drumkit.h"
#include "tfn/gfx.h"
#include "tfn/mfont.h"
#include "tfn/midifile.h"
#include "tfn/settings.h"
#include "tfn/storage.h"
#include "tfn/sysui.h"
#include "kscroll/kscroll.h"
#if BOARD_ROUND
#include "tfn/kfont.h"
#include "tfn/uikit.h"
#endif

#ifndef TILES_MIDI_DIR
#define TILES_MIDI_DIR STORAGE_MIDI
#endif

#if BOARD_BAR_SCREEN
#define SCR_W     172
#define SCR_H     640
#define NCOL      4
#define COL_W     43
#define UNIT_H    56   // one eighth note (the length unit of the songs)
#define HIT_Y     470  // the bottom of a tile is here when it is due
#define HUD_H     40
#define TAP_UP    24  // a tap counts at least this far above and below a tile
#define TAP_DOWN  40
#define LAP_POP_Y 200  // "STAR n!" while the song goes on
#define DIFF_Y    58   // the speed keys at the top of the list (content y)
#define DIFF_H    42
#define DIFF_X0   4
#define DIFF_W    40
#define DIFF_STEP 42
#elif BOARD_UI_TABLET
// The Tab5 (portrait 360 x 640): 4 columns of 90 px (15 mm). An eighth is 64 px; about 7 eighths show before a tile is
// due (between the 3.49 and the CoreS3). The tap window scales with the tile.
#define SCR_W     360
#define SCR_H     640
#define NCOL      4
#define COL_W     90
#define UNIT_H    64
#define HIT_Y     500
#define HUD_H     44
#define TAP_UP    24
#define TAP_DOWN  42
#define LAP_POP_Y 200
#define DIFF_Y    46
#define DIFF_H    56
#define DIFF_X0   10
#define DIFF_W    80
#define DIFF_STEP 86
#elif BOARD_ROUND
// THE ROUND LAYOUT: the round frame of the panel (app_t.round = APP_ROUND_HI: D = 466 on the AMOLED-1.75C,
// 412 on the Watcher). The 4 columns stand in the middle of the circle (0.17 D each: 79 px = 7.5 mm on the 1.75C); the
// tiles come out of the top of the circle and the hit line is at 0.74 D. The score is on the top arc, the stars of the
// song at the left of the columns, the speed at the right. The list, the card and the result card have their own
// round drawing (draw_list_round, list_tap_round, draw_result_round). All sizes come from D at run time.
#define RD        gfx_w
#define RF        (gfx_w / 345.0f)
#define SCR_W     RD
#define SCR_H     RD
#define NCOL      4
#define COL_W     (RD * 17 / 100)
#define COL_X0    ((RD - NCOL * COL_W) / 2)
#define UNIT_H    ((int)(36 * RF))
#define HIT_Y     (RD * 74 / 100)
#define HUD_H     (RD * 15 / 100)
#define TAP_UP    ((int)(14 * RF))
#define TAP_DOWN  ((int)(25 * RF))
#define LAP_POP_Y (RD * 30 / 100)
#define DIFF_Y    (RD * 16 / 100)
#define DIFF_H    (RD * 11 / 100)
#define DIFF_W    (RD * 17 / 100)
#define DIFF_STEP (RD * 18 / 100)
#define DIFF_X0   ((RD - 3 * DIFF_STEP - DIFF_W) / 2)
#else
// The CoreS3 (portrait): 4 columns of 60 px. An eighth is 36 px, so the tiles move at
// about 0.64 of the px speed of the 3.49 and the time that a tile shows before it is due
// is almost the same (about 2 s). The tap window scales with the tile.
#define SCR_W     240
#define SCR_H     320
#define NCOL      4
#define COL_W     60
#define UNIT_H    36
#define HIT_Y     236
#define HUD_H     30
#define TAP_UP    14
#define TAP_DOWN  25
#define LAP_POP_Y 100
#define DIFF_Y    38  // (the thumb: 44 px = 4.9 mm on the AMOLED)
#define DIFF_H    44
#define DIFF_X0   8
#define DIFF_W    54
#define DIFF_STEP 57
#endif
#ifndef COL_X0
#define COL_X0 0  // the left end of the first column (the round layout: the columns in the middle)
#endif
#define COLX(c)     (COL_X0 + (c) * COL_W)
#define N_SONGS     10
#define MAX_NOTES   200
#define RING        64  // events that are kept (on the screen and next)
#define N_PART      56
#define LAPS        3      // SONG: 3 times through the song = 3 stars
#define LAP_UP      0.15f  // each new lap is this much faster
#define ENDLESS_MAX 3.0f
#define LONG_LEN    3        // a note of this length or more is a long (hold) tile
#define SONG_MIDI   N_SONGS  // s_song for a song from a MIDI file
#define MAX_MIDI    48       // MIDI files in the list
#define MIDI_NAME   48
#define N_PEND      48  // accompaniment notes that wait for their time
#define ACC_VOICES  10  // accompaniment notes that sound at the same time
// The hit zone. Across: a tap counts for a tile up to LANE_TOL outside its column; it fails
// only when it is more than LANE_FAR from all the tiles of the row. Along: the window is a
// time (early: the tile is still above the finger; late: it went past), at least TAP_DOWN /
// TAP_UP px.
#define LANE_TOL   (COL_W * 45 / 100)
#define LANE_FAR   (COL_W * 3 / 4)
#define EARLY_MS   230
#define LATE_MS    170
#define N_DIFF     4
#define PERFECT_MS 100  // a tap this near the moment when the tile is at the hit line: PERFECT

// ---------------------------------------------------------------- songs

typedef struct {
    uint8_t p, len, p2, bass;
} note_t;

typedef struct {
    const char *name, *by;
    // notes: PITCH[:LENGTH][+CHORD][/BASS], LENGTH in eighths (2 when not given)
    const char *score;
    float speed;        // eighths per second at the start
    float accel;        // the speed goes up by this part to the end of the song
    uint8_t col[5][3];  // background top, background bottom, tile, tile light, accent
} song_def_t;

static const song_def_t SONGS[N_SONGS] = {
        {"TWINKLE",
         "TRADITIONAL",
         "C5/C3 C5 G5/E3 G5 | A5/F3 A5 G5:4+E5/C3 | F5/F3 F5 E5/C3 E5 | D5/G3 D5 C5:4/C3 | "
         "G5/C3 G5 F5/F3 F5 | E5/C3 E5 D5:4/G3 | G5/C3 G5 F5/F3 F5 | E5/C3 E5 D5:4/G3 | "
         "C5/C3 C5 G5/E3 G5 | A5/F3 A5 G5:4/C3 | F5/F3 F5 E5/C3 E5 | D5/G3 D5 C5:4+C4/C3",
         2.4f,
         0.10f,
         {{24, 20, 70}, {70, 40, 110}, {14, 16, 52}, {120, 140, 255}, {255, 215, 90}}},
        {"ODE TO JOY",
         "BEETHOVEN",
         "E5/C3 E5 F5/C3 G5 | G5/G2 F5 E5/G2 D5 | C5/A2 C5 D5/F2 E5 | E5:3/C3 D5:1 D5:4/G2 | "
         "E5/C3 E5 F5/C3 G5 | G5/G2 F5 E5/G2 D5 | C5/A2 C5 D5/F2 E5 | D5:3/G2 C5:1 C5:4+E5/C3 | "
         "D5/G2 D5 E5/C3 C5 | D5/G2 E5:1 F5:1 E5/C3 C5 | D5/G2 E5:1 F5:1 E5/C3 D5 | C5/F2 D5 G4:4/G2 | "
         "E5/C3 E5 F5/C3 G5 | G5/G2 F5 E5/G2 D5 | C5/A2 C5 D5/F2 E5 | D5:3/G2 C5:1 C5:4+G4/C3",
         2.6f,
         0.10f,
         {{255, 150, 90}, {150, 40, 90}, {70, 16, 50}, {255, 190, 150}, {255, 240, 160}}},
        {"JINGLE BELLS",
         "J. PIERPONT",
         "E5/C3 E5 E5:4/G3 | E5/C3 E5 E5:4/G3 | E5/C3 G5 C5:3/E3 D5:1 | E5:8+C5/C3 | "
         "F5/F3 F5 F5:3/A3 F5:1 | F5/C3 E5 E5/G3 E5:1 E5:1 | E5/D3 D5 D5/G3 E5 | D5:4/G3 G5:4+B4/G3 | "
         "E5/C3 E5 E5:4/G3 | E5/C3 E5 E5:4/G3 | E5/C3 G5 C5:3/E3 D5:1 | E5:8+C5/C3 | "
         "F5/F3 F5 F5/A3 F5 | F5/C3 E5 E5/G3 E5:1 E5:1 | G5/G3 G5 F5/G3 D5 | C5:8+E5/C3",
         3.0f,
         0.10f,
         {{30, 90, 60}, {120, 20, 30}, {10, 50, 30}, {200, 255, 220}, {255, 255, 255}}},
        {"HAPPY BIRTHDAY",
         "TRADITIONAL",
         "G4:1 G4:1 | A4/C3 G4 C5/E3 | B4:4/G3 G4:1 G4:1 | A4/G3 G4 D5/B3 | C5:4/C3 G4:1 G4:1 | "
         "G5/C3 E5 C5/E3 | B4/F3 A4 F5:1 F5:1 | E5/C3 C5 D5/G3 | C5:6+E5/C3",
         2.8f,
         0.10f,
         {{255, 120, 190}, {255, 200, 80}, {120, 20, 90}, {255, 200, 230}, {255, 255, 140}}},
        {"FUR ELISE",
         "BEETHOVEN",
         "E5:1 D#5:1 | E5:1 D#5:1 E5:1 B4:1 D5:1 C5:1 | A4:3/A2 C4:1 E4:1 A4:1 | B4:3/E2 E4:1 G#4:1 B4:1 | "
         "C5:3/A2 E4:1 E5:1 D#5:1 | E5:1 D#5:1 E5:1 B4:1 D5:1 C5:1 | A4:3/A2 C4:1 E4:1 A4:1 | "
         "B4:3/E2 E4:1 C5:1 B4:1 | A4:6+A3/A2",
         3.0f,
         0.10f,
         {{150, 120, 220}, {40, 30, 90}, {30, 20, 80}, {210, 190, 255}, {255, 220, 255}}},
        {"KOROBEINIKI",
         "RUSSIAN FOLK",
         "E5/E3 B4:1 C5:1 D5/E3 C5:1 B4:1 | A4/A2 A4:1 C5:1 E5/A2 D5:1 C5:1 | B4:3/G#2 C5:1 D5/E3 E5 | "
         "C5/A2 A4 A4:4+E4/A2 | D5:3/D3 F5:1 A5/D3 G5:1 F5:1 | E5:3/C3 C5:1 E5/C3 D5:1 C5:1 | "
         "B4/G#2 B4:1 C5:1 D5/E3 E5 | C5/A2 A4 A4:4+C5/A2",
         3.4f,
         0.12f,
         {{30, 140, 150}, {10, 30, 60}, {8, 40, 50}, {170, 255, 240}, {255, 90, 80}}},
        {"CAN-CAN",
         "OFFENBACH",
         "C5/C3 D5:1 F5:1 | E5:1/C3 D5:1 G5/G2 | G5/C3 G5:1 A5:1 | E5:1/C3 F5:1 D5/G2 | "
         "D5/G2 D5:1 F5:1 | E5:1/G2 D5:1 C5:1 C6:1 | B5:1/G2 A5:1 G5:1 F5:1 | E5:1/G2 D5:1 C5/C3 | "
         "C5/C3 D5:1 F5:1 | E5:1/C3 D5:1 G5/G2 | G5/C3 G5:1 A5:1 | E5:1/C3 F5:1 D5/G2 | "
         "D5/G2 D5:1 F5:1 | E5:1/G2 D5:1 C5:1 G5:1 | D5:1/G2 E5:1 C5/C3 | C5:4+E5/C3",
         3.6f,
         0.15f,
         {{255, 90, 60}, {90, 10, 30}, {60, 6, 20}, {255, 180, 140}, {255, 230, 90}}},
        {"THE ENTERTAINER",
         "S. JOPLIN",
         "D4:1 D#4:1 | E4:1/C3 C5 E4:1 C5 E4:1 C5:1 | C5:6/C3 C5:1 D5:1 | D#5:1/C3 E5:1 C5:1 D5:1 E5/G2 B4:1 D5:1 | "
         "C5:6/C3 D4:1 D#4:1 | E4:1/C3 C5 E4:1 C5 E4:1 C5:1 | C5:6/C3 A4:1 G4:1 | "
         "F#4:1/D3 A4:1 C5:1 E5/D3 D5:1 C5:1 A4:1 | D5:6+F#4/G2",
         3.6f,
         0.10f,
         {{190, 150, 90}, {60, 36, 20}, {50, 30, 14}, {255, 230, 180}, {255, 210, 100}}},
        {"MOUNTAIN KING",
         "E. GRIEG",
         "A4:1/A2 B4:1 C5:1 D5:1 E5:1 C5:1 E5 | D#5:1/B2 B4:1 D#5 D5:1/A#2 A#4:1 D5 | "
         "A4:1/A2 B4:1 C5:1 D5:1 E5:1 C5:1 E5:1 A5:1 | G5:1/E3 E5:1 C5:1 E5:1 G5:4 | "
         "E5:1/E3 F#5:1 G#5:1 A5:1 B5:1 G#5:1 B5 | C6:1/F3 G#5:1 C6 B5:1/E3 G#5:1 B5 | "
         "E5:1/E3 F#5:1 G#5:1 A5:1 B5:1 G#5:1 B5:1 E6:1 | D6:1/E3 B5:1 G#5:1 B5:1 D6:4+E5/E3",
         2.8f,
         0.90f,
         {{40, 110, 60}, {6, 20, 12}, {4, 14, 8}, {120, 255, 140}, {200, 255, 120}}},
        {"CANON IN D",
         "PACHELBEL",
         "F#5:4+D4/D3 E5:4+A3/A2 | D5:4+B3/B2 C#5:4+F#3/F#2 | B4:4+G3/G2 A4:4+D3/D3 | B4:4+G3/G2 C#5:4+A3/A2 | "
         "D5:1/D3 C#5:1 B4:1 A4:1 G4:1/A2 F#4:1 G4:1 E4:1 | D4:1/B2 F#4:1 A4:1 G4:1 F#4:1/F#2 D4:1 F#4:1 E4:1 | "
         "D4:1/G2 B3:1 D4:1 A4:1 G4:1/D3 B4:1 A4:1 G4:1 | F#4:1/G2 D4:1 E4:1 C#5:1 D5:1/A2 F#5:1 A5:1 A4:1 | "
         "B4/D3 G4 A4/A2 F#4 | D4/B2 D5 D5:4+F#4/F#2 | D5:8+A4/D3",
         3.2f,
         0.10f,
         {{120, 190, 255}, {20, 50, 130}, {14, 30, 100}, {200, 230, 255}, {255, 255, 200}}},
};

static note_t s_notes[N_SONGS][MAX_NOTES];
static uint16_t s_nn[N_SONGS];
static uint16_t s_units[N_SONGS];           // song length in eighths
static uint16_t s_pre[N_SONGS][MAX_NOTES];  // start of each note in the song, in eighths
static uint16_t s_theme[N_SONGS][5];
static bool s_data_ok;

// the song that plays: a built-in song or a MIDI file
typedef struct {
    const note_t *notes;
    const uint16_t *pre;
    uint16_t nn, units;
    float speed, accel;
    uint8_t long_len;
    const uint8_t (*col)[3];
    const char *name;
} cur_t;
static cur_t s_cur;

// MIDI files: the list, and a record for each (stars, melody channel, best score)
#define REC_STARS(r) ((int)((r) >> 30))
#define REC_CH(r)    ((int)(((r) >> 25) & 31))  // 0 = the first channel, else channel + 1
#define REC_BEST(r)  ((r) & 0x1FFFFFFu)
static char s_mfile[MAX_MIDI][MIDI_NAME];
static int s_nmidi;
static uint32_t s_mrec[MAX_MIDI];
static bool s_mbad[MAX_MIDI];  // the file did not load (RANDOM does not pick it)
static char s_old_file[MAX_MIDI][MIDI_NAME];
static uint32_t s_old_rec[MAX_MIDI];
static bool s_old_bad[MAX_MIDI];
static midi_song_t s_mid;  // the MIDI song that is loaded
static note_t *s_mnotes;   // its tiles (PSRAM)
static int s_mid_file = -1, s_mid_ch = -1;
static char s_mid_name[22];
// the MIDI song on the big card: its channels (to choose the melody)
static struct {
    int file;
    bool ok;
    uint16_t channels;
    uint16_t notes[16];
    uint8_t lo[16], hi[16];
    int8_t first, suggest;
} s_fi = {.file = -1};
static int s_feat_ch = -1;
// accompaniment notes that wait for their time
typedef struct {
    int64_t due;
    uint16_t idx;
} pend_t;
static pend_t s_pend[N_PEND];
static int s_npend;
static int64_t s_vend[ACC_VOICES];
// loading a file: one frame shows LOADING first
static int s_load_file = -1, s_load_mode, s_load_ch;
static bool s_load_drawn, s_load_random;
static int s_load_tries;
static int s_last_pick = -1;  // the MIDI file that played last (RANDOM avoids it)
static char s_msg[48];
static int64_t s_msg_until;

// ---------------------------------------------------------------- state

enum {
    ST_LIST,
    ST_PLAY,
    ST_FAIL,
    ST_WIN,
    ST_LOAD
};
enum {
    M_SONG,
    M_ENDLESS
};

typedef struct {
    float u;  // start position, in eighths
    uint8_t len;
    int8_t col[2];  // columns; col[1] = -1: one tile
    uint8_t pitch[2], bass;
    bool hit[2];
    float ht[2];        // s since the hit (animation)
    bool hold;          // a long tile (only with one tile)
    uint16_t idx, lap;  // note in the song, time through the song
} ev_t;

typedef struct {
    bool on;
    uint32_t ev;          // absolute event number
    float press_y, top0;  // the finger, and the tile top at the press
    float prog;           // 0..1
} hold_t;

typedef struct {
    float x, y, vx, vy, life, r;
    uint16_t c;
    uint8_t kind;
} part_t;
enum {
    P_SPARK,
    P_NOTE,
    P_RING,
    P_WAVE
};

// Each tap is PERFECT (the tile at the hit line) or GOOD; PERFECT taps in a row make a streak and a
// multiplier (x2 from 8, x3 from 20, x4 from 40); the column lights up, a wide ripple, the background pulses
static int s_streak;     // PERFECT taps in a row
static int s_judge;      // the word now: 1 PERFECT, 2 GOOD
static float s_judge_t;  // its time (s; 0 = none)
static int s_judge_col;
static float s_glow[4];  // the light of each column (1 .. 0)
static float s_glow_y[4];
static float s_pulse;     // the background pulse (1 .. 0)
static float s_mult_pop;  // a new multiplier: a short zoom of its word

static int mult_of(int streak)
{
    return streak >= 40 ? 4 : (streak >= 20 ? 3 : (streak >= 8 ? 2 : 1));
}

static const char *const DIFF_NAME[N_DIFF] = {"NORMAL", "FAST", "FASTER", "TURBO"};
static const char *const DIFF_X[N_DIFF] = {"X1", "X1.3", "X1.6", "X2"};
static const float DIFF_MULT[N_DIFF] = {1.0f, 1.3f, 1.6f, 2.0f};
static int s_diff;  // the speed (0..N_DIFF - 1), kept in "til_diff"
// the speed of the next song: the key (the list and the settings panel write it; a change in a song waits for the next one)
static void diff_load(void)
{
    uint32_t d = store_get("til_diff", 0);
    s_diff = d < N_DIFF ? (int)d : 0;
}

static int s_state;
static int s_mode;
static int s_song;  // the song that plays
static int s_feat;  // the song on the big card
static uint8_t s_stars[N_SONGS];
static uint32_t s_best[N_SONGS], s_best_end[N_SONGS];

static ev_t s_ev[RING];
static uint32_t s_ev_base, s_ev_n;   // absolute number of the oldest event, and the count
static uint32_t s_next;              // absolute number of the next event to tap
static uint32_t s_total;             // SONG: all events of the 3 laps
static uint16_t s_gen_i, s_gen_lap;  // the next note to make
static int8_t s_last_col[2] = {-1, -1};
static bool s_gen_done;

static bool s_started;
static float s_pos;    // eighths that went past
static float s_speed;  // eighths per second
static int s_laps;     // stars in this game
static uint32_t s_score;
static bool s_new_best;
static hold_t s_hold;
static int64_t s_last, s_state_at;
static float s_flash;
static int s_fail_col;    // the white cell that was tapped (-1: a missed tile)
static float s_fail_top;  // y of the red cell
static float s_fail_h;
static float s_back_to;  // the board goes back to show the missed tile
static int s_lap_pop;
static float s_lap_t;

static part_t s_part[N_PART];
static float s_light;  // the moving light line

// list screen
static float s_list_y;  // the position of the list to draw (ks_pos(&s_ks), set in each update)
static kscroll_t s_ks;  // the momentum scroll of the list (libs/kscroll)
static bool s_dragging;
static float s_shake_lock;

static uint16_t c_white, c_black, c_text, c_dim;
// MF_LABEL (capitals of 11 px) in place of the size-1 font (7 px: too small to read). y is the top,
// as for gfx_text. (mf_text does not obey the gfx clip box: only where the text stays in its place.)
static void lbl(int x, int y, const char *s, uint16_t c)
{
    mf_text(&MF_LABEL, x, y + 11, s, c, 255, 1);
}
static void lbl_in(int x, int w, int y, const char *s, uint16_t c)
{
    mf_text_c(&MF_LABEL, x + w / 2, y + 11, s, c, 255, 1);
}

// ---------------------------------------------------------------- helpers

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() % 10007) / 10006.0f;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static uint16_t mix(const uint8_t *a, const uint8_t *b, int k, int n)
{
    return rgb((uint8_t)(a[0] + (b[0] - a[0]) * k / n), (uint8_t)(a[1] + (b[1] - a[1]) * k / n),
               (uint8_t)(a[2] + (b[2] - a[2]) * k / n));
}

static uint16_t shade(const uint8_t *c, int pct)
{
    int r = c[0] * pct / 100, g = c[1] * pct / 100, b = c[2] * pct / 100;
    return rgb((uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b));
}

static bool unlocked(int s)
{
    return s < 3 || s_stars[s - 1] >= 1;
}

static int parse_pitch(const char **sp)
{
    static const int8_t BASE[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    const char *s = *sp;
    if (*s < 'A' || *s > 'G') {
        return -1;
    }
    int n = BASE[*s - 'A'];
    s++;
    if (*s == '#') {
        n++;
        s++;
    } else if (*s == 'b') {
        n--;
        s++;
    }
    if (*s < '0' || *s > '9') {
        return -1;
    }
    int oct = *s - '0';
    s++;
    *sp = s;
    return 12 * (oct + 1) + n;
}

// "E5:3+C5/C3 ..." -> notes. Returns the count, or -1 for a bad text.
static int parse_song(const char *src, note_t *out, int max)
{
    int n = 0;
    const char *s = src;
    while (*s) {
        if (*s == ' ' || *s == '|') {
            s++;
            continue;
        }
        int p = parse_pitch(&s);
        if (p < 0) {
            return -1;
        }
        int len = 2, p2 = 0, bass = 0;
        if (*s == ':') {
            s++;
            if (!isdigit((unsigned char)*s)) {
                return -1;
            }
            len = 0;
            while (isdigit((unsigned char)*s)) {
                len = len * 10 + (*s++ - '0');
            }
        }
        if (*s == '+') {
            s++;
            p2 = parse_pitch(&s);
            if (p2 < 0) {
                return -1;
            }
        }
        if (*s == '/') {
            s++;
            bass = parse_pitch(&s);
            if (bass < 0) {
                return -1;
            }
        }
        if (*s && *s != ' ' && *s != '|') {
            return -1;
        }
        if (n >= max || len < 1 || len > 16) {
            return -1;
        }
        out[n++] = (note_t){(uint8_t)p, (uint8_t)len, (uint8_t)p2, (uint8_t)bass};
    }
    return n;
}

// ---------------------------------------------------------------- sound

#define TL_GROUP 41  // the group of all notes of TILES: the leave releases it

static void voice(float f, float dur_s, uint8_t wave, int vol, uint8_t hp)
{
    if (f <= 0 || f > 16000 || vol <= 0) {
        return;
    }
    audio_voice_t v = {
            .dur = (uint32_t)(dur_s * AUDIO_SAMPLE_RATE),
            .f0 = f,
            .f1 = f,
            .wave = wave,
            .vol = (uint8_t)(vol > 100 ? 100 : vol),
            .attack_ms = 2,
            .shape = AUDIO_PERC,
            .hp = hp,
            .group = TL_GROUP,
    };
    if (v.dur < 2) {
        v.dur = 2;
    }
    audio_play(&v);
}

// a piano-like note: a sine with a soft second harmonic and a small hammer noise
static void piano(int midi, float dur_s, int vol)
{
    float f = audio_midi_hz((float)midi);
    if (dur_s < 0.9f) {
        dur_s = 0.9f;
    }
    voice(f, dur_s, W_SINE, vol, 0);
    voice(f * 2.0f, dur_s * 0.45f, W_SINE, vol / 3, 0);
    voice(f * 3.0f, 0.18f, W_TRI, vol / 10, 0);
    voice(2600, 0.012f, W_NOISE, 5, 120);
}

static void bass_note(int midi)
{
    float f = audio_midi_hz((float)midi);
    voice(f, 1.3f, W_TRI, 26, 0);
    voice(f, 1.0f, W_SINE, 18, 0);
}

static void snd_fail(void)
{
    voice(220, 0.45f, W_SQUARE, 16, 0);
    voice(233, 0.45f, W_SQUARE, 16, 0);
    voice(110, 0.6f, W_TRI, 40, 0);
    sfx_play(SFX_BUMP);
}

// ---------------------------------------------------------------- particles

static void part_add(float x, float y, float vx, float vy, float life, float r, uint16_t c, uint8_t kind)
{
    int k = 0;
    for (int i = 0; i < N_PART; i++) {
        if (s_part[i].life <= 0) {
            k = i;
            break;
        }
        if (s_part[i].life < s_part[k].life) {
            k = i;
        }
    }
    s_part[k] = (part_t){x, y, vx, vy, life, r, c, kind};
}

static void burst(float x, float y)
{
    const uint8_t *acc = s_cur.col[4], *lt = s_cur.col[3];
    part_add(x, y, 0, 0, 0.45f, 6, shade(lt, 100), P_RING);
    part_add(x, y, 0, 0, 0.35f, 10, shade(acc, 100), P_WAVE);  // a wide ripple
    for (int i = 0; i < 9; i++) {
        float a = frand(0, 6.2831853f), v = frand(40, 160);
        part_add(x, y, fcos(a) * v, fsin(a) * v - 40, frand(0.3f, 0.7f), 2,
                 i & 1 ? shade(acc, 100) : rgb(255, 255, 255), P_SPARK);
    }
    part_add(x + frand(-10, 10), y - 10, frand(-20, 20), -frand(70, 110), 1.1f, 0, shade(acc, 100), P_NOTE);
}

// ---------------------------------------------------------------- events

static ev_t *ev_at(uint32_t a)
{
    if (a < s_ev_base || a >= s_ev_base + s_ev_n) {
        return NULL;
    }
    return &s_ev[a % RING];
}

static int pick_col(int avoid0, int avoid1, int other)
{
    for (int tries = 0; tries < 12; tries++) {
        int c = (int)(esp_random() % NCOL);
        if (c == other) {
            continue;
        }
        if (tries < 8 && (c == avoid0 || c == avoid1)) {
            continue;
        }
        return c;
    }
    for (int c = 0; c < NCOL; c++) {
        if (c != other) {
            return c;
        }
    }
    return 0;
}

// make events until the screen is full (and some more)
static void generate(void)
{
    while (!s_gen_done && s_ev_n < RING && s_cur.nn > 0) {
        const note_t *n = &s_cur.notes[s_gen_i];
        // the position: laps before, and the notes before in this lap
        float u = (float)s_gen_lap * s_cur.units + s_cur.pre[s_gen_i];
        uint32_t a = s_ev_base + s_ev_n;
        if (a > 0) {
            ev_t *prev = ev_at(a - 1);
            if (prev && u > s_pos + 18) {
                break;  // far enough ahead
            }
        }
        ev_t *e = &s_ev[a % RING];
        memset(e, 0, sizeof(*e));
        e->u = u;
        e->len = n->len;
        e->pitch[0] = n->p;
        e->pitch[1] = n->p2;
        e->bass = n->bass;
        e->idx = s_gen_i;
        e->lap = s_gen_lap;
        e->col[0] = (int8_t)pick_col(s_last_col[0], s_last_col[1], -1);
        e->col[1] = n->p2 ? (int8_t)pick_col(s_last_col[0], s_last_col[1], e->col[0]) : -1;
        e->hold = !n->p2 && n->len >= s_cur.long_len;
        s_last_col[0] = e->col[0];
        s_last_col[1] = e->col[1];
        s_ev_n++;
        // the next note
        s_gen_i++;
        if (s_gen_i >= s_cur.nn) {
            s_gen_i = 0;
            s_gen_lap++;
            if (s_mode == M_SONG && s_gen_lap >= LAPS) {
                s_gen_done = true;
            }
        }
    }
    // forget events that went away at the bottom
    while (s_ev_n > 0 && s_ev_base + 2 < s_next) {
        ev_t *e = &s_ev[s_ev_base % RING];
        float bot = HIT_Y - (e->u - s_pos) * UNIT_H;
        if (bot - e->len * UNIT_H < SCR_H + 40) {
            break;
        }
        if (s_hold.on && s_hold.ev == s_ev_base) {
            break;
        }
        s_ev_base++;
        s_ev_n--;
    }
}

static float tile_bottom(const ev_t *e, float pos)
{
    return HIT_Y - (e->u - pos) * UNIT_H;
}

static float lap_mult(int lap)
{
    float m = 1.0f + LAP_UP * lap;
    if (s_mode == M_ENDLESS && m > ENDLESS_MAX) {
        m = ENDLESS_MAX;
    }
    return m;
}

static float target_speed(void)
{
    const ev_t *e = ev_at(s_next);
    int lap = e ? e->lap : s_laps;
    float k = e ? (float)e->idx / (float)s_cur.nn : 1.0f;
    return s_cur.speed * DIFF_MULT[s_diff] * lap_mult(lap) * (1.0f + s_cur.accel * k);
}

// ---------------------------------------------------------------- MIDI songs

static uint32_t name_hash(const char *n)
{
    uint32_t h = 2166136261u;
    for (; *n; n++) {
        h = (h ^ (uint8_t)*n) * 16777619u;
    }
    return h;
}

static void midi_key(int i, char *key, int len)
{
    snprintf(key, len, "til_m%08lx", (unsigned long)name_hash(s_mfile[i]));
}

static void midi_path(int i, char *buf, int len)
{
    snprintf(buf, len, "%s/%s", TILES_MIDI_DIR, s_mfile[i]);
}

// the name on the screen: no ".mid", "_" as a space, short
static void midi_label(int i, char *out, int len)
{
    snprintf(out, len, "%s", s_mfile[i]);
    char *dot = strrchr(out, '.');
    if (dot) {
        *dot = 0;
    }
    for (char *c = out; *c; c++) {
        if (*c == '_') {
            *c = ' ';
        }
    }
}

static bool is_midi_name(const char *n)
{
    size_t l = strlen(n);
    if (n[0] == '.' || l < 5 || l >= MIDI_NAME) {
        return false;
    }
    const char *e = n + l - 4;
    if (l > 5 && !strcasecmp(n + l - 5, ".midi")) {
        return true;
    }
    return !strcasecmp(e, ".mid");
}

static int cmp_name(const void *a, const void *b)
{
    return strcasecmp((const char *)a, (const char *)b);
}

// Read the list of MIDI files and their records (when the list screen opens). A file that
// was in the list before keeps its record; only new files read NVS.
static void midi_scan(void)
{
    int old = s_nmidi;
    memcpy(s_old_file, s_mfile, sizeof(s_old_file));
    memcpy(s_old_rec, s_mrec, sizeof(s_old_rec));
    memcpy(s_old_bad, s_mbad, sizeof(s_old_bad));
    s_nmidi = 0;
    DIR *d = opendir(TILES_MIDI_DIR);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL && s_nmidi < MAX_MIDI) {
            if (is_midi_name(e->d_name)) {
                snprintf(s_mfile[s_nmidi++], MIDI_NAME, "%s", e->d_name);
            }
        }
        closedir(d);
    }
    qsort(s_mfile, s_nmidi, MIDI_NAME, cmp_name);
    char key[16];
    for (int i = 0; i < s_nmidi; i++) {
        int k = 0;
        while (k < old && strcmp(s_old_file[k], s_mfile[i])) {
            k++;
        }
        if (k < old) {
            s_mrec[i] = s_old_rec[k];
            s_mbad[i] = s_old_bad[k];
        } else {
            midi_key(i, key, sizeof(key));
            s_mrec[i] = store_get(key, 0);
            s_mbad[i] = false;
        }
    }
    if (s_feat >= N_SONGS + s_nmidi) {
        s_feat = 0;
    }
    s_fi.file = -1;  // read the card again
}

// The channels of the MIDI song on the big card, and the melody channel to use.
static void feat_info(void)
{
    if (s_feat < N_SONGS) {
        return;
    }
    int f = s_feat - N_SONGS;
    if (s_fi.file == f) {
        return;
    }
    memset(&s_fi, 0, sizeof(s_fi));
    s_fi.file = f;
    s_fi.first = s_fi.suggest = -1;
    char path[96], err[40];
    midi_path(f, path, sizeof(path));
    midi_song_t t;
    s_fi.ok = midifile_load(path, -1, &t, err, sizeof(err));
    if (s_fi.ok) {
        s_fi.channels = t.channels;
        memcpy(s_fi.notes, t.ch_notes, sizeof(s_fi.notes));
        memcpy(s_fi.lo, t.ch_lo, sizeof(s_fi.lo));
        memcpy(s_fi.hi, t.ch_hi, sizeof(s_fi.hi));
        s_fi.first = (int8_t)t.melody_ch;
        s_fi.suggest = t.suggest_ch;
        midifile_free(&t);
    }
    int saved = REC_CH(s_mrec[f]) - 1;
    s_feat_ch = (saved >= 0 && saved != 9 && (s_fi.channels & (1u << saved))) ? saved : s_fi.first;
}

// the next melody channel (not the drums) in a direction
static int next_channel(int ch, int dir)
{
    for (int k = 1; k <= 16; k++) {
        int c = (ch + dir * k + 32) % 16;
        if (c != 9 && (s_fi.channels & (1u << c))) {
            return c;
        }
    }
    return ch;
}

static void acc_reset(void)
{
    s_npend = 0;
}

static void midi_unload(void)
{
    acc_reset();
    midifile_free(&s_mid);
    free(s_mnotes);
    s_mnotes = NULL;
    s_mid_file = -1;
}

static void message(const char *m, int64_t now)
{
    snprintf(s_msg, sizeof(s_msg), "%s", m);
    s_msg_until = now + 3000;
}

// Read and simplify a MIDI file into the song that plays.
static bool midi_load_song(int f, int ch, char *err, int errlen)
{
    midi_unload();
    char path[96];
    midi_path(f, path, sizeof(path));
    if (!midifile_load(path, ch, &s_mid, err, errlen)) {
        return false;
    }
    s_mnotes = heap_caps_malloc((size_t)s_mid.ntiles * sizeof(note_t), MALLOC_CAP_SPIRAM);
    if (!s_mnotes) {
        midifile_free(&s_mid);
        snprintf(err, errlen, "NO MEMORY");
        return false;
    }
    for (int i = 0; i < s_mid.ntiles; i++) {
        const midi_tile_t *t = &s_mid.tiles[i];
        s_mnotes[i] = (note_t){t->p, t->len, t->p2, 0};
    }
    s_mid_file = f;
    s_mid_ch = s_mid.melody_ch;
    midi_label(f, s_mid_name, sizeof(s_mid_name));
    s_cur = (cur_t){s_mnotes,    s_mid.pre, (uint16_t)s_mid.ntiles, s_mid.units,
                    s_mid.speed, 0.10f,     s_mid.long_len,         SONGS[name_hash(s_mfile[f]) % N_SONGS].col,
                    s_mid_name};
    return true;
}

// GM drum notes -> the drum kit
static int gm_drum(int n)
{
    switch (n) {
    case 35:
    case 36:
        return DK_KICK;
    case 37:
        return DK_RIM;
    case 38:
    case 40:
        return DK_SNARE;
    case 39:
        return DK_CLAP;
    case 42:
    case 44:
        return DK_CHAT;
    case 46:
        return DK_OHAT;
    case 41:
    case 43:
    case 45:
        return DK_TOM_LO;
    case 47:
    case 48:
    case 50:
        return DK_TOM_HI;
    case 49:
    case 52:
    case 55:
    case 57:
        return DK_CRASH;
    case 51:
    case 53:
    case 59:
        return DK_RIDE;
    case 56:
        return DK_COWBELL;
    case 54:
    case 69:
    case 70:
    case 82:
        return DK_SHAKER;
    default:
        return n < 60 ? DK_RIM : -1;
    }
}

// one accompaniment note: a soft synth timbre, quieter than the melody
static void acc_play(const midi_acc_t *a, int delay_ms, int64_t now)
{
    int slot = -1;
    for (int v = 0; v < ACC_VOICES; v++) {
        if (s_vend[v] <= now) {
            slot = v;
            break;
        }
    }
    if (slot < 0) {
        return;  // too many notes now: this one is left out
    }
    float sp = s_speed > 0.5f ? s_speed : 0.5f;
    float beat_s = s_mid.upb / sp;
    float dur = a->dur / 48.0f * beat_s;
    dur = clampf(dur, 0.06f, 2.5f);
    int vel = a->vel < 20 ? 20 : a->vel;
    if (a->timbre == TIMBRE_DRUMS) {
        int dk = gm_drum(a->pitch);
        if (dk >= 0) {
            drum_play(KIT_ROCK, dk, vel * 3 / 4, 0);
        }
        s_vend[slot] = now + 200;
        return;
    }
    static const struct {
        uint8_t wave, vol, att, shape, lp;
        float min_s, max_s;
    } T[6] = {
            [TIMBRE_PIANO] = {W_SINE, 22, 2, AUDIO_PERC, 0, 0.5f, 1.6f},
            [TIMBRE_ORGAN] = {W_SQUARE, 9, 6, AUDIO_SUSTAIN, 70, 0.1f, 2.5f},
            [TIMBRE_STRINGS] = {W_SAW, 9, 80, AUDIO_SUSTAIN, 60, 0.2f, 2.5f},
            [TIMBRE_BASS] = {W_TRI, 26, 3, AUDIO_PERC, 0, 0.25f, 1.2f},
            [TIMBRE_LEAD] = {W_PULSE, 10, 8, AUDIO_SUSTAIN, 100, 0.1f, 2.0f},
            [TIMBRE_PLUCK] = {W_SAW, 14, 2, AUDIO_PERC, 90, 0.2f, 0.6f},
    };
    int k = a->timbre < 6 ? a->timbre : TIMBRE_PIANO;
    float d = clampf(dur, T[k].min_s, T[k].max_s);
    float f = audio_midi_hz((float)a->pitch);
    if (f > 12000) {
        return;
    }
    audio_voice_t v = {
            .delay = (uint32_t)delay_ms * AUDIO_SAMPLE_RATE / 1000,
            .dur = (uint32_t)(d * AUDIO_SAMPLE_RATE),
            .f0 = f,
            .f1 = f,
            .wave = T[k].wave,
            .vol = (uint8_t)(T[k].vol * vel / 127),
            .attack_ms = T[k].att,
            .shape = T[k].shape,
            .lp = T[k].lp,
            .group = TL_GROUP,
    };
    if (!v.vol) {
        v.vol = 1;
    }
    audio_play(&v);
    s_vend[slot] = now + delay_ms + (int64_t)(d * 1000);
}

// A melody tile was hit: its accompaniment notes come in the time of this tile, at the
// speed now. Notes of the tile before that did not play yet go away (you were early).
static void acc_segment(int seg, int64_t now)
{
    if (s_song != SONG_MIDI || !s_mid.nacc) {
        return;
    }
    int k = 0;
    for (int i = 0; i < s_npend; i++) {
        if (s_pend[i].due <= now + 30) {
            s_pend[k++] = s_pend[i];
        }
    }
    s_npend = k;
    int lo = 0, hi = s_mid.nacc;
    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (s_mid.acc[m].seg < seg) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }
    float sp = s_speed > 0.5f ? s_speed : 0.5f;
    float tile_ms = s_mnotes[seg].len * 1000.0f / sp;
    for (int i = lo; i < s_mid.nacc && s_mid.acc[i].seg == seg && s_npend < N_PEND; i++) {
        s_pend[s_npend++] = (pend_t){now + (int64_t)(s_mid.acc[i].at / 65536.0f * tile_ms), (uint16_t)i};
    }
}

// Send the accompaniment notes that are due (a few each frame: the audio queue is short).
static void acc_update(int64_t now)
{
    int sent = 0;
    for (int i = 0; i < s_npend && sent < 6;) {
        const midi_acc_t *a = &s_mid.acc[s_pend[i].idx];
        int64_t lead = a->timbre == TIMBRE_DRUMS ? 0 : 40;
        if (s_pend[i].due <= now + lead) {
            int64_t dl = s_pend[i].due - now;
            acc_play(a, dl > 0 ? (int)dl : 0, now);
            sent++;
            s_pend[i] = s_pend[--s_npend];
        } else {
            i++;
        }
    }
}

// ---------------------------------------------------------------- game

static void save_results(void)
{
    char key[16];
    if (s_song == SONG_MIDI) {
        // a MIDI song: stars, the melody channel and the best score in one record
        int f = s_mid_file;
        if (f < 0 || f >= s_nmidi) {
            return;
        }
        uint32_t r = s_mrec[f];
        int stars = REC_STARS(r);
        uint32_t best = REC_BEST(r);
        if (s_mode == M_SONG && s_laps > stars) {
            stars = s_laps;
        }
        if (s_mode == M_SONG && s_score > best) {
            best = s_score > 0x1FFFFFFu ? 0x1FFFFFFu : s_score;
            s_new_best = true;
        }
        r = ((uint32_t)stars << 30) | ((uint32_t)(s_mid_ch + 1) << 25) | best;
        if (r != s_mrec[f]) {
            s_mrec[f] = r;
            midi_key(f, key, sizeof(key));
            store_set(key, r);
        }
        return;
    }
    if (s_mode == M_SONG) {
        if (s_laps > s_stars[s_song]) {
            s_stars[s_song] = (uint8_t)s_laps;
            uint32_t packed = 0;
            for (int i = 0; i < N_SONGS; i++) {
                packed |= (uint32_t)(s_stars[i] & 3) << (2 * i);
            }
            store_set("til_st", packed);
        }
        if (s_score > s_best[s_song]) {
            s_best[s_song] = s_score;
            s_new_best = true;
            snprintf(key, sizeof(key), "til_b%d", s_song);
            store_set(key, s_score);
        }
    } else if (s_score > s_best_end[s_song]) {
        s_best_end[s_song] = s_score;
        s_new_best = true;
        snprintf(key, sizeof(key), "til_e%d", s_song);
        store_set(key, s_score);
    }
}

static bool s_tune_on;  // the start tune can still play

// the start of a game with the song in s_cur
static void begin(int mode, int64_t now)
{
    s_mode = mode;
    s_ev_base = s_ev_n = 0;
    s_next = 0;
    s_gen_i = s_gen_lap = 0;
    s_gen_done = false;
    s_last_col[0] = s_last_col[1] = -1;
    s_total = (uint32_t)s_cur.nn * LAPS;
    s_started = false;
    s_pos = 0;
    diff_load();  // (a change in the panel during the last song)
    s_speed = s_cur.speed * DIFF_MULT[s_diff];
    s_laps = 0;
    s_score = 0;
    s_new_best = false;
    s_hold.on = false;
    s_fail_col = -1;
    s_lap_pop = 0;
    s_flash = 0;
    s_streak = 0;
    s_judge_t = 0;
    s_pulse = s_mult_pop = 0;
    for (int c = 0; c < NCOL; c++) {
        s_glow[c] = 0;
    }
    for (int i = 0; i < N_PART; i++) {
        s_part[i].life = 0;
    }
    acc_reset();
    generate();
    s_state = ST_PLAY;
    s_state_at = now;
    // the tune plays while the player finds the first tile; the first tile stops it
    tune_play(TUNE_TILES);
    s_tune_on = true;
}

static void start_song(int song, int mode, int64_t now)
{
    if (!unlocked(song) || !s_data_ok) {
        return;
    }
    midi_unload();
    s_song = song;
    s_feat = song;
    store_set("til_last", (uint32_t)song);
    s_cur = (cur_t){s_notes[song],     s_pre[song], s_nn[song],      s_units[song],   SONGS[song].speed,
                    SONGS[song].accel, LONG_LEN,    SONGS[song].col, SONGS[song].name};
    begin(mode, now);
}

// A MIDI song: show LOADING for one frame, then read the file (tiles_update).
static void start_midi(int f, int mode, int ch, int64_t now)
{
    if (f < 0 || f >= s_nmidi) {
        return;
    }
    s_load_file = f;
    s_load_mode = mode;
    s_load_ch = ch;
    s_load_drawn = false;
    s_load_random = false;
    s_state = ST_LOAD;
    s_state_at = now;
    sfx_play(SFX_CLICK);
}

// the saved melody channel of a file, or -1 (the first channel)
static int saved_channel(int f)
{
    return REC_CH(s_mrec[f]) - 1;
}

// a random file that did not fail, not the last one if there is another; -1 = none
static int random_file(void)
{
    int good = 0;
    for (int i = 0; i < s_nmidi; i++) {
        good += !s_mbad[i];
    }
    if (good == 0) {
        return -1;
    }
    int last = s_last_pick;
    int pick = (int)(esp_random() % (uint32_t)good);
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0, k = 0; i < s_nmidi; i++) {
            if (s_mbad[i]) {
                continue;
            }
            if (k++ == pick && (i != last || good == 1)) {
                return i;
            }
        }
        pick = (pick + 1) % good;  // the pick was the last file: the next one
    }
    return -1;
}

static void start_random(int64_t now)
{
    int f = random_file();
    if (f < 0) {
        return;
    }
    start_midi(f, M_SONG, saved_channel(f), now);
    s_load_random = true;
    s_load_tries = 0;
}

static void load_now(int64_t now)
{
    char err[40];
    int f = s_load_file;
    if (midi_load_song(f, s_load_ch, err, sizeof(err))) {
        s_load_file = -1;
        s_last_pick = f;
        s_song = SONG_MIDI;
        s_feat = N_SONGS + f;
        s_fi.file = -1;
        begin(s_load_mode, now);
        return;
    }
    s_mbad[f] = true;
    if (s_load_random && ++s_load_tries < 6) {
        // RANDOM: this file does not play, so another one (the next frame)
        int g = random_file();
        if (g >= 0) {
            s_load_file = g;
            s_load_ch = saved_channel(g);
            return;
        }
    }
    s_load_file = -1;
    {
        s_state = ST_LIST;
        char m[48];
        snprintf(m, sizeof(m), "CANNOT PLAY: %.34s", err);
        message(m, now);
        sfx_play(SFX_BUMP);
    }
}

static void fail(int64_t now)
{
    if (s_hold.on) {
        s_hold.on = false;
    }
    acc_reset();
    s_state = ST_FAIL;
    s_state_at = now;
    s_flash = 1.0f;
    snd_fail();
    save_results();
}

// the event is complete: the next one; a star at the end of the song
static void advance(int64_t now)
{
    ev_t *e = ev_at(s_next);
    s_next++;
    if (!e || e->idx != s_cur.nn - 1) {
        return;
    }
    // the end of the song
    s_laps++;
    s_lap_pop = s_laps;
    s_lap_t = 1.6f;
    sfx_play(SFX_STAR);
    (void)now;
}

static void hit_tile(ev_t *e, int k, float y, float bot, int64_t now)
{
    bool first = !e->hit[0] && !e->hit[1];
    if (first) {
        acc_segment(e->idx, now);
    }
    e->hit[k] = true;
    e->ht[k] = 0;
    // PERFECT or GOOD: how near the tile is to the hit line (in ms at this speed); the second tile of a
    // chord has the word of the first
    float px_ms = s_speed * UNIT_H / 1000.0f;
    bool perfect = fabsf(bot - HIT_Y) <= PERFECT_MS * (px_ms > 0.01f ? px_ms : 0.01f);
    if (first) {
        int m0 = mult_of(s_streak);
        s_streak = perfect ? s_streak + 1 : 0;
        if (mult_of(s_streak) > m0) {
            s_mult_pop = 1;
        }
        s_judge = perfect ? 1 : 2;
        s_judge_t = 0.001f;
        s_judge_col = e->col[k];
    }
    s_glow[e->col[k]] = perfect ? 1.0f : 0.6f;
    s_glow_y[e->col[k]] = y;
    s_pulse = perfect ? 1.0f : 0.5f;
    // a faster speed and a longer streak: more points
    s_score += (uint32_t)((s_diff + 1) * mult_of(s_streak) + (perfect ? s_diff + 1 : 0));
    float dur = (float)e->len / (s_speed > 0.1f ? s_speed : 1.0f);
    piano(e->pitch[k], dur * 1.4f, k == 0 ? 42 : 30);
    if (k == 0 && e->bass) {
        bass_note(e->bass);
    }
    float x = COLX(e->col[k]) + COL_W / 2.0f;
    burst(x, y);
    if (k == 0 && e->hold) {
        float top = bot - e->len * UNIT_H;
        s_hold = (hold_t){true, s_next, y, top, 0};  // e is the next event
    }
    bool done = e->hit[0] && (e->col[1] < 0 || e->hit[1]);
    if (done) {
        advance(now);
    }
}

// a tap (finger down) at logical x, y, at the touch time t
static void tap(int x, int y, int64_t t)
{
    ev_t *e = ev_at(s_next);
    if (!e) {
        return;
    }
    float pos = s_pos;
    if (s_started) {
        float d = (float)(t - s_last);
        pos += clampf(d, -60, 120) * s_speed / 1000.0f;
    }
    float bot = tile_bottom(e, pos), top = bot - e->len * UNIT_H;
    // the window along the column: a time, so that it stays fair at all speeds
    float px_ms = s_speed * UNIT_H / 1000.0f;
    float down = fmaxf((float)TAP_DOWN, EARLY_MS * px_ms), up = fmaxf((float)TAP_UP, LATE_MS * px_ms);
    if (y < top - up || y > bot + down) {
        return;  // not the row of the next note
    }
    // the nearest tile of the row that is not hit, and the nearest tile that is hit
    int best = -1;
    float bd = 1e9f, hd = 1e9f;
    for (int k = 0; k < 2; k++) {
        if (e->col[k] < 0) {
            continue;
        }
        float l = (float)COLX(e->col[k]), r = l + COL_W;
        float d = x < l ? l - x : (x > r ? x - r : 0);
        if (!e->hit[k] && d < bd) {
            bd = d;
            best = k;
        } else if (e->hit[k] && d < hd) {
            hd = d;
        }
    }
    if (best >= 0 && bd <= LANE_TOL) {
        if (!s_started) {
            s_started = true;
            s_last = t;
            if (s_tune_on) {
                audio_tune_stop();  // the song starts: no tune over it
                s_tune_on = false;
            }
        }
        hit_tile(e, best, (float)y, bot, t);
        return;
    }
    if (hd <= LANE_TOL) {
        return;  // a second tap on a tile
    }
    if (!s_started) {
        return;  // before the start: no fail
    }
    // a fail only in the row of the tile itself, and clearly far from all its tiles
    if (y < top || y > bot || bd <= LANE_FAR || hd <= LANE_FAR) {
        return;
    }
    int c = (x - COL_X0) / COL_W;
    if (c < 0) {
        c = 0;
    }
    if (c >= NCOL) {
        c = NCOL - 1;
    }
    s_fail_col = c;
    s_fail_top = top < HUD_H ? HUD_H : top;
    s_fail_h = bot - s_fail_top;
    s_back_to = s_pos;
    fail(t);
}

// A second finger: the touch events follow only the first finger, so a finger that comes down
// while another finger is on the panel is found here (for chords and fast notes).
static int s_np_prev;
static int s_ptx_prev[2], s_pty_prev[2];
static int s_down_x, s_down_y;  // the last IN_DOWN (logical)

static void second_finger(int64_t now)
{
    int16_t px[2], py[2];
    int n = input_points(px, py, 2);
    int lx[2] = {0}, ly[2] = {0};
    for (int i = 0; i < n; i++) {
        gfx_touch_to_logical(px[i], py[i], &lx[i], &ly[i]);
    }
    if (n == 2 && s_np_prev < 2) {
        // the new finger: the point that is farther from the finger that was down before
        int rx = s_np_prev == 1 ? s_ptx_prev[0] : s_down_x, ry = s_np_prev == 1 ? s_pty_prev[0] : s_down_y;
        int d0 = abs(lx[0] - rx) + abs(ly[0] - ry), d1 = abs(lx[1] - rx) + abs(ly[1] - ry);
        int k = d1 > d0 ? 1 : 0;
        tap(lx[k], ly[k], now);
    }
    s_np_prev = n;
    for (int i = 0; i < n; i++) {
        s_ptx_prev[i] = lx[i];
        s_pty_prev[i] = ly[i];
    }
}

static void hold_end(void)
{
    if (!s_hold.on) {
        return;
    }
    ev_t *e = ev_at(s_hold.ev);
    if (e) {
        int bonus = (int)(e->len * s_hold.prog) * (s_diff + 1);
        s_score += (uint32_t)bonus;
        if (s_hold.prog >= 1.0f) {
            float x = COLX(e->col[0]) + COL_W / 2.0f;
            burst(x, s_hold.press_y);
        }
    }
    s_hold.on = false;
}

static void play_update(float dt, int64_t now)
{
    acc_update(now);
    if (s_started) {
        s_speed += (target_speed() - s_speed) * clampf(dt * 2, 0, 1);
        s_pos += s_speed * dt;
    }
    generate();
    // a long tile: it is complete when its top passes the finger
    if (s_hold.on) {
        ev_t *e = ev_at(s_hold.ev);
        if (!e) {
            s_hold.on = false;
        } else {
            float top = tile_bottom(e, s_pos) - e->len * UNIT_H;
            float span = s_hold.press_y - s_hold.top0;
            s_hold.prog = span > 1 ? clampf((top - s_hold.top0) / span, 0, 1) : 1;
            if (s_hold.prog >= 1.0f) {
                hold_end();
            }
        }
    }
    // a dark tile that leaves the bottom
    ev_t *e = ev_at(s_next);
    if (s_started && e) {
        float top = tile_bottom(e, s_pos) - e->len * UNIT_H;
        if (top > SCR_H) {
            s_fail_col = -1;
            // the board goes back so that the missed tile shows
            s_back_to = s_pos - (top - SCR_H + e->len * UNIT_H + 40) / UNIT_H;
            fail(now);
            return;
        }
    }
    // the end of the 3 laps (wait for a long tile)
    if (s_mode == M_SONG && s_next >= s_total && !s_hold.on) {
        s_state = ST_WIN;
        s_state_at = now;
        sfx_play(SFX_WIN);
        save_results();
    }
}

// ---------------------------------------------------------------- app

static void tiles_init(void)
{
    c_white = rgb(255, 255, 255);
    c_black = rgb(0, 0, 0);
    c_text = rgb(255, 255, 255);
    c_dim = rgb(200, 200, 225);
    s_data_ok = true;
    for (int s = 0; s < N_SONGS; s++) {
        int n = parse_song(SONGS[s].score, s_notes[s], MAX_NOTES);
        if (n <= 0) {
            s_data_ok = false;
            n = 0;
        }
        s_nn[s] = (uint16_t)n;
        int u = 0;
        for (int i = 0; i < n; i++) {
            s_pre[s][i] = (uint16_t)u;
            u += s_notes[s][i].len;
        }
        s_units[s] = (uint16_t)(u > 0 ? u : 1);
        for (int k = 0; k < 5; k++) {
            s_theme[s][k] = rgb(SONGS[s].col[k][0], SONGS[s].col[k][1], SONGS[s].col[k][2]);
        }
    }
    uint32_t packed = store_get("til_st", 0);
    char key[16];
    for (int s = 0; s < N_SONGS; s++) {
        s_stars[s] = (uint8_t)((packed >> (2 * s)) & 3);
        snprintf(key, sizeof(key), "til_b%d", s);
        s_best[s] = store_get(key, 0);
        snprintf(key, sizeof(key), "til_e%d", s);
        s_best_end[s] = store_get(key, 0);
    }
    uint32_t diff = store_get("til_diff", 0);
    s_diff = diff < N_DIFF ? (int)diff : 0;
    uint32_t last = store_get("til_last", 0);
    s_feat = last < N_SONGS && unlocked((int)last) ? (int)last : 0;
    s_state = ST_LIST;
}

// The settings panel (sysui.h): DIFFICULTY (the speed, the key til_diff: the same as the SPEED keys of the list) and
// THE TITLE (the list). In a song DIFFICULTY has the name NEXT SONG: the song plays on at its speed, and the new speed
// starts with the next song. THE TITLE is a hold of 1 s in a song (PI_ACT2: the song is lost) and one tap on the result
// card (PI_ACT).
enum {
    TI_DIFF,
    TI_DIFF_NEXT,
    TI_TITLE_RUN,
    TI_TITLE
};
static const char *const TV_DIFF[] = {"NORMAL", "רגיל", "FAST", "מהיר", "FASTER", "מהיר יותר", "TURBO", "טורבו"};
static const pitem_t TI_ITEMS[] = {
        {PI_PICK, TI_DIFF, N_DIFF, 0, {"DIFFICULTY", "קושי"}, TV_DIFF, "til_diff"},
        {PI_PICK, TI_DIFF_NEXT, N_DIFF, 0, {"NEXT SONG", "בשיר הבא"}, TV_DIFF, "til_diff"},
        {PI_ACT2, TI_TITLE_RUN, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
        {PI_ACT, TI_TITLE, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
};
static void to_list(void);
static bool ti_item_shown(int id)
{
    switch (id) {
    case TI_DIFF:
        return s_state == ST_LIST;
    case TI_DIFF_NEXT:
        return s_state != ST_LIST;
    case TI_TITLE_RUN:
        return s_state == ST_PLAY;
    default:
        return s_state == ST_FAIL || s_state == ST_WIN;
    }
}
static void ti_item_set(int id, int v)
{
    if (id == TI_DIFF || id == TI_DIFF_NEXT) {
        if (s_state == ST_LIST && v >= 0 && v < N_DIFF) {
            s_diff = v;
        }
        return;
    }
    s_hold.on = false;
    s_dragging = false;
    to_list();
}
static const pitems_t TI_PANEL = {
        TI_ITEMS, sizeof TI_ITEMS / sizeof TI_ITEMS[0], ti_item_shown, NULL, ti_item_set, NULL, NULL};

static void tiles_enter(int64_t now)
{
    s_last = now;
    s_state = ST_LIST;
    midi_scan();
    ks_init(&s_ks, SCR_H, 0);  // (tiles_update sets the length of the list)
    s_list_y = 0;
    s_dragging = false;
    s_hold.on = false;
    for (int i = 0; i < N_PART; i++) {
        s_part[i].life = 0;
    }
    sysui_panel_items(&TI_PANEL);
}

static void tiles_leave(void)
{
    s_hold.on = false;
    midi_unload();
    // the notes that ring on: a short fade (they played on in the menu before)
    audio_release_group(TL_GROUP, 60);
    audio_tune_stop();
}

static void to_list(void)
{
    diff_load();
    s_state = ST_LIST;
    ks_init(&s_ks, SCR_H, 0);
    s_list_y = 0;
    midi_unload();
    midi_scan();
    sfx_play(SFX_BACK);
}

// ---------------------------------------------------------------- list screen

#if BOARD_BAR_SCREEN
#define FEAT_Y    120
#define FEAT_H    300
#define PLAY_Y    320  // the centre of the PLAY button (content y)
#define ENDLESS_Y 388
#define ROWS_Y    440
#define ROW_H     58
#elif BOARD_ROUND
// The round layout (content y): the name, the speed keys, the card (0.30 D .. 0.80 D: the first view), then the rows
#define FEAT_Y    (RD * 30 / 100)
#define FEAT_H    (RD * 50 / 100)
#define PLAY_Y    (FEAT_Y + RD * 32 / 100)
#define ENDLESS_Y (FEAT_Y + RD * 40 / 100)
#define ROWS_Y    (FEAT_Y + FEAT_H + RD * 3 / 100)
#define ROW_H     (RD * 12 / 100)
#define LIST_TAIL (RD * 35 / 100)  // (the last row can come up to the middle of the circle)
#elif BOARD_UI_TABLET
// The Tab5: as the CoreS3, with taller rows
#define FEAT_Y    116
#define FEAT_H    260
#define PLAY_Y    (FEAT_Y + 180)
#define ENDLESS_Y (FEAT_Y + 226)
#define ROWS_Y    (FEAT_Y + FEAT_H + 10)
#define ROW_H     52
#else
// The CoreS3: the card is wider and shorter; PLAY, ENDLESS and < > are on the first screen.
#define FEAT_Y    86
#define FEAT_H    246
#define PLAY_Y    (FEAT_Y + 172)
#define ENDLESS_Y (FEAT_Y + 216)
#define ROWS_Y    (FEAT_Y + FEAT_H + 10)
#define ROW_H     46
#endif

#define MY_Y (ROWS_Y + N_SONGS * ROW_H)  // MY SONGS: the title row
#if BOARD_ROUND
#define MY_H (RD * 9 / 100)
#else
#define MY_H 36
#endif
#ifndef LIST_TAIL
#define LIST_TAIL 10
#endif
#define RAND_Y  (MY_Y + MY_H)     // the RANDOM row
#define FILES_Y (RAND_Y + ROW_H)  // the MIDI files
#if BOARD_BAR_SCREEN
#define CH_Y 96  // card: the melody channel (from the card top)
#elif BOARD_ROUND
#define CH_Y (RD * 10 / 100)
#else
#define CH_Y 62
#endif

static float list_max(void)
{
    int rows = s_nmidi > 0 ? s_nmidi : 1;
    float m = FILES_Y + rows * ROW_H + LIST_TAIL - SCR_H;
    return m < 0 ? 0 : m;
}

// the next open song for the card: the built-in songs, then the MIDI files
static int next_open(int from, int dir)
{
    int n = N_SONGS + s_nmidi;
    for (int i = 1; i <= n; i++) {
        int s = (from + dir * i + n * 2) % n;
        if (s >= N_SONGS || unlocked(s)) {
            return s;
        }
    }
    return from;
}

static void play_feat(int mode, int64_t now)
{
    if (s_feat < N_SONGS) {
        start_song(s_feat, mode, now);
    } else {
        feat_info();
        start_midi(s_feat - N_SONGS, mode, s_feat_ch, now);
    }
}

#if BOARD_ROUND
// the round list: the same parts as the CoreS3 list, in the places of the round layout (content y = y + s_list_y)
static void list_tap_round(int x, int y, int64_t now)
{
    int D = SCR_W, cy = y + (int)s_list_y;
    if (cy >= DIFF_Y && cy < DIFF_Y + DIFF_H) {
        int i = (x - DIFF_X0 + (DIFF_STEP - DIFF_W) / 2) / DIFF_STEP;
        if (i < 0) {
            i = 0;
        }
        if (i >= N_DIFF) {
            i = N_DIFF - 1;
        }
        if (i != s_diff) {
            s_diff = i;
            store_set("til_diff", (uint32_t)i);
            piano(60 + 4 * i, 0.3f, 36);
        }
        return;
    }
    if (cy >= FEAT_Y && cy < FEAT_Y + FEAT_H) {
        int ch_y = FEAT_Y + CH_Y;
        if (s_feat >= N_SONGS && cy >= ch_y && cy < ch_y + D * 21 / 100) {
            feat_info();
            if (cy >= ch_y + D * 2 / 100 && cy < ch_y + D * 12 / 100 && x < D * 27 / 100) {
                s_feat_ch = next_channel(s_feat_ch, -1);
            } else if (cy >= ch_y + D * 2 / 100 && cy < ch_y + D * 12 / 100 && x >= D * 73 / 100) {
                s_feat_ch = next_channel(s_feat_ch, 1);
            } else if (cy >= ch_y + D * 15 / 100 && s_fi.suggest >= 0) {
                s_feat_ch = s_fi.suggest;
            } else {
                return;
            }
            sfx_play(SFX_TICK);
            return;
        }
        if (cy >= PLAY_Y - D * 7 / 100 && cy < PLAY_Y + D * 7 / 100 && x >= D * 27 / 100 && x < D * 73 / 100) {
            play_feat(M_SONG, now);
        } else if (cy >= ENDLESS_Y && cy < ENDLESS_Y + D * 8 / 100 && x >= D * 20 / 100 && x < D * 80 / 100) {
            play_feat(M_ENDLESS, now);
        } else if (cy >= PLAY_Y - D * 7 / 100 && cy < PLAY_Y + D * 7 / 100 && x < D * 27 / 100) {
            s_feat = next_open(s_feat, -1);
            sfx_play(SFX_TICK);
        } else if (cy >= PLAY_Y - D * 7 / 100 && cy < PLAY_Y + D * 7 / 100 && x >= D * 73 / 100) {
            s_feat = next_open(s_feat, 1);
            sfx_play(SFX_TICK);
        }
        return;
    }
    if (cy >= ROWS_Y && cy < MY_Y) {
        int i = (cy - ROWS_Y) / ROW_H;
        if (i >= 0 && i < N_SONGS) {
            if (unlocked(i)) {
                start_song(i, M_SONG, now);
            } else {
                s_shake_lock = 0.4f;
                sfx_play(SFX_BUMP);
            }
        }
    } else if (cy >= RAND_Y && cy < FILES_Y && s_nmidi > 0) {
        start_random(now);
    } else if (cy >= FILES_Y) {
        int i = (cy - FILES_Y) / ROW_H;
        if (i >= 0 && i < s_nmidi) {
            start_midi(i, M_SONG, saved_channel(i), now);
        }
    }
}
#endif

#if !BOARD_BAR_SCREEN
static void list_tap(int x, int y, int64_t now)
{
#if BOARD_ROUND
    list_tap_round(x, y, now);
    return;
#endif
    int cy = y + (int)s_list_y;
    if (cy >= DIFF_Y && cy < DIFF_Y + DIFF_H) {
        // the speed keys
        int i = (x - DIFF_X0 + (DIFF_STEP - DIFF_W) / 2) / DIFF_STEP;
        if (i < 0) {
            i = 0;
        }
        if (i >= N_DIFF) {
            i = N_DIFF - 1;
        }
        if (i != s_diff) {
            s_diff = i;
            store_set("til_diff", (uint32_t)i);
            piano(60 + 4 * i, 0.3f, 36);
        }
        return;
    }
    if (cy >= FEAT_Y && cy < FEAT_Y + FEAT_H) {
        int ch_y = FEAT_Y + CH_Y;
        if (s_feat >= N_SONGS && cy >= ch_y && cy < ch_y + 80) {
            // the melody channel of a MIDI song: < > or the tip
            feat_info();
            if (cy >= ch_y + 8 && cy < ch_y + 48 && x < 64) {
                s_feat_ch = next_channel(s_feat_ch, -1);
            } else if (cy >= ch_y + 8 && cy < ch_y + 48 && x >= SCR_W - 64) {
                s_feat_ch = next_channel(s_feat_ch, 1);
            } else if (cy >= ch_y + 60 && s_fi.suggest >= 0) {
                s_feat_ch = s_fi.suggest;
            } else {
                return;
            }
            sfx_play(SFX_TICK);
            return;
        }
        if (cy >= PLAY_Y - 34 && cy < PLAY_Y + 40 && x >= 64 && x < SCR_W - 64) {
            play_feat(M_SONG, now);
        } else if (cy >= ENDLESS_Y - 6 && cy < ENDLESS_Y + 30 && x >= 40 && x < SCR_W - 40) {
            play_feat(M_ENDLESS, now);
        } else if (cy >= PLAY_Y - 30 && cy < PLAY_Y + 30 && x < 64) {
            s_feat = next_open(s_feat, -1);
            sfx_play(SFX_TICK);
        } else if (cy >= PLAY_Y - 30 && cy < PLAY_Y + 30 && x >= SCR_W - 64) {
            s_feat = next_open(s_feat, 1);
            sfx_play(SFX_TICK);
        }
        return;
    }
    if (cy >= ROWS_Y && cy < MY_Y) {
        int i = (cy - ROWS_Y) / ROW_H;
        if (i >= 0 && i < N_SONGS) {
            if (unlocked(i)) {
                start_song(i, M_SONG, now);
            } else {
                s_shake_lock = 0.4f;
                sfx_play(SFX_BUMP);
            }
        }
    } else if (cy >= RAND_Y && cy < FILES_Y && s_nmidi > 0) {
        start_random(now);
    } else if (cy >= FILES_Y) {
        int i = (cy - FILES_Y) / ROW_H;
        if (i >= 0 && i < s_nmidi) {
            start_midi(i, M_SONG, saved_channel(i), now);
        }
    }
}
#else
static void list_tap(int x, int y, int64_t now)
{
    int cy = y + (int)s_list_y;
    if (cy >= DIFF_Y && cy < DIFF_Y + DIFF_H) {
        // the speed keys
        int i = (x - DIFF_X0 + (DIFF_STEP - DIFF_W) / 2) / DIFF_STEP;
        if (i < 0) {
            i = 0;
        }
        if (i >= N_DIFF) {
            i = N_DIFF - 1;
        }
        if (i != s_diff) {
            s_diff = i;
            store_set("til_diff", (uint32_t)i);
            piano(60 + 4 * i, 0.3f, 36);
        }
        return;
    }
    if (cy >= FEAT_Y && cy < FEAT_Y + FEAT_H) {
        int ch_y = FEAT_Y + CH_Y;
        if (s_feat >= N_SONGS && cy >= ch_y && cy < ch_y + 64) {
            // the melody channel of a MIDI song: < > or the tip
            feat_info();
            if (cy < ch_y + 36 && x < 56) {
                s_feat_ch = next_channel(s_feat_ch, -1);
            } else if (cy < ch_y + 36 && x >= SCR_W - 56) {
                s_feat_ch = next_channel(s_feat_ch, 1);
            } else if (cy >= ch_y + 44 && s_fi.suggest >= 0) {
                s_feat_ch = s_fi.suggest;
            } else {
                return;
            }
            sfx_play(SFX_TICK);
            return;
        }
        if (cy >= PLAY_Y - 60 && cy < PLAY_Y + 50 && x >= 42 && x < 130) {
            play_feat(M_SONG, now);
        } else if (cy >= ENDLESS_Y - 6 && cy < ENDLESS_Y + 30 && x >= 30 && x < 142) {
            play_feat(M_ENDLESS, now);
        } else if (cy >= PLAY_Y - 40 && cy < PLAY_Y + 40 && x < 42) {
            s_feat = next_open(s_feat, -1);
            sfx_play(SFX_TICK);
        } else if (cy >= PLAY_Y - 40 && cy < PLAY_Y + 40 && x >= 130) {
            s_feat = next_open(s_feat, 1);
            sfx_play(SFX_TICK);
        }
        return;
    }
    if (cy >= ROWS_Y && cy < MY_Y) {
        int i = (cy - ROWS_Y) / ROW_H;
        if (i >= 0 && i < N_SONGS) {
            if (unlocked(i)) {
                start_song(i, M_SONG, now);
            } else {
                s_shake_lock = 0.4f;
                sfx_play(SFX_BUMP);
            }
        }
    } else if (cy >= RAND_Y && cy < FILES_Y && s_nmidi > 0) {
        start_random(now);
    } else if (cy >= FILES_Y) {
        int i = (cy - FILES_Y) / ROW_H;
        if (i >= 0 && i < s_nmidi) {
            start_midi(i, M_SONG, saved_channel(i), now);
        }
    }
}
#endif

// ---------------------------------------------------------------- input

// the buttons of the result panel (y of the first, the second, the third)
// (the thumb: the zone of each is RES_H high, the drawn button BTN_H)
#if BOARD_BAR_SCREEN
#define RES_B1 452
#define RES_B2 500
#define RES_B3 548
#define RES_H  44
#define BTN_H  40
#elif BOARD_ROUND
// (the round layout: three rows under the middle of the round card; 0.10 D = 47 px = 4.4 mm on the 1.75C)
#define RES_B1 (RD * 57 / 100)
#define RES_B2 (RD * 675 / 1000)
#define RES_B3 (RD * 78 / 100)
#define RES_H  (RD * 10 / 100)
#define BTN_H  (RD * 95 / 1000)
#define RES_OY 0
#define LOAD_Y (RD * 42 / 100)
#define NAME_X 0
#elif BOARD_UI_TABLET
// (the Tab5: the result panel of the CoreS3, RES_OY px lower: in the middle of the height)
#define RES_OY 160
#define RES_B1 (174 + RES_OY)
#define RES_B2 (222 + RES_OY)
#define RES_B3 (270 + RES_OY)
#define RES_H  48
#define BTN_H  44
#define LOAD_Y (SCR_H / 2 - 30)
#define NAME_X ((SCR_W - 5 * 24) / 2)
#else
#define RES_B1 174
#define RES_B2 222
#define RES_B3 270
#define RES_H  48
#define BTN_H  44
#endif
#ifndef RES_OY
#define RES_OY 0
#define LOAD_Y 130
#define NAME_X 60
#endif

static void tiles_input(const input_event_t *ev)
{
    int x = ev->x, y = ev->y;
    switch (s_state) {
    case ST_LIST:
        if (ev->kind == IN_DOWN) {
            s_dragging = false;
            ks_down(&s_ks, (float)y, ev->t_ms);  // (a touch that stops a glide gives no tap)
        } else if (ev->kind == IN_MOVE) {
            if (ks_move(&s_ks, (float)y, ev->t_ms)) {
                s_dragging = true;
                input_tap_cancel();
            }
            if (s_dragging) {
                s_list_y = ks_pos(&s_ks);
            }
        } else if (ev->kind == IN_UP) {
            ks_up(&s_ks, ev->t_ms);
            s_dragging = false;
        } else if (ev->kind == IN_TAP) {
            if (ks_tap_ok(&s_ks)) {
                list_tap(x, y, ev->t_ms);
            }
        }
        break;
    case ST_PLAY:
        if (ev->kind == IN_DOWN) {
            s_down_x = x;
            s_down_y = y;
            tap(x, y, ev->t_ms);
        } else if (ev->kind == IN_UP) {
            hold_end();
        }
        break;
    case ST_LOAD:
        break;
    case ST_FAIL:
    case ST_WIN:
        if (ev->kind == IN_TAP && ev->t_ms - s_state_at > 900) {
            // the buttons of the result panel
            bool next = s_state == ST_WIN && s_song + 1 < N_SONGS && unlocked(s_song + 1);
            if (y >= RES_B1 && y < RES_B1 + RES_H) {
                // again: the MIDI song is still in memory
                if (s_song == SONG_MIDI) {
                    begin(s_mode, ev->t_ms);
                } else {
                    start_song(s_song, s_mode, ev->t_ms);
                }
            } else if (y >= RES_B2 && y < RES_B2 + RES_H) {
                if (next) {
                    start_song(s_song + 1, M_SONG, ev->t_ms);
                } else {
                    to_list();
                }
            } else if (y >= RES_B3 && y < RES_B3 + RES_H && next) {
                to_list();
            }
        }
        break;
    }
}

static void tiles_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }
    if (s_state == ST_PLAY) {
        second_finger(now);
        if (s_state == ST_PLAY) {
            play_update(dt, now);
        }
    } else {
        s_np_prev = 0;
    }
    if (s_state == ST_LIST) {
        ks_set_max(&s_ks, list_max());
        ks_update(&s_ks, now);
        s_list_y = ks_pos(&s_ks);
    }
    if (s_state == ST_LOAD && s_load_drawn) {
        load_now(now);
    }
    if (s_state == ST_WIN) {
        acc_update(now);  // the end of the song sounds out
    }
    s_last = now;
    if (s_state == ST_FAIL) {
        // the board goes back to show the missed tile
        s_pos += (s_back_to - s_pos) * clampf(dt * 6, 0, 1);
    }
    for (uint32_t a = s_ev_base; a < s_ev_base + s_ev_n; a++) {
        ev_t *e = ev_at(a);
        for (int k = 0; k < 2; k++) {
            if (e->hit[k]) {
                e->ht[k] += dt;
            }
        }
    }
    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        if (p->kind == P_SPARK) {
            p->vy += 260 * dt;
        }
        if (p->kind == P_RING) {
            p->r += 90 * dt;
        }
        if (p->kind == P_WAVE) {
            p->r += 260 * dt;
        }
    }
    s_flash -= dt * 2;
    if (s_flash < 0) {
        s_flash = 0;
    }
    for (int c = 0; c < NCOL; c++) {
        s_glow[c] = fmaxf(0, s_glow[c] - dt * 3.2f);
    }
    s_pulse = fmaxf(0, s_pulse - dt * 4);
    s_mult_pop = fmaxf(0, s_mult_pop - dt * 2.5f);
    if (s_judge_t > 0) {
        s_judge_t += dt;
        if (s_judge_t > 0.55f) {
            s_judge_t = 0;
        }
    }
    if (s_lap_t > 0) {
        s_lap_t -= dt;
    }
    if (s_shake_lock > 0) {
        s_shake_lock -= dt;
    }
    s_light += dt * 90;
    if (s_light > SCR_H + 60) {
        s_light = -60;
    }
}

// ---------------------------------------------------------------- drawing

static void draw_star(int cx, int cy, int r, uint16_t c)
{
    // a five-point star: test each pixel row for the points inside
    float ri = r * 0.45f;
    float px[10], py[10];
    for (int i = 0; i < 10; i++) {
        float a = -1.5707963f + i * 0.6283185f;
        float rr = (i & 1) ? ri : (float)r;
        px[i] = cx + fcos(a) * rr;
        py[i] = cy + fsin(a) * rr;
    }
    for (int y = cy - r; y <= cy + r; y++) {
        float yc = y + 0.5f;
        float xs[10];
        int n = 0;
        for (int i = 0; i < 10; i++) {
            int j = (i + 1) % 10;
            if ((py[i] <= yc && py[j] > yc) || (py[j] <= yc && py[i] > yc)) {
                xs[n++] = px[i] + (yc - py[i]) / (py[j] - py[i]) * (px[j] - px[i]);
            }
        }
        // sort the crossings (at most 4) and fill between pairs
        for (int a = 0; a < n; a++) {
            for (int b = a + 1; b < n; b++) {
                if (xs[b] < xs[a]) {
                    float t = xs[a];
                    xs[a] = xs[b];
                    xs[b] = t;
                }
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

static void draw_note_sym(int x, int y, uint16_t c)
{
    gfx_fill_ellipse(x, y, 4, 3, c);
    gfx_fill_rect(x + 3, y - 12, 2, 12, c);
    gfx_fill_rect(x + 5, y - 12, 4, 2, c);
    gfx_fill_rect(x + 7, y - 10, 2, 3, c);
}

// light added to the picture: a soft glow (strength 0 .. 255) in a box, brightest at (cx, cy)
static void glow_box(int x0, int y0, int w, int h, int cx, int cy, int rx, int ry, const uint8_t *col, int strength)
{
    for (int y = y0 < 0 ? 0 : y0; y < y0 + h && y < SCR_H; y++) {
        float dy = (float)(y - cy) / (float)ry;
        if (dy * dy >= 1) {
            continue;
        }
        uint16_t *row = g_fb + y * SCR_W;
        for (int x = x0 < 0 ? 0 : x0; x < x0 + w && x < SCR_W; x++) {
            float dx = (float)(x - cx) / (float)rx, d = dx * dx + dy * dy;
            if (d >= 1) {
                continue;
            }
            int a = (int)((float)strength * (1 - d) * (1 - d));
            if (a < 6) {
                continue;
            }
            uint16_t n = (uint16_t)((row[x] >> 8) | (row[x] << 8));
            int rr = ((n >> 11) << 3) + col[0] * a / 255, gg = (((n >> 5) & 63) << 2) + col[1] * a / 255,
                bb = ((n & 31) << 3) + col[2] * a / 255;
            row[x] =
                    rgb((uint8_t)(rr > 255 ? 255 : rr), (uint8_t)(gg > 255 ? 255 : gg), (uint8_t)(bb > 255 ? 255 : bb));
        }
    }
}

static void draw_background(float scroll)
{
    const uint8_t *a = s_cur.col[0], *b = s_cur.col[1], *lt = s_cur.col[3], *acc = s_cur.col[4];
    // the pulse of each hit and the multiplier light the colours a little
    int lift = (int)(s_pulse * 18) + (mult_of(s_streak) - 1) * 6;
    for (int y = 0; y < SCR_H; y += 16) {
        uint8_t c0[3], c1[3];
        for (int i = 0; i < 3; i++) {
            c0[i] = (uint8_t)(a[i] + (lt[i] - a[i]) * lift / 100);
            c1[i] = (uint8_t)(b[i] + (acc[i] - b[i]) * lift / 100);
        }
        gfx_fill_rect(0, y, SCR_W, 16, mix(c0, c1, y, SCR_H));
    }
    // the streak: a big faint number behind the tiles, and the multiplier under it
    if (s_streak >= 5 && s_state == ST_PLAY) {
        char nb[12];
        snprintf(nb, sizeof(nb), "%d", s_streak);
        int sc = BOARD_BAR_SCREEN ? 8 : 7;
        uint16_t fc = mix(a, lt, 30 + (int)(s_pulse * 20), 100);
#if BOARD_ROUND
        // (the round layout: the smooth number font)
        mf_text_oc(&MF_N34, SCR_W / 2, SCR_H * 36 / 100, nb, fc, fc, 1, 0);
        int m = mult_of(s_streak);
        if (m > 1) {
            snprintf(nb, sizeof(nb), "X%d", m);
            mf_text_oc(s_mult_pop > 0.3f ? &MF_N34 : &MF_N28, SCR_W / 2, SCR_H * 44 / 100, nb,
                       mix(a, acc, 45 + (int)(s_mult_pop * 40), 100), mix(a, acc, 45 + (int)(s_mult_pop * 40), 100), 1,
                       0);
        }
        (void)sc;
#else
        gfx_text_center(SCR_H * 3 / 10, nb, sc, fc);
        int m = mult_of(s_streak);
        if (m > 1) {
            snprintf(nb, sizeof(nb), "X%d", m);
            int ms = (int)(3 + s_mult_pop * 3);
            gfx_text_center(SCR_H * 3 / 10 + sc * 8 + 6, nb, ms, mix(a, acc, 45 + (int)(s_mult_pop * 40), 100));
        }
#endif
    }
    // the column lines and faint marks on each beat
    uint16_t line = shade(s_cur.col[3], 45);
    for (int c = 1; c < NCOL; c++) {
        gfx_fill_rect(COLX(c), 0, 1, SCR_H, line);
    }
#if BOARD_ROUND
    // (the round layout: the outer lines of the columns, and the sides of the circle a little darker)
    gfx_fill_rect(COLX(0), 0, 1, SCR_H, line);
    gfx_fill_rect(COLX(NCOL), 0, 1, SCR_H, line);
    gfx_darken_rect(0, 0, COLX(0), SCR_H, 1);
    gfx_darken_rect(COLX(NCOL) + 1, 0, SCR_W - COLX(NCOL) - 1, SCR_H, 1);
#endif
    float off = fmodf(scroll * UNIT_H, UNIT_H * 2.0f);
    for (float y = HIT_Y + off - 20 * UNIT_H; y < SCR_H; y += UNIT_H * 2) {
        if (y > HUD_H) {
            gfx_fill_rect(0, (int)y, SCR_W, 1, line);
        }
    }
    // the moving light line
    int ly = (int)s_light;
    gfx_fill_rect(0, ly, SCR_W, 2, shade(s_cur.col[3], 70));
    gfx_fill_rect(0, ly + 2, SCR_W, 2, shade(s_cur.col[3], 40));
    // the hit line: the bottom of a tile here = PERFECT
    gfx_fill_rect(0, HIT_Y - 1, SCR_W, 3, shade(acc, 55 + (int)(s_pulse * 45)));
    for (int c = 0; c < NCOL; c++) {
        gfx_fill_rect(COLX(c) + COL_W / 2 - 3, HIT_Y - 3, 7, 7, shade(lt, 70));
    }
}

// the effects over the tiles: the column lights, the word of the tap
static void draw_hit_fx(void)
{
    const uint8_t *acc = s_cur.col[4];
    for (int c = 0; c < NCOL; c++) {
        if (s_glow[c] <= 0.02f) {
            continue;
        }
        int cy = (int)s_glow_y[c], ry = (int)(UNIT_H * 2.4f);
        glow_box(COLX(c), cy - ry, COL_W, 2 * ry, COLX(c) + COL_W / 2, cy, COL_W * 3 / 4, ry, acc,
                 (int)(s_glow[c] * 150));
    }
    if (s_judge_t > 0) {
        const char *w = s_judge == 1 ? "PERFECT" : "GOOD";
        const mfont_t *f = &MF_N20;
        int tw = mf_width(f, w, 1);
        int cx = COLX(s_judge_col) + COL_W / 2;
        if (cx - tw / 2 < 4) {
            cx = 4 + tw / 2;
        }
        if (cx + tw / 2 > SCR_W - 4) {
            cx = SCR_W - 4 - tw / 2;
        }
        int y = HIT_Y - UNIT_H - (int)(s_judge_t * 50);
        uint16_t c = s_judge == 1 ? shade(acc, 100) : rgb(220, 230, 255);
        mf_text_oc(f, cx, y, w, c, rgb(0, 0, 0), 2, 1);
    }
}

static void draw_tile(const ev_t *e, int k, float bot, int64_t now)
{
    const uint8_t *tc = s_cur.col[2], *lt = s_cur.col[3], *acc = s_cur.col[4];
    int x = COLX(e->col[k]) + 1, w = COL_W - 1;
    int h = e->len * UNIT_H;
    int y0 = (int)(bot)-h;
    if (e->hit[k]) {
        // a tile that you tapped: pale, and it closes to the middle
        float t = e->ht[k];
        bool held = s_hold.on && ev_at(s_hold.ev) == e && k == 0;
        if (held || t < 0.3f) {
            int sh = held ? 0 : (int)(t / 0.3f * (w / 2));
            gfx_fill_rect(x + sh, y0, w - 2 * sh, h, shade(lt, held ? 55 : 70 - (int)(t * 120)));
        }
        if (held) {
            // the part that went past the finger: bright
            int fy = (int)s_hold.press_y;
            if (fy < y0) {
                fy = y0;
            }
            if ((int)bot > fy) {
                gfx_fill_rect(x + 3, fy, w - 6, (int)bot - fy, shade(acc, 100));
            }
            gfx_fill_rect(x + w / 2 - 1, y0, 3, fy - y0, shade(lt, 100));
            gfx_fill_circle(x + w / 2, (int)s_hold.press_y, 9, rgb(255, 255, 255));
            gfx_ring(x + w / 2, (int)s_hold.press_y, 14 + (int)(fabsf(fsin(now / 90.0f)) * 3), 11, shade(acc, 100));
        }
        return;
    }
    // a dark tile: a soft gradient from top (dark) to bottom (lighter), and a light edge
    int bands = h >= 112 ? 8 : 4;
    for (int b = 0; b < bands; b++) {
        int yy = y0 + h * b / bands, hh = y0 + h * (b + 1) / bands - yy;
        gfx_fill_rect(x, yy, w, hh, shade(tc, 100 + b * 60 / bands));
    }
    uint16_t edge = shade(lt, 85);
    gfx_fill_rect(x, y0, w, 2, edge);
    gfx_fill_rect(x, y0 + h - 2, w, 2, shade(lt, 60));
    gfx_fill_rect(x, y0, 1, h, shade(lt, 50));
    gfx_fill_rect(x + w - 1, y0, 1, h, shade(lt, 50));
    if (e->hold) {
        // a long tile: a line in the middle and a dot to press
        gfx_fill_rect(x + w / 2 - 1, y0 + 8, 3, h - 16, shade(lt, 75));
        gfx_fill_circle(x + w / 2, y0 + h - 22, 7, shade(acc, 100));
        gfx_ring(x + w / 2, y0 + h - 22, 11, 9, shade(lt, 70));
    } else if (!s_started && e == ev_at(0)) {
        int pulse = (int)(fabsf(fsin(now / 200.0f)) * 3);
        gfx_frame_rect(x - pulse, y0 - pulse, w + 2 * pulse, h + 2 * pulse, 2, shade(acc, 100));
        lbl_in(x, w, y0 + h / 2 - 6, w >= 58 ? "START" : "TAP", c_white);  // (START does not fit in 43 px)
    } else {
        draw_note_sym(x + w / 2 - 3, y0 + h / 2 + 5, shade(lt, 90));
    }
}

static void draw_tiles(int64_t now)
{
    for (uint32_t a = s_ev_base; a < s_ev_base + s_ev_n; a++) {
        const ev_t *e = ev_at(a);
        float bot = tile_bottom(e, s_pos);
        if (bot < HUD_H - 4 || bot - e->len * UNIT_H > SCR_H) {
            continue;
        }
        for (int k = 0; k < 2; k++) {
            if (e->col[k] < 0) {
                continue;
            }
            draw_tile(e, k, bot, now);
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
        switch (p->kind) {
        case P_RING:
            gfx_ring((int)p->x, (int)p->y, (int)p->r + 2, (int)p->r, p->c);
            break;
        case P_WAVE:
            if (p->life > 0.08f) {
                gfx_ring((int)p->x, (int)p->y, (int)p->r + 1, (int)p->r, p->c);
            }
            break;
        case P_NOTE:
            draw_note_sym((int)p->x, (int)p->y, p->c);
            break;
        default:
            gfx_fill_rect((int)p->x, (int)p->y, 2, 2, p->c);
            break;
        }
    }
}

#if BOARD_ROUND
// the round HUD: the score on the top arc (the progress of the song under it), the stars of the song (or the speed of
// ENDLESS) at the left of the columns, the speed key at the right
static void draw_hud_round(void)
{
    const uint8_t (*col)[3] = s_cur.col;
    int D = SCR_W;
    gfx_fill_rect(0, 0, SCR_W, HUD_H, shade(col[2], 80));
    gfx_fill_rect(0, HUD_H - 1, SCR_W, 1, shade(col[3], 60));
    char buf[24];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
    mf_text_oc(&MF_N28, D / 2, HUD_H - D * 4 / 100, buf, c_white, c_black, 1, 0);
    const ev_t *e = ev_at(s_next);
    float k = e ? (float)e->idx / s_cur.nn : 1.0f;
    int bx = D * 17 / 100, bw = D - 2 * bx;
    gfx_fill_rect(bx, HUD_H - 4, (int)(bw * k), 3, shade(col[4], 100));
    int lx = COLX(0) / 2 + D / 50, rx = (COLX(NCOL) + SCR_W) / 2 - D / 50;
    if (s_mode == M_SONG) {
        for (int i = 0; i < LAPS; i++) {
            draw_star(lx, D * 42 / 100 + i * D * 8 / 100, D / 40, i < s_laps ? shade(col[4], 100) : shade(col[3], 35));
        }
    } else {
        snprintf(buf, sizeof(buf), "X%.1f", (double)(s_speed / s_cur.speed));
        ui_text_c(&KF_LABEL, lx, D / 2 + 6, buf, shade(col[4], 100));
    }
    if (s_diff > 0) {
        ui_text_c(&KF_LABEL, rx, D / 2 + 6, DIFF_X[s_diff], shade(col[4], 100));
    }
}
#endif

static void draw_hud(void)
{
    const uint8_t (*col)[3] = s_cur.col;
#if BOARD_ROUND
    (void)col;
    draw_hud_round();
    return;
#endif
    gfx_fill_rect(0, 0, SCR_W, HUD_H, shade(col[2], 80));
    gfx_fill_rect(0, HUD_H - 1, SCR_W, 1, shade(col[3], 60));
    char buf[24];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
    // the score: a Bungee face (big numbers look rough in the dot font); the HUD of the CoreS3 is lower
    const mfont_t *sf = HUD_H >= 40 ? &MF_N28 : &MF_N20;
    mf_text_oc(sf, SCR_W / 2, 3 + sf->asc, buf, c_white, c_black, 1, 0);
    // the name only in the space at the left of the score (a name can be long, and the score
    // is big at the fast speeds); a clear gap before the score
    char nm[24];
    int room = (SCR_W - mf_width(sf, buf, 0)) / 2 - 12;
    snprintf(nm, sizeof(nm), "%s", s_cur.name);
    for (int n = (int)strlen(nm); n > 0 && mf_width(&MF_LABEL, nm, 1) > room; n--) {
        nm[n - 1] = 0;
    }
    lbl(4, 3, nm, shade(col[3], 100));
#if BOARD_BAR_SCREEN || BOARD_UI_TABLET
    if (s_diff > 0) {
        lbl(4, 21, DIFF_NAME[s_diff], shade(col[4], 100));
    }
#else
    if (s_diff > 0) {
        gfx_text(4, 18, DIFF_NAME[s_diff], 1, shade(col[4], 100));  // (the HUD of 30 px has no room for more)
    }
#endif
    if (s_mode == M_SONG) {
        for (int i = 0; i < LAPS; i++) {
            draw_star(SCR_W - 40 + i * 13, 10, 5, i < s_laps ? shade(col[4], 100) : shade(col[3], 35));
        }
    } else {
        snprintf(buf, sizeof(buf), "X%.1f", (double)(s_speed / s_cur.speed));
        lbl(SCR_W - 4 - mf_width(&MF_LABEL, buf, 1), 3, buf, shade(col[4], 100));
    }
    // progress in this time through the song
    const ev_t *e = ev_at(s_next);
    float k = e ? (float)e->idx / s_cur.nn : 1.0f;
    gfx_fill_rect(0, HUD_H - 4, (int)(SCR_W * k), 3, shade(col[4], 100));
}

static void button(int y, const char *label, uint16_t bg, uint16_t fg)
{
    gfx_fill_rect(16, y, SCR_W - 32, BTN_H, bg);
    gfx_frame_rect(16, y, SCR_W - 32, BTN_H, 1, rgb(255, 255, 255));
    gfx_text_center_in(16, SCR_W - 32, y + BTN_H / 2 - 7, label, 2, fg);
}

#if BOARD_ROUND
// a round button with a text in the smooth font
static void rbtn(int y, const char *label, uint16_t bg)
{
    int D = SCR_W, x = D / 4, w = D / 2;
    ui_rbox(x, y, w, BTN_H, BTN_H / 2, bg, rgb(255, 255, 255), 2);
    ui_text_c(&KF_BIG, D / 2, y + BTN_H / 2 + 10, label, c_white);
}
// the round result card: a disc with the result, the stars, the score, then AGAIN / NEXT SONG / SONGS
static void draw_result_round(int64_t now)
{
    int D = SCR_W, cx = D / 2, song = s_song;
    const uint8_t (*col)[3] = s_cur.col;
    bool midi = song == SONG_MIDI;
    bool win = s_state == ST_WIN;
    float t = (now - s_state_at) / 1000.0f;
    if (!win && t < 0.9f) {
        return;
    }
    int r = D * 47 / 100;
    ui_circle(cx, D / 2, r, shade(col[2], 90), 255);
    ui_ring(cx, D / 2, r - 2, 4, shade(col[4], 100), 255);
    const char *title = win ? "COMPLETE!" : (s_mode == M_SONG && s_laps > 0 ? "GOOD!" : "TRY AGAIN");
    ui_text_c(&KF_LABEL, cx, D * 13 / 100, DIFF_NAME[s_diff], shade(col[4], 100));
    ui_text_c(ui_text_w(&KF_TITLE, title) < D * 6 / 10 ? &KF_TITLE : &KF_BIG, cx, D * 205 / 1000, title,
              shade(col[4], 100));
    ui_text_c(&KF_TEXT, cx, D * 255 / 1000, s_cur.name, c_dim);
    if (s_mode == M_SONG) {
        for (int i = 0; i < LAPS; i++) {
            bool on = i < s_laps && t > 0.3f + i * 0.35f;
            int rs = (on ? D * 45 / 1000 : D * 4 / 100) +
                     (on ? (int)(fmaxf(0, 0.25f - (t - 0.3f - i * 0.35f)) * 40) : 0);
            draw_star(cx - D * 11 / 100 + i * D * 11 / 100, D * 33 / 100, rs,
                      on ? shade(col[4], 100) : shade(col[3], 30));
        }
    } else {
        char lb[24];
        snprintf(lb, sizeof(lb), "%d TIMES", s_laps);
        ui_text_c(&KF_BIG, cx, D * 35 / 100, lb, c_white);
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
    mf_text_oc(&MF_N34, cx, D * 455 / 1000, buf, c_white, c_black, 1, 0);
    uint32_t best;
    if (midi) {
        best = s_mid_file >= 0 && s_mode == M_SONG ? REC_BEST(s_mrec[s_mid_file]) : 0;
    } else {
        best = s_mode == M_SONG ? s_best[song] : s_best_end[song];
    }
    snprintf(buf, sizeof(buf), s_new_best ? "NEW BEST!" : "BEST %lu", (unsigned long)best);
    if (best || s_new_best) {
        ui_text_c(&KF_TEXT, cx, D * 505 / 1000, buf, s_new_best ? shade(col[4], 100) : c_dim);
    }
    bool next = !midi && win && song + 1 < N_SONGS && unlocked(song + 1);
    if (next) {
        ui_text_c(&KF_LABEL, cx, D * 548 / 1000, "NEXT SONG OPEN", c_dim);
    }
    if (midi) {
        char ch[32];
        snprintf(ch, sizeof(ch), "CHANNEL %d", s_mid_ch + 1);
        ui_text_c(&KF_LABEL, cx, D * 548 / 1000, ch, c_dim);
    }
    if (t > 0.9f) {
        rbtn(RES_B1, "AGAIN", shade(col[2], 160));
        if (next) {
            rbtn(RES_B2, "NEXT SONG", shade(col[4], 70));
            rbtn(RES_B3, "SONGS", shade(col[2], 130));
        } else {
            rbtn(RES_B2, "SONGS", shade(col[2], 130));
        }
    }
}
#endif

#if !BOARD_BAR_SCREEN
static void draw_result(int64_t now)
{
#if BOARD_ROUND
    draw_result_round(now);
    return;
#endif
    int song = s_song;
    const uint8_t (*col)[3] = s_cur.col;
    bool midi = song == SONG_MIDI;
    bool win = s_state == ST_WIN;
    float t = (now - s_state_at) / 1000.0f;
    if (!win && t < 0.9f) {
        return;  // first the board shows the mistake
    }
    int y0 = 24 + RES_OY;
    gfx_fill_rect(8, y0, SCR_W - 16, 294, shade(col[2], 90));
    gfx_frame_rect(8, y0, SCR_W - 16, 294, 2, shade(col[4], 100));
    const char *title = win ? "COMPLETE!" : (s_mode == M_SONG && s_laps > 0 ? "GOOD!" : "TRY AGAIN");
    gfx_text(SCR_W - 14 - gfx_text_width(DIFF_NAME[s_diff], 1), y0 + 4, DIFF_NAME[s_diff], 1,
             shade(col[4], 100));  // (MF_LABEL goes on the title)
    gfx_text_center_in(8, SCR_W - 16, y0 + 10, title, 2, shade(col[4], 100));
    lbl_in(8, SCR_W - 16, y0 + 30, s_cur.name, c_dim);
    // the stars come one by one
    if (s_mode == M_SONG) {
        for (int i = 0; i < LAPS; i++) {
            bool on = i < s_laps && t > 0.3f + i * 0.35f;
            int r = on ? 16 + (int)(fmaxf(0, 0.25f - (t - 0.3f - i * 0.35f)) * 40) : 14;
            draw_star(SCR_W / 2 - 40 + i * 40, y0 + 64, r, on ? shade(col[4], 100) : shade(col[3], 30));
        }
    } else {
        char lb[24];
        snprintf(lb, sizeof(lb), "%d TIMES", s_laps);
        gfx_text_center_in(8, SCR_W - 16, y0 + 56, lb, 2, c_white);
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
    gfx_text_center_in(8, SCR_W - 16, y0 + 90, buf, 4, c_white);
    uint32_t best;
    if (midi) {
        best = s_mid_file >= 0 && s_mode == M_SONG ? REC_BEST(s_mrec[s_mid_file]) : 0;
    } else {
        best = s_mode == M_SONG ? s_best[song] : s_best_end[song];
    }
    snprintf(buf, sizeof(buf), s_new_best ? "NEW BEST!" : "BEST %lu", (unsigned long)best);
    if (best || s_new_best) {
        lbl_in(8, SCR_W - 16, y0 + 120, buf, s_new_best ? shade(col[4], 100) : c_dim);
    }
    bool next = !midi && win && song + 1 < N_SONGS && unlocked(song + 1);
    if (next) {
        lbl_in(8, SCR_W - 16, y0 + 138, "NEXT SONG OPEN", c_dim);
    }
    if (midi) {
        char ch[32];
        snprintf(ch, sizeof(ch), "CHANNEL %d", s_mid_ch + 1);
        lbl_in(8, SCR_W - 16, y0 + 138, ch, c_dim);
    }
    if (t > 0.9f) {
        button(RES_B1, "AGAIN", shade(col[2], 160), c_white);
        if (next) {
            button(RES_B2, "NEXT SONG", shade(col[4], 70), c_white);
            button(RES_B3, "SONGS", shade(col[2], 130), c_white);
        } else {
            button(RES_B2, "SONGS", shade(col[2], 130), c_white);
        }
    }
}
#else
static void draw_result(int64_t now)
{
    int song = s_song;
    const uint8_t (*col)[3] = s_cur.col;
    bool midi = song == SONG_MIDI;
    bool win = s_state == ST_WIN;
    float t = (now - s_state_at) / 1000.0f;
    if (!win && t < 0.9f) {
        return;  // first the board shows the mistake
    }
    int y0 = 150;
    gfx_fill_rect(8, y0, SCR_W - 16, 450, shade(col[2], 90));
    gfx_frame_rect(8, y0, SCR_W - 16, 450, 2, shade(col[4], 100));
    const char *title = win ? "COMPLETE!" : (s_mode == M_SONG && s_laps > 0 ? "GOOD!" : "TRY AGAIN");
    lbl_in(8, SCR_W - 16, y0 + 54, DIFF_NAME[s_diff], shade(col[4], 100));
    gfx_text_center_in(8, SCR_W - 16, y0 + 16, title, 2, shade(col[4], 100));
    lbl_in(8, SCR_W - 16, y0 + 38, s_cur.name, c_dim);
    // the stars come one by one
    if (s_mode == M_SONG) {
        for (int i = 0; i < LAPS; i++) {
            bool on = i < s_laps && t > 0.3f + i * 0.35f;
            int r = on ? 16 + (int)(fmaxf(0, 0.25f - (t - 0.3f - i * 0.35f)) * 40) : 14;
            draw_star(46 + i * 40, y0 + 90, r, on ? shade(col[4], 100) : shade(col[3], 30));
        }
    } else {
        char lb[24];
        snprintf(lb, sizeof(lb), "%d TIMES", s_laps);
        gfx_text_center_in(8, SCR_W - 16, y0 + 84, lb, 2, c_white);
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_score);
    gfx_text_center_in(8, SCR_W - 16, y0 + 130, buf, 4, c_white);
    uint32_t best;
    if (midi) {
        best = s_mid_file >= 0 && s_mode == M_SONG ? REC_BEST(s_mrec[s_mid_file]) : 0;
    } else {
        best = s_mode == M_SONG ? s_best[song] : s_best_end[song];
    }
    snprintf(buf, sizeof(buf), s_new_best ? "NEW BEST!" : "BEST %lu", (unsigned long)best);
    if (best || s_new_best) {
        lbl_in(8, SCR_W - 16, y0 + 166, buf, s_new_best ? shade(col[4], 100) : c_dim);
    }
    bool next = !midi && win && song + 1 < N_SONGS && unlocked(song + 1);
    if (next) {
        lbl_in(8, SCR_W - 16, y0 + 196, "NEXT SONG OPEN", c_dim);
    }
    if (midi) {
        char ch[32];
        snprintf(ch, sizeof(ch), "CHANNEL %d", s_mid_ch + 1);
        lbl_in(8, SCR_W - 16, y0 + 196, ch, c_dim);
    }
    if (t > 0.9f) {
        button(452, "AGAIN", shade(col[2], 160), c_white);
        if (next) {
            button(500, "NEXT SONG", shade(col[4], 70), c_white);
            button(548, "SONGS", shade(col[2], 130), c_white);
        } else {
            button(500, "SONGS", shade(col[2], 130), c_white);
        }
    }
}
#endif

static void draw_fail_mark(int64_t now)
{
    // the white tile that you tapped, or the dark tile that went past: red
    bool on = ((now / 150) & 1) != 0;
    if (s_fail_col >= 0) {
        if (on) {
            gfx_fill_rect(COLX(s_fail_col) + 1, (int)s_fail_top, COL_W - 1, (int)s_fail_h, rgb(230, 40, 50));
        }
        return;
    }
    const ev_t *e = ev_at(s_next);
    if (!e) {
        return;
    }
    float bot = tile_bottom(e, s_pos);
    for (int k = 0; k < 2; k++) {
        if (e->col[k] < 0 || e->hit[k]) {
            continue;
        }
        int h = e->len * UNIT_H;
        if (on) {
            gfx_fill_rect(COLX(e->col[k]) + 1, (int)bot - h, COL_W - 1, h, rgb(230, 40, 50));
        }
    }
}

static void draw_play(int64_t now)
{
    draw_background(s_pos);
    draw_tiles(now);
    if (s_state == ST_FAIL) {
        draw_fail_mark(now);
    } else {
        draw_hit_fx();
    }
    draw_parts();
    draw_hud();
    if (!s_started && s_state == ST_PLAY) {
#if BOARD_ROUND
        ui_text_c(&KF_TEXT, SCR_W / 2, HIT_Y + SCR_H * 6 / 100, s_cur.name, c_white);
        ui_text_c(&KF_LABEL, SCR_W / 2, HIT_Y + SCR_H * 10 / 100, "TAP DARK TILES", c_white);
        ui_text_c(&KF_LABEL, SCR_W / 2, HIT_Y + SCR_H * 135 / 1000, "HOLD LONG ONES", c_dim);
#else
        lbl_in(0, SCR_W, HIT_Y + 26, "TAP DARK TILES", c_white);
        lbl_in(0, SCR_W, HIT_Y + 44, "HOLD LONG ONES", c_dim);
#endif
    }
    if (s_lap_t > 0 && s_state == ST_PLAY) {
        char buf[24];
        if (s_mode == M_SONG) {
            snprintf(buf, sizeof(buf), "STAR %d!", s_lap_pop);
        } else {
            snprintf(buf, sizeof(buf), "LAP %d!", s_lap_pop + 1);
        }
        int y = LAP_POP_Y - (int)((1.6f - s_lap_t) * 20);
#if BOARD_ROUND
        ui_text_c(&KF_TITLE, SCR_W / 2 + 2, y + 32, buf, c_black);
        ui_text_c(&KF_TITLE, SCR_W / 2, y + 30, buf, shade(s_cur.col[4], 100));
        if (s_mode == M_SONG && s_lap_pop < LAPS) {
            ui_text_c(&KF_TEXT, SCR_W / 2, y + 60, "FASTER NOW", c_white);
        }
#else
        gfx_text_center(y + 2, buf, 3, c_black);
        gfx_text_center(y, buf, 3, shade(s_cur.col[4], 100));
        if (s_mode == M_SONG && s_lap_pop < LAPS) {
            lbl_in(0, SCR_W, y + 30, "FASTER NOW", c_white);
        }
#endif
    }
    if (s_state == ST_FAIL || s_state == ST_WIN) {
        draw_result(now);
    }
}

// the list: a big card for one song, then all songs

// the speed keys: white piano keys, the chosen one in the accent colour of the song
static void draw_diff(int y, const uint8_t (*fc)[3])
{
    for (int i = 0; i < N_DIFF; i++) {
        int x = DIFF_X0 + i * DIFF_STEP;
        bool on = i == s_diff;
        gfx_fill_rect(x, y, DIFF_W, DIFF_H, on ? shade(fc[4], 100) : rgb(250, 250, 255));
        gfx_frame_rect(x, y, DIFF_W, DIFF_H, 1, on ? c_white : rgb(150, 150, 170));
        if (on) {
            gfx_fill_rect(x, y + DIFF_H - 4, DIFF_W, 4, shade(fc[2], 120));  // pressed down
        }
        uint16_t tc = on ? c_black : rgb(30, 30, 44);
        gfx_text_center_in(x, DIFF_W, y + DIFF_H / 2 - 10, DIFF_NAME[i], 1, tc);
        gfx_text_center_in(x, DIFF_W, y + DIFF_H / 2 + 3, DIFF_X[i], 1, on ? c_black : rgb(110, 110, 130));
    }
}

// the colours of an entry of the card: a built-in song, or a MIDI file
static const uint8_t (*feat_col(int f))[3]
{
    if (f < N_SONGS) {
        return SONGS[f].col;
    }
    return SONGS[name_hash(s_mfile[f - N_SONGS]) % N_SONGS].col;
}

// the melody channel of a MIDI song on the card: < CH n >, its notes and range, a tip
#if !BOARD_BAR_SCREEN
static void draw_channel(int cy, const uint8_t (*col)[3])
{
    feat_info();
    int y = cy + CH_Y;
    char buf[40], lo[6], hi[6];
    if (!s_fi.ok || s_feat_ch < 0) {
        gfx_text_center_in(8, SCR_W - 16, y + 24, "CANNOT READ THE FILE", 1, rgb(255, 120, 120));
        return;
    }
    gfx_text_center_in(8, SCR_W - 16, y, "MELODY CHANNEL", 1, c_dim);
    gfx_fill_rect(12, y + 10, 48, 36, shade(col[2], 150));
    gfx_text_center_in(12, 48, y + 21, "<", 2, c_white);
    gfx_fill_rect(SCR_W - 60, y + 10, 48, 36, shade(col[2], 150));
    gfx_text_center_in(SCR_W - 60, 48, y + 21, ">", 2, c_white);
    snprintf(buf, sizeof(buf), "CH %d", s_feat_ch + 1);
    gfx_text_center_in(60, SCR_W - 120, y + 21, buf, 2, c_white);
    midifile_note_name(s_fi.lo[s_feat_ch], lo, sizeof(lo));
    midifile_note_name(s_fi.hi[s_feat_ch], hi, sizeof(hi));
    snprintf(buf, sizeof(buf), "%u NOTES %s-%s", (unsigned)s_fi.notes[s_feat_ch], lo, hi);
    gfx_text_center_in(8, SCR_W - 16, y + 50, buf, 1, c_white);
    if (s_fi.suggest >= 0 && s_fi.suggest != s_feat_ch) {
        snprintf(buf, sizeof(buf), "TIP: TAP FOR CH %d", s_fi.suggest + 1);
        gfx_fill_rect(16, y + 60, SCR_W - 32, 16, shade(col[4], 45));
        gfx_text_center_in(8, SCR_W - 16, y + 65, buf, 1, shade(col[4], 100));
    } else if ((s_fi.lo[s_feat_ch] + s_fi.hi[s_feat_ch]) / 2 < 52) {
        gfx_text_center_in(8, SCR_W - 16, y + 65, "A LOW PART: TRY < >", 1, c_dim);
    } else {
        gfx_text_center_in(8, SCR_W - 16, y + 65, "LOOKS LIKE THE MELODY", 1, c_dim);
    }
}
#else
static void draw_channel(int cy, const uint8_t (*col)[3])
{
    feat_info();
    int y = cy + CH_Y;
    char buf[40], lo[6], hi[6];
    if (!s_fi.ok || s_feat_ch < 0) {
        gfx_text_center_in(8, SCR_W - 16, y + 14, "CANNOT READ THE FILE", 1, rgb(255, 120, 120));
        return;
    }
    gfx_text_center_in(8, SCR_W - 16, y, "MELODY CHANNEL", 1, c_dim);
    gfx_fill_rect(14, y + 10, 36, 24, shade(col[2], 150));
    gfx_text(25, y + 15, "<", 2, c_white);
    gfx_fill_rect(SCR_W - 50, y + 10, 36, 24, shade(col[2], 150));
    gfx_text(SCR_W - 39, y + 15, ">", 2, c_white);
    snprintf(buf, sizeof(buf), "CH %d", s_feat_ch + 1);
    gfx_text_center_in(50, SCR_W - 100, y + 15, buf, 2, c_white);
    midifile_note_name(s_fi.lo[s_feat_ch], lo, sizeof(lo));
    midifile_note_name(s_fi.hi[s_feat_ch], hi, sizeof(hi));
    snprintf(buf, sizeof(buf), "%u NOTES %s-%s", (unsigned)s_fi.notes[s_feat_ch], lo, hi);
    gfx_text_center_in(8, SCR_W - 16, y + 38, buf, 1, c_white);
    if (s_fi.suggest >= 0 && s_fi.suggest != s_feat_ch) {
        snprintf(buf, sizeof(buf), "TIP: TAP FOR CH %d", s_fi.suggest + 1);
        gfx_fill_rect(16, y + 48, SCR_W - 32, 14, shade(col[4], 45));
        gfx_text_center_in(8, SCR_W - 16, y + 52, buf, 1, shade(col[4], 100));
    } else if ((s_fi.lo[s_feat_ch] + s_fi.hi[s_feat_ch]) / 2 < 52) {
        gfx_text_center_in(8, SCR_W - 16, y + 52, "A LOW PART: TRY < >", 1, c_dim);
    } else {
        gfx_text_center_in(8, SCR_W - 16, y + 52, "LOOKS LIKE THE MELODY", 1, c_dim);
    }
}
#endif

static void draw_stars_row(int x, int y, int n, uint16_t on, uint16_t off)
{
    for (int k = 0; k < LAPS; k++) {
        draw_star(x + k * 14, y, 5, k < n ? on : off);
    }
}

#if BOARD_ROUND
// the round list: the name on the top arc, the speed keys, the card of one song (its PLAY in the middle of the
// circle), then the rows of all songs and MY SONGS; the rows go up and down with the finger (the circle cuts their
// ends at the top and the bottom)
static void draw_list_round(int64_t now)
{
    int D = SCR_W, cx = D / 2, oy = -(int)s_list_y;
    int f = s_feat;
    bool fm = f >= N_SONGS;
    const uint8_t (*fc)[3] = feat_col(f);
    for (int y = 0; y < SCR_H; y += 16) {
        gfx_fill_rect(0, y, SCR_W, 16, mix(fc[1], fc[0], y, SCR_H));
    }
    // the name
    static const char *const NM[5] = {"T", "I", "L", "E", "S"};
    int tw = 0;
    for (int i = 0; i < 5; i++) {
        tw += ui_text_w(&KF_TITLE, NM[i]) + 3;
    }
    int x = cx - tw / 2;
    for (int i = 0; i < 5; i++) {
        int cw = ui_text_w(&KF_TITLE, NM[i]);
        int yy = D * 125 / 1000 + oy + (int)(fsin(now / 260.0f + i * 0.9f) * 2);
        ui_text_c(&KF_TITLE, x + cw / 2 + 2, yy + 2, NM[i], c_black);
        ui_text_c(&KF_TITLE, x + cw / 2, yy, NM[i], hsv(200 + i * 30, 140, 255));
        x += cw + 3;
    }
    // the speed keys: white piano keys, the chosen one in the accent colour of the song
    for (int i = 0; i < N_DIFF; i++) {
        int kx = DIFF_X0 + i * DIFF_STEP, ky = DIFF_Y + oy;
        bool on = i == s_diff;
        ui_rbox(kx, ky, DIFF_W, DIFF_H, 8, on ? shade(fc[4], 100) : rgb(250, 250, 255),
                on ? c_white : rgb(150, 150, 170), 1);
        if (on) {
            gfx_fill_rect(kx + 6, ky + DIFF_H - 5, DIFF_W - 12, 4, shade(fc[2], 120));
        }
        ui_text_c(&KF_LABEL, kx + DIFF_W / 2, ky + DIFF_H * 45 / 100, DIFF_NAME[i], on ? c_black : rgb(30, 30, 44));
        ui_text_c(&KF_LABEL, kx + DIFF_W / 2, ky + DIFF_H * 85 / 100, DIFF_X[i], on ? c_black : rgb(110, 110, 130));
    }
    // the card
    int cy = FEAT_Y + oy, ccx = D * 8 / 100, cw = D - 2 * ccx;
    ui_rbox(ccx, cy, cw, FEAT_H, D * 9 / 100, shade(fc[2], 115), shade(fc[4], 100), 2);
    char buf[48];
    if (fm) {
        int mi = f - N_SONGS;
        char label[MIDI_NAME];
        midi_label(mi, label, sizeof(label));
        ui_text_c(ui_text_w(&KF_BIG, label) < D * 7 / 10 ? &KF_BIG : &KF_LABEL, cx, cy + D * 6 / 100, label, c_white);
        uint32_t r = s_mrec[mi];
        int st = REC_STARS(r);
        for (int i = 0; i < LAPS; i++) {
            draw_star(cx - D * 15 / 100 + i * D * 4 / 100, cy + D * 87 / 1000, D / 70,
                      i < st ? shade(fc[4], 100) : shade(fc[3], 30));
        }
        snprintf(buf, sizeof(buf), REC_BEST(r) ? "MY SONG - BEST %lu" : "MY SONG (MIDI)", (unsigned long)REC_BEST(r));
        ui_text_c(&KF_LABEL, cx + D * 5 / 100, cy + D * 95 / 1000, buf, c_dim);
        // the melody channel
        feat_info();
        int y = cy + CH_Y;
        char lo[6], hi[6];
        if (!s_fi.ok || s_feat_ch < 0) {
            ui_text_c(&KF_TEXT, cx, y + D * 8 / 100, "CANNOT READ THE FILE", rgb(255, 120, 120));
        } else {
            ui_text_c(&KF_LABEL, cx, y + D * 2 / 100, "MELODY CHANNEL", c_dim);
            for (int k = 0; k < 2; k++) {
                int bx = k ? D * 73 / 100 : D * 14 / 100, bw = D * 13 / 100;
                ui_rbox(bx, y + D * 3 / 100, bw, D * 9 / 100, 10, shade(fc[2], 150), shade(fc[3], 80), 1);
                ui_text_c(&KF_TITLE, bx + bw / 2, y + D * 3 / 100 + D * 9 / 200 + 12, k ? ">" : "<", c_white);
            }
            snprintf(buf, sizeof(buf), "CH %d", s_feat_ch + 1);
            ui_text_c(&KF_BIG, cx, y + D * 9 / 100, buf, c_white);
            midifile_note_name(s_fi.lo[s_feat_ch], lo, sizeof(lo));
            midifile_note_name(s_fi.hi[s_feat_ch], hi, sizeof(hi));
            snprintf(buf, sizeof(buf), "%u NOTES %s-%s", (unsigned)s_fi.notes[s_feat_ch], lo, hi);
            ui_text_c(&KF_LABEL, cx, y + D * 145 / 1000, buf, c_white);
            if (s_fi.suggest >= 0 && s_fi.suggest != s_feat_ch) {
                snprintf(buf, sizeof(buf), "TIP: TAP FOR CH %d", s_fi.suggest + 1);
                ui_rbox(D * 20 / 100, y + D * 16 / 100, D * 60 / 100, D * 5 / 100, 8, shade(fc[4], 45),
                        shade(fc[4], 45), 1);
                ui_text_c(&KF_LABEL, cx, y + D * 2 / 10, buf, shade(fc[4], 100));
            } else {
                ui_text_c(&KF_LABEL, cx, y + D * 2 / 10,
                          (s_fi.lo[s_feat_ch] + s_fi.hi[s_feat_ch]) / 2 < 52 ? "A LOW PART: TRY < >"
                                                                             : "LOOKS LIKE THE MELODY",
                          c_dim);
            }
        }
    } else {
        const char *nm = SONGS[f].name;
        ui_text_c(ui_text_w(&KF_BIG, nm) < D * 7 / 10 ? &KF_BIG : &KF_TEXT, cx, cy + D * 7 / 100, nm, c_white);
        ui_text_c(&KF_LABEL, cx, cy + D * 115 / 1000, SONGS[f].by, c_dim);
        for (int i = 0; i < LAPS; i++) {
            draw_star(cx - D * 8 / 100 + i * D * 8 / 100, cy + D * 175 / 1000, D * 32 / 1000,
                      i < s_stars[f] ? shade(fc[4], 100) : shade(fc[3], 30));
        }
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best[f]);
        ui_text_c(&KF_TEXT, cx, cy + D * 245 / 1000, buf, c_white);
    }
    // PLAY, with < > for the other songs
    int py = PLAY_Y + oy, pr = D * 6 / 100;
    int pulse = (int)(fabsf(fsin(now / 300.0f)) * 3);
    ui_circle(cx, py, pr + 4 + pulse, shade(fc[4], 100), 255);
    ui_circle(cx, py, pr, shade(fc[2], 120), 255);
    for (int j = 0; j < 2 * pr * 7 / 10; j++) {
        int h = pr * 7 / 10, w = j < h ? j : 2 * h - j;
        gfx_fill_rect(cx - h / 2, py - h + j, w * 9 / 10 + 1, 1, c_white);
    }
    for (int k = 0; k < 2; k++) {
        int bw = D * 12 / 100, bx = k ? D * 77 / 100 : D * 11 / 100;
        ui_rbox(bx, py - D * 5 / 100, bw, D * 10 / 100, 10, shade(fc[2], 150), shade(fc[3], 80), 1);
        ui_text_c(&KF_TITLE, bx + bw / 2, py + 12, k ? ">" : "<", c_white);
    }
    int ey = ENDLESS_Y + oy, ew = D * 46 / 100;
    ui_rbox(cx - ew / 2, ey, ew, D * 65 / 1000, D * 3 / 100, shade(fc[2], 140), c_white, 1);
    ui_text_c(&KF_TEXT, cx, ey + D * 65 / 2000 + 9, "ENDLESS", c_white);
    if (!fm && s_best_end[f]) {
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_best_end[f]);
        ui_text_c(&KF_LABEL, cx + ew / 2 - ui_text_w(&KF_LABEL, buf) / 2 - 12, ey + D * 65 / 2000 + 7, buf,
                  shade(fc[4], 100));
    }
    // all songs
    int rx = D * 12 / 100, rw = D - 2 * rx;
    int shake = s_shake_lock > 0 ? (int)(fsin(now / 20.0f) * 4) : 0;
    for (int i = 0; i < N_SONGS; i++) {
        int y = ROWS_Y + i * ROW_H + oy;
        if (y > SCR_H || y + ROW_H < 0) {
            continue;
        }
        bool open = unlocked(i);
        const uint8_t *c0 = SONGS[i].col[0], *c1 = SONGS[i].col[2];
        ui_rbox(rx, y, rw, ROW_H - 6, 12, open ? mix(c1, c0, 1, 3) : rgb(40, 40, 50),
                i == f ? c_white : (open ? shade(SONGS[i].col[4], 100) : rgb(80, 80, 90)), i == f ? 2 : 1);
        snprintf(buf, sizeof(buf), "%d", i + 1);
        ui_text_c(&KF_TEXT, rx + D * 5 / 100, y + ROW_H / 2 + 5, buf, c_dim);
        int tx = rx + D * 10 / 100 + (open ? 0 : shake), nw = ui_text_w(&KF_TEXT, SONGS[i].name);
        ui_text_c(&KF_TEXT, tx + nw / 2, y + D * 45 / 1000, SONGS[i].name, open ? c_white : rgb(130, 130, 140));
        if (open) {
            for (int k = 0; k < LAPS; k++) {
                draw_star(tx + 7 + k * 16, y + D * 8 / 100, 6,
                          k < s_stars[i] ? shade(SONGS[i].col[4], 100) : rgb(90, 90, 110));
            }
            if (s_best[i]) {
                snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_best[i]);
                ui_text_c(&KF_LABEL, rx + rw - D * 3 / 100 - ui_text_w(&KF_LABEL, buf) / 2, y + D * 85 / 1000, buf,
                          c_dim);
            }
        } else {
            int lx = rx + rw - D * 6 / 100;
            gfx_ring(lx, y + D * 35 / 1000, 7, 4, rgb(150, 150, 160));
            gfx_fill_rect(lx - 9, y + D * 35 / 1000 + 2, 18, 14, rgb(150, 150, 160));
            int sw = ui_text_w(&KF_LABEL, "STAR THE ONE BEFORE");
            ui_text_c(&KF_LABEL, tx + sw / 2, y + D * 85 / 1000, "STAR THE ONE BEFORE", rgb(130, 130, 145));
        }
    }
    // MY SONGS: RANDOM, then the MIDI files (or how to add them)
    int my = MY_Y + oy;
    if (my < SCR_H && my + MY_H > 0) {
        gfx_fill_rect(rx, my + D * 2 / 100, rw, 2, c_white);
        ui_text_c(&KF_BIG, cx, my + D * 7 / 100, "MY SONGS", c_white);
    }
    int ry = RAND_Y + oy;
    if (ry < SCR_H && ry + ROW_H > 0) {
        bool any = s_nmidi > 0;
        for (int k = 0; k < 4; k++) {
            gfx_fill_rect(rx + k * rw / 4, ry, rw / 4 + 1, ROW_H - 6,
                          any ? hsv((int)(now / 12) + k * 70, 150, 150) : rgb(40, 40, 50));
        }
        gfx_frame_rect(rx, ry, rw, ROW_H - 6, 1, c_white);
        int dx = rx + rw - D * 10 / 100, dy = ry + (ROW_H - 6) / 2 - 14;
        gfx_fill_rect(dx, dy, 28, 28, rgb(250, 250, 255));
        static const int8_t PIP[5][2] = {{6, 6}, {20, 6}, {13, 13}, {6, 20}, {20, 20}};
        for (int k = 0; k < 5; k++) {
            gfx_fill_circle(dx + PIP[k][0] + 1, dy + PIP[k][1] + 1, 2, rgb(30, 30, 40));
        }
        ui_text_c(&KF_BIG, cx - D * 5 / 100, ry + D * 5 / 100, "RANDOM", c_white);
        ui_text_c(&KF_LABEL, cx - D * 5 / 100, ry + D * 9 / 100, any ? "A NEW PICK EACH TIME" : "NO MIDI FILES YET",
                  c_white);
    }
    if (s_nmidi == 0) {
        int hy = FILES_Y + oy;
        if (hy < SCR_H && hy + ROW_H > 0) {
            ui_rbox(rx, hy, rw, ROW_H - 6, 12, rgb(30, 32, 48), rgb(30, 32, 48), 1);
            ui_text_c(&KF_LABEL, cx, hy + D * 45 / 1000, "UPLOAD MIDI FILES ON THE", c_white);
            ui_text_c(&KF_LABEL, cx, hy + D * 85 / 1000, "WEB PAGE: SETUP > WIFI", shade(fc[4], 100));
        }
    }
    for (int i = 0; i < s_nmidi; i++) {
        int y = FILES_Y + i * ROW_H + oy;
        if (y > SCR_H || y + ROW_H < 0) {
            continue;
        }
        const uint8_t (*mc)[3] = feat_col(N_SONGS + i);
        ui_rbox(rx, y, rw, ROW_H - 6, 12, mix(mc[2], mc[0], 1, 3), N_SONGS + i == f ? c_white : shade(mc[4], 100),
                N_SONGS + i == f ? 2 : 1);
        char label[MIDI_NAME];
        midi_label(i, label, sizeof(label));
        ui_text_c(ui_text_w(&KF_TEXT, label) < rw - D / 10 ? &KF_TEXT : &KF_LABEL, cx, y + D * 45 / 1000, label,
                  s_mbad[i] ? rgb(150, 150, 160) : c_white);
        if (s_mbad[i]) {
            ui_text_c(&KF_LABEL, cx, y + D * 85 / 1000, "CANNOT PLAY", rgb(255, 140, 140));
        } else {
            for (int k = 0; k < LAPS; k++) {
                draw_star(cx - 16 + k * 16, y + D * 8 / 100, 6,
                          k < REC_STARS(s_mrec[i]) ? shade(mc[4], 100) : rgb(90, 90, 110));
            }
        }
        uint32_t best = REC_BEST(s_mrec[i]);
        if (best) {
            snprintf(buf, sizeof(buf), "%lu", (unsigned long)best);
            ui_text_c(&KF_LABEL, rx + rw - D * 3 / 100 - ui_text_w(&KF_LABEL, buf) / 2, y + D * 85 / 1000, buf, c_dim);
        }
    }
    if (!s_data_ok) {
        ui_text_c(&KF_TEXT, cx, D * 22 / 100, "SONG DATA ERROR", rgb(255, 80, 80));
    }
    if (now < s_msg_until) {
        gfx_fill_rect(0, D * 42 / 100, SCR_W, D * 16 / 100, rgb(150, 30, 40));
        ui_text_c(&KF_TEXT, cx, D * 48 / 100, "MIDI FILE", c_white);
        ui_text_c(&KF_TEXT, cx, D * 54 / 100, s_msg, c_white);
    }
}
#endif

#if !BOARD_BAR_SCREEN
static void draw_list(int64_t now)
{
#if BOARD_ROUND
    draw_list_round(now);
    return;
#endif
    int oy = -(int)s_list_y;
    int f = s_feat;
    bool fm = f >= N_SONGS;
    const uint8_t (*fc)[3] = feat_col(f);
    // the background follows the song on the card
    for (int y = 0; y < SCR_H; y += 16) {
        gfx_fill_rect(0, y, SCR_W, 16, mix(fc[1], fc[0], y, SCR_H));
    }
    // the name
    const char *name = "TILES";
    for (int i = 0; name[i]; i++) {
        char ch[2] = {name[i], 0};
        int yy = 6 + oy + (int)(fsin(now / 260.0f + i * 0.9f) * 2);
        gfx_text(NAME_X + i * 24 + 2, yy + 2, ch, 4, c_black);
        gfx_text(NAME_X + i * 24, yy, ch, 4, hsv(200 + i * 30, 140, 255));
    }
    draw_diff(DIFF_Y + oy, fc);

    // the big card
    int cy = FEAT_Y + oy;
    for (int y = 0; y < FEAT_H; y += 10) {
        gfx_fill_rect(6, cy + y, SCR_W - 12, 10, mix(fc[2], fc[0], y, FEAT_H * 2));
    }
    gfx_frame_rect(6, cy, SCR_W - 12, FEAT_H, 2, shade(fc[4], 100));
    char buf[40];
    if (fm) {
        int mi = f - N_SONGS;
        char label[MIDI_NAME];
        midi_label(mi, label, sizeof(label));
        if ((int)strlen(label) > 36) {
            label[36] = 0;
        }
        int sc = gfx_text_width(label, 2) <= SCR_W - 24 ? 2 : 1;
        gfx_text_center_in(6, SCR_W - 12, cy + 10, label, sc, c_white);
        gfx_text_center_in(6, SCR_W - 12, cy + 30, "MY SONG (MIDI)", 1, c_dim);
        uint32_t r = s_mrec[mi];
        draw_stars_row(SCR_W / 2 - 50, cy + 48, REC_STARS(r), shade(fc[4], 100), shade(fc[3], 30));
        if (REC_BEST(r)) {
            snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)REC_BEST(r));
            gfx_text(SCR_W / 2 + 4, cy + 45, buf, 1, c_white);
        }
        draw_channel(cy, fc);
    } else {
        int sc = gfx_text_width(SONGS[f].name, 2) <= SCR_W - 24 ? 2 : 1;
        gfx_text_center_in(6, SCR_W - 12, cy + 12, SONGS[f].name, sc, c_white);
        lbl_in(6, SCR_W - 12, cy + 31, SONGS[f].by, c_dim);
        for (int i = 0; i < LAPS; i++) {
            draw_star(SCR_W / 2 - 34 + i * 34, cy + 72, 13, i < s_stars[f] ? shade(fc[4], 100) : shade(fc[3], 30));
        }
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best[f]);
        lbl_in(6, SCR_W - 12, cy + 98, buf, c_white);
        lbl_in(6, SCR_W - 12, cy + 118, "TAP < > FOR MORE SONGS", c_dim);
    }
    // PLAY, with < > for the other songs
    int py = PLAY_Y + oy;
    int pulse = (int)(fabsf(fsin(now / 300.0f)) * 3);
    gfx_fill_circle(SCR_W / 2, py, 30 + pulse, shade(fc[4], 100));
    gfx_fill_circle(SCR_W / 2, py, 26, shade(fc[2], 120));
    for (int j = 0; j < 22; j++) {
        int w = j < 11 ? j : 22 - j;
        gfx_fill_rect(SCR_W / 2 - 7, py - 11 + j, w + 1, 1, c_white);
    }
    lbl_in(6, SCR_W - 12, py + 32, "PLAY", c_white);
    for (int k = 0; k < 2; k++) {
        int bx = k ? SCR_W - 58 : 12;
        gfx_fill_rect(bx, py - 22, 46, 44, shade(fc[2], 150));
        gfx_frame_rect(bx, py - 22, 46, 44, 1, shade(fc[3], 80));
        gfx_text_center_in(bx, 46, py - 7, k ? ">" : "<", 2, c_white);
    }
    gfx_fill_rect(40, ENDLESS_Y + oy, SCR_W - 80, 24, shade(fc[2], 140));
    gfx_frame_rect(40, ENDLESS_Y + oy, SCR_W - 80, 24, 1, c_white);
    lbl_in(40, SCR_W - 80, ENDLESS_Y + oy + 6, "ENDLESS", c_white);
    if (!fm && s_best_end[f]) {
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_best_end[f]);
        lbl(SCR_W - 46 - mf_width(&MF_LABEL, buf, 1), ENDLESS_Y + oy + 6, buf, shade(fc[4], 100));
    }

    // all songs
    int shake = s_shake_lock > 0 ? (int)(fsin(now / 20.0f) * 4) : 0;
    for (int i = 0; i < N_SONGS; i++) {
        int y = ROWS_Y + i * ROW_H + oy;
        if (y > SCR_H || y + ROW_H < 0) {
            continue;
        }
        bool open = unlocked(i);
        const uint8_t *c0 = SONGS[i].col[0], *c1 = SONGS[i].col[2];
        gfx_fill_rect(6, y, SCR_W - 12, ROW_H - 6, open ? mix(c1, c0, 1, 3) : rgb(40, 40, 50));
        gfx_fill_rect(6, y, 5, ROW_H - 6, open ? shade(SONGS[i].col[4], 100) : rgb(80, 80, 90));
        if (i == f) {
            gfx_frame_rect(6, y, SCR_W - 12, ROW_H - 6, 1, c_white);
        }
        snprintf(buf, sizeof(buf), "%d", i + 1);
        lbl(16, y + 6, buf, c_dim);
        lbl(32 + (open ? 0 : shake), y + 6, SONGS[i].name, open ? c_white : rgb(130, 130, 140));
        if (open) {
            draw_stars_row(36, y + 27, s_stars[i], shade(SONGS[i].col[4], 100), rgb(90, 90, 110));
            if (s_best[i]) {
                snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_best[i]);
                lbl(SCR_W - 14 - mf_width(&MF_LABEL, buf, 1), y + 24, buf, c_dim);
            }
        } else {
            // a lock
            int lx = SCR_W - 30;
            gfx_ring(lx, y + 15, 7, 4, rgb(150, 150, 160));
            gfx_fill_rect(lx - 9, y + 17, 18, 14, rgb(150, 150, 160));
            lbl(32, y + 25, "STAR THE ONE BEFORE", rgb(130, 130, 145));
        }
    }

    // MY SONGS: RANDOM, then the MIDI files (or how to add them)
    int my = MY_Y + oy;
    if (my < SCR_H && my + MY_H > 0) {
        gfx_fill_rect(6, my + 8, SCR_W - 12, 2, rgb(255, 255, 255));
        gfx_text(10, my + 16, "MY SONGS", 2, c_white);
    }
    int ry = RAND_Y + oy;
    if (ry < SCR_H && ry + ROW_H > 0) {
        bool any = s_nmidi > 0;
        for (int k = 0; k < 4; k++) {
            gfx_fill_rect(6 + k * (SCR_W - 12) / 4, ry, (SCR_W - 12) / 4 + 1, ROW_H - 6,
                          any ? hsv((int)(now / 12) + k * 70, 150, 150) : rgb(40, 40, 50));
        }
        gfx_frame_rect(6, ry, SCR_W - 12, ROW_H - 6, 1, c_white);
        // a die
        int dx = SCR_W - 40, dy = ry + 6;
        gfx_fill_rect(dx, dy, 28, 28, rgb(250, 250, 255));
        static const int8_t PIP[5][2] = {{6, 6}, {20, 6}, {13, 13}, {6, 20}, {20, 20}};
        for (int k = 0; k < 5; k++) {
            gfx_fill_circle(dx + PIP[k][0] + 1, dy + PIP[k][1] + 1, 2, rgb(30, 30, 40));
        }
        gfx_text(14, ry + 6, "RANDOM", 2, c_white);
        gfx_text(14, ry + 26, any ? "A NEW PICK EACH TIME" : "NO MIDI FILES YET", 1, c_white);
    }
    if (s_nmidi == 0) {
        int hy = FILES_Y + oy;
        if (hy < SCR_H && hy + ROW_H > 0) {
            gfx_fill_rect(6, hy, SCR_W - 12, ROW_H - 6, rgb(30, 32, 48));
            gfx_text_center_in(6, SCR_W - 12, hy + 6, "UPLOAD MIDI FILES ON THE", 1, c_white);
            gfx_text_center_in(6, SCR_W - 12, hy + 20, "WEB PAGE: SETUP > WIFI", 1, shade(fc[4], 100));
        }
    }
    for (int i = 0; i < s_nmidi; i++) {
        int y = FILES_Y + i * ROW_H + oy;
        if (y > SCR_H || y + ROW_H < 0) {
            continue;
        }
        const uint8_t (*mc)[3] = feat_col(N_SONGS + i);
        gfx_fill_rect(6, y, SCR_W - 12, ROW_H - 6, mix(mc[2], mc[0], 1, 3));
        gfx_fill_rect(6, y, 5, ROW_H - 6, shade(mc[4], 100));
        if (N_SONGS + i == f) {
            gfx_frame_rect(6, y, SCR_W - 12, ROW_H - 6, 1, c_white);
        }
        char label[MIDI_NAME];
        midi_label(i, label, sizeof(label));
        if ((int)strlen(label) > 34) {
            label[34] = 0;
        }
        gfx_text(16, y + 7, label, 1, s_mbad[i] ? rgb(150, 150, 160) : c_white);
        if (s_mbad[i]) {
            gfx_text(16, y + 24, "CANNOT PLAY", 1, rgb(255, 140, 140));
        } else {
            draw_stars_row(36, y + 27, REC_STARS(s_mrec[i]), shade(mc[4], 100), rgb(90, 90, 110));
        }
        uint32_t best = REC_BEST(s_mrec[i]);
        if (best) {
            snprintf(buf, sizeof(buf), "%lu", (unsigned long)best);
            gfx_text(SCR_W - 14 - gfx_text_width(buf, 1), y + 24, buf, 1, c_dim);
        }
    }
    if (!s_data_ok) {
        gfx_text_center(8, "SONG DATA ERROR", 1, rgb(255, 80, 80));
    }
    if (now < s_msg_until) {
        gfx_fill_rect(0, 140, SCR_W, 40, rgb(150, 30, 40));
        gfx_text_center(146, "MIDI FILE", 1, c_white);
        gfx_text_center(160, s_msg, 1, c_white);
    }
}
#else
static void draw_list(int64_t now)
{
    int oy = -(int)s_list_y;
    int f = s_feat;
    bool fm = f >= N_SONGS;
    const uint8_t (*fc)[3] = feat_col(f);
    // the background follows the song on the card
    for (int y = 0; y < SCR_H; y += 16) {
        gfx_fill_rect(0, y, SCR_W, 16, mix(fc[1], fc[0], y, SCR_H));
    }
    // the name
    const char *name = "TILES";
    for (int i = 0; name[i]; i++) {
        char ch[2] = {name[i], 0};
        int yy = 10 + oy + (int)(fsin(now / 260.0f + i * 0.9f) * 3);
        gfx_text(28 + i * 24 + 2, yy + 2, ch, 4, c_black);
        gfx_text(28 + i * 24, yy, ch, 4, hsv(200 + i * 30, 140, 255));
    }
    lbl_in(0, SCR_W, DIFF_Y - 14 + oy, "SPEED", c_dim);
    draw_diff(DIFF_Y + oy, fc);
    lbl_in(0, SCR_W, DIFF_Y + DIFF_H + 4 + oy, "EACH TAP IS A NOTE", c_white);

    // the big card
    int cy = FEAT_Y + oy;
    for (int y = 0; y < FEAT_H; y += 10) {
        gfx_fill_rect(8, cy + y, SCR_W - 16, 10, mix(fc[2], fc[0], y, FEAT_H * 2));
    }
    gfx_frame_rect(8, cy, SCR_W - 16, FEAT_H, 2, shade(fc[4], 100));
    char buf[40];
    if (fm) {
        int mi = f - N_SONGS;
        char label[MIDI_NAME];
        midi_label(mi, label, sizeof(label));
        if ((int)strlen(label) > 25) {
            label[25] = 0;
        }
        int sc = gfx_text_width(label, 2) <= SCR_W - 24 ? 2 : 1;
        gfx_text_center_in(8, SCR_W - 16, cy + 14, label, sc, c_white);
        gfx_text_center_in(8, SCR_W - 16, cy + 34, "MY SONG (MIDI)", 1, c_dim);
        uint32_t r = s_mrec[mi];
        draw_stars_row(58, cy + 58, REC_STARS(r), shade(fc[4], 100), shade(fc[3], 30));
        if (REC_BEST(r)) {
            snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)REC_BEST(r));
            gfx_text_center_in(8, SCR_W - 16, cy + 72, buf, 1, c_white);
        }
        draw_channel(cy, fc);
    } else {
        int sc = gfx_text_width(SONGS[f].name, 2) <= SCR_W - 24 ? 2 : 1;
        gfx_text_center_in(8, SCR_W - 16, cy + 16, SONGS[f].name, sc, c_white);
        lbl_in(8, SCR_W - 16, cy + 35, SONGS[f].by, c_dim);
        for (int i = 0; i < LAPS; i++) {
            draw_star(56 + i * 30, cy + 70, 11, i < s_stars[f] ? shade(fc[4], 100) : shade(fc[3], 30));
        }
        snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)s_best[f]);
        lbl_in(8, SCR_W - 16, cy + 92, buf, c_white);
    }
    // PLAY, with < > for the other songs
    int py = PLAY_Y + oy;
    int pulse = (int)(fabsf(fsin(now / 300.0f)) * 3);
    gfx_fill_circle(86, py, 36 + pulse, shade(fc[4], 100));
    gfx_fill_circle(86, py, 32, shade(fc[2], 120));
    for (int j = 0; j < 26; j++) {
        int w = j < 13 ? j : 26 - j;
        gfx_fill_rect(78, py - 13 + j, w + 1, 1, c_white);
    }
    gfx_text_center_in(8, SCR_W - 16, py + 44, "PLAY", 2, c_white);
    gfx_text(12, py - 8, "<", 2, c_white);
    gfx_text(SCR_W - 24, py - 8, ">", 2, c_white);
    gfx_fill_rect(30, ENDLESS_Y + oy, SCR_W - 60, 24, shade(fc[2], 140));
    gfx_frame_rect(30, ENDLESS_Y + oy, SCR_W - 60, 24, 1, c_white);
    lbl_in(30, SCR_W - 60, ENDLESS_Y + oy + 6, "ENDLESS", c_white);
    if (!fm && s_best_end[f]) {
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_best_end[f]);
        lbl(SCR_W - 34 - mf_width(&MF_LABEL, buf, 1), ENDLESS_Y + oy + 6, buf, shade(fc[4], 100));
    }

    // all songs
    int shake = s_shake_lock > 0 ? (int)(fsin(now / 20.0f) * 4) : 0;
    for (int i = 0; i < N_SONGS; i++) {
        int y = ROWS_Y + i * ROW_H + oy;
        if (y > SCR_H || y + ROW_H < 0) {
            continue;
        }
        bool open = unlocked(i);
        const uint8_t *c0 = SONGS[i].col[0], *c1 = SONGS[i].col[2];
        gfx_fill_rect(6, y, SCR_W - 12, ROW_H - 6, open ? mix(c1, c0, 1, 3) : rgb(40, 40, 50));
        gfx_fill_rect(6, y, 5, ROW_H - 6, open ? shade(SONGS[i].col[4], 100) : rgb(80, 80, 90));
        if (i == f) {
            gfx_frame_rect(6, y, SCR_W - 12, ROW_H - 6, 1, c_white);
        }
        snprintf(buf, sizeof(buf), "%d", i + 1);
        gfx_text(16, y + 8, buf, 1, c_dim);
        gfx_text(30 + (open ? 0 : shake), y + 8, SONGS[i].name, 1, open ? c_white : rgb(130, 130, 140));
        if (open) {
            draw_stars_row(36, y + 34, s_stars[i], shade(SONGS[i].col[4], 100), rgb(90, 90, 110));
            if (s_best[i]) {
                snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_best[i]);
                gfx_text(SCR_W - 14 - gfx_text_width(buf, 1), y + 30, buf, 1, c_dim);
            }
        } else {
            // a lock
            int lx = SCR_W - 30;
            gfx_ring(lx, y + 22, 7, 4, rgb(150, 150, 160));
            gfx_fill_rect(lx - 9, y + 24, 18, 14, rgb(150, 150, 160));
            gfx_text(30, y + 30, "STAR THE SONG BEFORE", 1, rgb(110, 110, 125));
        }
    }

    // MY SONGS: RANDOM, then the MIDI files (or how to add them)
    int my = MY_Y + oy;
    if (my < SCR_H && my + MY_H > 0) {
        gfx_fill_rect(6, my + 8, SCR_W - 12, 2, rgb(255, 255, 255));
        gfx_text(10, my + 16, "MY SONGS", 2, c_white);
    }
    int ry = RAND_Y + oy;
    if (ry < SCR_H && ry + ROW_H > 0) {
        bool any = s_nmidi > 0;
        for (int k = 0; k < 4; k++) {
            gfx_fill_rect(6 + k * (SCR_W - 12) / 4, ry, (SCR_W - 12) / 4 + 1, ROW_H - 6,
                          any ? hsv((int)(now / 12) + k * 70, 150, 150) : rgb(40, 40, 50));
        }
        gfx_frame_rect(6, ry, SCR_W - 12, ROW_H - 6, 1, c_white);
        // a die
        int dx = SCR_W - 40, dy = ry + 10;
        gfx_fill_rect(dx, dy, 28, 28, rgb(250, 250, 255));
        static const int8_t PIP[5][2] = {{6, 6}, {20, 6}, {13, 13}, {6, 20}, {20, 20}};
        for (int k = 0; k < 5; k++) {
            gfx_fill_circle(dx + PIP[k][0] + 1, dy + PIP[k][1] + 1, 2, rgb(30, 30, 40));
        }
        gfx_text(14, ry + 10, "RANDOM", 2, c_white);
        gfx_text(14, ry + 32, any ? "A NEW PICK EACH TIME" : "NO MIDI FILES YET", 1, c_white);
    }
    if (s_nmidi == 0) {
        int hy = FILES_Y + oy;
        if (hy < SCR_H && hy + ROW_H > 0) {
            gfx_fill_rect(6, hy, SCR_W - 12, ROW_H - 6, rgb(30, 32, 48));
            gfx_text_center_in(6, SCR_W - 12, hy + 6, "UPLOAD MIDI FILES", 1, c_white);
            gfx_text_center_in(6, SCR_W - 12, hy + 20, "ON THE WEB PAGE:", 1, c_white);
            gfx_text_center_in(6, SCR_W - 12, hy + 34, "SETUP > WIFI", 1, shade(fc[4], 100));
        }
    }
    for (int i = 0; i < s_nmidi; i++) {
        int y = FILES_Y + i * ROW_H + oy;
        if (y > SCR_H || y + ROW_H < 0) {
            continue;
        }
        const uint8_t (*mc)[3] = feat_col(N_SONGS + i);
        gfx_fill_rect(6, y, SCR_W - 12, ROW_H - 6, mix(mc[2], mc[0], 1, 3));
        gfx_fill_rect(6, y, 5, ROW_H - 6, shade(mc[4], 100));
        if (N_SONGS + i == f) {
            gfx_frame_rect(6, y, SCR_W - 12, ROW_H - 6, 1, c_white);
        }
        char label[MIDI_NAME];
        midi_label(i, label, sizeof(label));
        if ((int)strlen(label) > 22) {
            label[22] = 0;
        }
        gfx_text(16, y + 8, label, 1, s_mbad[i] ? rgb(150, 150, 160) : c_white);
        if (s_mbad[i]) {
            gfx_text(16, y + 30, "CANNOT PLAY", 1, rgb(255, 140, 140));
        } else {
            draw_stars_row(36, y + 34, REC_STARS(s_mrec[i]), shade(mc[4], 100), rgb(90, 90, 110));
        }
        uint32_t best = REC_BEST(s_mrec[i]);
        if (best) {
            snprintf(buf, sizeof(buf), "%lu", (unsigned long)best);
            gfx_text(SCR_W - 14 - gfx_text_width(buf, 1), y + 30, buf, 1, c_dim);
        }
    }
    if (!s_data_ok) {
        gfx_text_center(8, "SONG DATA ERROR", 1, rgb(255, 80, 80));
    }
    if (now < s_msg_until) {
        gfx_fill_rect(0, 290, SCR_W, 40, rgb(150, 30, 40));
        gfx_text_center(296, "MIDI FILE", 1, c_white);
        gfx_text_center(310, s_msg, 1, c_white);
    }
}
#endif

static void tiles_render(int64_t now)
{
    if (s_state == ST_LIST) {
        draw_list(now);
    } else if (s_state == ST_LOAD) {
        draw_list(now);
        gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
#if BOARD_BAR_SCREEN
        gfx_fill_rect(10, 280, SCR_W - 20, 60, rgb(20, 22, 40));
        gfx_frame_rect(10, 280, SCR_W - 20, 60, 2, rgb(255, 255, 255));
        gfx_text_center(296, "LOADING...", 2, c_white);
        char label[MIDI_NAME];
        if (s_load_file >= 0 && s_load_file < s_nmidi) {
            midi_label(s_load_file, label, sizeof(label));
            if ((int)strlen(label) > 25) {
                label[25] = 0;
            }
            gfx_text_center(320, label, 1, c_dim);
        }
#elif BOARD_ROUND
        // (the round layout: a round box in the middle, the smooth fonts)
        ui_rbox(SCR_W / 8, LOAD_Y, SCR_W * 3 / 4, SCR_H * 16 / 100, SCR_H * 4 / 100, rgb(20, 22, 40),
                rgb(255, 255, 255), 2);
        ui_text_c(&KF_BIG, SCR_W / 2, LOAD_Y + SCR_H * 7 / 100, "LOADING...", c_white);
        char label[MIDI_NAME];
        if (s_load_file >= 0 && s_load_file < s_nmidi) {
            midi_label(s_load_file, label, sizeof(label));
            ui_text_c(&KF_LABEL, SCR_W / 2, LOAD_Y + SCR_H * 125 / 1000, label, c_dim);
        }
#else
        gfx_fill_rect(10, LOAD_Y, SCR_W - 20, 60, rgb(20, 22, 40));
        gfx_frame_rect(10, LOAD_Y, SCR_W - 20, 60, 2, rgb(255, 255, 255));
        gfx_text_center(LOAD_Y + 16, "LOADING...", 2, c_white);
        char label[MIDI_NAME];
        if (s_load_file >= 0 && s_load_file < s_nmidi) {
            midi_label(s_load_file, label, sizeof(label));
            if ((int)strlen(label) > 36) {
                label[36] = 0;
            }
            gfx_text_center(LOAD_Y + 40, label, 1, c_dim);
        }
#endif
        s_load_drawn = true;
    } else {
        draw_play(now);
    }
}

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void tli_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void tli_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        tli_row(y, l, r, c, al);
    }
}
// THE ICON: the dark piano tiles come down the four lanes; each one that reaches the gold line is tapped: it lights
// up, a ring goes out and a note jumps up. A loop of 2 s (the four tiles of the pattern pass once).
static void tiles_icon(int x, int y, int s)
{
    static const int8_t LANE[4] = {1, 3, 0, 2};
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f);
    const float TH = 30, LINE = 80;  // (the height of a tile, the tap line)
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(52, 36, 110), rgb(24, 18, 60));
    for (int c = 1; c < 4; c++) {
        tfd_rect(x + (int)(c * 25 * u), y, (int)(u + 0.5f), s, rgb(120, 100, 200), 160);
    }
    tfd_rect(x, y + (int)(LINE * u), s, (int)(1.6f * u + 0.5f), rgb(250, 200, 70), 220);
    // the tiles: the pattern (one tile each 25 units) goes down 100 units in 2 s
    for (int k = 0; k < 4; k++) {
        float top = fmodf(p * 50 + k * 25, 100) - TH;
        float bottom = top + TH;
        float lx = x + (LANE[k] * 25 + 2) * u, tw = 21 * u;
        bool hit = bottom >= LINE;
        float f = hit ? (bottom - LINE) / (100 - LINE) : 0;  // (0..1 after the tap)
        if (!hit) {
            tfd_rrect((int)lx, (int)(y + top * u), (int)tw, (int)(TH * u), (int)(3 * u), rgb(170, 160, 240), 256);
            tfd_rrect((int)(lx + 1.2f * u), (int)(y + top * u + 1.2f * u), (int)(tw - 2.4f * u),
                      (int)(TH * u - 2.4f * u), (int)(2.4f * u), rgb(16, 16, 40), 256);
            tfd_rrect((int)(lx + 3 * u), (int)(y + (top + 3) * u), (int)(tw - 6 * u), (int)(5 * u), (int)(2 * u),
                      rgb(52, 52, 104), 256);
        } else {
            // the tapped tile: gold and lighter as it goes; the ring and the note
            int a = f < 0.4f ? 256 : (int)(256 * (1 - (f - 0.4f) / 0.6f));
            float sh = f * 3 * u;
            tfd_rrect((int)(lx + sh), (int)(y + top * u + sh), (int)(tw - 2 * sh), (int)(TH * u - 2 * sh), (int)(3 * u),
                      rgb(255, 206, 70), a);
            tfd_rrect((int)(lx + 3 * u + sh), (int)(y + (top + 3) * u + sh), (int)(tw - 6 * u - 2 * sh), (int)(6 * u),
                      (int)(2 * u), rgb(255, 250, 210), a);
            float rx = lx + tw / 2, ry = y + LINE * u;
            for (int d = 0; d < 10; d++) {
                float an = d * 0.628f;
                tfd_disc(rx + fcos(an) * (4 + f * 16) * u, ry + fsin(an) * (2 + f * 8) * u, 1.1f * u,
                         rgb(255, 220, 110), a);
            }
            float ny = y + (LINE - 12 - f * 24) * u, nx = rx + 5 * u;
            tli_oval(nx, ny, 3.6f * u, 2.8f * u, rgb(255, 130, 180), a);
            tfd_rect((int)(nx + 2.4f * u), (int)(ny - 11 * u), (int)(1.5f * u + 0.5f), (int)(11 * u),
                     rgb(255, 130, 180), a);
            tfd_rect((int)(nx + 2.4f * u), (int)(ny - 11 * u), (int)(5 * u), (int)(2.2f * u), rgb(255, 130, 180), a);
        }
    }
    tfd_noclip();
}

const app_t app_tiles = {
        .name = "TILES",
        .landscape = false,     // the CoreS3 too: the tiles fall down a tall field
        .round = APP_ROUND_HI,  // the round frame of the panel: the columns in the middle of the circle
        .needs = 0,
        .init = tiles_init,
        .enter = tiles_enter,
        .leave = tiles_leave,
        .input = tiles_input,
        .update = tiles_update,
        .render = tiles_render,
        .draw_icon = tiles_icon,
};
