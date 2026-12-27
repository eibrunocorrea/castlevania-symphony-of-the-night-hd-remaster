// SPDX-License-Identifier: AGPL-3.0-or-later
// Adapted from renanbianchi/sotn-ultimate (AGPL-3.0), modified 2026-12-27: the
// numbers of each attack and how the energy grows and flies, after
// mar_attacks.h, that has them from MARIA.PRG.
//
// What the Maria of the Saturn does and the one of the PSP does not, on R2, that
// does nothing with her. Square, triangle and circle stay as they are:
//
//   R2                 kick, standing or crouching
//   R2 in the air      flying kick, that bounces on what it hits. To the front
//                      with left or right, or else straight down
//   R2 held            charges, whatever else she does meanwhile. Let go, it
//                      throws a ball of fire, one of energy or a ray. In the
//                      fourth level there is also a shield in front of her
//   up and R2          the four guardians at once, for many hearts
//   cross              a third jump
//
// The one of the Saturn pays with MP, that this one does not have: here the
// charges take hearts, as all else that she calls.
#include "../../maria/maria.h"
#include "../pc.h"
#include "exclusivos.h"
#include "maria_moves.h"

#include "saturn_items/maria_moves.h" // see tools/port/saturn_maria.py

extern s16* maria_spr[];
extern const int maria_spr_count;
s32 MarCheckFacing(void);
void MarSetAnimation(AnimationFrame* anim);
void MarSetSpeedX(s32 speed);
void MarDecelerateX(s32 speed);
void MarSetStand(s32 velocityX);
void MarSetCrouch(s32 kind, s32 velocityX);
void MarSetJump(s32 setunk44Flag);
void MarSetDoubleJump(void);
void MarSetWeaponParams(Entity* entity, s32 attack, s32 attackElement,
                        s32 hitboxState, s32 nFramesInvincibility,
                        s32 stunFrames, s32 hitEffect, s32 entityRoomIndex);
void func_psp_0892667C(s32 paletteID, u16* paletteData);

#define SPR_COUNT 124 // of the PSP, from 0, without the empty one at the end
#define SHEET_COUNT 116
#define PAGE_X 0x300 // where her own magic loads its pictures, see crash_img
#define PAGE_Y 0x100
#define PAL_ENERGY 0x138 // and 0x139, of Richter

enum {
    KIND_KICK,
    KIND_DIVE,
    KIND_FIRE,
    KIND_BALL,
    KIND_RAY,
    KIND_SHIELD,
    KIND_GUARDIANS,
};
enum { CHARGE_STEP = 100, CHARGE_SHIELD = 370, CHARGE_FULL = 400 };
enum { SHIELD_TIME = 300, RINGS = 4, RING_LIFE = 24 };
#define GUARDIANS_COST 60
#define GUARDIAN_MARK 0x4D4D
#define RAY_SPARKS 24

typedef struct {
    s16 timer, x[4];
} EnergyExt;

typedef struct {
    s16 attack, element, state, invincibility, stun, effect, room;
    s8 x, y;
    u8 w, h;
} Attack;

// standing, crouching (060C21AC), flying (060C21FC) and straight down
static const Attack s_Kicks[] = {
    {30, ELEMENT_HIT, 2, 26, 4, 1, 8, 22, -3, 13, 5},
    {30, ELEMENT_HIT, 2, 26, 4, 1, 8, 18, 23, 13, 6},
    {30, ELEMENT_HIT, 2, 8, 4, 1, 8, 21, 26, 6, 8},
    {30, ELEMENT_HIT, 2, 8, 4, 1, 8, 1, 27, 6, 8},
};
// the poses in which each one hurts (060C21EC)
static const u8 s_KickPoses[][2] = {{3, 7}, {3, 5}};
static const Attack s_Shots[] = {
    {30, ELEMENT_HIT, 2, 16, 4, 0x81, 0x20, 0, 0, 7, 6},
    {40, ELEMENT_HIT, 2, 16, 4, 0x181, 8, 0, 0, 14, 14},
    {45, ELEMENT_HIT, 2, 16, 4, 0x81, 0x20, 0, 0, 0, 8},
};
static const Attack s_Shield = {255, 0, 4, 6, 0, 1, 1, 18, -4, 6, 16};
static const u8 s_Costs[] = {0, 2, 5, 10}; // hearts of each level

static s16* s_AllPoses[SPR_COUNT + LEN(s_Poses)];
static int s_Charge, s_Jumps, s_IsLow;

int MariaMoves_IsOn(void) {
    return g_Exclusivos && g_PlayableCharacter == PLAYER_MARIA;
}

// The new poses go after hers, so that none of those changes its number
void MariaMoves_Init(void) {
    int i;

    s_Charge = s_Jumps = 0;
    if (!MariaMoves_IsOn()) {
        return;
    }
    for (i = 0; i < LEN(s_AllPoses); i++) {
        s_AllPoses[i] = i < SPR_COUNT ? maria_spr[i] : s_Poses[i - SPR_COUNT];
    }
    for (i = 0; i < LEN(s_Sheets); i++) {
        g_PlOvlSpritesheet[SHEET_COUNT + i] = s_Sheets[i];
    }
    ((s16***)g_api.o.spriteBanks)[16] = s_AllPoses;
}

int MariaMoves_GetPoseCount(void) {
    return MariaMoves_IsOn() ? LEN(s_AllPoses) : maria_spr_count;
}

static int GetLevel(void) {
    return s_Charge > CHARGE_SHIELD ? 4 : (s_Charge - 1) / CHARGE_STEP;
}

static Entity* Create(int kind, int params) {
    Entity* e;

    // the places of what hurts, see entity_ranges
    for (e = &g_Entities[0x20]; e < &g_Entities[0x30]; e++) {
        if (!e->entityId) {
            DestroyEntity(e);
            e->entityId = E_MARIA_MOVES;
            e->params = kind | params << 8;
            e->posX.val = PLAYER.posX.val;
            e->posY.val = PLAYER.posY.val;
            e->facingLeft = PLAYER.facingLeft;
            e->zPriority = PLAYER.zPriority;
            return e;
        }
    }
    return NULL;
}

static void SetAttack(Entity* self, const Attack* a) {
    MarSetWeaponParams(self, a->attack, a->element, a->state, a->invincibility,
                       a->stun, a->effect, a->room);
    self->hitboxOffX = a->x;
    self->hitboxOffY = a->y;
    self->hitboxWidth = a->w;
    self->hitboxHeight = a->h;
}

// ---- what she does

static void StartKick(int isLow) {
    s_IsLow = isLow;
    MarSetStep(PL_S_KICK);
    MarSetAnimation(isLow ? s_Move_kick_low : s_Move_kick);
    PLAYER.velocityX = 0;
    g_Player.unk44 = 0;
    g_Player.unk46 = 0;
    g_Player.timers[PL_T_ATTACK] = 4;
    Create(KIND_KICK, isLow);
    g_api.PlaySfx(SFX_BONE_SWORD_SWISH_C);
    MARIA_PLAY_SFX(rand() & 1 ? SFX_VO_MAR_8E8 : SFX_VO_MAR_8E9);
}

static void StartDive(void) {
    const int isAhead = MarCheckFacing() != 0;

    MarSetStep(PL_S_DIVE_KICK);
    MarSetAnimation(isAhead ? s_Move_dive : s_Move_dive_down);
    PLAYER.velocityY = FIX(6);
    PLAYER.velocityX = 0;
    if (isAhead) {
        MarSetSpeedX(FIX(4.5));
    }
    g_Player.unk46 = 0;
    g_Player.timers[PL_T_ATTACK] = 4;
    Create(KIND_DIVE, !isAhead);
    MARIA_PLAY_SFX(SFX_VO_MAR_8EA);
}

static void CallGuardians(void) {
    if (g_Status.hearts < GUARDIANS_COST || g_Player.runDisable) {
        g_api.PlaySfx(SFX_UI_ERROR);
        return;
    }
    if (!Create(KIND_GUARDIANS, 0)) {
        return;
    }
    g_Status.hearts -= GUARDIANS_COST;
    // the wings of the cardinal only stay with her in this step
    MarSetStep(PL_S_CARDINAL_ATTACK);
    MarSetAnimation(D_pspeu_092C0878);
    PLAYER.velocityX = PLAYER.velocityY = 0;
    g_Player.runDisable = 2;
    g_Player.unk46 = 3;
    g_Player.timers[PL_T_10] = 4;
    g_api.PlaySfx(SFX_WEAPON_APPEAR);
    MARIA_PLAY_SFX(SFX_VO_MAR_8F0);
}

static void LoadEnergy(void) {
    RECT rect = {PAGE_X, PAGE_Y, 32, 128};
    int i;

    LoadImage(&rect, (u_long*)s_EnergyPage);
    for (i = 0; i < LEN(s_EnergyColors); i++) {
        func_psp_0892667C(PAL_ENERGY + i, s_EnergyColors[i]);
    }
}

static void Shoot(int level) {
    level = MIN(level, 3);
    if (!level || g_Status.hearts < s_Costs[level]) {
        if (level) {
            g_api.PlaySfx(SFX_UI_ERROR);
        }
        return;
    }
    switch (PLAYER.step) {
    case PL_S_STAND:
    case PL_S_WALK:
        PLAYER.step = PL_S_STAND;
        PLAYER.step_s = 0;
        MarSetAnimation(mar_80155588);
        PLAYER.velocityX = 0;
        break;
    case PL_S_CROUCH:
        MarSetAnimation(mar_801555A8);
        PLAYER.velocityX = 0;
        break;
    case PL_S_JUMP:
    case PL_S_FALL:
        PLAYER.step = PL_S_JUMP;
        MarSetAnimation(mar_801555C8);
        break;
    default:
        return;
    }
    if (!Create(KIND_FIRE + level - 1, PLAYER.step == PL_S_CROUCH)) {
        return;
    }
    LoadEnergy();
    g_Status.hearts -= s_Costs[level];
    g_Player.timers[PL_T_ATTACK] = 4;
    MARIA_PLAY_SFX(SFX_VO_MAR_ATTACK_C);
}

// She glows more and more, each level in its color
static void Glow(int level) {
    static const u8 colors[][3] = {
        {0x60, 0x80, 0xFF}, {0x60, 0xFF, 0xFF}, {0xFF, 0xE0, 0x60},
        {0xFF, 0xFF, 0xFF}};
    PlayerDraw* draw = &g_PlayerDraw[0];
    static int wasOn;
    int wave = abs((int)(g_GameTimer & 15) - 8); // 8 to 0 and back
    u8 c[3];
    int i;

    if (!level) {
        if (wasOn) {
            draw->enableColorBlend = 0;
            wasOn = 0;
        }
        return;
    }
    for (i = 0; i < 3; i++) {
        c[i] = 0x80 + (colors[level - 1][i] - 0x80) * wave / 8;
    }
    draw->r0 = draw->r1 = draw->r2 = draw->r3 = c[0];
    draw->g0 = draw->g1 = draw->g2 = draw->g3 = c[1];
    draw->b0 = draw->b1 = draw->b2 = draw->b3 = c[2];
    draw->enableColorBlend = wasOn = 1;
}

// Every frame that she may act, before the step that she is in. Not when she is
// hit or falls dead, that lose the charge
void MariaMoves_Update(void) {
    const int isGround = PLAYER.step == PL_S_STAND || PLAYER.step == PL_S_WALK ||
                         PLAYER.step == PL_S_CROUCH;
    const int isAir = PLAYER.step == PL_S_JUMP || PLAYER.step == PL_S_FALL;
    int before;

    if (!MariaMoves_IsOn()) {
        return;
    }
    if (isGround || PLAYER.step == PL_S_HIT) {
        s_Jumps = 0;
    }
    if (PLAYER.step == PL_S_HIT || PLAYER.step == PL_S_BOSS_GRAB ||
        PLAYER.step == PL_S_DEAD) {
        s_Charge = 0;
        Glow(0);
        return;
    }
    if (g_Player.padPressed & PAD_R2) {
        before = GetLevel();
        if (s_Charge < CHARGE_FULL &&
            (s_Charge || g_Player.padTapped & PAD_R2)) {
            s_Charge++;
        }
        if (GetLevel() > before) {
            g_api.PlaySfx(SFX_UI_SUBWEAPON_TINK);
            if (GetLevel() == 4) {
                Create(KIND_SHIELD, 0);
            }
        }
    } else if (s_Charge) {
        before = GetLevel();
        s_Charge = 0;
        Shoot(before);
    }
    Glow(s_Charge ? GetLevel() : 0);
    if (!(g_Player.padTapped & PAD_R2) || g_Player.unk72) {
        return;
    }
    if (isGround && g_Player.vram_flag & TOUCHING_GROUND) {
        if (g_Player.padPressed & PAD_UP) {
            s_Charge = 0;
            CallGuardians();
        } else {
            StartKick(PLAYER.step == PL_S_CROUCH && PLAYER.step_s != 2);
        }
    } else if (isAir) {
        StartDive();
    }
}

// Whether there is one more after the double jump
int MariaMoves_JumpAgain(void) {
    if (!MariaMoves_IsOn() || s_Jumps || g_Player.padPressed & PAD_DOWN) {
        return false;
    }
    s_Jumps++;
    MarSetDoubleJump();
    return true;
}

void MariaMoves_StepKick(void) {
    if (MarCheckInput(CHECK_FALL)) {
        return;
    }
    MarDecelerateX(FIX(0.125));
    if (PLAYER.poseTimer >= 0) {
        return;
    }
    if (!PLAYER.step_s) {
        PLAYER.step_s = 1;
        MarSetAnimation(s_IsLow ? s_Move_kick_low_back : s_Move_kick_back);
    } else if (s_IsLow) {
        MarSetCrouch(0, 0);
    } else {
        MarSetStand(0);
    }
}

int MariaMoves_IsKickLow(void) { return s_IsLow; }

void MariaMoves_StepDive(void) {
    if (g_Player.unk44 & 0x80) { // it hit something
        g_Player.unk44 = 0;
        s_Jumps = 0;
        MarSetJump(1);
        if (!(g_Player.padPressed & PAD_CROSS)) {
            PLAYER.velocityY = FIX(-4.25);
        }
        g_Player.unk44 |= 0x40;
        return;
    }
    if (PLAYER.poseTimer < 0) {
        PLAYER.pose = PLAYER.poseTimer = 0;
    }
    if (MarCheckInput(CHECK_GROUND)) {
        MarCreateEntFactoryFromEntity(g_CurrentEntity, BP_SKID_SMOKE, 0);
    }
}

// ---- what comes out of it

static void FollowPlayer(Entity* self) {
    self->posX.i.hi = PLAYER.posX.i.hi;
    self->posY.i.hi = PLAYER.posY.i.hi;
    self->facingLeft = PLAYER.facingLeft;
}

static void UpdateKick(Entity* self) {
    const u8* poses = s_KickPoses[self->params >> 8];

    if (PLAYER.step != PL_S_KICK || PLAYER.step_s) {
        DestroyEntity(self);
        return;
    }
    FollowPlayer(self);
    self->flags =
        FLAG_KEEP_ALIVE_OFFCAMERA | FLAG_POS_PLAYER_LOCKED | FLAG_UNK_20000;
    if (!self->step) {
        if (PLAYER.pose >= poses[0]) {
            SetAttack(self, &s_Kicks[self->params >> 8]);
            self->step++;
        }
    } else if (PLAYER.pose > poses[1]) {
        DestroyEntity(self);
    }
}

static void UpdateDive(Entity* self) {
    if (PLAYER.step != PL_S_DIVE_KICK) {
        DestroyEntity(self);
        return;
    }
    FollowPlayer(self);
    self->flags =
        FLAG_KEEP_ALIVE_OFFCAMERA | FLAG_POS_PLAYER_LOCKED | FLAG_UNK_20000;
    if (!self->step) {
        SetAttack(self, &s_Kicks[2 + (self->params >> 8)]);
        self->step++;
    } else if (self->hitFlags == 1) {
        g_Player.unk44 |= 0x80;
    }
    self->hitFlags = 0;
}

// From her hand
static void PlaceShot(Entity* self) {
    const int isLow = self->params >> 8;

    self->posX.i.hi = PLAYER.posX.i.hi + (PLAYER.facingLeft ? -24 : 24);
    self->posY.i.hi = PLAYER.posY.i.hi + (isLow ? 7 : -9);
    self->facingLeft = PLAYER.facingLeft;
}

static bool MakePrims(Entity* self, int type, int count) {
    self->primIndex = g_api.AllocPrimitives(type, count);
    if (self->primIndex == -1) {
        DestroyEntity(self);
        return false;
    }
    self->flags = FLAG_HAS_PRIMS;
    return true;
}

// one of the pictures, that all look to the left, as big as scale: 0x100 is 1
static void ShowEnergy(
    Primitive* prim, int pose, int x, int y, int isLeft, int w, int h) {
    const s8* e = s_Energy[pose];
    const int side = isLeft ? 1 : -1;
    const int x0 = x + e[4] * w / 0x100 * side;
    const int x1 = x + (e[4] + e[2]) * w / 0x100 * side;
    const int y0 = y + e[5] * h / 0x100, y1 = y + (e[5] + e[3]) * h / 0x100;

    prim->x0 = prim->x2 = x0;
    prim->x1 = prim->x3 = x1;
    prim->y0 = prim->y1 = y0;
    prim->y2 = prim->y3 = y1;
    prim->u0 = prim->u2 = (u8)e[0];
    prim->u1 = prim->u3 = (u8)e[0] + e[2];
    prim->v0 = prim->v1 = (u8)e[1];
    prim->v2 = prim->v3 = (u8)e[1] + e[3];
    prim->clut = PAL_ENERGY + e[6];
    prim->tpage = 0x10 + PAGE_X / 64;
}

// The first two levels: one grows as it goes, the other leaves copies behind
static void UpdateBall(Entity* self) {
    const int isFire = (self->params & 0xFF) == KIND_FIRE;
    EnergyExt* ext = (EnergyExt*)&self->ext;
    Primitive* prim;
    int i, at, light;

    if (!self->step) {
        // she throws it when her arm is out
        PlaceShot(self);
        if (PLAYER.step == PL_S_HIT) {
            DestroyEntity(self);
            return;
        }
        if (++ext->timer < 6) {
            return;
        }
        if (!MakePrims(self, PRIM_GT4, isFire ? 1 : 4)) {
            return;
        }
        self->flags |= FLAG_KEEP_ALIVE_OFFCAMERA;
        SetAttack(self, &s_Shots[isFire ? 0 : 1]);
        self->velocityX = self->facingLeft ? FIX(-3.4) : FIX(3.4);
        ext->timer = 0;
        for (prim = &g_PrimBuf[self->primIndex]; prim; prim = prim->next) {
            prim->drawMode = DRAW_HIDE;
        }
        g_api.PlaySfx(
            isFire ? SFX_FIREBALL_SHOT_B : SFX_MAGIC_WEAPON_APPEAR_A);
        self->step++;
    }
    if (isFire && self->hitFlags) {
        DestroyEntity(self);
        return;
    }
    self->hitFlags = 0;
    self->posX.val += self->velocityX;
    if (self->posX.i.hi < SCREEN_LEFT - 40 ||
        self->posX.i.hi > SCREEN_RIGHT + 40) {
        DestroyEntity(self);
        return;
    }
    ext->timer++;
    for (i = 3; i; i--) {
        ext->x[i] = ext->x[i - 1];
    }
    ext->x[0] = self->posX.i.hi;
    for (prim = &g_PrimBuf[self->primIndex], i = 0; prim;
         prim = prim->next, i++) {
        // the copies are where it was a few frames before
        at = self->posX.i.hi - self->velocityX / 0x10000 * 5 * i;
        light = 0x80 - i * 0x20;
        if (isFire) {
            const int grown = 0x40 + ext->timer * 0x10;

            ShowEnergy(prim, ext->timer & 7, at, self->posY.i.hi,
                       self->facingLeft, MIN(grown, 0x180), MIN(grown, 0x100));
        } else {
            ShowEnergy(prim, 8 + (ext->timer / 2 - i & 3), at, self->posY.i.hi,
                       self->facingLeft, 0x100, 0x100);
        }
        PGREY(prim, 0) = PGREY(prim, 1) = PGREY(prim, 2) = PGREY(prim, 3) =
            light;
        prim->priority = PLAYER.zPriority + 2 - i;
        prim->drawMode = DRAW_TPAGE | DRAW_TPAGE2 | DRAW_TRANSP | DRAW_COLORS;
        if (ext->timer <= i * 5) {
            prim->drawMode = DRAW_HIDE;
        }
    }
}

// The third: from her hand to the end of the screen, thinner and thinner, with
// two sparks around it
static void UpdateRay(Entity* self) {
    EnergyExt* ext = (EnergyExt*)&self->ext;
    const int side = self->facingLeft ? -1 : 1;
    Primitive* prim;
    int i, end, thick, x, y;

    if (!self->step) {
        PlaceShot(self);
        if (PLAYER.step == PL_S_HIT) {
            DestroyEntity(self);
            return;
        }
        if (++ext->timer < 6) {
            return;
        }
        if (!MakePrims(self, PRIM_G4, 2 + RAY_SPARKS * 2)) {
            return;
        }
        self->flags |= FLAG_KEEP_ALIVE_OFFCAMERA;
        ext->timer = 0;
        SetAttack(self, &s_Shots[2]);
        g_api.PlaySfx(SFX_THUNDER_B);
        self->step++;
    }
    if (++ext->timer > 16) {
        DestroyEntity(self);
        return;
    }
    end = self->facingLeft ? SCREEN_LEFT : SCREEN_RIGHT;
    self->hitboxWidth = MIN(abs(end - self->posX.i.hi) / 2, 255);
    self->hitboxOffX = self->hitboxWidth;
    thick = 5 - (ext->timer + 3) / 4;
    for (prim = &g_PrimBuf[self->primIndex], i = 0; prim;
         prim = prim->next, i++) {
        prim->priority = PLAYER.zPriority + 2;
        prim->drawMode = DRAW_DEFAULT;
        if (i < 2) { // white at the edges
            prim->x0 = prim->x2 = self->posX.i.hi;
            prim->x1 = prim->x3 = end;
            prim->y0 = prim->y1 = self->posY.i.hi + (i ? thick : -thick);
            prim->y2 = prim->y3 = self->posY.i.hi;
            PGREY(prim, 0) = PGREY(prim, 1) = 0xFF;
            prim->r2 = prim->r3 = 0xF8;
            prim->g2 = prim->g3 = 0x70;
            prim->b2 = prim->b3 = 0x90;
            continue;
        }
        // half a wave between the two
        x = (i - 2) % RAY_SPARKS;
        y = i - 2 < RAY_SPARKS ? 0 : 0x800;
        prim->x0 = prim->x2 = self->posX.i.hi + side * x * 6;
        prim->x1 = prim->x3 = self->posX.i.hi + side * (x + 1) * 6;
        prim->y0 = self->posY.i.hi + (rsin(y + x * 0x100) >> 8);
        prim->y1 = self->posY.i.hi + (rsin(y + (x + 1) * 0x100) >> 8);
        prim->y2 = prim->y0 + 1;
        prim->y3 = prim->y1 + 1;
        PGREY(prim, 0) = PGREY(prim, 1) = PGREY(prim, 2) = PGREY(prim, 3) =
            0xFF - ext->timer * 14;
        prim->b0 = prim->b1 = prim->b2 = prim->b3 = 0xFF;
        prim->drawMode = DRAW_TPAGE | DRAW_TPAGE2 | DRAW_TRANSP;
        if (side * (end - prim->x0) <= 0) {
            prim->drawMode = DRAW_HIDE;
        }
    }
}

// The fourth: stops shots in front of her while she keeps the charge, and a
// while after that. Diamonds come out of it one after the other
static void UpdateShield(Entity* self) {
    EnergyExt* ext = (EnergyExt*)&self->ext;
    Primitive* prim;
    int i, age, w, h, x, y;

    FollowPlayer(self);
    if (!self->step) {
        if (!MakePrims(self, PRIM_LINE_G2, RINGS * 4)) {
            return;
        }
        self->flags |=
            FLAG_POS_PLAYER_LOCKED | FLAG_UNK_20000 | FLAG_KEEP_ALIVE_OFFCAMERA;
        SetAttack(self, &s_Shield);
        ext->x[0] = SHIELD_TIME;
        g_api.PlaySfx(SFX_MAGIC_SWITCH);
        self->step++;
    }
    if (PLAYER.step == PL_S_HIT || PLAYER.step == PL_S_DEAD ||
        (GetLevel() < 4 && --ext->x[0] < 0)) {
        DestroyEntity(self);
        return;
    }
    self->hitFlags = 0;
    ext->timer++;
    x = self->posX.i.hi + (self->facingLeft ? -18 : 18);
    y = self->posY.i.hi - 4;
    for (prim = &g_PrimBuf[self->primIndex], i = 0; prim;
         prim = prim->next, i++) {
        age = ext->timer - i / 4 * (RING_LIFE / RINGS);
        prim->drawMode = age < 0 ? DRAW_HIDE : DRAW_TPAGE | DRAW_TRANSP;
        prim->drawMode |= age < 0 ? 0 : DRAW_TPAGE2;
        age %= RING_LIFE;
        w = age * 10 / RING_LIFE;
        h = age * 22 / RING_LIFE;
        prim->x0 = x;
        prim->y0 = y + (i & 1 ? h : -h);
        prim->x1 = x + (i & 2 ? w : -w);
        prim->y1 = y;
        prim->r0 = prim->g0 = prim->r1 = prim->g1 =
            0xA0 * (RING_LIFE - age) / RING_LIFE;
        prim->b0 = prim->b1 = 0xF8 * (RING_LIFE - age / 2) / RING_LIFE;
        prim->priority = PLAYER.zPriority + 4;
    }
}

// The four at once: the wings around her, the turtle on her, and the tiger and
// the dragon to both sides. Each one is the same as when it comes alone, but
// hurts three times as much
static void UpdateGuardians(Entity* self) {
    static const u8 calls[][2] = {
        {BP_CARDINAL_ATTACK, 0}, {BP_TURTLE_ATTACK, 0}, {BP_CAT_ATTACK, 4},
        {BP_DRAGON_ATTACK, 8},   {BP_CAT_ATTACK, 28},   {BP_DRAGON_ATTACK, 32},
    };
    EnergyExt* ext = (EnergyExt*)&self->ext;
    Entity* e;
    int i;

    self->flags = FLAG_KEEP_ALIVE_OFFCAMERA;
    if (PLAYER.step == PL_S_HIT || PLAYER.step == PL_S_DEAD) {
        DestroyEntity(self);
        return;
    }
    MarSetInvincibilityFrames(1, 16);
    for (i = 0; i < LEN(calls); i++) {
        if (ext->timer == calls[i][1]) {
            MarCreateEntFactoryFromEntity(&PLAYER, calls[i][0], 0);
        }
    }
    // the ones that just came
    for (e = &g_Entities[0x20]; e < &g_Entities[0x30]; e++) {
        if (!e->step || e->ext.mariaCat.unkB0 == GUARDIAN_MARK) {
            continue;
        }
        if (e->entityId == E_CAT_ATTACK || e->entityId == E_DRAGON_ATTACK) {
            i = e->entityId == E_CAT_ATTACK ? 0 : 1;
            if (ext->x[i]++) { // the second goes the other way
                e->facingLeft ^= 1;
                e->posX.i.hi = 2 * PLAYER.posX.i.hi - e->posX.i.hi;
            }
        } else if (e->entityId != E_CARDINAL_ATTACK) {
            continue;
        }
        e->attack *= 3;
        e->ext.mariaCat.unkB0 = GUARDIAN_MARK;
    }
    if (++ext->timer > 100) {
        DestroyEntity(self);
    }
}

void MariaMoves_Entity(Entity* self) {
    switch (self->params & 0xFF) {
    case KIND_KICK:
        UpdateKick(self);
        break;
    case KIND_DIVE:
        UpdateDive(self);
        break;
    case KIND_FIRE:
    case KIND_BALL:
        UpdateBall(self);
        break;
    case KIND_RAY:
        UpdateRay(self);
        break;
    case KIND_SHIELD:
        UpdateShield(self);
        break;
    case KIND_GUARDIANS:
        UpdateGuardians(self);
        break;
    }
}
