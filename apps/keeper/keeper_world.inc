// KEEPER: the world (included in app_keeper.c). The places, the people, the things and what they do.
// Night 1 is in this file; the story of nights 2 and 3 is in keeper_story23.inc, their places in
// keeper_art2.inc and keeper_art3.inc, and the special modes (the cart ride, the flight, the guide, the
// dawn) in keeper_modes.inc. World units: the floor is y = 0, up is negative; NOGA is about 60 units tall.

// the hooks of nights 2 and 3 (keeper_story23.inc, keeper_modes.inc)
static int night(void);
static bool pip_here(void);
static int look23(int h);
static int goal23(void);
static int hint23(void);
static int act23(int verb, int h);
static bool use23(int it, int h);
static bool code23(int i);
static void ev23(int e);
static int hot_verb(int h);
static void hot_dest(int h, int *to, float *x);
static bool hot_on23(int h, bool *on);
static bool speaker_pos(int who, float *x, float *y);
static void back23(float t);
static bool still23(int p);
static bool live23(float t);
static void rim_extra(float t);
static bool s_guide, s_dawn_on, s_dawn_sky;

// ---------------------------------------------------------------- the places
#if K_TAB5
#define SP_OUT 1.72f  // (the Tab5: the scene at about 2 times the zoom of the CoreS3)
#define SP_IN  2.0f
#elif K_BAR
#define SP_OUT 0.82f
#define SP_IN  0.95f
#elif K_RND
#define SP_OUT 1.05f  // (the round frame: NOGA about as tall in the circle as on the CoreS3 frame)
#define SP_IN  1.32f  // (a room shows no more than its 175 units above the floor)
#else
#define SP_OUT 0.9f
#define SP_IN  1.0f
#endif
static const place_t PLACES[P_N] = {
        [P_RIM] = {-120, 1060, 40, 800, SP_OUT, -700, 0.80f, 0.20f, L_P_RIM},
        [P_ROOM] = {-10, 800, 40, 650, SP_IN, -175, -1, 0, L_P_ROOM},
        [P_SHOP] = {-80, 760, 40, 600, SP_IN, -175, -1, 0, L_P_SHOP},
        [P_LAMP] = {-70, 760, 60, 600, SP_IN, -205, -1, 0, L_P_LAMP},
        [P_DOCK] = {-80, 1130, 60, 960, SP_OUT, -700, 0.30f, 0.22f, L_P_DOCK},
        [P_CART] = {-400, 3600, -400, 3600, SP_OUT, -900, 0.62f, 0.16f, L_P_CART},
        [P_TOWN] = {-80, 1260, 50, 1170, SP_OUT, -700, 0.70f, 0.18f, L_P_TOWN},
        [P_OFFICE] = {-20, 900, 40, 700, SP_IN, -175, -1, 0, L_P_OFFICE},
        [P_GREEN] = {-40, 900, 40, 840, SP_IN, -215, -1, 0, L_P_GREEN},
        [P_CAVES] = {-60, 880, 40, 690, SP_IN, -190, -1, 0, L_P_CAVES},
        [P_DEEP] = {-60, 940, 40, 760, SP_IN, -215, -1, 0, L_P_DEEP},
        [P_RING] = {-9000, 9000, 0, 0, SP_OUT, -9000, 0.5f, 0.4f, L_P_RING},
        [P_SHIP] = {-60, 830, 70, 660, SP_IN, -175, -1, 0, L_P_SHIP},
};
static const float ARRIVE_X[P_N] = {300, 560, 120, 180, 860, 0, 130, 60, 60, 60, 60, 0, 120};
typedef struct {
    float wx, wy, wide, fx, fy, fz;
} shot_t;
static const shot_t SHOTS[P_N] = {
        [P_RIM] = {430, -110, 0.5f, 360, -110, 0.75f}, [P_ROOM] = {350, -70, 0.75f, 440, -90, 1.5f},
        [P_SHOP] = {320, -70, 0.75f, 300, -60, 1.5f},  [P_LAMP] = {320, -90, 0.75f, 320, -90, 1.4f},
        [P_DOCK] = {500, -100, 0.55f, 760, -40, 1.0f}, [P_CART] = {0, -100, 0.6f, 0, -40, 1.0f},
        [P_TOWN] = {640, -110, 0.5f, 690, -60, 1.0f},  [P_OFFICE] = {380, -80, 0.75f, 450, -70, 1.5f},
        [P_GREEN] = {450, -100, 0.7f, 710, -80, 1.4f}, [P_CAVES] = {380, -90, 0.75f, 620, -60, 1.3f},
        [P_DEEP] = {420, -100, 0.7f, 620, -110, 1.1f}, [P_RING] = {0, 0, 1, 0, 0, 1},
        [P_SHIP] = {360, -80, 0.75f, 360, -70, 1.4f},
};
#define OREN_X 540.0f
#define TX     380.0f  // the lighthouse
// the scripted shots (SH_*): the camera point and the zoom (times the play zoom)
static const float SHOTDEF[SH_N][3] = {{380, -110, 0.55f}, {470, -125, 0.5f},
                                       {760, -170, 0.5f},  {650, -60, 1.35f},  // SH_GEN: the generator of the office
                                       {620, -105, 1.05f},   // SH_CHART: the orbit chart in the deep hall
                                       {470, -330, 0.4f},    // SH_GUIDE: the sky above the lighthouse
                                       {720, -120, 0.62f},   // SH_LAND: the pad at dawn
                                       {560, -230, 0.45f}};  // SH_LIFT: the sky over the dock

// ---------------------------------------------------------------- the things
static const hot_t HOTS[H_N] = {
        [H_TDOOR] = {H_TDOOR, P_RIM, 362, -40, 36, 40, 380, V_GO, P_LAMP, 110, L_H_TDOOR},
        [H_HOUSE] = {H_HOUSE, P_RIM, 452, -46, 44, 46, 474, V_GO, P_ROOM, 600, L_H_HOUSE},
        [H_SHED] = {H_SHED, P_RIM, 562, -50, 66, 50, 594, V_GO, P_SHOP, 90, L_H_SHED},
        [H_TODOCK] = {H_TODOCK, P_RIM, 34, -64, 64, 64, 60, V_GO, P_DOCK, 900, L_H_TODOCK},
        [H_CART] = {H_CART, P_RIM, 700, -32, 70, 40, 690, V_LOOK, -1, 0, L_H_CART},
        [H_DISH] = {H_DISH, P_RIM, 505, -104, 42, 32, 500, V_LOOK, -1, 0, L_H_DISH},
        [H_RDOOR] = {H_RDOOR, P_ROOM, 622, -112, 60, 112, 640, V_GO, P_RIM, 474, L_H_DOOR},
        [H_PLAYER] = {H_PLAYER, P_ROOM, 258, -64, 56, 26, 290, V_USE, -1, 0, L_H_PLAYER},
        [H_PHOTO] = {H_PHOTO, P_ROOM, 266, -124, 44, 40, 290, V_LOOK, -1, 0, L_H_PHOTO},
        [H_CLOCK] = {H_CLOCK, P_ROOM, 364, -136, 36, 36, 380, V_LOOK, -1, 0, L_H_CLOCK},
        [H_BED] = {H_BED, P_ROOM, 50, -48, 140, 48, 200, V_LOOK, -1, 0, L_H_BED},
        [H_WINDOW] = {H_WINDOW, P_ROOM, 408, -127, 64, 64, 440, V_LOOK, -1, 0, L_H_WINDOW},
        [H_KETTLE] = {H_KETTLE, P_ROOM, 500, -74, 44, 28, 520, V_TAKE, -1, 0, L_H_KETTLE},
        [H_TAPES] = {H_TAPES, P_ROOM, 556, -112, 58, 34, 585, V_TAKE, -1, 0, L_H_TAPES},
        [H_SDOOR] = {H_SDOOR, P_SHOP, 14, -112, 62, 112, 50, V_GO, P_RIM, 594, L_H_DOOR},
        [H_BENCH] = {H_BENCH, P_SHOP, 220, -54, 160, 54, 300, V_LOOK, -1, 0, L_H_BENCH},
        [H_SHELF] = {H_SHELF, P_SHOP, 428, -104, 74, 30, 465, V_LOOK, -1, 0, L_H_SHELF},
        [H_CRANK] = {H_CRANK, P_SHOP, 518, -124, 46, 64, 540, V_TAKE, -1, 0, L_H_CRANK},
        [H_PARTS] = {H_PARTS, P_SHOP, 98, -44, 74, 44, 140, V_LOOK, -1, 0, L_H_PARTS},
        [H_WRENCH] = {H_WRENCH, P_SHOP, 296, -76, 44, 28, 318, V_TAKE, -1, 0, L_H_WRENCH},
        [H_STAIRS] = {H_STAIRS, P_LAMP, 28, -54, 76, 60, 70, V_GO, P_RIM, 380, L_H_STAIRS},
        [H_LENS] = {H_LENS, P_LAMP, 276, -152, 88, 116, 250, V_USE, -1, 0, L_H_LENS},
        [H_PRISM] = {H_PRISM, P_LAMP, 312, -84, 36, 30, 262, V_USE, -1, 0, L_H_PRISM},
        [H_LOGBOOK] = {H_LOGBOOK, P_LAMP, 520, -72, 44, 34, 516, V_LOOK, -1, 0, L_H_LOGBOOK},
        [H_MOTOR] = {H_MOTOR, P_LAMP, 290, -36, 60, 36, 262, V_USE, -1, 0, L_H_MOTOR},
        [H_VIEW] = {H_VIEW, P_LAMP, 430, -168, 100, 90, 470, V_LOOK, -1, 0, L_H_VIEW},
        [H_TORIM] = {H_TORIM, P_DOCK, 918, -66, 76, 66, 950, V_GO, P_RIM, 70, L_H_TORIM},
        [H_OREN] = {H_OREN, P_DOCK, 520, -76, 42, 76, 500, V_TALK, -1, 0, L_H_OREN},
        [H_CRATES] = {H_CRATES, P_DOCK, 418, -64, 84, 64, 470, V_LOOK, -1, 0, L_H_CRATES},
        [H_OFFICE] = {H_OFFICE, P_DOCK, 228, -84, 134, 84, 300, V_LOOK, -1, 0, L_H_OFFICE},
        [H_PAD] = {H_PAD, P_DOCK, 660, -22, 200, 34, 760, V_LOOK, -1, 0, L_H_PAD},
        [H_BOARD] = {H_BOARD, P_DOCK, 138, -116, 64, 70, 170, V_LOOK, -1, 0, L_H_BOARD},
        // the mine town
        [H_STATION] = {H_STATION, P_TOWN, 30, -56, 130, 56, 110, V_GO, P_RIM, 690, L_H_STATION},
        [H_NOTICE] = {H_NOTICE, P_TOWN, 212, -100, 60, 54, 240, V_LOOK, -1, 0, L_H_NOTICE},
        [H_ODOOR] = {H_ODOOR, P_TOWN, 356, -50, 44, 50, 378, V_GO, P_OFFICE, 60, L_H_ODOOR},
        [H_GDOOR] = {H_GDOOR, P_TOWN, 656, -48, 48, 48, 680, V_GO, P_GREEN, 60, L_H_GDOOR},
        [H_HEADFRAME] = {H_HEADFRAME, P_TOWN, 872, -210, 70, 150, 905, V_LOOK, -1, 0, L_H_HEADFRAME},
        [H_MINE] = {H_MINE, P_TOWN, 1050, -72, 84, 72, 1092, V_GO, P_CAVES, 60, L_H_MINE},
        // the company office
        [H_OEXIT] = {H_OEXIT, P_OFFICE, 14, -112, 62, 112, 50, V_GO, P_TOWN, 378, L_H_DOOR},
        [H_OWINDOW] = {H_OWINDOW, P_OFFICE, 140, -150, 116, 72, 200, V_LOOK, -1, 0, L_H_WINDOW},
        [H_STAFF] = {H_STAFF, P_OFFICE, 286, -132, 56, 44, 314, V_LOOK, -1, 0, L_H_STAFF},
        [H_TERMINAL] = {H_TERMINAL, P_OFFICE, 414, -90, 70, 50, 448, V_USE, -1, 0, L_H_TERMINAL},
        [H_CABINET] = {H_CABINET, P_OFFICE, 530, -92, 72, 92, 566, V_LOOK, -1, 0, L_H_CABINET},
        [H_GENERATOR] = {H_GENERATOR, P_OFFICE, 630, -70, 70, 70, 612, V_USE, -1, 0, L_H_GENERATOR},
        // the greenhouse
        [H_GEXIT] = {H_GEXIT, P_GREEN, 10, -112, 62, 112, 46, V_GO, P_TOWN, 680, L_H_DOOR},
        [H_GLAMPS] = {H_GLAMPS, P_GREEN, 180, -200, 330, 34, 340, V_LOOK, -1, 0, L_H_GLAMPS},
        [H_TORTOISE] = {H_TORTOISE, P_GREEN, 0, 0, 0, 0, -1, V_LOOK, -1, 0, L_H_TORTOISE},
        [H_SHTILA] = {H_SHTILA, P_GREEN, 586, -92, 44, 92, 556, V_TALK, -1, 0, L_H_SHTILA},
        [H_FLOWER] = {H_FLOWER, P_GREEN, 690, -128, 56, 128, 668, V_LOOK, -1, 0, L_H_FLOWER},
        // the ice caves
        [H_CEXIT] = {H_CEXIT, P_CAVES, 6, -104, 70, 104, 48, V_GO, P_TOWN, 1092, L_H_TOTOWN},
        [H_ICE] = {H_ICE, P_CAVES, 190, -178, 150, 64, 265, V_LOOK, -1, 0, L_H_ICE},
        [H_DRILL] = {H_DRILL, P_CAVES, 330, -62, 110, 62, 385, V_LOOK, -1, 0, L_H_DRILL},
        [H_FORK] = {H_FORK, P_CAVES, 500, -116, 250, 116, 610, V_USE, -1, 0, L_H_FORK},
        // the deep hall
        [H_DEXIT] = {H_DEXIT, P_DEEP, 6, -104, 70, 104, 48, V_GO, P_CAVES, 610, L_H_TOCAVES},
        [H_LAKE] = {H_LAKE, P_DEEP, 170, -14, 280, 28, 310, V_LOOK, -1, 0, L_H_LAKE},
        [H_CHART] = {H_CHART, P_DEEP, 470, -178, 300, 150, 600, V_LOOK, -1, 0, L_H_CHART},
        // the ALBATROSS (PIP is the hero here)
        [H_SWINDOW] = {H_SWINDOW, P_SHIP, 70, -146, 80, 76, 110, V_LOOK, -1, 0, L_H_SWINDOW},
        [H_SHIPLOG] = {H_SHIPLOG, P_SHIP, 190, -88, 50, 36, 214, V_USE, -1, 0, L_H_SHIPLOG},
        [H_POD] = {H_POD, P_SHIP, 290, -126, 136, 126, 358, V_LOOK, -1, 0, L_H_POD},
        [H_CONSOLE] = {H_CONSOLE, P_SHIP, 470, -86, 96, 56, 516, V_USE, -1, 0, L_H_CONSOLE},
        [H_BEACON] = {H_BEACON, P_SHIP, 590, -160, 60, 70, 616, V_USE, -1, 0, L_H_BEACON},
        [H_PIP] = {H_PIP, 255, 0, 0, 0, 0, -1, V_TALK, -1, 0, L_H_PIP},
};

// ---------------------------------------------------------------- the state of the story
static bool pip_awake(void)
{
    return s_title || flag(F_PIP);
}
static bool storm_on(void)
{
    return flag(F_STORM) && !flag(F_NIGHT1);
}
// the lamp: 0 dark, 1 on and turning, 2 lit but stopped (the storm), 3 turned by the crank
static int lamp_mode(void)
{
    if (s_title || !flag(F_OPENED) || flag(F_NIGHT1)) {
        return 1;
    }
    if (s_crank && !s_crank_kind) {
        return 3;
    }
    if (flag(F_STORM)) {
        return 2;
    }
    return flag(F_CODE) ? 1 : 0;
}
static float lamp_rot(float t)
{
    int m = lamp_mode();
    if (m == 3) {
        return s_crank_ang * 0.5f;
    }
    if (m == 2) {
        return 2.2f;
    }
    return t * 2 * PI_F / 16;
}
static bool hot_on(int h)
{
    bool on;
    if (hot_on23(h, &on)) {
        return on;
    }
    if (h == H_PIP) {
        return !s_title && pip_here() && !s_hide_noga;
    }
    if (HOTS[h].place != s_place) {
        return false;
    }
    if (h == H_WRENCH) {
        return !flag(F_WRENCH);
    }
    if (h == H_CRANK) {
        return !flag(F_CRANK);
    }
    return true;
}
static float s_tort_x = 300;  // AVSHALOM walks (very slowly)
static void hot_box(int h, float *x, float *y, float *w, float *hh)
{
    if (h == H_PIP) {
        *x = s_pipx - 13;
        *y = s_pipy - 15;
        *w = 26;
        *hh = 28;
        return;
    }
    if (h == H_TORTOISE) {
        *x = s_tort_x - 30;
        *y = -30;
        *w = 60;
        *hh = 30;
        return;
    }
    const hot_t *t = &HOTS[h];
    *x = t->x;
    *y = t->y;
    *w = t->w;
    *hh = t->h;
}
static float hot_cx(int h)
{
    float x, y, w, hh;
    hot_box(h, &x, &y, &w, &hh);
    return x + w / 2;
}
static void player_pos(float *x, float *y)
{
    *x = 286;
    *y = -52;
}
// the goal in the KEEPER'S LOG
static int goal_line(void)
{
    if (flag(F_NIGHT1)) {
        return goal23();
    }
    if (flag(F_STORM)) {
        return L_G5;
    }
    if (flag(F_PRISM_IN)) {
        return L_G4;
    }
    if (flag(F_TEA_GIVEN)) {
        return L_G3;
    }
    if (flag(F_LOGREAD) || flag(F_ASKED)) {
        return L_G2;
    }
    return L_G1;
}

static int look_line(int h)
{
    int l23 = look23(h);
    if (l23 >= 0) {
        return l23;
    }
    switch (h) {
    case H_TDOOR:
        return L_K_TDOOR;
    case H_HOUSE:
        return L_K_HOUSE;
    case H_SHED:
        return L_K_SHED;
    case H_TODOCK:
        return L_K_TODOCK;
    case H_CART:
        return L_K_CART;
    case H_DISH:
        return L_K_DISH;
    case H_RDOOR:
    case H_SDOOR:
        return L_K_RDOOR;
    case H_PLAYER:
        return L_K_PLAYER;
    case H_PHOTO:
        return L_K_PHOTO;
    case H_CLOCK:
        return flag(F_CELL) ? L_K_CLOCK2 : L_K_CLOCK1;
    case H_BED:
        return L_K_BED;
    case H_WINDOW:
        return L_K_WINDOW;
    case H_KETTLE:
        return flag(F_TEA) ? L_K_KETTLE2 : L_K_KETTLE;
    case H_TAPES:
        return flag(F_TAPE) ? L_K_TAPES2 : L_K_TAPES;
    case H_BENCH:
        return L_K_BENCH;
    case H_SHELF:
        return pip_awake() ? L_K_SHELF : L_K_SHELF0;
    case H_CRANK:
        return L_K_CRANK;
    case H_PARTS:
        return L_K_PARTS;
    case H_WRENCH:
        return L_K_WRENCH;
    case H_STAIRS:
        return L_K_STAIRS;
    case H_LENS:
        return lamp_mode() == 0 ? L_K_LENS0 : L_K_LENS;
    case H_PRISM:
        return !flag(F_OPENED) ? L_K_PRISM : flag(F_PRISM_IN) ? L_K_PRISM2 : flag(F_OLDOUT) ? L_K_PRISM1 : L_K_PRISM0;
    case H_LOGBOOK:
        return flag(F_OPENED) ? L_K_LOGBOOK2 : L_K_LOGBOOK;
    case H_MOTOR:
        return lamp_mode() == 2 ? L_STORM2 : L_K_MOTOR;
    case H_VIEW:
        return L_K_VIEW;
    case H_TORIM:
        return L_K_TORIM;
    case H_OREN:
        return L_K_OREN;
    case H_CRATES:
        return flag(F_TEA_GIVEN) ? L_K_CRATES2 : L_K_CRATES;
    case H_OFFICE:
        return L_K_OFFICE;
    case H_PAD:
        return L_K_PAD;
    case H_BOARD:
        return L_K_BOARD;
    default:
        return L_K_PIP;
    }
}
static int item_look(int it)
{
    static const uint16_t L[IT_N] = {L_K_TAPE,   L_K_WRENCHI, L_K_CELLI,   L_K_TEAI,    L_K_PRISMI,
                                     L_K_CRANKI, L_K_KEYI,    L_K_FLOWERI, L_K_BIGCELLI};
    return L[it];
}
static bool has(int it)
{
    return (s_inv >> it) & 1;
}
static void flag_op(uint64_t f)
{
    if (f & 0xFFFFFFFFu) {
        op(OP_FLAG, (int16_t)(uint16_t)(f & 0xFFFF), (int16_t)(uint16_t)((f >> 16) & 0xFFFF));
    }
    if (f >> 32) {
        op(OP_FLAGH, (int16_t)(uint16_t)((f >> 32) & 0xFFFF), (int16_t)(uint16_t)(f >> 48));
    }
}

static void play_tape(void)
{
    sfx_tone(220, 200, 120, W_NOISE, 25);
    say(W_AVRAM, L_AV1);
    say(W_AVRAM, L_AV2);
    say(W_NOGA, L_AV3);
    flag_op(F_HEARD);
}
static void talk_oren(void)
{
    if (!flag(F_OREN)) {
        say(W_OREN, L_OR1);
        say(W_NOGA, L_OR2);
        say(W_OREN, L_OR3);
        say(W_NOGA, L_OR4);
        say(W_OREN, L_OR5);
        flag_op(F_OREN);
    }
    if (flag(F_OPENED) && !flag(F_TEA_GIVEN)) {
        if (!flag(F_ASKED)) {
            say(W_NOGA, L_OR7);
            say(W_OREN, L_OR8);
            say(W_OREN, L_OR9);
            flag_op(F_ASKED);
        } else {
            say(W_OREN, L_OR10);
        }
    } else if (flag(F_OREN)) {
        say(W_OREN, L_OR6);
    }
}
// the next step, as NOGA thinks it (PIP's hint, and the help after a wrong item)
static int hint_line(void)
{
    int l = L_PIP2;
    if (flag(F_NIGHT1)) {
        return hint23();
    } else if (flag(F_STORM)) {
        l = has(IT_CRANK) ? L_HT_TURN : L_HT_CRANK;
    } else if (flag(F_PRISM_IN)) {
        l = L_HT_CODE;
    } else if (flag(F_OLDOUT)) {
        l = L_HT_IN;
    } else if (flag(F_TEA_GIVEN)) {
        l = L_HT_OUT;
    } else if (flag(F_TEA)) {
        l = L_HT_GIVE;
    } else if (flag(F_ASKED)) {
        l = L_HT_TEA;
    } else if (flag(F_LOGREAD)) {
        l = L_G2;
    } else if (flag(F_OPENED)) {
        l = L_HT_LOG;
    }
    return l;
}
static void pip_hint(void)
{
    say(W_PIP, L_PIP1);
    say(W_NOGA, hint_line());
}
// the repair of the lens: the wrench takes the cracked prism out, the spare prism goes in; NOGA says
// what is missing
static void repair(void)
{
    bool out = flag(F_OLDOUT);
    if (!out) {
        if (!has(IT_WRENCH)) {
            say(W_NOGA, L_BOLTED2);
            return;
        }
        sfx_tone(600, 300, 120, W_SQUARE, 30);
        flag_op(F_OLDOUT);
        say(W_NOGA, L_OLDOUT);
    }
    if (has(IT_PRISM)) {
        op(OP_TAKE, IT_PRISM, 0);
        flag_op(F_PRISM_IN);
        op(OP_EVENT, EV_SFX_UP, 0);
        say(W_NOGA, L_PRISMIN);
    } else {
        say(W_NOGA, L_NEEDPRISM);
    }
}
static void start_crank(void)
{
    say(W_NOGA, L_CRANK_GO);
    op(OP_EVENT, EV_CRANK, 0);
}
// the actions of the places; false = the usual answer
static bool act_place(int verb, int h)
{
    int r = act23(verb, h);
    if (r >= 0) {
        return r != 0;
    }
    if (hot_verb(h) == V_GO && h != H_PIP && verb == V_USE) {
        hot_dest(h, &s_go_place, &s_go_x);
        s_fade_dir = 1;
        return true;
    }
    if (verb == V_LOOK && h == H_LOGBOOK) {
        say(W_NOGA, look_line(h));
        if (flag(F_OPENED)) {
            flag_op(F_LOGREAD);
        }
        return true;
    }
    if (verb == V_TAKE) {
        if (h == H_TAPES && !flag(F_TAPE)) {
            say(W_NOGA, L_TOOK_TAPE);
            op(OP_GIVE, IT_TAPE, 0);
            flag_op(F_TAPE);
            return true;
        }
        if (h == H_WRENCH) {
            op(OP_GIVE, IT_WRENCH, 0);
            flag_op(F_WRENCH);
            say(W_NOGA, L_TOOK_WRENCH);
            return true;
        }
        if (h == H_CLOCK && !flag(F_CELL)) {
            op(OP_GIVE, IT_CELL, 0);
            flag_op(F_CELL);
            say(W_NOGA, L_TOOK_CELL);
            return true;
        }
        if (h == H_KETTLE && !flag(F_TEA)) {
            op(OP_GIVE, IT_TEA, 0);
            flag_op(F_TEA);
            say(W_NOGA, L_TOOK_TEA);
            return true;
        }
        if (h == H_CRANK) {
            if (!flag(F_STORM)) {
                say(W_NOGA, L_CRANK_NO);
            } else {
                op(OP_GIVE, IT_CRANK, 0);
                flag_op(F_CRANK);
                say(W_NOGA, L_TOOK_CRANK);
            }
            return true;
        }
        if (h == H_SHELF && !pip_awake()) {
            say(W_NOGA, L_PIP_SLEEP);
            return true;
        }
        if (h == H_BED) {
            say(W_NOGA, L_BED_TAKE);
            return true;
        }
        if (h == H_CART) {
            say(W_NOGA, L_LOCKED);
            return true;
        }
    }
    if (verb == V_USE) {
        if ((h == H_PRISM || h == H_LENS) && flag(F_OPENED) && !flag(F_PRISM_IN)) {
            repair();
            return true;
        }
        if (h == H_PLAYER && has(IT_TAPE)) {
            play_tape();
            return true;
        }
        if (h == H_CART) {
            say(W_NOGA, L_LOCKED);
            return true;
        }
        if (h == H_MOTOR) {
            if (flag(F_STORM) && !flag(F_NIGHT1)) {
                if (has(IT_CRANK)) {
                    start_crank();
                } else {
                    say(W_NOGA, L_STORM2);
                }
            } else if (flag(F_PRISM_IN) && !flag(F_CODE)) {
                s_panel = PANEL_CODE;
                sfx_play(SFX_CLICK);
            } else if (flag(F_OPENED) && !flag(F_CODE)) {
                say(W_NOGA, L_MOTOR_OK);
            } else {
                say(W_NOGA, L_K_MOTOR);
            }
            return true;
        }
    }
    if (verb == V_TALK) {
        if (h == H_OREN) {
            talk_oren();
            return true;
        }
        if (h == H_PIP) {
            pip_hint();
            return true;
        }
        if (h == H_SHELF && !pip_awake()) {
            say(W_NOGA, L_PIP_SLEEP);
            return true;
        }
    }
    return false;
}
static bool use_item(int it, int h)
{
    if (use23(it, h)) {
        return true;
    }
    if (it == IT_TAPE && h == H_PLAYER) {
        play_tape();
        return true;
    }
    if (it == IT_CELL && h == H_SHELF && !pip_awake()) {
        say(W_NOGA, L_PIPWAKE1);
        op(OP_TAKE, IT_CELL, 0);
        op(OP_EVENT, EV_PIPWAKE, 0);
        flag_op(F_PIP);
        say(W_PIP, L_PIPWAKE2);
        return true;
    }
    if (it == IT_TEA && h == H_OREN) {
        op(OP_TAKE, IT_TEA, 0);
        say(W_OREN, L_OR11);
        say(W_OREN, L_OR12);
        op(OP_GIVE, IT_PRISM, 0);
        flag_op(F_TEA_GIVEN);
        return true;
    }
    if ((it == IT_WRENCH || it == IT_PRISM) && (h == H_PRISM || h == H_LENS) && flag(F_OPENED) && !flag(F_PRISM_IN)) {
        repair();
        return true;
    }
    if (it == IT_CRANK && (h == H_MOTOR || h == H_LENS) && flag(F_STORM) && !flag(F_NIGHT1)) {
        start_crank();
        return true;
    }
    return false;
}
// the light code panel: 0 = one flash, 1 = two flashes (our song), 2 = three flashes
static void code_choice(int i)
{
    s_panel = 0;
    if (code23(i)) {
        return;
    }
    if (i != 1) {
        sfx_play(SFX_BACK);
        say(W_NOGA, L_CODE_BAD);
        return;
    }
    sfx_play(SFX_POWERUP);
    flag_op(F_CODE);
    say(W_NOGA, L_CODE_OK);
    say(W_PIP, L_PIP3);
    op(OP_WAIT, 1500, 0);
    op(OP_EVENT, EV_STORM, 0);
    say(W_NOGA, L_STORM1);
    say(W_NOGA, L_STORM2);
}
// the opening of night 1: meteors, one of them hits the lamp
static void opening(void)
{
    op(OP_SHOT, SH_OPEN, 0);
    op(OP_WAIT, 700, 0);
    op(OP_EVENT, EV_METEORS, 0);
    say(W_NOGA, L_OP1);
    op(OP_WAIT, 900, 0);
    op(OP_EVENT, EV_HIT, 0);
    op(OP_WAIT, 1300, 0);
    op(OP_SHOT, -1, 0);
    say(W_NOGA, L_OP2);
    say(W_NOGA, L_OP3);
}
// the end of the crank: the hauler passes, the storm goes, and a light answers from the ring
static void hauler_safe(void)
{
    op(OP_EVENT, EV_HAULER, 0);
    say(W_NOGA, L_HAULER);
    op(OP_WAIT, 600, 0);
    op(OP_EVENT, EV_ANSWER, 0);
    op(OP_WAIT, 2200, 0);
    say(W_NOGA, L_ANS1);
    op(OP_WAIT, 2600, 0);
    say(W_NOGA, L_ANS2);
    say(W_PIP, L_ANS3);
    say(W_NOGA, L_ANS4);
    op(OP_WAIT, 800, 0);
    op(OP_EVENT, EV_END, 0);
}
static void cam_snap(void);
static void ev_run(int e)
{
    switch (e) {
    case EV_METEORS:
        s_meteor_t = 0;
        break;
    case EV_HIT:
        s_hit_t = 0;
        s_shake = 1.3f;
        s_flags |= F_OPENED;
        save();
        sfx_tone(180, 60, 380, W_NOISE, 90);
        sfx_tone(2400, 1800, 160, W_NOISE, 60);
        break;
    case EV_PIPWAKE:
        s_pipx = 465;
        s_pipy = -96;
        s_pipvx = 0;
        s_pipvy = -60;
        break;
    case EV_STORM:
        s_flags |= F_STORM;
        save();
        s_shake = 0.9f;
        s_bolt_t = 0.25f;
        s_storm_t = 3;
        sfx_tone(90, 40, 600, W_NOISE, 90);
        break;
    case EV_CRANK:
        s_crank = true;
        s_crank_kind = 0;
        s_crank_p = 0;
        s_crank_spd = 0;
        s_crank_has = false;
        s_crank_done = false;
        s_crank_ang = s_crank_click = 0;
        s_prev_place = s_place;
        s_place = P_RIM;
        s_hide_noga = true;
        cam_snap();
        s_shot = SH_CRANK;
        s_cam_jump = true;
        break;
    case EV_HAULER:
        s_crank = false;
        s_hauler_x = SW * 0.12f;
        s_flags |= F_NIGHT1;
        save();
        s_hauler_go = true;
        sfx_tone(196, 196, 500, W_SAW, 70);
        sfx_tone(247, 247, 500, W_SAW, 60);
        break;
    case EV_ANSWER:
        s_answer_t = 0;
        s_shot = SH_RING;
        break;
    case EV_SFX_UP:
        sfx_play(SFX_POWERUP);
        break;
    case EV_END:
        s_card = true;
        s_card_t = 0;
        s_card_night = 1;
        break;
    default:
        ev23(e);
        break;
    }
}
// THE REST OF THE QUEUE AT A LEAVE: leave() saves at once and enter() clears
// the queue, so a leave in the middle of a short script would keep its first half and lose the rest (for example the tea
// gone, but no prism): the game would lock. The flags and the items of the rest of the queue, and the flags
// that its events set, are done here (the speech, the walks, the shots and the scenes do not matter after a leave).
static uint64_t ev_flags(int e)
{
    switch (e) {
    case EV_HIT:
        return F_OPENED;
    case EV_STORM:
        return F_STORM;
    case EV_HAULER:
        return F_NIGHT1;
    case EV_SHIPCALL:
        return F_SHIPCALL;
    case EV_FINAL:
        return F_DONE;
    default:
        return 0;
    }
}
static void drain_ops(void)
{
    for (int i = s_qi + (s_op_on ? 1 : 0); i < s_qn; i++) {
        const op_t *o = &s_q[i];
        // (a mode that the player plays: the steps after it need it: they stay undone)
        if (o->op == OP_EVENT && (o->a == EV_CRANK || o->a == EV_GEN || o->a == EV_TUNNELS || o->a == EV_CODE3 ||
                                  o->a == EV_GUIDE || o->a == EV_CHOICE)) {
            break;
        }
        switch (o->op) {
        case OP_FLAG:
            s_flags |= (uint32_t)(uint16_t)o->a | ((uint32_t)(uint16_t)o->b << 16);
            break;
        case OP_FLAGH:
            s_flags |= (uint64_t)((uint32_t)(uint16_t)o->a | ((uint32_t)(uint16_t)o->b << 16)) << 32;
            break;
        case OP_GIVE:
            s_inv |= 1u << o->a;
            break;
        case OP_TAKE:
            s_inv &= ~(1u << o->a);
            break;
        case OP_EVENT:
            s_flags |= ev_flags(o->a);
            break;
        }
    }
    s_qi = s_qn = 0;
    s_op_on = false;
}
static void place_update(float dt)
{
    if (s_meteor_t >= 0) {
        s_meteor_t += dt;
        if (s_meteor_t > 6) {
            s_meteor_t = -1;
        }
    }
    if (s_hit_t >= 0) {
        s_hit_t += dt;
        if (s_hit_t > 2) {
            s_hit_t = -1;
        }
    }
    if (s_answer_t >= 0) {
        s_answer_t += dt;
    }
    if (s_bolt_t > 0) {
        s_bolt_t -= dt;
    }
    // thunder now and then, while the storm is on and NOGA is outside (or turns the crank)
    if (storm_on() && (s_place == P_RIM || s_place == P_DOCK || s_crank)) {
        s_storm_t -= dt;
        if (s_storm_t <= 0) {
            s_storm_t = 3.5f + 3 * hashf(s_t * 1.7f);
            s_bolt_t = 0.22f;
            if (!s_crank) {
                s_shake = fmaxf(s_shake, 0.5f);
            }
            sfx_tone(110, 40, 500, W_NOISE, 70);
        }
    }
    if (s_hauler_go) {
        s_hauler_x -= dt * SW * 0.12f;
    }
}

// ---------------------------------------------------------------- the people
// NOGA: a big head, a teal coat, a red scarf, a yellow knit hat with goggles, and her lantern.
static float s_np[40];
static void draw_noga(float x, float y, float k, int face, float t, const hero_t *h)
{
#define NX(v) (x + face * (v) * k)
#define NY(v) (y + (v) * k)
    bool walk = h->walking;
    float ph = h->phase;
    float bob = 0;
    if (walk) {
        bob = fabsf(sinf(ph)) * 4.5f;
    } else {
        float p = fmodf(t, 7) / 7;
        if (p < 0.13f && h->talk <= 0) {
            bob = 7 * sinf(p / 0.13f * PI_F);
        }
    }
    float gy = y;
    y -= bob * k;
    float wind = walk ? 0.75f : 0.25f, sway = sinf(t * 1.3f) * 0.8f;
    int sh = s_sh;
    // the contact shadow
    s_sh = 0;
    ell_a(x, gy + 0.5f, 15 * k * (1 - bob * 0.03f), 3 * k, C_SHADOW, 110);
    // the scarf tail (behind)
    for (int i = 0; i <= 7; i++) {
        s_np[i * 2] = NX(-5 - i * 4.1f * (0.6f + wind));
        s_np[i * 2 + 1] = NY(-40 + i * (1.5f - wind * 1.1f) +
                             sinf(t * (4 + 6 * wind) - i * 0.9f) * (0.5f + i * 0.32f) * (0.35f + wind));
    }
    pline(s_np, 8, 3.2f * k, C_SCARF);
    // the back arm
    float as = walk ? -sinf(ph) * 5 : sway * 0.4f;
    seg(NX(-8), NY(-38), NX(-11 + as), NY(-23), 5 * k, C_COATD);
    ell(NX(-11 + as), NY(-22), 2.6f * k, 2.6f * k, C_GLOVE);
    // the legs and the boots
    float fl = walk ? sinf(ph) * 5 : 0, fu = walk ? fmaxf(0, cosf(ph)) * 3.5f : 0,
          bu = walk ? fmaxf(0, -cosf(ph)) * 3.5f : 0;
    float lb[8] = {NX(-7 - fl), NY(-18),     NX(-2 - fl * 0.6f), NY(-18),
                   NX(-2 - fl), NY(-3 - bu), NX(-7 - fl),        NY(-3 - bu)};
    poly(lb, 4, C_TROUSERS);
    float lf[8] = {NX(2 + fl * 0.6f), NY(-18),     NX(7 + fl * 0.6f), NY(-18),
                   NX(7 + fl),        NY(-3 - fu), NX(2 + fl),        NY(-3 - fu)};
    poly(lf, 4, C_TROUSERS);
    ell(NX(-4.5f - fl), NY(-2.4f - bu), 4.6f * k, 2.6f * k, C_BOOT);
    ell(NX(5.5f + fl), NY(-2.4f - fu), 4.6f * k, 2.6f * k, C_BOOT);
    // the coat
    s_sh = sh ? 2 : 0;
    float coat[8] = {NX(-11), NY(-41), NX(11), NY(-41), NX(14.5f), NY(-13), NX(-14.5f), NY(-13)};
    poly(coat, 4, C_COAT);
    s_sh = 0;
    float cd[8] = {NX(-14.5f), NY(-13), NX(-11), NY(-41), NX(-6), NY(-41), NX(-9), NY(-13)};
    poly(cd, 4, C_COATD);
    float belt[8] = {NX(-12.6f), NY(-25), NX(12.6f), NY(-25), NX(12.9f), NY(-22), NX(-12.9f), NY(-22)};
    poly(belt, 4, C_BELT);
    seg(NX(2), NY(-40), NX(4), NY(-26), 0.9f * k, C_COATD);
    ell(NX(6), NY(-33), 1.1f * k, 1.1f * k, C_BRASS);
    ell(NX(6.6f), NY(-18), 1.1f * k, 1.1f * k, C_BRASS);
    // the scarf around the neck
    ell(NX(0), NY(-41), 10.5f * k, 3.6f * k, C_SCARF);
    // the head
    ell(NX(-7.5f), NY(-46), 5.2f * k, 7.5f * k, C_HAIR);
    ell(NX(-4), NY(-54.5f), 11 * k, 10 * k, C_HAIR);
    s_sh = sh ? 2 : 0;
    ell(NX(1.2f), NY(-52), 11.5f * k, 11.5f * k, C_SKIN);
    s_sh = 0;
    ell(NX(-6.4f), NY(-49.6f), 1.8f * k, 2.5f * k, C_SKIND);
    // the hat
    for (int i = 0; i <= 12; i++) {
        float a = PI_F + i / 12.0f * PI_F;
        s_np[i * 2] = NX(cosf(a) * 13.2f + 0.6f);
        s_np[i * 2 + 1] = NY(-56 + sinf(a) * 11.5f);
    }
    poly(s_np, 13, C_HAT);
    float band[8] = {NX(-12.8f), NY(-58.5f), NX(14), NY(-58.5f), NX(14), NY(-54), NX(-12.8f), NY(-54)};
    poly(band, 4, C_HATD);
    ell(NX(0.6f), NY(-69.2f), 3.5f * k, 3.5f * k, C_HAT);
    bool hd = unit() * k > 2.4f;  // (near: the talk close-up, the face shot of the film)
    if (hd) {
        for (int i = 0; i < 7; i++) {
            float u = -10 + i * 3.6f;
            seg(NX(u), NY(-58.8f), NX(u * 0.9f + 0.4f), NY(-62 - (1 - (u * u) / 140) * 6), 0.45f * k, C_HATD);
        }
    }
    // the goggles on the band
    ell(NX(4.5f), NY(-56.3f), 3 * k, 3 * k, C_BRASS);
    ell(NX(4.5f), NY(-56.3f), 2 * k, 2 * k, C_LENSG);
    ell(NX(10.4f), NY(-56), 2.6f * k, 2.6f * k, C_BRASS);
    ell(NX(10.4f), NY(-56), 1.7f * k, 1.7f * k, C_LENSG);
    // the face
    float bl = fmodf(t, 3.7f) < 0.13f ? 0.15f : 1;
    float lx = walk ? 0.8f : 0.55f, ly = walk ? 0 : -0.35f;
    for (int e = 0; e < 2; e++) {
        float ex = e ? 9.8f : 4.3f;
        ell(NX(ex), NY(-49.5f), 2.3f * k, 2.8f * bl * k, C_WHITE);
        if (bl > 0.5f) {
            ell(NX(ex + lx), NY(-49.5f + ly), 1.45f * k, 1.45f * k, C_PUPIL);
            ell(NX(ex + lx + 0.6f), NY(-50.3f + ly), 0.5f * k, 0.5f * k, C_WHITE);
        }
    }
    seg(NX(2.6f), NY(-53.6f), NX(5.6f), NY(-54.2f), 0.8f * k, C_HAIR);
    seg(NX(8.4f), NY(-54.2f), NX(11.2f), NY(-53.6f), 0.8f * k, C_HAIR);
    ell(NX(12.4f), NY(-47), 1.3f * k, 1.1f * k, C_SKIND);
    ell_a(NX(3), NY(-45.6f), 1.9f * k, 1 * k, C_BLUSH, 180);
    bool open = h->talk > 0 && ((int)(t * 9) & 1);
    if (hd) {
        for (int e = 0; e < 2; e++) {
            float ex = e ? 9.8f : 4.3f;
            float lid[10];
            for (int i = 0; i < 5; i++) {
                float a = PI_F * 1.1f + i * PI_F * 0.2f;
                lid[i * 2] = NX(ex + cosf(a) * 2.5f);
                lid[i * 2 + 1] = NY(-49.5f + sinf(a) * 3.0f * bl);
            }
            pline(lid, 5, 0.45f * k, C_PUPIL);
            if (bl > 0.5f) {
                seg(NX(ex + 2.2f), NY(-51.4f), NX(ex + 3.2f), NY(-52.4f), 0.35f * k, C_PUPIL);
            }
        }
        for (int i = 0; i < 5; i++) {
            ell(NX(1.6f + (i % 3) * 1.3f + (i / 3) * 0.6f), NY(-46.6f + (i / 3) * 1.0f), 0.32f * k, 0.32f * k, C_SKIND);
        }
        ell(NX(12.9f), NY(-46.4f), 0.45f * k, 0.32f * k, mix(C_SKIND, C_PUPIL, 120));
    }
    if (open && hd) {
        float mw = (1.5f + 0.4f * fabsf(sinf(t * 13))) * k, mh = (1.1f + 0.5f * fabsf(sinf(t * 11))) * k, mx = NX(8.2f),
              my = NY(-43.6f);
        ell(mx, my, mw, mh, C_MOUTH);
        float tth[8] = {mx - mw * 0.8f, my - mh * 0.75f, mx + mw * 0.8f, my - mh * 0.75f,
                        mx + mw * 0.6f, my - mh * 0.3f,  mx - mw * 0.6f, my - mh * 0.3f};
        poly(tth, 4, C_WHITE);
        ell(mx, my + mh * 0.5f, mw * 0.6f, mh * 0.35f, KC(0xd06a70));
    } else if (open) {
        ell(NX(8.2f), NY(-43.6f), 1.6f * k, 1.3f * k, C_MOUTH);
    } else {
        float m[6] = {NX(6), NY(-44.4f), NX(8), NY(-43.4f), NX(10.2f), NY(-44.3f)};
        pline(m, 3, 0.8f * k, C_MOUTH);
    }
    // the front arm and the lantern
    float af = walk ? sinf(ph) * 5 : 0;
    seg(NX(9), NY(-38), NX(12.5f + af * 0.5f), NY(-23), 5 * k, C_COAT);
    float hx = NX(12.8f + af * 0.5f), hy = NY(-21.5f);
    float lsw = sinf(t * 1.9f) * 0.1f + (walk ? sinf(ph) * 0.25f : 0);
    float lxx = hx + face * sinf(lsw) * 7 * k, lyy = hy + cosf(lsw) * 7 * k;
    seg(hx, hy, lxx, lyy - 3.5f * k, 0.8f * k, C_IRON);
    float lg[8] = {lxx - 2.6f * k, lyy - 3.5f * k, lxx + 2.6f * k, lyy - 3.5f * k,
                   lxx + 2.2f * k, lyy + 3.8f * k, lxx - 2.2f * k, lyy + 3.8f * k};
    poly(lg, 4, C_GLASS);
    float lt[8] = {lxx - 3 * k,    lyy - 4.6f * k, lxx + 3 * k,    lyy - 4.6f * k,
                   lxx + 2.6f * k, lyy - 3.3f * k, lxx - 2.6f * k, lyy - 3.3f * k};
    poly(lt, 4, C_BRASS);
    float lbm[8] = {lxx - 2.6f * k, lyy + 3.6f * k, lxx + 2.6f * k, lyy + 3.6f * k,
                    lxx + 2.9f * k, lyy + 4.8f * k, lxx - 2.9f * k, lyy + 4.8f * k};
    poly(lbm, 4, C_BRASS);
    ell(hx, hy, 2.6f * k, 2.6f * k, C_GLOVE);
    float fk = 0.85f + 0.15f * noisef(t * 9);
    glow(lxx, lyy, 36 * k * fk, C_AMB, 80);
    glow(lxx, lyy, 7 * k, C_WARM, 200);
    s_sh = sh;
#undef NX
#undef NY
}

// PIP: a small round robot with one big eye-lamp and two blue thrusters
static bool pip_awake(void);
static void draw_pip(float x, float y, float k, int face, float t, float flash, bool talk)
{
    int sh = s_sh;
    s_sh = 0;
    float fl = 0.6f + 0.4f * noisef(t * 17 + x);
    bool sleep = !pip_awake();
    if (!sleep) {
        ell_a(x, 1, 7 * k, 1.8f * k, C_SHADOW, 70);
        glow(x - 6 * k, y + 6 * k, 7 * k * fl, C_BLUEL, 150);
        glow(x + 6 * k, y + 6 * k, 7 * k * fl, C_BLUEL, 150);
    }
    float f1[8] = {x - 10 * k, y - 1 * k, x - 6 * k, y - 3 * k, x - 6 * k, y + 5 * k, x - 9.5f * k, y + 4 * k};
    float f2[8] = {x + 10 * k, y - 1 * k, x + 6 * k, y - 3 * k, x + 6 * k, y + 5 * k, x + 9.5f * k, y + 4 * k};
    poly(f1, 4, C_PIPD);
    poly(f2, 4, C_PIPD);
    float ant = talk ? sinf(t * 20) * 1.5f : 0;
    seg(x - face * 2 * k, y - 8 * k, x - face * (4 + ant) * k, y - 14 * k, 0.9f * k, C_PIPD);
    ell(x - face * (4 + ant) * k, y - 14.6f * k, 1.3f * k, 1.3f * k, C_RED);
    if (!sleep) {
        glow(x - face * (4 + ant) * k, y - 14.6f * k, 4 * k, C_RED, (int)(110 + 90 * sinf(t * 5)));
    }
    s_sh = sh ? 2 : 0;
    ell(x, y, 8.5f * k, 8.5f * k, C_PIP);
    s_sh = 0;
    ell_a(x - 2.5f * k, y - 3 * k, 4 * k, 3 * k, C_WHITE, 90);
    seg(x - 8.2f * k, y + 1.5f * k, x + 8.2f * k, y + 1.5f * k, 0.9f * k, C_PIPD);
    float ex = x + face * 3.4f * k, ey = y - 0.8f * k;
    ell(ex, ey, 4.4f * k, 4.4f * k, C_PIPRIM);
    float br = sleep ? 0.05f : talk ? 0.6f + 0.4f * ((int)(t * 10) & 1) : 0.5f + 0.5f * flash;
    ell(ex, ey, 3.2f * k, 3.2f * k, mix(KC(0x3a2a14), C_PIPEYE, (uint32_t)(br * 255)));
    if (sleep) {
        s_sh = sh;
        return;
    }
    ell(ex + face * 1 * k, ey - 1 * k, 0.9f * k, 0.9f * k, C_WHITE);
    glow(ex, ey, (10 + 22 * flash) * k, C_AMB, (int)(80 + 150 * fmaxf(flash, talk ? 0.5f : 0)));
    s_sh = sh;
}

// OREN: the dock master. A round company man in an orange suit, a cap, a gray mustache, a clipboard.
static void draw_oren(float x, float y, float k, int face, float t, bool talk)
{
#define OX(v) (x + face * (v) * k)
#define OY(v) (y + (v) * k)
    int sh = s_sh;
    s_sh = 0;
    ell_a(x, y + 0.5f, 16 * k, 3 * k, C_SHADOW, 110);
    kc_t suit = KC(0xc8642f), suitd = KC(0x9e4a22), skin = KC(0xf0b48c), skind = KC(0xd08c66), gray = KC(0xc9c6c0),
         cap = KC(0x4a4f5e);
    ell(OX(-6), OY(-2.5f), 6 * k, 3 * k, C_BOOT);
    ell(OX(7), OY(-2.5f), 6 * k, 3 * k, C_BOOT);
    float lg1[8] = {OX(-10), OY(-16), OX(-2), OY(-16), OX(-2), OY(-3), OX(-10), OY(-3)};
    float lg2[8] = {OX(2), OY(-16), OX(10), OY(-16), OX(10), OY(-3), OX(2), OY(-3)};
    poly(lg1, 4, suitd);
    poly(lg2, 4, suitd);
    seg(OX(-12), OY(-34), OX(-15), OY(-18), 6 * k, suitd);  // the back arm
    s_sh = sh ? 2 : 0;
    ell(OX(0), OY(-25), 16 * k, 15 * k, suit);  // the belly
    s_sh = 0;
    ell_a(OX(-6), OY(-28), 6 * k, 7 * k, KC(0xe07a42), 120);
    seg(OX(-9), OY(-38), OX(4), OY(-12), 2 * k, suitd);            // the strap
    rect(OX(face > 0 ? 4 : -11), OY(-34), 7 * k, 4 * k, C_WHITE);  // the name tag
    // the clipboard and the front arm (the pen taps when he talks)
    float tap = talk ? sinf(t * 14) * 1.5f : sinf(t * 2) * 0.5f;
    float cb[8] = {OX(9), OY(-34), OX(19), OY(-32), OX(17), OY(-16), OX(7), OY(-18)};
    poly(cb, 4, KC(0x8a5a32));
    float pp[8] = {OX(10), OY(-31.5f), OX(18), OY(-30), OX(16.5f), OY(-18.5f), OX(8.5f), OY(-20)};
    poly(pp, 4, C_WHITE);
    seg(OX(11), OY(-28), OX(16), OY(-27), 0.6f * k, C_IRONL);
    seg(OX(11), OY(-25), OX(15), OY(-24), 0.6f * k, C_IRONL);
    seg(OX(9), OY(-36), OX(13), OY(-24 + tap), 6 * k, suit);
    ell(OX(13), OY(-23 + tap), 2.8f * k, 2.8f * k, skin);
    // the head
    s_sh = sh ? 2 : 0;
    ell(OX(1), OY(-46), 10.5f * k, 10 * k, skin);
    s_sh = 0;
    ell(OX(-7), OY(-45), 2 * k, 2.6f * k, skind);
    float cp[26];
    for (int i = 0; i <= 12; i++) {
        float a = PI_F + i / 12.0f * PI_F;
        cp[i * 2] = OX(cosf(a) * 11 + 0.5f);
        cp[i * 2 + 1] = OY(-50 + sinf(a) * 8);
    }
    poly(cp, 13, cap);
    float vis[8] = {OX(4), OY(-51), OX(17), OY(-50), OX(16), OY(-48), OX(4), OY(-48.5f)};
    poly(vis, 4, KC(0x353946));
    float bl = fmodf(t + 1.3f, 4.1f) < 0.12f ? 0.2f : 1;
    bool hd = unit() * k > 2.4f;
    if (hd && bl > 0.5f) {
        ell(OX(4.2f), OY(-45), 1.9f * k, 1.9f * k, C_WHITE);
        ell(OX(8.8f), OY(-45), 1.9f * k, 1.9f * k, C_WHITE);
    }
    ell(OX(4), OY(-45), 1.2f * k, 1.3f * bl * k, C_PUPIL);
    ell(OX(8.6f), OY(-45), 1.2f * k, 1.3f * bl * k, C_PUPIL);
    if (hd && bl > 0.5f) {
        ell(OX(4.5f), OY(-45.6f), 0.4f * k, 0.4f * k, C_WHITE);
        ell(OX(9.1f), OY(-45.6f), 0.4f * k, 0.4f * k, C_WHITE);
        seg(OX(2.4f), OY(-43.2f), OX(5.8f), OY(-43.0f), 0.35f * k, skind);
        seg(OX(7.0f), OY(-43.0f), OX(10.4f), OY(-43.2f), 0.35f * k, skind);
    }
    seg(OX(2.4f), OY(-47.6f), OX(5.6f), OY(-47), 1.1f * k, gray);
    seg(OX(7.4f), OY(-47), OX(10.4f), OY(-47.6f), 1.1f * k, gray);
    ell(OX(10), OY(-42.5f), 3 * k, 2.6f * k, skind);  // the nose
    if (talk && ((int)(t * 9) & 1)) {
        ell(OX(7), OY(-37.6f), 1.8f * k, 1.4f * k, C_MOUTH);
    }
    float mu[12] = {OX(2),  OY(-38.5f), OX(5),     OY(-41),    OX(9), OY(-40.6f),
                    OX(13), OY(-41),    OX(14.5f), OY(-38.5f), OX(8), OY(-39)};
    poly(mu, 6, gray);
    if (hd) {
        for (int i = 0; i < 6; i++) {
            seg(OX(3.6f + i * 1.8f), OY(-40.4f), OX(3.2f + i * 1.9f), OY(-38.6f), 0.3f * k, KC(0x8e8a84));
        }
    }
    s_sh = sh;
#undef OX
#undef OY
}

// ---------------------------------------------------------------- helpers for the places
static void lamp_beams(float X, float ly, float rot, float L0, float amp)
{
    // Fl(2) 8 s: two groups of two panels on opposite sides of the lens, one turn in 16 s
    for (int g = 0; g < 2; g++) {
        for (int d = 0; d < 2; d++) {
            float a = rot + g * PI_F + d * 0.42f, cx = cosf(a), tz = sinf(a);
            if (tz < -0.3f) {
                continue;
            }
            float L = L0 + 950 * fabsf(cx), dir = cx >= 0 ? 1 : -1;
            float w1 = 5 + L * 0.024f * (1 + fmaxf(0, tz) * 1.4f);
            beam(X, ly, X + dir * L, ly + L * 0.02f, 2, w1, C_AMB, (int)((0.3f + 0.4f * fmaxf(0, tz)) * 255 * amp));
            if (tz > 0.9f) {
                float f = (tz - 0.9f) / 0.1f * amp;
                if (f > s_flash) {
                    s_flash = f;
                    xf(X, ly, &s_flash_x, &s_flash_y);
                }
            }
        }
    }
}
static void craters(void)
{
    static const float CR[5][4] = {
            {150, 22, 52, 7}, {660, 40, 84, 10}, {-110, 60, 124, 15}, {930, 30, 60, 8}, {260, 80, 90, 13}};
    for (int i = 0; i < 5; i++) {
        ell(CR[i][0], CR[i][1], CR[i][2] * 1.04f, CR[i][3] * 1.18f, C_CRATERL);
        ell(CR[i][0], CR[i][1] + CR[i][3] * 0.16f, CR[i][2], CR[i][3], C_CRATER);
    }
}
static void far_land(float t, bool mine)
{
    int cm = ridge_cover(&R_MID, 0.7f), cg = ridge_cover(&R_GND, 1);
    s_cy1 = cm;
    layer(0.35f);
    ridge_draw(&R_FAR, C_FAR);
    if (mine) {
        layer(0.55f);
        s_sh = 0;
        static const float MT[4][2] = {{1040, 90}, {1130, 66}, {1215, 112}, {-430, 80}};
        for (int i = 0; i < 4; i++) {
            float x = MT[i][0], h = MT[i][1];
            float p[8] = {x - 10, -6, x + 10, -6, x + 3, -6 - h, x - 3, -6 - h};
            poly(p, 4, C_MINE);
            for (float yy = -18; yy > -h; yy -= 16) {
                seg(x - 8 + (-yy / h) * 6, -6 + yy, x + 8 - (-yy / h) * 6, -6 + yy - 10, 1.1f, C_MINE);
            }
            if (sinf(t * 2.2f + x) > 0.6f) {
                glow(x, -8 - h, 10, C_RED, 200);
            }
            ell(x, -8 - h, 1.8f, 1.8f, C_RED);
        }
        ell(1320, -8, 80, 44, C_MINE);
        glow(1300, -26, 8, C_AMB, 120);
    }
    s_cy1 = cg;
    layer(0.7f);
    ridge_draw(&R_MID, C_MID);
    s_cy1 = SH;
}
static void fg_rocks(void)
{
    static const float FL[14] = {-300, 160, -288, 52, -232, -6, -150, -22, -82, 8, -46, 84, -36, 160};
    static const float FR[14] = {870, 170, 882, 66, 934, 18, 1020, 2, 1104, 34, 1150, 104, 1160, 170};
    layer(1.3f);
    s_sh = 5;
    poly(FL, 7, C_ROCK);
    poly(FR, 7, C_ROCK);
    s_sh = 0;
}

// a round window: the view behind it is cut to a square, so a wide ring covers the corners of the square
// (from r to 1.5 r) and a thin rim shows the edge of the glass
static void porthole_ring(float cx, float cy, float r, kc_t frame, kc_t rim)
{
    float c[66];
    for (int i = 0; i <= 32; i++) {
        float a = i * 2 * PI_F / 32;
        c[i * 2] = cx + cosf(a) * r * 1.25f;
        c[i * 2 + 1] = cy + sinf(a) * r * 1.25f;
    }
    pline(c, 33, r * 0.52f, frame);
    for (int i = 0; i <= 32; i++) {
        float a = i * 2 * PI_F / 32;
        c[i * 2] = cx + cosf(a) * (r + 1);
        c[i * 2 + 1] = cy + sinf(a) * (r + 1);
    }
    pline(c, 33, 2.2f, rim);
}
// ---------------------------------------------------------------- the places: back, still and live parts
// Each place draws in three parts. BACK: the sky, the far hills, the views through windows (they move with
// their own parallax). STILL: the shapes at layer 1 that never change (they go into the strip cache of the
// play framing; no glows, no beams: they would not survive the cache). LIVE: the lights, the people, the
// moving and the optional things, and the layers in front.

// ---------------------------------------------------------------- THE RIM
static float halfw(float h)
{
    return 26 - 9 * (-h / 160);
}
static void tower_still(void)
{
    float X = TX;
    s_sh = 3;
    ell(X, 3, 44, 7, C_IRON);
    float tw[8] = {X - 26, 0, X + 26, 0, X + 17, -160, X - 17, -160};
    poly(tw, 4, C_TOWER);
    s_sh = 0;
    float tws[8] = {X + 9, 0, X + 26, 0, X + 17, -160, X + 6, -160};
    poly(tws, 4, C_TOWERD);
    static const float ST[2][2] = {{-40, -66}, {-100, -126}};
    for (int i = 0; i < 2; i++) {
        float a = ST[i][0], b = ST[i][1];
        float p[8] = {X - halfw(a), a, X + halfw(a), a, X + halfw(b), b, X - halfw(b), b};
        poly(p, 4, C_STRIPE);
        float q[8] = {X + halfw(a) * 0.35f, a, X + halfw(a), a, X + halfw(b), b, X + halfw(b) * 0.35f, b};
        poly(q, 4, C_STRIPED);
    }
    float door[12] = {X - 7, 0, X + 7, 0, X + 7, -18, X + 4, -22, X - 4, -22, X - 7, -18};
    poly(door, 6, C_DOOR);
    rect(X - 3, -88, 6, 9, C_IRON);
    rect(X - 3, -142, 6, 9, C_WINDOW);
    s_sh = 2;
    rect(X - 25, -165, 50, 5, C_IRON);
    s_sh = 0;
    seg(X - 25, -173, X + 25, -173, 1.4f, C_IRONL);
    for (float i = -25; i <= 25.1f; i += 8.33f) {
        seg(X + i, -165, X + i, -173, 1, C_IRONL);
    }
    float rf[8] = {X - 16, -186, X + 16, -186, X + 7, -196, X - 7, -196};
    poly(rf, 4, C_ROOF);
    ell(X, -196, 7, 4, C_ROOF);
    ell(X, -202, 3, 3, C_IRON);
    seg(X, -205, X, -216, 1, C_IRON);
}
static void tower_live(float t)
{
    float X = TX;
    glow(X, -138, 12, C_AMB, 90);
    int lm = lamp_mode();
    float g = 0.9f + 0.1f * noisef(t * 3);
    rect(X - 13, -186, 26, 21, lm ? mix(C_GLASSD, C_GLASS, (uint32_t)(g * 255)) : KC(0x3a3550));
    seg(X - 4.5f, -165, X - 4.5f, -186, 1.4f, C_IRON);
    seg(X + 4.5f, -165, X + 4.5f, -186, 1.4f, C_IRON);
    float ly = -176;
    if (lm) {
        glow(X, ly, 30, C_AMB, lm == 2 ? 140 : 200);
        glow(X, ly, 10, C_WARM, 240);
        if (!s_guide) {
            lamp_beams(X, ly, lamp_rot(t), 40, lm == 2 ? 0.55f : 1);
        }
    } else if (flag(F_OPENED)) {
        // the crack in the glass
        float ck[8] = {X - 6, -184, X - 1, -178, X - 4, -172, X + 2, -166};
        pline(ck, 4, 0.8f, C_WHITE);
    }
    if (s_hit_t >= 0) {
        float u = s_hit_t / 2;
        glow(X, ly, 120 * (1 - u) + 20, C_WHITE, (int)(230 * (1 - u)));
        for (int i = 0; i < 10; i++) {
            float a = i * 0.63f + 0.3f, r = 10 + 90 * u * (0.6f + 0.4f * hashf(i));
            glow(X + cosf(a) * r, ly + sinf(a) * r + 60 * u * u, 3, C_AMB, (int)(220 * (1 - u)));
        }
    }
}
// the sky only above the far hills (below them it is never seen)
static void sky_above_hills(int key, float plx, float ply, float t)
{
    if (storm_on()) {
        key += 16;
    }
    if (s_dawn_sky) {
        key += 32;
    }
    int c3 = s_cy1, cf = ridge_cover(&R_FAR, 0.35f);
    if (cf < s_cy1) {
        s_cy1 = cf;
    }
    sky_bg(key, plx, ply, t);
    s_cy1 = c3;
}
static void rim_back(float t)
{
    sky_above_hills(P_RIM, PLACES[P_RIM].plx, PLACES[P_RIM].ply, t);
    far_land(t, true);
}
static void rim_still(void)
{
    ridge_draw(&R_GND, C_GROUND);
    s_sh = 0;
    craters();
    // the rails and the cart to the mine
    vis_x();
    for (float x = vstart(652, 14); x < vend(2000, 14); x += 14) {
        rect(x, 14, 7, 7, C_SLEEPER);
    }
    seg(646, 14, 2000, 14, 1.5f, C_RAIL);
    seg(646, 20, 2000, 20, 1.5f, C_RAIL);
    s_sh = 2;
    float cart[8] = {712, 10, 764, 10, 760, -14, 716, -14};
    poly(cart, 4, C_CART);
    s_sh = 0;
    ell(724, 12, 5, 5, C_IRON);
    ell(752, 12, 5, 5, C_IRON);
    // the sign to the dock
    seg(66, 0, 66, -40, 2, C_IRON);
    s_sh = 1;
    float sg[10] = {40, -52, 90, -52, 90, -36, 40, -36, 32, -44};
    poly(sg, 5, C_SIGN);
    // home
    s_sh = 3;
    rect(455, -50, 80, 50, C_HOUSE);
    float rf[8] = {447, -50, 543, -50, 520, -72, 470, -72};
    poly(rf, 4, C_ROOFH);
    s_sh = 0;
    rect(500, -50, 35, 50, C_HOUSED);
    rect(505, -38, 16, 16, C_WINDOW);
    seg(513, -38, 513, -22, 1, C_IRON);
    rect(466, -29, 15, 29, C_DOOR);
    ell(474, -34, 1.6f, 1.6f, C_WINDOW);
    seg(525, -72, 525, -86, 1, C_IRON);
    ell(525, -90, 9, 4.5f, C_IRONL);
    // the workshop
    s_sh = 3;
    rect(565, -44, 60, 44, KC(0x8a7f9a));
    float sr[8] = {559, -44, 631, -44, 631, -50, 559, -56};
    poly(sr, 4, C_IRON);
    s_sh = 0;
    for (float x = 571; x < 625; x += 9) {
        seg(x, -44, x, 0, 0.8f, KC(0x766b86));
    }
    rect(585, -30, 18, 30, C_DOOR);
    ell(594, -38, 2, 2, C_WINDOW);
    tower_still();
}
// the sky events of the rim (meteors, the hauler in the ring, the answer light)
static void sky_events(float t)
{
    if (s_meteor_t >= 0) {
        // the shower: streaks across the sky of the screen
        screen_mat();
        for (int i = 0; i < 9; i++) {
            float st = i * 0.42f, tt = s_meteor_t - st;
            if (tt < 0 || tt > 1.1f) {
                continue;
            }
            float x0 = SW * (0.05f + 0.7f * hashf(i * 3.1f)), y0 = SH * (0.02f + 0.2f * hashf(i * 5.3f));
            float x = x0 + tt * SW * 0.35f, y = y0 + tt * SH * 0.35f;
            seg(x - SW * 0.06f, y - SH * 0.06f, x, y, 1.6f, KC(0xffe7c0));
            glow_s(x, y, 8, C_WARM, (int)(230 * (1 - tt / 1.1f)));
        }
        layer(1);
        // the stone that hits the lamp
        float u = (s_meteor_t - 1.15f) / 0.5f;
        if (u > 0 && u < 1) {
            float x = TX - 260 * (1 - u), y = -176 - 150 * (1 - u);
            seg(x - 50, y - 29, x, y, 2.2f, C_WHITE);
            glow(x, y, 14, C_WARM, 255);
        }
    }
    if ((s_crank && !s_crank_kind) || s_hauler_go) {
        // the hauler: its lights cross the open sky (screen space, clear of the crank ring); it goes on
        // only while the beam keeps turning
        screen_mat();
        float k = SH / 172.0f * 1.6f;
        for (int i = 0; i < 6; i++) {  // the rocks of the ring
            float rx = SW * (0.08f + 0.13f * i) + sinf(t * 0.25f + i) * 6,
                  ry = SH * (0.14f + 0.08f * (i & 1)) + hashf(i) * 8;
            ell(rx, ry, (4 + 3 * hashf(i * 7)) * k, 3 * k, KC(0x2a2440));
        }
        float hx = s_hauler_go ? s_hauler_x : SW * (0.68f - 0.56f * s_crank_p), hy = SH * 0.24f + 3 * sinf(t * 0.7f);
        float p[10] = {hx - 13 * k, hy,          hx + 10 * k, hy - 2.5f * k, hx + 15 * k,
                       hy,          hx + 10 * k, hy + 3 * k,  hx - 13 * k,   hy + 2.5f * k};
        poly(p, 5, KC(0x454c6e));
        rect(hx - 5 * k, hy - 4.5f * k, 8 * k, 2.5f * k, KC(0x5a6288));
        for (int w = 0; w < 4; w++) {
            rect(hx - 8 * k + w * 4 * k, hy - 0.8f * k, 1.6f * k, 1.2f * k, C_WINDOW);
        }
        bool blink = ((int)(t * (s_crank && s_crank_spd < 2.2f ? 8 : 2))) & 1;
        glow_s(hx - 13 * k, hy, 6 * k, C_RED, blink ? 240 : 90);
        glow_s(hx + 15 * k, hy, 5 * k, KC(0x6aff8a), 210);
        glow_s(hx - 1, hy - 4 * k, 4 * k, C_WHITE, 190);
        layer(1);
    }
    if (s_answer_t >= 0) {
        // far out in the ring: two flashes, then dark (8 s)
        layer(0.2f);
        float c = fmodf(s_answer_t + 7, 8);
        float f = (c < 0.35f || (c > 1.0f && c < 1.35f)) ? 1 : 0;
        glow(1060, -330, 24, KC(0xfff2d0), (int)(40 + 210 * f));
        glow(1060, -330, 5, C_WHITE, (int)(80 + 175 * f));
        layer(1);
    }
}
static void rim_live(float t)
{
    sky_events(t);
    rim_extra(t);
    layer(1);
    glow(513, -30, 30, C_AMB, 110);
    glow(474, -34, 10, C_AMB, 130);
    glow(594, -38, 14 + sinf(t * 7) * 1.5f, C_AMB, 130);
    tower_live(t);
    prof(3);
    float fl = s_flash;
    s_sh = 1;
    if (!s_hide_noga) {
        draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
        if (pip_here()) {
            draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, fl, s_pip_talk > 0);
        }
    }
    s_sh = 0;
    prof(4);
    fg_rocks();
}

// ---------------------------------------------------------------- HOME (the keeper's room)
static void room_still(void)
{
    s_sh = 0;
    rect(-400, -400, 1500, 400, KC(0x5e4436));
    vis_x();
    for (float x = vstart(-400, 40); x < vend(1100, 40); x += 40) {
        rect(x, -400, 3, 400, KC(0x4f382c));
    }
    rect(-400, 0, 1500, 120, KC(0x3e2a22));
    for (float y = 6; y < 100; y += 12) {
        seg(-400, y, 1100, y, 0.8f, KC(0x33231c));
    }
    rect(-400, -7, 1500, 7, KC(0x7a5640));
    s_sh = 3;
    rect(-400, -178, 1500, 12, KC(0x3a2a20));
    s_sh = 0;
    // the porthole: the night and the giant
    float pcx = 440, pcy = -95, pr = 30;
    s_sh = 3;
    ell(pcx, pcy, pr + 6, pr + 6, C_BRASS);
    s_sh = 0;
    {
        float sx0, sy0, sx1, sy1;
        int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1;
        xf(pcx - pr, pcy - pr, &sx0, &sy0);
        xf(pcx + pr, pcy + pr, &sx1, &sy1);
        ell(pcx, pcy, pr, pr, C_SKY1);
        int a0 = (int)fminf(sx0, sx1) + 2, a1 = (int)fminf(sy0, sy1) + 2, a2 = (int)fmaxf(sx0, sx1) - 2,
            a3 = (int)fmaxf(sy0, sy1) - 2;
        s_cx0 = a0 > c0 ? a0 : c0;
        s_cy0 = a1 > c1 ? a1 : c1;
        s_cx1 = a2 < c2 ? a2 : c2;
        s_cy1 = a3 < c3 ? a3 : c3;
        // a far view: the night with stars, and only the edge of the giant at the lower right (the giant
        // is much bigger than the window; in the middle it looked as if it pressed through the glass)
        float wr = fabsf(sx1 - sx0) / 2, wcx = (sx0 + sx1) / 2, wcy = (sy0 + sy1) / 2,
              d = (PL_R + wr * 0.35f) * 0.7071f;
        for (int i = 0; i < 9; i++) {
            plot((int)(wcx + (hashf(i * 3.1f) - 0.6f) * wr * 1.2f), (int)(wcy + (hashf(i * 5.7f) - 0.6f) * wr * 1.2f),
                 C_WHITE, 140 + (int)(110 * hashf(i)));
        }
        planet_blit(wcx + d, wcy + d, 256);
        s_cx0 = c0;
        s_cy0 = c1;
        s_cx1 = c2;
        s_cy1 = c3;
    }
    porthole_ring(pcx, pcy, pr, C_BRASS, C_BRASSD);
    // the bed
    s_sh = 3;
    rect(46, -60, 10, 60, KC(0x6b3f2c));
    rect(50, -30, 144, 22, KC(0x6b3f2c));
    s_sh = 2;
    rect(56, -40, 136, 12, KC(0xe9dcc0));
    rect(96, -44, 96, 16, C_STRIPE);
    s_sh = 0;
    for (float x = 104; x < 190; x += 18) {
        rect(x, -42, 9, 7, KC(0xe07a5a));
    }
    ell(74, -44, 16, 7, C_WHITE);
    // the table, the tape player, the photo
    s_sh = 3;
    rect(240, -42, 100, 6, KC(0x7a5236));
    s_sh = 0;
    rect(248, -36, 5, 36, KC(0x5a3a26));
    rect(327, -36, 5, 36, KC(0x5a3a26));
    s_sh = 2;
    rect(262, -62, 48, 20, KC(0x2b2338));
    s_sh = 0;
    ell(274, -53, 6, 6, KC(0xd9a441));
    ell(298, -53, 6, 6, KC(0xd9a441));
    s_sh = 2;
    rect(268, -122, 40, 34, KC(0x8a6248));
    s_sh = 0;
    rect(272, -118, 32, 26, KC(0xc9b48a));
    ell(282, -104, 4, 4, KC(0x5a4036));
    rect(278, -100, 8, 8, KC(0x2f7682));
    ell(295, -105, 4, 4, KC(0x3a2722));
    rect(291, -101, 8, 9, KC(0xc8463b));
    // the clock
    s_sh = 2;
    ell(382, -118, 15, 15, KC(0x8a6248));
    s_sh = 0;
    ell(382, -118, 12, 12, KC(0xf0e6cc));
    // the stove and the kettle
    s_sh = 3;
    rect(492, -50, 64, 50, KC(0x2f3340));
    s_sh = 0;
    rect(500, -22, 48, 12, KC(0x1b1e28));
    s_sh = 2;
    ell(522, -60, 14, 10, KC(0x9aa3b8));
    s_sh = 0;
    seg(534, -62, 544, -70, 3, KC(0x9aa3b8));
    seg(514, -70, 530, -70, 2, KC(0x2b2338));
    // the shelf of tapes
    s_sh = 2;
    rect(552, -82, 66, 5, KC(0x7a5236));
    s_sh = 0;
    for (int i = 0; i < 7; i++) {
        rect(556 + i * 8.5f, -104, 7, 22, i % 3 == 0 ? KC(0x2b2338) : i % 3 == 1 ? KC(0x3a3346) : KC(0x4a3d4f));
    }
    // the coat of AVRAM and the door
    s_sh = 3;
    rect(622, -112, 58, 112, KC(0x8a6248));
    s_sh = 0;
    rect(630, -104, 42, 96, KC(0x7a5640));
    ell(666, -54, 3, 3, C_BRASS);
    s_sh = 2;
    float coat[10] = {598, -104, 612, -104, 616, -40, 604, -36, 594, -40};
    poly(coat, 5, KC(0x4a5a46));
    s_sh = 0;
    // the lamp of the room
    seg(330, -178, 330, -150, 1, C_IRON);
    float lp[8] = {320, -150, 340, -150, 346, -140, 314, -140};
    poly(lp, 4, KC(0x2c3040));
}
static void room_live(float t)
{
    float rot = s_say_who == W_AVRAM ? t * 4 : 0;
    for (int i = 0; i < 2; i++) {
        float cx = 274 + i * 24;
        seg(cx - cosf(rot) * 5, -53 - sinf(rot) * 5, cx + cosf(rot) * 5, -53 + sinf(rot) * 5, 1.2f, KC(0x2b2338));
    }
    if (s_say_who == W_AVRAM) {
        glow(310, -60, 8, C_RED, 200);
    }
    float ct = flag(F_CELL) ? 41 : t, hm = ct * 0.05f, mm = ct * 0.6f;
    seg(382, -118, 382 + sinf(hm) * 6, -118 - cosf(hm) * 6, 1.6f, KC(0x2b2338));
    seg(382, -118, 382 + sinf(mm) * 9, -118 - cosf(mm) * 9, 1, KC(0x2b2338));
    glow(524, -16, 22, KC(0xff7a3a), (int)(120 + 40 * noisef(t * 5)));
    if (!flag(F_TAPE)) {
        s_sh = 1;
        float tp[8] = {596, -82, 612, -86, 614, -80, 598, -77};
        poly(tp, 4, KC(0xebe1c8));
        s_sh = 0;
    }
    glow(330, -136, 100, KC(0xffb060), 80);
    glow(330, -138, 14, C_WARM, 230);
    s_sh = 1;
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    // the rug, in front
    layer(1.12f);
    ell_a(330, 40, 120, 9, KC(0x8a3a3a), 255);
    ell_a(330, 40, 104, 6, KC(0xc8463b), 255);
}

// ---------------------------------------------------------------- THE WORKSHOP
static void shop_still(void)
{
    s_sh = 0;
    rect(-400, -400, 1500, 400, KC(0x464b60));
    vis_x();
    for (float x = vstart(-400, 22); x < vend(1100, 22); x += 22) {
        rect(x, -400, 4, 400, KC(0x3c4155));
    }
    rect(-400, 0, 1500, 120, KC(0x343748));
    for (float x = vstart(-400, 60); x < vend(1100, 60) + 30; x += 60) {
        seg(x, 0, x - 20, 120, 0.8f, KC(0x2c2f3e));
    }
    // the small window
    s_sh = 2;
    rect(456, -154, 68, 48, C_IRON);
    s_sh = 0;
    rect(460, -150, 60, 40, C_SKY1);
    seg(490, -150, 490, -110, 2, C_IRON);
    // the pegboard and the tools
    s_sh = 3;
    rect(180, -156, 230, 86, KC(0x8a7a62));
    s_sh = 0;
    for (float y = -150; y < -74; y += 10) {
        for (float x = 186; x < 406; x += 10) {
            float sx, sy;
            xf(x, y, &sx, &sy);
            plot((int)sx, (int)sy, KC(0x5a4c3a), 255);
        }
    }
    s_sh = 1;
    seg(200, -140, 200, -96, 3, KC(0x9aa3b8));
    ell(200, -142, 5, 5, KC(0x9aa3b8));
    float hm[8] = {226, -146, 250, -146, 250, -136, 226, -136};
    poly(hm, 4, KC(0x5a6070));
    seg(238, -136, 238, -96, 3, KC(0x8a5a32));
    float saw[8] = {270, -140, 330, -140, 326, -120, 270, -126};
    poly(saw, 4, KC(0xb8c0cc));
    rect(268, -144, 10, 22, KC(0x8a5a32));
    ell(360, -120, 14, 14, KC(0xd8573f));
    ell(360, -120, 8, 8, KC(0x8a7a62));
    s_sh = 0;
    // the bench
    s_sh = 3;
    rect(216, -52, 168, 8, KC(0x8a5a3a));
    s_sh = 0;
    rect(224, -44, 6, 44, KC(0x5a3a26));
    rect(370, -44, 6, 44, KC(0x5a3a26));
    rect(230, -24, 140, 4, KC(0x5a3a26));
    // an old signal lamp on the bench (PIP was made from one like it)
    s_sh = 2;
    ell(250, -60, 9, 8, KC(0x9aa3b8));
    s_sh = 0;
    ell(254, -60, 5, 5, KC(0xb8a070));
    // PIP's shelf with its charge cradle
    s_sh = 2;
    rect(428, -84, 74, 5, KC(0x7a5236));
    s_sh = 0;
    ell(465, -88, 10, 4, KC(0x2c3040));
    seg(470, -84, 490, -60, 1.2f, KC(0x1b1e28));
    seg(490, -60, 492, 0, 1.2f, KC(0x1b1e28));
    // the hook of the hand crank
    seg(540, -122, 540, -112, 2, C_IRON);
    // the crate of old parts
    s_sh = 3;
    rect(98, -40, 74, 40, KC(0xa0703f));
    s_sh = 0;
    seg(98, -20, 172, -20, 1.4f, KC(0x7a5230));
    ell(116, -44, 8, 5, KC(0xb8c0cc));
    ell(146, -44, 10, 6, C_LENSG);
    for (int i = 0; i < 4; i++) {
        seg(156 + i * 3, -50, 160 + i * 3, -42, 1, KC(0x9aa3b8));
    }
    // the door to the rim
    s_sh = 3;
    rect(14, -112, 62, 112, KC(0x2c3040));
    s_sh = 0;
    rect(22, -104, 46, 104, KC(0x3a3f52));
    ell(62, -54, 3, 3, C_BRASS);
    // the bulb
    seg(300, -178, 300, -160, 1, C_IRON);
    float sh2[8] = {290, -160, 310, -160, 318, -150, 282, -150};
    poly(sh2, 4, KC(0x2c3040));
}
static void shop_live(float t)
{
    glow(505, -140, 10, C_WHITE, 60);
    if (!flag(F_WRENCH)) {
        s_sh = 1;
        float wr[8] = {300, -56, 330, -60, 331, -57, 301, -53};
        poly(wr, 4, KC(0x9aa3b8));
        ell(333, -59, 4.5f, 4.5f, KC(0x9aa3b8));
        ell(335, -60, 2, 2, KC(0x8a5a3a));
        s_sh = 0;
    }
    if (!flag(F_CRANK)) {
        s_sh = 2;
        seg(540, -112, 540, -70, 4, KC(0x9aa3b8));
        seg(540, -70, 558, -70, 4, KC(0x9aa3b8));
        ell(558, -70, 4, 4, C_STRIPE);
        s_sh = 0;
    }
    glow(465, -90, 6, C_BLUEL, (int)(120 + 80 * sinf(t * 3)));
    if (!pip_awake()) {
        // PIP sleeps on his shelf
        draw_pip(465, -96, 1, -1, t, 0, false);
        float sx, sy;
        xf(474, -110, &sx, &sy);
        float u = fmodf(t * 0.5f, 1);
        text_world(&KF_NAME, "z", sx + u * 10, (int)(sy - u * 18), KC(0xd0e6ff), (int)(255 * (1 - u)));
        layer(1);
    }
    float fk = 0.9f + 0.1f * noisef(t * 11);
    beam(300, -150, 300, 10, 6, 110, KC(0xffc070), (int)(70 * fk));
    glow(300, -150, 12, C_WARM, 230);
    s_sh = 1;
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    layer(1.15f);
    s_sh = 3;
    float drum[8] = {660, 60, 720, 60, 716, -30, 664, -30};
    poly(drum, 4, KC(0x2a2440));
    s_sh = 0;
}

// ---------------------------------------------------------------- THE LAMP ROOM
static void lamp_back(float t)
{
    // the night through the windows (the still part leaves the panes open)
    float sx0, sy0, sx1, sy1;
    int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1;
    layer(1);
    xf(20, -175, &sx0, &sy0);
    xf(620, -42, &sx1, &sy1);
    clip_rect((int)fminf(sx0, sx1), (int)fminf(sy0, sy1), (int)fmaxf(sx0, sx1) + 1, (int)fmaxf(sy0, sy1) + 1);
    sky_bg(P_LAMP + (storm_on() ? 16 : 0), 0.72f, 0.2f, t);
    layer(0.55f);
    s_sh = 0;
    float r2[8] = {-2000, -48, 3000, -48, 3000, 200, -2000, 200};
    poly(r2, 4, C_MID);
    s_cx0 = c0;
    s_cy0 = c1;
    s_cx1 = c2;
    s_cy1 = c3;
}
static void lamp_still(void)
{
    s_sh = 0;
    kc_t wall = KC(0x171d30);
    rect(-400, -400, 1500, 225, wall);  // above the windows
    rect(-400, -175, 420, 135, wall);   // left of them
    rect(620, -175, 480, 135, wall);    // right of them
    rect(-400, -205, 1500, 30, KC(0x252c43));
    s_sh = 2;
    rect(-400, -44, 1500, 44, KC(0x252c43));
    s_sh = 0;
    vis_x();
    for (float x = vstart(10, 30); x < vend(640, 30); x += 30) {
        float sx, sy;
        xf(x, -36, &sx, &sy);
        plot((int)sx, (int)sy, C_IRONL, 255);
        xf(x, -8, &sx, &sy);
        plot((int)sx, (int)sy, C_IRONL, 255);
    }
    for (int i = 0; i <= 8; i++) {
        rect(18 + i * 75.0f, -175, 4, 133, C_IRON);
    }
    rect(16, -112, 608, 3, C_IRON);
    rect(14, -46, 612, 4, C_BRASS);
    rect(-400, 0, 1500, 120, KC(0x30364b));
    for (float x = vstart(-400, 10); x < vend(1100, 10) + 18; x += 10) {
        seg(x, 0, x - 18, 80, 0.6f, KC(0x4a5168));
    }
    // the trapdoor to the stairs
    ell(66, 8, 36, 5, KC(0x0b0e18));
    seg(32, 0, 32, -50, 2, C_BRASSD);
    seg(100, 0, 100, -50, 2, C_BRASSD);
    seg(32, -50, 100, -50, 2, C_BRASS);
    // the log book on its stand
    seg(540, 0, 540, -40, 2, C_IRON);
    s_sh = 1;
    float bk[8] = {522, -40, 560, -40, 563, -47, 519, -47};
    poly(bk, 4, KC(0xecdfc2));
    s_sh = 0;
    seg(541, -40, 541, -47, 0.8f, KC(0x8a6248));
    // the pedestal and the lens
    s_sh = 3;
    float pd[8] = {286, 0, 354, 0, 344, -34, 296, -34};
    poly(pd, 4, C_BRASS);
    s_sh = 0;
    float pds[8] = {330, 0, 354, 0, 344, -34, 326, -34};
    poly(pds, 4, C_BRASSD);
    ell(320, -34, 28, 3.5f, C_BRASSD);
    float bar[68];
    for (int i = 0; i <= 16; i++) {
        float v = i / 16.0f;
        bar[i * 2] = 320 - (38 + 10 * sinf(v * PI_F));
        bar[i * 2 + 1] = -35 - v * 110;
    }
    for (int i = 16; i >= 0; i--) {
        float v = i / 16.0f;
        int j = 33 - i;
        bar[j * 2] = 320 + (38 + 10 * sinf(v * PI_F));
        bar[j * 2 + 1] = -35 - v * 110;
    }
    poly_a(bar, 34, KC(0xe6f2ff), 62);
    for (int i = 1; i < 10; i++) {
        float y = -35 - i * 11, hw = 38 + 10 * sinf(i / 10.0f * PI_F);
        if (fabsf(y + 90) < 24) {
            continue;
        }
        float pts[18];
        for (int j = 0; j <= 8; j++) {
            float u = j / 8.0f;
            pts[j * 2] = 320 - hw + u * hw * 2;
            pts[j * 2 + 1] = y + 3 * sinf(u * PI_F);
        }
        pline(pts, 9, 1, C_GLASSD);
    }
    s_sh = 2;
    float cap[8] = {276, -145, 364, -145, 354, -156, 286, -156};
    poly(cap, 4, C_BRASS);
    s_sh = 0;
    ell(320, -157, 30, 4, C_BRASSD);
}
static void lamp_live(float t)
{
    glow(552, -52, 14, C_AMB, 110);
    int lm = lamp_mode();
    float rot = lamp_rot(t);
    for (int i = 0; i < 6; i++) {
        float a = rot * 4 + i * PI_F / 3;
        ell(320 + cosf(a) * 14, -16 + sinf(a) * 3, 2, 2, C_IRON);
    }
    if (lm == 2 && ((int)(t * 9) % 7) == 0) {
        glow(330, -20, 10, KC(0x9ad0ff), 220);  // the motor sparks
    }
    for (int k = 0; k < 4 && lm; k++) {
        float ph = rot + k * PI_F / 2, front = cosf(ph);
        if (front <= 0) {
            continue;
        }
        float bx = 320 + 44 * sinf(ph), w = 20 * front;
        ell_a(bx, -90, w, 25, C_GLASS, (int)(130 + 110 * front));
        ell_a(bx, -90, w * 0.66f, 17, C_GLASSD, 170);
        ell_a(bx, -90, w * 0.33f, 8, C_GLASSD, 170);
        if (front > 0.93f) {
            float f = (front - 0.93f) / 0.07f;
            if (f > s_flash) {
                s_flash = f;
                xf(bx, -90, &s_flash_x, &s_flash_y);
            }
        }
    }
    // the prism: cracked, out (a dark gap) or new
    if (!flag(F_OLDOUT)) {
        float ck[10] = {326, -82, 331, -74, 328, -68, 334, -60, 331, -55};
        pline(ck, 5, 0.9f, C_WHITE);
    } else if (!flag(F_PRISM_IN)) {
        rect(322, -84, 16, 30, KC(0x10141f));
    } else {
        glow(330, -70, 5, C_WHITE, (int)(120 + 100 * sinf(t * 3)));
    }
    if (lm) {
        glow(320, -90, 100, C_AMB, 55);
        glow(320, -90, 28, C_AMB, 200);
        glow(320, -90, 9, C_WARM, 255);
    }
    for (int i = 0; i < 12; i++) {
        float u = hashf(i * 3.3f), v = hashf(i * 7.7f);
        float mx = 200 + u * 240 + sinf(t * 0.3f + i) * 8, my = -170 + fmodf(v * 130 + t * 4 * (0.5f + u), 130);
        glow(mx, my, 2, C_AMB, 160);
    }
    s_sh = 1;
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, s_flash, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    layer(1.12f);
    seg(-200, -26, 860, -26, 2.2f, C_BRASS);
    vis_x();
    for (float x = vstart(-180, 92); x < vend(860, 92); x += 92) {
        seg(x, -26, x, 40, 1.8f, C_BRASSD);
    }
}

// ---------------------------------------------------------------- THE DOCK
static void dock_back(float t)
{
    sky_above_hills(P_DOCK, PLACES[P_DOCK].plx, PLACES[P_DOCK].ply, t);
    // the far haulers: lights that cross the ring slowly
    layer(0.15f);
    for (int i = 0; i < 3; i++) {
        float x = fmodf(t * (6 + i * 3) + i * 400, 1600) - 300, y = -220 + i * 26;
        if (sinf(t * 4 + i) > 0) {
            glow(x, y, 5, i == 1 ? C_RED : C_WHITE, 200);
        }
    }
    far_land(t, false);
}
static void dock_still(void)
{
    ridge_draw(&R_GND, C_GROUND);
    s_sh = 0;
    craters();
    // the landing pad
    ell(760, 8, 112, 13, KC(0x2a2d40));
    ell(760, 7, 104, 11, KC(0x3a3d52));
    ell_a(760, 7, 70, 7, KC(0xffbe5c), 60);
    // the board of departures
    seg(170, 0, 170, -80, 2.4f, C_IRON);
    s_sh = 2;
    rect(138, -114, 64, 36, KC(0x2b2338));
    s_sh = 0;
    // OREN's office
    s_sh = 3;
    rect(230, -80, 130, 80, KC(0xb8a98a));
    s_sh = 2;
    rect(224, -86, 142, 8, C_IRON);
    s_sh = 0;
    rect(318, -80, 42, 80, KC(0x9e9074));
    rect(246, -60, 34, 24, C_WINDOW);
    seg(263, -60, 263, -36, 1.2f, C_IRON);
    rect(296, -44, 18, 44, C_DOOR);
    seg(340, -86, 340, -106, 1, C_IRON);
    ell(346, -108, 8, 4, C_IRONL);
    // the crates
    s_sh = 3;
    rect(420, -30, 40, 30, KC(0xa0703f));
    rect(462, -30, 38, 30, KC(0x946638));
    rect(436, -58, 40, 28, KC(0xa0703f));
    s_sh = 0;
    seg(420, -15, 460, -15, 1.2f, KC(0x7a5230));
    seg(462, -15, 500, -15, 1.2f, KC(0x7a5230));
    seg(436, -44, 476, -44, 1.2f, KC(0x7a5230));
    // the sign back to the lighthouse
    seg(950, 0, 950, -40, 2, C_IRON);
    s_sh = 1;
    float sg[10] = {922, -52, 972, -52, 980, -44, 972, -36, 922, -36};
    poly(sg, 5, C_SIGN);
    s_sh = 0;
}
static void dock_live(float t)
{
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
    glow(170, -96, 30, C_AMB, 40);
    glow(263, -48, 36, KC(0xff9a50), (int)(110 + 30 * noisef(t * 2)));
    s_sh = 1;
    draw_oren(OREN_X, 0, 1, s_n.x > OREN_X ? 1 : -1, t, s_oren_talk > 0);
    draw_noga(s_n.x, s_n.y, 1, s_n.face, t, &s_n);
    if (pip_here()) {
        draw_pip(s_pipx, s_pipy, 1, s_pip_face, t, 0, s_pip_talk > 0);
    }
    s_sh = 0;
    prof(4);
    fg_rocks();
}

// the parts of the place now
static void place_back(float t)
{
    if (s_place >= P_CART) {
        back23(t);
        return;
    }
    if (s_place == P_RIM) {
        rim_back(t);
    } else if (s_place == P_DOCK) {
        dock_back(t);
    } else if (s_place == P_LAMP) {
        lamp_back(t);
    }
}
static void place_still(int p)
{
    layer(1);
    if (still23(p)) {
        s_sh = 0;
        return;
    }
    switch (p) {
    case P_ROOM:
        room_still();
        break;
    case P_SHOP:
        shop_still();
        break;
    case P_LAMP:
        lamp_still();
        break;
    case P_DOCK:
        dock_still();
        break;
    default:
        rim_still();
        break;
    }
    s_sh = 0;
}
static void place_live(float t)
{
    layer(1);
    if (live23(t)) {
        layer(1);
        s_sh = 0;
        return;
    }
    switch (s_place) {
    case P_ROOM:
        room_live(t);
        break;
    case P_SHOP:
        shop_live(t);
        break;
    case P_LAMP:
        lamp_live(t);
        break;
    case P_DOCK:
        dock_live(t);
        break;
    default:
        rim_live(t);
        break;
    }
    layer(1);
    s_sh = 0;
}
// the storm in front of the place: ice streaks (outside, or in the windows of the lamp room) and lightning
static void storm_fx(float t)
{
    if (!storm_on()) {
        return;
    }
    bool out = s_place == P_RIM || s_place == P_DOCK;
    if (!out && s_place != P_LAMP) {
        return;
    }
    int c0 = s_cx0, c1 = s_cy0, c2 = s_cx1, c3 = s_cy1;
    if (!out) {
        float sx0, sy0, sx1, sy1;
        layer(1);
        xf(20, -175, &sx0, &sy0);
        xf(620, -42, &sx1, &sy1);
        clip_rect((int)fminf(sx0, sx1), (int)fminf(sy0, sy1), (int)fmaxf(sx0, sx1), (int)fmaxf(sy0, sy1));
    }
    screen_mat();
    s_sh = 0;
    int n = SW * SH / 1800;
    for (int i = 0; i < n; i++) {
        float sp = 0.5f + hashf(i * 1.3f) * 0.9f, u = hashf(i * 2.1f), v = hashf(i * 3.7f),
              len = 6 + hashf(i * 5.1f) * 12;
        float x = fmodf(u * (SW + 60) - t * sp * 520, (float)(SW + 60));
        if (x < 0) {
            x += SW + 60;
        }
        x -= 30;
        float y = fmodf(v * SH + t * sp * 110, (float)SH);
        seg(x, y, x + len, y - len * 0.22f, 0.9f, KC(0xc8d4ee));
    }
    if (s_bolt_t > 0 && out) {
        set_pm(PM_ADD, KC(0xb0c4ff), (int)(s_bolt_t * 300));
        float p[8] = {0, 0, SW, 0, SW, SH, 0, SH};
        fill_s(p, 4);
        float bx = SW * (0.2f + 0.6f * hashf(floorf(s_t))), by = 0;
        float q[18];
        for (int i = 0; i < 9; i++) {
            q[i * 2] = bx + (hashf(i * 7.7f + floorf(s_t)) - 0.5f) * 40;
            q[i * 2 + 1] = by + i * SH * 0.08f;
        }
        pline(q, 9, 1.6f, C_WHITE);
    }
    s_cx0 = c0;
    s_cy0 = c1;
    s_cx1 = c2;
    s_cy1 = c3;
    layer(1);
}
static bool strip_ready(void);
static void strip_draw(void);
static void draw_place(float t)
{
    place_back(t);
    prof(1);
    if (strip_ready()) {
        strip_draw();
    } else {
        place_still(s_place);
    }
    prof(2);
    place_live(t);
    storm_fx(t);
    prof(5);
}

#include "keeper_art2.inc"
#include "keeper_art3.inc"
#include "keeper_story23.inc"
#include "keeper_modes.inc"

static void world_init(void)
{
    ridge_make(&R_FAR, -2600, 3600, 90, -30, 110, 3, 600, 0, 0);
    ridge_make(&R_MID, -2200, 3200, 70, -6, 55, 9, 500, 0, 0);
    ridge_make(&R_GND, -2700, 3500, 46, 0, 22, 17, 900, 400, 480);
}
