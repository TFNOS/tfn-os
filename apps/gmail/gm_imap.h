#pragma once
// GMAIL: the IMAP client of the app and of its watcher. IMAP over TLS to imap.gmail.com:993 (libs/tfnet),
// a login with the Gmail address and an app password (the account form of the board page /app/gmail: the secrets
// "email" and "pass"). READ ONLY: the inbox opens with EXAMINE and the mails come with BODY.PEEK (nothing is marked as
// read). Only the Primary category (the Gmail search X-GM-RAW "category:primary").
#include <stdbool.h>
#include <stdint.h>

#define GM_FROM 64
#define GM_SUBJ 160

typedef struct {
    char user[96], pass[64];
} gm_acct_t;

typedef struct {
    uint32_t uid;
    uint32_t t;  // the time of the mail (UTC seconds; 0 = not known)
    bool unread;
    char from[GM_FROM];  // the name of the sender (else the address), UTF-8
    char subj[GM_SUBJ];  // UTF-8
} gm_head_t;

typedef struct gm_s gm_t;

// the account from the secret store of the app (false = no address or no password yet)
bool gm_acct_load(gm_acct_t *a);
// a session: the TLS link, the login, the inbox (read only). NULL = a fault, err = a text for the user.
gm_t *gm_open(const gm_acct_t *a, volatile bool *cancel, char *err, int elen);
void gm_close(gm_t *g);
// the newest Primary mails (up to max, the newest first); after_uid > 0: only the mails with a bigger UID, and
// unread = true only (the watcher). Returns the count, -1 = a fault (err).
int gm_list(gm_t *g, uint32_t after_uid, bool unread_only, gm_head_t *out, int max, char *err, int elen);
// the text of one mail (UTF-8, plain: the HTML becomes text), up to tmax bytes. false = a fault (err).
bool gm_body(gm_t *g, uint32_t uid, char *text, int tmax, char *err, int elen);
// the search that gave the last list: 0 Primary, 1 the inbox with no Social / Promotions / Updates / Forums (Primary in
// other words: some accounts give nothing for "category:primary"), 2 the whole inbox; the count of each (the last list)
int gm_scope(void);
void gm_counts(int c[3]);  // (-1: the search did not run)
// SHOW (the store key gm_show): 0 = the whole inbox (the default), 1 = PRIMARY
void gm_set_mode(int primary);

// (the tests) the decoders: a header word of RFC 2047, the text of a raw mail
void gm_decode_header(const char *in, char *out, int omax);
void gm_mail_text(const char *raw, int rlen, char *text, int tmax);
