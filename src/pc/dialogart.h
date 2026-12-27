// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_DIALOGART_H
#define PC_DIALOGART_H

#include <game.h>
#include "art_json.h"

struct SDL_GPUDevice;

// The box of the dialogs and its letters, see dialogart.c. The first two are
// for effectart.c, which has the folder and draws what comes from here. Read
// can run on a worker: nothing else sees it until it ends.
void DialogArt_Read(
    struct SDL_GPUDevice* gpu, const char* folder, const Json* dialog);
void DialogArt_Free(struct SDL_GPUDevice* gpu);
void DialogArt_OnFrame(void);
void DialogArt_OnWrite(int x, int y, int w, int h);
bool DialogArt_IsOpen(void);
// Where something goes to be over the frame, while it is open
OT_TYPE* DialogArt_GetFront(void);

// To call before the one of the game goes in the same place of the table: it
// goes under the painted frame
void DialogArt_AddBox(OT_TYPE* ot, const POLY_G4* box, int priority);
// True if it is drawn here, a line of text, and the one of the game is left out.
// The letters of a name are only taken note of
bool DialogArt_AddSprite(
    OT_TYPE* ot, SPRT* sprite, unsigned tpage, unsigned clut);
// After all the sprites of a frame: here a name takes the place of its letters
void DialogArt_EndSprites(void);

#endif
