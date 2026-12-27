// SPDX-License-Identifier: AGPL-3.0-or-later
#include <game.h>
#include <math.h>
#include <string.h>
#include "../maria/maria.h"

// Playable Maria comes from the PSP version. Her overlay, her graphics and her
// voices are the PSP ones, laid out in VRAM as in mods/mariapsp-forpsx.
// tools/port/maria-assets.sh generates the data out of the European PSP disc.

#include "../maria/gen/maria_pickups_spr.h"

extern s16** D_800A3B70[];
static s16** pickups;

void MARIA_Load();
extern PlayerOvl MARIA_player;
static void InjectPlayerInit(u16 params) {
    // F_GAME2.BIN is loaded after the player and covers the part of the VRAM
    // where her animals go, so their graphics have to be sent from here
    MARIA_Load();
    g_PlOvl.D_8013C004 = InjectPlayerInit;
    g_CurrentEntity = &PLAYER;
    MARIA_player.D_8013C004(params);
}

void InitPlayerMaria(void) {
    // the US sprite set of the collectables plus the pickups of her subweapons
    if (!pickups) {
        pickups = D_800A3B70[3];
    }
    D_800A3B70[3] = maria_pickups_spr;
    memcpy(&g_PlOvl, &MARIA_player, sizeof(PlayerOvl));
    g_PlOvl.D_8013C004 = InjectPlayerInit;
}

void UnloadPlayerMaria(void) {
    if (pickups) {
        D_800A3B70[3] = pickups;
    }
}

// same indices as D_800A036C, where 2 and 3 are Richter's voices
bool LoadMariaVoices(int fileId, void* dst) {
    static const u8 header[] = {
#include "../maria/gen/voices_vh.h"
    };
    static const u8 body[] = {
#include "../maria/gen/voices_vb.h"
    };

    if (fileId == 2) {
        memcpy(dst, header, sizeof(header));
    } else if (fileId == 3) {
        memcpy(dst, body, sizeof(body));
    } else {
        return false;
    }
    return true;
}

// Some scenes give the player a frame of Alucard, as when he finds Dracula.
// Maria has fewer of them, so she just stands there instead
int MariaPose(int animSet, int pose) {
#ifdef ENABLE_SATURN_STAGES
    int MariaMoves_GetPoseCount(void);
    const int maria_spr_count = MariaMoves_GetPoseCount();
#else
    extern const int maria_spr_count;
#endif
    if (g_PlayableCharacter == PLAYER_MARIA && (u16)animSet == ANIMSET_OVL(16) &&
        pose >= maria_spr_count) {
        return 1;
    }
    return pose;
}

// Maria swaps her two subweapons with a button that the PSP reads raw
int PadReadPSP() { return g_pads[0].pressed; }

void LoadPendingGfx();
void func_psp_091040A0(u_long** bank) {
    GfxBank* gfxBank = (GfxBank*)bank;
    while (true) {
        for (int i = 0; i < LEN(g_GfxLoad); i++) {
            GfxLoad* gfxLoad = &g_GfxLoad[i];
            if (gfxLoad->kind == GFX_BANK_NONE) {
                gfxLoad->kind = gfxBank->kind;
                gfxLoad->unk6 = 0;
                gfxLoad->unk8 = 0;
                gfxLoad->next = gfxBank->entries;
                return;
            }
        }
        // no slot left: transfer now what is waiting, up to 4 images per call
        LoadPendingGfx();
    }
}

void func_psp_0892667C(s32 paletteID, u16* paletteData) {
    int x = (paletteID & 15) * 16;
    int y = (paletteID >> 4) & 15;
    RECT rect = {x, 240 + y, 16, 1};
    // the game puts g_Clut back in VRAM after some effects
    memcpy(
        &g_Clut[(paletteID & 0x300) >> 8][(paletteID & 0xFF) * COLORS_PER_PAL],
        paletteData, PALETTE_LEN);
    LoadImage(&rect, (u_long*)paletteData);
}

float func_psp_089260AC(float x) { return sinf(x); }
float func_psp_089260D0(float x) { return cosf(x); }

void func_psp_089285A0(s32 angle, MATRIX* out) {
    short c = (short)rcos(angle);
    short s = (short)rsin(angle);
    out->m[0][0] = c;
    out->m[0][1] = (s16)-s;
    out->m[0][2] = 0;
    out->m[1][0] = s;
    out->m[1][1] = c;
    out->m[1][2] = 0;
    out->m[2][0] = 0;
    out->m[2][1] = 0;
    out->m[2][2] = 4096;
    out->t[2] = 0;
    out->t[1] = 0;
    out->t[0] = 0;
}
