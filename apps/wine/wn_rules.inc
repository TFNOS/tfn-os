// WINE HELPER: the rule engine. It gives each wine style a score for the answers (the food first, then the occasion,
// the colour, the weight, the sweetness and the price), keeps the best 1-3 styles with different main grapes, and
// chooses the reasons and a note. A test on the PC checks each path of answers (MANUAL.md, WINE HELPER).
// The answers: a[WN_Q_FOOD] 0..8, a[WN_Q_OCC] 0..5, a[WN_Q_COL] 0..4 (4 = any), a[WN_Q_BODY] 0..3, a[WN_Q_SWEET] 0..3,
// a[WN_Q_BUDGET] 0..3 (3 = any).

#define WN_ANY_COL 4
#define WN_ANY     3
#define WN_SHOW    3
#define WN_MARGIN  30  // a second or a third style shows when its score is this near to the best

typedef struct {
    uint8_t n;               // the count of the styles (1..3)
    uint8_t style[WN_SHOW];  // the index in WN_STYLE
    int16_t score[WN_SHOW];
    uint8_t reason[WN_SHOW][2];
    uint8_t nreason[WN_SHOW];
    int8_t note;  // WN_N_* or -1
} wn_result_t;

static const uint8_t WN_COLBIT[4] = {WN_C_R, WN_C_W, WN_C_P, WN_C_S};

static int wn_abs(int v)
{
    return v < 0 ? -v : v;
}

static bool wn_col_ok(const wn_style_t *s, int col)
{
    return col >= WN_ANY_COL || (s->col & WN_COLBIT[col]) != 0;
}

// the score of one style for the answers (a higher score = a better match)
static int wn_score(const wn_style_t *s, const uint8_t *a)
{
    int f = a[WN_Q_FOOD], sc = 12 * s->food[f] + 4 * s->occ[a[WN_Q_OCC]];
    if (a[WN_Q_COL] < WN_ANY_COL) {
        sc += 20;  // (wn_pick keeps only the styles of the colour)
    }
    if (a[WN_Q_BODY] < WN_ANY) {
        int d = wn_abs(s->body - (a[WN_Q_BODY] + 1));
        sc += d == 0 ? 10 : d == 1 ? 0 : -12;
    }
    if (a[WN_Q_SWEET] < WN_ANY) {
        int d = wn_abs(s->sweet - a[WN_Q_SWEET]);
        sc += d == 0 ? 12 : d == 1 ? -4 : -20;
    }
    if (a[WN_Q_BUDGET] < WN_ANY) {
        int b = a[WN_Q_BUDGET] + 1;
        sc += s->tier == b ? 6 : s->tier < b ? 2 : -6 * (s->tier - b);
    }
    if (f == WN_F_DESSERT && s->sweet < 2) {
        sc -= 20;  // the wine must be sweeter than the dessert
    }
    if (f == WN_F_FISH && s->tan >= 3) {
        sc -= 10;  // strong tannin and fish: a taste of metal
    }
    if (f == WN_F_SPICY && (s->tan >= 3 || (s->alc >= 3 && s->sweet == 0))) {
        sc -= 10;  // the spice makes the tannin and the alcohol burn
    }
    if (a[WN_Q_OCC] == WN_O_CELEBRATE && (s->col & WN_C_S)) {
        sc += 4;
    }
    return sc + (s->il ? 3 : 0);  // the wines of Israel get a good place
}

static bool wn_spark(const wn_style_t *s)
{
    return (s->col & WN_C_S) != 0;
}

// the reason of the food for the style s
static int wn_food_reason(const wn_style_t *s, int f)
{
    bool red = (s->col & WN_C_R) != 0, white = (s->col & (WN_C_W | WN_C_S)) != 0 && !red;
    switch (f) {
    case WN_F_MEAT:
        return s->tan >= 2 ? WN_R_MEAT_TAN : s->body >= 2 ? WN_R_MEAT_BODY : WN_R_MEAT_ACID;
    case WN_F_POULTRY:
        return white && s->body >= 3 ? WN_R_POUL_WHITE : red && s->tan <= 1 ? WN_R_POUL_RED : WN_R_POUL_MID;
    case WN_F_FISH:
        return red ? WN_R_FISH_RED : s->acid >= 3 ? WN_R_FISH_ACID : WN_R_FISH_CLEAN;
    case WN_F_SPICY:
        return s->sweet >= 1 ? WN_R_SPICY_SWEET : (s->alc <= 2 && s->tan <= 1) ? WN_R_SPICY_LOW : WN_R_SPICY_FRUIT;
    case WN_F_CHEESE:
        if (s->sweet >= 2) {
            return WN_R_CHEESE_SWEET;
        }
        if (wn_spark(s)) {
            return WN_R_CHEESE_BUBBLE;
        }
        if (red) {
            return WN_R_CHEESE_RED;
        }
        return s->acid >= 3 ? WN_R_CHEESE_ACID : WN_R_CHEESE_WHITE;
    case WN_F_PASTA:
        return s->acid >= 3 ? WN_R_PASTA_ACID : WN_R_PASTA_MID;
    case WN_F_VEG:
        return s->acid >= 3 ? WN_R_VEG_ACID : WN_R_VEG_LIGHT;
    case WN_F_DESSERT:
        return s->sweet >= 2 ? WN_R_DES_SWEET : WN_R_DES_DRY;
    default:
        return wn_spark(s) ? WN_R_NOFOOD_BUB : s->body >= 3 ? WN_R_NOFOOD_BIG : WN_R_NOFOOD_EASY;
    }
}

// the reason of the occasion (-1: none fits this style)
static int wn_occ_reason(const wn_style_t *s, int o)
{
    switch (o) {
    case WN_O_CELEBRATE:
        return wn_spark(s) ? WN_R_OCC_CELEB : s->tier >= 3 ? WN_R_OCC_GIFT_TOP : -1;
    case WN_O_BBQ:
        if ((s->col & WN_C_R) && s->body >= 2 && !wn_spark(s)) {
            return WN_R_OCC_BBQ_RED;
        }
        return (s->col & (WN_C_W | WN_C_P | WN_C_S)) ? WN_R_OCC_BBQ_COLD : -1;
    case WN_O_ROMANTIC:
        return WN_R_OCC_ROMANTIC;
    case WN_O_GIFT:
        return s->il ? WN_R_OCC_GIFT_IL : s->tier >= 3 ? WN_R_OCC_GIFT_TOP : -1;
    case WN_O_HOLIDAY:
        return WN_R_OCC_HOLIDAY;
    default:
        return s->tier == 1 ? WN_R_OCC_EVERY : -1;
    }
}

static void wn_reasons(wn_result_t *r, int k, const uint8_t *a)
{
    const wn_style_t *s = &WN_STYLE[r->style[k]];
    r->nreason[k] = 0;
    r->reason[k][r->nreason[k]++] = (uint8_t)wn_food_reason(s, a[WN_Q_FOOD]);
    int o = wn_occ_reason(s, a[WN_Q_OCC]);
    if (o < 0 && s->il) {
        o = WN_R_IL;
    }
    if (o >= 0) {
        r->reason[k][r->nreason[k]++] = (uint8_t)o;
    }
}

static int wn_note(const wn_result_t *r, const uint8_t *a)
{
    const wn_style_t *t = &WN_STYLE[r->style[0]];
    int f = a[WN_Q_FOOD];
    if (f == WN_F_DESSERT && t->sweet < 2) {
        return WN_N_DES_DRY;
    }
    if (f == WN_F_FISH && a[WN_Q_COL] == 0) {
        return WN_N_FISH_RED;
    }
    if (f == WN_F_SPICY && (t->tan >= 2 && t->sweet == 0) && (t->col & WN_C_R)) {
        return WN_N_SPICY_BIG;
    }
    bool body_far = a[WN_Q_BODY] < WN_ANY && wn_abs(t->body - (a[WN_Q_BODY] + 1)) >= 2;
    bool sweet_far = a[WN_Q_SWEET] < WN_ANY && wn_abs(t->sweet - a[WN_Q_SWEET]) >= 2;
    if (t->food[f] < 2 && a[WN_Q_COL] < WN_ANY_COL) {
        return WN_N_COLFOOD;
    }
    if (body_far || sweet_far || t->food[f] < 2) {
        return WN_N_MISMATCH;
    }
    if (r->n < 2) {
        return WN_N_FEW;
    }
    return -1;
}

static void wn_pick(const uint8_t *a, wn_result_t *r)
{
    int sc[WN_NSTYLE];
    bool used[WN_NSTYLE];
    for (int i = 0; i < WN_NSTYLE; i++) {
        sc[i] = wn_score(&WN_STYLE[i], a);
        used[i] = !wn_col_ok(&WN_STYLE[i], a[WN_Q_COL]);
    }
    r->n = 0;
    while (r->n < WN_SHOW) {
        int best = -1;
        for (int i = 0; i < WN_NSTYLE; i++) {
            if (used[i]) {
                continue;
            }
            // the same main grape, colour and price as a style that shows, or a third style of one grape: skip it
            bool same = false;
            int ng = 0;
            for (int k = 0; k < r->n; k++) {
                const wn_style_t *o = &WN_STYLE[r->style[k]];
                if (o->grape[0] == WN_STYLE[i].grape[0]) {
                    ng++;
                    same |= o->col == WN_STYLE[i].col && o->tier == WN_STYLE[i].tier;
                }
            }
            same |= ng >= 2;
            if (!same && (best < 0 || sc[i] > sc[best] || (sc[i] == sc[best] && WN_STYLE[i].il > WN_STYLE[best].il))) {
                best = i;
            }
        }
        if (best < 0 || (r->n > 0 && sc[best] < r->score[0] - WN_MARGIN)) {
            break;
        }
        used[best] = true;
        r->style[r->n] = (uint8_t)best;
        r->score[r->n] = (int16_t)sc[best];
        wn_reasons(r, r->n, a);
        r->n++;
    }
    r->note = (int8_t)wn_note(r, a);
}
