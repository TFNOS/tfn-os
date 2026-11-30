// AFTER HOURS 3D: the close-ups of the puzzles (included by app_ah3d.c after a3_game.inc). A close-up is a shot of the
// place (a Blender camera on the puzzle) with its parts in the tap map; the parts that move are actors of the close-up
// (the books slide out, the faders slide, the valves turn, the beads of the foosball slide, the cables plug in, the
// gantry of the lab goes over a bin, the keys of the BMS sit in their sockets). The answers are the answers of AFTER
// HOURS: MAYA's door = 2006 (the cake: 20 years, the calendar: 2026); the books = the whale, the watch, the hive (b1 b3
// b6); the robot = the bin with the star of the napkin (bin20: the back row, at the left); the old server = HX-01 (u3);
// the foosball = red 7, blue 5; the locker = the 4th of the top row (l3); the stage = cyan (red 0, green 2, blue 2); the
// valves = the servers open, the offices closed, the roof half (2 0 1); the core = NIGHT, SERVICE, DRILL, DAY (the
// ports p0..p3 are DA SE NI DR); the tape = 2006-03-14 (t4).

static int s_cu_ret = -1;  // the shot after the close-up
static char s_code[8];
static int s_seq;
static float s_err_t, s_press_t, s_flash;
static int s_err_part = -1, s_press_part = -1;
static int s_mode_cu = -1;  // (the mode of the picture of the close-up)
static const char PATCH_PORT[4] = {MO_DA, MO_SE, MO_NI, MO_DR};
static const char PATCH_ORDER[4] = {MO_NI, MO_SE, MO_DR, MO_DA};
static const uint8_t SOCK_ACT[4] = {255, A_SETDAY, A_SETDRILL, A_SETSERVICE};
static const uint8_t SOCK_ITEM[4] = {255, I_DAYKEY, I_DRILLKEY, I_SERVICEKEY};
static const char *const MODE_NAME[4] = {"NI", "DA", "DR", "SE"};

static int cpart(const char *name)
{
    for (int k = 0; k < s_ncp; k++) {
        if (!strcmp(A3_PART[s_cpk[k]].name, name)) {
            return k;
        }
    }
    return -1;
}
static void cu_ready(void)
{
    // (in the black: the picture of the close-up, its parts, the state of the puzzle)
    shot_load(&s_scu, s_cut_shot >= 0 ? s_cut_shot : s_shot, T.mode);
    s_mode_cu = T.mode;
}
static void open_cu(int k)
{
    if (!PL) {
        return;
    }
    s_cu_ret = s_shot;
    s_cu_act = A3_SHOT[k].cu;
    s_ncp = 0;
    for (int i = PL->p0; i < PL->p0 + PL->np && s_ncp < 24; i++) {
        if (A3_PART[i].cu == k) {
            s_cpk[s_ncp++] = i;
        }
    }
    memset(s_pst, 0, sizeof s_pst);
    memset(s_code, 0, sizeof s_code);
    s_seq = 0;
    s_solved_t = 0;
    s_err_t = 0;
    s_press_t = 0;
    s_reboot = false;
    s_gantry = -1;
    if (s_cu_act == A_STAGE) {
        for (int i = 0; i < 3; i++) {
            char n[4] = {'f', (char)('0' + i), 0, 0};
            const int p = cpart(n);
            if (p >= 0) {
                s_pst[p] = 1;
            }
        }
    }
    if (s_cu_act == A_SEEBMS && act_ready(A_SEEBMS)) {
        act_apply(A_SEEBMS);
    }
    // (the movers start at their state)
    for (int a = 0; a < PL->na && a < A3_PMAX; a++) {
        if (A3_ACTOR[PL->a0 + a].cu == k) {
            const a3_actor_t *A = &A3_ACTOR[PL->a0 + a];
            s_aamt[a] =
                    A->per != 255 ? (float)s_pst[A->per] / (A->steps ? A->steps : 1) : (rule_ok(A->when, a) ? 1 : 0);
        }
    }
    s_gm = GM_CU;
    s_gm_t = 0;
    s_tap_armed = false;
    cut_to(k, cu_ready, 5.0f);
    fx(FX_CLICK, 40, 1.0f);
}
static void place_back(void)
{
    // (in the black: back from a close-up; the mode changed at the console: the place in the new mode)
    shot_free(&s_scu);
    if (T.mode != s_loaded_mode) {
        place_load();
    }
}
static void close_cu(void)
{
    s_gm = GM_PLAY;
    s_gm_t = 0;
    s_tap_armed = false;
    s_cu_act = -1;
    s_ncp = 0;
    s_gantry = -1;
    cut_to(s_cu_ret, place_back, 5.0f);
}
static void cu_wrong(int k)
{
    s_err_t = 0.5f;
    s_err_part = k;
    fx(FX_NO, 55, 1.0f);
}
static void cu_solved(void)
{
    s_solved_t = 1.1f;
    fx(FX_OK, 65, 1.0f);
}
static void set_mode(int m)
{
    T.mode = (uint8_t)m;
    s_flash = 0.5f;
    fx(m == MO_DR ? FX_ALARM : FX_WHOOSH, 65, 1.0f);
    shot_load(&s_scu, s_shot, T.mode);  // (the console in the light of the new mode)
    s_mode_cu = T.mode;
    ah_save();
}
// the part of the close-up near the finger (14 px: a fat finger finds its part), -1: none
static int cu_part_at(int x, int y)
{
    const shot_t *S = shot_now();
    if (!S) {
        return -1;
    }
    int best = -1, bd = 15 * 15;
    for (int dy = -14; dy <= 14; dy += 2) {
        for (int dx = -14; dx <= 14; dx += 2) {
            const int px = x + dx, py = y + dy;
            if (px < 0 || px >= S->w || py < 0 || py >= S->h) {
                continue;
            }
            const int id = S->ids[py * S->w + px];
            if (id < 100 || dx * dx + dy * dy >= bd) {
                continue;
            }
            for (int k = 0; k < s_ncp; k++) {
                if (A3_PART[s_cpk[k]].id == id) {
                    bd = dx * dx + dy * dy;
                    best = k;
                }
            }
        }
    }
    return best;
}
static bool books_ok(void)
{
    for (int k = 0; k < s_ncp; k++) {
        const char *n = A3_PART[s_cpk[k]].name;
        if (n[0] != 'b') {
            continue;
        }
        const bool want = !strcmp(n, "b1") || !strcmp(n, "b3") || !strcmp(n, "b6");
        if ((s_pst[k] != 0) != want) {
            return false;
        }
    }
    return true;
}
static int pst(const char *name)
{
    const int k = cpart(name);
    return k >= 0 ? s_pst[k] : -1;
}
static void cu_tap(int x, int y)
{
    if (s_solved_t > 0) {
        return;
    }
    const int k = cu_part_at(x, y);
    if (k < 0) {
        return;
    }
    const a3_part_t *P = &A3_PART[s_cpk[k]];
    const char *n = P->name;
    s_press_t = 0.25f;
    s_press_part = k;
    switch (s_cu_act) {
    case A_FDOOR: {
        if (n[0] != 'k') {
            return;
        }
        const char ch = n[1];
        fx(FX_KEY, 70, 1.0f + 0.04f * (ch & 7));
        const size_t len = strlen(s_code);
        if (ch == '*' || ch == 'C') {
            s_code[0] = 0;
            return;
        }
        if (ch == '#' || ch == 'O') {
            if (!strcmp(s_code, "2006")) {
                cu_solved();
            } else {
                cu_wrong(-1);
                s_err_t = 0.9f;
            }
            return;
        }
        if (len < 4) {
            s_code[len] = ch;
            s_code[len + 1] = 0;
        }
        if (strlen(s_code) == 4) {
            if (!strcmp(s_code, "2006")) {
                cu_solved();
            } else {
                cu_wrong(-1);
                s_err_t = 0.9f;
            }
        }
        return;
    }
    case A_BOOKS:
        if (n[0] != 'b') {
            return;
        }
        s_pst[k] = !s_pst[k];
        fx(FX_CLICK, 50, 1.0f);
        if (books_ok()) {
            cu_solved();
        }
        return;
    case A_ROBOT:
        if (s_gantry >= 0 || strncmp(n, "bin", 3)) {
            return;
        }
        s_gantry = k;
        s_gantry_t = 0;
        fx(FX_CLANK, 45, 1.0f);
        return;
    case A_OLDSERVER:
        if (!strcmp(n, "u3")) {
            cu_solved();
        } else {
            cu_wrong(k);
        }
        return;
    case A_FOOSBALL:
        if (strcmp(n, "red") && strcmp(n, "blue")) {
            return;
        }
        s_pst[k] = (uint8_t)((s_pst[k] + 1) % 10);
        fx(FX_CLICK, 50, 1.0f);
        if (pst("red") == 7 && pst("blue") == 5) {
            cu_solved();
        }
        return;
    case A_LOCKER:
        if (!strcmp(n, "l3")) {
            cu_solved();
        } else {
            cu_wrong(k);
        }
        return;
    case A_STAGE:
        if (n[0] != 'f') {
            return;
        }
        if (y < (P->y0 + P->y1) / 2) {
            if (s_pst[k] < 2) {
                s_pst[k]++;
            }
        } else if (s_pst[k] > 0) {
            s_pst[k]--;
        }
        fx(FX_CLICK, 50, 1.0f);
        if (pst("f0") == 0 && pst("f1") == 2 && pst("f2") == 2) {
            cu_solved();
        }
        return;
    case A_VALVES:
        if (n[0] != 'v') {
            return;
        }
        s_pst[k] = (uint8_t)((s_pst[k] + 1) % 3);
        fx(FX_METAL, 55, 1.0f);
        if (pst("v0") == 2 && pst("v1") == 0 && pst("v2") == 1) {
            cu_solved();
        }
        return;
    case A_PATCH: {
        if (n[0] != 'p') {
            return;
        }
        const int i = n[1] - '0';
        if (i < 0 || i > 3 || s_pst[k]) {
            return;
        }
        if (PATCH_PORT[i] == PATCH_ORDER[s_seq]) {
            s_pst[k] = 1;
            s_seq++;
            fx(FX_CLANK, 55, 1.0f);
            if (s_seq == 4) {
                cu_solved();
            }
        } else {
            for (int q = 0; q < s_ncp; q++) {
                s_pst[q] = 0;
            }
            s_seq = 0;
            cu_wrong(k);
        }
        return;
    }
    case A_TAPES:
        if (!strcmp(n, "t4")) {
            cu_solved();
        } else {
            cu_wrong(k);
        }
        return;
    case A_SEEBMS: {
        int m = -1;
        for (int i = 0; i < 4; i++) {
            if (!strcmp(n + 1, MODE_NAME[i])) {
                m = i;
            }
        }
        if (n[0] == 'm' && m >= 0) {
            if (m == T.mode) {
                fx(FX_BEEP, 40, 1.0f);
                return;
            }
            if (!mode_open(m)) {
                cu_wrong(k);
                return;
            }
            fx(FX_BEEP, 50, 1.0f);
            set_mode(m);
            return;
        }
        if (n[0] == 's' && m > 0) {
            const int a = SOCK_ACT[m];
            if (is_done(a)) {
                fx(FX_CLICK, 40, 1.0f);
                return;
            }
            if (has_item(SOCK_ITEM[m]) && act_ready(a)) {
                if (s_sel == SOCK_ITEM[m]) {
                    s_sel = -1;
                }
                act_apply(a);
                fx(FX_CLANK, 70, 1.0f);
                ah_save();
                return;
            }
            cu_wrong(k);
            return;
        }
        if (!strcmp(n, "reboot")) {
            if (act_ready(A_REBOOT)) {
                s_reboot = true;
                s_solved_t = 2.2f;
                fx(FX_WHOOSH, 75, 1.0f);
                fx(FX_OK, 65, 1.0f);
            } else {
                cu_wrong(k);
            }
        }
        return;
    }
    }
}
static void cu_step(float dt)
{
    if (s_err_t > 0) {
        s_err_t -= dt;
    }
    if (s_press_t > 0) {
        s_press_t -= dt;
    }
    if (s_flash > 0) {
        s_flash -= dt;
    }
    if (s_err_t <= 0 && s_cu_act == A_FDOOR && strlen(s_code) == 4 && s_solved_t <= 0) {
        s_code[0] = 0;
    }
    if (s_cu_act == A_ROBOT && s_gantry >= 0) {
        s_gantry_t += dt;
        if (s_gantry_t > 1.3f) {
            if (!strcmp(A3_PART[s_cpk[s_gantry]].name, "bin20")) {
                cu_solved();
                s_gantry_t = -99;
            } else {
                fx(FX_NO, 45, 1.0f);
                s_gantry = -1;
            }
        }
    }
    if (s_solved_t > 0 && (s_solved_t -= dt) <= 0) {
        const int a = s_reboot ? A_REBOOT : s_cu_act;
        const bool reboot = s_reboot;
        const int th = PL ? PL->t0 : 0;
        close_cu();
        do_act_at(a, PL && PL->nt ? V3(A3_THING[th].c[0], A3_THING[th].c[1], A3_THING[th].c[2]) : V3(0, 1, 0));
        if (reboot) {
            T.mode = MO_DA;
            s_flash = 1.0f;
            ah_save();
            chime();
        }
        s_gantry = -1;
    }
}
// the clue documents of each close-up (the actions that show them): the button of the clue in a close-up shows them
static int cu_clues(int *out)
{
    static const uint8_t CU_CLUE[][3] = {
            {A_FDOOR, A_CAKE, 255},    {A_BOOKS, A_ENVELOPE, 255},    {A_ROBOT, A_NAPKIN, 255},
            {A_OLDSERVER, A_LOG, 255}, {A_FOOSBALL, A_PHOTO, 255},    {A_LOCKER, A_NOTE, 255},
            {A_STAGE, A_POSTER, 255},  {A_VALVES, A_WHITEBOARD, 255}, {A_PATCH, A_ARCADE, A_EPISODE},
            {A_TAPES, A_INVOICE, 255},
    };
    int n = 0;
    for (int i = 0; i < (int)(sizeof CU_CLUE / sizeof CU_CLUE[0]); i++) {
        if (CU_CLUE[i][0] != s_cu_act) {
            continue;
        }
        for (int k = 1; k < 3; k++) {
            const int a = CU_CLUE[i][k];
            if (a == 255 || !is_done(a)) {
                continue;
            }
            const int d = doc_of(a);
            if (d >= 0) {
                out[n++] = d;
            }
        }
    }
    return n;
}
