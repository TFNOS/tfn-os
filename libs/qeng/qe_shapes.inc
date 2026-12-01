// qeng, the quest engine of the 2D quests (one copy of the code that they share): the alpha ellipse, the rectangle, the
// line part and the line of points.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static void ell_a(float cx, float cy, float rx, float ry, kc_t c, int a)
{
    poly_a(s_ep, ell_pts(cx, cy, rx, ry), c, a);
}
static void rect(float x, float y, float w, float h, kc_t c)
{
    float p[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
    poly(p, 4, c);
}
static void seg(float ax, float ay, float bx, float by, float w, kc_t c)
{
    float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-4f) {
        ell(ax, ay, w / 2, w / 2, c);
        return;
    }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float p[8] = {ax + nx, ay + ny, bx + nx, by + ny, bx - nx, by - ny, ax - nx, ay - ny};
    int sh = s_sh;
    poly(p, 4, c);
    s_sh = 0;
    if (w * unit() > 2.2f) {
        ell(ax, ay, w / 2, w / 2, c);
        ell(bx, by, w / 2, w / 2, c);
    }
    s_sh = sh;
}
static void pline(const float *p, int n, float w, kc_t c)
{
    int sh = s_sh;
    s_sh = 0;
    for (int i = 0; i + 1 < n; i++) {
        seg(p[i * 2], p[i * 2 + 1], p[i * 2 + 2], p[i * 2 + 3], w, c);
    }
    s_sh = sh;
}
