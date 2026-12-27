// SPDX-License-Identifier: AGPL-3.0-or-later
// Opens, breaks and takes the things of the castle, one at a time.
// SOTN_THINGS=file has one of them per line, as they are in the room layouts:
//   stage left top x y id slot params name
// with the stage and the numbers of the entity in hex, but for its slot. For
// each one: go close to it, use it like a player would (hit it, stand on it,
// push it, jump, press up), say what changed, leave, come back and say whether
// it stayed like that. Photographs go to SOTN_THINGS_DIR, "shots" by default:
// before, some while it happens, after it and after coming back.
//   SOTN_THINGS_TIME=500   frames to try before giving up on one
// Meant to go without --kit, so that the inventory starts empty: the relics
// that are not the one being taken are given here.
#include <game.h>
#include <items.h>
#include <psyz/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"

bool LoadWeaponPrg(s32 equipIndex);
void InitWeapon(s32 itemSlot);
void TestMoves_Photo(const char* path);
void CheckWeaponCombo(void);
extern Lba g_StagesLba[];

// the runtime of build/lab has its own: nothing is drawn between photographs,
// which is most of the time that a test takes
__attribute__((weak)) int Psyz_LabSkipDraw;

typedef struct {
    int stage, left, top, x, y, id, slot, params;
    char name[64];
} Thing;

typedef struct {
    u8 flags[0x180]; // of the castle, without the ones about enemies
    u8 relics[NUM_RELICS];
    u8 hands[NUM_HAND_ITEMS], body[NUM_BODY_ITEMS];
    int hpMax, heartsMax, subWeapon, gold, hearts;
} Owned;

enum { NEXT, ARRIVE, PLACE, USE, ENJOY, LEAVE, BACK };
static FILE* list;
static Thing thing;
static Owned before, after;
static int step, since, patience = 500, number;
static bool seen, gone, changed;
static char what[600];

static void Press(u16 buttons) {
    char pad[4] = {0, 0x41, 0, 0}; // digital pad

    pad[2] = ~(buttons >> 8);
    pad[3] = ~buttons;
    Psyz_PadsSet(0, pad, sizeof(pad));
}

static void Photo(const char* when) {
    char path[600];

    snprintf(path, sizeof(path), "%s/%03d_%s-%s.png",
             getenv("SOTN_THINGS_DIR") ? getenv("SOTN_THINGS_DIR") : "shots",
             number, thing.name, when);
    TestMoves_Photo(path);
}

static bool InControl(void) {
    return g_GameState == Game_Play && g_GameStep == Play_Default &&
           g_GameEngineStep == Engine_Normal && !g_CutsceneHasControl &&
           !g_IsUsingCd;
}

static void TakeStock(Owned* o) {
    // these are about having been in a stage, or change by themselves
    static const u8 byItself[] = {
        NULL_STAGE_FLAG, NO1_WEATHER,    NO1_BIRD_CYCLE,   NO1_STAGE_FLAG,
        NO2_STAGE_FLAG,  NO3_STAGE_FLAG, CASTLE_TURNED_ON, CAT_STAGE_FLAG,
        CHI_STAGE_FLAG,  DAI_STAGE_FLAG, LIB_STAGE_FLAG,   NZ0_STAGE_FLAG,
        TOP_STAGE_FLAG,  NZ1_STAGE_FLAG, ARE_STAGE_FLAG,   NO4_STAGE_FLAG,
        DRE_STAGE_FLAG};
    int i;

    memcpy(o->flags, g_CastleFlags, sizeof(o->flags));
    for (i = 0; i < LEN(byItself); i++) {
        o->flags[byItself[i]] = 0;
    }
    memcpy(o->relics, g_Status.relics, sizeof(o->relics));
    memcpy(o->hands, g_Status.equipHandCount, sizeof(o->hands));
    memcpy(o->body, g_Status.equipBodyCount, sizeof(o->body));
    o->hpMax = g_Status.hpMax;
    o->heartsMax = g_Status.heartsMax;
    o->subWeapon = g_Status.subWeapon;
    o->gold = g_Status.gold;
    o->hearts = g_Status.hearts;
}

static void Note(const char* kind, int which, int from, int to) {
    int len = strlen(what);

    snprintf(what + len, sizeof(what) - len, " %s%X:%X>%X", kind, which, from,
             to);
}

// lists what is different in b, and tells whether anything that lasts is
static bool Differs(const Owned* a, const Owned* b) {
    bool lasting = false;
    int i;

    what[0] = 0;
    for (i = 0; i < LEN(a->flags); i++) {
        if (a->flags[i] != b->flags[i]) {
            Note("bandeira", i, a->flags[i], b->flags[i]);
            lasting = true;
        }
    }
    for (i = 0; i < LEN(a->relics); i++) {
        if (a->relics[i] != b->relics[i]) {
            Note("reliquia", i, a->relics[i], b->relics[i]);
            lasting = true;
        }
    }
    for (i = 0; i < LEN(a->hands); i++) {
        if (b->hands[i] > a->hands[i]) {
            Note("item", i, a->hands[i], b->hands[i]);
            lasting = true;
        }
    }
    for (i = 0; i < LEN(a->body); i++) {
        if (b->body[i] > a->body[i]) {
            Note("roupa", i, a->body[i], b->body[i]);
            lasting = true;
        }
    }
    if (a->hpMax != b->hpMax) {
        Note("vidamax", 0, a->hpMax, b->hpMax);
        lasting = true;
    }
    if (a->heartsMax != b->heartsMax) {
        Note("coracoesmax", 0, a->heartsMax, b->heartsMax);
        lasting = true;
    }
    if (a->subWeapon != b->subWeapon) {
        Note("subarma", 0, a->subWeapon, b->subWeapon);
        lasting = true;
    }
    if (b->gold > a->gold) {
        Note("ouro", 0, a->gold, b->gold);
    }
    if (b->hearts > a->hearts) {
        Note("coracoes", 0, a->hearts, b->hearts);
    }
    return lasting;
}

// for testmoves.c
void TestThings_Stock(void) { TakeStock(&before); }

bool TestThings_Changed(void) {
    TakeStock(&after);
    return Differs(&before, &after);
}

void TestThings_Changes(const char* scene) {
    TakeStock(&after);
    Differs(&before, &after);
    printf("moves: %s changed:%s\n", scene, what);
}

static Entity* Find(void) {
    Entity* e = &g_Entities[STAGE_ENTITY_START + thing.slot];

    return e->entityId == thing.id ? e : NULL;
}

static bool Solid(int x, int y) {
    Collider col;

    g_api.CheckCollision(x, y, &col, 0);
    return (col.effects &
            (EFFECT_BLOCK | EFFECT_SOLID_FROM_ABOVE | EFFECT_MIST_ONLY)) != 0;
}

// the thing can be inside of a wall: find a free place around it
static void Place(void) {
    static const s8 spots[][2] = {
        {-28, 0},   {28, 0},    {-28, -12}, {28, -12}, {-28, -20},
        {28, -20},  {-28, -30}, {28, -30},  {0, -40},  {-44, 0},
        {44, 0},    {-44, 24},  {44, 24},   {0, 44},   {-60, 0},  {60, 0},
        {-28, -48}, {28, -48},  {-28, 48},  {28, 48},  {-76, 0},  {76, 0},
        {-60, 48},  {60, 48},   {0, -76},   {0, 76},   {-100, 0}, {100, 0},
        {-60, -60}, {60, -60},  {-100, 60}, {100, 60}, {-120, 0}, {120, 0}};
    int i, x, y;

    for (i = 0; i < LEN(spots); i++) {
        x = thing.x - g_Tilemap.scrollX.i.hi + spots[i][0];
        y = thing.y - g_Tilemap.scrollY.i.hi + spots[i][1];
        if (x < 8 || x > 248 || y < 24 || y > 200) {
            continue;
        }
        if (!Solid(x, y - 20) && !Solid(x, y) && !Solid(x, y + 14) &&
            !Solid(x, y + 23) &&
            !Solid(x - 6, y) && !Solid(x + 6, y)) {
            PLAYER.posX.i.hi = x;
            PLAYER.posY.i.hi = y;
            PLAYER.velocityX = PLAYER.velocityY = 0;
            PLAYER.facingLeft = spots[i][0] > 0;
            return;
        }
    }
    printf("things: %d %s has no free place around\n", number, thing.name);
}

static void Equip(void) {
    int i;

    g_Status.hpMax = 1000;
    g_Status.heartsMax = 200;
    g_Status.hearts = 100;
    g_Status.mpMax = 500;
    memset(g_Status.equipHandCount, 0, sizeof(g_Status.equipHandCount));
    memset(g_Status.equipBodyCount, 0, sizeof(g_Status.equipBodyCount));
    for (i = 0; i < NUM_RELICS; i++) {
        g_Status.relics[i] =
            i < RELIC_BAT_CARD ? RELIC_FLAG_FOUND | RELIC_FLAG_ACTIVE : 0;
    }
    g_Status.relics[RELIC_GAS_CLOUD] = 0;
    // it takes the things around too
    memset(&g_CastleFlags[CASTLE_COLLECTIBLES_100], 0, 0x50);
    if (strstr(thing.name, "RELIC_ORB")) {
        g_Status.relics[thing.params & 0x1F] = 0;
    }
    g_Status.equipment[LEFT_HAND_SLOT] = ITEM_CLAYMORE;
    g_Status.equipment[RIGHT_HAND_SLOT] = ITEM_CLAYMORE;
    LoadWeaponPrg(LEFT_HAND_SLOT);
    InitWeapon(LEFT_HAND_SLOT);
    LoadWeaponPrg(RIGHT_HAND_SLOT);
    InitWeapon(RIGHT_HAND_SLOT);
    CheckWeaponCombo();
}

// when walking there does not work: next to it to hit it, or over it to take it
static void Help(int x, int y) {
    static const s8 off[][2] = {{-22, 0}, {22, 0}, {-30, -12}, {30, -12},
                                {-24, 14}, {24, 14}, {-40, 0}, {40, 0}};
    const bool take = strstr(thing.name, "ITEM_DROP") ||
                      strstr(thing.name, "RELIC_ORB") ||
                      strstr(thing.name, "HEART");
    const int n = since / 32 % LEN(off), t = since % 32;
    const int px = take ? x : x + off[n][0];
    const int py = take ? y - 8 : y + off[n][1];
    const u16 to = px < x ? PAD_RIGHT : PAD_LEFT;

    if (t == 0 && !Solid(px, py)) {
        PLAYER.posX.i.hi = px;
        PLAYER.posY.i.hi = py;
        PLAYER.velocityX = PLAYER.velocityY = 0;
    }
    Press(take ? 0 : t == 1 ? to : t == 3 ? PAD_SQUARE : 0);
}

static void Use(void) {
    Entity* e = Find();
    int x = e ? e->posX.i.hi : thing.x - g_Tilemap.scrollX.i.hi;
    int y = e ? e->posY.i.hi : thing.y - g_Tilemap.scrollY.i.hi;
    int dx = x - PLAYER.posX.i.hi, dy = y - PLAYER.posY.i.hi;
    int turn = since / 80 % 6, t = since % 80;
    u16 buttons = 0;

    if (thing.id >= 0 && since >= 224) {
        Help(x, y);
        return;
    }
    switch (turn) {
    case 0: // walk to it and hit it
    case 3:
        if (abs(dx) > (turn ? 12 : 32)) {
            buttons = dx > 0 ? PAD_RIGHT : PAD_LEFT;
        } else if (t % 20 < 2) {
            buttons = dx > 0 ? PAD_RIGHT : PAD_LEFT; // face it
        } else if (t % 20 == 4) {
            buttons = PAD_SQUARE;
        }
        break;
    case 1: // jump to it, twice if it is high, hitting when close
    case 4:
        if (abs(dx) > 14) {
            buttons = dx > 0 ? PAD_RIGHT : PAD_LEFT;
        }
        if (t % 40 < (dy < -30 ? 18 : 6) ||
            (dy < -30 && t % 40 >= 20 && t % 40 < 32)) {
            buttons |= PAD_CROSS;
        }
        if (t % 40 == 14 || t % 40 == 34 ||
            (abs(dx) < 40 && abs(dy) < 28 && t % 6 == 0)) {
            buttons |= PAD_SQUARE;
        }
        break;
    case 2: // crouched
        buttons = PAD_DOWN;
        if (t < 30 && abs(dx) > 24) {
            buttons = dx > 0 ? PAD_RIGHT : PAD_LEFT;
        }
        if (t % 20 == 14) {
            buttons |= PAD_SQUARE;
        }
        break;
    case 5: // up to it with the gravity boots, then up
        buttons = t < 4 ? PAD_DOWN : t < 7 ? PAD_UP : t < 12 ? PAD_CROSS : 0;
        if (t > 50) {
            buttons = PAD_UP;
        }
        break;
    }
    Press(buttons);
}

// for testmoves.c: goes on using what is at that place of the room
void TestThings_Work(int x, int y, int frame) {
    if (frame == 0) {
        memset(&thing, 0, sizeof(thing));
        thing.id = -1;
        thing.x = x;
        thing.y = y;
        Place();
    }
    since = frame;
    Use();
}

static void Go(void) {
    int i;
    bool regular = strncmp(g_StagesLba[thing.stage].ovlName, "BO", 2) &&
                   strncmp(g_StagesLba[thing.stage].ovlName, "RBO", 3);

    // as in the tour: with the boss alive its room is another stage
    for (i = 0; i < NUM_TIMEATTACK_EVENTS; i++) {
        g_Settings.timeAttackRecords[i] = regular;
    }
    QuickSave_Teleport(
        thing.stage, thing.left, thing.top, MAX(24, thing.x - 28),
        MAX(40, thing.y - 40));
    since = 0;
}

void TestThings_OnFrame(int frame) {
    static bool off;
    static int settle;

    if (off) {
        return;
    }
    if (!list) {
        list = getenv("SOTN_THINGS") ? fopen(getenv("SOTN_THINGS"), "r") : NULL;
        if (!list) {
            off = true;
            return;
        }
        if (getenv("SOTN_THINGS_TIME")) {
            patience = atoi(getenv("SOTN_THINGS_TIME"));
        }
    }
    if (step == NEXT) {
        if (!InControl()) {
            Press(frame % 60 < 4                        ? PAD_START
                  : frame % 60 >= 30 && frame % 60 < 34 ? PAD_CROSS
                                                        : 0);
            if (--settle % 600 == 0) {
                printf("things: STUCK after %d %s: state %d.%d engine %d, "
                       "cutscene %d, cd %d, stage %X room %d,%d, player at "
                       "%d,%d step %d.%d demo %d pad %X hp %d\n",
                       number, thing.name, g_GameState, g_GameStep,
                       g_GameEngineStep, g_CutsceneHasControl, g_IsUsingCd,
                       g_StageId, g_Tilemap.left, g_Tilemap.top,
                       PLAYER.posX.i.hi, PLAYER.posY.i.hi, PLAYER.step,
                       PLAYER.step_s, g_Player.demo_timer, g_Player.padSim,
                       g_Status.hp);
                fflush(stdout);
            }
            return;
        }
        settle = MAX(settle, 0);
        Press(0);
        if (++settle < 20) {
            return;
        }
        if (fscanf(list, "%x %d %d %d %d %x %d %x %63s", &thing.stage,
                   &thing.left, &thing.top, &thing.x, &thing.y, &thing.id,
                   &thing.slot, &thing.params, thing.name) != 9) {
            printf("things: finished, %d in %d frames\n", number, frame);
            fflush(NULL);
            _Exit(0);
        }
        number++;
        Equip();
        TakeStock(&before); // what is taken on arrival counts
        Go();
        step = ARRIVE;
        return;
    }
    since++;
    // a few frames before each photograph
    Psyz_LabSkipDraw = !(step == ENJOY ? (since > 4 && since < 9) ||
                                             (since > 20 && since < 25) ||
                                             since > 146
                         : step == USE || step == LEAVE ? false
                                                        : settle > 55);
    g_Status.hp = g_Status.hpMax;
    g_Status.mp = g_Status.mpMax;
    switch (step) {
    case ARRIVE:
    case BACK:
        Press(since % 60 < 3 && since > 400 ? PAD_CROSS : 0);
        if (since < 20 || (!InControl() && since < 1500)) {
            settle = 0;
            return;
        }
        // the game still moves the player in the first frames
        if (settle++ == 8) {
            Place();
        }
        if (settle < 60) {
            return;
        }
        if (g_StageId != thing.stage || g_Tilemap.left != thing.left ||
            g_Tilemap.top != thing.top) {
            printf("things: %d %s is not where it should: stage %X room "
                   "%d,%d\n",
                   number, thing.name, g_StageId, g_Tilemap.left,
                   g_Tilemap.top);
        }
        if (step == BACK) {
            Photo("4back");
            TakeStock(&before);
            Differs(&after, &before);
            printf("things: %d %s back: %s, changed:%s\n", number, thing.name,
                   Find() ? "there again" : "not there", what);
            fflush(stdout);
            settle = 0;
            step = NEXT;
            return;
        }
        seen = Find() != NULL;
        Photo("0before");
        gone = changed = false;
        since = 0;
        step = USE;
        return;
    case USE:
        if (!InControl()) {
            // a message, a scene or another room
            Press(since % 30 < 3 ? PAD_CROSS : 0);
        } else {
            Use();
        }
        seen |= Find() != NULL;
        TakeStock(&after);
        changed = Differs(&before, &after);
        gone = seen && !Find() && InControl();
        if (changed || gone || since >= patience ||
            g_Tilemap.left != thing.left || g_Tilemap.top != thing.top) {
            step = ENJOY;
            settle = since;
            since = 0;
        }
        return;
    case ENJOY:
        // what falls from it is taken by standing where it was
        if (InControl() && since > 20) {
            Use();
        } else {
            Press(0);
        }
        if (since == 8) {
            Photo("1now");
        }
        if (since == 24) {
            Photo("2middle");
        }
        if (since < 150) {
            return;
        }
        Photo("3after");
        TakeStock(&after);
        changed = Differs(&before, &after);
        printf("things: %d %s stage %X room %d,%d at %d,%d params %X: %s, %s "
               "in %d frames, changed:%s\n",
               number, thing.name, thing.stage, thing.left, thing.top, thing.x,
               thing.y, thing.params, seen ? "seen" : "NOT SEEN",
               gone      ? "gone"
               : changed ? "stayed"
                         : "NOTHING",
               settle, what);
        fflush(stdout);
        // these are always there again
        step = strcmp(thing.name, "E_BREAKABLE") ? LEAVE : NEXT;
        settle = 0;
        return;
    case LEAVE:
        Press(0);
        if (!InControl() && since < 900) {
            return;
        }
        Go();
        settle = 0;
        step = BACK;
        return;
    }
}
