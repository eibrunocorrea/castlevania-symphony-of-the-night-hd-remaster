// SPDX-License-Identifier: AGPL-3.0-or-later
#include "spawn_point.h"

#include <string.h>

extern u32 CheckAndDoLevelUp(void);
void PlaySfx(s16 sfxId);
extern bool g_TraceMute;

struct SpawnPoint {
    s16 stageId;
    u8 roomIndex;
    s16 x;
    s16 y;
    const char* name;
};

static const struct SpawnPoint s_SpawnPoints[] = {
    {STAGE_NP3, 1, 192, 870, "np3-stage15-door"},
    {STAGE_RNO3, 1, 96, 104, "reverse-trapdoor-underground"},
    {STAGE_NO0, 0, 1440, 688, "marble-soul"},
    {STAGE_NO0, 31, 100, 132, "save-room"},
    {STAGE_NO4, 5, 176, 396, "caverns-soul"},
    {STAGE_RNO0, 0, 64, 132, "reverse-marble-soul"},
    {STAGE_RNO4, 5, 208, 132, "reverse-caverns-soul"},
};

enum SpawnPointStep {
    SpawnPoint_Off,
    SpawnPoint_PickRoom,
    SpawnPoint_PlacePlayer,
    SpawnPoint_ClearLoadState,
};

static enum SpawnPointStep s_Step = SpawnPoint_Off;
static const struct SpawnPoint* s_Spawn = NULL;
static void (*s_InitRoomEntities)(s32 layoutId) = NULL;
static struct SpawnPoint s_Exact = {.name = ""};
static s32 s_ExactLeft, s_ExactTop;
static bool s_ExactFacingLeft;

static const struct SpawnPoint* FindSpawnPoint(const char* name) {
    s32 i;

    if (name == NULL) {
        return NULL;
    }
    for (i = 0; i < LEN(s_SpawnPoints); i++) {
        if (!strcmp(name, s_SpawnPoints[i].name)) {
            return &s_SpawnPoints[i];
        }
    }
    return NULL;
}

int SpawnPoint_StageForName(const char* name) {
    const struct SpawnPoint* spawn = FindSpawnPoint(name);
    return spawn == NULL ? -1 : spawn->stageId;
}

void SpawnPoint_Init(const struct InitGameParams* params) {
    s_Step = SpawnPoint_Off;
    s_Spawn = FindSpawnPoint(params->spawnPoint);
    if (s_Spawn != NULL) {
        s_Step = SpawnPoint_PickRoom;
    }
}

void SpawnPoint_Cancel(void) {
    s_Step = SpawnPoint_Off;
    s_Spawn = NULL;
}

void SpawnPoint_SetExact(
    s32 stageId, s32 left, s32 top, s32 x, s32 y, bool facingLeft) {
    s_Exact.stageId = stageId;
    s_Exact.x = x;
    s_Exact.y = y;
    s_ExactLeft = left;
    s_ExactTop = top;
    s_ExactFacingLeft = facingLeft;
    s_Spawn = &s_Exact;
    s_Step = SpawnPoint_PickRoom;
}

void SpawnPoint_OnFrame(void) {
    const RoomHeader* room;

    if (s_Step == SpawnPoint_ClearLoadState) {
        if (g_GameEngineStep == Engine_Normal) {
            D_8003C730 = 0;
            s_Step = SpawnPoint_Off;
        }
        return;
    }
    if (s_Step != SpawnPoint_PickRoom) {
        return;
    }
    if (g_GameState != Game_Play || g_GameStep < Play_Init) {
        return;
    }
    if (g_StageId != s_Spawn->stageId || g_api.o.rooms == NULL) {
        ERRORF("spawn point does not match the loaded stage %02X", g_StageId);
        s_Step = SpawnPoint_Off;
        return;
    }
    if (g_StageId & STAGE_INVERTEDCASTLE_FLAG) {
        CheckAndDoLevelUp();
    }
    if (s_Spawn == &s_Exact) {
        g_Tilemap.left = s_ExactLeft;
        g_Tilemap.top = s_ExactTop;
    } else {
        room = &g_api.o.rooms[s_Spawn->roomIndex];
        g_Tilemap.left = room->left;
        g_Tilemap.top = room->top;
    }
    D_8003C730 = 1;
    s_Step = SpawnPoint_PlacePlayer;
}

static void SpawnPoint_PlacePlayerNow(void) {
    s32 x, y;

    if (s_Step != SpawnPoint_PlacePlayer) {
        return;
    }
    s_Step = SpawnPoint_ClearLoadState;

    x = s_Spawn->x;
    y = s_Spawn->y;

    g_PlayerX = x;
    g_PlayerY = y;
    PLAYER.posX.i.hi = (u8)x;
    PLAYER.posY.i.hi = (u8)y;
    PLAYER.facingLeft = s_Spawn == &s_Exact ? s_ExactFacingLeft
                                            : PLAYER.posX.i.hi >= 0x80;

    D_8009791C.x = g_Tilemap.left + (g_PlayerX >> 8);
    D_8009791C.y = g_Tilemap.top + (g_PlayerY >> 8);
    g_Tilemap.scrollX.i.hi = (D_8009791C.x - g_Tilemap.left) << 8;
    g_Tilemap.scrollY.i.hi = (D_8009791C.y - g_Tilemap.top) << 8;
    g_PrevScrollX = g_Tilemap.scrollX.i.hi;
    g_PrevScrollY = g_Tilemap.scrollY.i.hi;
    // The game keeps quiet after loading a save, as it expects to be in a save
    // room, where there is no music. Has to be before the entities of the room,
    // as a cutscene may ask for silence.
    if (s_Spawn == &s_Exact && !g_TraceMute &&
        !(D_8003C708.flags & (FLAG_UNK_20 | FLAG_UNK_40))) {
        PlaySfx(currentMusicId);
    }
    if (D_8003C708.flags & FLAG_UNK_20) {
        // The room of a save point. A pending load is for who has just left the
        // coffin, that would be already spent: no saving and no healing until
        // leaving the room. So is standing right at the middle of the one of
        // the Nightmare, which is where the player wakes up.
        D_8003C730 = 0;
        if (g_StageId == STAGE_NO4 && PLAYER.posX.i.hi == 0x80) {
            PLAYER.posX.i.hi--;
        }
    }
    if (g_StageId == STAGE_LIB && g_Tilemap.left == 49 && g_Tilemap.top == 20 &&
        g_PlayerY < 0x100 && g_CastleFlags[MET_LIBRARIAN]) {
        // The shop only opens for who comes in through the door, that also
        // keeps the camera in the upper half, or with a library card, that
        // leaves the player in the middle of the room
        D_8003C730 = 2;
        g_Tilemap.height = 0x100;
    }
}

static void SpawnPoint_InitRoomEntities(s32 layoutId) {
    SpawnPoint_PlacePlayerNow();
    s_InitRoomEntities(layoutId);
    QuickSave_OnRoomEntities(layoutId);
}

void SpawnPoint_HookOverlay(Overlay* o) {
    if (s_Step == SpawnPoint_Off || o->InitRoomEntities == NULL) {
        return;
    }
    s_InitRoomEntities = o->InitRoomEntities;
    o->InitRoomEntities = SpawnPoint_InitRoomEntities;
}
