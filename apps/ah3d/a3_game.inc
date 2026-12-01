// AFTER HOURS 3D: the play (included by app_ah3d.c). The places of the tower are Blender pictures with their depth (the
// hero and the other actors are drawn on them in 3D); each place has 1 .. 3 shots (a wide shot pans after the hero;
// the zone of the floor where the hero is picks the shot) and the shots of its close-ups. A tap on the floor walks (the
// hero finds the way on the grid of the place: no stick); a tap on a thing walks to its spot, the hero acts (a pose),
// then the rule of AFTER HOURS (a document, a close-up, an action); a tap on a way out walks to it, and when the path is
// open the door opens and the next place comes in at the way back. The rules: a3_logic.inc (the same as AFTER HOURS).

enum {
    GM_TITLE,
    GM_INTRO,
    GM_PLAY,
    GM_CU,
    GM_DOC,
    GM_JOURNAL,
    GM_MAP,
    GM_END,
    GM_NODATA
};
static int s_gm;
static float s_gm_t;
static bool s_tap_armed;  // a finger came down in this state (a tap acts only then)
static float s_rt;        // the real time (s)
static int s_lang;
#define TR(en, he) (s_lang ? (he) : (en))

// ---------------------------------------------------------------- the sounds (the order of mk_sfx.py)
enum {
    FX_WOOD,
    FX_WOOD2,
    FX_CARPET,
    FX_CARPET2,
    FX_DOOR,
    FX_PAPER,
    FX_KEY,
    FX_OK,
    FX_NO,
    FX_SLIDE,
    FX_WAKE,
    FX_ROBOT,
    FX_BEEP,
    FX_CLICK,
    FX_CLANK,
    FX_METAL,
    FX_COIN,
    FX_ALARM,
    FX_WHOOSH,
    FX_POP,
    FX_SPLASH,
    FX_N
};
static const char *const FX_NAMES[FX_N] = {"wood",  "wood2", "carpet", "carpet2", "door",   "paper", "key",
                                           "ok",    "no",    "slide",  "wake",    "robot",  "beep",  "click",
                                           "clank", "metal", "coin",   "alarm",   "whoosh", "pop",   "splash"};
static bool s_sound = true, s_music = true, s_beg;
static void fx(int id, int vol, float rate)
{
    if (s_sound) {
        tfsfx_play(id, vol, rate);
    }
}
static void tone(float f0, float f1, int ms, int vol, int wave)
{
    if (!s_sound) {
        return;
    }
    audio_voice_t v = {0};
    v.dur = (uint32_t)(ms * AUDIO_SAMPLE_RATE / 1000);
    v.f0 = f0;
    v.f1 = f1;
    v.wave = (uint8_t)wave;
    v.vol = (uint8_t)vol;
    v.shape = AUDIO_PERC;
    audio_play(&v);
}
static void chime(void)
{
    tone(880, 880, 260, 16, W_SINE);
    tone(1320, 1320, 400, 11, W_SINE);
}

// ---------------------------------------------------------------- the place now and its shots
static const a3_place_t *PL;  // the scene of the place now (T.pos)
static shot_t s_sv[3];        // its normal shots in the mode now
static int s_svk[3], s_nsv;   // (their numbers in A3_SHOT)
static shot_t s_scu;          // the close-up now
static int s_shot = -1;       // the shot on the screen (A3_SHOT)
static int s_loaded_mode = -1;
static float s_ox, s_ox_go;       // the pan of a wide shot (px from the left of the picture)
static float s_vx, s_vy;          // the view in the picture now: the pan + the tilt (px from the top left)
static float s_tilt_x, s_tilt_y;  // the tilt view now (-1 .. 1)
static float s_fade;              // 0 .. 1 black
static bool s_cut;                // a cut goes to black now
static int s_cut_shot = -1;       // the shot after the black (-1: as the function sets)
static void (*s_cut_fn)(void);    // what happens in the black
static float s_cut_speed = 4.5f;
static const shot_t *shot_now(void)
{
    if (s_shot < 0) {
        return NULL;
    }
    if (A3_SHOT[s_shot].cu != 255) {
        return s_scu.ok ? &s_scu : NULL;
    }
    for (int k = 0; k < s_nsv; k++) {
        if (s_svk[k] == s_shot) {
            return &s_sv[k];
        }
    }
    return NULL;
}
static void cam_shot(void)
{
    const shot_t *S = shot_now();
    if (!S) {
        return;
    }
    cam_set_basis(S->eye, S->R, S->U, S->F, S->f, S->w * 0.5f - s_vx, S->h * 0.5f - s_vy);
    L_SUN = vnorm(V3(S->light[0], S->light[1], S->light[2]));
    SUN_R = S->light[3];
    SUN_G = S->light[4];
    SUN_B = S->light[5];
    SKY_R = S->light[6];
    SKY_G = S->light[7];
    SKY_B = S->light[8];
    GND_R = S->light[9];
    GND_G = S->light[10];
    GND_B = S->light[11];
    SUN_K = S->light[12];
    AMB_K = S->light[13];
    RIM_K = S->light[14];
    EXPOSE = S->light[15];
}
// a point of the world on the picture of the shot now (x in the whole picture, not the screen)
static bool shot_proj(v3 p, float *ix, float *iy, float *z)
{
    const shot_t *S = shot_now();
    if (!S) {
        return false;
    }
    v3 d = vsub(p, S->eye);
    float zz = vdot(d, S->F);
    if (zz < NEARZ) {
        return false;
    }
    float iz = frcp(zz);
    *ix = S->w * 0.5f + S->f * vdot(d, S->R) * iz;
    *iy = S->h * 0.5f - S->f * vdot(d, S->U) * iz;
    *z = zz;
    return true;
}
// the side border of the tilt view of a shot (a place shot of the pack: 32 px; a close-up: none)
static int shot_mx(const shot_t *S)
{
    return S && S->h > VH ? 32 : 0;
}
static void cut_to(int shot, void (*fn)(void), float speed)
{
    s_cut = true;
    s_cut_shot = shot;
    s_cut_fn = fn;
    s_cut_speed = speed;
}
static void places_free(void)
{
    for (int k = 0; k < 3; k++) {
        shot_free(&s_sv[k]);
    }
    shot_free(&s_scu);
    s_nsv = 0;
}
// the place T.pos in the mode now: its shots and the models of its actors (false: no pictures)
static bool place_load(void)
{
    places_free();
    PL = A3_PLACE[T.pos];
    s_loaded_mode = T.mode;
    actors_load(PL);
    if (!PL) {
        ESP_LOGW(TAG, "place %d: no scene", T.pos);
        return false;
    }
    const int64_t t0 = esp_timer_get_time();
    // (a shot that does not load: the whole place loads again, up to 3 times; a place with a shot less has wrong shot
    // numbers)
    for (int t = 0; t < 3; t++) {
        int want = 0;
        for (int k = 0; k < 3; k++) {
            shot_free(&s_sv[k]);
        }
        s_nsv = 0;
        for (int k = PL->sh0; k < PL->sh0 + PL->nsh && want < 3; k++) {
            if (A3_SHOT[k].cu != 255) {
                continue;
            }
            want++;
            if (shot_load(&s_sv[s_nsv], k, T.mode)) {
                s_svk[s_nsv++] = k;
            }
        }
        if (s_nsv == want) {
            break;
        }
        ESP_LOGW(TAG, "place %d: %d of %d shots: it loads again", T.pos, s_nsv, want);
    }
    ESP_LOGI(TAG, "place %d mode %d: %d shots in %d ms", T.pos, T.mode, s_nsv,
             (int)((esp_timer_get_time() - t0) / 1000));
    (void)t0;
    return s_nsv > 0;
}
static bool in_zone(int k, float x, float z, float grow)
{
    const a3_shot_t *D = &A3_SHOT[k];
    if (!D->nzone) {
        return true;
    }
    for (int i = 0; i < D->nzone; i++) {
        if (x >= D->zone[i][0] - grow && x <= D->zone[i][2] + grow && z >= D->zone[i][1] - grow &&
            z <= D->zone[i][3] + grow) {
            return true;
        }
    }
    return false;
}
// the shot of the zone of (x, z): the shot now while the point stays near its zone, else the first shot that has it
static int shot_pick(float x, float z)
{
    if (s_shot >= 0 && A3_SHOT[s_shot].cu == 255 && in_zone(s_shot, x, z, 0.5f)) {
        for (int k = 0; k < s_nsv; k++) {
            if (s_svk[k] == s_shot) {
                return s_shot;
            }
        }
    }
    for (int k = 0; k < s_nsv; k++) {
        if (in_zone(s_svk[k], x, z, 0)) {
            return s_svk[k];
        }
    }
    return s_nsv ? s_svk[0] : -1;
}

// ---------------------------------------------------------------- the hero
enum {
    ACT_NONE,
    ACT_THING,
    ACT_EXIT
};
enum {
    AN_NONE,
    AN_TAKE,
    AN_USE,
    AN_LOOK,
    AN_PRESS,
    AN_SHAKE,
    AN_THROUGH
};
#define NPATH 48
typedef struct {
    v3 p;  // the feet (on the floor)
    float yaw;
    float ph, stride;  // the phase of the steps, the stride now (0 .. 1)
    float path[NPATH][2];
    int np, pi;
    int act, act_k;  // the action at the end of the walk (a thing, a way out: its number in A3_THING / A3_EXIT)
    float face;      // the facing for the action
    int anim;        // a pose that plays
    float anim_t;
    bool acted;    // (the pose did its action)
    float step_d;  // the way since the last step sound
    int step_n;
} hero_t;
static hero_t H;
static rig_t s_rig;
static float s_breath;
#define WALK_V 1.9f

// ---------------------------------------------------------------- the grid of a place and the way (A*)
static const a3_room_t *room_now(void)
{
    return PL ? &A3_ROOM[PL->room] : NULL;
}
static bool cell_free(int i, int j)
{
    const a3_room_t *R = room_now();
    if (!R || i < 0 || j < 0 || i >= R->nx || j >= R->nz) {
        return false;
    }
    const int k = j * R->nx + i;
    return (R->bits[k >> 3] >> (k & 7)) & 1;
}
static inline int cell_i(float x)
{
    return ifloor((x - room_now()->x0) / A3_CELL);
}
static inline int cell_j(float z)
{
    return ifloor((z - room_now()->z0) / A3_CELL);
}
static inline float cell_x(int i)
{
    return room_now()->x0 + (i + 0.5f) * A3_CELL;
}
static inline float cell_z(int j)
{
    return room_now()->z0 + (j + 0.5f) * A3_CELL;
}
static inline float dist2_(float x0, float z0, float x1, float z1)
{
    return (x0 - x1) * (x0 - x1) + (z0 - z1) * (z0 - z1);
}
// the free cell nearest to (x, z) (a square search out to 2 m)
static bool near_free(float x, float z, int *oi, int *oj)
{
    const int ci = cell_i(x), cj = cell_j(z);
    for (int r = 0; r < 10; r++) {
        float bd = 1e9f;
        int bi = -1, bj = -1;
        for (int j = cj - r; j <= cj + r; j++) {
            for (int i = ci - r; i <= ci + r; i++) {
                if (r && i != ci - r && i != ci + r && j != cj - r && j != cj + r) {
                    continue;
                }
                if (!cell_free(i, j)) {
                    continue;
                }
                float d = dist2_(cell_x(i), cell_z(j), x, z);
                if (d < bd) {
                    bd = d;
                    bi = i;
                    bj = j;
                }
            }
        }
        if (bi >= 0) {
            *oi = bi;
            *oj = bj;
            return true;
        }
    }
    return false;
}
// a straight line between two points that stays on free cells (a test each 0.08 m)
static bool line_free(float x0, float z0, float x1, float z1)
{
    const float d = fsqrt(dist2_(x0, z0, x1, z1));
    const int n = (int)(d / 0.08f) + 1;
    for (int k = 0; k <= n; k++) {
        float t = (float)k / n;
        if (!cell_free(cell_i(x0 + (x1 - x0) * t), cell_j(z0 + (z1 - z0) * t))) {
            return false;
        }
    }
    return true;
}
#define WAYMAX 12000
static float s_gg[WAYMAX];
static int16_t s_gfrom[WAYMAX];
static uint8_t s_gdone[WAYMAX];
static int32_t s_heap[WAYMAX * 2];
static float s_hkey[WAYMAX * 2];
static int s_hn;
static void hpush(int c, float k)
{
    int i = s_hn++;
    while (i > 0 && s_hkey[(i - 1) / 2] > k) {
        s_heap[i] = s_heap[(i - 1) / 2];
        s_hkey[i] = s_hkey[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    s_heap[i] = c;
    s_hkey[i] = k;
}
static int hpop(void)
{
    int top = s_heap[0];
    int c = s_heap[--s_hn];
    float k = s_hkey[s_hn];
    int i = 0;
    for (;;) {
        int a = i * 2 + 1, b = a + 1, m = i;
        float mk = k;
        if (a < s_hn && s_hkey[a] < mk) {
            m = a;
            mk = s_hkey[a];
        }
        if (b < s_hn && s_hkey[b] < mk) {
            m = b;
        }
        if (m == i) {
            break;
        }
        s_heap[i] = s_heap[m];
        s_hkey[i] = s_hkey[m];
        i = m;
    }
    s_heap[i] = c;
    s_hkey[i] = k;
    return top;
}
// the way from the hero to (x, z): A* on the grid (8 ways), then only the turns that a straight line cannot skip
static bool find_way(float x, float z)
{
    const a3_room_t *R = room_now();
    if (!R) {
        return false;
    }
    const int n = R->nx * R->nz;
    if (n > WAYMAX) {
        return false;
    }
    int si, sj, gi, gj;
    if (!near_free(H.p.x, H.p.z, &si, &sj) || !near_free(x, z, &gi, &gj)) {
        return false;
    }
    for (int k = 0; k < n; k++) {
        s_gg[k] = 1e9f;
        s_gfrom[k] = -1;
        s_gdone[k] = 0;
    }
    const int s0 = sj * R->nx + si, g0 = gj * R->nx + gi;
    s_gg[s0] = 0;
    s_hn = 0;
    hpush(s0, 0);
    static const int8_t DI[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DJ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    bool found = false;
    while (s_hn > 0 && s_hn < WAYMAX * 2 - 8) {
        const int c = hpop();
        if (s_gdone[c]) {
            continue;
        }
        s_gdone[c] = 1;
        if (c == g0) {
            found = true;
            break;
        }
        const int ci = c % R->nx, cj = c / R->nx;
        for (int d = 0; d < 8; d++) {
            const int ni = ci + DI[d], nj = cj + DJ[d];
            if (!cell_free(ni, nj)) {
                continue;
            }
            if (d >= 4 && (!cell_free(ci + DI[d], cj) || !cell_free(ci, cj + DJ[d]))) {
                continue;  // (no cut of a corner)
            }
            const int nc = nj * R->nx + ni;
            const float g = s_gg[c] + (d < 4 ? 1.0f : 1.4142f);
            if (g < s_gg[nc]) {
                s_gg[nc] = g;
                s_gfrom[nc] = (int16_t)c;
                const float hx = (float)(ni - gi), hz = (float)(nj - gj);
                hpush(nc, g + fsqrt(hx * hx + hz * hz));
            }
        }
    }
    if (!found) {
        return false;
    }
    static int16_t way[WAYMAX];
    int nw = 0;
    for (int c = g0; c >= 0 && nw < WAYMAX; c = s_gfrom[c]) {
        way[nw++] = (int16_t)c;
    }
    H.np = 0;
    H.pi = 0;
    float px = H.p.x, pz = H.p.z;
    int k = nw - 1;
    while (k > 0 && H.np < NPATH - 1) {
        int best = k - 1;
        for (int q = 0; q < k; q++) {
            const int c = way[q];
            if (line_free(px, pz, cell_x(c % R->nx), cell_z(c / R->nx))) {
                best = q;
                break;
            }
        }
        const int c = way[best];
        px = cell_x(c % R->nx);
        pz = cell_z(c / R->nx);
        H.path[H.np][0] = px;
        H.path[H.np][1] = pz;
        H.np++;
        k = best;
    }
    if (H.np && cell_free(cell_i(x), cell_j(z)) && line_free(px, pz, x, z)) {
        H.path[H.np - 1][0] = x;
        H.path[H.np - 1][1] = z;
    }
    if (!H.np) {
        H.path[0][0] = cell_free(cell_i(x), cell_j(z)) ? x : cell_x(gi);
        H.path[0][1] = cell_free(cell_i(x), cell_j(z)) ? z : cell_z(gj);
        H.np = 1;
    }
    return true;
}
static void walk_to(float x, float z, int act, int k, float face)
{
    H.act = act;
    H.act_k = k;
    H.face = face;
    H.anim = AN_NONE;
    if (!find_way(x, z)) {
        H.np = 0;
        H.act = ACT_NONE;
    }
}

// ---------------------------------------------------------------- the feedback with no text
static float s_ring_t, s_spark_t, s_fly_t, s_shake_t;
static int s_tap_x, s_tap_y, s_spark_x, s_spark_y, s_fly_item = -1, s_fly_x0, s_fly_y0;
static void spark_at(v3 c)
{
    float ix, iy, z;
    if (shot_proj(c, &ix, &iy, &z)) {
        s_spark_x = (int)(ix - s_vx);
        s_spark_y = (int)(iy - s_vy);
    } else {
        s_spark_x = OW / 2;
        s_spark_y = VH / 2;
    }
    s_spark_t = 0.9f;
}
static void bump(int vol)
{
    fx(FX_NO, vol, 1.0f);
    H.anim = AN_SHAKE;
    H.anim_t = 0;
}

// ---------------------------------------------------------------- the documents
static uint16_t *s_doc;  // the picture of the document (640 x 240, the byte order of the frame)
static int s_doc_i = -1, s_doc_next = -1;
static float s_doc_t, s_doc_wait;
static int s_doc_cu = -1, s_doc_k;  // a document from a close-up: the clue of it now
static int doc_of(int a)
{
    for (int i = 0; i < AH_NDOC; i++) {
        if (AH_DOCS[i].act == a) {
            return i;
        }
    }
    return -1;
}
static int s_gm_back = GM_PLAY;
static void open_doc(int d)
{
    if (!s_doc) {
        s_doc = heap_caps_malloc(640 * DOC_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!s_doc || !doc_load(AH_DOCS[d].file[s_lang], s_doc)) {
        return;
    }
    s_doc_i = d;
    if (s_gm != GM_DOC) {
        s_gm_back = s_gm;
    }
    s_gm = GM_DOC;
    s_gm_t = 0;
    s_tap_armed = false;
    fx(FX_PAPER, 50, 1.0f);
}

// ---------------------------------------------------------------- the actions (the rules of AFTER HOURS)
static int s_sel = -1;  // the object in the hand (-1: none)
static bool s_bag;
static int s_bag_scroll;
static void do_act_at(int a, v3 at)
{
    const ah_act_t *A = &AH_ACTS[a];
    if (A->takes && s_sel >= 0 && bit64(A->takes, s_sel)) {
        s_sel = -1;
    }
    act_apply(a);
    spark_at(at);
    for (int i = 0; i < AH_NITEM; i++) {  // (a new object flies into the bag)
        if (bit64(A->gives, i)) {
            s_fly_item = i;
            s_fly_t = 0.75f;
            s_fly_x0 = s_spark_x;
            s_fly_y0 = s_spark_y;
            break;
        }
    }
    switch (A->kind) {
    case K_TAKE:
        fx(FX_POP, 55, 1.0f);
        break;
    case K_SEE:
        tone(520, 780, 200, 10, W_SINE);
        break;
    case K_PUZZLE:
        chime();
        break;
    default:
        fx(FX_CLANK, 50, 1.0f);
        break;
    }
    if (a == A_VEND || a == A_ARCADE || a == A_COIN) {
        fx(FX_COIN, 60, 1.0f);
    }
    if (a == A_POND) {
        fx(FX_SPLASH, 60, 1.0f);
    }
    ESP_LOGI(TAG, "act %d", a);
    ah_save();
}
static char s_why[96];  // (the line under the picture: why a held object cannot act yet)
static float s_why_t;
static void hint_use_fail(int a, char *h, int len);  // (libs/advhint, in the ui file)
static bool sel_fits(int a)
{
    return s_sel >= 0 && bit64(AH_ACTS[a].need, s_sel);
}
static int cu_shot_of(int a)
{
    if (!PL) {
        return -1;
    }
    for (int k = PL->sh0; k < PL->sh0 + PL->nsh; k++) {
        if (A3_SHOT[k].cu == a) {
            return k;
        }
    }
    return -1;
}
static void open_cu(int k);
// the hero did the pose at thing ti: the console opens; a document shows again; an action that can act now acts
static void thing_act(int ti)
{
    const a3_thing_t *t = &A3_THING[ti];
    const v3 c = V3(t->c[0], t->c[1], t->c[2]);
    for (int k = 0; k < t->nact; k++) {
        const int a = t->act[k];
        const ah_act_t *A = &AH_ACTS[a];
        const int doc = doc_of(a);
        if (a == A_SEEBMS) {
            const int cu = cu_shot_of(A_SEEBMS);
            if (cu >= 0) {
                open_cu(cu);
                return;
            }
            continue;
        }
        if (is_done(a)) {
            if (doc >= 0) {
                open_doc(doc);
                return;
            }
            continue;
        }
        if (A->kind == K_USE) {
            if (!sel_fits(a)) {
                continue;
            }
            if (act_ready(a)) {
                do_act_at(a, c);
                if (doc >= 0) {
                    s_doc_next = doc;
                    s_doc_wait = 0.55f;
                }
                return;
            }
            bump(45);
            hint_use_fail(a, s_why, sizeof s_why);
            s_why_t = 2.5f;
            return;
        }
        if (A->kind == K_PUZZLE) {
            const int cu = cu_shot_of(a);
            if (cu >= 0 && act_can_try(a)) {
                open_cu(cu);
                return;
            }
            continue;
        }
        if (!act_ready(a)) {
            continue;
        }
        do_act_at(a, c);
        if (doc >= 0) {
            s_doc_next = doc;
            s_doc_wait = 0.55f;
        }
        return;
    }
    bump(s_sel >= 0 ? 40 : 25);
}

// ---------------------------------------------------------------- the ways out
static int s_go_exit = -1;      // the way out that the hero goes through now (A3_EXIT)
static int s_arr_exit = -1;     // the way in of the place now (its leaves close)
static int s_rattle_exit = -1;  // a closed way out (its leaves shake)
static float s_rattle_t;
static int s_from = -1;  // the place that the hero comes from
static void arrive(int from)
{
    // the hero comes in at the way back to `from` (facing into the room; its leaves close); else at the start
    s_arr_exit = -1;
    H.np = 0;
    H.act = ACT_NONE;
    H.anim = AN_NONE;
    if (PL) {
        for (int k = PL->e0; k < PL->e0 + PL->ne; k++) {
            if (A3_EXIT[k].to == from) {
                H.p = V3(A3_EXIT[k].x, 0, A3_EXIT[k].z);
                H.yaw = wrap_pi(A3_EXIT[k].yaw + PI_F);
                s_arr_exit = k;
                for (int q = 0; q < 2; q++) {
                    if (A3_EXIT[k].leaf[q] != 255) {
                        s_aamt[A3_EXIT[k].leaf[q]] = 1;
                    }
                }
                return;
            }
        }
        if (PL->arrive[0] != 0 || PL->arrive[1] != 0) {
            H.p = V3(PL->arrive[0], 0, PL->arrive[1]);
            H.yaw = PL->arrive[2];
            return;
        }
        H.p = V3(PL->start[0], 0, PL->start[1]);
        H.yaw = PL->start[2];
        if (PL->ne && PL->start[0] == 0 && PL->start[1] == 0) {
            H.p = V3(A3_EXIT[PL->e0].x, 0, A3_EXIT[PL->e0].z);
            H.yaw = A3_EXIT[PL->e0].yaw + PI_F;
        }
    }
}
static void enter_done(void);
static void go_done(void)
{
    // (in the black: the next place)
    const int from = T.pos;
    T.pos = (uint8_t)A3_EXIT[s_go_exit].to;
    T.seen |= 1u << T.pos;
    s_go_exit = -1;
    s_sel = -1;
    s_from = from;
    enter_done();
}
static void exit_use(int ei)
{
    const a3_exit_t *e = &A3_EXIT[ei];
    if (path_state(e->to) != 1 || !A3_PLACE[e->to]) {
        bump(50);
        s_rattle_exit = ei;
        s_rattle_t = 0.5f;
        if (!A3_PLACE[e->to]) {
            ESP_LOGW(TAG, "place %d has no scene yet", e->to);
        }
        return;
    }
    s_go_exit = ei;
    fx(e->kind == 2 ? FX_SLIDE : FX_DOOR, 60, 1.0f);
    // (the hero walks on through the way out: 1.4 m along its facing, while the leaves open; then the black)
    H.np = 1;
    H.pi = 0;
    H.path[0][0] = H.p.x + fsin(e->yaw) * 1.4f;
    H.path[0][1] = H.p.z + fcos(e->yaw) * 1.4f;
    H.anim = AN_THROUGH;
    H.anim_t = 0;
    cut_to(-1, go_done, 2.6f);
}

// ---------------------------------------------------------------- the rules of the actors
static int s_cu_act = -1;     // the action of the close-up now
static uint8_t s_pst[24];     // the state of each part of the close-up now (its order of the bake)
static int s_cpk[24], s_ncp;  // its parts (A3_PART)
static float s_solved_t;
static bool s_reboot;
static bool rule_ok(a3_rule_t r, int actor)
{
    bool v = true;
    switch (r.kind) {
    case 0:
        return true;
    case 1:
        v = is_done(r.idx);
        break;
    case 2:
        v = has_fact(r.idx);
        break;
    case 3:
        v = has_item(r.idx);
        break;
    case 4:
        v = T.mode == r.idx;
        break;
    case 5: {
        v = false;
        if (s_go_exit >= 0) {
            for (int q = 0; q < 2; q++) {
                if (PL && A3_EXIT[s_go_exit].leaf[q] == actor) {
                    v = true;
                }
            }
        }
        break;
    }
    case 6:
        v = s_solved_t > 0 || (s_cu_act >= 0 && is_done(s_cu_act));
        break;
    case 7:
        v = r.idx < s_ncp && s_pst[r.idx] >= r.val;
        break;
    case 8:
        v = r.idx < s_ncp && s_pst[r.idx] == r.val;
        break;
    }
    return r.neg ? !v : v;
}
// is actor k of the place there now (its rule, its mode)?
static bool actor_here(int k)
{
    const a3_actor_t *A = &A3_ACTOR[PL->a0 + k];
    return (A->mmask >> T.mode & 1) && rule_ok(A->show, k);
}
// the motion of the actors toward their rules (doors 1.5 / s, the parts of a close-up faster)
static int s_gantry = -1;  // the robot of the lab: the bin part where the gantry goes
static float s_gantry_t;
static void actors_step(float dt)
{
    if (!PL) {
        return;
    }
    for (int k = 0; k < PL->na && k < A3_PMAX; k++) {
        const a3_actor_t *A = &A3_ACTOR[PL->a0 + k];
        float to = 0;
        if (A->per != 255) {
            to = A->per < s_ncp ? (float)s_pst[A->per] / (A->steps ? A->steps : 1) : 0;
        } else if (A->kind == MO_GANTRY) {
            to = s_gantry >= 0 ? 1 : 0;
        } else {
            to = rule_ok(A->when, k) ? 1 : 0;
        }
        const float sp = A->cu != 255 ? 3.0f : (A->when.kind == 5 ? 2.2f : 1.2f);
        s_aamt[k] = approach(s_aamt[k], to, dt * sp);
    }
    if (s_arr_exit >= 0 && H.np == 0) {
        s_arr_exit = -1;
    }
    if (s_rattle_t > 0) {
        s_rattle_t -= dt;
    }
}

// ---------------------------------------------------------------- the robot (the cleaning robot of the open space)
static float s_rb_x, s_rb_z, s_rb_yaw;
static int s_rb_next = 1;
static void robot_reset(void)
{
    if (!PL || PL->nrobot < 2) {
        return;
    }
    s_rb_x = PL->robot[0][0];
    s_rb_z = PL->robot[0][1];
    s_rb_next = 1;
    s_rb_yaw = 0;
}
static void robot_step(float dt)
{
    if (!PL || PL->nrobot < 2) {
        return;
    }
    const float tx = PL->robot[s_rb_next][0], tz = PL->robot[s_rb_next][1];
    float dx = tx - s_rb_x, dz = tz - s_rb_z, d = fsqrt(dx * dx + dz * dz);
    if (dist2_(H.p.x, H.p.z, s_rb_x, s_rb_z) < 0.8f * 0.8f) {
        return;  // (it waits while the hero is near)
    }
    float want = fatan2_(dx, dz), turn = wrap_pi(want - s_rb_yaw);
    if (absf(turn) > 0.05f) {
        s_rb_yaw = wrap_pi(s_rb_yaw + clampf(turn, -2.5f * dt, 2.5f * dt));
        return;
    }
    float v = 0.38f * dt;
    if (d <= v) {
        s_rb_x = tx;
        s_rb_z = tz;
        s_rb_next = (s_rb_next + 1) % PL->nrobot;
        if (s_gm == GM_PLAY) {
            fx(FX_ROBOT, 22, 1.0f);
        }
        return;
    }
    s_rb_x += dx / d * v;
    s_rb_z += dz / d * v;
}

// ---------------------------------------------------------------- the poses and the walk of the hero
static void act_arrive(void)
{
    if (H.act == ACT_THING) {
        static const uint8_t POSE_AN[5] = {AN_USE, AN_TAKE, AN_USE, AN_LOOK, AN_PRESS};
        const a3_thing_t *t = &A3_THING[H.act_k];
        H.anim = POSE_AN[t->pose < 5 ? t->pose : 0];
        H.anim_t = 0;
        H.acted = false;
    } else if (H.act == ACT_EXIT) {
        exit_use(H.act_k);
    }
    H.act = ACT_NONE;
}
static void anim_step_hero(float dt)
{
    if (!H.anim) {
        return;
    }
    H.anim_t += dt;
    const float t = H.anim_t;
    switch (H.anim) {
    case AN_TAKE:
    case AN_USE:
    case AN_LOOK:
    case AN_PRESS:
        if (!H.acted && t > 0.5f) {
            H.acted = true;
            thing_act(H.act_k);
        }
        if (t > 1.0f && H.anim != AN_SHAKE) {
            H.anim = AN_NONE;
        }
        break;
    case AN_SHAKE:
        if (t > 0.9f) {
            H.anim = AN_NONE;
        }
        break;
    case AN_THROUGH:
        break;
    }
}
static void rig_make(void)
{
    rig_t *r = &s_rig;
    memset(r, 0, sizeof *r);
    r->hip = V3(H.p.x, 0.95f, H.p.z);
    r->yaw = H.yaw;
    r->light = 1;
    rig_walk(r, H.ph, H.stride, s_breath);
    const float t = H.anim_t;
    if (H.anim == AN_TAKE) {
        float k = t < 0.55f ? smooth01(t / 0.5f) : 1 - smooth01((t - 0.6f) / 0.4f);
        r->arm_r = 0.95f * k;
        r->elb_r = 0.35f * k;
        r->lean += 0.28f * k;
        r->knee_l += 0.12f * k;
        r->knee_r += 0.12f * k;
        r->head_pitch = 0.35f * k;
        r->hip.y -= 0.04f * k;
    } else if (H.anim == AN_USE) {
        float k = t < 0.55f ? smooth01(t / 0.4f) : 1 - smooth01((t - 0.65f) / 0.35f);
        r->arm_l = r->arm_r = 0.9f * k;
        r->elb_l = r->elb_r = 0.9f * k;
        r->lean += 0.1f * k;
        r->head_pitch = 0.18f * k;
    } else if (H.anim == AN_PRESS) {
        float k = t < 0.6f ? smooth01(t / 0.35f) : 1 - smooth01((t - 0.65f) / 0.35f);
        r->arm_r = 1.35f * k;
        r->elb_r = 0.4f * k + 0.15f * fsin(t * 18) * (t > 0.35f && t < 0.6f);
        r->head_pitch = -0.12f * k;
    } else if (H.anim == AN_LOOK) {
        float k = t < 0.6f ? smooth01(t / 0.3f) : 1 - smooth01((t - 0.65f) / 0.35f);
        r->head_pitch = 0.4f * k;
        r->lean += 0.12f * k;
    } else if (H.anim == AN_SHAKE) {
        r->head_yaw = 0.35f * fsin(t * 14) * (1 - t / 0.9f);
    }
}
// the wake-up in the pod (the intro): lying, sit up, turn to the room, stand at the start
#define WAKE_T 5.6f
static void rig_wake(float t)
{
    rig_t *r = &s_rig;
    memset(r, 0, sizeof *r);
    r->light = 1;
    const float a = smooth01((t - 1.6f) / 1.3f), b = smooth01((t - 3.0f) / 1.2f), c = smooth01((t - 4.3f) / 1.1f);
    r->body = PI_F * 0.5f * (1 - a);
    r->hip_l = r->hip_r = PI_F * 0.5f * a * (1 - c);
    r->knee_l = r->knee_r = PI_F * 0.5f * b * (1 - c);
    r->lean = 0.15f * a * (1 - c);
    r->yaw = PI_F - PI_F * 0.5f * b;
    const float *pod = PL ? PL->pod : NULL;
    v3 lie = pod ? V3(pod[0], pod[2], pod[1]) : V3(0.64f, 0.66f, 1.72f);
    v3 edge = vadd(lie, V3(0.42f, -0.04f, 0.06f));
    v3 stand = PL ? V3(PL->start[0], 0.95f, PL->start[1]) : V3(1.5f, 0.95f, 1.9f);
    r->hip = vlerp(vlerp(lie, edge, b), stand, c);
    r->arm_l = r->arm_r = 0.2f * a * (1 - c);
    r->elb_l = r->elb_r = 0.3f + 0.4f * a * (1 - c);
    r->out_l = r->out_r = 0.08f;
    r->head_pitch = -0.25f * (1 - a) + 0.1f * a;
    float st = smooth01((t - 2.7f) / 0.3f) * (1 - smooth01((t - 3.3f) / 0.3f));
    r->arm_l += 2.4f * st;
    r->arm_r += 2.4f * st;
    r->out_l += 0.35f * st;
    r->out_r += 0.35f * st;
}
static void hero_step(float dt)
{
    float moving = 0;
    if (H.np > 0 && H.pi < H.np && (!H.anim || H.anim == AN_THROUGH)) {
        const float tx = H.path[H.pi][0], tz = H.path[H.pi][1];
        float dx = tx - H.p.x, dz = tz - H.p.z, d = fsqrt(dx * dx + dz * dz);
        float want = fatan2_(dx, dz), turn = wrap_pi(want - H.yaw);
        H.yaw = wrap_pi(H.yaw + clampf(turn, -9.0f * dt, 9.0f * dt));
        float v = WALK_V * dt * clampf(1.2f - absf(turn) * 0.8f, 0.15f, 1);
        if (H.anim == AN_THROUGH) {
            v *= 0.8f;
        }
        if (d <= v) {
            H.p.x = tx;
            H.p.z = tz;
            H.pi++;
        } else {
            H.p.x += dx / d * v;
            H.p.z += dz / d * v;
        }
        moving = v / (WALK_V * dt);
        H.step_d += v;
        if (H.step_d > 0.36f) {
            H.step_d = 0;
            fx(FX_CARPET + (H.step_n++ & 1), 26, 0.95f + 0.1f * frand());
        }
        if (H.pi >= H.np) {
            H.np = 0;
        }
    } else if (H.np == 0 && H.act && !H.anim) {
        float turn = wrap_pi(H.face - H.yaw);
        H.yaw = wrap_pi(H.yaw + clampf(turn, -8.0f * dt, 8.0f * dt));
        if (absf(turn) < 0.08f) {
            act_arrive();
        }
    }
    H.stride = approach(H.stride, moving > 0 ? clampf(moving, 0.5f, 1) : 0, dt * 5);
    H.ph += (H.stride > 0.05f ? 7.6f : 0) * dt;
    if (H.ph > TAU_F * 100) {
        H.ph -= TAU_F * 100;
    }
    anim_step_hero(dt);
}
// the shot by the zone of the hero; the pan of a wide shot (the hero near the middle of the screen)
static void shot_follow(float dt)
{
    if (s_cut || (s_gm != GM_PLAY && s_gm != GM_END)) {
        return;
    }
    const int k = shot_pick(H.p.x, H.p.z);
    if (k >= 0 && k != s_shot && s_go_exit < 0) {
        cut_to(k, NULL, 6.0f);
        return;
    }
    const shot_t *S = shot_now();
    if (S && S->w > OW) {
        float ix, iy, z;
        const int mx = shot_mx(S);
        if (shot_proj(V3(H.p.x, 0.9f, H.p.z), &ix, &iy, &z)) {
            s_ox_go = clampf(ix - OW * 0.5f, (float)mx, (float)(S->w - OW - mx));
        }
        s_ox += (s_ox_go - s_ox) * clampf(dt * 2.5f, 0, 1);
    } else {
        s_ox = s_ox_go = 0;
    }
}
// the view in the picture (s_vx, s_vy): the pan, and the tilt view (it shows
// more of the room in the tilted direction): a tilt of the board to a side (that side goes down) moves the view to
// that side, up to the border of the picture; the zero is the position of the board at the start of the game
static void view_step(float dt)
{
    float gx = 0, gy = 0;
    if (s_gm == GM_PLAY && !s_cut && imu_ok()) {
        float tx, ty;
        imu_tilt_logical(&tx, &ty);
        const float ux = clampf((absf(tx) - 0.03f) / (0.14f - 0.03f), 0, 1),
                    uy = clampf((absf(ty) - 0.03f) / (0.14f - 0.03f), 0, 1);
        gx = (tx > 0 ? 1 : -1) * ux * ux * (3 - 2 * ux);
        gy = (ty > 0 ? 1 : -1) * uy * uy * (3 - 2 * uy);
    }
    s_tilt_x += (gx - s_tilt_x) * clampf(dt * 4, 0, 1);
    s_tilt_y += (gy - s_tilt_y) * clampf(dt * 4, 0, 1);
    const shot_t *S = shot_now();
    if (!S) {
        s_vx = s_vy = 0;
        return;
    }
    const int mx = shot_mx(S), my = S->h > VH ? (S->h - VH) / 2 : 0;
    s_vx = clampf(s_ox + s_tilt_x * mx, 0, (float)(S->w > OW ? S->w - OW : 0));
    s_vy = clampf(my + s_tilt_y * my, 0, (float)(S->h > VH ? S->h - VH : 0));
}
static void pan_to_hero(void)
{
    const shot_t *S = shot_now();
    s_ox = s_ox_go = 0;
    if (!S || S->w <= OW) {
        return;
    }
    float ix, iy, z;
    cam_shot();
    const int mx = shot_mx(S);
    if (shot_proj(V3(H.p.x, 0.9f, H.p.z), &ix, &iy, &z)) {
        s_ox = s_ox_go = clampf(ix - OW * 0.5f, (float)mx, (float)(S->w - OW - mx));
    } else {
        s_ox = s_ox_go = (float)mx;
    }
}
static void cut_step(float dt)
{
    if (!s_cut) {
        s_fade = approach(s_fade, 0, dt * 4);
        return;
    }
    s_fade = approach(s_fade, 1, dt * s_cut_speed);
    if (s_fade >= 1) {
        s_cut = false;
        if (s_cut_fn) {
            void (*f)(void) = s_cut_fn;
            s_cut_fn = NULL;
            f();
        }
        if (s_cut_shot >= 0) {
            s_shot = s_cut_shot;
            pan_to_hero();
        }
        s_cut_shot = -1;
    }
}

// ---------------------------------------------------------------- the taps of the play
// the tap id near the finger: the pixel itself, else the nearest thing or way out within 12 px (a fat finger)
static int pick_id(const shot_t *S, int ix, int iy, int lo, int hi)
{
    if (ix >= 0 && ix < S->w && iy >= 0 && iy < S->h) {
        const int id = S->ids[iy * S->w + ix];
        if (id >= lo && id < hi) {
            return id;
        }
    }
    int best = 0, bd = 13 * 13;
    for (int dy = -12; dy <= 12; dy += 2) {
        for (int dx = -12; dx <= 12; dx += 2) {
            const int x = ix + dx, y = iy + dy;
            if (x < 0 || x >= S->w || y < 0 || y >= S->h) {
                continue;
            }
            const int id = S->ids[y * S->w + x];
            if (id >= lo && id < hi && dx * dx + dy * dy < bd) {
                bd = dx * dx + dy * dy;
                best = id;
            }
        }
    }
    return best;
}
typedef struct {
    int16_t x, y, e;
} sign_t;  // (the signs of the ways out on the screen: a3_ui.inc draws them)
static sign_t s_sign[12];
static int s_nsign;
// a tap on a way out (its sign or its door): the hero walks there. A second tap on the same way out within 0.45 s skips
// the walk: the hero is at the
// way out at once and goes through with a quick fade. A closed way: the walk goes on (the hero tries the door there).
static int s_dt_exit = -1;
static float s_dt_t;
static void exit_tap(int ei)
{
    const a3_exit_t *e = &A3_EXIT[ei];
    if (s_dt_exit == ei && s_rt - s_dt_t < 0.45f && path_state(e->to) == 1 && A3_PLACE[e->to]) {
        s_dt_exit = -1;
        H.np = 0;
        H.act = ACT_NONE;
        H.anim = AN_NONE;
        H.p = V3(e->x, 0, e->z);
        H.yaw = e->yaw;
        s_go_exit = ei;
        fx(e->kind == 2 ? FX_SLIDE : FX_DOOR, 60, 1.0f);
        cut_to(-1, go_done, 7.0f);
        return;
    }
    s_dt_exit = ei;
    s_dt_t = s_rt;
    walk_to(e->x, e->z, ACT_EXIT, ei, e->yaw);
}
static void tap_play(int x, int y)
{
    const shot_t *S = shot_now();
    if (!S || !PL || (H.anim && H.anim != AN_SHAKE) || s_cut || s_go_exit >= 0) {
        return;
    }
    const int ix = x + (int)(s_vx + 0.5f), iy = y + (int)(s_vy + 0.5f);
    // 1: a thing that is an actor (not in the tap map): its middle on the screen
    for (int k = PL->t0; k < PL->t0 + PL->nt; k++) {
        const a3_thing_t *t = &A3_THING[k];
        if (t->tap == 255 || !actor_here(t->tap)) {
            continue;
        }
        const a3_actor_t *A = &A3_ACTOR[PL->a0 + t->tap];
        float sx, sy, z;
        if (!shot_proj(V3(A->px, A->py + s_amod[t->tap].rad * 0.5f, A->pz), &sx, &sy, &z)) {
            continue;
        }
        const float r = 18 + S->f * s_amod[t->tap].rad / z;
        if ((sx - ix) * (sx - ix) + (sy - iy) * (sy - iy) < r * r) {
            walk_to(t->x, t->z, ACT_THING, k, t->yaw);
            return;
        }
    }
    // 2: a sign of a way out right under the finger (its drawn disc; it may be at the edge: the way is out of the
    // view); the thing or the way out right under the finger; a sign near the finger; the things and the ways out near
    // the finger (a fat finger)
    int id = 0;
    for (int pass = 0; pass < 2; pass++) {
        const int r = pass ? 26 : 20;
        if (pass == 1 && ix >= 0 && ix < S->w && iy >= 0 && iy < S->h && S->ids[iy * S->w + ix] >= 10 &&
            S->ids[iy * S->w + ix] < 70) {
            id = S->ids[iy * S->w + ix];
            break;
        }
        for (int k = 0; k < s_nsign; k++) {
            if ((s_sign[k].x - x) * (s_sign[k].x - x) + (s_sign[k].y - y) * (s_sign[k].y - y) < r * r) {
                exit_tap(s_sign[k].e);
                return;
            }
        }
    }
    if (!id) {
        id = pick_id(S, ix, iy, 10, 70);
    }
    if (id >= 10 && id < 50) {
        for (int k = PL->t0; k < PL->t0 + PL->nt; k++) {
            if (A3_THING[k].id == id) {
                walk_to(A3_THING[k].x, A3_THING[k].z, ACT_THING, k, A3_THING[k].yaw);
                return;
            }
        }
    }
    if (id >= 50 && id < 70) {
        for (int k = PL->e0; k < PL->e0 + PL->ne; k++) {
            if (A3_EXIT[k].id == id) {
                exit_tap(k);
                return;
            }
        }
    }
    // 3: the floor (or the floor under a thing): the depth of the pixel gives its place in the world
    if (ix < 0 || ix >= S->w || iy < 0 || iy >= S->h) {
        return;
    }
    const uint32_t z16 = S->px[iy * S->w + ix] >> 16;
    if (z16 <= 1) {
        return;
    }
    const float zz = ZK / (float)z16;
    const float u = (ix + 0.5f - S->w * 0.5f) / S->f, v = (S->h * 0.5f - iy - 0.5f) / S->f;
    v3 d = vadd(S->F, vadd(vmul(S->R, u), vmul(S->U, v)));
    v3 p = vadd(S->eye, vmul(d, zz));
    walk_to(p.x, p.z, ACT_NONE, 0, 0);
}
