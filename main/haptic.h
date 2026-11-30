#pragma once
// THE VIBRATION: the OS view (tfn/haptic.h is the public part).
#include <stdbool.h>
#include "tfn/haptic.h"

// the strength of SETUP > VIBRATION (store "hap"): 0 = OFF, 1 = LIGHT, 2 = NORMAL (the default), 3 = STRONG
int haptic_level(void);
void haptic_set_level(int level);
// SETUP > TOUCH VIBRATION (store "hap_ui"): the ticks of the clicks of the UI and of the keyboard (default ON)
bool haptic_ui_on(void);
void haptic_set_ui(bool on);
// the console "quiet 1": no vibration (a silent test on the desk); "quiet 0": the settings again
void haptic_quiet(bool quiet);
// the sound hooks of audio.c: the effect of sfx_play() (sfx_t), a click of the UI (sfx_ui()), an alert of n ms
void haptic_sfx(int sfx);
void haptic_ui(void);
void haptic_alert(int ms);
