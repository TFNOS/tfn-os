// WINE HELPER: a page = a list of blocks in one column that scrolls (kscroll): the hero picture, a title, lines of
// text, the reasons, the facts with an icon, a note, the links and the keys. The page of a wine style, of a grape, of
// a region, of a tasting step and of the photo credits.

enum {
    BK_HERO,
    BK_TITLE,
    BK_SUB,
    BK_PARA,
    BK_REASON,
    BK_INFO,
    BK_NOTE,
    BK_LINK,
    BK_BUTTON,
    BK_CREDIT,
    BK_HEAD
};
enum {
    HERO_STYLE,
    HERO_PIC,
    HERO_TASTE
};
// the actions of the targets
enum {
    ACT_NONE,
    ACT_BACK,
    ACT_HOME,
    ACT_START,
    ACT_CONT,
    ACT_LEARN,
    ACT_ANSWER,
    ACT_TAB,
    ACT_GRAPE,
    ACT_REGION,
    ACT_STYLE,
    ACT_AGAIN,
    ACT_LMENU,
    ACT_TASTE,
    ACT_RETRY,
    ACT_LIST
};

typedef struct {
    uint8_t kind, icon;
    int16_t act, arg;
    const char *text, *label;
    int16_t y, h;
    int16_t l0, nl;  // the lines in the pool
} wn_blk_t;
#define WN_NBLK  40
#define WN_NLINE 220
static wn_blk_t s_blk[WN_NBLK];
static int s_nblk;
static wn_span_t s_ln[WN_NLINE];
static int s_nln;
static int s_page_h;
static kscroll_t s_ks;
// the hero of the page
static struct {
    int kind, arg, pic;
} s_hero;

static void pg_reset(void)
{
    s_nblk = 0;
    s_nln = 0;
    s_hero.kind = -1;
    s_hero.pic = -1;
}
static void pg_add(int kind, int icon, const char *text, const char *label, int act, int arg)
{
    if (s_nblk >= WN_NBLK || (kind != BK_HERO && !text)) {
        return;
    }
    wn_blk_t *b = &s_blk[s_nblk++];
    memset(b, 0, sizeof *b);
    b->kind = (uint8_t)kind;
    b->icon = (uint8_t)icon;
    b->text = text;
    b->label = label;
    b->act = (int16_t)act;
    b->arg = (int16_t)arg;
}
static const kfont_t *pg_font(int kind)
{
    if (L.mode == LM_ROUND) {  // the round panel has small px (about 0.1 mm): bigger faces
        return kind == BK_TITLE                    ? &KF_TITLE
               : kind == BK_SUB || kind == BK_HEAD ? &KF_TEXT
               : kind == BK_CREDIT                 ? &KF_NAME
                                                   : &KF_BIG;
    }
    switch (kind) {
    case BK_TITLE:
        return L.mode == LM_LAND ? &KF_TEXT : &KF_BIG;
    case BK_SUB:
    case BK_HEAD:
        return &KF_NAME;
    case BK_CREDIT:
        return &KF_LABEL;
    case BK_NOTE:
        return L.mode == LM_LAND ? &KF_NAME : &KF_TEXT;
    default:
        return L.mode == LM_LAND ? &KF_NAME : &KF_TEXT;
    }
}
#define PG_IN 10                                           // the inside margin of the column
#define PG_LF (L.mode == LM_ROUND ? &KF_NAME : &KF_LABEL)  // the face of the small label over a fact
static int pg_hero_h(void)
{
    if (L.hw) {
        return 0;
    }
    return L.mode == LM_ROUND ? L.pw * 46 / 100 : L.pw * 118 / 100;
}
// the text width of a block
static int pg_tw(int kind)
{
    int w = L.pw - 2 * PG_IN;
    if (kind == BK_REASON || kind == BK_INFO) {
        w -= 26;
    }
    if (kind == BK_NOTE) {
        w -= 30;
    }
    return w;
}
// the width of the name of a link (between the icon and the arrow)
static int pg_link_w(void)
{
    return L.pw - 2 * PG_IN - 64;
}
// the lines and the heights of all blocks
static void pg_layout(void)
{
    int y = 0;
    s_nln = 0;
    for (int i = 0; i < s_nblk; i++) {
        wn_blk_t *b = &s_blk[i];
        const kfont_t *f = pg_font(b->kind);
        b->y = (int16_t)y;
        if (b->kind == BK_HERO) {
            b->h = (int16_t)pg_hero_h();
            y += b->h + (b->h ? 10 : 6);
            continue;
        }
        if (b->kind == BK_LINK || b->kind == BK_BUTTON) {
            b->h = L.mode == LM_LAND ? 40 : L.mode == LM_ROUND ? 58 : 46;
            b->nl = 0;
            if (b->kind == BK_LINK && wn_w(&KF_NAME, b->text, (int)strlen(b->text)) > pg_link_w()) {
                b->l0 = (int16_t)s_nln;  // a long name: two lines
                b->nl = (int16_t)wn_wrap(&KF_NAME, b->text, pg_link_w(), s_ln + s_nln, WN_NLINE - s_nln > 2 ? 2 : 0);
                s_nln += b->nl;
                b->h = (int16_t)(b->nl * KF_NAME.line + 14 > b->h ? b->nl * KF_NAME.line + 14 : b->h);
            }
            y += b->h + 8;
            continue;
        }
        b->l0 = (int16_t)s_nln;
        b->nl = (int16_t)wn_wrap(f, b->text, pg_tw(b->kind), s_ln + s_nln, WN_NLINE - s_nln);
        s_nln += b->nl;
        int lab = b->label ? PG_LF->line + 2 : 0;
        b->h = (int16_t)(lab + b->nl * f->line + (b->kind == BK_NOTE ? 16 : 0));
        int gap = b->kind == BK_TITLE ? 2 : b->kind == BK_HEAD ? 4 : b->kind == BK_SUB ? 10 : 10;
        y += b->h + gap;
    }
    s_page_h = y + 16;
    ks_init(&s_ks, (float)L.ph, (float)(s_page_h - L.ph));
}

// the hero: a photo (cover fit), and for a style the glass and the bottle in front
static void pg_hero_draw(int x, int y, int w, int h, int cy0, int cy1, float t)
{
    if (h <= 0) {
        return;
    }
    int r = L.hw ? 0 : L.mode == LM_ROUND ? 16 : 0;
    if (s_hero.kind < 0) {  // a page with no photo (the credits) in a side box: a glass
        static const uint8_t W[3] = {128, 12, 34};
        wn_glass(x + w / 2, y + h - 14, h * 7 / 10 < w * 3 / 2 ? h * 7 / 10 : w * 3 / 2, WN_GL_BORDEAUX, W, 0.5f, 0.3f,
                 false, t);
        return;
    }
    if (s_hero.kind == HERO_TASTE) {
        ui_rrect(x, y, w, h, r ? r : 1, rgb(48, 20, 30));
        wn_taste_art(s_hero.arg, x, y, w, h, t);
        return;
    }
    wn_img_t *e = wn_img(s_hero.pic, w, h);
    if (e) {
        wn_img_draw(e, x, y, r, cy0, cy1, 255);
    } else {
        for (int j = 0; j < h; j++) {
            if (y + j >= cy0 && y + j < cy1) {
                gfx_fill_rect(x, y + j, w, 1, wn_lerp3(BG1, (const uint8_t[3]){70, 34, 46}, j * 255 / h));
            }
        }
    }
    if (s_hero.kind == HERO_STYLE) {
        const wn_style_t *s = &WN_STYLE[s_hero.arg];
        const uint8_t wine[3] = {s->r, s->g, s->b};
        // a dark floor under the glass and the bottle
        for (int j = h * 55 / 100; j < h; j++) {
            if (y + j >= cy0 && y + j < cy1) {
                wn_hspan(x, x + w, y + j, rgb(16, 6, 10), (j - h * 55 / 100) * 230 / (h * 45 / 100));
            }
        }
        int gh = h * 70 / 100 > w * 9 / 10 ? w * 9 / 10 : h * 70 / 100;
        if (y + h - 6 < cy1 && y + h - gh > cy0 - 10) {
            int gx = s_he ? x + w * 34 / 100 : x + w * 66 / 100, bx = s_he ? x + w * 74 / 100 : x + w * 26 / 100;
            wn_bottle(bx, y + h - 8, gh * 108 / 100, s->bottle, wine);
            float sw = 0.5f + 0.5f * fsin(t * 0.7f);
            wn_glass(gx, y + h - 8, gh, s->glass, wine, (s->col & WN_C_S) ? 0.24f : 0.55f, sw * 0.6f,
                     (s->col & WN_C_S) != 0, t);
        }
    }
}

// one block at the screen place y (the clip: the column rows cy0..cy1)
static void pg_block_draw(const wn_blk_t *b, int x, int y, int cy0, int cy1, float t)
{
    const kfont_t *f = pg_font(b->kind);
    int tx = x + PG_IN, tw = pg_tw(b->kind);
    if (b->kind == BK_HERO) {
        pg_hero_draw(x, y, L.pw, b->h, cy0, cy1, t);
        return;
    }
    if (b->kind == BK_LINK || b->kind == BK_BUTTON) {
        if (y + b->h < cy0 || y > cy1) {
            return;
        }
        if (b->kind == BK_BUTTON) {
            wn_button(tx, y, L.pw - 2 * PG_IN, b->h, b->text, b->act, b->arg, b->icon == 1);
            return;
        }
        bool pr = wn_pressed(b->act, b->arg);
        ui_rbox(tx, y, L.pw - 2 * PG_IN, b->h, 12, pr ? rgb(90, 40, 56) : rgb(52, 22, 32), C_LINE, 1);
        int ix = s_he ? tx + L.pw - 2 * PG_IN - 18 : tx + 18;
        wn_icon(b->icon, ix, y + b->h / 2, 16, C_ACCENT);
        int lw = pg_link_w();
        if (b->nl >= 2) {
            int base = y + (b->h - 2 * KF_NAME.line) / 2 + KF_NAME.asc + 2;
            for (int i = 0; i < b->nl; i++) {
                const wn_span_t *s = &s_ln[b->l0 + i];
                wn_text_s(&KF_NAME, tx + 36, lw, base + i * KF_NAME.line, s->s, s->n, C_TEXT);
            }
        } else {
            const kfont_t *lf = wn_fit((const kfont_t *const[]){&KF_TEXT, &KF_NAME}, 2, b->text, lw);
            wn_text_s(lf, tx + 36, lw, y + b->h / 2 + lf->asc / 2, b->text, (int)strlen(b->text), C_TEXT);
        }
        wn_icon(IC_NEXT, s_he ? tx + 14 : tx + L.pw - 2 * PG_IN - 14, y + b->h / 2, 12, C_DIM);
        int hy0 = y < cy0 ? cy0 : y, hy1 = y + b->h > cy1 ? cy1 : y + b->h;
        if (hy1 - hy0 > 20) {
            wn_hit(tx, hy0, L.pw - 2 * PG_IN, hy1 - hy0, b->act, b->arg);
        }
        return;
    }
    if (y + b->h < cy0 - 30 || y > cy1 + 30) {
        return;
    }
    int ly = y;
    if (b->kind == BK_NOTE) {
        ui_rbox(tx, y, L.pw - 2 * PG_IN, b->h, 10, C_NOTE, C_ACCENT, 1);
        wn_icon(IC_NOTE, s_he ? tx + L.pw - 2 * PG_IN - 16 : tx + 16, y + 8 + f->line / 2, 16, C_ACCENT);
        tx += s_he ? 6 : 30;
        ly += 8;
    }
    if (b->kind == BK_REASON || b->kind == BK_INFO) {
        int ix = s_he ? x + L.pw - PG_IN - 10 : tx + 10;
        wn_icon(b->icon, ix, y + (b->label ? PG_LF->line : f->line / 2) + 2, 18,
                b->kind == BK_REASON ? rgb(150, 200, 120) : C_ACCENT);
        if (!s_he) {
            tx += 26;
        }
    }
    if (b->label) {
        wn_text_s(PG_LF, tx, tw, ly + PG_LF->asc, b->label, (int)strlen(b->label), C_ACCENT);
        ly += PG_LF->line + 2;
    }
    uint16_t col = b->kind == BK_TITLE    ? rgb(250, 236, 214)
                   : b->kind == BK_SUB    ? C_ACCENT
                   : b->kind == BK_HEAD   ? C_ACCENT
                   : b->kind == BK_CREDIT ? rgb(150, 126, 120)
                                          : C_TEXT;
    for (int i = 0; i < b->nl; i++) {
        int base = ly + f->asc + i * f->line;
        if (base > cy0 && base - f->asc < cy1) {
            const wn_span_t *s = &s_ln[b->l0 + i];
            if (b->kind == BK_TITLE && L.mode == LM_ROUND) {
                wn_text_n(f, x + L.pw / 2, base, s->s, s->n, col);
            } else {
                wn_text_s(f, tx, tw, base, s->s, s->n, col);
            }
        }
    }
}

// the page in its column, from the scroll place; the blocks out of the column rows are clipped by the header and
// the edges that the caller draws after it
static void pg_draw(float t)
{
    int off = ks_ipos(&s_ks);
    int cy0 = L.py, cy1 = L.py + L.ph;
    if (L.hw) {
        pg_hero_draw(L.hx, L.hy, L.hw, L.hh, L.hy, L.hy + L.hh, t);
    }
    for (int i = 0; i < s_nblk; i++) {
        pg_block_draw(&s_blk[i], L.px, L.py + s_blk[i].y - off, cy0, cy1, t);
    }
    int at, size, alpha;
    if (ks_bar(&s_ks, L.ph, &at, &size, &alpha)) {
        int bx = s_he ? L.px + 2 : L.px + L.pw - 4;
        ui_rrect(bx, L.py + at, 3, size, 1, rgb(200, 170, 160));
        (void)alpha;
    }
}
