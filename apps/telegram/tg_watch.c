// TELEGRAM: the watcher (main/watch.h): in each background round, the new messages of the chosen chats become notices
// (the title = the chat, the text = the sender and the text; the link "chat=<id>": the app opens at the chat). Only the
// messages after the last one that the user saw or that a notice told; up to 3 notices for each chat in a round. No
// round while the app is open (the store key tg_open): the app shows the messages itself.
#include <stdio.h>
#include <string.h>
#include "tfn/notify.h"
#include "tfn/settings.h"
#include "tg_store.h"
#include "tfn/watch.h"

#define PER_CHAT 3

static tgs_chat_t s_c[TG_CHATS_MAX];
static tg_msg_t s_m[PER_CHAT + 2];

static const char *media_word(int m)
{
    static const char *const W[] = {"",       "[PHOTO]", "[VIDEO]", "[VOICE]",   "[AUDIO]", "[STICKER]", "[GIF]",
                                    "[FILE]", "[LINK]",  "[PLACE]", "[CONTACT]", "[POLL]",  "[MEDIA]",   ""};
    return m >= 0 && m < (int)(sizeof W / sizeof W[0]) ? W[m] : "";
}

static void check(void)
{
    if (store_get("tg_open", 0)) {
        return;
    }
    tg_auth_t a;
    int api;
    char hash[48];
    if (!tgs_auth_load(&a) || !tgs_api(&api, hash, sizeof hash)) {
        return;
    }
    int n = tgs_chats_load(s_c, TG_CHATS_MAX);
    if (!n) {
        return;
    }
    tg_t *t = tg_new(api, NULL, NULL);
    if (!t) {
        return;
    }
    bool changed = false;
    if (tg_connect(t, &a, NULL)) {
        for (int i = 0; i < n; i++) {
            const int32_t from = s_c[i].seen > s_c[i].noticed ? s_c[i].seen : s_c[i].noticed;
            int k = tg_api_history(t, &s_c[i].p, from, PER_CHAT, s_m, PER_CHAT);
            if (k <= 0) {
                continue;
            }
            for (int j = k - 1; j >= 0; j--) {  // (the oldest new message first)
                const tg_msg_t *m = &s_m[j];
                if (m->id > s_c[i].noticed) {
                    s_c[i].noticed = m->id;
                    changed = true;
                }
                if (m->out || m->media == TM_SERVICE || m->id <= from) {
                    continue;
                }
                char text[160], link[32];
                const char *w = media_word(m->media);
                if (s_c[i].p.broadcast || !m->from_name[0]) {
                    snprintf(text, sizeof text, "%s%s%s", w, *w && m->text[0] ? " " : "", m->text);
                } else {
                    snprintf(text, sizeof text, "%s: %s%s%s", m->from_name, w, *w && m->text[0] ? " " : "", m->text);
                }
                snprintf(link, sizeof link, "chat=%lld", (long long)s_c[i].p.id);
                tfn_notify(s_c[i].p.title, text, link);
            }
        }
        tg_auth_t now;
        tg_auth_get(t, &now);
        if (now.salt != a.salt || now.toff != a.toff) {
            tgs_auth_save(&now);  // (a new salt: the next link starts right)
        }
    } else {
        char st[140];
        snprintf(st, sizeof st, "THE LAST BACKGROUND CHECK: %s", tg_err(t));
        tfn_secret_set("status", st);
    }
    tg_free(t);
    if (changed) {
        tgs_chats_save(s_c, n);
    }
    memset(&a, 0, sizeof a);
}

const watch_t watch_telegram = {15, NULL, check};
