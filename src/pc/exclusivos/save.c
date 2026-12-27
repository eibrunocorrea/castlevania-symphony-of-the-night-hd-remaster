// SPDX-License-Identifier: AGPL-3.0-or-later
// Saves that the game without any of this can open too. What it knows goes
// where it always went, with nothing that it would not understand: a new thing
// in a hand is left as an empty hand, and a save made in a stage of the Saturn
// is one made at the entrance. All that is missing there goes after it, in the
// part of the block that the game fills with zeros. The other game loses it when
// it saves, so what it keeps does not say which new things were taken: then the
// ones that have a place are back there. The shield and the axe have none, some
// enemy has to drop them again.
#include <game.h>
#include <items.h>
#include <stddef.h>
#include <string.h>
#include "../pc.h"

#define EXTRA_AT 0x1800 // past what the F5 save keeps too, see quicksave.c
#define EXTRA_MAGIC 0x31435845 // EXC1

typedef struct {
    u8 handCount[NEW_HAND_ITEMS], bodyCount[NEW_BODY_ITEMS];
    u8 handOrder[HAND_ITEM_SLOTS], bodyOrder[BODY_ITEM_IDS];
    u8 godspeed;
    u8 familiars[2]; // of RELIC_JP_0 and on
    u32 equipment[7];
} Things;

typedef struct {
    u32 magic, size;
    u32 sum; // of this and of what the game keeps, to know if it changed since
    s16 stage;
    u16 roomX, roomY;
    u16 taken; // see Exclusivos_GetTaken
    Things things;
    s32 x, y; // only in the F5 save, when the stage is one of the Saturn
} Extra;

unsigned char g_Exclusivos;

static void CopyTail(void* to, const void* from) {
    const size_t start = offsetof(PlayerStatusRetail, saveName);

    // from the name on both have the same, but for what was added at the end
    memcpy(to, from, sizeof(PlayerStatusRetail) - start);
}

// Every slot of what is worn is for one kind of thing, the one that the item
// with the number of the slot is of.
static int GetKind(int slot, bool isBody) {
    return isBody ? g_api.accessoryDefs[slot].equipType : 0;
}

// The order of the items without the new ones: whatever was pushed out to the
// new slots takes their place.
static void StoreOrder(u8* to, const u8* from, int count, int slots, int first,
                       bool isBody) {
    bool isTaken[HAND_ITEM_SLOTS] = {false};
    int i, j;

    for (i = 0; i < count; i++) {
        to[i] = from[i];
        for (j = count; from[i] >= first && j < slots; j++) {
            if (from[j] < first && !isTaken[j] &&
                GetKind(i, isBody) == GetKind(from[j], isBody)) {
                isTaken[j] = true;
                to[i] = from[j];
                break;
            }
        }
    }
}

void Exclusivos_StoreStatus(PlayerStatusRetail* to) {
    const PlayerStatus* s = &g_Status;
    static const u8 empty[] = {ITEM_EMPTY_HAND, ITEM_EMPTY_HAND,
                               ITEM_EMPTY_HEAD, ITEM_NO_ARMOR,
                               ITEM_NO_CAPE,    ITEM_NO_ACCESSORY,
                               ITEM_NO_ACCESSORY};
    int i;

    memcpy(to->relics, s->relics, sizeof(to->relics));
    memcpy(to->spells, s->spells, sizeof(to->spells));
    memcpy(to->equipHandCount, s->equipHandCount, sizeof(to->equipHandCount));
    memcpy(to->equipBodyCount, s->equipBodyCount, sizeof(to->equipBodyCount));
    StoreOrder(to->equipHandOrder, s->equipHandOrder, NUM_HAND_ITEMS,
               HAND_ITEM_SLOTS, FIRST_NEW_HAND, false);
    StoreOrder(to->equipBodyOrder, s->equipBodyOrder, NUM_BODY_ITEMS,
               BODY_ITEM_IDS, FIRST_NEW_BODY, true);
    CopyTail(to->saveName, s->saveName);
    for (i = 0; i < LEN(empty); i++) {
        if (s->equipment[i] >= (i < 2 ? FIRST_NEW_HAND : FIRST_NEW_BODY)) {
            to->equipment[i] = empty[i];
        }
    }
    if (g_Exclusivos) {
        // the menu of the other game cannot send them away
        to->relics[RELIC_JP_0] &= ~RELIC_FLAG_ACTIVE;
        to->relics[RELIC_JP_1] &= ~RELIC_FLAG_ACTIVE;
    }
}

// The new slots have the new things, in their own order.
void Exclusivos_LoadStatus(const PlayerStatusRetail* from) {
    PlayerStatus* s = &g_Status;
    int i;

    memset(s, 0, sizeof(*s));
    memcpy(s->relics, from->relics, sizeof(from->relics));
    memcpy(s->spells, from->spells, sizeof(from->spells));
    memcpy(s->equipHandCount, from->equipHandCount,
           sizeof(from->equipHandCount));
    memcpy(s->equipBodyCount, from->equipBodyCount,
           sizeof(from->equipBodyCount));
    memcpy(s->equipHandOrder, from->equipHandOrder,
           sizeof(from->equipHandOrder));
    memcpy(s->equipBodyOrder, from->equipBodyOrder,
           sizeof(from->equipBodyOrder));
    for (i = NUM_HAND_ITEMS; i < HAND_ITEM_SLOTS; i++) {
        s->equipHandOrder[i] = HAND_ITEM_OF_SLOT(i);
    }
    for (i = NUM_BODY_ITEMS; i < BODY_ITEM_IDS; i++) {
        s->equipBodyOrder[i] = i;
    }
    CopyTail(s->saveName, from->saveName);
}

static void StoreThings(Things* t) {
    const PlayerStatus* s = &g_Status;

    memcpy(t->handCount, &s->equipHandCount[FIRST_NEW_HAND],
           sizeof(t->handCount));
    memcpy(t->bodyCount, &s->equipBodyCount[FIRST_NEW_BODY],
           sizeof(t->bodyCount));
    memcpy(t->handOrder, s->equipHandOrder, sizeof(t->handOrder));
    memcpy(t->bodyOrder, s->equipBodyOrder, sizeof(t->bodyOrder));
    memcpy(t->equipment, s->equipment, sizeof(t->equipment));
    memcpy(t->familiars, &s->relics[RELIC_JP_0], sizeof(t->familiars));
    t->godspeed = s->godspeed;
}

static bool IsHandItem(u32 id) {
    return id < NUM_HAND_ITEMS || (id >= FIRST_NEW_HAND && id < HAND_ITEM_IDS);
}

// These numbers are places in tables.
static bool AreGood(const Things* t) {
    int i;

    for (i = 0; i < LEN(t->handOrder); i++) {
        if (!IsHandItem(t->handOrder[i])) {
            return false;
        }
    }
    for (i = 0; i < LEN(t->bodyOrder); i++) {
        if (t->bodyOrder[i] >= BODY_ITEM_IDS) {
            return false;
        }
    }
    for (i = 0; i < LEN(t->equipment); i++) {
        if (i < 2 ? !IsHandItem(t->equipment[i])
                  : t->equipment[i] >= BODY_ITEM_IDS) {
            return false;
        }
    }
    return true;
}

static void LoadThings(const Things* t) {
    PlayerStatus* s = &g_Status;

    memcpy(&s->equipHandCount[FIRST_NEW_HAND], t->handCount,
           sizeof(t->handCount));
    memcpy(&s->equipBodyCount[FIRST_NEW_BODY], t->bodyCount,
           sizeof(t->bodyCount));
    memcpy(s->equipHandOrder, t->handOrder, sizeof(t->handOrder));
    memcpy(s->equipBodyOrder, t->bodyOrder, sizeof(t->bodyOrder));
    memcpy(s->equipment, t->equipment, sizeof(t->equipment));
    memcpy(&s->relics[RELIC_JP_0], t->familiars, sizeof(t->familiars));
    s->godspeed = t->godspeed;
}

static u32 AddSum(u32 sum, const void* from, const void* end) {
    const u8* p;

    for (p = from; p < (const u8*)end; p++) {
        sum = (sum ^ *p) * 0x01000193;
    }
    return sum;
}

// All but the name, that the file menu can change.
static u32 GetSum(const SaveData* save) {
    const Extra* extra = (const Extra*)((const u8*)save + EXTRA_AT);
    const u8* name = (const u8*)save->status.saveName;
    u32 sum = AddSum(0x811C9DC5, &save->status, name);

    sum = AddSum(sum, name + sizeof(save->status.saveName), save + 1);
    return AddSum(sum, &extra->stage, extra + 1);
}

// both castles have a save room next to the way to these stages
static void StoreRoom(SaveInfo* info) {
    if (SaturnStageOverlay(info->stage)) {
        if (info->stage & STAGE_INVERTEDCASTLE_FLAG) {
            info->stage = STAGE_RNO3;
            info->roomX = 60;
            info->roomY = 21;
        } else {
            info->stage = STAGE_NP3;
            info->roomX = 3;
            info->roomY = 42;
        }
    }
}

// a cursor must not be left where the other game has nothing
static void StoreCursors(MenuNavigation* nav) {
    int counts[NUM_EQUIP_KINDS - 1] = {0};
    int i;

    if (nav->cursorHandEquipType >= NUM_HAND_ITEMS) {
        nav->cursorHandEquipType = nav->scrollEquipType[0] = 0;
    }
    for (i = 0; i < NUM_BODY_ITEMS; i++) {
        counts[g_api.accessoryDefs[i].equipType]++;
    }
    for (i = 0; i < LEN(counts); i++) {
        if (nav->cursorEquipType[i] >= counts[i]) {
            nav->cursorEquipType[i] = nav->scrollEquipType[EQUIP_HEAD + i] = 0;
        }
    }
    if (nav->cursorRelic >= NUM_AVAIL_RELICS) {
        nav->cursorRelic = 0;
    }
}

void Exclusivos_StoreSave(SaveData* save) {
    Extra* extra = (Extra*)((u8*)save + EXTRA_AT);

    Exclusivos_StoreStatus(&save->status);
    if (!g_Exclusivos) {
        return;
    }
    extra->stage = save->info.stage;
    extra->roomX = save->info.roomX;
    extra->roomY = save->info.roomY;
    StoreRoom(&save->info);
    StoreCursors(&save->menuNavigation);
    extra->taken = Exclusivos_GetTaken(save->castleFlags);
    Exclusivos_SetTaken(save->castleFlags, 0);
    StoreThings(&extra->things);
    extra->magic = EXTRA_MAGIC;
    extra->size = sizeof(*extra);
    extra->sum = GetSum(save);
}

static const Extra* GetExtra(const SaveData* save) {
    const Extra* extra = (const Extra*)((const u8*)save + EXTRA_AT);

    return g_Exclusivos && extra->magic == EXTRA_MAGIC &&
                   extra->size == sizeof(*extra) &&
                   extra->sum == GetSum(save) &&
                   (extra->stage == save->info.stage ||
                    SaturnStageOverlay(extra->stage)) &&
                   extra->roomX < 64 && extra->roomY < 64 &&
                   AreGood(&extra->things)
               ? extra
               : NULL;
}

// The F5 save also has where the player is. Another game goes on from the save
// room, see StoreRoom, so it needs a place that is in there. True if so.
int Exclusivos_StoreSpot(SaveData* save, s32* x, s32* y) {
    Extra* extra = (Extra*)((u8*)save + EXTRA_AT);

    if (g_Exclusivos && extra->stage != save->info.stage) {
        extra->x = *x;
        extra->y = *y;
        extra->sum = GetSum(save);
        *x = 128;
        *y = 150;
        return true;
    }
    return false;
}

int Exclusivos_ApplySpot(const SaveData* save, s32* x, s32* y) {
    const Extra* extra = GetExtra(save);

    if (extra && extra->stage != save->info.stage) {
        *x = extra->x;
        *y = extra->y;
        return true;
    }
    return false;
}

void Exclusivos_ApplySave(const SaveData* save) {
    const Extra* extra = GetExtra(save);

    Exclusivos_LoadStatus(&save->status);
    if (!extra) {
        return;
    }
    g_StageId = extra->stage;
    g_Tilemap.left = extra->roomX;
    g_Tilemap.top = extra->roomY;
    LoadThings(&extra->things);
}

// after g_CastleFlags
void Exclusivos_ApplyTaken(const SaveData* save) {
    const Extra* extra = GetExtra(save);

    if (g_Exclusivos) {
        Exclusivos_SetTaken(g_CastleFlags, extra ? extra->taken : 0);
    }
}
