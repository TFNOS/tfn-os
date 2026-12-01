// RIM RUNNER: the bot. It plays the demo on the title, the PC test (it must clear each level through the touch) and the
// test on a board (store key rimrun_auto = 1). It has two parts:
//   THE REFLEX  a hop just before a small spike or a gap (and under a high gem), from the places of the things
//   THE PLANNER it plays ahead in its head: no input, or a hold of k frames and the release (a jump across), each
//               with the reflex after it; it takes the best one (gems, the gate, no hit)
// The bot only says when the finger goes down and up: the caller sends the real touch events.
#define FRAME_STEPS 4  // (one frame of 1/30 s = 4 steps)

static int bot_dist_ahead(float *dpx, float *half_px, int *kind)
{
    // the nearest spike, gap or high gem in front of the hero on its surface
    float r = surf_r(W.surf), best = 1e9f;
    int bi = -1;
    for (int i = 0; i < s_nf; i++) {
        const feat_t *f = &F[i];
        if (f->wheel != W.wh || f->surf != W.surf) {
            continue;
        }
        bool high = f->type == T_GEM && f->p && !(W.taken >> i & 1);
        if (f->type != T_SPIKE && f->type != T_GAP && !high) {
            continue;
        }
        float hp = high ? 0 : f->p * 0.5f * D2R * r;
        float d = wrapf(f->a - W.a);
        if (d < 0) {
            d += TWO_PI;
        }
        d = d * r - hp;  // (to the front edge)
        if (d > -2 * hp && d < best) {
            best = d;
            bi = i;
            *half_px = hp;
        }
    }
    if (bi < 0) {
        return -1;
    }
    *dpx = best;
    *kind = F[bi].type;
    return bi;
}
// the reflex: true = a tap now
static bool bot_reflex(void)
{
    if (W.fly || W.fall > 0 || !W.ground || W.held || W.state != PS_RUN) {
        return false;
    }
    float d, hp;
    int kind;
    if (bot_dist_ahead(&d, &hp, &kind) < 0) {
        return false;
    }
    float v = s_speed * W.speed_k;
    if (kind == T_GEM) {
        return d > 0.30f * v && d < 0.36f * v;  // (the top of the hop is at about 0.39 s)
    }
    if (2 * hp + 16 > 0.62f * v) {
        return false;  // (too long for a hop: the planner jumps across)
    }
    return d < 0.10f * v && d > -hp;
}

// one frame in the head: the input, then 4 steps
static void sim_frame(int act)
{
    if (act == 1) {
        play_press();
    } else if (act == 2) {
        play_release();
    }
    for (int k = 0; k < FRAME_STEPS; k++) {
        play_step();
    }
    W.ev = 0;
}
// a play in the head: a hold of k frames now (k = 0: no hold), then the reflex, for n frames; the score
static float bot_rollout(int k, int n)
{
    int tap_up = -1;
    int g0 = W.gems, h0 = W.hits;
    float t0 = W.t;
    for (int f = 0; f < n && W.state == PS_RUN; f++) {
        int act = 0;
        if (k > 0 && f == 0) {
            act = 1;
        } else if (k > 0 && f == k) {
            act = 2;
        } else if (tap_up == f) {
            act = 2;
        } else if ((k == 0 || f > k) && tap_up < f && bot_reflex()) {
            act = 1;
            tap_up = f + 2;
        }
        sim_frame(act);
    }
    float s = (W.gems - g0) * 100.0f - (W.hits - h0) * 700.0f;
    if (W.state == PS_CLEAR) {
        s += 3000 - (W.t - t0) * 100;
    } else if (W.state == PS_FAIL) {
        s -= 20000;
    }
    if (W.open && W.state == PS_RUN) {  // (near the gate is better)
        for (int i = 0; i < s_nf; i++) {
            if (F[i].type == T_GATE && F[i].wheel == W.wh && !W.fly) {  // (the wheel, then the surface of the gate)
                s += 60;
                if (F[i].surf == W.surf) {
                    s += 40 - absf(wrapf(F[i].a - W.a)) * 10;
                }
            }
        }
    }
    return s;
}

typedef struct {
    int hold_left;    // frames until the release of a planned hold (-1: none)
    int tap_left;     // frames until the release of a tap
    int wait;         // frames until the next plan
    int horizon;      // frames of a plan
    int kmax, kstep;  // the holds that the planner tries
    bool lite;        // the title demo: the reflex and a jump now and then
} bot_t;
static bot_t B;
static void bot_reset(bool lite)
{
    memset(&B, 0, sizeof B);
    B.hold_left = -1;
    B.tap_left = -1;
    B.lite = lite;
    B.horizon = 120;
    B.kmax = 60;
    B.kstep = 2;
}
// the planner: the best hold (0 = no hold)
static int bot_plan(void)
{
    play_t keep = W;
    bool sim0 = s_sim;
    s_sim = true;
    float best = bot_rollout(0, B.horizon);
    W = keep;
    int bk = 0;
    for (int k = 7; k <= B.kmax; k += B.kstep) {
        float s = bot_rollout(k, B.horizon);
        W = keep;
        if (s > best + 30) {
            best = s;
            bk = k;
        }
    }
    s_sim = sim0;
    return bk;
}
// one frame of the bot: 0 nothing, 1 the finger goes down, 2 the finger goes up
static int bot_frame(void)
{
    if (W.state != PS_RUN) {
        return W.held ? 2 : 0;
    }
    if (B.tap_left >= 0 && --B.tap_left < 0) {
        return 2;
    }
    if (B.hold_left >= 0) {
        if (--B.hold_left < 0) {
            return 2;
        }
        return 0;
    }
    if (W.held || W.fly || W.fall > 0) {
        return 0;
    }
    if (B.lite) {
        if (bot_reflex()) {
            B.tap_left = 1;
            return 1;
        }
        if (W.ground && ++B.wait > 110 && (esp_random() % 40) == 0) {
            B.wait = 0;
            B.hold_left = 9 + (int)(esp_random() % 16);
            return 1;
        }
        return 0;
    }
    if (B.wait > 0) {
        B.wait--;
    } else if (W.ground) {
        B.wait = 3;
        int k = bot_plan();
        if (k > 0) {
            B.hold_left = k - 1;
            return 1;
        }
    }
    if (bot_reflex()) {
        B.tap_left = 1;
        return 1;
    }
    return 0;
}
