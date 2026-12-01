// CRUISE: the art of the beaches (a made file; do not edit).
#pragma once

#include <stdint.h>

#define CRU_PHASES      5
#define CRU_HORIZON      68
#define CRU_SHORE        80
#define CRU_WALL         94
#define CRU_SCENE_H      120
#define CRU_FEET_FAR     101
#define CRU_FEET_BIKE    109
#define CRU_FEET_NEAR    117
#define CRU_PROM_W      640       // the width of the promenade strip (the lamps repeat)
#define CRU_FAR_W       2048       // the width of the far strip

#if BOARD_BAR_SCREEN
#define CRU_VIEW_W      320       // the ride view (art px) and its top row
#define CRU_VIEW_H      86
#define CRU_VIEW_TOP    34
#define CRU_WIDE_OFF    160
#define CRU_SKY_TOP     -52
#define CRU_SUN_X       374
#define CRU_POV_W       320       // the first-person view (art px)
#define CRU_POV_H       86
#define CRU_POV_HY      40
#define CRU_POV_PX      168
#define CRU_POV_FEET    69
#define CRU_POV_SUN_X   196
#define CRU_FL_W        416       // the green flash scene (art px)
#define CRU_FL_H        126
#define CRU_FL_HY       74
#define CRU_FL_SUN_X    208
#define CRU_FK_HY        34
#define CRU_FI_TIP_X     236
#define CRU_FI_TIP_Y     14
#define CRU_FI_BOB_X     150
#define CRU_FI_BOB_Y     60
#define CRU_RH_SUN_X     210
#define CRU_RH_HILL_Y    34
#define CRU_CA_BASE_X    160
#define CRU_CA_BASE_Y    86
#define CRU_V3_W        320       // the 3D views (art px), the horizon row, the focal length
#define CRU_V3_H        86
#define CRU_V3_HY       30
#define CRU_V3_F        150.0f
#else
#define CRU_VIEW_W      160       // the ride view (art px) and its top row
#define CRU_VIEW_H      120
#define CRU_VIEW_TOP    0
#define CRU_WIDE_OFF    80
#define CRU_SKY_TOP     -120
#define CRU_SUN_X       184
#define CRU_POV_W       160       // the first-person view (art px)
#define CRU_POV_H       120
#define CRU_POV_HY      58
#define CRU_POV_PX      76
#define CRU_POV_FEET    98
#define CRU_POV_SUN_X   98
#define CRU_FL_W        224       // the green flash scene (art px)
#define CRU_FL_H        160
#define CRU_FL_HY       96
#define CRU_FL_SUN_X    112
#define CRU_FK_HY        50
#define CRU_FI_TIP_X     126
#define CRU_FI_TIP_Y     22
#define CRU_FI_BOB_X     74
#define CRU_FI_BOB_Y     88
#define CRU_RH_SUN_X     104
#define CRU_RH_HILL_Y    50
#define CRU_CA_BASE_X    80
#define CRU_CA_BASE_Y    120
#define CRU_V3_W        160       // the 3D views (art px), the horizon row, the focal length
#define CRU_V3_H        120
#define CRU_V3_HY       52
#define CRU_V3_F        92.0f
#endif

// the ground texture of the 3D views: G3_T0 = CRU_TEX_W lateral columns (from CRU_TEX_X0 metres,
// CRU_TEX_DX metres each) x CRU_TEX_H rows for one promenade period (CRU_PROM_W side-view px)
#define CRU_TEX_W       256
#define CRU_TEX_H       180
#define CRU_TEX_X0      -16.00f
#define CRU_TEX_DX      0.250f
#define CRU_F_SUN_BEHIND 1      // the beach flags: the sun sets behind the viewer (no sun drawn)

// the palette indexes that the code uses (the same on all beaches)
#define CRU_I_GL0          98
#define CRU_I_WV0          94
#define CRU_I_FOAM0        102
#define CRU_I_SEA_M0       83
#define CRU_I_SEA_N0       85
#define CRU_I_WET          106
#define CRU_I_WARN         79
#define CRU_I_FAR_DARK     74
#define CRU_I_SUN_CORE     63
#define CRU_I_SUN_MID      64
#define CRU_I_SUN_EDGE     65
#define CRU_I_SUN_HALO     66
#define CRU_I_SAND_SHADE   110
#define CRU_I_SKY0         1
#define CRU_I_SAND_DARK    111
#define CRU_I_DARK         136
#define CRU_I_SEA_H        80
#define CRU_I_SEA_F0       81
#define CRU_I_SEA_F1       82
#define CRU_I_SEA_M1       84
#define CRU_I_SEA_N1       86
#define CRU_I_SEA_F0G      87
#define CRU_I_SEA_F1G      88
#define CRU_I_SEA_M0G      89
#define CRU_I_SEA_M1G      90
#define CRU_I_SEA_N0G      91
#define CRU_I_SEA_N1G      92
#define CRU_I_SEA_LO       93
#define CRU_I_SAND_LIT     108
#define CRU_I_SAND_MID     109
#define CRU_I_WIN_A        76
#define CRU_I_WIN_B        77
#define CRU_I_WIN_C        78
#define CRU_I_BLD_LIT      211
#define CRU_I_BLD_MID      212
#define CRU_I_BLD_SH       213
#define CRU_I_BLD_DARK     214
#define CRU_I_BLD_RIM      215
#define CRU_I_WL0          221
#define CRU_I_LAMP_GLASS   193
#define CRU_P_BALL         212
#define CRU_P_BALL_TRAIL   213
#define CRU_P_FLASH_G      214
#define CRU_P_FLASH_E      215
#define CRU_P_VENUS        219
#define CRU_P_VENUS_H      220
#define CRU_P_SPLASH       221
#define CRU_P_SPLASH_D     222
#define CRU_P_SIL          203
#define CRU_P_SIL_RIM      205
#define CRU_S_LEASH         26     // the people palette
#define CRU_S_GLOW_W        135     // a glowing colour (the same in all phases)
#define CRU_S_GLOW_B        137     // a glowing colour (the same in all phases)
#define CRU_S_GLOW_P        138     // a glowing colour (the same in all phases)
#define CRU_S_GLOW_Y        139     // a glowing colour (the same in all phases)
#define CRU_S_GLOW_R        133     // a glowing colour (the same in all phases)
#define CRU_S_GLOW_C        143     // a glowing colour (the same in all phases)

// the image roles of a beach (w = 0: the beach has no such image)
enum {
    CRU_IMG_SKY,
    CRU_IMG_SEA,
    CRU_IMG_CLOUDS,
    CRU_IMG_FAR,
    CRU_IMG_SAND,
    CRU_IMG_PROM,
    CRU_IMG_FORE,
    CRU_IMG_R_BG,
    CRU_IMG_R_P0,
    CRU_IMG_R_P1,
    CRU_IMG_R_P2,
    CRU_IMG_R_P3,
    CRU_IMG_R_M0,
    CRU_IMG_R_M1,
    CRU_IMG_R_M2,
    CRU_IMG_RF_BG,
    CRU_IMG_RF_P0,
    CRU_IMG_RF_P1,
    CRU_IMG_RF_P2,
    CRU_IMG_RF_P3,
    CRU_IMG_RF_M0,
    CRU_IMG_RF_M1,
    CRU_IMG_RF_M2,
    CRU_IMG_RV_BG,
    CRU_IMG_RV_P0,
    CRU_IMG_RV_P1,
    CRU_IMG_RV_P2,
    CRU_IMG_RV_P3,
    CRU_IMG_RV_M0,
    CRU_IMG_RV_M1,
    CRU_IMG_RV_M2,
    CRU_IMG_FL_BG,
    CRU_IMG_PH_BG,
    CRU_IMG_ST_BG,
    CRU_IMG_FI_BG,
    CRU_IMG_FI_BOB0,
    CRU_IMG_FI_BOB1,
    CRU_IMG_FI_FISH0,
    CRU_IMG_FI_FISH1,
    CRU_IMG_FI_FISH2,
    CRU_IMG_SW_BG,
    CRU_IMG_SW_GULL0,
    CRU_IMG_SW_GULL1,
    CRU_IMG_SW_GULL2,
    CRU_IMG_SW_GULL3,
    CRU_IMG_SW_BOX0,
    CRU_IMG_SW_BOX1,
    CRU_IMG_SW_BOX2,
    CRU_IMG_FK_BG,
    CRU_IMG_FK_STONE,
    CRU_IMG_RH_BG,
    CRU_IMG_RH_FG,
    CRU_IMG_RH_CROWD0,
    CRU_IMG_RH_CROWD1,
    CRU_IMG_RH_HAND0,
    CRU_IMG_RH_HAND1,
    CRU_IMG_CO_BG,
    CRU_IMG_CO_NUT0,
    CRU_IMG_CO_NUT1,
    CRU_IMG_CO_NUT2,
    CRU_IMG_CO_NUT3,
    CRU_IMG_CO_BLADE,
    CRU_IMG_CA_BG,
    CRU_IMG_CA_TIER0,
    CRU_IMG_CA_TIER1,
    CRU_IMG_CA_TOP0,
    CRU_IMG_CA_TOP1,
    CRU_IMG_G3_T0,
    CRU_IMG_G3_T1,
    CRU_IMG_G3_T2,
    CRU_IMG_B3_PALM,
    CRU_IMG_B3_LAMP,
    CRU_IMG_B3_UMB,
    CRU_IMG_B3_TOWER,
    CRU_IMG_B3_LM,
    CRU_IMG_COUNT
};
typedef struct {
    uint32_t off;           // in the inflated blob
    uint16_t w, h;
    int16_t x0, y0;         // the position of the first pixel (the scene row, or the crop)
} cru_img_t;

// the sprite sets and their frames (the people palette, 0 = clear)
enum {
    CRU_SET_RIDER,
    CRU_SET_RIDER_BELL,
    CRU_SET_JOGGER,
    CRU_SET_COUPLE,
    CRU_SET_KID,
    CRU_SET_TOURIST,
    CRU_SET_SCOOTER,
    CRU_SET_SKATER,
    CRU_SET_MATKOT,
    CRU_SET_WALKER,
    CRU_SET_DOG,
    CRU_SET_GULL,
    CRU_SET_KICK,
    CRU_SET_VOLLEY,
    CRU_SET_FISHER,
    CRU_SET_STAND,
    CRU_SET_SKIMMER,
    CRU_SET_KIOSK,
    CRU_SET_CHAIR,
    CRU_SET_TOWER,
    CRU_SET_RIDER_BACK,
    CRU_SET_TOKEN,
    CRU_SET_DANCER_A,
    CRU_SET_DANCER_B,
    CRU_SET_JUGGLER,
    CRU_SET_ELEPHANT,
    CRU_SET_BOAT,
    CRU_SET_FLAMINGO,
    CRU_SET_DISCO,
    CRU_SET_PL_RUN,
    CRU_SET_PL_SCOOT,
    CRU_SET_PL_WALK,
    CRU_SET_PL_RUN_BACK,
    CRU_SET_PL_SCOOT_BACK,
    CRU_SET_PL_WALK_BACK,
    CRU_SET_Q_ADAM,
    CRU_SET_Q_NOA,
    CRU_SET_Q_TOURIST,
    CRU_SET_Q_MAYA,
    CRU_SET_Q_GULL,
    CRU_SET_Q_HAT,
    CRU_SET_Q_RING,
    CRU_SET_DOG_F,
    CRU_SET_DOG_B,
    CRU_SET_WALKER_F,
    CRU_SET_WALKER_B,
    CRU_SET_BIKER,
    CRU_SET_BIKER_F,
    CRU_SET_BIKER_B,
    CRU_SET_SCOOTER_B,
    CRU_SET_JOGGER_F,
    CRU_SET_JOGGER_B,
    CRU_SET_COUPLE_F,
    CRU_SET_COUPLE_B,
    CRU_SET_KID_F,
    CRU_SET_KID_B,
    CRU_SET_TOURIST_F,
    CRU_SET_TOURIST_B,
    CRU_SET_SKATER_F,
    CRU_SET_SKATER_B,
    CRU_SET_DANCER_A_F,
    CRU_SET_DANCER_B_F,
    CRU_SET_JUGGLER_F,
    CRU_SET_ELEPHANT_F,
    CRU_SET_COUNT
};
typedef struct {
    uint32_t off;
    uint8_t w, h;
    uint8_t cmin, cmax;     // the first and the last solid column (the long shadow)
} cru_frame_t;
#define CRU_FRAMES 277
extern const cru_frame_t cru_frame[CRU_FRAMES];
extern const uint16_t cru_set_first[CRU_SET_COUNT];     // (more than 255 frames: 16 bits)
extern const uint8_t cru_set_n[CRU_SET_COUNT];

// the first-person palette roles that the code draws with (0 = the beach has none)
enum {
    CRU_PI_ROD,
    CRU_PI_LINE,
    CRU_PI_PLIGHT0,
    CRU_PI_STONE,
    CRU_PI_COUNT
};
// the landmarks of the far strip (the x in the strip; -1 = none)
enum {
    CRU_LM_WHEEL,
    CRU_LM_PEIX,
    CRU_LM_ROCK,
    CRU_LM_PORT,
    CRU_LM_COUNT
};

enum {
    CRU_B_TLV,
    CRU_BEACHES
};
typedef struct {
    const char *name, *place, *port, *night;
    // the blob of the beach (zlib): its images, then its 3 palettes (the scene, the people, the first person:
    // CRU_PHASES x 256 x 3 each). It inflates after the sprite frames (cru_spr_z): blob_len = the whole buffer.
    const uint8_t *blob_z;
    uint32_t blob_zlen, blob_len;
    const cru_img_t *img;   // [CRU_IMG_COUNT]
    uint8_t lamps;
    const float *lamp_x, *lamp_y;
    int16_t sun_anchor;     // the far-strip x under the sun at sunset
    int16_t set_alt;        // the rows of land there (0 = the sun sets into the sea)
    int16_t lm[CRU_LM_COUNT];
    uint8_t pi[CRU_PI_COUNT];
    uint8_t flags;          // CRU_F_*
    int16_t glow_x[2];      // the column of the sky glow in the wide sky ([0] = the 3.49, [1] = the CoreS3)
} cru_beach_t;
extern const cru_beach_t cru_beach[CRU_BEACHES];
extern const uint8_t cru_spr_z[];
extern const uint32_t cru_spr_len, cru_spr_zlen;
