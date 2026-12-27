// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_SPRITEART_H
#define PC_SPRITEART_H

#include <game.h>

#define SPRITEART_OPCODE 0xB9
#define SPRITESHAPE_OPCODE 0xBA

struct SDL_GPUDevice;

void SpriteArt_Init(struct SDL_GPUDevice* gpu);
void SpriteArt_Destroy(void);
bool SpriteArt_IsOn(void);
void SpriteArt_Toggle(void);
void SpriteArt_OnFrame(void);

void SpriteArt_Observe(s16* const* poses);
// An afterimage keeps the instant that the body had when it was copied.
void SpriteArt_KeepTrail(int slot);
void SpriteArt_ShowTrail(int entity, int slot);
bool SpriteArt_Add(OT_TYPE* ot, const POLY_GT4* poly, int entity, unsigned id,
                   unsigned clut, int width, int height, bool flip, int atX,
                   int atY); // where the point of the entity is
// The game keeps a copy of the sprite in memory to take points away from it,
// and has just put that copy back in the VRAM: the one that the body is drawn
// with, the one of the pieces of the statue, the same two of the Doppelganger,
// or the one of Richter as a boss.
enum SpriteArtCopy {
    SPRITEART_BODY,
    SPRITEART_STATUE,
    SPRITEART_DOUBLE,
    SPRITEART_DOUBLE_STATUE,
    SPRITEART_BOSS
};
void SpriteArt_KeepErased(enum SpriteArtCopy which, const void* copy);
// The same as SpriteArt_Add for each piece of the statue that breaks, for the
// pictures that a wolf leaves behind when it runs, and for the arc of a blade
bool SpriteArt_AddPiece(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut);
// what the command with SPRITEART_OPCODE replaces
const POLY_GT4* SpriteArt_GetOriginal(u32 word);

// the weapon program that is now in that hand, 0 or 1
void SpriteArt_SetWeapon(int hand, unsigned program);
// For an entity made of pieces: which of its layers have a painting, bit 0 for
// the pieces without the flag 0x100 and bit 1 for the ones with it. The game
// makes them all as always, from first on, without giving these to the GPU.
int SpriteArt_Find(int entity, const s16* pieces, int count);
void SpriteArt_AddLayers(
    OT_TYPE* ot, int entity, int layers, int x, int y, const POLY_GT4* first);
// A part of the wolf, for the picture that those come from.
void SpriteArt_KeepWolf(int entity, const s16* pieces, int count, int x, int y,
                        const POLY_GT4* first);
// For one made of a single sprite, at left, top from its point. False if it
// has no painting.
bool SpriteArt_AddWhole(OT_TYPE* ot, const POLY_GT4* poly, int entity, int left,
                        int top, int width, int height, bool flip);
// An enemy that comes from the disc of the Saturn, see saturn/bridge.c. Its
// banks are "sat15:060F43C4", "rsat16:" and so on: the stage and the address.
// All is in the dots of that console, 320 to a screen, also in the paintings.
typedef struct {
    int slot; // of the entity
    u32 bank;
    int pose;
    int left, top, right, bottom; // of all its pieces, from its point
    POLY_GT4 corners;             // where those are on the screen
    bool flip, isHurt;
    u16 colors[16][16]; // of the palette of the entity and the ones after it
} SpriteArtSaturn;
// Before the first one of a frame: they are drawn before all other entities
void SpriteArt_BeginSaturn(void);
// False if it has no painting. The next thing has to be the other one.
bool SpriteArt_FindSaturn(const SpriteArtSaturn* s);
void SpriteArt_AddSaturn(
    OT_TYPE* ot, const SpriteArtSaturn* s, const POLY_GT4* first, int count);
// what the command with SPRITESHAPE_OPCODE replaces, in the order in which it
// would be drawn, or NULL after the last one
const POLY_GT4* SpriteArt_GetPiece(u32 word, int n);

#endif
