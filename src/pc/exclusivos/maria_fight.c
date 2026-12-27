// SPDX-License-Identifier: AGPL-3.0-or-later
// The fight against Maria in the center of the castle, that only the PSP has.
// Her code, src/st/cen/e_maria_*.c, and the platform are the ones of cen.bin.
// Here is what they had in the main program, and the dialogues around it: all
// the scene is the one of the PSP, with its voices, that other scenes do not
// have. SOTN_PSP_MARIA=0 leaves the scene of the PS1, without a fight.
//
// Adapted from renanbianchi/sotn-ultimate (AGPL-3.0), modified 2026-12-27: how to
// put her in the stage of the PS1 is after mods/sotn-ultimate/src/characters/
// maria_psp/mod_cenp.c.
#include "../../st/cen/cen.h"
#include <cutscene.h>
#include <psyz/cd.h>
#include <psyz/spu.h>
#include <string.h>
#include "exclusivos.h"
#include "../pc.h"

#include "../../st/cen/gen/maria_scenes.h"
#include "../../st/cen/gen/maria_shouts.h"

#define MARIA g_Entities[STAGE_ENTITY_START]
#define SHOUT_FIRST (SFX_VO_MAR_8E6 + 21) // as this stage of the PSP has them
#define SHOUT_RATE 8023 // note 60 of a tone that is right at 89.5
#define STANDING_COLORS 0x210
#define FIGHT_COLORS PAL_FLAG(0x240) // see maria_fight.h
#define DRAW_FIRST 8    // of g_PlayerDraw: she and three afterimages
#define DRAW_TOP 0x101
#define DRAW_BELOW_TEXT 444 // rows, under the portraits and the lines of text

#define DIALOGUE_END 7 // of cutscene.c

enum { SCENE_BEFORE, SCENE_AFTER, SCENE_GLASSES, SCENE_HELP };
static u8* s_Scenes[] = {scene_before, scene_after, scene_glasses, scene_help};

static const struct {
    const s16* samples;
    s32 count;
} s_Shouts[] = {SHOUTS};

static const struct {
    u16 id;
    u16 sector;
    u16 frames;
} s_Voices[] = {
#include "../../st/cen/gen/maria_voices.h"
};
static XaMusicConfig s_VoicesBefore[LEN(s_Voices)];

extern PfnEntityUpdate EntityUpdates[];
extern XaMusicConfig g_XaMusicConfigs[];
extern s32 g_CurCdPos;
extern u32 g_CutsceneFlags;
extern unsigned char* maria_sprites[];
extern u8 cutscene_data[];

void EntityCutscene(Entity* self);
void EntityMariaPsp(Entity* self);
void EntityPlatformPsp(Entity* self);
void EntityRoomDarknessPsp(Entity* self);

EInit g_EInitUnk = {ANIMSET_DRA(0), 0x00, 0x00, PAL_NONE, ENEMY_MARIA};
s32 D_psp_E_CUTSCENE = E_CUTSCENE;
// her pictures were lost: the PSP sets it when the menu is opened
s32 D_psp_091CE570;
PlayerDraw g_MariaDraw[LEN(g_PlayerDraw)];

static bool s_IsOn;
static bool s_HasVoices;
static bool (*s_DamageBefore)(DamageParam* damage);
static u32 s_LastFrame;
static s32 s_StageMusic; // while there is the one of the fight

s32 MariaFight_Sound(s32 id) {
    const u32 shout = id - SHOUT_FIRST;

    if (shout < LEN(s_Shouts)) {
        Psyz_SpuPlayClip(
            s_Shouts[shout].samples, s_Shouts[shout].count, SHOUT_RATE, 127);
        return 0;
    }
    return id;
}

// What Alucard does to her is of the stage. This is for what hits her after, as
// a wall, that in the PSP takes the points from Alucard.
static bool DamageMaria(DamageParam* damage) {
    if (MARIA.hitPoints <= damage->damageTaken) {
        MARIA.hitPoints = 0;
        return true;
    }
    MARIA.hitPoints -= damage->damageTaken;
    return false;
}

// The one of the PSP for her, and two more that nobody gives any colors to
static u16 GetPalette(u16 palette) {
    return palette >= PAL_FLAG(0x12E) && palette <= PAL_FLAG(0x130)
               ? FIGHT_COLORS
               : palette;
}

void MariaFight_LoadPalette(s32 palette, u16* colors) {
    const int id = GetPalette(palette) & 0x7FFF;
    RECT rect = {(g_ClutIds[id] & 0x3F) * 16, g_ClutIds[id] >> 6, 16, 1};

    // the game puts g_Clut back in the VRAM after some effects
    memcpy(&((u16*)g_Clut)[id * COLORS_PER_PAL], colors, PALETTE_LEN);
    LoadImage(&rect, (u_long*)colors);
}

static void ShareColors(int to, const PlayerDraw* from) {
    PlayerDraw* draw = &g_PlayerDraw[DRAW_FIRST + to];
    PlayerDraw colored = *from;

    colored.rect0 = draw->rect0;
    colored.rect1 = draw->rect1;
    colored.rect2 = draw->rect2;
    colored.flipX = draw->flipX;
    colored.tpage = draw->tpage;
    *draw = colored;
}

static void EntityMariaFight(Entity* self) {
    const s16 top = g_CutsceneHasControl ? DRAW_BELOW_TEXT : DRAW_TOP;

    if (self != &MARIA) {
        // The PSP has her in the first place, where the platform looks for her
        if (!self->step) {
            self->step++;
            DestroyEntity(&MARIA);
            MARIA.entityId = self->entityId;
            MARIA.pfnUpdate = EntityMariaFight;
            MARIA.posX = self->posX;
            MARIA.posY = self->posY;
        }
        return;
    }
    D_psp_091CE570 = s_LastFrame && g_Timer - s_LastFrame > 1;
    s_LastFrame = g_Timer;
    EntityMariaPsp(self);
    if ((u16)self->animSet != ANIMSET_OVL(3)) {
        return; // gone, or she only stands there
    }
    if (self->palette == STANDING_COLORS) {
        // The PSP leaves her until the first hit with the colors of the other
        // sprite, that has them in another order
        self->palette = FIGHT_COLORS;
    }
    if (g_PlayerDraw[DRAW_FIRST].rect0.y != top) {
        g_PlayerDraw[DRAW_FIRST].rect0.y = top;
        self->animCurFrame &= ~ANIM_FRAME_LOAD; // it is not there yet
    }
    for (int i = 0; i < 4; i++) {
        Entity* e =
            &g_Entities[STAGE_ENTITY_START + (i ? E_AFTERIMAGE_1 + i - 1 : 0)];

        e->unk5A = DRAW_FIRST + i;
        e->palette = GetPalette(e->palette);
        ShareColors(i, &g_MariaDraw[5 + i]);
    }
}

// The PS1 has one dialogue there, and its end is the end of the scene.
static void EntityCutsceneFight(Entity* self) {
    const u8 met = g_CastleFlags[MET_MARIA_IN_CEN];
    const int scene = self->params;
    const bool isOver = self->step == DIALOGUE_END;

    // As in the PSP. Richter has no fight, and it would wait for ever for it
    if (!self->step && g_CastleFlags[INVERTED_CASTLE_UNLOCKED]) {
        DestroyEntity(self);
        return;
    }
    if (scene == SCENE_HELP) {
        g_CastleFlags[MET_MARIA_IN_CEN] = 0;
    }
    EntityCutscene(self);
    if (scene != SCENE_GLASSES) {
        g_CastleFlags[MET_MARIA_IN_CEN] = met;
    }
    // the menu stops the music, and plays this one when it closes
    if (scene == SCENE_BEFORE && isOver) {
        s_StageMusic = currentMusicId;
        currentMusicId = MU_BLOOD_RELATIONS;
    } else if (scene == SCENE_AFTER && s_StageMusic) {
        currentMusicId = s_StageMusic;
        s_StageMusic = 0;
    }
}

u8* MariaFight_GetScene(int params) {
    return s_IsOn && params < LEN(s_Scenes) ? s_Scenes[params] : cutscene_data;
}

static void AddVoices(void) {
    char path[512];
    FILE* f = SaturnFile_Open(SATURN_STAGES "/maria_voices.xa", path, sizeof(path));
    int first;

    if (!f) {
        return;
    }
    fclose(f);
    first = Psyz_CdAddTrack(path);
    if (first < 0) {
        return;
    }
    for (int i = 0; i < LEN(s_Voices); i++) {
        XaMusicConfig* config = &g_XaMusicConfigs[s_Voices[i].id - 0x300];

        s_VoicesBefore[i] = *config;
        *config = (XaMusicConfig){
            first + s_Voices[i].sector - (u32)g_CurCdPos,
            s_Voices[i].frames,
            1,
            0,
            90,
            0,
            2};
    }
    s_HasVoices = true;
}

void MariaFight_Start(Overlay* o) {
    s_IsOn = Exclusivos_HasMariaFight();
    if (!s_IsOn) {
        return;
    }
    EntityUpdates[E_CUTSCENE - 1] = EntityCutsceneFight;
    EntityUpdates[E_PLATFORM - 1] = EntityPlatformPsp;
    EntityUpdates[E_BOSS_MARIA - 1] = EntityMariaFight;
    EntityUpdates[E_ROOM_DARKNESS - 1] = EntityRoomDarknessPsp;
    o->unk30 = (void*)maria_sprites;
    s_DamageBefore = g_api.CalcPlayerDamageMaria;
    g_api.CalcPlayerDamageMaria = DamageMaria;
    AddVoices();
}

void MariaFight_Stop(void) {
    if (!s_IsOn) {
        return;
    }
    Psyz_SpuPlayClip(NULL, 0, 0, 0);
    g_api.CalcPlayerDamageMaria = s_DamageBefore;
    g_PlayerDraw[DRAW_FIRST].rect0.y = DRAW_TOP;
    for (int i = 0; i < 4; i++) {
        g_PlayerDraw[DRAW_FIRST + i].enableColorBlend = 0;
    }
    for (int i = 0; s_HasVoices && i < LEN(s_Voices); i++) {
        g_XaMusicConfigs[s_Voices[i].id - 0x300] = s_VoicesBefore[i];
    }
}
