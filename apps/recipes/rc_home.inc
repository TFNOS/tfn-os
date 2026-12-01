// RECIPES: the index: the dishes in groups (by kind or by kitchen; the favourites first), a card for each dish (its
// photo, its name, the kitchen and the time). The 3.49: one row that scrolls from the right, the group names in the
// row, a jump to the next and the last group; the side columns: SEARCH and THE SHOP LIST, the order and the title.
// The other layouts: a grid that scrolls down. Included by app_recipes.c.
#define CARD_W  140
#define CARD_PH 88
#define HE_MAX  (RC_NDISH_MAX + 16)
enum {
    HE_HEAD,
    HE_DISH
};
typedef struct {
    uint8_t kind;
    uint8_t val;   // the dish, or the group (HE_HEAD: 0..4 kinds, 0..10 kitchens, 255 = the favourites)
    uint8_t n;     // HE_HEAD: the dishes of the group
    int16_t x, y;  // the place in the list (px: from the right end on the 3.49, from the top in a grid)
    int16_t w, h;
} hent_t;
static hent_t s_he[HE_MAX];
static int s_nhe;
static kscroll_t s_hks;
static int s_hlen;  // the length of the list (px)
static box_t s_hb_search, s_hb_shop, s_hb_order, s_hb_title, s_hb_prev, s_hb_next;

static bool fav(int d)
{
    return bit_get(S.fav, d);
}
static void fmt_time(char *b, int n, int min)
{
    if (min < 60) {
        snprintf(b, (size_t)n, "%d דק'", min);
    } else if (min < 120 && min % 60 == 0) {
        snprintf(b, (size_t)n, "שעה");
    } else if (min == 120) {
        snprintf(b, (size_t)n, "שעתיים");
    } else {
        char num[12];
        fmt_num(num, sizeof num, (float)min / 60.0f, min < 600);
        snprintf(b, (size_t)n, "%s שעות", num);
    }
}
static const char *group_name(int g)
{
    if (g == 255) {
        return "המועדפים";
    }
    return S.group ? RC_KITCHEN[g] : RC_KIND[g];
}
static int group_of(int d)
{
    return S.group ? RC_DISH[d].kitchen : RC_DISH[d].kind;
}

static box_t home_view(void);
// the list: the favourites, then each group
static void home_build(void)
{
    s_nhe = 0;
    int nf = 0;
    for (int d = 0; d < RC_NDISH; d++) {
        nf += fav(d);
    }
    const int ng = S.group ? RC_NKITCHEN : RC_NKIND;
    for (int g = -1; g < ng; g++) {
        const int gv = g < 0 ? 255 : g;
        int n = 0;
        for (int d = 0; d < RC_NDISH; d++) {
            n += g < 0 ? fav(d) : group_of(d) == g;
        }
        if (!n || (g < 0 && !nf)) {
            continue;
        }
        s_he[s_nhe++] = (hent_t){HE_HEAD, (uint8_t)gv, (uint8_t)n, 0, 0, 0, 0};
        for (int d = 0; d < RC_NDISH && s_nhe < HE_MAX; d++) {
            if (g < 0 ? fav(d) : group_of(d) == g) {
                s_he[s_nhe++] = (hent_t){HE_DISH, (uint8_t)d, 0, 0, 0, 0, 0};
            }
        }
    }
    // the places
    if (s_ly == LY_BAR) {
        int x = 0;
        for (int i = 0; i < s_nhe; i++) {
            hent_t *e = &s_he[i];
            e->w = e->kind == HE_HEAD ? 104 : CARD_W;
            e->h = 128;
            e->x = (int16_t)x;
            e->y = 0;
            x += e->w + 12;
        }
        s_hlen = x - 12;
    } else {
        // (the round panel: the grid in the box of the list; the other frames: the whole width)
        const box_t v = home_view();
        const int lx = s_ly == LY_ROUND ? v.x : 0, lw = s_ly == LY_ROUND ? v.w : gfx_w;
        const int cols = s_ly == LY_TAB ? 4 : 2, gap = s_ly == LY_TAB ? 16 : 10;
        const int cw = (lw - gap * (cols + 1)) / cols, ch = CARD_PH + (s_ly == LY_TAB ? 52 : 46);
        int y = 0, c = 0;
        for (int i = 0; i < s_nhe; i++) {
            hent_t *e = &s_he[i];
            if (e->kind == HE_HEAD) {
                if (c) {
                    y += ch + gap;
                    c = 0;
                }
                e->x = (int16_t)(lx + gap);
                e->y = (int16_t)y;
                e->w = (int16_t)(lw - 2 * gap);
                e->h = 34;
                y += 34 + 6;
            } else {
                e->x = (int16_t)(lx + lw - gap - (c + 1) * (cw + gap) + gap);
                e->y = (int16_t)y;
                e->w = (int16_t)cw;
                e->h = (int16_t)ch;
                if (++c == cols) {
                    c = 0;
                    y += ch + gap;
                }
            }
        }
        s_hlen = y + (c ? ch + gap : 0);
    }
}
// the view of the list (the box in the frame)
static box_t home_view(void)
{
    if (s_ly == LY_BAR) {
        return bx(92, 40, gfx_w - 184, 132);
    }
    if (s_ly == LY_ROUND) {
        // two columns of cards in the wide middle band of the circle (the box is in the circle at all its corners)
        const int w = 2 * CARD_W + 30;
        return bx((gfx_w - w) / 2, RK(88), w, RK(300));
    }
    const int top = s_ly == LY_TAB ? 60 : 50;
    return bx(0, top, gfx_w, gfx_h - top);
}
static void home_enter(void)
{
    s_ly = ly_now();
    const float keep = s_hks.max > 0 ? ks_pos(&s_hks) : 0;
    home_build();
    const box_t v = home_view();
    const int view = s_ly == LY_BAR ? v.w : v.h;
    ks_init(&s_hks, (float)view, (float)(s_hlen > view ? s_hlen - view : 0));
    ks_jump(&s_hks, keep);
}
static bool home_moving(void)
{
    return ks_moving(&s_hks);
}
static void home_update(int64_t now)
{
    ks_update(&s_hks, now);
}
// the screen place of an entry
static box_t he_box(const hent_t *e)
{
    const box_t v = home_view();
    const int p = ks_ipos(&s_hks);
    if (s_ly == LY_BAR) {
        return bx(v.x + v.w - e->x - e->w + p, v.y, e->w, e->h);
    }
    return bx(e->x, v.y + e->y - p, e->w, e->h);
}
// jump to the group before (-1) or after (+1) the one at the start of the view
static void home_jump(int dir)
{
    const int p = ks_ipos(&s_hks);
    int cur = 0;
    for (int i = 0; i < s_nhe; i++) {
        const int at = s_ly == LY_BAR ? s_he[i].x : s_he[i].y;
        if (s_he[i].kind == HE_HEAD && at <= p + 4) {
            cur = i;
        }
    }
    int target = -1;
    if (dir > 0) {
        for (int i = cur + 1; i < s_nhe && target < 0; i++) {
            if (s_he[i].kind == HE_HEAD) {
                target = i;
            }
        }
    } else {
        const int at = s_ly == LY_BAR ? s_he[cur].x : s_he[cur].y;
        if (p > at + 8) {
            target = cur;
        } else {
            for (int i = cur - 1; i >= 0 && target < 0; i--) {
                if (s_he[i].kind == HE_HEAD) {
                    target = i;
                }
            }
        }
    }
    if (target >= 0) {
        ks_to(&s_hks, (float)(s_ly == LY_BAR ? s_he[target].x : s_he[target].y));
        fx(FX_TAP, 40);
    }
}
static void home_input(const input_event_t *ev)
{
    const box_t v = home_view();
    const float axis = s_ly == LY_BAR ? -(float)ev->x : (float)ev->y;
    const bool in_list = in_box(&v, ev->x, ev->y, 0);
    if (ev->kind == IN_DOWN && in_list) {
        ks_down(&s_hks, axis, ev->t_ms);
    } else if (ev->kind == IN_MOVE) {
        if (ks_move(&s_hks, axis, ev->t_ms)) {
            input_tap_cancel();
        }
    } else if (ev->kind == IN_UP) {
        ks_up(&s_hks, ev->t_ms);
    } else if (ev->kind == IN_TAP) {
        if (in_box(&s_hb_search, ev->x, ev->y, 4)) {
            fx(FX_PAGE, 50);
            go(S_SEARCH);
        } else if (in_box(&s_hb_shop, ev->x, ev->y, 4)) {
            fx(FX_PAGE, 50);
            go(S_SHOP);
        } else if (in_box(&s_hb_order, ev->x, ev->y, 4)) {
            S.group ^= 1;
            save_soon();
            fx(FX_TAP, 50);
            ks_jump(&s_hks, 0);
            home_enter();
            fade_start();
        } else if (in_box(&s_hb_title, ev->x, ev->y, 4)) {
            go(S_TITLE);
        } else if (in_box(&s_hb_prev, ev->x, ev->y, 4)) {
            home_jump(-1);
        } else if (in_box(&s_hb_next, ev->x, ev->y, 4)) {
            home_jump(1);
        } else if (in_list && ks_tap_ok(&s_hks)) {
            for (int i = 0; i < s_nhe; i++) {
                const box_t b = he_box(&s_he[i]);
                if (s_he[i].kind == HE_DISH && in_box(&b, ev->x, ev->y, 4)) {
                    fx(FX_PAGE, 50);
                    s_dish = s_he[i].val;
                    go(S_DISH);
                    return;
                }
            }
        }
    }
}

// one card: the photo, the name, the kitchen and the time
static void card_draw(const box_t *b, int d, int64_t now)
{
    tgt_add(b);
    const rc_dish_t *r = &RC_DISH[d];
    const bool p = pressed(b);
    const int px = b->x + (b->w - CARD_W) / 2;
    rr(px - 2, b->y - 2 + (p ? 2 : 0), CARD_W + 4, CARD_PH + 4, 14, p ? C_ACC : C_DARK);
    const pic_t *pc = pic_get(pic_dish(d, "c"));
    if (pc) {
        pic_draw(pc, px, b->y + (p ? 2 : 0), 12, 32);
    } else {
        pic_hole(px, b->y, CARD_W, CARD_PH, 12, r->kind, now);
        static const kfont_t *const PF[] = {&RF_XXL, &RF_XL, &RF_L};
        const kfont_t *pf = tx_fit(PF, 3, r->name, CARD_W - 16);
        tx_line(pf, px + CARD_W / 2, b->y + CARD_PH / 2 + pf->asc / 3, r->name, C_FAINT, 1);
    }
    if (fav(d)) {
        circ(px + 16, b->y + 16, 12, C_DARK, 20);
        icon(IC_HEART, px + 16, b->y + 17, 16, C_RED);
    }
    if (list_find(d) >= 0) {
        circ(px + 42, b->y + 16, 12, C_DARK, 20);
        icon(IC_BASKET, px + 42, b->y + 16, 16, C_ACC2);
    }
    const int xr = b->x + b->w - (b->w - CARD_W) / 2 - 2;
    tx_line_cut(&RF_M, xr, b->y + CARD_PH + 22, r->name, C_INK, 0, CARD_W - 4);
    char t[24], m[48];
    fmt_time(t, sizeof t, r->total);
    snprintf(m, sizeof m, "%s · %s", RC_KITCHEN[r->kitchen], t);
    tx_line_cut(&RF_S, xr, b->y + CARD_PH + 40, m, C_DIM, 0, CARD_W - 4);
}
static void head_draw(const box_t *b, const hent_t *e)
{
    const uint16_t c = e->val == 255 ? C_RED : S.group ? kitchen_col(e->val) : kind_col(e->val);
    char n[16];
    snprintf(n, sizeof n, "%d", e->n);
    if (s_ly == LY_BAR) {
        rr(b->x, b->y, b->w, CARD_PH, 14, ui_mix(C_BG2, c, 70));
        rr(b->x + b->w - 8, b->y + 12, 4, CARD_PH - 24, 2, c);
        const kfont_t *f = tx_width(&RF_L, group_name(e->val)) <= b->w - 22 ? &RF_L : &RF_M;
        tx_line(f, b->x + b->w - 18, b->y + 40, group_name(e->val), C_INK, 0);
        tx_line(&RF_S, b->x + b->w - 18, b->y + 64, e->val == 255 ? "שמורים" : "מנות", C_DIM, 0);
        tx_line(&RF_XL, b->x + 14, b->y + CARD_PH - 12, n, c, 2);
        if (e->val == 255) {
            icon(IC_HEART, b->x + 24, b->y + 24, 22, C_RED);
        }
    } else {
        rr(b->x, b->y, b->w, b->h, 12, ui_mix(C_BG2, c, 60));
        rr(b->x + b->w - 10, b->y + 7, 4, b->h - 14, 2, c);
        tx_line(&RF_L, b->x + b->w - 22, b->y + 25, group_name(e->val), C_INK, 0);
        tx_line(&RF_M, b->x + 14, b->y + 24, n, c, 2);
    }
}
static void home_side_bar(void)
{
    // the 3.49: the two side columns and the jump of the groups
    s_hb_search = bx(8, 40, 76, 60);
    s_hb_shop = bx(8, 108, 76, 60);
    btn_tall(&s_hb_search, IC_SEARCH, "חיפוש", C_CARD2, C_INK, &RF_S);
    btn_tall(&s_hb_shop, IC_BASKET, "קניות", C_CARD2, C_INK, &RF_S);
    if (S.nlist) {
        badge(s_hb_shop.x + 64, s_hb_shop.y + 10, S.nlist);
    }
    s_hb_order = bx(gfx_w - 84, 40, 76, 60);
    s_hb_title = bx(gfx_w - 84, 108, 76, 60);
    btn_tall(&s_hb_order, S.group ? IC_GLOBE : IC_GRID, S.group ? "לפי מטבח" : "לפי סוג", C_CARD2, C_ACC2, &RF_S);
    btn_tall(&s_hb_title, IC_POT, "פתיחה", C_CARD2, C_INK, &RF_S);
    // the top line: the group in view, and the jumps (the next group is to the left in a Hebrew row)
    const box_t v = home_view();
    const int p = ks_ipos(&s_hks);
    int cur = 0;
    for (int i = 0; i < s_nhe; i++) {
        if (s_he[i].kind == HE_HEAD && s_he[i].x <= p + 60) {
            cur = i;
        }
    }
    s_hb_next = bx(v.x, 2, 56, 34);
    s_hb_prev = bx(v.x + v.w - 56, 2, 56, 34);
    btn(&s_hb_next, IC_CHEV_L, NULL, C_BG2, C_INK, &RF_S);
    btn(&s_hb_prev, IC_CHEV_R, NULL, C_BG2, C_INK, &RF_S);
    char b[48];
    snprintf(b, sizeof b, "%s · %d", group_name(s_he[cur].val), s_he[cur].n);
    tx_line(&RF_L, gfx_w / 2, 27, b, C_INK, 1);
}
static void home_top_bar(void)
{
    // the grid layouts: a bar with the name and three keys
    const int h = s_ly == LY_TAB ? 60 : 50, k = s_ly == LY_TAB ? 50 : 44;
    gfx_fill_rect(0, 0, gfx_w, h, C_BG2);
    icon(IC_POT, gfx_w - 26, h / 2, 30, C_ACC);
    tx_line(s_ly == LY_TAB ? &RF_XL : &RF_L, gfx_w - 48, h / 2 + 9, "מתכונים", C_INK, 0);
    s_hb_search = bx(6, (h - k) / 2, k, k);
    s_hb_shop = bx(18 + k, (h - k) / 2, k, k);
    s_hb_order = bx(30 + 2 * k, (h - k) / 2, k, k);
    s_hb_title = bx(-500, -500, 0, 0);
    s_hb_prev = s_hb_next = s_hb_title;
    btn(&s_hb_search, IC_SEARCH, NULL, C_CARD2, C_INK, &RF_S);
    btn(&s_hb_shop, IC_BASKET, NULL, C_CARD2, C_INK, &RF_S);
    btn(&s_hb_order, S.group ? IC_GLOBE : IC_GRID, NULL, C_CARD2, C_ACC2, &RF_S);
    if (S.nlist) {
        badge(s_hb_shop.x + k - 6, s_hb_shop.y + 8, S.nlist);
    }
    if (s_ly == LY_TAB) {
        tx_line(&RF_S, 38 + 3 * k, h / 2 + 5, S.group ? "לפי מטבח" : "לפי סוג", C_DIM, 2);
    }
}
static void home_round_bar(void)
{
    // the round panel: the name in the top cap, the three keys on the bottom cap
    const int tw = tx_width(&RF_XL, "מתכונים"), xr = gfx_w / 2 + (tw + 40) / 2, k = 48;
    icon(IC_POT, xr - 15, RK(58), 30, C_ACC);
    tx_line(&RF_XL, xr - 40, RK(68), "מתכונים", C_INK, 0);
    const int y = gfx_h - RK(70), x0 = gfx_w / 2 - (3 * k + 2 * 14) / 2;
    s_hb_search = bx(x0, y, k, k);
    s_hb_shop = bx(x0 + k + 14, y, k, k);
    s_hb_order = bx(x0 + 2 * (k + 14), y, k, k);
    s_hb_title = bx(-500, -500, 0, 0);
    s_hb_prev = s_hb_next = s_hb_title;
    btn(&s_hb_search, IC_SEARCH, NULL, C_CARD2, C_INK, &RF_S);
    btn(&s_hb_shop, IC_BASKET, NULL, C_CARD2, C_INK, &RF_S);
    btn(&s_hb_order, S.group ? IC_GLOBE : IC_GRID, NULL, C_CARD2, C_ACC2, &RF_S);
    if (S.nlist) {
        badge(s_hb_shop.x + k - 6, s_hb_shop.y + 6, S.nlist);
    }
}
static void home_render(int64_t now)
{
    bg_draw();
    const box_t v = home_view();
    clip_set(v.x, v.y, v.x + v.w, v.y + v.h);
    for (int i = 0; i < s_nhe; i++) {
        const box_t b = he_box(&s_he[i]);
        if (b.x + b.w < v.x || b.x > v.x + v.w || b.y + b.h < v.y || b.y > v.y + v.h) {
            continue;
        }
        if (s_he[i].kind == HE_HEAD) {
            head_draw(&b, &s_he[i]);
        } else {
            card_draw(&b, s_he[i].val, now);
        }
    }
    // a soft edge where the list goes under the bars
    if (s_ly == LY_BAR) {
        shade_h(v.x, v.y, 16, v.h, C_BG, 24, 0);
        shade_h(v.x + v.w - 16, v.y, 16, v.h, C_BG, 0, 24);
    } else if (s_ly == LY_ROUND) {
        shade_v(v.x, v.y, v.w, 14, C_BG, 24, 0);
        shade_v(v.x, v.y + v.h - 14, v.w, 14, C_BG, 0, 24);
    }
    clip_all();
    if (s_ly == LY_BAR) {
        home_side_bar();
    } else if (s_ly == LY_ROUND) {
        home_round_bar();
    } else {
        home_top_bar();
    }
}
