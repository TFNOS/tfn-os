// TELEGRAM: the crypto (tg_crypto.h). Plain C with no library, so the PC tests run the same code as the board.
#include "tg_crypto.h"
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_random.h"
#else
#include <time.h>
#endif

void tg_rand(void *b, int n)
{
#ifdef ESP_PLATFORM
    esp_fill_random(b, (size_t)n);
#else
    static uint64_t x;
    if (!x) {
        x = (uint64_t)time(NULL) * 0x9E3779B97F4A7C15ULL ^ (uint64_t)(uintptr_t)b;
    }
    for (int i = 0; i < n; i++) {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        ((uint8_t *)b)[i] = (uint8_t)(x >> 24);
    }
#endif
}

// ---------------------------------------------------------------- SHA-1
#define ROL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
static void sha1_block(uint32_t h[5], const uint8_t *p)
{
    uint32_t w[80];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    }
    for (int i = 16; i < 80; i++) {
        w[i] = ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5A827999;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDC;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6;
        }
        uint32_t t = ROL(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = ROL(b, 30);
        b = a;
        a = t;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
}
void tg_sha1(const void *d, int n, uint8_t out[20])
{
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    const uint8_t *p = d;
    int left = n;
    for (; left >= 64; left -= 64, p += 64) {
        sha1_block(h, p);
    }
    uint8_t b[128] = {0};
    memcpy(b, p, (size_t)left);
    b[left] = 0x80;
    int tot = left + 9 <= 64 ? 64 : 128;
    uint64_t bits = (uint64_t)n * 8;
    for (int i = 0; i < 8; i++) {
        b[tot - 1 - i] = (uint8_t)(bits >> (8 * i));
    }
    for (int i = 0; i < tot; i += 64) {
        sha1_block(h, b + i);
    }
    for (int i = 0; i < 5; i++) {
        out[4 * i] = (uint8_t)(h[i] >> 24);
        out[4 * i + 1] = (uint8_t)(h[i] >> 16);
        out[4 * i + 2] = (uint8_t)(h[i] >> 8);
        out[4 * i + 3] = (uint8_t)h[i];
    }
}

// ---------------------------------------------------------------- SHA-256
static const uint32_t K256[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
static void sha256_block(uint32_t h[8], const uint8_t *p)
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = hh + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & f) ^ (~e & g)) + K256[i] + w[i];
        uint32_t t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        hh = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
}
void tg_sha256_start(tg_sha256_t *c)
{
    static const uint32_t H0[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(c->h, H0, sizeof H0);
    c->len = 0;
    c->nb = 0;
}
void tg_sha256_add(tg_sha256_t *c, const void *d, int n)
{
    const uint8_t *p = d;
    c->len += (uint64_t)n;
    while (n > 0) {
        int k = 64 - c->nb < n ? 64 - c->nb : n;
        memcpy(c->buf + c->nb, p, (size_t)k);
        c->nb += k;
        p += k;
        n -= k;
        if (c->nb == 64) {
            sha256_block(c->h, c->buf);
            c->nb = 0;
        }
    }
}
void tg_sha256_end(tg_sha256_t *c, uint8_t out[32])
{
    uint64_t bits = c->len * 8;
    uint8_t pad = 0x80, z = 0;
    tg_sha256_add(c, &pad, 1);
    while (c->nb != 56) {
        tg_sha256_add(c, &z, 1);
    }
    uint8_t L[8];
    for (int i = 0; i < 8; i++) {
        L[i] = (uint8_t)(bits >> (56 - 8 * i));
    }
    tg_sha256_add(c, L, 8);
    for (int i = 0; i < 8; i++) {
        out[4 * i] = (uint8_t)(c->h[i] >> 24);
        out[4 * i + 1] = (uint8_t)(c->h[i] >> 16);
        out[4 * i + 2] = (uint8_t)(c->h[i] >> 8);
        out[4 * i + 3] = (uint8_t)c->h[i];
    }
}
void tg_sha256(const void *d, int n, uint8_t out[32])
{
    tg_sha256_t c;
    tg_sha256_start(&c);
    tg_sha256_add(&c, d, n);
    tg_sha256_end(&c, out);
}
void tg_sha256_2(const void *a, int na, const void *b, int nb, uint8_t out[32])
{
    tg_sha256_t c;
    tg_sha256_start(&c);
    tg_sha256_add(&c, a, na);
    tg_sha256_add(&c, b, nb);
    tg_sha256_end(&c, out);
}

// ---------------------------------------------------------------- SHA-512 and PBKDF2 (the 2-step password: SRP)
static const uint64_t K512[80] = {
        0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
        0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
        0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
        0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
        0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
        0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
        0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
        0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
        0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
        0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
        0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
        0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
        0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
        0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
        0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
        0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
        0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
        0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
        0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
        0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL};
#define R64(x, n) (((x) >> (n)) | ((x) << (64 - (n))))
static void sha512_block(uint64_t h[8], const uint8_t *p)
{
    uint64_t w[80];
    for (int i = 0; i < 16; i++) {
        uint64_t v = 0;
        for (int j = 0; j < 8; j++) {
            v = v << 8 | p[8 * i + j];
        }
        w[i] = v;
    }
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = R64(w[i - 15], 1) ^ R64(w[i - 15], 8) ^ (w[i - 15] >> 7);
        uint64_t s1 = R64(w[i - 2], 19) ^ R64(w[i - 2], 61) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint64_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 80; i++) {
        uint64_t t1 = hh + (R64(e, 14) ^ R64(e, 18) ^ R64(e, 41)) + ((e & f) ^ (~e & g)) + K512[i] + w[i];
        uint64_t t2 = (R64(a, 28) ^ R64(a, 34) ^ R64(a, 39)) + ((a & b) ^ (a & c) ^ (b & c));
        hh = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
}
static void sha512_parts(const void *a, int na, const void *b, int nb, uint8_t out[64])
{
    uint64_t h[8] = {0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
                     0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL};
    uint8_t buf[128];
    int k = 0;
    const uint8_t *parts[2] = {a, b};
    const int lens[2] = {na, nb};
    for (int q = 0; q < 2; q++) {
        for (int i = 0; i < lens[q]; i++) {
            buf[k++] = parts[q][i];
            if (k == 128) {
                sha512_block(h, buf);
                k = 0;
            }
        }
    }
    uint64_t bits = (uint64_t)(na + nb) * 8;
    buf[k++] = 0x80;
    if (k > 112) {
        while (k < 128) {
            buf[k++] = 0;
        }
        sha512_block(h, buf);
        k = 0;
    }
    while (k < 120) {
        buf[k++] = 0;
    }
    for (int i = 0; i < 8; i++) {
        buf[120 + i] = (uint8_t)(bits >> (56 - 8 * i));
    }
    sha512_block(h, buf);
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            out[8 * i + j] = (uint8_t)(h[i] >> (56 - 8 * j));
        }
    }
}
void tg_sha512(const void *d, int n, uint8_t out[64])
{
    sha512_parts(d, n, NULL, 0, out);
}

// HMAC-SHA512 with the inner and outer states kept (the PBKDF2 loop of 100000 rounds)
typedef struct {
    uint64_t ih[8], oh[8];
} hmac512_t;
static void h512_init(uint64_t h[8])
{
    static const uint64_t H0[8] = {0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL,
                                   0xa54ff53a5f1d36f1ULL, 0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
                                   0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL};
    memcpy(h, H0, sizeof H0);
}
static void hmac512_key(hmac512_t *m, const void *key, int nk)
{
    uint8_t k[128] = {0}, b[128];
    if (nk > 128) {
        tg_sha512(key, nk, k);
    } else {
        memcpy(k, key, (size_t)nk);
    }
    for (int i = 0; i < 128; i++) {
        b[i] = k[i] ^ 0x36;
    }
    h512_init(m->ih);
    sha512_block(m->ih, b);
    for (int i = 0; i < 128; i++) {
        b[i] = k[i] ^ 0x5c;
    }
    h512_init(m->oh);
    sha512_block(m->oh, b);
}
// the end of a SHA-512 that had one block (128 bytes) already, with a message of n bytes (n <= 111)
static void h512_tail(const uint64_t h0[8], const uint8_t *d, int n, uint8_t out[64])
{
    uint64_t h[8];
    memcpy(h, h0, sizeof h);
    uint8_t buf[128] = {0};
    memcpy(buf, d, (size_t)n);
    buf[n] = 0x80;
    uint64_t bits = (uint64_t)(128 + n) * 8;
    for (int i = 0; i < 8; i++) {
        buf[120 + i] = (uint8_t)(bits >> (56 - 8 * i));
    }
    sha512_block(h, buf);
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            out[8 * i + j] = (uint8_t)(h[i] >> (56 - 8 * j));
        }
    }
}
void tg_pbkdf2_sha512(const void *pw, int npw, const void *salt, int nsalt, int iter, uint8_t out[64])
{
    hmac512_t m;
    hmac512_key(&m, pw, npw);
    // U1 = HMAC(salt || 00 00 00 01): the salt can be long, so a full inner hash
    uint8_t u[64], t[64];
    {
        uint64_t h[8];
        memcpy(h, m.ih, sizeof h);
        uint8_t buf[128];
        int k = 0;
        const uint8_t one[4] = {0, 0, 0, 1};
        const uint8_t *parts[2] = {salt, one};
        const int lens[2] = {nsalt, 4};
        for (int q = 0; q < 2; q++) {
            for (int i = 0; i < lens[q]; i++) {
                buf[k++] = parts[q][i];
                if (k == 128) {
                    sha512_block(h, buf);
                    k = 0;
                }
            }
        }
        uint64_t bits = (uint64_t)(128 + nsalt + 4) * 8;
        buf[k++] = 0x80;
        if (k > 112) {
            while (k < 128) {
                buf[k++] = 0;
            }
            sha512_block(h, buf);
            k = 0;
        }
        while (k < 120) {
            buf[k++] = 0;
        }
        for (int i = 0; i < 8; i++) {
            buf[120 + i] = (uint8_t)(bits >> (56 - 8 * i));
        }
        sha512_block(h, buf);
        uint8_t in[64];
        for (int i = 0; i < 8; i++) {
            for (int j = 0; j < 8; j++) {
                in[8 * i + j] = (uint8_t)(h[i] >> (56 - 8 * j));
            }
        }
        h512_tail(m.oh, in, 64, u);
    }
    memcpy(t, u, 64);
    for (int r = 1; r < iter; r++) {
        uint8_t in[64];
        h512_tail(m.ih, u, 64, in);
        h512_tail(m.oh, in, 64, u);
        for (int i = 0; i < 64; i++) {
            t[i] ^= u[i];
        }
    }
    memcpy(out, t, 64);
}

// ---------------------------------------------------------------- AES-256
static const uint8_t SBOX[256] = {
        0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76, 0xca, 0x82,
        0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0, 0xb7, 0xfd, 0x93, 0x26,
        0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15, 0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96,
        0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75, 0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0,
        0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84, 0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb,
        0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf, 0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f,
        0x50, 0x3c, 0x9f, 0xa8, 0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff,
        0xf3, 0xd2, 0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
        0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb, 0xe0, 0x32,
        0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79, 0xe7, 0xc8, 0x37, 0x6d,
        0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08, 0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6,
        0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a, 0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e,
        0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e, 0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e,
        0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf, 0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f,
        0xb0, 0x54, 0xbb, 0x16};
static uint8_t INV[256];
static void inv_init(void)
{
    if (INV[0x63] == 0 && INV[0] == 0) {
        for (int i = 0; i < 256; i++) {
            INV[SBOX[i]] = (uint8_t)i;
        }
    }
}
static uint8_t xt(uint8_t x)
{
    return (uint8_t)((x << 1) ^ ((x & 0x80) ? 0x1b : 0));
}
static uint8_t gm(uint8_t a, uint8_t b)
{
    uint8_t r = 0;
    while (b) {
        if (b & 1) {
            r ^= a;
        }
        a = xt(a);
        b >>= 1;
    }
    return r;
}
void tg_aes_key_enc(tg_aes_t *a, const uint8_t key[32])
{
    uint8_t *w = (uint8_t *)a->rk;
    memcpy(w, key, 32);
    uint8_t rc = 1;
    for (int i = 8; i < 60; i++) {
        uint8_t t[4];
        memcpy(t, w + 4 * (i - 1), 4);
        if (i % 8 == 0) {
            uint8_t u = t[0];
            t[0] = (uint8_t)(SBOX[t[1]] ^ rc);
            t[1] = SBOX[t[2]];
            t[2] = SBOX[t[3]];
            t[3] = SBOX[u];
            rc = xt(rc);
        } else if (i % 8 == 4) {
            for (int j = 0; j < 4; j++) {
                t[j] = SBOX[t[j]];
            }
        }
        for (int j = 0; j < 4; j++) {
            w[4 * i + j] = w[4 * (i - 8) + j] ^ t[j];
        }
    }
}
void tg_aes_key_dec(tg_aes_t *a, const uint8_t key[32])
{
    inv_init();
    tg_aes_key_enc(a, key);  // (the straight inverse cipher uses the same round keys)
}
void tg_aes_enc(const tg_aes_t *a, const uint8_t in[16], uint8_t out[16])
{
    const uint8_t *w = (const uint8_t *)a->rk;
    uint8_t s[16], t[16];
    for (int i = 0; i < 16; i++) {
        s[i] = in[i] ^ w[i];
    }
    for (int r = 1; r <= 14; r++) {
        for (int i = 0; i < 16; i++) {
            t[i] = SBOX[s[(i + 4 * (i % 4)) % 16]];  // SubBytes + ShiftRows
        }
        if (r < 14) {
            for (int c = 0; c < 4; c++) {
                uint8_t *q = t + 4 * c, a0 = q[0], a1 = q[1], a2 = q[2], a3 = q[3];
                q[0] = (uint8_t)(xt(a0) ^ xt(a1) ^ a1 ^ a2 ^ a3);
                q[1] = (uint8_t)(a0 ^ xt(a1) ^ xt(a2) ^ a2 ^ a3);
                q[2] = (uint8_t)(a0 ^ a1 ^ xt(a2) ^ xt(a3) ^ a3);
                q[3] = (uint8_t)(xt(a0) ^ a0 ^ a1 ^ a2 ^ xt(a3));
            }
        }
        for (int i = 0; i < 16; i++) {
            s[i] = t[i] ^ w[16 * r + i];
        }
    }
    memcpy(out, s, 16);
}
void tg_aes_dec(const tg_aes_t *a, const uint8_t in[16], uint8_t out[16])
{
    const uint8_t *w = (const uint8_t *)a->rk;
    uint8_t s[16], t[16];
    for (int i = 0; i < 16; i++) {
        s[i] = in[i] ^ w[16 * 14 + i];
    }
    for (int r = 13; r >= 0; r--) {
        for (int i = 0; i < 16; i++) {
            t[(i + 4 * (i % 4)) % 16] = INV[s[i]];  // InvShiftRows + InvSubBytes
        }
        for (int i = 0; i < 16; i++) {
            t[i] ^= w[16 * r + i];
        }
        if (r > 0) {
            for (int c = 0; c < 4; c++) {
                uint8_t *q = t + 4 * c, a0 = q[0], a1 = q[1], a2 = q[2], a3 = q[3];
                q[0] = gm(a0, 14) ^ gm(a1, 11) ^ gm(a2, 13) ^ gm(a3, 9);
                q[1] = gm(a0, 9) ^ gm(a1, 14) ^ gm(a2, 11) ^ gm(a3, 13);
                q[2] = gm(a0, 13) ^ gm(a1, 9) ^ gm(a2, 14) ^ gm(a3, 11);
                q[3] = gm(a0, 11) ^ gm(a1, 13) ^ gm(a2, 9) ^ gm(a3, 14);
            }
        }
        memcpy(s, t, 16);
    }
    memcpy(out, s, 16);
}
void tg_ige_enc(uint8_t *d, int n, const uint8_t key[32], const uint8_t iv[32])
{
    tg_aes_t a;
    tg_aes_key_enc(&a, key);
    uint8_t cp[16], xp[16], x[16], t[16];
    memcpy(cp, iv, 16);
    memcpy(xp, iv + 16, 16);
    for (int o = 0; o + 16 <= n; o += 16) {
        memcpy(x, d + o, 16);
        for (int i = 0; i < 16; i++) {
            t[i] = x[i] ^ cp[i];
        }
        tg_aes_enc(&a, t, t);
        for (int i = 0; i < 16; i++) {
            t[i] ^= xp[i];
        }
        memcpy(d + o, t, 16);
        memcpy(cp, t, 16);
        memcpy(xp, x, 16);
    }
}
void tg_ige_dec(uint8_t *d, int n, const uint8_t key[32], const uint8_t iv[32])
{
    tg_aes_t a;
    tg_aes_key_dec(&a, key);
    uint8_t cp[16], xp[16], c[16], t[16];
    memcpy(cp, iv, 16);
    memcpy(xp, iv + 16, 16);
    for (int o = 0; o + 16 <= n; o += 16) {
        memcpy(c, d + o, 16);
        for (int i = 0; i < 16; i++) {
            t[i] = c[i] ^ xp[i];
        }
        tg_aes_dec(&a, t, t);
        for (int i = 0; i < 16; i++) {
            t[i] ^= cp[i];
        }
        memcpy(d + o, t, 16);
        memcpy(xp, t, 16);
        memcpy(cp, c, 16);
    }
}

// ---------------------------------------------------------------- numbers
static void bn_norm(tg_bn *a)
{
    while (a->n > 0 && a->d[a->n - 1] == 0) {
        a->n--;
    }
}
void bn_from_be(tg_bn *a, const uint8_t *b, int n)
{
    memset(a, 0, sizeof *a);
    for (int i = 0; i < n && i / 4 < BN_LIMBS; i++) {
        int bit = n - 1 - i;  // (the byte number from the low end)
        if (bit / 4 < BN_LIMBS) {
            a->d[bit / 4] |= (uint32_t)b[i] << (8 * (bit % 4));
        }
    }
    a->n = BN_LIMBS;
    bn_norm(a);
}
void bn_to_be(const tg_bn *a, uint8_t *b, int n)
{
    for (int i = 0; i < n; i++) {
        int k = n - 1 - i;
        b[i] = k / 4 < a->n ? (uint8_t)(a->d[k / 4] >> (8 * (k % 4))) : 0;
    }
}
int bn_cmp(const tg_bn *a, const tg_bn *b)
{
    if (a->n != b->n) {
        return a->n > b->n ? 1 : -1;
    }
    for (int i = a->n - 1; i >= 0; i--) {
        if (a->d[i] != b->d[i]) {
            return a->d[i] > b->d[i] ? 1 : -1;
        }
    }
    return 0;
}
bool bn_is_zero(const tg_bn *a)
{
    return a->n == 0;
}
int bn_bits(const tg_bn *a)
{
    if (!a->n) {
        return 0;
    }
    int b = 32;
    uint32_t t = a->d[a->n - 1];
    while (!(t & 0x80000000u)) {
        t <<= 1;
        b--;
    }
    return 32 * (a->n - 1) + b;
}
void bn_sub(tg_bn *r, const tg_bn *a, const tg_bn *b)
{
    uint64_t br = 0;
    int n = a->n;
    for (int i = 0; i < n; i++) {
        uint64_t v = (uint64_t)a->d[i] - (i < b->n ? b->d[i] : 0) - br;
        r->d[i] = (uint32_t)v;
        br = (v >> 63) & 1;
    }
    r->n = n;
    bn_norm(r);
}
void bn_add(tg_bn *r, const tg_bn *a, const tg_bn *b)
{
    int n = a->n > b->n ? a->n : b->n;
    uint64_t c = 0;
    for (int i = 0; i < n; i++) {
        c += (uint64_t)(i < a->n ? a->d[i] : 0) + (i < b->n ? b->d[i] : 0);
        r->d[i] = (uint32_t)c;
        c >>= 32;
    }
    r->n = n;
    if (c && n < BN_LIMBS) {
        r->d[r->n++] = (uint32_t)c;
    }
}
void bn_mul(tg_bn *r, const tg_bn *a, const tg_bn *b)
{
    static tg_bn t;  // (the net task only: r may be a or b)
    memset(&t, 0, sizeof t);
    for (int i = 0; i < a->n; i++) {
        uint64_t c = 0;
        for (int j = 0; j < b->n && i + j < BN_LIMBS; j++) {
            c += (uint64_t)a->d[i] * b->d[j] + t.d[i + j];
            t.d[i + j] = (uint32_t)c;
            c >>= 32;
        }
        if (i + b->n < BN_LIMBS) {
            t.d[i + b->n] = (uint32_t)c;
        }
    }
    t.n = a->n + b->n < BN_LIMBS ? a->n + b->n : BN_LIMBS;
    bn_norm(&t);
    *r = t;
}
// r = a mod m by shifts (any a)
bool bn_mod(tg_bn *r, const tg_bn *a, const tg_bn *m)
{
    if (!m->n) {
        return false;
    }
    static tg_bn x;
    memset(&x, 0, sizeof x);
    for (int i = bn_bits(a) - 1; i >= 0; i--) {
        // x = 2x + bit
        uint32_t c = (a->d[i / 32] >> (i % 32)) & 1;
        for (int k = 0; k < m->n + 1; k++) {
            uint32_t v = x.d[k];
            x.d[k] = v << 1 | c;
            c = v >> 31;
        }
        x.n = m->n + 1;
        bn_norm(&x);
        if (bn_cmp(&x, m) >= 0) {
            bn_sub(&x, &x, m);
        }
    }
    *r = x;
    return true;
}

// Montgomery: m odd, k limbs
static uint32_t m0inv(uint32_t m0)
{
    uint32_t x = 1;
    for (int i = 0; i < 5; i++) {
        x *= 2 - m0 * x;  // (Newton: x = m0^-1 mod 2^32)
    }
    return (uint32_t)(0u - x);
}
// r = a * b / R mod m (a, b < m; k limbs each, zero filled)
static void mont(uint32_t *r, const uint32_t *a, const uint32_t *b, const uint32_t *m, int k, uint32_t mi)
{
    uint32_t t[BN_LIMBS / 2 + 3];
    memset(t, 0, sizeof(uint32_t) * (size_t)(k + 2));
    for (int i = 0; i < k; i++) {
        uint64_t c = 0;
        for (int j = 0; j < k; j++) {
            c += (uint64_t)a[j] * b[i] + t[j];
            t[j] = (uint32_t)c;
            c >>= 32;
        }
        c += t[k];
        t[k] = (uint32_t)c;
        t[k + 1] = (uint32_t)(c >> 32);
        uint32_t u = t[0] * mi;
        c = (uint64_t)u * m[0] + t[0];
        c >>= 32;
        for (int j = 1; j < k; j++) {
            c += (uint64_t)u * m[j] + t[j];
            t[j - 1] = (uint32_t)c;
            c >>= 32;
        }
        c += t[k];
        t[k - 1] = (uint32_t)c;
        t[k] = t[k + 1] + (uint32_t)(c >> 32);
    }
    // t < 2m: one subtraction at most
    bool ge = t[k] != 0;
    if (!ge) {
        ge = true;
        for (int j = k - 1; j >= 0; j--) {
            if (t[j] != m[j]) {
                ge = t[j] > m[j];
                break;
            }
        }
    }
    if (ge) {
        uint64_t br = 0;
        for (int j = 0; j < k; j++) {
            uint64_t v = (uint64_t)t[j] - m[j] - br;
            t[j] = (uint32_t)v;
            br = (v >> 63) & 1;
        }
    }
    memcpy(r, t, sizeof(uint32_t) * (size_t)k);
}
// R^2 mod m (R = 2^(32k))
static void mont_r2(uint32_t *r2, const tg_bn *m)
{
    static tg_bn x, one;
    memset(&one, 0, sizeof one);
    one.d[0] = 1;
    one.n = 1;
    x = one;
    for (int i = 0; i < 64 * m->n; i++) {  // (x = 2^(64k) mod m by doubling)
        uint32_t c = 0;
        for (int j = 0; j <= m->n; j++) {
            uint32_t v = x.d[j];
            x.d[j] = v << 1 | c;
            c = v >> 31;
        }
        x.n = m->n + 1;
        bn_norm(&x);
        if (bn_cmp(&x, m) >= 0) {
            bn_sub(&x, &x, m);
        }
    }
    memset(r2, 0, sizeof(uint32_t) * (size_t)m->n);
    memcpy(r2, x.d, sizeof(uint32_t) * (size_t)x.n);
}
bool bn_modexp(tg_bn *r, const tg_bn *b, const uint8_t *e, int ne, const tg_bn *m)
{
    const int k = m->n;
    if (!k || !(m->d[0] & 1) || k > BN_LIMBS / 2) {
        return false;
    }
    const uint32_t mi = m0inv(m->d[0]);
    static uint32_t r2[BN_LIMBS / 2], bm[BN_LIMBS / 2], x[BN_LIMBS / 2], one[BN_LIMBS / 2], bb[BN_LIMBS / 2];
    mont_r2(r2, m);
    static tg_bn bred;
    bn_mod(&bred, b, m);
    memset(bb, 0, sizeof(uint32_t) * (size_t)k);
    memcpy(bb, bred.d, sizeof(uint32_t) * (size_t)bred.n);
    mont(bm, bb, r2, m->d, k, mi);  // (b in the Montgomery form)
    memset(one, 0, sizeof(uint32_t) * (size_t)k);
    one[0] = 1;
    mont(x, one, r2, m->d, k, mi);  // (1 in the Montgomery form)
    for (int i = 0; i < ne; i++) {
        for (int bit = 7; bit >= 0; bit--) {
            mont(x, x, x, m->d, k, mi);
            if (e[i] >> bit & 1) {
                mont(x, x, bm, m->d, k, mi);
            }
        }
    }
    mont(x, x, one, m->d, k, mi);
    memset(r, 0, sizeof *r);
    memcpy(r->d, x, sizeof(uint32_t) * (size_t)k);
    r->n = k;
    bn_norm(r);
    return true;
}
bool bn_modmul(tg_bn *r, const tg_bn *a, const tg_bn *b, const tg_bn *m)
{
    const int k = m->n;
    if (!k || !(m->d[0] & 1) || k > BN_LIMBS / 2) {
        return false;
    }
    const uint32_t mi = m0inv(m->d[0]);
    static uint32_t r2[BN_LIMBS / 2], aa[BN_LIMBS / 2], bb[BN_LIMBS / 2], t[BN_LIMBS / 2];
    mont_r2(r2, m);
    static tg_bn ar, brd;
    bn_mod(&ar, a, m);
    bn_mod(&brd, b, m);
    memset(aa, 0, sizeof(uint32_t) * (size_t)k);
    memset(bb, 0, sizeof(uint32_t) * (size_t)k);
    memcpy(aa, ar.d, sizeof(uint32_t) * (size_t)ar.n);
    memcpy(bb, brd.d, sizeof(uint32_t) * (size_t)brd.n);
    mont(t, aa, bb, m->d, k, mi);  // a b / R
    mont(t, t, r2, m->d, k, mi);   // a b
    memset(r, 0, sizeof *r);
    memcpy(r->d, t, sizeof(uint32_t) * (size_t)k);
    r->n = k;
    bn_norm(r);
    return true;
}

// ---------------------------------------------------------------- pq and RSA_PAD
// (no 64-bit division: the ABI of the app files has no __udivdi3 / __umoddi3)
static uint64_t mulmod(uint64_t a, uint64_t b, uint64_t m)  // a, b < m < 2^63
{
    uint64_t r = 0;
    while (b) {
        if (b & 1) {
            r += a;
            if (r >= m) {
                r -= m;
            }
        }
        a <<= 1;
        if (a >= m) {
            a -= m;
        }
        b >>= 1;
    }
    return r;
}
static uint64_t gcd64(uint64_t a, uint64_t b)  // (binary GCD)
{
    if (!a) {
        return b;
    }
    if (!b) {
        return a;
    }
    int sh = 0;
    while (!((a | b) & 1)) {
        a >>= 1;
        b >>= 1;
        sh++;
    }
    while (!(a & 1)) {
        a >>= 1;
    }
    do {
        while (!(b & 1)) {
            b >>= 1;
        }
        if (a > b) {
            uint64_t t = a;
            a = b;
            b = t;
        }
        b -= a;
    } while (b);
    return a << sh;
}
static uint64_t div64(uint64_t n, uint64_t d)  // (the shift division)
{
    uint64_t q = 0, r = 0;
    for (int i = 63; i >= 0; i--) {
        r = r << 1 | (n >> i & 1);
        if (r >= d) {
            r -= d;
            q |= 1ULL << i;
        }
    }
    return q;
}
static uint64_t f_rho(uint64_t y, uint64_t c, uint64_t n)
{
    uint64_t v = mulmod(y, y, n) + c;
    return v >= n ? v - n : v;
}
bool tg_factor(uint64_t pq, uint32_t *p, uint32_t *q)
{
    if (pq < 4 || pq >> 63) {
        return false;
    }
    for (uint64_t c = 1; c < 50; c++) {  // (Pollard rho, Brent)
        uint64_t y = 2, x = 2, g = 1, r = 1, qq = 1, ys = 2;
        const int m = 64;
        while (g == 1) {
            x = y;
            for (uint64_t i = 0; i < r; i++) {
                y = f_rho(y, c, pq);
            }
            uint64_t k = 0;
            while (k < r && g == 1) {
                ys = y;
                for (int i = 0; i < m && (uint64_t)i < r - k; i++) {
                    y = f_rho(y, c, pq);
                    qq = mulmod(qq, x > y ? x - y : y - x, pq);
                }
                g = gcd64(qq, pq);
                k += m;
            }
            r <<= 1;
            if (r > (1u << 24)) {
                break;
            }
        }
        if (g == pq) {
            do {
                ys = f_rho(ys, c, pq);
                g = gcd64(x > ys ? x - ys : ys - x, pq);
            } while (g == 1);
        }
        if (g != 1 && g != pq) {
            uint64_t a = g, b = div64(pq, g);
            if (a > b) {
                uint64_t t = a;
                a = b;
                b = t;
            }
            if (b >> 32) {
                return false;
            }
            *p = (uint32_t)a;
            *q = (uint32_t)b;
            return true;
        }
    }
    return false;
}
bool tg_rsa_old(const uint8_t *data, int n, const uint8_t mod[256], uint32_t e, uint8_t out[256])
{
    if (n > 235) {
        return false;
    }
    static uint8_t b[256];
    static tg_bn m, x, y;
    b[0] = 0;  // (255 bytes of data: under the modulus)
    tg_sha1(data, n, b + 1);
    memcpy(b + 21, data, (size_t)n);
    tg_rand(b + 21 + n, 235 - n);
    bn_from_be(&m, mod, 256);
    bn_from_be(&x, b, 256);
    uint8_t eb[4] = {(uint8_t)(e >> 24), (uint8_t)(e >> 16), (uint8_t)(e >> 8), (uint8_t)e};
    if (!bn_modexp(&y, &x, eb, 4, &m)) {
        return false;
    }
    bn_to_be(&y, out, 256);
    return true;
}
bool tg_rsa_pad(const uint8_t *data, int n, const uint8_t mod[256], uint32_t e, uint8_t out[256])
{
    if (n > 144) {
        return false;
    }
    static uint8_t pad[192], wh[224], key[32], k2[256], zero[32];
    static tg_bn m, x, y;
    bn_from_be(&m, mod, 256);
    for (int tries = 0; tries < 20; tries++) {
        memcpy(pad, data, (size_t)n);
        tg_rand(pad + n, 192 - n);
        for (int i = 0; i < 192; i++) {
            wh[i] = pad[191 - i];  // (reversed)
        }
        tg_rand(key, 32);
        tg_sha256_2(key, 32, pad, 192, wh + 192);
        memset(zero, 0, 32);
        tg_ige_enc(wh, 224, key, zero);
        uint8_t h[32];
        tg_sha256(wh, 224, h);
        for (int i = 0; i < 32; i++) {
            k2[i] = key[i] ^ h[i];
        }
        memcpy(k2 + 32, wh, 224);
        bn_from_be(&x, k2, 256);
        if (bn_cmp(&x, &m) >= 0) {
            continue;  // (a new key: the number must be under the modulus)
        }
        uint8_t eb[4] = {(uint8_t)(e >> 24), (uint8_t)(e >> 16), (uint8_t)(e >> 8), (uint8_t)e};
        if (!bn_modexp(&y, &x, eb, 4, &m)) {
            return false;
        }
        bn_to_be(&y, out, 256);
        return true;
    }
    return false;
}
