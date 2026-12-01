// AFTER HOURS 3D: the settings of the 3D core (included by app_ah3d.c). The code is the shared engine libs/tf3d/tf3d.inc
// (the vector math, the camera and the rasterizer); this game adds cam_set_basis() (the camera of a shot).

// THE RENDER WIDTH: the full width (KX 1): the picture of a shot must be sharp, and only the actors are 3D. OW = the
// frame, VW = the 3D (the camera has fx = f / KX). The HUD and the text use the full frame.
#define KX 1
// (the Tab5: the full frame of 640 x 360 with its own pack: the same shots, rendered with a taller view)
#if BOARD_UI_TABLET
#define OW 640
#define VH 360
#elif BOARD_BAR_SCREEN
#define OW 640
#define VH 172
#else
#define OW 320
#define VH 240
#endif
#define VW (OW / KX)
#if BOARD_BAR_SCREEN || BOARD_UI_TABLET
#define TLW 64  // a tile: 64 x 16 px (wide: few rows of a triangle split between two tiles)
#else
#define TLW 32  // (the 320 x 240 frame: 32 x 16 px, so the tiles of the two cores fit the internal RAM of the CoreS3)
#endif
#if BOARD_UI_TABLET
#define TLH 32  // (the Tab5: 64 x 32 px: the 360 rows in 12 rows of tiles; a triangle keeps 4 bits a tile row)
#else
#define TLH 16
#endif
// a document (AHP1): a picture of 640 x DOC_H; the view shows its rows DOC_Y0 .. DOC_Y0 + VH
#if BOARD_UI_TABLET
#define DOC_H  360
#define DOC_Y0 0
#else
#define DOC_H  240
#define DOC_Y0 34
#endif
#define TF3D_CAM_BASIS 1
#include "tf3d/tf3d.inc"
