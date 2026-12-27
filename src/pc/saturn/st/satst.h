// SPDX-License-Identifier: AGPL-3.0-or-later
// What every stage of the PS1 carries along, built once more for the stages
// that only the Saturn has: hits, drops, doors, item pick-ups, explosions.
#ifndef PC_SATURN_ST_H
#define PC_SATURN_ST_H

#include <stage.h>

enum Palettes { PAL_NONE };

// numbered by the Saturn in the same way as by the PS1
typedef enum EntityID {
    /* 0x00 */ E_NONE,
    /* 0x01 */ E_BREAKABLE,
    /* 0x02 */ E_EXPLOSION,
    /* 0x03 */ E_PRIZE_DROP,
    /* 0x04 */ E_DAMAGE_DISPLAY,
    /* 0x05 */ E_RED_DOOR,
    /* 0x06 */ E_INTENSE_EXPLOSION,
    /* 0x07 */ E_SOUL_STEAL_ORB,
    /* 0x08 */ E_ROOM_FOREGROUND,
    /* 0x09 */ E_STAGE_NAME_POPUP,
    /* 0x0A */ E_EQUIP_ITEM_DROP,
    /* 0x0B */ E_RELIC_ORB,
    /* 0x0C */ E_PERSISTENT_ITEM_DROP,
    /* 0x0D */ E_ENEMY_BLOOD,
    /* 0x0E */ E_MESSAGE_BOX,
    /* 0x0F */ E_DUMMY_F,
    /* 0x10 */ E_DUMMY_10,
    /* 0x11 */ E_UNK_11,
    /* 0x12 */ E_UNK_12,
    /* 0x13 */ E_EXPLOSION_VARIANTS,
    /* 0x14 */ E_GREY_PUFF,
} EntityID;

#define SAT_PRIZE_DROPS 4
extern u16 PrizeDrops[SAT_PRIZE_DROPS];

#endif
