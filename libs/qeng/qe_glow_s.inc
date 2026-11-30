// qeng, the quest engine of the 2D quests (one copy of the code that they share): the soft disc now, or its record in
// the display list.
// Memory: no data.
// The users: STAND-IN, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The names
// that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its own copy
// with its own values.
static void glow_s(float cx, float cy, float r, kc_t col, int a)
{
    if (lay_flat()) {
        return;
    }
    if (!s_rec) {
        r_glow_s(RC, cx, cy, r, col, a);
        return;
    }
    if (r < 1 || a <= 0 || cx + r < s_cx0 || cx - r > s_cx1) {
        return;
    }
    int pm = s_pm, pa = s_pa;
    kc_t pc = s_pc;
    set_pm(PM_ADD, col, a);
    dl_t *d = dl_new(DL_GLOW, 3, cy - r, cy + r);
    s_pm = pm;
    s_pa = pa;
    s_pc = pc;
    if (!d) {
        return;
    }
    float *f = s_dlf + d->off;
    f[0] = cx;
    f[1] = cy;
    f[2] = r;
}
