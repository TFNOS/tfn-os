// TELEGRAM: what the app and its watcher keep (tg_store.h)
#include "tg_store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tfn/watch.h"

#ifdef ESP_PLATFORM
#define CHATS "/data/tg_chats.bin"
#else
#define CHATS "sandbox/tg_chats.bin"  // (the PC test)
#endif
#define AUTH_V 1

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int b64_enc(const uint8_t *in, int n, char *out)
{
    int k = 0;
    for (int i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16 | (i + 1 < n ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
        out[k++] = B64[v >> 18 & 63];
        out[k++] = B64[v >> 12 & 63];
        out[k++] = i + 1 < n ? B64[v >> 6 & 63] : '=';
        out[k++] = i + 2 < n ? B64[v & 63] : '=';
    }
    out[k] = 0;
    return k;
}
static int b64_dec(const char *in, uint8_t *out, int max)
{
    int k = 0, bits = 0;
    uint32_t v = 0;
    for (; *in && *in != '='; in++) {
        const char *p = strchr(B64, *in);
        if (!p) {
            return -1;
        }
        v = v << 6 | (uint32_t)(p - B64);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (k >= max) {
                return -1;
            }
            out[k++] = (uint8_t)(v >> bits);
        }
    }
    return k;
}

bool tgs_auth_load(tg_auth_t *a)
{
    memset(a, 0, sizeof *a);
    char s[400];
    if (tfn_secret_get("auth", s, sizeof s) <= 0) {
        return false;
    }
    uint8_t b[280];
    int n = b64_dec(s, b, sizeof b);
    memset(s, 0, sizeof s);
    if (n != 271 || b[0] != AUTH_V) {
        memset(b, 0, sizeof b);
        return false;
    }
    a->dc = b[1] & 15;
    a->test = (b[1] & 0x80) != 0;
    memcpy(a->key, b + 2, 256);
    a->salt = 0;
    for (int i = 0; i < 8; i++) {
        a->salt |= (uint64_t)b[258 + i] << (8 * i);
    }
    a->toff = (int32_t)((uint32_t)b[266] | (uint32_t)b[267] << 8 | (uint32_t)b[268] << 16 | (uint32_t)b[269] << 24);
    a->has_key = b[270] != 0;
    memset(b, 0, sizeof b);
    return a->has_key && a->dc >= 1 && a->dc <= 5;
}
bool tgs_auth_save(const tg_auth_t *a)
{
    uint8_t b[271];
    b[0] = AUTH_V;
    b[1] = (uint8_t)((a->dc & 15) | (a->test ? 0x80 : 0));
    memcpy(b + 2, a->key, 256);
    for (int i = 0; i < 8; i++) {
        b[258 + i] = (uint8_t)(a->salt >> (8 * i));
    }
    for (int i = 0; i < 4; i++) {
        b[266 + i] = (uint8_t)((uint32_t)a->toff >> (8 * i));
    }
    b[270] = a->has_key;
    char s[400];
    b64_enc(b, 271, s);
    memset(b, 0, sizeof b);
    bool ok = tfn_secret_set("auth", s);
    memset(s, 0, sizeof s);
    return ok;
}
void tgs_auth_drop(void)
{
    tfn_secret_set("auth", NULL);
}

int tgs_chats_load(tgs_chat_t *c, int max)
{
    FILE *f = fopen(CHATS, "rb");
    if (!f) {
        return 0;
    }
    uint32_t v = 0, n = 0;
    int k = 0;
    if (fread(&v, 4, 1, f) == 1 && v == (0x54470000u | sizeof(tgs_chat_t)) && fread(&n, 4, 1, f) == 1) {
        for (; k < (int)n && k < max; k++) {
            if (fread(&c[k], sizeof c[k], 1, f) != 1) {
                break;
            }
        }
    }
    fclose(f);
    return k;
}
bool tgs_chats_save(const tgs_chat_t *c, int n)
{
    FILE *f = fopen(CHATS, "wb");
    if (!f) {
        return false;
    }
    uint32_t v = 0x54470000u | sizeof(tgs_chat_t), k = (uint32_t)n;
    bool ok = fwrite(&v, 4, 1, f) == 1 && fwrite(&k, 4, 1, f) == 1 &&
              (n == 0 || fwrite(c, sizeof c[0], (size_t)n, f) == (size_t)n);
    fclose(f);
    return ok;
}

bool tgs_api(int *id, char *hash, int nh)
{
    char s[80];
    *id = 0;
    hash[0] = 0;
    if (tfn_secret_get("api_id", s, sizeof s) > 0) {
        *id = atoi(s);
    }
    if (tfn_secret_get("api_hash", hash, nh) <= 0) {
        hash[0] = 0;
    }
    return *id > 0 && hash[0];
}
