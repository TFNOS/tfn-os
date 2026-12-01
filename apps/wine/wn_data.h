// WINE HELPER: the content tables (made by apps/wine/tools/gen_c.py from wn_db.py; do not edit).

#pragma once
#include <stdint.h>

typedef struct {
    const char *en, *he;
} wn_txt_t;

typedef struct {
    wn_txt_t name;
    int16_t pic;  // the photo (-1: the app draws it)
} wn_ans_t;

typedef struct {
    wn_txt_t title;
    const wn_ans_t *ans;
    uint8_t n;
} wn_q_t;

typedef struct {
    wn_txt_t name, desc, label;
    uint8_t grape[2], ngrape, region;
    uint8_t col;  // WN_C_* bits
    uint8_t body, sweet, tier, acid, tan, alc, il;
    uint8_t food[9], occ[6];
    uint8_t t_lo, t_hi, glass, bottle;
    uint8_t r, g, b;  // the colour of the wine in the glass
} wn_style_t;

typedef struct {
    wn_txt_t name, text;
    uint8_t red;
    int16_t pic;
} wn_grape_t;

typedef struct {
    wn_txt_t name, text;
    uint8_t il;
    int16_t pic;
} wn_region_t;

typedef struct {
    wn_txt_t title, text;
} wn_taste_t;

enum { WN_C_R = 1, WN_C_W = 2, WN_C_P = 4, WN_C_S = 8 };
enum { WN_Q_FOOD, WN_Q_OCC, WN_Q_COL, WN_Q_BODY, WN_Q_SWEET, WN_Q_BUDGET, WN_NQ };
enum { WN_F_MEAT, WN_F_POULTRY, WN_F_FISH, WN_F_SPICY, WN_F_CHEESE, WN_F_PASTA, WN_F_VEG, WN_F_DESSERT, WN_F_NOFOOD };
enum { WN_O_EVERYDAY, WN_O_CELEBRATE, WN_O_BBQ, WN_O_ROMANTIC, WN_O_GIFT, WN_O_HOLIDAY };
enum { WN_GL_BORDEAUX, WN_GL_BURGUNDY, WN_GL_WHITE, WN_GL_BIGWHITE, WN_GL_TULIP, WN_GL_DESSERT, WN_GL_COPITA };
enum { WN_BT_BORDEAUX, WN_BT_BURGUNDY, WN_BT_FLUTE, WN_BT_CHAMPAGNE, WN_BT_PORT, WN_BT_PROVENCE, WN_BT_SMALL };
enum { WN_R_MEAT_TAN, WN_R_MEAT_BODY, WN_R_MEAT_ACID, WN_R_POUL_WHITE, WN_R_POUL_RED, WN_R_POUL_MID, WN_R_FISH_ACID, WN_R_FISH_RED, WN_R_FISH_CLEAN, WN_R_SPICY_SWEET, WN_R_SPICY_LOW, WN_R_SPICY_FRUIT, WN_R_CHEESE_SWEET, WN_R_CHEESE_ACID, WN_R_CHEESE_RED, WN_R_CHEESE_BUBBLE, WN_R_CHEESE_WHITE, WN_R_PASTA_ACID, WN_R_PASTA_MID, WN_R_VEG_ACID, WN_R_VEG_LIGHT, WN_R_DES_SWEET, WN_R_DES_DRY, WN_R_NOFOOD_BUB, WN_R_NOFOOD_EASY, WN_R_NOFOOD_BIG, WN_R_OCC_CELEB, WN_R_OCC_BBQ_RED, WN_R_OCC_BBQ_COLD, WN_R_OCC_ROMANTIC, WN_R_OCC_GIFT_IL, WN_R_OCC_GIFT_TOP, WN_R_OCC_HOLIDAY, WN_R_OCC_EVERY, WN_R_IL, WN_NREASON };
enum { WN_N_DES_DRY, WN_N_FISH_RED, WN_N_SPICY_BIG, WN_N_FEW, WN_N_COLFOOD, WN_N_MISMATCH, WN_NNOTE };
#define WN_NSTYLE 41
#define WN_NGRAPE 29
#define WN_NREGION 28
#define WN_NTASTE 5
#define WN_NGLASS 7
#define WN_NPIC 72

extern const wn_q_t WN_Q[WN_NQ];
extern const wn_style_t WN_STYLE[WN_NSTYLE];
extern const wn_grape_t WN_GRAPE[WN_NGRAPE];
extern const wn_region_t WN_REGION[WN_NREGION];
extern const wn_txt_t WN_REASON[WN_NREASON];
extern const wn_txt_t WN_NOTE[WN_NNOTE];
extern const wn_taste_t WN_TASTE[WN_NTASTE];
extern const wn_txt_t WN_GLASS[WN_NGLASS];
extern const char *const WN_PIC[WN_NPIC];

