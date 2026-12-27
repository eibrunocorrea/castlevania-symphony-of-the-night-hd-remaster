// SPDX-License-Identifier: AGPL-3.0-or-later
#include <psyz/module.h>
#include <game.h>
#include <string.h>
#include "../stages/overlay.h"
#include "../boss/bo0/bo0.h"

extern AbbreviatedOverlay g_Overlay;
extern PfnEntityUpdate EntityUpdates[];
extern LayoutEntity* entityLayoutHorizontal[];
extern LayoutEntity* entityLayoutVertical[];
extern PfnEntityUpdate* PfnEntityUpdates;
extern LayoutEntity** g_pStObjLayoutHorizontal;
extern LayoutEntity** g_pStObjLayoutVertical;

// The marionette reads its palette from the slinger's EInit, which this overlay
// does not have. On PS1 the symbol is the address of the owl knight's EInit
// (0x801806A6), and index 5 runs into the owl knight sword's that follows it.
extern EInit g_EInitOwlKnight;
extern EInit g_EInitOwlKnightSword;
u16 g_EInitSlinger[6];

void Psyz_ModuleStart(void* param) {
    int i;

    for (i = 0; i < LEN(g_EInitOwlKnight); i++) {
        g_EInitSlinger[i] = g_EInitOwlKnight[i];
    }
    g_EInitSlinger[5] = g_EInitOwlKnightSword[0];
    memcpy(param, &g_Overlay, sizeof(AbbreviatedOverlay));
    PfnEntityUpdates = EntityUpdates;
    g_pStObjLayoutHorizontal = entityLayoutHorizontal;
    g_pStObjLayoutVertical = entityLayoutVertical;
}

void Psyz_ModuleStop(void) {}
