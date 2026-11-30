// GMAIL: the watcher (main/watch.h): in each background round, the new unread mails of the Primary inbox become
// notices (the title = the sender, the text = the subject, the link "uid=<n>": the app opens at the mail). The first
// check only keeps the start point (no notices of old mail). The app and the watcher share the store key gmail_seen:
// the newest mail that the user saw in the app or got as a notice.
#include <stdio.h>
#include <string.h>
#include "gm_imap.h"
#include "tfn/notify.h"
#include "tfn/settings.h"
#include "tfn/watch.h"

#define NEW_MAX 8

static gm_head_t s_h[NEW_MAX];

static void check(void)
{
    gm_acct_t a;
    if (!gm_acct_load(&a)) {
        return;
    }
    char err[96];
    gm_t *g = gm_open(&a, NULL, err, sizeof err);
    memset(&a, 0, sizeof a);
    if (!g) {
        char st[140];
        snprintf(st, sizeof st, "THE LAST BACKGROUND CHECK: %s", err);
        tfn_secret_set("status", st);
        return;
    }
    char sh[16];  // (SHOW of the page and the app: the whole inbox or PRIMARY)
    gm_set_mode(tfn_secret_get("show", sh, sizeof sh) > 0 && !strcmp(sh, "PRIMARY"));
    uint32_t seen = store_get("gmail_seen", 0);
    int n = gm_list(g, seen, true, s_h, NEW_MAX, err, sizeof err);
    gm_close(g);
    if (n <= 0) {
        return;
    }
    if (!seen) {  // (the first check: the start point only)
        store_set("gmail_seen", s_h[0].uid);
        return;
    }
    uint32_t top = seen;
    for (int i = n - 1; i >= 0; i--) {  // (the oldest new mail first: the newest is on top of the list)
        char link[24];
        snprintf(link, sizeof link, "uid=%lu", (unsigned long)s_h[i].uid);
        tfn_notify(s_h[i].from, s_h[i].subj, link);
        if (s_h[i].uid > top) {
            top = s_h[i].uid;
        }
    }
    store_set("gmail_seen", top);
}

const watch_t watch_gmail = {15, NULL, check};
