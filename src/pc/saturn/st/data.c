// SPDX-License-Identifier: AGPL-3.0-or-later
#include "satst.h"

// filled when a room loads, see SaturnStageSetDoorTiles
u16 g_RedDoorTiles[2][8];

// the items that stay taken, read from the stage of the Saturn when it starts
u16 PrizeDrops[SAT_PRIZE_DROPS];
