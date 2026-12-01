#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "tfn/pad_config.h"

// Settings of the GAMEPAD app: 6 profiles, the active profile and the Bluetooth name. The public part (the app
// reads it) is in tfn/pad_config.h. The web page /pad edits them (wifi.c calls the functions below).

// All 6 profiles, the active one and the Bluetooth name as JSON. Returns the length.
// Strings are escaped (also < > &), so the text is safe in a page.
int pad_config_json(char *buf, int len);
// An application/x-www-form-urlencoded body from the web page. Fields: name (the
// Bluetooth name), active (0..5), and p<i>_<key> for the profile fields (the keys of
// the JSON). Missing fields keep their value. A bad value rejects the whole body
// (returns false, nothing changes). Else it saves to NVS and applies at once.
bool pad_config_set_form(const char *body, int len);
// The full HTML page for "/pad".
const char *pad_config_page(void);

const char *pad_bt_name(void);
// A new Bluetooth name from bt_pad_set_name() (an app, for example the panel of BT KEYS): it is saved, so it stays after
// a restart, and the web page /pad shows it. The same name, or a name that is not printable ASCII: no change.
void pad_config_keep_bt_name(const char *name);
// The console (console_input.c): "padcal" and "padlog N" for the app (tfn/pad_config.h)
void pad_cal_ask(void);
void pad_log_set(int64_t until_ms);
