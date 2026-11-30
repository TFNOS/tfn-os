// KEEPER: the places and the people of night 3, THE LAST LIGHT (included in keeper_world.inc).
// The ALBATROSS (outside and inside), MIRA, the last company ship, the flight of PIP in the ring, the
// guide of the ship from the lighthouse, and the dawn at the dock.

// the state of the special scenes (keeper_modes.inc moves them)
static float s_fly_pos, s_fly_y, s_fly_tgt, s_fly_hit, s_fly_end = -1, s_fly_spd;  // the flight (screen units)
static bool s_fly;
static float s_g_ang = -1.0f, s_g_tgt = -1.0f, s_g_p, s_g_on, s_g_t;  // the guide: the beam angle, the progress
static float s_land_t = -1;                                           // the ALBATROSS lands on the pad
static float s_mira_x = 700, s_oren_x = 470, s_mira_t = -1;
static float s_lift_t = -1;  // the last ship lifts off
static int s_final = 0;      // the last shot: 0 none, 1 they stay, 2 they leave

#define PIP_FX  (SW * 0.28f)
#define FLY_LEN 13.0f  // the flight: screens to the ALBATROSS

// ---------------------------------------------------------------- the ALBATROSS (outside)
// A long white ship with a dark cockpit, swept wings and two engines. k = the size.
static void draw_albatross(float x, float y, float k, float t, float beacon, bool lights)
{
    int sh = s_sh;
    kc_t hull = KC(0xd8d4cc), hulld = KC(0xa8a49c), dark = KC(0x2a2c3c);
    s_sh = sh ? 2 : 0;
    float wing[8] = {x - 20 * k, y + 2 * k, x + 22 * k, y + 2 * k, x - 4 * k, y + 22 * k, x - 40 * k, y + 22 * k};
    poly(wing, 4, hulld);
    float body[16] = {x - 80 * k, y - 4 * k, x - 60 * k, y - 14 * k, x + 50 * k, y - 14 * k, x + 80 * k, y - 6 * k,
                      x + 88 * k, y + 2 * k, x + 50 * k, y + 10 * k, x - 60 * k, y + 10 * k, x - 84 * k, y + 4 * k};
    poly(body, 8, hull);
    s_sh = 0;
    float under[8] = {x - 60 * k, y + 4 * k, x + 50 * k, y + 4 * k, x + 50 * k, y + 10 * k, x - 60 * k, y + 10 * k};
    poly(under, 4, hulld);
    float cock[8] = {x + 52 * k, y - 12 * k, x + 76 * k, y - 6 * k, x + 76 * k, y - 1 * k, x + 50 * k, y - 4 * k};
    poly(cock, 4, dark);
    rect(x - 40 * k, y - 9 * k, 70 * k, 2.5f * k, KC(0x2f7682));
    float fin[8] = {x - 70 * k, y - 12 * k, x - 52 * k, y - 12 * k, x - 66 * k, y - 30 * k, x - 78 * k, y - 30 * k};
    poly(fin, 4, hull);
    for (int i = 0; i < 2; i++) {
        float ex = x - 84 * k - 2 * k, ey = y - 2 * k + i * 8 * k;
        ell(ex, ey, 5 * k, 3.5f * k, dark);
    }
    for (int i = 0; i < 6; i++) {
        ell(x - 30 * k + i * 12 * k, y - 2 * k, 1.8f * k, 1.8f * k, lights ? C_WINDOW : KC(0x3a3c4c));
    }
    s_sh = sh;
    if (lights) {
        glow(x - 88 * k, y - 2 * k, 12 * k, C_BLUEL, 200);
        glow(x - 88 * k, y + 6 * k, 12 * k, C_BLUEL, 200);
        glow(x + 80 * k, y - 6 * k, 5 * k, KC(0x6aff8a), sinf(t * 3) > 0 ? 230 : 90);
    }
    if (beacon > 0) {
        glow(x - 4 * k, y - 18 * k, 40 * k * beacon, KC(0xfff2d0), (int)(220 * beacon));
        glow(x - 4 * k, y - 18 * k, 7 * k, C_WHITE, (int)(255 * beacon));
    }
    ell(x - 4 * k, y - 16 * k, 3 * k, 2.5f * k, KC(0xffe2a0));
}
// the light code of the ALBATROSS: two flashes, then dark (8 s)
static float code_flash(float t)
{
    float c = fmodf(t, 8);
    return (c < 0.35f || (c > 1.0f && c < 1.35f)) ? 1 : 0;
}

// ---------------------------------------------------------------- the last company ship (far away)
static void draw_lastship(float x, float y, float k, float t)
{
    int sh = s_sh;
    s_sh = 0;
    kc_t c = KC(0x6a5a62), cd = KC(0x4a3e48);
    float b[12] = {x - 60 * k, y,         x - 40 * k, y - 16 * k, x + 50 * k, y - 16 * k,
                   x + 64 * k, y - 4 * k, x + 50 * k, y + 8 * k,  x - 50 * k, y + 8 * k};
    poly(b, 6, c);
    rect(x - 30 * k, y - 26 * k, 40 * k, 10 * k, cd);
    rect(x - 40 * k, y + 8 * k, 12 * k, 6 * k, cd);
    rect(x + 30 * k, y + 8 * k, 12 * k, 6 * k, cd);
    for (int i = 0; i < 8; i++) {
        rect(x - 34 * k + i * 10 * k, y - 8 * k, 4 * k, 3 * k, C_WINDOW);
    }
    glow(x - 60 * k, y, 10 * k, C_RED, sinf(t * 4) > 0 ? 230 : 60);
    glow(x + 64 * k, y - 4 * k, 8 * k, C_WHITE, 200);
    s_sh = sh;
}

// ---------------------------------------------------------------- MIRA
// The pilot of the ALBATROSS: tall and slim, a long dark braid, a brown flight jacket with a cream
// collar, goggles around the neck, a blue scarf. She is still 34 (forty years of cold sleep).
static void draw_mira(float x, float y, float k, int face, float t, bool talk, bool walk, float ph, bool sleep)
{
#define MX(v) (x + face * (v) * k)
#define MY(v) (y + (v) * k)
    int sh = s_sh;
    s_sh = 0;
    kc_t jac = KC(0x7a4a2e), jacd = KC(0x5a3420), skin = KC(0xe8b48c), skind = KC(0xc88c66), hair = KC(0x2a1a1a),
         scarf = KC(0x3a6ad0);
    if (!sleep) {
        ell_a(x, y + 0.5f, 14 * k, 3 * k, C_SHADOW, 110);
    }
    float bob = walk ? fabsf(sinf(ph)) * 3 : 0;
    y -= bob * k;
    float fl = walk ? sinf(ph) * 5 : 0;
    // the braid (behind)
    float br[12];
    for (int i = 0; i < 6; i++) {
        br[i * 2] = MX(-8 - i * 1.2f + sinf(t * 2 - i) * 0.6f);
        br[i * 2 + 1] = MY(-56 + i * 5);
    }
    pline(br, 6, 3.4f * k, hair);
    // the legs
    float l1[8] = {MX(-6 - fl), MY(-22), MX(-1 - fl * 0.6f), MY(-22), MX(-1 - fl), MY(-3), MX(-6 - fl), MY(-3)};
    float l2[8] = {MX(1 + fl * 0.6f), MY(-22), MX(6 + fl * 0.6f), MY(-22), MX(6 + fl), MY(-3), MX(1 + fl), MY(-3)};
    poly(l1, 4, KC(0xc8bca0));
    poly(l2, 4, KC(0xc8bca0));
    ell(MX(-3.5f - fl), MY(-2.4f), 4.6f * k, 2.6f * k, C_BOOT);
    ell(MX(4.5f + fl), MY(-2.4f), 4.6f * k, 2.6f * k, C_BOOT);
    // the jacket
    seg(MX(-7), MY(-44), MX(-10 + (walk ? -sinf(ph) * 4 : 0)), MY(-27), 4.6f * k, jacd);
    s_sh = sh ? 2 : 0;
    float jk[8] = {MX(-10), MY(-46), MX(10), MY(-46), MX(11), MY(-20), MX(-11), MY(-20)};
    poly(jk, 4, jac);
    s_sh = 0;
    float jd[8] = {MX(-11), MY(-20), MX(-10), MY(-46), MX(-5), MY(-46), MX(-6), MY(-20)};
    poly(jd, 4, jacd);
    ell(MX(0), MY(-46), 9.5f * k, 3.4f * k, KC(0xece0c8));
    ell(MX(3), MY(-44), 4 * k, 2.4f * k, scarf);
    seg(MX(3), MY(-44), MX(5), MY(-34), 2 * k, scarf);
    ell(MX(-2), MY(-43), 2.2f * k, 2.2f * k, C_BRASS);
    ell(MX(3.5f), MY(-43), 2.2f * k, 2.2f * k, C_BRASS);
    // the head
    s_sh = sh ? 2 : 0;
    ell(MX(1), MY(-56), 9.5f * k, 10 * k, skin);
    s_sh = 0;
    ell(MX(-3), MY(-61), 10 * k, 6.5f * k, hair);
    ell(MX(-7), MY(-56), 4 * k, 6 * k, hair);
    float bl = sleep ? 0.12f : fmodf(t + 0.7f, 4.4f) < 0.12f ? 0.15f : 1;
    ell(MX(4), MY(-55), 1.3f * k, 1.6f * bl * k, C_PUPIL);
    ell(MX(8.4f), MY(-55), 1.3f * k, 1.6f * bl * k, C_PUPIL);
    seg(MX(2.6f), MY(-58.6f), MX(5.4f), MY(-59), 0.8f * k, hair);
    seg(MX(7.2f), MY(-59), MX(10), MY(-58.6f), 0.8f * k, hair);
    ell(MX(10), MY(-52), 1.2f * k, 1 * k, skind);
    if (talk && ((int)(t * 9) & 1)) {
        ell(MX(7), MY(-49), 1.5f * k, 1.2f * k, C_MOUTH);
    } else {
        float m[6] = {MX(5), MY(-49.5f), MX(7), MY(-48.8f), MX(9), MY(-49.5f)};
        pline(m, 3, 0.8f * k, C_MOUTH);
    }
    // the front arm
    seg(MX(7), MY(-44), MX(10 + (walk ? sinf(ph) * 4 : 0)), MY(-27), 4.6f * k, jac);
    ell(MX(10 + (walk ? sinf(ph) * 4 : 0)), MY(-26), 2.4f * k, 2.4f * k, skin);
    s_sh = sh;
#undef MX
#undef MY
}

// ---------------------------------------------------------------- THE RING (PIP flies)
static void ring_rock(float x, float y, float r, kc_t c, float a)
{
    float p[16];
    for (int i = 0; i < 8; i++) {
        float an = a + i * PI_F / 4, rr = r * (0.75f + 0.35f * hashf(i * 1.7f + r));
        p[i * 2] = x + cosf(an) * rr;
        p[i * 2 + 1] = y + sinf(an) * rr * 0.8f;
    }
    poly(p, 8, c);
}
// rock i of the flight: where it is on the path (screens), its height and its size
static void fly_rock(int i, float *pos, float *y, float *r)
{
    *pos = 1.3f + i * 0.62f + 0.25f * hashf(i * 3.1f);
    *y = SH * (0.12f + 0.76f * hashf(i * 7.3f + 1));
    *r = SH / 172.0f * (10 + 14 * hashf(i * 5.7f));
}
#define FLY_ROCKS 20
static void ring_back(float t)
{
    sky_bg(P_RING, PLACES[P_RING].plx, PLACES[P_RING].ply, t);
    screen_mat();
    s_sh = 0;
    // the bands of the ring (far): they slide slowly
    for (int b = 0; b < 4; b++) {
        float y = SH * (0.25f + b * 0.17f), h = SH * (0.04f + 0.02f * b);
        float p[8] = {0, y - h, SW, y - h * 0.6f, SW, y + h, 0, y + h * 0.6f};
        poly_a(p, 4, b & 1 ? KC(0x8a7aa8) : KC(0x6a6090), 40 + b * 10);
    }
    // the far dust: small rocks at two depths
    for (int d = 0; d < 2; d++) {
        float sp = d ? 0.45f : 0.2f;
        for (int i = 0; i < 18; i++) {
            float x = fmodf(hashf(i * 2.1f + d) * SW * 1.3f - s_fly_pos * SW * sp, SW * 1.3f);
            if (x < 0) {
                x += SW * 1.3f;
            }
            x -= SW * 0.15f;
            float y = SH * hashf(i * 4.7f + d * 9);
            ring_rock(x, y, SH / 172.0f * (2 + 3 * d + 2 * hashf(i)), d ? KC(0x3a3458) : KC(0x2a2848), t * 0.2f + i);
        }
    }
}
static void ring_live(float t)
{
    screen_mat();
    float k = SH / 172.0f;
    // the rocks of the path (they can hit PIP)
    for (int i = 0; i < FLY_ROCKS; i++) {
        float pos, y, r;
        fly_rock(i, &pos, &y, &r);
        float x = PIP_FX + (pos - s_fly_pos) * SW;
        if (x < -40 || x > SW + 40) {
            continue;
        }
        s_sh = 3;
        ring_rock(x, y, r, KC(0x4a4068), t * 0.3f + i);
        s_sh = 0;
        ring_rock(x - r * 0.2f, y - r * 0.25f, r * 0.55f, KC(0x5e5482), t * 0.3f + i + 1);
    }
    // the ALBATROSS ahead, at the end of the path
    float ax = PIP_FX + (FLY_LEN + 0.8f - s_fly_pos) * SW;
    if (ax < SW * 1.6f) {
        layer(1);
        screen_mat();
        float sc = k * 0.9f;
        M = (mat_t){sc, 0, 0, sc, ax, SH * 0.5f};
        draw_albatross(0, 0, 1, t, code_flash(t + 6), false);
        screen_mat();
    }
    // PIP, and the trail of his thrusters
    float hit = s_fly_hit > 0 ? s_fly_hit : 0;
    for (int i = 1; i < 7; i++) {
        glow_s(PIP_FX - i * 7 * k, s_fly_y + sinf(t * 9 + i) * k, (6 - i * 0.6f) * k, C_BLUEL, 160 - i * 20);
    }
    M = (mat_t){k * 1.6f, 0, 0, k * 1.6f, PIP_FX, s_fly_y};
    draw_pip(0, 0, 1, 1, t, 0.4f + 0.6f * (hit > 0 ? 1 : 0), false);
    screen_mat();
    if (hit > 0) {
        glow_s(PIP_FX, s_fly_y, 30 * k * hit, C_RED, (int)(120 * hit));
    }
    layer(1);
}

// ---------------------------------------------------------------- THE ALBATROSS (inside)
static void ship_back(float t)
{
    window_sky(72, -146, 148, -70, P_SHIP, 0.6f, 0.3f, t, false);
}
static void ship_still(void)
{
    s_sh = 0;
    kc_t wall = KC(0x3a3f50), walld = KC(0x2c3040);
    rect(-400, -400, 1500, 254, wall);
    rect(-400, -146, 470, 146, wall);
    rect(150, -146, 950, 146, wall);
    rect(70, -70, 80, 70, wall);
    // the ribs of the hull
    vis_x();
    for (float x = vstart(-400, 90); x < vend(1100, 90); x += 90) {
        rect(x, -175, 8, 175, walld);
        seg(x + 4, -175, x + 4, 0, 1, KC(0x4a5064));
    }
    rect(-400, -180, 1500, 10, walld);
    rect(-400, 0, 1500, 120, KC(0x22252f));
    for (float x = vstart(-400, 24); x < vend(1100, 24); x += 24) {
        seg(x, 0, x, 120, 0.6f, KC(0x1a1c24));
    }
    // the porthole (the ring of the frame covers the square corners of the view)
    porthole_ring(110, -108, 38, KC(0x5a6070), KC(0x8a92a8));
    // the log recorder on a shelf
    s_sh = 2;
    rect(184, -52, 62, 5, KC(0x5a6070));
    rect(194, -84, 42, 32, KC(0x2b2338));
    s_sh = 0;
    ell(204, -70, 5, 5, KC(0x8a8070));
    ell(226, -70, 5, 5, KC(0x8a8070));
    // the cold-sleep pod: a capsule of frosted glass
    s_sh = 3;
    rect(306, -26, 104, 26, KC(0x4a5064));
    s_sh = 2;
    float pod[32];
    for (int i = 0; i < 16; i++) {
        float a = i * 2 * PI_F / 16;
        pod[i * 2] = 358 + cosf(a) * 44;
        pod[i * 2 + 1] = -84 + sinf(a) * 66;
    }
    poly(pod, 16, KC(0x6a8aa0));
    s_sh = 0;
    rect(340, -158, 36, 10, KC(0x4a5064));
    // the console
    s_sh = 3;
    float con[8] = {470, 0, 566, 0, 566, -36, 480, -56};
    poly(con, 4, KC(0x2c3040));
    s_sh = 0;
    rect(486, -80, 70, 30, KC(0x10141f));
    // the beacon lamp by the hatch
    s_sh = 2;
    rect(604, -100, 32, 100, KC(0x4a5064));
    s_sh = 0;
    ell(620, -126, 20, 18, KC(0x5a6070));
    ell(620, -126, 14, 12, KC(0x8a7a50));
}
static void ship_live(float t)
{
    // the porthole: the ring outside, and far away the lamp of the lighthouse (two flashes, then dark)
    {
        float sx0, sy0, sx1, sy1;
        int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1;
        xf(78, -140, &sx0, &sy0);
        xf(142, -76, &sx1, &sy1);
        clip_rect((int)fminf(sx0, sx1), (int)fminf(sy0, sy1), (int)fmaxf(sx0, sx1), (int)fmaxf(sy0, sy1));
        for (int i = 0; i < 4; i++) {
            ring_rock(84 + i * 17 + sinf(t * 0.2f + i) * 3, -98 - (i & 1) * 22, 5 + 3 * hashf(i * 2.1f), KC(0x4a4068),
                      t * 0.15f + i);
        }
        float f = code_flash(t);
        glow(122, -122, 6 + 10 * f, C_AMB, (int)(80 + 170 * f));
        s_cx0 = c0;
        s_cy0 = c1;
        s_cx1 = c2;
        s_cy1 = c3;
    }
    // the frost on the pod glass, and MIRA asleep inside
    layer(1);
    draw_mira(358, -36, 1, 1, t, false, false, 0, true);
    float pod[32];
    for (int i = 0; i < 16; i++) {
        float a = i * 2 * PI_F / 16;
        pod[i * 2] = 358 + cosf(a) * 40;
        pod[i * 2 + 1] = -84 + sinf(a) * 62;
    }
    poly_a(pod, 16, KC(0xc8e8f8), 110);
    for (int i = 0; i < 10; i++) {
        float a = hashf(i * 3.3f) * 2 * PI_F;
        float r = 22 + 16 * hashf(i * 1.1f);
        ell_a(358 + cosf(a) * r, -84 + sinf(a) * r * 1.5f, 5, 4, C_WHITE, 120);
    }
    // her heart line: very slow
    float hb = fmodf(t, 4.5f);
    rect(330, -20, 56, 12, KC(0x10141f));
    float hp[12] = {332, -14, 346, -14, 349, -14 - (hb < 0.3f ? 6 : 0), 352, -14 + (hb < 0.3f ? 4 : 0),
                    356, -14, 384, -14};
    pline(hp, 6, 0.8f, KC(0x7affb0));
    glow(358, -84, 50, KC(0x9ad0ff), 60);
    // the log recorder: a red light
    glow(232, -78, 4, C_RED, sinf(t * 2) > 0 ? 220 : 60);
    // the console: dark, or the autopilot
    if (flag(F_AUTO)) {
        for (int i = 0; i < 3; i++) {
            rect(490, -76 + i * 8, 20 + 40 * hashf(i * 2.2f), 3, KC(0xffd166));
        }
        glow(521, -65, 30, KC(0xffd166), 80);
    } else if (((int)(t * 1.5f)) & 1) {
        rect(490, -76, 6, 3, KC(0xffd166));
    }
    // the beacon
    float bf = flag(F_SHIPCALL) ? code_flash(t) : 0;
    glow(620, -126, 14 + 40 * bf, KC(0xfff2d0), (int)(60 + 190 * bf));
    // the red night lights
    for (int i = 0; i < 4; i++) {
        glow(-20 + i * 220, -170, 20, C_RED, 70);
    }
    // PIP is the hero here
    float bob = 3 * sinf(t * 2.3f), tilt = s_n.walking ? s_n.face : 0;
    draw_pip(s_n.x + tilt * 2, -46 + bob, 1.7f, s_n.face, t, flag(F_SHIPCALL) ? code_flash(t) : 0, s_pip_talk > 0);
    prof(4);
    layer(1.15f);
    s_sh = 3;
    rect(-300, 40, 200, 80, KC(0x2c3040));
    s_sh = 0;
}

// ---------------------------------------------------------------- the guide (over the rim) and the last shots
static void guide_lamp(float *lx, float *ly)
{
    layer(1);
    xf(TX, -176, lx, ly);
}
static void guide_ship(float *x, float *y)
{
    float u = s_g_p;
#if K_RND
    // (the round frame: the way of the ship stays in the circle)
    *x = SW * (0.84f - 0.6f * u) + SW * 0.03f * sinf(s_g_t * 0.7f);
    *y = SH * (0.48f - 0.08f * u) + SH * 0.04f * sinf(s_g_t * 1.1f + u * 4);
#else
    *x = SW * (0.9f - 0.72f * u) + SW * 0.04f * sinf(s_g_t * 0.7f);
    *y = SH * (0.16f + 0.22f * u) + SH * 0.07f * sinf(s_g_t * 1.1f + u * 4);
#endif
}
static void rim_extra(float t)
{
    if (s_guide) {
        float k = SH / 172.0f;
        screen_mat();
        // the rocks of the ring between the ship and the lamp
        for (int i = 0; i < 9; i++) {
            float x = fmodf(hashf(i * 3.7f) * SW * 1.4f - s_g_t * SW * 0.02f * (1 + hashf(i)), SW * 1.4f);
            if (x < 0) {
                x += SW * 1.4f;
            }
            x -= SW * 0.2f;
            float y = SH * (0.06f + 0.4f * hashf(i * 5.9f));
            s_sh = 2;
            ring_rock(x, y, k * (6 + 10 * hashf(i * 2.2f)), KC(0x2a2440), t * 0.1f + i);
            s_sh = 0;
        }
        float sx, sy;
        guide_ship(&sx, &sy);
        bool lit = s_g_on > 0.5f;
        M = (mat_t){k * 0.5f, 0, 0, k * 0.5f, sx, sy};
        draw_albatross(0, 0, 1, t, lit ? 0.6f : code_flash(t * 2), true);
        screen_mat();
        // the beam from the lamp to where NOGA points it
        float lx, ly;
        guide_lamp(&lx, &ly);
        screen_mat();
        float L = SW * 1.3f;
        beam(lx, ly, lx + cosf(s_g_ang) * L, ly + sinf(s_g_ang) * L, 3 * k, 60 * k, C_AMB, lit ? 190 : 120);
        glow_s(lx, ly, 22 * k, C_WARM, 240);
        if (lit) {
            glow_s(sx, sy, 40 * k, KC(0xfff2d0), 120);
        }
        layer(1);
    }
    if (s_final == 2 && s_lift_t >= 0 && s_lift_t < 14) {
        // they left: the last ship crosses the dawn sky, the lamp turns alone
        float u = s_lift_t / 12, k = SH / 172.0f;
        screen_mat();
        M = (mat_t){k * 0.45f, 0, 0, k * 0.45f, SW * (1.1f - 1.3f * u), SH * (0.42f - 0.36f * u)};
        draw_lastship(0, 0, 1, t);
        layer(1);
    }
}
// the people at the tower in the last shot of the STAY end
static void final_people(float t)
{
    if (s_final != 1) {
        return;
    }
    s_sh = 1;
    hero_t h = {0};
    draw_noga(330, 0, 1, 1, t, &h);
    draw_mira(420, 0, 1, -1, t, s_mira_talk > 0, false, 0, false);
    draw_pip(375, -78 + 3 * sinf(t * 2), 1, 1, t, 0, s_pip_talk > 0);
    s_sh = 0;
}

// ---------------------------------------------------------------- the dock in night 3 and at dawn
static void dock3_live(float t)
{
    // the far last ship: it waits behind the hills (at dawn it lands)
    if (s_dawn_on && s_lift_t >= 0 && s_lift_t < 14) {
        float u = s_lift_t / 10, k = SH / 172.0f;
        screen_mat();
        M = (mat_t){k * 0.8f, 0, 0, k * 0.8f, SW * (0.85f - 0.5f * u), SH * (0.62f - 0.75f * u)};
        draw_lastship(0, 0, 1, t);
        layer(1);
    }
    for (int i = 0; i < 10; i++) {
        float a = i * 2 * PI_F / 10, x = 760 + cosf(a) * 106, y = 8 + sinf(a) * 12;
        bool on = ((int)(t * 6) % 10) == i;
        ell(x, y, 1.8f, 1.2f, on ? C_WHITE : C_AMB);
        glow(x, y, on ? 14 : 6, C_AMB, on ? 220 : 100);
    }
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 6; j++) {
            if (hashf(i * 13 + j) > 0.25f) {
                rect(144 + j * 9, -108 + i * 10, 6, 4, (i == 0 && ((int)(t * 2) & 1)) ? C_RED : C_AMB);
            }
        }
    }
    glow(263, -48, 36, KC(0xff9a50), (int)(110 + 30 * noisef(t * 2)));
    // the ALBATROSS: it comes down on the pad
    if (s_land_t >= 0) {
        float u = clampf(s_land_t / 6, 0, 1), e = 1 - (1 - u) * (1 - u);
        float ay = -400 + 386 * e, ax = 1100 - 340 * e;
        draw_albatross(ax, ay, 1, t, u < 1 ? code_flash(t) : 0, true);
        if (u < 1) {
            for (int i = 0; i < 4; i++) {
                glow(ax - 30 + i * 20, ay + 14, 18, C_BLUEL, 120);
            }
        } else {
            // the ramp
            float rp[8] = {700, -4, 716, -4, 690, 8, 670, 8};
            poly(rp, 4, KC(0xa8a49c));
        }
    }
    s_sh = 1;
    if (s_dawn_on || night() == 3) {
        draw_oren(s_dawn_on ? s_oren_x : OREN_X, 0, 1, s_n.x > (s_dawn_on ? s_oren_x : OREN_X) ? 1 : -1, t,
                  s_oren_talk > 0);
    }
    if (s_mira_t >= 0) {
        draw_mira(s_mira_x, 0, 1, -1, t, s_mira_talk > 0, s_mira_t < 3, s_mira_t * 6, false);
    }
    if (!s_hide_noga) {
        draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
        if (pip_here()) {
            draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
        }
    }
    s_sh = 0;
    prof(4);
    fg_rocks();
}
