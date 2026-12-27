// SPDX-License-Identifier: AGPL-3.0-or-later
// The names of the two areas, shown as the ones of all the others instead of
// the signs of the Saturn, that are also in Japanese and move on their own way.
#include "satst.h"
#include "../../pc.h"

#include "titles.h"

// the marks that the Saturn leaves for the same, and that the PS1 does not use
#define STAGE_FLAG (g_StageId == STAGE_ID_SATURN_15 ? 0xF0 : 0xF8)
#define EntityStageNamePopup EntityCastleSign
#include "../../../st/e_stage_name_us.h"
#undef EntityStageNamePopup

void EntityStageNamePopup(Entity* self) {
    RECT rect = {64, 256, 32, 128}; // where the sign takes its picture from

    if (!self->step) {
        LoadImage(&rect, (u_long*)(g_StageId == STAGE_ID_SATURN_15
                                       ? s_Title_garden
                                       : s_Title_prison));
    }
    EntityCastleSign(self);
}
