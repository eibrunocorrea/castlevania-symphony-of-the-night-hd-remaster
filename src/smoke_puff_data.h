// SPDX-License-Identifier: AGPL-3.0-or-later
// EntitySmokePuff and its copies go past both ends of these tables and land on
// the one next to it. Used with FIX_UB to keep them together like on hardware.
static struct {
    s16 offsetX[6];
    s32 velocityY[6];
    s16 scale[6];
} smokePuffData = {
    {0, -4, -8, -12, -16, -20},
    {-0x3000, -0x4000, -0x6000, -0x8000, -0xA000, -0xC000},
    {0x30, 0x40, 0x50, 0x60, 0x70, 0x80},
};
