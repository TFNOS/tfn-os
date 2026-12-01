// RECIPES (מתכונים, UTIL): the Israeli kitchen in Hebrew: 34 dishes of intermediate and advanced level from its
// sources (Moroccan, Iraqi, Kurdish, Yemenite, Persian, Tunisian, Libyan, Ashkenazi, Arab, Balkan, modern Tel Aviv),
// for the two times of a cook: THE SHOP (one list for many dishes, for N people, grouped by the area of the shop, a tap
// marks an item and the mark stays) and THE COOK (the board stands next to the cook: big text, one tap anywhere = the
// next step, a long press = back, the screen stays on, a timer in a step rings also when the screen is off: the alarm
// service of the system). The index: by kind or by kitchen, the favourites, a search by Hebrew letters.
// The pictures (free-licence photos of each dish and of each technique) are in a data pack on the SD card (RC_DIR);
// with no card the app says so and works with no pictures. Layouts: the 3.49 bar (and a portrait cook view), the
// 320 x 240 frame (CoreS3), the Tab5 tablet, the round panel (466 on the 1.75C, 412 on the Watcher). Hebrew only.
// The tools: apps/recipes/tools (README.md). MANUAL.md "RECIPES".
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "miniz.h"
#include "tfn/alarm.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/gfx.h"
#include "tfn/input.h"
#include "tfn/kfont.h"
#include "tfn/settings.h"
#include "tfn/storage.h"
#include "tfn/sysui.h"
#include "tfn/uikit.h"
#include "jingle/jingle.h"
#include "kscroll/kscroll.h"
#include "tfsfx/tfsfx.h"
#include "rc_data.h"
#include "rc_font.h"
#include "rc_sfx.h"
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

#define TAG "recipes"

// ---------------------------------------------------------------- the screens and the layouts
enum {
    S_TITLE,
    S_HOME,
    S_DISH,
    S_INGS,
    S_COOK,
    S_SHOP,
    S_LIST,
    S_SEARCH,
    S_CREDITS
};
enum {
    LY_BAR,   // the 3.49: 640 x 172
    LY_TALL,  // the 3.49 turned: 172 x 640 (the portrait cook view)
    LY_BOX,   // 320 x 240 (CoreS3)
    LY_TAB,   // the Tab5: 640 x 360
    LY_ROUND  // the round panel: the title and the keys on the caps, the content in the wide middle band
};
// a size of the round layout of 466 for the frame now (412 on the Watcher)
#define RK(v) ((v) * gfx_w / 466)
static int s_st, s_ly;
static orient_t s_orient0;  // the view of the board at the open of the app
static int s_dish;          // the dish of the dish page and of the cook mode
static int64_t s_last, s_now, s_fade_t0, s_touch_t;
static bool s_sound = true;
static bool s_dirty_save;
static int64_t s_save_due;

static int ly_now(void)
{
    if (gfx_round()) {
        return LY_ROUND;
    }
    if (BOARD_UI_TABLET) {
        return LY_TAB;
    }
    if (gfx_w > gfx_h && gfx_h < 200) {
        return LY_BAR;
    }
    if (gfx_h > gfx_w * 2) {
        return LY_TALL;
    }
    return LY_BOX;
}

// ---------------------------------------------------------------- the sound effects (MP3 in rc_sfx.c)
enum {
    FX_TAP,
    FX_CHECK,
    FX_PAGE,
    FX_DING,
    FX_DONE,
    FX_N
};
static const char *const FXN[FX_N] = {"tap", "ok", "whoosh", "sparkle", "win"};
static void fx(int id, int vol)
{
    if (s_sound) {
        tfsfx_play_var(id, vol, 0.03f);
    }
}
// the opening: a short warm tune of its own (a darbuka-like pulse and an oud-like line)
static const tune_note_t RC_OPEN[] = {
        JN(0, 120, J_D4, W_TRI, 30),   JN(130, 120, J_F4, W_TRI, 30), JN(260, 120, J_G4, W_TRI, 30),
        JN(390, 180, J_A4, W_TRI, 32), JN(600, 120, J_G4, W_TRI, 28), JN(730, 460, J_D5, JHOLD(W_TRI), 28),
        JN(0, 90, J_D3, W_SINE, 40),   JN(390, 90, J_D3, W_SINE, 36), JN(730, 500, J_A3, JHOLD(W_SINE), 30),
};

// ---------------------------------------------------------------- the save (favourites, the shop list, the marks,
// the last place)
#define SAVE_FILE  "/data/recipes_save.bin"
#define SAVE_MAGIC 0x52435031u
#define LIST_MAX   10
typedef struct {
    uint32_t magic;
    uint8_t fav[8];          // a bit for each dish
    uint8_t marks[32];       // a bit for each shop item (RC_ING): in the basket
    uint8_t serves[64];      // the people of each dish (0 = its base)
    uint8_t nlist;           // the dishes of the shop list
    uint8_t list[LIST_MAX];  // their indices
    uint8_t group;           // the index: 0 by kind, 1 by kitchen
    int8_t cook_dish;        // the last cook: the dish (-1 = none) and its step (-1 = the ingredients page)
    int8_t cook_step;
    uint8_t text_big;  // the cook text: 0 big, 1 bigger
    uint8_t tall;      // the 3.49 cook view: 0 landscape, 1 portrait
    uint8_t pad[3];
} save_t;
static save_t S;

static void save_now(void)
{
    S.magic = SAVE_MAGIC;
    if (!storage_write(SAVE_FILE, &S, sizeof S)) {
        ESP_LOGW(TAG, "save failed");
    }
    s_dirty_save = false;
}
static void save_soon(void)
{
    s_dirty_save = true;
    s_save_due = s_now + 2500;
}
static void save_load(void)
{
    size_t n = 0;
    memset(&S, 0, sizeof S);
    if (!storage_read(SAVE_FILE, &S, sizeof S, &n) || n != sizeof S || S.magic != SAVE_MAGIC) {
        memset(&S, 0, sizeof S);
        S.cook_dish = -1;
    }
    if (S.nlist > LIST_MAX) {
        S.nlist = 0;
    }
    for (int i = 0; i < S.nlist; i++) {
        if (S.list[i] >= RC_NDISH) {
            S.nlist = 0;
        }
    }
    if (S.cook_dish >= RC_NDISH) {
        S.cook_dish = -1;
    }
}
static inline bool bit_get(const uint8_t *b, int i)
{
    return (b[i >> 3] >> (i & 7)) & 1;
}
static inline void bit_put(uint8_t *b, int i, bool on)
{
    if (on) {
        b[i >> 3] |= (uint8_t)(1 << (i & 7));
    } else {
        b[i >> 3] &= (uint8_t)~(1 << (i & 7));
    }
}
static int serves_of(int d)
{
    return S.serves[d] ? S.serves[d] : RC_DISH[d].serves;
}
static int list_find(int d)
{
    for (int i = 0; i < S.nlist; i++) {
        if (S.list[i] == d) {
            return i;
        }
    }
    return -1;
}

// ---------------------------------------------------------------- the amounts
// a number with the nearest kitchen fraction ("1½", "¾", "2⅓")
static void fmt_num(char *b, int n, float q, bool frac_ok)
{
    if (!frac_ok || q >= 10) {
        const float r = q >= 10 ? (float)(int)(q + 0.5f) : (float)(int)(q * 10 + 0.5f) / 10;
        if (r == (float)(int)r) {
            snprintf(b, (size_t)n, "%d", (int)r);
        } else {
            snprintf(b, (size_t)n, "%.1f", (double)r);
        }
        return;
    }
    static const struct {
        float v;
        const char *s;
    } F[] = {{0.0f, ""}, {0.25f, "¼"}, {1.0f / 3, "⅓"}, {0.5f, "½"}, {2.0f / 3, "⅔"}, {0.75f, "¾"}, {1.0f, ""}};
    int whole = (int)q;
    const float fr = q - (float)whole;
    int best = 0;
    float bd = 9;
    for (int i = 0; i < 7; i++) {
        const float d = fr > F[i].v ? fr - F[i].v : F[i].v - fr;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    if (best == 6) {
        whole++;
        best = 0;
    }
    if (whole == 0 && best == 0) {
        best = 1;  // (never "0": a small amount is a quarter)
    }
    if (whole) {
        snprintf(b, (size_t)n, "%d%s", whole, F[best].s);
    } else {
        snprintf(b, (size_t)n, "%s", F[best].s);
    }
}
// an amount with its unit ("2 כפות", "450 גרם", "1.2 ק"ג", "½ צרור"); "" for RC_U_TASTE
static void fmt_amount(char *b, int n, float q, int unit)
{
    char num[16];
    if (unit == RC_U_TASTE || q < 0) {
        snprintf(b, (size_t)n, "לפי הטעם");
        return;
    }
    if (unit == RC_U_G && q >= 1000) {
        q /= 1000;
        unit = RC_U_KG;
    }
    if (unit == RC_U_ML && q >= 1000) {
        q /= 1000;
        unit = RC_U_L;
    }
    if (unit == RC_U_G || unit == RC_U_ML) {
        const int step = q >= 200 ? 10 : q >= 30 ? 5 : 1;
        const int v = ((int)(q + step / 2.0f) / step) * step;
        snprintf(num, sizeof num, "%d", v < 1 ? 1 : v);
    } else if (unit == RC_U_KG || unit == RC_U_L) {
        fmt_num(num, sizeof num, q,
                q < 1 || q - (int)q < 0.01f || ((q - (int)q) > 0.24f && (q - (int)q) < 0.26f) ||
                        ((q - (int)q) > 0.49f && (q - (int)q) < 0.51f));
    } else {
        fmt_num(num, sizeof num, q, true);
    }
    const bool one = q <= 1.01f;
    const char *u = one ? RC_UNIT[unit].sg : RC_UNIT[unit].pl;
    snprintf(b, (size_t)n, "%s%s%s", num, *u ? " " : "", u);
}
// the amount of an ingredient of a dish for the people of the dish now
static void di_amount(char *b, int n, int d, const rc_di_t *di)
{
    const float k = (float)serves_of(d) / (float)RC_DISH[d].serves;
    fmt_amount(b, n, di->qty < 0 ? -1 : di->qty * k, di->unit);
}

// ---------------------------------------------------------------- the shop list (all dishes of the list, joined)
#define ROWS_MAX 200
typedef struct {
    uint16_t ing;
    uint8_t unit;  // RC_U_G for g and kg, RC_U_ML for ml and l
    float qty;     // < 0: no amount (to taste)
} row_t;
static row_t s_row[ROWS_MAX];
static int s_nrow;
static int s_row_done;  // the rows in the basket
static void list_build(void)
{
    s_nrow = 0;
    for (int li = 0; li < S.nlist; li++) {
        const int d = S.list[li];
        const float k = (float)serves_of(d) / (float)RC_DISH[d].serves;
        for (int i = 0; i < RC_DISH[d].ni; i++) {
            const rc_di_t *di = &RC_DI[RC_DISH[d].i0 + i];
            if (RC_ING[di->ing].area == RC_AREA_NONE) {
                continue;
            }
            int u = di->unit;
            float q = di->qty < 0 ? -1 : di->qty * k;
            if (u == RC_U_KG && q >= 0) {
                q *= 1000;
                u = RC_U_G;
            }
            if (u == RC_U_L && q >= 0) {
                q *= 1000;
                u = RC_U_ML;
            }
            int r = 0;
            for (; r < s_nrow; r++) {
                if (s_row[r].ing == di->ing &&
                    (s_row[r].unit == u || (u == RC_U_TASTE) || s_row[r].unit == RC_U_TASTE)) {
                    break;
                }
            }
            if (r < s_nrow) {
                if (s_row[r].unit == RC_U_TASTE && u != RC_U_TASTE) {
                    s_row[r].unit = (uint8_t)u;  // an amount wins over "to taste"
                    s_row[r].qty = q;
                } else if (u != RC_U_TASTE && s_row[r].qty >= 0) {
                    s_row[r].qty += q;
                }
                continue;
            }
            if (s_nrow < ROWS_MAX) {
                s_row[s_nrow].ing = di->ing;
                s_row[s_nrow].unit = (uint8_t)u;
                s_row[s_nrow].qty = q;
                s_nrow++;
            }
        }
    }
    // the order of the shop: RC_ING is in the order of the areas already
    for (int i = 1; i < s_nrow; i++) {
        row_t t = s_row[i];
        int j = i - 1;
        while (j >= 0 && s_row[j].ing > t.ing) {
            s_row[j + 1] = s_row[j];
            j--;
        }
        s_row[j + 1] = t;
    }
    s_row_done = 0;
    for (int i = 0; i < s_nrow; i++) {
        s_row_done += bit_get(S.marks, s_row[i].ing);
    }
}
static void list_add(int d)
{
    if (list_find(d) >= 0 || S.nlist >= LIST_MAX) {
        return;
    }
    S.list[S.nlist++] = (uint8_t)d;
    save_soon();
}
static void list_remove(int d)
{
    const int i = list_find(d);
    if (i < 0) {
        return;
    }
    memmove(S.list + i, S.list + i + 1, (size_t)(S.nlist - i - 1));
    S.nlist--;
    save_soon();
}

#include "rc_text.inc"
#include "rc_pic.inc"
#include "rc_ui.inc"

static void go(int st);
static void fade_start(void)
{
    s_fade_t0 = s_now;
}

#include "rc_timer.inc"
#include "rc_title.inc"
#include "rc_home.inc"
#include "rc_dish.inc"
#include "rc_cook.inc"
#include "rc_shop.inc"
#include "rc_search.inc"
#include "rc_credits.inc"

static void go(int st)
{
    if (s_st == S_COOK && st != S_COOK) {
        cook_leave();
    }
    s_st = st;
    fade_start();
    switch (st) {
    case S_TITLE:
        title_enter();
        break;
    case S_HOME:
        home_enter();
        break;
    case S_DISH:
        dish_enter();
        break;
    case S_INGS:
        ings_enter();
        break;
    case S_COOK:
        cook_enter();
        break;
    case S_SHOP:
        shop_enter();
        break;
    case S_LIST:
        listp_enter();
        break;
    case S_SEARCH:
        search_enter();
        break;
    case S_CREDITS:
        credits_enter();
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- the panel of the system
static const char *const ONOFF[] = {"ON", "פועל", "OFF", "כבוי"};
static const char *const HEB[] = {"HEBREW", "עברית", "HEBREW", "עברית"};
static const char *const VIEWS[] = {"WIDE", "שוכב", "TALL", "עומד"};
static const char *const SIZES[] = {"BIG", "גדול", "BIGGER", "ענק"};
enum {
    MI_LANG,
    MI_SOUND,
    MI_VIEW,
    MI_SIZE,
    MI_HOME
};
static const pitem_t ITEMS[] = {
        // (a hidden LANGUAGE item: it tells the panel to speak Hebrew; the app is Hebrew only)
        {PI_PICK, MI_LANG, 2, 0, {"LANGUAGE", "שפה"}, HEB, "recipes_he"},
        {PI_PICK, MI_SOUND, 2, 0, {"SOUND", "צלילים"}, ONOFF, "recipes_snd"},
        {PI_PICK, MI_VIEW, 2, 0, {"COOK VIEW", "מסך בישול"}, VIEWS, NULL},
        {PI_PICK, MI_SIZE, 2, 0, {"COOK TEXT", "טקסט בישול"}, SIZES, NULL},
        {PI_ACT, MI_HOME, 0, 0, {"ALL RECIPES", "כל המתכונים"}, NULL, NULL},
};
static bool item_shown(int id)
{
    if (id == MI_LANG) {
        return false;
    }
    if (id == MI_VIEW) {
        return BOARD_BAR_SCREEN;
    }
    if (id == MI_HOME) {
        return s_st != S_HOME;
    }
    return true;
}
static int item_get(int id)
{
    if (id == MI_VIEW) {
        return S.tall;
    }
    if (id == MI_SIZE) {
        return S.text_big;
    }
    return 0;
}
static void item_set(int id, int v)
{
    if (id == MI_SOUND) {
        s_sound = v == 0;
    } else if (id == MI_VIEW) {
        S.tall = (uint8_t)v;
        save_soon();
        if (s_st == S_COOK) {
            cook_view();
        }
    } else if (id == MI_SIZE) {
        S.text_big = (uint8_t)v;
        save_soon();
    } else if (id == MI_HOME) {
        go(S_HOME);
    }
}
static const pitems_t PANEL = {ITEMS, 5, item_shown, item_get, item_set, NULL, NULL};

// ---------------------------------------------------------------- the app
static void enter(int64_t now)
{
    s_last = s_now = s_touch_t = now;
    s_orient0 = gfx_orient();
    s_sound = store_get("recipes_snd", 0) == 0;
    save_load();
    sysui_panel_items(&PANEL);
    tfsfx_load_mem(RC_SFX_DATA, RC_SFX_LEN, FXN, FX_N < RC_SFX_N ? FX_N : RC_SFX_N, 40);
    s_pack = pack_check();
    clip_all();
    pic_start();
    tm_load();
    s_ly = ly_now();
    if (s_sound) {
        audio_tune(RC_OPEN, (int)(sizeof RC_OPEN / sizeof RC_OPEN[0]));
    }
    s_st = S_TITLE;
    go(S_TITLE);
    ESP_LOGI(TAG, "open: %d dishes, pack %s, layout %d", RC_NDISH, s_pack ? "yes" : "NO", s_ly);
}
static void leave(void)
{
    if (s_st == S_COOK) {
        cook_leave();
    }
    tm_save();
    save_now();
    pic_stop();
    icons_free();
    tfsfx_free();
    if (gfx_orient() != s_orient0) {
        gfx_set_orient(s_orient0);
    }
}

static void input(const input_event_t *ev)
{
    s_touch_t = ev->t_ms;
    if (ev->kind == IN_DOWN || ev->kind == IN_MOVE) {
        s_fdown = true;
        s_fx = ev->x;
        s_fy = ev->y;
    } else if (ev->kind == IN_UP) {
        s_fdown = false;
    }
    if (tm_input(ev)) {
        return;  // a timer that rings takes the touch
    }
    switch (s_st) {
    case S_TITLE:
        title_input(ev);
        break;
    case S_HOME:
        home_input(ev);
        break;
    case S_DISH:
        dish_input(ev);
        break;
    case S_INGS:
        ings_input(ev);
        break;
    case S_COOK:
        cook_input(ev);
        break;
    case S_SHOP:
        shop_input(ev);
        break;
    case S_LIST:
        listp_input(ev);
        break;
    case S_SEARCH:
        search_input(ev);
        break;
    case S_CREDITS:
        credits_input(ev);
        break;
    default:
        break;
    }
    if (ev->kind == IN_TAP || ev->kind == IN_UP) {
        s_fx = s_fy = -1000;
    }
}

// the screen moves (a scroll, a fade, a timer, a picture that comes): else the app rests between frames
static bool moving(void)
{
    if (s_now - s_fade_t0 < 400 || s_fdown || tm_busy()) {
        return true;
    }
    for (int i = 0; i < PIC_N; i++) {
        if (s_pic[i].st == PIC_WAIT || s_pic[i].st == PIC_LOAD) {
            return true;
        }
    }
    switch (s_st) {
    case S_TITLE:
        return true;
    case S_HOME:
        return home_moving();
    case S_COOK:
        return cook_moving();
    case S_SHOP:
        return shop_moving();
    case S_DISH:
    case S_INGS:
        return dish_moving();
    case S_SEARCH:
        return search_moving();
    case S_CREDITS:
        return ks_moving(&s_cks);
    default:
        return false;
    }
}
static void update(int64_t now)
{
    s_last = s_now;
    s_now = now;
    s_frame++;
    if (app_key_presses() > 0 && s_st == S_COOK) {
        cook_next();
    }
    tm_update(now);
    switch (s_st) {
    case S_TITLE:
        title_update(now);
        break;
    case S_HOME:
        home_update(now);
        break;
    case S_COOK:
        cook_update(now);
        break;
    case S_SHOP:
    case S_LIST:
        shop_update(now);
        break;
    case S_DISH:
    case S_INGS:
        dish_update(now);
        break;
    case S_SEARCH:
        search_update(now);
        break;
    case S_CREDITS:
        credits_update(now);
        break;
    default:
        break;
    }
    if (s_dirty_save && now >= s_save_due) {
        save_now();
    }
#ifdef ESP_PLATFORM
    if (!moving() && now - s_touch_t > 3000) {
        vTaskDelay(pdMS_TO_TICKS(120));  // a still screen: about 7 frames a second
    }
#endif
}
static void render(int64_t now)
{
    s_ly = ly_now();
    clip_all();
#ifdef RC_PROBE
    s_ntgt = 0;
#endif
    switch (s_st) {
    case S_TITLE:
        title_render(now);
        break;
    case S_HOME:
        home_render(now);
        break;
    case S_DISH:
        dish_render(now);
        break;
    case S_INGS:
        ings_render(now);
        break;
    case S_COOK:
        cook_render(now);
        break;
    case S_SHOP:
        shop_render(now);
        break;
    case S_LIST:
        listp_render(now);
        break;
    case S_SEARCH:
        search_render(now);
        break;
    case S_CREDITS:
        credits_render(now);
        break;
    default:
        gfx_fill(C_BG);
        break;
    }
    tm_render(now);
    // the fade in of a new screen (0.18 s)
    const int64_t ft = now - s_fade_t0;
    if (ft >= 0 && ft < 180) {
        clip_all();
        shade_rect(0, 0, gfx_w, gfx_h, C_BG, 32 - (int)(ft * 32 / 180));
    }
}

static bool keep_on(void)
{
    return s_st == S_COOK;  // the board stands next to the cook
}
static bool awake(void)
{
    return s_st == S_SHOP || tm_busy();
}

// ---------------------------------------------------------------- the icon: a pot with steam and a herb leaf
static void draw_icon(int x, int y, int s)
{
    const float t = icon_time();
    gfx_fill_rect(x, y, s, s, rgb(46, 30, 24));
    for (int k = 0; k < s / 2; k++) {
        gfx_fill_rect(x, y + k * 2, s, 2, rgb((uint8_t)(70 - k * 30 / s), (uint8_t)(42 - k * 18 / s), 30));
    }
    // the steam: three soft waves that rise (a period of 2 s)
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 8; j++) {
            float ph = fmodf(t * 0.5f + j / 8.0f, 1.0f);
            const int sx = x + s * (34 + i * 16) / 100 + (int)(fsin(ph * 6.28f * 2 + i) * s / 24);
            const int sy = y + s * 44 / 100 - (int)(ph * s * 0.34f);
            const int a = (int)((1 - ph) * 180);
            gfx_fill_circle(sx, sy, s / 26 + 1,
                            rgb((uint8_t)(120 + a / 2), (uint8_t)(110 + a / 2), (uint8_t)(100 + a / 2)));
        }
    }
    // the pot
    gfx_fill_ellipse(x + s / 2, y + s * 86 / 100, s * 36 / 100, s / 16, rgb(20, 12, 10));
    gfx_fill_rect(x + s * 18 / 100, y + s * 52 / 100, s * 64 / 100, s * 30 / 100, rgb(214, 86, 52));
    gfx_fill_ellipse(x + s / 2, y + s * 82 / 100, s * 32 / 100, s / 14, rgb(184, 66, 40));
    gfx_fill_rect(x + s * 18 / 100, y + s * 52 / 100, s * 64 / 100, s / 16, rgb(240, 130, 80));
    gfx_fill_rect(x + s * 10 / 100, y + s * 56 / 100, s * 10 / 100, s / 22, rgb(150, 56, 36));
    gfx_fill_rect(x + s * 80 / 100, y + s * 56 / 100, s * 10 / 100, s / 22, rgb(150, 56, 36));
    gfx_fill_ellipse(x + s / 2, y + s * 52 / 100, s * 33 / 100, s / 18, rgb(250, 190, 90));
    // a leaf of herbs on the rim
    gfx_fill_ellipse(x + s * 64 / 100, y + s * 50 / 100, s / 10, s / 22, rgb(110, 176, 80));
}

const app_t app_recipes = {
        .name = "RECIPES",
        .landscape = true,
        .enter = enter,
        .leave = leave,
        .input = input,
        .update = update,
        .render = render,
        .draw_icon = draw_icon,
        .awake = awake,
        .keep_on = keep_on,
        .round = APP_ROUND_HI,
        .key = true,
};
