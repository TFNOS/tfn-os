// RECIPES: the credits of the photos (the author and the licence of each photo of a dish and of a technique; the
// photos come from Wikimedia Commons; the app shows parts of them, made smaller, under the same licences).
// Included by app_recipes.c.
static const char *const TECH_HE[] = {"חיתוך", "הזהבה", "טיגון",       "טיגון עמוק", "בישול איטי", "הרתחה",
                                      "אפייה", "צלייה", "לישה",        "רידוד",      "עיצוב",      "מילוי",
                                      "ערבוב", "טחינה", "צלייה על אש", "השרייה",     "אורז",       "התפחה",
                                      "שכבות", "הגשה",  "בחישה",       "סירופ",      "תבלינים",    "תיבול"};
static kscroll_t s_cks;
static box_t s_cr_back;
static int cr_row_h(void)
{
    return s_ly == LY_TAB || s_ly == LY_ROUND ? 30 : 26;
}
static box_t cr_view(void)
{
    if (s_ly == LY_ROUND) {
        return bx(RK(66), RK(100), gfx_w - 2 * RK(66), RK(292));
    }
    const int top = s_ly == LY_TAB ? 60 : 48;
    return bx(8, top, gfx_w - 16, gfx_h - top - 2);
}
static int cr_rows(void)
{
    return RC_NDISH + RC_NTECH + 2;
}
static void credits_enter(void)
{
    s_ly = ly_now();
    const box_t v = cr_view();
    const int len = cr_rows() * cr_row_h() + 10;
    ks_init(&s_cks, (float)v.h, (float)(len > v.h ? len - v.h : 0));
}
static void credits_update(int64_t now)
{
    ks_update(&s_cks, now);
}
static void credits_input(const input_event_t *ev)
{
    const box_t v = cr_view();
    if (ev->kind == IN_DOWN && in_box(&v, ev->x, ev->y, 0)) {
        ks_down(&s_cks, (float)ev->y, ev->t_ms);
    } else if (ev->kind == IN_MOVE && ks_move(&s_cks, (float)ev->y, ev->t_ms)) {
        input_tap_cancel();
    } else if (ev->kind == IN_UP) {
        ks_up(&s_cks, ev->t_ms);
    } else if (ev->kind == IN_TAP && in_box(&s_cr_back, ev->x, ev->y, 4)) {
        fx(FX_PAGE, 40);
        go(S_TITLE);
    }
}
static void credits_render(int64_t now)
{
    (void)now;
    bg_draw();
    const int hh = s_ly == LY_TAB ? 50 : 40;
    if (s_ly == LY_ROUND) {
        // the name in the top cap, back on the bottom cap
        s_cr_back = bx(gfx_w / 2 - 24, gfx_h - RK(68), 48, 48);
        btn(&s_cr_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
        tx_line(&RF_XL, gfx_w / 2, RK(64), "קרדיטים לתמונות", C_INK, 1);
        tx_line(&RF_S, gfx_w / 2, RK(88), "Wikimedia Commons", C_DIM, 1);
    } else {
        s_cr_back = bx(gfx_w - 8 - 58, 4, 58, hh);
        btn(&s_cr_back, IC_BACK, NULL, C_CARD2, C_INK, &RF_S);
        tx_line(s_ly == LY_TAB ? &RF_XL : &RF_L, gfx_w - 78, 4 + hh / 2 + 8, "קרדיטים לתמונות", C_INK, 0);
    }
    if (s_ly != LY_BOX && s_ly != LY_ROUND) {
        tx_line(&RF_S, 12, 4 + hh / 2 + 5, "Wikimedia Commons", C_DIM, 2);
    }
    const box_t v = cr_view();
    const int rh = cr_row_h(), p = ks_ipos(&s_cks);
    const int split = v.w * (s_ly == LY_BOX || s_ly == LY_ROUND ? 36 : 30) / 100;
    clip_set(v.x, v.y, v.x + v.w, v.y + v.h);
    for (int r = 0; r < cr_rows(); r++) {
        const int y = v.y + r * rh - p;
        if (y + rh < v.y || y > v.y + v.h) {
            continue;
        }
        const int base = y + rh / 2 + 5;
        if (r == RC_NDISH) {
            tx_line(&RF_M, v.x + v.w - 6, base + 2, "שלבי הבישול", C_ACC, 0);
            continue;
        }
        const char *name, *cr;
        if (r < RC_NDISH) {
            name = RC_DISH[r].name;
            cr = RC_CREDIT_D[r];
        } else if (r - RC_NDISH - 1 < RC_NTECH) {
            name = TECH_HE[r - RC_NDISH - 1];
            cr = RC_CREDIT_T[r - RC_NDISH - 1];
        } else {
            tx_line_cut(&RF_S, v.x + v.w - 6, base, "התמונות הן חלקים מהתמונות המקוריות, מוקטנים, באותו רישיון.",
                        C_FAINT, 0, v.w - 12);
            continue;
        }
        if (r & 1) {
            rr(v.x, y + 1, v.w, rh - 2, 8, C_BG2);
        }
        tx_line_cut(&RF_M, v.x + v.w - 8, base, name, C_INK, 0, split - 12);
        tx_line_cut(&RF_S, v.x + 8, base, *cr ? cr : "-", C_DIM, 2, v.w - split - 16);
    }
    clip_all();
}
