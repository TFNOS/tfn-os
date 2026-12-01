#pragma once

// The walkie engine of TALKIE (an app file of the store) and the OS. The OS has the calls between the boards
// (main/walkie_call.c), the web page of the board and the voice of the browser (main/web_walkie.c). The app has the
// screen, the talk and the voice between two paired boards (net2).

#include <stdbool.h>
#include <stdint.h>
#include "friends.h"

enum {
    WK_CALL_OPEN,
    WK_CALL_ASK,
    WK_CALL_IGNORE
};
int walkie_call_mode(void);  // store "wk_call" (default ASK)
void walkie_call_set_mode(int m);
bool walkie_call_ring(void);  // store "wk_ring": the ring of a call (default on)
void walkie_call_set_ring(bool on);

// The caller: call the friend friends_get(i); stop the call (it sends CANCEL); the state of the call.
typedef enum {
    WKC_IDLE,
    WKC_CALLING,
    WKC_DECLINED,
    WKC_BUSY,
    WKC_NO_ANSWER
} wkc_state_t;
void walkie_call_start(int friend_idx);
void walkie_call_stop(void);
void walkie_call_done(void);  // the boards are paired: the call ends (no CANCEL)
wkc_state_t walkie_call_state(int *friend_idx, int64_t *since_ms);

// The board that answered: the friend to pair with (the app takes it each frame while it waits; -1 = none).
int walkie_call_take_answer(void);

// The app gives its state to the OS each frame (NULL when it leaves): a call from another board gets BUSY while the
// boards are paired, and the web page of the board shows it.
enum {
    WK_TALK_NONE,  // nobody talks
    WK_TALK_ME,    // this board talks
    WK_TALK_THEM   // the other board talks
};
typedef struct {
    bool paired;             // the boards are paired (net2: HOST or CLIENT)
    char peer[FRIEND_NAME];  // the name of the other board
    uint8_t talk;            // WK_TALK_*
    bool hear_them;          // this board hears the other board
    bool they_hear_me;       // the other board hears this board
} walkie_state_t;
void walkie_state_set(const walkie_state_t *st);
// A switch request of the web page of the board: which = 0 (I HEAR THEM) or 1 (THEY HEAR ME). Returns -1 (no
// request), 0 (off) or 1 (on); the request goes when the app takes it.
int walkie_web_take(int which);

// A browser listens to this board or talked in the last 2 s (TALKIE keeps its voice at the start; main.c keeps the
// speaker and the radio on while the screen is off).
bool web_audio_active(void);
