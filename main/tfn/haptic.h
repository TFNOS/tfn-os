#pragma once
// THE VIBRATION: the motor of the board (BOARD_HAPTIC of boards/<kind>/board_caps.h; the M5Stack StopWatch has one).
// On a board with no motor, each call does nothing and haptic_ready() is false: an app can call these names on all
// boards.
// The user sets the strength in SETUP (VIBRATION: OFF, LIGHT, NORMAL, STRONG) and the ticks of the touch UI (TOUCH
// VIBRATION). The system makes some vibrations by itself: the effects of sfx_play() (a hit, a crash, a win ...),
// the clicks of the UI (sfx_ui()), the notices and the alarms (audio_alert()), the keys of the board.
// An app adds its own: haptic_play() for a pattern, haptic_pulse() for one pulse.
#include <stdbool.h>

typedef enum {
    HAPTIC_TICK,     // a very light tick: a key of the keyboard, a step of a list, a click of the UI
    HAPTIC_KEY,      // a push of a key of the board
    HAPTIC_TAP,      // a tap on a button, a placed piece
    HAPTIC_BUMP,     // a light hit: a wall, a bounce, a landing
    HAPTIC_HIT,      // a strong hit: a crash, a shot that hits the player
    HAPTIC_BOOM,     // an explosion: a strong rumble that fades
    HAPTIC_SUCCESS,  // two short pulses: a goal, a level done, a win
    HAPTIC_FAIL,     // a long buzz that fades: a loss, the end of the game
    HAPTIC_ALERT,    // a notice: two pulses
    HAPTIC_ALARM,    // an alarm or a timer: a long pattern (about 1.3 s)
    HAPTIC_COUNT
} haptic_t;

// Play a pattern. A weaker pattern does not cut a stronger one that plays now.
void haptic_play(haptic_t h);
// One pulse: ms 1..2000, strength 1..100 (a part of the strength that the user set)
void haptic_pulse(int ms, int strength);
// Stop the motor now.
void haptic_stop(void);
// true = the board has a motor and VIBRATION is not OFF
bool haptic_ready(void);
