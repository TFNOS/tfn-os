#pragma once

// The TALKIE and FRIENDS part of the board web page (http://<board>/walkie, in the menu of the
// board page): LISTEN (the microphone of this board in the browser), HOLD TO TALK (the browser
// microphone to this board), the TALKIE switches, the friends. The APIs (with CORS) are for the
// central manager on the PC (manager/): /api/boards, /api/walkie, /api/friends, /ws/audio.

#include <stdbool.h>
#include "tfn/walkie.h"

void web_walkie_register(void *h);  // h: the httpd_handle_t of wifi.c
// main.c, after the app draws: a "WEB LISTENS" bar while a browser listens (the board shows it).
void web_walkie_overlay(void);
