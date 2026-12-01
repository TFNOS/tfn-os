#pragma once
// The calls of the walkie engine (TALKIE, an app file of the store): another board calls this board, also when this
// board has another app open.
// - The call comes as a UDP packet from the address of the friend on the LAN or on the VPN (lan.c), each 1.5 s, for
//   30 s at most. The caller API (walkie_call_start) sends the same packets.
// - The board that gets the call: with no TALKIE installed, the caller sees "NOT NOW" (DECLINE). When TALKIE is open
//   (and not paired), it answers at once. Else the setting (store "wk_call") decides: OPEN = TALKIE opens at once,
//   ASK = a question on the screen (ANSWER / NOT NOW, with a ring), IGNORE = the caller sees "NOT NOW". A board in a
//   talk or in a game for 2 boards answers BUSY.
// - Only friends (FRIENDS) can call.
// - WAKE (the TALKIE inbox of the manager): the manager sends it when the user talks on the page and the
//   board does not show TALKIE. The board opens TALKIE at once (no question; IGNORE still says no; a talk or a game for
//   2 boards answers BUSY); TALKIE then pairs with the manager, which keeps the voice until then. With no TALKIE
//   installed, the board answers DECLINE.
#include <stdbool.h>
#include <stdint.h>

#include "tfn/walkie.h"

// At the start of the board (it takes the call packets of lan.c).
void walkie_call_init(void);
// Each frame, the app task (sysui_update calls it).
void walkie_call_update(int64_t now);

// TALKIE is open and paired with a board now (a call from another board gets BUSY).
bool walkie_paired(void);
// TALKIE is open now
bool walkie_app_open(void);
// Open the app file TALKIE; false: it is not installed on this board.
bool walkie_open(void);
// The web page (web_walkie.c): the state of TALKIE as JSON (returns the length), and a switch request
// (0 = I HEAR THEM, 1 = THEY HEAR ME) that the app takes in its next update (walkie_web_take).
int walkie_web_state(char *out, int max);
void walkie_web_set(int which, bool on);
