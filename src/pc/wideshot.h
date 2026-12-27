// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_WIDESHOT_H
#define PC_WIDESHOT_H

#include <game.h>

struct SDL_GPUDevice;

#define WIDESHOT_OPCODE 0xB7

// The whole picture of a wide screen, kept to be shown again in parts. The game
// does that with a copy of the 256 columns that it knows. See wideshot.c
void WideShot_Init(struct SDL_GPUDevice* gpu);
void WideShot_Destroy(void);

// A part of it, in pixels of the PS1: x and toX count from where column 0 of the
// game was then and is now
typedef struct {
    s16 x, y, w, h, toX, toY;
} WidePart;

// With all that was drawn before that place of the table
void WideShot_Take(OT_TYPE* ot);
// Only in the first frame after WideShot_Take or later. The rest of the screen
// stays as it is.
void WideShot_Put(OT_TYPE* ot, const WidePart* parts, int count);

#endif
