// AFTER HOURS 3D: the rules engine of AFTER HOURS (made by a script that is not in this tree from the rules engine
// of AFTER HOURS; do not edit). The tables: a3_rules.inc. Included by app_ah3d.c.
#ifndef AH_SAVE
#define AH_SAVE A3_DIR "save.bin"
#endif
#include "a3_rules.inc"

typedef struct {
    uint8_t pos, mode;                   // the place; the mode of the building (MO_NI, MO_DA, MO_DR, MO_SE)
    uint64_t bits;                       // the objects in the bag (bit = item) and the facts (bit AH_NITEM + fact)
    uint64_t done;                       // the actions that were done (bit = action)
    uint32_t seen;                       // the places that the player knows (the map)
} ah_state_t;

static ah_state_t T;
// (a 64-bit shift by a variable needs a libgcc function on the board that the ABI of an app file does not have)
static inline bool bit64(uint64_t v, int i) { const uint32_t w = i < 32 ? (uint32_t)v : (uint32_t)(v >> 32); return (w >> (i & 31)) & 1; }
static inline uint64_t one64(int i) { return i < 32 ? (uint64_t)(1u << i) : (uint64_t)(1u << (i - 32)) << 32; }
static inline bool has_item(int i) { return bit64(T.bits, i); }
static inline bool has_fact(int f) { return bit64(T.bits, AH_BIT_FACT(f)); }
static inline bool is_done(int a) { return bit64(T.done, a); }
static inline bool mode_ok(uint8_t mmask) { return (mmask >> T.mode) & 1; }
static inline bool need_ok(uint64_t need) { return (T.bits & need) == need; }

static void ah_new(void)
{
    memset(&T, 0, sizeof T);
    T.pos = AH_START;
    T.mode = AH_START_MODE;
    T.bits = AH_START_BITS;
    T.seen = 1u << AH_START;
}

// a path from the place now to `to`: -1 = no such path; 0 = closed; 1 = open
static int path_state(int to)
{
    for (int i = 0; i < AH_NPATH; i++) {
        const ah_path_t *p = &AH_PATHS[i];
        if (!((p->a == T.pos && p->b == to) || (p->b == T.pos && p->a == to))) continue;
        return need_ok(p->need) && mode_ok(p->mmask) ? 1 : 0;
    }
    return -1;
}

// can action a act now (all that it needs is here, and the mode)? It ignores the place.
static bool act_ready(int a)
{
    const ah_act_t *A = &AH_ACTS[a];
    return !is_done(a) && need_ok(A->need) && mode_ok(A->mmask);
}
// can the close-up of a puzzle open now? Its objects and its mode must be here; its clues need not be (a player can
// find the answer without the clue)
static bool act_can_try(int a)
{
    const ah_act_t *A = &AH_ACTS[a];
    return !is_done(a) && need_ok(A->need & ~AH_CLUE_MASK) && mode_ok(A->mmask);
}
static void act_apply(int a)
{
    const ah_act_t *A = &AH_ACTS[a];
    T.bits |= A->gives;
    T.bits &= ~A->takes;
    T.done |= one64(a);
}

// the mode keys: can the console set mode m?
static bool mode_open(int m)
{
    return AH_MODE_FACT[m] < 0 || has_fact(AH_MODE_FACT[m]);
}

// the places that the player can walk to now from here (the map): a breadth search through the open paths
static uint32_t reachable_now(void)
{
    uint32_t got = 1u << T.pos, front = got;
    const uint8_t keep = T.pos;
    while (front) {
        uint32_t next = 0;
        for (int p = 0; p < AH_NPLACE; p++) {
            if (!(front >> p & 1)) continue;
            T.pos = (uint8_t)p;
            for (int q = 0; q < AH_NPLACE; q++)
                if (!(got >> q & 1) && path_state(q) == 1) next |= 1u << q;
        }
        got |= next;
        front = next;
    }
    T.pos = keep;
    return got;
}

// the way from the place now to `goal` (a breadth search): the places after this one, in order; open_only: only the
// paths that are open now. The count of the places (0: no way).
static int way_to(int goal, uint8_t *way, int maxn, bool open_only)
{
    int8_t from[AH_NPLACE];
    uint8_t q[AH_NPLACE];
    memset(from, -1, sizeof from);
    const uint8_t keep = T.pos;
    uint32_t got = 1u << keep;
    int qh = 0, qt = 0;
    q[qt++] = keep;
    while (qh < qt) {
        const int p = q[qh++];
        T.pos = (uint8_t)p;
        for (int n = 0; n < AH_NPLACE; n++) {
            if (got >> n & 1) continue;
            const int st = path_state(n);
            if (st == 1 || (!open_only && st == 0)) { from[n] = (int8_t)p; got |= 1u << n; q[qt++] = (uint8_t)n; }
        }
    }
    T.pos = keep;
    if (!(got >> goal & 1) || goal == keep) return 0;
    int n = 0;
    uint8_t rev[AH_NPLACE];
    for (int p = goal; p != keep && n < AH_NPLACE; p = from[p]) rev[n++] = (uint8_t)p;
    const int m = n < maxn ? n : maxn;
    for (int i = 0; i < m; i++) way[i] = rev[n - 1 - i];
    return m;
}

// the next goal for a hint: the first action of the best way through that is not done
static int next_goal(void)
{
    for (int i = 0; i < AH_NORDER; i++)
        if (!is_done(AH_ORDER[i])) return AH_ORDER[i];
    return -1;
}

// ---------------------------------------------------------------- the save
// The saved game and the settings are a small file on the SD card (the data pack is there too). Not the NVS: on a board
// with a full NVS a new key is not written, so the game and the BEGINNER setting would not stay.
typedef struct {
    char magic[4];                       // "AHS1"
    uint8_t has, pos, mode;              // has: a game to go on with
    uint8_t lang, snd, mus, beg, spare;  // the settings of the panel (snd, mus: 0 = ON)
    uint32_t seen, b0, b1, d0, d1;
} ah_file_t;
static ah_file_t s_file;

static void file_read(void)
{
    memset(&s_file, 0, sizeof s_file);
    FILE *f = fopen(AH_SAVE, "rb");
    if (f) {
        if (fread(&s_file, 1, sizeof s_file, f) != sizeof s_file) memset(&s_file, 0, sizeof s_file);
        fclose(f);
    }
    if (memcmp(s_file.magic, "AHS1", 4)) memset(&s_file, 0, sizeof s_file);
}
static void file_write(void)
{
    memcpy(s_file.magic, "AHS1", 4);
    FILE *f = fopen(AH_SAVE, "wb");
    if (!f) { ESP_LOGW(TAG, "cannot write %s", AH_SAVE); return; }
    fwrite(&s_file, 1, sizeof s_file, f);
    fclose(f);
}
static void ah_save(void)
{
    s_file.has = 1;
    s_file.pos = T.pos;
    s_file.mode = T.mode;
    s_file.b0 = (uint32_t)T.bits;
    s_file.b1 = (uint32_t)(T.bits >> 32);
    s_file.d0 = (uint32_t)T.done;
    s_file.d1 = (uint32_t)(T.done >> 32);
    s_file.seen = T.seen;
    file_write();
}
static void ah_forget(void)              // (the end: the next start is a new game)
{
    s_file.has = 0;
    file_write();
}
static bool ah_load(void)
{
    file_read();
    if (!s_file.has) return false;
    ah_new();
    T.pos = (uint8_t)(s_file.pos % AH_NPLACE);
    T.mode = (uint8_t)(s_file.mode & 3);
    T.bits = (uint64_t)s_file.b0 | (uint64_t)s_file.b1 << 32;
    T.done = (uint64_t)s_file.d0 | (uint64_t)s_file.d1 << 32;
    T.seen = s_file.seen | 1u << T.pos;
    if (!T.bits) T.bits = AH_START_BITS;
    return T.pos != AH_GOAL;
}
