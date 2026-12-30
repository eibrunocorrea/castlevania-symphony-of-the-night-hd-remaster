// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_EFFECTART_H
#define PC_EFFECTART_H

#include <game.h>

#define EFFECTART_OPCODE 0xBB
#define EFFECTART_BODY_PAGE 0x18  // where the sprite of the player is
#define EFFECTART_BOSS_PAGE 0x10  // the same for Richter as a boss
#define EFFECTART_WOLF_PAGE 0x118 // where the game puts the wolf together

struct SDL_GPUDevice;
struct SDL_GPUTexture;

void EffectArt_Init(struct SDL_GPUDevice* gpu);
void EffectArt_Destroy(void);
void EffectArt_OnFrame(void);
// Where a figure comes from, for the tests that count them
enum EffectArtOrigin { EFFECTART_ENTITY, EFFECTART_PRIMITIVE };
// Puts a painting in the place of what the figure takes from the VRAM. False if
// there is none, and then the figure has to be drawn as it is. clut is the
// number of the palette, and not the one in the figure.
bool EffectArt_Add(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut,
                   enum EffectArtOrigin origin);
// The same for a triangle
bool EffectArt_AddTriangle(OT_TYPE* ot, const POLY_GT3* poly, unsigned clut);
// The same for a line of a pillar of light, with its ABR and where it comes from
bool EffectArt_AddLine(
    OT_TYPE* ot, const LINE_G2* line, int blend, const Primitive* prim);
// The same for a square of one color, as blood, dust and sparks are made of
bool EffectArt_AddTile(
    OT_TYPE* ot, const TILE* tile, int blend, const Primitive* prim);
// And for a sprite, of the game or of the menu
bool EffectArt_AddSprite(
    OT_TYPE* ot, const SPRT* sprite, unsigned tpage, unsigned clut);
// And for a figure of the menu
bool EffectArt_AddMenu(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut);
// Which icon the game has put in one of the places that it has for them
void EffectArt_SetIcon(int place, int icon, int palette);
// Before the figures of a mesh: the first of them, where its points are, with 16
// bits of fraction, and which of them are the corners of each figure. There can
// be two; with NULL it starts again.
void EffectArt_KeepMesh(const Primitive* first, const s32 (*points)[2],
                        const u8* corners, int count);
// For dialogart.c: pictures of its own in a figure. Begin gives where it starts,
// or -1 if there is no place. box and uv are left, top, right and bottom, in
// points of the game and in fractions; fade is how much of it is gone.
bool EffectArt_IsReady(void);
// The same for the title, what comes before the game, the text after the
// prologue and the end of the game, for screenart.c
bool EffectArt_IsReadyForScreens(void);
// For two figures with that many pieces, if both have to be there or none
bool EffectArt_HasRoom(int pieces);
int EffectArt_Begin(void);
bool EffectArt_AddPicture(
    struct SDL_GPUTexture* picture, const float box[4], const float uv[4],
    const float tint[3], float fade);
// The same with its four corners, in the order of POLY_GT4
bool EffectArt_AddQuad(
    struct SDL_GPUTexture* picture, const float x[4], const float y[4],
    const float uv[4], const float tint[3], float fade);
// Returns what else can be put right after, as if it was a place of the table.
OT_TYPE* EffectArt_End(OT_TYPE* ot, int first, bool isKept);
// The 16 colors that the game draws now with that palette
const u16* EffectArt_GetColors(unsigned clut);
// For the tests: the palette of the "psx" pictures of the body, or zero for the
// normal one
unsigned EffectArt_GetLabPalette(void);
// Where one of the big crosses of Richter is now, and which points of its model
// are the corners of each figure
void EffectArt_KeepCross(const Entity* self, SVECTOR* const* corners);
// what the command with EFFECTART_OPCODE replaces
const POLY_GT4* EffectArt_GetOriginal(u32 word);

#endif
