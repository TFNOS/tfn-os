// qeng, the quest engine of the 2D quests (one copy of the code that they share): the polygon fill (even-odd, an edge
// table) in the paint modes.
// Memory: no data on the board (two counters on the PC).
// The users: STAND-IN, ROOM, FRAME, SIDE B. Each app includes this file at one place of its source file. The names that
// the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its own copy with
// its own values.
#ifndef ESP_PLATFORM
static long long g_npoly, g_area;  // (the host bench: the polygons and their pixels)
#define BENCH_POLY()  g_npoly++
#define BENCH_AREA(n) g_area += (n)
#else
#define BENCH_POLY()
#define BENCH_AREA(n)
#endif
static void r_fill_s(rc_t *RC, const float *p, int n)
{
    if (n < 3) {
        return;
    }
    BENCH_POLY();
    float y0f = p[1], y1f = p[1];
    for (int i = 1; i < n; i++) {
        float y = p[i * 2 + 1];
        if (y < y0f) {
            y0f = y;
        }
        if (y > y1f) {
            y1f = y;
        }
    }
    y0f = clampf(y0f, -4, s_cy1 + 4);
    y1f = clampf(y1f, -4, s_cy1 + 4);
    int ya = (int)ceilf(y0f - 0.5f), yb = (int)ceilf(y1f - 0.5f);
    if (ya < s_cy0) {
        ya = s_cy0;
    }
    if (yb > s_cy1) {
        yb = s_cy1;
    }
    if (ya >= yb) {
        return;
    }
    for (int y = ya; y < yb; y++) {
        s_head[y] = -1;
    }
    int ne = 0;
    const float *q = p + (n - 1) * 2;
    for (int i = 0; i < n && ne < EMAX; i++) {
        const float *r = p + i * 2;
        float ax = q[0], ay = q[1], bx = r[0], by = r[1];
        q = r;
        if (ay == by) {
            continue;
        }
        if (ay > by) {
            float t = ax;
            ax = bx;
            bx = t;
            t = ay;
            ay = by;
            by = t;
        }
        int rs = (int)ceilf(clampf(ay, -8, s_cy1 + 8) - 0.5f), re = (int)ceilf(clampf(by, -8, s_cy1 + 8) - 0.5f);
        if (rs < ya) {
            rs = ya;
        }
        if (re > yb) {
            re = yb;
        }
        if (rs >= re) {
            continue;
        }
        float dx = (bx - ax) / (by - ay);
        edge_t *e = &s_ed[ne];
        e->x = ax + (rs + 0.5f - ay) * dx;
        e->dx = dx;
        e->y1 = (int16_t)re;
        e->next = s_head[rs];
        s_head[rs] = (int16_t)ne;
        ne++;
    }
    int na = 0;
    for (int y = ya; y < yb; y++) {
        for (int e = s_head[y]; e >= 0; e = s_ed[e].next) {
            s_act[na++] = (int16_t)e;
        }
        int k = 0;
        for (int i = 0; i < na && k < 128; i++) {
            s_xs[k++] = s_ed[s_act[i]].x;
        }
        for (int i = 1; i < k; i++) {
            float v = s_xs[i];
            int j = i - 1;
            while (j >= 0 && s_xs[j] > v) {
                s_xs[j + 1] = s_xs[j];
                j--;
            }
            s_xs[j + 1] = v;
        }
        for (int m = 0; m + 1 < k; m += 2) {
            s_ea = s_xs[m];
            s_eb = s_xs[m + 1];
            int xa = (int)ceilf(clampf(s_ea, -8, s_cx1 + 8) - 0.5f),
                xb = (int)ceilf(clampf(s_eb, -8, s_cx1 + 8) - 0.5f);
            if (xa < s_cx0) {
                xa = s_cx0;
            }
            if (xb > s_cx1) {
                xb = s_cx1;
            }
            if (xb > xa) {
                BENCH_AREA(xb - xa);
                span(RC, y, xa, xb);
            }
        }
        // the edges that end here go out, the others step
        int w = 0;
        for (int i = 0; i < na; i++) {
            edge_t *e = &s_ed[s_act[i]];
            if (y + 1 < e->y1) {
                e->x += e->dx;
                s_act[w++] = s_act[i];
            }
        }
        na = w;
    }
}
