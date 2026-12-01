// RECIPES: the cook mode. The board stands next to the cook: the picture of the step, big text, the ingredients of THIS
// step with their amounts, a timer key in a step with a wait. ONE TAP ANYWHERE (or the BOOT key, or a key of the Tab5
// keyboard) = the next step; a long press = the step before (a ring fills under the finger). The first page = all the
// ingredients (the mise en place); the last page = the end. The screen stays on (keep_on). The 3.49 has a portrait
// view too (the panel: COOK VIEW). Included by app_recipes.c.
#define HOLD_MS 550
#ifdef RC_PROBE
static int s_overflow;  // (the PC test: the steps whose text does not fit)
#endif
#define CSLIDE_MS 260
static int s_cstep;          // -1 = the ingredients page, 0 .. ns - 1 = a step, ns = the end
static int s_cdir;           // the direction of the last change (+1 next, -1 back): the slide
static int64_t s_cslide_t0;  // the start of the slide (and of the pan of the picture)
static int64_t s_hold_t0;    // the finger down (0 = none)
static int s_hold_x, s_hold_y;
static bool s_hold_used, s_hold_moved;
static box_t s_cb_close, s_cb_timer;
static int s_timer_ask;  // a tap on a running timer: a second tap within 3 s stops it (the time of the first)
static int64_t s_timer_ask_t;

static void cook_mise(int x, int y, int w, int h, int xr, int alpha);
static void cook_end(int x, int y, int w, int h, int xr, int alpha, int64_t now);

static int cook_ns(void)
{
    return RC_DISH[s_dish].ns;
}
static const rc_step_t *cook_step(void)
{
    return s_cstep >= 0 && s_cstep < cook_ns() ? &RC_STEP[RC_DISH[s_dish].s0 + s_cstep] : NULL;
}
static void cook_place_save(void)
{
    S.cook_dish = (int8_t)s_dish;
    S.cook_step = (int8_t)s_cstep;
    if (s_cstep >= cook_ns()) {
        S.cook_dish = -1;  // (the end: nothing to continue)
    }
    save_soon();
}
// the view of the 3.49: landscape or portrait (the panel)
static void cook_view(void)
{
#if BOARD_BAR_SCREEN
    if (S.tall) {
        gfx_set_orient(s_orient0 == ORIENT_LAND_B ? ORIENT_PORTRAIT_FLIP : ORIENT_PORTRAIT);
    } else if (gfx_orient() != s_orient0) {
        gfx_set_orient(s_orient0);
    }
#endif
    s_ly = ly_now();
    s_cslide_t0 = s_now;
}
static const char *tech_v(void)
{
    return s_ly == LY_BAR ? "kb" : s_ly == LY_TALL ? "kp" : s_ly == LY_TAB ? "kt" : "kx";
}
static void cook_want(int step)
{
    if (step >= 0 && step < cook_ns()) {
        pic_want(pic_tech(RC_STEP[RC_DISH[s_dish].s0 + step].tech, tech_v()));
    }
}
static void cook_enter(void)
{
    s_cstep = S.cook_dish == s_dish ? S.cook_step : -1;
    if (s_cstep < -1 || s_cstep > cook_ns()) {
        s_cstep = -1;
    }
    if (s_cstep >= cook_ns()) {
        s_cstep = -1;
    }
    s_cdir = 1;
    s_hold_t0 = 0;
    s_timer_ask = -1;
    cook_view();
    cook_place_save();
    cook_want(s_cstep);
    cook_want(s_cstep + 1);
}
static void cook_leave(void)
{
#if BOARD_BAR_SCREEN
    if (gfx_orient() != s_orient0) {
        gfx_set_orient(s_orient0);
    }
#endif
    s_ly = ly_now();
}
static void cook_go(int step)
{
    if (step < -1 || step > cook_ns()) {
        return;
    }
    s_cdir = step > s_cstep ? 1 : -1;
    s_cstep = step;
    s_cslide_t0 = s_now;
    s_timer_ask = -1;
    cook_place_save();
    cook_want(step + 1);
    fx(step >= cook_ns() ? FX_DONE : FX_PAGE, step >= cook_ns() ? 60 : 36);
}
static void cook_next(void)
{
    if (s_cstep >= cook_ns()) {
        go(S_DISH);
        return;
    }
    cook_go(s_cstep + 1);
}
static void cook_back(void)
{
    if (s_cstep > -1) {
        cook_go(s_cstep - 1);
    }
}
static bool cook_moving(void)
{
    return s_now - s_cslide_t0 < 7000 || s_hold_t0 || tm_count();
}
static void cook_update(int64_t now)
{
    if (s_hold_t0 && !s_hold_used && !s_hold_moved && now - s_hold_t0 >= HOLD_MS) {
        s_hold_used = true;
        cook_back();
    }
    if (s_timer_ask >= 0 && now - s_timer_ask_t > 3000) {
        s_timer_ask = -1;
    }
}
static void cook_timer_tap(void)
{
    const rc_step_t *st = cook_step();
    if (!st || !st->timer) {
        return;
    }
    const int k = tm_find(s_dish, s_cstep);
    if (k < 0) {
        if (tm_start(s_dish, s_cstep, st->timer)) {
            fx(FX_CHECK, 60);
        }
    } else if (s_timer_ask == s_cstep) {
        tm_cancel(k);  // the second tap: stop
        s_timer_ask = -1;
        fx(FX_TAP, 50);
    } else {
        s_timer_ask = s_cstep;
        s_timer_ask_t = s_now;
        fx(FX_TAP, 30);
    }
}
static void cook_input(const input_event_t *ev)
{
    if (ev->kind == IN_KEY) {
        if (ev->x == ' ' || ev->x == INK_ENTER || ev->x == INK_LEFT || ev->x == INK_DOWN || ev->x == INK_PGDN) {
            cook_next();
        } else if (ev->x == INK_BKSP || ev->x == INK_RIGHT || ev->x == INK_UP || ev->x == INK_PGUP) {
            cook_back();
        } else if (ev->x == INK_ESC) {
            go(S_DISH);
        }
        return;
    }
    if (ev->kind == IN_DOWN) {
        s_hold_t0 = ev->t_ms ? ev->t_ms : 1;
        s_hold_x = ev->x;
        s_hold_y = ev->y;
        s_hold_used = s_hold_moved = false;
    } else if (ev->kind == IN_MOVE) {
        const int dx = ev->x - s_hold_x, dy = ev->y - s_hold_y;
        if (dx * dx + dy * dy > 18 * 18) {
            s_hold_moved = true;
        }
    } else if (ev->kind == IN_UP) {
        s_hold_t0 = 0;
    } else if (ev->kind == IN_TAP) {
        if (s_hold_used) {
            return;  // (the long press acted already)
        }
        if (in_box(&s_cb_close, ev->x, ev->y, 6)) {
            fx(FX_PAGE, 40);
            go(S_DISH);
        } else if (in_box(&s_cb_timer, ev->x, ev->y, 6)) {
            cook_timer_tap();
        } else {
            cook_next();
        }
    }
}

// ---------------------------------------------------------------- the drawing
// the text of a step in the biggest face that fits the box
static const kfont_t *cook_face(const char *s, int w, int h, int *lh)
{
    static const kfont_t *const BIG[] = {&RF_XL, &RF_L, &RF_M, &RF_S};
    static const kfont_t *const HUGE_F[] = {&RF_XXL, &RF_XL, &RF_L, &RF_M, &RF_S};
    static const kfont_t *const TAB_BIG[] = {&RF_XXL, &RF_XL, &RF_L, &RF_M};
    static const kfont_t *const TAB_HUGEF[] = {&RF_H, &RF_XXL, &RF_XL, &RF_L};
    const kfont_t *const *L = s_ly == LY_TAB ? (S.text_big ? TAB_HUGEF : TAB_BIG) : (S.text_big ? HUGE_F : BIG);
    const int n = s_ly == LY_TAB ? 4 : S.text_big ? 5 : 4;
    for (int i = 0; i < n; i++) {
        const int l = L[i]->line - L[i]->line / 12;
        if (tx_lines(L[i], s, w) * l <= h) {
            *lh = l;
            return L[i];
        }
    }
    *lh = L[n - 1]->line;
    return L[n - 1];
}
// the ingredients of the step as one text ("2 כפות שמן זית · 1 בצל")
static void step_ings(char *b, int n, const rc_step_t *st)
{
    b[0] = 0;
    for (int k = 0; k < st->ni; k++) {
        const rc_di_t *di = &RC_DI[RC_DISH[s_dish].i0 + RC_SI[st->i0 + k]];
        if (RC_ING[di->ing].area == RC_AREA_NONE && di->unit == RC_U_TASTE) {
            continue;
        }
        char a[32];
        di_amount(a, sizeof a, s_dish, di);
        const size_t l = strlen(b);
        if (di->unit == RC_U_TASTE) {
            snprintf(b + l, (size_t)n - l, "%s%s", l ? " · " : "", RC_ING[di->ing].name);
        } else {
            snprintf(b + l, (size_t)n - l, "%s%s %s", l ? " · " : "", a, RC_ING[di->ing].name);
        }
    }
}
// the picture of the page: the step picture, or the dish photo on the first and the last page; it pans slowly
static void cook_pic(int x, int y, int w, int h, int r, int64_t now)
{
    const rc_step_t *st = cook_step();
    const pic_t *p = st ? pic_get(pic_tech(st->tech, tech_v())) : pic_get(pic_dish(s_dish, tech_v()));
    const int64_t t = now - s_cslide_t0;
    if (!p) {
        pic_hole(x, y, w, h, r, RC_DISH[s_dish].kind, now);
        return;
    }
    const float e = t > 7000 ? 1.0f : (float)t / 7000.0f;
    const float ee = e * e * (3 - 2 * e);
    const int mx = p->w > w ? p->w - w : 0, my = p->h > h ? p->h - h : 0;
    const int sx = (s_cstep & 1) ? (int)(mx * ee) : (int)(mx * (1 - ee)), sy = (int)(my * (0.2f + 0.6f * ee));
    const int a = t < 220 ? 8 + (int)(t * 24 / 220) : 32;
    pic_draw_part(p, x, y, sx, sy, w, h, r, a);
}
static void timer_pill(int x, int y, int w, int h, const kfont_t *f)
{
    const rc_step_t *st = cook_step();
    if (!st || !st->timer) {
        s_cb_timer = bx(-500, -500, 0, 0);
        return;
    }
    s_cb_timer = bx(x, y, w, h);
    const int k = tm_find(s_dish, s_cstep);
    char b[40];
    uint16_t fill = C_ACC, ink = C_DARK;
    if (k < 0) {
        char t[24];
        fmt_time(t, sizeof t, st->timer);
        snprintf(b, sizeof b, "טיימר %s", t);
    } else if (s_timer_ask == s_cstep) {
        snprintf(b, sizeof b, "שוב לעצירה");
        fill = C_RED;
        ink = C_INK;
    } else {
        tm_fmt(b, sizeof b, s_tm[k].end - s_now);
        fill = ui_mix(C_BG2, C_GREEN, 140);
        ink = C_INK;
    }
    btn(&s_cb_timer, IC_TIMER, b, fill, ink, f);
}
// the other timers that run (small chips): from (x, y) down
static void timer_chips(int x, int y, int64_t now)
{
    (void)now;
    for (int i = 0; i < TM_N; i++) {
        const tm_t *t = &s_tm[i];
        if (!t->on || t->ring || (t->dish == s_dish && t->step == s_cstep)) {
            continue;
        }
        char b[48], tt[16];
        tm_fmt(tt, sizeof tt, t->end - s_now);
        if (t->dish == s_dish) {
            snprintf(b, sizeof b, "שלב %d  %s", t->step + 1, tt);
        } else {
            snprintf(b, sizeof b, "%s  %s", RC_DISH[t->dish].name, tt);
        }
        const int w = tx_width(&RF_S, b) + 34;
        rr_fill(x, y, w, 24, 12, C_DARK, 26);
        icon(IC_TIMER, x + w - 14, y + 12, 16, C_GREEN);
        tx_line(&RF_S, x + w - 26, y + 17, b, C_INK, 0);
        y += 28;
    }
}
static void close_btn(int x, int y, int s)
{
    s_cb_close = bx(x, y, s, s);
    tgt_add(&s_cb_close);
    circ(x + s / 2, y + s / 2, s / 2, C_DARK, pressed(&s_cb_close) ? 30 : 22);
    icon(IC_CLOSE, x + s / 2, y + s / 2, s / 2, C_INK);
}
static void step_badge(int xr, int y, const kfont_t *f)
{
    char b[32];
    if (s_cstep < 0) {
        snprintf(b, sizeof b, "מצרכים");
    } else if (s_cstep >= cook_ns()) {
        snprintf(b, sizeof b, "סוף");
    } else {
        snprintf(b, sizeof b, "שלב %d / %d", s_cstep + 1, cook_ns());
    }
    const int w = tx_width(f, b) + 20, h = f->line;
    rr_fill(xr - w, y, w, h, h / 2, C_DARK, 24);
    tx_line(f, xr - 10, y + h / 2 + f->asc / 3 + 1, b, C_ACC2, 0);
}
static void cook_progress(int x, int y, int w)
{
    rr(x, y, w, 4, 2, C_BG2);
    const int n = cook_ns() + 1, k = s_cstep + 1;
    const int fw = w * (k > n ? n : k) / n;
    if (fw > 0) {
        rr(x + w - fw, y, fw, 4, 2, C_ACC);  // (it fills from the right: a Hebrew screen)
    }
}
// the text box of a page: the slide of a change and the fade in
static void cook_text_box(int x, int y, int w, int h, int64_t now)
{
    const int64_t t = now - s_cslide_t0;
    const float e = t >= CSLIDE_MS ? 1.0f : (float)t / CSLIDE_MS;
    const float ee = 1 - (1 - e) * (1 - e);
    const int dx = (int)((1 - ee) * 50) * (s_cdir > 0 ? -1 : 1), alpha = (int)(ee * 255);
    clip_set(x, y, x + w, y + h);
    const rc_step_t *st = cook_step();
    const int xr = x + w + dx;
    if (st) {
        char ib[300];
        step_ings(ib, sizeof ib, st);
        const kfont_t *fi = s_ly == LY_TAB ? &RF_L : &RF_M;
        const int il = *ib ? tx_lines(fi, ib, w) : 0;
        const int ih = il ? (il > 2 ? 2 : il) * fi->line + 10 : 0;
        int lh;
        const kfont_t *f = cook_face(st->text, w, h - ih, &lh);
        tx_block(f, xr, y + f->asc, w, lh, st->text, C_INK, 0, TX_LINES, alpha);
#ifdef RC_PROBE
        if (tx_lines(f, st->text, w) * lh > h - ih + lh / 4) {
            s_overflow++;  // (the PC test: a step that does not fit its box)
            printf("TEXT OVER: dish %s step %d layout %d\n", RC_DISH[s_dish].id, s_cstep + 1, s_ly);
        }
#endif
        if (ih) {
            const int iy = y + h - ih + 6;
            shade_h(x, iy - 4, w, 1, C_ACC, 4, 14);
            tx_block(fi, xr, iy + fi->asc, w, fi->line, ib, C_ACC2, 0, 2, alpha);
        }
    } else if (s_cstep < 0) {
        cook_mise(x, y, w, h, xr, alpha);
    } else {
        cook_end(x, y, w, h, xr, alpha, now);
    }
    clip_all();
}

// the first page: all the ingredients for the people now, and the two rules of the touch
static void cook_mise(int x, int y, int w, int h, int xr, int alpha)
{
    const rc_dish_t *r = &RC_DISH[s_dish];
    char b[80];
    snprintf(b, sizeof b, "מכינים את המצרכים · %d מנות", serves_of(s_dish));
    const kfont_t *ft = s_ly == LY_TAB ? &RF_XL : &RF_L;
    tx_line_a(ft, xr, y + ft->asc, b, C_INK, 0, alpha);
    const kfont_t *f = s_ly == LY_TAB ? &RF_M : &RF_S;
    // the columns: as many as the width gives (a column of about 150 px), the rows as close as the height needs
    int cols = w / (s_ly == LY_TAB ? 160 : 140);
    if (cols < 1) {
        cols = 1;
    }
    const int per = (r->ni + cols - 1) / cols;
    if (s_ly == LY_ROUND && (per + 1) * RF_M.line + ft->line + 10 <= h) {
        f = &RF_M;  // (the round panel: its px are small; the bigger face when the rows fit)
    }
    const int top = y + ft->line + 4, foot = f->line + 6;
    const int rows_h = h - (top - y) - foot;
    int lh = rows_h / (per > 0 ? per : 1);
    if (lh > f->line) {
        lh = f->line;
    }
    const int cw = w / cols;
    for (int i = 0; i < r->ni; i++) {
        const int c = i / per, k = i % per;
        const rc_di_t *di = &RC_DI[r->i0 + i];
        char a[32], line[96];
        di_amount(a, sizeof a, s_dish, di);
        if (di->unit == RC_U_TASTE) {
            snprintf(line, sizeof line, "%s, לפי הטעם", RC_ING[di->ing].name);
        } else {
            snprintf(line, sizeof line, "%s %s", a, RC_ING[di->ing].name);
        }
        tx_line_cut(f, xr - c * cw, top + k * lh + f->asc, line, k & 1 ? C_INK : C_ACC2, 0, cw - 12);
    }
    tx_line_a(s_ly == LY_ROUND ? &RF_S : f, xr, y + h - 4, "נגיעה בכל מקום: השלב הבא · לחיצה ארוכה: חזרה", C_DIM, 0,
              alpha);
}
// the last page: the end, the secret of the dish
static void cook_end(int x, int y, int w, int h, int xr, int alpha, int64_t now)
{
    const rc_dish_t *r = &RC_DISH[s_dish];
    const kfont_t *ft = s_ly == LY_TAB ? &RF_H : s_ly == LY_TALL ? &RF_XL : &RF_TT;
    // a warm glow behind the word
    for (int i = 0; i < 6; i++) {
        circ(xr - 70, y + ft->asc / 2 + 6, 70 - i * 10, C_ACC, 2 + i);
    }
    (void)now;
    tx_line_a(ft, xr, y + ft->asc + 6, "בתיאבון!", C_ACC, 0, alpha);
    tx_line_a(&RF_L, xr, y + ft->line + 24, r->name, C_INK, 0, alpha);
    if (*r->tip) {
        const kfont_t *f = s_ly == LY_TAB ? &RF_L : &RF_M;
        const int lh = s_ly == LY_TAB ? 30 : 23, top = y + ft->line + 34 + f->asc;
        const int max = (y + h - 26 - top) / lh + 1;
        tx_block(f, xr, top, w, lh, r->tip, C_DIM, 0, max < 1 ? 1 : max, alpha);
    }
    tx_line_a(&RF_S, xr, y + h - 4, "נגיעה: חזרה לדף המתכון", C_FAINT, 0, alpha);
}
static void cook_hold_draw(void)
{
    if (s_hold_t0 && !s_hold_used && !s_hold_moved && s_cstep > -1) {
        const float t = (float)(s_now - s_hold_t0 - 150) / (HOLD_MS - 150);
        if (t > 0) {
            hold_ring(s_hold_x, s_hold_y, 30, t > 1 ? 1 : t);
        }
    }
}
static void cook_render(int64_t now)
{
    bg_draw();
    if (s_ly == LY_BAR) {
        cook_pic(0, 0, 172, gfx_h, 0, now);
        shade_h(140, 0, 34, gfx_h, C_BG, 0, 30);
        close_btn(6, 6, 44);
        step_badge(166, 8, &RF_S);
        timer_chips(6, 56, now);
        timer_pill(6, gfx_h - 52, 160, 44, &RF_M);
        cook_text_box(186, 8, gfx_w - 198, gfx_h - 20, now);
        cook_progress(186, gfx_h - 7, gfx_w - 198);
    } else if (s_ly == LY_TALL) {
        cook_pic(0, 0, gfx_w, 176, 0, now);
        shade_v(0, 130, gfx_w, 46, C_BG, 0, 30);
        close_btn(6, 6, 44);
        step_badge(gfx_w - 6, 10, &RF_S);
        timer_chips(6, 58, now);
        cook_text_box(8, 184, gfx_w - 16, gfx_h - 184 - 66, now);
        timer_pill(8, gfx_h - 58, gfx_w - 16, 46, &RF_M);
        cook_progress(8, gfx_h - 8, gfx_w - 16);
    } else if (s_ly == LY_ROUND) {
        // the step picture as a band on the top cap, the text in the middle band, the timer and the progress on
        // the bottom cap, the close key at the left side
        const rc_step_t *st = cook_step();
        const bool tmr = st && st->timer;
        const int px = (gfx_w - 352) / 2, py = RK(26);
        cook_pic(px, py, 352, 84, 20, now);
        shade_v(px, py + 50, 352, 34, C_BG, 0, 30);
        step_badge(gfx_w / 2 + RK(112), py + 8, &RF_M);
        timer_chips(gfx_w / 2 - RK(120), py + 8, now);
        close_btn(RK(12), gfx_h / 2 - 24, 48);
        const int ty = RK(122), tb = tmr ? gfx_h - RK(136) : gfx_h - RK(80);
        cook_text_box(RK(66), ty, gfx_w - 2 * RK(66), tb - ty, now);
        timer_pill(gfx_w / 2 - RK(100), gfx_h - RK(128), RK(200), 46, &RF_M);
        cook_progress(gfx_w / 2 - RK(100), gfx_h - RK(66), RK(200));
    } else if (s_ly == LY_TAB) {
        cook_pic(0, 0, 280, gfx_h, 0, now);
        shade_h(240, 0, 42, gfx_h, C_BG, 0, 30);
        close_btn(10, 10, 54);
        step_badge(270, 14, &RF_M);
        timer_chips(10, 74, now);
        timer_pill(12, gfx_h - 70, 256, 56, &RF_L);
        cook_text_box(300, 16, gfx_w - 316, gfx_h - 34, now);
        cook_progress(300, gfx_h - 10, gfx_w - 316);
    } else {
        cook_pic(0, 0, gfx_w, 84, 0, now);
        shade_v(0, 50, gfx_w, 34, C_BG, 0, 30);
        close_btn(4, 4, 42);
        step_badge(gfx_w - 6, 8, &RF_S);
        timer_pill(gfx_w - 170, 40, 164, 40, &RF_S);
        timer_chips(52, 8, now);
        cook_text_box(8, 90, gfx_w - 16, gfx_h - 100, now);
        cook_progress(8, gfx_h - 6, gfx_w - 16);
    }
    cook_hold_draw();
}
