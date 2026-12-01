// DRUMS: a drum machine for fingers and for the whole board, on the landscape
// screen (640 x 172, or 320 x 240 on the CoreS3).
//
// - 8 pads: tap = a hit (the top of a pad is loud, the bottom is soft).
//   Hold a pad: note repeat in time with the tempo (1/8, 1/16 or 1/32, button RPT).
//   Multi-touch: the app reads all the touch points in each frame (input_points), so
//   two fingers on two pads play (and record) two drums at the same time.
// - Gestures: knock the back of the board = KICK, jerk it up or down = SNARE,
//   knock the left or right side = TOM LO or TOM HI. Shake it = a shaker in 16th
//   notes. A very hard shake or knock = CRASH. Tilt forward/back = tune of the
//   kick and the toms. LOCK keeps the tune where it is (the tilt then does nothing).
// - Combinations: knock while a finger holds a pad = a flam on that pad (accent).
//   Two knocks close together = a roll.
// - Looper: 1, 2 or 4 bars. REC+ adds to the loop (quantized to 16th notes; from
//   stop, one bar of count-in first). NEW starts a fresh take: the loop goes empty and
//   REC starts. CLEAR (tap two times) empties the loop. UNDO removes the last pass, and
//   after NEW or CLEAR it brings the old loop back. Swing, tap tempo, 5 kits. EXPORT
//   records one loop to WAV + MIDI (web page).
//
// With no IMU (the CoreS3-SE) the pads play all 8 drums; the gestures and the shaker are
// not there, and the LOCK button becomes TUNE (a tap changes the tune).
//
// The sound runs in the audio tick (sample-exact timing). The app sends its hits
// to the tick through a small queue, so the tick can play and record them.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "jingle/jingle.h"
// the opening of DRUMS: a fill round the toms, then the crash
static const tune_note_t DRUMS_OPEN[] = {
        JKICK(0),        JSNARE(120), JSNARE(240), JTOM(360, J_A3), JTOM(480, J_F3), JTOM(600, J_D3),
        JTOM(720, J_A2), JKICK(840),  JCRASH(840), JHAT(960),       JHAT(1080),
};
#include "drumkit/drumkit.h"
#include "tfn/export.h"
#include "tfn/gfx.h"
#include "tfn/mfont.h"
#include "tfn/board.h"
#include "tfn/imu.h"
#include "tfn/settings.h"
#include "tfn/storage.h"
#include "tfn/wifi.h"

#if BOARD_BAR_SCREEN
#define SCR_W 640
#define SCR_H 172
// (the thumb, round 3: each button is 44 px or more on each board; the pads start under the pull zone of the panel)
#define PAD_X0     2
#define PAD_Y0     24
#define PAD_W      86
#define PAD_H      71
#define PAD_GAP    4
#define PANEL_X    362
#define STRIP_X    PANEL_X
#define STRIP_Y    16
#define STRIP_CW   15
#define STAT_X     PANEL_X
#define STAT_Y     45
#define METER_X    560      // the G meter
#define EXP_X      PANEL_X  // the export box covers the strip and the status line
#define EXP_Y      STRIP_Y
#define BTN_X      PANEL_X
#define BTN_Y0     58
#define BTN_H      54
#define BTN_STEP   46  // 6 buttons in a row: 362 .. 635
#define BTN_DY     0   // the icons in a button
#define PAD_NAME_Y 10  // the text in a pad
#define PAD_TUNE_Y 26
#define PAD_RPT_Y  34
#define FX_CY      97  // the middle of the pads, for the knocks
#define CNT_Y      64  // the count-in number
#define POP_Y      74
#define HINT       "KNOCK, JERK, SHAKE THE BOARD - HOLD A PAD = REPEAT"
#define SHAKER_X   (PANEL_X + 180)
#define MSG_X      40  // the message line at the top
#elif BOARD_UI_TABLET
// Tab5 (640 x 360): the layout of the CoreS3, made big. The pads fill the top 58 %, then the loop strip (left) and
// the status line (right), and two rows of 6 buttons at the bottom. The text in the pads and the buttons is bigger.
#define SCR_W      640
#define SCR_H      360
#define PAD_X0     2
#define PAD_Y0     16
#define PAD_W      156
#define PAD_H      94
#define PAD_GAP    4
#define STRIP_X    2
#define STRIP_Y    212
#define STRIP_CW   22
#define STAT_X     376
#define STAT_Y     222
#define METER_X    560
#define EXP_X      2
#define EXP_Y      STRIP_Y  // the export box: 212 .. 250 (the buttons start at 254)
#define BTN_X      2
#define BTN_Y0     254
#define BTN_H      48
#define BTN_STEP   106  // 6 buttons in a row: 2 .. 638
#define BTN_DY     0
#define PAD_NAME_Y 10
#define PAD_TUNE_Y 38
#define PAD_RPT_Y  40
#define PAD_TS     3  // the text size of the pad names
#define BTN_VS     3  // the text size of the button values (when they fit)
#define FX_CY      112
#define CNT_Y      88
#define POP_Y      100
#define HINT (imu_ok() ? "KNOCK, JERK, SHAKE THE BOARD - HOLD A PAD = REPEAT" : "TAP THE PADS - HOLD A PAD = REPEAT")
#define SHAKER_X 560
#define MSG_X    40
#elif BOARD_ROUND
// THE ROUND LAYOUT (APP_ROUND_HI: the 466 frame of the AMOLED-1.75C, the 412 frame of the Watcher). All sizes come
// from gfx_w (drums_layout()). The title and the message line are in the top cap, the 8 pads in two rows in the wide
// middle (the width of each row follows the chord of the circle), then the loop strip and the status line, and the
// buttons in two rows (7 + 5) in the bottom cap. The text is in the smooth fonts.
typedef struct {
    int pad_x[2], pad_w[2], pad_y, pad_h;  // the two pad rows
    int strip_x, strip_y, strip_cw, stat_y;
    int btn_y, btn_h;
    int exp_x, exp_w;
    int title_b, msg_b, fx_cy;
} drl_t;
static drl_t s_L;
#define SCR_W      gfx_w
#define SCR_H      gfx_h
#define PAD_GAP    6
#define PAD_X0     0
#define PADS_W     gfx_w
#define STRIP_X    s_L.strip_x
#define STRIP_Y    s_L.strip_y
#define STRIP_CW   s_L.strip_cw
#define STAT_Y     s_L.stat_y
#define EXP_X      s_L.exp_x
#define EXP_Y      STRIP_Y
#define BTN_Y0     s_L.btn_y
#define BTN_H      s_L.btn_h
#define BTN_DY     (-3)
#define PAD_NAME_Y 8
#define PAD_TUNE_Y 26
#define PAD_RPT_Y  30
#define FX_CY      s_L.fx_cy
#define HINT       (imu_ok() ? "KNOCK, SHAKE - HOLD = REPEAT" : "HOLD A PAD = REPEAT")
#else
// CoreS3 (320 x 240): the pads fill the top half, then the loop strip and the
// status line (or the export box), and two rows of buttons at the bottom.
#define SCR_W      320
#define SCR_H      240
#define PAD_X0     1
#define PAD_W      77
#define PAD_GAP    3
#define EXP_X      2
#define EXP_Y      STRIP_Y
#define BTN_X      2
#define BTN_H      42  // (the thumb: a hit row of 46 px = 5.1 mm on the AMOLED)
#define BTN_STEP   53  // 6 buttons in a row: 2 .. 317
#define BTN_DY     (-4)
#define PAD_NAME_Y 6
#define PAD_TUNE_Y 22
#define PAD_RPT_Y  30
#define CNT_Y      40
#define POP_Y      48
#define HINT       (imu_ok() ? "KNOCK, JERK, SHAKE - HOLD = REPEAT" : "TAP THE PADS - HOLD A PAD = REPEAT")
#define SHAKER_X   270
#define PAD_Y0     13
#define PAD_H      48
#define STRIP_X    4
#define STRIP_Y    114
#define STRIP_CW   18
#define STAT_X     4
#define STAT_Y     143
#define METER_X    236
#define BTN_Y0     152
#define FX_CY      63
#define MSG_X      40
#endif
#ifndef PAD_TS
#define PAD_TS 2
#endif
#ifndef BTN_VS
#define BTN_VS 2
#endif
#ifndef PADS_W
#define PADS_W (4 * PAD_W + 3 * PAD_GAP)
#endif
#define N_PADS      8
#define N_RING      8
#define N_PART      64
#define MAX_BARS    4
#define MAX_STEPS   (MAX_BARS * 16)
#define N_WORDS     (MAX_BARS * DK_COUNT)
#define NQ          32
#define MIDI_EVENTS 6000

#define TOUCH_QUIET_MS 90   // IMU hits this near to a touch come from the finger
#define ROLL_MS        260  // two knocks in this time = a roll
#define SHAKE_WIN_MS   700  // 4 hits in this time = the board shakes
#define SHAKE_HITS     4
#define CRASH_G        3.5f

#define BTN_COLS         6
#define MAX_FINGERS      INPUT_MAX_POINTS  // the 3.49 panel can give 5, the CoreS3 panel 2
#define MATCH_PX         120               // a point this near to a finger of the last frame is the same finger
#define SLOP_PX          16                // a button tap: the finger stays this near to its down point
#define REPEAT_MS        180               // hold a pad this long: note repeat starts
#define CLEAR_CONFIRM_MS 2500              // the second tap on CLEAR must come in this time

// row 1: the transport and the loop; row 2: the sound and the settings (CLEAR far from PLAY)
enum {
    B_PLAY,
    B_REC,
    B_NEW,
    B_UNDO,
    B_LEN,
    B_EXPORT,
    B_KIT,
    B_BPM,
    B_SWING,
    B_RPT,
    B_LOCK,
    B_CLEAR,
    N_BTN
};
enum {
    K_HIT,
    K_FLAM,
    K_ROLL,
    K_CLICK
};
enum {
    XS_OFF,
    XS_WAIT,
    XS_REC,
    XS_DONE
};  // export in the tick
enum {
    EXP_NONE,
    EXP_RUN,
    EXP_SAVE,
    EXP_DONE,
    EXP_FAIL
};  // export in the app

// top row: cymbals and hands, bottom row: kick, snare and toms (like on a real kit)
static const uint8_t PAD_DRUM[N_PADS] = {DK_CLAP, DK_CHAT, DK_OHAT, DK_CRASH, DK_KICK, DK_SNARE, DK_TOM_LO, DK_TOM_HI};
static const int16_t HUE[DK_COUNT] = {0, 28, 52, 150, 178, 215, 265, 315, 195, -1, 45, 100};
static const char *const GESTURE[DK_COUNT] = {
        [DK_KICK] = "KNOCK BACK",    [DK_SNARE] = "JERK",       [DK_TOM_LO] = "KNOCK LEFT",
        [DK_TOM_HI] = "KNOCK RIGHT", [DK_CRASH] = "HARD SHAKE",
};
static const char *const RPT_NAMES[3] = {"1/8", "1/16", "1/32"};

// ---------------------------------------------------------------- shared with the tick

static volatile bool s_playing, s_rec;
static volatile uint8_t s_bpm = 100, s_swing, s_len = 1, s_kit, s_rpt = 1;
static volatile int8_t s_tune;
static volatile int s_countin;           // count-in steps left
static volatile int s_pos = -1;          // loop step that plays now, -1 = none
static volatile uint16_t s_repeat_mask;  // the drums of the held pads (note repeat)
static volatile uint8_t s_repeat_vel[DK_COUNT];
static volatile int s_shaker_vel;                  // 0 = no shaker
static volatile uint32_t s_played[DK_COUNT];       // all hits, for the pad lights
static volatile uint32_t s_loop_played[DK_COUNT];  // hits from the loop, repeat and shaker
static volatile uint8_t s_pass;                    // number of the pass that REC writes now
static volatile bool s_pass_used;
// grid cell: bits 0-1 = level (0 none, 1 normal, 2 accent), bits 2-7 = pass (0 = not undoable)
static uint8_t s_grid[MAX_BARS][16][DK_COUNT];
static uint16_t s_skip[MAX_STEPS];  // drums that must not play once (recorded just before)

// hits from the app to the tick
static volatile uint8_t s_q_drum[NQ], s_q_vel[NQ], s_q_kind[NQ];
static volatile uint8_t s_qw, s_qr;

// tick clock
static uint32_t s_clock, s_next_step, s_free;
static bool s_was_playing;

// export
static volatile int s_xs = XS_OFF;
static int16_t *s_xs_buf;
static uint32_t s_xs_n, s_xs_t0, s_xs_bpm;
static midi_t *s_xs_midi;

// ---------------------------------------------------------------- app state

// The fingers on the screen, from the touch points of each frame (multi-touch).
typedef struct {
    bool on;
    int16_t x, y, x0, y0;  // now, and at the down
    int8_t pad;            // the pad under the finger, -1 = none
    int8_t btn;            // the button that the finger pressed, -1 = none
    uint8_t vel;
    int64_t down_at, pad_at;  // the down; the time that the finger came onto its pad
} finger_t;
static finger_t s_fing[MAX_FINGERS];
static int64_t s_recent_at = -1000;  // the last finger down (to drop its event copy)
static int16_t s_recent_x, s_recent_y;
static bool s_inj;  // an event with no touch point (a test tap)
static int64_t s_touch_at = -1000, s_up_at = -1000;
// the loop before the last NEW or CLEAR: UNDO brings it back
static uint8_t s_backup[MAX_BARS][16][DK_COUNT];
static uint8_t s_backup_len;
static bool s_backup_ok;
static bool s_rec_new;                // the REC now is a NEW take (for the hint line)
static int64_t s_clear_at = -100000;  // the first tap on CLEAR
static bool s_lock;                   // the tune does not follow the tilt
static int64_t s_hit_t[8];
static int s_hit_n;
static int64_t s_knock_at = -1000, s_crash_at = -1000, s_last_hit_at;
static int s_knock_drum = -1;
static bool s_shaking;
static float s_tune_f;
static int s_press_btn = -1;
static int64_t s_taps[4];
static int s_ntaps;
static int64_t s_last;
static uint32_t s_saved[N_WORDS];

// visuals
typedef struct {
    float x, y, r, v, life;
    uint16_t hue;
} ring_t;
typedef struct {
    float x, y, vx, vy, life;
    uint16_t c;
} part_t;
static ring_t s_ring[N_RING];
static part_t s_part[N_PART];
static float s_flash[DK_COUNT];
static uint32_t s_seen[DK_COUNT], s_loop_seen[DK_COUNT];
static float s_kick_pulse, s_crash_flash, s_shake_amt;
static int s_sx, s_sy;
static char s_pop[16];
static float s_pop_t;
static uint16_t s_pop_c;
static char s_msg[64];
static int64_t s_msg_at = -10000;
static uint16_t c_text, c_dim, c_accent;

// app export
static int s_exp;
static int16_t *s_exp_buf;
static uint32_t s_exp_len;
static midi_t s_exp_midi;
static char s_exp_name[48];
static char s_exp_msg[48];
static int64_t s_exp_at;

// ---------------------------------------------------------------- helpers

static uint16_t drum_color(int d, int v)
{
    v = v < 0 ? 0 : v > 255 ? 255 : v;
    if (HUE[d] < 0) {
        return rgb((uint8_t)v, (uint8_t)v, (uint8_t)v);
    }
    return hsv(HUE[d], 190, v);
}

static uint32_t step_samples(void)
{
    uint32_t bpm = s_bpm < 60 ? 60 : s_bpm > 180 ? 180 : s_bpm;
    return AUDIO_SAMPLE_RATE * 60 / (bpm * 4);
}

static int loop_steps(void)
{
    return s_len * 16;
}

// the odd 16th notes come later with swing: 60% = 0.3 of a step
static uint32_t swing_of(int st, uint32_t step_len)
{
    return (st & 1) ? step_len * s_swing / 200 : 0;
}

static int tune_of(int d)
{
    return (d == DK_KICK || d == DK_TOM_LO || d == DK_TOM_HI) ? s_tune : 0;
}

static float frand(float a, float b)
{
    return a + (b - a) * (float)(esp_random() % 10000) / 10000.0f;
}

static void message(const char *m, int64_t now)
{
    snprintf(s_msg, sizeof(s_msg), "%s", m);
    s_msg_at = now;
}

// ---------------------------------------------------------------- audio tick

// A note for the MIDI export, if the export records now. d is in samples.
static void mlog(int drum, uint32_t d, int vel, uint32_t step_len)
{
    if (s_xs != XS_REC || !s_xs_midi) {
        return;
    }
    uint32_t t = s_clock + d - s_xs_t0;
    if (t >= s_xs_n) {
        return;
    }
    uint32_t e = t + step_len / 2 < s_xs_n ? t + step_len / 2 : s_xs_n;
    uint32_t k0 = (uint32_t)((uint64_t)t * s_xs_bpm * 96 / (60u * AUDIO_SAMPLE_RATE));
    uint32_t k1 = (uint32_t)((uint64_t)e * s_xs_bpm * 96 / (60u * AUDIO_SAMPLE_RATE));
    midi_note(s_xs_midi, k0, k1, 9, drum_gm_note(drum), vel);
}

static void sound(int drum, int vel, uint32_t d, bool from_loop, uint32_t step_len)
{
    drum_voice(s_kit, drum, vel, tune_of(drum), d);
    mlog(drum, d, vel, step_len);
    s_played[drum]++;
    if (from_loop) {
        s_loop_played[drum]++;
    }
}

// The loop step nearest to sample time t (with swing). ahead: the step did not play yet.
static int nearest_step(uint32_t t, uint32_t step_len, bool *ahead)
{
    int n = loop_steps();
    int64_t base = (int64_t)s_next_step - step_len;  // start of the step s_pos
    int best = s_pos;
    int64_t best_d = INT64_MAX;
    *ahead = false;
    for (int c = -1; c <= 2; c++) {
        int p = ((s_pos + c) % n + n) % n;
        int64_t at = base + (int64_t)c * step_len + swing_of(p % 16, step_len);
        int64_t dist = at > (int64_t)t ? at - (int64_t)t : (int64_t)t - at;
        if (dist < best_d) {
            best_d = dist;
            best = p;
            *ahead = c >= 1;
        }
    }
    return best;
}

static bool recording(void)
{
    return s_rec && s_playing && s_countin == 0 && s_pos >= 0;
}

static void grid_put(int p, int drum, int level)
{
    uint8_t *c = &s_grid[p / 16][p % 16][drum];
    int old = *c & 3;
    if (old == 0) {
        *c = (uint8_t)(level | (s_pass << 2));
    } else if (level > old) {
        *c = (uint8_t)((*c & ~3) | level);
    }
    s_pass_used = true;
}

// record a hit at sample time t
static void rec_at(int drum, int level, uint32_t t, uint32_t step_len)
{
    if (!recording()) {
        return;
    }
    bool ahead;
    int p = nearest_step(t, step_len, &ahead);
    grid_put(p, drum, level);
    if (ahead) {
        s_skip[p] |= (uint16_t)(1u << drum);
    }
}

static void live_hit(int drum, int vel, int kind, uint32_t step_len)
{
    switch (kind) {
    case K_CLICK:
        drum_voice(KIT_808, DK_RIM, vel, 12, 0);
        return;
    case K_FLAM: {
        uint32_t grace = AUDIO_SAMPLE_RATE * 28 / 1000;
        sound(drum, vel / 2, 0, false, step_len);
        sound(drum, 127, grace, false, step_len);
        rec_at(drum, 2, s_clock + grace, step_len);
        return;
    }
    case K_ROLL:
        // six 32nd notes that get louder
        for (int i = 0; i < 6; i++) {
            uint32_t d = (uint32_t)i * step_len / 2;
            sound(drum, 60 + i * 13, d, false, step_len);
            rec_at(drum, i == 5 ? 2 : 1, s_clock + d, step_len);
        }
        return;
    default:
        sound(drum, vel, 0, false, step_len);
        rec_at(drum, vel >= 110 ? 2 : 1, s_clock, step_len);
        return;
    }
}

static void do_step(uint32_t d, uint32_t step_len)
{
    bool playing = s_playing;
    if (playing != s_was_playing) {
        s_pos = -1;  // start (or stop) at bar 1
        if (!playing) {
            s_countin = 0;
        }
        memset(s_skip, 0, sizeof(s_skip));
    }
    s_was_playing = playing;
    s_free++;

    // export: stop after one loop
    if (s_xs == XS_REC && s_clock + d - s_xs_t0 >= s_xs_n) {
        s_xs = XS_DONE;
    }

    int phase;  // 16th in the bar, for swing and note repeat
    bool at_loop_step = false;
    if (playing && s_countin > 0) {
        int k = 16 - s_countin;
        if ((k & 3) == 0) {
            drum_voice(KIT_808, DK_RIM, k == 0 ? 127 : 90, 12, d);
        }
        s_countin = s_countin - 1;
        phase = k;
    } else if (playing) {
        int n = loop_steps();
        int p = s_pos + 1;
        if (p >= n) {
            p = 0;
            // a new loop while REC is on: a new pass for UNDO
            if (s_rec && s_pass_used && s_pass < 63) {
                s_pass = (uint8_t)(s_pass + 1);
                s_pass_used = false;
            }
        }
        s_pos = p;
        phase = p % 16;
        at_loop_step = true;
        if (s_xs == XS_WAIT && p == 0) {
            s_xs_t0 = s_clock + d;
            s_xs_bpm = s_bpm;
            audio_capture(s_xs_buf, s_xs_n, d);
            s_xs = XS_REC;
        }
        uint32_t sw = swing_of(phase, step_len);
        for (int dr = 0; dr < DK_COUNT; dr++) {
            if (s_skip[p] & (1u << dr)) {
                s_skip[p] &= (uint16_t)~(1u << dr);
                continue;
            }
            int lv = s_grid[p / 16][p % 16][dr] & 3;
            if (lv) {
                sound(dr, lv == 2 ? 124 : 92, d + sw, true, step_len);
            }
        }
        // a soft click on each beat while REC is on
        if (s_rec && (phase & 3) == 0) {
            drum_voice(KIT_808, DK_RIM, phase == 0 ? 60 : 35, 12, d);
        }
    } else {
        phase = (int)(s_free % 16);
    }
    uint32_t sw = swing_of(phase, step_len);

    // shaker: 16th notes while the board shakes
    int sv = s_shaker_vel;
    if (sv > 0) {
        sound(DK_SHAKER, sv, d + sw, true, step_len);
        if (at_loop_step && recording()) {
            grid_put(s_pos, DK_SHAKER, sv >= 110 ? 2 : 1);
        }
    }
    // note repeat of the held pads (one finger or more)
    uint16_t rm = s_repeat_mask;
    for (int rd = 0; rm && rd < DK_COUNT; rd++) {
        if (!(rm & (1u << rd))) {
            continue;
        }
        int rv = s_repeat_vel[rd];
        if (s_rpt != 0 || (phase & 1) == 0) {
            sound(rd, rv, d + sw, true, step_len);
            if (at_loop_step && recording()) {
                grid_put(s_pos, rd, rv >= 110 ? 2 : 1);
            }
        }
        if (s_rpt == 2) {
            sound(rd, rv * 3 / 4, d + sw + step_len / 2, true, step_len);
        }
    }
}

static void tick(void)
{
    uint32_t step_len = step_samples();
    // hits from the app: play them now, record them into the nearest step
    while (s_qr != s_qw) {
        uint8_t r = s_qr;
        int drum = s_q_drum[r], vel = s_q_vel[r], kind = s_q_kind[r];
        s_qr = (uint8_t)((r + 1) % NQ);
        if (drum < DK_COUNT) {
            live_hit(drum, vel, kind, step_len);
        }
    }
    uint32_t block_end = s_clock + AUDIO_BLOCK;
    while ((int32_t)(s_next_step - block_end) < 0) {
        uint32_t d = (int32_t)(s_next_step - s_clock) > 0 ? s_next_step - s_clock : 0;
        do_step(d, step_len);
        s_next_step += step_len;
    }
    s_clock = block_end;
}

// one last tick: the drums ring out by themselves
static void stop_tick(void)
{
    audio_set_tick(NULL);
}

// ---------------------------------------------------------------- hits from the app

static void post(int drum, int vel, int kind)
{
    uint8_t w = s_qw, n = (uint8_t)((w + 1) % NQ);
    if (n == s_qr) {
        return;  // full: drop the hit
    }
    s_q_drum[w] = (uint8_t)drum;
    s_q_vel[w] = (uint8_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel);
    s_q_kind[w] = (uint8_t)kind;
    s_qw = n;
}

static int pad_of_drum(int drum)
{
    for (int i = 0; i < N_PADS; i++) {
        if (PAD_DRUM[i] == drum) {
            return i;
        }
    }
    return -1;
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

static void pad_center(int i, int *x, int *y)
{
    int w, h;
    pad_box(i, x, y, &w, &h);
    *x += w / 2;
    *y += h / 2;
}

static void add_ring(float x, float y, float v, int hue)
{
    int k = 0;
    for (int i = 1; i < N_RING; i++) {
        if (s_ring[i].life < s_ring[k].life) {
            k = i;
        }
    }
    s_ring[k] = (ring_t){x, y, 4, v, 1.0f, (uint16_t)(hue < 0 ? 999 : hue)};
}

static void add_parts(float x, float y, int n, float speed, uint16_t c, float dir_x, float dir_y)
{
    for (int k = 0; k < n; k++) {
        int best = 0;
        for (int i = 1; i < N_PART; i++) {
            if (s_part[i].life < s_part[best].life) {
                best = i;
            }
        }
        float a = frand(0, 6.2832f);
        float s = frand(0.3f, 1.0f) * speed;
        s_part[best] = (part_t){x, y, fcos(a) * s + dir_x * speed, fsin(a) * s + dir_y * speed, frand(0.6f, 1.0f), c};
    }
}

static void pop(const char *text, uint16_t c)
{
    snprintf(s_pop, sizeof(s_pop), "%s", text);
    s_pop_t = 0.8f;
    s_pop_c = c;
}

// a hit with its picture: from a pad, or from the screen edge in the hit direction
static void hit_fx(int drum, int vel, float ox, float oy, float dx, float dy, float g)
{
    s_flash[drum] = 1.0f;
    float k = vel / 127.0f;
    add_ring(ox, oy, 160 + 140 * k, HUE[drum]);
    add_parts(ox, oy, 6 + (int)(10 * k), 90 + 120 * k, drum_color(drum, 255), dx, dy);
    float sh = g > 0 ? g * 2.5f : 3 * k;
    if (sh > s_shake_amt) {
        s_shake_amt = sh;
    }
    if (drum == DK_KICK) {
        s_kick_pulse = 1.0f;
    }
}

static void pad_hit(int pad, int vel)
{
    int drum = PAD_DRUM[pad];
    post(drum, vel, K_HIT);
    int x, y;
    pad_center(pad, &x, &y);
    hit_fx(drum, vel, (float)x, (float)y, 0, 0, 0);
    if (drum == DK_CRASH) {
        s_crash_flash = 0.6f;
    }
}

static int pad_at(int x, int y)
{
#if BOARD_ROUND
    // the hit box of a pad: the pad and half of the gap round it
    for (int i = 0; i < N_PADS; i++) {
        int px, py, pw, ph;
        pad_box(i, &px, &py, &pw, &ph);
        if (x >= px - PAD_GAP / 2 && x < px + pw + PAD_GAP / 2 && y >= py - PAD_GAP / 2 && y < py + ph + PAD_GAP / 2) {
            return i;
        }
    }
    return -1;
#else
    if (x < PAD_X0 || x >= PAD_X0 + PADS_W || y < PAD_Y0) {
        return -1;
    }
    int c = (x - PAD_X0) / (PAD_W + PAD_GAP);
    int r = (y - PAD_Y0) / (PAD_H + PAD_GAP);
    if (c > 3 || r > 1) {
        return -1;
    }
    return r * 4 + c;
#endif
}

// the top of a pad is loud, the bottom soft
static int pad_vel(int pad, int y)
{
    int x0, y0, pw, ph;
    pad_box(pad, &x0, &y0, &pw, &ph);
    int v = 127 - (y - y0) * 70 / ph;
    return v < 50 ? 50 : v > 127 ? 127 : v;
}

// the two rows of buttons: the count, the left end and the step of each row
#if BOARD_ROUND
// (drums_layout() sets the left end and the step of each row: the rows follow the chord of the circle)
static const int8_t BTN_ROW_N[2] = {7, 5};
static int16_t BTN_ROW_X[2], BTN_ROW_STEP[2];
#else
static const int8_t BTN_ROW_N[2] = {BTN_COLS, BTN_COLS};
static const int16_t BTN_ROW_X[2] = {BTN_X, BTN_X}, BTN_ROW_STEP[2] = {BTN_STEP, BTN_STEP};
#endif
#define BTN_GAP 3  // the gap between two buttons of a row

static int btn_row(int b)
{
    return b < BTN_ROW_N[0] ? 0 : 1;
}
static int btn_w(int b)
{
    return BTN_ROW_STEP[btn_row(b)] - BTN_GAP;
}

static void btn_rect(int b, int *x, int *y)
{
    int r = btn_row(b);
    *x = BTN_ROW_X[r] + (b - (r ? BTN_ROW_N[0] : 0)) * BTN_ROW_STEP[r];
    *y = BTN_Y0 + r * (BTN_H + 4);
}

// The hit zones fill the rows with no gap: a column is the step wide, a row BTN_H + 4 high (2 px over and under the
// button). The bottom row ends 2 px under its button (the Watcher: in the circle).
static int btn_at(int x, int y)
{
    if (y < BTN_Y0 - 2 || y >= BTN_Y0 + 2 * (BTN_H + 4) - 2) {
        return -1;
    }
    int r = (y - (BTN_Y0 - 2)) / (BTN_H + 4);
    if (x < BTN_ROW_X[r]) {
        return -1;
    }
    int c = (x - BTN_ROW_X[r]) / BTN_ROW_STEP[r];
    if (c >= BTN_ROW_N[r]) {
        return -1;
    }
    return (r ? BTN_ROW_N[0] : 0) + c;
}

// the first finger that holds pad i, or NULL
static const finger_t *pad_finger(int i)
{
    for (int k = 0; k < MAX_FINGERS; k++) {
        if (s_fing[k].on && s_fing[k].pad == i) {
            return &s_fing[k];
        }
    }
    return NULL;
}

// a pad that a finger holds now (for the flam), -1 = none
static int held_pad(void)
{
    for (int k = 0; k < MAX_FINGERS; k++) {
        if (s_fing[k].on && s_fing[k].pad >= 0) {
            return s_fing[k].pad;
        }
    }
    return -1;
}

// a finger presses button b now (to light it)
static bool btn_held(int b)
{
    for (int k = 0; k < MAX_FINGERS; k++) {
        if (s_fing[k].on && s_fing[k].btn == b) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- loop edit

// top pass number and the number of passes that UNDO can remove
static int passes(int *top)
{
    uint64_t seen = 0;
    *top = 0;
    for (int b = 0; b < MAX_BARS; b++) {
        for (int s = 0; s < 16; s++) {
            for (int d = 0; d < DK_COUNT; d++) {
                uint8_t c = s_grid[b][s][d];
                int p = c >> 2;
                if ((c & 3) && p) {
                    seen |= 1ull << p;
                    if (p > *top) {
                        *top = p;
                    }
                }
            }
        }
    }
    int n = 0;
    while (seen) {
        n += (int)(seen & 1);
        seen >>= 1;
    }
    return n;
}

static bool grid_empty(void)
{
    const uint8_t *g = &s_grid[0][0][0];
    for (size_t i = 0; i < sizeof(s_grid); i++) {
        if (g[i] & 3) {
            return false;
        }
    }
    return true;
}

static void undo(int64_t now)
{
    int top;
    passes(&top);
    if (!top) {
        if (s_backup_ok) {
            // the passes after NEW or CLEAR are gone: bring back the old loop
            memcpy(s_grid, s_backup, sizeof(s_grid));
            s_len = s_backup_len;
            s_backup_ok = false;
            memset(s_skip, 0, sizeof(s_skip));
            passes(&top);
            s_pass = (uint8_t)(top + 1 > 63 ? 63 : top + 1);
            s_pass_used = false;
            message("UNDO: THE OLD LOOP IS BACK", now);
            sfx_play(SFX_BACK);
            return;
        }
        message("NOTHING TO UNDO", now);
        sfx_play(SFX_BUMP);
        return;
    }
    for (int b = 0; b < MAX_BARS; b++) {
        for (int s = 0; s < 16; s++) {
            for (int d = 0; d < DK_COUNT; d++) {
                if ((s_grid[b][s][d] >> 2) == top) {
                    s_grid[b][s][d] = 0;
                }
            }
        }
    }
    s_pass = (uint8_t)top;
    s_pass_used = false;
    message("UNDO: LAST PASS REMOVED", now);
    sfx_play(SFX_BACK);
}

static bool bar_empty(int b)
{
    for (int s = 0; s < 16; s++) {
        for (int d = 0; d < DK_COUNT; d++) {
            if (s_grid[b][s][d] & 3) {
                return false;
            }
        }
    }
    return true;
}

static void change_len(void)
{
    int old = s_len;
    int len = old == 1 ? 2 : old == 2 ? 4 : 1;
    if (len > old) {
        // new bars that are empty get a copy of the loop
        for (int b = old; b < len; b++) {
            if (bar_empty(b)) {
                memcpy(s_grid[b], s_grid[b % old], sizeof(s_grid[0]));
            }
        }
    }
    s_len = (uint8_t)len;
}

// empty the loop; UNDO can bring it back (the last loop that was not empty)
static void clear_loop(void)
{
    if (!grid_empty()) {
        memcpy(s_backup, s_grid, sizeof(s_grid));
        s_backup_len = s_len;
        s_backup_ok = true;
    }
    memset(s_grid, 0, sizeof(s_grid));
    memset(s_skip, 0, sizeof(s_skip));
    s_pass = 1;
    s_pass_used = false;
}

static void clear_all(int64_t now)
{
    clear_loop();
    message(s_backup_ok ? "LOOP CLEARED - UNDO BRINGS IT BACK" : "LOOP CLEARED", now);
    sfx_play(SFX_CUT);
}

// NEW: a fresh take. The loop goes empty and REC starts (from stop: one bar of count-in).
static void new_take(int64_t now)
{
    clear_loop();
    if (!s_playing) {
        s_countin = 16;
        s_playing = true;
    }
    s_rec = true;
    s_rec_new = true;
    message("NEW TAKE - UNDO BRINGS THE OLD LOOP BACK", now);
    sfx_play(SFX_CUT);
}

static void default_groove(void)
{
    memset(s_grid, 0, sizeof(s_grid));
    static const uint8_t kick[] = {0, 6, 10};
    for (int i = 0; i < 3; i++) {
        s_grid[0][kick[i]][DK_KICK] = 2;
    }
    s_grid[0][4][DK_SNARE] = 1;
    s_grid[0][12][DK_SNARE] = 2;
    s_grid[0][12][DK_CLAP] = 1;
    for (int s = 0; s < 16; s += 2) {
        s_grid[0][s][DK_CHAT] = (s % 4 == 0) ? 2 : 1;
    }
    s_grid[0][14][DK_OHAT] = 1;
}

// ---------------------------------------------------------------- NVS

static void word_key(int i, char *k)
{
    snprintf(k, 8, "drm%02d", i);
}

static uint32_t pack_word(int b, int d)
{
    uint32_t w = 0;
    for (int s = 0; s < 16; s++) {
        w |= (uint32_t)(s_grid[b][s][d] & 3) << (2 * s);
    }
    return w;
}

static void load_state(void)
{
    uint32_t set = store_get("drm_set", 0);
    if (!(set & 0x80000000u)) {
        s_kit = KIT_808;
        s_bpm = 100;
        s_swing = 20;
        s_len = 1;
        s_rpt = 1;
        default_groove();
        memset(s_saved, 0, sizeof(s_saved));
    } else {
        s_kit = (uint8_t)(set & 0x7);
        s_bpm = (uint8_t)((set >> 3) & 0xFF);
        s_swing = (uint8_t)((set >> 11) & 0x7F);
        int lc = (int)((set >> 18) & 3);
        s_len = (uint8_t)(lc == 0 ? 1 : lc == 1 ? 2 : 4);
        s_rpt = (uint8_t)((set >> 20) & 3);
        s_lock = (set >> 22) & 1;
        int tn = (int)((set >> 23) & 15) - 5;
        s_tune = (int8_t)(tn < -5 || tn > 5 ? 0 : tn);
        for (int i = 0; i < N_WORDS; i++) {
            char k[8];
            word_key(i, k);
            uint32_t w = store_get(k, 0);
            s_saved[i] = w;
            int b = i / DK_COUNT, d = i % DK_COUNT;
            for (int s = 0; s < 16; s++) {
                int lv = (int)((w >> (2 * s)) & 3);
                s_grid[b][s][d] = (uint8_t)(lv > 2 ? 2 : lv);  // pass 0: not undoable
            }
        }
    }
    if (s_kit >= KIT_COUNT) {
        s_kit = 0;
    }
    if (s_bpm < 60 || s_bpm > 180) {
        s_bpm = 100;
    }
    if (s_swing > 60) {
        s_swing = 0;
    }
    if (s_rpt > 2) {
        s_rpt = 1;
    }
}

static void save_state(void)
{
    int lc = s_len == 1 ? 0 : s_len == 2 ? 1 : 2;
    // bit 22: LOCK; bits 23-26: the tune + 5 (kept for a lock, and for TUNE with no IMU)
    store_set("drm_set", 0x80000000u | s_kit | ((uint32_t)s_bpm << 3) | ((uint32_t)s_swing << 11) |
                                 ((uint32_t)lc << 18) | ((uint32_t)s_rpt << 20) | ((uint32_t)(s_lock ? 1 : 0) << 22) |
                                 ((uint32_t)(s_tune + 5) << 23));
    // write only the words that changed: NVS writes are slow
    for (int i = 0; i < N_WORDS; i++) {
        uint32_t w = pack_word(i / DK_COUNT, i % DK_COUNT);
        if (w != s_saved[i]) {
            char k[8];
            word_key(i, k);
            store_set(k, w);
            s_saved[i] = w;
        }
    }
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
    s_exp_len = step_samples() * (uint32_t)loop_steps();
    s_exp_buf = heap_caps_malloc(s_exp_len * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (!s_exp_buf || !midi_begin(&s_exp_midi, MIDI_EVENTS)) {
        export_free();
        export_fail("NOT ENOUGH MEMORY", now);
        return;
    }
    midi_program(&s_exp_midi, 9, 0);
    s_xs_buf = s_exp_buf;
    s_xs_n = s_exp_len;
    s_xs_midi = &s_exp_midi;
    s_xs = XS_WAIT;
    s_rec = false;
    s_countin = 0;
    s_playing = true;  // from stop: bar 1 starts now
    s_exp = EXP_RUN;
    sfx_play(SFX_CLICK);
}

static void export_cancel(void)
{
    if (s_exp == EXP_RUN) {
        s_xs = XS_OFF;
        audio_capture_stop();
        export_free();
    }
    s_exp = EXP_NONE;
}

static void export_update(int64_t now)
{
    if (s_exp == EXP_RUN) {
        if (s_xs == XS_DONE && !audio_capturing()) {
            // stop the loop: the flash writes can make the sound jump
            s_playing = false;
            s_xs = XS_OFF;
            export_next_name("drums", s_exp_name, sizeof(s_exp_name));
            if (export_save_async(s_exp_name, s_exp_buf, s_exp_len, AUDIO_SAMPLE_RATE, &s_exp_midi, s_bpm)) {
                s_exp_buf = NULL;  // the save task owns the buffers now
                s_exp = EXP_SAVE;
            } else {
                s_exp_buf = NULL;
                export_fail("COULD NOT SAVE", now);
            }
        } else if (s_xs == XS_OFF) {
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

// ---------------------------------------------------------------- app

#if BOARD_ROUND
// the half width of the circle that a box from row y0 to row y1 can use (the narrower end of the box)
static int drl_half(int y0, int y1)
{
    int r = gfx_w / 2, d0 = y0 - gfx_h / 2, d1 = y1 - gfx_h / 2;
    int d = abs(d0) > abs(d1) ? abs(d0) : abs(d1);
    return d >= r ? 0 : (int)sqrtf((float)(r * r - d * d));
}

// The round layout from gfx_w (466 on the 1.75C, 412 on the Watcher): the numbers are px at 466, scaled.
static void drums_layout(void)
{
    static int s_for;
    if (s_for == gfx_w) {
        return;
    }
    s_for = gfx_w;
    int u = gfx_w;  // the sizes below are u * n / 466
#define DS(n) (u * (n) / 466)
    s_L.title_b = DS(42);
    s_L.msg_b = DS(68);
    s_L.pad_y = DS(78);
    s_L.pad_h = DS(80);
    for (int r = 0; r < 2; r++) {
        int y0 = s_L.pad_y + r * (s_L.pad_h + PAD_GAP);
        int half = drl_half(y0, y0 + s_L.pad_h) - DS(8);
        s_L.pad_w[r] = (2 * half - 3 * PAD_GAP) / 4;
        s_L.pad_x[r] = gfx_w / 2 - (4 * s_L.pad_w[r] + 3 * PAD_GAP) / 2;
    }
    s_L.fx_cy = s_L.pad_y + s_L.pad_h + PAD_GAP / 2;
    s_L.strip_y = DS(254);
    s_L.strip_cw = DS(21);
    s_L.strip_x = gfx_w / 2 - (16 * s_L.strip_cw + 12) / 2;
    s_L.stat_y = DS(287);
    s_L.btn_h = DS(46);
    s_L.btn_y = DS(314);
    for (int r = 0; r < 2; r++) {
        int y0 = s_L.btn_y + r * (s_L.btn_h + 4);
        int half = drl_half(y0, y0 + s_L.btn_h) - DS(6);
        BTN_ROW_STEP[r] = (int16_t)(2 * half / BTN_ROW_N[r]);
        BTN_ROW_X[r] = (int16_t)(gfx_w / 2 - BTN_ROW_STEP[r] * BTN_ROW_N[r] / 2 + 1);
    }
    int half = drl_half(s_L.strip_y, s_L.strip_y + DS(56)) - DS(10);
    s_L.exp_x = gfx_w / 2 - half;
    s_L.exp_w = 2 * half;
#undef DS
}

// the first font of the list (big to small) in which s is at most w px wide (the last one if none)
static const mfont_t *drl_fit(const char *s, int w)
{
    static const mfont_t *const F[] = {&MF_N16, &MF_LABEL, &MF_SMALL};
    for (int i = 0; i < 2; i++) {
        if (mf_width(F[i], s, 0) <= w) {
            return F[i];
        }
    }
    return F[2];
}
#endif

static void drums_init(void)
{
    c_text = rgb(255, 255, 255);
    c_dim = rgb(140, 150, 190);
    c_accent = rgb(255, 220, 60);
    load_state();
}

static void drums_enter(int64_t now)
{
#if BOARD_ROUND
    drums_layout();
#endif
    JPLAY(DRUMS_OPEN);
    s_last = now;
    s_playing = false;
    s_rec = false;
    s_rec_new = false;
    s_countin = 0;
    s_pos = -1;
    s_repeat_mask = 0;
    s_shaker_vel = 0;
    memset(s_fing, 0, sizeof(s_fing));
    s_inj = false;
    s_press_btn = -1;
    s_clear_at = now - 100000;
    s_shaking = false;
    s_hit_n = 0;
    s_knock_drum = -1;
    s_exp = EXP_NONE;
    s_xs = XS_OFF;
    s_ntaps = 0;
    // the tune follows the tilt again, except when it is locked (or there is no tilt)
    if (imu_ok() && !s_lock) {
        s_tune = 0;
    }
    s_tune_f = s_tune;
    s_qr = s_qw;
    memset(s_skip, 0, sizeof(s_skip));
    for (int d = 0; d < DK_COUNT; d++) {
        s_seen[d] = s_played[d];
        s_loop_seen[d] = s_loop_played[d];
    }
    int top;
    passes(&top);
    s_pass = (uint8_t)(top + 1 > 63 ? 63 : top + 1);
    s_clock = 0;
    s_next_step = 0;
    s_was_playing = false;
    imu_set_level();
    imu_hits_clear();
    audio_set_tick(tick);
}

static void drums_leave(void)
{
    export_cancel();
    s_playing = false;
    s_repeat_mask = 0;
    s_shaker_vel = 0;
    memset(s_fing, 0, sizeof(s_fing));
    audio_set_tick(stop_tick);
    save_state();
}

static void tap_tempo(int64_t now)
{
    if (s_ntaps > 0 && now - s_taps[s_ntaps - 1] > 2000) {
        s_ntaps = 0;
    }
    if (s_ntaps == 4) {
        memmove(s_taps, s_taps + 1, 3 * sizeof(s_taps[0]));
        s_ntaps = 3;
    }
    s_taps[s_ntaps++] = now;
    post(DK_RIM, 100, K_CLICK);
    char buf[24];
    if (s_ntaps < 4) {
        snprintf(buf, sizeof(buf), "TAP %d OF 4", s_ntaps);
    } else {
        int64_t avg = (s_taps[3] - s_taps[0]) / 3;
        int bpm = avg > 0 ? (int)(60000 / avg) : s_bpm;
        if (bpm < 60) {
            bpm = 60;
        }
        if (bpm > 180) {
            bpm = 180;
        }
        s_bpm = (uint8_t)bpm;
        snprintf(buf, sizeof(buf), "TEMPO %d BPM", bpm);
    }
    message(buf, now);
}

static void press_button(int b, int64_t now)
{
    bool exporting = s_exp == EXP_RUN;
    switch (b) {
    case B_PLAY:
        if (exporting) {
            export_cancel();
        }
        s_playing = !s_playing;
        if (!s_playing) {
            s_rec = false;
            s_countin = 0;
        }
        break;
    case B_REC:
        if (exporting) {
            return;
        }
        if (s_rec) {
            s_rec = false;
            s_rec_new = false;
        } else {
            int top;
            passes(&top);
            s_pass = (uint8_t)(top + 1 > 63 ? 63 : top + 1);
            s_pass_used = false;
            if (!s_playing) {
                s_countin = 16;  // one bar of clicks, then bar 1
                s_playing = true;
            }
            s_rec = true;
            s_rec_new = false;
        }
        break;
    case B_NEW:
        if (exporting) {
            return;
        }
        new_take(now);
        return;
    case B_LOCK:
        if (imu_ok()) {
            s_lock = !s_lock;
            if (!s_lock) {
                s_tune_f = s_tune;  // no jump: the tilt takes over from here
            }
            if (s_lock) {
                char buf[64];
                snprintf(buf, sizeof(buf), "TUNE %+d LOCKED - THE TILT DOES NOTHING", s_tune);
                message(buf, now);
            } else {
                message("THE TUNE FOLLOWS THE TILT AGAIN", now);
            }
        } else {
            // no IMU: each tap changes the tune of the kick and the toms
            s_tune = (int8_t)(s_tune >= 5 ? -5 : s_tune + 1);
            s_tune_f = s_tune;
            post(DK_KICK, 110, K_HIT);
            s_flash[DK_KICK] = 1.0f;
        }
        break;
    case B_UNDO:
        undo(now);
        return;
    case B_LEN:
        if (exporting) {
            return;
        }
        change_len();
        break;
    case B_EXPORT:
        if (exporting) {
            export_cancel();
            sfx_play(SFX_BACK);
        } else if (s_exp != EXP_SAVE) {
            export_start(now);
        }
        return;
    case B_KIT:
        s_kit = (uint8_t)((s_kit + 1) % KIT_COUNT);
        post(DK_SNARE, 110, K_HIT);  // a sample of the new kit
        s_flash[DK_SNARE] = 1.0f;
        return;
    case B_BPM:
        if (exporting) {
            return;
        }
        tap_tempo(now);
        return;
    case B_SWING:
        s_swing = (uint8_t)(s_swing >= 60 ? 0 : s_swing + 10);
        break;
    case B_RPT:
        s_rpt = (uint8_t)((s_rpt + 1) % 3);
        break;
    case B_CLEAR:
        if (exporting) {
            return;
        }
        if (now - s_clear_at < CLEAR_CONFIRM_MS) {
            s_clear_at = now - 100000;
            clear_all(now);
        } else {
            s_clear_at = now;
            message("TAP CLEAR AGAIN TO EMPTY THE LOOP", now);
            sfx_play(SFX_BEEP);
        }
        return;
    }
    sfx_play(SFX_TICK);
}

// these buttons need exact timing: they act when the finger goes down; the others on a tap
static bool btn_on_down(int b)
{
    return b == B_PLAY || b == B_REC || b == B_BPM;
}

// The pads and the buttons come from the touch points (track_fingers), so that two
// fingers work. The events are used only when there is no touch point at all (a tap
// from the self-test or from the console), else each touch would act two times.
static void drums_input(const input_event_t *ev)
{
    int x = ev->x, y = ev->y;
    int64_t now = ev->t_ms;
    switch (ev->kind) {
    case IN_DOWN: {
        int16_t px[MAX_FINGERS], py[MAX_FINGERS];
        bool seen = input_points(px, py, MAX_FINGERS) > 0 ||
                    (now - s_recent_at < 250 && abs(x - s_recent_x) < 40 && abs(y - s_recent_y) < 40);
        s_inj = !seen;
        if (!s_inj) {
            break;
        }
        s_touch_at = now;
        int p = pad_at(x, y);
        if (p >= 0) {
            pad_hit(p, pad_vel(p, y));
        }
        int b = btn_at(x, y);
        s_press_btn = b;
        if (btn_on_down(b)) {
            press_button(b, now);
        }
        break;
    }
    case IN_UP:
        if (s_inj) {
            s_up_at = now;
            s_press_btn = -1;
        }
        break;
    case IN_TAP: {
        if (!s_inj) {
            break;
        }
        int b = btn_at(x, y);
        if (b >= 0 && !btn_on_down(b)) {
            press_button(b, now);
        }
        break;
    }
    default:
        break;
    }
}

// a finger comes onto pad p at (x, y): a hit, and the note repeat waits REPEAT_MS
static void finger_on_pad(finger_t *f, int p, int y, int64_t now)
{
    f->pad = (int8_t)p;
    if (p < 0) {
        return;
    }
    f->vel = (uint8_t)pad_vel(p, y);
    f->pad_at = now;
    pad_hit(p, f->vel);
}

static void finger_down(finger_t *f, int x, int y, int64_t now)
{
    memset(f, 0, sizeof(*f));
    f->on = true;
    f->x = f->x0 = (int16_t)x;
    f->y = f->y0 = (int16_t)y;
    f->down_at = now;
    f->pad = -1;
    f->btn = -1;
    s_touch_at = now;
    s_recent_at = now;
    s_recent_x = (int16_t)x;
    s_recent_y = (int16_t)y;
    int p = pad_at(x, y);
    if (p >= 0) {
        finger_on_pad(f, p, y, now);
        return;
    }
    int b = btn_at(x, y);
    if (b >= 0) {
        f->btn = (int8_t)b;
        if (btn_on_down(b)) {
            press_button(b, now);
        }
    }
}

static void finger_move(finger_t *f, int x, int y, int64_t now)
{
    f->x = (int16_t)x;
    f->y = (int16_t)y;
    if (f->pad >= 0) {
        // a finger that slides onto another pad hits it; off the pads, the repeat stops
        int p = pad_at(x, y);
        if (p != f->pad) {
            finger_on_pad(f, p, y, now);
        }
    } else if (f->btn >= 0) {
        // a button acts only for a tap that stays on it (in its hit zone)
        if (abs(x - f->x0) > SLOP_PX || abs(y - f->y0) > SLOP_PX || btn_at(x, y) != f->btn) {
            if (!btn_on_down(f->btn)) {
                f->btn = -1;
            }
        }
    }
}

static void finger_up(finger_t *f, int64_t now)
{
    s_up_at = now;
    if (f->btn >= 0 && !btn_on_down(f->btn) && now - f->down_at < 800) {
        press_button(f->btn, now);
    }
    f->on = false;
}

// Match the touch points of this frame to the fingers of the last frame (the nearest
// pairs first): a point with no finger = a new finger, a finger with no point = up.
static void track_fingers(int64_t now)
{
    int16_t px[MAX_FINGERS], py[MAX_FINGERS];
    int n = input_points(px, py, MAX_FINGERS);
    int lx[MAX_FINGERS], ly[MAX_FINGERS];
    bool used[MAX_FINGERS] = {false}, kept[MAX_FINGERS] = {false};
    for (int i = 0; i < n; i++) {
        gfx_touch_to_logical(px[i], py[i], &lx[i], &ly[i]);
    }
    for (;;) {
        int bi = -1, bk = -1;
        int best = MATCH_PX * MATCH_PX;
        for (int k = 0; k < MAX_FINGERS; k++) {
            if (!s_fing[k].on || kept[k]) {
                continue;
            }
            for (int i = 0; i < n; i++) {
                if (used[i]) {
                    continue;
                }
                int dx = lx[i] - s_fing[k].x, dy = ly[i] - s_fing[k].y;
                int d = dx * dx + dy * dy;
                if (d <= best) {
                    best = d;
                    bi = i;
                    bk = k;
                }
            }
        }
        if (bi < 0) {
            break;
        }
        used[bi] = kept[bk] = true;
        finger_move(&s_fing[bk], lx[bi], ly[bi], now);
    }
    for (int k = 0; k < MAX_FINGERS; k++) {
        if (s_fing[k].on && !kept[k]) {
            finger_up(&s_fing[k], now);
        }
    }
    for (int i = 0; i < n; i++) {
        if (used[i]) {
            continue;
        }
        for (int k = 0; k < MAX_FINGERS; k++) {
            if (!s_fing[k].on) {
                finger_down(&s_fing[k], lx[i], ly[i], now);
                break;
            }
        }
    }
    // note repeat: the drums of all the pads that a finger holds long enough
    uint16_t mask = 0;
    for (int k = 0; k < MAX_FINGERS; k++) {
        const finger_t *f = &s_fing[k];
        if (!f->on || f->pad < 0 || now - f->pad_at <= REPEAT_MS) {
            continue;
        }
        int d = PAD_DRUM[f->pad];
        s_repeat_vel[d] = f->vel;
        mask |= (uint16_t)(1u << d);
    }
    s_repeat_mask = mask;
}

// IMU hits: knocks, jerks, rolls, flams, crashes and the shaker
static void gestures(int64_t now)
{
    imu_hit_t h;
    while (imu_pop_hit(&h)) {
        int64_t ht = h.t_us > 0 ? h.t_us / 1000 : now;
        // a touch on the screen also jerks the board
        if (llabs(ht - s_touch_at) < TOUCH_QUIET_MS || llabs(ht - s_up_at) < TOUCH_QUIET_MS * 2 / 3) {
            continue;
        }
        // many hits close together: the board shakes
        if (s_hit_n == 8) {
            memmove(s_hit_t, s_hit_t + 1, 7 * sizeof(s_hit_t[0]));
            s_hit_n = 7;
        }
        s_hit_t[s_hit_n++] = ht;
        int recent = 0;
        for (int i = 0; i < s_hit_n; i++) {
            if (ht - s_hit_t[i] <= SHAKE_WIN_MS) {
                recent++;
            }
        }
        if (recent >= SHAKE_HITS) {
            s_shaking = true;
        }
        s_last_hit_at = now;

        float ax = fabsf(h.x), ay = fabsf(h.y), az = fabsf(h.z);
        if (h.g >= CRASH_G) {
            if (ht - s_crash_at > 400) {
                s_crash_at = ht;
                post(DK_CRASH, 127, K_HIT);
                hit_fx(DK_CRASH, 127, PADS_W / 2.0f, FX_CY, 0, 0, h.g);
                add_ring(PADS_W / 2.0f, FX_CY, 380, HUE[DK_CRASH] + 30);
                add_ring(PADS_W / 2.0f, FX_CY, 260, 45);
                add_parts(PADS_W / 2.0f, FX_CY, 30, 260, rgb(255, 240, 200), 0, 0);
                s_crash_flash = 1.0f;
                pop("CRASH!!", rgb(255, 120, 220));
            }
            continue;
        }
        if (s_shaking) {
            continue;  // the shaker plays now
        }

        int vel = 55 + (int)((h.g - 1.3f) * 30);
        vel = vel < 40 ? 40 : vel > 127 ? 127 : vel;
        int hp = held_pad();
        if (hp >= 0) {
            // a knock while a finger holds a pad: a flam with an accent
            int drum = PAD_DRUM[hp];
            post(drum, vel, K_FLAM);
            int x, y;
            pad_center(hp, &x, &y);
            hit_fx(drum, 127, (float)x, (float)y, 0, 0, h.g);
            pop("FLAM!", drum_color(drum, 255));
            continue;
        }
        int drum;
        float ox, oy, dx = 0, dy = 0;
        if (az >= ax && az >= ay) {
            drum = DK_KICK;
            ox = PADS_W / 2.0f;
            oy = FX_CY;
        } else if (ay >= ax) {
            drum = DK_SNARE;
            ox = PADS_W / 2.0f;
            oy = h.y < 0 ? 0.0f : (float)(SCR_H - 1);
            dy = h.y < 0 ? 0.6f : -0.6f;
        } else {
            drum = h.x < 0 ? DK_TOM_LO : DK_TOM_HI;
            ox = h.x < 0 ? 0.0f : (float)PADS_W;
            oy = FX_CY;
            dx = h.x < 0 ? 0.6f : -0.6f;
        }
        if (drum == s_knock_drum && ht - s_knock_at < ROLL_MS) {
            post(drum, vel, K_ROLL);
            hit_fx(drum, 127, ox, oy, dx, dy, h.g);
            pop("ROLL!", drum_color(drum, 255));
            s_knock_drum = -1;
            continue;
        }
        post(drum, vel, K_HIT);
        hit_fx(drum, vel, ox, oy, dx, dy, h.g);
        s_knock_drum = drum;
        s_knock_at = ht;
    }
    // the shaker stops a little after the last hit
    float sh = imu_shake();
    if (s_shaking && now - s_last_hit_at > 400 && sh < 1.2f) {
        s_shaking = false;
    }
    int sv = 0;
    if (s_shaking) {
        sv = 35 + (int)(sh * 22);
        sv = sv > 127 ? 127 : sv;
    }
    s_shaker_vel = sv;
}

static void drums_update(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (dt < 0) {
        dt = 0;
    }

    track_fingers(now);
    if (imu_ok()) {
        gestures(now);
        // tilt forward/back: tune, with a little hysteresis (LOCK keeps the tune)
        if (!s_lock) {
            float tx, ty;
            imu_tilt_logical(&tx, &ty);
            float want = -ty * 12.5f;
            if (fabsf(want - s_tune_f) > 0.7f) {
                s_tune_f = roundf(want);
            }
            if (s_tune_f > 5) {
                s_tune_f = 5;
            }
            if (s_tune_f < -5) {
                s_tune_f = -5;
            }
            s_tune = (int8_t)s_tune_f;
        }
    }
    if (!s_rec) {
        s_rec_new = false;
    }
    export_update(now);

    // lights and pictures for the hits that the tick played
    for (int d = 0; d < DK_COUNT; d++) {
        if (s_played[d] != s_seen[d]) {
            s_seen[d] = s_played[d];
            s_flash[d] = 1.0f;
            if (d == DK_KICK) {
                s_kick_pulse = 1.0f;
            }
        }
        if (s_loop_played[d] != s_loop_seen[d]) {
            s_loop_seen[d] = s_loop_played[d];
            int p = pad_of_drum(d);
            if (p >= 0) {
                int x, y;
                pad_center(p, &x, &y);
                add_ring((float)x, (float)y, 110, HUE[d]);
                add_parts((float)x, (float)y, 3, 70, drum_color(d, 255), 0, 0);
            }
        }
        s_flash[d] -= dt * 4;
        if (s_flash[d] < 0) {
            s_flash[d] = 0;
        }
    }
    for (int i = 0; i < N_RING; i++) {
        ring_t *r = &s_ring[i];
        if (r->life <= 0) {
            continue;
        }
        r->r += r->v * dt;
        r->life -= dt * 2.2f;
    }
    for (int i = 0; i < N_PART; i++) {
        part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 260 * dt;
        p->life -= dt * 1.6f;
    }
    s_kick_pulse -= dt * 5;
    if (s_kick_pulse < 0) {
        s_kick_pulse = 0;
    }
    s_crash_flash -= dt * 2.5f;
    if (s_crash_flash < 0) {
        s_crash_flash = 0;
    }
    s_shake_amt -= dt * 30;
    if (s_shake_amt < 0) {
        s_shake_amt = 0;
    }
    int a = (int)s_shake_amt;
    s_sx = a ? (int)(esp_random() % (2 * a + 1)) - a : 0;
    s_sy = a ? (int)(esp_random() % (2 * a + 1)) - a : 0;
    if (s_pop_t > 0) {
        s_pop_t -= dt;
    }
}

// ---------------------------------------------------------------- drawing

// The small text: the anti-aliased MF_SMALL face (capitals of about 9 px), y is the top as for the 7 px pixel font
// (no size-1 pixel text).
#if BOARD_ROUND
#define SM_F MF_LABEL  // (the round frame: a bigger face; y is still the top)
#define SM_B 14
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

// the narrow places (the button names, the gestures): the MF_TINY face
// the top line: above the pads (the CoreS3 pads start at y 13)
#define HDR_Y (PAD_Y0 > 20 ? 4 : PAD_Y0 - 12)

static void tiny_in(int x, int w, int y, const char *s, uint16_t c)
{
    mf_text_c(&MF_TINY, x + w / 2, y + 8, s, c, 255, 0);
}

static void draw_pad(int i, int64_t now)
{
    int d = PAD_DRUM[i];
    int x, y, PW, PH;
    pad_box(i, &x, &y, &PW, &PH);
    x += s_sx;
    y += s_sy;
    int v = 118 + (int)(s_flash[d] * 137);  // (brighter pads at rest)
    // the top half is a little brighter: the top is loud
    gfx_fill_rect(x, y, PW, PH / 2, drum_color(d, v + 18));
    gfx_fill_rect(x, y + PH / 2, PW, PH - PH / 2, drum_color(d, v));
    gfx_fill_rect(x, y, PW, 3, drum_color(d, v + 80));
    gfx_fill_rect(x, y + PH - 3, PW, 3, drum_color(d, v / 2));
    bool held = pad_finger(i) != NULL;
    bool rpt = held && (s_repeat_mask & (1u << d));
    if (held) {
        gfx_frame_rect(x, y, PW, PH, 2, rgb(255, 255, 255));
        if (rpt) {
            char buf[12];
            snprintf(buf, sizeof(buf), "RPT %s", RPT_NAMES[s_rpt]);
            sm_in(x, PW, y + PAD_RPT_Y, buf, rgb(255, 255, 255));
        }
    }
#if BOARD_ROUND
    mf_text_c(&MF_N16, x + PW / 2 + 1, y + PAD_NAME_Y + 18, DRUM_NAMES[d], rgb(0, 0, 0), 255, 0);
    mf_text_c(&MF_N16, x + PW / 2, y + PAD_NAME_Y + 17, DRUM_NAMES[d], rgb(255, 255, 255), 255, 0);
    if (GESTURE[d] && imu_ok() && !rpt) {
        const mfont_t *gf = mf_width(&MF_LABEL, GESTURE[d], 0) <= PW - 4 ? &MF_LABEL : &MF_TINY;
        mf_text_c(gf, x + PW / 2, y + PH - 8, GESTURE[d], drum_color(d, 22), 255, 0);
    }
#else
    gfx_text_center_in(x + 1, PW, y + PAD_NAME_Y + 1, DRUM_NAMES[d], PAD_TS, rgb(0, 0, 0));
    gfx_text_center_in(x, PW, y + PAD_NAME_Y, DRUM_NAMES[d], PAD_TS, rgb(255, 255, 255));
#if BOARD_BAR_SCREEN
    if (GESTURE[d]) {
#else
    // the small pad of the CoreS3 has room for the repeat text or the gesture
    if (GESTURE[d] && imu_ok() && !rpt) {
#endif
        // (the anti-aliased MF_TINY face, dark on the pad: the 7 px pixel font was too small)
        mf_text_c(&MF_TINY, x + PW / 2, y + PH - 5, GESTURE[d], drum_color(d, 22), 255, 0);
    }
#endif
    if (tune_of(d) && s_tune) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%+d", s_tune);
        sm(x + PW - mf_width(&SM_F, buf, 0) - 3, y + PAD_TUNE_Y, buf, rgb(255, 255, 255));
    }
}

static void draw_fx(void)
{
    for (int i = 0; i < N_RING; i++) {
        const ring_t *r = &s_ring[i];
        if (r->life <= 0) {
            continue;
        }
        int v = (int)(r->life * 255);
        uint16_t c = r->hue == 999 ? rgb((uint8_t)v, (uint8_t)v, (uint8_t)v) : hsv(r->hue % 360, 200, v);
        int ro = (int)r->r;
        if (ro > 400) {
            continue;
        }
        int th = 2 + (int)(r->life * 3);
        gfx_ring((int)r->x + s_sx, (int)r->y + s_sy, ro, ro > th ? ro - th : 0, c);
    }
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        int sz = p->life > 0.5f ? 3 : 2;
        gfx_fill_rect((int)p->x, (int)p->y, sz, sz, p->c);
    }
}

static void draw_strip(int64_t now)
{
    int x0 = STRIP_X, y0 = STRIP_Y;
    int pos = s_pos;
    int bar = (s_playing && pos >= 0 && s_countin == 0) ? pos / 16 : 0;
    gfx_fill_rect(x0, y0, 16 * STRIP_CW, 27, rgb(18, 20, 38));
    for (int q = 0; q < 4; q += 2) {
        gfx_fill_rect(x0 + q * 4 * STRIP_CW, y0, 4 * STRIP_CW, 27, rgb(26, 29, 52));
    }
    for (int s = 0; s < 16; s++) {
        for (int d = 0; d < DK_COUNT; d++) {
            int lv = s_grid[bar][s][d] & 3;
            if (lv) {
                gfx_fill_rect(x0 + s * STRIP_CW + 1, y0 + 1 + d * 2, STRIP_CW - 2, 2,
                              drum_color(d, lv == 2 ? 255 : 150));
            }
        }
    }
    if (s_playing && pos >= 0 && s_countin == 0) {
        int st = pos % 16;
        gfx_frame_rect(x0 + st * STRIP_CW, y0, STRIP_CW, 27, 1, rgb(255, 255, 255));
        gfx_fill_rect(x0 + st * STRIP_CW, y0 + 25, STRIP_CW, 2, s_rec ? rgb(255, 60, 70) : rgb(255, 255, 255));
    }
    // bars of the loop, the bar on the strip is bright
    for (int b = 0; b < s_len; b++) {
        gfx_fill_rect(x0 + 16 * STRIP_CW + 3, y0 + 1 + b * 7, 6, 5, b == bar ? c_accent : rgb(60, 64, 100));
    }
}

// a small padlock (9 x 11): closed, or with the shackle open
static void padlock(int x, int y, bool closed, uint16_t c)
{
    gfx_fill_rect(x, y + 5, 9, 6, c);
    gfx_fill_rect(x + 1, y, 2, 6, c);
    gfx_fill_rect(x + 3, y, 3, 2, c);
    if (closed) {
        gfx_fill_rect(x + 6, y, 2, 6, c);
    } else {
        gfx_fill_rect(x + 6, y - 2, 2, 3, c);
    }
}

#if BOARD_ROUND
// the round status line: the kit, the tempo, the swing, the tune and the G meter, in the middle of the frame
static void draw_status(void)
{
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%s  %d BPM  SW %d%%", KIT_NAMES[s_kit], s_bpm, s_swing);
    if (s_tune || s_lock) {
        snprintf(buf + n, sizeof(buf) - n, "  TUNE %+d%s", s_tune, s_lock && imu_ok() ? " LOCK" : "");
    }
    int mw = imu_ok() ? gfx_w * 70 / 466 : 0, gap = mw ? 14 : 0;
    const mfont_t *f = mf_width(&MF_N16, buf, 0) + mw + gap <= s_L.exp_w ? &MF_N16 : &MF_LABEL;
    int tw = mf_width(f, buf, 0), x = gfx_w / 2 - (tw + gap + mw) / 2;
    mf_text(f, x, STAT_Y + f->asc, buf, (s_tune || s_lock) ? c_text : c_dim, 255, 0);
    if (!mw) {
        return;  // no IMU: no G meter
    }
    int mx = x + tw + gap, my = STAT_Y + f->asc / 2 - 4;
    float g = imu_shake();
    int w = (int)(g / 5.0f * mw);
    w = w > mw ? mw : w;
    gfx_fill_rect(mx, my, mw, 9, rgb(30, 32, 55));
    uint16_t gc = g >= CRASH_G ? rgb(255, 70, 90) : (s_shaking ? rgb(120, 230, 120) : rgb(90, 140, 255));
    gfx_fill_rect(mx, my, w, 9, gc);
    gfx_fill_rect(mx + (int)(CRASH_G / 5.0f * mw), my - 1, 1, 11, rgb(255, 255, 255));
}
#else
static void draw_status(void)
{
    char buf[48];
    snprintf(buf, sizeof(buf), "%s %dBPM SW%d%%", KIT_NAMES[s_kit], s_bpm, s_swing);
    sm(STAT_X, STAT_Y, buf, c_dim);
    if (s_tune || s_lock) {
        // "TUNE+2", or "TUNE[lock]+2" when it is locked (it must end before the G meter); it starts after the
        // line before it (a long kit name pushed that line under the word TUNE)
        int tx = STAT_X + mf_width(&SM_F, buf, 0) + 6;
        if (tx < STAT_X + 112) {
            tx = STAT_X + 112;
        }
        sm(tx, STAT_Y, "TUNE", c_accent);
        tx += mf_width(&SM_F, "TUNE", 0);
        if (s_lock && imu_ok()) {
            padlock(tx + 2, STAT_Y - 3, true, c_accent);
            tx += 12;
        }
        snprintf(buf, sizeof(buf), "%+d", s_tune);
        sm(tx, STAT_Y, buf, c_accent);
    }
#if !BOARD_BAR_SCREEN
    if (!imu_ok()) {
        return;  // no IMU: no G meter
    }
#endif
    // G meter: the shake level, the mark is the crash level
    int mx = METER_X, mw = 76;
    float g = imu_shake();
    int w = (int)(g / 5.0f * mw);
    w = w > mw ? mw : w;
    sm(mx - 10, STAT_Y, "G", c_dim);
    gfx_fill_rect(mx, STAT_Y, mw, 7, rgb(30, 32, 55));
    uint16_t gc = g >= CRASH_G ? rgb(255, 70, 90) : (s_shaking ? rgb(120, 230, 120) : rgb(90, 140, 255));
    gfx_fill_rect(mx, STAT_Y, w, 7, gc);
    gfx_fill_rect(mx + (int)(CRASH_G / 5.0f * mw), STAT_Y - 1, 1, 9, rgb(255, 255, 255));
}
#endif

static void draw_export(int64_t now)
{
#if BOARD_ROUND
    // (3 lines of the bigger face: the box is higher)
    int x = EXP_X, y = EXP_Y, w = s_L.exp_w, h = 56, L1 = 4, L2 = 21, L3 = 38, BAR = 21;
#else
    int x = EXP_X, y = EXP_Y, w = SCR_W - EXP_X - 2, h = 38, L1 = 4, L2 = 16, L3 = 27, BAR = 15;
#endif
    gfx_fill_rect(x, y, w, h, rgb(20, 24, 48));
    gfx_frame_rect(x, y, w, h, 1, s_exp == EXP_FAIL ? rgb(230, 70, 80) : c_accent);
    char buf[80];
    switch (s_exp) {
    case EXP_RUN:
        if (s_xs == XS_WAIT) {
            sm(x + 5, y + L1, "EXPORT STARTS AT BAR 1", c_text);
        } else {
            int pct = (int)((uint64_t)audio_captured() * 100 / (s_exp_len ? s_exp_len : 1));
            snprintf(buf, sizeof(buf), "RECORDING THE LOOP %d%%", pct);
            sm(x + 5, y + L1, buf, ((now / 250) & 1) ? rgb(255, 90, 90) : c_text);
            gfx_fill_rect(x + 5, y + BAR, (w - 10) * pct / 100, 5, rgb(255, 80, 80));
        }
        sm(x + 5, y + L3 - 1, "PLAY ALONG: IT GOES IN TOO", c_dim);
        break;
    case EXP_SAVE: {
        int pct = export_progress();
        pct = pct < 0 ? 0 : pct;
        snprintf(buf, sizeof(buf), "SAVING %d%%", pct);
        sm(x + 5, y + L1, buf, c_text);
        gfx_fill_rect(x + 5, y + BAR, (w - 10) * pct / 100, 5, c_accent);
        break;
    }
    case EXP_DONE: {
        const char *name = strrchr(s_exp_name, '/');
        snprintf(buf, sizeof(buf), "SAVED %s WAV+MIDI", name ? name + 1 : s_exp_name);
        sm(x + 5, y + L1, buf, rgb(120, 240, 140));
        if (wifi_web_ip()) {
            snprintf(buf, sizeof(buf), "GET IT: http://%s", wifi_web_ip());
            sm(x + 5, y + L2, buf, c_accent);
            sm(x + 5, y + L3, "(ALSO AS MP3)", c_dim);
        } else {
            sm(x + 5, y + L2, "TO DOWNLOAD: SETUP > WIFI", c_dim);
            sm(x + 5, y + L3, "OR SETUP > HOTSPOT", c_dim);
        }
        break;
    }
    case EXP_FAIL:
        sm(x + 5, y + L1, "EXPORT", rgb(230, 70, 80));
        sm(x + 5, y + L2 + 1, s_exp_msg, c_text);
        break;
    }
}

static void draw_buttons(int64_t now)
{
    int top;
    int npass = passes(&top);
    bool confirm = now - s_clear_at < CLEAR_CONFIRM_MS;
    for (int b = 0; b < N_BTN; b++) {
        int x, y;
        btn_rect(b, &x, &y);
        int bw = btn_w(b);
        bool active = (b == B_PLAY && s_playing) || (b == B_REC && s_rec && !s_rec_new) ||
                      (b == B_NEW && s_rec && s_rec_new) || (b == B_EXPORT && s_exp == EXP_RUN) ||
                      (b == B_LOCK && s_lock && imu_ok()) || (b == B_CLEAR && confirm);
        uint16_t on_c = b == B_PLAY ? rgb(40, 160, 80) : b == B_LOCK ? rgb(170, 120, 20) : rgb(200, 40, 50);
        bool hot = s_press_btn == b || btn_held(b);
        gfx_fill_rect(x, y, bw, BTN_H, hot ? c_accent : (active ? on_c : rgb(40, 44, 75)));
        gfx_frame_rect(x, y, bw, BTN_H, 1, rgb(90, 100, 160));
        int cx = x + bw / 2;
        uint16_t fg = hot ? rgb(0, 0, 0) : rgb(255, 255, 255);
        const char *title = "";
        char val[12] = "";
        switch (b) {
        case B_PLAY:
            if (s_playing) {
                gfx_fill_rect(cx - 7, y + 12 + BTN_DY, 14, 14, fg);
            } else {
                for (int j = 0; j < 16; j++) {
                    int w = j < 8 ? j : 16 - j;
                    gfx_fill_rect(cx - 5, y + 11 + BTN_DY + j, w + 1, 1, fg);
                }
            }
            title = s_playing ? "STOP" : "PLAY";
            break;
        case B_REC:
            if (s_countin > 0 && !s_rec_new) {
                snprintf(val, sizeof(val), "%d", (s_countin + 3) / 4);
            } else {
                bool blink = s_rec && !s_rec_new && ((now / 300) & 1);
                gfx_fill_circle(cx - 3, y + 19 + BTN_DY, 7, blink ? rgb(255, 255, 255) : rgb(230, 60, 70));
                gfx_fill_rect(cx + 6, y + 18 + BTN_DY, 7, 3, fg);  // "+": it adds to the loop
                gfx_fill_rect(cx + 8, y + 16 + BTN_DY, 3, 7, fg);
            }
            title = "REC+";
            break;
        case B_NEW:
            if (s_countin > 0 && s_rec_new) {
                snprintf(val, sizeof(val), "%d", (s_countin + 3) / 4);
            } else {
                bool blink = s_rec && s_rec_new && ((now / 300) & 1);
                gfx_ring(cx, y + 19 + BTN_DY, 9, 6, blink ? rgb(255, 255, 255) : rgb(230, 60, 70));
                gfx_fill_circle(cx, y + 19 + BTN_DY, 4, blink ? rgb(255, 255, 255) : rgb(230, 60, 70));
            }
            title = "NEW";
            break;
        case B_UNDO:
            title = "UNDO";
            snprintf(val, sizeof(val), "%d", npass + (s_backup_ok ? 1 : 0));
            break;
        case B_LOCK:
            snprintf(val, sizeof(val), "%+d", s_tune);
            if (imu_ok()) {
                title = "LOCK";
#if BOARD_BAR_SCREEN
                padlock(x + bw - 11, y + 31, s_lock, fg);  // between the value and the title
#else
                padlock(x + bw - 12, y + 3, s_lock, fg);
#endif
            } else {
                title = "TUNE";
            }
            break;
        case B_LEN:
            title = "BARS";
            snprintf(val, sizeof(val), "%d", s_len);
            break;
        case B_EXPORT:
            gfx_fill_rect(cx - 2, y + 7 + BTN_DY, 4, 12, fg);
            for (int j = 0; j < 6; j++) {
                gfx_fill_rect(cx - 6 + j, y + 17 + BTN_DY + j, 12 - 2 * j, 1, fg);
            }
            gfx_fill_rect(cx - 11, y + 27 + BTN_DY, 22, 3, fg);
            gfx_fill_rect(cx - 11, y + 23 + BTN_DY, 3, 5, fg);
            gfx_fill_rect(cx + 8, y + 23 + BTN_DY, 3, 5, fg);
            title = "EXPORT";
            break;
        case B_KIT:
            title = "KIT";
            snprintf(val, sizeof(val), "%s", KIT_NAMES[s_kit]);
            break;
        case B_BPM:
            title = "BPM";
            snprintf(val, sizeof(val), "%d", s_bpm);
            break;
        case B_SWING:
            title = "SWING";
            snprintf(val, sizeof(val), "%d%%", s_swing);
            break;
        case B_RPT:
            title = "REPEAT";
            snprintf(val, sizeof(val), "%s", RPT_NAMES[s_rpt]);
            break;
        case B_CLEAR:
            title = "CLEAR";
            snprintf(val, sizeof(val), confirm ? "SURE?" : "X2");
            break;
        }
#if BOARD_ROUND
        // (the smooth faces: the value on top, the title at the bottom of the button)
        const mfont_t *tf = mf_width(&MF_LABEL, title, 0) <= bw - 4 ? &MF_LABEL : &MF_TINY;
        mf_text_c(tf, x + bw / 2, y + BTN_H - 4, title, hot ? rgb(0, 0, 0) : c_dim, 255, 0);
        if (val[0]) {
            mf_text_c(drl_fit(val, bw - 4), x + bw / 2, y + 22, val, fg, 255, 0);
        }
#else
        tiny_in(x, bw, y + BTN_H - 11, title, hot ? rgb(0, 0, 0) : c_dim);
        if (val[0]) {
#if BTN_VS > 2
            // (the Tab5: a bigger value when it fits)
            int sc = gfx_text_width(val, BTN_VS) <= bw - 4 ? BTN_VS : gfx_text_width(val, 2) <= bw - 4 ? 2 : 1;
            gfx_text_center_in(x, bw, y + (sc == BTN_VS ? 10 : sc == 2 ? 13 : 17) + BTN_DY, val, sc, fg);
#else
            int sc = gfx_text_width(val, 2) <= bw - 4 ? 2 : 1;
            gfx_text_center_in(x, bw, y + (sc == 2 ? 13 : 17) + BTN_DY, val, sc, fg);
#endif
        }
#endif
    }
}

static void drums_render(int64_t now)
{
    // background: dark, a red pulse on the kick, a white flash on a crash
    int f = (int)(26 * s_kick_pulse), cf = (int)(90 * s_crash_flash);
    int r = 10 + f + cf, g = 8 + cf, b = 22 + f / 2 + cf;
    gfx_fill(rgb((uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b)));

#if BOARD_ROUND
    drums_layout();
    mf_text_c(&MF_N20, gfx_w / 2, s_L.title_b, "DRUMS", c_accent, 255, 0);
    {
        // the message line under the title (the top cap is narrow: the text gets the face that fits)
        const char *m = HINT;
        uint16_t mc = c_dim;
        if (now - s_msg_at < 1600) {
            m = s_msg;
            mc = c_text;
        } else if (s_shaking) {
            m = "SHAKER!";
            mc = rgb(120, 230, 120);
        } else if (s_rec) {
            m = s_rec_new ? "NEW TAKE: PLAY THE PADS" : "REC+: HITS ADD TO THE LOOP";
            mc = ((now / 400) & 1) ? rgb(255, 90, 90) : rgb(255, 160, 160);
        }
        int mw = 2 * drl_half(s_L.msg_b - 16, s_L.msg_b) - 16;
        mf_text_c(drl_fit(m, mw), gfx_w / 2, s_L.msg_b, m, mc, 255, 0);
    }
#else
    sm(PAD_X0, HDR_Y, "DRUMS", c_accent);
    if (now - s_msg_at < 1600) {
        sm(MSG_X + 8, HDR_Y, s_msg, c_text);
    } else if (s_rec) {
        // which REC runs now: a fresh take, or more on the old loop
        uint16_t rc = ((now / 400) & 1) ? rgb(255, 90, 90) : rgb(255, 160, 160);
        sm(MSG_X + 8, HDR_Y,
           s_rec_new ? "NEW TAKE: PLAY THE PADS - REC+ ADDS MORE LATER" : "REC+: YOUR HITS ADD TO THE LOOP", rc);
    } else {
        sm(MSG_X + 8, HDR_Y, HINT, c_dim);
    }
    if (s_shaking) {
        sm(SHAKER_X, HDR_Y, "SHAKER!", rgb(120, 230, 120));
    }
#endif

    for (int i = 0; i < N_PADS; i++) {
        draw_pad(i, now);
    }
    draw_fx();
    // count-in: the beats that are left, big over the pads
#if BOARD_ROUND
    // the count-in and the pop words in the smooth big faces, in the middle of the pads
    if (s_countin > 0) {
        char buf[12];
        snprintf(buf, sizeof(buf), "%d", (s_countin + 3) / 4);
        mf_text_oc(&MF_N34, gfx_w / 2, FX_CY + 17, buf, rgb(255, 80, 90), rgb(0, 0, 0), 3, 0);
    }
    if (s_pop_t > 0) {
        const mfont_t *pf = s_pop_t > 0.65f ? &MF_N34 : &MF_N28;
        mf_text_oc(pf, gfx_w / 2, FX_CY + pf->asc / 2, s_pop, ((int)(s_pop_t * 12) & 1) ? rgb(255, 255, 255) : s_pop_c,
                   rgb(0, 0, 0), 3, 0);
    }
#else
    if (s_countin > 0) {
        char buf[12];
        snprintf(buf, sizeof(buf), "%d", (s_countin + 3) / 4);
        gfx_text_center_in(PAD_X0 + 3, PADS_W, CNT_Y + 3, buf, 7, rgb(0, 0, 0));
        gfx_text_center_in(PAD_X0, PADS_W, CNT_Y, buf, 7, rgb(255, 80, 90));
    }
    if (s_pop_t > 0) {
        int sc = s_pop_t > 0.65f ? 5 : 4;
        int y = POP_Y - sc * 2;
        gfx_text_center_in(PAD_X0 + 3, PADS_W, y + 3, s_pop, sc, rgb(0, 0, 0));
        gfx_text_center_in(PAD_X0, PADS_W, y, s_pop, sc, ((int)(s_pop_t * 12) & 1) ? rgb(255, 255, 255) : s_pop_c);
    }
#endif

    // the export box covers the strip and the status line
    if (s_exp != EXP_NONE) {
        draw_export(now);
    } else {
        draw_strip(now);
        draw_status();
    }
    draw_buttons(now);
}

// ---------------------------------------------------------------- the menu icon (smooth shapes of tfdraw)
#include "tfdraw/tfdraw.h"

// one pixel row of a smooth shape: the shape covers l[k] .. r[k] in each of 4 rows of samples (l > r: none there)
TFD_FN void drm_row(int y, const float *l, const float *r, uint16_t c, int al)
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
TFD_FN void drm_oval(float cx, float cy, float rx, float ry, uint16_t c, int al)
{
    float l[4], r[4];
    for (int y = tfd_fl(cy - ry); y < tfd_ce(cy + ry); y++) {
        for (int k = 0; k < 4; k++) {
            float d = (y + 0.125f + k * 0.25f - cy) / ry, h2 = 1 - d * d, hw = h2 > 0 ? rx * sqrtf(h2) : -1;
            l[k] = cx - hw;
            r[k] = cx + hw;
        }
        drm_row(y, l, r, c, al);
    }
}
// a convex polygon (n points as x, y pairs, at most 16) with a smooth edge
TFD_FN void drm_cvx(const float *p, int n, uint16_t c, int al)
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
        drm_row(y, l, r, c, al);
    }
}
// a straight bar of width w from (x0, y0) to (x1, y1), with square ends (cheaper than a line with round ends)
TFD_FN void drm_bar(float x0, float y0, float x1, float y1, float w, uint16_t c, int al)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) {
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    drm_cvx(p, 4, c, al);
}
// one stick of the icon: from the hand (hx, hy) to the tip, which is up (lift 1) or on the head (lift 0)
static void drums_icon_stick(float hx, float hy, float tx, float ty, float lift, float u)
{
    float ex = tx + (hx > tx ? 4 : -4) * u * lift, ey = ty - 16 * u * lift;
    drm_bar(hx, hy, ex, ey, 3.6f * u, rgb(150, 96, 52), 256);
    drm_bar(hx, hy - 0.8f * u, ex, ey - 0.8f * u, 1.4f * u, rgb(240, 196, 140), 256);
    tfd_disc(ex, ey, 2.4f * u, rgb(250, 228, 190), 256);
}
// THE ICON: a red snare drum; two sticks hit it in turn (four hits in 2 s), the head shakes, sparks and notes fly up.
static void drums_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 2.0f), q = fmodf(t, 0.5f) / 0.5f;
    int side = (int)(p / 0.5f) & 1;  // (the stick that hits now: 0 = left, 1 = right)
    float cx = x + 50 * u, hy = y + 50 * u, by = y + 78 * u;
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    tfd_vgrad(x, y, s, s, rgb(92, 30, 96), rgb(20, 6, 26));
    // the drum: the shell (red, a light band on the left, a dark one on the right), the chrome rims, the head
    float hit = 1 - q * 3;
    if (hit < 0) {
        hit = 0;
    }
    drm_oval(cx, by, 31 * u, 9 * u, rgb(110, 14, 30), 256);
    tfd_rect((int)(cx - 31 * u), (int)hy, (int)(62 * u), (int)(by - hy), rgb(200, 30, 50), 256);
    tfd_rect((int)(cx - 24 * u), (int)hy, (int)(7 * u), (int)(by - hy), rgb(236, 80, 90), 256);
    tfd_rect((int)(cx + 18 * u), (int)hy, (int)(9 * u), (int)(by - hy), rgb(150, 20, 40), 256);
    drm_oval(cx, by - 2 * u, 31.5f * u, 9 * u, rgb(200, 204, 216), 256);
    tfd_rect((int)(cx - 31.5f * u), (int)(by - 6 * u), (int)(63 * u), (int)(4 * u), rgb(200, 204, 216), 256);
    for (int k = -2; k <= 2; k++) {
        float lx = cx + k * 12.5f * u * (1 - 0.06f * k * k);
        tfd_rrect((int)(lx - 2 * u), (int)(hy + 9 * u), (int)(4 * u), (int)(9 * u), (int)(1.5f * u), rgb(230, 232, 240),
                  256);
        tfd_rect((int)(lx - 0.6f * u), (int)(hy + 9 * u), (int)(1.2f * u + 0.5f), (int)(by - hy - 13 * u),
                 rgb(170, 170, 186), 200);
    }
    drm_oval(cx, hy, 32 * u, 10 * u, rgb(170, 174, 190), 256);
    drm_oval(cx, hy - 0.6f * u, 30.5f * u, 9 * u, rgb(236, 238, 246), 256);
    drm_oval(cx, hy, 28 * u, 7.6f * u * (1 - 0.1f * hit), rgb(244, 236, 214), 256);
    drm_oval(cx - 6 * u, hy - 2.4f * u, 12 * u, 2.6f * u, rgb(255, 252, 240), 230);
    // the sticks: the one of this beat goes down to the head, the other one waits up
    float rise = fminf(1, q / 0.45f), fq = q < 0.6f ? 0 : (q - 0.6f) / 0.4f, fall = 1 - fq * fq;
    rise = rise * (2 - rise);
    drums_icon_stick(x + 8 * u, y + 22 * u, cx - 10 * u, hy, side ? fall : rise, u);
    drums_icon_stick(x + 92 * u, y + 22 * u, cx + 10 * u, hy, side ? rise : fall, u);
    // the hit: sparks and a note that goes up
    float sx = cx + (side ? 10 : -10) * u;
    if (q < 0.35f) {
        float f = q / 0.35f;
        for (int k = 0; k < 6; k++) {
            float an = -0.3f - k * 0.5f;
            tfd_disc(sx + fcos(an) * (3 + f * 14) * u, hy + fsin(an) * (3 + f * 10) * u, (1.6f - f * 1.2f) * u + 0.3f,
                     rgb(255, 230, 120), (int)(250 * (1 - f)));
        }
    }
    float ny = y + (34 - q * 22) * u, nx = cx + (side ? 22 : -24) * u + fsin(q * 6.28f) * 2 * u;
    int na = (int)(255 * (1 - q));
    drm_oval(nx, ny, 3.4f * u, 2.6f * u, rgb(255, 214, 90), na);
    tfd_rect((int)(nx + 2.2f * u), (int)(ny - 11 * u), (int)(1.4f * u + 0.5f), (int)(11 * u), rgb(255, 214, 90), na);
    tfd_rect((int)(nx + 2.2f * u), (int)(ny - 11 * u), (int)(4 * u), (int)(2 * u), rgb(255, 214, 90), na);
    tfd_noclip();
}

// the screen stays on while the loop plays
static bool drums_awake(void)
{
    return s_playing;
}

const app_t app_drums = {
        .name = "DRUMS",
        .landscape = true,
        .needs = 0,             // the pads play all the drums; the IMU adds the gestures
        .round = APP_ROUND_HI,  // (the round boards: the round layout of drums_layout())
        .init = drums_init,
        .enter = drums_enter,
        .leave = drums_leave,
        .input = drums_input,
        .update = drums_update,
        .render = drums_render,
        .draw_icon = drums_icon,
        .awake = drums_awake,
        .run = true,  // the settings panel: the pattern plays on under it
};
