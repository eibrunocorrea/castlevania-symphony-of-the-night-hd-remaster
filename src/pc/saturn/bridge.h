// SPDX-License-Identifier: AGPL-3.0-or-later
// Ties the entities that run on the interpreter to the ones of the game: each
// takes the same slot on both sides. The game sees where they are and what
// hits them; how they behave and look comes from the Saturn.
#ifndef PC_SATURN_BRIDGE_H
#define PC_SATURN_BRIDGE_H

#include <game.h>

bool SatBridge_Start(const char* stage, int stageId);
void SatBridge_Stop(void);
bool SatBridge_IsOn(void);
void SatBridge_InitRoom(void);
// to call before and after the update of all the entities of the stage
void SatBridge_BeginFrame(void);
void SatBridge_EndFrame(void);
// draw what was built in the last SatBridge_EndFrame
void SatBridge_Draw(void);
// update function of an entity that lives on the Saturn side
void EntitySaturn(Entity* self);

#endif
