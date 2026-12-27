// SPDX-License-Identifier: AGPL-3.0-or-later
// Where the things that only the Saturn has are, and how they look. Places are
// the ones of its stages, with 256 dots where it has 320.
#include <game.h>
#include <stdlib.h>
#include <items.h>
#include <stage.h>
#include "../pc.h"
#ifdef ENABLE_SATURN_STAGES
#define EXCLUSIVOS_ICONS
#include "saturn_items/items.h"
#undef EXCLUSIVOS_ICONS
#endif

extern u8 g_GfxEquipIcon[];
extern u16 g_PalEquipIcon[];

enum { ID_RELIC_ORB = 0x0B, ID_PERSISTENT_ITEM = 0x0C }; // in all stages

// flag: of g_CastleFlags, in bits, that no other item of the PS1 uses. It is
// what the stage adds up to with the parameter of the entity.
// was: this takes the place of the entity of that kind that had this parameter,
// more than zero.
typedef struct {
    s16 stage;
    u16 layout; // which list of entities of the stage
    LayoutEntity entity;
    u16 flag;
    u16 drop;
    u16 was;
} Place;

static Place s_Places[] = {
    // STAGE_07, room 32,8, at 160,192
    {STAGE_TOP, 1, {640, 960, ID_RELIC_ORB, 11, RELIC_GODSPEED}},
    // STAGE_08, at 480,297, between the two vessels
    {STAGE_NZ1, 5, {640, 297, ID_PERSISTENT_ITEM, 3, 12}, 0x114,
     DROP_OF_NEW_BODY(ITEM_RAINBOW_MANTLE)},
    // STAGE_13, at 80,185
    {STAGE_CAT, 6, {64, 185, ID_PERSISTENT_ITEM, 16, 21}, 0x95,
     DROP_OF_NEW_BODY(ITEM_LYRICS_CARD)},
    // The Saturn has it where the PS1 has the Crystal cloak, that the Saturn
    // lacks. Here it is next to it, and in the copy of the room that comes
    // right after Scylla.
    {STAGE_NO4, 25, {216, 152, ID_PERSISTENT_ITEM, 17, 40}, 0x68,
     DROP_OF_NEW_BODY(ITEM_GLARING_CLOTH)},
    {STAGE_BO3, 25, {216, 152, ID_PERSISTENT_ITEM, 17, 40}, 0x68,
     DROP_OF_NEW_BODY(ITEM_GLARING_CLOTH)},
    // The cards of the two familiars that the PS1 only has in Japan, where the
    // Saturn (STAGE_10 and STAGE_11) and the PSP (no2.bin and are.bin) have
    // them: one is where the american PS1 moved the Sword Card to, that goes
    // back to its place. The items that it left instead go a step aside.
    {STAGE_NO2, 15, {368, 148, ID_RELIC_ORB, 16, RELIC_JP_0}, .was = RELIC_SWORD_CARD},
    {STAGE_NO2, 11, {128, 148, ID_RELIC_ORB, 17, RELIC_SWORD_CARD}},
    {STAGE_NO2, 11, {168, 153, ID_PERSISTENT_ITEM, 16, 12}, .was = 12},
    {STAGE_ARE, 1, {48, 153, ID_RELIC_ORB, 17, RELIC_JP_1}},
    {STAGE_ARE, 1, {88, 161, ID_PERSISTENT_ITEM, 16, 7}, .was = 7},
};

// Which of the new things were taken from their places, a bit for each: the flags
// of s_Places, and the ones in the lists of the stages of the Saturn: the board
// (STAGE_15), the dagger and the rice (STAGE_16), the spear (RSTAGE15) and the
// meal (RSTAGE16).
static const u16 s_Taken[] = {
    0x114, 0x95, 0x68, 0x308, 0x311, 0x312, 0x318, 0x322};

int Exclusivos_GetTaken(const u8* castleFlags) {
    const u8* flags = &castleFlags[CASTLE_COLLECTIBLES_100];
    int i, taken = 0;

    for (i = 0; i < LEN(s_Taken); i++) {
        taken |= (flags[s_Taken[i] >> 3] >> (s_Taken[i] & 7) & 1) << i;
    }
    return taken;
}

void Exclusivos_SetTaken(u8* castleFlags, int taken) {
    u8* flags = &castleFlags[CASTLE_COLLECTIBLES_100];
    int i;

    for (i = 0; i < LEN(s_Taken); i++) {
        const u8 bit = 1 << (s_Taken[i] & 7);

        flags[s_Taken[i] >> 3] &= ~bit;
        flags[s_Taken[i] >> 3] |= taken >> i & 1 ? bit : 0;
    }
}

// The list of a room with what goes in it here, in the same order as before.
u16* Exclusivos_GetLayout(u16* list, int layout, int isVertical) {
    static LayoutEntity lists[2][256];
    LayoutEntity* to = lists[isVertical];
    LayoutEntity* from = (LayoutEntity*)list;
    int i, n, count = 0;
    bool isChanged;

    if (!g_Exclusivos || list[0] != 0xFFFE) {
        return list; // the ones that start with chances have others inside
    }
    while (from[count].posX != 0xFFFF && count < LEN(lists[0]) - 8) {
        count++;
    }
    if (from[count].posX != 0xFFFF) {
        return list;
    }
    count++;
    for (i = 0; i < count; i++) {
        to[i] = from[i];
    }
    for (i = 0, n = count, isChanged = false; i < LEN(s_Places); i++) {
        const Place* p = &s_Places[i];
        int at = 1;

        if (p->stage != g_StageId || p->layout != layout) {
            continue;
        }
        for (; p->was && at < n - 1; at++) {
            if ((to[at].entityId & 0x3FF) == p->entity.entityId &&
                to[at].params == p->was) {
                memmove(&to[at], &to[at + 1], (n - at - 1) * sizeof(*to));
                n--;
                break;
            }
        }
        at = 1;
        while (at < n - 1 &&
               (isVertical ? to[at].posY < p->entity.posY
                           : to[at].posX < p->entity.posX)) {
            at++;
        }
        memmove(&to[at + 1], &to[at], (n - at) * sizeof(*to));
        to[at] = p->entity;
        n++;
        isChanged = true;
    }
    return isChanged ? (u16*)to : list;
}

// Which item the entity with this flag gives, or what the stage says.
u16 Exclusivos_GetPrize(int flag, const u16* prizes, int index) {
    int i;

    for (i = 0; g_Exclusivos && i < LEN(s_Places); i++) {
        if (s_Places[i].flag && s_Places[i].flag == flag &&
            s_Places[i].stage == g_StageId) {
            return s_Places[i].drop + 0x80;
        }
    }
    return prizes[index];
}

// True if it goes in a hand. The number is then the one of its own table, or
// after the ones of the hands when it is worn.
int Exclusivos_IsHandDrop(u16* drop, int handItems) {
    int n = *drop - NEW_DROPS;

    if (n < 0) {
        return *drop < handItems;
    }
    if (n < NEW_HAND_ITEMS) {
        *drop = FIRST_NEW_HAND + n;
        return true;
    }
    *drop = handItems + FIRST_NEW_BODY + n - NEW_HAND_ITEMS;
    return false;
}

u8* Exclusivos_GetRelic(int id) {
    return id == RELIC_GODSPEED ? &g_Status.godspeed : &g_Status.relics[id];
}

const u8* Exclusivos_GetIcon(int icon) {
#ifdef ENABLE_SATURN_STAGES
    if (icon >= NEW_ICON) {
        return g_NewIcons[icon - NEW_ICON];
    }
#endif
    return &g_GfxEquipIcon[icon * 128];
}

const u16* Exclusivos_GetIconColors(int palette) {
#ifdef ENABLE_SATURN_STAGES
    if (palette >= NEW_ICON) {
        return g_NewIconColors[palette - NEW_ICON];
    }
#endif
    return &g_PalEquipIcon[palette * 16];
}

// The two new capes change color all the time, func_060AF1BC of ALUCARD.PRG
#define WAVE(x) (((x) + 0x1000) * 31 >> 13) // to 32 there, that is too much
#define RGB(r, g, b) (0x8000 | (b) << 10 | (g) << 5 | (r))
#define DIM(x) ((x) * 3 >> 2)
void Exclusivos_ColorCape(void) {
    static const u16 glare[2][4] = {
        {0xC210, 0xA108, 0xFFFF, 0xF39C}, {0xA94A, 0x9084, 0xE318, 0xA94A}};
    u16* clut = &((u16*)g_Clut)[0x1006];
    u32 cape = g_Status.equipment[CAPE_SLOT];
    s32 t = g_GameTimer;
    s32 r[2], g[2], b[2];
    int i;

    if (!g_Exclusivos || g_PlayableCharacter != PLAYER_ALUCARD) {
        return;
    }
    if (cape == ITEM_GLARING_CLOTH) {
        for (i = 0; i < 4; i++) {
            clut[i] = glare[t & 1][i];
        }
    } else if (cape == ITEM_RAINBOW_MANTLE) {
        r[0] = WAVE(rcos(t));
        g[0] = WAVE(rcos(t + 0x555));
        b[0] = WAVE(rsin(t + 0xAAA));
        r[1] = WAVE(rsin((t * 11 >> 3) + 0x1E0));
        g[1] = WAVE(rsin(t + 0xCC));
        b[1] = WAVE(rcos(t * 2));
        clut[0] = RGB(DIM(r[1]), DIM(g[1]), DIM(b[1]));
        clut[1] = RGB(r[1], g[1], b[1]);
        clut[2] = RGB(r[0], g[0], b[0]);
        clut[3] = RGB(DIM(r[0]), DIM(g[0]), DIM(b[0]));
    } else {
        return;
    }
    LoadClut(&g_Clut[0][0x1000], 0, 0xF0);
}

// The letters of the disk leave place for 14 in the menu. The painted ones are
// narrower, and these two then go as they are.
const char* Exclusivos_GetFullName(const char* name) {
    if (g_Exclusivos) {
        if (name == g_api.equipDefs[ITEM_WOODLAND_SHIELD].name) {
            return _S("Woodland shield");
        }
        if (name == g_api.equipDefs[ITEM_DOUBLE_BLADE_AXE].name) {
            return _S("Double blade axe");
        }
    }
    return name;
}

int Exclusivos_HasMariaFight(void) {
#ifdef MARIA_FIGHT
    static int isWanted = -1;

    if (isWanted < 0) {
        const char* wanted = getenv("SOTN_PSP_MARIA");

        isWanted = !wanted || atoi(wanted);
    }
    return g_Exclusivos && isWanted;
#else
    return false;
#endif
}
