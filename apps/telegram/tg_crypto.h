#pragma once
// TELEGRAM: the crypto of MTProto 2.0, portable C (the same code on the PC tests and on the board): SHA-1,
// SHA-256, SHA-512, PBKDF2-HMAC-SHA512, AES-256 with IGE, numbers of up to 4096 bits (Montgomery: the modulus must be
// odd: the DH prime and the RSA keys of Telegram are), the factors of pq, RSA_PAD, random bytes.
#include <stdbool.h>
#include <stdint.h>

void tg_rand(void *b, int n);

void tg_sha1(const void *d, int n, uint8_t out[20]);
void tg_sha256(const void *d, int n, uint8_t out[32]);
// SHA-256 of two parts (a + b)
void tg_sha256_2(const void *a, int na, const void *b, int nb, uint8_t out[32]);
typedef struct {
    uint32_t h[8];
    uint8_t buf[64];
    uint64_t len;
    int nb;
} tg_sha256_t;
void tg_sha256_start(tg_sha256_t *c);
void tg_sha256_add(tg_sha256_t *c, const void *d, int n);
void tg_sha256_end(tg_sha256_t *c, uint8_t out[32]);
void tg_sha512(const void *d, int n, uint8_t out[64]);
void tg_pbkdf2_sha512(const void *pw, int npw, const void *salt, int nsalt, int iter, uint8_t out[64]);

typedef struct {
    uint32_t rk[60];
} tg_aes_t;
void tg_aes_key_enc(tg_aes_t *a, const uint8_t key[32]);
void tg_aes_key_dec(tg_aes_t *a, const uint8_t key[32]);
void tg_aes_enc(const tg_aes_t *a, const uint8_t in[16], uint8_t out[16]);
void tg_aes_dec(const tg_aes_t *a, const uint8_t in[16], uint8_t out[16]);
// AES-256-IGE in place (n: a multiple of 16; iv: 32 bytes)
void tg_ige_enc(uint8_t *d, int n, const uint8_t key[32], const uint8_t iv[32]);
void tg_ige_dec(uint8_t *d, int n, const uint8_t key[32], const uint8_t iv[32]);

// numbers: 32-bit limbs, the low limb first
#define BN_LIMBS 132
typedef struct {
    int n;  // the count of limbs in use
    uint32_t d[BN_LIMBS];
} tg_bn;
void bn_from_be(tg_bn *a, const uint8_t *b, int n);
void bn_to_be(const tg_bn *a, uint8_t *b, int n);  // n bytes, big endian (zeros at the left)
int bn_cmp(const tg_bn *a, const tg_bn *b);
void bn_sub(tg_bn *r, const tg_bn *a, const tg_bn *b);  // a >= b
void bn_add(tg_bn *r, const tg_bn *a, const tg_bn *b);
void bn_mul(tg_bn *r, const tg_bn *a, const tg_bn *b);  // a and b: up to BN_LIMBS / 2 limbs
bool bn_is_zero(const tg_bn *a);
int bn_bits(const tg_bn *a);
// r = b^e mod m (m odd; b < m), e: big endian bytes
bool bn_modexp(tg_bn *r, const tg_bn *b, const uint8_t *e, int ne, const tg_bn *m);
// r = a * b mod m (m odd; a, b < m)
bool bn_modmul(tg_bn *r, const tg_bn *a, const tg_bn *b, const tg_bn *m);
// r = a mod m (m odd), any a
bool bn_mod(tg_bn *r, const tg_bn *a, const tg_bn *m);

// pq (a product of two primes of up to 32 bits) -> p < q
bool tg_factor(uint64_t pq, uint32_t *p, uint32_t *q);
// RSA_PAD of MTProto: data (up to 144 bytes) -> 256 bytes with the key n (256 bytes, big endian), e
bool tg_rsa_pad(const uint8_t *data, int n, const uint8_t mod[256], uint32_t e, uint8_t out[256]);
// the old way (the old keys of the servers): SHA1(data) + data + random bytes, then RSA (data: up to 235 bytes)
bool tg_rsa_old(const uint8_t *data, int n, const uint8_t mod[256], uint32_t e, uint8_t out[256]);
