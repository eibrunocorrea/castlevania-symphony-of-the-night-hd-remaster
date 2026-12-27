// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bridge.h"
#include "guest.h"
#include <items.h>
#include <stage.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psyz/gpu.h>
#include "../pc.h"
#include "st/satst.h"

extern PfnEntityUpdate* PfnEntityUpdates;
void DestroyEntity(Entity* self);

// The Saturn shows 320 dots where the PS1 shows 256
#define TO_SAT(x) ((s32)((s64)(x) * 5 / 4))
#define TO_PSX(x) ((s32)((s64)(x) * 4 / 5))

// tells an entity already known to the Saturn from one that was just created
#define KNOWN 0x5A70
// what fills, on the Saturn side, a slot taken by an entity of the game
#define TAKEN 0x3FF

#define SLOTS TOTAL_ENTITY_COUNT
#define FIRST STAGE_ENTITY_START
// flags that only concern the side that owns the entity
#define PRIVATE_FLAGS FLAG_HAS_PRIMS

static bool s_On;
static s32 s_PosX[SLOTS], s_PosY[SLOTS];
static u16 s_FlashClut[SLOTS];
static bool s_Flashing[SLOTS];
static u8 s_Collision[SAT_COLLISION_SIZE];
static int s_Sprites;

static u32 R16(u32 a) { return Sh2_Read16(a); }
static u32 R32(u32 a) { return Sh2_Read32(a); }
static s32 RS16(u32 a) { return (s16)Sh2_Read16(a); }

// kinds that both consoles have in common and that the game runs by itself
static bool IsNative(u32 entityId) {
    return entityId >= 2 && entityId <= 14 && entityId != 9;
}

static bool IsShell(const Entity* e) { return e->pfnUpdate == EntitySaturn; }

static u32 ToSatEntity(const Entity* e) {
    return e >= g_Entities && e < &g_Entities[SLOTS]
               ? SAT_ENTITY(e - g_Entities)
               : 0;
}
static Entity* FromSatEntity(u32 address) {
    return address >= SAT_ENTITIES && address < SAT_ENTITY(SLOTS)
               ? &g_Entities[(address - SAT_ENTITIES) / SAT_ENTITY_SIZE]
               : NULL;
}

// The Saturn has seven more things to hold in a hand, which the PS1 lacks, so
// what is worn starts further on. A drop that does not exist here becomes the
// closest thing that does.
static u16 ItemFromSaturn(u16 item) {
    enum { SAT_HAND_ITEMS = 176 };

    if (item < 0x80) {
        return item;
    }
    item -= 0x80;
    if (item >= SAT_HAND_ITEMS + NUM_BODY_ITEMS) {
        item = 0;
    } else if (item >= SAT_HAND_ITEMS) {
        item += NUM_HAND_ITEMS - SAT_HAND_ITEMS;
    } else if (item >= NUM_HAND_ITEMS) {
        INFOF("saturn: weapon %d does not exist here", item);
        return ITEMDROP_LARGE_HEART;
    }
    return item + 0x80;
}

// The function of the items that stay taken points to the list of them
static void LoadPrizeDrops(void) {
    u32 list = R32(SatGuest_EntityUpdate(E_PERSISTENT_ITEM_DROP) + 0xF0);
    int i;

    for (i = 0; i < SAT_PRIZE_DROPS; i++) {
        PrizeDrops[i] = ItemFromSaturn(R16(list + i * 2));
    }
}

// Hits look the enemy up by its number. The ones of these stages come after
// all the others.
static EnemyDef s_EnemyDefs[SAT_ENEMY_COUNT];
static EnemyDef* s_GameEnemyDefs;
#define GAME_ENEMY_COUNT 400

// The names on the disc are in Japanese, in the comments
static const char* EnemyName(int id) {
    switch (id) {
    case 400: // ガーゴイル
    case 415:
    case 416:
        return _S("Gargoyle");
    case 401: // カッパーアーマー
        return _S("Copper Armor");
    case 402: // イフリート
        return _S("Efreet");
    case 404: // スケルトン・リーダー
        return _S("Skeleton Leader");
    case 405: // ガーデナー
        return _S("Gardener");
    case 406: // 人面樹
        return _S("Human Face Tree");
    case 413: // ウォーターリーパー
        return _S("Water Leaper");
    case 414: // ヒトトリソウ
        return _S("Venus Man Trap");
    case 417: // スペクター
        return _S("Specter");
    case 418: // ウィル・オ・ウィスプ
        return _S("Will O' Wisp");
    case 420: // スケルトン・ブリーダー
        return _S("Skeleton Breeder");
    case 421: // スケルトン・ビースト
        return _S("Skeleton Beast");
    case 423: // ワイト
        return _S("Wight");
    case 424: // レイス
        return _S("Wraith");
    case 425: // スケルトン・ガーディアン
        return _S("Skeleton Guardian");
    default:
        return _S("Unknown");
    }
}

static void LoadEnemyDefs(void) {
    EnemyDef* e;
    u32 a;
    int i;

    if (!s_GameEnemyDefs) {
        s_GameEnemyDefs = g_api.enemyDefs;
    }
    memcpy(s_EnemyDefs, s_GameEnemyDefs, GAME_ENEMY_COUNT * sizeof(EnemyDef));
    for (i = GAME_ENEMY_COUNT; i < SAT_ENEMY_COUNT; i++) {
        e = &s_EnemyDefs[i];
        a = SAT_ENEMY_DEFS + i * 0x28;
        e->name = EnemyName(i);
        e->hitPoints = R16(a + 0x04);
        e->attack = R16(a + 0x06);
        e->attackElement = R16(a + 0x08);
        e->defense = R16(a + 0x0A);
        e->hitboxState = R16(a + 0x0C);
        e->weaknesses = R16(a + 0x0E);
        e->strengths = R16(a + 0x10);
        e->immunes = R16(a + 0x12);
        e->absorbs = R16(a + 0x14);
        e->level = R16(a + 0x16);
        e->exp = R16(a + 0x18);
        e->rareItemId = ItemFromSaturn(R16(a + 0x1A));
        e->uncommonItemId = ItemFromSaturn(R16(a + 0x1C));
        e->rareItemDropRate = R16(a + 0x1E);
        e->uncommonItemDropRate = R16(a + 0x20);
        e->hitboxWidth = Sh2_Read8(a + 0x22);
        e->hitboxHeight = Sh2_Read8(a + 0x23);
        e->flags = R32(a + 0x24);
    }
    g_api.enemyDefs = s_EnemyDefs;
}

// ---------------------------------------------------------------- the world

static void PushWorld(void) {
    u32 t = SAT_TILEMAP, g = SAT_GRAPHICS, p = SAT_ENTITY(0);
    u32 s = SAT_PLAYER_STATE;
    int i;

    Sh2_Write32(SAT_TIMER, g_Timer);
    Sh2_Write32(SAT_GAME_TIMER, g_GameTimer);

    Sh2_Write32(t + 0x00, TO_SAT(g_Tilemap.scrollX.val));
    Sh2_Write32(t + 0x04, g_Tilemap.scrollY.val);
    Sh2_Write32(t + 0x0C, g_Tilemap.hSize);
    Sh2_Write32(t + 0x10, g_Tilemap.vSize);
    Sh2_Write32(t + 0x18, g_Tilemap.left);
    Sh2_Write32(t + 0x1C, g_Tilemap.top);
    Sh2_Write32(t + 0x20, g_Tilemap.right);
    Sh2_Write32(t + 0x24, g_Tilemap.bottom);
    Sh2_Write32(t + 0x28, TO_SAT(g_Tilemap.x));
    Sh2_Write32(t + 0x2C, g_Tilemap.y);
    Sh2_Write32(t + 0x30, TO_SAT(g_Tilemap.width));
    Sh2_Write32(t + 0x34, g_Tilemap.height);

    Sh2_Write32(g + 0x04, g_unkGraphicsStruct.D_800973FC);
    Sh2_Write32(g + 0x08, g_unkGraphicsStruct.pauseEnemies);
    Sh2_Write32(g + 0x10, g_unkGraphicsStruct.g_zEntityCenter);
    for (i = 0; i < 8; i++) {
        Sh2_Write32(g + 0x30 + i * 4, g_unkGraphicsStruct.D_80097428[i]);
    }

    Sh2_Write32(p + SE_POS_X, TO_SAT(PLAYER.posX.val));
    Sh2_Write32(p + SE_POS_Y, PLAYER.posY.val);
    Sh2_Write32(p + SE_VEL_X, TO_SAT(PLAYER.velocityX));
    Sh2_Write32(p + SE_VEL_Y, PLAYER.velocityY);
    Sh2_Write16(p + SE_FACING_LEFT, PLAYER.facingLeft);
    Sh2_Write16(p + SE_STEP, PLAYER.step);
    Sh2_Write16(p + SE_STEP_S, PLAYER.step_s);
    Sh2_Write16(p + SE_HITBOX_STATE, PLAYER.hitboxState);
    Sh2_Write16(p + SE_HIT_POINTS, PLAYER.hitPoints);
    Sh2_Write8(p + SE_HITBOX_WIDTH, TO_SAT(PLAYER.hitboxWidth));
    Sh2_Write8(p + SE_HITBOX_HEIGHT, PLAYER.hitboxHeight);
    Sh2_Write16(p + SE_HITBOX_OFF_X, TO_SAT(PLAYER.hitboxOffX));
    Sh2_Write16(p + SE_HITBOX_OFF_Y, PLAYER.hitboxOffY);
    Sh2_Write16(p + SE_ENTITY_ID, 1);

    Sh2_Write32(s + 0x3EC, g_Player.vram_flag);
    Sh2_Write32(s + 0x3F0, g_Player.unk04);
    Sh2_Write32(s + 0x3F4, g_Player.unk08);
    Sh2_Write32(s + 0x3F8, g_Player.status);

    // whether candles hold anything
    Sh2_Write8(SAT_STATUS + RELIC_CUBE_OF_ZOE,
               g_Status.relics[RELIC_CUBE_OF_ZOE]);
}

// What an entity of the Saturn may have changed around it. Solid ones push the
// player away.
static void PullWorld(void) {
    u32 g = SAT_GRAPHICS, p = SAT_ENTITY(0), s = SAT_PLAYER_STATE;
    s32 dx = (s32)R32(p + SE_POS_X) - TO_SAT(PLAYER.posX.val);
    s32 dy = (s32)R32(p + SE_POS_Y) - PLAYER.posY.val;
    int i;

    if (dx || dy) {
        PLAYER.posX.val += TO_PSX(dx);
        PLAYER.posY.val += dy;
        g_unkGraphicsStruct.shoveX.val += TO_PSX(dx);
        g_unkGraphicsStruct.shoveY.val += dy;
        Sh2_Write32(p + SE_POS_X, TO_SAT(PLAYER.posX.val));
        Sh2_Write32(p + SE_POS_Y, PLAYER.posY.val);
    }
    g_Player.vram_flag = R32(s + 0x3EC);
    for (i = 0; i < 8; i++) {
        g_unkGraphicsStruct.D_80097428[i] = R32(g + 0x30 + i * 4);
    }
    memcpy(g_CastleFlags, Sh2_Ptr(SAT_CASTLE_FLAGS), sizeof(g_CastleFlags));
}

// The kinds of ground are numbered the same on both sides
static int CollisionTiles(void) {
    int count = g_Tilemap.hSize * 16 * g_Tilemap.vSize * 16;
    return g_Tilemap.fg && g_Tilemap.tileDef ? MIN(count, SAT_COLLISION_SIZE)
                                             : 0;
}

static void PushCollision(void) {
    int i, count = CollisionTiles();

    // in columns of 8 dots, 320 to a screen
    Sh2_Write16(SAT_LAYERS + 0x28, g_Tilemap.hSize * 40);
    for (i = 0; i < count; i++) {
        s_Collision[i] = g_Tilemap.tileDef->collision[g_Tilemap.fg[i]];
        Sh2_Write8(SAT_COLLISION + i, s_Collision[i]);
    }
}

// Walls that open or close. The tile is not what is drawn in these stages, so
// any one with the right collision does.
static void PullCollision(void) {
    int i, tile, count = CollisionTiles();
    u8 kind;

    for (i = 0; i < count; i++) {
        kind = Sh2_Read8(SAT_COLLISION + i);
        if (kind == s_Collision[i]) {
            continue;
        }
        for (tile = 0; tile < 0x1000; tile++) {
            if (g_Tilemap.tileDef->collision[tile] == kind) {
                g_Tilemap.fg[i] = tile;
                break;
            }
        }
        s_Collision[i] = kind;
    }
}

// ------------------------------------------------------------- the entities

static void PushEntity(int slot) {
    Entity* e = &g_Entities[slot];
    u32 a = SAT_ENTITY(slot);

    // the camera moves entities along on this side
    if (e->posX.val != s_PosX[slot]) {
        Sh2_Write32(
            a + SE_POS_X, R32(a + SE_POS_X) + TO_SAT(e->posX.val - s_PosX[slot]));
        s_PosX[slot] = e->posX.val;
    }
    if (e->posY.val != s_PosY[slot]) {
        Sh2_Write32(a + SE_POS_Y, R32(a + SE_POS_Y) + e->posY.val - s_PosY[slot]);
        s_PosY[slot] = e->posY.val;
    }
    Sh2_Write32(a + SE_FLAGS, (R32(a + SE_FLAGS) & PRIVATE_FLAGS) |
                                  (e->flags & ~PRIVATE_FLAGS));
    Sh2_Write16(a + SE_HIT_POINTS, e->hitPoints);
    Sh2_Write16(a + SE_HIT_PARAMS, e->hitParams);
    Sh2_Write8(a + SE_HIT_FLAGS, e->hitFlags);
    Sh2_Write8(a + SE_INVINCIBILITY, e->nFramesInvincibility);
    Sh2_Write16(a + SE_STUN_FRAMES, e->stunFrames);
    Sh2_Write32(a + SE_ATTACKER, ToSatEntity(e->unkB8));
}

static void PullEntity(int slot, bool isCurrent) {
    Entity* e = &g_Entities[slot];
    u32 a = SAT_ENTITY(slot);
    u32 flags = R32(a + SE_FLAGS) & ~PRIVATE_FLAGS;

    e->posX.val = s_PosX[slot] = TO_PSX((s32)R32(a + SE_POS_X));
    e->posY.val = s_PosY[slot] = R32(a + SE_POS_Y);
    e->velocityX = TO_PSX((s32)R32(a + SE_VEL_X));
    e->velocityY = R32(a + SE_VEL_Y);
    e->facingLeft = R16(a + SE_FACING_LEFT);
    e->step = R16(a + SE_STEP);
    e->step_s = R16(a + SE_STEP_S);
    e->params = R16(a + SE_PARAMS);
    e->entityRoomIndex = R16(a + SE_ROOM_INDEX);
    e->enemyId = R16(a + SE_ENEMY_ID);
    e->hitboxState = R16(a + SE_HITBOX_STATE);
    e->hitPoints = RS16(a + SE_HIT_POINTS);
    e->attack = RS16(a + SE_ATTACK);
    e->attackElement = R16(a + SE_ATTACK_ELEMENT);
    e->hitboxWidth = TO_PSX(Sh2_Read8(a + SE_HITBOX_WIDTH));
    e->hitboxHeight = Sh2_Read8(a + SE_HITBOX_HEIGHT);
    e->hitboxOffX = TO_PSX(RS16(a + SE_HITBOX_OFF_X));
    e->hitboxOffY = RS16(a + SE_HITBOX_OFF_Y);
    e->zPriority = R16(a + SE_PRIORITY);
    e->unk68 = R16(a + SE_UNK68);
    e->parent = FromSatEntity(R32(a + SE_PARENT));
    e->nextPart = FromSatEntity(R32(a + SE_NEXT_PART));
    if (isCurrent) {
        e->flags = flags;
        e->stunFrames = RS16(a + SE_STUN_FRAMES);
        e->nFramesInvincibility = Sh2_Read8(a + SE_INVINCIBILITY);
    } else {
        // the time left to flash was not told to the Saturn yet
        e->flags = (flags & ~0xF) | (e->flags & 0xF);
    }
}

static void TakeSlot(int slot, bool taken) {
    u32 a = SAT_ENTITY(slot);

    if (R16(a + SE_ENTITY_ID) != TAKEN && R16(a + SE_ENTITY_ID) != 0) {
        SatGuest_DestroyEntity(slot);
    }
    Sh2_Write16(a + SE_ENTITY_ID, taken ? TAKEN : 0);
}

// an entity that the room placed on this side starts on the other
static void Introduce(int slot) {
    Entity* e = &g_Entities[slot];
    u32 a = SAT_ENTITY(slot);

    SatGuest_DestroyEntity(slot);
    Sh2_Write16(a + SE_ENTITY_ID, e->entityId);
    Sh2_Write32(a + SE_UPDATE, SatGuest_EntityUpdate(e->entityId));
    Sh2_Write32(a + SE_POS_X, TO_SAT(e->posX.val));
    Sh2_Write32(a + SE_POS_Y, e->posY.val);
    Sh2_Write16(a + SE_PARAMS, e->params);
    Sh2_Write16(a + SE_ROOM_INDEX, e->entityRoomIndex);
    Sh2_Write16(a + SE_UNK68, e->unk68);
    s_PosX[slot] = e->posX.val;
    s_PosY[slot] = e->posY.val;
    s_Flashing[slot] = false;
    e->unk5A = KNOWN;
}

static void MakeShell(int slot) {
    Entity* e = &g_Entities[slot];

    DestroyEntity(e);
    e->entityId = R16(SAT_ENTITY(slot) + SE_ENTITY_ID);
    e->pfnUpdate = EntitySaturn;
    e->unk5A = KNOWN;
    s_Flashing[slot] = false;
    PullEntity(slot, true);
}

static void MakeNative(int slot) {
    Entity* e = &g_Entities[slot];
    u32 a = SAT_ENTITY(slot);
    u16 id = R16(a + SE_ENTITY_ID);

    DestroyEntity(e);
    e->entityId = id;
    e->pfnUpdate = PfnEntityUpdates[id - 1];
    e->posX.val = TO_PSX((s32)R32(a + SE_POS_X));
    e->posY.val = R32(a + SE_POS_Y);
    e->velocityX = TO_PSX((s32)R32(a + SE_VEL_X));
    e->velocityY = R32(a + SE_VEL_Y);
    e->facingLeft = R16(a + SE_FACING_LEFT);
    e->zPriority = R16(a + SE_PRIORITY);
    e->entityRoomIndex = R16(a + SE_ROOM_INDEX);
    e->params = R16(a + SE_PARAMS);
    e->unk6D[0] = Sh2_Read8(a + SE_UNK6D);
    if (id == E_EQUIP_ITEM_DROP) {
        e->params = ItemFromSaturn((e->params & 0x7FFF) + 0x80) - 0x80 +
                    (e->params & 0x8000);
    }
    TakeSlot(slot, true);
}

// after some Saturn code ran, follow what it created, changed and destroyed
static void PullEntities(int current) {
    Entity* e;
    u32 id;
    int i;

    for (i = FIRST; i < SLOTS; i++) {
        e = &g_Entities[i];
        id = R16(SAT_ENTITY(i) + SE_ENTITY_ID);
        if (id == TAKEN) {
            continue;
        }
        if (id == 0) {
            if (IsShell(e) && e->unk5A == KNOWN) {
                DestroyEntity(e);
            }
        } else if (IsNative(id)) {
            MakeNative(i);
        } else if (!IsShell(e) || e->entityId != id) {
            MakeShell(i);
        } else if (e->unk5A == KNOWN) {
            PullEntity(i, i == current);
        }
    }
}

// Enemies flash when hit: the Saturn does it by pointing the sprite to other
// palettes, before the entity runs.
static void PrepareSprite(int slot) {
    Entity* e = &g_Entities[slot];
    u32 a = SAT_ENTITY(slot);
    u32 sprite = R32(a + SE_SPRITE);

    if (!sprite) {
        return;
    }
    Sh2_Write8(sprite + 0x0C, Sh2_Read8(a + SE_DRAW_FLAGS));
    Sh2_Write8(sprite + 0x0D, Sh2_Read8(a + SE_OPACITY));
    Sh2_Write32(sprite + 0x14, R32(a + SE_POS_X));
    Sh2_Write32(sprite + 0x18, R32(a + SE_POS_Y));
    if (e->flags & 0xF) {
        if (!s_Flashing[slot]) {
            s_Flashing[slot] = true;
            s_FlashClut[slot] = R16(sprite + 0x06);
        }
        Sh2_Write16(sprite + 0x06,
                    R16(SAT_FLASH_CLUTS + (e->nFramesInvincibility * 2 +
                                           (e->flags & 1)) *
                                              2));
    } else if (s_Flashing[slot]) {
        s_Flashing[slot] = false;
        Sh2_Write16(sprite + 0x06, s_FlashClut[slot]);
    }
}

void EntitySaturn(Entity* self) {
    int slot = self - g_Entities;

    if (!s_On) {
        DestroyEntity(self);
        return;
    }
    if (self->unk5A != KNOWN) {
        Introduce(slot);
    }
    PushEntity(slot);
    // not once a frame: items of the game mark theirs between two entities of
    // the Saturn, and PullWorld brings all of them back
    memcpy(Sh2_Ptr(SAT_CASTLE_FLAGS), g_CastleFlags, sizeof(g_CastleFlags));
    if (!R32(SAT_ENTITY(slot) + SE_UPDATE) || !SatGuest_UpdateEntity(slot)) {
        WARNF("saturn: entity %d in slot %d failed", self->entityId, slot);
        TakeSlot(slot, false);
        DestroyEntity(self);
        return;
    }
    PullWorld();
    PullEntities(slot);
}

void SatBridge_BeginFrame(void) {
    Entity* e;
    int i;

    if (!s_On) {
        return;
    }
    PushWorld();
    PushCollision();
    for (i = FIRST; i < SLOTS; i++) {
        e = &g_Entities[i];
        if (!IsShell(e)) {
            TakeSlot(i, e->entityId != 0);
        } else if (e->unk5A == KNOWN) {
            PushEntity(i);
            PrepareSprite(i);
        } else {
            Introduce(i);
        }
    }
}

void SatBridge_EndFrame(void) {
    int i;

    if (!s_On) {
        return;
    }
    // the ones that the game got rid of for being too far
    for (i = FIRST; i < SLOTS; i++) {
        if (!IsShell(&g_Entities[i])) {
            TakeSlot(i, g_Entities[i].entityId != 0);
        }
    }
    PullCollision();
    s_Sprites = SatGuest_BuildSprites();
}

void SatBridge_InitRoom(void) {
    int i;

    s_Sprites = 0;
    if (!s_On) {
        return;
    }
    for (i = FIRST; i < SLOTS; i++) {
        TakeSlot(i, false);
    }
}

bool SatBridge_IsOn(void) { return s_On; }

void SatBridge_Stop(void) {
    if (s_GameEnemyDefs) {
        g_api.enemyDefs = s_GameEnemyDefs;
    }
    s_On = false;
}

// The Saturn numbers its sounds like the PS1 and goes on for longer
#define FIRST_SFX 0x600
#define LAST_SFX 0x8E0
static bool HasSfx(u32 id) {
    bool has = id >= FIRST_SFX && id <= LAST_SFX;

    if (getenv("SOTN_SAT_LOG")) {
        INFOF("saturn: sfx %X%s", id, has ? "" : ", which does not exist here");
    }
    return has;
}

void SatBridge_PlaySfx(u32 id) {
    if (id >= 0xE0000000) {
        // orders to the music player of the Saturn
        INFOF("saturn: music order %08X", id);
    } else if (HasSfx(id)) {
        g_api.PlaySfx(id);
    }
}
void SatBridge_PlaySfxVolPan(u32 id, int volume, int pan) {
    if (HasSfx(id)) {
        g_api.PlaySfxVolPan(id, volume, pan);
    }
}

// -------------------------------------------------------------- the picture

// Sprites go to the four texture pages that a stage of the PS1 keeps for its
// entities. They come in when they show up and make room for others when they
// have not been seen for a while.
// The top of the first page belongs to the pillars of the save room and the
// lines below the pages to the palettes of the layers, see stage_saturn.c
#define PAGE_X 0x300
#define PAGE_Y 0
#define PAGES 4
#define CELL 16
#define CELLS_X 15 // the right edge of a page cannot be told from its start
#define CELLS_Y 15
#define PALETTE_Y 0xF4
#define PALETTES (12 * 16)
#define NOT_OURS 0xFFFF
#define MAX_TEXTURES 512

typedef struct {
    u32 source, size, frame;
    bool flipX, flipY;
    u8 page, x, y, w, h; // in cells
} Texture;
typedef struct {
    u16 colors[16];
    u32 frame;
    bool used;
} Palette;

static Texture s_Textures[MAX_TEXTURES];
static int s_TextureCount;
static u16 s_Cells[PAGES][CELLS_Y][CELLS_X]; // number of the texture, plus one
static Palette s_Palettes[PALETTES];
static u32 s_DrawFrame;
static int s_Dropped;
// The Saturn draws no more than this in a frame
#define MAX_POLYS 640
static POLY_GT4 s_Polys[2][MAX_POLYS];
static int s_PolyCount;

static void ForgetTexture(int index) {
    Texture* t = &s_Textures[index];
    int x, y;

    for (y = t->y; y < t->y + t->h; y++) {
        for (x = t->x; x < t->x + t->w; x++) {
            s_Cells[t->page][y][x] = 0;
        }
    }
    t->size = 0;
}

static bool FindRoom(int w, int h, Texture* out) {
    int page, x, y, i, j;

    for (page = 0; page < PAGES; page++) {
        for (y = 0; y + h <= CELLS_Y; y++) {
            for (x = 0; x + w <= CELLS_X; x++) {
                for (j = 0; j < h; j++) {
                    for (i = 0; i < w && !s_Cells[page][y + j][x + i]; i++) {
                    }
                    if (i < w) {
                        break;
                    }
                }
                if (j == h) {
                    out->page = page;
                    out->x = x;
                    out->y = y;
                    return true;
                }
            }
        }
    }
    return false;
}

// Pictures that show backwards are kept backwards. Reading them that way would
// take a dot of the next one at the edge, as the 320 dots go into 256.
static Texture* GetTexture(u32 source, u32 size, bool flipX, bool flipY) {
    static u8 pixels[256 * 256 / 2];
    Texture* t;
    Texture place = {0};
    RECT rect;
    const u8* src;
    u8* dst;
    int i, x, y, oldest, width = (size >> 8 & 0x3F) * 8, height = size & 0xFF;

    for (i = 0; i < s_TextureCount; i++) {
        t = &s_Textures[i];
        if (t->source == source && t->size == size && t->flipX == flipX &&
            t->flipY == flipY) {
            t->frame = s_DrawFrame;
            return t;
        }
    }
    if (!width || !height || width > 256 || height > CELLS_Y * CELL) {
        return NULL;
    }
    place.w = (width + CELL - 1) / CELL;
    place.h = (height + CELL - 1) / CELL;
    while (!FindRoom(place.w, place.h, &place)) {
        oldest = -1;
        for (i = 0; i < s_TextureCount; i++) {
            t = &s_Textures[i];
            if (t->size && t->frame != s_DrawFrame &&
                (oldest < 0 || t->frame < s_Textures[oldest].frame)) {
                oldest = i;
            }
        }
        if (oldest < 0) {
            return NULL;
        }
        ForgetTexture(oldest);
    }
    for (i = 0; i < s_TextureCount && s_Textures[i].size; i++) {
    }
    if (i == MAX_TEXTURES) {
        return NULL;
    }
    if (i == s_TextureCount) {
        s_TextureCount++;
    }
    place.source = source;
    place.size = size;
    place.flipX = flipX;
    place.flipY = flipY;
    place.frame = s_DrawFrame;
    s_Textures[i] = place;
    for (oldest = 0; oldest < place.w * place.h; oldest++) {
        s_Cells[place.page][place.y + oldest / place.w]
               [place.x + oldest % place.w] = i + 1;
    }
    // the first dot of a pair is the high half on the Saturn, low on the PS1
    dst = pixels;
    for (y = 0; y < height; y++) {
        src = Sh2_Ptr(SH2_VDP1_RAM + source);
        src += (flipY ? height - 1 - y : y) * width / 2;
        for (x = 0; x < width / 2; x++) {
            *dst++ = flipX ? src[width / 2 - 1 - x] : src[x] << 4 | src[x] >> 4;
        }
    }
    rect.x = PAGE_X + place.page * 0x40 + place.x * CELL / 4;
    rect.y = PAGE_Y + place.y * CELL;
    rect.w = width / 4;
    rect.h = height;
    LoadImage(&rect, (u_long*)pixels);
    return &s_Textures[i];
}

static u16 GetPalette(const u16* colors) {
    RECT rect;
    int i, slot = -1;

    for (i = 0; i < PALETTES; i++) {
        if (s_Palettes[i].used &&
            !memcmp(s_Palettes[i].colors, colors, sizeof(u16) * 16)) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        for (i = 0; i < PALETTES; i++) {
            if (!s_Palettes[i].used) {
                slot = i;
                break;
            }
            if (slot < 0 || s_Palettes[i].frame < s_Palettes[slot].frame) {
                slot = i;
            }
        }
        s_Palettes[slot].used = true;
        memcpy(s_Palettes[slot].colors, colors, sizeof(u16) * 16);
        rect.x = PAGE_X + slot % 16 * 16;
        rect.y = PALETTE_Y + slot / 16;
        rect.w = 16;
        rect.h = 1;
        LoadImage(&rect, (u_long*)s_Palettes[slot].colors);
    }
    s_Palettes[slot].frame = s_DrawFrame;
    return getClut(PAGE_X + slot % 16 * 16, PALETTE_Y + slot / 16);
}

static u16 ReadColor(u32 value) {
    if (!(value & 0x8000)) {
        value = Sh2_Read16(SH2_VDP2_COLOR + (value & 0x7FF) * 2);
    }
    value &= 0x7FFF;
    return value ? value : 0x8000; // black is not a hole
}

static void ReadPalette(u32 drawMode, u32 color, u16* out) {
    int i;

    out[0] = 0;
    for (i = 1; i < 16; i++) {
        out[i] = (drawMode >> 3 & 7) == 1
                     ? ReadColor(Sh2_Read16(SH2_VDP1_RAM + color * 8 + i * 2))
                     : ReadColor((color & 0x7FF0) + i);
    }
}

// Shading adds to the color on the Saturn and multiplies it on the PS1. They
// agree on colors of medium brightness.
static u8 Shade(u32 value) { return MIN(value * 8, 255); }

#define SWAP(a, b)                                                            \
    do {                                                                       \
        s32 swap_ = (a);                                                       \
        (a) = (b);                                                             \
        (b) = swap_;                                                           \
    } while (0)

static void DrawSprite(const SatSprite* s) {
    const u8* c = s->command;
#define C16(i) ((u16)(c[i] << 8 | c[i + 1]))
#define CS16(i) ((s16)C16(i))
    u32 kind = c[1] & 0xF, control = C16(0), mode = C16(4), color = C16(6);
    u32 size = C16(10), width = (size >> 8 & 0x3F) * 8, height = size & 0xFF;
    s32 x[4], y[4], i, u0, v0, u1, v1;
    bool flipX = control & 0x10, flipY = control & 0x20;
    bool seeThrough = (mode & 7) == 3 || (mode & 7) == 7 || mode & 0x100;
    u16 colors[16], flat, shade;
    u32 table;
    u8 rgb[4][3];
    Texture* t = NULL;
    POLY_GT4* poly;

    if (s_PolyCount >= MAX_POLYS) {
        return;
    }
    // corners in order: up left, up right, down right, down left
    for (i = 0; i < 4; i++) {
        x[i] = CS16(12 + i * 4);
        y[i] = CS16(14 + i * 4);
    }
    if (kind == 0) {
        x[1] = x[2] = x[0] + width;
        x[3] = x[0];
        y[1] = y[0];
        y[2] = y[3] = y[0] + height;
    } else if (kind == 1) {
        x[2]++;
        y[2]++;
        x[1] = x[2];
        y[1] = y[0];
        x[3] = x[0];
        y[3] = y[2];
    } else if (kind != 2 && kind != 4) {
        return;
    }
    for (i = 0; i < 4; i++) {
        rgb[i][0] = rgb[i][1] = rgb[i][2] = (mode & 3) == 2 ? 0x40 : 0x80;
    }
    if (mode & 4) {
        table = R32(0x0606471C) + C16(28) * 8;
        for (i = 0; i < 4; i++) {
            shade = Sh2_Read16(table + i * 2);
            rgb[i][0] = Shade(shade & 31);
            rgb[i][1] = Shade(shade >> 5 & 31);
            rgb[i][2] = Shade(shade >> 10 & 31);
        }
    }
    if (kind == 4) {
        // a plain color: one dot of a palette of its own
        flat = ReadColor(color);
        for (i = 0; i < 16; i++) {
            colors[i] = flat;
        }
        t = GetTexture(0, 0x0108, false, false);
        u0 = u1 = v0 = v1 = 0;
    } else {
        ReadPalette(mode, color, colors);
        // the ones that turn around come with their corners the other way
        if (x[1] + x[2] < x[0] + x[3]) {
            SWAP(x[0], x[1]);
            SWAP(y[0], y[1]);
            SWAP(x[3], x[2]);
            SWAP(y[3], y[2]);
            flipX = !flipX;
        }
        if (y[2] + y[3] < y[0] + y[1]) {
            SWAP(x[0], x[3]);
            SWAP(y[0], y[3]);
            SWAP(x[1], x[2]);
            SWAP(y[1], y[2]);
            flipY = !flipY;
        }
        t = GetTexture(C16(8) * 8, size, flipX, flipY);
        u0 = v0 = 0;
        u1 = width;
        v1 = height;
    }
    if (!t) {
        s_Dropped++;
        return;
    }
    u0 += t->x * CELL;
    u1 += t->x * CELL;
    v0 += t->y * CELL;
    v1 += t->y * CELL;

    poly = &s_Polys[g_CurrentBuffer == &g_GpuBuffers[0] ? 0 : 1][s_PolyCount++];
    SetPolyGT4(poly);
    SetSemiTrans(poly, seeThrough);
    setRGB0(poly, rgb[0][0], rgb[0][1], rgb[0][2]);
    setRGB1(poly, rgb[1][0], rgb[1][1], rgb[1][2]);
    setRGB2(poly, rgb[3][0], rgb[3][1], rgb[3][2]);
    setRGB3(poly, rgb[2][0], rgb[2][1], rgb[2][2]);
    poly->x0 = x[0] + TO_SAT(g_cameraOffsetX);
    poly->x1 = x[1] + TO_SAT(g_cameraOffsetX);
    poly->x2 = x[3] + TO_SAT(g_cameraOffsetX);
    poly->x3 = x[2] + TO_SAT(g_cameraOffsetX);
    poly->y0 = y[0] + g_cameraOffsetY;
    poly->y1 = y[1] + g_cameraOffsetY;
    poly->y2 = y[3] + g_cameraOffsetY;
    poly->y3 = y[2] + g_cameraOffsetY;
    poly->u0 = poly->u2 = u0;
    poly->u1 = poly->u3 = u1;
    poly->v0 = poly->v1 = v0;
    poly->v2 = poly->v3 = v1;
    poly->tpage = getTPage(0, 0, PAGE_X + t->page * 0x40, PAGE_Y);
    poly->clut = GetPalette(colors);
    AddPrim(&g_CurrentBuffer->ot[s->priority], poly);
#undef C16
#undef CS16
}

typedef struct {
    O_TAG;
    u_long code[1];
} GridCommand;
#define GRID_OPCODE 0x04u

static void AddGrid(GridCommand* command, int order, u32 width) {
    setlen(command, 1);
    command->code[0] = GRID_OPCODE << 24 | width;
    AddPrim(&g_CurrentBuffer->ot[order], command);
}

void SatBridge_Draw(void) {
    static GridCommand grids[2][SAT_ORDERS][2];
    const SatSprite* sprites = SatGuest_Sprites();
    GridCommand(*grid)[2] = grids[g_CurrentBuffer == &g_GpuBuffers[0] ? 0 : 1];
    static u8 done[MAX_TEXTURES * 2];
    int i, j, order;

    if (!s_On || !s_Sprites) {
        return;
    }
    s_DrawFrame++;
    s_PolyCount = 0;
    s_Dropped = 0;
    memset(done, 0, sizeof(done));
    // What is added last to an order is drawn first. The Saturn draws in the
    // order of its list.
    for (i = 0; i < s_Sprites; i++) {
        if (done[i]) {
            continue;
        }
        order = sprites[i].priority;
        AddGrid(&grid[order][1], order, DISP_STAGE_W);
        for (j = s_Sprites - 1; j >= i; j--) {
            if (!done[j] && sprites[j].priority == order) {
                DrawSprite(&sprites[j]);
                done[j] = true;
            }
        }
        AddGrid(&grid[order][0], order, 320);
    }
    if (s_Dropped && getenv("SOTN_SAT_LOG")) {
        INFOF("saturn: %d sprites did not fit", s_Dropped);
    }
}

bool SatBridge_Start(const char* stage, int stageId) {
    s_Sprites = 0;
    s_On = SatGuest_Boot("disks/saturn", stage, stageId);
    if (!s_On) {
        WARNF("saturn: '%s' has no entities", stage);
        return false;
    }
    memset(s_Textures, 0, sizeof(s_Textures));
    memset(s_Cells, 0, sizeof(s_Cells));
    memset(s_Palettes, 0, sizeof(s_Palettes));
    s_TextureCount = 0;
    s_Cells[0][0][0] = s_Cells[0][0][1] = NOT_OURS;
    LoadEnemyDefs();
    LoadPrizeDrops();
    return true;
}
