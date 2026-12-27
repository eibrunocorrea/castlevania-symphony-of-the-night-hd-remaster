// SPDX-License-Identifier: AGPL-3.0-or-later
#include "satst.h"

// The numbers that the Saturn gives to the items of these stages belong to
// other stages on the PS1. These come after all the ones that it uses.
#if SATURN_STAGE_ID == 0x42
#define HEART_DROP_CASTLE_FLAG 0x308
#elif SATURN_STAGE_ID == 0x43
#define HEART_DROP_CASTLE_FLAG 0x310
#elif SATURN_STAGE_ID == 0x62
#define HEART_DROP_CASTLE_FLAG 0x318
#else
#define HEART_DROP_CASTLE_FLAG 0x320
#endif

#include "../../../st/e_collect.h"
