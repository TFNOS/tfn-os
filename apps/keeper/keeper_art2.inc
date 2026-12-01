// KEEPER: the places and the people of night 2, THE OLD MINE (included in keeper_world.inc).
// The cart ride, the mine town, the company office, the greenhouse dome (SHTILA and AVSHALOM), the ice
// caves and the deep hall. The same paper-cut style as night 1: flat sheets, a drop shadow (s_sh), glows
// only in the live part.

static float s_ride_x;          // the rail cart on its ride (world x of P_CART)
static float s_ride_t = -1;     // the time of the ride (-1: no ride)
static float s_shtila_x = 606;  // SHTILA rolls a little between its plants
static float s_flower_a;        // the head of the light flower (radians, 0 = up)

#define C_ICE      KC(0x9fd8f0)
#define C_ICED     KC(0x22395a)
#define C_ICEB     KC(0x0f1a30)
#define C_LEAF     KC(0x4f9a5a)
#define C_LEAFD    KC(0x356f45)
#define C_LEAFL    KC(0x7cc47a)
#define C_COMPANY  KC(0x8e8aa6)
#define C_COMPANYD KC(0x6f6b88)
#define C_GROW     KC(0xff7ad0)

// ---------------------------------------------------------------- the people of night 2
// SHTILA: the gardening robot. One wheel, a tall thin body, a round head with one green eye, a leaf on
// its antenna, a watering can for a hand. It talks only to plants.
static void draw_shtila(float x, float t, bool talk)
{
    int sh = s_sh;
    s_sh = 0;
    ell_a(x, 1, 13, 2.5f, C_SHADOW, 110);
    float lean = sinf(t * 0.9f) * 2 + (talk ? sinf(t * 12) * 1.2f : 0);
    ell(x, -7, 8, 8, KC(0x3a4150));
    ell(x, -7, 4, 4, KC(0x9aa3b8));
    s_sh = sh ? 2 : 0;
    float body[8] = {x - 7, -14, x + 7, -14, x + 5 + lean, -64, x - 5 + lean, -64};
    poly(body, 4, KC(0x7fb08a));
    s_sh = 0;
    float bd[8] = {x + 2, -14, x + 7, -14, x + 5 + lean, -64, x + 1 + lean, -64};
    poly(bd, 4, KC(0x5e8a6a));
    rect(x - 6 + lean * 0.5f, -40, 12, 3, KC(0x3a4150));
    // the arm with the watering can (it waters while it talks to the plants)
    float pour = 0.25f + 0.2f * sinf(t * 1.3f);
    float ax = x + 6 + lean, ay = -52, hx = ax + 16, hy = ay + 8;
    seg(ax, ay, hx, hy, 2.4f, KC(0x5e8a6a));
    float can[8] = {hx - 4, hy - 6, hx + 8, hy - 6, hx + 8, hy + 5, hx - 4, hy + 5};
    poly(can, 4, KC(0xd9a441));
    seg(hx + 8, hy - 3, hx + 16, hy - 3 + pour * 14, 1.6f, KC(0xd9a441));
    for (int i = 0; i < 3; i++) {
        float u = fmodf(t * 1.6f + i * 0.33f, 1);
        ell(hx + 17 + u * 3, hy - 2 + pour * 14 + u * 20, 0.9f, 1.4f, C_BLUEL);
    }
    // the head
    s_sh = sh ? 2 : 0;
    ell(x + lean, -73, 11, 10, KC(0x9ad0a8));
    s_sh = 0;
    ell(x + lean + 3, -74, 5, 5, KC(0x22302a));
    float eye = talk ? 0.6f + 0.4f * ((int)(t * 9) & 1) : 0.75f;
    ell(x + lean + 3, -74, 3.4f, 3.4f, mix(KC(0x1a3a22), KC(0x8affa0), (uint32_t)(eye * 255)));
    seg(x + lean - 3, -82, x + lean - 6, -92, 1, KC(0x5e8a6a));
    ell(x + lean - 7, -93, 4, 2, C_LEAF);
    s_sh = sh;
}
static void shtila_glow(float x, float t)
{
    float lean = sinf(t * 0.9f) * 2;
    glow(x + lean + 3, -74, 9, KC(0x8affa0), 150);
}
// AVSHALOM: a tortoise of sixty years. A domed paper shell, an old wise face, very slow feet.
static void draw_tortoise(float x, int face, float t)
{
    int sh = s_sh;
    s_sh = 0;
    ell_a(x, 1, 30, 3.5f, C_SHADOW, 110);
    float step = sinf(t * 1.1f);
    for (int i = 0; i < 2; i++) {
        float fx = x + face * (i ? 14 : -12), lift = (i ? step : -step) * 1.5f;
        ell(fx, -4 - fmaxf(0, lift), 5, 5, KC(0x8a8a5a));
    }
    // the head: it comes out and looks around
    float nk = 4 + 3 * sinf(t * 0.4f);
    float hx = x + face * (24 + nk), hy = -12 + sinf(t * 0.7f) * 1.5f;
    seg(x + face * 18, -10, hx, hy, 6, KC(0x9a9a66));
    ell(hx, hy, 7, 5.5f, KC(0xa6a670));
    float bl = fmodf(t + 2, 5.3f) < 0.2f ? 0.2f : 1;
    ell(hx + face * 3, hy - 1.5f, 1.2f, 1.2f * bl, C_PUPIL);
    seg(hx + face * 4, hy + 2.2f, hx + face * 7, hy + 1.8f, 0.7f, KC(0x5a5a3a));
    // the shell
    s_sh = sh ? 3 : 0;
    float sp[30];
    for (int i = 0; i <= 14; i++) {
        float a = PI_F + i / 14.0f * PI_F;
        sp[i * 2] = x + cosf(a) * 27;
        sp[i * 2 + 1] = -6 + sinf(a) * 24;
    }
    poly(sp, 15, KC(0x8a6a3a));
    s_sh = 0;
    for (int i = 0; i < 3; i++) {
        float cx = x - 13 + i * 13, cy = -18 + (i == 1 ? -5 : 0);
        float hp[12];
        for (int k = 0; k < 6; k++) {
            float a = k * PI_F / 3;
            hp[k * 2] = cx + cosf(a) * 6.5f;
            hp[k * 2 + 1] = cy + sinf(a) * 5.5f;
        }
        poly(hp, 6, KC(0xa8844a));
    }
    rect(x - 27, -8, 54, 3, KC(0x6a5030));
    s_sh = sh;
}

// NOGA and PIP in the rail cart
static void draw_cart(float x, float t, bool riders, float speed)
{
    int sh = s_sh;
    float bump = speed > 1 ? sinf(t * 23) * 0.8f : 0;
    if (riders) {
        hero_t h = {0};
        h.talk = s_n.talk;
        draw_noga(x + 4, -2 + bump, 1, 1, t, &h);
        draw_pip(x - 22, -46 + 3 * sinf(t * 2.5f), 1, 1, t, 0, s_pip_talk > 0);
    }
    s_sh = sh ? 2 : 0;
    float cart[8] = {x - 26, 10 + bump, x + 26, 10 + bump, x + 22, -16 + bump, x - 22, -16 + bump};
    poly(cart, 4, C_CART);
    s_sh = 0;
    rect(x - 22, -16 + bump, 44, 3, KC(0xb84a34));
    seg(x - 18, -6 + bump, x + 18, -6 + bump, 1, KC(0xb84a34));
    float wa = speed * t * 0.4f;
    for (int i = 0; i < 2; i++) {
        float wx = x + (i ? 14 : -14);
        ell(wx, 12, 5, 5, C_IRON);
        seg(wx - cosf(wa) * 4, 12 - sinf(wa) * 4, wx + cosf(wa) * 4, 12 + sinf(wa) * 4, 1, C_IRONL);
    }
    s_sh = sh;
}

// ---------------------------------------------------------------- THE CART RIDE
static void rails(float x0, float x1)
{
    vis_x();
    for (float x = vstart(x0, 14); x < vend(x1, 14); x += 14) {
        rect(x, 14, 7, 7, C_SLEEPER);
    }
    seg(fmaxf(x0, s_vx0 - 10), 14, fminf(x1, s_vx1 + 10), 14, 1.5f, C_RAIL);
    seg(fmaxf(x0, s_vx0 - 10), 20, fminf(x1, s_vx1 + 10), 20, 1.5f, C_RAIL);
}
static void far_mine(float t, float x0, int n, float f)
{
    layer(f);
    s_sh = 0;
    for (int i = 0; i < n; i++) {
        float x = x0 + i * 95 + 30 * hashf(i * 3.3f), h = 70 + 50 * hashf(i * 1.7f);
        float p[8] = {x - 10, -6, x + 10, -6, x + 3, -6 - h, x - 3, -6 - h};
        poly(p, 4, C_MINE);
        for (float yy = -18; yy > -h; yy -= 16) {
            seg(x - 8 + (-yy / h) * 6, -6 + yy, x + 8 - (-yy / h) * 6, -6 + yy - 10, 1.1f, C_MINE);
        }
        ell(x, -8 - h, 1.8f, 1.8f, C_RED);
    }
    ell(x0 + n * 50, -8, 90, 46, C_MINE);
}
static void cart_back(float t)
{
    sky_above_hills(P_CART, PLACES[P_CART].plx, PLACES[P_CART].ply, t);
    int cm = ridge_cover(&R_MID, 0.7f), cg = ridge_cover(&R_GND, 1);
    s_cy1 = cm;
    layer(0.35f);
    ridge_draw(&R_FAR, C_FAR);
    far_mine(t, 1500, 5, 0.55f);
    s_cy1 = cg;
    layer(0.7f);
    ridge_draw(&R_MID, C_MID);
    s_cy1 = SH;
}
static void cart_live(float t)
{
    layer(1);
    ridge_draw(&R_GND, C_GROUND);
    s_sh = 0;
    static const float CR[6][3] = {{300, 40, 70},  {900, 30, 50},  {1500, 50, 90},
                                   {2100, 34, 60}, {2700, 46, 80}, {3300, 30, 50}};
    for (int i = 0; i < 6; i++) {
        ell(CR[i][0], CR[i][1], CR[i][2] * 1.04f, CR[i][2] * 0.12f * 1.18f, C_CRATERL);
        ell(CR[i][0], CR[i][1] + 1, CR[i][2], CR[i][2] * 0.12f, C_CRATER);
    }
    rails(-400, 3600);
    // the posts of the old signal wire along the rails
    vis_x();
    for (float x = vstart(-300, 260); x < vend(3600, 260); x += 260) {
        s_sh = 2;
        seg(x, 0, x, -70, 2.4f, C_IRON);
        s_sh = 0;
        seg(x - 8, -64, x + 8, -64, 1.6f, C_IRON);
        if (((int)(x / 260) & 1) && sinf(t * 3 + x) > 0) {
            glow(x, -70, 5, C_RED, 160);
        }
    }
    float sp = s_ride_t > 0 && s_ride_t < 21 ? 2 : 0;
    s_sh = 1;
    draw_cart(s_ride_x, t, true, sp);
    s_sh = 0;
    glow(s_ride_x + 20, -24, 30, C_AMB, 90);
    // the dust of the wheels
    for (int i = 0; i < 6 && sp > 0; i++) {
        float u = fmodf(t * 1.3f + i * 0.17f, 1);
        ell_a(s_ride_x - 26 - u * 60, 8 - u * 14, 4 + u * 9, 3 + u * 6, KC(0x6c629a), (int)(150 * (1 - u)));
    }
    prof(4);
    // the near rocks pass fast (they give the speed)
    layer(1.5f);
    s_sh = 4;
    vis_x();
    for (float x = vstart(-600, 330); x < vend(6000, 330); x += 330) {
        float h = 30 + 40 * hashf(x * 0.01f);
        float r[10] = {x - 60, 120, x - 40, 40 - h, x + 10, 30 - h * 1.2f, x + 50, 50 - h, x + 70, 120};
        poly(r, 5, C_ROCK);
    }
    s_sh = 0;
}

// ---------------------------------------------------------------- THE MINE TOWN
static void town_back(float t)
{
    sky_above_hills(P_TOWN, PLACES[P_TOWN].plx, PLACES[P_TOWN].ply, t);
    int cm = ridge_cover(&R_MID, 0.7f), cg = ridge_cover(&R_GND, 1);
    s_cy1 = cm;
    layer(0.35f);
    ridge_draw(&R_FAR, C_FAR);
    far_mine(t, 280, 4, 0.55f);
    s_cy1 = cg;
    layer(0.7f);
    ridge_draw(&R_MID, C_MID);
    s_cy1 = SH;
}
static void town_still(void)
{
    ridge_draw(&R_GND, C_GROUND);
    s_sh = 0;
    craters();
    rails(-120, 160);
    // the station: a platform and a small roof
    s_sh = 2;
    rect(24, -8, 150, 8, KC(0x6a6488));
    s_sh = 0;
    seg(40, -8, 40, -66, 2.4f, C_IRON);
    seg(156, -8, 156, -66, 2.4f, C_IRON);
    s_sh = 2;
    float roof[8] = {26, -64, 172, -64, 162, -78, 36, -78};
    poly(roof, 4, C_ROOFH);
    s_sh = 1;
    rect(70, -94, 52, 14, C_SIGN);
    s_sh = 0;
    seg(80, -80, 80, -78, 1, C_IRON);
    seg(112, -80, 112, -78, 1, C_IRON);
    // the notice board
    seg(220, 0, 220, -46, 2, C_IRON);
    seg(264, 0, 264, -46, 2, C_IRON);
    s_sh = 2;
    rect(212, -100, 60, 54, KC(0x8a6248));
    s_sh = 0;
    rect(216, -96, 52, 46, KC(0xc9b48a));
    for (int i = 0; i < 4; i++) {
        float px = 220 + (i & 1) * 24, py = -92 + (i >> 1) * 22;
        rect(px, py, 20, 17, i == 1 ? KC(0xece4d2) : KC(0xe2d6b8));
        seg(px + 3, py + 5, px + 15, py + 5, 0.7f, KC(0x8a8070));
    }
    ell(230, -90, 1.5f, 1.5f, C_STRIPE);
    ell(254, -68, 1.5f, 1.5f, C_STRIPE);
    // the company office
    s_sh = 3;
    rect(296, -126, 176, 126, C_COMPANY);
    s_sh = 2;
    rect(290, -132, 188, 8, C_IRON);
    s_sh = 0;
    rect(420, -126, 52, 126, C_COMPANYD);
    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 4; c++) {
            if (!(r == 1 && c == 1)) {
                rect(308 + c * 40, -112 + r * 40, 22, 22, KC(0x2b2848));
            }
        }
    }
    rect(356, -50, 44, 50, C_DOOR);
    s_sh = 1;
    rect(326, -122, 120, 12, KC(0xd8d0bc));
    s_sh = 0;
    seg(450, -132, 450, -160, 1.2f, C_IRON);
    seg(444, -150, 456, -150, 1, C_IRON);
    // the street lamps
    for (int i = 0; i < 2; i++) {
        float lx = i ? 836 : 520;
        seg(lx, 0, lx, -92, 2, C_IRON);
        seg(lx, -92, lx + 12, -96, 2, C_IRON);
        float sh2[8] = {lx + 6, -98, lx + 20, -98, lx + 22, -92, lx + 4, -92};
        poly(sh2, 4, C_IRON);
    }
    // the greenhouse dome: a frame of ribs over green glass
    float dm[34];
    for (int i = 0; i <= 16; i++) {
        float a = PI_F + i / 16.0f * PI_F;
        dm[i * 2] = 680 + cosf(a) * 108;
        dm[i * 2 + 1] = sinf(a) * 112;
    }
    s_sh = 3;
    poly(dm, 17, KC(0x2a5858));
    s_sh = 0;
    for (int k = -3; k <= 3; k++) {
        if (k == 0) {
            seg(680, 0, 680, -112, 1.4f, C_IRONL);
            continue;
        }
        // a meridian: an ellipse arc with a smaller width
        float q[18];
        for (int i = 0; i <= 8; i++) {
            float v = i / 8.0f;
            float yy = -112 * sinf(v * PI_F / 2);
            float half = 108 * cosf(v * PI_F / 2);
            q[i * 2] = 680 + half * (k / 3.5f);
            q[i * 2 + 1] = yy;
        }
        pline(q, 9, 1.2f, C_IRONL);
    }
    for (int r = 1; r <= 3; r++) {
        float yy = -112 * r / 4.0f, half = 108 * sqrtf(1 - (yy / -112) * (yy / -112));
        seg(680 - half, yy, 680 + half, yy, 1.1f, C_IRONL);
    }
    s_sh = 2;
    rect(656, -48, 48, 48, KC(0x2c3a40));
    s_sh = 0;
    seg(680, -48, 680, 0, 1, C_IRONL);
    // the headframe of the old shaft
    s_sh = 3;
    seg(880, 0, 900, -200, 4, C_MINE);
    seg(934, 0, 914, -200, 4, C_MINE);
    s_sh = 0;
    for (int i = 1; i < 7; i++) {
        float y0 = -i * 28.0f, y1 = y0 - 28;
        float a0 = 880 + 20 * (-y0 / 200), b0 = 934 - 20 * (-y0 / 200), a1 = 880 + 20 * (-y1 / 200),
              b1 = 934 - 20 * (-y1 / 200);
        seg(a0, y0, b1, y1, 1.4f, C_MINE);
        seg(b0, y0, a1, y1, 1.4f, C_MINE);
    }
    rect(896, -212, 22, 14, C_MINE);
    s_sh = 2;
    ell(907, -222, 17, 17, KC(0x2c3050));
    s_sh = 0;
    ell(907, -222, 12, 12, KC(0x3a3f63));
    // the mouth of the ice caves: a hill, a timber frame, icicles
    s_sh = 3;
    ell(1110, 6, 130, 96, C_MID);
    s_sh = 0;
    float arch[16];
    for (int i = 0; i <= 7; i++) {
        float a = PI_F + i / 7.0f * PI_F;
        arch[i * 2] = 1092 + cosf(a) * 42;
        arch[i * 2 + 1] = -30 + sinf(a) * 42;
    }
    float mouth[20] = {1050, 0, 1050, -30};
    for (int i = 0; i < 7; i++) {
        mouth[4 + i * 2] = arch[i * 2 + 2];
        mouth[5 + i * 2] = arch[i * 2 + 3];
    }
    poly(mouth, 9, KC(0x0a0f1e));
    seg(1048, 0, 1048, -60, 4, KC(0x6a4a30));
    seg(1136, 0, 1136, -60, 4, KC(0x6a4a30));
    seg(1044, -62, 1140, -62, 5, KC(0x6a4a30));
    for (int i = 0; i < 9; i++) {
        float x = 1050 + i * 10.5f, l = 6 + 9 * hashf(i * 2.3f);
        float ic[6] = {x - 3, -60, x + 3, -60, x, -60 + l};
        poly(ic, 3, C_ICE);
    }
}
static void town_live(float t)
{
    bool pw = flag(F_POWER);
    // the windows and the lamps of the town
    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 4; c++) {
            if (!(r == 1 && c == 1) && pw && hashf(r * 7 + c) > 0.3f) {
                rect(310 + c * 40, -110 + r * 40, 18, 18, C_WINDOW);
                glow(319 + c * 40, -101 + r * 40, 16, C_AMB, 90);
            }
        }
    }
    for (int i = 0; i < 2; i++) {
        float lx = i ? 836 : 520;
        if (pw) {
            glow(lx + 13, -90, 50, C_AMB, 90);
            glow(lx + 13, -92, 8, C_WARM, 230);
        }
    }
    // the greenhouse glows from inside (its grow lamps have their own cells)
    glow(680, -50, 60, C_GROW, pw ? 70 : 40);
    glow(680, -40, 34, KC(0x8affa0), pw ? 60 : 30);
    // the signs
    float sx, sy;
    xf(386, -116, &sx, &sy);
    text_world(&KF_LABEL, tr(L_SIGN_COMPANY), sx, (int)sy + 4, C_SIGNT, 255);
    layer(1);
    glow(907, -222, 6, C_RED, sinf(t * 2.5f) > 0 ? 220 : 60);
    glow(1092, -30, 40, KC(0x7ad0ff), (int)(40 + 20 * sinf(t)));
    // the cart waits at the station
    s_sh = 1;
    draw_cart(90, t, false, 0);
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    fg_rocks();
}

// ---------------------------------------------------------------- THE COMPANY OFFICE
static void window_sky(float x0, float y0, float x1, float y1, int key, float plx, float ply, float t, bool town)
{
    float sx0, sy0, sx1, sy1;
    int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1;
    layer(1);
    xf(x0, y0, &sx0, &sy0);
    xf(x1, y1, &sx1, &sy1);
    clip_rect((int)fminf(sx0, sx1), (int)fminf(sy0, sy1), (int)fmaxf(sx0, sx1) + 1, (int)fmaxf(sy0, sy1) + 1);
    sky_bg(key, plx, ply, t);
    layer(0.55f);
    s_sh = 0;
    float r2[8] = {-2000, -40, 3000, -40, 3000, 200, -2000, 200};
    poly(r2, 4, C_MID);
    if (town) {
        // the dark town under the window
        for (int i = 0; i < 6; i++) {
            float x = 120 + i * 40, h = 20 + 25 * hashf(i * 4.1f);
            rect(x, -40 - h, 30, h, C_MINE);
            if (flag(F_POWER) && hashf(i * 2.2f) > 0.4f) {
                rect(x + 10, -32 - h * 0.6f, 6, 6, C_WINDOW);
            }
        }
    }
    s_cx0 = c0;
    s_cy0 = c1;
    s_cx1 = c2;
    s_cy1 = c3;
    layer(1);
}
static void office_back(float t)
{
    window_sky(140, -150, 256, -78, P_OFFICE, 0.3f, 0.2f, t, true);
}
static void office_still(void)
{
    s_sh = 0;
    kc_t wall = KC(0x4a4e66);
    rect(-400, -400, 1500, 250, wall);
    rect(-400, -150, 540, 150, wall);
    rect(256, -150, 844, 150, wall);
    rect(140, -78, 116, 78, wall);
    vis_x();
    for (float x = vstart(-400, 46); x < vend(1100, 46); x += 46) {
        rect(x, -175, 2, 175, KC(0x42465c));
    }
    rect(-400, -180, 1500, 8, KC(0x3a3e52));
    rect(-400, 0, 1500, 120, KC(0x2e3242));
    for (float x = vstart(-400, 34); x < vend(1100, 34) + 20; x += 34) {
        seg(x, 0, x - 16, 100, 0.7f, KC(0x262a38));
    }
    rect(-400, -6, 1500, 6, KC(0x5a5e78));
    // the window frame
    s_sh = 2;
    rect(136, -154, 124, 6, C_IRON);
    rect(136, -82, 124, 6, C_IRON);
    rect(136, -154, 6, 78, C_IRON);
    rect(254, -154, 6, 78, C_IRON);
    s_sh = 0;
    seg(198, -150, 198, -78, 2, C_IRON);
    // the photo of the staff
    s_sh = 2;
    rect(286, -132, 56, 44, KC(0x6a5a48));
    s_sh = 0;
    rect(290, -128, 48, 36, KC(0xc9b48a));
    for (int i = 0; i < 5; i++) {
        float px = 296 + i * 9;
        ell(px, -114 + (i & 1) * 3, 3, 3, KC(0x5a4036));
        rect(px - 3, -110 + (i & 1) * 3, 6, 9, i == 2 ? KC(0x2f7682) : KC(0x6a6488));
    }
    // the desk and the terminal
    s_sh = 3;
    rect(396, -44, 120, 6, KC(0x6a5440));
    s_sh = 0;
    rect(404, -38, 6, 38, KC(0x4a3a2c));
    rect(502, -38, 6, 38, KC(0x4a3a2c));
    s_sh = 2;
    rect(414, -90, 70, 46, KC(0x3a3f52));
    s_sh = 0;
    rect(420, -86, 58, 36, KC(0x0c1a16));
    rect(440, -50, 18, 6, KC(0x3a3f52));
    rect(424, -40, 50, 5, KC(0x2c3040));
    // the filing cabinets
    for (int i = 0; i < 2; i++) {
        s_sh = 3;
        rect(530 + i * 37, -92, 35, 92, KC(0x7a7e92));
        s_sh = 0;
        for (int d = 0; d < 4; d++) {
            rect(533 + i * 37, -88 + d * 22, 29, 19, KC(0x8a8ea4));
            rect(543 + i * 37, -80 + d * 22, 9, 3, KC(0x3a3f52));
        }
    }
    // the hand generator: a box, two dials, the socket of a crank
    s_sh = 3;
    rect(630, -64, 70, 64, KC(0x5a6a4a));
    s_sh = 0;
    rect(636, -58, 58, 20, KC(0x3a4a2e));
    ell(650, -48, 7, 7, KC(0xe8e0c8));
    ell(678, -48, 7, 7, KC(0xe8e0c8));
    ell(665, -18, 10, 10, KC(0x3a3f52));
    ell(665, -18, 4, 4, KC(0x9aa3b8));
    seg(700, -20, 760, -20, 2, KC(0x1b1e28));
    // the lamps of the ceiling
    for (int i = 0; i < 2; i++) {
        float lx = i ? 500 : 220;
        seg(lx, -180, lx, -150, 1, C_IRON);
        float sh2[8] = {lx - 12, -150, lx + 12, -150, lx + 18, -140, lx - 18, -140};
        poly(sh2, 4, KC(0x2c3040));
    }
    // the door
    s_sh = 3;
    rect(14, -112, 62, 112, KC(0x2c3040));
    s_sh = 0;
    rect(22, -104, 46, 104, KC(0x3a3f52));
    ell(62, -54, 3, 3, C_BRASS);
}
static void office_live(float t)
{
    bool pw = flag(F_POWER);
    // the terminal screen
    if (pw) {
        rect(420, -86, 58, 36, KC(0x10302a));
        for (int i = 0; i < 4; i++) {
            float w = 20 + 26 * hashf(i * 3.7f + (flag(F_FILES) ? 5 : 0));
            rect(424, -82 + i * 8, w, 3, KC(0x7affb0));
        }
        if (((int)(t * 2)) & 1) {
            rect(424, -50, 5, 3, KC(0x7affb0));
        }
        glow(449, -68, 34, KC(0x7affb0), 70);
        for (int i = 0; i < 2; i++) {
            float lx = i ? 500 : 220;
            glow(lx, -138, 90, KC(0xffd8a0), 70);
            glow(lx, -140, 10, C_WARM, 230);
        }
        glow(650, -48, 6, KC(0xffe08a), 160);
    }
    // the dials of the generator: the needles move while NOGA turns it
    float nd = s_crank && s_crank_kind ? clampf(s_crank_spd / 4, 0, 1.2f) : pw ? 0.9f : 0;
    for (int i = 0; i < 2; i++) {
        float cx = i ? 678 : 650;
        float a = -2.3f + nd * 2.2f + (i ? 0.2f : 0);
        seg(cx, -48, cx + cosf(a) * 6, -48 + sinf(a) * 6, 0.9f, KC(0x8a2a2a));
    }
    if (flag(F_POWER) || (s_crank && s_crank_kind)) {
        // the crank in its socket
        float a = s_crank && s_crank_kind ? s_crank_ang : 0.6f;
        seg(665, -18, 665 + cosf(a) * 14, -18 + sinf(a) * 14, 3, KC(0x9aa3b8));
        ell(665 + cosf(a) * 14, -18 + sinf(a) * 14, 3, 3, C_STRIPE);
    }
    if (s_crank && s_crank_kind && s_crank_spd > 1) {
        glow(665, -18, 20 + s_crank_spd * 4, KC(0x9ad0ff), 120);
    }
    s_sh = 1;
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    // the dark: before the power, only the lantern of NOGA lights the room
    if (!pw) {
        layer(1);
        float sx, sy;
        xf(s_n.x + s_n.face * 12, -22, &sx, &sy);
        set_pm(PM_ALPHA, KC(0x05070f), 110);
        float p[8] = {0, 0, SW, 0, SW, SH, 0, SH};
        fill_s(p, 4);
        glow_s(sx, sy, 60 * unit(), C_AMB, 60);
    }
    layer(1.15f);
    s_sh = 3;
    rect(-200, 40, 160, 80, KC(0x3a3e52));
    s_sh = 0;
}

// ---------------------------------------------------------------- THE GREENHOUSE DOME
static void green_back(float t)
{
    window_sky(-40, -215, 900, -60, P_GREEN, 0.64f, 0.14f, t, false);
}
static void green_still(void)
{
    s_sh = 0;
    // the ribs of the dome
    for (int k = 0; k < 9; k++) {
        float x = -40 + k * 117.5f;
        seg(x, -60, x + (k < 4 ? 20 : k > 4 ? -20 : 0), -230, 2.2f, KC(0x2c3a40));
    }
    for (int r = 0; r < 3; r++) {
        seg(-400, -100 - r * 46, 1300, -100 - r * 46, 1.4f, KC(0x2c3a40));
    }
    // the low wall, the floor of red brick
    s_sh = 2;
    rect(-400, -60, 1700, 14, KC(0x6a3a30));
    s_sh = 0;
    rect(-400, -46, 1700, 46, KC(0x8a4a3a));
    vis_x();
    for (float x = vstart(-400, 56); x < vend(1300, 56); x += 56) {
        seg(x, -46, x, 0, 0.8f, KC(0x6a3a30));
    }
    seg(-400, -23, 1300, -23, 0.8f, KC(0x6a3a30));
    rect(-400, 0, 1700, 120, KC(0x5a3a2c));
    // the grow lamps
    s_sh = 2;
    rect(180, -196, 330, 8, KC(0x3a3046));
    s_sh = 0;
    for (int i = 0; i < 4; i++) {
        seg(200 + i * 100, -230, 200 + i * 100, -196, 1, C_IRON);
    }
    // the beds and the plants (paper leaves)
    for (int b = 0; b < 3; b++) {
        float bx = 110 + b * 160;
        s_sh = 3;
        rect(bx, -34, 130, 34, KC(0x6a4a32));
        s_sh = 0;
        rect(bx + 4, -38, 122, 6, KC(0x3a2a1e));
        for (int p = 0; p < 4; p++) {
            float px = bx + 18 + p * 31, h = 30 + 40 * hashf(b * 7 + p);
            seg(px, -36, px + 2, -36 - h, 1.5f, C_LEAFD);
            s_sh = 1;
            for (int l = 0; l < 3; l++) {
                float ly = -36 - h * (0.4f + l * 0.25f), d = (l & 1) ? 1 : -1;
                float lf[8] = {px, ly, px + d * 16, ly - 9, px + d * 22, ly - 3, px + d * 10, ly + 2};
                poly(lf, 4, l == 2 ? C_LEAFL : C_LEAF);
            }
            s_sh = 0;
            if (hashf(b * 3 + p * 5) > 0.6f) {
                ell(px + 2, -36 - h, 4, 4, KC(0xff8a6a));
            }
        }
    }
    // a banana plant in a big pot
    s_sh = 3;
    float pot[8] = {30 + 50, 0, 70 + 50, 0, 76 + 50, -30, 24 + 50, -30};
    poly(pot, 4, KC(0xb8643a));
    s_sh = 2;
    for (int l = 0; l < 5; l++) {
        float a = -2.6f + l * 0.5f;
        float lf[8] = {100,
                       -30,
                       100 + cosf(a) * 40,
                       -30 + sinf(a) * 70,
                       100 + cosf(a + 0.2f) * 60,
                       -30 + sinf(a + 0.2f) * 66,
                       100 + cosf(a) * 10,
                       -40};
        poly(lf, 4, l & 1 ? C_LEAFD : C_LEAF);
    }
    s_sh = 0;
    // the stand of the light flower
    s_sh = 3;
    rect(700, -36, 36, 36, KC(0x6a4a32));
    s_sh = 2;
    float fp[8] = {702, -36, 734, -36, 730, -56, 706, -56};
    poly(fp, 4, KC(0xb8643a));
    s_sh = 0;
    // hanging vines from the ribs
    for (int i = 0; i < 5; i++) {
        float x = 60 + i * 190, l = 40 + 50 * hashf(i * 9.1f);
        seg(x, -230, x + 4, -150 - l * 0.4f, 1.2f, C_LEAFD);
        for (int k = 0; k < 4; k++) {
            float yy = -190 + k * 14 - l * 0.2f;
            ell(x + 2 + (k & 1 ? 4 : -4), yy, 4, 2.5f, C_LEAF);
        }
    }
    // the door
    s_sh = 3;
    rect(10, -112, 62, 112, KC(0x2c3a40));
    s_sh = 0;
    rect(18, -104, 46, 104, KC(0x3a4a52));
    ell(58, -54, 3, 3, C_BRASS);
}
static void green_live(float t)
{
    // the grow lamps
    bool pw = flag(F_POWER);
    for (int i = 0; i < 3; i++) {
        float x = 235 + i * 110;
        beam(x, -188, x, -40, 8, 40, C_GROW, pw ? 46 : 26);
        glow(x, -190, 12, C_GROW, 200);
    }
    // the light flower: its head turns to the nearest light (the lantern of NOGA)
    float hx = 718, hy = -122;
    float tx = s_n.x + s_n.face * 12 - hx, ty = -22 - hy;
    float want = atan2f(tx, -ty);
    want = clampf(want, -1.0f, 1.0f);
    s_flower_a += (want - s_flower_a) * 0.06f;
    float stem[10];
    for (int i = 0; i < 5; i++) {
        float u = i / 4.0f;
        stem[i * 2] = 718 + sinf(s_flower_a) * 40 * u * u;
        stem[i * 2 + 1] = -56 - 66 * u;
    }
    pline(stem, 5, 2.4f, C_LEAFD);
    float fx = stem[8], fy = stem[9];
    s_sh = 1;
    float lf1[8] = {718, -76, 700, -88, 694, -82, 712, -72};
    poly(lf1, 4, C_LEAF);
    float lf2[8] = {720, -92, 740, -102, 744, -96, 724, -88};
    poly(lf2, 4, C_LEAFL);
    for (int i = 0; i < 8; i++) {
        float a = s_flower_a - PI_F / 2 + i * PI_F / 4;
        ell(fx + cosf(a) * 9, fy + sinf(a) * 9, 5, 5, KC(0xfff0a0));
    }
    s_sh = 0;
    ell(fx, fy, 6.5f, 6.5f, KC(0xffb84d));
    glow(fx, fy, 30 + 6 * sinf(t * 2), KC(0xfff0a0), 140);
    // AVSHALOM and SHTILA
    s_sh = 1;
    int tf = ((int)(s_t / 40)) & 1 ? -1 : 1;
    draw_tortoise(s_tort_x, tf, t);
    draw_shtila(s_shtila_x, t, s_shtila_talk > 0);
    shtila_glow(s_shtila_x, t);
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    // the pollen in the light
    for (int i = 0; i < 8; i++) {
        float u = hashf(i * 3.3f), v = hashf(i * 7.7f);
        glow(120 + u * 600 + sinf(t * 0.4f + i) * 10, -180 + fmodf(v * 160 + t * 6 * (0.4f + u), 160), 2, KC(0xfff0a0),
             150);
    }
    layer(1.15f);
    s_sh = 3;
    for (int l = 0; l < 4; l++) {
        float a = -2.4f + l * 0.4f;
        float lf[8] = {820,
                       60,
                       820 + cosf(a) * 70,
                       60 + sinf(a) * 120,
                       820 + cosf(a + 0.25f) * 90,
                       60 + sinf(a + 0.25f) * 110,
                       820 + cosf(a) * 20,
                       50};
        poly(lf, 4, l & 1 ? C_LEAFD : C_LEAF);
    }
    s_sh = 0;
}

// ---------------------------------------------------------------- THE ICE CAVES
static void icicles_s(float x0, float x1, float y, float maxl, float seed, float st)
{
    vis_x();
    float hw = st * 0.38f;
    for (float x = vstart(x0, st); x < vend(x1, st); x += st) {
        float l = maxl * (0.3f + 0.7f * hashf(x * 0.13f + seed));
        float ic[6] = {x - hw, y, x + hw, y, x + 1, y + l};
        poly(ic, 3, hashf(x * 0.7f + seed) > 0.5f ? C_ICE : KC(0x7ab8d8));
    }
}
static void icicles(float x0, float x1, float y, float maxl, float seed)
{
    icicles_s(x0, x1, y, maxl, seed, 13);
}
static void caves_still(void)
{
    s_sh = 0;
    rect(-400, -400, 1600, 520, C_ICEB);
    // the layers of the walls
    vis_x();
    float w1[40];
    for (int i = 0; i < 20; i++) {
        float x = -400 + i * 90.0f;
        w1[i * 2] = x;
        w1[i * 2 + 1] = -200 + 40 * hashf(i * 1.9f);
    }
    s_sh = 4;
    for (int i = 0; i < 19; i++) {
        float p[8] = {w1[i * 2], -400, w1[i * 2 + 2], -400, w1[i * 2 + 2], w1[i * 2 + 3], w1[i * 2], w1[i * 2 + 1]};
        poly(p, 4, C_ICED);
    }
    s_sh = 0;
    icicles(-400, 1200, -175, 42, 1);
    // the exit: the night of the town in an arch
    float ex[16];
    for (int i = 0; i <= 7; i++) {
        float a = PI_F + i / 7.0f * PI_F;
        ex[i * 2] = 41 + cosf(a) * 34;
        ex[i * 2 + 1] = -66 + sinf(a) * 38;
    }
    float door[20] = {7, 0, 7, -66};
    for (int i = 0; i < 7; i++) {
        door[4 + i * 2] = ex[i * 2 + 2];
        door[5 + i * 2] = ex[i * 2 + 3];
    }
    poly(door, 9, C_SKY1);
    rect(7, -40, 68, 40, C_GROUND);
    // the floor of ice
    s_sh = 2;
    rect(-400, -4, 1600, 124, KC(0x2a4060));
    s_sh = 0;
    for (int i = 0; i < 12; i++) {
        float x = -100 + i * 80;
        float c[8] = {x, 10, x + 20, 26, x + 6, 44, x + 30, 70};
        pline(c, 4, 0.8f, KC(0x4a6a8a));
    }
    // the old drill, frozen
    s_sh = 3;
    rect(336, -52, 80, 40, KC(0xc89a2a));
    s_sh = 0;
    rect(350, -64, 30, 12, KC(0xa87a1a));
    float bit[6] = {416, -44, 446, -32, 416, -20};
    poly(bit, 3, KC(0x9aa3b8));
    ell(352, -8, 10, 10, C_IRON);
    ell(400, -8, 10, 10, C_IRON);
    s_sh = 1;
    float ice1[10] = {326, -4, 336, -40, 360, -60, 372, -30, 380, -4};
    poly_a(ice1, 5, C_ICE, 140);
    s_sh = 0;
    // the rails into the dark
    seg(80, 14, 640, 14, 1.4f, C_RAIL);
    seg(80, 20, 640, 20, 1.4f, C_RAIL);
    // the fork: three tunnels
    for (int k = 0; k < 3; k++) {
        float cx = 545 + k * 80;
        float a2[16];
        for (int i = 0; i <= 7; i++) {
            float a = PI_F + i / 7.0f * PI_F;
            a2[i * 2] = cx + cosf(a) * 30;
            a2[i * 2 + 1] = -60 + sinf(a) * 46;
        }
        float m[20] = {cx - 30, 0, cx - 30, -60};
        for (int i = 0; i < 7; i++) {
            m[4 + i * 2] = a2[i * 2 + 2];
            m[5 + i * 2] = a2[i * 2 + 3];
        }
        s_sh = 2;
        poly(m, 9, KC(0x04060c));
        s_sh = 0;
        pline(a2, 8, 3, C_ICE);
        icicles(cx - 26, cx + 26, -100, 12, k * 3.0f);
    }
}
static void caves_live(float t)
{
    glow(41, -60, 40, KC(0x6a8ad8), 60);
    // the glints of the ice near the lantern
    for (int i = 0; i < 16; i++) {
        float x = -50 + hashf(i * 2.7f) * 760, y = -170 + hashf(i * 5.1f) * 160;
        float d = fabsf(x - s_n.x);
        if (d > 180) {
            continue;
        }
        float tw = 0.5f + 0.5f * sinf(t * (2 + hashf(i)) + i);
        glow(x, y, 3, C_WHITE, (int)(200 * tw * (1 - d / 180)));
    }
    // the light flower points to the right tunnel (when NOGA has it)
    if (has(IT_FLOWER) && fabsf(s_n.x - 610) < 160) {
        glow(705, -60, 26, KC(0xfff0a0), (int)(60 + 40 * sinf(t * 3)));
    }
    s_sh = 1;
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    // the lantern in the cold dark
    layer(1);
    float sx, sy;
    xf(s_n.x + s_n.face * 12, -22, &sx, &sy);
    glow_s(sx, sy, 70 * unit(), C_AMB, 60);
    // the breath of NOGA in the cold
    float u = fmodf(t * 0.5f, 1);
    if (u < 0.5f && !s_hide_noga) {
        layer(1);
        ell_a(s_n.x + s_n.face * (16 + u * 20), -46 - u * 10, 3 + u * 10, 2 + u * 6, C_WHITE, (int)(90 * (1 - u * 2)));
    }
    layer(1.2f);
    s_sh = 3;
    icicles_s(-400, 1400, -240, 80, 9, 34);
    s_sh = 0;
}

// ---------------------------------------------------------------- THE DEEP HALL (the orbit chart)
static void deep_still(void)
{
    s_sh = 0;
    rect(-400, -400, 1600, 520, C_ICEB);
    s_sh = 4;
    float back[16] = {-400, -400, 1300, -400, 1300, -210, 900, -230, 600, -200, 300, -226, 0, -200, -400, -214};
    poly(back, 8, C_ICED);
    s_sh = 0;
    icicles(-400, 1300, -200, 50, 4);
    // the slab of clear ice with the chart
    s_sh = 3;
    float slab[10] = {466, -6, 470, -176, 620, -186, 774, -170, 778, -6};
    poly(slab, 5, KC(0x3a6488));
    s_sh = 0;
    float sl2[8] = {480, -12, 484, -168, 760, -162, 764, -12};
    poly(sl2, 4, KC(0x203858));
    // the exit
    float ex[16];
    for (int i = 0; i <= 7; i++) {
        float a = PI_F + i / 7.0f * PI_F;
        ex[i * 2] = 41 + cosf(a) * 34;
        ex[i * 2 + 1] = -66 + sinf(a) * 38;
    }
    float door[20] = {7, 0, 7, -66};
    for (int i = 0; i < 7; i++) {
        door[4 + i * 2] = ex[i * 2 + 2];
        door[5 + i * 2] = ex[i * 2 + 3];
    }
    poly(door, 9, KC(0x04060c));
    // the frozen lake
    s_sh = 2;
    rect(-400, -4, 1600, 124, KC(0x2a4060));
    s_sh = 0;
    ell(310, 8, 150, 12, KC(0x5a8ab0));
    ell(310, 8, 130, 9, KC(0x7ab0d0));
    for (int i = 0; i < 5; i++) {
        seg(200 + i * 50, 4, 230 + i * 50, 12, 0.8f, C_WHITE);
    }
}
static void deep_live(float t)
{
    // the orbit chart: lines of light in the ice (old phosphor ink)
    kc_t ink = KC(0x7affe0);
    float pulse = 0.75f + 0.25f * sinf(t * 1.3f);
    float cx = 560, cy = -92;
    ell_a(cx, cy, 22, 22, ink, (int)(90 * pulse));  // the giant
    float ring[34];
    for (int i = 0; i <= 16; i++) {
        float a = i * 2 * PI_F / 16;
        ring[i * 2] = cx + cosf(a) * 34;
        ring[i * 2 + 1] = cy + sinf(a) * 9;
    }
    pline(ring, 17, 1, ink);
    float sela[34];
    for (int i = 0; i <= 16; i++) {
        float a = i * 2 * PI_F / 16;
        sela[i * 2] = cx + cosf(a) * 50;
        sela[i * 2 + 1] = cy + sinf(a) * 44;
    }
    pline(sela, 17, 1, ink);
    float sa = t * 0.5f;
    ell(cx + cosf(sa) * 50, cy + sinf(sa) * 44, 3.5f, 3.5f, ink);
    // the long ellipse of the ALBATROSS (40 years)
    float alb[50];
    for (int i = 0; i <= 24; i++) {
        float a = i * 2 * PI_F / 24;
        alb[i * 2] = cx + 92 + cosf(a) * 140;
        alb[i * 2 + 1] = cy + sinf(a) * 52;
    }
    pline(alb, 25, 1.4f, KC(0xffd8a0));
    for (int i = 0; i < 24; i += 2) {
        float a = i * 2 * PI_F / 24;
        ell(cx + 92 + cosf(a) * 140, cy + sinf(a) * 52, 1.4f, 1.4f, KC(0xffd8a0));
    }
    // the meeting point: tomorrow night
    float mx = cx + 92 - 140 * 0.98f, my = cy + 10;
    glow(mx, my, 14 + 4 * sinf(t * 4), KC(0xffd8a0), 200);
    glow(cx, cy, 30, ink, (int)(50 * pulse));
    glow(620, -100, 140, ink, (int)(28 * pulse));
    if (flag(F_NIGHT2) || s_shot == SH_CHART) {
        float sx, sy;
        xf(mx, my - 20, &sx, &sy);
        text_world(&KF_LABEL, tr(L_CHART_MARK), sx, (int)sy, KC(0xffe8c0), 255);
        layer(1);
    }
    // the reflection in the lake
    glow(560, 8, 60, ink, (int)(30 * pulse));
    s_sh = 1;
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    layer(1);
    float sx, sy;
    xf(s_n.x + s_n.face * 12, -22, &sx, &sy);
    glow_s(sx, sy, 70 * unit(), C_AMB, 60);
    layer(1.2f);
    s_sh = 3;
    icicles_s(-400, 1400, -250, 80, 13, 34);
    s_sh = 0;
}
