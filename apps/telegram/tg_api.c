// TELEGRAM: the API calls (tg_api.h). The fields of each object come from the table of the schema (tg_ids.h: TGF_*).
#include "tg_api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tg_crypto.h"

static char s_err[96];
static int s_flood;

const char *tg_api_err(tg_t *t)
{
    (void)t;
    return s_err;
}
int tg_api_flood(tg_t *t)
{
    (void)t;
    return s_flood;
}

// the RPC error of the last call -> TA_* and a text for the user
static int map_err(tg_t *t, int *dc)
{
    const char *e = tg_err(t);
    const int code = tg_ecode(t);
    const char *m = strstr(e, "_MIGRATE_");
    s_flood = 0;
    if (code == 303 && m) {
        if (dc) {
            *dc = atoi(m + 9);
        }
        snprintf(s_err, sizeof s_err, "THE ACCOUNT IS ON DC %d", atoi(m + 9));
        return TA_MIGRATE;
    }
    if (!strcmp(e, "SESSION_PASSWORD_NEEDED")) {
        snprintf(s_err, sizeof s_err, "TYPE YOUR 2-STEP PASSWORD");
        return TA_PASSWORD;
    }
    if (!strncmp(e, "FLOOD_WAIT_", 11) || !strncmp(e, "FLOOD_PREMIUM_WAIT_", 19)) {
        s_flood = atoi(strrchr(e, '_') + 1);
        snprintf(s_err, sizeof s_err, "TOO MANY TRIES: WAIT %d MIN", (s_flood + 59) / 60);
        return TA_FLOOD;
    }
    static const char *const MAP[][2] = {
            {"PHONE_NUMBER_INVALID", "THE PHONE NUMBER IS NOT VALID (WRITE IT AS +972...)"},
            {"PHONE_NUMBER_BANNED", "TELEGRAM BLOCKED THIS NUMBER"},
            {"PHONE_NUMBER_UNOCCUPIED", "NO TELEGRAM ACCOUNT HAS THIS NUMBER"},
            {"PHONE_CODE_INVALID", "THE CODE IS WRONG"},
            {"PHONE_CODE_EXPIRED", "THE CODE EXPIRED: SAVE THE PHONE NUMBER AGAIN FOR A NEW CODE"},
            {"PHONE_CODE_EMPTY", "TYPE THE CODE"},
            {"PASSWORD_HASH_INVALID", "THE 2-STEP PASSWORD IS WRONG"},
            {"API_ID_INVALID", "THE API ID OR API HASH IS NOT VALID"},
            {"API_ID_PUBLISHED_FLOOD", "THIS API ID IS BLOCKED"},
            {"AUTH_KEY_UNREGISTERED", "THE BOARD IS NOT LOGGED IN"},
            {"SESSION_REVOKED", "THE LOGIN OF THE BOARD WAS ENDED: LOG IN AGAIN"},
            {"AUTH_KEY_DUPLICATED", "THE KEY OF THE BOARD IS USED TWICE: LOG IN AGAIN"},
            {"USER_DEACTIVATED", "THE ACCOUNT IS DEACTIVATED"},
            {"CHANNEL_PRIVATE", "THIS CHANNEL IS PRIVATE NOW"},
    };
    for (size_t i = 0; i < sizeof MAP / sizeof MAP[0]; i++) {
        if (strstr(e, MAP[i][0])) {
            snprintf(s_err, sizeof s_err, "%s", MAP[i][1]);
            return TA_FAIL;
        }
    }
    snprintf(s_err, sizeof s_err, "%s", e[0] ? e : "TELEGRAM DOES NOT ANSWER");
    return TA_FAIL;
}

// ---------------------------------------------------------------- the readers of the objects
static void read_peer(tl_r *r, uint8_t *kind, int64_t *id)
{
    tl_o o;
    *kind = 0;
    *id = 0;
    if (!tl_open(r, &o)) {
        return;
    }
    *kind = o.cons == TGC_peerUser      ? TP_USER
            : o.cons == TGC_peerChat    ? TP_CHAT
            : o.cons == TGC_peerChannel ? TP_CHANNEL
                                        : 0;
    if (tl_next(r, &o) >= 0) {
        if (o.kind == TK_LONG) {
            *id = (int64_t)tl_u64(r);
        } else {
            tl_skipf(r, &o);
        }
    }
    tl_close(r, &o);
}

static int read_media(tl_r *r)
{
    tl_o o;
    if (!tl_open(r, &o)) {
        return TM_OTHER;
    }
    int m = TM_OTHER, f;
    switch (o.cons) {
    case TGC_messageMediaEmpty:
        m = TM_NONE;
        break;
    case TGC_messageMediaPhoto:
        m = TM_PHOTO;
        break;
    case TGC_messageMediaWebPage:
        m = TM_LINK;
        break;
    case TGC_messageMediaGeo:
    case TGC_messageMediaGeoLive:
    case TGC_messageMediaVenue:
        m = TM_PLACE;
        break;
    case TGC_messageMediaContact:
        m = TM_CONTACT;
        break;
    case TGC_messageMediaPoll:
        m = TM_POLL;
        break;
    case TGC_messageMediaDocument:
        m = TM_FILE;
        while ((f = tl_next(r, &o)) >= 0) {
            if (f != TGF_messageMediaDocument_document) {
                tl_skipf(r, &o);
                continue;
            }
            tl_o d;  // the document: its attributes say what it is
            if (!tl_open(r, &d)) {
                return TM_FILE;
            }
            int g;
            while ((g = tl_next(r, &d)) >= 0) {
                if (d.cons != TGC_document || g != TGF_document_attributes) {
                    tl_skipf(r, &d);
                    continue;
                }
                int n = tl_vec(r);
                for (int i = 0; i < n && !r->bad; i++) {
                    tl_o a;
                    if (!tl_open(r, &a)) {
                        break;
                    }
                    int h;
                    if (a.cons == TGC_documentAttributeVideo && m != TM_GIF) {
                        m = TM_VIDEO;
                    } else if (a.cons == TGC_documentAttributeSticker) {
                        m = TM_STICKER;
                    } else if (a.cons == TGC_documentAttributeAnimated) {
                        m = TM_GIF;
                    }
                    if (a.cons == TGC_documentAttributeAudio) {
                        m = TM_AUDIO;
                        while ((h = tl_next(r, &a)) >= 0) {
                            if (h == TGF_documentAttributeAudio_voice) {
                                m = TM_VOICE;
                            }
                            tl_skipf(r, &a);
                        }
                    }
                    tl_close(r, &a);
                }
            }
        }
        return r->bad ? TM_OTHER : m;
    default:
        break;
    }
    tl_close(r, &o);
    return m;
}

// a Message: the id, the date, the sender, the chat (pk, pid), the text, the kind of media
static bool read_message(tl_r *r, tg_msg_t *m, uint8_t *pk, int64_t *pid)
{
    tl_o o;
    memset(m, 0, sizeof *m);
    *pk = 0;
    *pid = 0;
    if (!tl_open(r, &o)) {
        return false;
    }
    int f;
    uint8_t k;
    if (o.cons == TGC_message) {
        while ((f = tl_next(r, &o)) >= 0) {
            switch (f) {
            case TGF_message_out:
                m->out = true;
                break;
            case TGF_message_id:
                m->id = (int32_t)tl_u32(r);
                break;
            case TGF_message_from_id:
                read_peer(r, &k, &m->from);
                break;
            case TGF_message_peer_id:
                read_peer(r, pk, pid);
                break;
            case TGF_message_date:
                m->date = (int32_t)tl_u32(r);
                break;
            case TGF_message_message:
                tl_str(r, m->text, TG_TEXT);
                break;
            case TGF_message_media:
                m->media = (uint8_t)read_media(r);
                break;
            default:
                tl_skipf(r, &o);
                break;
            }
        }
    } else if (o.cons == TGC_messageService) {
        m->media = TM_SERVICE;
        while ((f = tl_next(r, &o)) >= 0) {
            switch (f) {
            case TGF_messageService_out:
                m->out = true;
                break;
            case TGF_messageService_id:
                m->id = (int32_t)tl_u32(r);
                break;
            case TGF_messageService_from_id:
                read_peer(r, &k, &m->from);
                break;
            case TGF_messageService_peer_id:
                read_peer(r, pk, pid);
                break;
            case TGF_messageService_date:
                m->date = (int32_t)tl_u32(r);
                break;
            default:
                tl_skipf(r, &o);
                break;
            }
        }
    } else {
        tl_close(r, &o);  // (messageEmpty)
        m->media = TM_SERVICE;
    }
    if (!m->from && *pk == TP_USER) {
        m->from = m->out ? 0 : *pid;  // (a private chat: the other person)
    }
    if (!m->from && *pk != TP_USER) {
        m->from = *pid;  // (a channel post: the channel)
    }
    return !r->bad;
}

// a Chat (chat, channel, forbidden): its id, the hash, the title, broadcast
static bool read_chat(tl_r *r, tg_peer_t *c)
{
    tl_o o;
    memset(c, 0, sizeof *c);
    if (!tl_open(r, &o)) {
        return false;
    }
    int f;
    const bool ch = o.cons == TGC_channel || o.cons == TGC_channelForbidden;
    c->kind = ch ? TP_CHANNEL : TP_CHAT;
    while ((f = tl_next(r, &o)) >= 0) {
        if (o.cons == TGC_channel) {
            if (f == TGF_channel_id) {
                c->id = (int64_t)tl_u64(r);
                continue;
            }
            if (f == TGF_channel_access_hash) {
                c->hash = tl_u64(r);
                continue;
            }
            if (f == TGF_channel_title) {
                tl_str(r, c->title, TG_TITLE);
                continue;
            }
            if (f == TGF_channel_broadcast) {
                c->broadcast = true;
                continue;
            }
        } else if (o.cons == TGC_channelForbidden) {
            if (f == TGF_channelForbidden_id) {
                c->id = (int64_t)tl_u64(r);
                continue;
            }
            if (f == TGF_channelForbidden_access_hash) {
                c->hash = tl_u64(r);
                continue;
            }
            if (f == TGF_channelForbidden_title) {
                tl_str(r, c->title, TG_TITLE);
                continue;
            }
        } else if (o.cons == TGC_chat) {
            if (f == TGF_chat_id) {
                c->id = (int64_t)tl_u64(r);
                continue;
            }
            if (f == TGF_chat_title) {
                tl_str(r, c->title, TG_TITLE);
                continue;
            }
        } else if (o.cons == TGC_chatForbidden) {
            if (f == TGF_chatForbidden_id) {
                c->id = (int64_t)tl_u64(r);
                continue;
            }
            if (f == TGF_chatForbidden_title) {
                tl_str(r, c->title, TG_TITLE);
                continue;
            }
        } else if (o.cons == TGC_chatEmpty && o.kind == TK_LONG) {
            c->id = (int64_t)tl_u64(r);
            continue;
        }
        tl_skipf(r, &o);
    }
    return !r->bad;
}

// a User: the id, the hash, "First Last" (or @username)
static bool read_user(tl_r *r, int64_t *id, uint64_t *hash, char *name, int nn)
{
    tl_o o;
    *id = 0;
    *hash = 0;
    name[0] = 0;
    if (!tl_open(r, &o)) {
        return false;
    }
    char first[48] = "", last[48] = "", user[40] = "";
    int f;
    while ((f = tl_next(r, &o)) >= 0) {
        if (o.cons == TGC_user) {
            if (f == TGF_user_id) {
                *id = (int64_t)tl_u64(r);
                continue;
            }
            if (f == TGF_user_access_hash) {
                *hash = tl_u64(r);
                continue;
            }
            if (f == TGF_user_first_name) {
                tl_str(r, first, sizeof first);
                continue;
            }
            if (f == TGF_user_last_name) {
                tl_str(r, last, sizeof last);
                continue;
            }
            if (f == TGF_user_username) {
                tl_str(r, user, sizeof user);
                continue;
            }
        } else if (o.cons == TGC_userEmpty && o.kind == TK_LONG) {
            *id = (int64_t)tl_u64(r);
            continue;
        }
        tl_skipf(r, &o);
    }
    if (first[0] && last[0]) {
        snprintf(name, (size_t)nn, "%s %s", first, last);
    } else if (first[0] || last[0]) {
        snprintf(name, (size_t)nn, "%s", first[0] ? first : last);
    } else if (user[0]) {
        snprintf(name, (size_t)nn, "@%s", user);
    } else {
        snprintf(name, (size_t)nn, "DELETED ACCOUNT");
    }
    return !r->bad;
}

static void w_input_peer(tl_w *w, const tg_peer_t *p)
{
    if (p->kind == TP_USER) {
        tl_wu32(w, TGC_inputPeerUser);
        tl_wu64(w, (uint64_t)p->id);
        tl_wu64(w, p->hash);
    } else if (p->kind == TP_CHAT) {
        tl_wu32(w, TGC_inputPeerChat);
        tl_wu64(w, (uint64_t)p->id);
    } else {
        tl_wu32(w, TGC_inputPeerChannel);
        tl_wu64(w, (uint64_t)p->id);
        tl_wu64(w, p->hash);
    }
}

// ---------------------------------------------------------------- the login
int tg_api_send_code(tg_t *t, const char *phone, int api_id, const char *api_hash, char *hash, int nh, int *dc)
{
    uint8_t b[256];
    tl_w w;
    tl_winit(&w, b, sizeof b);
    tl_wu32(&w, TGM_auth_sendCode);
    tl_wstr(&w, phone, -1);
    tl_wu32(&w, (uint32_t)api_id);
    tl_wstr(&w, api_hash, -1);
    tl_wu32(&w, TGC_codeSettings);
    tl_wu32(&w, 0);
    tl_r r;
    hash[0] = 0;
    if (!tg_call(t, b, w.n, &r, 20000)) {
        return map_err(t, dc);
    }
    tl_o o;
    if (!tl_open(&r, &o)) {
        return TA_FAIL;
    }
    if (o.cons == TGC_auth_sentCodeSuccess) {
        return TA_OK;  // (the board is logged in already)
    }
    int f;
    while ((f = tl_next(&r, &o)) >= 0) {
        if (o.cons == TGC_auth_sentCode && f == TGF_auth_sentCode_phone_code_hash) {
            tl_str(&r, hash, nh);
        } else {
            tl_skipf(&r, &o);
        }
    }
    if (!hash[0]) {
        snprintf(s_err, sizeof s_err, "TELEGRAM SENT NO CODE");
        return TA_FAIL;
    }
    return TA_OK;
}

// auth.Authorization -> the name of the user
static int take_auth(tl_r *r, char *name, int nn)
{
    tl_o o;
    if (!tl_open(r, &o)) {
        return TA_FAIL;
    }
    if (o.cons == TGC_auth_authorizationSignUpRequired) {
        snprintf(s_err, sizeof s_err, "NO TELEGRAM ACCOUNT HAS THIS NUMBER");
        return TA_FAIL;
    }
    int f;
    while ((f = tl_next(r, &o)) >= 0) {
        if (f == TGF_auth_authorization_user) {
            int64_t id;
            uint64_t h;
            read_user(r, &id, &h, name, nn);
        } else {
            tl_skipf(r, &o);
        }
    }
    return TA_OK;
}

int tg_api_sign_in(tg_t *t, const char *phone, const char *hash, const char *code, char *name, int nn, int *dc)
{
    uint8_t b[256];
    tl_w w;
    tl_winit(&w, b, sizeof b);
    tl_wu32(&w, TGM_auth_signIn);
    tl_wu32(&w, 1);  // flags: phone_code
    tl_wstr(&w, phone, -1);
    tl_wstr(&w, hash, -1);
    tl_wstr(&w, code, -1);
    tl_r r;
    if (!tg_call(t, b, w.n, &r, 20000)) {
        return map_err(t, dc);
    }
    return take_auth(&r, name, nn);
}

// SRP (https://core.telegram.org/api/srp)
static void sh(const uint8_t *d, int n, const uint8_t *s, int ns, uint8_t out[32])
{
    tg_sha256_t c;
    tg_sha256_start(&c);
    tg_sha256_add(&c, s, ns);
    tg_sha256_add(&c, d, n);
    tg_sha256_add(&c, s, ns);
    tg_sha256_end(&c, out);
}
static void pad256(const tg_bn *x, uint8_t out[256])
{
    bn_to_be(x, out, 256);
}

bool tg_srp(const uint8_t *salt1, int n1, const uint8_t *salt2, int n2, uint32_t g, const uint8_t p[256],
            const uint8_t *srp_b, int nb, const char *pw, const uint8_t a[256], uint8_t A[256], uint8_t M1[32])
{
    static tg_bn P, G, X, V, K, GA, GB, U, KV, T, SA, E, UX;
    uint8_t h1[32], h2[32], ph2[32], dk[64];
    sh((const uint8_t *)pw, (int)strlen(pw), salt1, n1, h1);
    sh(h1, 32, salt2, n2, h2);  // PH1
    tg_pbkdf2_sha512(h2, 32, salt1, n1, 100000, dk);
    sh(dk, 64, salt2, n2, ph2);  // PH2 = x
    bn_from_be(&P, p, 256);
    uint8_t gb4[4] = {(uint8_t)(g >> 24), (uint8_t)(g >> 16), (uint8_t)(g >> 8), (uint8_t)g};
    bn_from_be(&G, gb4, 4);
    bn_from_be(&X, ph2, 32);
    if (!bn_modexp(&V, &G, ph2, 32, &P)) {
        return false;  // v = g^x
    }
    static uint8_t buf[512], gpad[256], gbpad[256], sa[256];
    pad256(&G, gpad);
    memcpy(buf, p, 256);
    memcpy(buf + 256, gpad, 256);
    uint8_t kh[32];
    tg_sha256(buf, 512, kh);  // k = H(p | g)
    bn_from_be(&K, kh, 32);
    if (!bn_modexp(&GA, &G, a, 256, &P)) {
        return false;  // A = g^a
    }
    pad256(&GA, A);
    bn_from_be(&GB, srp_b, nb);
    pad256(&GB, gbpad);
    memcpy(buf, A, 256);
    memcpy(buf + 256, gbpad, 256);
    uint8_t uh[32];
    tg_sha256(buf, 512, uh);  // u = H(A | B)
    bn_from_be(&U, uh, 32);
    if (!bn_modmul(&KV, &K, &V, &P)) {
        return false;  // k v mod p
    }
    if (bn_cmp(&GB, &KV) >= 0) {
        bn_sub(&T, &GB, &KV);  // t = (B - k v) mod p
    } else {
        bn_add(&T, &GB, &P);
        bn_sub(&T, &T, &KV);
    }
    bn_mul(&UX, &U, &X);  // the exponent a + u x
    static tg_bn AB;
    bn_from_be(&AB, a, 256);
    bn_add(&E, &AB, &UX);
    static uint8_t eb[300];
    bn_to_be(&E, eb, 300);
    if (!bn_modexp(&SA, &T, eb, 300, &P)) {
        return false;
    }
    pad256(&SA, sa);
    uint8_t ka[32], hp[32], hg[32], hs1[32], hs2[32];
    tg_sha256(sa, 256, ka);
    tg_sha256(p, 256, hp);
    tg_sha256(gpad, 256, hg);
    for (int i = 0; i < 32; i++) {
        hp[i] ^= hg[i];
    }
    tg_sha256(salt1, n1, hs1);
    tg_sha256(salt2, n2, hs2);
    tg_sha256_t c;
    tg_sha256_start(&c);
    tg_sha256_add(&c, hp, 32);
    tg_sha256_add(&c, hs1, 32);
    tg_sha256_add(&c, hs2, 32);
    tg_sha256_add(&c, A, 256);
    tg_sha256_add(&c, gbpad, 256);
    tg_sha256_add(&c, ka, 32);
    tg_sha256_end(&c, M1);
    return true;
}

int tg_api_password(tg_t *t, const char *pw, char *name, int nn)
{
    uint8_t b[8];
    tl_w w;
    tl_winit(&w, b, sizeof b);
    tl_wu32(&w, TGM_account_getPassword);
    tl_r r;
    if (!tg_call(t, b, w.n, &r, 20000)) {
        return map_err(t, NULL);
    }
    // account.password: current_algo (salt1, salt2, g, p), srp_B, srp_id
    static uint8_t s1[128], s2[128], p[256], B[256];
    int n1 = 0, n2 = 0, nb = 0, np = 0;
    uint32_t g = 0;
    uint64_t srp_id = 0;
    tl_o o;
    if (!tl_open(&r, &o) || o.cons != TGC_account_password) {
        return TA_FAIL;
    }
    int f;
    while ((f = tl_next(&r, &o)) >= 0) {
        if (f == TGF_account_password_current_algo) {
            tl_o a;
            if (!tl_open(&r, &a) || a.cons != TGC_passwordKdfAlgoSHA256SHA256PBKDF2HMACSHA512iter100000SHA256ModPow) {
                snprintf(s_err, sizeof s_err, "AN UNKNOWN KIND OF 2-STEP PASSWORD");
                return TA_FAIL;
            }
            int h, len;
            const uint8_t *d;
            while ((h = tl_next(&r, &a)) >= 0) {
                if (a.kind == TK_STR) {
                    d = tl_bytes(&r, &len);
                    if (!d) {
                        break;
                    }
                    if (h == TGF_passwordKdfAlgoSHA256SHA256PBKDF2HMACSHA512iter100000SHA256ModPow_salt1 &&
                        len <= 128) {
                        memcpy(s1, d, (size_t)len);
                        n1 = len;
                    }
                    if (h == TGF_passwordKdfAlgoSHA256SHA256PBKDF2HMACSHA512iter100000SHA256ModPow_salt2 &&
                        len <= 128) {
                        memcpy(s2, d, (size_t)len);
                        n2 = len;
                    }
                    if (h == TGF_passwordKdfAlgoSHA256SHA256PBKDF2HMACSHA512iter100000SHA256ModPow_p && len == 256) {
                        memcpy(p, d, 256);
                        np = 256;
                    }
                } else if (h == TGF_passwordKdfAlgoSHA256SHA256PBKDF2HMACSHA512iter100000SHA256ModPow_g) {
                    g = tl_u32(&r);
                } else {
                    tl_skipf(&r, &a);
                }
            }
        } else if (f == TGF_account_password_srp_B) {
            int len;
            const uint8_t *d = tl_bytes(&r, &len);
            if (d && len <= 256) {
                memcpy(B, d, (size_t)len);
                nb = len;
            }
        } else if (f == TGF_account_password_srp_id) {
            srp_id = tl_u64(&r);
        } else {
            tl_skipf(&r, &o);
        }
    }
    if (r.bad || !np || !nb || !g) {
        snprintf(s_err, sizeof s_err, "THE ACCOUNT HAS NO 2-STEP PASSWORD DATA");
        return TA_FAIL;
    }
    static uint8_t a[256], A[256];
    uint8_t M1[32];
    tg_rand(a, 256);
    if (!tg_srp(s1, n1, s2, n2, g, p, B, nb, pw, a, A, M1)) {
        return TA_FAIL;
    }
    memset(a, 0, sizeof a);
    static uint8_t q[700];
    tl_winit(&w, q, sizeof q);
    tl_wu32(&w, TGM_auth_checkPassword);
    tl_wu32(&w, TGC_inputCheckPasswordSRP);
    tl_wu64(&w, srp_id);
    tl_wstr(&w, A, 256);
    tl_wstr(&w, M1, 32);
    if (!tg_call(t, q, w.n, &r, 30000)) {
        return map_err(t, NULL);
    }
    return take_auth(&r, name, nn);
}

// ---------------------------------------------------------------- the chats and the messages
static tg_peer_t *find(tg_peer_t *p, int n, uint8_t kind, int64_t id)
{
    for (int i = 0; i < n; i++) {
        if (p[i].id == id && (p[i].kind == kind || (kind == TP_CHAT && p[i].kind == TP_CHANNEL))) {
            return &p[i];
        }
    }
    return NULL;
}

int tg_api_dialogs(tg_t *t, tg_peer_t *out, int max)
{
    uint8_t b[64];
    tl_w w;
    tl_winit(&w, b, sizeof b);
    tl_wu32(&w, TGM_messages_getDialogs);
    tl_wu32(&w, 0);  // flags
    tl_wu32(&w, 0);  // offset_date
    tl_wu32(&w, 0);  // offset_id
    tl_wu32(&w, TGC_inputPeerEmpty);
    tl_wu32(&w, (uint32_t)max);  // limit
    tl_wu64(&w, 0);              // hash
    tl_r r;
    if (!tg_call(t, b, w.n, &r, 30000)) {
        map_err(t, NULL);
        return -1;
    }
    tl_o o;
    if (!tl_open(&r, &o) || (o.cons != TGC_messages_dialogs && o.cons != TGC_messages_dialogsSlice)) {
        snprintf(s_err, sizeof s_err, "A BAD LIST OF CHATS");
        return -1;
    }
    int n = 0, f;
    static tg_msg_t m;
    while ((f = tl_next(&r, &o)) >= 0) {
        const bool sl = o.cons == TGC_messages_dialogsSlice;
        const int fd = sl ? TGF_messages_dialogsSlice_dialogs : TGF_messages_dialogs_dialogs;
        const int fm = sl ? TGF_messages_dialogsSlice_messages : TGF_messages_dialogs_messages;
        const int fc = sl ? TGF_messages_dialogsSlice_chats : TGF_messages_dialogs_chats;  // (the 4th vector: users)
        int k = (o.kind & TK_VEC) ? tl_vec(&r) : -1;
        if (k < 0) {
            tl_skipf(&r, &o);
            continue;
        }
        for (int i = 0; i < k && !r.bad; i++) {
            if (f == fd) {
                tl_o d;
                if (!tl_open(&r, &d)) {
                    break;
                }
                tg_peer_t *p = n < max ? &out[n] : NULL;
                if (p) {
                    memset(p, 0, sizeof *p);
                }
                int g;
                while ((g = tl_next(&r, &d)) >= 0) {
                    if (d.cons == TGC_dialog && p && g == TGF_dialog_peer) {
                        read_peer(&r, &p->kind, &p->id);
                    } else if (d.cons == TGC_dialog && p && g == TGF_dialog_top_message) {
                        p->top = (int32_t)tl_u32(&r);
                    } else if (d.cons == TGC_dialog && p && g == TGF_dialog_unread_count) {
                        p->unread = (int32_t)tl_u32(&r);
                    } else {
                        tl_skipf(&r, &d);
                    }
                }
                if (p && p->kind) {
                    n++;
                }
            } else if (f == fm) {
                uint8_t pk;
                int64_t pid;
                read_message(&r, &m, &pk, &pid);
                tg_peer_t *p = find(out, n, pk, pid);
                if (p && p->top == m.id) {
                    p->date = m.date;
                }
            } else if (f == fc) {
                tg_peer_t c;
                read_chat(&r, &c);
                for (int j = 0; j < n; j++) {
                    if ((out[j].kind == TP_CHAT || out[j].kind == TP_CHANNEL) && out[j].id == c.id) {
                        snprintf(out[j].title, TG_TITLE, "%s", c.title);
                        out[j].hash = c.hash;
                        out[j].broadcast = c.broadcast;
                        out[j].kind = c.kind;
                    }
                }
            } else {  // users
                int64_t id;
                uint64_t h;
                char name[TG_TITLE];
                read_user(&r, &id, &h, name, sizeof name);
                for (int j = 0; j < n; j++) {
                    if (out[j].kind == TP_USER && out[j].id == id) {
                        snprintf(out[j].title, TG_TITLE, "%s", name);
                        out[j].hash = h;
                    }
                }
            }
        }
    }
    if (r.bad) {
        snprintf(s_err, sizeof s_err, "A BAD LIST OF CHATS");
        return -1;
    }
    return n;
}

int tg_api_history(tg_t *t, const tg_peer_t *p, int32_t min_id, int limit, tg_msg_t *out, int max)
{
    uint8_t b[96];
    tl_w w;
    tl_winit(&w, b, sizeof b);
    tl_wu32(&w, TGM_messages_getHistory);
    w_input_peer(&w, p);
    tl_wu32(&w, 0);  // offset_id
    tl_wu32(&w, 0);  // offset_date
    tl_wu32(&w, 0);  // add_offset
    tl_wu32(&w, (uint32_t)limit);
    tl_wu32(&w, 0);  // max_id
    tl_wu32(&w, (uint32_t)min_id);
    tl_wu64(&w, 0);  // hash
    tl_r r;
    if (!tg_call(t, b, w.n, &r, 30000)) {
        map_err(t, NULL);
        return -1;
    }
    tl_o o;
    if (!tl_open(&r, &o)) {
        return -1;
    }
    if (o.cons == TGC_messages_messagesNotModified) {
        return 0;
    }
    int n = 0, f;
    while ((f = tl_next(&r, &o)) >= 0) {
        if (!(o.kind & TK_VEC)) {
            tl_skipf(&r, &o);
            continue;
        }
        const bool msgs = (o.cons == TGC_messages_messages && f == TGF_messages_messages_messages) ||
                          (o.cons == TGC_messages_messagesSlice && f == TGF_messages_messagesSlice_messages) ||
                          (o.cons == TGC_messages_channelMessages && f == TGF_messages_channelMessages_messages);
        const bool users = (o.cons == TGC_messages_messages && f == TGF_messages_messages_users) ||
                           (o.cons == TGC_messages_messagesSlice && f == TGF_messages_messagesSlice_users) ||
                           (o.cons == TGC_messages_channelMessages && f == TGF_messages_channelMessages_users);
        const bool chats = (o.cons == TGC_messages_messages && f == TGF_messages_messages_chats) ||
                           (o.cons == TGC_messages_messagesSlice && f == TGF_messages_messagesSlice_chats) ||
                           (o.cons == TGC_messages_channelMessages && f == TGF_messages_channelMessages_chats);
        if (!msgs && !users && !chats) {
            tl_skipf(&r, &o);
            continue;
        }
        int k = tl_vec(&r);
        for (int i = 0; i < k && !r.bad; i++) {
            if (msgs) {
                uint8_t pk;
                int64_t pid;
                tg_msg_t *m = n < max ? &out[n] : NULL;
                static tg_msg_t junk;
                read_message(&r, m ? m : &junk, &pk, &pid);
                if (m && m->id > min_id) {
                    n++;
                }
            } else if (users) {
                int64_t id;
                uint64_t h;
                char name[48];
                read_user(&r, &id, &h, name, sizeof name);
                for (int j = 0; j < n; j++) {
                    if (out[j].from == id && !out[j].from_name[0]) {
                        snprintf(out[j].from_name, 48, "%s", name);
                    }
                }
            } else {
                tg_peer_t c;
                read_chat(&r, &c);
                for (int j = 0; j < n; j++) {
                    if (out[j].from == c.id && !out[j].from_name[0]) {
                        snprintf(out[j].from_name, 48, "%s", c.title);
                    }
                }
            }
        }
    }
    if (r.bad) {
        snprintf(s_err, sizeof s_err, "A BAD LIST OF MESSAGES");
        return -1;
    }
    return n;
}

// ---------------------------------------------------------------- the updates
static int add_id(int64_t *ids, int n, int max, int64_t id)
{
    for (int i = 0; i < n; i++) {
        if (ids[i] == id) {
            return n;
        }
    }
    if (n < max) {
        ids[n++] = id;
    }
    return n;
}
static int one_update(tl_r *r, int64_t *ids, int n, int max)
{
    tl_o o;
    if (!tl_open(r, &o)) {
        return n;
    }
    int f;
    while ((f = tl_next(r, &o)) >= 0) {
        if ((o.cons == TGC_updateNewMessage && f == TGF_updateNewMessage_message) ||
            (o.cons == TGC_updateNewChannelMessage && f == TGF_updateNewChannelMessage_message)) {
            static tg_msg_t m;
            uint8_t pk;
            int64_t pid;
            if (read_message(r, &m, &pk, &pid) && pid) {
                n = add_id(ids, n, max, pid);
            }
        } else {
            tl_skipf(r, &o);
        }
    }
    return n;
}
int tg_api_update_peers(tl_r *r, int64_t *ids, int max)
{
    tl_o o;
    int n = 0, f;
    if (!tl_open(r, &o)) {
        return 0;
    }
    while ((f = tl_next(r, &o)) >= 0) {
        if (o.cons == TGC_updateShortMessage && f == TGF_updateShortMessage_user_id) {
            n = add_id(ids, n, max, (int64_t)tl_u64(r));
        } else if (o.cons == TGC_updateShortChatMessage && f == TGF_updateShortChatMessage_chat_id) {
            n = add_id(ids, n, max, (int64_t)tl_u64(r));
        } else if (o.cons == TGC_updateShort && f == TGF_updateShort_update) {
            n = one_update(r, ids, n, max);
        } else if ((o.cons == TGC_updates && f == TGF_updates_updates) ||
                   (o.cons == TGC_updatesCombined && f == TGF_updatesCombined_updates)) {
            int k = tl_vec(r);
            for (int i = 0; i < k && !r->bad; i++) {
                n = one_update(r, ids, n, max);
            }
        } else {
            tl_skipf(r, &o);
        }
    }
    return n;
}
