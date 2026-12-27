// SPDX-License-Identifier: AGPL-3.0-or-later
#include <common.h>

u16 D_us_8018A08C[] = {
#include "gen/D_us_8018A08C.h"
};
u16 D_us_8018A14C[] = {
#include "gen/D_us_8018A14C.h"
#ifdef FIX_UB
// 0x1A0 colors are copied, which takes the first ones of the next palette
#include "gen/D_us_8018A44C.h"
#endif
};
u16 D_us_8018A44C[] = {
#include "gen/D_us_8018A44C.h"
};
u16 D_us_8018A64C[] = {
#include "gen/D_us_8018A64C.h"
};
