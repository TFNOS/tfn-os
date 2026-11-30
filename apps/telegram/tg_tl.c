// TELEGRAM: the TL reader and writer (tg_tl.h)
#include "tg_tl.h"
#include <string.h>
#include "tg_schema.inc"

#define DEPTH_MAX 24

// ---------------------------------------------------------------- the reader
void tl_rinit(tl_r *r, const void *b, int n)
{
    r->p = b;
    r->end = r->p + (n > 0 ? n : 0);
    r->bad = false;
}
static bool need(tl_r *r, int n)
{
    if (r->bad || n < 0 || r->end - r->p < n) {
        r->bad = true;
        r->p = r->end;
        return false;
    }
    return true;
}
uint32_t tl_u32(tl_r *r)
{
    if (!need(r, 4)) {
        return 0;
    }
    uint32_t v = (uint32_t)r->p[0] | (uint32_t)r->p[1] << 8 | (uint32_t)r->p[2] << 16 | (uint32_t)r->p[3] << 24;
    r->p += 4;
    return v;
}
uint64_t tl_u64(tl_r *r)
{
    uint64_t lo = tl_u32(r);
    return lo | (uint64_t)tl_u32(r) << 32;
}
double tl_f64(tl_r *r)
{
    uint64_t v = tl_u64(r);
    double d;
    memcpy(&d, &v, 8);
    return d;
}
void tl_raw(tl_r *r, void *out, int n)
{
    if (!need(r, n)) {
        if (out) {
            memset(out, 0, (size_t)(n > 0 ? n : 0));
        }
        return;
    }
    if (out) {
        memcpy(out, r->p, (size_t)n);
    }
    r->p += n;
}
const uint8_t *tl_bytes(tl_r *r, int *len)
{
    *len = 0;
    if (!need(r, 1)) {
        return NULL;
    }
    int n = r->p[0], head = 1;
    if (n == 254) {
        if (!need(r, 4)) {
            return NULL;
        }
        n = r->p[1] | r->p[2] << 8 | r->p[3] << 16;
        head = 4;
    }
    int all = head + n;
    all += -all & 3;  // (padding to 4 bytes)
    if (!need(r, all)) {
        return NULL;
    }
    const uint8_t *s = r->p + head;
    r->p += all;
    *len = n;
    return s;
}
int tl_str(tl_r *r, char *out, int max)
{
    int n;
    const uint8_t *s = tl_bytes(r, &n);
    if (out && max > 0) {
        int k = n < max - 1 ? n : max - 1;
        if (k < n) {
            while (k > 0 && (s[k] & 0xC0) == 0x80) {
                k--;  // (a cut on a whole letter)
            }
        }
        if (s && k > 0) {
            memcpy(out, s, (size_t)k);
        }
        out[k > 0 ? k : 0] = 0;
    }
    return n;
}
int tl_vec(tl_r *r)
{
    if (tl_u32(r) != TL_VECTOR) {
        r->bad = true;
        return -1;
    }
    int n = (int)tl_u32(r);
    if (n < 0 || n > 100000) {
        r->bad = true;
        return -1;
    }
    return n;
}

const uint8_t *tl_desc(uint32_t cons)
{
    int lo = 0, hi = TG_NCONS - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (TG_CONS[m] == cons) {
            return TG_DESC + TG_OFF[m];
        }
        if (TG_CONS[m] < cons) {
            lo = m + 1;
        } else {
            hi = m - 1;
        }
    }
    return NULL;
}

static bool skip_obj(tl_r *r, int depth);

static bool skip_one(tl_r *r, int k, int depth)
{
    switch (k) {
    case TK_INT:
        tl_raw(r, NULL, 4);
        break;
    case TK_LONG:
    case TK_DOUBLE:
        tl_raw(r, NULL, 8);
        break;
    case TK_I128:
        tl_raw(r, NULL, 16);
        break;
    case TK_I256:
        tl_raw(r, NULL, 32);
        break;
    case TK_STR: {
        int n;
        tl_bytes(r, &n);
        break;
    }
    case TK_TRUE:
        break;
    case TK_OBJ:
        return skip_obj(r, depth + 1);
    default:
        r->bad = true;
        break;
    }
    return !r->bad;
}
static bool skip_val(tl_r *r, int kind, int depth)
{
    if (kind & TK_VEC) {
        int n = tl_vec(r);
        for (int i = 0; i < n && !r->bad; i++) {
            skip_one(r, kind & 15, depth);
        }
        return !r->bad;
    }
    return skip_one(r, kind & 15, depth);
}

bool tl_open_id(tl_r *r, tl_o *o, uint32_t cons)
{
    memset(o, 0, sizeof *o);
    o->cons = cons;
    o->d = tl_desc(cons);
    if (!o->d) {
        r->bad = true;
        return false;
    }
    o->n = *o->d++;
    return !r->bad;
}
bool tl_open(tl_r *r, tl_o *o)
{
    uint32_t c = tl_u32(r);
    return tl_open_id(r, o, c);
}
int tl_next(tl_r *r, tl_o *o)
{
    while (o->i < o->n && !r->bad) {
        const int i = o->i++;
        const uint8_t k = *o->d++;
        uint8_t c = 0;
        if (k & TK_COND) {
            c = *o->d++;
        }
        if ((k & 15) == TK_FLAGS) {
            uint32_t v = tl_u32(r);
            if (o->nfl < 4) {
                o->fl[o->nfl++] = v;
            }
            continue;
        }
        if ((k & TK_COND) && !(o->fl[(c >> 5) & 3] >> (c & 31) & 1)) {
            continue;
        }
        o->kind = k & ~TK_COND;
        return i;
    }
    return -1;
}
void tl_skipf(tl_r *r, tl_o *o)
{
    skip_val(r, o->kind, 1);
}
void tl_close(tl_r *r, tl_o *o)
{
    while (tl_next(r, o) >= 0) {
        skip_val(r, o->kind, 1);
    }
}

static bool skip_obj(tl_r *r, int depth)
{
    if (depth > DEPTH_MAX) {
        r->bad = true;
        return false;
    }
    tl_o o;
    if (!tl_open(r, &o)) {
        return false;
    }
    while (tl_next(r, &o) >= 0) {
        skip_val(r, o.kind, depth);
    }
    return !r->bad;
}
bool tl_skip(tl_r *r)
{
    return skip_obj(r, 0);
}

// ---------------------------------------------------------------- the writer
void tl_winit(tl_w *w, void *b, int max)
{
    w->p = b;
    w->n = 0;
    w->max = max;
    w->bad = false;
}
void tl_wraw(tl_w *w, const void *b, int n)
{
    if (w->bad || n < 0 || w->n + n > w->max) {
        w->bad = true;
        return;
    }
    if (b) {
        memcpy(w->p + w->n, b, (size_t)n);
    } else {
        memset(w->p + w->n, 0, (size_t)n);
    }
    w->n += n;
}
void tl_wu32(tl_w *w, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    tl_wraw(w, b, 4);
}
void tl_wu64(tl_w *w, uint64_t v)
{
    tl_wu32(w, (uint32_t)v);
    tl_wu32(w, (uint32_t)(v >> 32));
}
void tl_wstr(tl_w *w, const void *s, int n)
{
    if (n < 0) {
        n = (int)strlen(s);
    }
    uint8_t h[4];
    int head;
    if (n < 254) {
        h[0] = (uint8_t)n;
        head = 1;
    } else {
        h[0] = 254;
        h[1] = (uint8_t)n;
        h[2] = (uint8_t)(n >> 8);
        h[3] = (uint8_t)(n >> 16);
        head = 4;
    }
    tl_wraw(w, h, head);
    tl_wraw(w, s, n);
    int pad = -(head + n) & 3;
    tl_wraw(w, NULL, pad);
}
