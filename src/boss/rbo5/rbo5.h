// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef RBO5_H
#define RBO5_H

#include <stage.h>

#define STAGE_IS_RBO5

#include "../doppleganger.h"

extern EInit g_EInitParticle;
extern EInit g_EInitLockCamera;

enum Palettes {
    PAL_NONE,
    PAL_UNK_210 = 0x210,
    PAL_UNK_218 = 0x218,
};


#ifdef FIX_UB
// see the prototypes at the end of dra.h
Entity* CreateEntFactoryFromEntity(
    Entity* source, u32 factoryParams, s16 arg2);
void DopplegangerHandleDamage(DamageParam* damage, s16 step, s16 step_s);
void DopplegangerStepKill(DamageParam* damage, s16 dopStep, s16 arg2);
void SetDopplegangerAnim(u8 anim);
void SetDopplegangerStep(s16 step);
void func_us_801C4A30(s16 a0, s16 minTime);
#endif
#endif // RBO5_H
