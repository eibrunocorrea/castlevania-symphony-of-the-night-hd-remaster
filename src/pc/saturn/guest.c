// SPDX-License-Identifier: AGPL-3.0-or-later
#include "guest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STACK_TOP 0x06003F00u
// Entry points for what belongs to the player on the Saturn. Nothing else
// lives there: 0.BIN starts at 0x06004080.
#define PLAYER_STUB 0x06002000u
#define MAX_SPRITES 640

static SatSprite s_Sprites[MAX_SPRITES];
static int s_SpriteCount;
static uint32_t s_Object;
static int32_t s_ObjectX, s_ObjectY;
static const SatFunction* s_Functions;
static int s_FunctionCount;

static long LoadFile(const char* disc, const char* name, uint32_t address) {
    char path[512];
    FILE* f;
    long size;

    snprintf(path, sizeof(path), "%s/%s", disc, name);
    f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "saturn: '%s' is missing\n", path);
        return -1;
    }
    size = (long)fread(Sh2_Ptr(address), 1, 0x80000, f);
    fclose(f);
    return size;
}

static void PutBe16(uint8_t* p, uint32_t v) {
    p[0] = v >> 8;
    p[1] = v;
}

static void HookNothing(void) { g_Sh2.r[0] = 0; }

static void Copy(uint32_t dst, uint32_t src, uint32_t size) {
    while (size--) {
        Sh2_Write8(dst++, Sh2_Read8(src++));
    }
}
static void HookCopyWords(void) {
    Copy(g_Sh2.r[4], g_Sh2.r[5], g_Sh2.r[6] * 2);
    g_Sh2.r[0] = 0;
}
static void HookCopyBytes(void) {
    Copy(g_Sh2.r[4], g_Sh2.r[5], g_Sh2.r[6]);
    g_Sh2.r[0] = 0;
}

// about to draw an object: the same place that it works out for its pieces
static void HookObject(void) {
    uint32_t o = g_Sh2.r[4];

    s_Object = o;
    s_ObjectX = Sh2_Read32(o + 0x14) + (Sh2_Read16(o + 0x10) << 16) -
                (Sh2_Read32(Sh2_Read32(0x0600B788)) << 16);
    s_ObjectY = Sh2_Read32(o + 0x18) + (Sh2_Read16(o + 0x12) << 16) -
                (Sh2_Read32(Sh2_Read32(0x0600B78C)) << 16);
}

// Same as SPR_2SetDrawPrty: what is past the last order goes in the last one,
// and what is before the first is never drawn. The game hands out priorities
// as 16 bits without a sign, so what goes below zero, like the bits that fly
// off the Human Face Tree, comes out in front.
static void HookSprite(void) {
    int32_t priority = g_Sh2.r[4];

    if (priority >= 0 && s_SpriteCount < MAX_SPRITES) {
        s_Sprites[s_SpriteCount].priority =
            priority < SAT_ORDERS ? priority : SAT_ORDERS - 1;
        s_Sprites[s_SpriteCount].object = s_Object;
        s_Sprites[s_SpriteCount].x = s_ObjectX;
        s_Sprites[s_SpriteCount].y = s_ObjectY;
        memcpy(s_Sprites[s_SpriteCount].command, Sh2_Ptr(g_Sh2.r[5]), 32);
        s_SpriteCount++;
    }
}

static void HookPlaySfx(void) { SatBridge_PlaySfx(g_Sh2.r[4]); }
static void HookPlaySfxVolPan(void) {
    SatBridge_PlaySfxVolPan(
        g_Sh2.r[4], (int32_t)g_Sh2.r[5], (int16_t)g_Sh2.r[6]);
    g_Sh2.r[0] = 0;
}

static void HookTimeAttack(void) {
    g_Sh2.r[0] = SatBridge_TimeAttack(g_Sh2.r[4], g_Sh2.r[5]);
}

static bool Call(uint32_t address) { return Sh2_Call(address, 0, 0, 0, 0); }

bool SatGuest_Boot(const char* disc, const char* stage, int stageId) {
    char name[32];
    int i;

    Sh2_Reset();
    g_Sh2.r[15] = STACK_TOP;
    if (LoadFile(disc, "0.BIN", 0x06004080) < 0 ||
        LoadFile(disc, "GAME.PRG", 0x06066000) < 0 ||
        LoadFile(disc, "ALUCARD.PRG", 0x060A5000) < 0) {
        return false;
    }
    Sh2_SetHook(0x06023394, HookCopyWords); // DMA_CpuMemCopy2
    Sh2_SetHook(0x0602354C, HookCopyBytes); // DMA_ScuMemCopy
    Sh2_SetHook(0x06023484, HookNothing);   // DMA_CpuResult
    Sh2_SetHook(0x0602371C, HookNothing);   // DMA_ScuResult
    Sh2_SetHook(0x060234F4, HookNothing);   // DMA_ScuInit
    Sh2_SetHook(0x06022E2C, HookSprite);    // SPR_2Cmd
    Sh2_SetWatch(0x0600B4C4, HookObject);
    Sh2_SetHook(0x06011278, HookPlaySfx);
    Sh2_SetHook(0x06011AA0, HookPlaySfxVolPan);
    Sh2_SetHook(0x0606F21C, HookTimeAttack);

    if (!Call(0x0601B1B4) ||     // entry points of GAME.PRG
        !Call(0x06007968) ||     // InitSpriteEngine
        !Call(0x0600B234) ||     // pools of sprites
        !Call(0x0600DACC)) {     // InitPrimBuf
        return false;
    }
    Sh2_Write32(SAT_CHARACTER, 0);
    Sh2_Write16(SAT_CURRENT_ROOM, stageId);
    for (i = 0; i < 17; i++) {
        // the last two are tables: the pictures and what goes with them
        if (i < 15) {
            Sh2_Write32(0x060A5000 + i * 4, PLAYER_STUB + i * 2);
            Sh2_SetHook(PLAYER_STUB + i * 2, HookNothing);
        }
    }
    if (!Call(0x0601AD14) || // entry points of the player
        !Call(0x06007CF8) || // ResetSpriteVram
        !Call(0x0600BE18)) { // AllocGameSprite
        return false;
    }
    // the pictures that all stages share, then the ones of the stage
    if (LoadFile(disc, "ALC_W.CHR", SH2_VDP1_RAM + Sh2_Read32(0x0605BEC4)) <
            0 ||
        !Call(0x0600C1A0) || !Call(0x0600C00C)) {
        return false;
    }
    snprintf(name, sizeof(name), "%s.PRG", stage);
    if (LoadFile(disc, name, 0x060DC000) < 0 || !Call(0x0601AC00)) {
        return false;
    }
    snprintf(name, sizeof(name), "%s.CHR", stage);
    if (LoadFile(disc, name, SH2_VDP1_RAM + Sh2_Read32(0x0605BEC4)) < 0 ||
        !Call(0x0600C114) || !Call(0x0600C2EC)) {
        return false;
    }

    s_Functions = SatFunctions_Get(stage, &s_FunctionCount);
    for (i = 0; i < s_FunctionCount; i++) {
        if (s_Functions[i].native) {
            Sh2_SetHook(s_Functions[i].address, s_Functions[i].native);
        }
    }
    s_SpriteCount = 0;
    return true;
}

uint32_t SatGuest_EntityUpdate(int entityId) {
    uint32_t entry;

    if (entityId < 1 || entityId > 0x7F) {
        return 0;
    }
    entry = Sh2_Read32(Sh2_Read32(SAT_ENTITY_ENTRIES) + (entityId - 1) * 4);
    return entry ? Sh2_Read32(entry + 4) : 0;
}

bool SatGuest_UpdateEntity(int slot) {
    uint32_t e = SAT_ENTITY(slot);

    Sh2_Write32(SAT_CURRENT_ENTITY, e);
    return Sh2_Call(Sh2_Read32(e + SE_UPDATE), e, 0, 0, 0);
}

void SatGuest_DestroyEntity(int slot) {
    Sh2_Call(0x0600FFB8, SAT_ENTITY(slot), 0, 0, 0);
}

// Sprites that are out of the screen are left out: what is compared with its
// last column, 319, is in the middle of the code of the two ways to draw them.
#define CAMERA_X 0x0605CD5Cu
static void SetScreen(int more) {
    Sh2_Write32(CAMERA_X, Sh2_Read32(CAMERA_X) - more);
    Sh2_Write16(0x0600BA1C, 319 + (more > 0 ? more * 2 : 0));
    Sh2_Write16(0x0600BCCC, 319 + (more > 0 ? more * 2 : 0));
}

static void MoveLeft(SatSprite* s, int dots) {
    int i;

    s->x -= dots << 16;
    for (i = 12; i < 28; i += 4) {
        PutBe16(&s->command[i], (s->command[i] << 8 | s->command[i + 1]) - dots);
    }
}

int SatGuest_BuildSprites(int more) {
    uint8_t* shade;
    uint32_t base;
    int i, sprites;

    s_SpriteCount = 0;
    s_Object = 0;
    SetScreen(more);
    Call(0x0600BD68); // sprites
    SetScreen(-more);
    s_Object = 0;
    sprites = s_SpriteCount;
    for (i = 0; more && i < sprites; i++) {
        MoveLeft(&s_Sprites[i], more);
    }
    Call(0x0600DE38); // primitives
    // Sprites point to their shading by address, primitives by number. Make it
    // a number for both.
    Sh2_Call(0x06022768, 0, 0, 0, 0);
    base = g_Sh2.r[0];
    for (i = 0; i < sprites; i++) {
        shade = &s_Sprites[i].command[28];
        PutBe16(shade, (shade[0] << 8 | shade[1]) - base);
    }
    return s_SpriteCount;
}

const SatSprite* SatGuest_Sprites(void) { return s_Sprites; }
