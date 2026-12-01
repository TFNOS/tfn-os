// TELEGRAM: the MTProto 2.0 session (tg_mt.h). The rules: https://core.telegram.org/mtproto (the auth key, the
// description of the protocol, the service messages).
#include "tg_mt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_heap_caps.h"
#include "miniz.h"
#include "tg_crypto.h"
#include "tfnet/tfnet.h"
#ifdef ESP_PLATFORM
#include "esp_log.h"
#define TG_LOG(...) ESP_LOGI("tg", __VA_ARGS__)
#else
#define TG_LOG(...)                                                                                                    \
    do {                                                                                                               \
        if (getenv("TG_LOG")) {                                                                                        \
            printf("tg: " __VA_ARGS__);                                                                                \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)
#endif

#define RX_MAX     (1024 * 1024)  // the biggest frame of the server
#define TX_MAX     (64 * 1024)
#define LAYER_INIT 0xda9b0d0du  // invokeWithLayer
#define INIT_CONN  0xc1cd5ea9u  // initConnection
#define TGC_ping   0x7abe77ecu  // ping (a function: not in the table of the types)
#include "tg_schema.inc"

// the DH prime of Telegram (2048 bits): the server must give this one (no prime test on the board)
static const uint8_t DH_PRIME[256] = {
        0xc7, 0x1c, 0xae, 0xb9, 0xc6, 0xb1, 0xc9, 0x04, 0x8e, 0x6c, 0x52, 0x2f, 0x70, 0xf1, 0x3f, 0x73, 0x98, 0x0d,
        0x40, 0x23, 0x8e, 0x3e, 0x21, 0xc1, 0x49, 0x34, 0xd0, 0x37, 0x56, 0x3d, 0x93, 0x0f, 0x48, 0x19, 0x8a, 0x0a,
        0xa7, 0xc1, 0x40, 0x58, 0x22, 0x94, 0x93, 0xd2, 0x25, 0x30, 0xf4, 0xdb, 0xfa, 0x33, 0x6f, 0x6e, 0x0a, 0xc9,
        0x25, 0x13, 0x95, 0x43, 0xae, 0xd4, 0x4c, 0xce, 0x7c, 0x37, 0x20, 0xfd, 0x51, 0xf6, 0x94, 0x58, 0x70, 0x5a,
        0xc6, 0x8c, 0xd4, 0xfe, 0x6b, 0x6b, 0x13, 0xab, 0xdc, 0x97, 0x46, 0x51, 0x29, 0x69, 0x32, 0x84, 0x54, 0xf1,
        0x8f, 0xaf, 0x8c, 0x59, 0x5f, 0x64, 0x24, 0x77, 0xfe, 0x96, 0xbb, 0x2a, 0x94, 0x1d, 0x5b, 0xcd, 0x1d, 0x4a,
        0xc8, 0xcc, 0x49, 0x88, 0x07, 0x08, 0xfa, 0x9b, 0x37, 0x8e, 0x3c, 0x4f, 0x3a, 0x90, 0x60, 0xbe, 0xe6, 0x7c,
        0xf9, 0xa4, 0xa4, 0xa6, 0x95, 0x81, 0x10, 0x51, 0x90, 0x7e, 0x16, 0x27, 0x53, 0xb5, 0x6b, 0x0f, 0x6b, 0x41,
        0x0d, 0xba, 0x74, 0xd8, 0xa8, 0x4b, 0x2a, 0x14, 0xb3, 0x14, 0x4e, 0x0e, 0xf1, 0x28, 0x47, 0x54, 0xfd, 0x17,
        0xed, 0x95, 0x0d, 0x59, 0x65, 0xb4, 0xb9, 0xdd, 0x46, 0x58, 0x2d, 0xb1, 0x17, 0x8d, 0x16, 0x9c, 0x6b, 0xc4,
        0x65, 0xb0, 0xd6, 0xff, 0x9c, 0xa3, 0x92, 0x8f, 0xef, 0x5b, 0x9a, 0xe4, 0xe4, 0x18, 0xfc, 0x15, 0xe8, 0x3e,
        0xbe, 0xa0, 0xf8, 0x7f, 0xa9, 0xff, 0x5e, 0xed, 0x70, 0x05, 0x0d, 0xed, 0x28, 0x49, 0xf4, 0x7b, 0xf9, 0x59,
        0xd9, 0x56, 0x85, 0x0c, 0xe9, 0x29, 0x85, 0x1f, 0x0d, 0x81, 0x15, 0xf6, 0x35, 0xb1, 0x05, 0xee, 0x2e, 0x4e,
        0x15, 0xd0, 0x4b, 0x24, 0x54, 0xbf, 0x6f, 0x4f, 0xad, 0xf0, 0x34, 0xb1, 0x04, 0x03, 0x11, 0x9c, 0xd8, 0xe3,
        0xb9, 0x2f, 0xcc, 0x5b};

#include "tg_keys.inc"

struct tg_s {
    tn_conn_t *c;
    tg_auth_t a;
    uint8_t key_id[8];
    uint64_t session, last_id;
    int seq;
    int api_id;
    bool inited;  // initConnection was sent on this link
    volatile bool *cancel;
    tg_update_fn on_update;
    void *ctx;
    uint8_t *rx, *tx, *q, *res;  // the frame that came, the frame that goes, the request now, the result
    int rxn, qn, resn, rescap;
    uint64_t want;  // the msg_id of the request that waits for its result
    int got;        // 0 = waits, 1 = the result, -1 = an RPC error
    bool resend;
    uint64_t acks[24];
    int nack;
    int ecode;
    char err[96];
};

static void *big(int n)
{
    void *p = heap_caps_malloc((size_t)n, MALLOC_CAP_SPIRAM);
    return p ? p : malloc((size_t)n);
}

const char *tg_dc_ip(int dc, bool test)
{
    static const char *const PROD[5] = {"149.154.175.53", "149.154.167.51", "149.154.175.100", "149.154.167.91",
                                        "91.108.56.130"};
    static const char *const TEST[3] = {"149.154.175.10", "149.154.167.40", "149.154.175.117"};
    if (test) {
        return dc >= 1 && dc <= 3 ? TEST[dc - 1] : TEST[1];
    }
    return dc >= 1 && dc <= 5 ? PROD[dc - 1] : PROD[1];
}
int64_t tg_now(const tg_t *t)
{
    return (int64_t)time(NULL) + t->a.toff;
}

tg_t *tg_new(int api_id, tg_update_fn on_update, void *ctx)
{
    tg_t *t = big(sizeof *t);
    if (!t) {
        return NULL;
    }
    memset(t, 0, sizeof *t);
    t->api_id = api_id;
    t->on_update = on_update;
    t->ctx = ctx;
    t->rx = big(RX_MAX);
    t->tx = big(TX_MAX + 1100);
    t->q = big(TX_MAX);
    if (!t->rx || !t->tx || !t->q) {
        tg_free(t);
        return NULL;
    }
    return t;
}
void tg_free(tg_t *t)
{
    if (!t) {
        return;
    }
    tg_disconnect(t);
    heap_caps_free(t->rx);
    heap_caps_free(t->tx);
    heap_caps_free(t->q);
    heap_caps_free(t->res);
    memset(t->a.key, 0, sizeof t->a.key);
    heap_caps_free(t);
}
const char *tg_err(const tg_t *t)
{
    return t->err;
}
int tg_ecode(const tg_t *t)
{
    return t->ecode;
}
void tg_auth_get(const tg_t *t, tg_auth_t *a)
{
    *a = t->a;
}

static bool fail(tg_t *t, int code, const char *e)
{
    t->ecode = code;
    snprintf(t->err, sizeof t->err, "%s", e);
    TG_LOG("fault: %s", e);
    return false;
}

// ---------------------------------------------------------------- the frames ("intermediate": a length, then the data)
static bool send_frame(tg_t *t, const uint8_t *d, int n)
{
    uint8_t h[4] = {(uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16), (uint8_t)(n >> 24)};
    if (!t->c || tn_write(t->c, h, 4) != 4 || tn_write(t->c, d, n) != n) {
        return fail(t, 0, "THE LINK TO TELEGRAM BROKE");
    }
    return true;
}
static bool read_all(tg_t *t, uint8_t *b, int n, int timeout_ms)
{
    int got = 0;
    while (got < n) {
        int r = tn_read(t->c, b + got, n - got, got ? 20000 : timeout_ms);
        if (r == TN_ETIME && !got) {
            return false;  // (nothing came: not a fault)
        }
        if (r <= 0) {
            return fail(t, 0, r == 0 ? "TELEGRAM CLOSED THE LINK" : "THE LINK TO TELEGRAM BROKE");
        }
        got += r;
    }
    return true;
}
// 1 = a frame in t->rx (t->rxn), 0 = nothing came in timeout_ms, -1 = a fault
static int recv_frame(tg_t *t, int timeout_ms)
{
    uint8_t h[4];
    t->err[0] = 0;
    if (!t->c) {
        return -1;
    }
    if (!read_all(t, h, 4, timeout_ms)) {
        return t->err[0] ? -1 : 0;
    }
    int n = (int)((uint32_t)h[0] | (uint32_t)h[1] << 8 | (uint32_t)h[2] << 16 | (uint32_t)h[3] << 24);
    if (n < 4 || n > RX_MAX) {
        fail(t, 0, "A BAD FRAME FROM TELEGRAM");
        return -1;
    }
    if (!read_all(t, t->rx, n, 20000)) {
        if (!t->err[0]) {
            fail(t, 0, "THE LINK TO TELEGRAM BROKE");
        }
        return -1;
    }
    t->rxn = n;
    if (n == 4) {  // a fault of the transport: a negative number
        int32_t code = (int32_t)((uint32_t)t->rx[0] | (uint32_t)t->rx[1] << 8 | (uint32_t)t->rx[2] << 16 |
                                 (uint32_t)t->rx[3] << 24);
        char e[64];
        snprintf(e, sizeof e,
                 code == -404   ? "TELEGRAM DOES NOT KNOW THE KEY (%d)"
                 : code == -429 ? "TOO MANY LINKS (%d)"
                                : "TELEGRAM SAYS %d",
                 (int)code);
        fail(t, -code, e);
        return -1;
    }
    return 1;
}

static uint64_t new_msg_id(tg_t *t)
{
    // the time of the server * 2^32 + a part of a second; a multiple of 4; more than the last one
    static uint32_t frac;
    frac += 0x01000000;
    uint64_t id = ((uint64_t)tg_now(t) << 32) | (frac & ~3u);
    if (id <= t->last_id) {
        id = t->last_id + 4;
    }
    t->last_id = id;
    return id;
}

// ---------------------------------------------------------------- the messages with no key (the creation of the key)
static bool plain_call(tg_t *t, const uint8_t *body, int n, tl_r *res)
{
    tl_w w;
    tl_winit(&w, t->tx, TX_MAX);
    tl_wu64(&w, 0);
    tl_wu64(&w, new_msg_id(t));
    tl_wu32(&w, (uint32_t)n);
    tl_wraw(&w, body, n);
    if (w.bad || !send_frame(t, t->tx, w.n)) {
        return false;
    }
    int r = recv_frame(t, 15000);
    if (r <= 0) {
        return r == 0 ? fail(t, 0, "TELEGRAM DOES NOT ANSWER") : false;
    }
    tl_rinit(res, t->rx, t->rxn);
    if (tl_u64(res) != 0) {
        return fail(t, 0, "A BAD ANSWER OF TELEGRAM");
    }
    tl_u64(res);  // (its msg_id)
    int len = (int)tl_u32(res);
    if (res->bad || len > res->end - res->p) {
        return fail(t, 0, "A BAD ANSWER OF TELEGRAM");
    }
    res->end = res->p + len;
    return true;
}

static void sha1_2(const void *a, int na, const void *b, int nb, uint8_t out[20])
{
    uint8_t buf[96];
    memcpy(buf, a, (size_t)na);
    memcpy(buf + na, b, (size_t)nb);
    tg_sha1(buf, na + nb, out);
}

// the state of one key exchange (make_key and its steps)
typedef struct {
    uint8_t nonce[16], snonce[16], nn[32];
    const tg_rsa_t *key;
    uint8_t pb[4], qb[4], pqbuf[8];
    int pql;
    uint8_t tk[32], tiv[32];  // the temporary AES key and IV
    uint32_t g;
} mk_t;
static tg_bn s_mk_p, s_mk_ga, s_mk_lo, s_mk_hi;  // the DH prime, g_a and the limits of g_a and g_b
static uint8_t s_mk_ans[1024];                   // the DH answer (decrypted in place)

// 1. req_pq_multi -> resPQ: the key of the server, p and q
static bool mk_pq(tg_t *t, mk_t *m, uint8_t *body, int nbody)
{
    tl_w w;
    tl_r r;
    tl_winit(&w, body, nbody);
    tl_wu32(&w, 0xbe7e8ef1u);
    tl_wraw(&w, m->nonce, 16);
    if (!plain_call(t, body, w.n, &r)) {
        return false;
    }
    if (tl_u32(&r) != TGC_resPQ) {
        return fail(t, 0, "A BAD ANSWER (resPQ)");
    }
    uint8_t n2[16];
    tl_raw(&r, n2, 16);
    tl_raw(&r, m->snonce, 16);
    const uint8_t *pqb = tl_bytes(&r, &m->pql);
    int nf = tl_vec(&r);
    if (r.bad || memcmp(n2, m->nonce, 16) || !pqb || m->pql > 8 || nf <= 0) {
        return fail(t, 0, "A BAD ANSWER (resPQ)");
    }
    m->key = NULL;  // (a new key first: RSA_PAD; else an old one)
    for (int i = 0; i < nf; i++) {
        uint64_t fp = tl_u64(&r);
        for (int k = 0; k < (int)(sizeof TG_RSA / sizeof TG_RSA[0]); k++) {
            if (TG_RSA[k].fp == fp && (!m->key || (m->key->old && !TG_RSA[k].old))) {
                m->key = &TG_RSA[k];
            }
        }
    }
    if (!m->key) {
        return fail(t, 0, "NO KNOWN KEY OF THE SERVER");
    }
    uint64_t pq = 0;
    for (int i = 0; i < m->pql; i++) {
        pq = pq << 8 | pqb[i];
    }
    uint32_t p, q;
    if (!tg_factor(pq, &p, &q)) {
        return fail(t, 0, "THE FACTORS OF PQ FAILED");
    }
    const uint8_t pb[4] = {(uint8_t)(p >> 24), (uint8_t)(p >> 16), (uint8_t)(p >> 8), (uint8_t)p};
    const uint8_t qb[4] = {(uint8_t)(q >> 24), (uint8_t)(q >> 16), (uint8_t)(q >> 8), (uint8_t)q};
    memcpy(m->pb, pb, 4);
    memcpy(m->qb, qb, 4);
    memcpy(m->pqbuf, pqb, (size_t)m->pql);
    TG_LOG("pq %llu = %u x %u, the key %016llx", (unsigned long long)pq, (unsigned)p, (unsigned)q,
           (unsigned long long)m->key->fp);
    return true;
}

// 2. p_q_inner_data_dc, RSA_PAD -> req_DH_params -> server_DH_params_ok: the encrypted answer into s_mk_ans (*el)
static bool mk_dh_params(tg_t *t, mk_t *m, uint8_t *body, int nbody, int *el)
{
    tl_w w;
    tl_r r;
    uint8_t inner[160], enc[256];
    tl_winit(&w, inner, sizeof inner);
    tl_wu32(&w, TGC_p_q_inner_data_dc);
    tl_wstr(&w, m->pqbuf, m->pql);
    tl_wstr(&w, m->pb, 4);
    tl_wstr(&w, m->qb, 4);
    tl_wraw(&w, m->nonce, 16);
    tl_wraw(&w, m->snonce, 16);
    tl_wraw(&w, m->nn, 32);
    tl_wu32(&w, (uint32_t)(t->a.test ? 10000 + t->a.dc : t->a.dc));
    // the old padding (SHA1 + data + random) with all the keys of the list: the servers take it (RSA_PAD with
    // the key 0bc35f3509f7b7a5 gives -404 on the production DC 2; the old padding works with it, as in Telethon)
    const bool oldpad = true;
    if (w.bad || !(oldpad ? tg_rsa_old(inner, w.n, m->key->n, m->key->e, enc)
                          : tg_rsa_pad(inner, w.n, m->key->n, m->key->e, enc))) {
        return fail(t, 0, "RSA_PAD FAILED");
    }
    tl_winit(&w, body, nbody);
    tl_wu32(&w, 0xd712e4beu);
    tl_wraw(&w, m->nonce, 16);
    tl_wraw(&w, m->snonce, 16);
    tl_wstr(&w, m->pb, 4);
    tl_wstr(&w, m->qb, 4);
    tl_wu64(&w, m->key->fp);
    tl_wstr(&w, enc, 256);
    if (!plain_call(t, body, w.n, &r)) {
        return false;
    }
    if (tl_u32(&r) != TGC_server_DH_params_ok) {
        return fail(t, 0, "THE SERVER REFUSED THE DH PARAMETERS");
    }
    uint8_t n2[16];
    tl_raw(&r, n2, 16);
    if (memcmp(n2, m->nonce, 16)) {
        return fail(t, 0, "A BAD ANSWER (DH)");
    }
    tl_raw(&r, n2, 16);
    if (memcmp(n2, m->snonce, 16)) {
        return fail(t, 0, "A BAD ANSWER (DH)");
    }
    const uint8_t *ea = tl_bytes(&r, el);
    if (!ea || *el % 16 || *el > 1024) {
        return fail(t, 0, "A BAD ANSWER (DH)");
    }
    memcpy(s_mk_ans, ea, (size_t)*el);
    return true;
}

// 3. the temporary AES key (from new_nonce and server_nonce), server_DH_inner_data: the prime, g, g_a, the time
static bool mk_dh_inner(tg_t *t, mk_t *m, int el)
{
    uint8_t h1[20], h2[20], h3[20], n2[16];
    sha1_2(m->nn, 32, m->snonce, 16, h1);
    sha1_2(m->snonce, 16, m->nn, 32, h2);
    sha1_2(m->nn, 32, m->nn, 32, h3);
    memcpy(m->tk, h1, 20);
    memcpy(m->tk + 20, h2, 12);
    memcpy(m->tiv, h2 + 12, 8);
    memcpy(m->tiv + 8, h3, 20);
    memcpy(m->tiv + 28, m->nn, 4);
    uint8_t *ans = s_mk_ans;
    tg_ige_dec(ans, el, m->tk, m->tiv);
    tl_r a;
    tl_rinit(&a, ans + 20, el - 20);
    const uint8_t *a0 = a.p;
    if (tl_u32(&a) != TGC_server_DH_inner_data) {
        return fail(t, 0, "THE DH ANSWER DID NOT DECRYPT");
    }
    tl_raw(&a, n2, 16);
    if (memcmp(n2, m->nonce, 16)) {
        return fail(t, 0, "A BAD ANSWER (DH INNER)");
    }
    tl_raw(&a, n2, 16);
    if (memcmp(n2, m->snonce, 16)) {
        return fail(t, 0, "A BAD ANSWER (DH INNER)");
    }
    m->g = tl_u32(&a);
    int npl, gal;
    const uint8_t *prime = tl_bytes(&a, &npl);
    const uint8_t *ga = tl_bytes(&a, &gal);
    int32_t stime = (int32_t)tl_u32(&a);
    if (a.bad || !prime || !ga) {
        return fail(t, 0, "A BAD ANSWER (DH INNER)");
    }
    uint8_t hh[20];
    tg_sha1(a0, (int)(a.p - a0), hh);
    if (memcmp(hh, ans, 20)) {
        return fail(t, 0, "THE HASH OF THE DH ANSWER IS WRONG");
    }
    if (npl != 256 || memcmp(prime, DH_PRIME, 256) || m->g < 2 || m->g > 7 || gal > 256) {
        return fail(t, 0, "AN UNKNOWN DH PRIME");
    }
    t->a.toff = stime - (int32_t)time(NULL);
    bn_from_be(&s_mk_p, DH_PRIME, 256);
    bn_from_be(&s_mk_ga, ga, gal);
    // 1 < g_a < p - 1, and 2^(2048-64) < g_a < p - 2^(2048-64)
    uint8_t lim[256] = {0};
    lim[7] = 1;  // 2^(2048 - 64): the byte 7 from the top
    bn_from_be(&s_mk_lo, lim, 256);
    bn_sub(&s_mk_hi, &s_mk_p, &s_mk_lo);
    if (bn_cmp(&s_mk_ga, &s_mk_lo) <= 0 || bn_cmp(&s_mk_ga, &s_mk_hi) >= 0) {
        return fail(t, 0, "A BAD g_a");
    }
    return true;
}

// 4. b, g_b; client_DH_inner_data -> set_client_DH_params; 5. the key = g_a ^ b mod p; check new_nonce_hash1
static bool mk_finish(tg_t *t, mk_t *m, uint8_t *body, int nbody)
{
    static tg_bn G, GB, AK;
    static uint8_t b[256], gb[256];
    tl_w w;
    tl_r r;
    for (int tries = 0;; tries++) {
        tg_rand(b, 256);
        uint8_t gg = (uint8_t)m->g;
        bn_from_be(&G, &gg, 1);
        bn_modexp(&GB, &G, b, 256, &s_mk_p);
        if (bn_cmp(&GB, &s_mk_lo) > 0 && bn_cmp(&GB, &s_mk_hi) < 0) {
            break;
        }
        if (tries > 5) {
            return fail(t, 0, "NO GOOD g_b");
        }
    }
    bn_to_be(&GB, gb, 256);
    uint8_t cin[400];
    tl_winit(&w, cin + 20, sizeof cin - 20 - 16);
    tl_wu32(&w, TGC_client_DH_inner_data);
    tl_wraw(&w, m->nonce, 16);
    tl_wraw(&w, m->snonce, 16);
    tl_wu64(&w, 0);
    tl_wstr(&w, gb, 256);
    tg_sha1(cin + 20, w.n, cin);
    int cl = 20 + w.n;
    int pad = -cl & 15;
    tg_rand(cin + cl, pad);
    cl += pad;
    tg_ige_enc(cin, cl, m->tk, m->tiv);
    tl_winit(&w, body, nbody);
    tl_wu32(&w, 0xf5045f1fu);
    tl_wraw(&w, m->nonce, 16);
    tl_wraw(&w, m->snonce, 16);
    tl_wstr(&w, cin, cl);
    if (!plain_call(t, body, w.n, &r)) {
        return false;
    }
    uint32_t ok = tl_u32(&r);
    if (ok != TGC_dh_gen_ok) {
        return fail(t, 0, ok == TGC_dh_gen_retry ? "THE SERVER ASKS FOR A NEW TRY (DH)" : "THE DH EXCHANGE FAILED");
    }
    uint8_t n2[16], nh1[16];
    tl_raw(&r, n2, 16);
    tl_raw(&r, n2, 16);
    tl_raw(&r, nh1, 16);
    bn_modexp(&AK, &s_mk_ga, b, 256, &s_mk_p);
    memset(b, 0, sizeof b);
    bn_to_be(&AK, t->a.key, 256);
    uint8_t kh[20], x[41];
    tg_sha1(t->a.key, 256, kh);
    memcpy(x, m->nn, 32);
    x[32] = 1;
    memcpy(x + 33, kh, 8);
    uint8_t nh[20];
    tg_sha1(x, 41, nh);
    if (memcmp(nh + 4, nh1, 16)) {
        return fail(t, 0, "THE NEW KEY DID NOT CHECK");
    }
    uint64_t s = 0;
    for (int i = 7; i >= 0; i--) {
        s = s << 8 | (uint8_t)(m->nn[i] ^ m->snonce[i]);
    }
    t->a.salt = s;
    return true;
}

static bool make_key(tg_t *t)
{
    TG_LOG("a new auth key: start");
    static mk_t m;
    memset(&m, 0, sizeof m);
    tg_rand(m.nonce, 16);
    tg_rand(m.nn, 32);
    uint8_t body[1024];
    int el = 0;
    if (!mk_pq(t, &m, body, sizeof body) || !mk_dh_params(t, &m, body, sizeof body, &el) || !mk_dh_inner(t, &m, el) ||
        !mk_finish(t, &m, body, sizeof body)) {
        return false;
    }
    memset(&m, 0, sizeof m);
    t->a.has_key = true;
    TG_LOG("a new auth key for DC %d%s", t->a.dc, t->a.test ? " (test)" : "");
    return true;
}

// ---------------------------------------------------------------- the encrypted messages
static void kdf(const uint8_t *key, const uint8_t mk[16], int x, uint8_t ak[32], uint8_t iv[32])
{
    uint8_t a[32], b[32];
    tg_sha256_2(mk, 16, key + x, 36, a);
    tg_sha256_2(key + 40 + x, 36, mk, 16, b);
    memcpy(ak, a, 8);
    memcpy(ak + 8, b + 8, 16);
    memcpy(ak + 24, a + 24, 8);
    memcpy(iv, b, 8);
    memcpy(iv + 8, a + 8, 16);
    memcpy(iv + 24, b + 24, 8);
}

// one encrypted message (content: a request; else an ack); its msg_id in *id
static bool send_msg(tg_t *t, const uint8_t *body, int n, bool content, uint64_t *id)
{
    uint8_t *p = t->tx + 24;  // (the plain text after the key id and the msg key)
    uint64_t mid = new_msg_id(t);
    int seq = content ? t->seq++ * 2 + 1 : t->seq * 2;
    tl_w w;
    tl_winit(&w, p, TX_MAX + 1100 - 24);
    tl_wu64(&w, t->a.salt);
    tl_wu64(&w, t->session);
    tl_wu64(&w, mid);
    tl_wu32(&w, (uint32_t)seq);
    tl_wu32(&w, (uint32_t)n);
    tl_wraw(&w, body, n);
    int pad = 12 + (-(w.n + 12) & 15);
    uint8_t rnd[32];
    tg_rand(rnd, pad);
    tl_wraw(&w, rnd, pad);
    if (w.bad) {
        return fail(t, 0, "THE REQUEST IS TOO BIG");
    }
    uint8_t big32[32], mk[16], ak[32], iv[32];
    tg_sha256_2(t->a.key + 88, 32, p, w.n, big32);
    memcpy(mk, big32 + 8, 16);
    kdf(t->a.key, mk, 0, ak, iv);
    tg_ige_enc(p, w.n, ak, iv);
    memcpy(t->tx, t->key_id, 8);
    memcpy(t->tx + 8, mk, 16);
    if (id) {
        *id = mid;
    }
    return send_frame(t, t->tx, 24 + w.n);
}

static void send_acks(tg_t *t)
{
    if (!t->nack) {
        return;
    }
    uint8_t b[16 + 8 * 24];
    tl_w w;
    tl_winit(&w, b, sizeof b);
    tl_wu32(&w, TGC_msgs_ack);
    tl_wu32(&w, TL_VECTOR);
    tl_wu32(&w, (uint32_t)t->nack);
    for (int i = 0; i < t->nack; i++) {
        tl_wu64(&w, t->acks[i]);
    }
    t->nack = 0;
    send_msg(t, b, w.n, false, NULL);
}

static bool keep_res(tg_t *t, const uint8_t *b, int n)
{
    if (n > t->rescap) {
        heap_caps_free(t->res);
        t->rescap = n + 4096;
        t->res = big(t->rescap);
        if (!t->res) {
            t->rescap = 0;
            return fail(t, 0, "NO MEMORY FOR THE ANSWER");
        }
    }
    memcpy(t->res, b, (size_t)n);
    t->resn = n;
    return true;
}
// gzip_packed: the gzip data -> t->res (the size from the end of the gzip data)
static bool gunzip(tg_t *t, const uint8_t *z, int zn)
{
    if (zn < 18 || z[0] != 0x1f || z[1] != 0x8b || z[2] != 8) {
        return fail(t, 0, "A BAD GZIP ANSWER");
    }
    int o = 10;
    const uint8_t fl = z[3];
    if (fl & 4) {
        o += 2 + (z[o] | z[o + 1] << 8);
    }
    if (fl & 8) {
        while (o < zn && z[o++]) {
        }
    }
    if (fl & 16) {
        while (o < zn && z[o++]) {
        }
    }
    if (fl & 2) {
        o += 2;
    }
    int out = (int)((uint32_t)z[zn - 4] | (uint32_t)z[zn - 3] << 8 | (uint32_t)z[zn - 2] << 16 |
                    (uint32_t)z[zn - 1] << 24);
    if (o >= zn - 8 || out <= 0 || out > 4 * RX_MAX) {
        return fail(t, 0, "A BAD GZIP ANSWER");
    }
    if (out > t->rescap) {
        heap_caps_free(t->res);
        t->rescap = out + 4096;
        t->res = big(t->rescap);
        if (!t->res) {
            t->rescap = 0;
            return fail(t, 0, "NO MEMORY FOR THE ANSWER");
        }
    }
    tinfl_decompressor *d = big(sizeof *d);
    if (!d) {
        return fail(t, 0, "NO MEMORY FOR THE ANSWER");
    }
    tinfl_init(d);
    size_t in = (size_t)(zn - 8 - o), on = (size_t)out;
    tinfl_status st = tinfl_decompress(d, z + o, &in, t->res, t->res, &on, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    heap_caps_free(d);
    if (st != TINFL_STATUS_DONE || (int)on != out) {
        return fail(t, 0, "THE GZIP ANSWER DID NOT INFLATE");
    }
    t->resn = out;
    return true;
}

static void handle(tg_t *t, uint64_t mid, uint32_t seq, const uint8_t *b, int n, int depth);

static void take_result(tg_t *t, const uint8_t *b, int n)
{
    tl_r r;
    tl_rinit(&r, b, n);
    uint32_t c = tl_u32(&r);
    if (c == TL_GZIP) {
        int zn;
        const uint8_t *z = tl_bytes(&r, &zn);
        if (!z || !gunzip(t, z, zn)) {
            t->got = -1;
            return;
        }
        tl_rinit(&r, t->res, t->resn);
        c = tl_u32(&r);
        r.p -= 4;
    } else if (!keep_res(t, b, n)) {
        t->got = -1;
        return;
    }
    if (c == TL_RPC_ERROR) {
        tl_rinit(&r, t->res, t->resn);
        tl_u32(&r);
        t->ecode = (int)tl_u32(&r);
        tl_str(&r, t->err, sizeof t->err);
        TG_LOG("rpc error %d %s", t->ecode, t->err);
        t->got = -1;
        return;
    }
    t->got = 1;
}

static void handle(tg_t *t, uint64_t mid, uint32_t seq, const uint8_t *b, int n, int depth)
{
    if (depth > 3 || n < 4) {
        return;
    }
    if ((seq & 1) && t->nack < 24) {
        t->acks[t->nack++] = mid;
    }
    tl_r r;
    tl_rinit(&r, b, n);
    uint32_t c = tl_u32(&r);
    switch (c) {
    case TL_CONTAINER: {
        int k = (int)tl_u32(&r);
        for (int i = 0; i < k && !r.bad; i++) {
            uint64_t m2 = tl_u64(&r);
            uint32_t s2 = tl_u32(&r);
            int len = (int)tl_u32(&r);
            if (len < 0 || len > r.end - r.p) {
                break;
            }
            handle(t, m2, s2, r.p, len, depth + 1);
            r.p += len;
        }
        break;
    }
    case TL_RPC_RESULT: {
        uint64_t req = tl_u64(&r);
        if (req == t->want && t->got == 0) {
            take_result(t, r.p, (int)(r.end - r.p));
        }
        break;
    }
    case TL_GZIP: {  // (a gzip object outside a result: unpack and read it)
        int zn;
        const uint8_t *z = tl_bytes(&r, &zn);
        if (z && gunzip(t, z, zn)) {
            uint8_t *copy = big(t->resn);
            if (copy) {
                memcpy(copy, t->res, (size_t)t->resn);
                handle(t, mid, 0, copy, t->resn, depth + 1);
                heap_caps_free(copy);
            }
        }
        break;
    }
    case TGC_new_session_created: {
        tl_u64(&r);
        tl_u64(&r);
        t->a.salt = tl_u64(&r);
        break;
    }
    case TGC_bad_server_salt: {
        uint64_t bad = tl_u64(&r);
        tl_u32(&r);
        tl_u32(&r);
        t->a.salt = tl_u64(&r);
        if (bad == t->want && t->got == 0) {
            t->resend = true;
        }
        TG_LOG("a new salt");
        break;
    }
    case TGC_bad_msg_notification: {
        uint64_t bad = tl_u64(&r);
        tl_u32(&r);
        int code = (int)tl_u32(&r);
        if (code == 16 || code == 17) {
            t->a.toff = (int32_t)((int64_t)(mid >> 32) - (int64_t)time(NULL));
        }
        if (code == 32 || code == 33) {  // (the seqno: a new session)
            tg_rand(&t->session, 8);
            t->seq = 0;
        }
        if (bad == t->want && t->got == 0) {
            t->resend = true;
        }
        TG_LOG("bad msg %d", code);
        break;
    }
    case TGC_updatesTooLong:
    case TGC_updateShortMessage:
    case TGC_updateShortChatMessage:
    case TGC_updateShort:
    case TGC_updatesCombined:
    case TGC_updates:
    case TGC_updateShortSentMessage:
        if (t->on_update) {
            tl_r u;
            tl_rinit(&u, b, n);
            t->on_update(t->ctx, &u);
        }
        break;
    default:  // msgs_ack, pong, msg_detailed_info, ...
        break;
    }
}

// one frame of the server: decrypt, check, handle; -1 = a fault, 0 = nothing came, 1 = handled
static int read_msg(tg_t *t, int timeout_ms)
{
    int r = recv_frame(t, timeout_ms);
    if (r <= 0) {
        return r;
    }
    if (t->rxn < 24 + 32 || (t->rxn - 24) % 16 || memcmp(t->rx, t->key_id, 8)) {
        fail(t, 0, "A BAD MESSAGE OF TELEGRAM");
        return -1;
    }
    uint8_t *mk = t->rx + 8, *p = t->rx + 24, ak[32], iv[32];
    const int n = t->rxn - 24;
    kdf(t->a.key, mk, 8, ak, iv);
    tg_ige_dec(p, n, ak, iv);
    uint8_t big32[32];
    tg_sha256_2(t->a.key + 96, 32, p, n, big32);
    if (memcmp(big32 + 8, mk, 16)) {
        fail(t, 0, "A MESSAGE OF TELEGRAM DID NOT CHECK");
        return -1;
    }
    tl_r m;
    tl_rinit(&m, p, n);
    tl_u64(&m);  // (the salt)
    uint64_t sid = tl_u64(&m), mid = tl_u64(&m);
    uint32_t seq = tl_u32(&m);
    int len = (int)tl_u32(&m);
    if (m.bad || sid != t->session || len < 0 || len > m.end - m.p || len % 4) {
        fail(t, 0, "A BAD MESSAGE OF TELEGRAM");
        return -1;
    }
    handle(t, mid, seq, m.p, len, 0);
    return 1;
}

// ---------------------------------------------------------------- the session
bool tg_connect(tg_t *t, tg_auth_t *a, volatile bool *cancel)
{
    tg_disconnect(t);
    t->a = *a;
    t->cancel = cancel;
    t->ecode = 0;
    t->err[0] = 0;
    tn_url_t u;
    memset(&u, 0, sizeof u);
    u.port = 443;
    snprintf(u.host, sizeof u.host, "%s", tg_dc_ip(a->dc, a->test));
    int e = 0;
    t->c = tn_open(&u, 10000, cancel, &e);
    if (!t->c) {
        return fail(t, 0, "NO LINK TO TELEGRAM");
    }
    static const uint8_t intermediate[4] = {0xee, 0xee, 0xee, 0xee};
    if (tn_write(t->c, intermediate, 4) != 4) {
        return fail(t, 0, "NO LINK TO TELEGRAM");
    }
    if (!t->a.has_key && !make_key(t)) {
        tg_disconnect(t);
        return false;
    }
    *a = t->a;
    uint8_t kh[20];
    tg_sha1(t->a.key, 256, kh);
    memcpy(t->key_id, kh + 12, 8);
    tg_rand(&t->session, 8);
    t->seq = 0;
    t->inited = false;
    t->last_id = 0;
    TG_LOG("connected to DC %d%s", t->a.dc, t->a.test ? " (test)" : "");
    return true;
}
bool tg_linked(const tg_t *t)
{
    return t && t->c;
}
void tg_disconnect(tg_t *t)
{
    if (t && t->c) {
        tn_close(t->c);
        t->c = NULL;
    }
}

bool tg_call(tg_t *t, const uint8_t *req, int n, tl_r *res, int timeout_ms)
{
    if (!t->c) {
        return fail(t, 0, "NO LINK TO TELEGRAM");
    }
    // the first call of a link: invokeWithLayer(layer, initConnection(..., query))
    tl_w w;
    tl_winit(&w, t->q, TX_MAX);
    if (!t->inited) {
        tl_wu32(&w, LAYER_INIT);
        tl_wu32(&w, TG_LAYER);
        tl_wu32(&w, INIT_CONN);
        tl_wu32(&w, 0);  // flags
        tl_wu32(&w, (uint32_t)t->api_id);
        tl_wstr(&w, "TFN OS ESP32-S3", -1);  // device_model
        tl_wstr(&w, "TFN OS", -1);           // system_version
        tl_wstr(&w, "1.0", -1);              // app_version
        tl_wstr(&w, "en", -1);               // system_lang_code
        tl_wstr(&w, "", -1);                 // lang_pack
        tl_wstr(&w, "en", -1);               // lang_code
    }
    tl_wraw(&w, req, n);
    if (w.bad) {
        return fail(t, 0, "THE REQUEST IS TOO BIG");
    }
    t->qn = w.n;
    for (int tries = 0; tries < 4; tries++) {
        send_acks(t);
        t->got = 0;
        t->resend = false;
        t->ecode = 0;
        t->err[0] = 0;
        if (!send_msg(t, t->q, t->qn, true, &t->want)) {
            return false;
        }
        int waited = 0;
        while (t->got == 0 && !t->resend) {
            if (t->cancel && *t->cancel) {
                return fail(t, 0, "STOPPED");
            }
            int r = read_msg(t, 500);
            if (r < 0) {
                return false;
            }
            if (r == 0 && (waited += 500) >= timeout_ms) {
                return fail(t, 0, "TELEGRAM DOES NOT ANSWER");
            }
        }
        if (t->resend) {
            continue;
        }
        if (t->got < 0) {
            return false;
        }
        t->inited = true;
        tl_rinit(res, t->res, t->resn);
        return true;
    }
    return fail(t, 0, "TELEGRAM REFUSED THE REQUEST");
}

bool tg_poll(tg_t *t, int timeout_ms)
{
    int r = read_msg(t, timeout_ms);
    if (t->nack >= 8) {
        send_acks(t);
    }
    return r >= 0;
}

bool tg_ping(tg_t *t)
{
    uint8_t b[12];
    tl_w w;
    tl_winit(&w, b, sizeof b);
    tl_wu32(&w, TGC_ping);
    uint64_t id;
    tg_rand(&id, 8);
    tl_wu64(&w, id);
    send_acks(t);
    return send_msg(t, b, w.n, true, NULL);
}
