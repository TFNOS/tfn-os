// TELEGRAM (a store app): the user's own Telegram account on the board (MTProto on the board: tg_mt.c; no
// server of ours). The 3.49 in landscape: one chosen chat at a time (a swipe to the side = the next chat), its messages
// from the oldest at the top to the newest at the bottom (a drag scrolls them; a new message scrolls in). The login is on
// the board page /app/telegram (the phone number, then the code that Telegram sends to the Telegram app of the user,
// then the 2-step password if the account has one); the board keeps only the auth key (the secret "auth"). CHATS in the
// settings panel chooses up to 8 chats. The watcher (tg_watch.c) sends a notice for each new message of a chosen chat.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/gfx.h"
#include "tfn/input.h"
#include "tfn/kfont.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#include "tfn/uikit.h"
#include "tfn/watch.h"
#include "tfn/wifi.h"
#include "esp_heap_caps.h"
#ifdef ESP_PLATFORM
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif
#include "tg_api.h"
#include "tg_store.h"
#include "kscroll/kscroll.h"
#include "rndlay/rndlay.h"

#define MSGS_MAX 30
#define DLG_MAX  60
#define HEAD_H   26
#define LH       19  // a line of text
#define C_BG     rgb(14, 22, 30)
#define C_HEADB  rgb(22, 34, 46)
#define C_CARD   rgb(26, 38, 52)
#define C_OUT    rgb(30, 58, 84)
#define C_TEXT   rgb(228, 236, 244)
#define C_DIM    rgb(136, 154, 172)
#define C_ACC    rgb(84, 169, 235)
#define C_WARN   rgb(240, 130, 110)

// ---------------------------------------------------------------- the state (the app task)
enum {
    ST_SETUP,
    ST_FEED,
    ST_CHOOSE
};
enum {
    LG_IDLE,
    LG_CODE,
    LG_WAITCODE,
    LG_SIGNIN,
    LG_WAITPW,
    LG_PASS
};
static int s_state, s_lg;
static char s_phone[24], s_lmsg[128], s_name[64];
typedef struct {
    tgs_chat_t c;
    tg_msg_t *m;  // PSRAM: MSGS_MAX, the oldest first
    int n;
    int64_t asked;  // the last request of its messages (ms)
    bool loaded;
} chat_t;
static chat_t s_ch[TG_CHATS_MAX];
static int s_nch, s_cur;
static int64_t s_now, s_check_t, s_save_t;
static bool s_dirty;  // the seen ids changed: save the file
static kscroll_t s_ks;
static bool s_at_end = true;     // the view is at the newest message
static int s_x0, s_y0, s_slide;  // the swipe; the slide of a new chat (px)
static bool s_side, s_down;
static int64_t s_want;  // a notice opened the app at this chat
// the layout of the chat on the screen: for each message its y and its lines
#define LINES_MAX 1200
static int *s_mly, *s_mlh, *s_ls, *s_lfirst, *s_lcount;
static int s_lay_chat = -1, s_lay_n, s_lay_h;
// CHOOSE: the chats of the account
static tg_peer_t *s_dlg;
static bool s_pick[DLG_MAX];
static int s_ndlg;
static kscroll_t s_kc;

// ---------------------------------------------------------------- the network task (a PSRAM stack: no flash here)
enum {
    RQ_NONE,
    RQ_CODE,
    RQ_SIGNIN,
    RQ_PASS,
    RQ_DIALOGS,
    RQ_HIST,
    RQ_LOGOUT
};
static volatile int s_rq, s_done, s_res;
static volatile bool s_quit, s_alive, s_busy, s_auth_new, s_linked;
static char s_arg[96], s_nphone[24], s_hash[64], s_uname[64], s_nerr[96];
static int s_rq_chat;
static int32_t s_rq_min;
static tg_auth_t s_auth;  // the app task loads it; the net task changes it in a login
static int s_api_id;
static char s_api_hash[48];
static tg_msg_t *s_tmp;  // the result of RQ_HIST (PSRAM, MSGS_MAX)
static volatile int s_ntmp;
static tg_peer_t *s_ndlgs;  // the result of RQ_DIALOGS (PSRAM, DLG_MAX)
static volatile int s_nndlg;
static int64_t s_upd[8];
static volatile int s_nupd;
#ifdef ESP_PLATFORM
static TaskHandle_t s_task;
static TaskHandle_t volatile s_orphan;  // the task of a left app that is still in a link (it deletes itself)
static int64_t ms_now(void)
{
    return esp_timer_get_time() / 1000;
}

static void on_update(void *ctx, tl_r *r)
{
    (void)ctx;
    int64_t ids[8];
    int n = tg_api_update_peers(r, ids, 8);
    for (int i = 0; i < n; i++) {
        bool have = false;
        for (int j = 0; j < s_nupd; j++) {
            have |= s_upd[j] == ids[i];
        }
        if (!have && s_nupd < 8) {
            s_upd[s_nupd++] = ids[i];
        }
    }
}

static bool link_up(tg_t *t)
{
    if (tg_linked(t)) {
        return true;
    }
    tg_auth_t a = s_auth;
    if (!tg_connect(t, &a, &s_quit)) {
        snprintf(s_nerr, sizeof s_nerr, "%s", tg_err(t));
        return false;
    }
    s_auth = a;  // (a new key: the login keeps it)
    return true;
}

static void net_task(void *arg)
{
    (void)arg;
    tg_t *t = tg_new(s_api_id, on_update, NULL);
    int64_t ping_at = ms_now();
    while (!s_quit && t) {
        const int rq = s_rq;
        if (rq == RQ_NONE) {
            if (tg_linked(t)) {
                if (!tg_poll(t, 300)) {
                    tg_disconnect(t);
                }
                if (ms_now() - ping_at > 50000) {
                    tg_ping(t);
                    ping_at = ms_now();
                }
            } else {
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            s_linked = tg_linked(t);
            continue;
        }
        s_busy = true;
        s_rq = RQ_NONE;
        int res = TA_FAIL, dc = 0, n;
        s_nerr[0] = 0;
        // (LOG OUT: only on a link that is up; the app task removed the key already)
        for (int tries = rq == RQ_LOGOUT && !tg_linked(t) ? 3 : 0; tries < 3 && !s_quit; tries++) {
            if (!link_up(t)) {
                break;
            }
            switch (rq) {
            case RQ_CODE:
                res = tg_api_send_code(t, s_nphone, s_api_id, s_api_hash, s_hash, sizeof s_hash, &dc);
                break;
            case RQ_SIGNIN:
                res = tg_api_sign_in(t, s_nphone, s_hash, s_arg, s_uname, sizeof s_uname, &dc);
                break;
            case RQ_PASS:
                res = tg_api_password(t, s_arg, s_uname, sizeof s_uname);
                break;
            case RQ_DIALOGS:
                n = tg_api_dialogs(t, s_ndlgs, DLG_MAX);
                s_nndlg = n > 0 ? n : 0;
                res = n >= 0 ? TA_OK : TA_FAIL;
                break;
            case RQ_HIST:
                n = tg_api_history(t, &s_ch[s_rq_chat].c.p, s_rq_min, s_rq_min ? MSGS_MAX : 12, s_tmp, MSGS_MAX);
                s_ntmp = n > 0 ? n : 0;
                res = n >= 0 ? TA_OK : TA_FAIL;
                break;
            case RQ_LOGOUT: {
                uint8_t b[4] = {(uint8_t)TGM_auth_logOut, (uint8_t)(TGM_auth_logOut >> 8),
                                (uint8_t)(TGM_auth_logOut >> 16), (uint8_t)(TGM_auth_logOut >> 24)};
                tl_r r;
                res = tg_call(t, b, 4, &r, 10000) ? TA_OK : TA_FAIL;
                break;
            }
            }
            if (res == TA_MIGRATE && dc >= 1 && dc <= 5) {  // (the account is on another DC: a key there)
                tg_disconnect(t);
                s_auth.dc = dc;
                s_auth.has_key = false;
                continue;
            }
            if (res == TA_FAIL && tg_ecode(t) == 0 && !s_quit) {  // (the link broke: once more on a new link)
                tg_disconnect(t);
                if (tries == 0) {
                    continue;
                }
            }
            break;
        }
        if ((rq == RQ_SIGNIN || rq == RQ_PASS) && res == TA_OK) {
            tg_auth_get(t, &s_auth);
            s_auth_new = true;
        }
        if (res != TA_OK && !s_nerr[0]) {
            snprintf(s_nerr, sizeof s_nerr, "%s", tg_api_err(t));
        }
        memset(s_arg, 0, sizeof s_arg);
        s_res = res;
        s_done = rq;
        s_busy = false;
        s_linked = tg_linked(t);
    }
    tg_free(t);
    s_alive = false;
    for (;;) {  // (leave deletes the task; a task that the app left in a link deletes itself)
        if (s_orphan) {
            TaskHandle_t me = s_orphan;
            s_orphan = NULL;
            vTaskDeleteWithCaps(me);
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
#else
static int64_t ms_now(void)
{
    return s_now;
}
#endif

static bool idle(void)
{
    return s_rq == RQ_NONE && !s_busy && !s_done;
}
static void ask(int rq)
{
    s_rq = rq;
}

static void start_net(void)
{
#ifdef ESP_PLATFORM
    for (int i = 0; i < 150 && s_orphan; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));  // (the task of the last open)
    }
    if (s_orphan) {
        return;  // (still in its link: no second task)
    }
    if (s_task && !s_alive) {
        vTaskDeleteWithCaps(s_task);
        s_task = NULL;
    }
    if (s_task) {
        return;
    }
    s_quit = false;
    s_alive = true;
    if (xTaskCreatePinnedToCoreWithCaps(net_task, "telegram", 16384, NULL, 3, &s_task, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_task = NULL;
        s_alive = false;
        snprintf(s_lmsg, sizeof s_lmsg, "NO MEMORY FOR THE NETWORK");
    }
#endif
}

static void status(const char *s)
{
    strlcpy(s_lmsg, s, sizeof s_lmsg);
    tfn_secret_set("status", s);
}

// ---------------------------------------------------------------- the chats
static void chats_save(void)
{
    tgs_chat_t c[TG_CHATS_MAX];
    for (int i = 0; i < s_nch; i++) {
        c[i] = s_ch[i].c;
    }
    tgs_chats_save(c, s_nch);
    s_dirty = false;
}
static void chats_load(void)
{
    tgs_chat_t c[TG_CHATS_MAX];
    int n = tgs_chats_load(c, TG_CHATS_MAX);
    for (int i = 0; i < n; i++) {
        s_ch[i].c = c[i];
        s_ch[i].n = 0;
        s_ch[i].loaded = false;
        s_ch[i].asked = 0;
    }
    s_nch = n;
    if (s_cur >= s_nch) {
        s_cur = 0;
    }
    s_lay_chat = -1;
}

// the new messages of a chat (newest first in tmp): into its list, the oldest first
static void take_hist(int ci, const tg_msg_t *tmp, int n, bool fresh)
{
    chat_t *c = &s_ch[ci];
    if (!c->m) {
        return;
    }
    if (fresh) {
        c->n = 0;
    }
    const int32_t last = c->n ? c->m[c->n - 1].id : 0;
    int added = 0;
    for (int i = n - 1; i >= 0; i--) {
        if (tmp[i].id <= last) {
            continue;
        }
        if (c->n == MSGS_MAX) {
            memmove(c->m, c->m + 1, sizeof c->m[0] * (MSGS_MAX - 1));
            c->n--;
        }
        c->m[c->n++] = tmp[i];
        added++;
    }
    c->loaded = true;
    if (c->n && c->m[c->n - 1].id > c->c.noticed) {
        c->c.noticed = c->m[c->n - 1].id;  // (the app showed it: no notice of it)
        s_dirty = true;
    }
    if (ci == s_cur) {
        s_lay_chat = -1;
        if (added && !fresh && s_at_end) {
            sfx_play(SFX_TICK);
        }
    }
}

// ---------------------------------------------------------------- text helpers
static void txt(const kfont_t *f, int x, int base, const char *s, uint16_t c)
{
    ui_text_c(f, x + ui_text_w(f, s) / 2, base, s, c);
}
static bool hebrew(const char *s)
{
    for (; s[0] && s[1]; s++) {
        if ((uint8_t)s[0] == 0xD7 && (uint8_t)s[1] >= 0x90 && (uint8_t)s[1] <= 0xAA) {
            return true;
        }
    }
    return false;
}
static void line_at(const kfont_t *f, int x, int w, int base, const char *s, uint16_t c)
{
    if (hebrew(s)) {
        txt(f, x + w - ui_text_w(f, s), base, s, c);
    } else {
        txt(f, x, base, s, c);
    }
}
static void fit(const kfont_t *f, const char *s, int w, char *out, int n)
{
    snprintf(out, (size_t)n, "%s", s);
    for (char *p = out; *p; p++) {
        if (*p == '\n' || *p == '\r') {
            *p = ' ';
        }
    }
    if (ui_text_w(f, out) <= w) {
        return;
    }
    int len = (int)strlen(out);
    char t[200];
    while (len > 0) {
        do {
            len--;
        } while (len > 0 && ((uint8_t)out[len] & 0xC0) == 0x80);
        out[len] = 0;
        snprintf(t, sizeof t, "%s...", out);
        if (ui_text_w(f, t) <= w) {
            break;
        }
    }
    snprintf(out, (size_t)n, "%s", len > 0 ? t : "...");
}
// the line starts of a text that fit w px (words wrap; a long word is cut)
static int wrap(const kfont_t *f, const char *t, int w, int *ls, int max)
{
    int n = 0;
    const char *p = t;
    char buf[420];
    while (*p && n < max) {
        ls[n++] = (int)(p - t);
        const char *line = p, *last = NULL;
        for (;;) {
            const char *q = p;
            while (*q && *q != ' ' && *q != '\n') {
                q++;
            }
            int len = (int)(q - line);
            if (len > 400) {
                len = 400;
            }
            memcpy(buf, line, (size_t)len);
            buf[len] = 0;
            if (ui_text_w(f, buf) > w) {
                if (last) {
                    p = last;
                    break;
                }
                int k = len;
                while (k > 1) {
                    do {
                        k--;
                    } while (k > 1 && ((uint8_t)line[k] & 0xC0) == 0x80);
                    buf[k] = 0;
                    if (ui_text_w(f, buf) <= w) {
                        break;
                    }
                }
                p = line + (k > 0 ? k : 1);
                break;
            }
            if (*q == '\n') {
                p = q + 1;
                break;
            }
            if (!*q) {
                p = q;
                break;
            }
            last = q + 1;
            p = q + 1;
        }
    }
    return n;
}
static void line_of(const char *t, const int *ls, int n, int i, char *out, int omax)
{
    int a = ls[i], b = i + 1 < n ? ls[i + 1] : (int)strlen(t);
    while (b > a && (t[b - 1] == ' ' || t[b - 1] == '\n')) {
        b--;
    }
    int l = b - a < omax - 1 ? b - a : omax - 1;
    memcpy(out, t + a, (size_t)l);
    out[l] = 0;
}
// a colour for a name (the same name: the same colour)
static uint16_t name_colour(const char *s)
{
    static const uint8_t PAL[8][3] = {{255, 170, 90},  {120, 210, 255}, {170, 230, 120}, {255, 140, 170},
                                      {200, 160, 255}, {255, 220, 110}, {110, 230, 200}, {240, 150, 120}};
    uint32_t h = 2166136261u;
    for (; *s; s++) {
        h = (h ^ (uint8_t)*s) * 16777619u;
    }
    const uint8_t *c = PAL[h % 8];
    return rgb(c[0], c[1], c[2]);
}
static const char *media_word(int m)
{
    static const char *const W[] = {"",     "PHOTO", "VIDEO", "VOICE MESSAGE", "AUDIO", "STICKER", "GIF",
                                    "FILE", "LINK",  "PLACE", "CONTACT",       "POLL",  "MEDIA",   ""};
    return m >= 0 && m < (int)(sizeof W / sizeof W[0]) ? W[m] : "";
}
static void clock_of(int32_t t, char *o, int n)
{
    // the local time of the message (the zone of the board: stocks_local_offset is not in the app files: UTC + the
    // offset that SETUP keeps is not known here, so the age for old messages and HH:MM of the board clock for today)
    time_t now = time(NULL);
    long s = t && now > t ? (long)(now - t) : 0;
    if (s < 60) {
        snprintf(o, (size_t)n, "NOW");
    } else if (s < 3600) {
        snprintf(o, (size_t)n, "%ld MIN", s / 60);
    } else if (s < 86400) {
        snprintf(o, (size_t)n, "%ld H", s / 3600);
    } else {
        snprintf(o, (size_t)n, "%ld D", s / 86400);
    }
}

// ---------------------------------------------------------------- the layout of the current chat
#if BOARD_UI_TABLET
// THE TAB5: TWO PANES (landscape, 640 x 360): the list of the chats at the left, the feed in the rest
#define LIST_W 200
static bool two_pane(void)
{
    return gfx_w >= 600 && gfx_h >= 300;
}
static int feed_x(void)
{
    return two_pane() ? LIST_W : 0;
}
#else
static int feed_x(void)
{
    return 0;
}
#endif
static int s_hx;  // the left edge of the head (the feed pane)
// THE ROUND FRAME (APP_ROUND_HI): the name of the chat in the top cap, the messages in a middle column of 0.70 x gfx_w
// (their rows stay inside the circle), the keys < and > (the chats) in the bottom cap, the scroll bar on the arc
static int text_w(void)
{
    return gfx_round() ? gfx_w * 70 / 100 : gfx_w - feed_x() - 44;
}
static int view_top(void)
{
    return gfx_round() ? gfx_w * 2 / 10 : HEAD_H;
}
static int view_h(void)
{
    return gfx_round() ? gfx_w * 78 / 100 - view_top() : gfx_h - HEAD_H;
}
static const kfont_t *tx_font(void)  // the text of a message
{
    return gfx_round() ? &KF_TEXT : &KF_NAME;
}
static const kfont_t *nm_font(void)  // the sender and the time
{
    return gfx_round() ? &KF_NAME : &KF_LABEL;
}
static int lh(void)
{
    return gfx_round() ? 24 : LH;
}
static int row_h(void)  // a row of the list of the chats to choose
{
    return gfx_round() ? 52 : 44;
}
static int key_r(void)
{
    return gfx_w * 27 / 466;
}
// the keys of the bottom cap: 0 = the chat before, 1 = the next chat, 2 = DONE (the choice of the chats)
static void key_xy(int k, int *x, int *y)
{
    *x = gfx_w / 2 + (k == 2 ? 0 : (k ? 1 : -1) * gfx_w * 80 / 466);
    *y = gfx_w * (k == 2 ? 412 : 405) / 466;
}
static void layout(void)
{
    if (s_lay_chat == s_cur || s_cur >= s_nch) {
        return;
    }
    chat_t *c = &s_ch[s_cur];
    int y = 8, k = 0;
    for (int i = 0; i < c->n; i++) {
        const tg_msg_t *m = &c->m[i];
        s_mly[i] = y;
        int h = 6 + (gfx_round() ? 22 : 18);  // (the sender and the time)
        s_lfirst[i] = k;
        int nl = m->text[0] ? wrap(tx_font(), m->text, text_w() - 20, s_ls + k, LINES_MAX - k > 40 ? 40 : LINES_MAX - k)
                            : 0;
        s_lcount[i] = nl;
        k += nl;
        h += nl * lh();
        if (m->media && m->media != TM_SERVICE) {
            h += 20;
        }
        if (!nl && (!m->media || m->media == TM_SERVICE)) {
            h += 18;
        }
        h += 6;
        s_mlh[i] = h;
        y += h + 8;
    }
    s_lay_n = c->n;
    s_lay_h = y;
    s_lay_chat = s_cur;
    const float view = (float)view_h();
    ks_set_max(&s_ks, (float)(y - view));
    if (s_at_end) {
        ks_to(&s_ks, (float)(y - view) > 0 ? (float)(y - view) : 0);
    }
}

static void go_chat(int i, int dir)
{
    if (i < 0 || i >= s_nch || i == s_cur) {
        return;
    }
    s_cur = i;
    s_lay_chat = -1;
    s_at_end = true;
    ks_init(&s_ks, (float)view_h(), 0);
    s_slide = dir * gfx_w / 3;
    layout();
    ks_jump(&s_ks, ks_goal(&s_ks));
    sfx_play(SFX_TICK);
}

// ---------------------------------------------------------------- the panel: CHATS, UPDATE NOW
static const pitem_t ITEMS[] = {
        {PI_ACT, 0, 0, 0, {"CHATS", "צ'אטים"}, NULL, NULL},
        {PI_ACT, 1, 0, 0, {"UPDATE NOW", "רענון"}, NULL, NULL},
};
static bool item_shown(int id)
{
    (void)id;
    return s_state != ST_SETUP;
}
static void item_set(int id, int v)
{
    (void)v;
    if (id == 0) {
        s_state = ST_CHOOSE;
        s_ndlg = 0;
        ks_init(&s_kc, (float)view_h(), 0);
        if (!s_busy && s_rq == RQ_NONE) {
            ask(RQ_DIALOGS);
        }
    } else {
        for (int i = 0; i < s_nch; i++) {
            s_ch[i].asked = 0;
        }
    }
}
static const pitems_t PANEL = {ITEMS, 2, item_shown, NULL, item_set, NULL, NULL};

// ---------------------------------------------------------------- the results of the net task, the login, the schedule
static void take(void)
{
    if (!s_done) {
        return;
    }
    const int rq = s_done, res = s_res;
    switch (rq) {
    case RQ_CODE:
        if (res == TA_OK) {
            s_lg = LG_WAITCODE;
            tfn_secret_set("code", NULL);
            status("TELEGRAM SENT A CODE TO YOUR TELEGRAM APP: TYPE IT ON THE PAGE, THEN SAVE");
        } else {
            s_lg = LG_IDLE;
            tfn_secret_set("phone", NULL);  // (a new try: save the number again)
            char e[140];
            snprintf(e, sizeof e, "NO CODE: %s", s_nerr);
            status(e);
        }
        break;
    case RQ_SIGNIN:
    case RQ_PASS:
        if (res == TA_OK) {
            tgs_auth_save(&s_auth);
            s_auth_new = false;
            tfn_secret_set("phone", NULL);
            snprintf(s_name, sizeof s_name, "%s", s_uname);
            char e[140];
            snprintf(e, sizeof e, "LOGGED IN AS %s", s_uname);
            status(e);
            s_lg = LG_IDLE;
            chats_load();
            s_state = s_nch ? ST_FEED : ST_CHOOSE;
            if (!s_nch) {
                ks_init(&s_kc, (float)view_h(), 0);
                s_ndlg = 0;
                s_done = 0;
                ask(RQ_DIALOGS);
                return;
            }
        } else if (res == TA_PASSWORD) {
            s_lg = LG_WAITPW;
            tfn_secret_set("pw", NULL);
            status("THE ACCOUNT HAS A 2-STEP PASSWORD: TYPE IT ON THE PAGE, THEN SAVE");
        } else {
            const bool code_bad = strstr(s_nerr, "CODE IS WRONG") != NULL;
            s_lg = rq == RQ_PASS ? LG_WAITPW : code_bad ? LG_WAITCODE : LG_IDLE;
            if (s_lg == LG_IDLE) {
                tfn_secret_set("phone", NULL);
            }
            status(s_nerr);
        }
        break;
    case RQ_DIALOGS:
        if (res == TA_OK && s_dlg) {
            memcpy(s_dlg, s_ndlgs, sizeof s_dlg[0] * (size_t)s_nndlg);
            s_ndlg = s_nndlg;
            for (int i = 0; i < s_ndlg; i++) {
                s_pick[i] = false;
                for (int j = 0; j < s_nch; j++) {
                    s_pick[i] |= s_ch[j].c.p.id == s_dlg[i].id;
                }
            }
            ks_set_max(&s_kc, (float)(s_ndlg * row_h() - view_h()));
        } else {
            snprintf(s_lmsg, sizeof s_lmsg, "%s", s_nerr);
        }
        break;
    case RQ_HIST:
        if (res == TA_OK && s_rq_chat < s_nch) {
            take_hist(s_rq_chat, s_tmp, s_ntmp, s_rq_min == 0);
        } else if (res != TA_OK) {
            snprintf(s_lmsg, sizeof s_lmsg, "%s", s_nerr);
        }
        if (res == TA_OK) {
            s_lmsg[0] = 0;
        }
        if (res != TA_OK && (strstr(s_nerr, "NOT LOGGED IN") || strstr(s_nerr, "LOG IN AGAIN") ||
                             strstr(s_nerr, "DOES NOT KNOW THE KEY"))) {
            tgs_auth_drop();  // (the server ended the login of the board)
            s_auth.has_key = false;
            s_state = ST_SETUP;
            status(s_nerr);
        }
        break;
    case RQ_LOGOUT:
        break;
    }
    s_done = 0;
}

// the board page: the secrets phone, code, pw (each 2 s while the setup screen shows); LOG OUT at any time
static void page_check(void)
{
    char v[96];
    if (tfn_secret_get("logout", v, sizeof v) > 0) {
        tfn_secret_set("logout", NULL);
        if (s_auth.has_key && idle()) {
            ask(RQ_LOGOUT);
        }
        tgs_auth_drop();
        memset(&s_auth, 0, sizeof s_auth);
        remove(
#ifdef ESP_PLATFORM
                "/data/tg_chats.bin"
#else
                "sandbox/tg_chats.bin"
#endif
        );
        s_nch = 0;
        s_state = ST_SETUP;
        s_lg = LG_IDLE;
        s_phone[0] = 0;
        snprintf(s_lmsg, sizeof s_lmsg, "LOGGED OUT");
        return;
    }
    if (s_state != ST_SETUP || !idle()) {
        return;
    }
    if (!s_api_id) {
        tgs_api(&s_api_id, s_api_hash, sizeof s_api_hash);
    }
    if (s_lg == LG_IDLE && tfn_secret_get("phone", v, sizeof v) > 0) {
        int k = 0;
        for (const char *p = v; *p && k < (int)sizeof s_phone - 1; p++) {
            if ((*p >= '0' && *p <= '9') || (*p == '+' && !k)) {
                s_phone[k++] = *p;
            }
        }
        s_phone[k] = 0;
        if (!s_api_id) {
            status("THIS APP HAS NO API ID: TYPE YOURS ON THE PAGE (core.telegram.org/api/obtaining_api_id)");
            tfn_secret_set("phone", NULL);
            return;
        }
        snprintf(s_nphone, sizeof s_nphone, "%s", s_phone);
        if (!s_auth.dc) {
            s_auth.dc = 2;
        }
        start_net();
        s_lg = LG_CODE;
        status("ASKING TELEGRAM FOR A CODE...");
        ask(RQ_CODE);
    } else if (s_lg == LG_WAITCODE && tfn_secret_get("code", v, sizeof v) > 0) {
        tfn_secret_set("code", NULL);
        snprintf(s_arg, sizeof s_arg, "%s", v);
        s_lg = LG_SIGNIN;
        status("CHECKING THE CODE...");
        ask(RQ_SIGNIN);
    } else if (s_lg == LG_WAITPW && tfn_secret_get("pw", v, sizeof v) > 0) {
        tfn_secret_set("pw", NULL);
        snprintf(s_arg, sizeof s_arg, "%s", v);
        s_lg = LG_PASS;
        status("CHECKING THE 2-STEP PASSWORD (ABOUT 10 S)...");
        ask(RQ_PASS);
    }
    memset(v, 0, sizeof v);
}

// the next request of messages: a chat that an update named, a chat with no messages yet, the chat on the screen each
// 15 s, the others each 60 s
static void schedule(void)
{
    if (s_state != ST_FEED || !s_nch || !idle()) {
        return;
    }
    int pick = -1;
    if (s_nupd) {
        int64_t id = s_upd[0];
        for (int j = 1; j < s_nupd; j++) {
            s_upd[j - 1] = s_upd[j];
        }
        s_nupd--;
        for (int i = 0; i < s_nch; i++) {
            if (s_ch[i].c.p.id == id) {
                pick = i;
            }
        }
    }
    for (int i = 0; i < s_nch && pick < 0; i++) {
        if (!s_ch[i].loaded && s_now - s_ch[i].asked > 10000) {
            pick = i;
        }
    }
    if (pick < 0 && s_now - s_ch[s_cur].asked > 15000) {
        pick = s_cur;
    }
    for (int i = 0; i < s_nch && pick < 0; i++) {
        if (s_now - s_ch[i].asked > 60000) {
            pick = i;
        }
    }
    if (pick < 0) {
        return;
    }
    s_ch[pick].asked = s_now;
    s_rq_chat = pick;
    s_rq_min = s_ch[pick].loaded && s_ch[pick].n ? s_ch[pick].m[s_ch[pick].n - 1].id : 0;
    ask(RQ_HIST);
}

// ---------------------------------------------------------------- the app
static void init(void)
{
}

#ifndef ESP_PLATFORM
// (the PC: a demo account for the pictures and the fuzz)
static void host_demo(void)
{
    static const char *const T[] = {"Family", "Tech news", "דנה"};
    static const char *const M[][3] = {
            {"Dinner at 8, bring the kids", "OK! We come at eight. Do you want me to bring something sweet?",
             "שבת שלום לכולם"},
            {"A new board with a round screen is out today", "The price of the new chip goes down",
             "Three ways to save power on a small board"},
            {"מה נשמע?", "נתראה מחר בבוקר", "שלחתי לך את התמונות מהטיול"}};
    s_nch = 3;
    for (int i = 0; i < 3; i++) {
        memset(&s_ch[i].c, 0, sizeof s_ch[i].c);
        s_ch[i].c.p.kind = i == 1 ? TP_CHANNEL : i == 0 ? TP_CHAT : TP_USER;
        s_ch[i].c.p.broadcast = i == 1;
        s_ch[i].c.p.id = 1000 + i;
        snprintf(s_ch[i].c.p.title, TG_TITLE, "%s", T[i]);
        s_ch[i].n = 3;
        s_ch[i].loaded = true;
        for (int j = 0; j < 3; j++) {
            tg_msg_t *m = &s_ch[i].m[j];
            memset(m, 0, sizeof *m);
            m->id = 10 + j;
            m->date = (int32_t)time(NULL) - (3 - j) * 700;
            m->out = i == 0 && j == 1;
            m->media = i == 2 && j == 2 ? TM_PHOTO : TM_NONE;
            snprintf(m->from_name, 48, "%s", i == 1 ? T[1] : j == 0 ? "Dana Levi" : "Yossi");
            snprintf(m->text, TG_TEXT, "%s", M[i][j]);
        }
    }
}
#endif

static void enter(int64_t now)
{
    s_now = now;
    if (!s_tmp) {
        s_tmp = heap_caps_calloc(MSGS_MAX, sizeof(tg_msg_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_dlg) {
        s_dlg = heap_caps_calloc(DLG_MAX, sizeof(tg_peer_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_ndlgs) {
        s_ndlgs = heap_caps_calloc(DLG_MAX, sizeof(tg_peer_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_mly) {
        s_mly = heap_caps_calloc(MSGS_MAX * 4 + LINES_MAX, sizeof(int), MALLOC_CAP_SPIRAM);
    }
    s_mlh = s_mly ? s_mly + MSGS_MAX : NULL;
    s_lfirst = s_mly ? s_mly + 2 * MSGS_MAX : NULL;
    s_lcount = s_mly ? s_mly + 3 * MSGS_MAX : NULL;
    s_ls = s_mly ? s_mly + 4 * MSGS_MAX : NULL;
    bool mem = s_tmp && s_dlg && s_ndlgs && s_mly;
    for (int i = 0; i < TG_CHATS_MAX; i++) {
        if (!s_ch[i].m) {
            s_ch[i].m = heap_caps_calloc(MSGS_MAX, sizeof(tg_msg_t), MALLOC_CAP_SPIRAM);
        }
        mem &= s_ch[i].m != NULL;
    }
    s_rq = RQ_NONE;
    s_done = 0;
    s_nupd = 0;
    s_lg = LG_IDLE;
    s_lmsg[0] = 0;
    s_cur = 0;
    s_slide = 0;
    s_at_end = true;
    s_lay_chat = -1;
    ks_init(&s_ks, (float)view_h(), 0);
    ks_init(&s_kc, (float)view_h(), 0);
    sysui_panel_items(&PANEL);
    store_set("tg_open", 1);
    const char *arg = app_launch_arg();
    s_want = 0;
    if (!strncmp(arg, "chat=", 5)) {  // (the ABI has no strtoll)
        const bool neg = arg[5] == '-';
        for (const char *p = arg + 5 + neg; *p >= '0' && *p <= '9'; p++) {
            s_want = s_want * 10 + (*p - '0');
        }
        if (neg) {
            s_want = -s_want;
        }
    }
    if (!mem) {
        s_state = ST_SETUP;
        snprintf(s_lmsg, sizeof s_lmsg, "NO MEMORY");
        return;
    }
    tgs_api(&s_api_id, s_api_hash, sizeof s_api_hash);
    char lo[4];
    if (tfn_secret_get("logout", lo, sizeof lo) > 0) {
        page_check();
    }
    if (tgs_auth_load(&s_auth)) {
        chats_load();
        s_state = s_nch ? ST_FEED : ST_CHOOSE;
        for (int i = 0; i < s_nch; i++) {
            if (s_ch[i].c.p.id == s_want) {
                s_cur = i;
            }
        }
        start_net();
        if (s_state == ST_CHOOSE) {
            ask(RQ_DIALOGS);
        }
    } else {
        s_state = ST_SETUP;
        memset(&s_auth, 0, sizeof s_auth);
        if (tfn_secret_get("status", s_lmsg, sizeof s_lmsg) <= 0) {
            s_lmsg[0] = 0;
        }
    }
#ifndef ESP_PLATFORM
    if (s_state != ST_SETUP) {
        host_demo();
        s_state = ST_FEED;
        if (getenv("TG_CHOOSE")) {  // (the pictures of the choice of the chats: the 3 chats and 7 more)
            s_ndlg = 10;
            for (int i = 0; i < s_ndlg; i++) {
                s_dlg[i] = i < 3 ? s_ch[i].c.p : s_ch[1].c.p;
                s_dlg[i].unread = i * 3 % 7;
                s_dlg[i].id = 1000 + i;
                s_pick[i] = i < 3;
            }
            s_state = ST_CHOOSE;
        }
    }
#endif
}

static void leave(void)
{
    s_quit = true;
    store_set("tg_open", 0);
    if (s_dirty) {
        chats_save();
    }
#ifdef ESP_PLATFORM
    for (int i = 0; i < 150 && s_alive; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (s_task && !s_alive) {
        vTaskDeleteWithCaps(s_task);
        s_task = NULL;
    }
    if (s_task) {           // (the task is still in a link: it deletes itself at its end; the loader
        s_orphan = s_task;  //  frees the buffers when the app unloads)
        s_task = NULL;
        return;
    }
#endif
    memset(&s_auth, 0, sizeof s_auth);
    heap_caps_free(s_tmp);
    heap_caps_free(s_dlg);
    heap_caps_free(s_ndlgs);
    heap_caps_free(s_mly);
    s_tmp = NULL;
    s_dlg = s_ndlgs = NULL;
    s_mly = NULL;
    for (int i = 0; i < TG_CHATS_MAX; i++) {
        heap_caps_free(s_ch[i].m);
        s_ch[i].m = NULL;
    }
}

static void update(int64_t now)
{
    s_now = now;
    take();
    if (now - s_check_t > 2000) {
        s_check_t = now;
        page_check();
    }
    schedule();
    if (s_state == ST_FEED && s_nch) {
        layout();
        chat_t *c = &s_ch[s_cur];
        if (s_at_end && c->n && c->m[c->n - 1].id > c->c.seen) {  // (the newest message is in view)
            c->c.seen = c->m[c->n - 1].id;
            s_dirty = true;
        }
    }
    if (s_dirty && now - s_save_t > 10000) {
        s_save_t = now;
        chats_save();
    }
    if (s_slide) {
        s_slide = s_slide * 7 / 10;
    }
    ks_update(&s_ks, now);
    ks_update(&s_kc, now);
    if (!ks_dragging(&s_ks) && s_lay_chat >= 0) {
        s_at_end = ks_pos(&s_ks) >= ks_goal(&s_ks) - 2 && ks_goal(&s_ks) >= s_lay_h - view_h() - 2;
    }
}

static void choose_done(void)
{
    tgs_chat_t old[TG_CHATS_MAX];
    int no = s_nch;
    for (int i = 0; i < no; i++) {
        old[i] = s_ch[i].c;
    }
    int n = 0;
    for (int i = 0; i < s_ndlg && n < TG_CHATS_MAX; i++) {
        if (!s_pick[i]) {
            continue;
        }
        tgs_chat_t c;
        memset(&c, 0, sizeof c);
        c.p = s_dlg[i];
        for (int j = 0; j < no; j++) {
            if (old[j].p.id == c.p.id) {
                c.seen = old[j].seen;
                c.noticed = old[j].noticed;
            }
        }
        if (!c.seen) {
            c.seen = c.noticed = c.p.top;  // (a new chat: no notices of its old messages)
        }
        s_ch[n].c = c;
        s_ch[n].n = 0;
        s_ch[n].loaded = false;
        s_ch[n].asked = 0;
        n++;
    }
    // (the bug sweep N-05, N-13: a chosen chat that is not in the loaded dialogs, an older one or all of them when the
    // list did not load, stays chosen)
    for (int j = 0; j < no && n < TG_CHATS_MAX; j++) {
        bool in_list = false;
        for (int i = 0; i < s_ndlg && !in_list; i++) {
            in_list = s_dlg[i].id == old[j].p.id;
        }
        if (in_list) {
            continue;
        }
        s_ch[n].c = old[j];
        s_ch[n].n = 0;
        s_ch[n].loaded = false;
        s_ch[n].asked = 0;
        n++;
    }
    s_nch = n;
    s_cur = 0;
    s_lay_chat = -1;
    chats_save();
    s_state = ST_FEED;
    sfx_play(SFX_CLICK);
}

static void input(const input_event_t *ev)
{
    if (s_state == ST_SETUP) {
        return;
    }
    if (s_state == ST_CHOOSE) {
        switch (ev->kind) {
        case IN_DOWN:
            if (ev->y >= view_top()) {
                ks_down(&s_kc, (float)ev->y, ev->t_ms);
            }
            break;
        case IN_MOVE:
            if (ks_move(&s_kc, (float)ev->y, ev->t_ms)) {
                input_tap_cancel();
            }
            break;
        case IN_UP:
            ks_up(&s_kc, ev->t_ms);
            break;
        case IN_TAP: {
            int kx, ky;
            key_xy(2, &kx, &ky);
            if (gfx_round() ? rl_hit(ev->x, ev->y, kx, ky, key_r()) : ev->y < HEAD_H && ev->x > gfx_w - 110) {
                choose_done();
                break;
            }
            if (ev->y >= view_top() && ev->y < view_top() + view_h() && ks_tap_ok(&s_kc)) {
                int i = (ev->y - view_top() + ks_ipos(&s_kc)) / row_h();
                if (i >= 0 && i < s_ndlg) {
                    int n = 0;
                    for (int k = 0; k < s_ndlg; k++) {
                        n += s_pick[k];
                    }
                    if (s_pick[i] || n < TG_CHATS_MAX) {
                        s_pick[i] = !s_pick[i];
                        sfx_play(SFX_TICK);
                    }
                }
            }
            break;
        }
        default:
            break;
        }
        return;
    }
#if BOARD_UI_TABLET
    if (two_pane() && ev->x < LIST_W) {  // (the list pane: a tap opens that chat; no scroll, no swipe)
        if (ev->kind == IN_TAP && ev->y >= HEAD_H && s_nch) {
            const int i = (ev->y - HEAD_H) / ((gfx_h - HEAD_H) / TG_CHATS_MAX);
            if (i < s_nch) {
                go_chat(i, i > s_cur ? 1 : -1);
            }
        }
        return;
    }
#endif
    if (gfx_round() && ev->kind == IN_TAP && s_nch > 1) {
        for (int k = 0; k < 2; k++) {
            int kx, ky;
            key_xy(k, &kx, &ky);
            if (rl_hit(ev->x, ev->y, kx, ky, key_r())) {
                if (k) {
                    go_chat(s_cur + 1 < s_nch ? s_cur + 1 : 0, 1);
                } else {
                    go_chat(s_cur > 0 ? s_cur - 1 : s_nch - 1, -1);
                }
                return;
            }
        }
    }
    switch (ev->kind) {
    case IN_DOWN:
        s_x0 = ev->x;
        s_y0 = ev->y;
        s_side = false;
        s_down = true;
        ks_down(&s_ks, (float)ev->y, ev->t_ms);
        break;
    case IN_MOVE: {
        int dx = ev->x - s_x0, dy = ev->y - s_y0;
        if (!s_side && !ks_dragging(&s_ks) && abs(dx) > 18 && abs(dx) > abs(dy) * 3 / 2) {
            s_side = true;
            input_tap_cancel();
        }
        if (!s_side && ks_move(&s_ks, (float)ev->y, ev->t_ms)) {
            input_tap_cancel();
            s_at_end = false;
        }
        break;
    }
    case IN_UP:
        ks_up(&s_ks, ev->t_ms);
        if (s_side) {
            int dx = ev->x - s_x0;
            if (dx < -50) {
                go_chat(s_cur + 1 < s_nch ? s_cur + 1 : 0, 1);
            } else if (dx > 50) {
                go_chat(s_cur > 0 ? s_cur - 1 : s_nch - 1, -1);
            }
        }
        s_down = false;
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- drawing
// the round frame: TELEGRAM in the top cap, the steps in lines that follow the circle
static void draw_setup_round(void)
{
    rl_disc(C_BG, C_HEADB);
    ui_text_c(&KF_BIG, gfx_w / 2, gfx_w * 80 / 466, "TELEGRAM", C_ACC);
    ui_text_c(&KF_NAME, gfx_w / 2, gfx_w * 108 / 466, "YOUR CHATS ON THE BOARD", C_DIM);
    const char *ip = wifi_ip();
    char s1[160];
    if (ip && *ip) {
        snprintf(s1, sizeof s1, "1. ON YOUR PHONE OR PC OPEN http://%s/app/telegram", ip);
    } else {
        snprintf(s1, sizeof s1, "1. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/telegram");
    }
    const char *st[4] = {s1, "2. TYPE YOUR PHONE NUMBER, SAVE. TELEGRAM SENDS A CODE.",
                         "3. TYPE THE CODE, SAVE (THEN THE 2-STEP PASSWORD, IF IT ASKS).",
                         s_lmsg[0] ? s_lmsg : "KEEP THIS APP OPEN FOR THE LOGIN."};
    const uint16_t cn = !s_lmsg[0] ? C_DIM : s_lg == LG_CODE || s_lg == LG_SIGNIN || s_lg == LG_PASS ? C_ACC : C_WARN;
    int y = gfx_w * 158 / 466;
    for (int k = 0; k < 4; k++) {
        y = rl_para(&KF_TEXT, st[k], y, 24, 22, gfx_h - 30, k == 3 ? cn : C_TEXT) + 8;
    }
}
// the messages of the chat now in the round frame
static void draw_msgs_round(const chat_t *c)
{
    const int sc = ks_ipos(&s_ks), w = text_w(), top = view_top(), bot = top + view_h();
    char b[440], a[16];
    gfx_clip_box(0, top, gfx_w, bot);
    for (int i = 0; i < c->n && i < s_lay_n && s_lay_chat == s_cur; i++) {
        const tg_msg_t *m = &c->m[i];
        const int y = top + s_mly[i] - sc;
        if (y + s_mlh[i] < top || y > bot) {
            continue;
        }
        const int bx = (gfx_w - w) / 2 - 10 + s_slide + (m->out ? 20 : 0);
        ui_rrect(bx, y, w, s_mlh[i], 10, m->out ? C_OUT : C_CARD);
        const uint16_t nc = m->out ? C_ACC : name_colour(m->from_name[0] ? m->from_name : c->c.p.title);
        gfx_fill_rect(bx + 2, y + 8, 3, s_mlh[i] - 16, nc);
        clock_of(m->date, a, sizeof a);
        const int aw = ui_text_w(nm_font(), a);
        fit(nm_font(), m->out ? "YOU" : m->from_name[0] ? m->from_name : c->c.p.title, w - aw - 34, b, sizeof b);
        txt(nm_font(), bx + 14, y + 21, b, nc);
        txt(nm_font(), bx + w - aw - 12, y + 21, a, C_DIM);
        int ly = y + 28;
        for (int k = 0; k < s_lcount[i]; k++, ly += lh()) {
            if (ly + lh() >= top && ly <= bot) {
                line_of(m->text, s_ls + s_lfirst[i], s_lcount[i], k, b, sizeof b);
                line_at(tx_font(), bx + 14, w - 28, ly + 18, b, C_TEXT);
            }
        }
        if (m->media && m->media != TM_SERVICE) {
            snprintf(b, sizeof b, "[ %s ]", media_word(m->media));
            txt(&KF_NAME, bx + 14, ly + 16, b, C_ACC);
        } else if (!s_lcount[i]) {
            txt(&KF_NAME, bx + 14, ly + 16, m->media == TM_SERVICE ? "(A CHANGE IN THE CHAT)" : "(EMPTY)", C_DIM);
        }
    }
    gfx_clip_box_off();
    rl_caps(top, bot, C_BG, C_HEADB);
    int at, sz, al;
    if (ks_bar(&s_ks, view_h(), &at, &sz, &al) && al > 64) {
        rl_bar(at, sz, view_h(), C_HEADB, C_DIM);
    }
}
// the feed in the round frame: the name of the chat and its dots in the top cap, the keys in the bottom cap
static void draw_feed_round(void)
{
    rl_disc(C_BG, C_HEADB);
    char b[120];
    int kx, ky;
    if (!s_nch) {
        ui_text_c(&KF_BIG, gfx_w / 2, gfx_w * 90 / 466, "TELEGRAM", C_ACC);
        rl_para(&KF_TEXT, "PULL FROM THE TOP > CHATS: CHOOSE YOUR CHATS", gfx_h / 2 - 4, 26, 30, gfx_h, C_DIM);
        return;
    }
    const chat_t *c = &s_ch[s_cur];
    if (!c->loaded) {
        rl_para(&KF_TEXT, s_lmsg[0] ? s_lmsg : "LOADING...", gfx_h / 2 + 8, 26, 30, gfx_h, C_DIM);
    }
    draw_msgs_round(c);
    fit(&KF_TEXT, c->c.p.title[0] ? c->c.p.title : "?", 2 * rl_half(gfx_w * 44 / 466, 24), b, sizeof b);
    ui_text_c(&KF_TEXT, gfx_w / 2, gfx_w * 60 / 466, b, C_TEXT);
    for (int i = 0; i < s_nch; i++) {
        ui_circle(gfx_w / 2 - (s_nch - 1) * 8 + i * 16, gfx_w * 72 / 466, 3, i == s_cur ? C_ACC : C_DIM, 255);
    }

    if (s_nch > 1) {
        for (int k = 0; k < 2; k++) {
            key_xy(k, &kx, &ky);
            rl_btn(kx, ky, key_r(), &KF_BIG, k ? ">" : "<", C_HEADB, C_DIM, C_TEXT);
        }
    }
    key_xy(0, &kx, &ky);
    snprintf(b, sizeof b, "%d / %d", s_cur + 1, s_nch);
    ui_text_c(&KF_TEXT, gfx_w / 2, ky + 7, b, C_DIM);
    if (!s_linked) {
        ui_text_c(&KF_LABEL, gfx_w / 2, ky + 30, "NO LINK", C_WARN);
    }
    if (!s_at_end && c->n && c->m[c->n - 1].id > c->c.seen) {  // a new message under the view
        const int y = view_top() + view_h() - 30;
        ui_rrect(gfx_w / 2 - 70, y, 140, 26, 13, C_ACC);
        ui_text_c(&KF_NAME, gfx_w / 2, y + 19, "NEW MESSAGE", rgb(255, 255, 255));
    }
}
// the choice of the chats in the round frame: rows that follow the circle, DONE in the bottom cap
static void draw_choose_round(void)
{
    rl_disc(C_BG, C_HEADB);
    const int sc = ks_ipos(&s_kc), top = view_top(), bot = top + view_h(), rh = row_h();
    char b[120];
    if (!s_ndlg) {
        rl_para(&KF_TEXT,
                s_busy || s_rq ? "LOADING YOUR CHATS..."
                : s_lmsg[0]    ? s_lmsg
                               : "NO CHATS",
                gfx_h / 2, 26, 30, gfx_h, C_DIM);
    }
    gfx_clip_box(0, top, gfx_w, bot);
    for (int i = 0; i < s_ndlg; i++) {
        const int y = top + i * rh - sc;
        int x, w;
        if (y + rh < top || y > bot || !rl_row(y, rh, 16, &x, &w)) {
            continue;
        }
        const tg_peer_t *p = &s_dlg[i];
        gfx_fill_rect(x + 10, y + rh - 1, w - 20, 1, C_HEADB);
        const int bx = x + w - 40;
        ui_rbox(bx, y + 13, 26, 26, 6, s_pick[i] ? C_ACC : C_BG, s_pick[i] ? C_ACC : C_DIM, 2);
        if (s_pick[i]) {
            ui_rrect(bx + 7, y + 20, 12, 12, 3, rgb(255, 255, 255));
        }
        fit(&KF_TEXT, p->title[0] ? p->title : "?", w - 64, b, sizeof b);
        txt(&KF_TEXT, x + 12, y + 23, b, C_TEXT);
        const char *k = p->kind == TP_USER ? "PERSON" : p->broadcast ? "CHANNEL" : "GROUP";
        if (p->unread) {
            snprintf(b, sizeof b, "%s    %d NEW", k, (int)p->unread);
        } else {
            snprintf(b, sizeof b, "%s", k);
        }
        txt(&KF_NAME, x + 12, y + 44, b, C_DIM);
    }
    gfx_clip_box_off();
    rl_caps(top, bot, C_BG, C_HEADB);
    int n = 0;
    for (int i = 0; i < s_ndlg; i++) {
        n += s_pick[i];
    }
    ui_text_c(&KF_TEXT, gfx_w / 2, gfx_w * 58 / 466, "CHOOSE YOUR CHATS", C_TEXT);
    snprintf(b, sizeof b, "%d / %d", n, TG_CHATS_MAX);
    ui_text_c(&KF_NAME, gfx_w / 2, gfx_w * 82 / 466, b, C_DIM);
    int kx, ky;
    key_xy(2, &kx, &ky);
    ui_circle(kx, ky, key_r() + 8, C_ACC, 256);
    ui_text_c(&KF_NAME, kx, ky + 6, "DONE", rgb(255, 255, 255));
}
static void draw_setup(void)
{
    if (gfx_round()) {
        draw_setup_round();
        return;
    }
    gfx_fill(C_BG);
    const int x = 20;
    char b[200];
    if (gfx_w < 400 || gfx_h >= 300) {
        // (the narrow frame: the title, then each step on wrapped lines, then the step now; the tall Tab5 frame: the
        // same with bigger text)
        const bool big = gfx_h >= 300;
        const kfont_t *fs = big ? &KF_TEXT : &KF_LABEL;
        const int xl = big ? 28 : 12, wl = gfx_w - 2 * xl, lh = big ? 26 : 16;
        txt(big ? &KF_TITLE : &KF_BIG, xl, big ? 56 : 32, "TELEGRAM", C_ACC);
        if (big) {
            txt(&KF_NAME, xl + ui_text_w(&KF_TITLE, "TELEGRAM") + 20, 52, "YOUR CHATS AND CHANNELS ON THE BOARD",
                C_DIM);
        }
        const char *ip = wifi_ip();
        char s1[160];
        if (ip && *ip) {
            snprintf(s1, sizeof s1, "1. ON YOUR PHONE OR PC OPEN http://%s/app/telegram", ip);
        } else {
            snprintf(s1, sizeof s1, "1. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/telegram");
        }
        const char *st[4] = {s1, "2. TYPE YOUR PHONE NUMBER (+972...), SAVE. TELEGRAM SENDS A CODE.",
                             "3. TYPE THE CODE, SAVE (THEN THE 2-STEP PASSWORD, IF IT ASKS).",
                             s_lmsg[0] ? s_lmsg
                                       : "KEEP THIS APP OPEN FOR THE LOGIN. THE BOARD KEEPS ONLY ITS OWN LOGIN KEY."};
        const uint16_t cn = !s_lmsg[0]                                                ? C_DIM
                            : s_lg == LG_CODE || s_lg == LG_SIGNIN || s_lg == LG_PASS ? C_ACC
                                                                                      : C_WARN;
        int y = big ? 104 : 58;
        for (int k = 0; k < 4; k++) {
            int ls[6];
            const int n = wrap(fs, st[k], wl, ls, 5);
            for (int i = 0; i < n && y < gfx_h - 4; i++, y += lh) {
                line_of(st[k], ls, n, i, b, sizeof b);
                txt(fs, xl, y, b, k == 3 ? cn : C_TEXT);
            }
            y += big ? 10 : 6;
        }
        return;
    }
    txt(&KF_BIG, x, 34, "TELEGRAM", C_ACC);
    txt(&KF_NAME, x + 150, 32, "YOUR CHATS AND CHANNELS ON THE BOARD", C_DIM);
    const char *ip = wifi_ip();
    if (ip && *ip) {
        snprintf(b, sizeof b, "1. ON YOUR PHONE OR PC OPEN  http://%s/app/telegram", ip);
    } else {
        snprintf(b, sizeof b, "1. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/telegram");
    }
    txt(&KF_NAME, x, 64, b, C_TEXT);
    txt(&KF_NAME, x, 88, "2. TYPE YOUR PHONE NUMBER (+972...), SAVE. TELEGRAM SENDS A CODE.", C_TEXT);
    txt(&KF_NAME, x, 112, "3. TYPE THE CODE, SAVE (THEN THE 2-STEP PASSWORD, IF IT ASKS).", C_TEXT);
    if (s_lmsg[0]) {  // the step now: up to 2 lines
        int ls[3];
        const int n = wrap(&KF_NAME, s_lmsg, gfx_w - 2 * x, ls, 2);
        const uint16_t c = s_lg == LG_CODE || s_lg == LG_SIGNIN || s_lg == LG_PASS ? C_ACC : C_WARN;
        for (int i = 0; i < n; i++) {
            line_of(s_lmsg, ls, n, i, b, sizeof b);
            txt(&KF_NAME, x, 140 + 22 * i, b, c);
        }
    } else {
        txt(&KF_LABEL, x, 142, "KEEP THIS APP OPEN FOR THE LOGIN. THE BOARD KEEPS ONLY ITS OWN LOGIN KEY.", C_DIM);
    }
}

static void draw_head(const char *title, const char *right)
{
    gfx_fill_rect(s_hx, 0, gfx_w - s_hx, HEAD_H, C_HEADB);
    char b[120];
    const int rw = right && *right ? ui_text_w(&KF_LABEL, right) + 16 : 0;
    fit(&KF_NAME, title, gfx_w - s_hx - 30 - rw, b, sizeof b);
    txt(&KF_NAME, s_hx + 12, 19, b, C_TEXT);
    if (rw) {
        txt(&KF_LABEL, gfx_w - rw + 4, 18, right, C_DIM);
    }
}

#if BOARD_UI_TABLET
// the list pane: one row for each chosen chat (8 rows fill the height); the current chat is lit; a dot = new messages
static void draw_list(void)
{
    gfx_fill_rect(0, 0, LIST_W, gfx_h, C_HEADB);
    gfx_fill_rect(LIST_W - 1, 0, 1, gfx_h, C_CARD);
    txt(&KF_NAME, 12, 19, "CHATS", C_ACC);
    const int rh = (gfx_h - HEAD_H) / TG_CHATS_MAX;
    char b[120];
    for (int i = 0; i < s_nch; i++) {
        const chat_t *c = &s_ch[i];
        const int y = HEAD_H + i * rh;
        if (i == s_cur) {
            gfx_fill_rect(0, y, LIST_W - 1, rh - 1, C_CARD);
            gfx_fill_rect(0, y, 3, rh - 1, C_ACC);
        }
        const bool fresh = c->n && c->m[c->n - 1].id > c->c.seen;
        fit(&KF_NAME, c->c.p.title[0] ? c->c.p.title : "?", LIST_W - 40, b, sizeof b);
        line_at(&KF_NAME, 12, LIST_W - 40, y + rh / 2 - 2, b, i == s_cur ? C_TEXT : C_DIM);
        if (c->n) {
            char a[16];
            clock_of(c->m[c->n - 1].date, a, sizeof a);
            txt(&KF_LABEL, 12, y + rh - 5, a, C_DIM);
        }
        if (fresh) {
            ui_circle(LIST_W - 18, y + rh / 2, 5, C_ACC, 255);
        }
        gfx_fill_rect(10, y + rh - 1, LIST_W - 20, 1, C_BG);
    }
}
#endif

static void draw_feed(void)
{
    if (gfx_round()) {
        draw_feed_round();
        return;
    }
    gfx_fill(C_BG);
    if (!s_nch) {
        draw_head("TELEGRAM", "");
        ui_text_c(&KF_NAME, gfx_w / 2, gfx_h / 2 + 10, "PULL FROM THE TOP > CHATS: CHOOSE YOUR CHATS", C_DIM);
        return;
    }
    chat_t *c = &s_ch[s_cur];
    const int fx = feed_x(), sc = ks_ipos(&s_ks), ox = s_slide + fx, w = text_w();
    char b[440], a[16];
    if (!c->loaded) {
        ui_text_c(&KF_NAME, (gfx_w + fx) / 2 + ox - fx, gfx_h / 2 + 12, s_lmsg[0] ? s_lmsg : "LOADING...", C_DIM);
    }
    for (int i = 0; i < c->n && i < s_lay_n && s_lay_chat == s_cur; i++) {
        const tg_msg_t *m = &c->m[i];
        int y = HEAD_H + s_mly[i] - sc;
        if (y + s_mlh[i] < HEAD_H || y > gfx_h) {
            continue;
        }
        const int bx = 12 + ox + (m->out ? 20 : 0);
        gfx_fill_rect(bx, y, w, s_mlh[i], m->out ? C_OUT : C_CARD);
        const uint16_t nc = m->out ? C_ACC : name_colour(m->from_name[0] ? m->from_name : c->c.p.title);
        gfx_fill_rect(bx, y, 3, s_mlh[i], nc);
        clock_of(m->date, a, sizeof a);
        const int aw = ui_text_w(&KF_LABEL, a);
        fit(&KF_LABEL, m->out ? "YOU" : m->from_name[0] ? m->from_name : c->c.p.title, w - aw - 30, b, sizeof b);
        txt(&KF_LABEL, bx + 12, y + 17, b, nc);
        txt(&KF_LABEL, bx + w - aw - 10, y + 17, a, C_DIM);
        int ly = y + 24;
        for (int k = 0; k < s_lcount[i]; k++, ly += LH) {
            if (ly + LH < HEAD_H || ly > gfx_h) {
                continue;
            }
            line_of(m->text, s_ls + s_lfirst[i], s_lcount[i], k, b, sizeof b);
            line_at(&KF_NAME, bx + 12, w - 24, ly + 14, b, C_TEXT);
        }
        if (m->media && m->media != TM_SERVICE) {
            snprintf(b, sizeof b, "[ %s ]", media_word(m->media));
            txt(&KF_LABEL, bx + 12, ly + 14, b, C_ACC);
        } else if (!s_lcount[i]) {
            txt(&KF_LABEL, bx + 12, ly + 14, m->media == TM_SERVICE ? "(A CHANGE IN THE CHAT)" : "(EMPTY)", C_DIM);
        }
    }
    int at, sz, al;
    if (ks_bar(&s_ks, gfx_h - HEAD_H - 6, &at, &sz, &al) && al > 64) {
        gfx_fill_rect(gfx_w - 4, HEAD_H + 3 + at, 2, sz, C_DIM);
    }
    // the head (over the messages): the title, the place in the chats, the link
    char r[48];
    snprintf(r, sizeof r, "%s%d / %d", s_linked ? "" : "NO LINK  ", s_cur + 1, s_nch);
#if BOARD_UI_TABLET
    if (two_pane()) {
        draw_list();
        s_hx = fx;
        draw_head(c->c.p.title, s_linked ? "" : "NO LINK");
        s_hx = 0;
    } else
#endif
    {
        draw_head(c->c.p.title, r);
        for (int i = 0; i < s_nch; i++) {
            ui_circle(gfx_w / 2 - (s_nch - 1) * 6 + i * 12, HEAD_H - 4, 2, i == s_cur ? C_ACC : C_DIM, 255);
        }
    }
    if (!s_at_end && c->n && c->m[c->n - 1].id > c->c.seen) {  // a new message under the view
        ui_rrect(gfx_w - 120, gfx_h - 26, 108, 20, 8, C_ACC);
        ui_text_c(&KF_LABEL, gfx_w - 66, gfx_h - 11, "NEW MESSAGE", rgb(255, 255, 255));
    }
}

static void draw_choose(void)
{
    if (gfx_round()) {
        draw_choose_round();
        return;
    }
    gfx_fill(C_BG);
    const int sc = ks_ipos(&s_kc);
    char b[120];
    if (!s_ndlg) {
        ui_text_c(&KF_NAME, gfx_w / 2, gfx_h / 2 + 12,
                  s_busy || s_rq ? "LOADING YOUR CHATS..."
                  : s_lmsg[0]    ? s_lmsg
                                 : "NO CHATS",
                  C_DIM);
    }
    for (int i = 0; i < s_ndlg; i++) {
        int y = HEAD_H + i * 44 - sc;
        if (y + 44 < HEAD_H || y > gfx_h) {
            continue;
        }
        const tg_peer_t *p = &s_dlg[i];
        gfx_fill_rect(12, y + 43, gfx_w - 24, 1, C_HEADB);
        ui_rbox(gfx_w - 50, y + 10, 24, 24, 6, s_pick[i] ? C_ACC : C_BG, s_pick[i] ? C_ACC : C_DIM, 2);
        if (s_pick[i]) {
            ui_rrect(gfx_w - 44, y + 16, 12, 12, 3, rgb(255, 255, 255));
        }
        fit(&KF_NAME, p->title[0] ? p->title : "?", gfx_w - 90, b, sizeof b);
        txt(&KF_NAME, 16, y + 20, b, C_TEXT);
        const char *k = p->kind == TP_USER ? "PERSON" : p->broadcast ? "CHANNEL" : "GROUP";
        if (p->unread) {
            snprintf(b, sizeof b, "%s    %d NEW", k, (int)p->unread);
        } else {
            snprintf(b, sizeof b, "%s", k);
        }
        txt(&KF_LABEL, 16, y + 37, b, C_DIM);
    }
    int n = 0;
    for (int i = 0; i < s_ndlg; i++) {
        n += s_pick[i];
    }
    if (gfx_w < 400) {
        snprintf(b, sizeof b, "CHOOSE CHATS %d / %d", n, TG_CHATS_MAX);  // (left of DONE)
    } else {
        snprintf(b, sizeof b, "CHOOSE UP TO %d CHATS (%d)", TG_CHATS_MAX, n);
    }
    draw_head(b, "");
    ui_rrect(gfx_w - 104, 3, 96, HEAD_H - 6, 8, C_ACC);
    ui_text_c(&KF_LABEL, gfx_w - 56, 18, "DONE", rgb(255, 255, 255));
}

static void render(int64_t now)
{
    (void)now;
    if (s_state == ST_SETUP) {
        draw_setup();
    } else if (s_state == ST_CHOOSE) {
        draw_choose();
    } else {
        draw_feed();
    }
}

#include "tficon/tficon.h"
// the menu icon: a paper plane flies; its dashed trail goes by behind it
static void icon(int x, int y, int s)
{
    tfi_begin(x, y, s);
    tfi_store();
    tfi_box_t b = tfi_tile(x, y, s, tfi_hex(0x5bc8ff), tfi_hex(0x0a6fbf));
    float u = s / 100.0f, ph = tfi_ph(2);
    float bob = fsin(ph * 6.2831853f) * 4 * u;
    float px = x + 60 * u, py = y + 42 * u + bob;
    // the trail: dashes on a curve to the lower left, they move away from the plane
    tfd_clip(b.x, b.y, b.x + b.w, b.y + b.h);
    for (int k = 0; k < 5; k++) {
        float q = (k + ph * 2 - (int)(ph * 2)) / 6.0f;
        float t0 = q, t1 = q + 0.08f;
        float ax = px - 12 * u - t0 * 48 * u, ay2 = py + 10 * u + t0 * 30 * u + fsin(t0 * 6.28f) * 4 * u - bob * t0;
        float bx = px - 12 * u - t1 * 48 * u, by = py + 10 * u + t1 * 30 * u + fsin(t1 * 6.28f) * 4 * u - bob * t1;
        tfi_line(ax, ay2, bx, by, 3 * u, true, rgb(255, 255, 255), (int)(200 * (1 - q)));
    }
    tfd_clip(x, y, x + s, y + s);
    // the plane: the far wing (shade), the body, the near wing
    float w1[6] = {px + 22 * u, py - 18 * u, px - 22 * u, py, px - 2 * u, py + 6 * u};
    float w2[6] = {px + 22 * u, py - 18 * u, px - 2 * u, py + 6 * u, px + 4 * u, py + 20 * u};
    float w3[6] = {px - 2 * u, py + 6 * u, px + 4 * u, py + 20 * u, px - 6 * u, py + 12 * u};
    float sd[6] = {w1[0], w1[1] + 4 * u, w1[2], w1[3] + 4 * u, w2[4], w2[5] + 4 * u};
    tfi_convex(sd, 3, 0, 60);
    tfi_convex(w1, 3, rgb(255, 255, 255), 256);
    tfi_convex(w2, 3, tfi_hex(0xd6ecfa), 256);
    tfi_convex(w3, 3, tfi_hex(0xa8d4f0), 256);
    tfi_end();
}

const app_t app_telegram = {
        .name = "TELEGRAM",
        .landscape = true,
        .round = APP_ROUND_HI,  // (the round boards: the native round frame and the round layout of draw_feed_round)
        .init = init,
        .enter = enter,
        .leave = leave,
        .update = update,
        .input = input,
        .render = render,
        .draw_icon = icon,
};
