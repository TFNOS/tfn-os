// TALKIE: a walkie-talkie between two boards with one big push to talk button (ESP-NOW and the LAN, net2; the friend
// from FRIENDS). An app file of the store. It is for a child: give the board one friend in the manager, and TALKIE as
// the startup app of its profile.
//
// - It pairs at once with any friend that has TALKIE open (its HELLO has the "auto" flag), and with the manager (the
//   WAKE of the manager opens TALKIE: main/walkie_call.c). A call from another board opens it too.
// - PUSH TO TALK: hold the big button and talk; the other board plays it. One talker at a time: a press while the
//   other board talks gives a busy sound. The release plays a short "over" sound.
// - MONITOR: the web page of the board (/walkie, main/web_walkie.c) sets "I HEAR THEM" (the microphone of the other
//   board comes to this board) and "THEY HEAR ME" (the other way). A talk pauses the monitor (no feedback).
// - The sound: the microphone (24 kHz) to 8 kHz, IMA ADPCM (4 bits), 50 ms in a packet (20 packets a second). The
//   other board decodes it, makes 24 kHz again and plays it through the voice stream of the audio, after a start
//   buffer of 120 ms. A lost packet = 50 ms of silence.
// - The HOST (net2: the lower MAC) keeps the state (who talks, the two monitor switches) and sends it each 150 ms and
//   at each change; the CLIENT sends its requests.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/friends.h"
#include "tfn/gfx.h"
#include "tfn/input.h"
#include "tfn/kfont.h"
#include "tfn/lan.h"
#include "tfn/link.h"
#include "tfn/mfont.h"
#include "tfn/net2.h"
#include "tfn/settings.h"
#include "tfn/uikit.h"
#include "tfn/walkie.h"

#define NET_ID  'W'
#define K_CMD   (N2_K_APP + 0)  // the CLIENT: a request {CMD_*, the value}
#define K_VOICE (N2_K_APP + 1)  // 50 ms of voice
#define K_ALIVE (N2_K_APP + 2)  // the CLIENT: "still here" (the HOST gets no other packet when all is quiet)
enum {
    CMD_TALK = 1,
    CMD_MON_H2C,
    CMD_MON_C2H
};
enum {
    TK_NONE,
    TK_HOST,
    TK_CLIENT
};

#define SR8      8000
#define PKT_N    400  // samples at 8 kHz in a packet (50 ms)
#define START_MS 120  // the start buffer of the receiver

typedef struct {
    uint8_t talk;              // TK_*
    uint8_t mon_h2c, mon_c2h;  // the monitor switches (HOST to CLIENT, CLIENT to HOST)
    uint8_t seq;               // a new number at each change
} wstate_t;

typedef struct {
    uint16_t seq;
    int16_t pred;
    uint8_t idx, n2;  // the ADPCM state at the start; n2 = the bytes of data
    uint8_t data[PKT_N / 2];
} wvoice_t;

static wstate_t s_ws;             // the state (the HOST owns it; the CLIENT gets it)
static bool friend_on_lan(void);  // (QUIET: below)
static n2_role_t s_role;
static int64_t s_now, s_state_at, s_rx_at, s_busy_at, s_ask_at, s_alive_at;
static bool s_down;  // the finger is on the talk button
static bool s_want;  // the CLIENT asked to talk
static char s_peer_name[FRIEND_NAME];
static float s_rx_level, s_tx_level;

// ---------------------------------------------------------------- IMA ADPCM
static const int16_t STEP[89] = {
        7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,   28,
        31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,  118,
        130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,  494,
        544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878, 2066,
        2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845, 8630,
        9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t IDX[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};
typedef struct {
    int pred, idx;
} adpcm_t;

static int adpcm_step(adpcm_t *s, int code)
{
    int st = STEP[s->idx], d = st >> 3;
    if (code & 4) {
        d += st;
    }
    if (code & 2) {
        d += st >> 1;
    }
    if (code & 1) {
        d += st >> 2;
    }
    s->pred += (code & 8) ? -d : d;
    if (s->pred > 32767) {
        s->pred = 32767;
    }
    if (s->pred < -32768) {
        s->pred = -32768;
    }
    s->idx += IDX[code];
    if (s->idx < 0) {
        s->idx = 0;
    }
    if (s->idx > 88) {
        s->idx = 88;
    }
    return s->pred;
}
static int adpcm_code(adpcm_t *s, int x)
{
    int st = STEP[s->idx], diff = x - s->pred, code = 0;
    if (diff < 0) {
        code = 8;
        diff = -diff;
    }
    if (diff >= st) {
        code |= 4;
        diff -= st;
    }
    if (diff >= st >> 1) {
        code |= 2;
        diff -= st >> 1;
    }
    if (diff >= st >> 2) {
        code |= 1;
    }
    adpcm_step(s, code);
    return code;
}

// ---------------------------------------------------------------- the microphone (the mic task)
// 24 kHz to 8 kHz: the mean of 3 samples, with a gain of 2 (the microphone is quiet)
#define MRING 4096
static int16_t s_mring[MRING];
static volatile uint32_t s_mw, s_mr;
static int s_macc, s_mcnt;
static void mic_tap(const int16_t *s, int n)
{
    uint32_t w = s_mw;
    for (int i = 0; i < n; i++) {
        s_macc += s[i];
        if (++s_mcnt < 3) {
            continue;
        }
        int v = s_macc * 2 / 3;
        s_macc = s_mcnt = 0;
        if (v > 32767) {
            v = 32767;
        }
        if (v < -32768) {
            v = -32768;
        }
        if (w - s_mr < MRING) {
            s_mring[w++ % MRING] = (int16_t)v;
        }
    }
    s_mw = w;
}

// ---------------------------------------------------------------- send and receive
static adpcm_t s_enc;
static uint16_t s_tx_seq;
static int me(void)
{
    return s_role == N2_HOST ? TK_HOST : TK_CLIENT;
}
static bool mon_from_me(void)
{
    return s_role == N2_HOST ? s_ws.mon_h2c : s_ws.mon_c2h;
}
static bool mon_from_them(void)
{
    return s_role == N2_HOST ? s_ws.mon_c2h : s_ws.mon_h2c;
}
static int them(void)
{
    return s_role == N2_HOST ? TK_CLIENT : TK_HOST;
}
// this board sends its microphone: it talks, or the monitor to the other board is on (no talk)
static bool i_send(void)
{
    return s_ws.talk == me() || (s_ws.talk == TK_NONE && mon_from_me());
}
// this board plays the voice of the other board
static bool i_play(void)
{
    return s_ws.talk == them() || (s_ws.talk == TK_NONE && mon_from_them());
}

static void send_voice(void)
{
    // whole packets of what the microphone has; nothing when this board does not send
    while (s_mw - s_mr >= PKT_N) {
        if (!i_send()) {
            s_mr = s_mw;
            return;
        }
        wvoice_t p;
        p.seq = s_tx_seq++;
        p.pred = (int16_t)s_enc.pred;
        p.idx = (uint8_t)s_enc.idx;
        p.n2 = PKT_N / 2;
        float e = 0;
        for (int i = 0; i < PKT_N; i += 2) {
            int a = s_mring[s_mr++ % MRING], b = s_mring[s_mr++ % MRING];
            e += (float)a * a + (float)b * b;
            p.data[i / 2] = (uint8_t)(adpcm_code(&s_enc, a) | adpcm_code(&s_enc, b) << 4);
        }
        s_tx_level = sqrtf(e / PKT_N) / 32768.0f;
        net2_send(K_VOICE, &p, (int)sizeof p);
    }
}

static uint16_t s_rx_seq;
static bool s_rx_on;
static int16_t s_last;  // the last sample (for the line to the next one)
static void play8(const int16_t *x, int n)
{
    // 8 kHz to 24 kHz: a straight line between the samples
    int16_t out[PKT_N * 3];
    int k = 0;
    for (int i = 0; i < n; i++) {
        int a = s_last, b = x[i];
        out[k++] = (int16_t)((2 * a + b) / 3);
        out[k++] = (int16_t)((a + 2 * b) / 3);
        out[k++] = (int16_t)b;
        s_last = x[i];
    }
    audio_stream_write(out, k);
}
static void play_silence(int n8)
{
    int16_t z[PKT_N];
    memset(z, 0, sizeof z);
    while (n8 > 0) {
        int n = n8 > PKT_N ? PKT_N : n8;
        play8(z, n);
        n8 -= n;
    }
}
static void rx_voice(const wvoice_t *p)
{
    if (!i_play()) {
        return;  // (this board talks: no sound back)
    }
    if (!s_rx_on || s_now - s_rx_at > 400) {
        // a new talk: the start buffer
        audio_stream_clear();
        s_last = 0;
        play_silence(SR8 * START_MS / 1000);
        s_rx_on = true;
    } else {
        uint16_t gap = (uint16_t)(p->seq - s_rx_seq - 1);
        if (gap > 0 && gap < 6) {
            play_silence(gap * PKT_N);  // lost packets
        }
    }
    s_rx_seq = p->seq;
    s_rx_at = s_now;
    // the clock of the other board can be a little faster: keep the buffer short
    if (audio_stream_fill() > AUDIO_SAMPLE_RATE * 4 / 10) {
        return;
    }
    adpcm_t d = {p->pred, p->idx};
    int16_t x[PKT_N];
    float e = 0;
    int n = p->n2 * 2 > PKT_N ? PKT_N : p->n2 * 2;
    for (int i = 0; i < n; i += 2) {
        x[i] = (int16_t)adpcm_step(&d, p->data[i / 2] & 15);
        x[i + 1] = (int16_t)adpcm_step(&d, p->data[i / 2] >> 4);
        e += (float)x[i] * x[i] + (float)x[i + 1] * x[i + 1];
    }
    s_rx_level = sqrtf(e / (float)n) / 32768.0f;
    play8(x, n);
}

// ---------------------------------------------------------------- the state
static void snd_chirp(void)
{
    sfx_tone(1400, 1900, 70, W_SINE, 26);
}
static void snd_over(void)
{
    sfx_tone(3000, 2000, 90, W_NOISE, 18);
}
static void snd_busy(void)
{
    sfx_tone(330, 330, 160, W_SQUARE, 24);
}

static void state_changed(const wstate_t *old)
{
    // the sounds of a talk of the other board, on this board
    if (old->talk != them() && s_ws.talk == them()) {
        snd_chirp();
    }
    if (old->talk == them() && s_ws.talk != them()) {
        snd_over();
    }
    if (old->talk == me() && s_ws.talk != me()) {
        s_want = false;
    }
    if (s_ws.talk != old->talk) {
        s_mr = s_mw;
        s_rx_on = false;
    }
    ESP_LOGI("walkie", "state: talk %d, monitor host>client %d, client>host %d", s_ws.talk, s_ws.mon_h2c, s_ws.mon_c2h);
}
static void host_send(void)
{
    net2_send_state(&s_ws, sizeof s_ws, s_now);
    s_state_at = s_now;
}
static void host_apply(int who, int cmd, int val)
{
    wstate_t old = s_ws;
    switch (cmd) {
    case CMD_TALK:
        if (val && s_ws.talk == TK_NONE) {
            s_ws.talk = (uint8_t)who;
        }
        if (!val && s_ws.talk == who) {
            s_ws.talk = TK_NONE;
        }
        break;
    case CMD_MON_H2C:
        s_ws.mon_h2c = val ? 1 : 0;
        break;
    case CMD_MON_C2H:
        s_ws.mon_c2h = val ? 1 : 0;
        break;
    }
    if (memcmp(&old, &s_ws, sizeof s_ws)) {
        s_ws.seq++;
        state_changed(&old);
        host_send();
    }
}
// a request of this board (the HOST does it, the CLIENT asks)
static void request(int cmd, int val)
{
    if (s_role == N2_HOST) {
        host_apply(TK_HOST, cmd, val);
    } else if (s_role == N2_CLIENT) {
        uint8_t b[2] = {(uint8_t)cmd, (uint8_t)(val ? 1 : 0)};
        net2_send(K_CMD, b, 2);
        s_ask_at = s_now;
    }
}

static void on_rx(uint8_t kind, const uint8_t *data, int len)
{
    if (kind == K_CMD && len >= 2 && s_role == N2_HOST) {
        host_apply(TK_CLIENT, data[0], data[1]);
    } else if (kind == K_VOICE && len >= (int)sizeof(wvoice_t) - PKT_N / 2) {
        wvoice_t p;  // (a copy: the packet data is not aligned)
        memset(&p, 0, sizeof p);
        memcpy(&p, data, (size_t)(len < (int)sizeof p ? len : (int)sizeof p));
        if (p.n2 * 2 > (len - ((int)sizeof p - PKT_N / 2)) * 2) {
            p.n2 = (uint8_t)(len - ((int)sizeof p - PKT_N / 2));
        }
        rx_voice(&p);
    } else if (kind == N2_K_STATE && len >= (int)sizeof(wstate_t) && s_role == N2_CLIENT) {
        wstate_t old = s_ws;
        memcpy(&s_ws, data, sizeof s_ws);
        if (memcmp(&old, &s_ws, sizeof s_ws)) {
            state_changed(&old);
        }
    }
}

// ---------------------------------------------------------------- the screen
typedef struct {
    int x, y, w, h;
} rc_t;
#define C_BG  rgb(12, 14, 26)
#define C_DIM rgb(150, 156, 190)
#if BOARD_UI_TABLET
#define WK_TAB5 1
#else
#define WK_TAB5 0
#endif
// the round frame of the panel (APP_ROUND_HI): 412 x 412 on the Watcher, 466 x 466 on the AMOLED-1.75C; the numbers of
// the round layout are for 412, WR() scales them (on the Watcher they stay the same)
#define WR(v) ((v) * gfx_w / 412)
static bool in_rc(rc_t r, int x, int y, int m)
{
    return x >= r.x - m && x < r.x + r.w + m && y >= r.y - m && y < r.y + r.h + m;
}

// ---------------------------------------------------------------- the app
static void web_requests(void);  // (the requests of the web page, below)
// the state for the OS (main/walkie_call.c): a call gets BUSY while the boards are paired; the web page shows it
static void report_state(void)
{
    walkie_state_t st = {0};
    st.paired = s_role == N2_HOST || s_role == N2_CLIENT;
    snprintf(st.peer, sizeof st.peer, "%s", s_peer_name);
    st.talk = s_ws.talk == TK_NONE ? WK_TALK_NONE : s_ws.talk == me() ? WK_TALK_ME : WK_TALK_THEM;
    st.hear_them = mon_from_them();
    st.they_hear_me = mon_from_me();
    walkie_state_set(&st);
}
#define TALKIE_INFO 0x8000  // net2 info: "auto" (net2.c: a board with nobody chosen takes it)
static void back_to_wait(void)
{
    memset(&s_ws, 0, sizeof s_ws);
    s_want = s_down = false;
    s_peer_name[0] = 0;
    audio_stream_clear();
    net2_close();
    net2_open(NET_ID, TALKIE_INFO);
    friends_choose(-1);  // (any friend, at once)
    s_role = net2_role();
}
static void talkie_enter(int64_t now)
{
    s_now = now;
    memset(&s_ws, 0, sizeof s_ws);
    s_down = s_want = false;
    s_rx_on = false;
    s_mw = s_mr = 0;
    s_macc = s_mcnt = 0;
    s_enc = (adpcm_t){0, 0};
    s_peer_name[0] = 0;
    if (!web_audio_active()) {
        audio_stream_clear();  // (a browser that talks: keep its voice)
    }
    audio_stream_gain(512);  // (the voice: a little louder)
    audio_mic_start();
    audio_mic_tap(mic_tap);
    net2_open(NET_ID, TALKIE_INFO);  // (the "auto" flag in its HELLO)
    // any friend, at once; or the friend that this board answered (a call or the WAKE of the manager: it pairs at
    // once); after net2_open (it sets "any")
    int a = walkie_call_take_answer();
    friends_choose(a >= 0 ? a : -1);
    s_role = net2_role();
    report_state();
}
static void talkie_leave(void)
{
    if (s_ws.talk == me() || s_want) {
        request(CMD_TALK, 0);
    }
    friends_choose(-1);  // (the games: any friend that is near)
    audio_mic_tap(NULL);
    audio_mic_stop();
    audio_stream_clear();
    audio_stream_gain(256);
    net2_close();
    walkie_state_set(NULL);
}
static void talkie_update(int64_t now)
{
    report_state();  // (the state of the last frame)
    s_now = now;
    n2_event_t e = net2_poll(now, on_rx, NULL);
    s_role = net2_role();
    if (e == N2_EV_PAIRED) {
        memset(&s_ws, 0, sizeof s_ws);
        snd_chirp();
        s_state_at = 0;
    }
    if (e == N2_EV_LOST || e == N2_EV_PEER_LOBBY) {
        // the other board left, or it went away (the radio, the network): wait for a friend again
        back_to_wait();
        return;
    }
    if (s_role == N2_LOBBY || s_role == N2_OFF) {
        int a = walkie_call_take_answer();
        if (a >= 0) {
            friends_choose(a);  // a call or a WAKE came: pair with the caller
        }
    }
    bool quiet = (s_role == N2_HOST || s_role == N2_CLIENT) && !strcmp(app_screen_state(), "off") &&
                 s_ws.talk == TK_NONE && !s_ws.mon_h2c && !s_ws.mon_c2h && friend_on_lan();
    link_quiet(quiet);  // (no change: nothing happens; a new link starts with the radio on)
    if (s_role == N2_HOST && now - s_state_at > (quiet ? 500 : 150)) {
        host_send();
    }
    if (s_role == N2_HOST || s_role == N2_CLIENT) {
        if (!s_peer_name[0]) {
            int c = friends_chosen();
            snprintf(s_peer_name, FRIEND_NAME, "%.15s", c >= 0 ? friends_get(c)->name : friends_name_of(net2_peer()));
        }
        if (s_role == N2_CLIENT && now - s_alive_at > (quiet ? 500 : 250)) {
            uint8_t z = 0;
            net2_send(K_ALIVE, &z, 1);
            s_alive_at = now;
        }
        web_requests();
        // the CLIENT: a lost request is sent again (the HOST state shows what it got)
        if (s_role == N2_CLIENT && now - s_ask_at > 300) {
            if (s_want && s_down && s_ws.talk == TK_NONE) {
                request(CMD_TALK, 1);
            } else if (!s_down && s_ws.talk == TK_CLIENT) {
                request(CMD_TALK, 0);
            }
        }
        send_voice();
    } else {
        s_mr = s_mw;
    }
}

// ---------------------------------------------------------------- the web page (main/web_walkie.c)
// a request of the web page, as a tap on the switch
static void web_requests(void)
{
    for (int i = 0; i < 2; i++) {
        int v = walkie_web_take(i);  // (the OS keeps the request: main/walkie_call.c)
        if (v < 0) {
            continue;
        }
        bool host = s_role == N2_HOST;
        int cmd = i == 0 ? (host ? CMD_MON_C2H : CMD_MON_H2C) : (host ? CMD_MON_H2C : CMD_MON_C2H);
        request(cmd, v);
    }
}

// QUIET (the idle power mode): paired, the screen off, nobody talks, no monitor and the friend is on the
// LAN / VPN list: the radio saves power (link_quiet) and the state / "alive" packets go each 500 ms, not 150 / 250 ms.
// A board NEARBY with no WiFi network (ESP-NOW only) and the MONITOR keep the radio on all the time.
static bool friend_on_lan(void)
{
    const uint8_t *m = net2_peer();
    if (!m) {
        return false;
    }
    lan_peer_t p[LAN_PEERS];
    int n = lan_peers(p, LAN_PEERS);
    for (int i = 0; i < n; i++) {
        if (!memcmp(p[i].mac, m, 6)) {
            return true;
        }
    }
    return false;
}

// The screen stays on while somebody talks (a talk of the other board also turns it on). While
// the boards are paired, the app runs with the screen off: the monitor and the talks go on.
static bool talkie_awake(void)
{
    return (s_role == N2_HOST || s_role == N2_CLIENT) && s_ws.talk != TK_NONE;
}
static bool talkie_background(void)
{
    return s_role == N2_HOST || s_role == N2_CLIENT;
}
#include "tficon/tficon.h"
// ---------------------------------------------------------------- the screen: one push to talk button (in Hebrew)
static const char *const T_TALK = "\xd7\x9c\xd7\x97\xd7\xa5 \xd7\x95\xd7\x93\xd7\x91\xd7\xa8";          // לחץ ודבר
static const char *const T_THEY = "\xd7\x9e\xd7\x93\xd7\x91\xd7\xa8 \xd7\x90\xd7\x9c\xd7\x99\xd7\x9a";  // מדבר אליך
static const char *const T_ME = "\xd7\x9e\xd7\x93\xd7\x91\xd7\xa8...";                                  // מדבר...
static const char *const T_WAIT = "\xd7\x9e\xd7\x97\xd7\xa4\xd7\xa9 \xd7\x97\xd7\x91\xd7\xa8...";       // מחפש חבר...
static const char *const T_NONE = "\xd7\x90\xd7\x99\xd7\x9f \xd7\x97\xd7\x91\xd7\xa8\xd7\x99\xd7\x9d";  // אין חברים
static const char *const T_BUSY = "\xd7\x94\xd7\x97\xd7\x91\xd7\xa8 \xd7\x9e\xd7\x93\xd7\x91\xd7\xa8";  // החבר מדבר
static rc_t t_button(void)
{
#if BOARD_BAR_SCREEN
    return (rc_t){8, 26, 624, 140};
#else
    if (gfx_round()) {
        return (rc_t){WR(64), WR(84), WR(284), WR(244)};
    }
    if (gfx_native()) {
        return (rc_t){14, 44, 420, 310};
    }
    if (WK_TAB5) {
        return (rc_t){16, 40, gfx_w - 32, gfx_h - 56};  // (the Tab5)
    }
    return (rc_t){8, 30, 304, 202};
#endif
}
static void talkie_render(int64_t now)
{
    gfx_fill(C_BG);
    rc_t b = t_button();
    bool paired = s_role == N2_HOST || s_role == N2_CLIENT;
    bool mine = paired && s_ws.talk == me(), theirs = paired && s_ws.talk != TK_NONE && !mine,
         wait = paired && s_want && !mine;
    // the friend at the top
    char top[48];
    snprintf(top, sizeof top, "%s", paired ? s_peer_name : "");
    int ty = gfx_round() ? WR(70) : 20;
    if (paired) {
        ui_text_c(&KF_NAME, gfx_w / 2, ty, top, C_DIM);
    } else if (net2_failed()) {
        mf_text_c(&MF_TINY, gfx_w / 2, ty, "THE RADIO DID NOT START", rgb(255, 140, 140), 255, 1);
    }
    uint16_t bg = !paired  ? rgb(30, 34, 56)
                  : mine   ? rgb(200, 52, 62)
                  : theirs ? rgb(34, 150, 90)
                  : wait   ? rgb(130, 108, 40)
                           : rgb(48, 84, 200);
    uint16_t edge = !paired  ? rgb(70, 76, 110)
                    : mine   ? rgb(255, 180, 180)
                    : theirs ? rgb(160, 255, 200)
                             : rgb(150, 180, 255);
    int r = b.h / 5;
    ui_rbox(b.x, b.y, b.w, b.h, r, bg, edge, 3);
    // a soft pulse while it waits for the friend
    if (!paired) {
        float ph = fmodf(now / 1400.0f, 1.0f);
        ui_ring(gfx_w / 2, b.y + b.h / 2, (int)(b.h * (0.18f + 0.30f * ph)), 3, rgb(120, 140, 220),
                (int)(140 * (1 - ph)));
    }
    const char *t = !paired ? (friends_count() ? T_WAIT : T_NONE) : mine ? T_ME : theirs ? T_THEY : T_TALK;
    if (now - s_busy_at < 1200) {
        t = T_BUSY;
    }
    static const kfont_t *const TF[] = {&KF_TITLE, &KF_BIG, &KF_TEXT};
    const kfont_t *f = ui_text_fit(TF, 3, t, b.w - 24);
    int cy = b.y + b.h / 2 + f->asc / 2;
    // (the big words: twice the title face on the big panels is too wide for a child's eye? no: the title face is 34 px)
    ui_text_c(f, gfx_w / 2, cy, t, rgb(255, 255, 255));
    // the level: a row of dots under the words
    float lv = i_send() ? s_tx_level : (now - s_rx_at < 300 ? s_rx_level : 0);
    if (paired) {
        int n = 9, gap = b.w / 16, lit = (int)(fminf(1, lv * 6) * n + 0.5f), y = b.y + b.h - b.h / 7, dr = gap / 4 + 1;
        for (int i = 0; i < n; i++) {
            ui_circle(gfx_w / 2 + (i - n / 2) * gap, y, dr, i < lit ? rgb(255, 255, 255) : ui_mix(bg, rgb(0, 0, 0), 90),
                      255);
        }
    }
    if (g_settings.mute) {
        mf_text_c(&MF_TINY, gfx_w / 2, gfx_round() ? WR(360) : gfx_h - 4, "THE SOUND IS OFF", rgb(255, 130, 130), 255,
                  1);
    }
    net2_draw_lost(now);
}
static void talkie_input(const input_event_t *ev)
{
    rc_t b = t_button();
    if (s_role != N2_HOST && s_role != N2_CLIENT) {
        return;
    }
    if (ev->kind == IN_DOWN && in_rc(b, ev->x, ev->y, 4)) {
        s_down = true;
        if (s_ws.talk != TK_NONE && s_ws.talk != me()) {
            snd_busy();
            s_busy_at = s_now;
            return;
        }
        s_want = true;
        sfx_ui(SFX_CLICK);
        request(CMD_TALK, 1);
        return;
    }
    if (ev->kind == IN_UP && s_down) {
        s_down = false;
        if (s_want || s_ws.talk == me()) {
            s_want = false;
            request(CMD_TALK, 0);
            snd_over();
        }
    }
}
// the menu icon: a round red talk button with a microphone; sound rings go out of it
static void talkie_icon(int x, int y, int s)
{
    tfi_begin(x, y, s);
    tfi_box_t b = tfi_tile(x, y, s, tfi_hex(0xff6b6b), tfi_hex(0xb3001b));
    float u = s / 100.0f, ph = tfi_ph(2), cx = x + 50 * u, cy = y + 50 * u;
    tfd_clip(b.x, b.y, b.x + b.w, b.y + b.h);
    float q = ph * 2;
    q -= (float)(int)q;
    if (q < 0.92f) {
        tfi_ring(cx, cy, (27 + q * 15) * u, 2.8f * u, rgb(255, 255, 255), (int)(230 * (1 - q)));
    }
    tfd_clip(x, y, x + s, y + s);
    float pr = 1 - 0.04f * (0.5f + 0.5f * fsin(ph * 12.566f));
    tfi_disc(cx, cy, 25 * u, rgb(255, 255, 255), tfi_hex(0xc8c8d8), 256);
    tfi_disc(cx, cy, 21 * u * pr, tfi_hex(0xff5a5a), tfi_hex(0xb5001a), 256);
    // the microphone
    tfi_rbox((int)(cx - 5 * u), (int)(cy - 13 * u), (int)(10 * u), (int)(18 * u), (int)(5 * u), rgb(255, 255, 255),
             tfi_hex(0xffd6d6), 256);
    tfi_arc(cx, cy - 1 * u, 8.5f * u, 2.6f * u, 0.15f, 2.99f, rgb(255, 255, 255), 256);
    tfd_rect((int)(cx - 1.3f * u), (int)(cy + 8 * u), (int)(2.6f * u), (int)(4.5f * u), rgb(255, 255, 255), 256);
    tfi_spark(cx - 9 * u, cy - 11 * u, 3.5f * u, 110);
    tfi_end();
}
const app_t app_talkie = {
        .name = "TALKIE",
        .landscape = true,
        .needs = 0,
        .enter = talkie_enter,
        .leave = talkie_leave,
        .input = talkie_input,
        .update = talkie_update,
        .render = talkie_render,
        .draw_icon = talkie_icon,
        .awake = talkie_awake,
        .background = talkie_background,
        .native = true,
        .round = APP_ROUND_HI,  // the round frame of the panel (466 on the AMOLED-1.75C, 412 on the Watcher)
        .run = true,            // the settings panel: a call goes on under it
};
