// qeng, the quest engine of the 2D quests (one copy of the code that they share): the paint mode and the display list
// (the draws of a frame, drawn band by band).
// Memory: two pointers; the app gets the list (DL_MAX entries, DLF_MAX floats).
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
#define set_pm(mode, c, a)                                                                                             \
    do {                                                                                                               \
        s_pm = (mode);                                                                                                 \
        s_pc = (c);                                                                                                    \
        s_pa = (a);                                                                                                    \
    } while (0)  // a macro: it works on the RC in scope

// ---------------------------------------------------------------- the display list
enum {
    DL_POLY,
    DL_GLOW,
    DL_PLOT,
    DL_PLANET,
    DL_BG,
    DL_ICON,
    DL_TEXT,
    DL_RBOX,
    DL_REDGE,
    DL_SKY,
    DL_STRIP
};
typedef struct {
    uint8_t k, pm;
    int16_t pa;
    kc_t pc;
    int16_t cx0, cy0, cx1, cy1;  // the clip
    int16_t y0, y1;              // the rows that it can touch
    int32_t i[4];                // integer arguments
    uint32_t off;                // its first float in the pool
    const void *p1, *p2;         // the text: the font and the string
} dl_t;
#define DL_MAX  3000
#define DLF_MAX 40000
static dl_t *s_dl;
static float *s_dlf;
static int s_dln, s_dlfn;
static bool s_dl_full;
static dl_t *dl_new(int k, int nf, float y0, float y1)
{
    if (!s_dl || s_dln >= DL_MAX || s_dlfn + nf > DLF_MAX) {
        s_dl_full = true;
        return NULL;
    }
    int a = (int)floorf(clampf(y0, -2, SH + 2)) - 1, b = (int)ceilf(clampf(y1, -2, SH + 2)) + 1;
    if (a < s_cy0) {
        a = s_cy0;
    }
    if (b > s_cy1) {
        b = s_cy1;
    }
    if (a >= b || s_cx0 >= s_cx1) {
        return NULL;
    }
    dl_t *d = &s_dl[s_dln++];
    d->k = (uint8_t)k;
    d->pm = (uint8_t)s_pm;
    d->pa = (int16_t)s_pa;
    d->pc = s_pc;
    d->cx0 = (int16_t)s_cx0;
    d->cy0 = (int16_t)s_cy0;
    d->cx1 = (int16_t)s_cx1;
    d->cy1 = (int16_t)s_cy1;
    d->y0 = (int16_t)a;
    d->y1 = (int16_t)b;
    d->off = (uint32_t)s_dlfn;
    s_dlfn += nf;
    return d;
}
__attribute__((unused)) static void plot(int x, int y, kc_t c, int a)
{
    if (!s_rec) {
        r_plot(RC, x, y, c, a);
        return;
    }
    if (a <= 0 || x < s_cx0 || x >= s_cx1) {
        return;
    }
    dl_t *d = dl_new(DL_PLOT, 0, (float)y, (float)y + 1);
    if (d) {
        d->i[0] = x;
        d->i[1] = y;
        d->i[2] = c;
        d->i[3] = a;
    }
}
