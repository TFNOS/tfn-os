// GMAIL (a store app): the Primary inbox of Gmail on the board, READ ONLY. The 3.49 in landscape: the list
// of the newest mails at the left, the open mail at the right (both scroll with libs/kscroll). A swipe to the side on
// the mail = the next or the last mail; a pull down on the list = an update. The account (the Gmail address and an app
// password) comes from the board page /app/gmail (the account form, main/tfn_web.c; the secret store). The watcher
// (gm_watch.c) sends a notice for each new unread mail; a tap on it opens this app at the mail ("uid=<n>").
// The network: gm_imap.c in a task of the app (a PSRAM stack); the app task draws.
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
#include "gm_imap.h"
#include "kscroll/kscroll.h"
#include "rndlay/rndlay.h"

#define LIST_MAX  30
#define TEXT_MAX  16384
#define LINES_MAX 900
#ifdef ESP_PLATFORM
#define CACHE "/data/gmail_list.bin"
#else
#define CACHE "sandbox/gmail_list.bin"  // (the PC test)
#endif
#define REFRESH_MS (2 * 60 * 1000)

#define C_BG   rgb(16, 20, 26)
#define C_LIST rgb(20, 25, 33)
#define C_SEL  rgb(36, 52, 80)
#define C_LINE rgb(40, 48, 60)
#define C_TEXT rgb(226, 232, 242)
#define C_DIM  rgb(140, 152, 170)
#define C_HEAD rgb(240, 120, 110)
#define C_DOT  rgb(110, 160, 255)

// ---------------------------------------------------------------- the state (the app task)
enum {
    ST_NOACCT,
    ST_LOADING,
    ST_READY,
    ST_ERROR
};
static int s_state;
static gm_head_t *s_list;  // PSRAM, LIST_MAX
static int s_n, s_sel = -1;
static char *s_text;  // the open mail (PSRAM, TEXT_MAX)
static uint32_t s_text_uid;
static int *s_ls;  // the line starts of the text
static int s_nl, s_sub_n, s_sub_ls[4];
static char s_msg[96];
static uint32_t s_want;  // a notice opened the app at this mail
static int64_t s_now, s_listed_at;
static kscroll_t s_kl, s_kr;
static bool s_kld, s_krd;  // the touch goes to the list / the reader scroll
static int s_x0, s_y0, s_tx0, s_ty0;
static bool s_side;      // a swipe to the side in the reader
static int s_pull;       // the pull down of the list (px past the top)
static int s_show = -1;  // SHOW: 0 INBOX, 1 PRIMARY (-1: not read yet)
#define READ_MAX 64
static uint32_t s_rd[READ_MAX];  // the mails that the user opened on the board (Gmail keeps them unread)
static int s_rdn;

static bool was_read(uint32_t uid)
{
    for (int i = 0; i < s_rdn; i++) {
        if (s_rd[i] == uid) {
            return true;
        }
    }
    return false;
}
static void mark_read(uint32_t uid)
{
    if (was_read(uid)) {
        return;
    }
    if (s_rdn == READ_MAX) {
        memmove(s_rd, s_rd + 1, sizeof s_rd[0] * (READ_MAX - 1));
        s_rdn--;
    }
    s_rd[s_rdn++] = uid;
}

// ---------------------------------------------------------------- the network task
enum {
    RQ_NONE,
    RQ_LIST,
    RQ_BODY
};
static volatile int s_rq;
static volatile uint32_t s_rq_uid;
static volatile bool s_quit, s_alive, s_busy;
static gm_head_t *s_nlist;  // the result of RQ_LIST (PSRAM): s_nlist_n >= 0 = new
static volatile int s_nlist_n = -1;
static volatile uint32_t s_gen, s_nlist_gen;  // SHOW changes s_gen: a list of an older SHOW is dropped
static bool s_relist;                         // a new list when the network task is free
static char *s_ntext;                         // the result of RQ_BODY: s_ntext_uid != 0 = new
static volatile uint32_t s_ntext_uid;
static char s_nerr[96];
static volatile bool s_nerr_new;
// the account, read by the app task at the enter: the network task has its stack in PSRAM, and a task with such a
// stack must not read the flash (the NVS of the secret store): the board stops (cache_utils.c, the stack check)
static gm_acct_t s_acct;
static volatile bool s_acct_ok, s_reopen;
#ifdef ESP_PLATFORM
static TaskHandle_t s_task;
static TaskHandle_t volatile s_orphan;  // the task of a left app that is still in a link (it deletes itself)
#endif

static void net_err(const char *e)
{
    snprintf(s_nerr, sizeof s_nerr, "%s", e);
    s_nerr_new = true;
}

#ifdef ESP_PLATFORM
static void net_task(void *arg)
{
    (void)arg;
    gm_t *g = NULL;
    int64_t used = 0;
    char err[96];
    while (!s_quit) {
        int rq = s_rq;
        if (rq == RQ_NONE) {
            if (g && (s_reopen || esp_timer_get_time() / 1000 - used > 60000)) {
                gm_close(g);
                g = NULL;
            }  // (an idle session goes)
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        uint32_t uid = s_rq_uid;
        const uint32_t gen = s_gen;
        s_busy = true;
        s_rq = RQ_NONE;
        if (s_reopen) {  // (the board page changed the account)
            s_reopen = false;
            gm_close(g);
            g = NULL;
        }
        if (!g) {
            if (!s_acct_ok) {
                net_err("NO ACCOUNT");
                s_busy = false;
                continue;
            }
            g = gm_open(&s_acct, &s_quit, err, sizeof err);
            if (!g) {
                net_err(err);
                s_busy = false;
                continue;
            }
        }
        used = esp_timer_get_time() / 1000;
        if (rq == RQ_LIST) {
            int n = gm_list(g, 0, false, s_nlist, LIST_MAX, err, sizeof err);
            if (n < 0) {
                net_err(err);
                gm_close(g);
                g = NULL;
            } else {
                s_nlist_gen = gen;
                s_nlist_n = n;
            }
        } else if (rq == RQ_BODY) {
            if (gm_body(g, uid, s_ntext, TEXT_MAX, err, sizeof err)) {
                s_ntext_uid = uid;
            } else {
                net_err(err);
                gm_close(g);
                g = NULL;
            }
        }
        s_busy = false;
    }
    gm_close(g);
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

static void ask(int rq, uint32_t uid)
{
    s_rq_uid = uid;
    s_rq = rq;
}

// ---------------------------------------------------------------- the layout
// The narrow frames (320 x 240) show one pane: the list over the width, or the open mail over the width (s_read1);
// with no list yet the reader pane (its messages) takes the width.
#define ONE_PANE (gfx_w < 400 || gfx_round())
static bool s_read1;
static int LW(void)  // the width of the list
{
    if (ONE_PANE) {
        return s_read1 || s_n == 0 ? 0 : gfx_w;
    }
    return gfx_w >= 480 ? 240 : gfx_w * 3 / 8;
}
#define HEAD_H 24  // the head of the list
#define ROW_H  (gfx_round() ? 60 : 46)
#if BOARD_UI_TABLET
// THE TAB5: the open mail in bigger text (the body 3.4 mm a line; the column of about 380 px keeps about
// 45 letters a line): the subject KF_BIG, the sender KF_NAME, the body KF_TEXT
#define SUB_LH  30
#define META_LH 28
#define BODY_LH 25
#define SUB_B   23  // (the baselines in their lines)
#define META_B  19
#define BODY_B  18
#define F_SUB   (&KF_BIG)
#define F_META  (&KF_NAME)
#define F_BODY  (&KF_TEXT)
#else
// (the round frame: the sizes of the Tab5)
#define SUB_LH  (gfx_round() ? 30 : 21)
#define META_LH (gfx_round() ? 28 : 20)
#define BODY_LH (gfx_round() ? 25 : 19)
#define SUB_B   (gfx_round() ? 23 : 17)
#define META_B  (gfx_round() ? 19 : 15)
#define BODY_B  (gfx_round() ? 18 : 15)
#define F_SUB   (gfx_round() ? &KF_BIG : &KF_TEXT)
#define F_META  (gfx_round() ? &KF_NAME : &KF_LABEL)
#define F_BODY  (gfx_round() ? &KF_TEXT : &KF_NAME)
#endif
// THE ROUND FRAME (APP_ROUND_HI): one pane. The list: the scope in the top cap, rows that follow the circle. The open
// mail: the way back in the top cap, the mail in a middle column of 0.76 x gfx_w, the keys < and > (the mail before,
// the next mail) in the bottom cap, the scroll bar on the arc.
static int ltop(void)  // the top of the rows of the list
{
    return gfx_round() ? gfx_w * 19 / 100 : HEAD_H;
}
static int lview(void)  // the height of the view of the list
{
    return gfx_round() ? gfx_w * 88 / 100 - ltop() : gfx_h - HEAD_H;
}
static int rtop(void)  // the top of the view of the open mail (the round frame)
{
    return gfx_w * 2 / 10;
}
static int rview(void)  // the height of the view of the open mail
{
    return gfx_round() ? gfx_w * 79 / 100 - rtop() : gfx_h;
}
static int key_r(void)
{
    return gfx_w * 27 / 466;
}
static void key_xy(int k, int *x, int *y)  // the keys of the bottom cap: 0 = the mail before, 1 = the next mail
{
    *x = gfx_w / 2 + (k ? 1 : -1) * gfx_w * 80 / 466;
    *y = gfx_w * 405 / 466;
}
static int RX(void)
{
    return LW() + 1;
}  // the reader
static int RW(void)
{
    return gfx_w - LW() - 1;
}
static int text_w(void)
{
    return gfx_round() ? gfx_w * 76 / 100 : RW() - 26;
}

// one line from its left end x (the app files have ui_text_c and ui_text_w, not ui_text)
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

// one line of a text in [x, x + w] (a Hebrew line from the right)
static void line_at(const kfont_t *f, int x, int w, int base, const char *s, uint16_t c)
{
    if (hebrew(s)) {
        txt(f, x + w - ui_text_w(f, s), base, s, c);
    } else {
        txt(f, x, base, s, c);
    }
}

// a text cut to w px, with "..." (UTF-8 safe)
static void fit(const kfont_t *f, const char *s, int w, char *out, int n)
{
    snprintf(out, n, "%s", s);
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
    snprintf(out, n, "%s", len > 0 ? t : "...");
}

// the line starts of a text that fit w px (the words wrap; a word wider than the line is cut)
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
                // one long word: cut it where it fits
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

// the text of the line i of the text t with the starts ls (n lines)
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

static int reader_h(void)
{
    return 8 + s_sub_n * SUB_LH + META_LH + 10 + s_nl * BODY_LH + 12;
}

// the age of a mail: "NOW", "12 MIN", "3 H", "2 D", or its date (dd/mm)
static void age(uint32_t t, char *o, int n)
{
    time_t now = time(NULL);
    long s = t && now > (time_t)t ? (long)(now - (time_t)t) : -1;
    if (s < 0) {
        snprintf(o, n, " ");
    } else if (s < 60) {
        snprintf(o, n, "NOW");
    } else if (s < 3600) {
        snprintf(o, n, "%ld MIN", s / 60);
    } else if (s < 86400) {
        snprintf(o, n, "%ld H", s / 3600);
    } else if (s < 7 * 86400) {
        snprintf(o, n, "%ld D", s / 86400);
    } else {
        long d = (long)(t / 86400) + 719468, era = d / 146097, doe = d - era * 146097;
        long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        long mp = (5 * doy + 2) / 153, day = doy - (153 * mp + 2) / 5 + 1, mon = mp < 10 ? mp + 3 : mp - 9;
        snprintf(o, n, "%02ld/%02ld", day, mon);
    }
}

// ---------------------------------------------------------------- the list and the open mail
static void cache_save(void)
{
    FILE *f = fopen(CACHE, "wb");
    if (!f) {
        return;
    }
    uint32_t n = (uint32_t)s_n, v = 0x474D0000u | sizeof(gm_head_t), r = (uint32_t)s_rdn;
    fwrite(&v, 4, 1, f);
    fwrite(&n, 4, 1, f);
    fwrite(s_list, sizeof(gm_head_t), (size_t)s_n, f);
    fwrite(&r, 4, 1, f);
    fwrite(s_rd, 4, (size_t)s_rdn, f);
    fclose(f);
}
static void cache_load(void)
{
    FILE *f = fopen(CACHE, "rb");
    if (!f) {
        return;
    }
    uint32_t n = 0, v = 0, r = 0;
    if (fread(&v, 4, 1, f) == 1 && v == (0x474D0000u | sizeof(gm_head_t)) && fread(&n, 4, 1, f) == 1 && n <= LIST_MAX) {
        s_n = (int)fread(s_list, sizeof(gm_head_t), n, f);
        if (s_n == (int)n && fread(&r, 4, 1, f) == 1 && r <= READ_MAX) {
            s_rdn = (int)fread(s_rd, 4, r, f);
        }
    }
    fclose(f);
}

static void open_mail(int i)
{
    if (i < 0 || i >= s_n) {
        return;
    }
    s_sel = i;
    s_text_uid = 0;
    s_nl = 0;
    char subj[GM_SUBJ];
    snprintf(subj, sizeof subj, "%s", s_list[i].subj);
    s_sub_n = wrap(F_SUB, subj, text_w(), s_sub_ls, 3);
    ks_jump(&s_kr, 0);
    // the list shows the row
    float top = (float)(i * ROW_H), view = (float)lview();
    if (top < ks_goal(&s_kl)) {
        ks_to(&s_kl, top);
    } else if (top + ROW_H > ks_goal(&s_kl) + view) {
        ks_to(&s_kl, top + ROW_H - view);
    }
    ask(RQ_BODY, s_list[i].uid);
    if (s_list[i].unread) {  // (on the board only: Gmail keeps it unread, read only)
        s_list[i].unread = false;
        mark_read(s_list[i].uid);
    }
}

static void status(void)
{
    char st[220];
    if (s_acct_ok) {
        static const char *const SC[3] = {"PRIMARY", "PRIMARY (THE INBOX WITH NO OTHER TAB)", "THE INBOX"};
        int c[3];
        gm_counts(c);
        const int sc = gm_scope() >= 0 && gm_scope() < 3 ? gm_scope() : 2;
        if (s_show > 0 && sc) {
            snprintf(st, sizeof st,
                     "LOGGED IN AS %s: %d MAILS OF THE LAST 30 DAYS IN %s (THE SEARCHES GAVE %d, %d, %d)", s_acct.user,
                     s_n, SC[sc], c[0], c[1], c[2]);
        } else {
            snprintf(st, sizeof st, "LOGGED IN AS %s: %d MAILS OF THE LAST 30 DAYS IN %s", s_acct.user, s_n, SC[sc]);
        }
        tfn_secret_set("status", st);
    }
}

static void take(void)
{
    if (s_nlist_n >= 0 && s_nlist_gen != s_gen) {  // (a list of the SHOW before a change)
        s_nlist_n = -1;
        s_relist = true;
    }
    if (s_nlist_n >= 0) {  // a new list
        uint32_t keep = s_sel >= 0 && s_sel < s_n ? s_list[s_sel].uid : 0;
        memcpy(s_list, s_nlist, sizeof(gm_head_t) * (size_t)s_nlist_n);
        s_n = s_nlist_n;
        s_nlist_n = -1;
        for (int i = 0; i < s_n; i++) {
            if (s_list[i].unread && was_read(s_list[i].uid)) {
                s_list[i].unread = false;
            }
        }
        s_state = ST_READY;
        s_listed_at = s_now;
        s_sel = -1;
        uint32_t want = s_want ? s_want : keep;
        for (int i = 0; i < s_n; i++) {
            if (s_list[i].uid == want) {
                s_sel = i;
            }
        }
        if (s_want && s_sel >= 0) {
            open_mail(s_sel);
        }
        s_want = 0;
        uint32_t top = s_n ? s_list[0].uid : 0;
        if (top > store_get("gmail_seen", 0)) {
            store_set("gmail_seen", top);  // (the watcher: no notice of these)
        }
        int un = 0;
        for (int i = 0; i < s_n; i++) {
            un += s_list[i].unread;
        }
        if (un) {
            snprintf(s_msg, sizeof s_msg, "%d UNREAD", un);
        } else {
            snprintf(s_msg, sizeof s_msg, "%d MAILS", s_n);
        }
        cache_save();
        status();
    }
    if (s_ntext_uid) {  // the text of a mail
        uint32_t u = s_ntext_uid;
        s_ntext_uid = 0;
        if (s_sel >= 0 && s_list[s_sel].uid == u) {
            memcpy(s_text, s_ntext, TEXT_MAX);
            s_text[TEXT_MAX - 1] = 0;
            s_text_uid = u;
            s_nl = wrap(F_BODY, s_text, text_w(), s_ls, LINES_MAX);
            ks_jump(&s_kr, 0);
        }
    }
    if (s_nerr_new) {
        s_nerr_new = false;
        s_listed_at = s_now;  // (the next try: a minute later)
        snprintf(s_msg, sizeof s_msg, "%s", s_nerr);
        if (!strcmp(s_nerr, "NO ACCOUNT")) {
            s_state = ST_NOACCT;
        } else if (s_state != ST_READY) {
            s_state = ST_ERROR;
        }
        char st[140];
        snprintf(st, sizeof st, "THE BOARD SAYS: %s", s_nerr);
        tfn_secret_set("status", st);
    }
}

// ---------------------------------------------------------------- the panel: UPDATE NOW
// SHOW: INBOX (the whole inbox, as Gmail shows it with no tabs) or PRIMARY (with no Updates, Promotions, Social, Forums).
// One value: the secret "show" ("INBOX" / "PRIMARY"): the choice of the board page /app/gmail and of the settings panel.
static const char *const SHOWS[] = {"INBOX", "דואר נכנס", "PRIMARY", "ראשי"};
static const pitem_t ITEMS[] = {
        {PI_ACT, 0, 0, 0, {"UPDATE NOW", "רענון"}, NULL, NULL},
        {PI_PICK, 1, 2, 0, {"SHOW", "הצג"}, SHOWS, NULL},
};
static int show_read(void)
{
    char v[16];
    return tfn_secret_get("show", v, sizeof v) > 0 && !strcmp(v, "PRIMARY");
}
static void show_apply(int v)
{
    if (v == s_show) {
        return;
    }
    const bool first = s_show < 0;
    s_show = v;
    gm_set_mode(v);
    if (first) {
        return;
    }
    s_n = 0;  // (the list of the other choice goes)
    s_sel = -1;
    s_listed_at = s_now;
    s_gen++;
    if (s_rq != RQ_LIST || s_busy) {
        s_relist = true;  // (a list in the queue that did not start gets the new SHOW)
    }
}
static int item_get(int id)
{
    (void)id;
    return s_show > 0;
}
static void item_set(int id, int v)
{
    if (id == 1) {
        tfn_secret_set("show", v ? "PRIMARY" : "INBOX");
        show_apply(v);
        return;
    }
    if (s_state != ST_NOACCT && s_rq == RQ_NONE && !s_busy) {
        ask(RQ_LIST, 0);
    }
}
static const pitems_t PANEL = {ITEMS, 2, NULL, item_get, item_set, NULL, NULL};

// ---------------------------------------------------------------- the app
static void init(void)
{
}

static int64_t s_acct_t;  // the last check of the account (the board page changes it at any time)

// (the host: a demo inbox for the pictures and the fuzz)
#ifndef ESP_PLATFORM
static void host_demo(void)
{
    static const char *const F[] = {"Dana Levi", "Bank statement", "Yossi", "דנה כהן", "GitHub", "Airline"};
    static const char *const S[] = {
            "Dinner on Friday? I can bring the dessert", "Your October statement is ready",
            "The photos from the trip, all of them",     "מה שלומך? נתראה מחר בערב",
            "A new pull request in esp32-s3-arcade",     "Your flight on Sunday: the check-in is open"};
    s_n = 6;
    for (int i = 0; i < 6; i++) {
        s_list[i].uid = 100 - (uint32_t)i;
        s_list[i].t = (uint32_t)time(NULL) - (uint32_t)(i * 5000 + 300);
        s_list[i].unread = i < 2 && !was_read(s_list[i].uid);
        snprintf(s_list[i].from, GM_FROM, "%s", F[i]);
        snprintf(s_list[i].subj, GM_SUBJ, "%s", S[i]);
    }
    s_state = ST_READY;
    s_rq = RQ_NONE;
    snprintf(s_msg, sizeof s_msg, "2 UNREAD");
}
#endif

// the inbox with the account of s_acct: the cache, a new list, the network task
static void begin(void)
{
    cache_load();
    s_state = s_n ? ST_READY : ST_LOADING;
    for (int i = 0; s_want && i < s_n; i++) {
        if (s_list[i].uid == s_want) {  // (in the cache: it opens now; else when the new list comes)
            open_mail(i);
            s_want = 0;
        }
    }
    ask(RQ_LIST, 0);
    snprintf(s_msg, sizeof s_msg, "UPDATING");
#ifdef ESP_PLATFORM
    if (!s_task) {
        s_quit = false;
        s_alive = true;
        if (xTaskCreatePinnedToCoreWithCaps(net_task, "gmail", 12288, NULL, 3, &s_task, 0,
                                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
            s_task = NULL;
            s_alive = false;
            s_state = ST_ERROR;
            snprintf(s_msg, sizeof s_msg, "NO MEMORY FOR THE NETWORK");
        }
    }
#else
    host_demo();
    for (int i = 0; s_want && i < s_n; i++) {
        if (s_list[i].uid == s_want) {
            open_mail(i);
            s_want = 0;
        }
    }
#endif
}

// LOG OUT on the board page: the data of the account go
static void drop_all(void)
{
    tfn_secret_set("logout", NULL);
    remove(CACHE);
    store_set("gmail_seen", 0);
    s_n = 0;
    s_sel = -1;
    s_rdn = 0;
    s_text_uid = 0;
}

// each 3 s (and at the enter): the account of the board page against the account in use
static void acct_check(int64_t now)
{
    s_acct_t = now;
    if (s_show >= 0) {
        show_apply(show_read());  // (SHOW on the board page)
    }
    if (s_busy || s_rq != RQ_NONE) {
        return;  // (the network task reads s_acct only for a request)
    }
    char lo[4];
    const bool out = tfn_secret_get("logout", lo, sizeof lo) > 0;
    if (out) {
        drop_all();
    }
    gm_acct_t a;
    const bool ok = gm_acct_load(&a);
    if (!ok) {
        if (s_acct_ok || s_state != ST_NOACCT) {
            memset(&s_acct, 0, sizeof s_acct);
            s_acct_ok = false;
            s_reopen = true;
            s_state = ST_NOACCT;
            s_n = 0;
            s_sel = -1;
        }
    } else if (!s_acct_ok || out || strcmp(a.user, s_acct.user) || strcmp(a.pass, s_acct.pass)) {
        if (s_acct_ok && strcmp(a.user, s_acct.user)) {  // (another address: the old list goes)
            remove(CACHE);
            store_set("gmail_seen", 0);
            s_n = 0;
            s_sel = -1;
            s_rdn = 0;
        }
        s_acct = a;
        s_acct_ok = true;
        s_reopen = true;
        if (s_list && s_text && s_ls && s_nlist && s_ntext) {
            begin();
        }
    }
    memset(&a, 0, sizeof a);
}

static void enter(int64_t now)
{
    s_now = now;
    if (!s_list) {
        s_list = heap_caps_calloc(LIST_MAX, sizeof(gm_head_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_nlist) {
        s_nlist = heap_caps_calloc(LIST_MAX, sizeof(gm_head_t), MALLOC_CAP_SPIRAM);
    }
    if (!s_text) {
        s_text = heap_caps_calloc(1, TEXT_MAX, MALLOC_CAP_SPIRAM);
    }
    if (!s_ntext) {
        s_ntext = heap_caps_calloc(1, TEXT_MAX, MALLOC_CAP_SPIRAM);
    }
    if (!s_ls) {
        s_ls = heap_caps_calloc(LINES_MAX, sizeof(int), MALLOC_CAP_SPIRAM);
    }
    s_n = 0;
    s_sel = -1;
    s_nl = s_sub_n = 0;
    s_text_uid = 0;
    s_msg[0] = 0;
    s_pull = 0;
    s_nlist_n = -1;
    s_ntext_uid = 0;
    s_nerr_new = false;
    s_rq = RQ_NONE;
    s_state = ST_NOACCT;
    ks_init(&s_kl, (float)lview(), 0);
    ks_init(&s_kr, (float)rview(), 0);
    sysui_panel_items(&PANEL);
    s_show = -1;
    show_apply(show_read());
    const char *arg = app_launch_arg();
    s_want = !strncmp(arg, "uid=", 4) ? (uint32_t)strtol(arg + 4, NULL, 10) : 0;
    if (!s_list || !s_text || !s_ls || !s_nlist || !s_ntext) {
        s_state = ST_ERROR;
        snprintf(s_msg, sizeof s_msg, "NO MEMORY");
        return;
    }
#ifdef ESP_PLATFORM
    for (int i = 0; i < 150 && s_orphan; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));  // (the task of the last open)
    }
    if (s_task && !s_alive) {
        vTaskDeleteWithCaps(s_task);
        s_task = NULL;
    }
    if (s_task || s_orphan) {  // (a task that did not stop yet still uses the account)
        s_state = ST_ERROR;
        snprintf(s_msg, sizeof s_msg, "THE LAST LINK DID NOT STOP. OPEN THE APP AGAIN.");
        return;
    }
#endif
    s_acct_ok = false;
    acct_check(now);
}

static void leave(void)
{
    s_quit = true;
#ifdef ESP_PLATFORM
    for (int i = 0; i < 100 && s_alive; i++) {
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
    memset(&s_acct, 0, sizeof s_acct);
    s_acct_ok = false;
    heap_caps_free(s_list);
    heap_caps_free(s_nlist);
    heap_caps_free(s_text);
    heap_caps_free(s_ntext);
    heap_caps_free(s_ls);
    s_list = s_nlist = NULL;
    s_text = s_ntext = NULL;
    s_ls = NULL;
}

static void update(int64_t now)
{
    s_now = now;
#ifndef ESP_PLATFORM
    if (s_rq == RQ_BODY && s_ntext) {  // (the host: the text of the demo mail)
        snprintf(s_ntext, TEXT_MAX,
                 "Hi!\n\nThis is the text of the mail %lu. We want to come on Friday at eight. "
                 "I can bring the dessert, so tell me what the kids like.\n\nשורה בעברית בתוך המכתב.\n\nDana",
                 (unsigned long)s_rq_uid);
        s_ntext_uid = s_rq_uid;
        s_rq = RQ_NONE;
    }
    if (s_rq == RQ_LIST) {
        s_rq = RQ_NONE;  // (the host: the demo list stays)
    }
#endif
    if (s_list && now - s_acct_t > 3000) {
        acct_check(now);
    }
    if (s_state == ST_NOACCT) {
        return;
    }
    take();
    if (s_relist && !s_busy && s_rq == RQ_NONE) {  // (SHOW changed: the list of the new choice)
        s_relist = false;
        s_listed_at = now;
        ask(RQ_LIST, 0);
    }
    if (s_state == ST_READY && !s_busy && s_rq == RQ_NONE && now - s_listed_at > REFRESH_MS) {
        s_listed_at = now;
        ask(RQ_LIST, 0);
    }
    // a fault of the network: a new try each minute (a fault of the login waits for a new account on the board page:
    // many failed logins can make Google block the account)
    if (s_state == ST_ERROR && s_acct_ok && !s_busy && s_rq == RQ_NONE && now - s_listed_at > 60000 &&
        !strstr(s_msg, "LOGIN") && !strstr(s_msg, "PASSWORD") && !strstr(s_msg, "GOOGLE") && !strstr(s_msg, "MEMORY")) {
        s_listed_at = now;
        ask(RQ_LIST, 0);
    }
    ks_set_max(&s_kl, (float)(s_n * ROW_H - lview()));
    ks_set_max(&s_kr, (float)(reader_h() - rview()));
    ks_update(&s_kl, now);
    ks_update(&s_kr, now);
}

static int list_row(int x, int y)
{
    if (x >= LW() || y < ltop() || (gfx_round() && y >= ltop() + lview())) {
        return -1;
    }
    int i = (y - ltop() + ks_ipos(&s_kl)) / ROW_H;
    return i >= 0 && i < s_n ? i : -1;
}

static void input(const input_event_t *ev)
{
    if (s_state == ST_NOACCT) {
        return;
    }
    switch (ev->kind) {
    case IN_DOWN:
        s_x0 = s_tx0 = ev->x;
        s_y0 = s_ty0 = ev->y;
        s_side = false;
        s_kld = ev->x < LW() && ev->y >= ltop();
        s_krd = ev->x > LW();
        if (s_kld) {
            ks_down(&s_kl, (float)ev->y, ev->t_ms);
        }
        if (s_krd) {
            ks_down(&s_kr, (float)ev->y, ev->t_ms);
        }
        break;
    case IN_MOVE: {
        int dx = ev->x - s_x0, dy = ev->y - s_y0;
        if (s_krd && !s_side && !ks_dragging(&s_kr) && abs(dx) > 18 && abs(dx) > abs(dy) * 3 / 2) {
            s_side = true;  // a swipe to the side: the next or the last mail
            input_tap_cancel();
        }
        if (s_kld && ks_move(&s_kl, (float)ev->y, ev->t_ms)) {
            input_tap_cancel();
        }
        if (s_krd && !s_side && ks_move(&s_kr, (float)ev->y, ev->t_ms)) {
            input_tap_cancel();
        }
        s_pull = s_kld && ks_dragging(&s_kl) && ks_pos(&s_kl) < 0 ? (int)-ks_pos(&s_kl) : 0;
        break;
    }
    case IN_UP:
        if (s_kld) {
            if (s_pull > 40 && !s_busy) {  // the pull down: an update
                ask(RQ_LIST, 0);
                snprintf(s_msg, sizeof s_msg, "UPDATING");
                sfx_play(SFX_TICK);
            }
            ks_up(&s_kl, ev->t_ms);
        }
        if (s_krd) {
            ks_up(&s_kr, ev->t_ms);
        }
        if (s_side && s_sel >= 0) {
            int dx = ev->x - s_tx0;
            int to = dx < 0 ? s_sel + 1 : s_sel - 1;  // (to the left: the next, older mail)
            if (abs(dx) > 50 && to >= 0 && to < s_n) {
                open_mail(to);
                sfx_play(SFX_TICK);
            }
        }
        s_pull = 0;
        break;
    case IN_TAP: {
        if (ONE_PANE && s_read1 && ev->y < (gfx_round() ? rtop() : HEAD_H)) {  // (one pane: the head goes back)
            s_read1 = false;
            sfx_play(SFX_BACK);
            break;
        }
        if (gfx_round() && s_read1 && s_sel >= 0) {  // (the keys < and > of the bottom cap)
            int kx, ky, hit = -1;
            for (int k = 0; k < 2; k++) {
                key_xy(k, &kx, &ky);
                hit = rl_hit(ev->x, ev->y, kx, ky, key_r()) ? k : hit;
            }
            const int to = hit == 1 ? s_sel + 1 : s_sel - 1;
            if (hit >= 0 && to >= 0 && to < s_n) {
                open_mail(to);
                sfx_play(SFX_TICK);
            }
            if (hit >= 0) {
                break;
            }
        }
        if (s_kld && !ks_tap_ok(&s_kl)) {
            break;
        }
        int i = list_row(ev->x, ev->y);
        if (i >= 0) {
            if (i != s_sel) {
                sfx_play(SFX_CLICK);
            }
            if (ONE_PANE) {
                s_read1 = true;  // (before open_mail: its subject wraps at the new width)
            }
            open_mail(i);
        }
        break;
    }
    default:
        break;
    }
}

// ---------------------------------------------------------------- drawing
// the round frame: GMAIL in the top cap, the steps in lines that follow the circle
static void draw_setup_round(void)
{
    rl_disc(C_BG, C_LINE);
    ui_text_c(&KF_BIG, gfx_w / 2, gfx_w * 78 / 466, "GMAIL", C_HEAD);
    ui_text_c(&KF_NAME, gfx_w / 2, gfx_w * 104 / 466, "PRIMARY INBOX, READ ONLY", C_DIM);
    const char *ip = wifi_ip();
    char s3[160];
    if (ip && *ip) {
        snprintf(s3, sizeof s3, "3. OPEN http://%s/app/gmail, TYPE YOUR ADDRESS AND THE APP PASSWORD, THEN SAVE.", ip);
    } else {
        snprintf(s3, sizeof s3,
                 "3. CONNECT THE BOARD TO THE WIFI, OPEN ITS PAGE /app/gmail, TYPE YOUR ADDRESS AND "
                 "THE APP PASSWORD, THEN SAVE.");
    }
    const char *st[4] = {"1. TURN ON 2-STEP VERIFICATION IN YOUR GOOGLE ACCOUNT.",
                         "2. MAKE AN APP PASSWORD: myaccount.google.com/apppasswords", s3,
                         "THE APP OPENS YOUR INBOX BY ITSELF."};
    int y = gfx_w * 140 / 466;
    for (int k = 0; k < 4; k++) {
        y = rl_para(&KF_TEXT, st[k], y, 23, 20, gfx_h - 30, k == 3 ? C_DIM : C_TEXT) + 6;
    }
}
// the list in the round frame: the scope and the state in the top cap, the rows follow the circle
static void draw_list_round(void)
{
    const int sc = ks_ipos(&s_kl), top = ltop(), bot = top + lview();
    char b[GM_SUBJ + 8], a[16];
    for (int i = 0; i < s_n; i++) {
        const int y = top + i * ROW_H - sc;
        int x, w;
        if (y + ROW_H < top || y > bot || !rl_row(y, ROW_H, 12, &x, &w)) {
            continue;
        }
        const gm_head_t *h = &s_list[i];
        if (i == s_sel) {
            ui_rrect(x, y + 2, w, ROW_H - 4, 12, C_SEL);
        }
        gfx_fill_rect(x + 14, y + ROW_H - 1, w - 28, 1, C_LINE);
        if (h->unread) {
            ui_circle(x + 12, y + 19, 5, C_DOT, 255);
        }
        age(h->t, a, sizeof a);
        const int aw = ui_text_w(&KF_NAME, a);
        txt(&KF_NAME, x + w - 12 - aw, y + 24, a, C_DIM);
        fit(&KF_TEXT, h->from, w - 50 - aw, b, sizeof b);
        line_at(&KF_TEXT, x + 24, w - 50 - aw, y + 25, b, h->unread ? rgb(255, 255, 255) : C_TEXT);
        fit(&KF_NAME, h->subj, w - 40, b, sizeof b);
        line_at(&KF_NAME, x + 24, w - 40, y + 48, b, h->unread ? C_TEXT : C_DIM);
    }
    if (s_pull > 0) {  // the pull: UPDATE at the release
        const char *t = s_pull > 40 ? "LET GO TO UPDATE" : "PULL TO UPDATE";
        ui_text_c(&KF_NAME, gfx_w / 2, top + s_pull / 2 + 5, t, s_pull > 40 ? C_HEAD : C_DIM);
    }
    rl_caps(top, bot, C_BG, C_LINE);
    int at, sz, al;
    if (ks_bar(&s_kl, lview(), &at, &sz, &al) && al > 64) {
        rl_bar(at, sz, lview(), C_LINE, C_DIM);
    }
    ui_text_c(&KF_TEXT, gfx_w / 2, gfx_w * 58 / 466, gm_scope() == 2 ? "INBOX" : "PRIMARY", C_HEAD);
    const char *m = s_busy ? "UPDATING" : s_msg;
    fit(&KF_NAME, m, 2 * rl_half(gfx_w * 70 / 466, 30), b, sizeof b);
    ui_text_c(&KF_NAME, gfx_w / 2, gfx_w * 80 / 466, b, C_DIM);
}
// the open mail (or the state) in the round frame
static void draw_reader_round(void)
{
    if (s_sel < 0 || s_sel >= s_n) {
        ui_text_c(&KF_BIG, gfx_w / 2, gfx_w * 82 / 466, "GMAIL", C_HEAD);
        if (s_state == ST_ERROR) {  // the fault: all its words, and where to fix the account
            const char *ip = wifi_ip();
            char fix[80];
            snprintf(fix, sizeof fix, "THE ACCOUNT: http://%s/app/gmail", ip && *ip ? ip : "<board>");
            const int y = rl_para(&KF_TEXT, s_msg, gfx_h / 2 - 30, 24, 30, gfx_h - 60, C_HEAD);
            rl_para(&KF_NAME, fix, y + 8, 20, 30, gfx_h - 30, C_DIM);
            return;
        }
        rl_para(&KF_TEXT, s_state == ST_LOADING ? "OPENING YOUR INBOX..." : "TAP A MAIL", gfx_h / 2 + 6, 24, 30, gfx_h,
                C_DIM);
        return;
    }
    const int w = text_w(), x = (gfx_w - w) / 2, sc = ks_ipos(&s_kr), top = rtop(), bot = top + rview();
    char b[440], a[16];
    const gm_head_t *h = &s_list[s_sel];
    int y = top + 8 - sc;
    for (int i = 0; i < s_sub_n; i++, y += SUB_LH) {
        line_of(h->subj, s_sub_ls, s_sub_n, i, b, sizeof b);
        line_at(F_SUB, x, w, y + SUB_B, b, rgb(255, 255, 255));
    }
    age(h->t, a, sizeof a);
    const int aw = ui_text_w(F_META, a);
    const bool he = hebrew(h->from);
    fit(F_META, h->from, w - aw - 16, b, sizeof b);
    line_at(F_META, he ? x + aw + 16 : x, w - aw - 16, y + META_B, b, C_DIM);
    txt(F_META, he ? x : x + w - aw, y + META_B, a, C_DIM);
    y += META_LH;
    gfx_fill_rect(x, y + 3, w, 1, C_LINE);
    y += 10;
    if (s_text_uid != h->uid) {
        txt(&KF_TEXT, x, y + 18, s_busy ? "LOADING..." : s_msg, C_DIM);
    } else {
        for (int i = y < top ? (top - y) / BODY_LH : 0; i < s_nl && y + i * BODY_LH < bot; i++) {
            line_of(s_text, s_ls, s_nl, i, b, sizeof b);
            line_at(F_BODY, x, w, y + i * BODY_LH + BODY_B, b, C_TEXT);
        }
    }
    rl_caps(top, bot, C_BG, C_LINE);
    int at, sz, al;
    if (ks_bar(&s_kr, rview(), &at, &sz, &al) && al > 64) {
        rl_bar(at, sz, rview(), C_LINE, C_DIM);
    }
    // the top cap: < PRIMARY (back to the list); the bottom cap: < the place >
    const char *sc_name = gm_scope() == 2 ? "INBOX" : "PRIMARY";
    const int nw = ui_text_w(&KF_TEXT, sc_name), cy = gfx_w * 66 / 466;
    ui_text_c(&KF_TEXT, gfx_w / 2 + 10, cy, sc_name, C_HEAD);
    for (int k = 0; k <= 6; k++) {
        gfx_fill_rect(gfx_w / 2 - nw / 2 - 10 - k, cy - 13 + k, 2, 2, C_HEAD);
        gfx_fill_rect(gfx_w / 2 - nw / 2 - 10 - k, cy - 1 - k, 2, 2, C_HEAD);
    }
    int kx, ky;
    for (int k = 0; k < 2; k++) {
        key_xy(k, &kx, &ky);
        rl_btn(kx, ky, key_r(), &KF_BIG, k ? ">" : "<", C_LIST, C_DIM, C_TEXT);
    }
    snprintf(b, sizeof b, "%d / %d", s_sel + 1, s_n);
    ui_text_c(&KF_TEXT, gfx_w / 2, ky + 7, b, C_DIM);
}
static void draw_setup(void)
{
    if (gfx_round()) {
        draw_setup_round();
        return;
    }
    gfx_fill(C_BG);
    const int x = 20;
    char b[160];
    if (ONE_PANE || gfx_h >= 300) {
        // (the narrow frame: the title, then each step on wrapped lines; the tall Tab5 frame: the same with bigger text)
        const bool big = gfx_h >= 300;
        const kfont_t *fs = big ? &KF_TEXT : &KF_LABEL;
        const int xl = big ? 28 : 12, wl = gfx_w - 2 * xl, lh = big ? 26 : 16;
        txt(big ? &KF_TITLE : &KF_BIG, xl, big ? 56 : 32, "GMAIL", C_HEAD);
        txt(big ? &KF_NAME : &KF_LABEL, xl + (big ? ui_text_w(&KF_TITLE, "GMAIL") + 20 : 104), big ? 52 : 30,
            big ? "YOUR PRIMARY INBOX, READ ONLY" : "PRIMARY INBOX, READ ONLY", C_DIM);
        const char *ip = wifi_ip();
        char s3[160];
        if (ip && *ip) {
            snprintf(s3, sizeof s3,
                     "3. ON YOUR PHONE OR PC OPEN http://%s/app/gmail, TYPE YOUR GMAIL ADDRESS AND THE APP PASSWORD, "
                     "THEN SAVE.",
                     ip);
        } else {
            snprintf(s3, sizeof s3,
                     "3. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/gmail, TYPE YOUR GMAIL ADDRESS AND THE "
                     "APP PASSWORD, THEN SAVE.");
        }
        const char *st[4] = {"1. TURN ON 2-STEP VERIFICATION IN YOUR GOOGLE ACCOUNT.",
                             "2. MAKE AN APP PASSWORD: myaccount.google.com/apppasswords", s3,
                             "THE APP OPENS YOUR INBOX BY ITSELF A FEW SECONDS LATER."};
        int y = big ? 104 : 60;
        for (int k = 0; k < 4; k++) {
            int ls[6];
            const int n = wrap(fs, st[k], wl, ls, 5);
            for (int i = 0; i < n && y < gfx_h - 4; i++, y += lh) {
                line_of(st[k], ls, n, i, b, sizeof b);
                txt(fs, xl, y, b, k == 3 ? C_DIM : C_TEXT);
            }
            y += big ? 10 : 6;
        }
        return;
    }
    txt(&KF_BIG, x, 34, "GMAIL", C_HEAD);
    txt(&KF_NAME, x + 100, 32, "YOUR PRIMARY INBOX, READ ONLY", C_DIM);
    txt(&KF_NAME, x, 66, "1. TURN ON 2-STEP VERIFICATION IN YOUR GOOGLE ACCOUNT.", C_TEXT);
    txt(&KF_NAME, x, 90, "2. MAKE AN APP PASSWORD: myaccount.google.com/apppasswords", C_TEXT);
    const char *ip = wifi_ip();
    if (ip && *ip) {
        snprintf(b, sizeof b, "3. ON YOUR PHONE OR PC OPEN  http://%s/app/gmail", ip);
    } else {
        snprintf(b, sizeof b, "3. CONNECT THE BOARD TO THE WIFI, THEN OPEN ITS PAGE /app/gmail");
    }
    txt(&KF_NAME, x, 114, b, C_TEXT);
    txt(&KF_NAME, x, 138, "    TYPE YOUR GMAIL ADDRESS AND THE APP PASSWORD, THEN SAVE.", C_TEXT);
    txt(&KF_LABEL, x, 162, "THE APP OPENS YOUR INBOX BY ITSELF A FEW SECONDS LATER.", C_DIM);
}

static void draw_list(void)
{
    const int lw = LW(), sc = ks_ipos(&s_kl);
    gfx_fill_rect(0, 0, lw, gfx_h, C_LIST);
    char b[GM_SUBJ + 8], a[16];
    for (int i = 0; i < s_n; i++) {
        int y = HEAD_H + i * ROW_H - sc;
        if (y + ROW_H < HEAD_H || y > gfx_h) {
            continue;
        }
        const gm_head_t *h = &s_list[i];
        if (i == s_sel) {
            gfx_fill_rect(0, y, lw, ROW_H - 1, C_SEL);
        }
        gfx_fill_rect(10, y + ROW_H - 1, lw - 20, 1, C_LINE);
        if (h->unread) {
            ui_circle(9, y + 15, 4, C_DOT, 255);
        }
        age(h->t, a, sizeof a);
        int aw = ui_text_w(&KF_LABEL, a);
        txt(&KF_LABEL, lw - 10 - aw, y + 19, a, C_DIM);
        fit(&KF_NAME, h->from, lw - 34 - aw, b, sizeof b);
        line_at(&KF_NAME, 18, lw - 34 - aw, y + 20, b, h->unread ? rgb(255, 255, 255) : C_TEXT);
        fit(&KF_LABEL, h->subj, lw - 28, b, sizeof b);
        line_at(&KF_LABEL, 18, lw - 28, y + 38, b, h->unread ? C_TEXT : C_DIM);
    }
    if (s_pull > 0) {  // the pull: UPDATE at the release
        const char *t = s_pull > 40 ? "LET GO TO UPDATE" : "PULL TO UPDATE";
        ui_text_c(&KF_LABEL, lw / 2, HEAD_H + s_pull / 2 + 5, t, s_pull > 40 ? C_HEAD : C_DIM);
    }
    int at, sz, al;
    if (ks_bar(&s_kl, gfx_h - HEAD_H - 6, &at, &sz, &al) && al > 64) {
        gfx_fill_rect(lw - 4, HEAD_H + 3 + at, 2, sz, C_DIM);
    }
    // the head over the rows (the text does not obey a clip box)
    gfx_fill_rect(0, 0, lw, HEAD_H, C_LIST);
    txt(&KF_LABEL, 12, 17, gm_scope() == 2 ? "INBOX" : "PRIMARY", C_HEAD);  // (SHOW in the settings panel)
    const char *m = s_busy ? "UPDATING" : s_msg;
    fit(&KF_LABEL, m, lw - 90, b, sizeof b);
    txt(&KF_LABEL, lw - 10 - ui_text_w(&KF_LABEL, b), 17, b, C_DIM);
    gfx_fill_rect(lw, 0, 1, gfx_h, C_LINE);
}

static void draw_reader(void)
{
    const int x = RX() + 12, w = text_w(), sc = ks_ipos(&s_kr);
    char b[440];
    if (s_sel < 0 || s_sel >= s_n) {
        if (s_state == ST_ERROR) {  // the fault: all its words, and where to fix the account
            int ls[4];
            const int n = wrap(&KF_TEXT, s_msg, RW() - 28, ls, 3);
            const char *ip = wifi_ip();
            char fix[80];
            snprintf(fix, sizeof fix, "THE ACCOUNT: http://%s/app/gmail", ip && *ip ? ip : "<board>");
            int y = gfx_h / 2 - (n * 22 + 26) / 2 + 16;
            for (int i = 0; i < n; i++, y += 22) {
                line_of(s_msg, ls, n, i, b, sizeof b);
                ui_text_c(&KF_TEXT, RX() + RW() / 2, y, b, C_HEAD);
            }
            ui_text_c(&KF_LABEL, RX() + RW() / 2, y + 8, fix, C_DIM);
            return;
        }
        const char *t = s_state == ST_LOADING ? "OPENING YOUR INBOX..." : "TAP A MAIL";
        ui_text_c(&KF_TEXT, RX() + RW() / 2, gfx_h / 2 + 6, t, C_DIM);
        return;
    }
    const gm_head_t *h = &s_list[s_sel];
    int y = (ONE_PANE ? HEAD_H : 0) + 8 - sc;
    for (int i = 0; i < s_sub_n; i++) {
        line_of(h->subj, s_sub_ls, s_sub_n, i, b, sizeof b);
        if (y + SUB_LH > 0 && y < gfx_h) {
            line_at(F_SUB, x, w, y + SUB_B, b, rgb(255, 255, 255));
        }
        y += SUB_LH;
    }
    char a[16];
    age(h->t, a, sizeof a);
    if (y + META_LH > 0 && y < gfx_h) {  // the sender, and its age at the other end (two texts: no mixed line)
        const int aw = ui_text_w(F_META, a);
        const bool he = hebrew(h->from);
        fit(F_META, h->from, w - aw - 16, b, sizeof b);
        line_at(F_META, he ? x + aw + 16 : x, w - aw - 16, y + META_B, b, C_DIM);
        txt(F_META, he ? x : x + w - aw, y + META_B, a, C_DIM);
    }
    y += META_LH;
    gfx_fill_rect(x, y + 3, w, 1, C_LINE);
    y += 10;
    if (s_text_uid != h->uid) {
        if (y < gfx_h) {
            txt(&KF_NAME, x, y + 16, s_busy ? "LOADING..." : s_msg, C_DIM);
        }
    } else {
        int first = y < 0 ? (-y) / BODY_LH : 0;
        for (int i = first; i < s_nl; i++) {
            int ly = y + i * BODY_LH;
            if (ly > gfx_h) {
                break;
            }
            line_of(s_text, s_ls, s_nl, i, b, sizeof b);
            line_at(F_BODY, x, w, ly + BODY_B, b, C_TEXT);
        }
    }
    int at, sz, al;
    if (ks_bar(&s_kr, gfx_h - 6, &at, &sz, &al) && al > 64) {
        gfx_fill_rect(gfx_w - 4, 3 + at, 2, sz, C_DIM);
    }
}

// the head of an open mail on one pane: < PRIMARY (back to the list)
static void draw_read_head(void)
{
    gfx_fill_rect(0, 0, gfx_w, HEAD_H, C_LIST);
    gfx_fill_rect(0, HEAD_H - 1, gfx_w, 1, C_LINE);
    for (int k = 0; k <= 5; k++) {
        gfx_fill_rect(19 - k, 7 + k, 2, 2, C_HEAD);
        gfx_fill_rect(19 - k, 17 - k, 2, 2, C_HEAD);
    }  // (the arrow back)
    txt(&KF_LABEL, 26, 17, gm_scope() == 2 ? "INBOX" : "PRIMARY", C_HEAD);
    if (s_sel >= 0 && s_n > 0) {
        char b[24];
        snprintf(b, sizeof b, "%d / %d", s_sel + 1, s_n);
        txt(&KF_LABEL, gfx_w - 10 - ui_text_w(&KF_LABEL, b), 17, b, C_DIM);
    }
}
static void render(int64_t now)
{
    (void)now;
    if (s_state == ST_NOACCT) {
        draw_setup();
        return;
    }
    if (gfx_round()) {
        rl_disc(C_BG, C_LINE);
        if (LW() == 0) {
            draw_reader_round();
        } else {
            draw_list_round();
        }
        return;
    }
    gfx_fill(C_BG);
    if (ONE_PANE) {
        if (LW() == 0) {
            draw_reader();
            if (s_read1) {
                draw_read_head();
            }
        } else {
            draw_list();
        }
        return;
    }
    draw_reader();
    draw_list();
}

#include "tficon/tficon.h"
// the menu icon: an envelope: its flap opens, a letter comes up out of it and goes back
static void icon(int x, int y, int s)
{
    tfi_begin(x, y, s);
    tfi_store();
    tfi_tile(x, y, s, tfi_hex(0xff6b5e), tfi_hex(0xc5221f));
    float u = s / 100.0f, ph = tfi_ph(2);
    float open = tfi_step(0.0f, 0.25f, ph) * (1 - tfi_step(0.75f, 1.0f, ph));
    float up = tfi_step(0.2f, 0.45f, ph) * (1 - tfi_step(0.6f, 0.8f, ph));
    int ex = x + (int)(16 * u), ey = y + (int)(40 * u), ew = (int)(68 * u), eh = (int)(44 * u);
    tfi_drop(ex, ey, ew, eh, (int)(6 * u), (int)(3 * u), 80);
    // the back, the flap when it is open (behind the letter), the letter, the front
    tfi_rbox(ex, ey, ew, eh, (int)(6 * u), tfi_hex(0xe8e8f0), tfi_hex(0xc8c8d4), 256);
    float fy = ey + (1 - 2 * open) * 26 * u;
    if (open > 0.5f) {
        float fl[6] = {(float)ex, (float)ey, (float)(ex + ew), (float)ey, ex + ew / 2.0f, fy};
        tfi_convex(fl, 3, tfi_hex(0xf2f2f8), 256);
    }
    int ly = ey + (int)((6 - up * 26) * u);
    tfi_rbox(ex + (int)(8 * u), ly, ew - (int)(16 * u), (int)(36 * u), (int)(3 * u), rgb(255, 255, 255),
             tfi_hex(0xf0f0f6), 256);
    static const uint32_t LC[3] = {0x4285f4, 0x34a853, 0xfbbc05};
    for (int k = 0; k < 3; k++) {
        tfd_rect(ex + (int)(14 * u), ly + (int)((7 + k * 6) * u), (int)((k == 2 ? 22 : 36) * u),
                 (int)(2.6f * u) > 1 ? (int)(2.6f * u) : 1, tfi_hex(LC[k]), 256);
    }
    float fr[8] = {(float)ex,        ey + 14 * u, ex + ew / 2.0f,   ey + 30 * u,
                   (float)(ex + ew), ey + 14 * u, (float)(ex + ew), (float)(ey + eh)};
    float fr2[6] = {(float)ex, ey + 14 * u, (float)(ex + ew), (float)(ey + eh), (float)ex, (float)(ey + eh)};
    tfi_convex(fr, 4, rgb(255, 255, 255), 256);
    tfi_convex(fr2, 3, rgb(255, 255, 255), 256);
    tfd_rect(ex, ey + eh - (int)(6 * u), ew, (int)(6 * u), tfi_hex(0xe6e6ee), 256);
    // the red edges of the front (a V) and the flap when it is closed
    tfi_line((float)ex + 3 * u, ey + 16 * u, ex + ew / 2.0f, ey + 31 * u, 4 * u, true, tfi_hex(0xea4335), 256);
    tfi_line((float)(ex + ew) - 3 * u, ey + 16 * u, ex + ew / 2.0f, ey + 31 * u, 4 * u, true, tfi_hex(0xea4335), 256);
    if (open <= 0.5f) {
        float fl[6] = {(float)ex, (float)ey, (float)(ex + ew), (float)ey, ex + ew / 2.0f, fy};
        tfi_convex(fl, 3, tfi_hex(0xfafafc), 256);
        tfi_line((float)ex + 2 * u, (float)ey + 2 * u, ex + ew / 2.0f, fy, 4 * u, true, tfi_hex(0xc5221f), 256);
        tfi_line((float)(ex + ew) - 2 * u, (float)ey + 2 * u, ex + ew / 2.0f, fy, 4 * u, true, tfi_hex(0xc5221f), 256);
    }
    tfi_end();
}

const app_t app_gmail = {
        .name = "GMAIL",
        .landscape = true,
        .round = APP_ROUND_HI,  // (the round boards: the native round frame and the round layout of draw_list_round)
        .init = init,
        .enter = enter,
        .leave = leave,
        .update = update,
        .input = input,
        .render = render,
        .draw_icon = icon,
};
