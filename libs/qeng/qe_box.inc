// qeng, the quest engine of the 2D quests (one copy of the code that they share): the rounded boxes and their edges
// (screen), now or in the display list.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static void r_rbox(rc_t *RC, int x, int y, int w, int h, int r, kc_t col, int a)
{
    set_pm(a >= 255 ? PM_SOLID : PM_ALPHA, col, a);
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        if (sy < s_cy0 || sy >= s_cy1) {
            continue;
        }
        float in = 0;
        if (j < r) {
            float dy = r - j - 0.5f;
            in = r - sqrtf(fmaxf(0, (float)(r * r) - dy * dy));
        } else if (j >= h - r) {
            float dy = j - (h - r) + 0.5f;
            in = r - sqrtf(fmaxf(0, (float)(r * r) - dy * dy));
        }
        int xa = x + (int)(in + 0.5f), xb = x + w - (int)(in + 0.5f);
        if (xa < s_cx0) {
            xa = s_cx0;
        }
        if (xb > s_cx1) {
            xb = s_cx1;
        }
        if (xb > xa) {
            span(RC, sy, xa, xb);
        }
    }
}
static void r_rbox_edge(rc_t *RC, int x, int y, int w, int h, int r, kc_t col, int a)
{
    for (int j = 0; j < h; j++) {
        float in = 0;
        if (j < r) {
            float dy = r - j - 0.5f;
            in = r - sqrtf(fmaxf(0, (float)(r * r) - dy * dy));
        } else if (j >= h - r) {
            float dy = j - (h - r) + 0.5f;
            in = r - sqrtf(fmaxf(0, (float)(r * r) - dy * dy));
        }
        int ii = (int)(in + 0.5f);
        if (j == 0 || j == h - 1) {
            for (int i = x + ii; i < x + w - ii; i++) {
                r_plot(RC, i, y + j, col, a);
            }
        } else {
            r_plot(RC, x + ii, y + j, col, a);
            r_plot(RC, x + w - ii - 1, y + j, col, a);
        }
    }
}

static void box_rec(int k, int x, int y, int w, int h, int r, kc_t col, int a)
{
    int pm = s_pm, pa = s_pa;
    kc_t pc = s_pc;
    set_pm(PM_SOLID, col, a);
    dl_t *d = dl_new(k, 1, (float)y, (float)(y + h));
    s_pm = pm;
    s_pa = pa;
    s_pc = pc;
    if (!d) {
        return;
    }
    d->i[0] = x;
    d->i[1] = y;
    d->i[2] = w;
    d->i[3] = h;
    s_dlf[d->off] = (float)r;
}
static void rbox(int x, int y, int w, int h, int r, kc_t col, int a)
{
    if (s_rec) {
        box_rec(DL_RBOX, x, y, w, h, r, col, a);
    } else {
        r_rbox(RC, x, y, w, h, r, col, a);
    }
}
static void rbox_edge(int x, int y, int w, int h, int r, kc_t col, int a)
{
    if (s_rec) {
        box_rec(DL_REDGE, x, y, w, h, r, col, a);
    } else {
        r_rbox_edge(RC, x, y, w, h, r, col, a);
    }
}
