// SPDX-License-Identifier: AGPL-3.0-or-later
#include <psyz/module.h>
#include <game.h>
#include <stddef.h>
#include <string.h>
#include "../stages/overlay.h"
#include "../boss/rbo1/rbo1.h"

// Beelzebub writes it in one and his chains read it in the other
STATIC_ASSERT(
    offsetof(Entity, ext.GH_Props.parent) ==
        offsetof(Entity, ext.beelzebubChains.parent),
    "the bit fields of GH_Props have the layout of Microsoft");

extern Overlay g_BossOverlay;
extern PfnEntityUpdate EntityUpdates[];
extern LayoutEntity* entityLayoutHorizontal[];
extern LayoutEntity* entityLayoutVertical[];
extern PfnEntityUpdate* PfnEntityUpdates;
extern LayoutEntity** g_pStObjLayoutHorizontal;
extern LayoutEntity** g_pStObjLayoutVertical;

void Psyz_ModuleStart(void* param) {
    memcpy(param, &g_BossOverlay, sizeof(Overlay));
    PfnEntityUpdates = EntityUpdates;
    g_pStObjLayoutHorizontal = entityLayoutHorizontal;
    g_pStObjLayoutVertical = entityLayoutVertical;
}

void Psyz_ModuleStop(void) {}
