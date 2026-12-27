// SPDX-License-Identifier: AGPL-3.0-or-later
// The plan of the castle on the PS1 disc is solid where the stages of the
// Saturn go. This opens their rooms in the copy in memory. The inverted castle
// reads the same plan upside down.
#include <game.h>
#include "../../pc.h"

#define PITCH 4 // dots from a cell to the next; the wall between is shared
#define ROW_BYTES 0x80

extern u8 g_BmpCastleMap[];

// 0 is wall, 1 is room
static void SetDot(int x, int y, int color) {
    u8* p = &g_BmpCastleMap[y * ROW_BYTES + x / 2];

    *p = x & 1 ? (*p & 0x0F) | color << 4 : (*p & 0xF0) | color;
}

void SaturnMap_Open(void) {
    static const u8 rooms[][4] = {
        // Underground Garden
        {0x04, 0x2C, 0x0C, 0x2D},
        {0x0D, 0x2C, 0x10, 0x2C},
        {0x11, 0x2C, 0x14, 0x2C},
        {0x15, 0x2C, 0x15, 0x2C},
        {0x03, 0x2C, 0x03, 0x2C},
        {0x0D, 0x2D, 0x0D, 0x2D},
        // Cursed Prison
        {0x21, 0x22, 0x23, 0x24},
        {0x1C, 0x24, 0x20, 0x24},
        {0x1B, 0x24, 0x1B, 0x24},
        {0x24, 0x22, 0x24, 0x22},
        {0x20, 0x22, 0x20, 0x22},
    };
    // cells whose left side has a door
    static const u8 doors[][2] = {
        {0x03, 0x2C}, {0x04, 0x2C}, {0x0D, 0x2C}, {0x11, 0x2C}, {0x15, 0x2C},
        {0x0D, 0x2D}, {0x1B, 0x24}, {0x1C, 0x24}, {0x21, 0x24}, {0x21, 0x22},
        {0x24, 0x22}, {0x25, 0x22},
    };
    static bool isOpen;
    int i, x, y, left, top, right, bottom;

    if (isOpen) {
        return;
    }
    isOpen = true;
    for (i = 0; i < LEN(rooms); i++) {
        left = rooms[i][0] * PITCH;
        top = rooms[i][1] * PITCH;
        right = (rooms[i][2] + 1) * PITCH;
        bottom = (rooms[i][3] + 1) * PITCH;
        for (y = top; y <= bottom; y++) {
            for (x = left; x <= right; x++) {
                SetDot(x, y,
                       x != left && x != right && y != top && y != bottom);
            }
        }
    }
    for (i = 0; i < LEN(doors); i++) {
        SetDot(doors[i][0] * PITCH, doors[i][1] * PITCH + PITCH / 2, 1);
    }
}
