// SPDX-License-Identifier: AGPL-3.0-or-later
// Save state: F5 keeps the current progress and the exact spot in the room,
// F9 goes back to it. It is built on what the retail game does around an
// attract demo, which stores the run with StoreSaveData and later resumes it
// with ApplySaveData, so the room itself starts over: enemies and bosses are
// back, while map, items, castle flags and time are the saved ones.
#include <game.h>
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

void StoreSaveData(SaveData* save, s32 block, s32 cardIcon);
s32 ApplySaveData(SaveData* save);
s32 FindBossTeleport(u32 chunkX, u32 chunkY);
void func_800E4970(void);

static QuickSaveFile s_File;
// A request made while a room is loading or the menu is open waits this many
// frames for the game to be back in control
#define PATIENCE 300
static s32 s_WantSave, s_WantLoad;
static bool s_RestoreEntities;
extern PfnEntityUpdate* PfnEntityUpdates;
extern LayoutEntity** g_pStObjLayoutHorizontal;

void QuickSave_RequestSave(void) { s_WantSave = PATIENCE; }
void QuickSave_RequestLoad(void) { s_WantLoad = PATIENCE; }

static bool IsPlaying(void) {
    return g_GameState == Game_Play && g_GameStep == Play_Default &&
           g_GameEngineStep == Engine_Normal && g_DemoMode == Demo_None;
}

static bool CanSave(void) {
    // in some rooms, like the ones of the Nightmare, the game always goes to
    // another stage instead of loading them
    return IsPlaying() && !g_CutsceneHasControl && g_Status.hp > 0 &&
           g_StageId != STAGE_ST0 &&
           !FindBossTeleport(g_Tilemap.left, g_Tilemap.top);
}

static bool CanLoad(void) {
    return IsPlaying() || g_GameState == Game_Title ||
           g_GameState == Game_MainMenu;
}

static Entity* GetLayoutSlot(const LayoutEntity* obj) {
    return &g_Entities[STAGE_ENTITY_START + (obj->entityRoomIndex & 0xFF)];
}

static void StoreRoomEntities(RoomEntities* dst) {
    const RoomHeader* room;
    const LayoutEntity* obj;
    const Entity* e;
    s32 i;

    dst->magic = ROOM_ENTITIES_MAGIC;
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
    s_RestoreEntities = true;
    GoTo(g_StageId, g_Tilemap.left, g_Tilemap.top, s_File.x, s_File.y,
         s_File.facingLeft);
    DebugMenu_Notify("Save state loaded");
}

void QuickSave_OnFrame(void) {
    if (s_WantSave) {
        if (CanSave()) {
            s_WantSave = 0;
            Save();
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
