// SPDX-License-Identifier: AGPL-3.0-or-later
#include <game.h>
#include "../ric/ric.h"

static void (*real_player_init)(u16 params);
static void InjectPlayerInit(u16 params) {
    // fixes a bug where g_CurrentEntity is not correctly initialized at init
    g_CurrentEntity = &PLAYER;
    real_player_init(params);
}

void InitPlayerRic(void) {
    g_PlOvl.D_8013C000 = RIC_player.D_8013C000;
    g_PlOvl.D_8013C004 = InjectPlayerInit;
    g_PlOvl.D_8013C008 = RIC_player.D_8013C008;
    g_PlOvl.GetPlayerSensor = RIC_player.GetPlayerSensor;
    real_player_init = RIC_player.D_8013C004;
}

#ifdef USE_PLAYER_MARIA
int MariaPose(int animSet, int pose);
#endif

// Some scenes give the player a frame of Alucard, from 185 to 195, as when he
// finds Dracula. Richter has other drawings there, for when the whip goes
// around him, so he goes on with his own animation instead. The frames that
// the prologue gives him are his. Maria just stands, see MariaPose.
void KeepPlayerPose(void) {
    if (g_PlayableCharacter == PLAYER_RICHTER && g_StageId != STAGE_ST0 &&
        PLAYER.anim && PLAYER.animCurFrame >= 185 &&
        PLAYER.animCurFrame <= 195) {
        PLAYER.animCurFrame = PLAYER.anim[PLAYER.pose].pose & 0x1FF;
    }
#ifdef USE_PLAYER_MARIA
    PLAYER.animCurFrame = MariaPose(PLAYER.animSet, PLAYER.animCurFrame);
#endif
}
