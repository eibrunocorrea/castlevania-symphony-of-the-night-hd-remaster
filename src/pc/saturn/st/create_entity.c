// SPDX-License-Identifier: AGPL-3.0-or-later
#include "satst.h"

#include "../../../st/pfn_entity_update.h"
#undef OBJ_LAYOUT_HORIZONTAL
#undef OBJ_LAYOUT_VERTICAL
#define OBJ_LAYOUT_HORIZONTAL g_pStObjLayoutHorizontal
#define OBJ_LAYOUT_VERTICAL g_pStObjLayoutVertical
extern LayoutEntity** g_pStObjLayoutHorizontal;
extern LayoutEntity** g_pStObjLayoutVertical;
#include "../../../st/create_entity.h"
