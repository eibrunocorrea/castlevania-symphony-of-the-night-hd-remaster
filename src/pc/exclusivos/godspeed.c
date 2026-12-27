// SPDX-License-Identifier: AGPL-3.0-or-later
// God Speed Shoes, the relic 30 of the Saturn: walk, let go and walk again at
// once, and Alucard runs. After func_060A5938, func_060A59E0, func_060A5AF0,
// func_060A5B94, func_060A96A0 and func_060A972C of its ALUCARD.PRG.
//
// The Saturn has a step of its own for the run. Here it is the step of the
// walk with a mark, since doors, enemies and weapons ask for that one.
#include "../../dra/dra.h"

// the Saturn shows 320 dots where this shows 256, and walks at 1.875 to our 1.5
#define RUN_SPEED FIX(2.8125 * 256 / 320)
#define RUN_JUMP 0x200 // of g_Player.unk44, the jump that came from a run

static s32 g_TapTimer;
static bool g_IsRunning;

static bool HasShoes(void) {
    return g_Status.godspeed & RELIC_FLAG_ACTIVE && !g_Player.runDisable;
}

int Godspeed_IsRunning(void) {
    return g_IsRunning && PLAYER.step == Player_Walk;
}

void Godspeed_CloseWindow(void) { g_TapTimer = 0; }

void Godspeed_Tick(void) {
    if (g_TapTimer) {
        g_TapTimer--;
    }
}

static void Run(void) {
    g_IsRunning = true;
    g_Player.unk44 = 0;
    SetPlayerStep(Player_Walk);
    SetPlayerAnim(13);
    SetSpeedX(RUN_SPEED);
    PLAYER.velocityY = 0;
    CreateEntFactoryFromEntity(g_CurrentEntity, FACTORY(BP_1, 5), 0);
}

// The walk is about to start. True if it is a run instead.
int Godspeed_StartWalk(void) {
    g_IsRunning = false;
    if (g_TapTimer && HasShoes()) {
        Run();
        return true;
    }
    g_TapTimer = 12;
    return false;
}

// Back on the ground with the walk still held.
int Godspeed_Land(void) {
    if (g_Player.unk44 & RUN_JUMP && HasShoes()) {
        Run();
        return true;
    }
    return false;
}

// True if the step of the walk has nothing else to do.
int Godspeed_Step(void) {
    if (!Godspeed_IsRunning()) {
        return false;
    }
    if (g_Player.runDisable) {
        func_8010E6AC(false);
        return true;
    }
    g_TapTimer = 8;
    // the Saturn has the same poses, for two frames each
    if (PLAYER.ext.player.anim == 13 && PLAYER.poseTimer > 2) {
        PLAYER.poseTimer = 2;
    }
    if (func_8010FDF8(0x4301C) == 0) {
        DecelerateX(FIX(0.125));
        if (CheckMoveDirection() == 0) {
            func_8010E570(0);
        } else if (PLAYER.step_s == 0) {
            SetSpeedX(RUN_SPEED);
        }
    }
    return true;
}

// Call it before the step changes to the one of the jump.
int Godspeed_GetJumpSpeed(void) {
    return Godspeed_IsRunning() ? RUN_SPEED : FIX(1.5);
}

void Godspeed_MarkJump(int wasRunning) {
    if (wasRunning) {
        g_Player.unk44 |= RUN_JUMP | 0x10;
    }
}

int Godspeed_GetAirSpeed(void) {
    return g_Player.unk44 & RUN_JUMP ? RUN_SPEED : FIX(1.5);
}

// Turned around or let go in the air.
void Godspeed_EndJump(void) { g_Player.unk44 &= ~(RUN_JUMP | 0x10); }
