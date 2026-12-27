// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_ROOMART_H
#define PC_ROOMART_H

#include <game.h>

struct SDL_GPUDevice;

// GP0 command of the pictures, in the ordering table among everything else
#define ROOMART_OPCODE 0xB8

// See roomart.c
void RoomArt_Init(struct SDL_GPUDevice* device);
void RoomArt_Destroy(void);
void RoomArt_Toggle(void); // new art or the original one
bool RoomArt_IsOn(void);
void RoomArt_OnFrame(void);
// "no3", from its number, or nothing for the title and others
void RoomArt_GetStageName(int stage, char name[16]);

// For RenderTilemap. Layer 0 is the room, the others are the backgrounds.
// shift: how far to the side the layer is drawn, as the wide screen does with
// some backgrounds
void RoomArt_AddLayer(int layer, OT_TYPE* ot, int shift);
bool RoomArt_Covers(int layer, int x, int y, int tile);

// For RenderEntities and RenderPrimitives: how many pixels lower to draw
int RoomArt_NextActor(int index);
int RoomArt_GetPrimDrop(int index);
// Is the room painted with a floor that is not the one of the game?
bool RoomArt_LowersActors(void);
// there is a picture instead of that figure
bool RoomArt_HidesPrim(int index);

#endif
