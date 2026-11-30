#pragma once
// TELEGRAM: the TL format of Telegram: a reader that reads the fields that the app needs and skips all
// others with the table of the schema (tg_schema.inc, layer 222), and a writer for the requests.
#include <stdbool.h>
#include <stdint.h>
#include "tg_ids.h"

// the kinds of a field in the table (the schema tool mk_schema.py)
enum {
    TK_FLAGS = 1,
    TK_INT,
    TK_LONG,
    TK_DOUBLE,
    TK_I128,
    TK_I256,
    TK_STR,
    TK_TRUE,
    TK_OBJ
};
#define TK_VEC  0x10
#define TK_COND 0x40

// the ids of the core (not in the table)
#define TL_VECTOR     0x1cb5c415u
#define TL_RPC_RESULT 0xf35c6d01u
#define TL_RPC_ERROR  0x2144ca19u
#define TL_GZIP       0x3072cfa1u
#define TL_CONTAINER  0x73f1f8dcu

// ---- the reader (little endian; a read past the end sets bad and gives zeros)
typedef struct {
    const uint8_t *p, *end;
    bool bad;
} tl_r;
void tl_rinit(tl_r *r, const void *b, int n);
uint32_t tl_u32(tl_r *r);
uint64_t tl_u64(tl_r *r);
double tl_f64(tl_r *r);
void tl_raw(tl_r *r, void *out, int n);
// a TL string (or bytes): the place and the length in the buffer (NULL: bad)
const uint8_t *tl_bytes(tl_r *r, int *len);
// a TL string into out (up to max - 1 bytes and a 0; a cut stays on a whole UTF-8 letter); the length of the string
int tl_str(tl_r *r, char *out, int max);
// a boxed Vector: the count (-1 = not a vector: bad)
int tl_vec(tl_r *r);
// skip one boxed object of any constructor of the table
bool tl_skip(tl_r *r);

// an object, field by field: tl_open (the id), then tl_next for each field that is present (the flag fields are read
// by it), then the caller reads the value of the field or skips it with tl_skipf; tl_close skips the rest
typedef struct {
    uint32_t cons;
    const uint8_t *d;  // the next field in the table
    int n, i;          // the count of the fields, the next field
    int kind;          // the kind of the field of the last tl_next
    uint32_t fl[4];    // the values of the flag fields
    int nfl;
} tl_o;
bool tl_open(tl_r *r, tl_o *o);                    // false: not in the table (then bad)
bool tl_open_id(tl_r *r, tl_o *o, uint32_t cons);  // the id was read already
int tl_next(tl_r *r, tl_o *o);                     // the number of the field (tg_ids.h TGF_*), -1 = the end
void tl_skipf(tl_r *r, tl_o *o);
void tl_close(tl_r *r, tl_o *o);
// the field kinds of a constructor (NULL: not in the table): for the tests
const uint8_t *tl_desc(uint32_t cons);

// ---- the writer (a write past max sets bad)
typedef struct {
    uint8_t *p;
    int n, max;
    bool bad;
} tl_w;
void tl_winit(tl_w *w, void *b, int max);
void tl_wu32(tl_w *w, uint32_t v);
void tl_wu64(tl_w *w, uint64_t v);
void tl_wraw(tl_w *w, const void *b, int n);
void tl_wstr(tl_w *w, const void *s, int n);  // a TL string (n < 0: strlen)
