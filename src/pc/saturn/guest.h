// SPDX-License-Identifier: AGPL-3.0-or-later
// The memory of the Saturn, as its own programs expect to find it.
// The disc is read when the stage loads: nothing of it is kept here.
#ifndef PC_SATURN_GUEST_H
#define PC_SATURN_GUEST_H

#include "sh2.h"

#define SAT_ENTITIES 0x060997F8u
#define SAT_ENTITY_SIZE 0xB8u
#define SAT_ENTITY(i) (SAT_ENTITIES + (i) * SAT_ENTITY_SIZE)
#define SAT_PLAYER_STATE 0x0605C140u
#define SAT_GRAPHICS 0x0605C5C0u
#define SAT_PADS 0x0605C670u
#define SAT_CHARACTER 0x0605C6D0u
#define SAT_CURRENT_ENTITY 0x0605C6E0u
#define SAT_STATUS 0x0605C6F0u
#define SAT_CASTLE_FLAGS 0x0605CA50u
#define SAT_GAME_TIMER 0x0605CD50u
#define SAT_TIMER 0x0605CD7Cu
#define SAT_LAYERS 0x0605CD90u
#define SAT_TILEMAP 0x0605CE50u
#define SAT_CURRENT_ROOM 0x0605D750u
#define SAT_ENTITY_ENTRIES 0x06064648u
#define SAT_ENEMY_DEFS 0x06080288u
#define SAT_ENEMY_COUNT 426
#define SAT_COLLISION 0x0608FFF8u
#define SAT_COLLISION_SIZE 0x2000
#define SAT_FLASH_CLUTS 0x060846A8u
// they point to the banks of pictures: of the stage, and that all stages share
#define SAT_STAGE_BANKS 0x060645ECu
#define SAT_SHARED_BANKS 0x06064650u

// where the pictures find the colors of the first palette, in units of 8 bytes
// of the memory of the VDP1. Every palette takes 4.
#define SAT_COLOR_TABLES 0x1A2Cu
// or, with this in SO_CLUT, right in the memory of the colors, after these
#define SAT_CLUT_DIRECT 0x4000u
#define SAT_DIRECT_COLORS 0x400u
// all the pieces take the same one, when something was hit
#define SAT_CLUT_HURT 0x8000u

// of an object that shows a sprite, and of its pieces
enum {
    SO_FLAGS = 0x00,
    SO_CLUT = 0x06,
    SO_ROTATE = 0x08,
    SO_SCALE_X = 0x0A,
    SO_SCALE_Y = 0x0B,
    SO_IMAGES = 0x1C,
    SO_PARTS = 0x20,
    SP_ATTRIBUTES = 0x00,
    SP_OFFSET_X = 0x02,
    SP_OFFSET_Y = 0x04,
    SP_IMAGE = 0x06,
    SP_NEXT = 0x0C,
};
#define SO_TURNED 0x40 // rotated or scaled
#define SO_FLIP_X 0x10
#define SO_FLIP_Y 0x20

// offsets in the entity of the Saturn; the ones of the PS1 are not the same
enum {
    SE_SPRITE = 0x00,
    SE_POS_X = 0x04,
    SE_POS_Y = 0x08,
    SE_VEL_X = 0x0C,
    SE_VEL_Y = 0x10,
    SE_HITBOX_OFF_X = 0x14,
    SE_HITBOX_OFF_Y = 0x16,
    SE_FACING_LEFT = 0x18,
    SE_DRAW_FLAGS = 0x1D,
    SE_UPDATE = 0x28,
    SE_STEP = 0x2C,
    SE_STEP_S = 0x2E,
    SE_PARAMS = 0x30,
    SE_ROOM_INDEX = 0x32,
    SE_FLAGS = 0x34,
    SE_ENEMY_ID = 0x38,
    SE_HITBOX_STATE = 0x3A,
    SE_HIT_POINTS = 0x3C,
    SE_ATTACK = 0x3E,
    SE_ATTACK_ELEMENT = 0x40,
    SE_HIT_PARAMS = 0x42,
    SE_HITBOX_WIDTH = 0x44,
    SE_HITBOX_HEIGHT = 0x45,
    SE_HIT_FLAGS = 0x46,
    SE_INVINCIBILITY = 0x47,
    SE_POSE = 0x52,
    SE_STUN_FRAMES = 0x54,
    SE_PARENT = 0x58,
    SE_NEXT_PART = 0x5C,
    SE_PRIORITY = 0x62,
    SE_UNK68 = 0x64,
    SE_HIT_EFFECT = 0x66,
    SE_OPACITY = 0x68,
    SE_UNK6D = 0x69,
    SE_ENTITY_ID = 0x74,
    SE_ATTACKER = 0xB4,
};

// Load the programs, the pictures and the palettes of a stage of the disc.
// 'stage' is the name of its files, like STAGE_16.
bool SatGuest_Boot(const char* disc, const char* stage, int stageId);
bool SatGuest_UpdateEntity(int slot);
void SatGuest_DestroyEntity(int slot);
// Function that runs entities of that kind, zero when there is none
uint32_t SatGuest_EntityUpdate(int entityId);

#define SAT_ORDERS 0x200
typedef struct {
    int16_t priority; // below SAT_ORDERS
    uint32_t object;  // that it is a piece of, or zero for a primitive
    int32_t x, y;     // where that one is on the screen, 16.16
    uint8_t command[32];
} SatSprite;
// Ask the Saturn code what it would draw. The list is kept until next time.
// 'more' is how many dots past each side of the screen to look, 0 for none
int SatGuest_BuildSprites(int more);
const SatSprite* SatGuest_Sprites(void);

// provided by the bridge
void SatBridge_PlaySfx(uint32_t id);
void SatBridge_PlaySfxVolPan(uint32_t id, int volume, int pan);
// by the stage: 'order' is the number that the Saturn gives to the music
void SatStage_PlayMusic(uint32_t order);

// the effects of the bank of the stage, see sound.c
bool SatSound_Load(const char* name);
void SatSound_Stop(void);
bool SatSound_Play(uint32_t id, int volume, int pan);
// the records of the bosses, that go with the save of the game
int SatBridge_TimeAttack(int event, int action);

// The queue of what is left to write in C: one entry per function of the four
// stages. 'native' takes over from the interpreter as soon as it exists; it
// gets its arguments from g_Sh2.r[4] on, like any hook.
typedef struct {
    uint32_t address;
    uint32_t size;
    const char* name;
    Sh2Hook native;
} SatFunction;
const SatFunction* SatFunctions_Get(const char* stage, int* count);

#endif
