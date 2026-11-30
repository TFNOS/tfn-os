// RIM RUNNER: the rules. All of the play is in W and F (the bot copies them and plays ahead in its head). The step is
// fixed (1/120 s): the same input gives the same play on the PC, in the head of the bot and on the board.
#define STEP (1.0f / 120.0f)

// ---------------------------------------------------------------- the places
// the middle of the body of the hero in the coordinates of its wheel (not in a flight)
static void body_local(float *x, float *y)
{
    float r = W.surf == S_HUB ? surf_r(S_HUB) + W.h + BODY_C : surf_r(S_RIM) - W.h - BODY_C;
    *x = r * fsin(W.a);
    *y = r * fcos(W.a);
}
static void bez(float u, float *x, float *y)
{
    float v = 1 - u;
    *x = v * v * W.p0x + 2 * v * u * W.pcx + u * u * W.p1x;
    *y = v * v * W.p0y + 2 * v * u * W.pcy + u * u * W.p1y;
}
// the hero in the coordinates of its wheel (the middle of the body)
static void hero_local(float *x, float *y)
{
    if (W.fly) {
        bez(clampf(W.ft / W.fT, 0, 1), x, y);
    } else if (W.fall > 0) {
        float k = 1 - W.fall / FALL_T, r = surf_r(S_RIM) - BODY_C + k * k * 70;
        *x = r * fsin(W.a);
        *y = r * fcos(W.a);
    } else {
        body_local(x, y);
    }
}
// the place of a thing in the coordinates of its wheel (a gem: its middle)
static void feat_local(int i, float *x, float *y)
{
    const feat_t *f = &F[i];
    float r, a = f->a;
    if (f->surf == S_RIM) {
        r = surf_r(S_RIM) - (f->type == T_GEM ? (f->p ? GEM_HIGH : GEM_LOW) : 0);
    } else if (f->surf == S_HUB) {
        r = surf_r(S_HUB) + (f->type == T_GEM ? (f->p ? GEM_HIGH : GEM_LOW) : 0);
    } else if (f->surf == S_MID) {
        r = f->p * 0.01f * RIM * W.sc;
    } else {
        r = s_ring_r * 0.01f * RIM * W.sc;
        a += W.ring_a;
    }
    *x = r * fsin(a);
    *y = r * fcos(a);
}

// ---------------------------------------------------------------- the soft landing: a gem or the gate pulls the
// landing a little, a spike or a gap pushes it away
static float danger_half(const feat_t *f, float r)
{
    return f->p * 0.5f * D2R + (f->type == T_GAP ? 7.0f : 10.0f) / r;
}
static float land_fix(int w, int surf, float L)
{
    float r = surf_r(surf), best = L, bd = 9 * D2R;
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->wheel != w || f->surf != surf) {
            continue;
        }
        bool want = (f->type == T_GEM && !(W.taken >> i & 1)) || (f->type == T_GATE && W.open);
        float d = absf(wrapf(f->a - L));
        if (want && d < bd) {
            bd = d;
            best = f->a;
        }
    }
    for (int it = 0; it < 3; it++) {
        bool moved = false;
        for (int i = 0; i < s_nf; i++) {
            const feat_t *f = &F[i];
            if (f->wheel != w || f->surf != surf || (f->type != T_SPIKE && f->type != T_GAP)) {
                continue;
            }
            float half = danger_half(f, r), d = wrapf(best - f->a);
            if (absf(d) < half) {
                best = f->a + (d < 0 ? -half - 2 * D2R : half + 2 * D2R);
                moved = true;
            }
        }
        if (!moved) {
            break;
        }
    }
    return best;
}

// ---------------------------------------------------------------- the flight
typedef struct {
    float p0x, p0y, pcx, pcy, p1x, p1y, T, to_a, win_off;
    uint8_t to_surf, to_w;
    bool via_win;
} plan_t;
static void plan_curve(plan_t *P, float x0, float y0, float x1, float y1, float a0, float bulge)
{
    P->p0x = x0;
    P->p0y = y0;
    P->p1x = x1;
    P->p1y = y1;
    float dx = x1 - x0, dy = y1 - y0, d = sqrtf(dx * dx + dy * dy);
    P->pcx = (x0 + x1) * 0.5f + fcos(a0) * d * bulge;  // (the bulge goes forward: the run goes on in the air)
    P->pcy = (y0 + y1) * 0.5f - fsin(a0) * d * bulge;
}
// the jump from here now (the preview and the launch use the same plan)
static void plan_jump(plan_t *P)
{
    float x0, y0;
    hero_local(&x0, &y0);
    memset(P, 0, sizeof *P);
    P->to_w = W.wh;
    float L, r1;
    if (W.surf == S_HUB) {  // the hub: out to the rim
        L = land_fix(W.wh, S_RIM, W.a + 0.30f);
        P->to_surf = S_RIM;
        P->T = HUB_T;
        r1 = surf_r(S_RIM) - BODY_C;
    } else if (s_hub_r > 0) {  // the rim of a wheel with a hub: in to the hub, and the gravity turns
        L = land_fix(W.wh, S_HUB, W.a + 0.36f);
        P->to_surf = S_HUB;
        P->T = HUB_T;
        r1 = surf_r(S_HUB) + BODY_C;
    } else {  // across the wheel
        L = W.a + PI_F + CROSS_A;
        P->to_surf = S_RIM;
        P->T = CROSS_T;
        r1 = surf_r(S_RIM) - BODY_C;
        float dw = wrapf(L - s_win_a[W.wh]);
        if (s_nwheel > 1 && absf(dw) < 24 * D2R) {  // into the window: on into the other wheel
            P->via_win = true;
            P->win_off = dw * 0.5f;
            P->to_w = (uint8_t)(1 - W.wh);
            P->T = WIN_T1;
            L = s_win_a[W.wh];
            r1 = surf_r(S_RIM);
        } else {
            L = land_fix(W.wh, S_RIM, L);
        }
    }
    P->to_a = L;
    plan_curve(P, x0, y0, r1 * fsin(L), r1 * fcos(L), W.a, W.surf == S_HUB || s_hub_r > 0 ? 0.25f : 0.16f);
}
static void flight_start(const plan_t *P)
{
    W.fly = true;
    W.ft = 0;
    W.fT = P->T;
    W.p0x = P->p0x;
    W.p0y = P->p0y;
    W.pcx = P->pcx;
    W.pcy = P->pcy;
    W.p1x = P->p1x;
    W.p1y = P->p1y;
    W.to_surf = P->to_surf;
    W.to_w = P->to_w;
    W.to_a = P->to_a;
    W.via_win = P->via_win;
    W.win_off = P->win_off;
    W.bar_hit = false;
    W.ground = false;
    W.face_t = 0;
}
static void launch(void)
{
    plan_t P;
    plan_jump(&P);
    flight_start(&P);
    W.ev |= EV_LAUNCH;
}
// the flight goes through the window: the second part, in the coordinates of the other wheel
static void win_pass(void)
{
    int o = 1 - W.wh;
    W.wh = (uint8_t)o;
    float r = surf_r(S_RIM), x0 = r * fsin(s_win_a[o]), y0 = r * fcos(s_win_a[o]);
    float L = land_fix(o, S_RIM, s_win_a[o] + PI_F + W.win_off), r1 = r - BODY_C;
    plan_t P;
    memset(&P, 0, sizeof P);
    P.T = WIN_T2;
    P.to_surf = S_RIM;
    P.to_w = (uint8_t)o;
    P.to_a = L;
    plan_curve(&P, x0, y0, r1 * fsin(L), r1 * fcos(L), s_win_a[o] + PI_F, 0.12f);
    flight_start(&P);
    W.face_t = 0.5f;
    W.ev |= EV_WIN;
}
static void land(void)
{
    W.fly = false;
    W.surf = W.to_surf;
    W.wh = W.to_w;
    W.a = W.to_a;
    W.h = 0;
    W.vh = 0;
    W.ground = true;
    W.ev |= EV_LAND | (W.surf == S_HUB ? EV_HUB : 0);
}

// ---------------------------------------------------------------- hits, gems, the gate
static void hurt(void)
{
    if (W.inv > 0 || W.state != PS_RUN) {
        return;
    }
    W.hearts--;
    W.hits++;
    W.inv = INV_T;
    W.stag = 0.35f;
    W.ev |= EV_HIT;
    if (W.hearts <= 0) {
        W.state = PS_FAIL;
        W.ev |= EV_FAIL;
    }
}
static void take_gems(float hx, float hy)
{
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->type != T_GEM || f->wheel != W.wh || (W.taken >> i & 1)) {
            continue;
        }
        float gx, gy;
        feat_local(i, &gx, &gy);
        if (sqrf(gx - hx) + sqrf(gy - hy) < GEM_R * GEM_R) {
            W.taken |= 1ull << i;
            W.gems++;
            W.ev |= EV_GEM;
            if (!W.open && W.gems >= s_need) {
                W.open = true;
                W.ev |= EV_OPEN;
            }
        }
    }
}
static void bars_hit(float hx, float hy)
{
    if (s_ring_r <= 0 || W.bar_hit) {
        return;
    }
    float rr = s_ring_r * 0.01f * RIM * W.sc, hr = sqrtf(hx * hx + hy * hy), ha = ang_of(hx, hy);
    if (absf(hr - rr) > 10) {
        return;
    }
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->type != T_BAR || f->wheel != W.wh) {
            continue;
        }
        if (absf(wrapf(ha - f->a - W.ring_a)) * rr < f->p * 0.5f * D2R * rr + 5) {
            W.bar_hit = true;
            hurt();
            return;
        }
    }
}
// the things on the surface under the hero: spikes, gaps, flip pads, the gate
static void surface_hits(void)
{
    float r = surf_r(W.surf);
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->wheel != W.wh || f->surf != W.surf) {
            continue;
        }
        float d = absf(wrapf(W.a - f->a)) * r;
        if (f->type == T_SPIKE && W.h < SPIKE_H - 3 && d < f->p * 0.5f * D2R * r - 3 + 6) {
            hurt();
        } else if (f->type == T_GAP && W.ground && d < f->p * 0.5f * D2R * r - 5) {
            W.fall = FALL_T;
            W.ev |= EV_FALL;
            return;
        } else if (f->type == T_FLIP && W.ground && d < 9 && s_hub_r > 0) {
            plan_t P;
            float L = land_fix(W.wh, S_HUB, W.a + 0.12f), r1 = surf_r(S_HUB) + BODY_C, x0, y0;
            body_local(&x0, &y0);
            memset(&P, 0, sizeof P);
            P.T = HUB_T;
            P.to_surf = S_HUB;
            P.to_w = W.wh;
            P.to_a = L;
            plan_curve(&P, x0, y0, r1 * fsin(L), r1 * fcos(L), W.a, 0.1f);
            flight_start(&P);
            W.ev |= EV_FLIP;
            return;
        } else if (f->type == T_GATE && W.open && d < 13 && W.h < 44) {
            W.state = PS_CLEAR;
            W.ev |= EV_CLEAR;
            return;
        }
    }
}
// a safe place to come back to after a fall: on the ground, far from each spike and gap
static void safe_note(void)
{
    if (!W.ground || W.surf != S_RIM) {
        return;
    }
    float r = surf_r(S_RIM);
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->wheel == W.wh && f->surf == S_RIM && (f->type == T_SPIKE || f->type == T_GAP) &&
            absf(wrapf(W.a - f->a)) < danger_half(f, r) + 12 * D2R) {
            return;
        }
    }
    W.safe_a = W.a;
    W.safe_surf = S_RIM;
    W.safe_w = W.wh;
}

// ---------------------------------------------------------------- the step
static void step_surface(float dt)
{
    float v = s_speed * W.speed_k * (W.charge ? HOLD_SLOW : 1.0f) * (W.stag > 0 ? 0.45f : 1.0f);
    float r = surf_r(W.surf) + (W.surf == S_HUB ? BODY_C : -BODY_C);
    W.a = wrapf(W.a + v / r * dt);
    if (!W.ground) {
        float g = GRAV * (W.charge && W.vh < 60 ? HANG_G : 1.0f);
        W.vh -= g * dt;
        W.h += W.vh * dt;
        if (W.h <= 0) {
            W.h = 0;
            W.vh = 0;
            W.ground = true;
            W.ev |= EV_LAND;
        }
    }
    float hx, hy;
    body_local(&hx, &hy);
    take_gems(hx, hy);
    surface_hits();
    safe_note();
}
static void step_flight(float dt)
{
    W.ft += dt;
    float u = clampf(W.ft / W.fT, 0, 1), hx, hy;
    W.face_t = W.via_win ? u * 0.5f : u;
    bez(u, &hx, &hy);
    take_gems(hx, hy);
    bars_hit(hx, hy);
    if (W.ft >= W.fT) {
        if (W.via_win) {
            win_pass();
        } else {
            land();
            take_gems(W.p1x, W.p1y);
            surface_hits();
        }
    }
}
static void step_fall(float dt)
{
    W.fall -= dt;
    if (W.fall > 0) {
        return;
    }
    W.fall = 0;
    W.hearts--;
    W.hits++;
    if (W.hearts <= 0) {
        W.state = PS_FAIL;
        W.ev |= EV_FAIL;
        return;
    }
    W.wh = W.safe_w;
    W.surf = W.safe_surf;
    W.a = W.safe_a;
    W.h = 0;
    W.vh = 0;
    W.ground = true;
    W.inv = 1.6f;
    W.ev |= EV_RESPAWN;
}
static void play_step(void)
{
    const float dt = STEP;
    if (W.state != PS_RUN) {
        return;
    }
    W.t += dt;
    W.ring_a = wrapf(W.ring_a + s_ring_w * dt);
    if (s_shrink > 0) {
        W.sc = 1 - (1 - s_shrink) * smooth01(W.t / s_shrink_s);
    }
    W.inv = W.inv > 0 ? W.inv - dt : 0;
    W.stag = W.stag > 0 ? W.stag - dt : 0;
    if (W.held) {
        W.hold += dt;
        if (!W.charge && W.hold >= HOLD_MIN && !W.fly && W.fall <= 0) {
            W.charge = true;
            W.ev |= EV_CHARGE;
        }
    }
    if (W.fall > 0) {
        step_fall(dt);
    } else if (W.fly) {
        step_flight(dt);
    } else {
        step_surface(dt);
    }
}
// the finger
static void play_press(void)
{
    if (W.state != PS_RUN) {
        return;
    }
    W.held = true;
    W.hold = 0;
    if (!W.fly && W.fall <= 0 && W.ground) {
        W.vh = VH0;
        W.ground = false;
        W.ev |= EV_HOP;
    }
}
static void play_release(void)
{
    bool c = W.charge;
    W.held = false;
    W.charge = false;
    if (c && W.state == PS_RUN && !W.fly && W.fall <= 0) {
        launch();
    }
}

// ---------------------------------------------------------------- a level
static void level_load(int lv)
{
    const ldef_t *L = &LEVELS[lv];
    s_lv = lv;
    s_nf = L->nf > MAXF ? MAXF : L->nf;
    s_ngems = 0;
    s_nwheel = 1;
    s_win_a[0] = s_win_a[1] = 99;
    for (int i = 0; i < s_nf; i++) {
        F[i].type = L->f[i].type;
        F[i].surf = L->f[i].surf;
        F[i].wheel = L->f[i].wheel;
        F[i].a = wrapf(L->f[i].deg * D2R);
        F[i].p = L->f[i].p;
        if (F[i].type == T_GEM) {
            s_ngems++;
        }
        if (F[i].type == T_WIN) {
            s_nwheel = 2;
            s_win_a[0] = F[i].a;
            s_win_a[1] = wrapf(F[i].a + PI_F);
        }
    }
    s_need = L->need > s_ngems ? s_ngems : L->need;
    s_ring_r = L->ring_r;
    s_ring_w = L->ring_w * D2R;
    s_hub_r = L->hub_r;
    s_speed = L->speed * 0.80f;  // (the speeds of the table are for a rim of 200 px: the same lap time)
    s_shrink = L->shrink * 0.01f;
    s_shrink_s = L->shrink_s > 0 ? L->shrink_s : 60;
    s_wcx[0] = s_wcy[0] = 0;
    s_wcx[1] = s_nwheel > 1 ? 2 * RIM * fsin(s_win_a[0]) : 0;
    s_wcy[1] = s_nwheel > 1 ? 2 * RIM * fcos(s_win_a[0]) : 0;
    memset(&W, 0, sizeof W);
    W.a = wrapf(L->start * D2R);
    W.ground = true;
    W.hearts = HEARTS;
    W.sc = 1;
    W.speed_k = 1;
    W.safe_a = W.a;
    W.open = s_need == 0;
}
static int level_stars(void)
{
    return 1 + (W.gems >= s_ngems) + (W.hits == 0);
}
