#pragma once
// TELEGRAM: what the app and its watcher keep: the auth key of the account (the secret store, "auth"), the
// chosen chats and the last message that the user saw in each (/data/tg_chats.bin), the api id and hash of the user (the
// secrets api_id / api_hash of the board page: each user makes his own: core.telegram.org/api/obtaining_api_id). Only a task with an internal stack (the app
// task, the watch task) calls these: they read the flash.
#include <stdbool.h>
#include <stdint.h>
#include "tg_api.h"

#define TG_CHATS_MAX 8

bool tgs_auth_load(tg_auth_t *a);
bool tgs_auth_save(const tg_auth_t *a);
void tgs_auth_drop(void);
// a chosen chat: the last message that the user saw in the app, the last one that a notice told
typedef struct {
    tg_peer_t p;
    int32_t seen, noticed;
} tgs_chat_t;
int tgs_chats_load(tgs_chat_t *c, int max);
bool tgs_chats_save(const tgs_chat_t *c, int n);
// the api id and hash (false: none)
bool tgs_api(int *id, char *hash, int nh);
