// qeng, the quest engine of the 2D quests (one copy of the code that they share): fill_s: the fill now, or its record
// in the display list (also PM_GRAD).
// Memory: no data.
// The users: STAND-IN, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The names that
// the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its own copy with
// its own values.
static void fill_s(const float *p, int n)
{
    if (n < 3) {
        return;
    }
    {
        // all off the clip rectangle: nothing to draw (the places are wider than the screen)
        float x0 = p[0], x1 = p[0], y0 = p[1], y1 = p[1];
        for (int i = 1; i < n; i++) {
            float x = p[i * 2], y = p[i * 2 + 1];
            if (x < x0) {
                x0 = x;
            }
            if (x > x1) {
                x1 = x;
            }
            if (y < y0) {
                y0 = y;
            }
            if (y > y1) {
                y1 = y;
            }
        }
        if (x1 < s_cx0 || x0 > s_cx1 || y1 < s_cy0 || y0 > s_cy1) {
            return;
        }
    }
    if (!s_rec) {
        r_fill_s(RC, p, n);
        return;
    }
    if (n < 3) {
        return;
    }
    float y0 = p[1], y1 = p[1];
    for (int i = 1; i < n; i++) {
        float y = p[i * 2 + 1];
        if (y < y0) {
            y0 = y;
        }
        if (y > y1) {
            y1 = y;
        }
    }
    int nf = n * 2 + (s_pm == PM_BEAM ? 5 : 0) + (s_pm == PM_GRAD ? 8 : 0);
    dl_t *d = dl_new(DL_POLY, nf, y0, y1);
    if (!d) {
        return;
    }
    float *f = s_dlf + d->off;
    memcpy(f, p, (size_t)n * 2 * sizeof(float));
    if (s_pm == PM_BEAM) {
        f[n * 2] = s_bx;
        f[n * 2 + 1] = s_by;
        f[n * 2 + 2] = s_bux;
        f[n * 2 + 3] = s_buy;
        f[n * 2 + 4] = s_bil;
    }
    if (s_pm == PM_GRAD) {
        // the gradient: its geometry and its three colors (the table is made again where it is drawn)
        f[n * 2] = (float)RC->gm;
        f[n * 2 + 1] = RC->gx;
        f[n * 2 + 2] = RC->gy;
        f[n * 2 + 3] = RC->gux;
        f[n * 2 + 4] = RC->guy;
        f[n * 2 + 5] = (float)RC->glut[0];
        f[n * 2 + 6] = (float)RC->glut[14];
        f[n * 2 + 7] = (float)RC->glut[32];
    }
    d->i[0] = n;
}
