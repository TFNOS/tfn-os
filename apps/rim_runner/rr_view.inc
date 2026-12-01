// RIM RUNNER: the camera, the dirty tiles of the frame and the drawing primitives.
//
// THE DIRTY TILES: the screen is black, and each frame draws only the things of the play. Each primitive marks the
// tiles (32 x 16 px) that it touches. The two frame buffers take turns, so at the start of a frame the app clears to
// black only the tiles that it drew into THIS buffer two frames before. The round panel of the 1.75C (466 x 466) thus
// clears about a third of the frame, not all of it. A system layer (the panel, a notice) draws over the frame: then
// the app clears the whole frame for the next frames (view_full()).
//
// THE CAMERA: a point of the world (design px; the rim has the radius 200) goes to the screen with a turn (the view
// turns so that the hero stays at the bottom), a zoom, a shake and a squash (the 3.49: the wheel is a long ellipse, as
// a wheel seen from a low angle). A thing on a surface is drawn at its base point, and its height goes along the up
// direction of that point at the size of the things (V.os): the hop looks the same on each board.

#define TW    16
#define TH    8
#define MAXTX 40
#define MAXTY 60
typedef struct {
    float cx, cy;  // the screen point of the focus
    float ang;     // the turn of the view
    float ca, sa;  // (cos and sin of the turn)
    float s;       // screen px for one design px (with the zoom)
    float s0;      // (with no zoom)
    float kx, ky;  // the squash of the view
    float fx, fy;  // the focus in the world
    float os;      // screen px for one design px of a thing (the hero, a gem)
    float os0;
    float zoom;
    float shx, shy;  // the shake
    bool ellipse;    // the 3.49: the wheel is an ellipse
    int hud;         // the HUD place: 0 = the middle of the wheel, 1 = the sides (the 320 x 240 frame), 2 = the ends
} cam_t;
static cam_t V;

static uint8_t s_tmask[2][MAXTY][MAXTX];  // the tiles of the moving layer in each buffer
static uint8_t s_smask[2][MAXTY][MAXTX];  // the tiles of the still layer (the ring pictures) in each buffer
static uint8_t s_tcur[MAXTY][MAXTX];      // the tiles of the moving layer in this frame
static uint8_t s_scur[MAXTY][MAXTX];      // the tiles of the still layer in this frame
static uint8_t (*s_mk)[MAXTX] = s_tcur;   // the primitives mark this one
static uint8_t s_redo[MAXTY][MAXTX];      // the tiles where the still layer is drawn again (s_redo_all: all)
static bool s_redo_all = true;
static uint8_t s_redo_row[MAXTY];  // (a row of tiles has a tile to draw again)
static uint32_t s_key[2];          // the state of the still layer of each buffer
static uint16_t *s_fbp[2];
static int s_fbi;     // the buffer of this frame
static int s_full_n;  // the frames that clear the whole screen
static int s_ntx, s_nty;

static void view_full(void)
{
    s_full_n = 3;
}
static void view_init(void)
{
    memset(&V, 0, sizeof V);
    V.zoom = 1;
    V.kx = V.ky = 1;
    float rpx;
    if (gfx_w > gfx_h * 2) {  // the 3.49 (640 x 172): a long ellipse
        V.ellipse = true;
        rpx = gfx_w * 0.5f - 66;  // (the ends of the bar keep the HUD)
        V.ky = (gfx_h * 0.5f - 12) / rpx;
        V.os0 = 0.86f;
        V.hud = 2;
    } else if (gfx_round()) {
        rpx = gfx_w * 0.5f - 24;
        V.os0 = rpx / RIM;
        V.hud = 0;
    } else {  // the 320 x 240 frame, the Tab5
        rpx = gfx_h * 0.5f - 14;
        V.os0 = rpx / RIM;
        V.hud = gfx_w - gfx_h >= 70 ? 1 : 0;
    }
    V.s0 = rpx / RIM;
    V.s = V.s0;
    V.os = V.os0;
    V.cx = gfx_w * 0.5f;
    V.cy = gfx_h * 0.5f;
    V.ca = 1;
    s_ntx = (gfx_w + TW - 1) / TW;
    s_nty = (gfx_h + TH - 1) / TH;
    if (s_ntx > MAXTX) {
        s_ntx = MAXTX;
    }
    if (s_nty > MAXTY) {
        s_nty = MAXTY;
    }
    s_fbp[0] = s_fbp[1] = NULL;
    memset(s_tmask, 0, sizeof s_tmask);
    memset(s_smask, 0, sizeof s_smask);
    view_full();
}
static void view_free(void)
{
}

// ---------------------------------------------------------------- the tiles
static inline void mark_box(int x0, int y0, int x1, int y1)  // x1, y1 included
{
    if (x1 < 0 || y1 < 0 || x0 >= gfx_w || y0 >= gfx_h) {
        return;
    }
    x0 = x0 < 0 ? 0 : x0 / TW;
    y0 = y0 < 0 ? 0 : y0 / TH;
    x1 = (x1 >= gfx_w ? gfx_w - 1 : x1) / TW;
    y1 = (y1 >= gfx_h ? gfx_h - 1 : y1) / TH;
    if (x1 >= s_ntx) {
        x1 = s_ntx - 1;
    }
    if (y1 >= s_nty) {
        y1 = s_nty - 1;
    }
    for (int y = y0; y <= y1; y++) {
        memset(&s_mk[y][x0], 1, (size_t)(x1 - x0 + 1));
    }
}
static inline void mark_fbox(float x0, float y0, float x1, float y1)
{
    mark_box((int)x0 - 2, (int)y0 - 2, (int)x1 + 2, (int)y1 + 2);
}
static void view_buffer(void)
{
    if (g_fb == s_fbp[0]) {
        s_fbi = 0;
    } else if (g_fb == s_fbp[1]) {
        s_fbi = 1;
    } else if (!s_fbp[0] || !s_fbp[1]) {
        s_fbi = s_fbp[0] ? 1 : 0;
        s_fbp[s_fbi] = g_fb;
        s_full_n = s_full_n < 1 ? 1 : s_full_n;
    } else {  // (another buffer: start again)
        s_fbp[0] = g_fb;
        s_fbp[1] = NULL;
        s_fbi = 0;
        view_full();
    }
}
static void clear_tiles(const uint8_t (*m)[MAXTX], const uint8_t (*m2)[MAXTX])
{
    for (int ty = 0; ty < s_nty; ty++) {
        int y0 = ty * TH, y1 = y0 + TH > gfx_h ? gfx_h : y0 + TH;
        for (int tx = 0; tx < s_ntx; tx++) {
            if (!m[ty][tx] && !(m2 && m2[ty][tx])) {
                continue;
            }
            int x0 = tx * TW, n = tx;  // (the tiles of one run in a row: one clear)
            while (n + 1 < s_ntx && (m[ty][n + 1] || (m2 && m2[ty][n + 1]))) {
                n++;
            }
            int x1 = (n + 1) * TW > gfx_w ? gfx_w : (n + 1) * TW;
            for (int y = y0; y < y1; y++) {
                memset(g_fb + y * gfx_w + x0, 0, (size_t)(x1 - x0) * 2);
            }
            tx = n;
        }
    }
}
// the start of a frame (key: the state of the still layer: the places and the pictures of the rings)
static void view_begin(uint32_t key)
{
    tfd_screen();
    tfd_noclip();
    view_buffer();
    int i = s_fbi;
    if (sysui_panel_on() || sysui_active()) {
        view_full();
    }
#if !defined(ESP_PLATFORM) && !defined(RR_HOST_TILES)
    s_full_n = 1;  // (the host tests fill the frame before a render: each frame is whole there)
#endif
    s_redo_all = true;
    if (s_full_n > 0) {
        s_full_n--;
        gfx_fill(0);
    } else if (key != s_key[i]) {  // (the still layer moved: all its tiles again)
        clear_tiles(s_tmask[i], s_smask[i]);
    } else {  // (only the tiles of the moving layer; the still layer comes again only in them)
        clear_tiles(s_tmask[i], NULL);
        memcpy(s_redo, s_tmask[i], sizeof s_redo);
        for (int ty = 0; ty < s_nty; ty++) {
            s_redo_row[ty] = memchr(s_redo[ty], 1, (size_t)s_ntx) != NULL;
        }
        s_redo_all = false;
    }
    s_key[i] = key;
    memset(s_tcur, 0, sizeof s_tcur);
    memset(s_scur, 0, sizeof s_scur);
    s_mk = s_tcur;
}
static void view_end(void)
{
    memcpy(s_tmask[s_fbi], s_tcur, sizeof s_tcur);
    memcpy(s_smask[s_fbi], s_scur, sizeof s_scur);
}

// ---------------------------------------------------------------- the camera
static inline void cam_set(float ang, float zoom, float fx, float fy)
{
    V.ang = ang;
    V.ca = fcos(ang);
    V.sa = fsin(ang);
    V.zoom = zoom;  // (the zoom makes the things bigger; the wheel keeps its size: its pictures stay)
    V.s = V.s0;
    V.os = V.os0 * zoom;
    V.fx = fx;
    V.fy = fy;
}
static inline void to_scr(float x, float y, float *sx, float *sy)
{
    float dx = x - V.fx, dy = y - V.fy;
    float rx = dx * V.ca - dy * V.sa, ry = dy * V.ca + dx * V.sa;
    *sx = V.cx + V.shx + rx * V.s * V.kx;
    *sy = V.cy + V.shy + ry * V.s * V.ky;
}
// a direction of the world as a unit direction on the screen
static inline void dir_scr(float dx, float dy, float *ux, float *uy)
{
    float rx = (dx * V.ca - dy * V.sa) * V.kx, ry = (dy * V.ca + dx * V.sa) * V.ky;
    float l = sqrtf(rx * rx + ry * ry);
    if (l < 1e-6f) {
        *ux = 0;
        *uy = -1;
        return;
    }
    *ux = rx / l;
    *uy = ry / l;
}
// the radius of a surface (design px) in a wheel now
static inline float surf_r(int surf)
{
    return (surf == S_HUB ? s_hub_r * 0.01f * RIM : RIM) * W.sc;
}
// a point of a wheel at the polar place (r, a) in the world
static inline void wpos(int w, float r, float a, float *x, float *y)
{
    *x = s_wcx[w] + r * fsin(a);
    *y = s_wcy[w] + r * fcos(a);
}
// a thing on a surface at the height h: its screen point and its up direction on the screen
static void surf_scr(int w, int surf, float a, float h, float *sx, float *sy, float *ux, float *uy)
{
    float r = surf_r(surf), x, y;
    wpos(w, r, a, &x, &y);
    to_scr(x, y, sx, sy);
    float dx = -fsin(a), dy = -fcos(a);  // (the rim: up is to the middle)
    if (surf == S_HUB) {
        dx = -dx;
        dy = -dy;
    }
    dir_scr(dx, dy, ux, uy);
    *sx += *ux * h * V.os;
    *sy += *uy * h * V.os;
}

// ---------------------------------------------------------------- the primitives (each one marks its tiles)
static void d_disc(float x, float y, float r, uint16_t c, int a)
{
    if (r < 0.3f) {
        return;
    }
    tfd_disc(x, y, r, c, a);
    mark_fbox(x - r, y - r, x + r, y + r);
}
// a small dot of light (r up to 2.5 px): a square of light that adds, with a soft edge (no root, no global)
static void d_dot(float x, float y, float r, uint16_t c, int a)
{
    const int W_ = gfx_w, H_ = gfx_h;
    if (r > 2.5f) {
        d_disc(x, y, r, c, a);
        return;
    }
    int x0 = tfd_fl(x - r), y0 = tfd_fl(y - r), x1 = tfd_ce(x + r), y1 = tfd_ce(y + r);
    if (x1 <= 0 || y1 <= 0 || x0 >= W_ || y0 >= H_) {
        return;
    }
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 > W_ ? W_ : x1;
    y1 = y1 > H_ ? H_ : y1;
    uint16_t *fb = g_fb;
    float ir = 1.0f / (r + 0.5f);
    for (int yy = y0; yy < y1; yy++) {
        float dy = absf(yy + 0.5f - y) * ir;
        uint16_t *row = fb + yy * W_;
        for (int xx = x0; xx < x1; xx++) {
            float dx = absf(xx + 0.5f - x) * ir, k = 1 - (dx > dy ? dx : dy);
            if (k > 0) {
                row[xx] = tfd_add(row[xx], c, (int)(a * (k > 0.5f ? 1.0f : k * 2)));
            }
        }
    }
    mark_box(x0, y0, x1, y1);
}
// a soft glow (light that adds): the strength falls as (1 - d^2 / r^2)^2; no division and no global in the loop
static void d_glow(float x, float y, float r, uint16_t c, int a)
{
    const int W_ = gfx_w, H_ = gfx_h;
    if (r < 1 || x + r < 0 || y + r < 0 || x - r > W_ || y - r > H_) {
        return;
    }
    uint16_t *fb = g_fb;
    float ir2 = 1.0f / (r * r);
    int y0 = tfd_fl(y - r), y1 = tfd_ce(y + r);
    y0 = y0 < 0 ? 0 : y0;
    y1 = y1 > H_ - 1 ? H_ - 1 : y1;
    for (int yy = y0; yy <= y1; yy++) {
        float dy = yy + 0.5f - y, q0 = 1 - dy * dy * ir2;
        if (q0 <= 0) {
            continue;
        }
        float hw = r * sqrtf(q0);
        int x0 = tfd_fl(x - hw), x1 = tfd_ce(x + hw);
        x0 = x0 < 0 ? 0 : x0;
        x1 = x1 > W_ - 1 ? W_ - 1 : x1;
        uint16_t *row = fb + yy * W_;
        float dx = x0 + 0.5f - x;
        for (int xx = x0; xx <= x1; xx++, dx += 1) {
            float q = q0 - dx * dx * ir2;
            if (q > 0) {
                int k = (int)(a * q * q);
                if (k > 0) {
                    row[xx] = tfd_add(row[xx], c, k);
                }
            }
        }
    }
    mark_fbox(x - r, y - r, x + r, y + r);
}
// a line with round ends (w = its width), as tfd_line, with no division and no global in the loops
static void d_line(float x0, float y0, float x1, float y1, float w, uint16_t c, int a)
{
    const int W_ = gfx_w, H_ = gfx_h;
    float r = w * 0.5f;
    int bx0 = tfd_fl(fmn(x0, x1) - r - 1), bx1 = tfd_ce(fmx(x0, x1) + r + 1);
    int by0 = tfd_fl(fmn(y0, y1) - r - 1), by1 = tfd_ce(fmx(y0, y1) + r + 1);
    if (bx1 < 0 || by1 < 0 || bx0 >= W_ || by0 >= H_) {
        return;
    }
    uint16_t *fb = g_fb;
    by0 = by0 < 0 ? 0 : by0;
    by1 = by1 > H_ - 1 ? H_ - 1 : by1;
    float vx = x1 - x0, vy = y1 - y0, L2 = vx * vx + vy * vy, iL2 = L2 > 1e-6f ? 1.0f / L2 : 0;
    float avy = vy < 0 ? -vy : vy, L = sqrtf(L2), ivy = avy > 1e-6f ? 1.0f / vy : 0;
    float hwk = avy > 1e-6f ? (r + 1.5f) * L / avy + 1 : 0;
    float ro2 = (r + 0.5f) * (r + 0.5f), ri2 = r > 0.5f ? (r - 0.5f) * (r - 0.5f) : 0;
    for (int y = by0; y <= by1; y++) {
        int xa = bx0, xb = bx1;
        if (avy > 0.5f * L && L > 0) {  // (a steep line: only the part of the row near the line)
            float t = (y + 0.5f - y0) * ivy;
            float xc = x0 + vx * (t < 0 ? 0 : t > 1 ? 1 : t);
            int a2 = tfd_fl(xc - hwk), b2 = tfd_ce(xc + hwk);
            xa = a2 > xa ? a2 : xa;
            xb = b2 < xb ? b2 : xb;
        }
        xa = xa < 0 ? 0 : xa;
        xb = xb > W_ - 1 ? W_ - 1 : xb;
        uint16_t *row = fb + y * W_;
        float py = y + 0.5f - y0;
        for (int x = xa; x <= xb; x++) {
            float px = x + 0.5f - x0, t = (px * vx + py * vy) * iL2;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            float dx = px - t * vx, dy = py - t * vy, d2 = dx * dx + dy * dy;
            if (d2 >= ro2) {
                continue;
            }
            int k = d2 <= ri2 ? a : (int)(a * (r + 0.5f - sqrtf(d2)));
            row[x] = k >= 256 ? c : tfd_mix(row[x], c, k);
        }
    }
    mark_fbox(bx0, by0, bx1, by1);
}
static void d_poly(const float *p, int n, uint16_t c, int a)
{
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < n; i++) {
        x0 = fmn(x0, p[2 * i]);
        x1 = fmx(x1, p[2 * i]);
        y0 = fmn(y0, p[2 * i + 1]);
        y1 = fmx(y1, p[2 * i + 1]);
    }
    if (x1 < -4 || y1 < -4 || x0 > gfx_w + 4 || y0 > gfx_h + 4) {
        return;
    }
    tfd_poly(p, n, c, a);
    mark_fbox(x0, y0, x1, y1);
}
// a convex polygon (n <= 8 points) with a smooth edge: the cover of a pixel comes from its distance to the nearest
// edge. Each row has a span of the pixels that are fully in (a fast fill) and a span of the pixels that it touches;
// only the pixels between them get the distance work.
static void d_convex(const float *p, int n, uint16_t c, int a)
{
    const int W_ = gfx_w, H_ = gfx_h;
    float nx[8], ny[8], nc[8], inx[8], area = 0;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    if (n < 3 || n > 8) {
        return;
    }
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1];
        x0 = fmn(x0, p[2 * i]);
        x1 = fmx(x1, p[2 * i]);
        y0 = fmn(y0, p[2 * i + 1]);
        y1 = fmx(y1, p[2 * i + 1]);
    }
    float sg = area >= 0 ? 1.0f : -1.0f;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        float ex = p[2 * j] - p[2 * i], ey = p[2 * j + 1] - p[2 * i + 1], l = sqrtf(ex * ex + ey * ey);
        float il = l > 1e-6f ? sg / l : 0;
        nx[i] = -ey * il;
        ny[i] = ex * il;
        nc[i] = -(nx[i] * p[2 * i] + ny[i] * p[2 * i + 1]);
        inx[i] = absf(nx[i]) > 1e-4f ? 1.0f / nx[i] : 0;
    }
    int ya = tfd_fl(y0) - 1, yb = tfd_ce(y1) + 1, xa0 = tfd_fl(x0) - 1, xb0 = tfd_ce(x1) + 1;
    ya = ya < 0 ? 0 : ya;
    yb = yb > H_ - 1 ? H_ - 1 : yb;
    xa0 = xa0 < 0 ? 0 : xa0;
    xb0 = xb0 > W_ - 1 ? W_ - 1 : xb0;
    if (xa0 > xb0 || ya > yb) {
        return;
    }
    uint16_t *fb = g_fb;
    for (int y = ya; y <= yb; y++) {
        float py = y + 0.5f, olo = (float)xa0, ohi = (float)xb0, ilo = (float)xa0, ihi = (float)xb0;
        bool empty = false;
        for (int i = 0; i < n && !empty; i++) {
            float v = ny[i] * py + nc[i];
            if (inx[i] == 0) {  // (an edge along the row)
                empty = v <= -0.5f;
                if (v < 0.5f) {
                    ihi = ilo - 1;
                }
            } else if (nx[i] > 0) {
                olo = fmx(olo, (-0.5f - v) * inx[i] - 0.5f);
                ilo = fmx(ilo, (0.5f - v) * inx[i] - 0.5f);
            } else {
                ohi = fmn(ohi, (-0.5f - v) * inx[i] - 0.5f);
                ihi = fmn(ihi, (0.5f - v) * inx[i] - 0.5f);
            }
        }
        int xa = tfd_ce(olo), xb = tfd_fl(ohi), ia = tfd_ce(ilo), ib = tfd_fl(ihi);
        xa = xa < xa0 ? xa0 : xa;
        xb = xb > xb0 ? xb0 : xb;
        if (empty || xa > xb) {
            continue;
        }
        if (ia < xa) {
            ia = xa;
        }
        if (ib > xb) {
            ib = xb;
        }
        uint16_t *row = fb + y * W_;
        for (int x = xa; x <= xb; x++) {
            if (x >= ia && x <= ib) {  // (fully in: one span)
                if (a >= 256) {
                    for (; x <= ib; x++) {
                        row[x] = c;
                    }
                } else {
                    for (; x <= ib; x++) {
                        row[x] = tfd_mix(row[x], c, a);
                    }
                }
                x--;
                continue;
            }
            float d = 1e9f, px = x + 0.5f;
            for (int i = 0; i < n; i++) {
                float e = nx[i] * px + ny[i] * py + nc[i];
                d = e < d ? e : d;
            }
            if (d > -0.5f) {
                int k = d >= 0.5f ? a : (int)(a * (d + 0.5f));
                row[x] = k >= 256 ? c : tfd_mix(row[x], c, k);
            }
        }
    }
    mark_box(xa0, ya, xb0, yb);
}
static void d_rect(int x, int y, int w, int h, uint16_t c, int a)
{
    tfd_rect(x, y, w, h, c, a);
    mark_box(x, y, x + w, y + h);
}
static void d_rrect(int x, int y, int w, int h, int r, uint16_t c, int a)
{
    tfd_rrect(x, y, w, h, r, c, a);
    mark_box(x, y, x + w, y + h);
}
// a text of the kfont faces (English and Hebrew), the middle at cx, the base line at base
static void d_text(const kfont_t *f, int cx, int base, const char *s, uint16_t c)
{
    int w = ui_text_w(f, s);
    ui_text_c(f, cx, base, s, c);
    mark_box(cx - w / 2 - 2, base - f->asc - 2, cx + w / 2 + 2, base + f->line - f->asc + 2);
}
// a number in a face of mfont (no Hebrew)
static void d_num(const mfont_t *f, int cx, int base, const char *s, uint16_t c, int a)
{
    mf_text_c(f, cx, base, s, c, a, 1);
    int w = (int)strlen(s) * f->line;
    mark_box(cx - w / 2 - 2, base - f->asc - 2, cx + w / 2 + 2, base + 6);
}

// THE BAND: an ellipse ring (radii rx, ry from the middle ex, ey; the band from r0 to r1 px out of it: negative is
// in), with a smooth edge from 4 rows of samples in each pixel row. a = 256: no blend inside (the space under the
// ring is black). The rows mark their own tiles: a big ring does not mark its inside.
static inline float ell_hw(float r_x, float iry2, float dy)  // (iry2 = 1 / r_y^2; 0 = no ellipse)
{
    if (r_x <= 0 || iry2 <= 0) {
        return -1;
    }
    float q = 1 - dy * dy * iry2;
    return q > 0 ? r_x * sqrtf(q) : -1;
}
static inline void band_px(int x, int y, uint16_t c, int a)
{
    if ((unsigned)x < (unsigned)gfx_w) {
        tfd_px(x, y, c, a);
    }
}
static void band_span(int x0, int x1, int y, uint16_t c, int a)  // x1 not drawn
{
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 > gfx_w) {
        x1 = gfx_w;
    }
    if (x0 >= x1) {
        return;
    }
    if (a >= 256) {
        uint16_t *p = g_fb + y * gfx_w + x0;
        for (int x = x0; x < x1; x++) {
            *p++ = c;
        }
    } else {
        tfd_hspan(x0, x1, y, c, a);
    }
}
// the cover of the pixel x by the spans [L, R] of 4 sample rows
static inline int band_cov(int x, const float *L, const float *R)
{
    float s = 0;
    for (int k = 0; k < 4; k++) {
        float lo = L[k] > x ? L[k] : x, hi = R[k] < x + 1 ? R[k] : x + 1;
        if (hi > lo) {
            s += hi - lo;
        }
    }
    return (int)(s * 64);
}
static void band_row(float ex, int y, const float *xo, const float *xi, uint16_t c, int a)
{
    // each sample row: the left part [ex - xo, ex - xi] and the right part [ex + xi, ex + xo] (one part if xi < 0)
    float L1[4], R1[4], L2[4], R2[4];
    float lmin = 1e9f, lmax = -1e9f, rmin = 1e9f, rmax = -1e9f;
    for (int k = 0; k < 4; k++) {
        if (xo[k] < 0) {
            L1[k] = R1[k] = L2[k] = R2[k] = 0;
            continue;
        }
        if (xi[k] < 0) {  // (one span)
            L1[k] = ex - xo[k];
            R1[k] = ex;
            L2[k] = ex;
            R2[k] = ex + xo[k];
        } else {
            L1[k] = ex - xo[k];
            R1[k] = ex - xi[k];
            L2[k] = ex + xi[k];
            R2[k] = ex + xo[k];
        }
        lmin = fmn(lmin, L1[k]);
        lmax = fmx(lmax, L1[k]);
        rmin = fmn(rmin, R2[k]);
        rmax = fmx(rmax, R2[k]);
    }
    if (lmin > 1e8f) {
        return;
    }
    // the inner edges (the left part ends, the right part starts)
    float imin = 1e9f, imax = -1e9f, jmin = 1e9f, jmax = -1e9f;
    for (int k = 0; k < 4; k++) {
        if (xo[k] < 0) {
            imin = fmn(imin, ex);
            imax = fmx(imax, ex);
            jmin = fmn(jmin, ex);
            jmax = fmx(jmax, ex);
            continue;
        }
        imin = fmn(imin, R1[k]);
        imax = fmx(imax, R1[k]);
        jmin = fmn(jmin, L2[k]);
        jmax = fmx(jmax, L2[k]);
    }
    int xa = tfd_fl(lmin), xb = tfd_ce(lmax);  // the outer left edge
    int xc = tfd_fl(imin), xd = tfd_ce(imax);  // the inner left edge
    int xe = tfd_fl(jmin), xf = tfd_ce(jmax);  // the inner right edge
    int xg = tfd_fl(rmin), xh = tfd_ce(rmax);  // the outer right edge
    if (xb > xc) {                             // (the edges touch: all pixels with a cover)
        xb = xc = (xb + xc) / 2;
    }
    if (xf > xg) {
        xf = xg = (xf + xg) / 2;
    }
    for (int x = xa; x < xb; x++) {
        int cv = band_cov(x, L1, R1) + band_cov(x, L2, R2);
        band_px(x, y, c, cv >= 256 ? a : a * cv >> 8);
    }
    band_span(xb, xc, y, c, a);
    bool one = xd >= xe;  // (the parts join in the middle)
    for (int x = xc; x < (one ? xf : xd); x++) {
        int cv = band_cov(x, L1, R1) + band_cov(x, L2, R2);
        band_px(x, y, c, cv >= 256 ? a : a * cv >> 8);
    }
    if (!one) {
        for (int x = xe; x < xf; x++) {
            int cv = band_cov(x, L1, R1) + band_cov(x, L2, R2);
            band_px(x, y, c, cv >= 256 ? a : a * cv >> 8);
        }
    }
    band_span(xf, xg, y, c, a);
    for (int x = xg; x < xh; x++) {
        int cv = band_cov(x, L1, R1) + band_cov(x, L2, R2);
        band_px(x, y, c, cv >= 256 ? a : a * cv >> 8);
    }
    if (one) {
        mark_box(xa, y, xh, y);
    } else {
        mark_box(xa, y, xd, y);
        mark_box(xe, y, xh, y);
    }
}
static void d_band(float ex, float ey, float rx, float ry, float r0, float r1, uint16_t c, int a)
{
    float rxo = rx + r1, ryo = ry + r1, rxi = rx + r0, ryi = ry + r0;
    if (rxo <= 0 || ryo <= 0) {
        return;
    }
    int y0 = tfd_fl(ey - ryo), y1 = tfd_ce(ey + ryo);
    if (y0 < 0) {
        y0 = 0;
    }
    if (y1 > gfx_h - 1) {
        y1 = gfx_h - 1;
    }
    if (ex + rxo < 0 || ex - rxo > gfx_w) {
        return;
    }
    float io = 1.0f / (ryo * ryo), ii = ryi > 0 ? 1.0f / (ryi * ryi) : 0;
    for (int y = y0; y <= y1; y++) {
        float xo[4], xi[4];
        for (int k = 0; k < 4; k++) {
            float dy = y + 0.125f + 0.25f * k - ey;
            xo[k] = ell_hw(rxo, io, dy);
            xi[k] = ell_hw(rxi, ii, dy);
        }
        band_row(ex, y, xo, xi, c, a);
    }
}
// a filled ellipse (a disc for rx = ry)
static void d_ell(float ex, float ey, float rx, float ry, uint16_t c, int a)
{
    d_band(ex, ey, rx, ry, -(rx > ry ? rx : ry) - 2, 0, c, a);
}

// THE PROFILE RING: one pass over the rows of a ring (a circle or an ellipse); each pixel takes its colour from a
// table by its distance to the line of the ring (0.25 px steps). The table has the soft glow, the bright core and the
// smooth edges in it, and it is drawn over black: the pixels are written, not mixed. A colour of 0 in the table writes
// nothing. fill: the colour inside the ring (0 = none), one fast span in each row.
#define PROF_N    200
#define PROF_STEP 4.0f  // (table entries for one px)
typedef struct {
    float d0;  // the distance of the first entry (px; negative = in)
    int n;
    uint16_t col[PROF_N];
} prof_t;
// a part of a profile: from d0 to d1 (px) the colour c with the strength from k0 to k1 (0..256); the strength adds
static void prof_add(prof_t *P, float d0, float d1, const uint8_t *c, float k0, float k1, uint8_t *r, uint8_t *g,
                     uint8_t *b)
{
    for (int i = 0; i < P->n; i++) {
        float d = P->d0 + (i + 0.5f) / PROF_STEP;
        float e = clampf(fmn(d - d0, d1 - d) + 0.5f, 0, 1);  // (a soft edge of 0.5 px at each end)
        if (e <= 0) {
            continue;
        }
        float t = d1 > d0 ? clampf((d - d0) / (d1 - d0), 0, 1) : 0;
        float k = (k0 + (k1 - k0) * t) * e / 256.0f;
        int rr = r[i] + (int)(c[0] * k), gg = g[i] + (int)(c[1] * k), bb = b[i] + (int)(c[2] * k);
        r[i] = (uint8_t)(rr > 255 ? 255 : rr);
        g[i] = (uint8_t)(gg > 255 ? 255 : gg);
        b[i] = (uint8_t)(bb > 255 ? 255 : bb);
    }
}
static void prof_begin(prof_t *P, float d0, float d1, uint8_t *r, uint8_t *g, uint8_t *b)
{
    P->d0 = d0;
    P->n = (int)((d1 - d0) * PROF_STEP) + 1;
    if (P->n > PROF_N) {
        P->n = PROF_N;
    }
    memset(r, 0, PROF_N);
    memset(g, 0, PROF_N);
    memset(b, 0, PROF_N);
}
static void prof_end(prof_t *P, const uint8_t *r, const uint8_t *g, const uint8_t *b)
{
    for (int i = 0; i < P->n; i++) {
        P->col[i] = (r[i] | g[i] | b[i]) ? rgb(r[i], g[i], b[i]) : 0;
    }
}
// the pixels [xa, xb) of a row of a profile ring
static void prof_span(int xa, int xb, int y, float ex, float dy2, float ex2, float ey2k, float rx, const prof_t *P,
                      bool circ)
{
    xa = xa < 0 ? 0 : xa;
    xb = xb > gfx_w ? gfx_w : xb;
    uint16_t *row = g_fb + y * gfx_w;
    for (int x = xa; x < xb; x++) {
        float dx = x + 0.5f - ex, d;
        if (circ) {
            d = sqrtf(dx * dx + dy2) - rx;
        } else {  // (an ellipse: the value of the ellipse over its gradient)
            float q = sqrtf(dx * dx * ex2 + ey2k);
            float gl = sqrtf(dx * dx * ex2 * ex2 + dy2);
            d = gl > 1e-9f ? (q - 1) * q / gl : 0;
        }
        int i = (int)((d - P->d0) * PROF_STEP);
        if ((unsigned)i < (unsigned)P->n && P->col[i]) {
            row[x] = P->col[i];
        }
    }
}
static void d_prof(float ex, float ey, float rx, float ry, const prof_t *P, uint16_t fill)
{
    float dmin = P->d0, dmax = P->d0 + P->n / PROF_STEP;
    float rxo = rx + dmax, ryo = ry + dmax, rxi = rx + dmin, ryi = ry + dmin;
    if (rxo <= 0 || ryo <= 0 || ex + rxo < 0 || ex - rxo > gfx_w || ey + ryo < 0 || ey - ryo > gfx_h) {
        return;
    }
    bool circ = absf(rx - ry) < 0.01f;
    float io = 1.0f / (ryo * ryo), ii = ryi > 1 ? 1.0f / (ryi * ryi) : 0;
    float ex2 = 1.0f / (rx * rx), ey2 = 1.0f / (ry * ry);
    int y0 = tfd_fl(ey - ryo), y1 = tfd_ce(ey + ryo);
    y0 = y0 < 0 ? 0 : y0;
    y1 = y1 > gfx_h - 1 ? gfx_h - 1 : y1;
    for (int y = y0; y <= y1; y++) {
        float dy = y + 0.5f - ey;
        float ho = ell_hw(rxo, io, dy), hi = rxi > 1 ? ell_hw(rxi, ii, dy) - 1 : -1;
        if (ho <= 0) {
            continue;
        }
        ho += 1;
        // (a circle: dy2 = dy^2; an ellipse: dy2 = dy^2 / ry^4 and ey2k = dy^2 / ry^2)
        float dy2 = circ ? dy * dy : dy * dy * ey2 * ey2, ey2k = dy * dy * ey2;
        int xo0 = tfd_fl(ex - ho), xo1 = tfd_ce(ex + ho);
        if (hi <= 0) {
            prof_span(xo0, xo1, y, ex, dy2, ex2, ey2k, rx, P, circ);
            mark_box(xo0, y, xo1, y);
            continue;
        }
        int xi0 = tfd_ce(ex - hi), xi1 = tfd_fl(ex + hi);
        prof_span(xo0, xi0, y, ex, dy2, ex2, ey2k, rx, P, circ);
        prof_span(xi1, xo1, y, ex, dy2, ex2, ey2k, rx, P, circ);
        mark_box(xo0, y, xi0, y);
        mark_box(xi1, y, xo1, y);
        if (fill && xi1 > xi0) {
            int a = xi0 < 0 ? 0 : xi0, b = xi1 > gfx_w ? gfx_w : xi1;
            uint16_t *p = g_fb + y * gfx_w;
            for (int x = a; x < b; x++) {
                p[x] = fill;
            }
            mark_box(a, y, b, y);
        }
    }
}

// THE RING PICTURES: a profile ring costs about 0.5 us a pixel on the 1.75C (the PSRAM), a copy about 0.07 us. So each
// ring of a wheel is made once into a picture of row spans (from the middle of the ring), and each frame copies it.
// The view turns round the middle of the wheel and the rings are round: a turn does not change them; a pan or a
// shake only moves them. A new size (a wheel that shrinks) is made in parts over some frames, while the old picture
// shows.
#define RC_ROWS 90  // (the rows of a new picture that one frame makes)
typedef struct {
    float rx, ry;
    const prof_t *P;
    int ver;
    uint16_t fill;
    int top, h;     // the rows: from top (to the middle of the ring) for h rows
    int16_t *xs;    // for each row: the outer left, the inner left, the inner right, the outer right (from the middle)
    uint32_t *off;  // for each row: the first pixel
    uint16_t *px;
    int done;  // the rows that are made
    bool ok;   // all rows are made
} rcache_t;
typedef struct {
    rcache_t c[2];
    int cur;
} rslot_t;
static int s_prof_ver;
static bool s_rc_hold;  // (the PC test of the tiles: draw a frame again with no change of the pictures)
static void rc_free(rcache_t *c)
{
    free(c->xs);
    free(c->off);
    free(c->px);
    memset(c, 0, sizeof *c);
}
static bool rc_start(rcache_t *c, float rx, float ry, const prof_t *P, uint16_t fill)
{
    rc_free(c);
    float dmin = P->d0, dmax = P->d0 + P->n / PROF_STEP;
    float rxo = rx + dmax, ryo = ry + dmax, rxi = rx + dmin, ryi = ry + dmin;
    float io = 1.0f / (ryo * ryo), ii = ryi > 1 ? 1.0f / (ryi * ryi) : 0;
    c->top = -(int)ryo - 2;
    c->h = 2 * ((int)ryo + 2);
    c->xs = malloc(sizeof(int16_t) * 4 * c->h);
    c->off = malloc(sizeof(uint32_t) * (c->h + 1));
    if (!c->xs || !c->off) {
        rc_free(c);
        return false;
    }
    uint32_t n = 0;
    for (int k = 0; k < c->h; k++) {
        float dy = c->top + k + 0.5f;
        float ho = ell_hw(rxo, io, dy), hi = rxi > 1 ? ell_hw(rxi, ii, dy) - 1 : -1;
        int16_t *x = &c->xs[4 * k];
        c->off[k] = n;
        if (ho <= 0) {
            x[0] = x[1] = x[2] = x[3] = 0;
            continue;
        }
        ho += 1;
        x[0] = (int16_t)tfd_fl(-ho);
        x[3] = (int16_t)tfd_ce(ho);
        if (hi <= 0) {
            x[1] = x[3];
            x[2] = x[3];
        } else {
            x[1] = (int16_t)tfd_ce(-hi);
            x[2] = (int16_t)tfd_fl(hi);
        }
        n += (uint32_t)(x[1] - x[0]) + (uint32_t)(x[3] - x[2]);
    }
    c->off[c->h] = n;
    c->px = malloc(sizeof(uint16_t) * (n ? n : 1));
    if (!c->px) {
        rc_free(c);
        return false;
    }
    c->rx = rx;
    c->ry = ry;
    c->P = P;
    c->ver = s_prof_ver;
    c->fill = fill;
    return true;
}
static void rc_make_px(uint16_t *o, int xa, int xb, float dy, const rcache_t *c)
{
    const prof_t *P = c->P;
    bool circ = absf(c->rx - c->ry) < 0.01f;
    float ex2 = 1.0f / (c->rx * c->rx), ey2 = 1.0f / (c->ry * c->ry);
    float dy2 = circ ? dy * dy : dy * dy * ey2 * ey2, ey2k = dy * dy * ey2;
    for (int x = xa; x < xb; x++) {
        float dx = x + 0.5f, d;
        if (circ) {
            d = sqrtf(dx * dx + dy2) - c->rx;
        } else {  // (an ellipse: the value of the ellipse over its gradient)
            float q = sqrtf(dx * dx * ex2 + ey2k);
            float gl = sqrtf(dx * dx * ex2 * ex2 + dy2);
            d = gl > 1e-9f ? (q - 1) * q / gl : 0;
        }
        int i = (int)((d - P->d0) * PROF_STEP);
        *o++ = (unsigned)i < (unsigned)P->n ? P->col[i] : 0;
    }
}
static void rc_make(rcache_t *c, int rows)
{
    for (; rows > 0 && c->done < c->h; rows--, c->done++) {
        int k = c->done;
        const int16_t *x = &c->xs[4 * k];
        uint16_t *o = c->px + c->off[k];
        float dy = c->top + k + 0.5f;
        rc_make_px(o, x[0], x[1], dy, c);
        rc_make_px(o + (x[1] - x[0]), x[2], x[3], dy, c);
    }
    c->ok = c->done >= c->h;
}
static void rc_copy1(const uint16_t *s, int x0, int xa, int xb, uint16_t *row)
{
    for (int x = xa; x < xb; x++) {
        uint16_t v = s[x - x0];
        if (v) {
            row[x] = v;
        }
    }
}
// the pixels x0 .. x1 of the screen row y (only in the tiles to draw again, when the still layer stayed)
static void rc_copy(const uint16_t *s, int x0, int x1, uint16_t *row, int y)
{
    int xa = x0 < 0 ? 0 : x0, xb = x1 > gfx_w ? gfx_w : x1;
    if (xa >= xb) {
        return;
    }
    if (s_redo_all) {
        rc_copy1(s, x0, xa, xb, row);
        return;
    }
    const uint8_t *m = s_redo[y / TH];
    for (int tx = xa / TW; tx <= (xb - 1) / TW; tx++) {
        if (m[tx]) {
            int a = tx * TW > xa ? tx * TW : xa, b = (tx + 1) * TW < xb ? (tx + 1) * TW : xb;
            rc_copy1(s, x0, a, b, row);
        }
    }
}
static void rc_blit(const rcache_t *c, int cx, int cy)
{
    for (int k = 0; k < c->h; k++) {
        int y = cy + c->top + k;
        if (y < 0 || y >= gfx_h || (!s_redo_all && !s_redo_row[y / TH])) {
            continue;
        }
        const int16_t *x = &c->xs[4 * k];
        if (x[3] == x[0]) {
            continue;
        }
        uint16_t *row = g_fb + y * gfx_w;
        const uint16_t *s = c->px + c->off[k];
        rc_copy(s, cx + x[0], cx + x[1], row, y);
        rc_copy(s + (x[1] - x[0]), cx + x[2], cx + x[3], row, y);
        if (x[1] < x[2]) {
            mark_box(cx + x[0], y, cx + x[1], y);
            mark_box(cx + x[2], y, cx + x[3], y);
            if (c->fill) {
                int a = cx + x[1] < 0 ? 0 : cx + x[1], b = cx + x[2] > gfx_w ? gfx_w : cx + x[2];
                for (int xx = a; xx < b; xx++) {
                    if (s_redo_all || s_redo[y / TH][xx / TW]) {
                        row[xx] = c->fill;
                    }
                }
                mark_box(a, y, b, y);
            }
        } else {
            mark_box(cx + x[0], y, cx + x[3], y);
        }
    }
}
static bool rc_same(const rcache_t *c, float rx, float ry, const prof_t *P, uint16_t fill)
{
    return c->P == P && c->ver == s_prof_ver && c->fill == fill && absf(c->rx - rx) < 0.01f && absf(c->ry - ry) < 0.01f;
}
// the picture of a ring of this size (made now, or in parts while the old one shows); NULL: no picture (no memory)
static rcache_t *ring_prepare(rslot_t *S, float rx, float ry, const prof_t *P, uint16_t fill)
{
    rx = (int)(rx * 2 + 0.5f) * 0.5f;  // (steps of half a px)
    ry = (int)(ry * 2 + 0.5f) * 0.5f;
    rcache_t *c = &S->c[S->cur], *n = &S->c[S->cur ^ 1];
    if (!(c->ok && rc_same(c, rx, ry, P, fill)) && !(s_rc_hold && c->ok)) {
        if (!rc_same(n, rx, ry, P, fill) && !rc_start(n, rx, ry, P, fill)) {
            return c->ok ? c : NULL;
        }
        rc_make(n, c->ok ? RC_ROWS : n->h);
        if (n->ok) {
            rc_free(c);
            S->cur ^= 1;
            c = n;
        }
    }
    return c->ok ? c : NULL;
}
static void rings_free(rslot_t *S, int n)
{
    for (int i = 0; i < n; i++) {
        rc_free(&S[i].c[0]);
        rc_free(&S[i].c[1]);
    }
}
