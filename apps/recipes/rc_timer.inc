// RECIPES: the timers of the steps. A timer runs in the app (its count on the screen, its ring while the app is open)
// and also in the alarm service of the system (timer_set, alarm.h): that copy ends 2 s later, so it rings only when the
// app could not (the app is closed, another app is open, or the screen is off): then CLOCK rings with the name of the
// dish. When the app rings first, it frees its copy in the service. Included by app_recipes.c.
#define TM_N     3
#define TM_SPARE 2000  // ms: the copy in the service ends this much later
typedef struct {
    bool on;
    bool ring;
    int8_t slot;  // the timer of the service (-1 = none)
    uint8_t dish, step;
    uint32_t len_s;
    int64_t end;  // ms (esp_timer)
    int64_t ring_t0, ding_t;
} tm_t;
static tm_t s_tm[TM_N];

static void tm_label(char *b, int n, int d, int step)
{
    char t[48];
    snprintf(t, sizeof t, "%s %d", RC_DISH[d].name, step + 1);
    // cut at a whole UTF-8 letter
    int k = (int)strlen(t);
    while (k > n - 1) {
        k--;
        while (k > 0 && ((uint8_t)t[k] & 0xC0) == 0x80) {
            k--;
        }
    }
    memcpy(b, t, (size_t)k);
    b[k] = 0;
}
static void svc_free(int slot)
{
    if (slot < 0 || slot >= TIMER_MAX) {
        return;
    }
    ctimer_t all[TIMER_MAX];
    timer_get(all, TIMER_MAX);
    if (all[slot].state == TIMER_RUN || all[slot].state == TIMER_PAUSE) {
        memset(&all[slot], 0, sizeof all[slot]);
        timer_set(all, TIMER_MAX);
    }
}
static int tm_find(int d, int step)
{
    for (int i = 0; i < TM_N; i++) {
        if (s_tm[i].on && s_tm[i].dish == d && s_tm[i].step == step) {
            return i;
        }
    }
    return -1;
}
static bool tm_start(int d, int step, int minutes)
{
    if (tm_find(d, step) >= 0 || minutes <= 0) {
        return false;
    }
    int k = 0;
    while (k < TM_N && s_tm[k].on) {
        k++;
    }
    if (k >= TM_N) {
        return false;
    }
    tm_t *t = &s_tm[k];
    memset(t, 0, sizeof *t);
    t->on = true;
    t->dish = (uint8_t)d;
    t->step = (uint8_t)step;
    t->len_s = (uint32_t)minutes * 60;
    t->end = s_now + (int64_t)t->len_s * 1000;
    t->slot = -1;
    ctimer_t all[TIMER_MAX];
    timer_get(all, TIMER_MAX);
    for (int i = 0; i < TIMER_MAX; i++) {
        if (all[i].state == TIMER_FREE || all[i].state == TIMER_DONE) {
            memset(&all[i], 0, sizeof all[i]);
            all[i].state = TIMER_RUN;
            all[i].sound = 0;
            all[i].vol = 80;
            all[i].len_s = t->len_s;
            all[i].end_ms = t->end + TM_SPARE;
            tm_label(all[i].label, sizeof all[i].label, d, step);
            if (timer_set(all, TIMER_MAX)) {
                t->slot = (int8_t)i;
            }
            break;
        }
    }
    ESP_LOGI(TAG, "timer %d min, dish %d step %d, service slot %d", minutes, d, step + 1, t->slot);
    return true;
}
static void tm_cancel(int i)
{
    svc_free(s_tm[i].slot);
    memset(&s_tm[i], 0, sizeof s_tm[i]);
}
static bool tm_ringing(void)
{
    for (int i = 0; i < TM_N; i++) {
        if (s_tm[i].ring) {
            return true;
        }
    }
    return false;
}
static bool tm_busy(void)
{
    for (int i = 0; i < TM_N; i++) {
        if (s_tm[i].ring || (s_tm[i].on && s_tm[i].end - s_now < 60000)) {
            return true;
        }
    }
    return false;
}
static int tm_count(void)
{
    int n = 0;
    for (int i = 0; i < TM_N; i++) {
        n += s_tm[i].on;
    }
    return n;
}
// the time left as "12:34" (or "1:02:03")
static void tm_fmt(char *b, int n, int64_t ms)
{
    int s = ms <= 0 ? 0 : (int)((ms + 999) / 1000);
    if (s >= 3600) {
        snprintf(b, (size_t)n, "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    } else {
        snprintf(b, (size_t)n, "%d:%02d", s / 60, s % 60);
    }
}

static void tm_update(int64_t now)
{
    for (int i = 0; i < TM_N; i++) {
        tm_t *t = &s_tm[i];
        if (!t->on) {
            continue;
        }
        if (!t->ring && now >= t->end) {
            t->ring = true;
            t->ring_t0 = now;
            t->ding_t = 0;
            svc_free(t->slot);
            t->slot = -1;
            app_screen_wake();
            ESP_LOGI(TAG, "timer of dish %d step %d rings", t->dish, t->step + 1);
        }
        if (t->ring) {
            if (now - t->ding_t >= 2500 && now - t->ring_t0 < 120000) {
                t->ding_t = now;
                alarm_preview(0, 80);  // (the alarm sound: also with the board muted)
            }
        }
    }
}
// a tap while a timer rings stops the ring (the tap does nothing else)
static bool tm_input(const input_event_t *ev)
{
    if (!tm_ringing()) {
        return false;
    }
    if (ev->kind == IN_TAP) {
        for (int i = 0; i < TM_N; i++) {
            if (s_tm[i].ring) {
                memset(&s_tm[i], 0, sizeof s_tm[i]);
            }
        }
        fx(FX_TAP, 60);
    }
    return true;
}
static void tm_render(int64_t now)
{
    clip_all();
    int ri = -1;
    for (int i = 0; i < TM_N; i++) {
        if (s_tm[i].ring) {
            ri = i;
        }
    }
    if (ri < 0) {
        return;
    }
    const tm_t *t = &s_tm[ri];
    // the whole screen: a dark veil, a box that pulses, the dish and the step
    shade_rect(0, 0, gfx_w, gfx_h, C_DARK, 22);
    const float p = 0.5f + 0.5f * fsin((float)(now - t->ring_t0) * 0.006f);
    const int bw = gfx_w < 400 ? gfx_w - 24 : gfx_w * 3 / 4, bh = gfx_h < 200 ? gfx_h - 20 : gfx_h * 3 / 5;
    const int x = (gfx_w - bw) / 2, y = (gfx_h - bh) / 2;
    rr(x - 4, y - 4, bw + 8, bh + 8, 26, ui_mix(C_RED, C_ACC, (int)(p * 255)));
    rr(x, y, bw, bh, 22, C_BG2);
    const kfont_t *big = gfx_h < 200 ? &RF_XL : &RF_H;
    icon(IC_TIMER, x + bw - 40, y + 40, 44, C_ACC);
    tx_line(big, x + bw - 74, y + 22 + big->asc * 2 / 3, "הזמן עבר", C_INK, 0);
    char b[64];
    snprintf(b, sizeof b, "%s · שלב %d", RC_DISH[t->dish].name, t->step + 1);
    tx_line_cut(&RF_L, x + bw - 24, y + bh / 2 + 16, b, C_ACC2, 0, bw - 48);
    tx_line(&RF_M, x + bw / 2, y + bh - 16, "נגיעה עוצרת את הצלצול", C_DIM, 1);
}

// the timers over a visit of the app: their service slots in the store (recipes_t<i>)
static void tm_save(void)
{
    for (int i = 0; i < TM_N; i++) {
        char k[16];
        snprintf(k, sizeof k, "recipes_t%d", i);
        const tm_t *t = &s_tm[i];
        const uint32_t v = t->on && !t->ring && t->slot >= 0 ? (1u << 24) | ((uint32_t)t->step << 16) |
                                                                       ((uint32_t)t->dish << 8) | (uint32_t)t->slot
                                                             : 0;
        if (store_get(k, 0) != v) {
            store_set(k, v);
        }
    }
}
static void tm_load(void)
{
    memset(s_tm, 0, sizeof s_tm);
    ctimer_t all[TIMER_MAX];
    timer_get(all, TIMER_MAX);
    for (int i = 0; i < TM_N; i++) {
        char k[16];
        snprintf(k, sizeof k, "recipes_t%d", i);
        const uint32_t v = store_get(k, 0);
        if (!(v >> 24)) {
            continue;
        }
        const int slot = (int)(v & 255), d = (int)((v >> 8) & 255), step = (int)((v >> 16) & 255);
        if (slot >= TIMER_MAX || d >= RC_NDISH || all[slot].state != TIMER_RUN) {
            continue;
        }
        char lb[24];
        tm_label(lb, sizeof lb, d, step);
        if (strcmp(lb, all[slot].label)) {
            continue;  // (another timer of CLOCK took the slot)
        }
        tm_t *t = &s_tm[i];
        t->on = true;
        t->dish = (uint8_t)d;
        t->step = (uint8_t)step;
        t->slot = (int8_t)slot;
        t->len_s = all[slot].len_s;
        t->end = all[slot].end_ms - TM_SPARE;
    }
}
