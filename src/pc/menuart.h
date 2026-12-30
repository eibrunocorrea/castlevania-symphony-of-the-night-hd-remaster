// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_MENUART_H
#define PC_MENUART_H

#include <game.h>
#include "art_json.h"

struct SDL_GPUDevice;

// The letters and the frames of the menu, see menuart.c. The first three are
// for effectart.c. Read can run on a worker: nothing else sees it until it ends.
void MenuArt_Read(
    struct SDL_GPUDevice* gpu, const char* folder, const Json* value);
void MenuArt_Free(struct SDL_GPUDevice* gpu);
void MenuArt_OnWrite(int x, int y, int w, int h);

// All of these are false if it has to be drawn as in the disk. dim is
// D_8013784C of src/dra/menu.c: 1 and 2 are two darker colors.
// isCentered puts it in the middle of the window
bool MenuArt_AddStr(const char* str, int x, int y, const MenuContext* ctx,
                    int dim, bool isCentered);
// With at least that many digits, and no more than them if it is not zero
bool MenuArt_AddNumber(int number, int digits, int x, int y,
                       const MenuContext* ctx, int dim);
bool MenuArt_AddChar(int ch, int x, int y, const MenuContext* ctx, int dim);
// ATT and DEF
bool MenuArt_AddTitle(
    const char* str, int x, int y, const MenuContext* ctx, bool isBright);
// The game writes the longer texts in the VRAM: this tells what is there, and
// the other draws one, if that is where it starts
void MenuArt_KeepText(const char* str, int x, int y, int w);
bool MenuArt_AddText(int vramX, int vramY, int x, int y,
                     const MenuContext* ctx, int dim);
// The border of a window, or the one that blinks around what is chosen
bool MenuArt_AddFrame(int x, int y, int w, int h, int order);
bool MenuArt_AddSelection(int x, int y, int w, int h, int order, int light);
// The button that turns the pages of a list, with its arrow
bool MenuArt_AddPageButton(bool isDown, bool isPressed, int x, int y);
// After everything else of the menu
void MenuArt_End(void);

// What a relic or a door tells. Its text is at the left end of the VRAM, in
// that line, and takes that many points. box is relative to where it is drawn
void MenuArt_KeepNotice(const char* str, const char* rest, int vramY, int width,
                        const RECT* box);
bool MenuArt_AddNotice(
    OT_TYPE* ot, const SPRT* sprite, unsigned tpage, unsigned clut);

// What the save point asks: up to three texts, the box of each and the four
// lines around each box. It has to be told in every frame
void MenuArt_KeepQuestion(
    const Primitive* texts, const Primitive* boxes, const Primitive* lines);
bool MenuArt_AddQuestion(
    OT_TYPE* ot, const POLY_GT4* poly, const Primitive* text);
bool MenuArt_HasLine(const Primitive* line); // it goes without this one
void MenuArt_EndQuestion(void);

// The shop of the library, that draws all of its windows by itself. The first
// two are for its code: a line that it writes in the VRAM, up to end or all of
// it with NULL, that can take that many points if it is of a long text, or
// zero. And what goes around a window: 4 lines, or 6 if it opens like two doors
void MenuArt_KeepShopText(
    const char* str, const char* end, int vramX, int vramY, int room);
void MenuArt_KeepShopFrame(const Primitive* lines, int count);
bool MenuArt_AddShopLine(
    OT_TYPE* ot, const LINE_G2* line, const Primitive* prim);
bool MenuArt_AddShopPoly(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut);
// The letters that come one by one are only taken note of, and it is false
bool MenuArt_AddShopSprite(
    OT_TYPE* ot, SPRT* sprite, unsigned tpage, unsigned clut);
// After all the sprites of a frame: the words take the place of the letters
void MenuArt_EndShop(void);

#endif
