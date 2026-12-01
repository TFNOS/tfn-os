// RECIPES: the page of a dish (its photo, the name, the kitchen, the kind, the time, the level, one sentence, COOK,
// THE INGREDIENTS, ADD TO THE SHOP LIST, the favourite) and the page of its ingredients for N people (a - / + key; the
// amounts change at once). The Tab5 shows the ingredients on the dish page. Included by app_recipes.c.
static kscroll_t s_iks;
static int s_ilen;
static box_t s_db_back, s_db_cook, s_db_ings, s_db_list, s_db_fav, s_db_minus, s_db_plus;

static const char *const LEVEL[] = {"", "בינוני", "מתקדם", "מומחה"};
static const char *hero_v(void)
{
    return s_ly == LY_BAR ? "hb" : s_ly == LY_TAB || s_ly == LY_ROUND ? "ht" : "hx";
}
static void dish_meta(char *b, int n, int d)
{
    const rc_dish_t *r = &RC_DISH[d];
    char t[24];
    fmt_time(t, sizeof t, r->total);
    snprintf(b, (size_t)n, "%s · %s · %s · %s", RC_KITCHEN[r->kitchen], RC_KIND[r->kind], t, LEVEL[r->level % 4]);
}

// ---------------------------------------------------------------- the list of the ingredients (for the page and Tab5)
// the box of the list and the size of a row
static box_t ings_view(void)
{
    if (s_ly == LY_BAR) {
        return bx(12, 50, gfx_w - 24, gfx_h - 52);
    }
    if (s_ly == LY_TAB) {
        return bx(326, 196, gfx_w - 338, gfx_h - 200);
    }
    if (s_ly == LY_ROUND) {
        return bx(RK(66), RK(128), gfx_w - 2 * RK(66), RK(250));
    }
    return bx(8, 98, gfx_w - 16, gfx_h - 100);
}
static int ings_row_h(void)
{
    return s_ly == LY_BAR ? 24 : s_ly == LY_TAB ? 30 : s_ly == LY_ROUND ? 34 : 30;
}
static int ings_cols(void)
{
    return s_ly == LY_BAR ? 3 : 1;
}
static void ings_layout(void)
{
    const box_t v = ings_view();
    const int rh = ings_row_h(), n = RC_DISH[s_dish].ni;
    if (s_ly == LY_BAR) {
        const int per = v.h / rh, cw = v.w / ings_cols();
        const int cols = (n + per - 1) / per;
        s_ilen = cols * cw;
        ks_init(&s_iks, (float)v.w, (float)(s_ilen > v.w ? s_ilen - v.w : 0));
    } else {
        s_ilen = n * rh + 8;
        ks_init(&s_iks, (float)v.h, (float)(s_ilen > v.h ? s_ilen - v.h : 0));
    }
}
static void ing_row(int d, int i, int xr, int base, int w, const kfont_t *f, const kfont_t *fs)
{
    const rc_di_t *di = &RC_DI[RC_DISH[d].i0 + i];
    char a[32], n[96];
    di_amount(a, sizeof a, d, di);
    const int aw = di->unit == RC_U_TASTE ? 0 : tx_width(f, a) + 10;
    if (aw) {
        tx_line(f, xr, base, a, C_ACC2, 0);
    }
    if (*di->detail) {
        snprintf(n, sizeof n, "%s, %s", RC_ING[di->ing].name, di->detail);
    } else if (di->unit == RC_U_TASTE) {
        snprintf(n, sizeof n, "%s, לפי הטעם", RC_ING[di->ing].name);
    } else {
        snprintf(n, sizeof n, "%s", RC_ING[di->ing].name);
    }
    // the name in the main colour, the detail softer: draw the whole line soft, then the name over it
    tx_line_cut(f, xr - aw, base, n, C_DIM, 0, w - aw);
    if (tx_width(f, RC_ING[di->ing].name) <= w - aw) {
        tx_line(f, xr - aw, base, RC_ING[di->ing].name, C_INK, 0);
    }
    (void)fs;
}
static void ings_list_draw(void)
{
    const box_t v = ings_view();
    const int rh = ings_row_h(), n = RC_DISH[s_dish].ni, p = ks_ipos(&s_iks);
    const kfont_t *f = s_ly == LY_TAB || s_ly == LY_ROUND ? &RF_L : &RF_M;
    clip_set(v.x, v.y, v.x + v.w, v.y + v.h);
    if (s_ly == LY_BAR) {
        const int per = v.h / rh, cw = v.w / ings_cols();
        for (int i = 0; i < n; i++) {
            const int c = i / per, r = i % per;
            const int xr = v.x + v.w - c * cw + p - 6;
            if (xr < v.x || xr - cw > v.x + v.w) {
                continue;
            }
            ing_row(s_dish, i, xr, v.y + r * rh + 18, cw - 16, f, &RF_S);
        }
    } else {
        for (int i = 0; i < n; i++) {
            const int y = v.y + i * rh - p;
            if (y + rh < v.y || y > v.y + v.h) {
                continue;
            }
            if (i & 1) {
                rr(v.x, y + 1, v.w, rh - 2, 8, C_BG2);
            }
            ing_row(s_dish, i, v.x + v.w - 10, y + rh / 2 + f->asc / 3 + 1, v.w - 20, f, &RF_S);
        }
    }
    clip_all();
}
// the - N + key of the people (x = the right end)
static void serves_draw(int xr, int y, int h, const kfont_t *f)
{
    char b[24];
    const int sv = serves_of(s_dish);
    snprintf(b, sizeof b, sv == 1 ? "מנה אחת" : "%d מנות", sv);
    const int mid = tx_width(f, "88 מנות") + 16;
    s_db_plus = bx(xr - h, y, h, h);
    s_db_minus = bx(xr - 2 * h - mid, y, h, h);
    btn(&s_db_plus, IC_PLUS, NULL, C_CARD2, C_INK, f);
    btn(&s_db_minus, IC_MINUS, NULL, C_CARD2, sv > 1 ? C_INK : C_FAINT, f);
    icon(IC_PEOPLE, xr - h - mid + 12, y + h / 2, h / 2, C_DIM);
    tx_line(f, xr - h - mid / 2 + 8, y + h / 2 + f->asc / 3 + 1, b, C_INK, 1);
}
static bool serves_tap(int x, int y)
{
    int sv = serves_of(s_dish);
    if (in_box(&s_db_plus, x, y, 4) && sv < 24) {
        sv++;
    } else if (in_box(&s_db_minus, x, y, 4) && sv > 1) {
        sv--;
    } else {
        return false;
    }
    S.serves[s_dish] = (uint8_t)sv;
    save_soon();
    fx(FX_TAP, 40);
    return true;
}

// ---------------------------------------------------------------- the dish page
static void dish_enter(void)
{
    s_ly = ly_now();
    ings_layout();
    pic_want(pic_dish(s_dish, hero_v()));
}
static bool dish_moving(void)
{
    return ks_moving(&s_iks);
}
static void dish_update(int64_t now)
{
    ks_update(&s_iks, now);
}
static void dish_tap(int x, int y)
{
    if (in_box(&s_db_back, x, y, 4)) {
        fx(FX_PAGE, 40);
        go(s_st == S_INGS ? S_DISH : S_HOME);
    } else if (in_box(&s_db_cook, x, y, 4)) {
        fx(FX_PAGE, 50);
        go(S_COOK);
    } else if (in_box(&s_db_ings, x, y, 4)) {
        fx(FX_PAGE, 40);
        go(S_INGS);
    } else if (in_box(&s_db_list, x, y, 4)) {
        if (list_find(s_dish) >= 0) {
            list_remove(s_dish);
            fx(FX_TAP, 50);
        } else {
            list_add(s_dish);
            fx(FX_CHECK, 60);
        }
    } else if (in_box(&s_db_fav, x, y, 4)) {
        bit_put(S.fav, s_dish, !fav(s_dish));
        save_soon();
        fx(fav(s_dish) ? FX_CHECK : FX_TAP, 50);
    } else {
        serves_tap(x, y);
    }
}
static void dish_input(const input_event_t *ev)
{
    if (s_ly == LY_TAB) {
        const box_t v = ings_view();
        if (ev->kind == IN_DOWN && in_box(&v, ev->x, ev->y, 0)) {
            ks_down(&s_iks, (float)ev->y, ev->t_ms);
        } else if (ev->kind == IN_MOVE && ks_move(&s_iks, (float)ev->y, ev->t_ms)) {
            input_tap_cancel();
        } else if (ev->kind == IN_UP) {
            ks_up(&s_iks, ev->t_ms);
        }
    }
    if (ev->kind == IN_TAP) {
        dish_tap(ev->x, ev->y);
    }
}
static void dish_buttons(int xr, int y, int h, const kfont_t *f, bool ings)
{
    const bool in = list_find(s_dish) >= 0;
    int x = xr;
    const int wc = tx_width(f, "מבשלים") + h + 34;
    s_db_cook = bx(x - wc, y, wc, h);
    btn(&s_db_cook, IC_PLAY, "מבשלים", C_ACC, C_DARK, f);
    x -= wc + 10;
    if (ings) {
        char b[32];
        snprintf(b, sizeof b, "מצרכים · %d", serves_of(s_dish));
        const int wi = tx_width(f, b) + h + 30;
        s_db_ings = bx(x - wi, y, wi, h);
        btn(&s_db_ings, IC_LIST, b, C_CARD2, C_INK, f);
        x -= wi + 10;
    } else {
        s_db_ings = bx(-500, -500, 0, 0);
    }
    const char *lt = in ? "ברשימה" : "לרשימה";
    const int wl = (s_ly == LY_BOX) ? h : tx_width(f, lt) + h + 30;
    s_db_list = bx(x - wl, y, wl, h);
    btn(&s_db_list, in ? IC_CHECK : IC_BASKET, s_ly == LY_BOX ? NULL : lt, in ? ui_mix(C_CARD2, C_GREEN, 110) : C_CARD2,
        C_INK, f);
}
static void fav_btn(int x, int y, int s)
{
    s_db_fav = bx(x, y, s, s);
    tgt_add(&s_db_fav);
    circ(x + s / 2, y + s / 2, s / 2, C_DARK, pressed(&s_db_fav) ? 30 : 20);
    icon(fav(s_dish) ? IC_HEART : IC_HEART_O, x + s / 2, y + s / 2 + 1, s * 3 / 5, fav(s_dish) ? C_RED : C_INK);
}
static void back_btn(int x, int y, int w, int h)
{
    s_db_back = bx(x, y, w, h);
    btn(&s_db_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
}
// the credit of the photo of the dish, small on its corner (x, y = the left end of the baseline)
static void photo_credit(int x, int y, int w)
{
    const char *c = RC_CREDIT_D[s_dish];
    if (!*c || !s_pack) {
        return;
    }
    char b[80];
    snprintf(b, sizeof b, "Photo: %s", c);
    const int tw = tx_width(&RF_S, b);
    shade_rect(x - 4, y - 14, (tw < w ? tw : w) + 8, 19, C_DARK, 18);
    tx_line_cut(&RF_S, x, y, b, C_DIM, 2, w);
}
static void dish_render_bar(int64_t now)
{
    const rc_dish_t *r = &RC_DISH[s_dish];
    const pic_t *p = pic_get(pic_dish(s_dish, "hb"));
    if (p) {
        pic_draw(p, 0, 0, 0, 32);
    } else {
        pic_hole(0, 0, 236, gfx_h, 0, r->kind, now);
    }
    shade_h(170, 0, 66, gfx_h, C_BG, 0, 32);
    photo_credit(60, 27, 168);
    fav_btn(8, 8, 44);
    back_btn(gfx_w - 66, 6, 58, 40);
    const kfont_t *const NF[] = {&RF_XXL, &RF_XL, &RF_L};
    const kfont_t *nf = tx_fit(NF, 3, r->name, 300);
    tx_line(nf, gfx_w - 78, 38, r->name, C_INK, 0);
    char m[96];
    dish_meta(m, sizeof m, s_dish);
    circ(gfx_w - 84 - tx_width(&RF_S, m) - 8, 58, 4, kind_col(r->kind), 32);
    tx_line(&RF_S, gfx_w - 78, 63, m, C_DIM, 0);
    tx_block(&RF_M, gfx_w - 14, 90, gfx_w - 250, 22, r->intro, C_INK, 0, 2, 255);
    dish_buttons(gfx_w - 12, gfx_h - 50, 44, &RF_M, true);
}
static void dish_render_box(int64_t now)
{
    const rc_dish_t *r = &RC_DISH[s_dish];
    const pic_t *p = pic_get(pic_dish(s_dish, "hx"));
    if (p) {
        pic_draw(p, 0, 0, 0, 32);
    } else {
        pic_hole(0, 0, gfx_w, 120, 0, r->kind, now);
    }
    shade_v(0, 60, gfx_w, 60, C_BG, 0, 30);
    fav_btn(6, 6, 42);
    back_btn(gfx_w - 56, 6, 50, 42);
    photo_credit(52, 22, gfx_w - 120);
    const kfont_t *const NF[] = {&RF_XL, &RF_L};
    tx_line(tx_fit(NF, 2, r->name, gfx_w - 20), gfx_w - 12, 114, r->name, C_INK, 0);
    char m[96];
    dish_meta(m, sizeof m, s_dish);
    tx_line_cut(&RF_S, gfx_w - 12, 138, m, C_ACC2, 0, gfx_w - 24);
    tx_block(&RF_S, gfx_w - 12, 160, gfx_w - 24, 19, r->intro, C_INK, 0, 2, 255);
    dish_buttons(gfx_w - 8, gfx_h - 50, 44, &RF_M, true);
}
static void dish_render_tab(int64_t now)
{
    const rc_dish_t *r = &RC_DISH[s_dish];
    const pic_t *p = pic_get(pic_dish(s_dish, "ht"));
    rr(10, 12, 304, 244, 18, C_DARK);
    if (p) {
        pic_draw(p, 12, 12, 16, 32);
    } else {
        pic_hole(12, 12, 300, 240, 16, r->kind, now);
    }
    fav_btn(20, 20, 50);
    photo_credit(18, 250, 290);
    // under the photo: COOK and THE LIST
    const bool in = list_find(s_dish) >= 0;
    s_db_cook = bx(12, 266, 300, 50);
    btn(&s_db_cook, IC_PLAY, "מתחילים לבשל", C_ACC, C_DARK, &RF_L);
    s_db_list = bx(12, 322, 300, 34);
    btn(&s_db_list, in ? IC_CHECK : IC_BASKET, in ? "ברשימת הקניות" : "הוספה לרשימת הקניות",
        in ? ui_mix(C_CARD2, C_GREEN, 110) : C_CARD2, C_INK, &RF_M);
    s_db_ings = bx(-500, -500, 0, 0);
    back_btn(gfx_w - 64, 10, 54, 44);
    const kfont_t *const NF[] = {&RF_H, &RF_XXL, &RF_XL};
    tx_line(tx_fit(NF, 3, r->name, gfx_w - 400), gfx_w - 76, 48, r->name, C_INK, 0);
    char m[96];
    dish_meta(m, sizeof m, s_dish);
    tx_line_cut(&RF_M, gfx_w - 14, 80, m, C_ACC2, 0, gfx_w - 340);
    const int nl = tx_block(&RF_M, gfx_w - 14, 106, gfx_w - 342, 22, r->intro, C_INK, 0, 2, 255);
    if (*r->tip && nl <= 2) {
        rr(326, 132, gfx_w - 338, 28, 10, C_BG2);
        tx_line_cut(&RF_S, gfx_w - 20, 151, r->tip, C_DIM, 0, gfx_w - 352);
    }
    tx_line(&RF_L, gfx_w - 14, 186, "מצרכים", C_INK, 0);
    serves_draw(gfx_w - 100, 164, 30, &RF_M);
    ings_list_draw();
}
// the round panel: the photo with round ends in the top half (the name on its lower edge), the meta and the
// sentence in the middle band, COOK and THE INGREDIENTS, then THE LIST on the bottom cap; the favourite and the back
// key at the two sides of the photo
static void dish_render_round(int64_t now)
{
    const rc_dish_t *r = &RC_DISH[s_dish];
    const pic_t *p = pic_get(pic_dish(s_dish, "ht"));
    const int pw = 300, ph = 240, px = (gfx_w - pw) / 2, py = RK(16);
    if (p) {
        pic_draw(p, px, py, 64, 32);
    } else {
        pic_hole(px, py, pw, ph, 64, r->kind, now);
    }
    shade_v(px, py + ph - 100, pw, 100, C_BG, 0, 30);
    photo_credit(px + 46, py + 30, pw - 92);
    fav_btn(RK(24), py + 84, 48);
    back_btn(gfx_w - RK(24) - 48, py + 84, 48, 48);
    const kfont_t *const NF[] = {&RF_XXL, &RF_XL, &RF_L};
    tx_line(tx_fit(NF, 3, r->name, pw - 24), gfx_w / 2, py + ph - 14, r->name, C_INK, 1);
    char m[96];
    dish_meta(m, sizeof m, s_dish);
    tx_line_cut(&RF_M, gfx_w / 2, py + ph + 22, m, C_ACC2, 1, RK(350));
    // COOK and THE INGREDIENTS in one row, THE LIST under them; the sentence in the lines above them (2 at 466, none
    // at 412)
    const kfont_t *f = &RF_M;
    const int h = 46, y = gfx_h - RK(122), ib = py + ph + 50, nl = (y - 4 - ib + RF_M.asc) / 23;
    tx_block(&RF_M, gfx_w / 2, ib, RK(360), 23, r->intro, C_INK, 1, nl < 0 ? 0 : nl > 2 ? 2 : nl, 255);
    char b[32];
    snprintf(b, sizeof b, "מצרכים · %d", serves_of(s_dish));
    const int wc = tx_width(f, "מבשלים") + h + 34, wi = tx_width(f, b) + h + 30;
    const int x0 = gfx_w / 2 - (wc + 10 + wi) / 2;
    s_db_cook = bx(x0 + wi + 10, y, wc, h);
    s_db_ings = bx(x0, y, wi, h);
    btn(&s_db_cook, IC_PLAY, "מבשלים", C_ACC, C_DARK, f);
    btn(&s_db_ings, IC_LIST, b, C_CARD2, C_INK, f);
    const bool in = list_find(s_dish) >= 0;
    const char *lt = in ? "ברשימה" : "לרשימה";
    const int wl = tx_width(f, lt) + h + 30;
    s_db_list = bx(gfx_w / 2 - wl / 2, y + h + 10, wl, h);
    btn(&s_db_list, in ? IC_CHECK : IC_BASKET, lt, in ? ui_mix(C_CARD2, C_GREEN, 110) : C_CARD2, C_INK, f);
}
static void dish_render(int64_t now)
{
    bg_draw();
    if (s_ly == LY_BAR) {
        dish_render_bar(now);
    } else if (s_ly == LY_ROUND) {
        dish_render_round(now);
    } else if (s_ly == LY_TAB) {
        dish_render_tab(now);
    } else {
        dish_render_box(now);
    }
}

// ---------------------------------------------------------------- the page of the ingredients (3.49, 320 x 240)
static void ings_enter(void)
{
    s_ly = ly_now();
    ings_layout();
}
static void ings_input(const input_event_t *ev)
{
    const box_t v = ings_view();
    const float axis = s_ly == LY_BAR ? -(float)ev->x : (float)ev->y;
    if (ev->kind == IN_DOWN && in_box(&v, ev->x, ev->y, 0)) {
        ks_down(&s_iks, axis, ev->t_ms);
    } else if (ev->kind == IN_MOVE && ks_move(&s_iks, axis, ev->t_ms)) {
        input_tap_cancel();
    } else if (ev->kind == IN_UP) {
        ks_up(&s_iks, ev->t_ms);
    } else if (ev->kind == IN_TAP) {
        if (serves_tap(ev->x, ev->y)) {
            return;
        }
        dish_tap(ev->x, ev->y);
    }
}
static void ings_render(int64_t now)
{
    (void)now;
    bg_draw();
    const rc_dish_t *r = &RC_DISH[s_dish];
    s_db_cook = s_db_fav = bx(-500, -500, 0, 0);
    if (s_ly == LY_ROUND) {
        // the name in the top cap, the people under it, the list in the middle band, THE LIST and back on the
        // bottom cap
        tx_line_cut(&RF_XL, gfx_w / 2, RK(62), r->name, C_INK, 1, RK(280));
        serves_draw(gfx_w / 2 + RK(86), RK(76), 44, &RF_M);
        const bool in = list_find(s_dish) >= 0;
        const char *lt = in ? "ברשימה" : "לרשימה";
        const int h = 46, wl = tx_width(&RF_M, lt) + h + 30, x0 = gfx_w / 2 - (wl + 12 + 48) / 2;
        s_db_list = bx(x0, gfx_h - RK(82), wl, h);
        btn(&s_db_list, in ? IC_CHECK : IC_BASKET, lt, in ? ui_mix(C_CARD2, C_GREEN, 110) : C_CARD2, C_INK, &RF_M);
        back_btn(x0 + wl + 12, gfx_h - RK(82), 48, h);
        s_db_ings = bx(-500, -500, 0, 0);
        ings_list_draw();
        return;
    }
    const int h = s_ly == LY_BAR ? 40 : 42;
    back_btn(gfx_w - 8 - (s_ly == LY_BAR ? 58 : 50), 4, s_ly == LY_BAR ? 58 : 50, h);
    if (s_ly == LY_BAR) {
        char t[64];
        snprintf(t, sizeof t, "מצרכים: %s", r->name);
        tx_line_cut(&RF_L, gfx_w - 78, 31, t, C_INK, 0, 230);
        serves_draw(gfx_w - 320, 4, 40, &RF_M);
        const bool in = list_find(s_dish) >= 0;
        s_db_list = bx(12, 4, 150, 40);
        btn(&s_db_list, in ? IC_CHECK : IC_BASKET, in ? "ברשימה" : "לרשימה",
            in ? ui_mix(C_CARD2, C_GREEN, 110) : C_CARD2, C_INK, &RF_M);
        s_db_ings = bx(-500, -500, 0, 0);
    } else {
        tx_line_cut(&RF_L, gfx_w - 66, 32, r->name, C_INK, 0, gfx_w - 80);
        serves_draw(gfx_w - 10, 52, 40, &RF_M);
        const bool in = list_find(s_dish) >= 0;
        s_db_list = bx(10, 52, 104, 40);
        btn(&s_db_list, in ? IC_CHECK : IC_BASKET, in ? "ברשימה" : "לרשימה",
            in ? ui_mix(C_CARD2, C_GREEN, 110) : C_CARD2, C_INK, &RF_S);
        s_db_ings = bx(-500, -500, 0, 0);
    }
    ings_list_draw();
}
