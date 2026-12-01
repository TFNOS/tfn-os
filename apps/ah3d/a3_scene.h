// AFTER HOURS 3D: the scene of the game (made by a bake script from the Blender places; do not edit)
#pragma once
#include <stdint.h>
#include "a3_rules.h"

#define A3_CELL 0.20f
// a rule: kind (0 none, 1 an action is done, 2 a fact, 3 an object in the bag, 4 the mode is, 5 the hero goes through
// this way out now, 6 the close-up is solved, 7 a part >= val, 8 a part == val), neg (not), idx, val
typedef struct { uint8_t kind, neg, idx, val; } a3_rule_t;
typedef struct { const char *file; uint16_t w; uint8_t cu, modes, nzone; float zone[3][4]; } a3_shot_t;
typedef struct { uint8_t id, act[5], nact, pose, tap; float x, z, yaw; float c[3]; } a3_thing_t;
typedef struct { uint8_t id, to, kind, leaf[2]; float x, z, yaw; float c[3]; } a3_exit_t;
enum { MO_NONE, MO_SLIDE, MO_SWING, MO_SWING_X, MO_SWING_Y, MO_SPIN, MO_BOB, MO_GANTRY };
typedef struct { uint16_t mesh; uint8_t mmask, kind, per, steps, cu, haspane; a3_rule_t show, when; float px, py, pz, vx, vy, vz, ang;
                 float pane[6]; } a3_actor_t;
typedef struct { uint8_t cu, id; const char *name; int16_t x0, y0, x1, y1; float c[3]; } a3_part_t;
enum { TA_SCREEN, TA_TWINKLE, TA_BLINK, TA_BEACON, TA_WORK, TA_GLOW, TA_STEAM, TA_WATER, TA_SPRAY, TA_MOTES };
typedef struct { uint8_t shot, kind, mmask; int16_t a, b, c, d; } a3_anim_t;
typedef struct { float x0, z0; uint16_t nx, nz; const uint8_t *bits; } a3_room_t;
typedef struct { int16_t sh0, nsh, room, t0, nt, e0, ne, a0, na, p0, np, n0, nn; float start[3]; float pod[3]; float arrive[3];
                 int8_t nrobot; float robot[12][2]; } a3_place_t;
extern const a3_place_t *const A3_PLACE[AH_NPLACE];
extern const a3_shot_t A3_SHOT[]; extern const a3_thing_t A3_THING[]; extern const a3_exit_t A3_EXIT[];
extern const a3_actor_t A3_ACTOR[]; extern const a3_part_t A3_PART[]; extern const a3_anim_t A3_ANIM[];
extern const a3_room_t A3_ROOM[];
#define A3_NSHOT 50
#define A3_NACTOR 115

// the meshes: the hero in parts (from its joints), the robot, then the actors of the places (from their pivots); a
// corner = the place (0.5 mm units), the normal (x 127), the colour (sRGB), the material of the board
typedef struct { int16_t x, y, z; int8_t nx, ny, nz; uint8_t r, g, b, mat; } a3_vert_t;
typedef struct { float jx, jy, jz; uint32_t v0; uint16_t nv; uint32_t t0; uint16_t nt; } a3_mesh_t;
enum { PT_PELVIS, PT_TORSO, PT_HEAD, PT_UARM_L, PT_UARM_R, PT_LARM_L, PT_LARM_R, PT_THIGH_L, PT_THIGH_R, PT_SHIN_L, PT_SHIN_R,
       PT_ROBOT, PT_HERO_N };
#define A3_NMESH 127
extern const a3_mesh_t A3_MESH[A3_NMESH];
extern const a3_vert_t A3_VERT[];
extern const uint16_t A3_TRI[][3];
