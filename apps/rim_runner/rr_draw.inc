// RIM RUNNER: the drawing of the play. Deep black space, the wheel as a glowing neon band, the things with soft glows,
// the hero as a small neon runner, particles on a landing and a trail on the jump across. Each world has its colours.

typedef struct {
    uint8_t rim[3], glow[3], gem[3], acc[3];
} pal_t;
static const pal_t PAL[NWORLD] = {
        {{90, 235, 255}, {20, 90, 130}, {255, 210, 120}, {255, 150, 110}},   // DAWN: cyan, warm gems
        {{200, 130, 255}, {70, 30, 120}, {120, 255, 230}, {255, 110, 210}},  // ORBIT: violet, mint gems
        {{255, 175, 60}, {120, 60, 10}, {130, 210, 255}, {255, 230, 140}},   // FLIP: amber, blue gems
        {{120, 255, 150}, {20, 110, 60}, {255, 140, 220}, {200, 255, 120}},  // TWIN: green, pink gems
        {{255, 95, 140}, {120, 20, 60}, {255, 235, 120}, {255, 160, 90}},    // SHRINK: rose, gold gems
};
static const pal_t *P_;                             // the colours of this level
static inline uint16_t pc(const uint8_t *c, int k)  // a colour of the palette, k/256 of its light
{
    return rgb((uint8_t)(c[0] * k >> 8), (uint8_t)(c[1] * k >> 8), (uint8_t)(c[2] * k >> 8));
}
static float s_now;     // seconds since the enter (the animation)
static float s_run_ph;  // the phase of the legs

// ---------------------------------------------------------------- particles (world coordinates)
#define NPART 180
typedef struct {
    float x, y, vx, vy, life, max, sz;
    uint16_t c;
    uint8_t on;
} part_t;
static part_t K_[NPART];
static int s_kn;
static void part_add(float x, float y, float vx, float vy, float life, float sz, uint16_t c)
{
    if (s_sim) {
        return;
    }
    part_t *p = &K_[s_kn];
    s_kn = (s_kn + 1) % NPART;
    p->x = x;
    p->y = y;
    p->vx = vx;
    p->vy = vy;
    p->life = p->max = life;
    p->sz = sz;
    p->c = c;
    p->on = 1;
}
static void parts_step(float dt)
{
    for (int i = 0; i < NPART; i++) {
        part_t *p = &K_[i];
        if (!p->on) {
            continue;
        }
        p->life -= dt;
        if (p->life <= 0) {
            p->on = 0;
            continue;
        }
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vx *= 1 - 2.2f * dt;
        p->vy *= 1 - 2.2f * dt;
    }
}
static void parts_draw(void)
{
    for (int i = 0; i < NPART; i++) {
        const part_t *p = &K_[i];
        if (!p->on) {
            continue;
        }
        float sx, sy, k = p->life / p->max;
        to_scr(p->x, p->y, &sx, &sy);
        d_dot(sx, sy, p->sz * V.os * (0.4f + 0.6f * k), p->c, (int)(240 * k));
    }
}
// a burst of particles at a point of the world
static void burst(float x, float y, int n, float spd, float life, float sz, uint16_t c)
{
    for (int i = 0; i < n; i++) {
        float a = frange(0, TWO_PI), v = spd * frange(0.3f, 1);
        part_add(x, y, fsin(a) * v, fcos(a) * v, life * frange(0.6f, 1), sz, c);
    }
}
static void clear_parts(void)
{
    memset(K_, 0, sizeof K_);
}

// ---------------------------------------------------------------- the wheel
static void wheel_ell(int w, float r, float *ex, float *ey, float *rx, float *ry)
{
    to_scr(s_wcx[w], s_wcy[w], ex, ey);
    *rx = r * V.s * V.kx;
    *ry = r * V.s * V.ky;
}
static bool wheel_seen(int w)
{
    float ex, ey, rx, ry;
    wheel_ell(w, RIM * W.sc + 30, &ex, &ey, &rx, &ry);
    return ex + rx > 0 && ex - rx < gfx_w && ey + ry > 0 && ey - ry < gfx_h;
}
// a polygon of a part of the rim band (from the angle a0 to a1, from the radius r0 to r1 in design px)
static void rim_wedge(int w, float a0, float a1, float r0, float r1, uint16_t c, int al)
{
    float pts[24];
    int n = 0;
    for (int k = 0; k <= 5; k++) {
        float a = a0 + (a1 - a0) * k / 5, x, y;
        wpos(w, r1, a, &x, &y);
        to_scr(x, y, &pts[2 * n], &pts[2 * n + 1]);
        n++;
    }
    for (int k = 5; k >= 0; k--) {
        float a = a0 + (a1 - a0) * k / 5, x, y;
        wpos(w, r0, a, &x, &y);
        to_scr(x, y, &pts[2 * n], &pts[2 * n + 1]);
        n++;
    }
    d_poly(pts, n, c, al);
}
static bool in_gap(int w, float a)
{
    for (int i = 0; i < s_nf; i++) {
        if (F[i].type == T_GAP && F[i].wheel == w && F[i].surf == S_RIM &&
            absf(wrapf(a - F[i].a)) < F[i].p * 0.5f * D2R) {
            return true;
        }
    }
    return false;
}
// the profiles of the rim, the hub, the ring track and the guide (made again when the size of the things changes)
static prof_t s_pf_rim, s_pf_hub, s_pf_ring, s_pf_guide;
static float s_pf_u = -1;
static const pal_t *s_pf_pal;
static void profiles_make(float u)
{
    static uint8_t r[PROF_N], g[PROF_N], b[PROF_N];
    static const uint8_t WHITE[3] = {255, 255, 255};
    prof_begin(&s_pf_rim, -9 * u, 22 * u, r, g, b);  // the rim: an inner glow, the band, a bright core, an outer glow
    prof_add(&s_pf_rim, -9 * u, -1 * u, P_->glow, 0, 160, r, g, b);
    prof_add(&s_pf_rim, -1.5f * u, 5 * u, P_->rim, 150, 120, r, g, b);
    prof_add(&s_pf_rim, -0.5f * u, 2 * u, P_->rim, 110, 110, r, g, b);
    prof_add(&s_pf_rim, 0, 1.2f * u, WHITE, 90, 40, r, g, b);
    prof_add(&s_pf_rim, 5 * u, 22 * u, P_->glow, 240, 0, r, g, b);
    prof_end(&s_pf_rim, r, g, b);
    prof_begin(&s_pf_hub, -4 * u, 7 * u, r, g, b);  // the hub: a bright edge and a glow out of it
    prof_add(&s_pf_hub, -3 * u, 0, P_->rim, 200, 230, r, g, b);
    prof_add(&s_pf_hub, 0, 7 * u, P_->glow, 150, 0, r, g, b);
    prof_end(&s_pf_hub, r, g, b);
    prof_begin(&s_pf_ring, -5 * u, 5 * u, r, g, b);  // the track of the inner ring
    prof_add(&s_pf_ring, -5 * u, 0, P_->glow, 0, 110, r, g, b);
    prof_add(&s_pf_ring, 0, 5 * u, P_->glow, 110, 0, r, g, b);
    prof_add(&s_pf_ring, -0.8f * u, 0.8f * u, P_->acc, 150, 150, r, g, b);
    prof_end(&s_pf_ring, r, g, b);
    prof_begin(&s_pf_guide, -1, 1, r, g, b);  // a faint guide circle
    prof_add(&s_pf_guide, -0.5f, 0.5f, P_->glow, 130, 130, r, g, b);
    prof_end(&s_pf_guide, r, g, b);
}
static rslot_t s_rs[4];  // the pictures of the rim, the hub, the ring track, the guide
static void profiles_check(void)
{
    float u = V.os0;
    if (u != s_pf_u || P_ != s_pf_pal) {
        s_pf_u = u;
        s_pf_pal = P_;
        profiles_make(u);
        s_prof_ver++;
    }
}
static void dbg_mark(int k, int64_t *t);
static void draw_rim(int w)
{
    float R = RIM * W.sc, u = V.os0;
    int64_t t = esp_timer_get_time();
    // the gaps: black in the band, bright lips at the ends
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->type != T_GAP || f->wheel != w) {
            continue;
        }
        float h = f->p * 0.5f * D2R;
        rim_wedge(w, f->a - h, f->a + h, R - 8 / V.s, R + 22 * u / V.s, 0, 256);
        for (int e = -1; e <= 1; e += 2) {
            float x0, y0, x1, y1, sx0, sy0, sx1, sy1;
            wpos(w, R - 1, f->a + e * h, &x0, &y0);
            wpos(w, R + 9 * u / V.s, f->a + e * h, &x1, &y1);
            to_scr(x0, y0, &sx0, &sy0);
            to_scr(x1, y1, &sx1, &sy1);
            d_line(sx0, sy0, sx1, sy1, 2.5f * u, pc(P_->acc, 256), 256);
        }
    }
    // the marks that turn with the wheel
    for (int k = 0; k < 24; k++) {
        float a = k * (TWO_PI / 24);
        if (in_gap(w, a)) {
            continue;
        }
        float x0, y0, x1, y1, sx0, sy0, sx1, sy1;
        wpos(w, R + 1.5f * u / V.s, a, &x0, &y0);
        wpos(w, R + 6 * u / V.s, a, &x1, &y1);
        to_scr(x0, y0, &sx0, &sy0);
        to_scr(x1, y1, &sx1, &sy1);
        if (sx0 < -10 || sy0 < -10 || sx0 > gfx_w + 10 || sy0 > gfx_h + 10) {
            continue;
        }
        d_line(sx0, sy0, sx1, sy1, 1.6f * u, rgb(255, 255, 255), 150);
    }
    if (s_dbg) {
        dbg_mark(7, &t);
    }
}
// ---------------------------------------------------------------- the still layer: the rings of each wheel
static struct {
    bool seen;
    float ex, ey, rx, ry;  // the middle and the rim on the screen
} SW[2];
static rcache_t *s_rc_now[4];
static uint32_t statics_prepare(void)
{
    profiles_check();
    uint32_t h = 2166136261u;
#define HASH(v) h = (h ^ (uint32_t)(v)) * 16777619u
    for (int w = 0; w < s_nwheel; w++) {
        SW[w].seen = wheel_seen(w);
        wheel_ell(w, RIM * W.sc, &SW[w].ex, &SW[w].ey, &SW[w].rx, &SW[w].ry);
        HASH(SW[w].seen);
        HASH(tfd_fl(SW[w].ex + 0.5f));
        HASH(tfd_fl(SW[w].ey + 0.5f));
    }
    float k = SW[0].ry / SW[0].rx;
    s_rc_now[0] = ring_prepare(&s_rs[0], SW[0].rx, SW[0].ry, &s_pf_rim, 0);
    s_rc_now[3] = ring_prepare(&s_rs[3], SW[0].rx * 0.72f, SW[0].rx * 0.72f * k, &s_pf_guide, 0);
    s_rc_now[2] = s_ring_r > 0 ? ring_prepare(&s_rs[2], SW[0].rx * s_ring_r * 0.01f, SW[0].rx * s_ring_r * 0.01f * k,
                                              &s_pf_ring, 0)
                               : NULL;
    s_rc_now[1] = s_hub_r > 0 ? ring_prepare(&s_rs[1], SW[0].rx * s_hub_r * 0.01f, SW[0].rx * s_hub_r * 0.01f * k,
                                             &s_pf_hub, pc(P_->glow, 70))
                              : NULL;
    for (int i = 0; i < 4; i++) {
        HASH((uintptr_t)(s_rc_now[i] ? s_rc_now[i]->px : NULL));
    }
    HASH(s_nwheel);
    HASH(s_ring_r);
    HASH(s_hub_r);
#undef HASH
    return h;
}
static void statics_ring(int i, int w, float f, const prof_t *P, uint16_t fill)
{
    float k = SW[w].ry / SW[w].rx;
    if (s_rc_now[i]) {
        rc_blit(s_rc_now[i], tfd_fl(SW[w].ex + 0.5f), tfd_fl(SW[w].ey + 0.5f));
    } else {
        d_prof(SW[w].ex, SW[w].ey, SW[w].rx * f, SW[w].rx * f * k, P, fill);  // (no memory: in place)
    }
}
static void statics_draw(void)
{
    s_mk = s_scur;
    for (int w = 0; w < s_nwheel; w++) {
        if (!SW[w].seen) {
            continue;
        }
        statics_ring(3, w, 0.72f, &s_pf_guide, 0);
        if (s_ring_r > 0) {
            statics_ring(2, w, s_ring_r * 0.01f, &s_pf_ring, 0);
        }
        if (s_hub_r > 0) {
            statics_ring(1, w, s_hub_r * 0.01f, &s_pf_hub, pc(P_->glow, 70));
        }
        statics_ring(0, w, 1, &s_pf_rim, 0);
    }
    s_mk = s_tcur;
}

// ---------------------------------------------------------------- the things
static void gem_draw(float x, float y, float ux, float uy, float sz, uint16_t c, int seed)
{
    float w = sz * (0.55f + 0.25f * fsin(s_now * 3 + seed)), h = sz;
    float rx = -uy, ry = ux;
    d_glow(x, y, sz * 1.2f, c, 120);
    float p[8] = {x + ux * h, y + uy * h, x + rx * w, y + ry * w, x - ux * h, y - uy * h, x - rx * w, y - ry * w};
    d_convex(p, 4, c, 256);
    float q[6] = {x + ux * h * 0.8f, y + uy * h * 0.8f, x + rx * w * 0.6f, y + ry * w * 0.6f, x, y};
    d_convex(q, 3, rgb(255, 255, 255), 200);
}
static void spike_draw(int w, int surf, float a, float wdeg)
{
    int n = (int)(wdeg / 5 + 0.5f);
    n = n < 1 ? 1 : n;
    float r = surf_r(surf), half = wdeg * 0.5f * D2R, tw = 2 * half / n;
    float cx, cy, ux, uy;
    surf_scr(w, surf, a, SPIKE_H * 0.4f, &cx, &cy, &ux, &uy);
    if (cx < -60 || cy < -60 || cx > gfx_w + 60 || cy > gfx_h + 60) {
        return;
    }
    (void)r;
    for (int k = 0; k < n; k++) {
        float a0 = a - half + k * tw, a1 = a0 + tw, am = (a0 + a1) * 0.5f;
        float p[6], t1, t2;
        surf_scr(w, surf, a0, 0, &p[0], &p[1], &t1, &t2);
        surf_scr(w, surf, am, SPIKE_H, &p[2], &p[3], &t1, &t2);
        surf_scr(w, surf, a1, 0, &p[4], &p[5], &t1, &t2);
        d_convex(p, 3, rgb(255, 70, 90), 256);
        float q[6] = {p[2], p[3], (p[0] + p[2] + p[4]) / 3, (p[1] + p[3] + p[5]) / 3, p[4], p[5]};
        d_convex(q, 3, rgb(255, 200, 200), 120);  // (the light side of the tooth)
    }
    if (n <= 2) {
        d_glow(cx, cy, 8 * V.os, rgb(255, 40, 60), 70);
    }
}
static void gate_draw(int w, int surf, float a)
{
    float hw = 12 / surf_r(surf), H = 44;
    float bx0, by0, tx0, ty0, bx1, by1, tx1, ty1, ux, uy, mx, my;
    surf_scr(w, surf, a - hw, 0, &bx0, &by0, &ux, &uy);
    surf_scr(w, surf, a - hw, H * 0.8f, &tx0, &ty0, &ux, &uy);
    surf_scr(w, surf, a + hw, 0, &bx1, &by1, &ux, &uy);
    surf_scr(w, surf, a + hw, H * 0.8f, &tx1, &ty1, &ux, &uy);
    surf_scr(w, surf, a, H, &mx, &my, &ux, &uy);
    if (mx < -60 || my < -60 || mx > gfx_w + 60 || my > gfx_h + 60) {
        return;
    }
    bool op = W.open;
    float pulse = 0.5f + 0.5f * fsin(s_now * 5);
    uint16_t c = op ? rgb(255, 235, 150) : rgb(90, 100, 130);
    float lw = (op ? 3.2f : 2.4f) * V.os;
    if (op) {
        float gx, gy;
        surf_scr(w, surf, a, H * 0.45f, &gx, &gy, &ux, &uy);
        d_glow(gx, gy, (30 + 6 * pulse) * V.os, rgb(255, 200, 90), 140);
        float fill[8] = {bx0, by0, tx0, ty0, tx1, ty1, bx1, by1};
        d_convex(fill, 4, rgb(255, 220, 120), 60 + (int)(40 * pulse));
    }
    d_line(bx0, by0, tx0, ty0, lw, c, 256);
    d_line(bx1, by1, tx1, ty1, lw, c, 256);
    d_line(tx0, ty0, mx, my, lw, c, 256);
    d_line(mx, my, tx1, ty1, lw, c, 256);
    if (!op) {  // the lock: a small dot for each gem that is still necessary (at most 8)
        int left = s_need - W.gems;
        left = left > 8 ? 8 : left;
        for (int k = 0; k < left; k++) {
            float lx, ly;
            surf_scr(w, surf, a + (k - (left - 1) * 0.5f) * 5 / surf_r(surf), H * 0.45f, &lx, &ly, &ux, &uy);
            d_disc(lx, ly, 1.8f * V.os, pc(P_->gem, 220), 256);
        }
    }
}
static void flip_draw(int w, float a)
{
    float x0, y0, x1, y1, ux, uy, pl = 0.5f + 0.5f * fsin(s_now * 6);
    for (int k = 0; k < 2; k++) {
        float h = 6 + k * 9 + pl * 4;
        surf_scr(w, S_RIM, a, h, &x0, &y0, &ux, &uy);
        float rx = -uy, ry = ux, s = 7 * V.os;
        x1 = x0 + ux * s * 0.8f;
        y1 = y0 + uy * s * 0.8f;
        d_line(x0 - rx * s, y0 - ry * s, x1, y1, 2.4f * V.os, pc(P_->acc, 256), 200 - k * 60);
        d_line(x0 + rx * s, y0 + ry * s, x1, y1, 2.4f * V.os, pc(P_->acc, 256), 200 - k * 60);
    }
    float px0, py0, px1, py1;
    surf_scr(w, S_RIM, a - 12 / RIM, 1, &px0, &py0, &ux, &uy);
    surf_scr(w, S_RIM, a + 12 / RIM, 1, &px1, &py1, &ux, &uy);
    d_line(px0, py0, px1, py1, 3 * V.os, pc(P_->acc, 256), 256);
}
static void win_draw(int w)
{
    float x, y, ux, uy, R = RIM * W.sc;
    float h = 22 * D2R;
    rim_wedge(w, s_win_a[w] - h, s_win_a[w] + h, R - 2 / V.s, R + 20 * V.os / V.s, 0, 256);
    for (int k = 0; k < 5; k++) {
        float a = s_win_a[w] - h + (2 * h) * (k + 0.5f + 0.4f * fsin(s_now * 2 + k)) / 5;
        surf_scr(w, S_RIM, a, -2, &x, &y, &ux, &uy);
        d_glow(x, y, 14 * V.os, pc(P_->acc, 256), 110);
    }
    surf_scr(w, S_RIM, s_win_a[w], -2, &x, &y, &ux, &uy);
    d_glow(x, y, 28 * V.os, pc(P_->rim, 256), 90);
}
static int64_t s_dx[5];  // (the cost of the gems, the spikes, the gate, the rest, the aim and the particles)
static void things_draw(int w)
{
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->wheel != w) {
            continue;
        }
        int64_t t0 = s_dbg ? esp_timer_get_time() : 0;
        int slot = f->type == T_GEM ? 0 : f->type == T_SPIKE ? 1 : 2;
        if (f->type == T_GEM) {
            if (W.taken >> i & 1) {
                continue;
            }
            float x, y, ux, uy, lx, ly;
            if (f->surf == S_RIM || f->surf == S_HUB) {
                float gh = (f->p ? GEM_HIGH : GEM_LOW) + 2.5f * fsin(s_now * 2.6f + i);
                surf_scr(w, f->surf, f->a, gh, &x, &y, &ux, &uy);
            } else {
                feat_local(i, &lx, &ly);
                to_scr(s_wcx[w] + lx, s_wcy[w] + ly + 2.5f * fsin(s_now * 2.6f + i), &x, &y);
                ux = 0;
                uy = -1;
            }
            if (x > -30 && y > -30 && x < gfx_w + 30 && y < gfx_h + 30) {
                gem_draw(x, y, ux, uy, 8.5f * V.os, pc(P_->gem, 256), i);
            }
        } else if (f->type == T_SPIKE) {
            spike_draw(w, f->surf, f->a, f->p);
        } else if (f->type == T_GATE) {
            gate_draw(w, f->surf, f->a);
        } else if (f->type == T_FLIP) {
            flip_draw(w, f->a);
        } else if (f->type == T_BAR) {
            float rr = s_ring_r * 0.01f * RIM * W.sc, a = f->a + W.ring_a, h = f->p * 0.5f * D2R;
            for (int k = 0; k < 3; k++) {
                float x0, y0, x1, y1, s0, t0, s1, t1;
                wpos(w, rr, a - h + 2 * h * k / 3, &x0, &y0);
                wpos(w, rr, a - h + 2 * h * (k + 1) / 3, &x1, &y1);
                to_scr(x0, y0, &s0, &t0);
                to_scr(x1, y1, &s1, &t1);
                d_line(s0, t0, s1, t1, 8 * V.os, rgb(255, 80, 60), 256);
                d_line(s0, t0, s1, t1, 3 * V.os, rgb(255, 210, 160), 256);
            }
        }
        if (s_dbg) {
            s_dx[slot] += esp_timer_get_time() - t0;
        }
    }
}

// ---------------------------------------------------------------- the hero
typedef struct {
    float fx, fy;  // the feet on the screen
    float ux, uy;  // up
    float face;    // +1: the front is to the right of up
    float crouch;  // 0..1
    float tuck;    // 0..1: the legs in (a flight)
    int alpha;
} pose_t;
static void hero_pose(pose_t *P)
{
    float cx, cy, ux, uy;
    memset(P, 0, sizeof *P);
    P->alpha = 256;
    P->face = 1;
    if (W.fly) {
        float hx, hy, u = clampf(W.ft / W.fT, 0, 1);
        bez(u, &hx, &hy);
        to_scr(s_wcx[W.wh] + hx, s_wcy[W.wh] + hy, &cx, &cy);
        // up turns from the up of the launch to the up of the landing
        float a0 = ang_of(W.p0x, W.p0y), a1 = W.to_a;
        float u0 = (W.surf == S_HUB ? a0 : a0 + PI_F), u1 = (W.to_surf == S_HUB ? a1 : a1 + PI_F);
        float ua = u0 + wrapf(u1 - u0) * smooth01(u);
        dir_scr(fsin(ua), fcos(ua), &ux, &uy);
        P->tuck = fsin(u * PI_F);
    } else if (W.fall > 0) {
        float hx, hy;
        hero_local(&hx, &hy);
        to_scr(s_wcx[W.wh] + hx, s_wcy[W.wh] + hy, &cx, &cy);
        dir_scr(-fsin(W.a), -fcos(W.a), &ux, &uy);
        P->alpha = (int)(256 * W.fall / FALL_T);
        P->tuck = 1;
    } else {
        surf_scr(W.wh, W.surf, W.a, W.h + BODY_C, &cx, &cy, &ux, &uy);
        P->crouch = W.charge ? 1 : 0;
        if (!W.ground) {
            P->tuck = 0.4f;
        }
    }
    P->ux = ux;
    P->uy = uy;
    P->fx = cx - ux * BODY_C * V.os;
    P->fy = cy - uy * BODY_C * V.os;
    // the front: the way of the run on the screen
    float r = surf_r(W.surf), ax, ay, bx, by, tx, ty;
    wpos(W.wh, r, W.a, &ax, &ay);
    wpos(W.wh, r, W.a + 0.05f, &bx, &by);
    dir_scr(bx - ax, by - ay, &tx, &ty);
    P->face = (tx * -uy + ty * ux) >= 0 ? 1 : -1;
}
static void hero_draw(void)
{
    if (W.inv > 0 && W.fall <= 0 && ((int)(W.inv * 12) & 1)) {
        return;  // (the blink after a hit)
    }
    pose_t P;
    hero_pose(&P);
    float u = V.os, ux = P.ux, uy = P.uy, rx = -uy * P.face, ry = ux * P.face;
    float cr = P.crouch * 4, ph = s_run_ph;
    float hip = 9 - cr - P.tuck * 2, neck = 18 - cr * 1.2f, head = 22.5f - cr * 1.3f;
    int a = P.alpha;
    uint16_t body = rgb(240, 250, 255), lim = pc(P_->rim, 256);
#define HX(fw, fu) (P.fx + (rx * (fw) + ux * (fu)) * u)
#define HY(fw, fu) (P.fy + (ry * (fw) + uy * (fu)) * u)
    d_glow(HX(0, 12), HY(0, 12), (W.charge ? 18 : 14) * u, pc(P_->rim, 256), W.charge ? 150 : 80);
    // the scarf: a soft band back from the neck
    float wv = fsin(s_now * 14) * 2.0f;
    d_line(HX(-1, neck), HY(-1, neck), HX(-9, neck + 1 + wv), HY(-9, neck + 1 + wv), 3 * u, pc(P_->acc, 256), a);
    d_line(HX(-9, neck + 1 + wv), HY(-9, neck + 1 + wv), HX(-15, neck - 1 - wv), HY(-15, neck - 1 - wv), 2.2f * u,
           pc(P_->acc, 220), a * 3 / 4);
    // the legs
    float sw = P.tuck > 0.5f ? 0 : fsin(ph) * 5.5f * (1 - P.tuck);
    float lift1 = P.tuck * 5 + (sw > 0 ? sw * 0.25f : 0), lift2 = P.tuck * 5 + (sw < 0 ? -sw * 0.25f : 0);
    d_line(HX(0, hip), HY(0, hip), HX(sw + P.tuck * 3, lift1), HY(sw + P.tuck * 3, lift1), 3.2f * u, lim, a);
    d_line(HX(0, hip), HY(0, hip), HX(-sw + P.tuck * 3, lift2), HY(-sw + P.tuck * 3, lift2), 3.2f * u, lim, a);
    // the body and the arms
    d_line(HX(0, hip), HY(0, hip), HX(0.8f, neck), HY(0.8f, neck), 6.5f * u, body, a);
    float as = P.tuck > 0.5f ? 3 : -sw * 0.8f;
    d_line(HX(0.6f, neck - 2), HY(0.6f, neck - 2), HX(as + 2, neck - 7 + P.tuck * 6), HY(as + 2, neck - 7 + P.tuck * 6),
           2.6f * u, lim, a);
    // the head with a visor to the front
    d_disc(HX(1, head), HY(1, head), 5.2f * u, body, a);
    d_disc(HX(3.2f, head + 0.5f), HY(3.2f, head + 0.5f), 2.2f * u, pc(P_->rim, 200), a);
#undef HX
#undef HY
}

// ---------------------------------------------------------------- the aim (the hold)
static void aim_draw(void)
{
    if (!W.charge || W.fly || W.fall > 0) {
        return;
    }
    plan_t P;
    plan_jump(&P);
    play_t keep = W;
    W.p0x = P.p0x;
    W.p0y = P.p0y;
    W.pcx = P.pcx;
    W.pcy = P.pcy;
    W.p1x = P.p1x;
    W.p1y = P.p1y;
    float k = clampf((W.hold - HOLD_MIN) * 5, 0, 1);
    int n = 16;
    for (int i = 1; i <= n; i++) {
        float u = (float)i / n, x, y, sx, sy;
        float ph = s_now * 0.6f;
        u = u + (ph - (int)ph) / n;
        if (u > 1) {
            continue;
        }
        bez(u, &x, &y);
        to_scr(s_wcx[W.wh] + x, s_wcy[W.wh] + y, &sx, &sy);
        d_dot(sx, sy, (1.2f + 1.0f * fsin(u * PI_F)) * V.os, rgb(255, 255, 255), (int)(k * (90 + 120 * u)));
    }
    float lx, ly, ux, uy;
    W = keep;
    if (P.via_win) {
        surf_scr(W.wh, S_RIM, P.to_a, 0, &lx, &ly, &ux, &uy);
        d_glow(lx, ly, 34 * V.os, pc(P_->acc, 256), (int)(160 * k));
    } else {
        surf_scr(W.wh, P.to_surf, P.to_a, 1, &lx, &ly, &ux, &uy);
        float pl = 0.5f + 0.5f * fsin(s_now * 8);
        d_glow(lx, ly, (16 + 5 * pl) * V.os, rgb(255, 255, 255), (int)(170 * k));
        d_disc(lx, ly, 3 * V.os, rgb(255, 255, 255), (int)(256 * k));
        float rx = -uy;
        float ry = ux;
        d_line(lx - rx * 10 * V.os, ly - ry * 10 * V.os, lx + rx * 10 * V.os, ly + ry * 10 * V.os, 2 * V.os,
               rgb(255, 255, 255), (int)(220 * k));
    }
}

// ---------------------------------------------------------------- the whole play picture
static void dbg_mark(int k, int64_t *t);
static void play_draw(void)
{
    int64_t t = esp_timer_get_time();
    statics_draw();
    if (s_dbg) {
        dbg_mark(6, &t);
    }
    for (int w = 0; w < s_nwheel; w++) {
        if (!SW[w].seen) {
            continue;
        }
        draw_rim(w);
        if (s_nwheel > 1) {
            win_draw(w);
        }
    }
    t = esp_timer_get_time();
    if (s_dbg == 2) {
        return;
    }
    for (int w = 0; w < s_nwheel; w++) {
        if (wheel_seen(w)) {
            things_draw(w);
        }
    }
    int64_t t1 = esp_timer_get_time();
    aim_draw();
    int64_t t2 = esp_timer_get_time();
    parts_draw();
    if (s_dbg) {
        s_dx[3] += t2 - t1;
        s_dx[4] += esp_timer_get_time() - t2;
        dbg_mark(2, &t);
    }
    if (W.state != PS_FAIL || W.fall > 0) {
        hero_draw();
    }
    if (s_dbg) {
        dbg_mark(3, &t);
    }
}
