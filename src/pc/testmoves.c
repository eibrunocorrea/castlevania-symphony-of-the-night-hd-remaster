// SPDX-License-Identifier: AGPL-3.0-or-later
// Acts out a list of moves, so that each one can be photographed from its
// first to its last frame. SOTN_MOVES=file has one command per line:
//   scene name          what follows is about this: names the photographs and
//                       the spot of compare.c
//   photos 2,5,8        save the picture that many frames after the scene, or
//                       after the last "mark"
//   mark                photographs count from here
//   crop w h dy         size of the photographs in PS1 pixels, around the
//                       player and dy lower; the whole screen otherwise
//   keys RD 4           hold these buttons for so many frames: U D L R, S for
//                       square, C circle, X cross, T triangle, 1 L1, 2 R1,
//                       3 L2, 4 R2, s start, e select, . nothing
//   settle              wait until the player stands doing nothing
//   goto 0 21 34 24 597 another stage (hex), room and position
//   pos x y             another position on the screen
//   face l              or r
//   hands 164 16        items on both hands
//   wear 2 48           item on that equipment slot, as when leaving the menu
//   cloak 1 31 9 0 4 9 31  as in the menu of the cloaks: lining of the Reverse
//                       Cloak on the outside, and the colors of the outside
//                       and of the lining of Joseph's Cloak
//   sub 3               subweapon
//   relic 28 3          flags of a relic
//   servant 5           familiar
//   stat hp 10          hp, hpmax, mp, hearts, exp, level, con
//   hurt 8000 20        an attack of that element (hex) hits the player
//   seed 5              of the numbers that the game draws by chance
//   sprites             turn the painted player on or off, as F10 does
//   timer 0 200         one of the timers of the player, see AluTimers
//   entity 35 0 -40 -8  stage entity (hex id, hex params), close to the player
//   dummy 9999 40 0     something with that life to hit, close to the player
//   show 8006 48 2d0 1 39  every pose of a sprite bank from one to another, a
//                       frame each: as it is, the other way, and turned like
//                       both. The bank, its unk5A and the palette are in hex.
//                       Only in a room that loads its pictures
//   flag b1 1           flag of the castle, both in hex
//   bosses              all of them defeated: otherwise their rooms belong
//                       to another stage
//   at 672 60           position in the room, also with the camera there
//   stock               from here on, "changes" tells what is different
//   changes             flags, relics, items and maximums that changed
//   work 672 28 400     hits, jumps at, crouches at and stands on what is at
//                       that place of the room, until something changes
//   lazy                do not draw the frames that are not photographed
//   feel 672 60         what the map is made of there, in room pixels
//   watch 16            log every frame in which that entity of the room is
//                       hit, and what it is
//   tell                log where the player is and what it is doing
#include <game.h>
#include <items.h>
#include <psyz/input.h>
#include <psyz/video.h>
#include <weapon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"
#include "spriteart.h"

bool LoadWeaponPrg(s32 equipIndex);
void InitWeapon(s32 itemSlot);
void CheckWeaponCombo(void);
void UpdateCapePalette(void);
void ApplyJosephsCloakPalette(void);
void func_8010A234(s32 arg0);
void SavePng(const char* path, const u8* rgb, int w, int h);
void Compare_Spot(const char* next);
void TestThings_Stock(void);
void TestThings_Changes(const char* scene);
bool TestThings_Changed(void);
void TestThings_Work(int x, int y, int frame);
extern int Psyz_LabSkipDraw;
unsigned char* Psyz_VideoAllocShadowFrame(int* w, int* h);
extern PfnEntityUpdate* PfnEntityUpdates;
extern s16** D_800A3B70[];

static FILE* script;
static char scene[64] = "inicio";
static int now, mark, busyUntil, settleSince;
static int photos[64], photoCount;
static int cropW, cropH, cropDy;
static u16 held;
static int workX, workY, workStart, workEnd;
static bool lazy;
static int watched = -1;
static int holdX, holdY, holding, lastScroll;

static void Press(u16 buttons) {
    char pad[4] = {0, 0x41, 0, 0}; // digital pad

    pad[2] = ~(buttons >> 8);
    pad[3] = ~buttons;
    Psyz_PadsSet(0, pad, sizeof(pad));
}

static u16 Buttons(const char* s) {
    static const struct {
        char name;
        u16 button;
    } names[] = {
        {'U', PAD_UP},     {'D', PAD_DOWN},   {'L', PAD_LEFT},
        {'R', PAD_RIGHT},  {'S', PAD_SQUARE}, {'C', PAD_CIRCLE},
        {'X', PAD_CROSS},  {'T', PAD_TRIANGLE}, {'1', PAD_L1},
        {'2', PAD_R1},     {'3', PAD_L2},     {'4', PAD_R2},
        {'s', PAD_START},  {'e', PAD_SELECT},
    };
    u16 buttons = 0;
    int i;

    for (; *s; s++) {
        for (i = 0; i < LEN(names); i++) {
            if (names[i].name == *s) {
                buttons |= names[i].button;
            }
        }
    }
    return buttons;
}

// what is around the player, as the crop command says
void TestMoves_Photo(const char* path) {
#ifdef PSYZ_SHADOW_1X
    int w, h, sw, sh, n, x, y, cw, ch, i;
    u8 *big, *one, *cut;

    big = Psyz_VideoAllocCapturedFrame(&w, &h);
    one = Psyz_VideoAllocShadowFrame(&sw, &sh);
    if (big && one) {
        n = h / sh;
        x = (w / n - sw) / 2; // more on each side of the wide screen
        sw = w / n;
        cw = cropW && cropW < sw ? cropW : sw;
        ch = cropH && cropH < sh ? cropH : sh;
        x = MAX(0, MIN(sw - cw, x + PLAYER.posX.i.hi - cw / 2));
        y = MAX(0, MIN(sh - ch, PLAYER.posY.i.hi + cropDy - ch / 2));
        cut = malloc(cw * n * ch * n * 3);
        for (i = 0; i < ch * n; i++) {
            memcpy(cut + i * cw * n * 3, big + ((y * n + i) * w + x * n) * 3,
                   cw * n * 3);
        }
        SavePng(path, cut, cw * n, ch * n);
        free(cut);
    }
    free(big);
    free(one);
#endif
}

static void Photo(void) {
    char path[700];

    snprintf(path, sizeof(path), "%s/%s-%03d.png",
             getenv("SOTN_MOVES_DIR") ? getenv("SOTN_MOVES_DIR") : "shots",
             scene, now - mark);
    TestMoves_Photo(path);
}

static bool InControl(void) {
    return g_GameState == Game_Play && g_GameStep == Play_Default &&
           g_GameEngineStep == Engine_Normal && !g_CutsceneHasControl &&
           !g_IsUsingCd;
}

static Entity* NewEntity(int slot, int dx, int dy) {
    Entity* e = &g_Entities[STAGE_ENTITY_START + slot];

    DestroyEntity(e);
    e->posX = PLAYER.posX;
    e->posY = PLAYER.posY;
    e->posX.i.hi += dx;
    e->posY.i.hi += dy;
    return e;
}

static int dummyDx, dummyDy;

static void Dummy(Entity* self) {
    // stays there whatever happens to it
    self->hitboxState = 3;
    self->flags = 0;
    if (self->hitFlags) {
        INFOF("dummy: hit for %d, element %X, effect %d",
              self->ext.ILLEGAL.s32[0] - self->hitPoints, self->hitParams,
              self->hitFlags);
        self->hitPoints = self->ext.ILLEGAL.s32[0];
        self->hitFlags = 0;
    }
}

static int showFirst, showCount, showSince;

static void Show(Entity* self) {
    const int bank = self->animSet & 0x7FFF;
    s16** poses = self->animSet & 0x8000 ? (s16**)g_api.o.spriteBanks[bank]
                                         : D_800A3B70[bank];
    const int at = now - showSince;
    const int pose = showFirst + at / 4;

    if (at / 4 >= showCount) {
        DestroyEntity(self);
        return;
    }
    self->posX.i.hi = 128;
    self->posY.i.hi = 112;
    self->animCurFrame = poses[pose] ? pose : 0;
    self->facingLeft = at & 1;
    self->drawFlags = at & 2 ? ENTITY_ROTATE : 0;
    self->rotate = pose * 0x47 + 0x123; // never a quarter of a turn
}

// which of the rows of colours of the weapons were on screen in this scene
#define WEAPON_CLUTS 0x110
static u8 rowUsed[N_WEAPON_PAL * 2];

static void LookAtRows(void) {
    Entity* e;
    Primitive* prim;
    int i;

    for (e = g_Entities; e < &g_Entities[STAGE_ENTITY_START]; e++) {
        i = (e->palette & 0x7FFF) - WEAPON_CLUTS;
        if (e->entityId && i >= 0 && i < LEN(rowUsed)) {
            rowUsed[i] = 1;
        }
    }
    for (prim = g_PrimBuf; prim < &g_PrimBuf[MAX_PRIM_COUNT]; prim++) {
        i = prim->clut - WEAPON_CLUTS;
        if (prim->type && !(prim->drawMode & DRAW_HIDE) && i >= 0 &&
            i < LEN(rowUsed)) {
            rowUsed[i] = 1;
        }
    }
}

static void TellRows(void) {
    int i;

    printf("rows: %s", scene);
    for (i = 0; i < LEN(rowUsed); i++) {
        if (rowUsed[i]) {
            printf(" %c%d", i < N_WEAPON_PAL ? 'L' : 'R', i % N_WEAPON_PAL);
        }
    }
    printf("\n");
    memset(rowUsed, 0, sizeof(rowUsed));
}

// true when the rest of the script has to wait for this
static bool Run(char* line) {
    char name[64], text[256];
    int a = 0, b = 0, c = 0, d = 0, e = 0, len;
    Entity* ent;
    char* s;

    if (sscanf(line, "%63s", name) != 1 || name[0] == '#') {
        return false;
    }
    s = strstr(line, name) + strlen(name);
    if (!strcmp(name, "scene")) {
        TellRows();
        sscanf(s, "%63s", scene);
        Compare_Spot(scene);
        printf("moves: %s frame %d\n", scene, now);
        fflush(stdout);
        mark = now;
        photoCount = 0;
    } else if (!strcmp(name, "photos")) {
        photoCount = 0;
        while (photoCount < LEN(photos) && sscanf(s, "%d%n", &a, &len) == 1) {
            photos[photoCount++] = a;
            s += len;
            if (*s++ != ',') {
                break;
            }
        }
    } else if (!strcmp(name, "mark")) {
        mark = now;
    } else if (!strcmp(name, "crop")) {
        sscanf(s, "%d %d %d", &cropW, &cropH, &cropDy);
    } else if (!strcmp(name, "keys")) {
        sscanf(s, "%255s %d", text, &a);
        held = Buttons(text);
        busyUntil = now + a;
        return true;
    } else if (!strcmp(name, "settle")) {
        settleSince = now;
        return true;
    } else if (!strcmp(name, "goto")) {
        sscanf(s, "%x %d %d %d %d", &a, &b, &c, &d, &e);
        QuickSave_Teleport(a, b, c, d, e);
        busyUntil = now + 30;
        settleSince = now;
        return true;
    } else if (!strcmp(name, "pos")) {
        sscanf(s, "%d %d", &a, &b);
        PLAYER.posX.i.hi = a;
        PLAYER.posY.i.hi = b;
    } else if (!strcmp(name, "face")) {
        PLAYER.facingLeft = strchr(s, 'l') != NULL;
    } else if (!strcmp(name, "hands")) {
        sscanf(s, "%d %d", &a, &b);
        g_Status.equipHandCount[a] = g_Status.equipHandCount[b] = 50;
        g_Status.equipment[LEFT_HAND_SLOT] = a;
        g_Status.equipment[RIGHT_HAND_SLOT] = b;
        LoadWeaponPrg(LEFT_HAND_SLOT);
        InitWeapon(LEFT_HAND_SLOT);
        LoadWeaponPrg(RIGHT_HAND_SLOT);
        InitWeapon(RIGHT_HAND_SLOT);
        CheckWeaponCombo();
    } else if (!strcmp(name, "cloak")) {
        s32* rgb = g_Settings.cloakColors;

        sscanf(s, "%d %d %d %d %d %d %d", &a, &rgb[0], &rgb[1], &rgb[2],
               &rgb[3], &rgb[4], &rgb[5]);
        g_Settings.isCloakLiningReversed = a;
        ApplyJosephsCloakPalette();
        UpdateCapePalette();
    } else if (!strcmp(name, "wear")) {
        sscanf(s, "%d %d", &a, &b);
        g_Status.equipment[a] = b;
        UpdateCapePalette();
        func_8010A234(1);
    } else if (!strcmp(name, "sub")) {
        sscanf(s, "%d", &a);
        g_Status.subWeapon = a;
    } else if (!strcmp(name, "relic")) {
        sscanf(s, "%d %d", &a, &b);
        *Exclusivos_GetRelic(a) = b;
    } else if (!strcmp(name, "servant")) {
        sscanf(s, "%d", &a);
        g_Servant = a;
    } else if (!strcmp(name, "stat")) {
        sscanf(s, "%255s %d", text, &a);
        if (!strcmp(text, "hp")) {
            g_Status.hp = a;
        } else if (!strcmp(text, "mp")) {
            g_Status.mp = a;
        } else if (!strcmp(text, "hearts")) {
            g_Status.hearts = a;
        } else if (!strcmp(text, "exp")) {
            g_Status.exp = a;
        } else if (!strcmp(text, "level")) {
            g_Status.level = a;
        } else if (!strcmp(text, "hpmax")) {
            g_Status.hpMax = a;
        } else if (!strcmp(text, "con")) {
            g_Status.statsBase[STAT_CON] = a;
        }
    } else if (!strcmp(name, "hurt")) {
        sscanf(s, "%x %d", &a, &b);
        ent = NewEntity(40, 24, 0);
        PLAYER.unkB8 = ent;
        PLAYER.hitFlags = 1;
        PLAYER.hitParams = a;
        PLAYER.hitPoints = b;
    } else if (!strcmp(name, "seed")) {
        sscanf(s, "%d", &a);
        srand(a);
    } else if (!strcmp(name, "sprites")) {
        SpriteArt_Toggle();
    } else if (!strcmp(name, "timer")) {
        sscanf(s, "%d %d", &a, &b);
        g_Player.timers[a] = b;
    } else if (!strcmp(name, "entity")) {
        sscanf(s, "%x %x %d %d", &a, &b, &c, &d);
        ent = NewEntity(32, c, d);
        ent->entityId = a;
        ent->pfnUpdate = PfnEntityUpdates[a - 1];
        ent->params = b;
    } else if (!strcmp(name, "dummy")) {
        sscanf(s, "%d %d %d", &a, &dummyDx, &dummyDy);
        ent = NewEntity(36, dummyDx, dummyDy);
        ent->entityId = 1;
        ent->pfnUpdate = Dummy;
        ent->enemyId = 1;
        ent->hitboxWidth = 8;
        ent->hitboxHeight = 24;
        ent->hitboxState = 3;
        ent->hitPoints = ent->ext.ILLEGAL.s32[0] = a;
    } else if (!strcmp(name, "show")) {
        sscanf(s, "%x %x %x %d %d", &a, &b, &c, &d, &e);
        ent = NewEntity(36, 0, 0);
        ent->entityId = 1;
        ent->pfnUpdate = Show;
        ent->animSet = a;
        ent->unk5A = b;
        ent->palette = c;
        ent->zPriority = PLAYER.zPriority + 4;
        showFirst = d;
        showCount = e - d + 1;
        showSince = now;
        busyUntil = now + showCount * 4 + 4;
        return true;
    } else if (!strcmp(name, "flag")) {
        sscanf(s, "%x %x", &a, &b);
        g_CastleFlags[a] = b;
    } else if (!strcmp(name, "bosses")) {
        for (a = 0; a < NUM_TIMEATTACK_EVENTS; a++) {
            g_Settings.timeAttackRecords[a] = 1;
        }
    } else if (!strcmp(name, "at")) {
        sscanf(s, "%d %d", &a, &b);
        holdX = a;
        holdY = b;
        holding = 1;
        return true;
    } else if (!strcmp(name, "feel")) {
        Collider col;
        sscanf(s, "%d %d", &a, &b);
        g_api.CheckCollision(a - g_Tilemap.scrollX.i.hi,
                             b - g_Tilemap.scrollY.i.hi, &col, 0);
        printf("moves: %s at %d,%d effects %X\n", scene, a, b, col.effects);
    } else if (!strcmp(name, "lazy")) {
        lazy = true;
    } else if (!strcmp(name, "work")) {
        sscanf(s, "%d %d %d", &workX, &workY, &a);
        workStart = now;
        workEnd = now + a;
        TestThings_Work(workX, workY, 0);
        return true;
    } else if (!strcmp(name, "watch")) {
        sscanf(s, "%d", &watched);
        ent = &g_Entities[STAGE_ENTITY_START + watched];
        printf("moves: %s slot %d is %X at %d,%d step %d, hitbox %d %dx%d "
               "at %d,%d, %d hp, flags %X, player at %d,%d\n",
               scene, watched, ent->entityId, ent->posX.i.hi, ent->posY.i.hi,
               ent->step, ent->hitboxState, ent->hitboxWidth,
               ent->hitboxHeight, ent->hitboxOffX, ent->hitboxOffY,
               ent->hitPoints, ent->flags, PLAYER.posX.i.hi,
               PLAYER.posY.i.hi);
    } else if (!strcmp(name, "stock")) {
        TestThings_Stock();
    } else if (!strcmp(name, "changes")) {
        TestThings_Changes(scene);
    } else if (!strcmp(name, "tell")) {
        printf("moves: %s stage %X room %d,%d at %d,%d step %d.%d hp %d mp %d "
               "hearts %d subweapon %d room x %.2f speed %.4f\n",
               scene, g_StageId, g_Tilemap.left, g_Tilemap.top,
               PLAYER.posX.i.hi, PLAYER.posY.i.hi, PLAYER.step, PLAYER.step_s,
               g_Status.hp, g_Status.mp, g_Status.hearts, g_Status.subWeapon,
               (PLAYER.posX.val + g_Tilemap.scrollX.val) / 65536.0,
               PLAYER.velocityX / 65536.0);
    } else {
        ERRORF("moves: unknown command '%s'", name);
    }
    return false;
}

void TestMoves_OnFrame(int frame) {
    static int start = 60;
    char line[300];
    int i;

    if (!script) {
        if (start < 0 || !getenv("SOTN_MOVES")) {
            return;
        }
        script = fopen(getenv("SOTN_MOVES"), "r");
        if (!script) {
            start = -1;
            return;
        }
    }
    if (!InControl() && start > 0) {
        // titles and menus on the way to the game
        Press(frame % 60 < 4                        ? PAD_START
              : frame % 60 >= 30 && frame % 60 < 34 ? PAD_CROSS
                                                    : 0);
        return;
    }
    if (start > 0) {
        Press(0);
        start--;
        return;
    }
    now = frame;
    LookAtRows();
    if (watched >= 0 && g_Entities[STAGE_ENTITY_START + watched].hitFlags) {
        printf("moves: %s slot %d hit, step %d\n", scene, watched,
               g_Entities[STAGE_ENTITY_START + watched].step);
    }
    for (i = 0; i < photoCount; i++) {
        if (now - mark == photos[i]) {
            Photo();
        }
    }
    if (lazy) {
        Psyz_LabSkipDraw = true;
        for (i = 0; i < photoCount; i++) {
            if (photos[i] >= now - mark && photos[i] - (now - mark) < 5) {
                Psyz_LabSkipDraw = false;
            }
        }
    }
    if (holding) {
        // the camera goes up 4 pixels per frame at most
        PLAYER.posX.i.hi = holdX - g_Tilemap.scrollX.i.hi;
        PLAYER.posY.i.hi = holdY - g_Tilemap.scrollY.i.hi;
        PLAYER.velocityX = PLAYER.velocityY = 0;
        if (lastScroll != g_Tilemap.scrollY.i.hi) {
            lastScroll = g_Tilemap.scrollY.i.hi;
            holding = 1;
        } else if (++holding > 12) {
            holding = 0;
        }
        Press(0);
        return;
    }
    if (busyUntil > now) {
        Press(held);
        return;
    }
    if (workEnd > now) {
        if (!InControl()) {
            Press(now % 30 < 3 ? PAD_CROSS : 0);
        } else if (!TestThings_Changed()) {
            TestThings_Work(workX, workY, now - workStart);
        } else {
            printf("moves: %s worked after %d frames\n", scene,
                   now - workStart);
            workEnd = 0;
            Press(0);
        }
        return;
    }
    held = 0;
    Press(0);
    if (settleSince) {
        if (now - settleSince < 900 &&
            (!InControl() || PLAYER.step_s || g_Player.unk46 ||
             (PLAYER.step != Player_Stand && // the same for Richter
              PLAYER.step != Player_AxearmorStand))) {
            return;
        }
        if (now - settleSince >= 900) {
            printf("moves: STUCK in %s, step %d.%d\n", scene, PLAYER.step,
                   PLAYER.step_s);
        }
        settleSince = 0;
    }
    while (fgets(line, sizeof(line), script)) {
        if (Run(line)) {
            Press(held);
            return;
        }
    }
    TellRows();
    Compare_Spot("fim");
    printf("moves: finished in %d frames\n", frame);
    fflush(NULL);
    _Exit(0);
}
