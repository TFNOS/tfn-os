// RECIPES: the search by Hebrew letters: a keyboard of the 22 letters (from the right, in the order of the alef-bet),
// a space and a delete key; the results change with each letter: first the dishes whose name has the letters, then the
// dishes with an ingredient of that name ("חציל" finds the dishes with eggplant). The final letters are the same as the
// normal ones in the match. Included by app_recipes.c.
#define Q_MAX 24
static uint16_t s_q[Q_MAX];
static int s_nq;
static int s_res[RC_NDISH_MAX];
static int s_nres, s_nres_name;
static kscroll_t s_qks;
static box_t s_qb_back, s_qb_key[24], s_qb_res[RC_NDISH_MAX];
static int s_qlen;
static int s_qkey = -1;   // the key under the finger (it types at the lift: the finger can slide to the right key)
static int64_t s_qkey_t;  // the finger came on the keys (the preview shows after 0.2 s)

static box_t res_view(void);
static int key_at(int x, int y)
{
    for (int i = 0; i < 24; i++) {
        if (in_box(&s_qb_key[i], x, y, 1)) {
            return i;
        }
    }
    return -1;
}

static uint16_t heb_norm(uint16_t c)
{
    switch (c) {
    case 0x5DA:
        return 0x5DB;  // ך -> כ
    case 0x5DD:
        return 0x5DE;  // ם -> מ
    case 0x5DF:
        return 0x5E0;  // ן -> נ
    case 0x5E3:
        return 0x5E4;  // ף -> פ
    case 0x5E5:
        return 0x5E6;  // ץ -> צ
    default:
        return c;
    }
}
static bool has_query(const char *s)
{
    if (!s_nq) {
        return true;
    }
    uint16_t cp[TX_MAX];
    const int n = tx_decode(s, cp, TX_MAX);
    for (int i = 0; i + s_nq <= n; i++) {
        int k = 0;
        while (k < s_nq && heb_norm(cp[i + k]) == heb_norm(s_q[k])) {
            k++;
        }
        if (k == s_nq) {
            return true;
        }
    }
    return false;
}
static void search_run(void)
{
    s_nres = 0;
    for (int d = 0; d < RC_NDISH; d++) {
        if (has_query(RC_DISH[d].name)) {
            s_res[s_nres++] = d;
        }
    }
    s_nres_name = s_nres;
    if (s_nq >= 2) {
        for (int d = 0; d < RC_NDISH; d++) {
            if (has_query(RC_DISH[d].name)) {
                continue;
            }
            for (int i = 0; i < RC_DISH[d].ni; i++) {
                if (has_query(RC_ING[RC_DI[RC_DISH[d].i0 + i].ing].name)) {
                    s_res[s_nres++] = d;
                    break;
                }
            }
        }
    }
    // the places of the results (chips on the 3.49 and the 320 x 240 frame, cards on the Tab5)
    int pos = 0;
    for (int i = 0; i < s_nres; i++) {
        const int w = s_ly == LY_TAB ? CARD_W : tx_width(&RF_M, RC_DISH[s_res[i]].name) + 28;
        s_qb_res[i] = bx(pos, 0, w, 0);
        pos += w + (s_ly == LY_TAB ? 14 : 8);
    }
    if (s_ly == LY_BOX || s_ly == LY_ROUND) {
        // two rows of chips that scroll from the right
        int x0 = 0, x1 = 0;
        for (int i = 0; i < s_nres; i++) {
            int *x = x0 <= x1 ? &x0 : &x1;
            s_qb_res[i].y = (int16_t)(x == &x0 ? 0 : 1);
            s_qb_res[i].x = (int16_t)*x;
            *x += s_qb_res[i].w + 8;
        }
        pos = x0 > x1 ? x0 : x1;
    }
    s_qlen = pos;
    const float view = (float)(s_ly == LY_ROUND ? res_view().w - 12 : gfx_w - 16);
    ks_init(&s_qks, view, s_qlen > view ? s_qlen - view : 0);
}
static void search_enter(void)
{
    s_ly = ly_now();
    search_run();
}
static bool search_moving(void)
{
    return ks_moving(&s_qks);
}
static void search_update(int64_t now)
{
    ks_update(&s_qks, now);
}
// the screen box of a result
static box_t res_box(int i)
{
    const int p = ks_ipos(&s_qks);
    const box_t r = s_qb_res[i];
    if (s_ly == LY_TAB) {
        return bx(gfx_w - 8 - r.x - r.w + p, 72, r.w, 150);
    }
    if (s_ly == LY_BOX) {
        return bx(gfx_w - 8 - r.x - r.w + p, 50 + r.y * 40, r.w, 36);
    }
    if (s_ly == LY_ROUND) {
        const box_t v = res_view();
        return bx(v.x + v.w - 6 - r.x - r.w + p, v.y + 2 + r.y * 46, r.w, 42);
    }
    return bx(gfx_w - 8 - r.x - r.w + p, 50, r.w, 40);
}
static box_t res_view(void)
{
    if (s_ly == LY_TAB) {
        return bx(0, 66, gfx_w, 162);
    }
    if (s_ly == LY_BOX) {
        return bx(0, 48, gfx_w, 80);
    }
    if (s_ly == LY_ROUND) {
        return bx(RK(40), RK(102), gfx_w - 2 * RK(40), 92);
    }
    return bx(0, 46, gfx_w, 48);
}
// the keys: 22 letters, a space, delete; a row from the right
static void keys_layout(void)
{
    if (s_ly == LY_ROUND) {
        // the round panel: rows of 7, 7, 6 and 4 keys, each row in the middle (the circle is narrower below)
        static const uint8_t ROW[4] = {7, 7, 6, 4};
        const int kw = RK(50), kh = RK(48), gap = 4;
        int i = 0;
        for (int r = 0; r < 4; r++) {
            const int n = ROW[r], xr = gfx_w / 2 + (n * kw + (n - 1) * gap) / 2, y = RK(200) + r * (kh + gap);
            for (int c = 0; c < n; c++, i++) {
                s_qb_key[i] = bx(xr - (c + 1) * kw - c * gap, y, kw, kh);
            }
        }
        return;
    }
    const int cols = s_ly == LY_BOX ? 8 : 12, rows = 24 / cols;
    const int kh = s_ly == LY_TAB ? 56 : s_ly == LY_BOX ? 36 : 37, gap = s_ly == LY_TAB ? 6 : 3;
    const int top = gfx_h - rows * (kh + gap) - (s_ly == LY_TAB ? 6 : 1);
    const int kw = (gfx_w - 8 - (cols - 1) * gap) / cols;
    for (int i = 0; i < 24; i++) {
        const int r = i / cols, c = i % cols;
        s_qb_key[i] = bx(gfx_w - 4 - (c + 1) * kw - c * gap, top + r * (kh + gap), kw, kh);
    }
}
static uint16_t key_cp(int i)
{
    static const uint16_t L[22] = {0x5D0, 0x5D1, 0x5D2, 0x5D3, 0x5D4, 0x5D5, 0x5D6, 0x5D7, 0x5D8, 0x5D9, 0x5DB,
                                   0x5DC, 0x5DE, 0x5E0, 0x5E1, 0x5E2, 0x5E4, 0x5E6, 0x5E7, 0x5E8, 0x5E9, 0x5EA};
    return i < 22 ? L[i] : i == 22 ? ' ' : 8;
}
static void search_input(const input_event_t *ev)
{
    const box_t v = res_view();
    // the keys: the key under the finger lights; it types when the finger comes off it
    if (ev->kind == IN_DOWN) {
        s_qkey = key_at(ev->x, ev->y);
        s_qkey_t = ev->t_ms;
    } else if (ev->kind == IN_MOVE && s_qkey >= 0) {
        const int k = key_at(ev->x, ev->y);
        s_qkey = k >= 0 ? k : s_qkey;
    } else if (ev->kind == IN_UP && s_qkey >= 0) {
        const int k = key_at(ev->x, ev->y) >= 0 ? key_at(ev->x, ev->y) : s_qkey;
        s_qkey = -1;
        const uint16_t c = key_cp(k);
        if (c == 8) {
            if (s_nq) {
                s_nq--;
            }
        } else if (s_nq < Q_MAX && !(c == ' ' && (!s_nq || s_q[s_nq - 1] == ' '))) {
            s_q[s_nq++] = c;
        }
        fx(FX_TAP, 30);
        search_run();
        return;
    }
    if (ev->kind == IN_DOWN && in_box(&v, ev->x, ev->y, 0)) {
        ks_down(&s_qks, -(float)ev->x, ev->t_ms);
    } else if (ev->kind == IN_MOVE && ks_move(&s_qks, -(float)ev->x, ev->t_ms)) {
        input_tap_cancel();
    } else if (ev->kind == IN_UP) {
        ks_up(&s_qks, ev->t_ms);
    } else if (ev->kind == IN_KEY) {
        if ((ev->x == INK_BKSP) && s_nq) {
            s_nq--;
            search_run();
        } else if (ev->x == INK_ESC) {
            go(S_HOME);
        }
    } else if (ev->kind == IN_TAP) {
        if (in_box(&s_qb_back, ev->x, ev->y, 4)) {
            fx(FX_PAGE, 40);
            go(S_HOME);
            return;
        }
        if (in_box(&v, ev->x, ev->y, 0) && ks_tap_ok(&s_qks)) {
            for (int i = 0; i < s_nres; i++) {
                const box_t b = res_box(i);
                if (in_box(&b, ev->x, ev->y, 3)) {
                    s_dish = s_res[i];
                    fx(FX_PAGE, 50);
                    go(S_DISH);
                    return;
                }
            }
        }
    }
}
static void query_text(char *b, int n)
{
    int k = 0;
    for (int i = 0; i < s_nq && k < n - 4; i++) {
        const uint16_t c = s_q[i];
        if (c < 0x80) {
            b[k++] = (char)c;
        } else {
            b[k++] = (char)(0xC0 | (c >> 6));
            b[k++] = (char)(0x80 | (c & 63));
        }
    }
    b[k] = 0;
}
static void search_render(int64_t now)
{
    bg_draw();
    keys_layout();
    const int hh = s_ly == LY_TAB ? 56 : s_ly == LY_ROUND ? 46 : 40;
    // (the round panel: the field and the back key in the top cap)
    const int fy = s_ly == LY_ROUND ? RK(48) : 4, fx0 = s_ly == LY_ROUND ? RK(100) : 8;
    if (s_ly == LY_ROUND) {
        s_qb_back = bx(gfx_w - RK(100) - 48, fy, 48, hh);
    } else {
        s_qb_back = bx(gfx_w - 8 - (s_ly == LY_BOX ? 48 : 58), 4, s_ly == LY_BOX ? 48 : 58, hh);
    }
    btn(&s_qb_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
    // the field
    const int fw = s_qb_back.x - 8 - fx0;
    rr(fx0, fy, fw, hh, hh / 2, C_BG2);
    icon(IC_SEARCH, fx0 + fw - hh / 2, fy + hh / 2, hh / 2, C_DIM);
    char q[80];
    query_text(q, sizeof q);
    const kfont_t *f = s_ly == LY_TAB ? &RF_XL : &RF_L;
    const int base = fy + hh / 2 + f->asc / 3 + 1;
    if (s_nq) {
        tx_line(f, fx0 + fw - hh, base, q, C_INK, 0);
        const int cw = tx_width(f, q);
        // the caret at the left end of the text (the end of a Hebrew line); it blinks
        if ((now / 500) & 1) {
            gfx_fill_rect(fx0 + fw - hh - cw - 4, fy + hh / 4, 2, hh / 2, C_ACC);
        }
    } else {
        tx_line_cut(f, fx0 + fw - hh, base, "הקלידו אותיות של שם או מצרך", C_FAINT, 0, fw - hh - 40);
    }
    char c[24];
    snprintf(c, sizeof c, "%d", s_nres);
    tx_line(&RF_M, fx0 + 16, base, c, C_ACC2, 2);
    // the results
    const box_t v = res_view();
    clip_set(v.x + 6, v.y, v.x + v.w - 6, v.y + v.h);
    for (int i = 0; i < s_nres; i++) {
        const box_t b = res_box(i);
        if (b.x + b.w < v.x || b.x > v.x + v.w) {
            continue;
        }
        if (s_ly == LY_TAB) {
            card_draw(&b, s_res[i], now);
        } else {
            const bool by_ing = i >= s_nres_name;
            tgt_add(&b);
            rr(b.x, b.y, b.w, b.h, b.h / 2, pressed(&b) ? C_ACC : by_ing ? C_BG2 : C_CARD2);
            tx_line(&RF_M, b.x + b.w / 2, b.y + b.h / 2 + 6, RC_DISH[s_res[i]].name, by_ing ? C_DIM : C_INK, 1);
        }
    }
    clip_all();
    if (!s_nres) {
        tx_line(&RF_M, gfx_w / 2, v.y + v.h / 2 + 6, "אין מתכון כזה", C_DIM, 1);
    }
    // the keys
    const kfont_t *kf = s_ly == LY_TAB ? &RF_XL : &RF_L;
    for (int i = 0; i < 24; i++) {
        const box_t *b = &s_qb_key[i];
        const bool p = s_qkey == i;
        tgt_add(b);
        rr(b->x, b->y, b->w, b->h, 9, p ? C_ACC : i >= 22 ? C_CARD2 : C_BG2);
        if (i == 23) {
            icon(IC_BKSP, b->x + b->w / 2, b->y + b->h / 2, b->h * 3 / 5, C_INK);
        } else if (i == 22) {
            tx_line(&RF_S, b->x + b->w / 2, b->y + b->h / 2 + 5, "רווח", C_INK, 1);
        } else {
            char k[4];
            const uint16_t cp = key_cp(i);
            k[0] = (char)(0xC0 | (cp >> 6));
            k[1] = (char)(0x80 | (cp & 63));
            k[2] = 0;
            tx_line(kf, b->x + b->w / 2, b->y + b->h / 2 + kf->asc / 3 + 1, k, p ? C_DARK : C_INK, 1);
        }
    }
    // the preview of the key under the finger (after 0.2 s): a big copy above it
    if (s_qkey >= 0 && s_qkey < 22 && now - s_qkey_t >= 200) {
        const box_t *b = &s_qb_key[s_qkey];
        const int pw = b->w + 24, ph = b->h + 30;
        int px = b->x + b->w / 2 - pw / 2, py = b->y - ph - 4;
        px = px < 2 ? 2 : px + pw > gfx_w - 2 ? gfx_w - 2 - pw : px;
        py = py < 2 ? 2 : py;
        rr(px, py + 3, pw, ph, 14, C_DARK);
        rr(px, py, pw, ph, 14, C_ACC);
        char k[4];
        const uint16_t cp = key_cp(s_qkey);
        k[0] = (char)(0xC0 | (cp >> 6));
        k[1] = (char)(0x80 | (cp & 63));
        k[2] = 0;
        const kfont_t *pf = s_ly == LY_TAB ? &RF_H : &RF_XXL;
        tx_line(pf, px + pw / 2, py + ph / 2 + pf->asc / 3 + 2, k, C_DARK, 1);
    }
}
