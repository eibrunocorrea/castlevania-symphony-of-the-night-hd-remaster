// SPDX-License-Identifier: AGPL-3.0-or-later
// The port's side of the comparison with the original game, which runs in an
// emulator driven by a script:
//   SOTN_TRACE=dir            for every room of the list, write to dir what the
//                             game holds at the end of each frame
//   SOTN_TRACE_ROOMS=a.txt    the list, one per line as "stage left top x y
//                             name", with x and y inside the room. With "demo"
//                             as the name, stage is instead the number of one
//                             of the plays the disc has for the title screen
//   SOTN_TRACE_SAV=base.sav   the progress every room starts from. When the
//                             file does not exist, it is written and the game
//                             quits
//   SOTN_TRACE_FRAMES=200     how many frames to stay in each
//   SOTN_TRACE_VRAM=20,100    frames that also keep the whole VRAM
//   SOTN_TRACE_KEYS=40-60:8000  buttons to hold (hex), in frames of the room
// Those three only count the frames in which the game runs (Engine_Normal): the
// PS1 takes longer to load the next room. g_Timer and the number that MainGame
// draws every frame wait for it too, except in the plays of the disc, which
// count on them.
// The random numbers and the timers start over in every room, as the game does
// for its attract demos. A frame is everything up to the wait for the vertical
// blank: the drawing it has just built is not on the VRAM yet.
// Needs zlib, so only in the test build, like compare.c.
#include <game.h>

bool g_TraceMute; // the room music would only get in the way

#ifndef PSYZ_SHADOW_1X
void Trace_OnFrame(void) {}
#else
#include <psyz/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pc.h"

void StoreSaveData(SaveData* save, s32 block, s32 cardIcon);
s32 ApplySaveData(SaveData* save);
extern Lba g_StagesLba[];

#define TRACE_MAGIC 0x31435254 // TRC1
#define HEADER_LEN 64
#define ENTITY_SIZE 0xBC
#define PRIM_SIZE 0x34
#define PLAYER_SIZE 0x3D0

// everything with the offsets and sizes of the PS1; a pointer to an entity or
// a primitive is its index + 1, any other pointer is just 1
typedef struct {
    s32 header[HEADER_LEN];
    u8 player[PLAYER_SIZE];
    u8 status[0x334];
    u8 castleFlags[0x300];
    s32 layers[1 + MAX_BG_LAYER_COUNT][8];
    u8 graphics[0x94];
    u8 entities[TOTAL_ENTITY_COUNT][ENTITY_SIZE];
    u8 prims[MAX_PRIM_COUNT][PRIM_SIZE];
} TraceFrame;

static enum { TRACE_UNSET, TRACE_OFF, TRACE_IDLE, TRACE_LOAD, TRACE_RUN } state;
static union {
    SaveData save;
    u8 block[0x2000];
} sav;
static FILE* rooms;
static gzFile out;
static int frames = 200, since, played, idle, count;
static bool demo;
static TraceFrame now, last, delta;

static unsigned PreviousRand(unsigned state) {
    return (state - 12345) * 0xEEB9EB65;
}

static unsigned RandState(void) {
    // the generator only shows 15 bits of its state at a time: get four
    // numbers, find what gives them and put it back
    unsigned r[4], s, t, i, low;

    for (i = 0; i < 4; i++) {
        r[i] = rand();
    }
    for (low = 0; low < 0x10000; low++) {
        s = t = (r[0] << 16) | low;
        for (i = 1; i < 4; i++) {
            t = t * 0x41C64E6D + 12345;
            if (((t >> 16) & 0x7FFF) != r[i]) {
                break;
            }
        }
        if (i == 4) {
            s = PreviousRand(s); // the state before the first one
            srand(s);
            return s & 0x7FFFFFFF;
        }
    }
    return -1;
}

static int EntityIndex(const Entity* e) {
    return !e ? 0
           : e >= g_Entities && e < g_Entities + TOTAL_ENTITY_COUNT
               ? e - g_Entities + 1
               : -1;
}

static void Put32(u8* dst, s32 v) { memcpy(dst, &v, 4); }

static void Snapshot(void) {
    int i, n;
    Entity* e;
    Primitive* p;
    u8* d;
    s32* h = now.header;

    memset(&now, 0, sizeof(now));
    h[0] = TRACE_MAGIC;
    h[1] = since;
    h[3] = RandState();
    h[4] = g_randomNext;
    h[5] = g_Timer;
    h[6] = g_GameTimer;
    h[7] = g_GameState;
    h[8] = g_GameStep;
    h[9] = g_GameEngineStep;
    h[10] = g_StageId;
    h[11] = g_Tilemap.left;
    h[12] = g_Tilemap.top;
    h[13] = g_Tilemap.right;
    h[14] = g_Tilemap.bottom;
    h[15] = g_Tilemap.x;
    h[16] = g_Tilemap.y;
    h[17] = g_Tilemap.width;
    h[18] = g_Tilemap.height;
    h[19] = g_PlayerX;
    h[20] = g_PlayerY;
    h[21] = g_CutsceneHasControl;
    h[22] = g_IsUsingCd;
    h[23] = D_80097C98;
    h[24] = D_8003C730;
    h[25] = g_CurrentBuffer->draw.isbg | g_CurrentBuffer->draw.r0 << 8 |
            g_CurrentBuffer->draw.g0 << 16 | g_CurrentBuffer->draw.b0 << 24;
    h[26] = g_CurrentBuffer->draw.clip.x;
    h[27] = g_CurrentBuffer->draw.clip.y;
    h[28] = g_CurrentBuffer->disp.disp.x;
    h[29] = g_CurrentBuffer->disp.disp.y;
    h[30] = g_MenuStep;
    h[31] = currentMusicId;
    h[32] = g_pads[0].pressed;
    h[33] = D_8003C708.flags;
    h[34] = played;

    // up to the function pointer, and from the damage palette on
    memcpy(now.player, &g_Player, 0x370);
    memcpy(now.player + 0x390, &g_Player.damagePalette, 0x40);
    Exclusivos_StoreStatus((PlayerStatusRetail*)now.status);
    memcpy(now.castleFlags, g_CastleFlags, sizeof(now.castleFlags));
    memcpy(now.graphics, &g_unkGraphicsStruct, sizeof(now.graphics));
    now.layers[0][0] = g_Tilemap.scrollX.val;
    now.layers[0][1] = g_Tilemap.scrollY.val;
    now.layers[0][2] = g_Tilemap.order;
    now.layers[0][3] = g_Tilemap.flags;
    now.layers[0][4] = g_Tilemap.hSize;
    now.layers[0][5] = g_Tilemap.vSize;
    now.layers[0][6] = g_Tilemap.hideTimer;
    for (i = 0; i < MAX_BG_LAYER_COUNT; i++) {
        now.layers[1 + i][0] = g_BgLayers[i].scrollX.val;
        now.layers[1 + i][1] = g_BgLayers[i].scrollY.val;
        now.layers[1 + i][2] = g_BgLayers[i].order;
        now.layers[1 + i][3] = g_BgLayers[i].flags;
        now.layers[1 + i][4] = g_BgLayers[i].w;
        now.layers[1 + i][5] = g_BgLayers[i].h;
        now.layers[1 + i][6] = g_BgLayers[i].hideTimer;
        now.layers[1 + i][7] = g_BgLayers[i].scrollKind;
    }
    for (i = 0; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        d = now.entities[i];
        memcpy(d, e, 0x28);
        Put32(d + 0x28, e->pfnUpdate != NULL);
        n = (u8*)&e->anim - (u8*)&e->step;
        memcpy(d + 0x2C, &e->step, MIN(n, 0x20));
        Put32(d + 0x4C, e->anim != NULL);
        memcpy(d + 0x50, &e->pose, 0xC);
        Put32(d + 0x5C, EntityIndex(e->parent));
        Put32(d + 0x60, EntityIndex(e->nextPart));
        memcpy(d + 0x64, &e->primIndex, 0x18);
        memcpy(d + 0x7C, &e->ext, 0x3C);
        Put32(d + 0xB8, EntityIndex(e->unkB8));
    }
    for (i = 0; i < MAX_PRIM_COUNT; i++) {
        p = &g_PrimBuf[i];
        d = now.prims[i];
        Put32(d, p->next ? p->next - g_PrimBuf + 1 : 0);
        memcpy(d + 4, &p->r0, 0x30);
    }
}

static bool Listed(const char* s, int at) {
    int n, len;

    while (s && sscanf(s, "%d%n", &n, &len) == 1) {
        if (n == at) {
            return true;
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
    return false;
}

static void HoldKeys(void) {
    const char* s = getenv("SOTN_TRACE_KEYS");
    char pad[4] = {0, 0x41, 0, 0};
    int from, to, len;
    u32 buttons, held = 0;

    while (s && sscanf(s, "%d-%d:%x%n", &from, &to, &buttons, &len) == 3) {
        if (state == TRACE_RUN && played >= from && played <= to) {
            held |= buttons;
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
    pad[2] = ~(held >> 8);
    pad[3] = ~held;
    Psyz_PadsSet(0, pad, sizeof(pad));
}

static void WriteFrame(bool advanced) {
    static u16 vram[1024 * 512];
    RECT rect = {0, 0, 1024, 512};
    u32 *a = (u32*)&now, *b = (u32*)&last, *d = (u32*)&delta;
    size_t i;

    Snapshot();
    now.header[2] = advanced && Listed(getenv("SOTN_TRACE_VRAM"), played);
    // little changes from one frame to the next
    for (i = 0; i < sizeof(now) / 4; i++) {
        d[i] = a[i] ^ b[i];
    }
    gzwrite(out, &delta, sizeof(delta));
    last = now;
    if (now.header[2]) {
        StoreImage(&rect, (u_long*)vram);
        DrawSync(0);
        gzwrite(out, vram, sizeof(vram));
    }
}

static void NextRoom(void) {
    static s32 port, slot;
    char name[64], path[600];
    int stage, left, top, x, y, i;
    bool bossDefeated;

    if (fscanf(rooms, "%x %d %d %d %d %63s", &stage, &left, &top, &x, &y,
               name) != 6) {
        printf("trace: finished, %d rooms\n", count);
        fflush(NULL);
        _Exit(0);
    }
    snprintf(path, sizeof(path), "%s/%02X_%d_%d_%d_%d.trc",
             getenv("SOTN_TRACE"), stage, left, top, x, y);
    printf("trace: %d %s\n", ++count, path);
    fflush(stdout);
    out = gzopen(path, "wb1");
    if (!out) {
        ERRORF("cannot write '%s'", path);
        exit(1);
    }
    memset(&last, 0, sizeof(last));
    // the memory card and the slot of the last save, which the coffin of the
    // next save room goes by
    if (count == 1) {
        port = D_80097924;
        slot = D_8006C378;
    }
    D_80097924 = port;
    D_8006C378 = slot;
    if (ApplySaveData(&sav.save) < 0) {
        ERRORF("the save is not usable");
        exit(1);
    }
    demo = !strcmp(name, "demo");
    // see Tour in testmode.c
    bossDefeated = !demo &&
                   strncmp(g_StagesLba[stage].ovlName, "BO", 2) &&
                   strncmp(g_StagesLba[stage].ovlName, "RBO", 3);
    for (i = 0; i < NUM_TIMEATTACK_EVENTS; i++) {
        g_Settings.timeAttackRecords[i] = bossDefeated;
    }
    if (demo) {
        // what the title screen leads to, see HandlePlay
        D_8003C730 = 0;
        D_80097C98 = 0x80000000 | stage;
        g_GameState = Game_Play; // the play before may end on the Game Over
        g_GameStep = Play_PrepareNextStage;
    } else {
        QuickSave_Teleport(stage, left, top, x, y);
    }
    since = played = 0;
    state = TRACE_LOAD;
}

static void Init(void) {
    const char* s = getenv("SOTN_TRACE_SAV");
    FILE* f;

    state = TRACE_OFF;
    if (!getenv("SOTN_TRACE") || !s) {
        return;
    }
    state = TRACE_IDLE;
    g_TraceMute = true;
    f = fopen(s, "rb");
    if (f) {
        fread(&sav, sizeof(sav), 1, f);
        fclose(f);
        rooms = fopen(getenv("SOTN_TRACE_ROOMS"), "r");
        if (!rooms) {
            ERRORF("no list of rooms");
            exit(1);
        }
    }
    if (getenv("SOTN_TRACE_FRAMES")) {
        frames = atoi(getenv("SOTN_TRACE_FRAMES"));
    }
}

void Trace_OnFrame(void) {
    bool playing = g_GameState == Game_Play && g_GameStep == Play_Default;
    bool running;
    FILE* f;

    switch (state) {
    case TRACE_UNSET:
        Init();
        break;
    case TRACE_OFF:
        return;
    case TRACE_IDLE:
        idle = playing && !g_IsUsingCd ? idle + 1 : 0;
        if (idle < 60) {
            break;
        }
        if (!rooms) {
            StoreSaveData(&sav.save, 0, 0);
            f = fopen(getenv("SOTN_TRACE_SAV"), "wb");
            fwrite(&sav, sizeof(sav), 1, f);
            fclose(f);
            printf("trace: save written\n");
            fflush(NULL);
            _Exit(0);
        }
        NextRoom();
        break;
    case TRACE_LOAD:
        if (!playing) {
            break;
        }
        srand(1);
        g_randomNext = 0x4D2;
        g_Timer = 0;
        g_GameTimer = 0;
        state = TRACE_RUN;
        WriteFrame(true);
        break;
    case TRACE_RUN:
        since++;
        running = g_GameEngineStep == Engine_Normal;
        played += running;
        WriteFrame(running);
        if (g_GameEngineStep == Engine_3 && !demo) {
            g_Timer--;
            srand(PreviousRand(now.header[3]));
        }
        if (played >= frames || since >= frames * 2 || !playing) {
            gzclose(out);
            NextRoom();
        }
        break;
    }
    HoldKeys();
}
#endif
