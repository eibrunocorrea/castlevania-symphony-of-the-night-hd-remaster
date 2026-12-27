// SPDX-License-Identifier: AGPL-3.0-or-later
// Widescreen (--wide, or F2 with the game open). The game keeps thinking in 256
// columns: scrolling, collisions, spawns and everything else that is logic
// never see any of this. Only the drawing changes:
//   - the runtime opens a canvas with g_WideMargin more columns on each side of
//     the PS1 framebuffer (Psyz_VideoSetResolution);
//   - the picture of the room slides sideways near the ends of it, so that what
//     is past them never shows. A room of a single screen, narrower than the
//     canvas, stays in the middle. It is the runtime that slides whatever lands
//     on the screen (Psyz_VideoSetPan), since the game also draws in hidden
//     parts of VRAM, that have to stay in place. g_WideShift is how much;
//   - what does not belong to the room, like the HUD, is moved back;
//   - what is still outside of the room, or outside of the 4:3 picture of
//     menus, title and loading screens, is covered in black.
// It can be turned on and off at any time, see Wide_Set. The change is made
// between two frames. Some entities, mostly backgrounds, make their primitives
// for the width the screen has when they come to life: those are remembered
// (see Wide_Margin) and their primitives made again, see Rebuild.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE // Dl_info on Linux
#endif
#include "pc.h"
#include "roomart.h"
#include "screenart.h"
#include <game.h>
#include "../dra/dra.h"
#include "../dra/dra_bss.h"
#include "../dra/menu.h"
#include "stage.h"
#include "wideshot.h"
#include <psyz/video.h>
#include <SDL3/SDL.h>
#include <stdlib.h>

// 16:9, in the columns of the PS1: 256 of them are as wide as 320 square pixels
#define WIDE_COLUMNS 344
// Asking for 19 times that size keeps the canvas 240 lines tall in any window,
// since the runtime scales down from it
#define WIDE_REQUEST_H (19 * DISP_ALL_H)
#define WIDE_REQUEST_W (19 * WIDE_COLUMNS * 320 / DISP_STAGE_W)

// from here on it is over the game, like the text of a dialogue
#define PRIORITY_DIALOGUE 0x1FC

// how far past the canvas edge things reach, to survive a camera shake
#define SHAKE 16

// more than what is at each side of the menu of the files, of 384 columns
#define MENU_MORE 80

s32 g_WideMargin;

s32 g_WideShift;

static s32 roomLeft, roomRight; // of the room being shown, in tilemap pixels
static bool inRoom;             // showing the game, not a menu or a loading

static TILE curtains[2][2];

// the picture that melts when the player dies
#define MELT_ORDER 0x1FF
#define MELT_PAGE 0x10C
static struct {
    s16 y;
    u8 wait, slow;
} columns[WIDE_COLUMNS];
static bool isMelting;
static s32 meltShift; // g_WideShift when it was taken
static u32 seed = 1;  // not of the game, which counts the ones it uses

// the sides of the background that breaks in squares, of the size that
// EntityDematerializeStageBg in src/st/st0/3D8F0.c has them
#define CELL_W 17
#define CELL_H 16
#define CELL_COLUMNS 15 // that the game has
#define CELL_MORE 6     // to each side
#define CELL_LIFE 24    // frames until one that breaks is gone
#define SHOT_ORDER 0x68 // with the background and nothing else, as the game
#define SIDES_ORDER 0x6C
#define DIM_ORDER 0x1F9
static s16 cells[CELL_COLUMNS][CELL_MORE * 2]; // frames until each one breaks
static bool isBreaking, takesSides;
static s32 breakTime, sidesDark;
static DR_MODE dimMode[2];
static TILE dimmers[2][2];

// who a primitive belongs to, when its priority does not tell it
enum { OWNER_UNKNOWN, OWNER_ROOM, OWNER_SCREEN };
static u8 owners[MAX_PRIM_COUNT];

RoomLoadDef* GetRoomLoadDef(void);

static bool wanted;  // what Wide_Set asked for last
static bool rebuild; // there are primitives to make again

// every entity that asked for the width of the screen, as it and the camera
// were when it first did, which is when it came to life
static struct {
    PfnEntityUpdate update;
    s32 scrollX, scrollY;
    Entity born;
} dependents[TOTAL_ENTITY_COUNT];

static bool IsEntity(const Entity* e) {
    return e >= g_Entities && e < &g_Entities[TOTAL_ENTITY_COUNT];
}

// g_WideMargin, for the entities: IF_WIDE ends here
s32 Wide_Margin(void) {
    s32 i;

    if (IsEntity(g_CurrentEntity)) {
        i = g_CurrentEntity - g_Entities;
        if (dependents[i].update != g_CurrentEntity->pfnUpdate) {
            dependents[i].update = g_CurrentEntity->pfnUpdate;
            dependents[i].scrollX = g_Tilemap.scrollX.i.hi;
            dependents[i].scrollY = g_Tilemap.scrollY.i.hi;
            dependents[i].born = *g_CurrentEntity;
        }
    }
    return g_WideMargin;
}

void Wide_ForgetEntity(const Entity* e) {
    if (IsEntity(e)) {
        dependents[e - g_Entities].update = NULL;
    }
}

static bool Apply(bool on) {
    PsyzSize size = PSYZ_DEFAULT_RESOLUTION;

    if (on) {
        size.w = WIDE_REQUEST_W;
        size.h = WIDE_REQUEST_H;
    }
    if (Psyz_VideoSetResolution(size) != 0) {
        WARNF("wide screen not supported by this video backend");
        return false;
    }
    g_WideMargin = on ? (WIDE_COLUMNS - DISP_STAGE_W) / 2 : 0;
    return true;
}

// before the window opens
void Wide_Init(void) { wanted = Apply(true); }

bool Wide_IsOn(void) { return wanted; }

// takes effect when the next frame begins
void Wide_Set(bool on) { wanted = on; }

// The window keeps its height and takes the shape of the picture, as --wide
// opens it
static void ShapeWindow(void) {
    SDL_Window** windows;
    int count, w, h;

    windows = SDL_GetWindows(&count);
    if (windows && count > 0 &&
        !(SDL_GetWindowFlags(windows[0]) &
          (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED)) &&
        SDL_GetWindowSize(windows[0], &w, &h)) {
#ifdef PSYZ_SHADOW_1X // test builds only
        if (getenv("SOTN_WIDE_AUDIT")) {
            printf("wide: window was %dx%d\n", w, h);
        }
#endif
        w = g_WideMargin ? h * WIDE_REQUEST_W / WIDE_REQUEST_H : h * 4 / 3;
        SDL_SetWindowSize(windows[0], w, h);
    }
    SDL_free(windows);
}

static s32 GetChain(s32 primIndex, Primitive** chain) {
    Primitive* prim;
    s32 n = 0;

    for (prim = &g_PrimBuf[primIndex]; prim && n < MAX_PRIM_COUNT;
         prim = prim->next) {
        chain[n++] = prim;
    }
    return n;
}

// The game drags these along with the camera, as it moves. See RunMainEngine
static void Drag(Primitive* prim, s32 x, s32 y) {
    if (!(prim->drawMode & DRAW_UNK02)) {
        return;
    }
    switch (prim->type & 0xF) {
    case PRIM_G4:
    case PRIM_GT4:
        prim->x3 += x;
        prim->y3 += y;
    case PRIM_GT3:
        prim->x2 += x;
        prim->y2 += y;
    case PRIM_LINE_G2:
        prim->x1 += x;
        prim->y1 += y;
    case PRIM_TILE:
    case PRIM_SPRT:
        prim->x0 += x;
        prim->y0 += y;
    }
}

// Makes the primitives of an entity again, for the width that the screen has
// now, and leaves all the rest of it, and of the game, as it was
static void Rebuild(Entity* e) {
    static Entity entities[TOTAL_ENTITY_COUNT];
    static Primitive prims[MAX_PRIM_COUNT], built[MAX_PRIM_COUNT];
    static Primitive *old[MAX_PRIM_COUNT], *fresh[MAX_PRIM_COUNT];
    static Unkstruct_8006C3C4 palettes[LEN(D_8006C3C4)];
    const u32 random = g_randomNext;
    const s32 oldIndex = e->primIndex;
    const s32 scrollX = g_Tilemap.scrollX.i.hi;
    const s32 scrollY = g_Tilemap.scrollY.i.hi;
    // how far the camera went since the entity came to life
    const s32 movedX = scrollX - dependents[e - g_Entities].scrollX;
    const s32 movedY = scrollY - dependents[e - g_Entities].scrollY;
    Entity* const current = g_CurrentEntity;
    Primitive *prim, *kept, *other;
    Entity made;
    s32 i, k, j, nOld, nNew;
    u8* slot;

    nOld = GetChain(oldIndex, old);
    memcpy(entities, g_Entities, sizeof(entities));
    memcpy(prims, g_PrimBuf, sizeof(prims));
    // creating it may start a palette animation that is already running
    memcpy(palettes, D_8006C3C4, sizeof(palettes));

    // create it again, as it was born and with the camera where it was then.
    // Its old primitives are given back first, so the new ones take their
    // places, which is the order they are drawn in. Those of an environment are
    // not, they own something
    for (i = 0; i < nOld; i++) {
        if (old[i]->type != PRIM_ENV) {
            old[i]->type = PRIM_NONE;
        }
    }
    *e = dependents[e - g_Entities].born;
    g_Tilemap.scrollX.i.hi -= movedX;
    g_Tilemap.scrollY.i.hi -= movedY;
    e->flags &= ~FLAG_HAS_PRIMS;
    e->step = e->step_s = 0;
    g_CurrentEntity = e;
    for (i = 0; i < 3 && e->pfnUpdate && !(e->flags & FLAG_HAS_PRIMS); i++) {
        e->pfnUpdate(e);
    }
    made = *e;
    memcpy(built, g_PrimBuf, sizeof(built));
    memcpy(g_Entities, entities, sizeof(entities));
    memcpy(g_PrimBuf, prims, sizeof(prims));
    g_Tilemap.scrollX.i.hi = scrollX;
    g_Tilemap.scrollY.i.hi = scrollY;
    g_randomNext = random;
    FreePrimitives(oldIndex);
    if (!(made.flags & FLAG_HAS_PRIMS) || made.pfnUpdate != e->pfnUpdate) {
        // let the game create it, it can not keep primitives of the other width
        WARNF("wide: entity %X started over", e->entityId);
        e->flags &= ~FLAG_HAS_PRIMS;
        e->step = e->step_s = 0;
        memcpy(D_8006C3C4, palettes, sizeof(palettes));
        g_CurrentEntity = current;
        return;
    }

    nNew = 0;
    for (prim = &g_PrimBuf[made.primIndex]; prim && nNew < MAX_PRIM_COUNT;
         prim = prim->next) {
        *prim = built[prim - g_PrimBuf];
        Drag(prim, -movedX, -movedY);
        fresh[nNew++] = prim;
    }
    e->primIndex = made.primIndex;
    // the pointers to its primitives that the entity keeps
    for (i = 0; i < sizeof(Entity) / sizeof(Primitive*); i++) {
        slot = (u8*)e + i * sizeof(Primitive*);
        memcpy(&kept, slot, sizeof(kept));
        for (k = 0; k < nOld && kept != old[k]; k++) {
        }
        if (k == nOld) {
            continue;
        }
        memcpy(&other, (u8*)&made + i * sizeof(Primitive*), sizeof(other));
        for (j = 0; j < nNew && other != fresh[j]; j++) {
        }
        kept = j < nNew ? other : fresh[MIN(k, nNew - 1)];
        memcpy(slot, &kept, sizeof(kept));
    }

    // one update to put the new primitives in place, without time passing
    memcpy(entities, g_Entities, sizeof(entities));
    memcpy(prims, g_PrimBuf, sizeof(prims));
    g_CurrentEntity = e;
    e->pfnUpdate(e);
    memcpy(g_Entities, entities, sizeof(entities));
    for (i = 0; i < MAX_PRIM_COUNT; i++) {
        if (!g_PrimBuf[i].type != !prims[i].type) {
            g_PrimBuf[i] = prims[i];
        }
    }
    memcpy(D_8006C3C4, palettes, sizeof(palettes));
    g_randomNext = random;
    g_CurrentEntity = current;
#ifdef PSYZ_SHADOW_1X // test builds only
    if (getenv("SOTN_WIDE_AUDIT")) {
        for (i = 0, k = 0; i < LEN(D_8006C3C4); i++) {
            k += D_8006C3C4[i].unk8 != 0;
        }
        printf("wide: entity %d id %X of stage %X room %d,%d had %d "
               "primitives, has %d, palette animations %d\n",
               (s32)(e - g_Entities), e->entityId, g_StageId, g_Tilemap.left,
               g_Tilemap.top, nOld, nNew, k);
    }
#endif
}

static void RebuildDependents(void) {
    Entity* e;
    s32 i;

    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        // one with step zero is still to be created
        if (dependents[i].update && e->pfnUpdate == dependents[i].update &&
            e->step && (e->flags & FLAG_HAS_PRIMS)) {
            Rebuild(e);
        }
    }
}

// called before the game runs a frame, when nothing is half drawn
void Wide_NewFrame(void) {
    if (wanted != (g_WideMargin != 0)) {
        if (!Apply(wanted)) {
            wanted = g_WideMargin != 0;
            return;
        }
        Psyz_VideoSetPan(0);
        g_WideShift = 0;
        inRoom = false;
        roomLeft = roomRight = 0;
        ShapeWindow();
        rebuild = true;
    }
    if (!rebuild) {
        return;
    }
    if (g_GameState != Game_Play) {
        rebuild = false;
    } else if (g_GameStep == Play_Default && g_GameEngineStep != Engine_Init &&
               g_GameEngineStep != Engine_Menu) {
        // the entities are still during the menu, which has its own palettes,
        // and while loading their code may be gone
        RebuildDependents();
        rebuild = false;
    }
}

// how much the last picture slid, for the tests
int Wide_Shift(void) { return g_WideShift; }

static void FindRoom(void) {
    const RoomLoadDef* bounds;

    if (g_GameStep != Play_Default || g_GameEngineStep == Engine_Init) {
        return; // the stage it belongs to may be gone
    }
    if (g_GameEngineStep == Engine_3 && g_MenuStep <= MENU_STEP_EXIT_BEGIN) {
        return; // it points to the next room already
    }
    bounds = GetRoomLoadDef();
    if (!bounds) {
        return;
    }
    // the bounds of the room come right before its load definition
    bounds--;
    roomLeft = (bounds->tileLayoutId - g_Tilemap.left) * 256;
    roomRight = (bounds->objGfxId - g_Tilemap.left + 1) * 256;
}

static void SetOwner(s32 primIndex, u8 owner) {
    Primitive* prim;
    s32 i;

    if (primIndex < 0 || primIndex >= MAX_PRIM_COUNT) {
        return;
    }
    prim = &g_PrimBuf[primIndex];
    for (i = 0; prim && i < MAX_PRIM_COUNT; i++, prim = prim->next) {
        owners[prim - g_PrimBuf] = owner;
    }
}

static void FindOwners(void) {
    const Entity* e;

    memset(owners, OWNER_UNKNOWN, sizeof(owners));
    // text and light around the player, brighter than a dialogue
    for (e = g_Entities; e < &g_Entities[STAGE_ENTITY_START]; e++) {
        if (e->entityId && (e->flags & FLAG_HAS_PRIMS)) {
            SetOwner(e->primIndex, OWNER_ROOM);
        }
    }
    // the name of an item or of an enemy, at the bottom
    if (g_unkGraphicsStruct.BottomCornerTextTimer) {
        SetOwner(g_unkGraphicsStruct.BottomCornerTextPrims, OWNER_SCREEN);
    }
}

// the player is dead, or the game goes back to the title
static bool IsLastPicture(void) {
    return g_GameState == Game_GameOver && g_StageId != STAGE_ST0 &&
           (g_GameStep <= Gameover_AllocResources ||
            g_GameStep >= Gameover_Alt);
}

void Wide_BeginRender(void) {
    s32 scroll, left;

    if (!g_WideMargin) {
        return;
    }
    // while the next stage loads, or the game ends, the last picture of this one
    // stays on screen
    inRoom =
        ((g_GameState == Game_Play &&
          (g_GameStep == Play_Default ||
           (inRoom && g_GameStep > Play_Default))) ||
         (inRoom && IsLastPicture())) &&
        g_CurrentBuffer->draw.clip.w == DISP_STAGE_W;
    g_WideShift = 0;
    if (!inRoom) {
        return;
    }
    FindRoom();
    FindOwners();
    scroll = g_Tilemap.scrollX.i.hi;
    // some scenes take the camera out of the room
    roomLeft = MIN(roomLeft, scroll);
    roomRight = MAX(roomRight, scroll + DISP_STAGE_W);
    if (roomRight - roomLeft >= DISP_STAGE_W + g_WideMargin * 2) {
        left = scroll - g_WideMargin;
        left = MAX(left, roomLeft);
        left = MIN(left, roomRight - DISP_STAGE_W - g_WideMargin * 2);
        g_WideShift = scroll - g_WideMargin - left;
    }
}

// right before the picture goes to the GPU
void Wide_BeginDraw(void) {
    if (g_WideMargin) {
        Psyz_VideoSetPan(g_WideShift);
    }
}

static void DrawCurtains(s32 left, s32 right, s32 priority) {
    const s32 buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    TILE* tile = curtains[buffer];
    s32 i;

    for (i = 0; i < 2; i++, tile++) {
        setTile(tile);
        setRGB0(tile, 0, 0, 0);
        setXY0(tile, i ? right : left - 320, 0);
        setWH(tile, 320, DISP_ALL_H);
        addPrim(&g_CurrentBuffer->ot[priority], tile);
    }
}

static u32 GetRandom(void) {
    seed = seed * 1103515245 + 12345;
    return seed >> 16;
}

// Each one has a column of the copy of the screen
static bool IsColumn(const Primitive* prim) {
    return prim->type == PRIM_GT4 && prim->priority == MELT_ORDER &&
           prim->tpage >= MELT_PAGE && prim->tpage < MELT_PAGE + 4;
}

// As func_800E5358 in src/dra/game_handlers.c does, for the columns it does not
// have. The others are where it has them.
static void Melt(void) {
    WidePart list[WIDE_COLUMNS];
    const Primitive* prim;
    s32 i, x, count = 0;

    for (prim = g_PrimBuf; prim < &g_PrimBuf[MAX_PRIM_COUNT]; prim++) {
        if (IsColumn(prim)) {
            x = (prim->tpage - MELT_PAGE) * 64 + prim->u0;
            columns[x + g_WideMargin + meltShift].y = prim->y0;
        }
    }
    for (i = 0; i < WIDE_COLUMNS; i++) {
        x = i - g_WideMargin - meltShift;
        if ((x < 0 || x >= DISP_STAGE_W) && g_GameStep >= Gameover_5 &&
            columns[i].y < DISP_ALL_H) {
            if (columns[i].wait) {
                columns[i].wait--;
            } else if (columns[i].slow < 10 && (GetRandom() & 1)) {
                columns[i].slow++;
            } else {
                columns[i].y += (GetRandom() & 3) ? 1 : 2;
            }
        }
        if (columns[i].y < DISP_ALL_H) {
            list[count++] =
                (WidePart){x, 0, 1, DISP_ALL_H - columns[i].y,
                           i - g_WideMargin, columns[i].y};
        }
    }
    WideShot_Put(&g_CurrentBuffer->ot[MELT_ORDER], list, count);
}

// Takes the last picture, and then lets it fall. True if it did
static bool UpdateMelting(void) {
    s32 i;

    if (g_GameState != Game_GameOver || g_StageId == STAGE_ST0 ||
        g_GameStep >= Gameover_10) {
        isMelting = false;
        return false;
    }
    if (inRoom && g_GameStep == Gameover_AllocResources) {
        // nothing is drawn in this frame: it is still there from the last one
        WideShot_Take(&g_CurrentBuffer->ot[MELT_ORDER]);
        isMelting = true;
        meltShift = g_WideShift;
        for (i = 0; i < WIDE_COLUMNS; i++) {
            columns[i].y = columns[i].slow = 0;
            columns[i].wait = (GetRandom() & 0x1F) + 1;
        }
    } else if (isMelting && g_GameStep > Gameover_AllocResources) {
        Melt();
        return true;
    }
    return false;
}

void Wide_KeepSides(void) { takesSides = true; }

void Wide_BreakSides(void) {
    s32 i, j, x, y;

    if (!isBreaking) {
        isBreaking = true;
        breakTime = 0;
        for (i = 0; i < CELL_COLUMNS; i++) {
            for (j = 0; j < CELL_MORE * 2; j++) {
                x = (j < CELL_MORE ? j - CELL_MORE : j - CELL_MORE + CELL_COLUMNS) *
                        CELL_W + 8 - 0x80;
                y = i * CELL_H + 8 - 0x80;
                cells[i][j] =
                    SquareRoot0(x * x + y * y) * 3 / 2 - (GetRandom() & 0x1F);
            }
        }
    }
}

void Wide_DimSides(s32 dark) { sidesDark = dark; }

static void DrawSides(void) {
    WidePart list[CELL_COLUMNS * CELL_MORE * 2];
    const s32 buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    s32 i, j, x, y, age, w, h, count = 0;

    if (takesSides) {
        WideShot_Take(&g_CurrentBuffer->ot[SHOT_ORDER]);
        takesSides = false;
    }
    for (i = 0; isBreaking && i < CELL_COLUMNS; i++) {
        for (j = 0; j < CELL_MORE * 2; j++) {
            x = (j < CELL_MORE ? j - CELL_MORE : j - CELL_MORE + CELL_COLUMNS) *
                CELL_W;
            y = i * CELL_H;
            age = CLAMP(breakTime - cells[i][j], 0, CELL_LIFE);
            w = CELL_W * (CELL_LIFE - age) / CELL_LIFE;
            h = CELL_H * (CELL_LIFE - age) / CELL_LIFE;
            if (w && h) {
                x += (CELL_W - w) / 2;
                y += (CELL_H - h) / 2;
                list[count++] = (WidePart){x, y, w, h, x, y};
            }
        }
    }
    if (isBreaking) {
        breakTime++;
        isBreaking = count > 0 && g_StageId == STAGE_ST0;
        WideShot_Put(&g_CurrentBuffer->ot[SIDES_ORDER], list, count);
    }
    if (sidesDark) {
        TILE* tile = dimmers[buffer];

        for (i = 0; i < 2; i++, tile++) {
            setTile(tile);
            setSemiTrans(tile, true);
            setRGB0(tile, sidesDark, sidesDark, sidesDark);
            setXY0(tile, i ? DISP_STAGE_W : -320, 0);
            setWH(tile, 320, DISP_ALL_H);
            addPrim(&g_CurrentBuffer->ot[DIM_ORDER], tile);
        }
        // what is there gets that much darker
        SetDrawMode(&dimMode[buffer], 0, 0, 2 << 5, NULL);
        addPrim(&g_CurrentBuffer->ot[DIM_ORDER], &dimMode[buffer]);
        sidesDark = 0;
    }
}

#ifdef PSYZ_SHADOW_1X
static void Audit(void);
#endif

void Wide_EndRender(void) {
    s32 left, right;

    if (!g_WideMargin) {
        return;
    }
#ifdef PSYZ_SHADOW_1X
    if (inRoom) {
        Audit();
    }
#endif
    if (UpdateMelting()) {
        // under what falls, and under the sides of a painting
        DrawCurtains(0, DISP_STAGE_W, 0);
        ScreenArt_TakesSides();
        return;
    }
    if (!inRoom) {
        isBreaking = takesSides = false;
        if (!ScreenArt_TakesSides()) {
            DrawCurtains(0, g_CurrentBuffer->draw.clip.w, OTSIZE - 1);
        }
        return;
    }
    DrawSides();
    left = roomLeft - g_Tilemap.scrollX.i.hi;
    right = roomRight - g_Tilemap.scrollX.i.hi;
    if (left > -g_WideMargin - g_WideShift ||
        right < DISP_STAGE_W + g_WideMargin - g_WideShift) {
        // under the HUD, which sits at the edge of the canvas
        DrawCurtains(left, right, 0x1EF);
    }
}

// how far from the layer of the room a background layer has to be drawn, since
// it does not slide as much
static s32 LayerShift(const BgLayer* bg) {
    const s32 width = DISP_STAGE_W + g_WideMargin * 2;
    s32 scroll, moved, half, own, left, lo, hi;

    switch (bg->scrollKind) {
    case 2:
    case 3:
    case 5:
    case 6:
    case 7:
        half = 1;
        break;
    case 1:
    case 4:
        return 0;
    default:
        half = 0;
        break;
    }
    if (bg != &g_BgLayers[0] || roomRight - roomLeft < width) {
        return 0;
    }
    // the scroll of the layer is that of the room, slower, plus something of
    // its own. See func_800F0940
#define RATE(x) (half ? (x) / 2 : 0)
    scroll = g_Tilemap.scrollX.i.hi;
    own = bg->scrollX.i.hi - RATE(scroll);
    moved = RATE(scroll - g_WideShift) + own;
    if (!(bg->flags & LAYER_WRAP_BG)) {
        // what the PS1 shows of the layer going from end to end of the room
        lo = RATE(roomLeft) + own;
        hi = RATE(roomRight - DISP_STAGE_W) + own + DISP_STAGE_W;
        if (hi - lo < width) {
            hi = MIN((s32)bg->w * 256, lo + width);
            lo = MAX(0, hi - width);
        }
        left = moved - g_WideMargin;
        if (hi - lo >= width) {
            left = CLAMP(left, lo, hi - width);
        } else {
            left = lo - (width - (hi - lo)) / 2;
        }
        moved = left + g_WideMargin;
    }
#undef RATE
    return bg->scrollX.i.hi - moved - g_WideShift;
}

// A layer of tiles about to be drawn, be it the room or its background
typedef struct {
    const u16* tiles;
    const TileDefinition* def;
    u32 flags;
    s32 order;
    s32 scrollX, scrollY;
    s32 w, h;        // in tiles
    s32 first, last; // columns that can be shown
    s32 shift;       // see LayerShift
    bool mirror;     // show its reflection past its edges
    s32 art;         // number of the layer for the new art of the rooms
} Layer;

static s32 LayerTpage(const Layer* l, s32 page) {
    s32 tpage = page + 8;

    if (l->flags & LAYER_SEMI_TRANS) {
        tpage += l->flags & LAYER_TPAGE_ID;
    }
    if (l->flags & LAYER_TPAGE_ALT) {
        tpage += 0x80;
    }
    return tpage;
}

static u16 LayerClut(const Layer* l, u16 tile) {
    return g_ClutIds[l->def->clut[tile] +
                     (l->flags & LAYER_CLUT_ALT ? 0x100 : 0)];
}

static void DrawTile(const Layer* l, u16 tile, s32 x, s32 y) {
    SPRT_16* sprite;

    if (tile == 0 || g_GpuUsage.sp16 >= MAXSPRT16_WIDE) {
        return;
    }
    sprite = &g_CurrentBuffer->sprite16[g_GpuUsage.sp16++];
    setSprt16(sprite);
    setSemiTrans(sprite, l->flags & LAYER_SEMI_TRANS);
    setShadeTex(sprite, true);
    sprite->x0 = x;
    sprite->y0 = y;
    sprite->u0 = l->def->gfxIndex[tile] << 4;
    sprite->v0 = l->def->gfxIndex[tile] & 0xF0;
    sprite->clut = LayerClut(l, tile);
    addPrim(&g_CurrentBuffer->ot[l->order + l->def->gfxPage[tile]], sprite);
}

// A sky painted for one screen has nothing past it: what is shown there is its
// reflection. A sprite can not be flipped, so these are polygons.
static POLY_FT4 mirrored[2][256];
static s32 mirroredCount;

static void DrawMirroredTile(const Layer* l, u16 tile, s32 x, s32 y) {
    const s32 page = l->def->gfxPage[tile];
    const s32 u = (l->def->gfxIndex[tile] << 4) & 0xF0;
    const s32 v = l->def->gfxIndex[tile] & 0xF0;
    POLY_FT4* poly;

    if (tile == 0 || mirroredCount >= LEN(mirrored[0])) {
        return;
    }
    poly = &mirrored[g_CurrentBuffer == &g_GpuBuffers[1]][mirroredCount++];
    setPolyFT4(poly);
    setSemiTrans(poly, l->flags & LAYER_SEMI_TRANS);
    setShadeTex(poly, true);
    setXY4(poly, x, y, x + TILE_SIZE, y, x, y + TILE_SIZE, x + TILE_SIZE,
           y + TILE_SIZE);
    setUV4(poly, u + 15, v, u, v, u + 15, v + 15, u, v + 15);
    poly->clut = LayerClut(l, tile);
    poly->tpage = LayerTpage(l, page);
    addPrim(&g_CurrentBuffer->ot[l->order + page], poly);
}

static void DrawLayer(const Layer* l) {
    // four more pixels per side, for when the camera shakes
    const s32 left = -g_WideMargin - g_WideShift - 4;
    const s32 right = DISP_STAGE_W + g_WideMargin - g_WideShift + 4;
    const s32 offsetX = g_cameraOffsetX + l->shift - l->scrollX;
    const bool wrap = l->flags & LAYER_WRAP_BG;
    const u16* row;
    DR_MODE* dr;
    RECT window = {0, 0, 255, 255};
    s32 i, tx, ty, x, y, mirror;

    for (i = 0; i < N_VERTI_TILES; i++) {
        ty = (l->scrollY >> 4) + i;
        y = ty * TILE_SIZE - l->scrollY + g_cameraOffsetY;
        if (wrap) {
            ty &= 0xF;
        }
        if (ty < 0 || ty >= l->h) {
            continue;
        }
        row = &l->tiles[ty * l->w];
        for (tx = (left - offsetX) >> 4; (x = tx * TILE_SIZE + offsetX) < right;
             tx++) {
            mirror = tx < 0 ? -1 - tx : l->w * 2 - 1 - tx;
            if (wrap) {
                if (!RoomArt_Covers(l->art, tx & 0xF, ty, row[tx & 0xF])) {
                    DrawTile(l, row[tx & 0xF], x, y);
                }
            } else if (tx >= l->first && tx < l->last) {
                if (!RoomArt_Covers(l->art, tx, ty, row[tx])) {
                    DrawTile(l, row[tx], x, y);
                }
            } else if (l->mirror && mirror >= 0 && mirror < l->w &&
                       !RoomArt_Covers(l->art, mirror, ty, row[mirror])) {
                DrawMirroredTile(l, row[mirror], x, y);
            }
        }
    }
    for (i = 0; i < 24 && g_GpuUsage.drawModes < MAX_DRAW_MODES; i++) {
        dr = &g_CurrentBuffer->drawModes[g_GpuUsage.drawModes++];
        SetDrawMode(dr, 0, 0, LayerTpage(l, i), &window);
        AddPrim(&g_CurrentBuffer->ot[i + l->order], dr);
    }
}

// RenderTilemap, on the whole wide canvas
void Wide_RenderTilemap(void) {
    Tilemap* t = &g_Tilemap;
    BgLayer* bg;
    Layer l;

    mirroredCount = 0;
    if (t->hideTimer > 0) {
        t->hideTimer--;
    } else if (t->flags & LAYER_SHOW) {
        l.tiles = t->fg;
        l.def = t->tileDef;
        l.flags = t->flags & ~LAYER_WRAP_BG;
        l.order = t->order;
        l.scrollX = t->scrollX.i.hi;
        l.scrollY = t->scrollY.i.hi;
        l.w = t->hSize * 16;
        l.h = t->vSize * 16;
        l.first = inRoom ? MAX(0, roomLeft / TILE_SIZE) : 0;
        l.last = inRoom ? MIN(l.w, roomRight / TILE_SIZE) : l.w;
        l.shift = 0;
        l.mirror = false;
        l.art = 0;
        RoomArt_AddLayer(l.art, g_CurrentBuffer->ot, l.shift);
        DrawLayer(&l);
    }
    for (bg = g_BgLayers; bg < &g_BgLayers[MAX_BG_LAYER_COUNT]; bg++) {
        if (bg->hideTimer > 0) {
            bg->hideTimer--;
        } else if (bg->flags & LAYER_SHOW) {
            l.tiles = bg->layout;
            l.def = bg->tileDef;
            l.flags = bg->flags;
            l.order = bg->order;
            l.scrollX = bg->scrollX.i.hi;
            l.scrollY = bg->scrollY.i.hi;
            l.w = bg->w * 16;
            l.h = bg->h * 16;
            l.first = 0;
            l.last = l.w;
            l.shift = LayerShift(bg);
            l.mirror = true;
            l.art = 1 + (bg - g_BgLayers);
            RoomArt_AddLayer(l.art, g_CurrentBuffer->ot, l.shift);
            DrawLayer(&l);
        }
    }
}

static void Span(const Primitive* prim, s32* min, s32* max) {
    *min = *max = prim->x0;
    switch (prim->type & 0xF) {
    case PRIM_TILE:
        *max += prim->u0;
        break;
    case PRIM_SPRT:
        *max += prim->u1;
        break;
    case PRIM_G4:
    case PRIM_GT4:
        *min = MIN(*min, prim->x3);
        *max = MAX(*max, prim->x3);
    case PRIM_GT3:
        *min = MIN(*min, prim->x2);
        *max = MAX(*max, prim->x2);
    case PRIM_LINE_G2:
        *min = MIN(*min, prim->x1);
        *max = MAX(*max, prim->x1);
        break;
    }
}

static s16 Stretch(s16 x, s32 min, s32 max, s32 left, s32 right) {
    if (x == min) {
        return left;
    }
    return x == max ? right : x;
}

// The primitive as it has to be drawn on the wide canvas. tileWidth is zero
// unless a tile becomes wider than what a Primitive can hold.
Primitive* Wide_AdjustPrim(Primitive* prim, s32* tileWidth) {
    static Primitive out;
    const s32 type = prim->type & 0xF;
    const bool fixed = prim->drawMode & (DRAW_ABSPOS | DRAW_MENU);
    s32 min, max, left, right, height, move;
    bool fromLeft, toRight, whole, half, first;
    u8 owner;

    *tileWidth = 0;
    if (g_WideMargin && g_GameState == Game_MainMenu && type == PRIM_TILE &&
        prim->v0 >= DISP_ALL_H) {
        // the two halves of the shadow that this screen comes out of
        out = *prim;
        out.x0 -= prim->x0 ? 0 : MENU_MORE;
        *tileWidth = prim->u0 + MENU_MORE;
        return &out;
    }
    if (isMelting && IsColumn(prim)) {
        out = *prim; // it is a part of what falls, see Melt
        out.x0 = out.x1 = out.x2 = out.x3 = -DISP_STAGE_W;
        return &out;
    }
    if (!inRoom || type == PRIM_ENV) {
        return prim;
    }
    move = 0;
    owner = owners[prim - g_PrimBuf];
    if (fixed || owner == OWNER_SCREEN ||
        (owner != OWNER_ROOM && prim->priority >= PRIORITY_DIALOGUE)) {
        move = -g_WideShift;
    }
    if (fixed && prim - g_PrimBuf >= MAX_PRIM_ALLOC_COUNT) {
        // only the HUD is allocated from the end during the game. Each part of
        // it goes to the closest edge, for the life of Dracula in the prologue
        move += prim->x0 < DISP_STAGE_W / 2 ? -g_WideMargin : g_WideMargin;
    }
    if (move) {
        out = *prim;
        out.x0 += move;
        out.x1 += move;
        out.x2 += move;
        out.x3 += move;
        prim = &out;
    }
    if (type != PRIM_TILE && type != PRIM_G4) {
        return prim;
    }
    // Fades, flashes, tints and gradients made to cover the 256 columns, with
    // one piece or with two halves. Whatever belongs to the room has edges of
    // its own, that have to stay where they are
    Span(prim, &min, &max);
    min -= move;
    max -= move;
    height = type == PRIM_TILE
                 ? prim->v0
                 : MAX(abs(prim->y2 - prim->y0), abs(prim->y3 - prim->y0));
    fromLeft = min <= 0 && min >= -SHAKE;
    toRight = max >= DISP_STAGE_W - 1 && max <= DISP_STAGE_W + SHAKE;
    whole = fromLeft && toRight;
    half = type == PRIM_TILE && ((min == 0 && max == DISP_STAGE_W / 2) ||
                                 (min == DISP_STAGE_W / 2 && toRight));
    // the first of a row of tiles as tall as the screen
    first = type == PRIM_TILE && min == 0 && height >= 0xE0;
    if (height < 4 || !(whole || half || first)) {
        return prim;
    }
    min += move;
    max += move;
    left = fromLeft ? -WIDE_MORE - SHAKE : min;
    right = toRight ? DISP_STAGE_W + WIDE_MORE + SHAKE : max;
    out = *prim;
    if (type == PRIM_TILE) {
        out.x0 = left;
        *tileWidth = right - left;
    } else {
        out.x0 = Stretch(prim->x0, min, max, left, right);
        out.x1 = Stretch(prim->x1, min, max, left, right);
        out.x2 = Stretch(prim->x2, min, max, left, right);
        out.x3 = Stretch(prim->x3, min, max, left, right);
    }
    return &out;
}

// After drawing prim, tells what else has to be drawn because of
// DRAW_WIDE_LEFT and DRAW_WIDE_RIGHT: the same thing, 256 columns to that side,
// as long as it does not touch the columns the game knows about.
Primitive* Wide_RepeatPrim(const Primitive* prim) {
    static Primitive out;
    static u16 left;
    s32 min, max, shift;

    if (prim != &out) {
        left = prim->drawMode & (DRAW_WIDE_LEFT | DRAW_WIDE_RIGHT);
        if (!inRoom || !left) {
            return NULL;
        }
        out = *prim;
        out.drawMode &= ~(DRAW_WIDE_LEFT | DRAW_WIDE_RIGHT);
    }
    while (left) {
        // out may be the copy on the left: from there, the one on the right is
        // two screens away
        if (left & DRAW_WIDE_LEFT) {
            shift = -DISP_STAGE_W;
            left &= ~DRAW_WIDE_LEFT;
        } else {
            shift = prim == &out ? DISP_STAGE_W * 2 : DISP_STAGE_W;
            left = 0;
        }
        out.x0 += shift;
        out.x1 += shift;
        out.x2 += shift;
        out.x3 += shift;
        prim = &out;
        Span(&out, &min, &max);
        if (max <= 2 || min >= DISP_STAGE_W - 2) {
            return &out;
        }
    }
    return NULL;
}

#ifdef PSYZ_SHADOW_1X // test builds only
#include <dlfcn.h>
#include <stdlib.h>

extern LayoutEntity** g_pStObjLayoutHorizontal;
extern PfnEntityUpdate* PfnEntityUpdates;

// SOTN_WIDE_AUDIT=1 makes all of these log what the wide screen gives away

// is there any tile at x, y of the canvas?
static bool HasTile(s32 x, s32 y) {
    const Tilemap* t = &g_Tilemap;
    const BgLayer* bg = &g_BgLayers[0];
    s32 tx, ty;

    if (t->flags & LAYER_SHOW) {
        tx = (x - g_WideShift + t->scrollX.i.hi) >> 4;
        ty = (y + t->scrollY.i.hi) >> 4;
        if (tx >= 0 && tx < t->hSize * 16 && ty >= 0 && ty < t->vSize * 16 &&
            t->fg[tx + ty * t->hSize * 16]) {
            return true;
        }
    }
    if (bg->flags & LAYER_SHOW) {
        tx = (x - g_WideShift - LayerShift(bg) + bg->scrollX.i.hi) >> 4;
        ty = (y + bg->scrollY.i.hi) >> 4;
        if (bg->flags & LAYER_WRAP_BG) {
            tx &= 0xF;
            ty &= 0xF;
        }
        return tx >= 0 && tx < bg->w * 16 && ty >= 0 && ty < bg->h * 16 &&
               bg->layout[tx + ty * bg->w * 16];
    }
    return false;
}

// once per room, the holes in the tilemaps
static void AuditTiles(void) {
    static u32 seen[1024];
    static s32 seenCount;
    s32 x, y, i, middle, sides;
    u32 key;

    if (roomRight - roomLeft <= DISP_STAGE_W) {
        return;
    }
    middle = sides = 0;
    for (y = 8; y < DISP_ALL_H - 16; y += 16) {
        for (x = 4 - g_WideMargin; x < DISP_STAGE_W + g_WideMargin; x += 16) {
            if (!HasTile(x, y)) {
                if (x + g_WideShift >= 0 && x < DISP_STAGE_W + g_WideShift) {
                    middle++;
                } else {
                    sides++;
                }
            }
        }
    }
    key = g_StageId << 24 | (g_Tilemap.left & 0x3F) << 18 |
          (g_Tilemap.top & 0x3F) << 12 | (roomLeft & 0xFFF);
    for (i = 0; i < seenCount && seen[i] != key; i++) {
    }
    // 84 cells at the sides, 224 in the middle
    if (i < seenCount || seenCount == LEN(seen) || sides < 4 ||
        sides * 224 < middle * 84 * 2) {
        return;
    }
    seen[seenCount++] = key;
    printf("wide: stage %X (%s) room %d,%d holes %d at the sides, %d in the "
           "middle, layer %X kind %d of %d screens, room of %d, scroll %d "
           "frame %u\n",
           g_StageId, g_StagesLba[g_StageId].ovlName, g_Tilemap.left,
           g_Tilemap.top, sides, middle, g_BgLayers[0].flags,
           g_BgLayers[0].scrollKind, g_BgLayers[0].w,
           (roomRight - roomLeft) / 256, g_Tilemap.scrollX.i.hi, g_Timer);
}

// once per room, the entities that pop into view. The
// game creates them 64 columns past the 256 it knows. Near the ends of a room
// the picture slides and there are 88 of them on one side
static void AuditSpawns(void) {
    static u32 seen[1024];
    static s32 seenCount;
    const s32 far = DISP_STAGE_W + g_WideMargin * 2; // from the end of the room
    const s32 near = DISP_STAGE_W + 64;
    const LayoutEntity* obj;
    u32 key;
    s32 i, x;
    Dl_info info;

    if (roomRight - roomLeft <= DISP_STAGE_W) {
        return;
    }
    key = g_StageId << 24 | GetRoomLoadDef()->objLayoutId;
    for (i = 0; i < seenCount && seen[i] != key; i++) {
    }
    if (i < seenCount || seenCount == LEN(seen)) {
        return;
    }
    seen[seenCount++] = key;
    obj = g_pStObjLayoutHorizontal[GetRoomLoadDef()->objLayoutId];
    if (obj->posX != 0xFFFE) {
        printf("wide: spawns of stage %X (%s) room %d,%d are random\n",
               g_StageId, g_StagesLba[g_StageId].ovlName, g_Tilemap.left,
               g_Tilemap.top);
        return;
    }
    for (obj++; obj->posX != 0xFFFF; obj++) {
        x = obj->posX;
        if ((x > roomLeft + near && x <= roomLeft + far) ||
            (x < roomRight - near && x >= roomRight - far)) {
            i = obj->entityId & 0x3FF;
            memset(&info, 0, sizeof(info));
            dladdr((void*)PfnEntityUpdates[i - 1], &info);
            printf("wide: pops in stage %X (%s) room %d,%d x %d of %d id %X "
                   "params %X %s\n",
                   g_StageId, g_StagesLba[g_StageId].ovlName, g_Tilemap.left,
                   g_Tilemap.top, x - roomLeft, roomRight - roomLeft, i,
                   obj->params, info.dli_sname ? info.dli_sname : "?");
        }
    }
}

// once per room, the effects that cover all of the 256 columns of the game but
// not all of the canvas
static void AuditEffects(void) {
    enum { FIRST = -128, LAST = 384 };
    static u32 seen[512];
    static s32 seenCount;
    u8 covered[LAST - FIRST];
    s32 i, j, x, min, max, first, last, count, tileWidth;
    Entity* e;
    Primitive *prim, *adjusted;
    u32 key;

    first = MAX(-g_WideMargin - g_WideShift, roomLeft - g_Tilemap.scrollX.i.hi);
    last = MIN(DISP_STAGE_W + g_WideMargin - g_WideShift,
               roomRight - g_Tilemap.scrollX.i.hi);
    for (i = 0, e = g_Entities; i < TOTAL_ENTITY_COUNT; i++, e++) {
        if (!e->entityId || !(e->flags & FLAG_HAS_PRIMS) || e->primIndex < 0) {
            continue;
        }
        memset(covered, 0, sizeof(covered));
        prim = &g_PrimBuf[e->primIndex];
        for (j = 0; prim && j < MAX_PRIM_COUNT; j++, prim = prim->next) {
            if (!prim->type || (prim->type & 0xF) == PRIM_ENV ||
                (prim->drawMode & DRAW_HIDE)) {
                continue;
            }
            adjusted = Wide_AdjustPrim(prim, &tileWidth);
            Span(adjusted, &min, &max);
            if (tileWidth) {
                max = min + tileWidth;
            }
            for (x = MAX(min, FIRST); x < MIN(max, LAST); x++) {
                covered[x - FIRST] = 1;
            }
        }
        for (x = 0, count = 0; x < DISP_STAGE_W; x++) {
            count += covered[x - FIRST];
        }
        if (count < DISP_STAGE_W - 8) {
            continue;
        }
        for (x = first, count = 0, min = LAST, max = FIRST; x < last; x++) {
            if (!covered[x - FIRST]) {
                count++;
                min = MIN(min, x);
                max = MAX(max, x);
            }
        }
        key = g_StageId << 24 | (g_Tilemap.left & 0x3F) << 18 |
              (g_Tilemap.top & 0x3F) << 12 | (e->entityId & 0xFFF);
        for (j = 0; j < seenCount && seen[j] != key; j++) {
        }
        if (count < 4 || j < seenCount || seenCount == LEN(seen)) {
            continue;
        }
        seen[seenCount++] = key;
        printf(
            "wide: stage %X (%s) room %d,%d entity %d id %X params %X misses "
            "%d columns from %d to %d, view %d to %d\n",
            g_StageId, g_StagesLba[g_StageId].ovlName, g_Tilemap.left,
            g_Tilemap.top, i, e->entityId, e->params, count, min, max, first,
            last);
    }
}

// the most primitives a stage ever had in use, of the 0x400 there are
static void AuditPool(void) {
    static u32 stage = -1;
    static s32 most;
    s32 i, used = 0;

    if (stage != g_StageId) {
        stage = g_StageId;
        most = MAX_PRIM_ALLOC_COUNT / 2;
    }
    for (i = 0; i < MAX_PRIM_ALLOC_COUNT; i++) {
        used += g_PrimBuf[i].type != PRIM_NONE;
    }
    if (used > most) {
        most = used;
        printf("wide: pool of stage %X (%s) room %d,%d has %d in use\n",
               g_StageId, g_StagesLba[g_StageId].ovlName, g_Tilemap.left,
               g_Tilemap.top, used);
    }
}

static void Audit(void) {
    static s32 enabled = -1;

    if (enabled < 0) {
        enabled = getenv("SOTN_WIDE_AUDIT") != NULL;
    }
    if (enabled && g_GameStep == Play_Default &&
        g_GameEngineStep == Engine_Normal) {
        AuditTiles();
        AuditSpawns();
        AuditEffects();
        AuditPool();
    }
}
#endif
