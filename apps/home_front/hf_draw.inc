// HOME FRONT: THE SCREENS (they read the state of app_homefront.c; the touch targets of each frame go into s_hit[]).
// The 3.49 (640 x 172): the buttons in a column at the right. The 320 x 240 frame: the buttons in a bar at the bottom.
// In Hebrew the lines start at the right.
// THE ROUND FRAME (APP_ROUND_HI): each screen in the whole circle. HOME: the name and the state of the watch in the top
// cap, the lines in the band (centred, each as wide as the chord), the keys in a row in the bottom cap. The lists
// (AREAS, PLACES, NOW): BACK, the title and the count in the top cap, each row follows the chord (its own origin rl_ox)
// down to the bottom of the circle (PLACES: to its keys). ALERT: the colour in the whole circle, the time in the middle,
// the keys in the bottom cap. rl_origin.h moves each draw call by (rl_ox, rl_oy); hit() keeps the points of the screen.
// The Rubik faces are KF_TEXT at the least (rl_big 2).
#include "rndlay/rndlay.h"
#include "rndlay/rl_origin.h"

#define C_BG    rgb(10, 10, 16)
#define C_PANEL rgb(22, 22, 32)
#define C_ROW   rgb(16, 16, 24)
#define C_LINE  rgb(40, 40, 56)
#define C_TEXT  rgb(240, 240, 244)
#define C_DIM   rgb(140, 140, 158)
#define C_FAINT rgb(80, 80, 98)
#define C_RED   rgb(232, 40, 40)  // the colour of the app (the red of an alert)
#define C_ON    rgb(70, 210, 120)
#define C_AMBER rgb(255, 176, 60)
#define C_BTN   rgb(32, 32, 46)
#define C_BTN_E rgb(52, 52, 72)

static int s_W, s_H, s_top_h;
static bool s_narrow;
static void layout(void)
{
    s_W = gfx_w;
    s_H = gfx_h;
    s_narrow = s_W < 480;
    s_top_h = BAR ? 26 : (s_narrow ? 30 : 44);  // (the Tab5, 640 x 360: a bar of 7.5 mm, a BACK key for a thumb)
    rl_ox = rl_oy = 0;
    rl_big = gfx_round() ? 2 : 0;
    if (gfx_round()) {  // (the band between the caps; the lists go on to the bottom of the circle)
        s_top_h = rl_t_top();
        s_H = rl_t_bot();
        s_narrow = true;
    }
}
static int cx1(void)
{
    return s_narrow ? s_W : s_W - 104;
}

// ---------------------------------------------------------------- the touch targets
enum {
    H_BACK,
    H_ONOFF,
    H_PLACES,
    H_TEST,
    H_NOW,
    H_LAST,
    H_AREA,
    H_PLACE,
    H_ALL,
    H_CLEAR,
    H_STOP,
    H_CLOSE
};
typedef struct {
    int16_t x, y, w, h, id, arg;
} hit_t;
#define HITN 64
static hit_t s_hit[HITN];
static int s_nhit;
static void hit(int x, int y, int w, int h, int id, int arg)
{
    if (s_nhit < HITN) {
        x += rl_ox;  // (the points of the screen: the round frame moves the origin of each row)
        y += rl_oy;
        s_hit[s_nhit++] = (hit_t){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)id, (int16_t)arg};
    }
}
// a target in a list that scrolls: only its part between y0 and y1 (no target under 26 px)
static void hit_in(int x, int y, int w, int h, int id, int arg, int y0, int y1)
{
    const int a = y < y0 ? y0 : y, b = y + h > y1 ? y1 : y + h;
    if (b - a >= 26) {
        hit(x, a, w, b - a, id, arg);
    }
}
static int hit_at(int x, int y)
{
    for (int i = s_nhit - 1; i >= 0; i--) {
        const hit_t *h = &s_hit[i];
        if (x >= h->x - 4 && x < h->x + h->w + 4 && y >= h->y - 4 && y < h->y + h->h + 4) {
            return i;
        }
    }
    return -1;
}
static void hit_do(int i)
{
    const hit_t *h = &s_hit[i];
    sfx_ui(SFX_CLICK);
    char t[96];
    switch (h->id) {
    case H_BACK:
        s_scr = s_scr == SC_PLACES ? SC_AREAS : SC_HOME;
        s_scroll = 0;
        break;
    case H_ONOFF:
        if (!s_cfg.on && !s_cfg.n) {
            toast(TX(T_NEED_PLACES));
            s_scr = SC_AREAS;
            s_scroll = 0;
            break;
        }
        s_cfg.on = !s_cfg.on;
        cfg_save();
        break;
    case H_PLACES:
        s_scr = SC_AREAS;
        s_scroll = 0;
        break;
    case H_TEST:
        if (s_fw == 2) {
            hf_watch_test();  // (no service: this app does the TEST)
        } else {
            store_set("oref_test", store_get("oref_test", 0) + 1);
        }
        s_test_at = s_now;
        toast(TX(T_TEST_SENT));
        break;
    case H_NOW:
        s_scr = SC_NOW;
        s_scroll = 0;
        break;
    case H_LAST:
        open_alert();
        break;
    case H_AREA:
        s_area = h->arg;
        s_scr = SC_PLACES;
        s_scroll = 0;
        break;
    case H_PLACE:
        if (!place_set(h->arg, !s_chosen[h->arg])) {
            snprintf(t, sizeof t, TX(T_FULL), OREF_PLACES);
            toast(t);
        }
        if (!s_cfg.n && s_cfg.on) {
            s_cfg.on = false;  // (no place: the watch stops)
        }
        cfg_save();
        break;
    case H_ALL:
        for (int k = HF_AREA0[s_area]; k < HF_AREA0[s_area + 1]; k++) {
            if (!place_set(k, true)) {
                snprintf(t, sizeof t, TX(T_FULL), OREF_PLACES);
                toast(t);
                break;
            }
        }
        cfg_save();
        break;
    case H_CLEAR:
        for (int k = HF_AREA0[s_area]; k < HF_AREA0[s_area + 1]; k++) {
            place_set(k, false);
        }
        if (!s_cfg.n && s_cfg.on) {
            s_cfg.on = false;
        }
        cfg_save();
        break;
    case H_STOP:
        store_set("oref_stop", s_last.seq);
        break;
    case H_CLOSE:
        s_scr = SC_HOME;
        s_scroll = 0;
        break;
    }
}

// ---------------------------------------------------------------- small parts
static void button(int x, int y, int w, int h, const char *label, uint16_t bg, uint16_t fg, int id, int arg)
{
    tfd_rrect(x, y, w, h, 8, bg, 256);
    if (bg == C_BTN) {
        tfd_rrect(x, y, w, 1, 0, C_BTN_E, 256);
    }
    const kfont_t *f = ui_text_w(&KF_NAME, label) <= w - 10 ? &KF_NAME : &KF_LABEL;
    tfd_text_c(f, x + w / 2, y + h / 2 + f->asc / 2 - 1, label, fg, w - 8);
    hit(x, y, w, h, id, arg);
}
typedef struct {
    const char *l;
    uint16_t bg, fg;
    int id;
} btn_t;
static void side_buttons(const btn_t *b, int n, int y0)
{
    if (gfx_round()) {  // (the keys in a row in the bottom cap; an alert keeps its colour under them)
        const int ox = rl_ox, y = rl_t_key();
        rl_ox = 0;
        if (s_scr != SC_ALERT) {
            rl_t_bcap(y - 6, C_PANEL, C_LINE);
        }
        for (int i = 0; i < n; i++) {
            int x, w;
            rl_t_keyx(s_he ? n - 1 - i : i, n, &x, &w);  // (Hebrew: the first key at the right)
            button(x, y, w, rl_t_kh(), b[i].l, b[i].bg, b[i].fg, b[i].id, 0);
        }
        rl_ox = ox;
    } else if (s_narrow) {
        const int g = 6, w = (s_W - (n + 1) * g) / n, y = s_H - 42;
        tfd_rect(0, y - 4, s_W, 46, C_PANEL, 256);
        for (int i = 0; i < n; i++) {
            const int k = s_he ? n - 1 - i : i;  // (Hebrew: the first button at the right)
            button(g + k * (w + g), y, w, 38, b[i].l, b[i].bg, b[i].fg, b[i].id, 0);
        }
    } else {
        const int x = s_W - 100, g = 4, h = (s_H - y0 - 2 - (n - 1) * g) / n;
        tfd_rect(s_W - 104, y0 - 3, 104, s_H - y0 + 3, C_PANEL, 256);
        for (int i = 0; i < n; i++) {
            button(x, y0 + i * (h + g), 96, h, b[i].l, b[i].bg, b[i].fg, b[i].id, 0);
        }
    }
}
// the round frame: the top cap of a list. BACK in the middle, the title and the count under it (the screen points)
static void top_cap(const char *title, const char *right)
{
    const int ox = rl_ox, W = gfx_w, top = s_top_h;
    rl_ox = 0;
    gfx_fill_rect(0, 0, W, top, C_PANEL);
    const int lw = rl_half(top, 2);
    gfx_fill_rect(W / 2 - lw, top, 2 * lw, 1, C_LINE);
    const int bw = W * 104 / 466, by = W * 10 / 466;
    tfd_rrect(W / 2 - bw / 2, by, bw, 34, 17, C_BTN, 256);
    tfd_text_c(&KF_LABEL, W / 2, by + 24, TX(T_BACK), C_TEXT, bw - 8);
    hit(W / 2 - bw / 2 - 10, 0, bw + 20, by + 40, H_BACK, 0);
    char t[160];
    snprintf(t, sizeof t, "%s%s%s", title, right && right[0] ? "   " : "", right ? right : "");
    tfd_text_c(&KF_LABEL, W / 2, top - 10, t, C_TEXT, 2 * rl_half(top - 26, 16));
    rl_ox = ox;
}
static void top_bar(const char *title, const char *right)
{
    if (gfx_round()) {
        top_cap(title, right);
        return;
    }
    tfd_rect(0, 0, s_W, s_top_h, C_PANEL, 256);
    tfd_rect(0, s_top_h, s_W, 1, C_LINE, 256);
    const int base = s_top_h / 2 + 6;
    tfd_rrect(4, 3, 64, s_top_h - 6, 6, C_BTN, 256);
    tfd_text_c(&KF_LABEL, 36, base - 1, TX(T_BACK), C_TEXT, 60);
    hit(0, 0, 80, s_top_h + 4, H_BACK, 0);
    tfd_text_l(&KF_NAME, 80, base, title, C_TEXT, s_narrow ? s_W - 90 : s_W / 2 - 110);  // (the 3.49: left of the grip)
    if (right && right[0] && !s_narrow) {
        tfd_text_r(&KF_LABEL, s_W - 12, base, right, C_DIM, s_W / 2 - 60);
    }
}
static void text_s(const kfont_t *f, int x0, int x1, int base, const char *s, uint16_t c)
{
    tfd_text_s(f, x0, x1, base, s, c, s_he);
}
static void toast_draw(void)
{
    if (!s_toast[0] || s_now - s_toast_t > 2600) {
        return;
    }
    const int w = ui_text_w(&KF_NAME, s_toast) + 28;
    const int ww = w > s_W - 20 ? s_W - 20 : w;
    const int cx = cx1() / 2, y = gfx_round() ? s_H - 44 : s_narrow ? s_H - 86 : s_H - 44;
    const int a = s_now - s_toast_t > 2200 ? (int)(256 * (2600 - (s_now - s_toast_t)) / 400) : 256;
    tfd_rrect(cx - ww / 2, y, ww, 34, 10, rgb(60, 60, 84), a);
    tfd_text_c(&KF_NAME, cx, y + 23, s_toast, C_TEXT, ww - 16);
}
// the local time of Israel (the zone of the alerts) as h:mm
static void time_text(int64_t t, char *o, int n)
{
    tz_rule_t z;
    tz_parse("IST-2IDT,M3.4.4/26,M10.5.0", &z);
    tz_tm_t m;
    tz_split(t + tz_offset(&z, t, NULL), &m);
    snprintf(o, (size_t)n, "%d:%02d", m.h, m.mi);
}
// "Tel Aviv, Ramat Gan, ..." (the places of a list, as many as fit the room of the line)
static void places_line(char *o, int n, const char *(*get)(int), int count)
{
    int p = 0;
    o[0] = 0;
    for (int i = 0; i < count && p < n - 8; i++) {
        p += snprintf(o + p, (size_t)(n - p), "%s%s", i ? ", " : "", place_name(get(i)));
    }
}
// a centred text on one line, or on two lines (cut at the space nearest the middle) when it is too wide
static void text_c2(const kfont_t *f, int cx, int base, const char *s, uint16_t c, int w, int lh)
{
    if (ui_text_w(f, s) <= w) {
        tfd_text_c(f, cx, base, s, c, w);
        return;
    }
    const int n = (int)strlen(s);
    int cut = -1;
    for (int i = 1; i < n - 1; i++) {
        if (s[i] == ' ' && (cut < 0 || abs(i - n / 2) < abs(cut - n / 2))) {
            cut = i;
        }
    }
    if (cut < 0) {
        tfd_text_c(f, cx, base, s, c, w);
        return;
    }
    char a[200];
    snprintf(a, sizeof a, "%.*s", cut, s);
    tfd_text_c(f, cx, base - lh / 2, a, c, w);
    tfd_text_c(f, cx, base + lh / 2, s + cut + 1, c, w);
}
static const char *cfg_place(int i)
{
    return s_cfg.place[i];
}
static const char *last_place(int i)
{
    return s_last.place[i];
}

// ---------------------------------------------------------------- HOME
// the round frame: one centred line at the base line y, as wide as the chord there; a tap target of the whole row
static void line_r(const kfont_t *f, int y, const char *s, uint16_t c, int id)
{
    const int w = 2 * rl_half(y - 10, 22);
    tfd_text_c(f, gfx_w / 2, y, s, c, w);
    if (id >= 0) {
        hit(gfx_w / 2 - w / 2, y - 30, w, 40, id, 0);
    }
}
// the round frame: HOME in the whole circle (the screen points)
static void draw_home_r(void)
{
    const int W = gfx_w, top = s_top_h;
    char t[200];
    const bool on = s_cfg.on && s_cfg.n > 0;
    // the top cap: the name of the app, the state of the watch
    gfx_fill_rect(0, 0, W, top, C_PANEL);
    const int lw = rl_half(top, 2);
    gfx_fill_rect(W / 2 - lw, top, 2 * lw, 1, C_LINE);
    tfd_text_c(&KF_LABEL, W / 2, W * 40 / 466, s_he ? "פיקוד העורף" : "HOME FRONT", C_DIM, W / 2);
    const char *st = TX(on ? T_WATCH_ON : T_WATCH_OFF);
    const int smax = 2 * rl_half(W * 74 / 466 - 22, 6) - 36, sw0 = ui_text_w(&KF_BIG, st), sw = sw0 < smax ? sw0 : smax;
    tfd_disc((float)(W / 2 + (s_he ? sw / 2 + 14 : -sw / 2 - 14)), (float)(W * 74 / 466 - 9), 7, on ? C_ON : C_FAINT,
             256);
    tfd_text_c(&KF_BIG, W / 2, W * 74 / 466, st, on ? C_ON : C_DIM, smax);
    // the band: the link, my places, the alerts now, the last alert, the note (the lines in the middle of the band)
    const int hh = 40 + (s_cfg.n ? 64 : 38) + (s_live.n || s_link == 1 ? 34 : 0) + (s_last.seq ? 30 : 0) +
                   (s_fw == 2 ? 30 : 0);
    int y = top + 30 + (s_H - 40 - top - hh) / 2;
    const char *lk = s_link == 1   ? TX(T_LINK_OK)
                     : s_link == 2 ? TX(T_LINK_NO)
                     : s_link == 3 ? TX(T_NO_WIFI)
                                   : TX(T_LINK_WAIT);
    line_r(&KF_LABEL, y, lk, s_link == 1 ? C_DIM : s_link ? C_AMBER : C_FAINT, -1);
    y += 40;
    if (s_cfg.n) {
        char pl[160];
        places_line(pl, sizeof pl, cfg_place, s_cfg.n);
        snprintf(t, sizeof t, TX(T_MY_PLACES), s_cfg.n);
        line_r(&KF_NAME, y, t, C_TEXT, H_PLACES);
        y += 26;
        line_r(&KF_LABEL, y, pl, C_DIM, H_PLACES);
    } else {
        line_r(&KF_NAME, y, TX(T_NO_PLACES), C_AMBER, H_PLACES);
    }
    y += 38;
    if (s_live.n) {
        snprintf(t, sizeof t, TX(T_NOW_N), s_live.n);
        line_r(&KF_NAME, y, t, C_RED, H_NOW);
        y += 34;
    } else if (s_link == 1) {
        line_r(&KF_NAME, y, TX(T_NOW_QUIET), C_DIM, -1);
        y += 34;
    }
    if (s_last.seq) {
        char tm[16], a[160];
        time_text(s_last.time, tm, sizeof tm);
        snprintf(a, sizeof a, "%s  %.140s", tm, s_last.test ? TX(T_TESTALERT) : s_last.title);  // (a long title is cut)
        snprintf(t, sizeof t, TX(T_LAST), a);
        line_r(&KF_LABEL, y, t, C_DIM, H_LAST);
        y += 30;
    }
    if (s_fw == 2) {
        line_r(&KF_LABEL, y, TX(T_NO_FW), C_AMBER, -1);
    }
    line_r(&KF_LABEL, s_H - 8, TX(T_NOTE), C_FAINT, -1);
    const btn_t b[3] = {
            {TX(on ? T_TURN_OFF : T_TURN_ON), on ? C_BTN : C_ON, on ? C_TEXT : C_BG, H_ONOFF},
            {TX(T_PLACES), C_BTN, C_TEXT, H_PLACES},
            {TX(T_TEST), C_BTN, C_TEXT, H_TEST},
    };
    side_buttons(b, 3, 4);
}

static void draw_home(void)
{
    if (gfx_round()) {
        draw_home_r();
        return;
    }
    const int x0 = 12, x1 = cx1() - 12, w = x1 - x0;
    char t[200];
    const bool on = s_cfg.on && s_cfg.n > 0;
    const int r = s_narrow ? 24 : 22;  // (the step of the lines)
    int y = s_narrow ? 34 : 30;
    // the state of the watch, and the link (the end side)
    tfd_disc(s_he ? x1 - 8 : x0 + 8, y - 9, 7, on ? C_ON : C_FAINT, 256);
    text_s(&KF_BIG, x0 + (s_he ? 0 : 22), x1 - (s_he ? 22 : 0), y, TX(on ? T_WATCH_ON : T_WATCH_OFF),
           on ? C_ON : C_DIM);
    y += s_narrow ? 26 : 24;
    const char *lk = s_link == 1   ? TX(T_LINK_OK)
                     : s_link == 2 ? TX(T_LINK_NO)
                     : s_link == 3 ? TX(T_NO_WIFI)
                                   : TX(T_LINK_WAIT);
    text_s(&KF_LABEL, x0, x1, y, lk, s_link == 1 ? C_DIM : s_link ? C_AMBER : C_FAINT);
    y += r;
    // my places
    if (s_cfg.n) {
        char pl[160];
        places_line(pl, sizeof pl, cfg_place, s_cfg.n);
        snprintf(t, sizeof t, TX(T_MY_PLACES), s_cfg.n);
        const int lw = ui_text_w(&KF_NAME, t) + 8;
        text_s(&KF_NAME, x0, x1, y, t, C_TEXT);
        text_s(&KF_LABEL, s_he ? x0 : x0 + lw, s_he ? x1 - lw : x1, y, pl, C_DIM);
    } else {
        text_s(&KF_NAME, x0, x1, y, TX(T_NO_PLACES), C_AMBER);
    }
    hit(x0, y - 22, w, 32, H_PLACES, 0);
    y += r;
    // the alerts in Israel now (a tap: the list)
    if (s_live.n) {
        snprintf(t, sizeof t, TX(T_NOW_N), s_live.n);
        text_s(&KF_NAME, x0, x1, y, t, C_RED);
        hit(x0, y - 22, w, 32, H_NOW, 0);
    } else if (s_link == 1) {
        text_s(&KF_NAME, x0, x1, y, TX(T_NOW_QUIET), C_DIM);
    }
    y += r;
    // the last alert of this board (a tap: its screen)
    if (s_last.seq) {
        char tm[16], a[160];
        time_text(s_last.time, tm, sizeof tm);
        snprintf(a, sizeof a, "%s  %.140s", tm, s_last.test ? TX(T_TESTALERT) : s_last.title);  // (a long title is cut)
        snprintf(t, sizeof t, TX(T_LAST), a);
        text_s(&KF_LABEL, x0, x1, y, t, C_DIM);
        hit(x0, y - 22, w, 32, H_LAST, 0);
        y += r - 4;
    }
    if (s_fw == 2) {
        text_s(&KF_LABEL, x0, x1, y, TX(T_NO_FW), C_AMBER);
        y += r - 4;
    }
    if (!s_narrow && !BAR && s_cfg.n) {
        // the Tab5 (640 x 360): my places in 2 columns under the lines, each with the seconds to the protected space
        // (a tap: PLACES)
        const int g = 8, cw = (w - g) / 2, rh = 36, yt = y + 2;
        int rows = 0;
        for (int i = 0; i < s_cfg.n; i++) {
            const int c = s_he ? 1 - i % 2 : i % 2, yy = yt + (i / 2) * (rh + 4), x = x0 + c * (cw + g);
            if (yy + rh > s_H - 24) {
                break;
            }
            rows = i / 2 + 1;
            tfd_rrect(x, yy, cw, rh, 8, C_ROW, 256);
            const char *he = s_cfg.place[i];
            const int k = place_of(he);
            char sec[24] = "";
            if (k >= 0 && HF_PLACES[k].shelter) {
                snprintf(sec, sizeof sec, TX(T_SEC), HF_PLACES[k].shelter);
            } else if (k >= 0) {
                snprintf(sec, sizeof sec, "%s", TX(T_AT_ONCE));
            }
            text_s(&KF_NAME, x + (s_he ? 70 : 12), x + cw - (s_he ? 12 : 70), yy + rh / 2 + 6, place_name(he), C_TEXT);
            if (s_he) {
                tfd_text_l(&KF_LABEL, x + 10, yy + rh / 2 + 5, sec, C_FAINT, 60);
            } else {
                tfd_text_r(&KF_LABEL, x + cw - 10, yy + rh / 2 + 5, sec, C_FAINT, 60);
            }
        }
        if (rows) {
            hit(x0, yt, w, rows * (rh + 4), H_PLACES, 0);
        }
    }
    text_s(&KF_LABEL, x0, x1, s_narrow ? s_H - 50 : s_H - 6, TX(T_NOTE), C_FAINT);
    const btn_t b[3] = {
            {TX(on ? T_TURN_OFF : T_TURN_ON), on ? C_BTN : C_ON, on ? C_TEXT : C_BG, H_ONOFF},
            {TX(T_PLACES), C_BTN, C_TEXT, H_PLACES},
            {TX(T_TEST), C_BTN, C_TEXT, H_TEST},
    };
    side_buttons(b, 3, 4);
}

// ---------------------------------------------------------------- AREAS, PLACES, NOW: the lists
static void list_limit(int n, int rh, int y0, int y1)
{
    const float mx = (float)(n * rh - (y1 - y0));
    if (s_scroll > mx) {
        s_scroll = mx > 0 ? mx : 0;
    }
}
// the round frame: the row y .. y + rh of a list in the band y0 .. y1 gets the origin of its chord (rl_ox) and its
// width (*x1)
static void row_org(int y, int rh, int y0, int y1, int *x1)
{
    int x;
    rl_t_row(y, rh, y0, y1, 12, &x, x1);
    rl_ox = x;
}
static void draw_areas(void)
{
    const bool rd = gfx_round();  // (the round frame: rows of 52 px that follow the chord to the bottom of the circle)
    const int y0 = s_top_h + 1, y1 = rd ? gfx_h * 92 / 100 : s_H, rh = rd ? 52 : 40, sc = (int)s_scroll;
    int x1 = rd ? gfx_w : s_W;
    tfd_clip(0, y0, x1, y1);
    for (int r = 0; r < HF_NAREA; r++) {
        const int y = y0 + r * rh - sc;
        if (y + rh < y0 || y > y1) {
            continue;
        }
        if (rd) {
            row_org(y, rh, y0, y1, &x1);
        }
        const int a = s_he ? r : HF_AREA_EN[r];
        const int c = area_count(a);
        tfd_rect(0, y, x1, rh - 1, r & 1 ? C_ROW : C_BG, 256);
        text_s(&KF_NAME, 14, x1 - 14, y + rh / 2 + 6, HF_AREAS[a].name[s_he], c ? C_TEXT : C_DIM);
        char t[24];
        snprintf(t, sizeof t, c ? "%d / %d" : "%d", c ? c : HF_AREA0[a + 1] - HF_AREA0[a],
                 HF_AREA0[a + 1] - HF_AREA0[a]);
        if (s_he) {
            tfd_text_l(&KF_LABEL, 14, y + rh / 2 + 5, t, c ? C_ON : C_FAINT, 120);
        } else {
            tfd_text_r(&KF_LABEL, x1 - 14, y + rh / 2 + 5, t, c ? C_ON : C_FAINT, 120);
        }
        hit_in(0, y, x1, rh - 1, H_AREA, a, y0, y1);
    }
    rl_ox = 0;
    tfd_noclip();
    list_limit(HF_NAREA, rh, y0, y1);
    char t[48];
    snprintf(t, sizeof t, TX(T_CHOSEN), s_cfg.n, OREF_PLACES);
    top_bar(TX(T_CHOOSE), t);
}
static void draw_places(void)
{
    const bool rd = gfx_round();  // (the round frame: rows of 52 px that follow the chord down to the keys)
    const int y0 = s_top_h + 1, y1 = rd ? s_H : s_narrow ? s_H - 46 : s_H, rh = rd ? 52 : 40, sc = (int)s_scroll;
    const int a0 = HF_AREA0[s_area], n = HF_AREA0[s_area + 1] - a0, by = rd ? (rh - 20) / 2 : 10;
    int x1 = rd ? gfx_w : cx1();
    tfd_clip(0, y0, x1, y1);
    for (int r = 0; r < n; r++) {
        const int y = y0 + r * rh - sc;
        if (y + rh < y0 || y > y1) {
            continue;
        }
        if (rd) {
            row_org(y, rh, y0, y1, &x1);
        }
        const int i = s_he ? a0 + r : HF_PLACE_EN[a0 + r];
        const bool on = s_chosen[i];
        tfd_rect(0, y, x1, rh - 1, on ? rgb(20, 46, 30) : r & 1 ? C_ROW : C_BG, 256);
        // the box (the start side), the name, the seconds to the protected space (the end side)
        const int bx = s_he ? x1 - 34 : 10, yb = y + by - 10;
        tfd_rrect(bx, yb + 10, 22, 20, 5, on ? C_ON : C_BTN_E, 256);
        if (on) {
            tfd_line((float)bx + 5, (float)yb + 20, (float)bx + 10, (float)yb + 25, 2.4f, C_BG, 256);
            tfd_line((float)bx + 10, (float)yb + 25, (float)bx + 17, (float)yb + 14, 2.4f, C_BG, 256);
        }
        text_s(&KF_NAME, s_he ? 80 : 42, s_he ? x1 - 42 : x1 - 80, y + rh / 2 + 6, HF_PLACES[i].name[s_he],
               on ? C_TEXT : C_DIM);
        char t[24];
        const int sh = HF_PLACES[i].shelter;
        if (sh) {
            snprintf(t, sizeof t, TX(T_SEC), sh);
        } else {
            snprintf(t, sizeof t, "%s", TX(T_AT_ONCE));
        }
        if (s_he) {
            tfd_text_l(&KF_LABEL, 12, y + rh / 2 + 5, t, C_FAINT, 64);
        } else {
            tfd_text_r(&KF_LABEL, x1 - 12, y + rh / 2 + 5, t, C_FAINT, 64);
        }
        hit_in(0, y, x1, rh - 1, H_PLACE, i, y0, y1);
    }
    rl_ox = 0;
    tfd_noclip();
    list_limit(n, rh, y0, y1);
    char t[48];
    snprintf(t, sizeof t, TX(T_CHOSEN), s_cfg.n, OREF_PLACES);
    top_bar(HF_AREAS[s_area].name[s_he], t);
    const btn_t b[2] = {{TX(T_ALL), C_BTN, C_TEXT, H_ALL}, {TX(T_CLEAR), C_BTN, C_TEXT, H_CLEAR}};
    side_buttons(b, 2, s_top_h + 4);
}
static const char *live_place(int i)
{
    return oref_place(&s_live, i);
}
static void draw_now(void)
{
    const bool rd = gfx_round();  // (the round frame: rows of 46 px that follow the chord to the bottom of the circle)
    const int y0 = s_top_h + 1, y1 = rd ? gfx_h * 92 / 100 : s_H, rh = rd ? 46 : 34, sc = (int)s_scroll;
    int x1 = rd ? gfx_w : s_W;
    tfd_clip(0, y0, x1, y1);
    for (int r = 0; r < s_live.n; r++) {
        const int y = y0 + r * rh - sc;
        if (y + rh < y0 || y > y1) {
            continue;
        }
        if (rd) {
            row_org(y, rh, y0, y1, &x1);
        }
        const char *he = live_place(r);
        const int i = place_of(he);
        const bool mine = oref_cfg_find(&s_cfg, he) >= 0;
        tfd_rect(0, y, x1, rh - 1, mine ? rgb(70, 16, 16) : r & 1 ? C_ROW : C_BG, 256);
        text_s(&KF_NAME, 14, x1 - 160, y + rh / 2 + 6, place_name(he), mine ? C_TEXT : C_DIM);
        if (i >= 0) {
            if (s_he) {
                tfd_text_l(&KF_LABEL, 14, y + rh / 2 + 5, HF_AREAS[HF_PLACES[i].area].name[1], C_FAINT, 140);
            } else {
                tfd_text_r(&KF_LABEL, x1 - 14, y + rh / 2 + 5, HF_AREAS[HF_PLACES[i].area].name[0], C_FAINT, 140);
            }
        }
    }
    rl_ox = 0;
    x1 = rd ? gfx_w : s_W;
    if (!s_live.n) {
        tfd_text_c(&KF_NAME, x1 / 2, (y0 + y1) / 2, TX(T_NOW_QUIET), C_DIM, x1 - 20);
    }
    tfd_noclip();
    list_limit(s_live.n, rh, y0, y1);
    top_bar(TX(T_NOW_LIST), s_live.title);
}

// ---------------------------------------------------------------- ALERT
static void draw_alert(void)
{
    const bool rd = gfx_round();  // (the round frame: the lines in the middle of the circle, as wide as its chord)
    const int x0 = rd ? gfx_w * 12 / 100 : 12, x1 = rd ? gfx_w - x0 : cx1() - 12, w = x1 - x0;
    const int dy = rd ? gfx_h * 18 / 100 : 0;  // (the round frame: the lines lower, under the top of the circle)
    const int64_t el = time(NULL) - s_last.time;
    // the colour: an alert pulses (a triangle wave, no sinf), an update is amber, the end green
    int k = (int)(s_now % 1200);
    k = k < 600 ? k : 1200 - k;
    const uint16_t bg = s_last.kind == OREF_END      ? rgb(0, 96, 56)
                        : s_last.kind == OREF_UPDATE ? rgb(150, 92, 0)
                                                     : (el < 600 ? rgb(120 + k * 60 / 600, 0, 0) : rgb(90, 0, 0));
    if (gfx_round()) {
        gfx_fill(bg);  // (the round frame: the whole circle)
    }
    tfd_rect(0, 0, s_W, s_H, bg, 256);
    char t[200], tm[16];
    time_text(s_last.time, tm, sizeof tm);
    const char *head = s_last.test                  ? TX(T_TESTALERT)
                       : s_last.kind == OREF_END    ? TX(T_END)
                       : s_last.kind == OREF_UPDATE ? TX(T_UPDATE)
                                                    : TX(T_ALERT);
    snprintf(t, sizeof t, "%s  %s", head, tm);
    if (rd) {
        tfd_text_c(&KF_BIG, gfx_w / 2, gfx_h * 17 / 100, t, C_TEXT, 2 * rl_half(gfx_h * 12 / 100, 16));
    } else {
        text_s(&KF_NAME, x0, x1, s_narrow ? 24 : 22, t, C_TEXT);
    }
    char pl[200];
    places_line(pl, sizeof pl, last_place, s_last.n);
    if (s_last.kind == OREF_ALERT) {
        const int64_t rem = s_last.shelter - el;
        if (rem > 0) {
            snprintf(t, sizeof t, "%d:%02d", (int)(rem / 60), (int)(rem % 60));
            tfd_text_c(&KF_TITLE, x0 + w / 2, (s_narrow ? 82 : 70) + dy, t, C_TEXT, w);
            tfd_text_c(tfd_pick(&KF_BIG, &KF_NAME, TX(T_GO_IN), w), x0 + w / 2, (s_narrow ? 114 : 100) + dy,
                       TX(T_GO_IN), C_TEXT, w);
        } else {
            tfd_text_c(tfd_pick(&KF_BIG, &KF_NAME, TX(T_STAY), w), x0 + w / 2, (s_narrow ? 70 : 58) + dy, TX(T_STAY),
                       C_TEXT, w);
            const int64_t s = el < 0 ? 0 : el;
            snprintf(t, sizeof t, "%d:%02d", (int)(s / 60), (int)(s % 60));
            tfd_text_c(&KF_TITLE, x0 + w / 2, (s_narrow ? 112 : 98) + dy, t, rgb(255, 210, 210), w);
        }
    } else {
        const char *big = s_last.kind == OREF_END ? TX(T_END) : s_last.title;
        const kfont_t *f = ui_text_w(&KF_BIG, big) <= w ? &KF_BIG : &KF_NAME;
        text_c2(f, x0 + w / 2, (s_narrow ? 82 : 70) + dy, big, C_TEXT, w, f->line + 2);
    }
    if (rd) {  // (the round frame: the places in up to two lines, KF_TEXT at the least)
        text_c2(&KF_NAME, x0 + w / 2, 144 + dy + 12, pl, C_TEXT, w, 24);
    } else {
        tfd_text_c(tfd_pick(&KF_NAME, &KF_LABEL, pl, w), x0 + w / 2, s_narrow ? 144 : 126, pl, C_TEXT, w);
    }
    if (!s_last.test && s_last.kind == OREF_ALERT) {  // (an update and the end: the title is the big line)
        snprintf(t, sizeof t, "%.95s%s%.95s", s_last.title, s_last.desc[0] ? " - " : "", s_last.desc);
        if (ui_text_w(&KF_LABEL, t) > w && s_last.desc[0]) {
            strlcpy(t, s_last.desc, sizeof t);  // (no room: the desc)
        }
        tfd_text_c(&KF_LABEL, x0 + w / 2, (s_narrow ? 168 : 150) + dy + (rd ? 30 : 0), t, rgb(255, 225, 225),
                   rd ? 2 * rl_half(168 + dy + 30, 20) : w);
    }
    const bool siren = siren_may_run();
    const btn_t b[2] = {
            {TX(siren ? T_STOP_SIREN : T_SIREN_OFF), siren ? C_TEXT : rgb(0, 0, 0), siren ? C_RED : C_DIM,
             siren ? H_STOP : H_CLOSE},
            {TX(T_CLOSE), C_BTN, C_TEXT, H_CLOSE},
    };
    if (s_last.kind == OREF_ALERT) {
        side_buttons(b, 2, 4);
    } else {
        side_buttons(b + 1, 1, 4);
    }
}

static void render(int64_t now)
{
    (void)now;
    layout();
    tfd_screen();
    tfd_noclip();
    s_nhit = 0;
    if (gfx_round()) {  // (the round frame: the background of the whole circle)
        gfx_fill(C_BG);
    }
    tfd_rect(0, 0, s_W, s_H, C_BG, 256);
    switch (s_scr) {
    case SC_AREAS:
        draw_areas();
        break;
    case SC_PLACES:
        draw_places();
        break;
    case SC_NOW:
        draw_now();
        break;
    case SC_ALERT:
        draw_alert();
        break;
    default:
        draw_home();
        break;
    }
    toast_draw();
}

// ---------------------------------------------------------------- the menu icon
#include "rndlay/rl_origin_end.h"  // (the menu icon draws at its own points)
#include "tficon/tficon.h"
// the menu icon: an alarm siren: its light turns round (a beam to one side, then to the other) and the sound goes out
static void icon(int x, int y, int s)
{
    tfi_begin(x, y, s);
    tfi_store();
    tfi_box_t b = tfi_tile(x, y, s, tfi_hex(0xff6060), tfi_hex(0x9b0000));
    float u = s / 100.0f, ph = tfi_ph(1);
    float cx = x + 50 * u, cy = y + 58 * u, ang = ph * 6.2831853f, sd = fcos(ang), fr = fsin(ang);
    // the beam (to the side where the lamp looks now; behind the dome when it looks away)
    tfd_clip(b.x, b.y, b.x + b.w, b.y + b.h);
    if (fr > -0.2f) {
        float dir = sd >= 0 ? 1.0f : -1.0f, ln = 38 * u * (sd < 0 ? -sd : sd);
        float bm[6] = {cx, cy - 6 * u, cx + dir * ln, cy - 20 * u, cx + dir * ln, cy + 8 * u};
        tfi_convex(bm, 3, tfi_hex(0xfff3a0), tfi_qa((int)(210 * (fr + 0.2f) / 1.2f), 3));
    }
    // the sound
    float q = ph;
    int qa = tfi_qa((int)(256 * (1 - q)), 3);
    tfi_arc(cx, cy - 6 * u, (24 + q * 12) * u, 3 * u, -0.6f, 0.6f, rgb(255, 255, 255), qa);
    tfi_arc(cx, cy - 6 * u, (24 + q * 12) * u, 3 * u, 2.54f, 3.74f, rgb(255, 255, 255), qa);
    tfd_clip(x, y, x + s, y + s);
    // the dome: a half disc on the base; the bright spot moves with the lamp
    tfi_drop(x + (int)(28 * u), y + (int)(66 * u), (int)(44 * u), (int)(13 * u), (int)(4 * u), (int)(3 * u), 90);
    tfd_clip(x, y, x + s, (int)(cy + 8 * u));
    tfi_disc(cx, cy + 8 * u, 18 * u, tfi_hex(0xff8a7a), tfi_hex(0xc00010), 256);
    tfi_disc(cx + sd * 8 * u, cy - 3 * u, 6 * u, tfi_hex(0xffe0d0), tfi_hex(0xffe0d0), fr > 0 ? 200 : 110);
    tfd_clip(x, y, x + s, y + s);
    tfi_rbox(x + (int)(28 * u), y + (int)(66 * u), (int)(44 * u), (int)(13 * u), (int)(4 * u), tfi_hex(0x5a5f70),
             tfi_hex(0x262a34), 256);
    tfi_spark(cx - 7 * u, cy - 3 * u, 2.6f * u, 160);
    tfi_end();
}
