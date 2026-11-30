// RECIPES: the shop mode. One list for all the dishes of the shop list, each for its number of people: the same item
// of many dishes is one row (the amounts added), the rows in the order of the areas of a shop. A tap marks a row (in
// the basket) and the mark stays (the save). The page of the list: the dishes, the people of each (- / +), a dish out
// (a second tap), CLEAR THE MARKS and EMPTY THE LIST (a hold of 1 s). The 3.49: columns that scroll from the right; the
// 320 x 240 frame: one column down; the Tab5: the dishes at the left, the list at the right. Included by app_recipes.c.
#define SR_MAX (ROWS_MAX + 16)
typedef struct {
    int16_t row;  // the index in s_row, or -1 - area (a head of an area)
    int16_t x, y;
} srow_t;
static srow_t s_sr[SR_MAX];
static int s_nsr;
static kscroll_t s_sks, s_lks;
static int s_slen, s_llen;
static box_t s_sb_back, s_sb_list, s_sb_home, s_sb_clear, s_sb_empty;
static int s_ask_out = -1;  // the page of the list: the dish of a first tap on its X (a second tap takes it out)
static int64_t s_ask_t;
static int s_hold_btn;  // 1 = CLEAR THE MARKS, 2 = EMPTY THE LIST (a hold of 1 s)
static int64_t s_hold_bt0;
#define SHOLD_MS 1000
static void listp_layout(void);

static int shop_row_h(void)
{
    return s_ly == LY_BAR ? 40 : s_ly == LY_TAB || s_ly == LY_ROUND ? 46 : 44;
}
static box_t shop_view(void)
{
    if (s_ly == LY_BAR) {
        return bx(10, 48, gfx_w - 20, gfx_h - 50);
    }
    if (s_ly == LY_ROUND) {
        return bx(RK(66), RK(106), gfx_w - 2 * RK(66), RK(284));
    }
    if (s_ly == LY_TAB) {
        return bx(318, 64, gfx_w - 330, gfx_h - 68);
    }
    return bx(6, 52, gfx_w - 12, gfx_h - 54);
}
static void shop_layout(void)
{
    list_build();
    const box_t v = shop_view();
    const int rh = shop_row_h();
    s_nsr = 0;
    int last_area = -1;
    for (int i = 0; i < s_nrow && s_nsr < SR_MAX - 1; i++) {
        const int a = RC_ING[s_row[i].ing].area;
        if (a != last_area) {
            s_sr[s_nsr++].row = (int16_t)(-1 - a);
            last_area = a;
        }
        s_sr[s_nsr++].row = (int16_t)i;
    }
    if (s_ly == LY_BAR) {
        const int per = v.h / rh, cw = 206;
        int c = 0, k = 0;
        for (int i = 0; i < s_nsr; i++) {
            // a head never at the end of a column
            if (s_sr[i].row < 0 && k == per - 1) {
                c++;
                k = 0;
            }
            s_sr[i].x = (int16_t)(c * cw);
            s_sr[i].y = (int16_t)(k * rh);
            if (++k == per) {
                k = 0;
                c++;
            }
        }
        s_slen = (c + (k ? 1 : 0)) * cw;
        ks_init(&s_sks, (float)v.w, (float)(s_slen > v.w ? s_slen - v.w : 0));
    } else {
        for (int i = 0; i < s_nsr; i++) {
            s_sr[i].x = 0;
            s_sr[i].y = (int16_t)(i * rh);
        }
        s_slen = s_nsr * rh + 8;
        ks_init(&s_sks, (float)v.h, (float)(s_slen > v.h ? s_slen - v.h : 0));
    }
}
static box_t sr_box(const srow_t *r)
{
    const box_t v = shop_view();
    const int p = ks_ipos(&s_sks), rh = shop_row_h();
    if (s_ly == LY_BAR) {
        return bx(v.x + v.w - r->x - 200 + p, v.y + r->y, 200, rh - 4);
    }
    return bx(v.x, v.y + r->y - p, v.w, rh - 4);
}
static void shop_enter(void)
{
    s_ly = ly_now();
    const float keep = s_sks.max > 0 ? ks_pos(&s_sks) : 0;
    shop_layout();
    ks_jump(&s_sks, keep);
    s_hold_btn = 0;
}
static bool shop_moving(void)
{
    return ks_moving(&s_sks) || ks_moving(&s_lks) || s_hold_btn;
}
static void shop_update(int64_t now)
{
    ks_update(&s_sks, now);
    ks_update(&s_lks, now);
    if (s_hold_btn && now - s_hold_bt0 >= SHOLD_MS) {
        if (s_hold_btn == 1) {
            memset(S.marks, 0, sizeof S.marks);
        } else {
            S.nlist = 0;
        }
        s_hold_btn = 0;
        save_soon();
        fx(FX_PAGE, 50);
        shop_layout();
        listp_layout();
    }
    if (s_ask_out >= 0 && now - s_ask_t > 3000) {
        s_ask_out = -1;
    }
}
static void row_toggle(int r)
{
    const int ing = s_row[r].ing;
    const bool on = !bit_get(S.marks, ing);
    bit_put(S.marks, ing, on);
    s_row_done = 0;
    for (int i = 0; i < s_nrow; i++) {
        s_row_done += bit_get(S.marks, s_row[i].ing);
    }
    save_soon();
    fx(on ? FX_CHECK : FX_TAP, on ? 50 : 36);
}
static void hold_btn_input(const input_event_t *ev)
{
    if (ev->kind == IN_DOWN) {
        if (in_box(&s_sb_clear, ev->x, ev->y, 2)) {
            s_hold_btn = 1;
        } else if (in_box(&s_sb_empty, ev->x, ev->y, 2)) {
            s_hold_btn = 2;
        } else {
            s_hold_btn = 0;
        }
        s_hold_bt0 = ev->t_ms;
    } else if (ev->kind == IN_UP || (ev->kind == IN_MOVE && s_hold_btn &&
                                     !in_box(s_hold_btn == 1 ? &s_sb_clear : &s_sb_empty, ev->x, ev->y, 8))) {
        s_hold_btn = 0;
    }
}
static void listp_input_tab(const input_event_t *ev);
static void shop_input(const input_event_t *ev)
{
    const box_t v = shop_view();
    const float axis = s_ly == LY_BAR ? -(float)ev->x : (float)ev->y;
    hold_btn_input(ev);
    if (s_ly == LY_TAB) {
        listp_input_tab(ev);
    }
    if (ev->kind == IN_DOWN && in_box(&v, ev->x, ev->y, 0)) {
        ks_down(&s_sks, axis, ev->t_ms);
    } else if (ev->kind == IN_MOVE && ks_move(&s_sks, axis, ev->t_ms)) {
        input_tap_cancel();
    } else if (ev->kind == IN_UP) {
        ks_up(&s_sks, ev->t_ms);
    } else if (ev->kind == IN_TAP) {
        if (in_box(&s_sb_back, ev->x, ev->y, 4)) {
            fx(FX_PAGE, 40);
            go(S_HOME);
        } else if (in_box(&s_sb_list, ev->x, ev->y, 4)) {
            fx(FX_PAGE, 40);
            go(S_LIST);
        } else if (in_box(&s_sb_home, ev->x, ev->y, 4)) {
            fx(FX_PAGE, 40);
            go(S_HOME);
        } else if (in_box(&v, ev->x, ev->y, 0) && ks_tap_ok(&s_sks)) {
            for (int i = 0; i < s_nsr; i++) {
                const box_t b = sr_box(&s_sr[i]);
                if (s_sr[i].row >= 0 && in_box(&b, ev->x, ev->y, 2)) {
                    row_toggle(s_sr[i].row);
                    return;
                }
            }
        }
    }
}
static void shop_row_draw(const srow_t *r, const box_t *b)
{
    if (r->row < 0) {
        const int a = -1 - r->row;
        tx_line(&RF_M, b->x + b->w - 6, b->y + b->h - 9, RC_AREA[a], C_ACC, 0);
        shade_h(b->x, b->y + b->h - 3, b->w - 4, 2, C_ACC, 2, 18);
        return;
    }
    const row_t *w = &s_row[r->row];
    tgt_add(b);
    const bool on = bit_get(S.marks, w->ing);
    rr(b->x, b->y, b->w, b->h, 12, pressed(b) ? C_CARD2 : on ? ui_mix(C_BG, C_BG2, 120) : C_BG2);
    const int cs = b->h - 14, cx = b->x + b->w - 8 - cs / 2, cy = b->y + b->h / 2;
    if (on) {
        circ(cx, cy, cs / 2, C_GREEN, 32);
        icon(IC_CHECK, cx, cy, cs * 3 / 4, C_DARK);
    } else {
        circ(cx, cy, cs / 2, C_FAINT, 32);
        circ(cx, cy, cs / 2 - 2, C_BG2, 32);
    }
    char a[32];
    a[0] = 0;
    if (w->unit != RC_U_TASTE && w->qty >= 0) {
        fmt_amount(a, sizeof a, w->qty, w->unit);
    }
    const kfont_t *f = s_ly == LY_TAB || s_ly == LY_ROUND ? &RF_L : &RF_M;
    const int xr = cx - cs / 2 - 8;
    const int aw = *a ? tx_width(&RF_S, a) + 8 : 0;
    const int nw = xr - b->x - 6 - aw;
    tx_line_cut(f, xr, b->y + b->h / 2 + f->asc / 3 + 1, RC_ING[w->ing].name, on ? C_FAINT : C_INK, 0, nw);
    if (*a) {
        tx_line(&RF_S, b->x + 8, b->y + b->h / 2 + 5, a, on ? C_FAINT : C_ACC2, 2);
    }
    if (on) {
        const int tw = tx_width(f, RC_ING[w->ing].name);
        rr(xr - (tw < nw ? tw : nw), b->y + b->h / 2 - 1, tw < nw ? tw : nw, 2, 0, C_FAINT);
    }
}
static void shop_summary(char *b, int n)
{
    snprintf(b, (size_t)n, "%d מתכונים · %d פריטים · %d בסל", S.nlist, s_nrow, s_row_done);
}
static void shop_empty(int x, int y, int w)
{
    icon(IC_BASKET, x + w / 2, y + 26, 44, C_FAINT);
    tx_line(&RF_L, x + w / 2, y + 74, "הרשימה ריקה", C_INK, 1);
    tx_line(&RF_S, x + w / 2, y + 98, "בדף של מנה: 'לרשימה'", C_DIM, 1);
}
static void listp_render_tab(int64_t now);
static void shop_render(int64_t now)
{
    bg_draw();
    char sum[80];
    shop_summary(sum, sizeof sum);
    s_sb_home = s_sb_clear = s_sb_empty = bx(-500, -500, 0, 0);
    if (s_ly == LY_BAR) {
        s_sb_back = bx(gfx_w - 66, 4, 58, 40);
        btn(&s_sb_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
        tx_line(&RF_L, gfx_w - 78, 26, "רשימת קניות", C_INK, 0);
        tx_line(&RF_S, gfx_w - 78, 43, sum, C_DIM, 0);
        char b[32];
        snprintf(b, sizeof b, "המתכונים · %d", S.nlist);
        s_sb_list = bx(10, 4, 170, 40);
        btn(&s_sb_list, IC_LIST, b, C_CARD2, C_INK, &RF_M);
    } else if (s_ly == LY_TAB) {
        s_sb_back = bx(gfx_w - 64, 8, 54, 46);
        btn(&s_sb_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
        tx_line(&RF_XL, gfx_w - 78, 36, "רשימת קניות", C_INK, 0);
        tx_line(&RF_S, gfx_w - 78, 56, sum, C_DIM, 0);
        s_sb_list = bx(-500, -500, 0, 0);
        listp_render_tab(now);
    } else if (s_ly == LY_ROUND) {
        // the name and the sum in the top cap, back and THE DISHES on the bottom cap
        tx_line(&RF_XL, gfx_w / 2, RK(64), "רשימת קניות", C_INK, 1);
        tx_line_cut(&RF_M, gfx_w / 2, RK(92), sum, C_DIM, 1, RK(330));
        const int y = gfx_h - RK(68);
        s_sb_list = bx(gfx_w / 2 - 48 - 8, y, 48, 48);
        s_sb_back = bx(gfx_w / 2 + 8, y, 48, 48);
        btn(&s_sb_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
        btn(&s_sb_list, IC_LIST, NULL, C_CARD2, C_INK, &RF_S);
        if (S.nlist) {
            badge(s_sb_list.x + 42, s_sb_list.y + 6, S.nlist);
        }
    } else {
        s_sb_back = bx(gfx_w - 54, 4, 48, 42);
        btn(&s_sb_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
        tx_line(&RF_L, gfx_w - 64, 24, "רשימת קניות", C_INK, 0);
        tx_line_cut(&RF_S, gfx_w - 64, 43, sum, C_DIM, 0, gfx_w - 130);
        s_sb_list = bx(6, 4, 54, 42);
        btn(&s_sb_list, IC_LIST, NULL, C_CARD2, C_INK, &RF_S);
    }
    const box_t v = shop_view();
    if (!s_nrow) {
        shop_empty(v.x, v.y, v.w);
        if (s_ly != LY_TAB) {
            s_sb_home = bx(v.x + v.w / 2 - 90, v.y + v.h - 48, 180, 42);
            if (s_ly == LY_BAR) {
                s_sb_home = bx(v.x + 20, v.y + 30, 170, 44);
            }
            btn(&s_sb_home, IC_GRID, "למתכונים", C_ACC, C_DARK, &RF_M);
        }
        return;
    }
    clip_set(v.x, v.y, v.x + v.w, v.y + v.h);
    for (int i = 0; i < s_nsr; i++) {
        const box_t b = sr_box(&s_sr[i]);
        if (b.x + b.w < v.x || b.x > v.x + v.w || b.y + b.h < v.y || b.y > v.y + v.h) {
            continue;
        }
        shop_row_draw(&s_sr[i], &b);
    }
    clip_all();
}

// ---------------------------------------------------------------- the page of the list (the dishes and their people)
static box_t s_lb_minus[LIST_MAX], s_lb_plus[LIST_MAX], s_lb_out[LIST_MAX], s_lb_card[LIST_MAX];
static box_t listp_view(void)
{
    if (s_ly == LY_BAR) {
        return bx(92, 6, gfx_w - 184, gfx_h - 8);
    }
    if (s_ly == LY_TAB) {
        return bx(10, 64, 296, gfx_h - 68);
    }
    if (s_ly == LY_ROUND) {
        return bx(RK(66), RK(98), gfx_w - 2 * RK(66), RK(236));
    }
    return bx(6, 52, gfx_w - 12, gfx_h - 104);
}
static int listp_item(void)
{
    return s_ly == LY_BAR ? 176 : s_ly == LY_TAB ? 104 : 58;
}
static void listp_layout(void)
{
    const box_t v = listp_view();
    s_llen = S.nlist * (listp_item() + 10);
    const float view = s_ly == LY_BAR ? v.w : v.h;
    ks_init(&s_lks, view, s_llen > view ? s_llen - view : 0);
}
static void listp_enter(void)
{
    s_ly = ly_now();
    listp_layout();
    s_ask_out = -1;
    s_hold_btn = 0;
}
static box_t listp_box(int i)
{
    const box_t v = listp_view();
    const int p = ks_ipos(&s_lks), it = listp_item();
    if (s_ly == LY_BAR) {
        return bx(v.x + v.w - (i + 1) * (it + 10) + 10 + p, v.y, it, v.h);
    }
    return bx(v.x, v.y + i * (it + 10) - p, v.w, it);
}
static bool listp_tap(int x, int y)
{
    for (int i = 0; i < S.nlist; i++) {
        const int d = S.list[i];
        int sv = serves_of(d);
        if (in_box(&s_lb_plus[i], x, y, 3) && sv < 24) {
            S.serves[d] = (uint8_t)(sv + 1);
        } else if (in_box(&s_lb_minus[i], x, y, 3) && sv > 1) {
            S.serves[d] = (uint8_t)(sv - 1);
        } else if (in_box(&s_lb_out[i], x, y, 3)) {
            if (s_ask_out == d) {
                list_remove(d);
                s_ask_out = -1;
                listp_layout();
                shop_layout();
                fx(FX_PAGE, 40);
                return true;
            }
            s_ask_out = d;
            s_ask_t = s_now;
            fx(FX_TAP, 30);
            return true;
        } else if (in_box(&s_lb_card[i], x, y, 0)) {
            s_dish = d;
            fx(FX_PAGE, 40);
            go(S_DISH);
            return true;
        } else {
            continue;
        }
        save_soon();
        fx(FX_TAP, 40);
        shop_layout();
        return true;
    }
    return false;
}
static void listp_input_tab(const input_event_t *ev)
{
    const box_t v = listp_view();
    if (ev->kind == IN_DOWN && in_box(&v, ev->x, ev->y, 0)) {
        ks_down(&s_lks, (float)ev->y, ev->t_ms);
    } else if (ev->kind == IN_MOVE && ks_move(&s_lks, (float)ev->y, ev->t_ms)) {
        input_tap_cancel();
    } else if (ev->kind == IN_UP) {
        ks_up(&s_lks, ev->t_ms);
    } else if (ev->kind == IN_TAP && ks_tap_ok(&s_lks)) {
        listp_tap(ev->x, ev->y);
    }
}
static void listp_input(const input_event_t *ev)
{
    const box_t v = listp_view();
    const float axis = s_ly == LY_BAR ? -(float)ev->x : (float)ev->y;
    hold_btn_input(ev);
    if (ev->kind == IN_DOWN && in_box(&v, ev->x, ev->y, 0)) {
        ks_down(&s_lks, axis, ev->t_ms);
    } else if (ev->kind == IN_MOVE && ks_move(&s_lks, axis, ev->t_ms)) {
        input_tap_cancel();
    } else if (ev->kind == IN_UP) {
        ks_up(&s_lks, ev->t_ms);
    } else if (ev->kind == IN_TAP) {
        if (in_box(&s_sb_back, ev->x, ev->y, 4)) {
            fx(FX_PAGE, 40);
            go(S_SHOP);
        } else if (ks_tap_ok(&s_lks)) {
            listp_tap(ev->x, ev->y);
        }
    }
}
// a key of a hold of 1 s: its fill shows the time
static void hold_btn_draw(box_t *b, int id, int ic, const char *label)
{
    btn(b, ic, label, C_CARD2, C_INK, &RF_S);
    if (s_hold_btn == id) {
        const int fw = (int)(b->w * (s_now - s_hold_bt0) / SHOLD_MS);
        clip_set(b->x + b->w - (fw > b->w ? b->w : fw), b->y, b->x + b->w, b->y + b->h);
        rr_fill(b->x, b->y, b->w, b->h, b->h / 2 > 22 ? 22 : b->h / 2, C_RED, 18);
        clip_all();
    }
}
// one dish of the list: its photo (the 3.49 and the Tab5), its name, - N +, and X
static void listp_item_draw(int i, const box_t *b, int64_t now)
{
    const int d = S.list[i];
    const int sv = serves_of(d);
    char n[24];
    snprintf(n, sizeof n, sv == 1 ? "מנה אחת" : "%d מנות", sv);
    s_lb_card[i] = *b;
    if (s_ly == LY_BAR) {
        const int pw = CARD_W, ph = CARD_PH;
        const pic_t *p = pic_get(pic_dish(d, "c"));
        const int px = b->x + (b->w - pw) / 2;
        if (p) {
            pic_draw(p, px, b->y, 12, 32);
        } else {
            pic_hole(px, b->y, pw, ph, 12, RC_DISH[d].kind, now);
        }
        shade_v(px, b->y + ph - 30, pw, 30, C_DARK, 0, 26);
        tx_line_cut(&RF_M, px + pw - 8, b->y + ph - 8, RC_DISH[d].name, C_INK, 0, pw - 44);
        s_lb_out[i] = bx(px + 2, b->y + 2, 38, 38);
        const int sy = b->y + ph + 6, kh = 40;
        s_lb_plus[i] = bx(b->x + b->w - kh, sy, kh, kh);
        s_lb_minus[i] = bx(b->x, sy, kh, kh);
        tx_line(&RF_M, b->x + b->w / 2, sy + kh / 2 + 6, n, C_INK, 1);
    } else if (s_ly == LY_TAB) {
        rr(b->x, b->y, b->w, b->h, 12, C_BG2);
        const pic_t *p = pic_get(pic_dish(d, "c"));
        const int px = b->x + b->w - CARD_W - 8, py = b->y + 8;
        if (p) {
            pic_draw(p, px, py, 10, 32);
        } else {
            pic_hole(px, py, CARD_W, CARD_PH, 10, RC_DISH[d].kind, now);
        }
        s_lb_out[i] = bx(px + 2, py + 2, 38, 38);
        const int lw = b->w - CARD_W - 24, lr = px - 8;
        tx_line_cut(&RF_M, lr, b->y + 26, RC_DISH[d].name, C_INK, 0, lw);
        tx_line(&RF_S, lr, b->y + 48, n, C_ACC2, 0);
        s_lb_plus[i] = bx(lr - 40, b->y + 58, 40, 40);
        s_lb_minus[i] = bx(lr - lw, b->y + 58, 40, 40);
    } else {
        rr(b->x, b->y, b->w, b->h, 12, C_BG2);
        tx_line_cut(&RF_M, b->x + b->w - 12, b->y + 24, RC_DISH[d].name, C_INK, 0, b->w - 140);
        tx_line(&RF_S, b->x + b->w - 12, b->y + 46, RC_KITCHEN[RC_DISH[d].kitchen], C_DIM, 0);
        s_lb_out[i] = bx(b->x + 4, b->y + 9, 40, 40);
        s_lb_plus[i] = bx(b->x + 54, b->y + 9, 40, 40);
        s_lb_minus[i] = bx(b->x + 134, b->y + 9, 40, 40);
        tx_line(&RF_S, b->x + 114, b->y + 34, n, C_INK, 1);
    }
    btn(&s_lb_plus[i], IC_PLUS, NULL, C_CARD2, C_INK, &RF_S);
    btn(&s_lb_minus[i], IC_MINUS, NULL, C_CARD2, sv > 1 ? C_INK : C_FAINT, &RF_S);
    const bool ask = s_ask_out == d;
    tgt_add(&s_lb_out[i]);
    circ(s_lb_out[i].x + s_lb_out[i].w / 2, s_lb_out[i].y + s_lb_out[i].h / 2, s_lb_out[i].w / 2, ask ? C_RED : C_DARK,
         ask ? 32 : 22);
    icon(ask ? IC_TRASH : IC_CLOSE, s_lb_out[i].x + s_lb_out[i].w / 2, s_lb_out[i].y + s_lb_out[i].h / 2,
         s_lb_out[i].w / 2, C_INK);
}
static void listp_items(int64_t now)
{
    const box_t v = listp_view();
    clip_set(v.x, v.y, v.x + v.w, v.y + v.h);
    for (int i = 0; i < S.nlist; i++) {
        const box_t b = listp_box(i);
        if (b.x + b.w < v.x || b.x > v.x + v.w || b.y + b.h < v.y || b.y > v.y + v.h) {
            for (int k = 0; k < 1; k++) {
                s_lb_plus[i] = s_lb_minus[i] = s_lb_out[i] = s_lb_card[i] = bx(-500, -500, 0, 0);
            }
            continue;
        }
        listp_item_draw(i, &b, now);
    }
    clip_all();
}
static void listp_render_tab(int64_t now)
{
    // the Tab5: the dishes of the list in the left column of the shop page
    rr(6, 60, 304, gfx_h - 64, 14, ui_mix(C_BG, C_BG2, 140));
    listp_items(now);
    s_sb_clear = bx(10, 8, 144, 46);
    s_sb_empty = bx(162, 8, 144, 46);
    hold_btn_draw(&s_sb_clear, 1, IC_CHECK, "נקה סימון");
    hold_btn_draw(&s_sb_empty, 2, IC_TRASH, "רוקן");
}
static void listp_render(int64_t now)
{
    bg_draw();
    if (s_ly == LY_BAR) {
        s_sb_back = bx(gfx_w - 84, 40, 76, 60);
        btn_tall(&s_sb_back, IC_BACK, "לרשימה", C_CARD2, C_INK, &RF_S);
        s_sb_clear = bx(8, 40, 76, 60);
        s_sb_empty = bx(8, 108, 76, 60);
        hold_btn_draw(&s_sb_clear, 1, -1, "נקה סימון");
        hold_btn_draw(&s_sb_empty, 2, -1, "רוקן");
        tx_line(&RF_S, gfx_w - 46, 24, "המתכונים", C_DIM, 1);
    } else if (s_ly == LY_ROUND) {
        // the name in the top cap, the two keys of a hold under the list, back on the bottom cap
        tx_line(&RF_XL, gfx_w / 2, RK(70), "המתכונים ברשימה", C_INK, 1);
        const int bw = RK(160), y = gfx_h - RK(126);
        s_sb_clear = bx(gfx_w / 2 - bw - 6, y, bw, 46);
        s_sb_empty = bx(gfx_w / 2 + 6, y, bw, 46);
        hold_btn_draw(&s_sb_clear, 1, IC_CHECK, "נקה סימונים");
        hold_btn_draw(&s_sb_empty, 2, IC_TRASH, "רוקן רשימה");
        s_sb_back = bx(gfx_w / 2 - 24, gfx_h - RK(68), 48, 48);
        btn(&s_sb_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
    } else {
        s_sb_back = bx(gfx_w - 54, 4, 48, 42);
        btn(&s_sb_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
        tx_line(&RF_L, gfx_w - 64, 32, "המתכונים ברשימה", C_INK, 0);
        s_sb_clear = bx(6, gfx_h - 46, (gfx_w - 18) / 2, 42);
        s_sb_empty = bx(12 + (gfx_w - 18) / 2, gfx_h - 46, (gfx_w - 18) / 2, 42);
        hold_btn_draw(&s_sb_clear, 1, IC_CHECK, "נקה סימונים");
        hold_btn_draw(&s_sb_empty, 2, IC_TRASH, "רוקן רשימה");
    }
    if (!S.nlist) {
        const box_t v = listp_view();
        shop_empty(v.x, v.y + 6, v.w);
        return;
    }
    listp_items(now);
}
