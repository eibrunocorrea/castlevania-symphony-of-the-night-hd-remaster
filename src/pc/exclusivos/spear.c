// SPDX-License-Identifier: AGPL-3.0-or-later
// Adapted from renanbianchi/sotn-ultimate (AGPL-3.0), modified 2026-12-27: the
// cases that it adds to src/dra/71830.c and d_E294_mod_spear.h, after
// func_060A81DC and func_060A972C of the Saturn's ALUCARD.PRG.
//
// What Alucard does in the two special attacks of his spear: a dash (0x60, back
// and forward) and a thrust that he holds (0x61, down to forward).
#include "../../dra/dra.h"
#include "../../dra/dra_bss.h"

enum { DASH = 0x40 + ATTACK_SPEAR_DASH, THRUST };
enum { LAST_OF_WINDUP = 15, FALLING_ANIM = 0x6C };

// The dash winds up for longer than any swing of the PS1: animations 224 and
// 225 of the disc, that are number 104 and 105 with eleven more frames.
#define HOLD POSE(1, 0xBA, 9)
AnimationFrame g_SpearWindup[] = {
    POSE(1, 0xB9, 9), POSE(1, 0xB9, 9), HOLD, HOLD, HOLD, HOLD, HOLD, HOLD,
    HOLD, HOLD, HOLD, HOLD, HOLD, HOLD, HOLD, HOLD, HOLD, POSE(2, 0xBB, 9),
    POSE(2, 0xBB, 9), POSE(2, 0xBB, 9), POSE(4, 0xBC, 9), POSE(4, 0xBD, 9),
    POSE(4, 0xBE, 9), POSE(8, 0xBF, 9), POSE_END};
AnimationFrame g_SpearDash[] = {
    POSE_UNKNOWN(SPEAR_WINDUP), POSE_UNKNOWN(0x0D), POSE_END};
AnimationFrame g_SpearDashAtEdge[] = {
    POSE_UNKNOWN(SPEAR_WINDUP), POSE_UNKNOWN(0x0E), POSE_END};

static void Fall(void) {
    PLAYER.pose = 5;
    PLAYER.poseTimer = 1;
    PLAYER.ext.player.anim = FALLING_ANIM;
}

// Returns what the step of standing does next.
int Spear_StepStand(void) {
    s32 flags = 0;

    func_8010DFF0(1, 1);
    if (PLAYER.step_s == THRUST) {
        if (D_80139824 > 0) {
            D_80139824--;
        }
        if (PLAYER.pose == 4 && PLAYER.poseTimer == 1 && D_80139824) {
            PLAYER.poseTimer = 2;
        }
        if (PLAYER.pose == 7 || g_Player.padTapped & (PAD_DOWN | PAD_UP) ||
            g_Player.padPressed & (PLAYER.facingLeft ? PAD_RIGHT : PAD_LEFT)) {
            PLAYER.step_s = 0x46; // the rest is a swing
        }
        return 0;
    }
    if (PLAYER.pose < g_Player.unk54 - 6 &&
        g_Player.vram_flag & TOUCHING_GROUND && g_GameTimer & 1) {
        CreateEntFactoryFromEntity(g_CurrentEntity, FACTORY(BP_69, 1), 0);
    }
    if (PLAYER.pose >= g_Player.unk54) {
        g_Player.unk46 &= 0x7FFF;
        flags = 0x19;
    }
    if (PLAYER.poseTimer < 0) {
        flags = 0xF;
    }
    if (PLAYER.pose == LAST_OF_WINDUP &&
        !(g_Player.vram_flag & TOUCHING_GROUND)) {
        Fall();
        PLAYER.step = Player_Jump;
        g_Player.unk44 = 1;
    }
    return flags;
}

// The dash went over an edge. True if there is nothing else to do.
int Spear_StepJump(void) {
    if (PLAYER.step_s != DASH) {
        return false;
    }
    DecelerateX(FIX(1.0 / 16)); // twice what the others slow down
    if (PLAYER.ext.player.anim == FALLING_ANIM) {
        return false;
    }
    if (PLAYER.pose == LAST_OF_WINDUP) {
        Fall();
    }
    return true;
}
