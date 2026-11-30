// REDDIT: the watcher (main/watch.h): in each background round, the new entries of the inbox feed (the private RSS
// address of the inbox, the secret "inbox": replies, mentions, private messages) become notices (the title =
// "u/<author>", the text = the subject and the start of the text; a tap opens the app at the INBOX). Only the entries
// after the newest one that a notice told (the store key rd_seen_t: its time); the first check only keeps the start point.
#include <stdio.h>
#include <string.h>
#include "tfn/notify.h"
#include "tfn/settings.h"
#include "rd_api.h"
#include "tfn/watch.h"

#define NEW_MAX 8
static rd_item_t s_m[NEW_MAX];
static char s_pool[NEW_MAX * 400];

static void check(void)
{
    static char url[600];
    if (tfn_secret_get("inbox", url, sizeof url) <= 0) {
        return;
    }
    const int n = rd_feed(url, s_m, NEW_MAX, s_pool, sizeof s_pool, NULL);
    memset(url, 0, sizeof url);
    rd_free_buf();
    if (n < 0) {
        char st[140];
        snprintf(st, sizeof st, "THE LAST BACKGROUND CHECK: %s", rd_err());
        tfn_secret_set("status", st);
        return;
    }
    const uint32_t seen = store_get("rd_seen_t", 0);
    uint32_t top = seen;
    for (int i = n - 1; i >= 0; i--) {  // (the oldest new one first: the feed gives the newest first)
        const rd_item_t *m = &s_m[i];
        if ((uint32_t)m->created > top) {
            top = (uint32_t)m->created;
        }
        if (!seen || (uint32_t)m->created <= seen) {
            continue;
        }
        char title[48], text[200];
        snprintf(title, sizeof title, "u/%s", m->author[0] ? m->author : "reddit");
        snprintf(text, sizeof text, "%s%s%s", m->title, m->title[0] && m->text[0] ? ": " : "", m->text);
        tfn_notify(title, text, "list=inbox");
    }
    if (top != seen || !seen) {
        store_set("rd_seen_t", top ? top : 1);
    }
}

const watch_t watch_reddit = {15, NULL, check};
