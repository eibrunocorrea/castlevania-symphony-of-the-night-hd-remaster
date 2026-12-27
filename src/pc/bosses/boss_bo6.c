// SPDX-License-Identifier: AGPL-3.0-or-later
#include <psyz/module.h>
#include <game.h>
#include <string.h>
#include "../stages/overlay.h"
#include "../pc.h"
#include "../boss/bo6/bo6.h"

extern AbbreviatedOverlay2 g_BossOverlay;
extern PfnEntityUpdate EntityUpdates[];
extern LayoutEntity* entityLayoutHorizontal[];
extern LayoutEntity* entityLayoutVertical[];
extern PfnEntityUpdate* PfnEntityUpdates;
extern LayoutEntity** g_pStObjLayoutHorizontal;
extern LayoutEntity** g_pStObjLayoutVertical;

extern s8 D_us_8019A0C8[];
extern s8 D_us_8019A0CC[];
extern u8 cutscene_script_0[];
extern u8 D_us_8019B528[];
extern u8 D_us_8019C2A8[];
extern u8 D_us_8019D028[];

static void InitCutscenePc(void) {
    static const CutsceneSymbolRange symbols[] = {
        {D_us_8019A0C8, 0x8019a0c8, 4},
        {D_us_8019A0CC, 0x8019a0cc, 4},
        {cutscene_script_0, 0x8019a0d0, 0x424},
        {D_us_8019B528, 0x8019b528, 0xd80},
        {D_us_8019C2A8, 0x8019c2a8, 0xd80},
        {D_us_8019D028, 0x8019d028, 0xd80},
    };
    CutscenePcAlloc(symbols, LEN(symbols));
}

void Psyz_ModuleStart(void* param) {
    memcpy(param, &g_BossOverlay, sizeof(AbbreviatedOverlay2));
    PfnEntityUpdates = EntityUpdates;
    g_pStObjLayoutHorizontal = entityLayoutHorizontal;
    g_pStObjLayoutVertical = entityLayoutVertical;
    InitCutscenePc();
}

void Psyz_ModuleStop(void) {}
