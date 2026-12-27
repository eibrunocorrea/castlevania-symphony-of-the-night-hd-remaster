// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_VRAMCOPY_H
#define PC_VRAMCOPY_H

#include <game.h>

// What the CPU put in the VRAM, kept here to be read without asking the GPU for
// it: that makes the game wait in the middle of a frame. See vramcopy.c.

// For effectart.c, right before each change, as Psyz_OnVramWrite and
// Psyz_OnVramMove tell them. pixels is NULL if they are not known.
void VramCopy_OnWrite(int x, int y, int w, int h, const void* pixels);
void VramCopy_OnMove(int x, int y, int w, int h, int toX, int toY);

// As StoreImage and DrawSync. False if it had to come from the GPU.
bool VramCopy_Read(RECT* rect, void* to);

#endif
