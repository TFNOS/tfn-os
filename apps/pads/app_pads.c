// PADS: chord pads with an arpeggiator, a bass and a drum beat, and an 8-bar
// chord sequencer, on the landscape screen (640 x 172, or 320 x 240 on the CoreS3).
//
// - 8 pads = 8 chords of the key: you cannot play a wrong chord. Hold a pad: that chord
//   plays at once (also while the sequence plays).
// - Multi-touch: each finger works alone, so you can hold a chord, change its colour and
//   move a slider at the same time. The app reads all the touch points in each frame
//   (input_points) and follows each finger from its touch to its release.
// - COLOUR strip (5 buttons): SUS2, SUS4, TRIAD, 7TH, 9TH. It stays where you set it.
// - 4 sliders that only touch changes: CUTOFF (the filter), RANGE (arpeggio octaves; low =
//   8th notes), GATE (arpeggio note length), MIX (pad <-> arpeggio). Drag up or down.
// - The button column: MENU, PLAY / STOP, REC, FILL (a drum fill, then a crash).
// - REC: a NEW TAKE: the sequence is cleared, 4 clicks count in, then what you play goes into
//   the bars (each beat gets the chord and the colour that you hold). When the loop has chords,
//   the first tap only asks (REC says AGAIN) and a second tap within 2.5 s starts the new take.
//   A tap while it records stops the recording. A hold on REC (0.45 s) = OVERDUB: record over
//   the take.
// - THE THUMB: the pads, the colours and the sliders act at the first
//   point of a finger (an instrument). The buttons act when the finger comes off the glass, at
//   the mean point of the touch, and a dead band of 4-6 px lies between two buttons.
// - The MENU: the MENU button, or a drag down from the top strip. It has the bars (tap a bar,
//   then its chord in the picker; '-' = an empty bar, DONE = back to the buttons), ARP, BEAT,
//   BPM, KEY, LEN (the loop length), TILT (the tilt control: left/right = colour, forward/back
//   = cutoff, shake = fill; ON by default since 1.0.33; a colour finger wins while it is down,
//   and the tilt sets the colour only when it goes into another zone), CLEAR (two taps) and
//   EXPORT. Tap CLOSE at the bottom to go back.
// - EXPORT: records one loop from bar 1 into a WAV and a MIDI file (web page).
// - The Watcher shows the CoreS3 frame zoomed, and only a circle of it: its layout keeps all
//   the targets in the circle.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/export.h"
#include "tfn/gfx.h"
#include "tfn/mfont.h"
#include "jingle/jingle.h"

// The opening of PADS (each game has its own opening): a warm C major pad swells under a rising
// arpeggio that ends on a bell, about 1.2 s.
static const tune_note_t PADS_OPEN[] = {
        JN(0, 1150, J_C3, JHOLD(W_SINE), 46), JN(0, 1150, J_C4, JHOLD(W_TRI), 24), JN(0, 1150, J_E4, JHOLD(W_TRI), 20),
        JN(0, 1150, J_G4, JHOLD(W_TRI), 20),  JN(0, 130, J_C5, W_PULSE, 16),       JN(150, 130, J_E5, W_PULSE, 16),
        JN(300, 130, J_G5, W_PULSE, 16),      JN(450, 130, J_B5, W_PULSE, 16),     JN(600, 600, J_C6, JHOLD(W_TRI), 26),
};
#include "tfn/board.h"
#include "tfn/imu.h"
#include "tfn/input.h"
#include "tfn/music.h"
#include "tfn/settings.h"
#include "tfn/storage.h"
#include "tfn/wifi.h"

#if BOARD_BAR_SCREEN
#define SCR_W   640
#define SCR_H   172
#define HDR_H   16   // the top strip (the state line): a drag down opens the menu
#define HDR_X   4    // the left end of its text
#define HDR_W   534  // its width (the button column is at its right)
#define PAD_X0  4
#define PAD_W   78
#define PAD_H   74
#define PAD_GAP 4
#define PAD_Y0  18
#define COL_X   336  // the colour strip: chips of 39 x 40 (+2 above and below: 5.2 x 5.6 mm)
#define COL_Y   18
#define COL_W   39
#define COL_H   40
#define SL_X    336  // the sliders
#define SL_Y    62
#define SL_W    46
#define SL_STEP 49
#define SL_H    110
// the button column: MENU, PLAY, REC, FILL (x, y, w, h); 4 px dead bands between them (100 x 40 = 13.3 x 5.3 mm)
static const int16_t BTN_R[4][4] = {{538, 0, 100, 40}, {538, 44, 100, 40}, {538, 88, 100, 40}, {538, 132, 100, 40}};
#define BTN_COL_X 536  // a finger that comes down at the right of this is a button finger
// the menu: the bars in one row (40 x 48 zones = 5.3 x 6.4 mm), the help at their right
#define TL_X     2
#define TL_Y     2
#define TL_W     36
#define TL_H     44
#define TL_STEP  40
#define TL_ROW   8
#define TL_RSTEP 48
#define HELP_X   334
// the chord picker (in place of the buttons while a bar is selected): 10 chips of 63 x 44 px
#define CP_X     4
#define CP_Y     50
#define CP_W     59
#define CP_H     44
#define CP_STEP  63
#define CP_ROW   10
#define CP_RSTEP 48
#define MB_X     6  // the menu buttons: one row of 9
#define MB_Y     50
#define MB_W     66
#define MB_STEP  70
#define MB_H     44
#define MB_ROW   9
#define MB_RSTEP 48
#define ST_Y     98   // the status / help lines
#define HANDLE_Y 132  // CLOSE (40 px = 5.3 mm)
#define CLOSE_Y  130  // its zone
#elif BOARD_UI_TABLET
// Tab5 (640 x 360, 0.17 mm a px): the layout of the CoreS3, made big. At the left: the pads (2 rows of 4), the colour
// strip and the 4 sliders; at the right: the button column. The text is bigger (BIG_TS).
#define SCR_W     640
#define SCR_H     360
#define HDR_H     16
#define HDR_X     4
#define HDR_W     490
#define PAD_X0    2  // pads of 118 x 90 (20 x 15 mm)
#define PAD_W     118
#define PAD_H     90
#define PAD_GAP   4
#define PAD_Y0    20
#define COL_X     0  // chips of 98 x 52
#define COL_Y     210
#define COL_W     98
#define COL_H     52
#define SL_X      0  // sliders of 120 x 90
#define SL_Y      268
#define SL_W      120
#define SL_STEP   122
#define SL_H      90
// MENU 144 x 62, PLAY / REC / FILL 144 x 88 (24 x 15 mm); 8 px dead bands
static const int16_t BTN_R[4][4] = {{494, 0, 144, 62}, {494, 70, 144, 88}, {494, 166, 144, 88}, {494, 262, 144, 92}};
#define BTN_COL_X 492
#define TL_X      4  // the bars: 2 rows of 4 (158 x 66 zones)
#define TL_Y      4
#define TL_W      150
#define TL_H      60
#define TL_STEP   158
#define TL_ROW    4
#define TL_RSTEP  66
#define CP_X      4  // the picker and the buttons: 2 rows of 5 (127 x 78 zones)
#define CP_Y      142
#define CP_W      120
#define CP_H      70
#define CP_STEP   127
#define CP_ROW    5
#define CP_RSTEP  78
#define MB_X      4
#define MB_Y      142
#define MB_W      120
#define MB_STEP   127
#define MB_H      70
#define MB_ROW    5
#define MB_RSTEP  78
#define ST_Y      300
#define HANDLE_Y  314
#define CLOSE_Y   296  // CLOSE: 64 px (11 mm), with the status line in it
#define BIG_TS    3    // the size of the big text (the pads, the chips, the buttons, the menu values)
#elif BOARD_ROUND
// THE ROUND LAYOUT (APP_ROUND_HI: the 466 frame of the AMOLED-1.75C, the 412 frame of the Watcher). All sizes come
// from gfx_w (pads_layout()). The state line is in the top cap; the 8 pads in two rows in the wide middle (each row
// follows the chord of the circle); the colour strip; a row of PLAY, the 4 sliders and REC; MENU and FILL in the
// bottom cap. The menu: the bars in two rows, the picker or the menu buttons in two rows, the status line, and CLOSE
// in the bottom cap. The text is in the smooth fonts (the gfx_text names below go to the Rubik fonts).
typedef struct {
    int pad_x[2], pad_w[2], pad_y, pad_h, pad_gap;
    int hdr_h, col_x, col_y, col_w, col_h, sl_x, sl_y, sl_w, sl_step, sl_h;
    int tl_x, tl_y, tl_w, tl_h, tl_step, tl_rstep;
    int cp_x, cp_y, cp_w, cp_h, cp_step, cp_rstep;
    int st_y, handle_y, close_y;
} pdl_t;
static pdl_t s_L;
static int16_t BTN_R[4][4];
#define SCR_W    gfx_w
#define SCR_H    gfx_h
#define HDR_H    s_L.hdr_h
#define HDR_X    0
#define HDR_W    gfx_w
#define PAD_GAP  s_L.pad_gap
#define COL_X    s_L.col_x
#define COL_Y    s_L.col_y
#define COL_W    s_L.col_w
#define COL_H    s_L.col_h
#define SL_X     s_L.sl_x
#define SL_Y     s_L.sl_y
#define SL_W     s_L.sl_w
#define SL_STEP  s_L.sl_step
#define SL_H     s_L.sl_h
#define TL_X     s_L.tl_x
#define TL_Y     s_L.tl_y
#define TL_W     s_L.tl_w
#define TL_H     s_L.tl_h
#define TL_STEP  s_L.tl_step
#define TL_ROW   4
#define TL_RSTEP s_L.tl_rstep
#define CP_X     s_L.cp_x
#define CP_Y     s_L.cp_y
#define CP_W     s_L.cp_w
#define CP_H     s_L.cp_h
#define CP_STEP  s_L.cp_step
#define CP_ROW   5
#define CP_RSTEP s_L.cp_rstep
#define MB_X     CP_X
#define MB_Y     CP_Y
#define MB_W     CP_W
#define MB_STEP  CP_STEP
#define MB_H     CP_H
#define MB_ROW   CP_ROW
#define MB_RSTEP CP_RSTEP
#define ST_Y     s_L.st_y
#define HANDLE_Y s_L.handle_y
#define CLOSE_Y  s_L.close_y
#include "tfn/uikit.h"
// the size of the pixel font -> a Rubik face of about the same size in the round frame (it is about 1.5 x the CoreS3)
static const kfont_t *rnd_font(int sc)
{
    return sc <= 1 ? &KF_NAME : sc == 2 ? &KF_BIG : &KF_TITLE;
}
static int rnd_text_width(const char *s, int sc)
{
    return ui_text_w(rnd_font(sc), s);
}
// the text in the box of the pixel text of this size (y = its top): the baseline in the middle of that box
static void rnd_text_in(int cx, int y, const char *s, int sc, uint16_t c)
{
    const kfont_t *f = rnd_font(sc);
    ui_text_c(f, cx, y + (7 * sc + f->asc) / 2, s, c);
}
static void rnd_text(int x, int y, const char *s, int sc, uint16_t c)
{
    rnd_text_in(x + rnd_text_width(s, sc) / 2, y, s, sc, c);
}
#define gfx_text_width(s, sc)                 rnd_text_width(s, sc)
#define gfx_text(x, y, s, sc, c)              rnd_text(x, y, s, sc, c)
#define gfx_text_center_in(x, w, y, s, sc, c) rnd_text_in((x) + (w) / 2, y, s, sc, c)
#define gfx_text_center(y, s, sc, c)          rnd_text_in(gfx_w / 2, y, s, sc, c)
#else
// CoreS3 (320 x 240; the AMOLED shows it x 1.4: 0.111 mm a px, so 42 px = 4.6 mm)
#define SCR_W     320
#define SCR_H     240
#define HDR_H     16
#define HDR_X     4
#define HDR_W     222
#define PAD_X0    2
#define PAD_W     53
#define PAD_H     52
#define PAD_GAP   2
#define PAD_Y0    18
#define COL_X     0  // chips of 44 x 44 (+2: AMOLED 4.9 x 5.3 mm)
#define COL_Y     128
#define COL_W     44
#define COL_H     44
#define SL_X      0
#define SL_Y      176
#define SL_W      53
#define SL_STEP   55
#define SL_H      64
// MENU 92 x 44, PLAY / REC / FILL 92 x 54 (AMOLED 10.2 x 6.0 mm); 6 px dead bands
static const int16_t BTN_R[4][4] = {{226, 0, 92, 44}, {226, 50, 92, 54}, {226, 110, 92, 54}, {226, 170, 92, 54}};
#define BTN_COL_X 224
#define TL_X      0  // the bars: 2 rows of 4 (80 x 44 zones = AMOLED 8.9 x 4.9 mm)
#define TL_Y      2
#define TL_W      76
#define TL_H      40
#define TL_STEP   80
#define TL_ROW    4
#define TL_RSTEP  44
#define CP_X      2  // the picker and the buttons: 2 rows of 5 (64 x 54 zones = AMOLED 7.1 x 6.0 mm)
#define CP_Y      92
#define CP_W      60
#define CP_H      50
#define CP_STEP   64
#define CP_ROW    5
#define CP_RSTEP  54
#define MB_X      2
#define MB_Y      92
#define MB_W      60
#define MB_STEP   64
#define MB_H      50
#define MB_ROW    5
#define MB_RSTEP  54
#define ST_Y      199
#define HANDLE_Y  212
#define CLOSE_Y   198  // CLOSE: 42 px (AMOLED 4.7 mm), with the status line in it
#endif
enum {
    B_MENU,
    B_PLAY,
    B_REC,
    B_FILL,
    N_BTN
};
#define PICK_DONE  (MUSIC_CHORDS + 1)  // the picker: the chords, '-' (an empty bar), DONE
#define REC_ARM_MS 2500                // REC asks again: the second tap must come in this time

#define N_PART      40
#define MIDI_EVENTS 6000
#define MATCH_PX    90   // a point this near to a finger of the frame before is the same finger
#define REC_HOLD_MS 450  // a hold on REC this long = overdub
#define OPEN_DRAG   22   // a drag down from the top strip this long opens the menu
#define FINGERS     INPUT_MAX_POINTS

enum {
    SL_CUT,
    SL_RANGE,
    SL_GATE,
    SL_MIX,
    N_SL
};
enum {
    M_ARP,
    M_BEAT,
    M_BPM_DN,
    M_BPM_UP,
    M_KEY,
    M_LEN,
    M_TILT,
    M_CLEAR,
    M_EXPORT,
    N_MB
};
enum {
    EXP_NONE,
    EXP_RUN,
    EXP_SAVE,
    EXP_DONE,
    EXP_FAIL
};
// what a finger holds
enum {
    F_FREE,
    F_PAD,
    F_COLOR,
    F_SLIDER,
    F_BTN,
    F_HDR,
    F_DEAD
};

typedef struct {
    float x, y, vy, life;
    uint16_t c;
} part_t;
typedef struct {
    uint8_t what;
    int8_t idx;
    int16_t x, y, x0, y0;
    int v0;          // a slider: its value at the touch
    int64_t t0;      // the time of the touch (the newest pad finger is the live chord)
    bool fired;      // REC: the hold already acted; the top strip: the menu opened
    int32_t sx, sy;  // a button finger: the sum of its points after the first one (the first point is
    int16_t n;       // often the edge of the finger); the mean point acts at the lift
} finger_t;

static finger_t s_fing[FINGERS];
static bool s_block;         // ignore the touch points until no finger is on the panel
static bool s_rec;           // REC is on
static bool s_overdub;       // this recording keeps the take
static int s_rec_cell = -1;  // the beat cell that REC wrote last
static int s_rec_live = -1;  // the live chord that REC saw last
static int s_rec_color = 99;
static int64_t s_start_at;  // a playback start that waits (after a stop): this time, else 0
static int s_start_count;   // the count-in for that start
static bool s_tilt;         // the tilt controls the colour and the cutoff
static int s_tzone = -1;    // the colour zone of the tilt (0..4; -1 = not read yet)
static float s_tx, s_ty;
static bool s_menu;          // the menu is open (the target of the animation)
static float s_menu_k;       // 0 = closed .. 1 = open
static int s_sel_slot = -1;  // menu: the bar that the chord picker fills
static int64_t s_clear_at;   // menu: CLEAR waits for its second tap until this time
static int64_t s_rec_arm;    // REC waits for its second tap (a new take over a loop with chords) until this time
static uint32_t s_seen_notes, s_seen_beats;
static float s_beat_flash, s_fill_flash;
static int64_t s_last, s_last_fill, s_now;
static part_t s_part[N_PART];
static uint16_t c_text, c_dim, c_accent;

// export
static int s_exp;
static int16_t *s_exp_buf;
static uint32_t s_exp_len;
static midi_t s_exp_midi;
static char s_exp_name[48];
static char s_exp_msg[48];
static int64_t s_exp_at;

static volatile uint8_t *const SLIDER_VAL[N_SL] = {&g_music.bright, &g_music.range, &g_music.gate, &g_music.mix};
static const char *const SLIDER_NAME[N_SL] = {"CUTOFF", "RANGE", "GATE", "MIX"};
static const char *const COLOR_NAME[5] = {"SUS2", "SUS4", "TRIAD", "7TH", "9TH"};
static const uint8_t LENS[5] = {0, 1, 2, 4, 8};

// ---------------------------------------------------------------- helpers

static uint16_t pad_color(int i, int v)
{
    return hsv(i * 45, 170, v < 0 ? 0 : v > 255 ? 255 : v);
}

// The small text: the anti-aliased MF_SMALL face (capitals of about 9 px), y is the top as for the 7 px pixel font
// (the app has no size-1 pixel text). tiny: MF_TINY, for lines 10 px apart.
#if BOARD_ROUND
#define SM_F MF_LABEL  // (the round frame: a bigger face; y is still the top)
#define SM_B 13
#else
#define SM_F MF_SMALL
#define SM_B 9
#endif
static void sm(int x, int y, const char *s, uint16_t c)
{
    mf_text(&SM_F, x, y + SM_B, s, c, 255, 0);
}

static void sm_in(int x, int w, int y, const char *s, uint16_t c)
{
    mf_text_c(&SM_F, x + w / 2, y + SM_B, s, c, 255, 0);
}

static void tiny(int x, int y, const char *s, uint16_t c)
{
    mf_text(&MF_TINY, x, y + 8, s, c, 255, 0);
}

static bool in_rect(int x, int y, int rx, int ry, int rw, int rh)
{
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

// the box of pad i
static void pad_box(int i, int *x, int *y, int *w, int *h)
{
#if BOARD_ROUND
    int r = i / 4;
    *w = s_L.pad_w[r];
    *h = s_L.pad_h;
    *x = s_L.pad_x[r] + (i % 4) * (*w + PAD_GAP);
    *y = s_L.pad_y + r * (*h + PAD_GAP);
#else
    *w = PAD_W;
    *h = PAD_H;
    *x = PAD_X0 + (i % 4) * (PAD_W + PAD_GAP);
    *y = PAD_Y0 + (i / 4) * (PAD_H + PAD_GAP);
#endif
}

static int pad_at(int x, int y)
{
#if BOARD_ROUND
    // the zone of a pad: the pad and half of the gap round it
    for (int i = 0; i < 8; i++) {
        int px, py, pw, ph;
        pad_box(i, &px, &py, &pw, &ph);
        if (in_rect(x, y, px - PAD_GAP / 2, py - PAD_GAP / 2, pw + PAD_GAP, ph + PAD_GAP)) {
            return i;
        }
    }
    return -1;
#else
    if (x < PAD_X0 || x >= PAD_X0 + 4 * (PAD_W + PAD_GAP) || y < PAD_Y0) {
        return -1;
    }
    int c = (x - PAD_X0) / (PAD_W + PAD_GAP);
    int r = (y - PAD_Y0) / (PAD_H + PAD_GAP);
    if (r > 1) {
        return -1;
    }
    return r * 4 + c;
#endif
}

static int color_at(int x, int y)
{
    if (y < COL_Y - 2 || y >= COL_Y + COL_H + 2 || x < COL_X) {
        return -1;
    }
    int i = (x - COL_X) / COL_W;
    return i < 5 ? i : -1;
}

static int slider_at(int x, int y)
{
    if (y < SL_Y - 2 || y >= SL_Y + SL_H + 2 || x < SL_X) {
        return -1;
    }
    int i = (x - SL_X) / SL_STEP;
    return i < N_SL ? i : -1;
}

static int loop_cells(void)
{
    return music_loop_bars() * MUSIC_BEATS;
}

// the chord that sounds on a cell: its own, or the one before it in the loop
static int cell_chord(int cell)
{
    int n = loop_cells();
    if (cell >= n) {
        return g_music.prog[cell];
    }
    for (int k = 0; k < n; k++) {
        int i = (cell - k + n) % n;
        if (g_music.prog[i] >= 0) {
            return g_music.prog[i];
        }
    }
    return -1;
}

static void spawn(float x, float y, uint16_t c)
{
    for (int i = 0; i < N_PART; i++) {
        if (s_part[i].life <= 0) {
            s_part[i] = (part_t){x + (float)(esp_random() % 40) - 20, y, -40.0f - (float)(esp_random() % 50), 1.0f, c};
            return;
        }
    }
}

// ---------------------------------------------------------------- the saved state

// Progression in NVS: 4 words of 8 cells (a nibble each, 0xF = empty), the cell colours in 4
// words (a nibble each: colour + 2, 0xF = none), and packed settings.
// Before the beat cells there was one word "pads_prog" with one chord for each bar.
#define NVS_MISSING 0xEEEEEEEEu  // 0xE is never a chord
#define SET2_DEF    (140u | (128u << 8) | (200u << 16) | (128u << 24))

static void load_state(void)
{
    static const char *const KEYS[4] = {"pads_p0", "pads_p1", "pads_p2", "pads_p3"};
    static const char *const CKEYS[4] = {"pads_c0", "pads_c1", "pads_c2", "pads_c3"};
    if (store_get(KEYS[0], NVS_MISSING) == NVS_MISSING) {
        uint32_t p = store_get("pads_prog", 0xFFFF3540);  // I V vi IV
        for (int b = 0; b < MUSIC_SLOTS; b++) {
            int v = (int)((p >> (4 * b)) & 0xF);
            for (int k = 0; k < MUSIC_BEATS; k++) {
                g_music.prog[b * MUSIC_BEATS + k] = (int8_t)(k == 0 && v < MUSIC_CHORDS ? v : -1);
            }
        }
    } else {
        for (int w = 0; w < 4; w++) {
            uint32_t p = store_get(KEYS[w], 0xFFFFFFFF);
            for (int i = 0; i < 8; i++) {
                int v = (int)((p >> (4 * i)) & 0xF);
                g_music.prog[w * 8 + i] = (int8_t)(v < MUSIC_CHORDS ? v : -1);
            }
        }
    }
    for (int w = 0; w < 4; w++) {
        uint32_t p = store_get(CKEYS[w], 0xFFFFFFFF);
        for (int i = 0; i < 8; i++) {
            int v = (int)((p >> (4 * i)) & 0xF);
            g_music.pcolor[w * 8 + i] = (int8_t)(v <= 4 ? v - 2 : MUSIC_COLOR_NONE);
        }
    }
    uint32_t s = store_get("pads_set", 0);
    if (s) {
        g_music.bpm = (uint8_t)(s & 0xFF);
        g_music.key = (uint8_t)((s >> 8) & 0xF);
        g_music.arp_mode = (uint8_t)((s >> 12) & 0xF);
        g_music.beat = (uint8_t)((s >> 16) & 0xF);
    } else {
        g_music.bpm = 110;
        g_music.beat = BEAT_POP;
    }
    if (g_music.arp_mode >= ARP_MODES) {
        g_music.arp_mode = 0;
    }
    if (g_music.beat >= BEAT_MODES) {
        g_music.beat = 0;
    }
    if (g_music.key >= 12) {
        g_music.key = 0;
    }
    if (g_music.bpm < 60 || g_music.bpm > 180) {
        g_music.bpm = 110;
    }
    uint32_t s2 = store_get("pads_set2", SET2_DEF);
    g_music.bright = (uint8_t)(s2 & 0xFF);
    g_music.range = (uint8_t)((s2 >> 8) & 0xFF);
    g_music.gate = (uint8_t)((s2 >> 16) & 0xFF);
    g_music.mix = (uint8_t)((s2 >> 24) & 0xFF);
    uint32_t s3 = store_get("pads_set3", (2u << 16) | (1u << 8));  // the default: AUTO length, TILT ON, TRIAD
    g_music.loop_bars = (uint8_t)(s3 & 0xFF);
    if (g_music.loop_bars > MUSIC_SLOTS) {
        g_music.loop_bars = 0;
    }
    s_tilt = (s3 >> 8) & 1;
    int8_t col = (int8_t)(((s3 >> 16) & 0xFF) - 2);
    g_music.color = col >= -2 && col <= 2 ? col : 0;
}

static void save_state(void)
{
    static const char *const KEYS[4] = {"pads_p0", "pads_p1", "pads_p2", "pads_p3"};
    static const char *const CKEYS[4] = {"pads_c0", "pads_c1", "pads_c2", "pads_c3"};
    for (int w = 0; w < 4; w++) {
        uint32_t p = 0, c = 0;
        for (int i = 0; i < 8; i++) {
            int v = g_music.prog[w * 8 + i];
            p |= (uint32_t)(v < 0 ? 0xF : v) << (4 * i);
            int k = g_music.pcolor[w * 8 + i];
            c |= (uint32_t)(k >= -2 && k <= 2 ? k + 2 : 0xF) << (4 * i);
        }
        store_set(KEYS[w], p);
        store_set(CKEYS[w], c);
    }
    store_set("pads_set", g_music.bpm | (g_music.key << 8) | (g_music.arp_mode << 12) | ((uint32_t)g_music.beat << 16));
    store_set("pads_set2", g_music.bright | ((uint32_t)g_music.range << 8) | ((uint32_t)g_music.gate << 16) |
                                   ((uint32_t)g_music.mix << 24));
    store_set("pads_set3", g_music.loop_bars | ((uint32_t)s_tilt << 8) | ((uint32_t)(g_music.color + 2) << 16));
}

// ---------------------------------------------------------------- export

static void export_free(void)
{
    free(s_exp_buf);
    s_exp_buf = NULL;
    midi_end(&s_exp_midi);
}

static void export_fail(const char *msg, int64_t now)
{
    snprintf(s_exp_msg, sizeof(s_exp_msg), "%s", msg);
    s_exp = EXP_FAIL;
    s_exp_at = now;
    sfx_play(SFX_BUMP);
}

static void export_start(int64_t now)
{
    if (audio_muted()) {
        export_fail("TURN THE SOUND ON FIRST", now);
        return;
    }
    if (!storage_ok()) {
        export_fail("NO FILE STORAGE", now);
        return;
    }
    int p = export_progress();
    if (p >= 0 && p < 100) {
        export_fail("A SAVE RUNS NOW, WAIT", now);
        return;
    }
    s_exp_len = music_loop_samples();
    s_exp_buf = heap_caps_malloc(s_exp_len * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (!s_exp_buf || !midi_begin(&s_exp_midi, MIDI_EVENTS)) {
        export_free();
        export_fail("NOT ENOUGH MEMORY", now);
        return;
    }
    music_export(s_exp_buf, s_exp_len, &s_exp_midi);
    s_rec = false;
    s_start_at = 0;
    g_music.playing = true;  // from stopped: bar 1 starts now
    s_exp = EXP_RUN;
    sfx_play(SFX_CLICK);
}

static void export_cancel(void)
{
    if (s_exp == EXP_RUN) {
        music_export_cancel();
        export_free();
    }
    s_exp = EXP_NONE;
}

static void export_update(int64_t now)
{
    if (s_exp == EXP_RUN) {
        int st = music_export_state();
        if (st == MEXP_DONE && !audio_capturing()) {
            // stop the music: the flash writes can make the sound jump
            g_music.playing = false;
            music_export_cancel();
            export_next_name("pads", s_exp_name, sizeof(s_exp_name));
            if (export_save_async(s_exp_name, s_exp_buf, s_exp_len, AUDIO_SAMPLE_RATE, &s_exp_midi, g_music.bpm)) {
                s_exp_buf = NULL;  // the save task owns the buffers now
                s_exp = EXP_SAVE;
            } else {
                s_exp_buf = NULL;
                export_fail("COULD NOT SAVE", now);
            }
        } else if (st == MEXP_OFF) {
            export_free();
            s_exp = EXP_NONE;
        }
    } else if (s_exp == EXP_SAVE) {
        int p = export_progress();
        if (p >= 100) {
            s_exp = EXP_DONE;
            s_exp_at = now;
            sfx_play(SFX_POWERUP);
        } else if (p < 0) {
            export_fail("COULD NOT WRITE THE FILE", now);
        }
    } else if ((s_exp == EXP_DONE && now - s_exp_at > 12000) || (s_exp == EXP_FAIL && now - s_exp_at > 3000)) {
        s_exp = EXP_NONE;
    }
}

// ---------------------------------------------------------------- transport and REC

// Start the playback from bar 1 with a count-in. If it plays now, it stops first, and the
// start comes a little later (the audio task must see the stop).
static void start_from_bar1(int count_in)
{
    if (g_music.playing) {
        g_music.playing = false;
        s_start_at = s_now + 30;
        s_start_count = count_in;
    } else {
        // the count shows at once: REC must not write a cell from the old play position
        // before the audio task starts the count-in
        g_music.counting = (int8_t)count_in;
        g_music.count_in = (uint8_t)count_in;
        g_music.playing = true;
        s_start_at = 0;
    }
}

// a NEW TAKE: clear the sequence, keep the loop length (4 bars on AUTO), count in, record
static void rec_new_take(void)
{
    for (int i = 0; i < MUSIC_CELLS; i++) {
        g_music.prog[i] = -1;
        g_music.pcolor[i] = MUSIC_COLOR_NONE;
    }
    if (g_music.loop_bars == 0) {
        g_music.loop_bars = 4;
    }
    s_rec = true;
    s_overdub = false;
    s_rec_cell = -1;
    s_rec_live = -1;
    start_from_bar1(4);
    sfx_play(SFX_CLICK);
}

// OVERDUB: record over the take; from stopped, count in first
static void rec_overdub(void)
{
    s_rec = true;
    s_overdub = true;
    s_rec_cell = -1;
    s_rec_live = -1;
    if (!g_music.playing) {
        start_from_bar1(4);
    }
    sfx_play(SFX_POWERUP);
}

// the beat nearest to the play position, and the beat that plays now
static int rec_nearest_cell(void)
{
    int pos = g_music.bar * 16 + g_music.step;  // 16th notes
    return ((pos + 2) / 4) % loop_cells();
}

static int rec_floor_cell(void)
{
    return ((g_music.bar * 16 + g_music.step) / 4) % loop_cells();
}

static void rec_write(int cell, int chord, int color)
{
    if (cell < 0 || cell >= MUSIC_CELLS) {
        return;
    }
    g_music.prog[cell] = (int8_t)chord;
    g_music.pcolor[cell] = (int8_t)color;
}

// REC: a new live chord goes into the nearest beat, a held chord into each new beat, and a
// colour change of a held chord into the nearest beat
static void rec_step(void)
{
    bool armed = s_rec && g_music.playing && g_music.bar >= 0 && g_music.step >= 0 && g_music.counting == 0 &&
                 s_start_at == 0;
    int live = g_music.live, color = g_music.color;
    if (!armed) {
        s_rec_live = -1;
        s_rec_cell = -1;
        return;
    }
    if (live >= 0) {
        if (live != s_rec_live || s_rec_cell < 0) {
            rec_write(rec_nearest_cell(), live, color);
            s_rec_cell = rec_floor_cell();
        } else {
            int f = rec_floor_cell();
            if (f != s_rec_cell) {
                rec_write(f, live, color);
                s_rec_cell = f;
            } else if (color != s_rec_color) {
                rec_write(rec_nearest_cell(), live, color);
            }
        }
    }
    s_rec_live = live;
    s_rec_color = color;
}

// ---------------------------------------------------------------- the menu

static void menu_open(void)
{
    if (s_menu) {
        return;
    }
    s_menu = true;
    s_sel_slot = -1;
    s_clear_at = 0;
    s_rec_arm = 0;
    for (int i = 0; i < FINGERS; i++) {
        s_fing[i].what = F_FREE;
    }
    g_music.live = -1;
    sfx_play(SFX_SWITCH);
}

static void menu_close(void)
{
    if (!s_menu) {
        return;
    }
    s_menu = false;
    s_sel_slot = -1;
    s_block = true;  // the finger that closed the menu must not press a pad
    sfx_play(SFX_BACK);
}

// the bars: TL_ROW in a row; the zone of a bar is its step (the drawn bar + the gap), 2 px more above and below
static void tl_rect(int i, int *x, int *y)
{
    *x = TL_X + (i % TL_ROW) * TL_STEP;
    *y = TL_Y + (i / TL_ROW) * TL_RSTEP;
}

static int tl_at(int x, int y)
{
    const int gx = (TL_STEP - TL_W) / 2, gy = (TL_RSTEP - TL_H) / 2;
    if (x < TL_X - gx || y < TL_Y - gy) {
        return -1;
    }
    int c = (x - TL_X + gx) / TL_STEP, r = (y - TL_Y + gy) / TL_RSTEP;
    if (c >= TL_ROW || r >= (MUSIC_SLOTS + TL_ROW - 1) / TL_ROW) {
        return -1;
    }
    int i = r * TL_ROW + c;
    return i < MUSIC_SLOTS ? i : -1;
}

// the chord picker (while a bar is selected): the chords, '-' (an empty bar), DONE
static void cp_rect(int i, int *x, int *y)
{
    *x = CP_X + (i % CP_ROW) * CP_STEP;
    *y = CP_Y + (i / CP_ROW) * CP_RSTEP;
}

static int cp_at(int x, int y)
{
    if (s_sel_slot < 0) {
        return -1;
    }
    const int gx = (CP_STEP - CP_W) / 2, gy = (CP_RSTEP - CP_H) / 2;
    if (x < CP_X - gx || y < CP_Y - gy) {
        return -1;
    }
    int c = (x - CP_X + gx) / CP_STEP, r = (y - CP_Y + gy) / CP_RSTEP;
    if (c >= CP_ROW || r >= (PICK_DONE + CP_ROW) / CP_ROW) {
        return -1;
    }
    int i = r * CP_ROW + c;
    return i <= PICK_DONE ? i : -1;
}

static void mb_rect(int i, int *x, int *y)
{
    *x = MB_X + (i % MB_ROW) * MB_STEP;
    *y = MB_Y + (i / MB_ROW) * MB_RSTEP;
}

static int mb_at(int x, int y)
{
    if (s_sel_slot >= 0) {
        return -1;  // (the picker shows in their place)
    }
    for (int i = 0; i < N_MB; i++) {
        int bx, by;
        mb_rect(i, &bx, &by);
        if (in_rect(x, y, bx - (MB_STEP - MB_W) / 2, by - (MB_RSTEP - MB_H) / 2, MB_STEP, MB_RSTEP)) {
            return i;
        }
    }
    return -1;
}

static void menu_button(int b, int64_t now)
{
    bool exporting = s_exp == EXP_RUN;
    switch (b) {
    case M_ARP:
        g_music.arp_mode = (uint8_t)((g_music.arp_mode + 1) % ARP_MODES);
        break;
    case M_BEAT:
        g_music.beat = (uint8_t)((g_music.beat + 1) % BEAT_MODES);
        break;
    case M_BPM_DN:
    case M_BPM_UP: {
        if (exporting) {
            return;  // the loop length must not change
        }
        int v = g_music.bpm + (b == M_BPM_UP ? 5 : -5);
        g_music.bpm = (uint8_t)(v < 60 ? 60 : v > 180 ? 180 : v);
        break;
    }
    case M_KEY:
        g_music.key = (uint8_t)((g_music.key + 1) % 12);
        break;
    case M_LEN: {
        if (exporting) {
            return;
        }
        int k = 0;
        while (k < 5 && LENS[k] != g_music.loop_bars) {
            k++;
        }
        g_music.loop_bars = LENS[(k + 1) % 5];
        break;
    }
    case M_TILT:
        if (!imu_ok()) {
            sfx_play(SFX_BUMP);
            return;
        }
        s_tilt = !s_tilt;
        if (s_tilt) {
            imu_set_level();  // the board position now is the middle
        }
        s_tzone = -1;
        break;
    case M_CLEAR:
        if (exporting) {
            return;
        }
        if (s_clear_at && now < s_clear_at) {
            for (int i = 0; i < MUSIC_CELLS; i++) {
                g_music.prog[i] = -1;
                g_music.pcolor[i] = MUSIC_COLOR_NONE;
            }
            g_music.playing = false;
            s_rec = false;
            s_clear_at = 0;
            sfx_play(SFX_CUT);
            return;
        }
        s_clear_at = now + 2500;
        break;
    case M_EXPORT:
        if (exporting) {
            export_cancel();
            sfx_play(SFX_BACK);
        } else if (s_exp != EXP_SAVE) {
            export_start(now);
            if (s_exp == EXP_RUN) {
                menu_close();  // play live while it records
            }
        }
        return;
    }
    sfx_play(SFX_TICK);
}

static void menu_input(const input_event_t *ev)
{
    if (s_menu_k < 0.95f) {
        return;  // only when it is open
    }
    int x = ev->x, y = ev->y;
    // (a tap only: a long press does nothing. The old long press on a bar cleared it: a slow thumb tap is that long,
    // and the '-' of the picker clears a bar)
    if (ev->kind != IN_TAP) {
        return;
    }
    if (y >= CLOSE_Y) {
        if (s_exp == EXP_DONE || s_exp == EXP_FAIL) {
            s_exp = EXP_NONE;
        }
        menu_close();
        return;
    }
    int sl = tl_at(x, y);
    if (sl >= 0) {
        if (s_exp != EXP_RUN) {
            s_sel_slot = s_sel_slot == sl ? -1 : sl;
            sfx_play(SFX_TICK);
        }
        return;
    }
    int c = cp_at(x, y);
    if (c >= 0 && s_exp != EXP_RUN) {
        if (c == PICK_DONE) {
            s_sel_slot = -1;
            sfx_play(SFX_TICK);
            return;
        }
        int c0 = s_sel_slot * MUSIC_BEATS;
        for (int k = 0; k < MUSIC_BEATS; k++) {
            g_music.prog[c0 + k] = (int8_t)(k == 0 && c < MUSIC_CHORDS ? c : -1);
            g_music.pcolor[c0 + k] = MUSIC_COLOR_NONE;
        }
        s_sel_slot = (s_sel_slot + 1) % MUSIC_SLOTS;
        sfx_play(SFX_CLICK);
        return;
    }
    int b = mb_at(x, y);
    if (b >= 0) {
        if (b != M_CLEAR) {
            s_clear_at = 0;  // (the second tap of CLEAR must be the next tap)
        }
        menu_button(b, ev->t_ms);
        return;
    }
#if BOARD_BAR_SCREEN
    if (y >= ST_Y && (s_exp == EXP_DONE || s_exp == EXP_FAIL)) {
        s_exp = EXP_NONE;
    }
#endif
}

// ---------------------------------------------------------------- the fingers

// the button at a point: its drawn box only (the dead bands between the boxes give none)
static int btn_at(int x, int y)
{
    for (int b = 0; b < N_BTN; b++) {
        if (in_rect(x, y, BTN_R[b][0], BTN_R[b][1], BTN_R[b][2], BTN_R[b][3])) {
            return b;
        }
    }
    return -1;
}

// a button finger: the button at its mean point (so far)
static int finger_btn(const finger_t *f)
{
    if (f->what != F_BTN) {
        return -1;
    }
    if (f->n <= 0) {
        return btn_at(f->x0, f->y0);
    }
    return btn_at((int)(f->sx / f->n), (int)(f->sy / f->n));
}

// the loop has a chord: a new take would erase it
static bool loop_has_chords(void)
{
    for (int i = 0; i < MUSIC_CELLS; i++) {
        if (g_music.prog[i] >= 0) {
            return true;
        }
    }
    return false;
}

// a button acts (at the lift of its finger)
static void button_act(int b, int64_t now)
{
    if (b != B_REC) {
        s_rec_arm = 0;
    }
    switch (b) {
    case B_MENU:
        menu_open();
        break;
    case B_PLAY:
        if (s_exp == EXP_RUN) {
            export_cancel();
        }
        if (g_music.playing || s_start_at) {
            g_music.playing = false;
            s_start_at = 0;
            s_rec = false;
        } else {
            g_music.playing = true;
        }
        break;
    case B_REC:
        if (s_exp == EXP_RUN) {
            break;
        }
        if (s_rec) {
            s_rec = false;  // a tap while it records: stop the recording
            s_rec_arm = 0;
            sfx_play(SFX_TICK);
        } else if (!loop_has_chords() || (s_rec_arm && now < s_rec_arm)) {
            s_rec_arm = 0;
            rec_new_take();
        } else {
            s_rec_arm = now + REC_ARM_MS;  // TAP AGAIN: a new take erases the loop
            sfx_play(SFX_TICK);
        }
        break;
    case B_FILL:
        if (now - s_last_fill > 300) {
            s_last_fill = now;
            g_music.fill = true;
            s_fill_flash = 0.4f;
        }
        break;
    }
}

static void finger_down(finger_t *f, int64_t now)
{
    int x = f->x, y = f->y;
    f->x0 = (int16_t)x;
    f->y0 = (int16_t)y;
    f->t0 = now;
    f->fired = false;
    f->idx = -1;
    f->sx = f->sy = 0;
    f->n = 0;
    int i;
#if BOARD_ROUND
    if (btn_at(x, y) >= 0) {
#else
    if (x >= BTN_COL_X) {
#endif
        f->what = F_BTN;  // MENU, PLAY, REC, FILL: at the lift, at the mean point
    } else if (y < HDR_H + 2) {
        f->what = F_HDR;
    } else if ((i = pad_at(x, y)) >= 0) {
        f->what = F_PAD;
        f->idx = (int8_t)i;
    } else if ((i = color_at(x, y)) >= 0) {
        f->what = F_COLOR;
        f->idx = (int8_t)i;
        if (g_music.color != i - 2) {
            g_music.color = (int8_t)(i - 2);
            sfx_play(SFX_TICK);
        }
    } else if ((i = slider_at(x, y)) >= 0) {
        f->what = F_SLIDER;
        f->idx = (int8_t)i;
        f->v0 = *SLIDER_VAL[i];
    } else {
        f->what = F_DEAD;
    }
}

static void finger_move(finger_t *f, int64_t now)
{
    switch (f->what) {
    case F_COLOR: {
        int i = color_at(f->x, f->y);
        if (i >= 0 && g_music.color != i - 2) {
            g_music.color = (int8_t)(i - 2);
            sfx_play(SFX_TICK);
        }
        break;
    }
    case F_SLIDER: {
        // relative: the value moves with the finger, from where the touch started (the full range in 56 px or more)
        int span = SL_H - 16 < 56 ? 56 : SL_H - 16;
        int v = f->v0 + (f->y0 - f->y) * 255 / span;
        *SLIDER_VAL[f->idx] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        break;
    }
    case F_BTN:
        if (f->n < 30000) {
            f->sx += f->x;
            f->sy += f->y;
            f->n++;
        }
        // a hold on REC: OVERDUB (it keeps the take)
        if (!f->fired && now - f->t0 >= REC_HOLD_MS && finger_btn(f) == B_REC && s_exp != EXP_RUN) {
            f->fired = true;
            s_rec_arm = 0;
            rec_overdub();
        }
        break;
    case F_HDR:
        if (!f->fired && f->y - f->y0 >= OPEN_DRAG) {
            f->fired = true;
            menu_open();
        }
        break;
    default:
        break;
    }
}

static void finger_up(finger_t *f)
{
    if (f->what == F_BTN && !f->fired) {
        int b = finger_btn(f);
        if (b >= 0) {
            button_act(b, s_now);
        }
    }
    f->what = F_FREE;
}

// Read the touch points: match them to the fingers of the frame before (the nearest one),
// then a new point is a new finger and a finger with no point went up.
static void read_fingers(int64_t now)
{
    int16_t px[FINGERS], py[FINGERS];
    int n = input_points(px, py, FINGERS);
    if (n < 0) {
        n = 0;
    }
    if (n > FINGERS) {
        n = FINGERS;
    }
    if (s_block) {
        if (n == 0) {
            s_block = false;
        }
        return;
    }
    int lx[FINGERS], ly[FINGERS];
    for (int i = 0; i < n; i++) {
        gfx_touch_to_logical(px[i], py[i], &lx[i], &ly[i]);
    }
    bool used_p[FINGERS] = {false}, used_f[FINGERS] = {false};
    // greedy: the nearest pair first
    for (;;) {
        int bp = -1, bf = -1, bd = MATCH_PX * MATCH_PX + 1;
        for (int p = 0; p < n; p++) {
            if (used_p[p]) {
                continue;
            }
            for (int f = 0; f < FINGERS; f++) {
                if (used_f[f] || s_fing[f].what == F_FREE) {
                    continue;
                }
                int dx = lx[p] - s_fing[f].x, dy = ly[p] - s_fing[f].y, d = dx * dx + dy * dy;
                if (d < bd) {
                    bd = d;
                    bp = p;
                    bf = f;
                }
            }
        }
        if (bp < 0) {
            break;
        }
        used_p[bp] = used_f[bf] = true;
        finger_t *f = &s_fing[bf];
        f->x = (int16_t)lx[bp];
        f->y = (int16_t)ly[bp];
        finger_move(f, now);  // also with no move: the REC hold time counts
        if (s_menu) {
            return;  // the top strip opened the menu
        }
    }
    for (int f = 0; f < FINGERS; f++) {
        if (!used_f[f] && s_fing[f].what != F_FREE) {
            finger_up(&s_fing[f]);
            if (s_menu) {
                return;
            }
        }
    }
    for (int p = 0; p < n; p++) {
        if (used_p[p]) {
            continue;
        }
        for (int f = 0; f < FINGERS; f++) {
            if (s_fing[f].what == F_FREE) {
                s_fing[f].x = (int16_t)lx[p];
                s_fing[f].y = (int16_t)ly[p];
                finger_down(&s_fing[f], now);
                break;
            }
        }
    }
}

// the live chord: the pad of the newest finger that holds a pad
static int live_pad(void)
{
    int best = -1;
    int64_t t = 0;
    for (int f = 0; f < FINGERS; f++) {
        if (s_fing[f].what == F_PAD && (best < 0 || s_fing[f].t0 >= t)) {
            best = s_fing[f].idx;
            t = s_fing[f].t0;
        }
    }
    return best;
}

static bool pad_held(int i)
{
    for (int f = 0; f < FINGERS; f++) {
        if (s_fing[f].what == F_PAD && s_fing[f].idx == i) {
            return true;
        }
    }
    return false;
}

static bool finger_on(int what, int idx)
{
    for (int f = 0; f < FINGERS; f++) {
        if (s_fing[f].what == what && (idx < 0 || s_fing[f].idx == idx)) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- app

#if BOARD_ROUND
// the half width of the circle that a box from row y0 to row y1 can use (the narrower end of the box)
static int pdl_half(int y0, int y1)
{
    int r = gfx_w / 2, d0 = abs(y0 - gfx_h / 2), d1 = abs(y1 - gfx_h / 2), d = d0 > d1 ? d0 : d1;
    return d >= r ? 0 : (int)sqrtf((float)(r * r - d * d));
}

// The round layout from gfx_w (466 on the 1.75C, 412 on the Watcher): the numbers are px at 466, scaled.
static void pads_layout(void)
{
    static int s_for;
    if (s_for == gfx_w) {
        return;
    }
    s_for = gfx_w;
    const int u = gfx_w, cx = gfx_w / 2;
#define DS(n) (u * (n) / 466)
    s_L.hdr_h = DS(64);
    s_L.pad_gap = DS(6);
    s_L.pad_y = DS(68);
    s_L.pad_h = DS(80);
    for (int r = 0; r < 2; r++) {
        int y0 = s_L.pad_y + r * (s_L.pad_h + s_L.pad_gap);
        int half = pdl_half(y0, y0 + s_L.pad_h) - DS(8);
        s_L.pad_w[r] = (2 * half - 3 * s_L.pad_gap) / 4;
        s_L.pad_x[r] = cx - (4 * s_L.pad_w[r] + 3 * s_L.pad_gap) / 2;
    }
    // the colour strip: 5 chips
    s_L.col_y = DS(242);
    s_L.col_h = DS(46);
    s_L.col_w = 2 * (pdl_half(s_L.col_y, s_L.col_y + s_L.col_h) - DS(8)) / 5;
    s_L.col_x = cx - 5 * s_L.col_w / 2;
    // PLAY, the 4 sliders, REC in one row of 6 columns
    s_L.sl_y = DS(296);
    s_L.sl_h = DS(92);
    s_L.sl_step = 2 * (pdl_half(s_L.sl_y, s_L.sl_y + s_L.sl_h) - DS(6)) / 6;
    s_L.sl_w = s_L.sl_step;
    int x0 = cx - 3 * s_L.sl_step;
    s_L.sl_x = x0 + s_L.sl_step;
    const int16_t play[4] = {(int16_t)(x0 + 2), (int16_t)s_L.sl_y, (int16_t)(s_L.sl_step - 4), (int16_t)s_L.sl_h};
    const int16_t rec[4] = {(int16_t)(x0 + 5 * s_L.sl_step + 2), (int16_t)s_L.sl_y, (int16_t)(s_L.sl_step - 4),
                            (int16_t)s_L.sl_h};
    // MENU and FILL in the bottom cap
    int by = DS(396), bh = DS(46), bw = pdl_half(by, by + bh) - DS(8);
    const int16_t menu[4] = {(int16_t)(cx - bw), (int16_t)by, (int16_t)(bw - DS(4)), (int16_t)bh};
    const int16_t fill[4] = {(int16_t)(cx + DS(4)), (int16_t)by, (int16_t)(bw - DS(4)), (int16_t)bh};
    memcpy(BTN_R[B_MENU], menu, sizeof(menu));
    memcpy(BTN_R[B_PLAY], play, sizeof(play));
    memcpy(BTN_R[B_REC], rec, sizeof(rec));
    memcpy(BTN_R[B_FILL], fill, sizeof(fill));
    // the menu: the bars (2 rows of 4), the picker / the menu buttons (2 rows of 5), the status, CLOSE
    s_L.tl_y = DS(72);
    s_L.tl_h = DS(56);
    s_L.tl_rstep = DS(62);
    s_L.tl_step = 2 * (pdl_half(s_L.tl_y, s_L.tl_y + s_L.tl_h) - DS(6)) / 4;
    s_L.tl_w = s_L.tl_step - DS(6);
    s_L.tl_x = cx - 2 * s_L.tl_step + DS(3);
    s_L.cp_y = DS(200);
    s_L.cp_h = DS(56);
    s_L.cp_rstep = DS(62);
    s_L.cp_step = 2 * (pdl_half(s_L.cp_y, s_L.cp_y + s_L.cp_rstep + s_L.cp_h) - DS(6)) / 5;
    s_L.cp_w = s_L.cp_step - DS(6);
    s_L.cp_x = cx - 5 * s_L.cp_step / 2 + DS(3);
    s_L.close_y = DS(322);
    s_L.st_y = DS(326);
    s_L.handle_y = DS(352);
#undef DS
}
#endif

static void pads_init(void)
{
    c_text = rgb(255, 255, 255);
    c_dim = rgb(140, 150, 190);
    c_accent = rgb(255, 220, 60);
    for (int i = 0; i < MUSIC_CELLS; i++) {
        g_music.pcolor[i] = MUSIC_COLOR_NONE;
    }
    load_state();
}

static void pads_enter(int64_t now)
{
#if BOARD_ROUND
    pads_layout();
#endif
    JPLAY(PADS_OPEN);
    s_last = s_now = now;
    memset(s_fing, 0, sizeof(s_fing));
    s_block = true;  // the finger that opened the app
    s_sel_slot = -1;
    s_rec = false;
    s_rec_arm = 0;
    s_start_at = 0;
    s_menu = false;
    s_menu_k = 0;
    s_exp = EXP_NONE;
    g_music.live = -1;
    g_music.playing = false;
    g_music.count_in = 0;
    s_seen_notes = g_music.notes;
    s_seen_beats = g_music.beats;
    if (s_tilt && !imu_ok()) {
        s_tilt = false;
    }
    if (s_tilt) {
        imu_set_level();
    }
    s_tzone = -1;
    music_start();
}

static void pads_leave(void)
{
    export_cancel();
    music_stop();
    save_state();
}

static void pads_input(const input_event_t *ev)
{
    // the main screen works from the touch points (multi-touch); the menu from the events
    if (s_menu) {
        menu_input(ev);
    }
}

static void pads_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = s_now = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }

    // the menu slides down and up
    float target = s_menu ? 1.0f : 0.0f;
    s_menu_k += (target - s_menu_k) * (dt * 14 > 1 ? 1 : dt * 14);
    if (fabsf(target - s_menu_k) < 0.01f) {
        s_menu_k = target;
    }

    if (!s_menu) {
        read_fingers(now);
    } else {
        // the panel no longer reads the fingers: keep them from a press when it closes
        int16_t px[FINGERS], py[FINGERS];
        if (input_points(px, py, FINGERS) > 0) {
            s_block = true;
        }
    }
    g_music.live = (int8_t)(s_menu ? -1 : live_pad());

    // a start that waits for the audio task to see the stop
    if (s_start_at && now >= s_start_at) {
        g_music.counting = (int8_t)s_start_count;
        g_music.count_in = (uint8_t)s_start_count;
        g_music.playing = true;
        s_start_at = 0;
    }
    if (!g_music.playing && !s_start_at) {
        s_rec = false;
    }

    // the optional tilt: colour zones with a little hysteresis, the cutoff is smooth.
    // The tilt sets the colour only when it goes into another zone, and a finger on the
    // colour strip wins while it is down: so the strip works also with TILT ON.
    if (s_tilt && imu_ok()) {
        imu_tilt_logical(&s_tx, &s_ty);
        static const float edge[4] = {-0.35f, -0.12f, 0.12f, 0.35f};
        int want = 0;
        while (want < 4 && s_tx > edge[want]) {
            want++;
        }
        int cur = s_tzone < 0 ? want : s_tzone;  // 0..4
        if (want > cur && s_tx > edge[want - 1] + 0.03f) {
            cur = want;
        }
        if (want < cur && s_tx < edge[cur - 1] - 0.03f) {
            cur = want;
        }
        if (s_tzone >= 0 && cur != s_tzone && !finger_on(F_COLOR, -1)) {
            g_music.color = (int8_t)(cur - 2);
        }
        s_tzone = cur;
        if (!finger_on(F_SLIDER, SL_CUT)) {
            float b = 0.5f - s_ty * 1.4f;
            if (b < 0) {
                b = 0;
            }
            if (b > 1) {
                b = 1;
            }
            g_music.bright = (uint8_t)(b * 255);
        }
        // shake: drum fill
        if (imu_shake() > 1.6f && now - s_last_fill > 1200) {
            s_last_fill = now;
            g_music.fill = true;
            s_fill_flash = 0.4f;
        }
    }

    rec_step();
    export_update(now);

    // bubbles for the arpeggio notes
    uint32_t notes = g_music.notes;
    while (s_seen_notes != notes) {
        s_seen_notes++;
        int ch = g_music.chord;
        if (ch >= 0) {
            int cx, cy, pw, ph;
            pad_box(ch, &cx, &cy, &pw, &ph);
            cx += pw / 2;
            cy += ph / 2;
            spawn((float)cx, (float)cy, hsv(g_music.last_note * 30, 200, 255));
        }
    }
    if (g_music.beats != s_seen_beats) {
        s_seen_beats = g_music.beats;
        s_beat_flash = 1.0f;
    }
    s_beat_flash -= dt * 5;
    if (s_beat_flash < 0) {
        s_beat_flash = 0;
    }
    if (s_fill_flash > 0) {
        s_fill_flash -= dt;
    }
    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life > 0) {
            p->life -= dt * 1.2f;
            p->y += p->vy * dt;
        }
    }
}

// ---------------------------------------------------------------- drawing

static void text_fit(int x, int w, int y, const char *s, uint16_t c)
{
#ifdef BIG_TS
    // (the Tab5: the big text when it fits, 4 px higher: its middle is near the middle of the scale 2 text)
    if (gfx_text_width(s, BIG_TS) <= w - 6) {
        gfx_text_center_in(x, w, y - 4, s, BIG_TS, c);
        return;
    }
#endif
    if (gfx_text_width(s, 2) <= w - 4) {
        gfx_text_center_in(x, w, y, s, 2, c);
    } else {
        sm_in(x, w, y + 2, s, c);
    }
}

static void draw_pad(int i)
{
    int x, y, PW, PH;
    pad_box(i, &x, &y, &PW, &PH);
    bool sounding = g_music.chord == i;
    bool held = pad_held(i);
    int v = sounding ? 190 + (int)(60 * s_beat_flash) : (held ? 165 : 135);  // (brighter at rest)
    gfx_fill_rect(x, y, PW, PH, pad_color(i, v));
    gfx_fill_rect(x, y, PW, 4, pad_color(i, v + 50));
    gfx_fill_rect(x, y + PH - 4, PW, 4, pad_color(i, v - 50));
    if (held) {
        gfx_frame_rect(x + 3, y + 3, PW - 6, PH - 6, 2, rgb(255, 255, 255));
    }
    if (sounding) {
        gfx_frame_rect(x, y, PW, PH, 2, rgb(255, 255, 255));
    }
#ifdef BIG_TS
    gfx_text(x + 6, y + 8, MUSIC_ROMAN[i], gfx_text_width(MUSIC_ROMAN[i], BIG_TS) <= PW - 10 ? BIG_TS : 2,
             rgb(255, 255, 255));
#else
    gfx_text(x + 5, y + 7, MUSIC_ROMAN[i], gfx_text_width(MUSIC_ROMAN[i], 2) <= PW - 8 ? 2 : 1, rgb(255, 255, 255));
#endif
    char name[12];
    music_chord_name(i, 0, name, sizeof(name));
    text_fit(x + 1, PW, y + PH - 21, name, rgb(0, 0, 0));
    text_fit(x, PW, y + PH - 22, name, rgb(255, 255, 255));
}

static void draw_colors(void)
{
    int sounding = g_music.chord >= 0 ? g_music.chord_color : g_music.color;
    for (int i = 0; i < 5; i++) {
        int x = COL_X + i * COL_W;
        bool sel = g_music.color == i - 2;
        bool touch = finger_on(F_COLOR, i);
        uint16_t bg = sel ? hsv(200 + i * 30, 150, touch ? 230 : 180) : rgb(35, 38, 62);
        gfx_fill_rect(x + 1, COL_Y, COL_W - 2, COL_H, bg);
        if (sounding == i - 2 && g_music.chord >= 0) {
            gfx_frame_rect(x + 1, COL_Y, COL_W - 2, COL_H, 2, rgb(255, 255, 255));
        }
        text_fit(x + 1, COL_W - 2, COL_Y + COL_H / 2 - 7, COLOR_NAME[i], sel ? rgb(255, 255, 255) : c_dim);
    }
}

static void draw_sliders(void)
{
    for (int i = 0; i < N_SL; i++) {
        int x = SL_X + i * SL_STEP;
        int v = *SLIDER_VAL[i];
        bool touch = finger_on(F_SLIDER, i);
        gfx_fill_rect(x + 1, SL_Y, SL_W - 2, SL_H, rgb(24, 26, 46));
#ifdef BIG_TS
        // (the Tab5: the words are scale 2; the track is between them)
        const int ts = 2, tx = x + 10, tw = SL_W - 20, ty = SL_Y + 22, th = SL_H - 42;
#elif BOARD_ROUND
        // (the round frame: the Rubik words are higher than the pixel words; the track is between them)
        const int ts = 1, tx = x + 10, tw = SL_W - 20, ty = SL_Y + 24, th = SL_H - 46;
#else
        const int ts = 1, tx = x + 6, tw = SL_W - 12, ty = SL_Y + 14, th = SL_H - 26;
#endif
        int fh = th * v / 255;
        gfx_fill_rect(tx, ty, tw, th - fh, rgb(40, 44, 72));
        gfx_fill_rect(tx, ty + th - fh, tw, fh, hsv(30 + i * 60, 170, touch ? 255 : 200));
        gfx_fill_rect(tx - 3, ty + th - fh - 2, tw + 6, 4, rgb(255, 255, 255));
        gfx_frame_rect(x + 1, SL_Y, SL_W - 2, SL_H, 1, touch ? c_accent : rgb(70, 78, 120));
        // with TILT on, the tilt moves CUTOFF: its label says so
        bool tilt = s_tilt && i == SL_CUT;
        gfx_text_center_in(x, SL_W, SL_Y + 3, tilt ? "TILT" : SLIDER_NAME[i], ts, touch || tilt ? c_accent : c_dim);
        char b[8];
        snprintf(b, sizeof(b), "%d", v * 100 / 255);
#if BOARD_ROUND
        gfx_text_center_in(x, SL_W, SL_Y + SL_H - 15, b, ts, c_text);
#else
        gfx_text_center_in(x, SL_W, SL_Y + SL_H - 3 - 7 * ts, b, ts, c_text);
#endif
    }
}

// a button finger is on button b now (its mean point so far)
static bool btn_held(int b)
{
    for (int f = 0; f < FINGERS; f++) {
        if (finger_btn(&s_fing[f]) == b) {
            return true;
        }
    }
    return false;
}

// a word in a button: scale 2 when it fits after the icon (at x0), else scale 1
static void btn_word(int bx, int bw, int x0, int cy, const char *t, uint16_t c)
{
#ifdef BIG_TS
    if (x0 + gfx_text_width(t, BIG_TS) <= bw - 6) {
        gfx_text(bx + x0 + 4, cy - 10, t, BIG_TS, c);
        return;
    }
#endif
    if (x0 + gfx_text_width(t, 2) <= bw - 4) {
        gfx_text(bx + x0, cy - 7, t, 2, c);
    } else {
        sm(bx + x0, cy - 5, t, c);
    }
}

static void draw_buttons(int64_t now)
{
    const uint16_t frame = rgb(90, 100, 160), idle = rgb(40, 44, 75), press = rgb(70, 76, 120);
    // MENU: the word and an arrow down
    {
        const int16_t *r = BTN_R[B_MENU];
        bool h = btn_held(B_MENU);
        gfx_fill_rect(r[0], r[1], r[2], r[3], h ? press : rgb(32, 36, 66));
        gfx_frame_rect(r[0], r[1], r[2], r[3], 1, frame);
#ifdef BIG_TS
        const int ms = BIG_TS;  // (the Tab5: the big word)
#else
        const int ms = 2;
#endif
        bool arrow = gfx_text_width("MENU", ms) + 14 <= r[2] - 6;  // (a narrow button: the word only)
        int tw = gfx_text_width("MENU", ms), x = r[0] + (r[2] - tw - (arrow ? 12 : 0)) / 2, cy = r[1] + r[3] / 2;
        gfx_text(x, cy - ms * 7 / 2, "MENU", ms, c_accent);
        if (arrow) {
            for (int j = 0; j < 5; j++) {
                gfx_fill_rect(x + tw + 3 + j, cy - 2 + j, 9 - 2 * j, 1, c_accent);
            }
        }
    }
    // PLAY / STOP
    {
        const int16_t *r = BTN_R[B_PLAY];
        bool play = g_music.playing || s_start_at;
        gfx_fill_rect(r[0], r[1], r[2], r[3], play ? rgb(40, 160, 80) : (btn_held(B_PLAY) ? press : idle));
        gfx_frame_rect(r[0], r[1], r[2], r[3], 1, frame);
        int cy = r[1] + r[3] / 2;
#if BOARD_ROUND
        // (a tall narrow button: the sign above the word)
        int mx = r[0] + r[2] / 2;
        if (play) {
            gfx_fill_rect(mx - 9, cy - 26, 18, 18, rgb(255, 255, 255));
        } else {
            for (int j = 0; j < 22; j++) {
                int w = j < 11 ? j : 22 - j;
                gfx_fill_rect(mx - 6, cy - 28 + j, w + 1, 1, rgb(255, 255, 255));
            }
        }
        ui_text_c(&KF_TEXT, mx, cy + 26, play ? "STOP" : "PLAY", rgb(255, 255, 255));
#else
        if (play) {
            gfx_fill_rect(r[0] + 10, cy - 7, 14, 14, rgb(255, 255, 255));
        } else {
            for (int j = 0; j < 16; j++) {
                int w = j < 8 ? j : 16 - j;
                gfx_fill_rect(r[0] + 11, cy - 8 + j, w + 1, 1, rgb(255, 255, 255));
            }
        }
        btn_word(r[0], r[2], 28, cy, play ? "STOP" : "PLAY", rgb(255, 255, 255));
#endif
    }
    // REC: red while it records (it blinks in the count-in); AGAIN while it waits for the second tap
    {
        const int16_t *r = BTN_R[B_REC];
        bool counting = s_rec && (g_music.counting > 0 || s_start_at);
        bool lit = s_rec && (!counting || ((now / 200) & 1));
        bool arm = !s_rec && s_rec_arm && now < s_rec_arm;
        bool hold = btn_held(B_REC);
        uint16_t bg = lit   ? rgb(200, 40, 50)
                      : arm ? (((now / 250) & 1) ? rgb(150, 40, 50) : rgb(110, 30, 40))
                            : (hold ? rgb(90, 50, 60) : idle);
        gfx_fill_rect(r[0], r[1], r[2], r[3], bg);
        gfx_frame_rect(r[0], r[1], r[2], r[3], arm ? 2 : 1, arm ? rgb(255, 120, 120) : frame);
        int cy = r[1] + r[3] / 2;
        const char *t = arm ? "AGAIN" : !s_rec ? "REC" : (counting ? "COUNT" : (s_overdub ? "OVER" : "REC"));
#if BOARD_ROUND
        int mx = r[0] + r[2] / 2;
        gfx_fill_circle(mx, cy - 17, 10, s_rec || arm ? rgb(255, 255, 255) : rgb(230, 60, 70));
        const kfont_t *rf = ui_text_w(&KF_TEXT, t) <= r[2] - 4 ? &KF_TEXT : &KF_LABEL;
        ui_text_c(rf, mx, cy + 26, t, rgb(255, 255, 255));
#else
        if (28 + gfx_text_width(t, 2) > r[2] - 4 && gfx_text_width(t, 2) <= r[2] - 8) {
            gfx_text_center_in(r[0], r[2], cy - 7, t, 2, rgb(255, 255, 255));  // (a narrow button: no dot)
        } else {
            gfx_fill_circle(r[0] + 17, cy, 7, s_rec || arm ? rgb(255, 255, 255) : rgb(230, 60, 70));
            btn_word(r[0], r[2], 28, cy, t, rgb(255, 255, 255));
        }
#endif
    }
    // FILL
    {
        const int16_t *r = BTN_R[B_FILL];
        bool fl = s_fill_flash > 0;
        gfx_fill_rect(r[0], r[1], r[2], r[3], fl ? c_accent : (btn_held(B_FILL) ? press : idle));
        gfx_frame_rect(r[0], r[1], r[2], r[3], 1, frame);
#ifdef BIG_TS
        gfx_text_center_in(r[0], r[2], r[1] + r[3] / 2 - 10, "FILL", BIG_TS, fl ? rgb(0, 0, 0) : c_text);
#else
        gfx_text_center_in(r[0], r[2], r[1] + r[3] / 2 - 7, "FILL", 2, fl ? rgb(0, 0, 0) : c_text);
#endif
    }
}

// the export state in one line (the top strip and the menu)
static bool export_line(char *buf, int len, uint16_t *c, int64_t now)
{
    switch (s_exp) {
    case EXP_RUN:
        if (music_export_state() == MEXP_WAIT) {
            snprintf(buf, len, "EXPORT STARTS AT BAR 1");
        } else {
            int pct = (int)((uint64_t)audio_captured() * 100 / (s_exp_len ? s_exp_len : 1));
            snprintf(buf, len, "RECORDING THE LOOP %d%%", pct);
        }
        *c = ((now / 250) & 1) ? rgb(255, 90, 90) : c_text;
        return true;
    case EXP_SAVE: {
        int pct = export_progress();
        snprintf(buf, len, "SAVING %d%%", pct < 0 ? 0 : pct);
        *c = c_text;
        return true;
    }
    case EXP_DONE: {
        const char *name = strrchr(s_exp_name, '/');
        snprintf(buf, len, "SAVED %.20s WAV+MIDI", name ? name + 1 : s_exp_name);
        *c = rgb(120, 240, 140);
        return true;
    }
    case EXP_FAIL:
        snprintf(buf, len, "EXPORT: %.30s", s_exp_msg);
        *c = rgb(230, 70, 80);
        return true;
    }
    return false;
}

static void draw_header(int64_t now)
{
    gfx_fill_rect(0, 0, HDR_W, HDR_H, rgb(26, 28, 54));
#if BOARD_ROUND
    // the top cap: the name, then the state line in the width of the chord
    pads_layout();
    mf_text_c(&MF_N20, gfx_w / 2, HDR_H * 34 / 64, "PADS", c_accent, 255, 0);
    const int half = pdl_half(HDR_H * 38 / 64, HDR_H * 38 / 64) - 8, tx = gfx_w / 2 - half;
#else
    sm(HDR_X, 3, "PADS", c_accent);
    const int tx = HDR_X + 38;
#endif
    char buf[64];
    uint16_t c = c_dim;
    if (!s_rec && s_rec_arm && now < s_rec_arm) {
        snprintf(buf, sizeof(buf),
                 (HDR_W - tx) / 6 >= 34 ? "TAP REC AGAIN: A NEW TAKE ERASES" : "REC AGAIN = NEW TAKE");
        c = rgb(255, 120, 120);
    } else if (!export_line(buf, sizeof(buf), &c, now)) {
        char name[16];
        int ch = g_music.chord;
        music_chord_name(ch, ch >= 0 ? g_music.chord_color : g_music.color, name, sizeof(name));
        if (s_rec && (g_music.counting > 0 || s_start_at)) {
            snprintf(buf, sizeof(buf), "%s  COUNT IN %d", name, g_music.counting > 0 ? g_music.counting : 4);
            c = rgb(255, 120, 120);
        } else if (g_music.playing && g_music.bar >= 0) {
            snprintf(buf, sizeof(buf), "%s  BAR %d/%d%s", name, g_music.bar + 1, music_loop_bars(),
                     s_rec ? (s_overdub ? "  OVERDUB" : "  REC") : "");
            c = s_rec ? rgb(255, 120, 120) : c_text;
        } else {
            snprintf(buf, sizeof(buf), "%s  %s %d BPM", name, MUSIC_KEYS[g_music.key], g_music.bpm);
            c = ch >= 0 ? c_text : c_dim;
        }
    }
#if BOARD_ROUND
    const mfont_t *f = mf_width(&MF_N16, buf, 0) <= 2 * half ? &MF_N16 : &MF_LABEL;
    for (int n = (int)strlen(buf); n > 0 && mf_width(f, buf, 0) > 2 * half; n--) {
        buf[n - 1] = 0;
    }
    mf_text_c(f, gfx_w / 2, HDR_H - 8, buf, c, 255, 0);
    // the position in the loop: a line along the bottom of the cap, in the circle
    if (g_music.playing && g_music.bar >= 0 && g_music.step >= 0) {
        int pos = g_music.bar * 16 + g_music.step, all = music_loop_bars() * 16;
        int lh = pdl_half(HDR_H - 3, HDR_H - 3) - 4;
        gfx_fill_rect(gfx_w / 2 - lh, HDR_H - 3, 2 * lh * (pos + 1) / all, 3, s_rec ? rgb(255, 80, 80) : c_accent);
    }
#else
    for (int n = (int)strlen(buf); n > 0 && mf_width(&MF_SMALL, buf, 0) > HDR_W - tx - 2; n--) {
        buf[n - 1] = 0;
    }
    sm(tx, 3, buf, c);
    // the position in the loop: a thin line under the strip
    if (g_music.playing && g_music.bar >= 0 && g_music.step >= 0) {
        int pos = g_music.bar * 16 + g_music.step, all = music_loop_bars() * 16;
        gfx_fill_rect(0, HDR_H - 2, HDR_W * (pos + 1) / all, 2, s_rec ? rgb(255, 80, 80) : c_accent);
    }
#endif
}

static void draw_main(int64_t now)
{
    int f = (int)(18 * s_beat_flash);
    gfx_fill(rgb((uint8_t)(12 + f), (uint8_t)(12 + f / 2), (uint8_t)(28 + f)));
    if (s_fill_flash > 0) {
        gfx_fill_rect(0, SCR_H - 3, SCR_W, 3, c_accent);
    }
    for (int i = 0; i < MUSIC_CHORDS; i++) {
        draw_pad(i);
    }
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life > 0) {
            gfx_fill_circle((int)p->x, (int)p->y, 1 + (int)(p->life * 3), p->c);
        }
    }
    draw_colors();
    draw_sliders();
    draw_buttons(now);
    draw_header(now);
}

// the bars of the sequence (the menu)
static void draw_timeline(int oy)
{
    int loop = music_loop_bars();
    int play_cell = g_music.playing && g_music.bar >= 0 && g_music.step >= 0 ? rec_floor_cell() : -1;
    for (int i = 0; i < MUSIC_SLOTS; i++) {
        int x, y;
        tl_rect(i, &x, &y);
        y += oy;
        int c0 = i * MUSIC_BEATS;
        bool in_loop = i < loop;
        int first = -1;
        bool mixed = false;
        for (int k = 0; k < MUSIC_BEATS; k++) {
            int c = g_music.prog[c0 + k];
            if (c < 0) {
                continue;
            }
            if (first < 0) {
                first = c;
            } else if (c != first) {
                mixed = true;
            }
        }
        gfx_fill_rect(x, y, TL_W, TL_H, rgb(30, 32, 50));
        for (int k = 0; k < MUSIC_BEATS; k++) {
            int cx = x + k * TL_W / MUSIC_BEATS;
            int cw = (k + 1) * TL_W / MUSIC_BEATS - k * TL_W / MUSIC_BEATS - 1;
            int own = g_music.prog[c0 + k];
            int ch = in_loop ? cell_chord(c0 + k) : own;
            if (ch >= 0) {
                gfx_fill_rect(cx, y, cw, TL_H, pad_color(ch, own >= 0 ? 160 : 85));
                if (own >= 0) {
                    gfx_fill_rect(cx, y, cw, 3, pad_color(ch, 250));
                }
            }
            if (c0 + k == play_cell) {
                gfx_fill_rect(cx, y + TL_H - 4, cw, 4, rgb(255, 255, 255));
            }
        }
#ifdef BIG_TS
        int sc = TL_W >= 120 ? BIG_TS : TL_W >= 60 ? 2 : 1;
#else
        int sc = TL_W >= 60 ? 2 : 1;
#endif
        if (first >= 0 && !mixed) {
            gfx_text_center_in(x + 1, TL_W, y + TL_H / 2 - 4 * sc + 1, MUSIC_ROMAN[first], sc, rgb(0, 0, 0));
            gfx_text_center_in(x, TL_W, y + TL_H / 2 - 4 * sc, MUSIC_ROMAN[first], sc, rgb(255, 255, 255));
        } else if (first < 0) {
            gfx_text_center_in(x, TL_W, y + TL_H / 2 - 4 * sc, "-", sc, c_dim);
        }
        // the bar number (small, at the top left)
        char nb[4];
        snprintf(nb, sizeof(nb), "%d", i + 1);
        sm(x + 3, y + 4, nb, rgb(150, 156, 190));
        if (!in_loop) {
            gfx_darken_rect(x, y, TL_W, TL_H, 1);
        }
        if (s_sel_slot == i) {
            gfx_frame_rect(x - 2, y - 2, TL_W + 4, TL_H + 4, 2, c_accent);
        }
    }
}

// a line of text, cut to the width w (the MF_SMALL face)
static void text_cut(int x, int y, int w, const char *s, uint16_t c)
{
    char b[80];
    snprintf(b, sizeof(b), "%s", s);
    for (int n = (int)strlen(b); n > 0 && mf_width(&SM_F, b, 0) > w; n--) {
        b[n - 1] = 0;
    }
    sm(x, y, b, c);
}

// the left end of the status line of the menu (the round frame: in the chord; it also writes the title of the menu
// in the top cap)
static int menu_cut_x(int oy)
{
#if BOARD_ROUND
    mf_text_c(&MF_N20, gfx_w / 2, s_L.tl_y - 16 + oy, s_sel_slot >= 0 ? "PICK THE CHORD" : "THE BARS", c_accent, 255,
              0);
    return gfx_w / 2 - pdl_half(ST_Y + 16, ST_Y + 16) + 8;
#else
    (void)oy;
    return 6;
#endif
}

static void draw_menu(int64_t now)
{
    int oy = (int)((s_menu_k - 1.0f) * SCR_H);  // it slides down from the top
    if (oy <= -SCR_H) {
        return;
    }
    gfx_fill_rect(0, oy > 0 ? oy : 0, SCR_W, SCR_H + (oy < 0 ? oy : 0), rgb(16, 18, 38));
    draw_timeline(oy);
#if BOARD_BAR_SCREEN
    // the help for the bars, at their right
    sm(HELP_X, TL_Y + oy + 6, s_sel_slot >= 0 ? "TAP THE CHORD OF THE BAR" : "TAP A BAR, THEN ITS CHORD", c_dim);
    sm(HELP_X, TL_Y + oy + 20, s_sel_slot >= 0 ? "-  = AN EMPTY BAR" : "(THE BAR LIGHTS, THE PICKER", c_dim);
    sm(HELP_X, TL_Y + oy + 32, s_sel_slot >= 0 ? "DONE = BACK TO THE BUTTONS" : " SHOWS UNDER THE BARS)", c_dim);
#endif
    char val[16];
    if (s_sel_slot >= 0) {
        // the chord picker: the chords, '-' (an empty bar), DONE
        for (int i = 0; i <= PICK_DONE; i++) {
            int x, y;
            cp_rect(i, &x, &y);
            y += oy;
            bool empty = i == MUSIC_CHORDS, done = i == PICK_DONE;
            gfx_fill_rect(x, y, CP_W, CP_H, done ? rgb(48, 52, 92) : empty ? rgb(50, 52, 80) : pad_color(i, 150));
            gfx_frame_rect(x, y, CP_W, CP_H, 1, rgb(90, 100, 160));
            const char *t = done ? "DONE" : empty ? "-" : MUSIC_ROMAN[i];
#ifdef BIG_TS
            int sc = gfx_text_width(t, BIG_TS) <= CP_W - 6 ? BIG_TS : gfx_text_width(t, 2) <= CP_W - 6 ? 2 : 1;
#else
            int sc = gfx_text_width(t, 2) <= CP_W - 6 ? 2 : 1;
#endif
            gfx_text_center_in(x, CP_W, y + CP_H / 2 - 4 * sc, t, sc, rgb(255, 255, 255));
        }
    } else {
        // the buttons: a title and its value
        for (int i = 0; i < N_MB; i++) {
            int x, y;
            mb_rect(i, &x, &y);
            y += oy;
            const char *title = "";
            val[0] = 0;
            bool on = false;
            switch (i) {
            case M_ARP:
                title = "ARP";
                snprintf(val, sizeof(val), "%s", MUSIC_ARP_NAMES[g_music.arp_mode]);
                break;
            case M_BEAT:
                title = "BEAT";
                snprintf(val, sizeof(val), "%s", MUSIC_BEAT_NAMES[g_music.beat]);
                break;
            case M_BPM_DN:
                title = "BPM -";
                snprintf(val, sizeof(val), "%d", g_music.bpm);
                break;
            case M_BPM_UP:
                title = "BPM +";
                snprintf(val, sizeof(val), "%d", g_music.bpm);
                break;
            case M_KEY:
                title = "KEY";
                snprintf(val, sizeof(val), "%s", MUSIC_KEYS[g_music.key]);
                break;
            case M_LEN:
                title = "LEN";
                if (g_music.loop_bars) {
                    snprintf(val, sizeof(val), "%d BAR", g_music.loop_bars);
                } else {
                    snprintf(val, sizeof(val), "AUTO");
                }
                break;
            case M_TILT:
                title = "TILT";
                snprintf(val, sizeof(val), "%s", !imu_ok() ? "NONE" : (s_tilt ? "ON" : "OFF"));
                on = s_tilt;
                break;
            case M_CLEAR:
                title = "CLEAR";
                snprintf(val, sizeof(val), "%s", s_clear_at && now < s_clear_at ? "AGAIN" : "ALL");
                on = s_clear_at && now < s_clear_at;
                break;
            case M_EXPORT:
                title = "EXPORT";
                snprintf(val, sizeof(val), "%s", s_exp == EXP_RUN ? "STOP" : "WAV");
                on = s_exp == EXP_RUN;
                break;
            }
            gfx_fill_rect(x, y, MB_W, MB_H, on ? rgb(170, 50, 60) : rgb(40, 44, 75));
            gfx_frame_rect(x, y, MB_W, MB_H, 1, rgb(90, 100, 160));
#ifdef BIG_TS
            gfx_text_center_in(x, MB_W, y + MB_H - 18, title, 2, c_dim);
#else
            sm_in(x, MB_W, y + MB_H - 12, title, c_dim);
#endif
            text_fit(x, MB_W, y + MB_H / 2 - 15, val, rgb(255, 255, 255));
        }
    }
    // the status: the export, or the help
    char buf[64];
    uint16_t c = c_dim;
#if BOARD_BAR_SCREEN
    if (export_line(buf, sizeof(buf), &c, now)) {
        sm(8, ST_Y + oy + 3, buf, c);
        if (s_exp == EXP_DONE) {
            if (wifi_web_ip()) {
                snprintf(buf, sizeof(buf), "DOWNLOAD (ALSO MP3): http://%s", wifi_web_ip());
            } else {
                snprintf(buf, sizeof(buf), "TO DOWNLOAD: SETUP > WIFI OR HOTSPOT");
            }
            sm(8, ST_Y + oy + 15, buf, c_accent);
        }
    } else {
        tiny(8, ST_Y + oy + 3, "REC = A NEW TAKE (4 CLICKS, THEN PLAY). A LOOP WITH CHORDS: TAP REC TWICE", c_dim);
        tiny(8, ST_Y + oy + 13, "HOLD REC = OVERDUB.  TAP REC AGAIN = STOP", c_dim);
        tiny(8, ST_Y + oy + 23, "TILT ON: LEFT/RIGHT = COLOR, FORWARD/BACK = CUTOFF, SHAKE = FILL", c_dim);
    }
    int hy = HANDLE_Y + oy;
    gfx_fill_rect(0, hy, SCR_W, SCR_H - HANDLE_Y, rgb(48, 52, 92));
    int ty = hy + (SCR_H - HANDLE_Y) / 2 - 7;
#else
    // one or two lines in the CLOSE strip (its zone starts above them)
    const int cut_x = menu_cut_x(oy), cut_w = SCR_W - 2 * cut_x;
    gfx_fill_rect(0, CLOSE_Y + oy, SCR_W, SCR_H - CLOSE_Y, rgb(30, 33, 62));
    int hy = HANDLE_Y + oy;
    gfx_fill_rect(0, hy, SCR_W, SCR_H - HANDLE_Y, rgb(48, 52, 92));
    if (s_exp == EXP_DONE) {
        if (wifi_web_ip()) {
            snprintf(buf, sizeof(buf), "SAVED. DOWNLOAD: http://%s", wifi_web_ip());
        } else {
            snprintf(buf, sizeof(buf), "SAVED. TO DOWNLOAD: SETUP > WIFI");
        }
        text_cut(cut_x, ST_Y + oy, cut_w, buf, rgb(120, 240, 140));
    } else if (export_line(buf, sizeof(buf), &c, now)) {
        text_cut(cut_x, ST_Y + oy, cut_w, buf, c);
    } else {
        const char *h =
                s_sel_slot >= 0
                        ? (BOARD_ROUND ? "TAP A CHORD. '-' = EMPTY" : "TAP THE CHORD OF THE BAR, '-' = EMPTY")
                        : (BOARD_ROUND ? "REC: 2 TAPS = NEW TAKE" : "TAP A BAR, THEN ITS CHORD. REC: 2 TAPS = NEW");
        text_cut(cut_x, ST_Y + oy, cut_w, h, c_dim);
    }
    int ty = hy + (SCR_H - HANDLE_Y) / 2 - 7;
#endif
    gfx_text_center(ty, "CLOSE", 2, rgb(255, 255, 255));
    for (int j = 0; j < 6; j++) {
        gfx_fill_rect(SCR_W / 2 - 50 - j, ty + 4 + j, 2 * j + 1, 1, rgb(255, 255, 255));
        gfx_fill_rect(SCR_W / 2 + 50 - j, ty + 4 + j, 2 * j + 1, 1, rgb(255, 255, 255));
    }
}

static void pads_render(int64_t now)
{
    if (s_menu_k < 0.999f) {
        draw_main(now);
    }
    if (s_menu_k > 0.001f) {
        draw_menu(now);
    }
}

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void pdi_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void pdi_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        pdi_row(y, l, r, c, al);
    }
}
// THE ICON: four chord pads (red, gold, teal, violet). A finger plays them in turn (I, V, vi, IV: one each 0.5 s):
// the pad lights up and gets a little smaller, and the three notes of its chord go up from it one after another.
static void pads_icon(int x, int y, int s)
{
    static const uint8_t PC[4][3] = {{226, 64, 70}, {236, 176, 40}, {30, 186, 180}, {150, 80, 230}};
    static const uint8_t ORDER[4] = {0, 3, 2, 1};  // (the place of the pad of each chord: I, V, vi, IV)
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f), q = fmodf(t, 0.5f) / 0.5f;
    int on = ORDER[(int)(p / 0.5f) & 3];
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(30, 28, 62), rgb(10, 10, 26));
    for (int i = 0; i < 4; i++) {
        const uint8_t *c = PC[i];
        float lit = i == on ? 1 - q * 0.8f : 0, press = i == on && q < 0.25f ? 1 - q / 0.25f : 0;
        float px = x + (8 + (i & 1) * 44) * u, py = y + (8 + (i >> 1) * 44) * u, w = 40 * u, d = press * 2 * u;
        int r = (int)(7 * u);
        if (lit > 0) {  // (a soft halo of light round the pad)
            tfd_rrect((int)(px - 3 * u), (int)(py - 3 * u), (int)(w + 6 * u), (int)(w + 6 * u), r + (int)(3 * u),
                      tfd_rgb(c[0], c[1], c[2]), (int)(110 * lit));
            tfd_rrect((int)(px - 1.5f * u), (int)(py - 1.5f * u), (int)(w + 3 * u), (int)(w + 3 * u),
                      r + (int)(1.5f * u), tfd_rgb(c[0], c[1], c[2]), (int)(150 * lit));
        }
        tfd_rrect((int)(px + d), (int)(py + d + 2.5f * u), (int)(w - 2 * d), (int)(w - 2 * d), r,
                  tfd_rgb(c[0] / 3, c[1] / 3, c[2] / 3), 256);
        int k = (int)(70 * lit);
        uint16_t top = tfd_rgb(c[0] * 7 / 10 + k, c[1] * 7 / 10 + k, c[2] * 7 / 10 + k);
        tfd_rrect((int)(px + d), (int)(py + d), (int)(w - 2 * d), (int)(w - 2 * d), r, top, 256);
        tfd_rrect((int)(px + d + 3 * u), (int)(py + d + 2 * u), (int)(w - 2 * d - 6 * u), (int)(9 * u), (int)(4 * u),
                  tfd_rgb((c[0] + 255) / 2, (c[1] + 255) / 2, (c[2] + 255) / 2), 120 + (int)(100 * lit));
        if (lit > 0) {
            // the finger mark and the three notes of the chord
            pdi_oval(px + w / 2, py + w * 0.62f, 7 * u * (1 - 0.3f * q), 5.5f * u * (1 - 0.3f * q), rgb(255, 255, 255),
                     (int)(120 * (1 - q)));
            for (int n = 0; n < 3; n++) {
                float f = q * 1.6f - n * 0.25f;
                if (f < 0 || f > 1) {
                    continue;
                }
                float nx = px + w / 2 + (n - 1) * 9 * u, ny = py + w * 0.45f - f * 26 * u;
                int na = (int)(255 * (1 - f * f));
                pdi_oval(nx, ny, 3.2f * u, 2.5f * u, rgb(255, 255, 255), na);
                tfd_rect((int)(nx + 2 * u), (int)(ny - 9 * u), (int)(1.3f * u + 0.5f), (int)(9 * u), rgb(255, 255, 255),
                         na);
            }
        }
    }
    tfd_noclip();
}

const app_t app_pads = {
        .name = "PADS",
        .landscape = true,
        .round = APP_ROUND_HI,  // (the round boards: the round layout of pads_layout())
        .needs = 0,             // all the controls work by touch; the tilt is an option
        .init = pads_init,
        .enter = pads_enter,
        .leave = pads_leave,
        .input = pads_input,
        .update = pads_update,
        .render = pads_render,
        .draw_icon = pads_icon,
        .run = true,  // the settings panel: the loop plays on under it
};
