// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_SCREENART_H
#define PC_SCREENART_H

#include <game.h>
#include "art_json.h"

struct SDL_GPUDevice;

// Paintings and letters for the title and for what comes before the game: the
// menu of the files, the files and the name. See screenart.c. The first two are
// for effectart.c, and Read can run on a worker.
void ScreenArt_Read(struct SDL_GPUDevice* gpu, const char* folder,
                    const Json* list, const Json* text, const Json* scroll);
void ScreenArt_Free(struct SDL_GPUDevice* gpu);
// What is only of some stages: it comes on a worker, and what is of others goes
void ScreenArt_ReadStage(
    struct SDL_GPUDevice* gpu, const char* folder, const char* stage,
    bool isMaria);
void ScreenArt_LeaveStages(
    struct SDL_GPUDevice* gpu, const char* stage, bool isMaria);

// If the game drew something whose picture is still to be read
bool ScreenArt_TakeMissed(void);

// All of these are false if it has to be drawn as in the disk
bool ScreenArt_AddPoly(OT_TYPE* ot, const POLY_GT4* p, unsigned clut);
bool ScreenArt_AddSprite(
    OT_TYPE* ot, const SPRT* s, unsigned tpage, unsigned clut);

// Did the last picture have something in the sides of a wide screen? For wide.c,
// that covers them otherwise
bool ScreenArt_TakesSides(void);

// What src/st/sel/utils.c writes: with the letters of 8 by 8, with the ones of
// 16 by 16, and the numbers, that end at x
bool ScreenArt_AddStr(const u8* str, int x, int y);
bool ScreenArt_AddWord(const char* str, int x, int y);
bool ScreenArt_AddNumber(int number, bool hasTwoDigits, int x, int y);
bool ScreenArt_AddPlace(const u8* first, const u8* second, int x, int y);
// The longer ones go to a line of the VRAM first. NULL if there is none
void ScreenArt_KeepText(int line, const char* str);
// The text after the prologue: a line gets empty, and has one more letter. str
// is what is left to write
void ScreenArt_ClearScroll(int line);
void ScreenArt_TypeScroll(int line, const u8* str);

#endif
