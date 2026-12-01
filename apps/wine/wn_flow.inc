// WINE HELPER: the flow of the app: the draw of each screen, the touch, the moves between the screens (a slide), the
// save of the last place (CONTINUE), the panel items, enter and leave.

static int64_t s_now, s_t_anim;  // the time; the start of the slide to the screen that shows now
static int s_dir;                // the direction of the slide: +1 forward, -1 back
static int64_t s_t_touch;        // the last touch (the idle rest)
static int16_t s_dx0, s_dy0;     // the finger down
static bool s_hdrag;             // a side swipe (the result: the next style)
static int s_hdx;
static int s_pend_act = -1, s_pend_arg;  // an answer: the next screen comes after the press look
static int64_t s_t_pend;
static bool s_snd = true;
static int s_sfx_ok;

// the back stack (a page from a page)
typedef struct {
    int8_t state, pkind, list, tab;
    int16_t parg;
    float pos;
} wn_back_t;
static wn_back_t s_back[8];
static int s_nback;

enum {
    SND_TAP,
    SND_NEXT,
    SND_RESULT,
    SND_BACK
};
static const char *const SFX_NAMES[] = {"tap", "next", "result", "back"};
static void wn_snd(int id)
{
    if (s_snd && s_sfx_ok) {
        tfsfx_play(id, 70, 1.0f);
    }
}

// ---- the save: the answers (4 bits each), the place (the question or 6 = the result), the tab ----
static void wn_save(void)
{
    uint32_t v = 0;
    for (int i = 0; i < WN_NQ; i++) {
        v |= (uint32_t)(s_ans[i] > 14 ? 15 : s_ans[i]) << (4 * i);
    }
    int place = s_state == ST_RESULT ? 6 : s_q;
    v |= (uint32_t)place << 24;
    v |= (uint32_t)(s_tab & 3) << 28;
    v |= 1u << 31;
    store_set("wine_last", v);
    s_saved = true;
}
static bool wn_load(void)
{
    uint32_t v = store_get("wine_last", 0);
    if (!(v >> 31)) {
        return false;
    }
    for (int i = 0; i < WN_NQ; i++) {
        int a = (v >> (4 * i)) & 15;
        s_ans[i] = a == 15 ? 0xFF : (uint8_t)a;
        if (a != 15 && a >= WN_Q[i].n) {
            return false;
        }
    }
    int place = (v >> 24) & 15;
    s_tab = (v >> 28) & 3;
    if (place == 6) {
        for (int i = 0; i < WN_NQ; i++) {
            if (s_ans[i] == 0xFF) {
                return false;
            }
        }
        s_state = ST_RESULT;
    } else {
        s_q = place < WN_NQ ? place : 0;
        s_state = ST_Q;
    }
    return true;
}

static void wn_go(int st, int dir)
{
    s_state = st;
    s_dir = dir;
    s_t_anim = s_now;
    s_press_act = -1;
    s_hdrag = false;
}
static void wn_result_show(int dir)
{
    wn_pick(s_ans, &s_res);
    if (s_tab >= s_res.n) {
        s_tab = 0;
    }
    s_pkind = PG_STYLE;
    s_parg = s_res.style[s_tab];
    wn_go(ST_RESULT, dir);
    pg_build();
    wn_save();
}
static void wn_push(void)
{
    if (s_nback < 8) {
        s_back[s_nback++] = (wn_back_t){(int8_t)s_state, (int8_t)s_pkind, (int8_t)s_list,
                                        (int8_t)s_tab,   (int16_t)s_parg, ks_pos(&s_ks)};
    }
}
static void wn_page_open(int kind, int arg)
{
    wn_push();
    s_pkind = kind;
    s_parg = arg;
    wn_go(ST_PAGE, 1);
    pg_build();
}
static void wn_list_open(int which);
static void wn_back(void)
{
    wn_snd(SND_BACK);
    if (s_state == ST_Q) {
        if (s_q > 0) {
            s_q--;
            wn_go(ST_Q, -1);
        } else {
            wn_go(ST_TITLE, -1);
        }
        wn_save();
        return;
    }
    if (s_state == ST_RESULT) {
        s_q = WN_NQ - 1;
        wn_go(ST_Q, -1);
        wn_save();
        return;
    }
    if ((s_state == ST_PAGE || s_state == ST_LIST) && s_nback > 0) {
        wn_back_t b = s_back[--s_nback];
        s_pkind = b.pkind;
        s_parg = b.parg;
        s_list = b.list;
        s_tab = b.tab;
        wn_go(b.state, -1);
        if (b.state == ST_PAGE || b.state == ST_RESULT) {
            pg_build();
        } else if (b.state == ST_LIST) {
            wn_list_open(s_list);
        }
        ks_jump(&s_ks, b.pos);
        return;
    }
    wn_go(ST_TITLE, -1);
    s_nback = 0;
}

// ---- the lists of the grapes and the regions ----
static int wn_list_n(void)
{
    return s_list == LS_GRAPES ? WN_NGRAPE : WN_NREGION;
}
static int wn_list_cols(void)
{
    return L.mode == LM_TAB ? 3 : L.mode == LM_LAND ? 2 : 1;
}
static int wn_list_rh(void)
{
    return L.mode == LM_TAB ? 74 : L.mode == LM_LAND ? 54 : L.mode == LM_ROUND ? 74 : 64;
}
static void wn_list_open(int which)
{
    s_list = which;
    int rows = (wn_list_n() + wn_list_cols() - 1) / wn_list_cols();
    int vh = L.H - L.py - (L.mode == LM_ROUND ? L.H - L.py - L.ph : 0);
    ks_init(&s_ks, (float)vh, (float)(rows * wn_list_rh() + 12 - vh));
}

// ---- the header: the back key, a title in the middle ----
static void wn_header(const char *title, int h)
{
    if (L.mode == LM_ROUND) {
        static const kfont_t *const F[] = {&KF_BIG, &KF_TEXT, &KF_NAME};
        const kfont_t *f = wn_fit(F, 3, title, L.W * 56 / 100);
        wn_text_c(f, L.W / 2, L.hdr * 62 / 100, title, C_TEXT);
    } else {
        wn_vgrad(0, 0, L.W, h, BG1, BG1);
        gfx_fill_rect(0, h - 1, L.W, 1, C_LINE);
        static const kfont_t *const F[] = {&KF_BIG, &KF_TEXT, &KF_NAME, &KF_LABEL};
        int tw = L.W - 2 * (L.bs + 8), cx = L.W / 2;
        if (L.mode == LM_PORT) {  // the bar: the title in the place at the side of the back key
            tw = L.W - L.bs - 14;
            cx = s_he ? (L.W - L.bs - 6) / 2 : L.bs + 6 + tw / 2;
        }
        const kfont_t *f = wn_fit(L.mode == LM_PORT ? F + 1 : F, L.mode == LM_PORT ? 3 : 4, title, tw);
        wn_text_c(f, cx, h / 2 + f->asc / 2, title, C_TEXT);
    }
    int bx = s_he ? L.W - L.backx : L.backx;
    wn_iconkey(bx, L.backy, L.bs, s_state == ST_RESULT || s_state == ST_Q || s_nback ? IC_BACK : IC_HOME, ACT_BACK, 0);
}

static void wn_dots(int cx, int y, int n, int k)
{
    int sp = L.mode == LM_PORT ? 14 : 16;
    for (int i = 0; i < n; i++) {
        int j = s_he ? n - 1 - i : i;
        int x = cx + (int)((j - (n - 1) * 0.5f) * sp);
        if (i == k) {
            ui_rrect(x - 7, y - 3, 14, 6, 3, C_ACCENT);
        } else {
            ui_circle(x, y, 3, i < k ? rgb(200, 120, 110) : C_LINE, 255);
        }
    }
}

// ---- the screens ----
static void draw_title(float t)
{
    int W = L.W, H = L.H;
    static const kfont_t *const TF[] = {&KF_TITLE, &KF_BIG};
    int gcx, gbase, gh, tx, ty, bw, bh, by0, bgap;
    if (L.mode == LM_PORT) {
        gcx = W / 2, gbase = 330, gh = 245, tx = W / 2, ty = 390;
        bw = W - 24, bh = 52, by0 = 456, bgap = 10;
    } else if (L.mode == LM_ROUND) {
        gcx = W / 2, gbase = H * 205 / 466, gh = H * 160 / 466, tx = W / 2, ty = H * 250 / 466;
        bw = W * 210 / 466, bh = 44, by0 = H * 290 / 466, bgap = 8;
    } else {
        gcx = W * 22 / 100, gbase = H - 18, gh = H * 76 / 100, tx = W * 67 / 100, ty = H * 22 / 100;
        bw = W * 56 / 100, bh = L.mode == LM_TAB ? 58 : 42, by0 = H * 36 / 100, bgap = L.mode == LM_TAB ? 14 : 8;
    }
    for (int i = 0; i < 9; i++) {  // the light of a bar far away
        float a = t * 0.2f + i * 0.7f;
        int bx = (int)(W * (0.1f + 0.8f * (i * 0.37f - (int)(i * 0.37f)))) + (int)(8 * fsin(a));
        int by = (int)(H * (0.08f + 0.5f * (i * 0.61f - (int)(i * 0.61f))));
        ui_circle(bx, by, 6 + i % 4 * 3, i % 2 ? rgb(232, 182, 96) : rgb(200, 80, 90), 18 + (int)(10 * fsin(a * 2)));
    }
    wn_glass(gcx, gbase, gh, WN_GL_BURGUNDY, WN_RED, 0.56f, 0.55f + 0.45f * fsin(t * 0.5f), false, t);
    const char *nm = WT(W_APP);
    int tw = L.mode == LM_PORT ? W - 12 : L.mode == LM_ROUND ? W * 60 / 100 : bw + 20;
    const kfont_t *f = wn_fit(TF, 2, nm, tw);
    if (L.mode == LM_PORT && wn_w(f, nm, (int)strlen(nm)) > tw) {
        f = &KF_BIG;
    }
    wn_span_t sp[2];
    int nl = wn_wrap(f, nm, tw, sp, 2);
    for (int i = 0; i < nl; i++) {
        wn_text_n(f, tx, ty + i * f->line, sp[i].s, sp[i].n, rgb(250, 232, 200));
    }
    const kfont_t *sf = L.mode == LM_LAND ? &KF_LABEL : &KF_NAME;
    wn_text_c(sf, tx, ty + (nl - 1) * f->line + sf->line + 4, WT(W_TAG), C_ACCENT);
    int bx = tx - bw / 2, y = by0 + (L.mode == LM_PORT || L.mode == LM_ROUND ? 0 : (nl - 1) * f->line / 2);
    wn_button(bx, y, bw, bh, WT(W_START), ACT_START, 0, true);
    y += bh + bgap;
    if (s_saved) {
        wn_button(bx, y, bw, bh, WT(W_CONT), ACT_CONT, 0, false);
        y += bh + bgap;
    }
    wn_button(bx, y, bw, bh, WT(W_LEARN), ACT_LEARN, 0, false);
}

static void draw_question(float t)
{
    const wn_q_t *q = &WN_Q[s_q];
    wn_card_t c[9];
    for (int i = 0; i < q->n && i < 9; i++) {
        c[i].text = TX(q->ans[i].name);
        c[i].pic = q->ans[i].pic;
        c[i].art_q = q->ans[i].pic < 0 ? s_q : -1;
        c[i].art_i = i;
        c[i].on = s_ans[s_q] == i;
    }
    wn_cards(c, q->n, L.ax, L.ay, L.aw, L.ah, ACT_ANSWER, t);
    if (L.mode == LM_PORT) {  // the header: the back key and the dots, then the question in 2 lines
        wn_vgrad(0, 0, L.W, L.hdr - 4, BG1, BG1);
        wn_dots(L.W / 2 + (s_he ? -22 : 22), 24, WN_NQ, s_q);
        wn_para_c(&KF_BIG, L.W / 2, L.W - 12, 48 + KF_BIG.asc, TX(q->title), C_TEXT, 2);
        int bx = s_he ? L.W - L.backx : L.backx;
        wn_iconkey(bx, L.backy, L.bs, IC_BACK, ACT_BACK, 0);
    } else {
        wn_header(TX(q->title), L.hdr - (L.mode == LM_ROUND ? 0 : 6));
        int dy = L.mode == LM_ROUND ? L.hdr * 88 / 100 : L.hdr - 4;
        wn_dots(L.W / 2, dy, WN_NQ, s_q);
    }
}

static void draw_result_tabs(void)
{
    int n = s_res.n, s = L.mode == LM_LAND ? 30 : L.mode == LM_PORT ? 34 : L.mode == LM_ROUND ? 46 : 36;
    int gap = L.mode == LM_PORT ? 7 : 10;
    int cx = L.W / 2, cy = L.mode == LM_ROUND ? L.hdr * 60 / 100 : L.mode == LM_PORT ? 24 : L.py / 2;
    if (L.mode == LM_PORT) {  // the bar: the tabs at the side of the back key
        cx = s_he ? (L.W - L.bs - 4) / 2 : L.bs + 4 + (L.W - L.bs - 4) / 2;
    }
    for (int i = 0; i < n; i++) {
        int j = s_he ? n - 1 - i : i;
        int x = cx + (int)((j - (n - 1) * 0.5f) * (s + gap));
        const wn_style_t *st = &WN_STYLE[s_res.style[i]];
        bool on = i == s_tab;
        if (on) {
            ui_circle(x, cy, s / 2 + 3, C_ACCENT, 255);
        }
        ui_circle(x, cy, s / 2, rgb(st->r, st->g, st->b), 255);
        char b[4];
        snprintf(b, sizeof b, "%d", i + 1);
        bool light = st->g > 120;
        mf_text_c(L.mode == LM_ROUND ? &MF_N20 : &MF_N16, x, cy + (L.mode == LM_ROUND ? 10 : 8), b,
                  light ? rgb(40, 20, 20) : rgb(250, 240, 230), 255, 1);
        wn_hit(x - s / 2 - 4, cy - s / 2 - 4, s + 8, s + 8, ACT_TAB, i);
    }
}

static void draw_page(float t)
{
    pg_draw(t);
    if (L.mode == LM_ROUND) {
        // a dark band at the top for the header (the page goes under it)
        for (int y = 0; y < L.py; y++) {
            gfx_fill_rect(0, y, L.W, 1, wn_lerp3(BG1, BG1, 0));
        }
    }
    const char *title = "";
    if (s_state == ST_PAGE) {
        title = s_pkind == PG_TASTE     ? WT(W_TASTE)
                : s_pkind == PG_CREDITS ? WT(W_CREDITS)
                : s_pkind == PG_GRAPE   ? WT(W_GRAPES)
                : s_pkind == PG_REGION  ? WT(W_REGIONS)
                                        : WT(W_APP);
    }
    wn_header(s_state == ST_RESULT ? "" : title, L.py);
    if (s_state == ST_RESULT) {
        draw_result_tabs();
    }
}

static void draw_learn(float t)
{
    wn_card_t c[4] = {
            {WT(W_GRAPES), WN_GRAPE[0].pic, -1, 0, false},
            {WT(W_REGIONS), WN_REGION[1].pic, -1, 0, false},
            {WT(W_TASTE), -1, WN_Q_COL, 0, false},
            {WT(W_CREDITS), -1, WN_Q_COL, 4, false},
    };
    wn_cards(c, 4, L.ax, L.ay, L.aw, L.ah, ACT_LMENU, t);
    wn_header(WT(W_LEARN), L.hdr - (L.mode == LM_ROUND ? 0 : 6));
}

static void draw_list(float t)
{
    int n = wn_list_n(), cols = wn_list_cols(), rh = wn_list_rh();
    int x0 = L.mode == LM_ROUND ? L.px : 6, w = (L.mode == LM_ROUND ? L.pw : L.W - 12);
    int cw = (w - (cols - 1) * 8) / cols, top = L.py, bot = L.mode == LM_ROUND ? L.py + L.ph : L.H;
    int off = ks_ipos(&s_ks);
    for (int i = 0; i < n; i++) {
        int row = i / cols, col = i % cols;
        if (s_he) {
            col = cols - 1 - col;
        }
        int x = x0 + col * (cw + 8), y = top + 6 + row * rh - off, rw = cw;
        if (y + rh < top || y > bot) {
            continue;
        }
        if (L.mode == LM_ROUND) {  // the row follows the chord of the circle at its far edge
            int y0 = y < top ? top : y, y1 = y + rh - 6 > bot ? bot : y + rh - 6;  // the part in the list box
            int ey = y1 - L.H / 2 > L.H / 2 - y0 ? y1 : y0;
            int hc = wn_chord(ey, 12);
            if (L.W / 2 - hc > x) {
                x = L.W / 2 - hc;
                rw = 2 * hc;
            }
        }
        const wn_txt_t *nm = s_list == LS_GRAPES ? &WN_GRAPE[i].name : &WN_REGION[i].name;
        int pic = s_list == LS_GRAPES ? WN_GRAPE[i].pic : WN_REGION[i].pic;
        bool pr = wn_pressed(ACT_LIST, i);
        ui_rrect(x, y, rw, rh - 6, 10, pr ? rgb(90, 40, 56) : C_CARD);
        int th = rh - 12, tw = L.mode == LM_TAB ? th * 4 / 3 : th;
        int ix = s_he ? x + rw - tw - 3 : x + 3;
        wn_img_t *e = wn_img(pic, tw, th);
        if (e) {
            wn_img_draw(e, ix, y + 3, 8, 0, gfx_h, 255);
        }
        int lx = s_he ? x + 18 : x + tw + 9, lw = rw - tw - 27;
        static const kfont_t *const LF[] = {&KF_BIG, &KF_TEXT, &KF_NAME, &KF_LABEL};
        const char *nm1 = TX(*nm), *sp1 = strchr(nm1, ' ');
        // a name of two words may go into two lines; one long word takes a smaller face
        const kfont_t *f = wn_fit(L.mode == LM_ROUND ? LF : LF + 1, sp1 ? 2 : 3, nm1, lw);
        wn_span_t sp[2];
        int nl = wn_w(f, TX(*nm), (int)strlen(TX(*nm))) > lw ? wn_wrap(f, TX(*nm), lw, sp, 2) : 1;
        if (nl == 1) {
            sp[0].s = TX(*nm);
            sp[0].n = (uint16_t)strlen(TX(*nm));
        }
        bool il = s_list == LS_REGIONS && WN_REGION[i].il;
        int th2 = nl * f->line + (il ? KF_LABEL.line : 0);
        int base = y + (rh - 6 - th2) / 2 + f->asc;
        for (int k = 0; k < nl; k++) {
            wn_text_s(f, lx, lw, base + k * f->line, sp[k].s, sp[k].n, C_TEXT);
        }
        if (il) {
            wn_text_s(&KF_LABEL, lx, lw, base + (nl - 1) * f->line + KF_LABEL.line, WT(W_ISRAEL),
                      (int)strlen(WT(W_ISRAEL)), C_ACCENT);
        }
        if (s_list == LS_GRAPES) {
            int dx = s_he ? x + 10 : x + rw - 10;
            ui_circle(dx, y + (rh - 6) / 2, 5, WN_GRAPE[i].red ? rgb(120, 20, 60) : rgb(210, 200, 110), 255);
        }
        int hy0 = y < top ? top : y, hy1 = y + rh - 6 > bot ? bot : y + rh - 6;
        if (hy1 - hy0 > 20) {
            wn_hit(x, hy0, rw, hy1 - hy0, ACT_LIST, i);
        }
    }
    if (L.mode == LM_ROUND) {
        gfx_fill_rect(0, 0, L.W, L.py, wn_rgb3(BG1));
        wn_bg_rows(bot, L.H);  // the bottom cap stays clear: the rows stop at the end of the list box
    }
    wn_header(s_list == LS_GRAPES ? WT(W_GRAPES) : WT(W_REGIONS), L.py);
    (void)t;
}

static void draw_nodata(float t)
{
    int W = L.W, H = L.H;
    int cy = L.mode == LM_PORT ? 150 : H * 28 / 100;
    wn_glass(W / 2, cy + (L.mode == LM_PORT ? 70 : H / 6), L.mode == LM_PORT ? 160 : H / 3, WN_GL_BURGUNDY, NULL, 0, 0,
             false, t);
    int tw = L.mode == LM_ROUND ? W * 62 / 100 : W - 24;
    int y = L.mode == LM_PORT ? 300 : H * 52 / 100;
    int n = wn_para_c(L.mode == LM_LAND ? &KF_TEXT : &KF_BIG, W / 2, tw, y, WT(W_NODATA), C_ACCENT, 3);
    y += n * (L.mode == LM_LAND ? KF_TEXT.line : KF_BIG.line) + 4;
    n = wn_para_c(&KF_NAME, W / 2, tw, y, WT(W_NODATA2), C_TEXT, 9);
    y += n * KF_NAME.line + 10;
    int bw = L.mode == LM_PORT ? W - 30 : W * 4 / 10, bh = L.mode == LM_LAND ? 40 : 48;
    if (y + bh > H - 8) {
        y = H - 8 - bh;
    }
    wn_button(W / 2 - bw / 2, y, bw, bh, WT(W_RETRY), ACT_RETRY, 0, true);
}

// ---- the actions ----
static void wn_act(int act, int arg)
{
    switch (act) {
    case ACT_BACK:
        wn_back();
        break;
    case ACT_HOME:
        s_nback = 0;
        wn_go(ST_TITLE, -1);
        break;
    case ACT_START:
        memset(s_ans, 0xFF, sizeof s_ans);
        s_q = 0;
        s_tab = 0;
        wn_go(ST_Q, 1);
        wn_save();
        break;
    case ACT_CONT:
        if (wn_load()) {
            if (s_state == ST_RESULT) {
                wn_result_show(1);
            } else {
                wn_go(ST_Q, 1);
            }
        }
        break;
    case ACT_LEARN:
        s_nback = 0;
        wn_go(ST_LEARN, 1);
        break;
    case ACT_ANSWER:
        s_ans[s_q] = (uint8_t)arg;
        if (s_q + 1 < WN_NQ) {
            s_q++;
            wn_go(ST_Q, 1);
            wn_save();
        } else {
            s_tab = 0;
            wn_snd(SND_RESULT);
            wn_result_show(1);
        }
        break;
    case ACT_TAB:
        if (arg != s_tab && arg < s_res.n) {
            int d = arg > s_tab ? 1 : -1;
            s_tab = arg;
            s_parg = s_res.style[s_tab];
            pg_build();
            wn_go(ST_RESULT, d);
            wn_save();
        }
        break;
    case ACT_GRAPE:
        wn_page_open(PG_GRAPE, arg);
        break;
    case ACT_REGION:
        wn_page_open(PG_REGION, arg);
        break;
    case ACT_STYLE:
        wn_page_open(PG_STYLE, arg);
        break;
    case ACT_AGAIN:
        wn_act(ACT_START, 0);
        break;
    case ACT_LMENU:
        if (arg < 2) {
            wn_push();
            wn_list_open(arg == 0 ? LS_GRAPES : LS_REGIONS);
            wn_go(ST_LIST, 1);
        } else {
            wn_page_open(arg == 2 ? PG_TASTE : PG_CREDITS, 0);
        }
        break;
    case ACT_TASTE:
        if (arg < WN_NTASTE) {
            s_parg = arg;
            pg_build();
            wn_go(ST_PAGE, 1);
        } else {
            wn_back();
        }
        break;
    case ACT_LIST:
        wn_page_open(s_list == LS_GRAPES ? PG_GRAPE : PG_REGION, arg);
        break;
    case ACT_RETRY:
        wn_pack_find();
        if (s_pack[0]) {
            wn_cred_load();
            wn_go(ST_TITLE, 1);
        }
        break;
    default:
        break;
    }
}

static bool wn_scrolls(void)
{
    return s_state == ST_PAGE || s_state == ST_RESULT || s_state == ST_LIST;
}

static void input(const input_event_t *ev)
{
    s_t_touch = s_now;
    if (s_pend_act >= 0) {
        return;  // an answer is on its way
    }
    switch (ev->kind) {
    case IN_DOWN: {
        s_dx0 = ev->x;
        s_dy0 = ev->y;
        s_hdrag = false;
        s_hdx = 0;
        bool caught = wn_scrolls() && ks_down(&s_ks, (float)ev->y, ev->t_ms);
        int h = caught ? -1 : wn_hit_at(ev->x, ev->y);
        s_press_act = h >= 0 ? s_hit[h].act : -1;
        s_press_arg = h >= 0 ? s_hit[h].arg : 0;
        break;
    }
    case IN_MOVE: {
        int dx = ev->x - s_dx0, dy = ev->y - s_dy0;
        if (s_state == ST_RESULT && !s_hdrag && !ks_dragging(&s_ks) && (dx > 16 || dx < -16) &&
            (dx < 0 ? -dx : dx) > 2 * (dy < 0 ? -dy : dy)) {
            s_hdrag = true;
            s_press_act = -1;
            input_tap_cancel();
        }
        if (s_hdrag) {
            s_hdx = dx;
        } else if (wn_scrolls() && ks_move(&s_ks, (float)ev->y, ev->t_ms)) {
            s_press_act = -1;
            input_tap_cancel();
        }
        break;
    }
    case IN_UP:
        if (s_hdrag) {
            int d = s_hdx < -40 ? 1 : s_hdx > 40 ? -1 : 0;
            if (s_he) {
                d = -d;  // Hebrew: the next one is at the left
            }
            if (d && s_tab + d >= 0 && s_tab + d < s_res.n) {
                wn_snd(SND_NEXT);
                wn_act(ACT_TAB, s_tab + d);
            }
            s_hdrag = false;
        }
        if (wn_scrolls()) {
            ks_up(&s_ks, ev->t_ms);
        }
        break;
    case IN_TAP: {
        int h = wn_hit_at(ev->x, ev->y);
        s_press_act = -1;
        if (h < 0 || (wn_scrolls() && !ks_tap_ok(&s_ks) && s_hit[h].act != ACT_BACK && s_hit[h].act != ACT_TAB)) {
            break;
        }
        int act = s_hit[h].act, arg = s_hit[h].arg;
        if (act == ACT_ANSWER || act == ACT_LMENU || act == ACT_LIST || act == ACT_START) {
            // the press look for a moment, then the next screen
            wn_snd(SND_TAP);
            s_press_act = act;
            s_press_arg = arg;
            s_pend_act = act;
            s_pend_arg = arg;
            s_t_pend = s_now;
        } else {
            if (act != ACT_BACK) {
                wn_snd(SND_TAP);
            }
            wn_act(act, arg);
        }
        break;
    }
    default:
        break;
    }
}

static void update(int64_t now)
{
    s_now = now;
    if (s_pend_act >= 0 && now - s_t_pend > 140) {
        int a = s_pend_act, g = s_pend_arg;
        s_pend_act = -1;
        s_press_act = -1;
        if (a == ACT_ANSWER) {
            wn_snd(SND_NEXT);
        }
        wn_act(a, g);
    }
    if (wn_scrolls()) {
        ks_update(&s_ks, now);
    }
#ifdef ESP_PLATFORM
    // a rest when nothing moves: no touch for 4 s and no slide (the glass moves slowly: about 12 frames a second)
    if (now - s_t_touch > 4000 && now - s_t_anim > 1000 && !ks_moving(&s_ks)) {
        vTaskDelay(pdMS_TO_TICKS(60));
    }
#endif
}

// the slide: the frame moves in from the side and comes out of the dark
static void wn_slide(int64_t now)
{
    int64_t a = now - s_t_anim;
    if (a >= 260 || a < 0) {
        return;
    }
    float u = a / 260.0f, e = (1.0f - u) * (1.0f - u);
    int ox = (int)(e * L.W * 0.30f) * (s_he ? -s_dir : s_dir);
    if (ox) {
        for (int y = 0; y < gfx_h; y++) {
            uint16_t *row = g_fb + y * gfx_w;
            if (ox > 0) {
                memmove(row + ox, row, (size_t)(gfx_w - ox) * 2);
                for (int x = 0; x < ox; x++) {
                    row[x] = wn_rgb3(BG0);
                }
            } else {
                memmove(row, row - ox, (size_t)(gfx_w + ox) * 2);
                for (int x = gfx_w + ox; x < gfx_w; x++) {
                    row[x] = wn_rgb3(BG0);
                }
            }
        }
    }
    int dark = (int)(e * 200);
    if (dark > 8) {
        for (int y = 0; y < gfx_h; y++) {
            wn_hspan(0, gfx_w, y, wn_rgb3(BG0), dark);
        }
    }
}

static void render(int64_t now)
{
    s_now = now;
    s_tnow = now;
    s_frame++;
    s_loads = 1;
    s_nhit = 0;
    float t = now / 1000.0f;
    wn_bg(t);
    switch (s_state) {
    case ST_NODATA:
        draw_nodata(t);
        break;
    case ST_TITLE:
        draw_title(t);
        break;
    case ST_Q:
        draw_question(t);
        break;
    case ST_RESULT:
    case ST_PAGE:
        draw_page(t);
        break;
    case ST_LEARN:
        draw_learn(t);
        break;
    default:
        draw_list(t);
        break;
    }
    if (s_state == ST_RESULT && s_hdrag) {  // the side swipe: a hint of the move
        int a = s_hdx < 0 ? -s_hdx : s_hdx;
        wn_icon(IC_NEXT, s_hdx < 0 ? L.W - 18 : 18, L.H / 2, 20, ui_mix(C_DIM, C_ACCENT, a > 120 ? 255 : a * 2));
    }
    wn_slide(now);
}

// ---- the panel ----
static const char *const LANG_VALS[] = {"ENGLISH", "אנגלית", "HEBREW", "עברית"};
static const char *const SND_VALS[] = {"ON", "פועל", "OFF", "כבוי"};
enum {
    MI_LANG,
    MI_SND,
    MI_HOME
};
static const pitem_t ITEMS[] = {
        {PI_PICK, MI_LANG, 2, 0, {"LANGUAGE", "שפה"}, LANG_VALS, "wine_lang"},
        {PI_PICK, MI_SND, 2, 0, {"SOUND", "צליל"}, SND_VALS, "wine_snd"},
        {PI_ACT, MI_HOME, 0, 0, {"THE TITLE", "מסך הפתיחה"}, NULL, NULL},
};
static void item_set(int id, int v)
{
    if (id == MI_LANG) {
        s_he = v == 1;
        wn_layout();
        if (s_state == ST_PAGE || s_state == ST_RESULT) {
            float p = ks_pos(&s_ks);
            pg_build();
            ks_jump(&s_ks, p);
        }
    } else if (id == MI_SND) {
        s_snd = v == 0;
    } else if (id == MI_HOME) {
        s_nback = 0;
        wn_go(s_pack[0] ? ST_TITLE : ST_NODATA, -1);
    }
}
static const pitems_t PANEL = {ITEMS, 3, NULL, NULL, item_set, NULL, NULL};

static void enter(int64_t now)
{
    s_now = now;
    s_t_touch = now;
    s_he = store_get("wine_lang", 0) == 1;
    s_snd = store_get("wine_snd", 0) == 0;
    wn_layout();
    memset(s_img, 0, sizeof s_img);
    for (int i = 0; i < WN_NIMG; i++) {
        s_img[i].pic = -1;
    }
    s_img_bytes = 0;
    s_cred = NULL;
    s_nback = 0;
    s_pend_act = -1;
    s_press_act = -1;
    memset(s_ans, 0xFF, sizeof s_ans);
    s_saved = (store_get("wine_last", 0) >> 31) != 0;
    wn_pack_find();
    wn_cred_load();
    s_state = s_pack[0] ? ST_TITLE : ST_NODATA;
    s_t_anim = now;
    s_dir = 1;
    tfsfx_load_mem(WN_SFX_DATA, WN_SFX_LEN, SFX_NAMES, 4, 41);
    s_sfx_ok = 1;
    sysui_panel_items(&PANEL);
}

static void leave(void)
{
    if (s_state == ST_Q || s_state == ST_RESULT) {
        wn_save();
    }
    tfsfx_free();
    s_sfx_ok = 0;
    wn_img_clear();
    wn_bg_free();
    if (s_cred) {
        heap_caps_free(s_cred);
        s_cred = NULL;
    }
}
