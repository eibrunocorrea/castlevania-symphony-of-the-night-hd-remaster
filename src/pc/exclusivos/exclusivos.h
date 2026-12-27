// SPDX-License-Identifier: AGPL-3.0-or-later
// What only the Saturn or the PSP has. All of it stays out of the game, that
// then does the same as ever, unless it starts with --saturn.
//
// The new things to hold go after all the records of the PS1, so none of those
// changes its number, and in the slots that come after the last one of the
// inventory. What a stage drops counts the hand items and then what is worn, so
// the new ones have numbers far after both: NEW_DROPS and on.
#ifndef PC_EXCLUSIVOS_H
#define PC_EXCLUSIVOS_H

enum {
    ITEM_SMELLY_RICE = 217, // the first after the special attacks
    ITEM_DELICIOUS_MEAL,
    ITEM_PENCIL_BOARD,
    ITEM_ALUCARD_SPEAR,
    ITEM_WOODLAND_SHIELD,
    ITEM_ASTRAL_DAGGER,
    ITEM_DOUBLE_BLADE_AXE,
    HAND_ITEM_IDS,
    FIRST_NEW_HAND = ITEM_SMELLY_RICE,
    NEW_HAND_ITEMS = HAND_ITEM_IDS - FIRST_NEW_HAND,
    HAND_ITEM_SLOTS = 169 + NEW_HAND_ITEMS,
    // special attacks, in the order of the Saturn
    SPECIAL_SPEAR_DASH = HAND_ITEM_IDS,
    SPECIAL_SPEAR_THRUST,
    SPECIAL_WOODLAND_SHIELD,
    SPECIAL_ASTRAL_DAGGER,
    ALL_EQUIP_DEFS,

    ITEM_RAINBOW_MANTLE = 90,
    ITEM_GLARING_CLOTH,
    ITEM_LYRICS_CARD,
    BODY_ITEM_IDS,
    FIRST_NEW_BODY = ITEM_RAINBOW_MANTLE,
    NEW_BODY_ITEMS = BODY_ITEM_IDS - FIRST_NEW_BODY,

    NEW_DROPS = 0x180,

    // unk11 of the spear's specials, and 0x40 more in PLAYER.step_s
    ATTACK_SPEAR_DASH = 0x20,
    ATTACK_SPEAR_THRUST,
    MOVE_SPEAR_DASH = 247, // of Alucard, and the next one at an edge
    SPEAR_WINDUP = 29,     // of D_800B0594

    NEW_ICON = 0x200, // the icons and their colors too
    SHOES_ICON = NEW_ICON + NEW_HAND_ITEMS + NEW_BODY_ITEMS,

    RELIC_GODSPEED = 30, // the relic after the last one of the PS1
    ALL_RELICS,
};
#define DROP_OF_NEW_HAND(id) (NEW_DROPS + (id) - FIRST_NEW_HAND)
#define DROP_OF_NEW_BODY(id)                                                   \
    (NEW_DROPS + NEW_HAND_ITEMS + (id) - FIRST_NEW_BODY)

extern unsigned char g_Exclusivos;

struct SaveData;
struct PlayerStatusRetail;
void Exclusivos_StoreSave(struct SaveData* save);
void Exclusivos_ApplySave(const struct SaveData* save);
int Exclusivos_StoreSpot(struct SaveData* save, int* x, int* y);
int Exclusivos_ApplySpot(const struct SaveData* save, int* x, int* y);
void Exclusivos_StoreStatus(struct PlayerStatusRetail* to);
void Exclusivos_LoadStatus(const struct PlayerStatusRetail* from);
void Exclusivos_ApplyTaken(const struct SaveData* save);
int Exclusivos_GetTaken(const unsigned char* castleFlags);
void Exclusivos_SetTaken(unsigned char* castleFlags, int taken);

// Places and looks, see world.c
unsigned short* Exclusivos_GetLayout(
    unsigned short* list, int layout, int isVertical);
unsigned short Exclusivos_GetPrize(
    int flag, const unsigned short* prizes, int index);
int Exclusivos_IsHandDrop(unsigned short* drop, int handItems);
unsigned char* Exclusivos_GetRelic(int id);
const unsigned char* Exclusivos_GetIcon(int icon);
const unsigned short* Exclusivos_GetIconColors(int palette);
void Exclusivos_ColorCape(void);
const char* Exclusivos_GetFullName(const char* name);

// If the scene with Maria in the center of the castle is the one of the PSP, with
// a fight, see maria_fight.c
int Exclusivos_HasMariaFight(void);

// Special attacks of the spear, see spear.c
int Spear_StepStand(void);
int Spear_StepJump(void);

// God Speed Shoes, see godspeed.c
int Godspeed_StartWalk(void);
int Godspeed_Step(void);
int Godspeed_Land(void);
int Godspeed_IsRunning(void);
void Godspeed_Tick(void);
void Godspeed_CloseWindow(void);
int Godspeed_GetJumpSpeed(void);
void Godspeed_MarkJump(int wasRunning);
int Godspeed_GetAirSpeed(void);
void Godspeed_EndJump(void);

// how many relics the menu has: with the new one also come the two familiars
// that the PS1 only has in Japan
#define RELIC_SLOTS (g_Exclusivos ? ALL_RELICS : 28)
#define RELIC_OF_SLOT(i) ((i) >= 23 && !g_Exclusivos ? (i) + 2 : (i))
// how many slots the inventory has now
#define HAND_SLOTS (g_Exclusivos ? HAND_ITEM_SLOTS : 169)
#define BODY_SLOTS (g_Exclusivos ? BODY_ITEM_IDS : 90)
// what a slot of the hands has at first
#define HAND_ITEM_OF_SLOT(i) ((i) < 169 ? (i) : (i) - 169 + FIRST_NEW_HAND)

#endif
