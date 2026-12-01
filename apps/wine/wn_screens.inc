// WINE HELPER: the screens: the title, the questions (cards with photos or art), the result (1-3 wine styles), the
// LEARN menu, the lists of the grapes and the regions, the pages, and the NO DATA screen.

enum {
    ST_NODATA,
    ST_TITLE,
    ST_Q,
    ST_RESULT,
    ST_LEARN,
    ST_LIST,
    ST_PAGE
};
enum {
    PG_STYLE,
    PG_GRAPE,
    PG_REGION,
    PG_TASTE,
    PG_CREDITS
};
enum {
    LS_GRAPES,
    LS_REGIONS
};

static int s_state = ST_TITLE;
static int s_q;               // the question now
static uint8_t s_ans[WN_NQ];  // the answers (0xFF: none yet)
static wn_result_t s_res;
static int s_tab;                 // the style of the result that shows
static int s_pkind = -1, s_parg;  // the page that shows (ST_PAGE)
static int s_list;                // LS_*
static bool s_saved;              // the title offers CONTINUE
static char *s_cred;              // credits.txt of the pack (NULL: none)

// the words of the app
typedef struct {
    const char *en, *he;
} wn_w_t;
static const wn_w_t W_APP = {"WINE HELPER", "עוזר היין"}, W_TAG = {"A wine for your table", "יין לשולחן שלכם"};
static const wn_w_t W_START = {"CHOOSE A WINE", "בחרו יין"}, W_CONT = {"CONTINUE", "המשך"};
static const wn_w_t W_LEARN = {"LEARN", "ללמוד"}, W_AGAIN = {"NEW CHOICE", "בחירה חדשה"};
static const wn_w_t W_HOME = {"HOME", "למסך הראשי"}, W_SERVE = {"SERVE AT", "טמפרטורת הגשה"};
static const wn_w_t W_GLASS = {"THE GLASS", "הכוס"}, W_LABEL = {"ON THE LABEL", "על התווית"};
static const wn_w_t W_WHY = {"WHY IT WORKS", "למה זה מתאים"}, W_WINES = {"WINES TO TRY", "יינות לנסות"};
static const wn_w_t W_GRAPES = {"GRAPES", "ענבים"}, W_REGIONS = {"REGIONS", "אזורים"};
static const wn_w_t W_TASTE = {"HOW TO TASTE", "איך טועמים"}, W_CREDITS = {"PHOTO CREDITS", "קרדיט לתמונות"};
static const wn_w_t W_REDG = {"Red grape", "ענב אדום"}, W_WHITEG = {"White grape", "ענב לבן"};
static const wn_w_t W_ISRAEL = {"Israel", "ישראל"}, W_WORLD = {"The world of wine", "עולם היין"};
static const wn_w_t W_NEXT = {"NEXT STEP", "השלב הבא"}, W_DONE = {"DONE", "סיום"};
static const wn_w_t W_NODATA = {"NO DATA: INSERT THE CARD", "אין נתונים: הכניסו את הכרטיס"};
static const wn_w_t W_NODATA2 = {
        "The photos of WINE HELPER are on the SD card (the folder wine). Put in the card, then "
        "tap TRY AGAIN.",
        "התמונות של עוזר היין נמצאות בכרטיס הזיכרון, בתיקייה wine. הכניסו את הכרטיס ואז "
        "לחצו נסו שוב."};
static const wn_w_t W_RETRY = {"TRY AGAIN", "נסו שוב"}, W_STEP = {"STEP", "שלב"};
static const wn_w_t W_CREDTXT = {"The photos come from Wikimedia Commons with a free licence. The licence and the "
                                 "author of each photo:",
                                 "התמונות מוויקישיתוף ברישיון חופשי. הרישיון והיוצר של כל תמונה:"};
#define WT(w) (s_he ? (w).he : (w).en)

// ---- the credits of the photos (credits.txt: "<name>|<the credit>" lines) ----
static void wn_cred_load(void)
{
    if (s_cred || !s_pack[0]) {
        return;
    }
    char p[96];
    snprintf(p, sizeof p, "%scredits.txt", s_pack);
    FILE *f = fopen(p, "rb");
    if (!f) {
        return;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 0 && n < 64000) {
        s_cred = heap_caps_malloc((size_t)n + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (s_cred) {
            n = (long)fread(s_cred, 1, (size_t)n, f);
            s_cred[n] = 0;
            for (long i = 0; i < n; i++) {
                if (s_cred[i] == '\n' || s_cred[i] == '\r') {
                    s_cred[i] = 0;
                }
            }
            s_cred[n] = 0;
        }
    }
    fclose(f);
}
// the credit of the photo pic (NULL: none); the lines of the file end at the end of the buffer (two zeros)
static const char *wn_cred(int pic)
{
    if (!s_cred || pic < 0) {
        return NULL;
    }
    const char *nm = WN_PIC[pic];
    size_t ln = strlen(nm);
    for (const char *p = s_cred; *p || p[1];) {
        if (!*p) {
            p++;
            continue;
        }
        if (!strncmp(p, nm, ln) && p[ln] == '|') {
            return p + ln + 1;
        }
        p += strlen(p);
    }
    return NULL;
}

// ---- the pages ----
static char s_tmp[8][120];  // made text of a page (temperatures, sub lines)

static void pg_style_build(int si, int k)
{
    const wn_style_t *s = &WN_STYLE[si];
    const wn_region_t *rg = &WN_REGION[s->region];
    pg_reset();
    s_hero.kind = HERO_STYLE;
    s_hero.arg = si;
    s_hero.pic = rg->pic;
    pg_add(BK_HERO, 0, NULL, NULL, 0, 0);
    pg_add(BK_TITLE, 0, TX(s->name), NULL, 0, 0);
    if (s->ngrape > 1) {
        snprintf(s_tmp[0], sizeof s_tmp[0], "%s, %s  |  %s", TX(WN_GRAPE[s->grape[0]].name),
                 TX(WN_GRAPE[s->grape[1]].name), TX(rg->name));
    } else {
        snprintf(s_tmp[0], sizeof s_tmp[0], "%s  |  %s", TX(WN_GRAPE[s->grape[0]].name), TX(rg->name));
    }
    pg_add(BK_SUB, 0, s_tmp[0], NULL, 0, 0);
    pg_add(BK_PARA, 0, TX(s->desc), NULL, 0, 0);
    if (k >= 0) {
        for (int i = 0; i < s_res.nreason[k]; i++) {
            pg_add(BK_REASON, IC_CHECK, TX(WN_REASON[s_res.reason[k][i]]), i == 0 ? WT(W_WHY) : NULL, 0, 0);
        }
        if (k == 0 && s_res.note >= 0) {
            pg_add(BK_NOTE, 0, TX(WN_NOTE[s_res.note]), NULL, 0, 0);
        }
    }
    if (s_he) {
        snprintf(s_tmp[1], sizeof s_tmp[1], "%d-%d מעלות", s->t_lo, s->t_hi);
    } else {
        snprintf(s_tmp[1], sizeof s_tmp[1],
                 "%d-%d \xc2\xb0"
                 "C",
                 s->t_lo, s->t_hi);
    }
    pg_add(BK_INFO, IC_TEMP, s_tmp[1], WT(W_SERVE), 0, 0);
    pg_add(BK_INFO, IC_GLASS, TX(WN_GLASS[s->glass]), WT(W_GLASS), 0, 0);
    pg_add(BK_INFO, IC_LABEL, TX(s->label), WT(W_LABEL), 0, 0);
    for (int i = 0; i < s->ngrape; i++) {
        pg_add(BK_LINK, IC_GRAPE, TX(WN_GRAPE[s->grape[i]].name), NULL, ACT_GRAPE, s->grape[i]);
    }
    pg_add(BK_LINK, IC_PIN, TX(rg->name), NULL, ACT_REGION, s->region);
    if (k >= 0) {
        pg_add(BK_BUTTON, 1, WT(W_AGAIN), NULL, ACT_AGAIN, 0);
        pg_add(BK_BUTTON, 0, WT(W_HOME), NULL, ACT_HOME, 0);
    }
    pg_add(BK_CREDIT, 0, wn_cred(rg->pic), NULL, 0, 0);
    pg_layout();
}
static void pg_grape_build(int gi)
{
    const wn_grape_t *g = &WN_GRAPE[gi];
    pg_reset();
    s_hero.kind = HERO_PIC;
    s_hero.pic = g->pic;
    pg_add(BK_HERO, 0, NULL, NULL, 0, 0);
    pg_add(BK_TITLE, 0, TX(g->name), NULL, 0, 0);
    pg_add(BK_SUB, 0, g->red ? WT(W_REDG) : WT(W_WHITEG), NULL, 0, 0);
    pg_add(BK_PARA, 0, TX(g->text), NULL, 0, 0);
    pg_add(BK_HEAD, 0, WT(W_WINES), NULL, 0, 0);
    for (int i = 0; i < WN_NSTYLE; i++) {
        const wn_style_t *s = &WN_STYLE[i];
        if (s->grape[0] == gi || (s->ngrape > 1 && s->grape[1] == gi)) {
            pg_add(BK_LINK, IC_GLASS, TX(s->name), NULL, ACT_STYLE, i);
        }
    }
    pg_add(BK_CREDIT, 0, wn_cred(g->pic), NULL, 0, 0);
    pg_layout();
}
static void pg_region_build(int ri)
{
    const wn_region_t *r = &WN_REGION[ri];
    pg_reset();
    s_hero.kind = HERO_PIC;
    s_hero.pic = r->pic;
    pg_add(BK_HERO, 0, NULL, NULL, 0, 0);
    pg_add(BK_TITLE, 0, TX(r->name), NULL, 0, 0);
    pg_add(BK_SUB, 0, r->il ? WT(W_ISRAEL) : WT(W_WORLD), NULL, 0, 0);
    pg_add(BK_PARA, 0, TX(r->text), NULL, 0, 0);
    pg_add(BK_HEAD, 0, WT(W_WINES), NULL, 0, 0);
    for (int i = 0; i < WN_NSTYLE; i++) {
        if (WN_STYLE[i].region == ri) {
            pg_add(BK_LINK, IC_GLASS, TX(WN_STYLE[i].name), NULL, ACT_STYLE, i);
        }
    }
    pg_add(BK_CREDIT, 0, wn_cred(r->pic), NULL, 0, 0);
    pg_layout();
}
static void pg_taste_build(int k)
{
    pg_reset();
    s_hero.kind = HERO_TASTE;
    s_hero.arg = k;
    pg_add(BK_HERO, 0, NULL, NULL, 0, 0);
    snprintf(s_tmp[0], sizeof s_tmp[0], "%d. %s", k + 1, TX(WN_TASTE[k].title));
    pg_add(BK_TITLE, 0, s_tmp[0], NULL, 0, 0);
    snprintf(s_tmp[1], sizeof s_tmp[1], "%s %d / %d", WT(W_STEP), k + 1, WN_NTASTE);
    pg_add(BK_SUB, 0, s_tmp[1], NULL, 0, 0);
    pg_add(BK_PARA, 0, TX(WN_TASTE[k].text), NULL, 0, 0);
    pg_add(BK_BUTTON, 1, k + 1 < WN_NTASTE ? WT(W_NEXT) : WT(W_DONE), NULL, ACT_TASTE, k + 1);
    pg_layout();
}
static void pg_credits_build(void)
{
    pg_reset();
    pg_add(BK_PARA, 0, WT(W_CREDTXT), NULL, 0, 0);
    // the credits are many: one block of lines for each group of photos (the pool of lines limits it)
    static char grp[4][1400];
    int g = 0, o = 0;
    for (int i = 0; i < WN_NPIC; i++) {
        const char *c = wn_cred(i);
        if (!c) {
            continue;
        }
        int n = snprintf(grp[g] + o, sizeof grp[g] - (size_t)o, "%s%s", o ? " / " : "", c);
        if (n < 0 || o + n >= (int)sizeof grp[g] - 1) {
            grp[g][o] = 0;
            if (++g >= 4) {
                break;
            }
            o = 0;
            n = snprintf(grp[g], sizeof grp[g], "%s", c);
        }
        o += n;
    }
    for (int i = 0; i <= g && i < 4; i++) {
        pg_add(BK_CREDIT, 0, grp[i], NULL, 0, 0);
    }
    pg_layout();
}
static void pg_build(void)
{
    switch (s_pkind) {
    case PG_STYLE:
        pg_style_build(s_parg, s_state == ST_RESULT ? s_tab : -1);
        break;
    case PG_GRAPE:
        pg_grape_build(s_parg);
        break;
    case PG_REGION:
        pg_region_build(s_parg);
        break;
    case PG_TASTE:
        pg_taste_build(s_parg);
        break;
    default:
        pg_credits_build();
        break;
    }
}

// ---- the cards (the answers of a question, the LEARN menu) ----
typedef struct {
    const char *text;
    int pic;    // a photo, or -1
    int art_q;  // the art of an answer (question, answer), or -1
    int art_i;
    bool on;  // the answer of before (a gold edge)
} wn_card_t;

// the grid for n cards in the area: the count of the columns
static int wn_cols(int n, int aw, int ah, int gap)
{
    int best = 1;
    float bs = 1e9f;
    for (int c = 1; c <= n; c++) {
        int r = (n + c - 1) / c;
        int w = (aw - gap * (c - 1)) / c, h = (ah - gap * (r - 1)) / r;
        if (w < 64 || h < 48) {
            continue;
        }
        float a = (float)w / (float)h, d = a > L.aspect ? a / L.aspect : L.aspect / a;
        d += 0.25f * (c * r - n);  // empty places
        if (d < bs) {
            bs = d;
            best = c;
        }
    }
    return best;
}

static void wn_card_draw(const wn_card_t *c, int x, int y, int w, int h, int act, int arg, float t)
{
    bool pr = wn_pressed(act, arg);
    int r = L.r;
    wn_img_t *e = c->pic >= 0 ? wn_img(c->pic, w, h) : NULL;
    if (e) {
        ui_rrect(x, y, w, h, r, C_CARD);
        wn_img_draw(e, x, y, r, 0, gfx_h, 255);
    } else {
        ui_rrect(x, y, w, h, r, pr ? rgb(84, 36, 52) : rgb(62, 26, 38));
        if (c->art_q >= 0) {
            int lh = KF_NAME.line + 10;
            wn_answer_art(c->art_q, c->art_i, x + 4, y + 4, w - 8, h - lh - 4, t);
        }
    }
    // the name on a dark band at the bottom
    static const kfont_t *const F[] = {&KF_TEXT, &KF_NAME, &KF_LABEL};
    bool big = L.mode == LM_TAB || L.mode == LM_ROUND;
    const kfont_t *f = wn_fit(big ? F : F + 1, big ? 3 : 2, c->text, w - 10);
    wn_span_t sp[2];
    int nl = wn_w(f, c->text, (int)strlen(c->text)) > w - 10 ? wn_wrap(f, c->text, w - 10, sp, 2) : 0;
    int bh = (nl == 2 ? 2 : 1) * f->line + 8;
    if (e) {
        for (int j = 0; j < bh + 12; j++) {
            int a = j < 12 ? j * 14 : 170;
            int yy = y + h - bh - 12 + j, in = wn_corner(yy - y, h, r);
            wn_hspan(x + in, x + w - in, yy, rgb(12, 4, 8), a);
        }
    }
    if (nl == 2) {
        wn_text_n(f, x + w / 2, y + h - bh + 4 + f->asc, sp[0].s, sp[0].n, C_TEXT);
        wn_text_n(f, x + w / 2, y + h - bh + 4 + f->asc + f->line, sp[1].s, sp[1].n, C_TEXT);
    } else {
        wn_text_c(f, x + w / 2, y + h - bh / 2 + f->asc / 2, c->text, C_TEXT);
    }
    if (pr || c->on) {
        for (int k = 0; k < (pr ? 3 : 2); k++) {
            ui_rbox(x - k, y - k, w + 2 * k, h + 2 * k, r + k, 0, pr ? rgb(250, 220, 150) : C_ACCENT, 1);
        }
    }
    wn_hit(x, y, w, h, act, arg);
}

// the cards in the area, in a grid; first = the index of the first card for the hit arg
static void wn_cards(const wn_card_t *c, int n, int ax, int ay, int aw, int ah, int act, float t)
{
    int gap = L.mode == LM_TAB ? 12 : 6;
    int cols = wn_cols(n, aw, ah, gap), rows = (n + cols - 1) / cols;
    int w = (aw - gap * (cols - 1)) / cols, h = (ah - gap * (rows - 1)) / rows;
    if (h > w * 3 / 2 && L.mode != LM_PORT) {
        h = w * 3 / 2;
    }
    int th = rows * h + (rows - 1) * gap, y0 = ay + (ah - th) / 2;
    for (int i = 0; i < n; i++) {
        int row = i / cols, col = i % cols;
        int inrow = row == rows - 1 ? n - row * cols : cols;
        int rw = inrow * w + (inrow - 1) * gap, x0 = ax + (aw - rw) / 2;
        if (s_he) {
            col = inrow - 1 - col;  // Hebrew: the first card at the right
        }
        wn_card_draw(&c[i], x0 + col * (w + gap), y0 + row * (h + gap), w, h, act, i, t);
    }
}
