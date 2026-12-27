// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_SPAWN_POINT_H
#define PC_SPAWN_POINT_H

#include <game.h>
#include "pc.h"

int SpawnPoint_StageForName(const char* name);
void SpawnPoint_Init(const struct InitGameParams* params);
void SpawnPoint_OnFrame(void);
void SpawnPoint_Cancel(void);
void SpawnPoint_HookOverlay(Overlay* o);
// place the player at a spot of a room, in pixels from the room's top left
// corner, the next time a stage is loaded
void SpawnPoint_SetExact(
    s32 stageId, s32 left, s32 top, s32 x, s32 y, bool facingLeft);

#endif
