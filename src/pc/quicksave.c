// SPDX-License-Identifier: AGPL-3.0-or-later
// Save state: F5 keeps the current progress and the exact spot in the room,
// F9 goes back to it. It is built on what the retail game does around an
// attract demo, which stores the run with StoreSaveData and later resumes it
// with ApplySaveData, so the room itself starts over: enemies and the bosses
// that were alive are back, while map, items, castle flags and time are the
// saved ones.
#include <game.h>
#include <items.h>
#include <stage.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(path, mode) _mkdir(path)
#endif
#include "pc.h"
#include "spawn_point.h"

#define QUICKSAVE_DIR "quicksave"
#define QUICKSAVE_PATH QUICKSAVE_DIR "/quicksave.bin"
#define QUICKSAVE_PREVIOUS_PATH QUICKSAVE_DIR "/quicksave-previous.bin"
#define QUICKSAVE_MAGIC 0x31535153 // SQS1

// Skies, backgrounds and the likes are entities placed at the ends of a long
// room, that stay alive all the way across it. They are out of reach of a
// player who starts over from the middle, so remember which ones were alive.
#define ROOM_ENTITIES_MAGIC 0x31455153 // SQE1
typedef struct {
    SaveData save;
    u32 magic; // zero in files that do not have the list
    s32 count;
    u16 index[128]; // in the horizontal layout of the room
    // the life vessel that a boss has left and is still to be taken
    s32 hasVessel;
    s16 vesselX;
    s16 vesselY;
} RoomEntities;

typedef struct {
    u32 magic;
    u32 size;
    s32 x;
    s32 y;
    s32 facingLeft;
    union {
        SaveData save;
        RoomEntities room;
        u8 block[0x2000];
    } data;
} QuickSaveFile;
// The size is in the file, and one with another size is refused
STATIC_ASSERT(sizeof(RoomEntities) <= 0x2000, "old saves would be lost");

void StoreSaveData(SaveData* save, s32 block, s32 cardIcon);
s32 ApplySaveData(SaveData* save);
s32 FindBossTeleport(u32 chunkX, u32 chunkY);
void func_800E4970(void);

static QuickSaveFile s_File;
// A request made while a room is loading or the menu is open waits this many
// frames for the game to be back in control
#define PATIENCE 300
static s32 s_WantSave, s_WantLoad;
s32 g_QuickSaveLoads; // how many times it went back, for the automated tests
static bool s_RestoreEntities;
extern PfnEntityUpdate* PfnEntityUpdates;
extern LayoutEntity** g_pStObjLayoutHorizontal;
extern RoomTeleport D_800A245C[];
extern RoomBossTeleport g_RoomBossTeleports[];

// The life vessel of a boss falls up to 17 seconds after the victory, and it
// would be lost for good if the room started over in the meantime. So whoever
// wants to save has to wait for it, but no longer than this. The relics that
// other bosses leave are always in the room of the castle until taken.
#define VESSEL_PATIENCE 1800
#define E_PRIZE_DROP 0x03 // the same in every stage
#define VESSEL_FIRST_ENTITY 160
#define VESSEL_LAST_ENTITY 191
static s32 s_WaitVessel;

void QuickSave_RequestSave(void) { s_WantSave = PATIENCE; }
void QuickSave_RequestLoad(void) { s_WantLoad = PATIENCE; }
bool QuickSave_IsWaiting(void) { return s_WantSave; }

static bool IsPlaying(void) {
    return g_GameState == Game_Play && g_GameStep == Play_Default &&
           g_GameEngineStep == Engine_Normal && g_DemoMode == Demo_None;
}

bool QuickSave_IsTalking(void) {
    // the talk with the librarian goes on for as long as the player is in the
    // room, to open the shop again, and the menu can be used in between
    return g_CutsceneHasControl && !(g_StageId == STAGE_LIB && g_PauseAllowed);
}

static bool CanSave(void) {
    // in some rooms, like the ones of the Nightmare, the game always goes to
    // another stage instead of loading them
    return IsPlaying() && !QuickSave_IsTalking() && g_Status.hp > 0 &&
           g_StageId != STAGE_ST0 && !s_WaitVessel &&
           !FindBossTeleport(g_Tilemap.left, g_Tilemap.top);
}

// After these fights the game goes on by itself to somewhere else, or ends, and
// for some seconds the player is still there. Whoever came back to that moment
// would only find the fight again, so it is no time to say that it was saved.
static bool IsFightOver(void) {
    const u16 boss =
        g_StageId == STAGE_DRE    ? ENEMY_SUCCUBUS
        : g_StageId == STAGE_RCEN ? ENEMY_SHAFT
        : g_StageId == STAGE_RBO6 ? ENEMY_DRACULA_LV98
        : g_StageId == STAGE_BO6  ? ENEMY_RICHTER
                                  : 0;
    const Entity* e;

    for (e = &g_Entities[STAGE_ENTITY_START];
         boss && e < &g_Entities[TOTAL_ENTITY_COUNT]; e++) {
        if (e->entityId && e->enemyId == boss && e->flags & FLAG_DEAD) {
            return true;
        }
    }
    return false;
}

static bool CanLoad(void) {
    return IsPlaying() || g_GameState == Game_Title ||
           g_GameState == Game_MainMenu;
}

static Entity* GetLayoutSlot(const LayoutEntity* obj) {
    return &g_Entities[STAGE_ENTITY_START + (obj->entityRoomIndex & 0xFF)];
}

static Entity* FindVessel(void) {
    Entity* e;

    for (e = &g_Entities[VESSEL_FIRST_ENTITY];
         e <= &g_Entities[VESSEL_LAST_ENTITY]; e++) {
        // from the step 5 on it was taken
        if (e->entityId == E_PRIZE_DROP && e->step < 5 &&
            (e->params & 0x7FFF) == ITEMDROP_LIFE_VESSEL) {
            return e;
        }
    }
    return NULL;
}

static void WaitForVessel(void) {
    static s32 stage, left, top;
    static u32 wasBeaten;
    u32 beaten = 0;
    s32 i;

    for (i = TIMEATTACK_EVENT_OLROX_DEFEAT;
         i <= TIMEATTACK_EVENT_GALAMOTH_DEFEAT; i++) {
        if (g_Settings.timeAttackRecords[i]) {
            beaten |= 1 << i;
        }
    }
    // these leave a relic, or take the player to another stage
    beaten &= ~(1 << TIMEATTACK_EVENT_DEATH_DEFEAT |
                1 << TIMEATTACK_EVENT_MEDUSA_DEFEAT |
                1 << TIMEATTACK_EVENT_THE_CREATURE_DEFEAT |
                1 << TIMEATTACK_EVENT_AKMODAN_II_DEFEAT |
                1 << TIMEATTACK_EVENT_DARKWING_BAT_DEFEAT |
                1 << TIMEATTACK_EVENT_SUCCUBUS_DEFEAT |
                1 << TIMEATTACK_EVENT_SAVE_RICHTER);
    if (g_StageId != stage || g_Tilemap.left != left || g_Tilemap.top != top) {
        s_WaitVessel = 0;
    } else if (FindVessel()) {
        s_WaitVessel = g_CutsceneHasControl; // until the end of the talk
    } else if (IsPlaying() && !g_CutsceneHasControl) {
        if (beaten & ~wasBeaten) {
            s_WaitVessel = VESSEL_PATIENCE;
        } else if (s_WaitVessel) {
            s_WaitVessel--;
        }
    }
    stage = g_StageId;
    left = g_Tilemap.left;
    top = g_Tilemap.top;
    wasBeaten = beaten;
}

static void StoreRoomEntities(RoomEntities* dst) {
    const RoomHeader* room;
    const LayoutEntity* obj;
    const Entity* e;
    s32 i;

    dst->magic = ROOM_ENTITIES_MAGIC;
    e = FindVessel();
    if (e) {
        dst->hasVessel = true;
        dst->vesselX = e->posX.i.hi + g_Tilemap.scrollX.i.hi;
        dst->vesselY = e->posY.i.hi + g_Tilemap.scrollY.i.hi;
    }
    for (room = g_api.o.rooms; room->left != 0x40; room++) {
        if (room->left == g_Tilemap.left && room->top == g_Tilemap.top) {
            break;
        }
    }
    if (room->left == 0x40 || room->load.tileLayoutId == 0xFF) {
        return;
    }
    // the first one only marks where the list starts
    obj = g_pStObjLayoutHorizontal[room->load.objLayoutId] + 1;
    for (i = 0; obj->posX != 0xFFFF && dst->count < LEN(dst->index);
         i++, obj++) {
        e = GetLayoutSlot(obj);
        if (e->entityId && e->entityId == (obj->entityId & 0x3FF) &&
            e->entityRoomIndex == obj->entityRoomIndex >> 8 &&
            e->params == obj->params) {
            dst->index[dst->count++] = i;
        }
    }
}

// called as soon as the room creates the entities that are close to the camera
void QuickSave_OnRoomEntities(s32 layoutId) {
    const RoomEntities* src = &s_File.data.room;
    const LayoutEntity* obj;
    Entity* e;
    s32 i;

    if (!s_RestoreEntities) {
        return;
    }
    s_RestoreEntities = false;
    if (src->magic != ROOM_ENTITIES_MAGIC) {
        return;
    }
    for (i = 0; i < src->count; i++) {
        obj = g_pStObjLayoutHorizontal[layoutId] + 1 + src->index[i];
        e = GetLayoutSlot(obj);
        if (e->entityId) {
            continue;
        }
        // same as CreateEntityFromLayout, which is private to every stage
        DestroyEntity(e);
        e->entityId = obj->entityId & 0x3FF;
        e->pfnUpdate = PfnEntityUpdates[e->entityId - 1];
        e->posX.i.hi = obj->posX - g_Tilemap.scrollX.i.hi;
        e->posY.i.hi = obj->posY - g_Tilemap.scrollY.i.hi;
        e->params = obj->params;
        e->entityRoomIndex = obj->entityRoomIndex >> 8;
        e->unk68 = (obj->entityId >> 0xA) & 7;
    }
    if (src->hasVessel) {
        // same as the end of EntityLifeUpSpawn
        e = &g_Entities[VESSEL_FIRST_ENTITY];
        DestroyEntity(e);
        e->entityId = E_PRIZE_DROP;
        e->pfnUpdate = PfnEntityUpdates[e->entityId - 1];
        e->posX.i.hi = src->vesselX - g_Tilemap.scrollX.i.hi;
        e->posY.i.hi = src->vesselY - g_Tilemap.scrollY.i.hi;
        e->params = ITEMDROP_LIFE_VESSEL | 0x8000; // it never disappears
        e->unk6D[0] = 0x10;
    }
}

// When the room starts over, the boats of the Underground Caverns are back at
// the dock, and whoever was on one would fall into the river.
#define E_BOAT 0x2D   // only in STAGE_NO4
#define BOAT_DECK 147 // where the player stands on it

// where the boat of the room stops, at the left and at the right
static const s32* GetDocks(void) {
    static const s32 docks[][2] = {{328, 1952}, {176, 3136}};

    if (g_StageId == STAGE_NO4) {
        if (g_Tilemap.left == 9 && g_Tilemap.top == 42) {
            return docks[0];
        }
        if (g_Tilemap.left == 40 && g_Tilemap.top == 41) {
            return docks[1];
        }
    }
    return NULL;
}

static void StandOnBoat(const s32* docks, bool goesRight) {
    // it goes away from the side of the player
    s_File.x = goesRight ? docks[0] - 8 : docks[1] + 8;
    s_File.y = BOAT_DECK;
    s_File.facingLeft = !goesRight;
}

static void StepAshore(const s32* docks, bool isRight) {
    s_File.x = isRight ? docks[1] + 48 : docks[0] - 76;
    s_File.y = BOAT_DECK - 35; // falls to the ground
    s_File.facingLeft = !isRight;
}

// Keep the dock that the boat left, or the ground next to it on the arrival
static void ReturnToDock(void) {
    const s32* docks = GetDocks();
    const Entity* e;
    s32 x, y;

    for (e = &g_Entities[STAGE_ENTITY_START];
         docks && e < &g_Entities[TOTAL_ENTITY_COUNT]; e++) {
        x = PLAYER.posX.i.hi - e->posX.i.hi;
        y = PLAYER.posY.i.hi - e->posY.i.hi;
        // on it, even in the middle of a jump
        if (e->entityId != E_BOAT || e->step < 2 || x < -48 || x > 48 ||
            y < -128 || y > 0) {
            continue;
        }
        // The step in which it waits at the other dock. The boat that comes
        // with the Merman Statue has no waterfall to go through. And facingLeft
        // is the opposite for it.
        if (e->step != (e->params ? 14 : 5)) {
            StandOnBoat(docks, e->facingLeft);
        } else {
            StepAshore(docks, e->facingLeft);
        }
        return;
    }
}

static void Save(void) {
    FILE* f;
    bool ok;

    memset(&s_File, 0, sizeof(s_File));
    s_File.magic = QUICKSAVE_MAGIC;
    s_File.size = sizeof(s_File);
    s_File.x = g_Tilemap.scrollX.i.hi + PLAYER.posX.i.hi;
    s_File.y = g_Tilemap.scrollY.i.hi + PLAYER.posY.i.hi;
    s_File.facingLeft = PLAYER.facingLeft;
    ReturnToDock();
    StoreSaveData(&s_File.data.save, 0, 0);
    StoreRoomEntities(&s_File.data.room);
    if (Exclusivos_StoreSpot(&s_File.data.save, &s_File.x, &s_File.y)) {
        // the other game goes to another room, where these mean other things
        s_File.data.room.magic = ~ROOM_ENTITIES_MAGIC;
    }

    mkdir(QUICKSAVE_DIR, 0755);
    rename(QUICKSAVE_PATH, QUICKSAVE_PREVIOUS_PATH);
    f = fopen(QUICKSAVE_PATH, "wb");
    ok = f && fwrite(&s_File, sizeof(s_File), 1, f) == 1;
    if (f && fclose(f)) {
        ok = false;
    }
    INFOF("quicksave: stage %X room %d,%d at %d,%d: %s", g_StageId,
          g_Tilemap.left, g_Tilemap.top, s_File.x, s_File.y,
          ok ? "saved" : "FAILED");
    DebugMenu_Notify(ok ? "Saved (F9 comes back here)" : "ERROR: could not save");
}

// resume from the given spot, reloading the stage it belongs to
static void GoTo(
    s32 stageId, s32 left, s32 top, s32 x, s32 y, bool facingLeft) {
    g_StageId = stageId;
    g_Tilemap.left = left;
    g_Tilemap.top = top;
    SpawnPoint_SetExact(stageId, left, top, x, y, facingLeft);
    D_8003C730 = 1;
    if (g_GameState == Game_Play) {
        // same as leaving a demo: the game tears the room down by itself
        D_80097C98 = 0x08000000;
        g_GameStep = Play_PrepareNextStage;
    } else {
        func_800E4970();
    }
}

void QuickSave_Teleport(s32 stageId, s32 left, s32 top, s32 x, s32 y) {
    GoTo(stageId, left, top, x, y, false);
}

// Shaft waits for a talk that the room only has for those who come in from the
// bottom, and it is over once the fight starts. Starting over from inside his
// chamber would leave him still for good, so fall into it again.
static void RestartShaft(void) {
    const s32 TALK = 1; // where it is in the horizontal layout of the room
    RoomEntities* room = &s_File.data.room;

    if (g_StageId != STAGE_RCEN || g_Tilemap.left != 30 ||
        g_Tilemap.top != 31 || s_File.x < 0x110 || s_File.x >= 0x1F0 ||
        s_File.y < 0x100 || s_File.y >= 0x1F0) {
        return;
    }
    s_File.x = 0x180;
    s_File.y = 0xC0;
    room->magic = ROOM_ENTITIES_MAGIC;
    room->index[0] = TALK;
    room->count = 1;
}

// The same for who saved on the boat before ReturnToDock
static void LeaveRiver(void) {
    const s32* docks = GetDocks();

    if (!docks) {
        return;
    }
    if (s_File.y >= BOAT_DECK - 2 && s_File.y <= BOAT_DECK + 2) {
        // it would go to the wrong side, and take the player into the wall
        if (s_File.x > docks[0] && s_File.x < docks[0] + 64) {
            StepAshore(docks, false);
            return;
        }
        if (s_File.x < docks[1] && s_File.x > docks[1] - 64) {
            StepAshore(docks, true);
            return;
        }
    }
    // there is no way out of this part without any of these relics
    if (g_Tilemap.left == 9 && s_File.x >= 344 && s_File.x < 1168 &&
        !g_Status.relics[RELIC_LEAP_STONE] &&
        !g_Status.relics[RELIC_GRAVITY_BOOTS] &&
        !g_Status.relics[RELIC_SOUL_OF_BAT]) {
        StandOnBoat(docks, true);
    }
}

// Before OpenForWhoIsInside of nz1/e_gear_puzzle.c, whoever left the secret
// area of the Clock Tower went into the rock below the door, on either side.
// Bring back who saved there.
static void LeaveClockRock(void) {
    // the ground, and where the player stands on it
    const s32 ground = 160, onGround = 135;

    if (g_StageId != STAGE_NZ1) {
        return;
    }
    if (g_Tilemap.left == 49 && g_Tilemap.top == 14 && s_File.y >= ground) {
        s_File.y = onGround;
    }
    // the same height in the other room, that starts three screens above
    if (g_Tilemap.left == 50 && g_Tilemap.top == 11 && s_File.x < 16 &&
        s_File.y >= ground + 0x300) {
        s_File.y = onGround + 0x300;
    }
}

// The stage of a boss only knows how to start the fight. Once it is over, go
// back to the same room of the castle, as the game does with who returns there.
static void LeaveBossStage(void) {
    const s32 talk = g_StageId == STAGE_BO2   ? RICHTER_CS_AFTER_M_AND_W
                     : g_StageId == STAGE_BO5 ? MET_MARIA_AFTER_HIPPOGRYPH
                                              : 0;
    const RoomBossTeleport* boss;
    s32 castle;

    if (g_StageId == STAGE_BO6 && g_CastleFlags[SHAFT_ORB_DEFEATED]) {
        // The talk that ends the fight with Richter only plays once, and
        // without it he would fight forever. Go on to the next one, where the
        // player is after the castle turns over.
        g_StageId = STAGE_TOP;
        g_Tilemap.left = 30;
        g_Tilemap.top = 5;
        s_File.x = 896;
        s_File.y = 951;
        s_File.data.room.count = 0;
        return;
    }
    for (boss = g_RoomBossTeleports; boss->x != 0x80; boss++) {
        castle = boss->stageId & STAGE_INVERTEDCASTLE_FLAG;
        if ((D_800A245C[boss->unk10].stageId ^ castle) != g_StageId ||
            boss->eventId >= NUM_TIMEATTACK_EVENTS ||
            boss->eventId == TIMEATTACK_EVENT_SAVE_RICHTER ||
            !g_Settings.timeAttackRecords[boss->eventId]) {
            continue;
        }
        if (talk && !g_CastleFlags[talk] &&
            g_PlayableCharacter == PLAYER_ALUCARD) {
            // Saved before there was a wait for the talk that comes after the
            // victory. It is only there, and the shop has more to sell once it
            // is over: do that fight again.
            g_Settings.timeAttackRecords[boss->eventId] = 0;
            return;
        }
        g_StageId = boss->stageId;
        s_File.data.room.count = 0; // they are of the other stage
        return;
    }
}

// Whoever left one of those rooms without the talk has no other way to it: give
// what it does for the shop, see the end of EntityCutscene of BO2 and BO5
static void RestoreTalks(void) {
    const s32* records = g_Settings.timeAttackRecords;

    if (g_PlayableCharacter != PLAYER_ALUCARD) {
        return;
    }
    if (records[TIMEATTACK_EVENT_MINOTAUR_WEREWOLF_DEFEAT] &&
        g_StageId != STAGE_BO2) {
        // it is also too late for what Maria says before that
        g_CastleFlags[RICHTER_CS_AFTER_M_AND_W] = 1;
        g_CastleFlags[MET_MARIA_AFTER_HIPPOGRYPH] = 1;
        g_CastleFlags[MET_MARIA_IN_NZ0] = 1;
    }
    if (records[TIMEATTACK_EVENT_HYPPOGRYPH_DEFEAT] && g_StageId != STAGE_BO5) {
        g_CastleFlags[MET_MARIA_AFTER_HIPPOGRYPH] = 1;
    }
}

static void Load(void) {
    FILE* f;
    bool ok;

    f = fopen(QUICKSAVE_PATH, "rb");
    if (!f) {
        DebugMenu_Notify("No save state yet (F5 saves)");
        return;
    }
    ok = fread(&s_File, sizeof(s_File), 1, f) == 1 &&
         s_File.magic == QUICKSAVE_MAGIC && s_File.size == sizeof(s_File);
    fclose(f);
    if (!ok || ApplySaveData(&s_File.data.save) < 0) {
        WARNF("quicksave: '%s' is not usable", QUICKSAVE_PATH);
        if (ok && !PcHasStage(s_File.data.save.info.stage)) {
            DebugMenu_Notify("This save is from an area of the Saturn, which "
                             "this version does not have");
            return;
        }
        DebugMenu_Notify("ERROR: the save state is not valid");
        return;
    }
    if (Exclusivos_ApplySpot(&s_File.data.save, &s_File.x, &s_File.y)) {
        s_File.data.room.magic = ROOM_ENTITIES_MAGIC;
    }
    INFOF("quicksave: back to stage %X room %d,%d at %d,%d", g_StageId,
          g_Tilemap.left, g_Tilemap.top, s_File.x, s_File.y);
    RestartShaft();
    LeaveRiver();
    LeaveClockRock();
    LeaveBossStage();
    RestoreTalks();
    s_WaitVessel = 0;
    s_RestoreEntities = true;
    GoTo(g_StageId, g_Tilemap.left, g_Tilemap.top, s_File.x, s_File.y,
         s_File.facingLeft);
    g_QuickSaveLoads++;
    DebugMenu_Notify("Save state loaded");
}

void QuickSave_OnFrame(void) {
    WaitForVessel();
    if (s_WantSave) {
        if (g_GameState == Game_Play && IsFightOver()) {
            s_WantSave = 0;
            DebugMenu_Notify("Cannot save yet: wait for the scene");
        } else if (CanSave()) {
            s_WantSave = 0;
            Save();
        } else if (s_WaitVessel) {
            // again in every frame, so that it stays until it is saved
            DebugMenu_Notify("Not saved yet: it saves by itself when the scene "
                             "ends");
        } else if (!--s_WantSave) {
            DebugMenu_Notify("Cannot save here");
        }
    }
    if (s_WantLoad) {
        if (CanLoad()) {
            s_WantLoad = 0;
            Load();
        } else if (!--s_WantLoad) {
            DebugMenu_Notify("Cannot load here");
        }
    }
}
