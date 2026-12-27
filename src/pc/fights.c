// SPDX-License-Identifier: AGPL-3.0-or-later
// Plays a story written down in a file, to go through the boss fights and the
// endings the way a player does: walking in through the door, with the flags,
// relics and records the game would have by then.
//   SOTN_FIGHT=file             what to do, one command per line:
//     rec <event|all> <value>    time attack records: 0 is a boss still alive
//     flag <hex> <value>         castle flag
//     relic <n|all> <value>      0 none, 1 found, 3 found and active
//     item <h|b> <id> <count>    hand or body item in the inventory
//     wear <slot> <id>           0-1 hands, 2 head, 3 armor, 4 cape, 5-6 rings
//     stats <hp> <mp> <hearts> <str> <con> <int> <lck> <level>
//     sub <id>                   subweapon
//     rooms <n>                  explored rooms, that choose the best ending
//     immortal <0|1>             refill the player every frame (starts as 1)
//     go <stage> <left> <top> <x> <y>       teleport, stage in hex
//                                Only what is close to that spot exists: in
//                                Shaft's room (28 30 31) the talk is at the
//                                bottom, so start from there or it never comes
//     at <x> <frames>            walk to that column of the room
//     fly <x> <y> <frames>       go to that spot of the room as a bat, around
//                                the walls
//     hold <buttons> <frames> [until ...]   buttons in hex
//     walk <l|r> <frames> [until ...]       walk, jumping what is in the way,
//                                           attacking what is alive,
//                                           and after a while fly
//     tap <buttons> <frames> [until ...]    press once every half a second
//     fight <frames> [until ...]            attack whatever is alive
//     rate <n>                   in a fight, one attack every n frames
//     foe <hex>                  in a fight, only go for the enemies with that
//                                id and spare the others. 0 is everyone
//     collect <frames> [until ...]          go after what was dropped
//     wait <frames> [until ...]
//     shot <name>
//     every <n>                  picture every n frames from now on, 0 stops
//     blind <0|1>                turn SOTN_FIGHT_BLIND off or on
//     map                        print the walls of the room, a letter every
//                                16 pixels
//     say <text>
//     clear                      the cleared card's mark (file byte 0x224)
//   until: "rec <n>", "stage <hex>", "room <left> <top>", "state <GameState>",
//     "control" (no cutscene, not loading), "scene" (a cutscene has started),
//     "relic <n>", "flag <hex>", "clear" (nothing left to fight), "dead"
//   SOTN_FIGHT_SHOTS=dir        where the pictures go
//   SOTN_FIGHT_BLIND=1          draw only what the pictures need: with other
//                                games on the same GPU it is far quicker
//   SOTN_FIGHT_TRACK=18         every half a second, where the entities with
//                                that id (hex) are, and their step
// Whatever happens along the way is logged by itself: rooms, music, records,
// flags, relics, items, and the life of every enemy with 50 HP or more.
#include <game.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"

void TestMode_Press(u16 buttons);
void TestMode_SaveShot(const char* pathWithoutExtension);
void Compare_Spot(const char* next);

bool LoadWeaponPrg(s32 equipIndex);
void InitWeapon(s32 itemSlot);
void make_all(void); // recalculates the stats

static FILE* script;
static char line[256], until[64], verb[16];
static int now, since, left, every, lineNumber, buttons, flyY, rate = 8, foe;
static bool immortal = true, running;

static bool quiet = true; // until the game is set up as the script wants
#define LOG(...)                                                               \
    do {                                                                       \
        if (quiet) {                                                           \
            break;                                                             \
        }                                                                      \
        printf("[%6d] ", now);                                                 \
        printf(__VA_ARGS__);                                                   \
        printf("\n");                                                          \
    } while (0)

// the game font starts at the space
static const char* Name(const char* s) {
    static char text[32];
    int i;

    if (!s) {
        return "?";
    }
    for (i = 0; i < LEN(text) - 1 && (u8)s[i] < 0x5F; i++) {
        text[i] = s[i] + 0x20;
    }
    text[i] = 0;
    return text;
}

// The picture is of a few frames later, for them to be drawn
#define SHOT_DELAY 3
static int blind = -1;
static char shotName[64];
static int shotAt;

static void Shot(const char* name) {
    snprintf(shotName, sizeof(shotName), "%s", name);
    shotAt = now + SHOT_DELAY;
}

#ifdef PSYZ_SHADOW_1X
extern bool Psyz_VideoBlind; // the runtime presents nothing
#else
static bool Psyz_VideoBlind;
#endif

static void TakeShots(void) {
    static bool cleared;
    const char* dir = getenv("SOTN_FIGHT_SHOTS");
    char path[512];

    if (every && now % every == every - SHOT_DELAY && shotAt <= now) {
        Shot("e");
    }
    if (dir && shotAt == now) {
        snprintf(path, sizeof(path), "%s/%06d-%s", dir, now, shotName);
        TestMode_SaveShot(path);
    }
    if (blind < 0) {
        blind = getenv("SOTN_FIGHT_BLIND") != NULL;
    }
    // from time to time it has to hand over what it uploaded so far
    Psyz_VideoBlind = blind && shotAt <= now && now % 1024;
    if (blind && shotAt <= now) {
        ClearOTag(g_CurrentBuffer->ot, OTSIZE);
        if (g_CurrentBuffer->draw.isbg) {
            g_CurrentBuffer->draw.isbg = 0;
            cleared = true;
        }
    } else if (cleared) {
        g_GpuBuffers[0].draw.isbg = g_GpuBuffers[1].draw.isbg = 1;
        cleared = false;
    }
}

typedef struct {
    int id, peak, last, age;
    // read when it appears: the stages of the Saturn have enemies of their own,
    // that are gone with them
    char name[32];
} Watched;
static Watched watched[TOTAL_ENTITY_COUNT];

static bool IsAlive(Entity* e) {
    // 0x7FFF is the "no life bar" marker. A foe named on purpose is
    // still the thing to hit: Richter's cross uses that marker.
    if (e->hitPoints == 0x7FFF) {
        return foe && e->enemyId == foe && e->entityId &&
               !(e->flags & FLAG_DEAD);
    }
    return e->entityId && e->enemyId && e->hitPoints > 0 &&
           !(e->flags & FLAG_DEAD);
}

static void WatchEnemies(void) {
    int i, quarter;
    Entity* e;
    Watched* w;

    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        w = &watched[i];
        if (w->age >= 30 && w->last > 0 &&
            (e->enemyId != w->id || !e->entityId)) {
            LOG("enemy %s [%d] GONE with %d HP",
                w->name, i, w->last);
        }
        if (e->enemyId != w->id || !e->entityId) {
            memset(w, 0, sizeof(*w));
        }
        if (!e->entityId || !e->enemyId || e->hitPoints == 0x7FFF) {
            continue;
        }
        if (!w->id && e->hitPoints >= 50) {
            w->id = e->enemyId;
            w->peak = w->last = e->hitPoints;
            snprintf(w->name, sizeof(w->name), "%s",
                     Name(g_api.enemyDefs[w->id].name));
        }
        // afterimages of an enemy look like it, but do not last
        if (w->id && ++w->age == 30) {
            LOG("enemy %s (%X) [%d] appears with %d HP at %d,%d",
                w->name, w->id, i,
                w->peak, e->posX.i.hi, e->posY.i.hi);
        }
        if (!w->id || e->hitPoints == w->last) {
            continue;
        }
        if (e->hitPoints > w->peak) {
            w->peak = e->hitPoints;
        }
        quarter = MAX(e->hitPoints, 0) * 4 / w->peak;
        if (e->hitPoints <= 0 || quarter != MAX(w->last, 0) * 4 / w->peak) {
            LOG("enemy %s [%d] %d/%d HP%s",
                w->name, i, e->hitPoints,
                w->peak, e->hitPoints <= 0 ? " DEFEATED" : "");
        }
        w->last = e->hitPoints;
    }
}

static void TrackEntities(void) {
    const char* id = getenv("SOTN_FIGHT_TRACK");
    int i;
    Entity* e;

    if (!id) {
        return;
    }
    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        // Steps 5 and 6 are the return and the knockdown. Step 5 can sit
        // between the 30-frame samples, and step 6 only lasts ~50 frames.
        if (e->entityId == strtol(id, NULL, 16) &&
            (e->step == 5 || e->step == 6 || now % 30 == 0)) {
            LOG("track [%d] ent %X enemy %X step %d.%d hp %d fl %X at %d,%d",
                i, e->entityId, e->enemyId, e->step, e->step_s, e->hitPoints,
                e->flags, e->posX.i.hi + g_Tilemap.scrollX.i.hi,
                e->posY.i.hi + g_Tilemap.scrollY.i.hi);
        }
    }
}

static void WatchGame(void) {
    static s32 records[TIMEATTACK_EVENT_END];
    static u8 flags[0x300], relics[ALL_RELICS], hands[HAND_ITEM_IDS],
        body[BODY_ITEM_IDS];
    static int stage = -1, roomX, roomY, music, state = -1, scene, hpMax,
               heartsMax, dead, variant, worn[7], drops[TOTAL_ENTITY_COUNT];
    int i;
    Entity* e;

    if (g_GameState != state) {
        state = g_GameState;
        LOG("state %d (step %d)", state, g_GameStep);
    }
    if (g_EndingVariant != variant) {
        variant = g_EndingVariant;
        LOG("ending %d with %d rooms", variant, g_RoomCount);
    }
    if (g_StageId != stage || g_Tilemap.left != roomX ||
        g_Tilemap.top != roomY) {
        stage = g_StageId;
        roomX = g_Tilemap.left;
        roomY = g_Tilemap.top;
        LOG("stage %02X room %d,%d", stage, roomX, roomY);
        memset(drops, 0, sizeof(drops));
    }
    if (currentMusicId != music) {
        music = currentMusicId;
        LOG("music %03X", music);
    }
    if (g_CutsceneHasControl != scene) {
        scene = g_CutsceneHasControl;
        LOG("cutscene %s", scene ? "starts" : "ends");
    }
    for (i = 0; i < TIMEATTACK_EVENT_END; i++) {
        if (g_Settings.timeAttackRecords[i] != records[i]) {
            records[i] = g_Settings.timeAttackRecords[i];
            LOG("record %d = %06d", i, records[i]);
        }
    }
    for (i = 0; i < LEN(flags); i++) {
        if (g_CastleFlags[i] != flags[i]) {
            flags[i] = g_CastleFlags[i];
            LOG("flag %03X = %d", i, flags[i]);
        }
    }
    for (i = 0; i < ALL_RELICS; i++) {
        if (*Exclusivos_GetRelic(i) != relics[i]) {
            relics[i] = *Exclusivos_GetRelic(i);
            LOG("relic %d = %d", i, relics[i]);
        }
    }
    for (i = 0; i < HAND_ITEM_IDS; i++) {
        if (g_Status.equipHandCount[i] != hands[i]) {
            hands[i] = g_Status.equipHandCount[i];
            LOG("hand item %d (%s) = %d", i, Name(g_api.equipDefs[i].name),
                hands[i]);
        }
    }
    for (i = 0; i < BODY_ITEM_IDS; i++) {
        if (g_Status.equipBodyCount[i] != body[i]) {
            body[i] = g_Status.equipBodyCount[i];
            LOG("body item %d (%s) = %d", i,
                Name(g_api.accessoryDefs[i].name), body[i]);
        }
    }
    for (i = 0; i < LEN(worn); i++) {
        if (g_Status.equipment[i] != worn[i]) {
            worn[i] = g_Status.equipment[i];
            LOG("slot %d wears %s", i,
                Name(i < 2 ? g_api.equipDefs[worn[i]].name
                           : g_api.accessoryDefs[worn[i]].name));
        }
    }
    if (g_Status.hpMax != hpMax || g_Status.heartsMax != heartsMax) {
        LOG("max HP %d to %d, max hearts %d to %d", hpMax, g_Status.hpMax,
            heartsMax, g_Status.heartsMax);
        hpMax = g_Status.hpMax;
        heartsMax = g_Status.heartsMax;
    }
    if (!!(g_Player.status & PLAYER_STATUS_DEAD) != dead) {
        dead = !dead;
        LOG("player %s", dead ? "DIED" : "is alive");
    }
    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        // equipment and relics on the floor
        if (e->entityId != 0xA && e->entityId != 0xB) {
            drops[i] = 0;
        } else if (!drops[i]) {
            drops[i] = 1;
            LOG("drop %s %d at %d,%d", e->entityId == 0xA ? "item" : "relic",
                e->params, e->posX.i.hi, e->posY.i.hi);
        }
    }
}

static bool HasControl(void) {
    return g_GameState == Game_Play && g_GameStep == Play_Default &&
           g_GameEngineStep == Engine_Normal && !g_CutsceneHasControl &&
           !g_IsUsingCd && !g_Player.demo_timer;
}

static bool AnythingToFight(void) {
    int i;

    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        if (IsAlive(&g_Entities[i])) {
            return true;
        }
    }
    return false;
}

static bool Reached(const char* what) {
    char kind[16] = "";
    int a = 0, b = 0;

    sscanf(what, "%15s", kind);
    if (!strcmp(kind, "stage")) {
        sscanf(what, "%*s %x", &a);
        return g_StageId == a && g_GameStep == Play_Default;
    }
    if (!strcmp(kind, "flag")) {
        sscanf(what, "%*s %x", &a);
        return g_CastleFlags[a] != 0;
    }
    sscanf(what, "%*s %d %d", &a, &b);
    return (!strcmp(kind, "rec") && g_Settings.timeAttackRecords[a]) ||
           (!strcmp(kind, "room") && g_Tilemap.left == a &&
            g_Tilemap.top == b && g_GameStep == Play_Default) ||
           (!strcmp(kind, "state") && g_GameState == a) ||
           (!strcmp(kind, "at") &&
            abs(PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi - a) < 3) ||
           (!strcmp(kind, "near") &&
            abs(PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi - a) < 5 &&
            abs(PLAYER.posY.i.hi + g_Tilemap.scrollY.i.hi - b) < 5) ||
           (!strcmp(kind, "relic") && *Exclusivos_GetRelic(a)) ||
           (!strcmp(kind, "control") && HasControl()) ||
           (!strcmp(kind, "scene") && g_CutsceneHasControl) ||
           (!strcmp(kind, "clear") && !AnythingToFight()) ||
           (!strcmp(kind, "dead") && g_Player.status & PLAYER_STATUS_DEAD);
}

// jump when walking does not take the player anywhere
static int hop;
static u16 GoOver(u16 keys) {
    static int lastX, still;
    int x = PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi;

    still = abs(x - lastX) < 1 && keys & (PAD_LEFT | PAD_RIGHT) ? still + 1 : 0;
    lastX = x;
    if (still > 12) {
        still = 0;
        hop = 40;
    }
    // the second press, halfway, is the Leap Stone
    if (hop > 0 && --hop != 20) {
        keys |= PAD_CROSS;
    }
    return keys;
}

// The way out may be up a wall: after a while, go as a bat
static u16 WalkOrFly(u16 keys) {
    int i, dx;
    Entity* e;

    if (!until[0] || now - since < 500 || g_StageId == STAGE_ST0 ||
        g_PlayableCharacter != PLAYER_ALUCARD ||
        !(g_Status.relics[RELIC_SOUL_OF_BAT] & RELIC_FLAG_ACTIVE)) {
        for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
            e = &g_Entities[i];
            dx = e->posX.i.hi - PLAYER.posX.i.hi;
            if (!hop && IsAlive(e) && e->hitboxState &&
                e->enemyId >= ENEMY_AXE_KNIGHT && abs(dx) < 64 &&
                abs(e->posY.i.hi - PLAYER.posY.i.hi) < 64 && now % 8 < 3) {
                return PAD_SQUARE | (dx < 0 ? PAD_LEFT : PAD_RIGHT);
            }
        }
        return GoOver(keys);
    }
    if (!(g_Player.status & PLAYER_STATUS_BAT_FORM)) {
        return now % 40 < 4 ? PAD_BAT : 0;
    }
    return now % 400 < 200 ? PAD_UP | keys : now % 400 < 300 ? keys
                                                             : PAD_DOWN | keys;
}

// Distance from every 16x16 square of the room to the one to fly to
#define GRID 128
static u16 s_Steps[GRID][GRID];

static bool IsFree(int x, int y) {
    Collider col;
    int i;

    x = x * 16 + 8 - g_Tilemap.scrollX.i.hi;
    y = y * 16 + 8 - g_Tilemap.scrollY.i.hi;
    for (i = 0; i < 4; i++) {
        g_api.CheckCollision(
            x + (i & 1 ? 6 : -6), y + (i & 2 ? 6 : -6), &col, 0);
        if (col.effects & EFFECT_SOLID) {
            return false;
        }
    }
    return true;
}

static void PrintRoom(void) {
    int x, y;
    Collider col;

    for (y = 0; y < g_Tilemap.vSize * 16; y++) {
        for (x = 0; x < g_Tilemap.hSize * 16; x++) {
            g_api.CheckCollision(x * 16 + 8 - g_Tilemap.scrollX.i.hi,
                                 y * 16 + 8 - g_Tilemap.scrollY.i.hi, &col, 0);
            putchar(col.effects & EFFECT_SOLID   ? '#'
                    : col.effects & EFFECT_WATER ? '~'
                    : col.effects                ? '/'
                                                 : '.');
        }
        putchar('\n');
    }
}

static void FindWay(int x, int y) {
    static s16 queue[GRID * GRID][2];
    int head = 0, tail = 0, i, nx, ny;
    int w = MIN(g_Tilemap.hSize * 16, GRID);
    int h = MIN(g_Tilemap.vSize * 16, GRID);

    memset(s_Steps, 0, sizeof(s_Steps));
    s_Steps[y][x] = 1;
    queue[tail][0] = x;
    queue[tail++][1] = y;
    while (head < tail) {
        x = queue[head][0];
        y = queue[head++][1];
        for (i = 0; i < 4; i++) {
            nx = x + (i == 0) - (i == 1);
            ny = y + (i == 2) - (i == 3);
            if (nx < 0 || ny < 0 || nx >= w || ny >= h || s_Steps[ny][nx] ||
                !IsFree(nx, ny)) {
                continue;
            }
            s_Steps[ny][nx] = s_Steps[y][x] + 1;
            queue[tail][0] = nx;
            queue[tail++][1] = ny;
        }
    }
}

static u16 FlyTo(int x, int y) {
    static int found;
    int px = PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi;
    int py = PLAYER.posY.i.hi + g_Tilemap.scrollY.i.hi;
    int tx = px / 16, ty = py / 16, i, nx, ny, best;
    u16 keys = 0;

    if (!(g_Player.status & PLAYER_STATUS_BAT_FORM)) {
        return now % 40 < 4 ? PAD_BAT : 0;
    }
    if (found != y / 16 * GRID + x / 16 || now % 128 == 0) {
        found = y / 16 * GRID + x / 16;
        FindWay(x / 16, y / 16);
    }
    if (tx < 0 || ty < 0 || tx >= GRID || ty >= GRID) {
        return 0;
    }
    best = s_Steps[ty][tx] ? s_Steps[ty][tx] : 0xFFFF;
    if (best > 2) {
        for (i = 0; i < 9; i++) {
            nx = tx + i % 3 - 1;
            ny = ty + i / 3 - 1;
            if (nx >= 0 && ny >= 0 && nx < GRID && ny < GRID &&
                s_Steps[ny][nx] && s_Steps[ny][nx] < best &&
                (nx == tx || ny == ty || s_Steps[ny][tx] && s_Steps[ty][nx])) {
                best = s_Steps[ny][nx];
                x = nx * 16 + 8;
                y = ny * 16 + 8;
            }
        }
    }
    if (abs(px - x) > 2) {
        keys |= px < x ? PAD_RIGHT : PAD_LEFT;
    }
    if (abs(py - y) > 2) {
        keys |= py < y ? PAD_DOWN : PAD_UP;
    }
    return keys;
}

static u16 Fight(void) {
    static int jump, boots, wander, dir, stuck, lastHp, idle, high, dive;
    int i, dx, dy, dist, best = 0x7FFF, hp = 0;
    u16 keys = 0;
    bool spare = false;
    Entity *e, *target = NULL;

    if (g_Player.status & PLAYER_STATUS_BAT_FORM && dive <= 0) {
        return now % 40 < 4 ? PAD_BAT : 0;
    }
    if (g_Player.status & PLAYER_STATUS_STONE) { // shake it off
        return now & 2 ? PAD_LEFT : PAD_RIGHT;
    }
    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        if (!IsAlive(e) || !e->hitboxState) {
            continue;
        }
        if (foe && e->enemyId != foe) {
            spare |= abs(e->posX.i.hi - PLAYER.posX.i.hi) < 80 &&
                     abs(e->posY.i.hi - PLAYER.posY.i.hi) < 48;
            continue;
        }
        hp += e->hitPoints;
        dist = abs(e->posX.i.hi - PLAYER.posX.i.hi) +
               abs(e->posY.i.hi - PLAYER.posY.i.hi) * 2;
        if (!watched[i].id) { // the boss first, then what it throws
            dist += 0x1000;
        }
        if (dist < best) {
            best = dist;
            target = e;
        }
    }
    stuck = hp == lastHp ? stuck + 1 : 0;
    lastHp = hp;
    if (wander > 0) {
        wander--;
        keys = dir;
    } else if (stuck > 360) {
        // try from somewhere else
        stuck = 0;
        wander = 40;
        dir = now & 1 ? PAD_LEFT : PAD_RIGHT;
    }
    if (AnythingToFight()) {
        idle = 0;
    }
    if (!target) {
        // the bosses only start once the player is well inside the room
        dx = (g_Tilemap.x + g_Tilemap.width) / 2 -
             (PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi);
        for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
            if (IsAlive(&g_Entities[i])) {
                dx = g_Entities[i].posX.i.hi - PLAYER.posX.i.hi;
                break;
            }
        }
        if (++idle > 1800) {
            idle = 0;
            left = 0;
            LOG("nothing to fight for too long, giving up");
        }
        return GoOver(abs(dx) < 24 ? 0 : dx < 0 ? PAD_LEFT : PAD_RIGHT);
    }
    dx = target->posX.i.hi - PLAYER.posX.i.hi;
    dy = target->posY.i.hi - PLAYER.posY.i.hi;
    // What jumping does not reach is met from above: fly there as a bat, then
    // fall on it as a man
    high = dy < -90 && abs(dx) < 100 ? high + 1 : MAX(high - 1, 0);
    if (high > 240 && g_PlayableCharacter == PLAYER_ALUCARD) {
        high = 0;
        dive = 300;
    }
    if (dive > 0) {
        dive--;
        if (dy > -24 && abs(dx) < 48) {
            dive = 0;
        }
        return FlyTo(
            target->posX.i.hi + g_Tilemap.scrollX.i.hi + (dx < 0 ? 24 : -24),
            MAX(target->posY.i.hi + g_Tilemap.scrollY.i.hi - 24, 16));
    }
    if (!wander) {
        if (abs(dx) > 32 || PLAYER.facingLeft != (dx < 0)) {
            keys = dx < 0 ? PAD_LEFT : PAD_RIGHT;
        }
    }
    if (jump <= 0 && boots <= 0 && dy < -36 &&
        g_Player.vram_flag & TOUCHING_GROUND) {
        if (dy < -90 && now & 1) {
            boots = 14;
        } else {
            jump = 44;
        }
    }
    if (boots > 0) { // down, up and jump: the Gravity Boots
        boots--;
        return boots > 10  ? 0
               : boots > 6 ? PAD_DOWN
               : boots > 4 ? PAD_UP
                           : PAD_UP | PAD_CROSS;
    }
    if (jump > 0 && --jump != 22) {
        keys |= PAD_CROSS;
    }
    if (jump <= 0 && dy > 60 && now % 40 < 20) {
        keys = PAD_DOWN | (now % 40 > 8 ? PAD_CROSS : 0);
    }
    // the sword goes over the head of who is crouching
    if (stuck > 120 && abs(dy) < 24 && abs(dx) < 48 &&
        g_Player.vram_flag & TOUCHING_GROUND) {
        return PAD_DOWN | (now % 16 < 3 ? PAD_SQUARE : 0);
    }
    // in the air there may be a single chance to reach the target
    if (now % rate < 3 || (dy < -36 || jump > 0) && abs(dy) < 48 &&
                              abs(dx) < 72 && now % 8 < 3) {
        if (!foe || !spare && abs(dy) < 48 && abs(dx) < 72) {
            keys |= PAD_SQUARE;
        }
    }
    // the subweapon as well, as it reaches further
    if (g_Status.subWeapon && now % 90 < 4) {
        keys |= PAD_UP | PAD_SQUARE;
    }
    return GoOver(keys);
}

static u16 Collect(void) {
    Entity *e, *target = NULL;
    int i, dist, best = 0x7FFF;
    u16 keys;

    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        if (e->entityId != 0xA && e->entityId != 0xB && e->entityId != 3) {
            continue;
        }
        dist = abs(e->posX.i.hi - PLAYER.posX.i.hi);
        if (dist < best) {
            best = dist;
            target = e;
        }
    }
    if (!target || best < 6) {
        return target && now % 60 < 30 &&
                       target->posY.i.hi < PLAYER.posY.i.hi - 24
                   ? PAD_CROSS
                   : 0;
    }
    keys = target->posX.i.hi < PLAYER.posX.i.hi ? PAD_LEFT : PAD_RIGHT;
    return GoOver(keys);
}

static void PrintRoom(void);

// one line of the script; false when it takes time
static bool Instant(void) {
    char name[64] = "";
    int a, b, c, d, e, i, s[8];

    if (!strcmp(verb, "rec")) {
        sscanf(line, "%*s %63s %d", name, &b);
        if (!strcmp(name, "all")) {
            for (i = 0; i < NUM_TIMEATTACK_EVENTS; i++) {
                g_Settings.timeAttackRecords[i] = b;
            }
        } else {
            g_Settings.timeAttackRecords[atoi(name)] = b;
        }
    } else if (sscanf(line, "flag %x %d", &a, &b) == 2) {
        g_CastleFlags[a] = b;
    } else if (!strcmp(verb, "relic")) {
        sscanf(line, "%*s %63s %d", name, &b);
        for (i = 0; i < ALL_RELICS; i++) {
            if (!strcmp(name, "all") ? i < RELIC_BAT_CARD : i == atoi(name)) {
                *Exclusivos_GetRelic(i) = b;
            }
        }
    } else if (sscanf(line, "item %63s %d %d", name, &a, &b) == 3) {
        (name[0] == 'h' ? g_Status.equipHandCount
                        : g_Status.equipBodyCount)[a] = b;
    } else if (sscanf(line, "wear %d %d", &a, &b) == 2) {
        if (a < 2) {
            g_Status.equipment[a] = b;
            LoadWeaponPrg(a);
            InitWeapon(a);
        } else {
            g_Status.wornEquipment[a - 2] = b;
        }
        make_all();
    } else if (sscanf(line, "stats %d %d %d %d %d %d %d %d", s, s + 1, s + 2,
                      s + 3, s + 4, s + 5, s + 6, s + 7) == 8) {
        g_Status.hp = g_Status.hpMax = s[0];
        g_Status.mp = g_Status.mpMax = s[1];
        g_Status.hearts = g_Status.heartsMax = s[2];
        for (i = 0; i < 4; i++) {
            g_Status.statsBase[i] = s[3 + i];
        }
        g_Status.level = s[7];
        make_all();
    } else if (sscanf(line, "sub %d", &a) == 1) {
        g_Status.subWeapon = a;
    } else if (sscanf(line, "rooms %d", &a) == 1) {
        g_RoomCount = a;
    } else if (sscanf(line, "immortal %d", &a) == 1) {
        immortal = a;
    } else if (sscanf(line, "every %d", &a) == 1) {
        every = a;
    } else if (sscanf(line, "rate %d", &a) == 1) {
        rate = MAX(a, 4);
    } else if (sscanf(line, "blind %d", &a) == 1) {
        blind = a;
    } else if (sscanf(line, "foe %x", &a) == 1) {
        foe = a;
    } else if (!strcmp(verb, "clear")) {
        FILE* card;
        u32 mark = 0;

        // --stage never opens the file select, which is what copies this
        // mark into g_GameClearFlag. Shaft, Richter and Death only skip
        // when it is set. Offset 0x224 is the US header plus SaveInfo.
        card = fopen("bu00/BASLUS-00067DRAX00", "rb");
        if (card && fseek(card, 0x224, SEEK_SET) == 0 &&
            fread(&mark, sizeof(mark), 1, card) == 1) {
            g_GameClearFlag = mark;
        }
        if (card) {
            fclose(card);
        }
        LOG("card mark %u, clear flag %d", mark, g_GameClearFlag);
    } else if (!strcmp(verb, "map")) {
        PrintRoom();
    } else if (!strcmp(verb, "shot")) {
        sscanf(line, "%*s %63s", name);
        Shot(name);
    } else if (sscanf(line, "go %x %d %d %d %d", &a, &b, &c, &d, &e) == 5) {
        QuickSave_Teleport(a, b, c, d, e);
        strcpy(verb, "wait");
        strcpy(until, "control");
        left = 900;
        return false;
    } else if (strcmp(verb, "say")) {
        return false;
    }
    return true;
}

static bool NextCommand(void) {
    char* s;

    quiet = false;
    while (fgets(line, sizeof(line), script)) {
        lineNumber++;
        since = now;
        line[strcspn(line, "#\r\n")] = 0;
        if (sscanf(line, "%15s", verb) != 1) {
            continue;
        }
        LOG("--- %s (player at %d,%d)", line,
            PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi,
            PLAYER.posY.i.hi + g_Tilemap.scrollY.i.hi);
        until[0] = 0;
        s = strstr(line, " until ");
        if (s) {
            snprintf(until, sizeof(until), "%s", s + 7);
        }
        if (Instant()) {
            continue;
        }
        if (!strcmp(verb, "wait") && !strncmp(line, "go", 2)) {
            return true;
        }
        if (!strcmp(verb, "walk")) {
            char side;
            if (sscanf(line, "%*s %c %d", &side, &left) == 2) {
                buttons = side == 'l' ? PAD_LEFT : PAD_RIGHT;
                return true;
            }
        } else if (!strcmp(verb, "at")) {
            if (sscanf(line, "%*s %d %d", &buttons, &left) == 2) {
                snprintf(until, sizeof(until), "at %d", buttons);
                return true;
            }
        } else if (!strcmp(verb, "fly")) {
            if (sscanf(line, "%*s %d %d %d", &buttons, &flyY, &left) == 3) {
                snprintf(
                    until, sizeof(until), "near %d %d", buttons, flyY);
                return true;
            }
        } else if (!strcmp(verb, "hold") || !strcmp(verb, "tap")) {
            if (sscanf(line, "%*s %x %d", &buttons, &left) == 2) {
                return true;
            }
        } else if (sscanf(line, "%*s %d", &left) == 1) {
            return true;
        }
        LOG("line %d is not valid: %s", lineNumber, line);
        fflush(NULL);
        _Exit(2);
    }
    return false;
}

// true once it is in charge of the controller
bool Fights_OnFrame(int frame) {
    u16 keys = 0;
    bool done;
    int x;

    now = frame;
    if (!running) {
        if (!getenv("SOTN_FIGHT")) {
            return false;
        }
        script = fopen(getenv("SOTN_FIGHT"), "r");
        if (!script) {
            ERRORF("cannot open '%s'", getenv("SOTN_FIGHT"));
            _Exit(2);
        }
        running = true;
        strcpy(verb, "wait");
        strcpy(until, "control");
        strcpy(line, "wait for the first room");
        left = getenv("SOTN_FIGHT_BOOT") ? 1 : 3000;
    }
    WatchGame();
    if (g_GameState == Game_Play) {
        WatchEnemies();
        TrackEntities();
        if (immortal && g_Status.hp > 0) {
            g_Status.hp = g_Status.hpMax;
            g_Status.mp = g_Status.mpMax;
            g_Status.hearts = g_Status.heartsMax;
        }
    }
    TakeShots();
    if (now % 600 == 0) { // the worst frames of every ten seconds
        char spot[32];
        snprintf(spot, sizeof(spot), "f%06d-%02X", now, g_StageId);
        Compare_Spot(spot);
    }
    done = until[0] && Reached(until);
    if (done || --left < 0) {
        if (until[0]) {
            LOG("%s '%s'", done ? "ok" : "TIMED OUT waiting for", until);
            if (!done) {
                Shot("timeout");
            }
        }
        if (!NextCommand()) {
            if (shotAt > now) {
                left = SHOT_DELAY;
                return true;
            }
            Compare_Spot("end");
            LOG("script finished");
            fflush(NULL);
            _Exit(0);
        }
    }
    if (!strcmp(verb, "hold")) {
        keys = buttons;
    } else if (!strcmp(verb, "tap")) {
        keys = left % 30 < 4 ? buttons : 0;
    } else if (!strcmp(verb, "walk")) {
        keys = WalkOrFly(buttons);
    } else if (!strcmp(verb, "at")) {
        x = PLAYER.posX.i.hi + g_Tilemap.scrollX.i.hi;
        keys = x < buttons ? PAD_RIGHT : PAD_LEFT;
        // small steps in the end, or it would never stop there
        if (abs(x - buttons) < 12 && now % 8) {
            keys = 0;
        }
        keys = GoOver(keys);
    } else if (!strcmp(verb, "fly")) {
        keys = FlyTo(buttons, flyY);
    } else if (!strcmp(verb, "fight")) {
        keys = Fight();
    } else if (!strcmp(verb, "collect")) {
        keys = Collect();
    }
    TestMode_Press(keys);
    fflush(stdout);
    return true;
}
