// REDDIT (a store app): the user's SAVED posts and comments (or the INBOX) on the 3.49 in landscape, one at a
// time: the title first, then the text. A finger that rests on the screen scrolls the text slowly (SPEED in the settings
// panel: SLOW / MEDIUM / FAST); a drag scrolls (the shared momentum scroll); a swipe to the side = the next or the last
// post. The data: the private RSS feeds of the account (old.reddit.com > preferences > RSS feeds): the user pastes the
// addresses on the board page /app/reddit (the secrets "saved", "inbox"). No Reddit app: Reddit gives new API apps only
// with its approval. READ ONLY. The watcher (rd_watch.c) sends a notice for each new message of the inbox feed.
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
#include "rd_api.h"
#include "kscroll/kscroll.h"
#include "rndlay/rndlay.h"

#define ITEMS_MAX 25
#define POOL_N    (200 * 1024)
#define LINES_MAX 900
#define HEAD_H    22
#define C_BG      rgb(18, 18, 22)
#define C_HEADB   rgb(30, 30, 36)
#define C_TEXT    rgb(232, 232, 236)
#define C_DIM     rgb(140, 142, 150)
#define C_ACC     rgb(255, 90, 40)
#define C_TITLE   rgb(255, 255, 255)

enum {
    ST_SETUP,
    ST_READ
};
static int s_state;
static char s_msg[128];
static rd_item_t *s_it;  // PSRAM, ITEMS_MAX
static char *s_pool;     // the texts (PSRAM)
static int s_n, s_cur;
static int64_t s_now, s_check_t, s_listed_at;
static kscroll_t s_ks;
static int *s_ls;                         // the lines: the title, then the text
static int s_ntl, s_nl, s_lay = -1, s_h;  // the lines of the title, of the text; the item laid out; the height
static int s_x0, s_y0, s_slide;
static int64_t s_down_t;
static bool s_down, s_side, s_moved;
static float s_auto;  // the slow scroll of a resting finger (px, a part of a px kept)

// ---------------------------------------------------------------- the network task (a PSRAM stack: no flash here)
enum {
    RQ_NONE,
    RQ_LIST
};
static volatile int s_rq, s_done, s_res;
static volatile bool s_quit, s_alive, s_busy;
static char s_url[2][600];  // the RSS addresses (SAVED, INBOX): the app task reads them
static char s_nerr[96];
static rd_item_t *s_nit;  // the result of RQ_LIST (PSRAM)
static char *s_npool;
static volatile int s_nn;
static int s_list_kind;  // 0 SAVED, 1 INBOX
#ifdef ESP_PLATFORM
static TaskHandle_t s_task;
static TaskHandle_t volatile s_orphan;  // the task of a left app that is still in a link (it deletes itself)
static void net_task(void *arg)
{
    (void)arg;
    while (!s_quit) {
        const int rq = s_rq;
        if (rq == RQ_NONE) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        s_busy = true;
        s_rq = RQ_NONE;
        bool ok = false;
        if (rq == RQ_LIST) {
            const char *u = s_url[s_list_kind ? 1 : 0];
            int n = u[0] ? rd_feed(u, s_nit, ITEMS_MAX, s_npool, POOL_N, &s_quit) : -1;
            if (!u[0]) {
                snprintf(s_nerr, sizeof s_nerr,
                         s_list_kind ? "NO RSS ADDRESS OF THE INBOX ON THE PAGE" : "NO RSS ADDRESS ON THE PAGE");
            }
            s_nn = n > 0 ? n : 0;
            ok = n >= 0;
            if (!ok && u[0]) {
                snprintf(s_nerr, sizeof s_nerr, "%s", rd_err());
            }
        }
        s_res = ok;
        s_done = rq;
        s_busy = false;
    }
    rd_free_buf();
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
#endif
static bool idle(void)
{
    return s_rq == RQ_NONE && !s_busy && !s_done;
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
    if (xTaskCreatePinnedToCoreWithCaps(net_task, "reddit", 12288, NULL, 3, &s_task, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_task = NULL;
        s_alive = false;
        snprintf(s_msg, sizeof s_msg, "NO MEMORY FOR THE NETWORK");
    }
#endif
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
    strlcpy(out, s, (size_t)n);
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
static void age(int32_t t, char *o, int n)
{
    time_t now = time(NULL);
    long s = t && now > t ? (long)(now - t) : 0;
    if (s < 3600) {
        snprintf(o, (size_t)n, "%ld MIN", s / 60);
    } else if (s < 86400) {
        snprintf(o, (size_t)n, "%ld H", s / 3600);
    } else if (s < 86400 * 365) {
        snprintf(o, (size_t)n, "%ld D", s / 86400);
    } else {
        snprintf(o, (size_t)n, "%ld Y", s / (86400 * 365));
    }
}

// ---------------------------------------------------------------- the layout of the item now
#define TL_H 24  // a line of the title (KF_TEXT)
#define LH   19  // a line of the text (KF_NAME)
#if BOARD_UI_TABLET
// THE TAB5: TWO PANES (landscape, 640 x 360): the list of the posts at the left, the post now in the rest
#define LIST_W 220
#define ROW_H  52
static kscroll_t s_kl;  // the scroll of the list pane
static bool s_in_list;  // the finger came down in the list pane
static bool two_pane(void)
{
    return gfx_w >= 600 && gfx_h >= 300;
}
static int read_x(void)
{
    return two_pane() ? LIST_W : 0;
}
// the list follows the post now (after a swipe in the post)
static void list_show(void)
{
    const float y = (float)(s_cur * ROW_H), view = (float)(gfx_h - HEAD_H);
    ks_set_max(&s_kl, (float)(s_n * ROW_H) - view);
    if (y < ks_pos(&s_kl)) {
        ks_to(&s_kl, y);
    } else if (y + ROW_H > ks_pos(&s_kl) + view) {
        ks_to(&s_kl, y + ROW_H - view);
    }
}
#else
static int read_x(void)
{
    return 0;
}
#endif
// THE ROUND FRAME (APP_ROUND_HI): the head in the top cap, the post in a middle column of 0.76 x gfx_w (its rows
// stay inside the circle), the keys < and > and the place in the list in the bottom cap, the scroll bar on the arc
static int text_w(void)
{
    return gfx_round() ? gfx_w * 76 / 100 : gfx_w - read_x() - 36;
}
static int view_top(void)
{
    return gfx_round() ? gfx_w * 215 / 1000 : HEAD_H;
}
static int view_h(void)
{
    return gfx_round() ? gfx_w * 80 / 100 - view_top() : gfx_h - HEAD_H;
}
// the fonts and the line heights of the title and the text (bigger in the round frame)
static const kfont_t *tl_font(void)
{
    return gfx_round() ? &KF_BIG : &KF_TEXT;
}
static const kfont_t *tx_font(void)
{
    return gfx_round() ? &KF_TEXT : &KF_NAME;
}
static int tl_h(void)
{
    return gfx_round() ? 30 : TL_H;
}
static int lh(void)
{
    return gfx_round() ? 24 : LH;
}
// the keys of the bottom cap: the centre of the key k (0 = back, 1 = next) and their radius
static int key_r(void)
{
    return gfx_w * 27 / 466;
}
static void key_xy(int k, int *x, int *y)
{
    *x = gfx_w / 2 + (k ? 1 : -1) * gfx_w * 80 / 466;
    *y = gfx_w * 405 / 466;
}
static void layout(void)
{
    if (s_lay == s_cur || s_cur >= s_n) {
        return;
    }
    const rd_item_t *it = &s_it[s_cur];
    s_ntl = wrap(tl_font(), it->title[0] ? it->title : "(NO TITLE)", text_w(), s_ls, 8);
    s_nl = it->text && it->text[0] ? wrap(tx_font(), it->text, text_w(), s_ls + s_ntl, LINES_MAX - s_ntl) : 0;
    s_h = 8 + s_ntl * tl_h() + 8 + (it->media ? 22 : 0) + s_nl * lh() + 16;
    s_lay = s_cur;
    ks_init(&s_ks, (float)view_h(), (float)(s_h - view_h()));
#if BOARD_UI_TABLET
    if (two_pane()) {
        list_show();
    }
#endif
    s_auto = 0;
}
static void go(int i, int dir)
{
    if (i < 0 || i >= s_n || i == s_cur) {
        return;
    }
    s_cur = i;
    s_lay = -1;
    s_slide = dir * gfx_w / 3;
    layout();
    store_set("rd_at", (uint32_t)i);
    sfx_play(SFX_TICK);
}

// ---------------------------------------------------------------- the panel: SPEED, LIST, UPDATE NOW
static const char *const SPEEDS[] = {"SLOW", "איטי", "MEDIUM", "בינוני", "FAST", "מהיר"};
static const char *const LISTS[] = {"SAVED", "שמורים", "INBOX", "הודעות"};
static const pitem_t ITEMS[] = {
        {PI_PICK, 0, 3, 1, {"SPEED", "מהירות"}, SPEEDS, "rd_speed"},
        {PI_PICK, 1, 2, 0, {"LIST", "רשימה"}, LISTS, "rd_list"},
        {PI_ACT, 2, 0, 0, {"UPDATE NOW", "רענון"}, NULL, NULL},
};
static bool item_shown(int id)
{
    (void)id;
    return s_state == ST_READ;
}
static void item_set(int id, int v)
{
    if (id == 1) {
        s_list_kind = v;
        s_n = 0;
        s_cur = 0;
        s_lay = -1;
    }
    if ((id == 1 || id == 2) && idle()) {
        s_listed_at = s_now;
        snprintf(s_msg, sizeof s_msg, "UPDATING");
        s_rq = RQ_LIST;
    }
}
static const pitems_t PANEL = {ITEMS, 3, item_shown, NULL, item_set, NULL, NULL};

// ---------------------------------------------------------------- the login (the app task: the secrets) and the results
static void status(const char *s)
{
    snprintf(s_msg, sizeof s_msg, "%s", s);
    tfn_secret_set("status", s);
}
// the addresses of the page (the app task: the flash); true when they changed
static bool load_urls(void)
{
    char v[2][600];
    for (int i = 0; i < 2; i++) {
        if (tfn_secret_get(i ? "inbox" : "saved", v[i], sizeof v[i]) <= 0) {
            v[i][0] = 0;
        }
    }
    const bool ch = strcmp(v[0], s_url[0]) || strcmp(v[1], s_url[1]);
    memcpy(s_url, v, sizeof s_url);
    memset(v, 0, sizeof v);
    return ch;
}
static void take(void)
{
    if (!s_done) {
        return;
    }
    if (s_done == RQ_LIST) {
        if (s_res) {
            memcpy(s_it, s_nit, sizeof s_it[0] * (size_t)s_nn);
            memcpy(s_pool, s_npool, POOL_N);
            for (int i = 0; i < s_nn; i++) {  // (the texts: from the pool of the net task to the pool of the app)
                const char *x = s_nit[i].text;
                s_it[i].text = x && x >= s_npool && x < s_npool + POOL_N ? s_pool + (x - s_npool) : (char *)"";
            }
            s_n = s_nn;
            if (s_cur >= s_n) {
                s_cur = 0;
            }
            s_lay = -1;
            snprintf(s_msg, sizeof s_msg,
                     s_n           ? ""
                     : s_list_kind ? "NO MESSAGES IN THE INBOX FEED"
                                   : "NO SAVED POSTS IN THE FEED");
            char st[120];
            snprintf(st, sizeof st, "THE BOARD READS THE FEED: %d %s", s_n,
                     s_list_kind ? "MESSAGES OF THE INBOX" : "SAVED POSTS AND COMMENTS");
            tfn_secret_set("status", st);
        } else {
            snprintf(s_msg, sizeof s_msg, "%s", s_nerr);
            char st[140];
            snprintf(st, sizeof st, "THE BOARD SAYS: %s", s_nerr);
            tfn_secret_set("status", st);
        }
    }
    s_done = 0;
}
// each 2 s: LOG OUT, a new address on the page
static void page_check(void)
{
    char v[8];
    if (tfn_secret_get("logout", v, sizeof v) > 0) {
        tfn_secret_set("logout", NULL);
        memset(s_url, 0, sizeof s_url);
        s_n = 0;
        s_state = ST_SETUP;
        snprintf(s_msg, sizeof s_msg, "LOGGED OUT: THE RSS ADDRESSES ARE GONE");
        return;
    }
    if (!idle()) {
        return;
    }
    if (load_urls() || (s_state == ST_SETUP && s_url[0][0])) {
        if (!s_url[0][0] && !s_url[1][0]) {
            s_state = ST_SETUP;
            return;
        }
        if (s_list_kind && !s_url[1][0]) {
            s_list_kind = 0;
        }
        s_state = ST_READ;
        s_n = 0;
        s_cur = 0;
        s_lay = -1;
        start_net();
        snprintf(s_msg, sizeof s_msg, "UPDATING");
        s_listed_at = s_now;
        s_rq = RQ_LIST;
    }
}

// ---------------------------------------------------------------- the app
static void init(void)
{
}

static void enter(int64_t now)
{
    s_now = now;
    if (!s_it) {
        s_it = heap_caps_calloc(ITEMS_MAX, sizeof(rd_item_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_nit) {
        s_nit = heap_caps_calloc(ITEMS_MAX, sizeof(rd_item_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_pool) {
        s_pool = heap_caps_calloc(1, POOL_N, MALLOC_CAP_SPIRAM);
    }
    if (!s_npool) {
        s_npool = heap_caps_calloc(1, POOL_N, MALLOC_CAP_SPIRAM);
    }
    if (!s_ls) {
        s_ls = heap_caps_calloc(LINES_MAX, sizeof(int), MALLOC_CAP_SPIRAM);
    }
    s_n = 0;
    s_cur = 0;
    s_lay = -1;
    s_rq = RQ_NONE;
    s_done = 0;
    s_msg[0] = 0;
    s_slide = 0;
#if BOARD_UI_TABLET
    ks_init(&s_kl, (float)(gfx_h - HEAD_H), 0);
    s_in_list = false;
#endif
    if (!strcmp(app_launch_arg(), "list=inbox")) {
        store_set("rd_list", 1);  // (a notice of a message)
    }
    s_list_kind = (int)store_get("rd_list", 0);
    sysui_panel_items(&PANEL);
    if (!s_it || !s_nit || !s_pool || !s_npool || !s_ls) {
        s_state = ST_SETUP;
        snprintf(s_msg, sizeof s_msg, "NO MEMORY");
        return;
    }
    memset(s_url, 0, sizeof s_url);
    page_check();  // (the addresses: the feed starts when the page has one)
    if (s_state != ST_READ) {
        s_state = ST_SETUP;
        if (tfn_secret_get("status", s_msg, sizeof s_msg) <= 0) {
            s_msg[0] = 0;
        }
    }
#ifndef ESP_PLATFORM
    // (the PC: a demo list for the pictures and the fuzz)
    if (s_state == ST_READ) {
        static const char *const T[] = {"I built a tiny arcade on an ESP32 board with a long screen",
                                        "TIL octopuses have three hearts", "מתכון: שקשוקה עם פלפלים קלויים"};
        static const char *const X[] = {
                ("It has 60 games now. The hardest part was the touch panel: it lost the second finger after a "
                 "drag. The fix was to read 14 bytes, not 32.\n\nThe next step is a store of apps on the SD card."),
                "", "מחממים שמן, מוסיפים בצל ופלפלים, ואז את העגבניות. אחרי עשר דקות שוברים את הביצים."};
        s_n = 3;
        int used = 0;
        for (int i = 0; i < 3; i++) {
            memset(&s_it[i], 0, sizeof s_it[i]);
            s_it[i].kind = RK_POST;
            snprintf(s_it[i].title, RD_TITLE, "%s", T[i]);
            snprintf(s_it[i].sub, RD_SUB, i == 1 ? "todayilearned" : i == 2 ? "israel" : "esp32");
            snprintf(s_it[i].author, 32, "maker_%d", i);
            snprintf(s_it[i].domain, 48, i == 1 ? "i.redd.it" : "self.x");
            s_it[i].media = i == 1 ? RM_IMAGE : RM_NONE;
            s_it[i].created = (int32_t)time(NULL) - 86400 * (i + 1);
            s_it[i].text = s_pool + used;
            snprintf(s_pool + used, POOL_N - used, "%s", X[i]);
            used += (int)strlen(X[i]) + 1;
        }
        s_rq = RQ_NONE;
        s_msg[0] = 0;
    }
#endif
    int at = (int)store_get("rd_at", 0);
    s_cur = at < s_n ? at : 0;
}

static void leave(void)
{
    s_quit = true;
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
    memset(s_url, 0, sizeof s_url);
    heap_caps_free(s_it);
    heap_caps_free(s_nit);
    heap_caps_free(s_pool);
    heap_caps_free(s_npool);
    heap_caps_free(s_ls);
    s_it = s_nit = NULL;
    s_pool = s_npool = NULL;
    s_ls = NULL;
}

static void update(int64_t now)
{
    const int64_t dt = now - s_now;
    s_now = now;
    take();
    if (now - s_check_t > 2000) {
        s_check_t = now;
        page_check();
    }
    if (s_state == ST_READ && idle() && now - s_listed_at > 10 * 60000) {  // (a new list each 10 minutes)
        s_listed_at = now;
        s_rq = RQ_LIST;
    }
    if (s_state == ST_READ && s_n) {
        layout();
        // a finger that rests (no move) for 0.3 s: the slow scroll, at the speed of the panel
        if (s_down && !s_side && !s_moved && now - s_down_t > 300) {
            static const float PXS[3] = {22.0f, 42.0f, 75.0f};
            const int sp = (int)store_get("rd_speed", 1);
            s_auto += PXS[sp >= 0 && sp < 3 ? sp : 1] * (float)(dt > 100 ? 100 : dt) / 1000.0f;
            if (s_auto >= 1.0f) {
                const int step = (int)s_auto;
                s_auto -= (float)step;
                ks_jump(&s_ks, ks_pos(&s_ks) + (float)step);
            }
        }
    }
    if (s_slide) {
        s_slide = s_slide * 7 / 10;
    }
    ks_update(&s_ks, now);
#if BOARD_UI_TABLET
    ks_set_max(&s_kl, (float)(s_n * ROW_H - (gfx_h - HEAD_H)));
    ks_update(&s_kl, now);
#endif
}

static void input(const input_event_t *ev)
{
    if (s_state != ST_READ || !s_n) {
        return;
    }
#if BOARD_UI_TABLET
    // (the list pane: its own scroll; a tap opens that post)
    if (two_pane() && (ev->kind == IN_DOWN ? ev->x < LIST_W : s_in_list)) {
        switch (ev->kind) {
        case IN_DOWN:
            s_in_list = true;
            ks_down(&s_kl, (float)ev->y, ev->t_ms);
            break;
        case IN_MOVE:
            if (ks_move(&s_kl, (float)ev->y, ev->t_ms)) {
                input_tap_cancel();
            }
            break;
        case IN_UP:
            ks_up(&s_kl, ev->t_ms);
            s_in_list = false;
            break;
        case IN_TAP:
            if (ev->y >= HEAD_H && ks_tap_ok(&s_kl)) {
                const int i = (ev->y - HEAD_H + ks_ipos(&s_kl)) / ROW_H;
                if (i >= 0 && i < s_n) {
                    go(i, i > s_cur ? 1 : -1);
                }
            }
            break;
        default:
            break;
        }
        return;
    }
#endif
    if (gfx_round() && ev->kind == IN_TAP) {
        for (int k = 0; k < 2; k++) {
            int kx, ky;
            key_xy(k, &kx, &ky);
            if (rl_hit(ev->x, ev->y, kx, ky, key_r())) {
                if (k) {
                    go(s_cur + 1 < s_n ? s_cur + 1 : 0, 1);
                } else {
                    go(s_cur > 0 ? s_cur - 1 : s_n - 1, -1);
                }
                return;
            }
        }
    }
    switch (ev->kind) {
    case IN_DOWN:
        s_x0 = ev->x;
        s_y0 = ev->y;
        s_down = true;
        s_side = s_moved = false;
        s_down_t = ev->t_ms;
        ks_down(&s_ks, (float)ev->y, ev->t_ms);
        break;
    case IN_MOVE: {
        const int dx = ev->x - s_x0, dy = ev->y - s_y0;
        if (!s_side && !ks_dragging(&s_ks) && abs(dx) > 18 && abs(dx) > abs(dy) * 3 / 2) {
            s_side = true;
            input_tap_cancel();
        }
        if (!s_side && ks_move(&s_ks, (float)ev->y, ev->t_ms)) {
            s_moved = true;
            input_tap_cancel();
        }
        break;
    }
    case IN_UP:
        ks_up(&s_ks, ev->t_ms);
        if (s_side) {
            const int dx = ev->x - s_x0;
            if (dx < -50) {
                go(s_cur + 1 < s_n ? s_cur + 1 : 0, 1);
            } else if (dx > 50) {
                go(s_cur > 0 ? s_cur - 1 : s_n - 1, -1);
            }
        }
        s_down = false;
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- drawing
// the round frame: REDDIT in the top cap, the steps in rows that follow the circle
static void draw_setup_round(void)
{
    rl_disc(C_BG, C_HEADB);
    ui_text_c(&KF_BIG, gfx_w / 2, gfx_w * 80 / 466, "REDDIT", C_ACC);
    ui_text_c(&KF_NAME, gfx_w / 2, gfx_w * 108 / 466, "SAVED POSTS, READ ONLY", C_DIM);
    const char *ip = wifi_ip();
    char s1[160], b[200];
    if (ip && *ip) {
        snprintf(s1, sizeof s1, "1. ON YOUR PHONE OR PC OPEN http://%s/app/reddit", ip);
    } else {
        snprintf(s1, sizeof s1, "1. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/reddit");
    }
    const char *st[4] = {s1, "2. PASTE THE RSS ADDRESS OF YOUR SAVED LINKS.",
                         "3. PUSH SAVE: YOUR SAVED POSTS OPEN HERE.",
                         s_msg[0] ? s_msg : "THE BOARD KEEPS THE ADDRESSES PRIVATE."};
    const uint16_t cn = !s_msg[0] ? C_DIM : strstr(s_msg, "...") ? C_TEXT : C_ACC;
    int y = gfx_w * 140 / 466;
    for (int k = 0; k < 4; k++) {
        int x, w, ls[6];
        rl_row(y, 24 * 3, 18, &x, &w);
        const int n = wrap(&KF_TEXT, st[k], w, ls, 4);
        for (int i = 0; i < n && y < gfx_h - 40; i++, y += 24) {
            line_of(st[k], ls, n, i, b, sizeof b);
            ui_text_c(&KF_TEXT, gfx_w / 2, y + 18, b, k == 3 ? cn : C_TEXT);
        }
        y += 8;
    }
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
        txt(big ? &KF_TITLE : &KF_BIG, xl, big ? 56 : 32, "REDDIT", C_ACC);
        txt(big ? &KF_NAME : &KF_LABEL, xl + (big ? ui_text_w(&KF_TITLE, "REDDIT") + 20 : 112), big ? 52 : 30,
            big ? "YOUR SAVED POSTS AND YOUR INBOX, READ ONLY" : "SAVED POSTS, READ ONLY", C_DIM);
        const char *ip = wifi_ip();
        char s1[160];
        if (ip && *ip) {
            snprintf(s1, sizeof s1, "1. ON YOUR PHONE OR PC OPEN http://%s/app/reddit", ip);
        } else {
            snprintf(s1, sizeof s1, "1. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/reddit");
        }
        const char *st[4] = {s1, "2. PASTE THE RSS ADDRESS OF YOUR SAVED LINKS (THE PAGE SAYS WHERE).",
                             "3. PUSH SAVE: YOUR SAVED POSTS OPEN HERE. NO REDDIT APP IS NEEDED.",
                             s_msg[0] ? s_msg
                                      : "THE ADDRESSES ARE PRIVATE: THE BOARD KEEPS THEM. LOG OUT ON THE SAME PAGE."};
        const uint16_t cn = !s_msg[0] ? C_DIM : strstr(s_msg, "...") ? C_TEXT : C_ACC;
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
    txt(&KF_BIG, x, 34, "REDDIT", C_ACC);
    txt(&KF_NAME, x + 122, 32, "YOUR SAVED POSTS AND YOUR INBOX, READ ONLY", C_DIM);
    const char *ip = wifi_ip();
    if (ip && *ip) {
        snprintf(b, sizeof b, "1. ON YOUR PHONE OR PC OPEN  http://%s/app/reddit", ip);
    } else {
        snprintf(b, sizeof b, "1. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/reddit");
    }
    txt(&KF_NAME, x, 64, b, C_TEXT);
    txt(&KF_NAME, x, 88, "2. PASTE THE RSS ADDRESS OF YOUR SAVED LINKS (THE PAGE SAYS WHERE).", C_TEXT);
    txt(&KF_NAME, x, 112, "3. PUSH SAVE: YOUR SAVED POSTS OPEN HERE. NO REDDIT APP IS NEEDED.", C_TEXT);
    if (s_msg[0]) {
        int ls[3];
        const int n = wrap(&KF_NAME, s_msg, gfx_w - 2 * x, ls, 2);
        for (int i = 0; i < n; i++) {
            line_of(s_msg, ls, n, i, b, sizeof b);
            txt(&KF_NAME, x, 140 + 22 * i, b, strstr(s_msg, "...") ? C_TEXT : C_ACC);
        }
    } else {
        txt(&KF_LABEL, x, 142, "THE ADDRESSES ARE PRIVATE: THE BOARD KEEPS THEM. LOG OUT ON THE SAME PAGE.", C_DIM);
    }
}

#if BOARD_UI_TABLET
// the list pane: a row for each post (the title on one line, then r/sub and the age); the post now is lit
static void draw_list(void)
{
    gfx_fill_rect(0, 0, LIST_W, gfx_h, C_HEADB);
    gfx_fill_rect(LIST_W - 1, 0, 1, gfx_h, C_BG);
    const int sc = ks_ipos(&s_kl);
    char b[200], a[16], f[200];
    for (int i = 0; i < s_n; i++) {
        const int y = HEAD_H + i * ROW_H - sc;
        if (y + ROW_H < HEAD_H || y > gfx_h) {
            continue;
        }
        const rd_item_t *it = &s_it[i];
        if (i == s_cur) {
            gfx_fill_rect(0, y, LIST_W - 1, ROW_H - 1, C_BG);
            gfx_fill_rect(0, y, 3, ROW_H - 1, C_ACC);
        }
        const char *t = it->title[0] ? it->title : it->text && it->text[0] ? it->text : "(NO TITLE)";
        fit(&KF_NAME, t, LIST_W - 24, f, sizeof f);
        line_at(&KF_NAME, 12, LIST_W - 24, y + 21, f, i == s_cur ? C_TITLE : C_TEXT);
        age(it->created, a, sizeof a);
        if (it->kind == RK_MSG || !it->sub[0]) {
            snprintf(b, sizeof b, "u/%s  %s", it->author, a);
        } else {
            snprintf(b, sizeof b, "r/%s  %s", it->sub, a);
        }
        fit(&KF_LABEL, b, LIST_W - 24, f, sizeof f);
        txt(&KF_LABEL, 12, y + 41, f, C_DIM);
        gfx_fill_rect(10, y + ROW_H - 1, LIST_W - 20, 1, C_BG);
    }
    gfx_fill_rect(0, 0, LIST_W, HEAD_H, C_HEADB);
    snprintf(b, sizeof b, "%s  %d", s_list_kind ? "INBOX" : "SAVED", s_n);
    txt(&KF_LABEL, 12, 16, b, C_ACC);
    int at, sz, al;
    if (ks_bar(&s_kl, gfx_h - HEAD_H - 6, &at, &sz, &al) && al > 64) {
        gfx_fill_rect(LIST_W - 5, HEAD_H + 3 + at, 2, sz, C_DIM);
    }
}
#endif

// the post in the round frame: the head in the top cap, the post in the middle column, the keys in the bottom cap
static void draw_post_round(void)
{
    const rd_item_t *it = &s_it[s_cur];
    char b[440], a[16];
    const int w = text_w(), x = (gfx_w - w) / 2 + s_slide, sc = ks_ipos(&s_ks), top = view_top(), bot = top + view_h();
    gfx_clip_box(0, top, gfx_w, bot);
    int y = top + 8 - sc;
    for (int i = 0; i < s_ntl; i++, y += tl_h()) {
        if (y + tl_h() >= top && y <= bot) {
            line_of(it->title[0] ? it->title : "(NO TITLE)", s_ls, s_ntl, i, b, sizeof b);
            line_at(tl_font(), x, w, y + 24, b, C_TITLE);
        }
    }
    y += 8;
    if (it->media) {
        static const char *const MW[] = {"", "IMAGE", "VIDEO", "LINK", "GALLERY"};
        snprintf(b, sizeof b, "[ %s ]  %s", MW[it->media], it->domain);
        txt(&KF_NAME, x, y + 16, b, C_ACC);
        y += 22;
    }
    for (int i = 0; i < s_nl && y <= bot; i++, y += lh()) {
        if (y + lh() >= top) {
            line_of(it->text, s_ls + s_ntl, s_nl, i, b, sizeof b);
            line_at(tx_font(), x, w, y + 18, b, C_TEXT);
        }
    }
    gfx_clip_box_off();
    rl_caps(top, bot, C_BG, C_HEADB);
    int at, sz, al;
    if (ks_bar(&s_ks, view_h(), &at, &sz, &al) && al > 64) {
        rl_bar(at, sz, view_h(), C_HEADB, C_DIM);
    }
    // the top cap: r/sub (or u/author), then u/author and the age
    age(it->created, a, sizeof a);
    char f[200];
    const bool msg = it->kind == RK_MSG || !it->sub[0];
    snprintf(b, sizeof b, msg ? "u/%s" : "r/%s", msg ? it->author : it->sub);
    fit(&KF_TEXT, b, 2 * rl_half(gfx_w * 50 / 466, 20), f, sizeof f);
    ui_text_c(&KF_TEXT, gfx_w / 2, gfx_w * 58 / 466, f, C_ACC);
    if (msg) {
        snprintf(b, sizeof b, "%s", a);
    } else {
        snprintf(b, sizeof b, "u/%s    %s%s", it->author, a, it->kind == RK_COMMENT ? "    (A COMMENT)" : "");
    }
    fit(&KF_NAME, b, 2 * rl_half(gfx_w * 74 / 466, 20), f, sizeof f);
    ui_text_c(&KF_NAME, gfx_w / 2, gfx_w * 86 / 466, f, C_DIM);
    // the bottom cap: < the place >
    int kx, ky;
    for (int k = 0; k < 2; k++) {
        key_xy(k, &kx, &ky);
        rl_btn(kx, ky, key_r(), &KF_BIG, k ? ">" : "<", C_HEADB, C_DIM, C_TEXT);
    }
    snprintf(b, sizeof b, "%d / %d", s_cur + 1, s_n);
    ui_text_c(&KF_TEXT, gfx_w / 2, ky + 7, b, C_DIM);
    if (s_busy) {
        ui_text_c(&KF_LABEL, gfx_w / 2, ky + 32, "UPDATING", C_DIM);
    }
}
static void draw_read(void)
{
    if (gfx_round()) {
        rl_disc(C_BG, C_HEADB);
        if (s_n) {
            draw_post_round();
        } else {
            ui_text_c(&KF_BIG, gfx_w / 2, gfx_w * 90 / 466, "REDDIT", C_ACC);
            ui_text_c(&KF_TEXT, gfx_w / 2, gfx_h / 2 + 8,
                      s_busy || s_rq ? "LOADING..."
                      : s_msg[0]     ? s_msg
                                     : "NOTHING HERE",
                      C_DIM);
        }
        return;
    }
    gfx_fill(C_BG);
    char b[440], a[16];
    if (!s_n) {
        ui_text_c(&KF_NAME, gfx_w / 2, gfx_h / 2 + 10,
                  s_busy || s_rq ? "LOADING..."
                  : s_msg[0]     ? s_msg
                                 : "NOTHING HERE",
                  C_DIM);
    } else {
        const rd_item_t *it = &s_it[s_cur];
        const int x = read_x() + 18 + s_slide, w = text_w(), sc = ks_ipos(&s_ks);
        int y = HEAD_H + 8 - sc;
        for (int i = 0; i < s_ntl; i++, y += TL_H) {
            if (y + TL_H < HEAD_H || y > gfx_h) {
                continue;
            }
            line_of(it->title[0] ? it->title : "(NO TITLE)", s_ls, s_ntl, i, b, sizeof b);
            line_at(&KF_TEXT, x, w, y + 18, b, C_TITLE);
        }
        y += 8;
        if (it->media) {
            static const char *const MW[] = {"", "IMAGE", "VIDEO", "LINK", "GALLERY"};
            snprintf(b, sizeof b, "[ %s ]  %s", MW[it->media], it->domain);
            if (y + 22 > HEAD_H && y < gfx_h) {
                txt(&KF_LABEL, x, y + 15, b, C_ACC);
            }
            y += 22;
        }
        for (int i = 0; i < s_nl; i++, y += LH) {
            if (y + LH < HEAD_H) {
                continue;
            }
            if (y > gfx_h) {
                break;
            }
            line_of(it->text, s_ls + s_ntl, s_nl, i, b, sizeof b);
            line_at(&KF_NAME, x, w, y + 14, b, C_TEXT);
        }
        int at, sz, al;
        if (ks_bar(&s_ks, gfx_h - HEAD_H - 6, &at, &sz, &al) && al > 64) {
            gfx_fill_rect(gfx_w - 4, HEAD_H + 3 + at, 2, sz, C_DIM);
        }
    }
    // the head: r/sub  u/author  age  points, the place in the list
    const int hx = read_x();
#if BOARD_UI_TABLET
    if (two_pane()) {
        draw_list();
    }
#endif
    gfx_fill_rect(hx, 0, gfx_w - hx, HEAD_H, C_HEADB);
    if (s_n) {
        const rd_item_t *it = &s_it[s_cur];
        age(it->created, a, sizeof a);
        if (it->kind == RK_MSG || !it->sub[0]) {
            snprintf(b, sizeof b, "u/%s    %s", it->author, a);
        } else {
            snprintf(b, sizeof b, "r/%s    u/%s    %s%s", it->sub, it->author, a,
                     it->kind == RK_COMMENT ? "    (A COMMENT)" : "");
        }
        char r[32];
        snprintf(r, sizeof r, "%s%d / %d", s_busy ? "UPDATING  " : "", s_cur + 1, s_n);
        const int rw = ui_text_w(&KF_LABEL, r);
        char f[200];
        fit(&KF_LABEL, b, gfx_w - hx - rw - 36, f, sizeof f);
        txt(&KF_LABEL, hx + 12, 16, f, C_DIM);
        txt(&KF_LABEL, gfx_w - rw - 10, 16, r, C_DIM);
    } else {
        txt(&KF_LABEL, hx + 12, 16, s_list_kind ? "REDDIT  INBOX" : "REDDIT  SAVED", C_ACC);
    }
}

static void render(int64_t now)
{
    (void)now;
    if (s_state == ST_SETUP) {
        draw_setup();
    } else {
        draw_read();
    }
}

#include "tficon/tficon.h"
// the menu icon: an up vote: the arrow jumps up and turns bright, little sparks fly; a talk bubble behind it
static void icon(int x, int y, int s)
{
    tfi_begin(x, y, s);
    tfi_store();
    tfi_tile(x, y, s, tfi_hex(0xff7a45), tfi_hex(0xd02c00));
    float u = s / 100.0f, ph = tfi_ph(2);
    float jump = ph < 0.35f ? fsin(ph / 0.35f * 3.14159f) : 0;
    float lit = 1 - tfi_step(0.3f, 0.9f, ph);
    float cx = x + 50 * u, ay = y + 20 * u - jump * 8 * u;
    // the sparks
    if (ph > 0.12f && ph < 0.6f) {
        float q = (ph - 0.12f) / 0.48f;
        for (int k = 0; k < 6; k++) {
            float a = -1.5708f + (k - 2.5f) * 0.55f, r = (14 + q * 22) * u;
            tfi_disc(cx + fcos(a) * r, ay + 18 * u + fsin(a) * r, 2.4f * u * (1 - q), rgb(255, 255, 255),
                     rgb(255, 255, 255), (int)(256 * (1 - q)));
        }
    }
    // the arrow: a head and a stem, with a shadow
    float hd[6] = {cx, ay, cx + 25 * u, ay + 26 * u, cx - 25 * u, ay + 26 * u};
    float sh[6] = {cx, ay + 4 * u, cx + 25 * u, ay + 30 * u, cx - 25 * u, ay + 30 * u};
    tfi_convex(sh, 3, 0, 70);
    tfi_drop((int)(cx - 11 * u), (int)(ay + 24 * u), (int)(22 * u), (int)(30 * u), (int)(5 * u), (int)(4 * u), 70);
    uint16_t c0 = tfi_lerp(tfi_hex(0xffe0d0), rgb(255, 255, 255), (int)(256 * lit)),
             c1 = tfi_lerp(tfi_hex(0xffc0a8), tfi_hex(0xfff0e8), (int)(256 * lit));
    tfi_rbox((int)(cx - 11 * u), (int)(ay + 24 * u), (int)(22 * u), (int)(30 * u), (int)(5 * u), c1, tfi_hex(0xffb090),
             256);
    tfi_convex(hd, 3, c0, 256);
    tfi_end();
}

const app_t app_reddit = {
        .name = "REDDIT",
        .landscape = true,
        .round = APP_ROUND_HI,  // (the round boards: the native round frame and the round layout of draw_post_round)
        .init = init,
        .enter = enter,
        .leave = leave,
        .update = update,
        .input = input,
        .render = render,
        .draw_icon = icon,
};
