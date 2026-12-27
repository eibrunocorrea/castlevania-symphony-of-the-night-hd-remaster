// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_MAPART_H
#define PC_MAPART_H

#include <game.h>
#include "art_json.h"

struct SDL_GPUDevice;

// The map of the castle, drawn again from what the game knows of it. The first
// four are for effectart.c, and Read can run on a worker. See mapart.c
void MapArt_Read(struct SDL_GPUDevice* gpu, const Json* value);
void MapArt_Free(void);
void MapArt_OnFrame(void);
void MapArt_OnWrite(int x, int y, int w, int h);

// Both are false if it has to be drawn as in the disk. x and y are the middle
// of the light around the player, and tick goes from 1 to 15 as it closes
// on him
bool MapArt_Add(OT_TYPE* ot, const POLY_GT4* p, unsigned clut);
bool MapArt_AddCursor(OT_TYPE* ot, int x, int y, int tick);

#endif
