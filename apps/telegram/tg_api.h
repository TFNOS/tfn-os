#pragma once
// TELEGRAM: the API calls of the app and of its watcher: the login (the code, the 2-step password with
// SRP), the chats, the messages of a chat, the chats that an update names.
#include <stdbool.h>
#include <stdint.h>
#include "tg_mt.h"

// the result of a call
enum {
    TA_OK,
    TA_FAIL,
    TA_MIGRATE,
    TA_PASSWORD,
    TA_FLOOD
};

enum {
    TP_USER = 1,
    TP_CHAT,
    TP_CHANNEL
};
#define TG_TITLE 64
typedef struct {
    uint8_t kind;    // TP_*
    bool broadcast;  // a channel (not a group)
    int64_t id;
    uint64_t hash;  // the access_hash
    char title[TG_TITLE];
    int32_t top;  // the id of the last message
    int32_t unread;
    int32_t date;  // the time of the last message (s)
} tg_peer_t;

enum {
    TM_NONE,
    TM_PHOTO,
    TM_VIDEO,
    TM_VOICE,
    TM_AUDIO,
    TM_STICKER,
    TM_GIF,
    TM_FILE,
    TM_LINK,
    TM_PLACE,
    TM_CONTACT,
    TM_POLL,
    TM_OTHER,
    TM_SERVICE
};
#define TG_TEXT 1500
typedef struct {
    int32_t id;
    int32_t date;
    bool out;      // the user sent it
    int64_t from;  // the sender (a user or a chat)
    char from_name[48];
    uint8_t media;  // TM_*
    char text[TG_TEXT];
} tg_msg_t;

// the login: auth.sendCode -> hash (the code comes in the Telegram app of the user); *dc = the home DC on TA_MIGRATE
int tg_api_send_code(tg_t *t, const char *phone, int api_id, const char *api_hash, char *hash, int nh, int *dc);
// auth.signIn with the code: TA_OK (the name of the user in name), TA_PASSWORD (the 2-step password is next),
// TA_MIGRATE (*dc), TA_FAIL
int tg_api_sign_in(tg_t *t, const char *phone, const char *hash, const char *code, char *name, int nn, int *dc);
// the 2-step password (account.getPassword, SRP, auth.checkPassword)
int tg_api_password(tg_t *t, const char *pw, char *name, int nn);
// the chats (the newest first), up to max; the count, -1 = a fault
int tg_api_dialogs(tg_t *t, tg_peer_t *out, int max);
// the messages of a chat: up to limit, the newest first, only ids above min_id (0: any); the count, -1 = a fault
int tg_api_history(tg_t *t, const tg_peer_t *p, int32_t min_id, int limit, tg_msg_t *out, int max);
// an Updates object of the server: the ids of the chats with a new message (up to max); the count
int tg_api_update_peers(tl_r *r, int64_t *ids, int max);
// the text of a fault of the last call (for the user)
const char *tg_api_err(tg_t *t);
// the wait of a FLOOD_WAIT (s), or 0
int tg_api_flood(tg_t *t);

// (the tests) SRP of the 2-step password with a given random a (256 bytes): A and M1 (256 and 32 bytes)
bool tg_srp(const uint8_t *salt1, int n1, const uint8_t *salt2, int n2, uint32_t g, const uint8_t p[256],
            const uint8_t *srp_b, int nb, const char *pw, const uint8_t a[256], uint8_t A[256], uint8_t M1[32]);
