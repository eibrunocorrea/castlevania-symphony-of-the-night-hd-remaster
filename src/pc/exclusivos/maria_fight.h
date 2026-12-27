// SPDX-License-Identifier: AGPL-3.0-or-later
// Goes before each source of the fight against Maria, that only the PSP has:
// src/st/cen/e_maria_*.c and, a second time, src/st/cen/e_chamber.c. The game
// is still the one of the PS1, so its headers come first, and only from here on
// the target is the PSP.
#ifndef PC_MARIA_FIGHT_H
#define PC_MARIA_FIGHT_H

#define STAGE_IS_CEN
#include <stage.h>
#include <cutscene.h>

#undef TARGET
#define TARGET TARGET_PSP
#undef E_ID
#define E_ID(name) D_psp_E_##name
#undef STAGE_IS_CEN
#include "../../st/cen/cen.h"

// the ones of the PS1 are there too
#define EntityMaria EntityMariaPsp
#define EntityPlatform EntityPlatformPsp
#define EntityRoomDarkness EntityRoomDarknessPsp

// her voice is not in the banks of sounds
s32 MariaFight_Sound(s32 id);
#define PlaySfx(id) PlaySfx(MariaFight_Sound(id))
#define g_api_PlaySfx(id) g_api.PlaySfx(id)

// She colors the numbers 5 to 8 while the PSP draws her with 12 to 15, that here
// are of Alucard too. See maria_fight.c
extern PlayerDraw g_MariaDraw[];
#define g_PlayerDraw g_MariaDraw

// Her palettes are of the weapon of the right hand too, and go away when it
// loads. Here they are in a part that this stage has empty. PAL_MARIA stays,
// for a table of her asks for its bits, and is only changed when it is drawn.
#define PAL_WPN_OWL PAL_FLAG(0x241)
#define PAL_WPN_TURTLE PAL_FLAG(0x242)
#define PAL_WPN_TURTLE_CRASH PAL_FLAG(0x243)
#define PAL_WPN_CAT PAL_FLAG(0x244)
#define PAL_WPN_CAT_CRASH PAL_FLAG(0x245)
#define PAL_WPN_CARDINAL PAL_FLAG(0x246)
#define PAL_WPN_DRAGON PAL_FLAG(0x247)
#define PAL_WPN_DRAGON_CRASH PAL_FLAG(0x248)
#define PAL_WPN_DOLL PAL_FLAG(0x249)
#define PAL_CRASH PAL_FLAG(0x24A)
void MariaFight_LoadPalette(s32 palette, u16* colors);
#define func_psp_0892667C MariaFight_LoadPalette

// e_chamber.c calls it before it is there
UNUSED static bool PlayerAlucardMetMaria(void);

// for the debug of the PSP
#undef FntPrint
#define FntPrint(...) ((void)0)

#endif
