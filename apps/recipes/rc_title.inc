// RECIPES: the title: a slow show of the dishes (each photo pans, a soft cross fade), the name of the app, CONTINUE
// (the last cook: the dish and its step), ALL RECIPES and THE SHOP LIST. With no data pack: the card note.
// Included by app_recipes.c.
static const char *const SHOW_IDS[] = {"shakshuka", "kubbeh_selek", "malabi",  "sabich", "maqluba",
                                       "jachnun",   "hraime",       "kanafeh", "tahdig", "challah"};
#define SHOW_N   ((int)(sizeof SHOW_IDS / sizeof SHOW_IDS[0]))
#define SLIDE_MS 6000
#define XFADE_MS 900
static int s_show[SHOW_N], s_nshow;
static int64_t s_title_t0;
static box_t s_tb_cont, s_tb_all, s_tb_shop, s_tb_cred;

static int dish_by_id(const char *id)
{
    for (int i = 0; i < RC_NDISH; i++) {
        if (!strcmp(RC_DISH[i].id, id)) {
            return i;
        }
    }
    return -1;
}
static const char *title_v(void)
{
    return s_ly == LY_BAR ? "tb" : s_ly == LY_TAB || s_ly == LY_ROUND ? "tt" : "tx";
}
static void title_enter(void)
{
    s_nshow = 0;
    for (int i = 0; i < SHOW_N; i++) {
        const int d = dish_by_id(SHOW_IDS[i]);
        if (d >= 0) {
            s_show[s_nshow++] = d;
        }
    }
    s_title_t0 = s_now;
}
static bool title_cont(void)
{
    return S.cook_dish >= 0 && S.cook_dish < RC_NDISH;
}
static void title_input(const input_event_t *ev)
{
    if (ev->kind != IN_TAP) {
        return;
    }
    if (title_cont() && in_box(&s_tb_cont, ev->x, ev->y, 4)) {
        fx(FX_PAGE, 50);
        s_dish = S.cook_dish;
        go(S_COOK);
    } else if (in_box(&s_tb_all, ev->x, ev->y, 4)) {
        fx(FX_PAGE, 50);
        go(S_HOME);
    } else if (in_box(&s_tb_shop, ev->x, ev->y, 4)) {
        fx(FX_PAGE, 50);
        go(S_SHOP);
    } else if (in_box(&s_tb_cred, ev->x, ev->y, 2)) {
        fx(FX_PAGE, 40);
        go(S_CREDITS);
    }
}
static void title_update(int64_t now)
{
    // the next photo comes in before its turn
    if (s_nshow) {
        const int k = (int)(((now - s_title_t0) / SLIDE_MS + 1) % s_nshow);
        pic_want(pic_dish(s_show[k], title_v()));
    }
}
// one photo of the show: it pans from one side to the other in its slide (t 0..1)
static void slide_draw(int d, float t, int alpha, int dir)
{
    const pic_t *p = pic_get(pic_dish(d, title_v()));
    if (!p) {
        return;
    }
    // (a photo lower than the frame: in the middle band; the round panel)
    const int dh = p->h < gfx_h ? p->h : gfx_h, dy = (gfx_h - dh) / 2;
    const int mx = p->w - gfx_w, my = p->h - dh;
    const float e = t < 0 ? 0 : t > 1 ? 1 : t;
    const int sx = dir ? (int)(mx * e) : (int)(mx * (1 - e)), sy = (int)(my * (0.3f + 0.4f * e));
    pic_draw_part(p, 0, dy, sx, sy, gfx_w, dh, 0, alpha);
}
static void title_photos(int64_t now)
{
    if (!s_pack || !s_nshow) {
        bg_draw();
        return;
    }
    const int64_t t = now - s_title_t0;
    const int k = (int)((t / SLIDE_MS) % s_nshow), prev = (k + s_nshow - 1) % s_nshow;
    const int64_t in = t % SLIDE_MS;
    gfx_fill(C_BG);
    const float f = (float)(in + XFADE_MS) / (SLIDE_MS + XFADE_MS);
    if (in < XFADE_MS && t >= SLIDE_MS) {
        slide_draw(s_show[prev], 1.0f, 32, (k + 1) & 1);
        slide_draw(s_show[k], f, (int)(in * 32 / XFADE_MS), k & 1);
    } else {
        slide_draw(s_show[k], f, 32, k & 1);
    }
}
static void title_caption(int64_t now, int x, int y, int align)
{
    if (!s_pack || !s_nshow) {
        return;
    }
    const int k = (int)(((now - s_title_t0) / SLIDE_MS) % s_nshow);
    const rc_dish_t *d = &RC_DISH[s_show[k]];
    char b[64];
    snprintf(b, sizeof b, "%s · %s", d->name, RC_KITCHEN[d->kitchen]);
    tx_line(&RF_S, x, y, b, C_INK, align);
}
static void title_buttons(int x_right, int y, int h, bool stack, int w_all)
{
    char b[64];
    const kfont_t *f = h >= 52 ? &RF_L : &RF_M;
    int xr = x_right;
    if (title_cont()) {
        const rc_dish_t *d = &RC_DISH[S.cook_dish];
        if (S.cook_step >= 0) {
            snprintf(b, sizeof b, "המשך: %s · שלב %d", d->name, S.cook_step + 1);
        } else {
            snprintf(b, sizeof b, "המשך: %s", d->name);
        }
        const int w = stack ? w_all : tx_width(f, b) + h + 36;
        s_tb_cont = bx(xr - w, y, w, h);
        btn(&s_tb_cont, IC_PLAY, b, C_ACC, C_DARK, f);
        if (stack) {
            y += h + 10;
        } else {
            xr -= w + 12;
        }
    } else {
        s_tb_cont = bx(-500, -500, 0, 0);
    }
    const char *all = "כל המתכונים";
    int w = stack ? (w_all - 10) / 2 : tx_width(f, all) + h + 36;
    s_tb_all = bx(xr - w, y, w, h);
    btn(&s_tb_all, IC_GRID, all, title_cont() ? C_CARD2 : C_ACC, title_cont() ? C_INK : C_DARK, f);
    xr -= w + (stack ? 10 : 12);
    snprintf(b, sizeof b, S.nlist ? "קניות · %d" : "קניות", S.nlist);
    w = stack ? (w_all - 10) / 2 : tx_width(f, b) + h + 36;
    s_tb_shop = bx(xr - w, y, w, h);
    btn(&s_tb_shop, IC_BASKET, b, C_CARD2, C_INK, f);
}
static void title_nodata(int x, int y, int w)
{
    // the card note (the pictures are on the SD card)
    rr(x, y, w, 64, 14, ui_mix(C_BG2, C_RED, 50));
    tx_line(&RF_L, x + w - 16, y + 26, "אין נתונים: הכניסו את הכרטיס", C_INK, 0);
    tx_line_cut(&RF_S, x + w - 16, y + 50, "התמונות בתיקייה recipes בכרטיס SD. אפשר להמשיך בלי תמונות.", C_DIM, 0,
                w - 28);
}
// the small key of the credits of the photos
static void cred_btn(int x, int y, int w, int h)
{
    if (!s_pack) {
        s_tb_cred = bx(-500, -500, 0, 0);
        return;
    }
    s_tb_cred = bx(x, y, w, h);
    tgt_add(&s_tb_cred);
    rr_fill(x, y, w, h, h / 2, C_DARK, pressed(&s_tb_cred) ? 30 : 20);
    tx_line(&RF_S, x + w / 2, y + h / 2 + 5, "קרדיטים", C_DIM, 1);
}
static void title_render(int64_t now)
{
    title_photos(now);
    clip_all();
    if (s_ly == LY_BAR) {
        shade_h(gfx_w / 3, 0, gfx_w * 2 / 3, gfx_h, C_DARK, 0, 26);
        shade_v(0, 0, gfx_w / 2, 34, C_DARK, 16, 0);
        icon(IC_POT, gfx_w - 40, 34, 40, C_ACC);
        tx_line(&RF_TT, gfx_w - 70, 46, "מתכונים", C_INK, 0);
        char b[48];
        snprintf(b, sizeof b, "המטבח הישראלי · %d מנות", RC_NDISH);
        tx_line(&RF_M, gfx_w - 72, 74, b, C_ACC2, 0);
        title_caption(now, 14, 22, 2);
        if (!s_pack) {
            title_nodata(12, 8, 340);
        }
        title_buttons(gfx_w - 18, gfx_h - 58, 46, false, 0);
        if (s_tb_shop.x > 100) {
            cred_btn(10, gfx_h - 54, 84, 38);
        } else {
            cred_btn(10, 40, 84, 36);
        }
    } else if (s_ly == LY_TAB) {
        shade_h(gfx_w / 3, 0, gfx_w * 2 / 3, gfx_h, C_DARK, 0, 26);
        icon(IC_POT, gfx_w - 50, 54, 56, C_ACC);
        tx_line(&RF_H, gfx_w - 90, 74, "מתכונים", C_INK, 0);
        char b[48];
        snprintf(b, sizeof b, "המטבח הישראלי · %d מנות", RC_NDISH);
        tx_line(&RF_L, gfx_w - 92, 108, b, C_ACC2, 0);
        title_caption(now, 18, gfx_h - 16, 2);
        if (!s_pack) {
            title_nodata(gfx_w - 420, 132, 396);
        }
        const int w = 360;
        title_buttons(gfx_w - 24, gfx_h - (title_cont() ? 138 : 76), 56, true, w);
        cred_btn(14, gfx_h - 56, 110, 42);
    } else if (s_ly == LY_ROUND) {
        // the name in the top cap, the keys in the bottom half, the credits and the caption in the bottom cap
        shade_v(0, 0, gfx_w, RK(170), C_DARK, 26, 0);
        shade_v(0, gfx_h - RK(230), gfx_w, RK(230), C_DARK, 0, 30);
        const int tw = tx_width(&RF_TT, "מתכונים"), xr = gfx_w / 2 + (tw + 44) / 2;
        icon(IC_POT, xr - 17, RK(76), 34, C_ACC);
        tx_line(&RF_TT, xr - 44, RK(90), "מתכונים", C_INK, 0);
        tx_line(&RF_M, gfx_w / 2, RK(118), "המטבח הישראלי", C_ACC2, 1);
        title_caption(now, gfx_w / 2, gfx_h - RK(30), 1);
        if (!s_pack) {
            title_nodata(RK(70), RK(140), gfx_w - 2 * RK(70));
        }
        const int w = RK(300);
        title_buttons(gfx_w / 2 + w / 2, gfx_h - (title_cont() ? RK(204) : RK(146)), 48, true, w);
        cred_btn(gfx_w / 2 - RK(56), gfx_h - RK(88), RK(112), 40);
    } else {
        shade_v(0, 0, gfx_w, 90, C_DARK, 24, 0);
        shade_v(0, gfx_h - 120, gfx_w, 120, C_DARK, 0, 28);
        icon(IC_POT, gfx_w - 30, 28, 34, C_ACC);
        tx_line(&RF_TT, gfx_w - 54, 40, "מתכונים", C_INK, 0);
        tx_line(&RF_S, gfx_w - 56, 62, "המטבח הישראלי", C_ACC2, 0);
        title_caption(now, 10, 18, 2);
        if (!s_pack) {
            title_nodata(8, 70, gfx_w - 16);
        }
        title_buttons(gfx_w - 10, gfx_h - (title_cont() ? 104 : 52), 44, true, gfx_w - 20);
        cred_btn(8, 28, 84, 36);
    }
}
