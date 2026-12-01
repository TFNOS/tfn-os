// AFTER HOURS 3D: the actors (included by app_ah3d.c). The meshes come from Blender (a3_scene.c, made by the bake): the
// hero in parts with joints (the pelvis, the torso, the head, the arms, the legs), the cleaning robot, and the actors
// of each place (a thing to take, a door leaf, a lid, a moving part of a close-up), each from its pivot. The rig puts
// the hero together in each frame from a few angles (the walk, the wake-up in the pod, the poses). An actor of a place
// shows by its rule (an action done, a fact, the mode) and moves by its motion (a slide, a turn round its pivot, a spin,
// a bob, the gantry of the lab). The engine frame: x right, y up, z forward; the hero faces +z.

static model_t s_hpart[PT_HERO_N];  // the hero and the robot (the whole time)
#define A3_PMAX 64                  // the actors of one place
static model_t s_amod[A3_PMAX];
static float s_aamt[A3_PMAX];     // the motion of each actor now (0 .. 1, or the steps of a part)
static int s_mbase_v, s_mbase_t;  // (the models of the place start here)
enum {
    M_LETTER_UNUSED,
    M_XCOUNT
};

static void mesh_model(int mi, model_t *m)
{
    static const uint8_t MAT[5] = {MT_MATTE, MT_PLASTIC, MT_METAL, MT_GLASS, MT_GLOW};
    const a3_mesh_t *P = &A3_MESH[mi];
    memset(m, 0, sizeof *m);
    if (s_mnv + P->nv > MMAXV || s_mnt + P->nt > MMAXT) {
        ESP_LOGW(TAG, "no room for mesh %d", mi);
        return;
    }
    m->v0 = s_mnv;
    m->t0 = s_mnt;
    m->nv = P->nv;
    m->nt = P->nt;
    for (int i = 0; i < P->nv; i++) {
        const a3_vert_t *v = &A3_VERT[P->v0 + i];
        mv_t *o = &s_mv[s_mnv + i];
        o->x = v->x * (1.0f / 2000);
        o->y = v->y * (1.0f / 2000);
        o->z = v->z * (1.0f / 2000);
        o->nx = v->nx;
        o->ny = v->ny;
        o->nz = v->nz;
        o->r = v->r;
        o->g = v->g;
        o->b = v->b;
        o->ao = 255;
        o->mat = MAT[v->mat < 5 ? v->mat : 0];
        float r = fsqrt(o->x * o->x + o->y * o->y + o->z * o->z);
        if (r > m->rad) {
            m->rad = r;
        }
    }
    for (int i = 0; i < P->nt; i++) {
        s_mt[s_mnt + i] = (tri_t){A3_TRI[P->t0 + i][0], A3_TRI[P->t0 + i][1], A3_TRI[P->t0 + i][2]};
    }
    s_mnv += P->nv;
    s_mnt += P->nt;
}
// the hero and the robot (at the start of the app)
static void parts_load(void)
{
    for (int p = 0; p < PT_HERO_N; p++) {
        mesh_model(p, &s_hpart[p]);
    }
    s_mbase_v = s_mnv;
    s_mbase_t = s_mnt;
}
// the actors of a place (at its start)
static void actors_load(const a3_place_t *P)
{
    s_mnv = s_mbase_v;
    s_mnt = s_mbase_t;
    for (int k = 0; k < A3_PMAX; k++) {
        memset(&s_amod[k], 0, sizeof s_amod[k]);
        s_aamt[k] = 0;
    }
    // (the light cache keeps a slot by the address of its model: the models of a new place are new meshes at the same
    // addresses, so all the slots start again)
    memset(s_lslot, 0, sizeof s_lslot);
    s_lc_used = 0;
    if (!P) {
        return;
    }
    for (int k = 0; k < P->na && k < A3_PMAX; k++) {
        mesh_model(A3_ACTOR[P->a0 + k].mesh, &s_amod[k]);
    }
}

// ---------------------------------------------------------------- the rig of the hero
typedef struct {
    v3 hip;                // the place of the pelvis joint (the world)
    float yaw;             // the facing (0 = +z)
    float body;            // the turn of the whole body round the hip joint (0 upright, pi/2 lying on the back)
    float lean;            // the torso forward (+) round the waist
    float hip_l, hip_r;    // the legs forward (+)
    float knee_l, knee_r;  // the knees bent (+)
    float arm_l, arm_r;    // the arms forward (+)
    float out_l, out_r;    // the arms out to the side (+)
    float elb_l, elb_r;    // the elbows bent (+)
    float head_yaw, head_pitch;
    float light;  // the light of the place (1 = the light of the shot)
    float fill;   // a fill toward white (0 .. 0.15): the hero reads in a dark place
} rig_t;

static void xf_rs(xf_t *o, const xf_t *a, v3 t, float yaw, float pitch, float roll)
{
    xf_t b;
    xf_make(&b, t, yaw, pitch, roll, V3(1, 1, 1));
    xf_mul(o, a, &b);
}
static inline v3 jnt(int p)
{
    return V3(A3_MESH[p].jx, A3_MESH[p].jy, A3_MESH[p].jz);
}
static inline v3 jrel(int child, int parent)
{
    return vsub(jnt(child), jnt(parent));
}
// the hero of the rig: each part from its parent (the light cache: one slot for each part)
static void hero_draw(const rig_t *r)
{
    xf_t root, pelvis, torso, w, up;
    xf_make(&root, r->hip, r->yaw, -r->body, 0, V3(1, 1, 1));
    pelvis = root;
    const float tint = r->light;
    dl_model_s(&s_hpart[PT_PELVIS], &pelvis, tint, r->fill, 0);
    xf_rs(&torso, &pelvis, jrel(PT_TORSO, PT_PELVIS), 0, r->lean, 0);
    dl_model_s(&s_hpart[PT_TORSO], &torso, tint, r->fill, 1);
    xf_rs(&w, &torso, jrel(PT_HEAD, PT_TORSO), r->head_yaw, r->head_pitch, 0);
    dl_model_s(&s_hpart[PT_HEAD], &w, tint, r->fill, 2);
    for (int side = 0; side < 2; side++) {
        const int ua = side ? PT_UARM_R : PT_UARM_L, la = side ? PT_LARM_R : PT_LARM_L;
        const float sg = side ? 1.0f : -1.0f;
        xf_rs(&up, &torso, jrel(ua, PT_TORSO), 0, -(side ? r->arm_r : r->arm_l), sg * (side ? r->out_r : r->out_l));
        dl_model_s(&s_hpart[ua], &up, tint, r->fill, 3 + side);
        xf_rs(&w, &up, jrel(la, ua), 0, -(side ? r->elb_r : r->elb_l), 0);
        dl_model_s(&s_hpart[la], &w, tint, r->fill, 5 + side);
    }
    for (int side = 0; side < 2; side++) {
        const int th = side ? PT_THIGH_R : PT_THIGH_L, sh = side ? PT_SHIN_R : PT_SHIN_L;
        xf_rs(&up, &pelvis, jrel(th, PT_PELVIS), 0, -(side ? r->hip_r : r->hip_l), 0);
        dl_model_s(&s_hpart[th], &up, tint, r->fill, 7 + side);
        xf_rs(&w, &up, jrel(sh, th), 0, side ? r->knee_r : r->knee_l, 0);
        dl_model_s(&s_hpart[sh], &w, tint, r->fill, 9 + side);
    }
}

// the walk: the phase of the steps and the length of the stride (0 still .. 1 a full walk); breath = a slow phase
static void rig_walk(rig_t *r, float ph, float k, float breath)
{
    const float s = fsin(ph), c = fcos(ph);
    r->hip_l = s * 0.42f * k;
    r->hip_r = -s * 0.42f * k;
    r->knee_l = (0.12f + 0.55f * clampf(-fsin(ph - 0.9f), 0, 1)) * k;
    r->knee_r = (0.12f + 0.55f * clampf(fsin(ph - 0.9f), 0, 1)) * k;
    r->arm_l = -s * 0.32f * k;
    r->arm_r = s * 0.32f * k;
    r->elb_l = 0.2f + 0.25f * k + 0.1f * clampf(-s, 0, 1) * k;
    r->elb_r = 0.2f + 0.25f * k + 0.1f * clampf(s, 0, 1) * k;
    r->out_l = r->out_r = 0.06f;
    r->lean = 0.06f * k + 0.015f * fsin(breath);
    r->hip.y -= (0.035f * absf(c) - 0.01f) * k;
    r->head_pitch = 0.04f * k;
}

// a glass pane (a tint, darker, and a sheen, more at the top) through the 4 corners of the world
static void glass_quad(const v3 *c, int tint, int sheen)
{
    int id[4], is[4];
    for (int k = 0; k < 4; k++) {
        v3 q = xf_pt(&C.w2c, c[k]);
        id[k] = pv_add_cam(q, (float)tint, 0, 0);
        is[k] = pv_add_cam(q, (float)(k >= 2 ? sheen : sheen / 3), 0, 0);
    }
    dl_tri(id[0], id[1], id[2], DK_DARK, 0);
    dl_tri(id[0], id[2], id[3], DK_DARK, 0);
    dl_tri(is[0], is[1], is[2], DK_ADD, AC_CYAN);
    dl_tri(is[0], is[2], is[3], DK_ADD, AC_CYAN);
}

// the frame of actor k of the place now with its motion amount a (and the time t for the spin and the bob)
static void actor_xf(const a3_actor_t *A, float a, float t, v3 off, xf_t *x)
{
    float r[9];
    v3 at = V3(A->px, A->py, A->pz);
    switch (A->kind) {
    case MO_SLIDE:
        at = vadd(at, V3(A->vx * a, A->vy * a, A->vz * a));
        rot_y(r, 0);
        break;
    case MO_SWING:
        rot_y(r, A->ang * a);
        break;
    case MO_SWING_X:
        rot_x(r, A->ang * a);
        break;
    case MO_SWING_Y:
        rot_z(r, A->ang * a);
        break;
    case MO_SPIN:
        rot_y(r, A->ang * t);
        break;
    case MO_BOB:
        at.y += A->vy * fsin(t * TAU_F * A->ang);
        rot_y(r, 0.06f * fsin(t * 1.3f));
        break;
    default:
        rot_y(r, 0);
        break;
    }
    memcpy(x->r, r, sizeof r);
    x->t = vadd(at, off);
}
