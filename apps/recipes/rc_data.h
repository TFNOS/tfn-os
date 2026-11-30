#pragma once
// RECIPES: the tables of the recipes (rc_data.c, made by tools/mk_data.py from tools/dishes_*.py).
#include <stdint.h>

// an item of the shop list (one key: the same item in all dishes)
typedef struct {
    const char *name;  // the Hebrew name in the shop list
    uint8_t area;      // RC_AREA_*: the area of the shop (RC_AREA_NONE: not in the shop list, for example water)
} rc_ing_t;

// an ingredient of a dish
typedef struct {
    uint16_t ing;        // the index in RC_ING
    uint8_t unit;        // RC_U_*
    float qty;           // the amount for the base number of people (< 0: no amount, RC_U_TASTE)
    const char *detail;  // the text after the name in the dish page ("" = none)
} rc_di_t;

// a step of a dish
typedef struct {
    const char *text;  // the Hebrew text
    uint16_t i0;       // the first index in RC_SI (the ingredients of this step: indices into the list of the dish)
    uint8_t ni;        // the count of them
    uint8_t tech;      // RC_T_*: the picture of the step
    uint16_t timer;    // the minutes of the timer of the step (0 = none)
} rc_step_t;

typedef struct {
    const char *id;     // the name of the pictures in the pack ("d_<id>_<size>.rcp")
    const char *name;   // the Hebrew name
    const char *intro;  // one sentence
    const char *tip;    // the secret of the dish ("" = none)
    uint8_t kitchen;    // the index in RC_KITCHEN
    uint8_t kind;       // the index in RC_KIND
    uint8_t level;      // 1 medium, 2 advanced, 3 expert
    uint8_t serves;     // the base number of people
    uint16_t total;     // minutes (the whole time)
    uint16_t active;    // minutes of work
    uint16_t i0, ni;    // the ingredients: RC_DI[i0 .. i0 + ni - 1]
    uint16_t s0, ns;    // the steps: RC_STEP[s0 .. s0 + ns - 1]
} rc_dish_t;

typedef struct {
    const char *sg, *pl;  // the unit for 1 and for more ("" = no unit word)
} rc_unit_t;

enum {
    RC_U_G,
    RC_U_KG,
    RC_U_ML,
    RC_U_L,
    RC_U_CUP,
    RC_U_TBSP,
    RC_U_TSP,
    RC_U_PC,
    RC_U_CLOVE,
    RC_U_BUNCH,
    RC_U_PINCH,
    RC_U_CAN,
    RC_U_PKG,
    RC_U_SLICE,
    RC_U_HANDFUL,
    RC_U_TASTE,
    RC_U_COUNT
};
#define RC_AREA_NONE 255

extern const rc_ing_t RC_ING[];
extern const int RC_NING;
extern const rc_di_t RC_DI[];
extern const rc_step_t RC_STEP[];
extern const uint8_t RC_SI[];
extern const rc_dish_t RC_DISH[];
extern const int RC_NDISH;
extern const rc_unit_t RC_UNIT[RC_U_COUNT];
extern const char *const RC_KITCHEN[];
extern const int RC_NKITCHEN;
extern const char *const RC_KIND[];
extern const int RC_NKIND;
extern const char *const RC_AREA[];
extern const int RC_NAREA;
extern const char *const RC_TECH[];  // the codes of the step pictures ("k_<code>_<size>.rcp")
extern const int RC_NTECH;
extern const char *const RC_CREDIT_D[];  // the author and the licence of the photo of each dish ("" = none)
extern const char *const RC_CREDIT_T[];  // the same for the picture of each technique
#define RC_NDISH_MAX 64                  // (the bits of the favourites and the people of the save)
