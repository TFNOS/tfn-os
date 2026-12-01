#pragma once
// TELEGRAM: an MTProto 2.0 session: TCP ("intermediate" frames) to a data center of Telegram, the creation
// of an authorization key (the DH exchange with the server, no account needed), the encrypted messages, the service
// messages (the salt, the time, the acks, the containers, gzip), the calls (rpc) and the updates that the server sends.
// One task uses a session (the network task of the app, or the watch task).
#include <stdbool.h>
#include <stdint.h>
#include "tg_tl.h"

typedef struct tg_s tg_t;

// the auth data that the app keeps (the secret store): the key of the home DC of the account
typedef struct {
    int dc;     // 1..5
    bool test;  // the test servers of Telegram
    bool has_key;
    uint8_t key[256];
    uint64_t salt;
    int32_t toff;  // the time of the server - the time of the board (s)
} tg_auth_t;

// a function for the updates of the server (an Updates object; r is valid in the call only)
typedef void (*tg_update_fn)(void *ctx, tl_r *r);

tg_t *tg_new(int api_id, tg_update_fn on_update, void *ctx);
void tg_free(tg_t *t);
// a connection to the DC of a (a new key when a->has_key is false: a then has it). false = a fault (tg_err)
bool tg_connect(tg_t *t, tg_auth_t *a, volatile bool *cancel);
void tg_disconnect(tg_t *t);
bool tg_linked(const tg_t *t);
// a call: the request (TL), the answer in *res (valid until the next call or poll). false: a fault; tg_err() has the
// text, tg_ecode() the code of an RPC error (0 = the link), for example 303 with "PHONE_MIGRATE_4"
bool tg_call(tg_t *t, const uint8_t *req, int n, tl_r *res, int timeout_ms);
// wait for messages of the server (updates) up to timeout_ms; false = the link is gone
bool tg_poll(tg_t *t, int timeout_ms);
// a ping (keeps the link alive)
bool tg_ping(tg_t *t);
const char *tg_err(const tg_t *t);
int tg_ecode(const tg_t *t);
// the auth data now (the salt can change in a session)
void tg_auth_get(const tg_t *t, tg_auth_t *a);
// the IPv4 address of a DC
const char *tg_dc_ip(int dc, bool test);
// the time of the server now (s)
int64_t tg_now(const tg_t *t);
