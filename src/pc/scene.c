// SPDX-License-Identifier: AGPL-3.0-or-later
// Portrait of a frame, for a renderer that is not the PS1 one. See scene.h for
// what C code gets. For tools and tests it can be written to disk:
//   SOTN_SCENE=dir:900,1200      save the frames that come 900 and 1200 after
//                                the start, each in its own dir/<frame>
//   SOTN_SCENE=dir:+110          with SOTN_TOUR: 110 frames after getting to
//                                every spot, in dir/<spot>-110
//   SOTN_SCENE_COST=1            look at every frame, like a renderer would,
//                                and tell how long it takes
//
// A saved frame is made of
//   scene.json      everything but the pictures
//   photo.png       what the game drew, to compare
//   vram.png        the 1024x512 VRAM before drawing, one byte per pixel and so
//                   2048 wide
//   tex/PPP-CCCC.png  texture page PPP seen with palette CCCC, both hex and as
//                   the PS1 numbers them. A paletted picture of 256x256, so
//                   that the palette can be swapped. Alpha is 0 for the
//                   transparent color, 254 for colors that become semi
//                   transparent when the figure has "blend", 255 otherwise
//
// It all happens right before the ordering table is drawn. Rather than guessing
// what the three render functions of the game did, it reads their output: they
// tell which layer, entity or primitive comes next through Scene_Owner, and the
// packets they create from there on belong to it.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE // Dl_info on Linux
#endif
#include <game.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(path, mode) _mkdir(path)
#else
#include <dlfcn.h>
#endif
#include "pc.h"
#include "roomart.h"
#include "effectart.h"
#include "spriteart.h"
#include "scene.h"

extern Lba g_StagesLba[];
extern EnemyDef g_EnemyDefs[];

#define HUD_ORDER 0x1E0 // nothing of the room is this close

typedef struct {
    s16 owner, index;
    GpuUsage from;
} Mark;

static SceneFrame frame;
static SceneRenderer sceneRenderer;
static bool active;
static Mark marks[2 + SCENE_MAX_LAYERS + TOTAL_ENTITY_COUNT + MAX_PRIM_COUNT];
static int nMarks;
static u32 marksTimer;

// called by the game on every step of its render loops
void Scene_Owner(int owner, int index) {
    if (!active) {
        return;
    }
    if (marksTimer != g_Timer) {
        marksTimer = g_Timer;
        nMarks = 0;
    }
    if (nMarks < LEN(marks)) {
        marks[nMarks].owner = owner;
        marks[nMarks].index = index;
        marks[nMarks++].from = g_GpuUsage;
    }
}

void Scene_SetRenderer(SceneRenderer renderer) {
    sceneRenderer = renderer;
    active = active || renderer;
}

// Looking for a symbol is slow, so the ones of the stage are remembered until
// it goes away. The text is copied because it goes away too
static struct {
    PfnEntityUpdate f;
    char name[60];
} names[1024];

static const char* FunctionName(PfnEntityUpdate f, bool forgets) {
    int i = ((uintptr_t)f >> 2) % LEN(names);
#ifdef _WIN32
    const char* name;
#else
    Dl_info info;
#endif

    if (!f) {
        return "";
    }
    if (names[i].f != f || forgets) {
        names[i].f = f;
        names[i].name[0] = '\0';
#ifdef _WIN32
        if ((name = Win_FunctionName((void*)f))) {
            snprintf(names[i].name, sizeof(names[i].name), "%s", name);
        }
#else
        if (dladdr((void*)f, &info) && info.dli_sname) {
            snprintf(names[i].name, sizeof(names[i].name), "%s",
                     info.dli_sname);
        }
#endif
    }
    return names[i].name;
}

void Scene_ForgetNames(void) { memset(names, 0, sizeof(names)); }

static bool HasAnyOf(const char* s, const char* const* words) {
    for (; *words; words++) {
        if (strstr(s, *words)) {
            return true;
        }
    }
    return false;
}

// Parts of the scenery and effects have an enemy id too, one without a name
static const char* GetEnemyName(const Entity* e) {
    const Entity* other;
    int i, id = e->enemyId;

    if (!id && e->entityId > 0x20) {
        // the pieces that fly around when an enemy dies: same entity, no enemy
        for (i = STAGE_ENTITY_START; !id && i < TOTAL_ENTITY_COUNT; i++) {
            other = &g_Entities[i];
            if (other->entityId == e->entityId) {
                id = other->enemyId;
            }
        }
    }
    if (!id || id >= 400 || !g_EnemyDefs[id].name ||
        (u8)g_EnemyDefs[id].name[0] == 0xFF) {
        return NULL;
    }
    return g_EnemyDefs[id].name;
}

static SceneRole GetRole(int index, const char* name, const char* enemyName) {
    static const char* const items[] = {
        "ItemDrop", "HeartDrop",   "PrizeDrop", "Relic", "EquipItem",
        "UniqueDrop", "MoneyDrop", "LifeUp",    "HeartVessel", NULL};
    static const char* const effects[] = {
        "Explosion", "Effect", "Blink",  "Smoke",  "Dust",   "Particle",
        "Splash",    "Steam",  "Damage", "Intense", "Debris", "Puff",
        "Sparkle",   "Shadow", "Number", "Bubble",  "Blood",  "Fog",
        "Rain",      "Glow",   "Flame",  "Ember",   "Lightning", NULL};

    if (index < 4) {
        return SCENE_PLAYER; // the other three are the trail he leaves
    }
    if (index < 0x10) {
        return SCENE_SERVANT;
    }
    if (index < STAGE_ENTITY_START) {
        return SCENE_WEAPON;
    }
    if (HasAnyOf(name, items)) {
        return SCENE_ITEM;
    }
    if (enemyName) {
        return SCENE_ENEMY;
    }
    return HasAnyOf(name, effects) ? SCENE_EFFECT : SCENE_SCENERY;
}

SceneRole Scene_GetEntityRole(int index) {
    const Entity* e = &g_Entities[index];

    return GetRole(
        index, FunctionName(e->pfnUpdate, index < STAGE_ENTITY_START),
        index < STAGE_ENTITY_START ? NULL : GetEnemyName(e));
}

static void GetParallax(int kind, float* x, float* y) {
    // see func_800F0940
    static const float factors[][2] = {
        {0, 0}, {1, 1}, {.5, .5}, {.5, 1}, {1, .5}, {.5, .5}, {.5, .5}, {.5, 0},
    };

    kind = kind < LEN(factors) ? kind : 0;
    *x = factors[kind][0];
    *y = factors[kind][1];
}

static void SetLayerFlags(SceneLayer* layer, u32 flags) {
    layer->wrap = (flags & LAYER_WRAP_BG) != 0;
    layer->altPalette = (flags & LAYER_CLUT_ALT) != 0;
    layer->modeBits = 8;
    if (flags & LAYER_SEMI_TRANS) {
        layer->blend = true;
        layer->blendMode = (flags & LAYER_TPAGE_ID) >> 5;
        layer->modeBits += flags & LAYER_TPAGE_ID;
    }
    if (flags & LAYER_TPAGE_ALT) {
        layer->modeBits += 0x80;
    }
}

static void GetLayers(void) {
    SceneLayer* layer = frame.layers;
    BgLayer* bg;
    int i;

    memset(frame.layers, 0, sizeof(frame.layers));
    frame.collision = NULL;
    // from here to there the data of the previous stage is gone, but not the
    // pointers to it
    frame.inRoom = g_GameState == Game_Play && g_GameStep == Play_Default &&
                   g_GameEngineStep != Engine_Init;
    if (!frame.inRoom) {
        Scene_ForgetNames();
        return;
    }
    if (g_Tilemap.tileDef && g_Tilemap.fg) {
        SetLayerFlags(layer, g_Tilemap.flags);
        layer->wrap = false;
        layer->visible = g_Tilemap.flags & LAYER_SHOW;
        layer->order = g_Tilemap.order;
        layer->parallaxX = layer->parallaxY = 1;
        layer->scrollX = g_Tilemap.scrollX.i.hi;
        layer->scrollY = g_Tilemap.scrollY.i.hi;
        layer->w = g_Tilemap.hSize * 16;
        layer->h = g_Tilemap.vSize * 16;
        layer->tiles = g_Tilemap.fg;
        layer->tileset = g_Tilemap.tileDef;
        frame.collision = g_Tilemap.tileDef->collision;
    }
    for (i = 0; i < MAX_BG_LAYER_COUNT; i++) {
        bg = &g_BgLayers[i];
        layer++;
        if (!(bg->flags & LAYER_SHOW) || !bg->tileDef || !bg->layout) {
            continue;
        }
        SetLayerFlags(layer, bg->flags);
        layer->visible = true;
        layer->order = bg->order;
        layer->scrollKind = bg->scrollKind;
        GetParallax(i ? 0 : bg->scrollKind, &layer->parallaxX,
                    &layer->parallaxY);
        layer->scrollX = bg->scrollX.i.hi;
        layer->scrollY = bg->scrollY.i.hi;
        layer->w = bg->w * 16;
        layer->h = bg->h * 16;
        layer->tiles = bg->layout;
        layer->tileset = bg->tileDef;
    }
}

static void MarkDrawnLayers(void) {
    int i;

    for (i = 0; i < nMarks; i++) {
        if (marks[i].owner == SCENE_OWNER_LAYER) {
            frame.layers[marks[i].index].drawn =
                frame.layers[marks[i].index].visible;
        }
    }
}

static s16 primOwner[MAX_PRIM_COUNT]; // entity, or -1

static void GetEntities(void) {
    SceneEntity* out;
    Primitive* prim;
    Entity* e;
    int i, n;

    memset(primOwner, -1, sizeof(primOwner));
    for (i = 0; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        out = &frame.entities[i];
        memset(out, 0, sizeof(*out));
        out->entity = e;
        out->name = "";
        out->firstFigure = -1;
        // the player has no id of its own
        if (!e->entityId && !e->animSet && !(e->flags & FLAG_HAS_PRIMS)) {
            continue;
        }
        // the code of weapons may change without leaving the stage
        out->name = FunctionName(e->pfnUpdate, i < STAGE_ENTITY_START);
        if (i >= STAGE_ENTITY_START) {
            out->enemyName = GetEnemyName(e);
        }
        out->role = GetRole(i, out->name, out->enemyName);
        out->x = e->posX.val + (g_Tilemap.scrollX.i.hi << 16);
        out->y = e->posY.val + (g_Tilemap.scrollY.i.hi << 16);
        out->facingLeft = e->facingLeft;
        if (!(e->flags & FLAG_HAS_PRIMS) || e->primIndex < 0 ||
            e->primIndex >= MAX_PRIM_COUNT) {
            continue;
        }
        prim = &g_PrimBuf[e->primIndex];
        for (n = 0; prim && n < MAX_PRIM_COUNT; prim = prim->next, n++) {
            if (prim < g_PrimBuf || prim >= &g_PrimBuf[MAX_PRIM_COUNT]) {
                break;
            }
            primOwner[prim - g_PrimBuf] = i;
        }
    }
}

// Who created the nth packet of one kind, for the buffer of that kind
typedef struct {
    const u8* start;
    size_t size;
    int count;
    size_t usage; // offset in GpuUsage
} Pool;

static bool FindOwner(const void* packet, int* owner, int* index) {
#define POOL(field, n, name)                                                   \
    {(u8*)g_CurrentBuffer->field, sizeof(g_CurrentBuffer->field[0]), n,        \
     offsetof(GpuUsage, name)}
    const Pool pools[] = {
        POOL(polyGT4, MAX_POLY_GT4_COUNT, gt4),
        POOL(polyG4, MAX_POLY_G4_COUNT, g4),
        POOL(polyGT3, MAX_POLY_GT3_COUNT, gt3),
        POOL(lineG2, MAX_LINE_G2_COUNT, line),
        POOL(sprite16, MAXSPRT16, sp16),
        POOL(tiles, MAX_TILE_COUNT, tile),
        POOL(sprite, MAX_SPRT_COUNT, sp),
        POOL(env, MAX_ENV_COUNT, env),
    };
#undef POOL
    const Pool* pool;
    const u8* p = packet;
    u32 nth;
    int i, lo, hi, mid;

    for (i = 0; i < LEN(pools); i++) {
        pool = &pools[i];
        if (p < pool->start || p >= pool->start + pool->size * pool->count) {
            continue;
        }
        nth = (p - pool->start) / pool->size;
        // the last one that started at or before that packet
        lo = 0;
        hi = nMarks;
        while (lo < hi) {
            mid = (lo + hi) / 2;
            if (*(u32*)((u8*)&marks[mid].from + pool->usage) <= nth) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (!lo) {
            return false;
        }
        *owner = marks[lo - 1].owner;
        *index = marks[lo - 1].index;
        return true;
    }
    return false;
}

// what the GPU remembers from a packet to the next
static struct {
    u16 mode; // tpage and dithering
    u8 window[4];
    int left, top, right, bottom;
    int offsetX, offsetY;
} gpu;

static int GetTarget(void) {
    SceneTarget t;
    int i;

    t.x = gpu.left;
    t.y = gpu.top;
    t.w = gpu.right - gpu.left + 1;
    t.h = gpu.bottom - gpu.top + 1;
    t.offsetX = gpu.offsetX;
    t.offsetY = gpu.offsetY;
    for (i = 0; i < frame.nTargets; i++) {
        if (!memcmp(&t, &frame.targets[i], sizeof(t))) {
            return i;
        }
    }
    if (i == SCENE_MAX_TARGETS) {
        frame.nUnknown++;
        return i - 1;
    }
    frame.targets[frame.nTargets++] = t;
    return i;
}

static SceneFigure* NewFigure(SceneShape shape, int order) {
    SceneFigure* f;

    if (frame.nFigures >= SCENE_MAX_FIGURES) {
        frame.nUnknown++;
        return NULL;
    }
    f = &frame.figures[frame.nFigures++];
    memset(f, 0, sizeof(*f));
    f->shape = shape;
    f->order = order;
    f->owner = SCENE_OWNER_NONE;
    f->ownerIndex = f->prim = -1;
    return f;
}

static void SetCorners(s16* x, s16* y, int left, int top, int w, int h) {
    x[0] = x[2] = left;
    x[1] = x[3] = left + w;
    y[0] = y[1] = top;
    y[2] = y[3] = top + h;
}

static int SignExtend11(int v) { return ((v & 0x7FF) ^ 0x400) - 0x400; }

// a polygon, line or rectangle, in the words the PS1 GPU takes
static void AddFigure(
    const u32* words, int len, const void* packet, int order) {
    const u8 code = words[0] >> 24;
    const bool gouraud = (code & 0x10) != 0;
    const bool textured = (code & 4) != 0 && (code & 0xE0) != 0x40;
    const u32* w = words;
    SceneFigure* f;
    int i, n, width, height, owner, index;

    switch (code >> 5) {
    case 1:
        n = code & 8 ? 4 : 3;
        break;
    case 2:
        n = 2;
        break;
    default:
        n = 1;
        break;
    }
    if (((code >> 5) == 2 && (code & 8)) ||
        len < n * (1 + textured) + (n > 1 && gouraud ? n : 1)) {
        frame.nUnknown++; // lines of many points: the game has none
        return;
    }
    f = NewFigure(n == 4   ? SCENE_QUAD
                  : n == 3 ? SCENE_TRI
                  : n == 2 ? SCENE_LINE
                           : SCENE_RECT,
                  order);
    if (!f) {
        return;
    }
    f->target = GetTarget();
    f->textured = textured;
    f->shaded = textured && !(code & 1);
    f->blend = (code & 2) != 0;
    f->tpage = gpu.mode & 0x1FF;
    memcpy(f->window, gpu.window, sizeof(f->window));
    for (i = 0; i < 4; i++) {
        if (i < n && (!i || (gouraud && n > 1))) {
            f->rgb[i][0] = *w;
            f->rgb[i][1] = *w >> 8;
            f->rgb[i][2] = *w++ >> 16;
        } else {
            memcpy(f->rgb[i], f->rgb[0], sizeof(f->rgb[i]));
        }
        if (i >= n) {
            continue;
        }
        f->x[i] = SignExtend11(*w);
        f->y[i] = SignExtend11(*w++ >> 16);
        if (textured) {
            f->u[i] = *w & 0xFF;
            f->v[i] = (*w >> 8) & 0xFF;
            if (i == 0) {
                f->clut = *w >> 16;
            } else if (i == 1) {
                f->tpage = (*w >> 16) & 0x1FF;
            }
            w++;
        }
    }
    if (n == 1) {
        switch ((code >> 3) & 3) {
        case 0:
            width = *w & 0xFFFF;
            height = *w >> 16;
            break;
        case 1:
            width = height = 1;
            break;
        case 2:
            width = height = 8;
            break;
        default:
            width = height = 16;
            break;
        }
        SetCorners(f->x, f->y, f->x[0], f->y[0], width, height);
        SetCorners(f->u, f->v, f->u[0], f->v[0], width, height);
    }
    f->blendMode = (f->tpage >> 5) & 3;
    // rectangles and textures shown as they are never dither
    f->dither = (gpu.mode & 0x200) && n > 1 &&
                (n == 2 || gouraud || f->shaded);
    if (!FindOwner(packet, &owner, &index)) {
        return;
    }
    f->owner = owner;
    f->ownerIndex = index;
    if (owner == SCENE_OWNER_PRIM) {
        f->prim = index;
        // the digits of the HUD do not have the flag
        f->fixed = order >= HUD_ORDER || (g_PrimBuf[index].drawMode &
                                          (DRAW_ABSPOS | DRAW_MENU)) != 0;
        if (primOwner[index] >= 0) {
            f->owner = SCENE_OWNER_ENTITY;
            f->ownerIndex = primOwner[index];
        }
    }
}

static void RunCommands(
    const u_long* words, int len, const void* packet, int order) {
    SceneFigure* f;
    u32 op, masks[2], offsets[2], rect[3];
    int i, j;

    for (i = 0; i < len; i++) {
        op = words[i];
        switch (op >> 24) {
        case 0x00:
        case 0x01:
        case 0xE6:
            break;
        case ROOMART_OPCODE:
            return; // new art instead of a layer
        case SPRITEART_OPCODE: { // the 3D view shows the original sprite
            const POLY_GT4* poly = SpriteArt_GetOriginal(op);

            AddFigure((u32*)&poly->r0, getlen(poly), poly, order);
            return;
        }
        case EFFECTART_OPCODE: {
            const POLY_GT4* poly = EffectArt_GetOriginal(op);

            if (poly) {
                AddFigure((u32*)&poly->r0, getlen(poly), poly, order);
            }
            return;
        }
        case SPRITESHAPE_OPCODE: {
            const POLY_GT4* poly;

            for (j = 0; (poly = SpriteArt_GetPiece(op, j)); j++) {
                AddFigure((u32*)&poly->r0, getlen(poly), poly, order);
            }
            return;
        }
        case 0x02:
            f = NewFigure(SCENE_FILL, order);
            if (f && i + 2 < len) {
                for (j = 0; j < 4; j++) {
                    f->rgb[j][0] = op;
                    f->rgb[j][1] = op >> 8;
                    f->rgb[j][2] = op >> 16;
                }
                SetCorners(f->x, f->y, (s16)words[i + 1],
                           (s16)(words[i + 1] >> 16), (s16)words[i + 2],
                           (s16)(words[i + 2] >> 16));
            }
            i += 2;
            break;
        case 0xE1:
            gpu.mode = op & 0x3FF;
            break;
        case 0xE2:
            for (j = 0; j < 2; j++) {
                masks[j] = ((op >> (j * 5)) & 0x1F) * 8;
                offsets[j] = ((op >> (10 + j * 5)) & 0x1F) * 8;
                gpu.window[j] = ~masks[j];
                gpu.window[2 + j] = offsets[j] & masks[j];
            }
            break;
        case 0xE3:
            gpu.left = op & 0x3FF;
            gpu.top = (op >> 10) & 0x3FF;
            break;
        case 0xE4:
            gpu.right = op & 0x3FF;
            gpu.bottom = (op >> 10) & 0x3FF;
            break;
        case 0xE5:
            gpu.offsetX = SignExtend11(op);
            gpu.offsetY = SignExtend11(op >> 11);
            break;
        case 0x60: // SetDrawEnv clears with one
            if (i + 2 < len) {
                for (j = 0; j < 3; j++) {
                    rect[j] = words[i + j];
                }
                AddFigure(rect, 3, packet, order);
                i += 2;
                break;
            }
        default:
            frame.nUnknown++;
            return; // no idea of how long it is
        }
    }
}

static void GetFigures(OT_TYPE* ot) {
    static s16 partsOfLayer[SCENE_MAX_LAYERS];
    DRAWENV* env = &g_CurrentBuffer->draw;
    SceneEntity* e;
    SceneFigure* f;
    P_TAG* p;
    bool last;
    int i, len, order = 0;

    frame.nTargets = frame.nFigures = frame.nUnknown = 0;
    gpu.mode = env->tpage | (env->dtd ? 0x200 : 0);
    memset(gpu.window, 0, sizeof(gpu.window));
    gpu.window[0] = gpu.window[1] = 0xFF;
    gpu.left = env->clip.x;
    gpu.top = env->clip.y;
    gpu.right = env->clip.x + env->clip.w - 1;
    gpu.bottom = env->clip.y + env->clip.h - 1;
    gpu.offsetX = env->ofs[0];
    gpu.offsetY = env->ofs[1];
    GetTarget(); // so that the screen is always the first
    if (env->isbg) {
        frame.background[0] = env->r0;
        frame.background[1] = env->g0;
        frame.background[2] = env->b0;
    }
    for (p = (P_TAG*)ot, last = false; !last; p = (P_TAG*)nextPrim(p)) {
        last = isendprim(p);
        if ((OT_TYPE*)p >= ot && (OT_TYPE*)p < ot + OTSIZE) {
            order = (OT_TYPE*)p - ot;
        }
        len = getlen(p);
        if (len && getcode(p) >= 0x20 && getcode(p) < 0x80) {
            AddFigure((u32*)&p->r0, len, p, order);
        } else if (len) {
            RunCommands((u_long*)&p->r0, len, p, order);
        }
    }

    memset(partsOfLayer, 0, sizeof(partsOfLayer));
    for (i = 0, f = frame.figures; i < frame.nFigures; i++, f++) {
        if (f->owner == SCENE_OWNER_LAYER) {
            f->part = partsOfLayer[f->ownerIndex]++;
        } else if (f->owner == SCENE_OWNER_ENTITY) {
            e = &frame.entities[f->ownerIndex];
            if (!e->nFigures) {
                e->firstFigure = i;
            }
            e->drawn = true;
            f->part = e->nFigures++;
        }
    }
}

static double Now(void) {
    struct timespec t;

#if defined(CLOCK_THREAD_CPUTIME_ID) && !defined(_WIN32)
    // whatever else the computer is busy with does not count, nor does waiting
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
#else
    timespec_get(&t, TIME_UTC);
#endif
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static double captureMs; // of the last frame
static u16 vramCopy[512][1024];

static void Capture(OT_TYPE* ot) {
    double start = Now();

    if (marksTimer != g_Timer) {
        nMarks = 0;
    }
    frame.timer = g_Timer;
    frame.stageId = g_StageId;
    frame.stageName = g_StagesLba[g_StageId].ovlName;
    frame.roomX = g_Tilemap.left;
    frame.roomY = g_Tilemap.top;
    frame.roomW = g_Tilemap.width;
    frame.roomH = g_Tilemap.height;
    frame.cameraX = g_Tilemap.scrollX.i.hi;
    frame.cameraY = g_Tilemap.scrollY.i.hi;
    frame.shakeX = g_cameraOffsetX;
    frame.shakeY = g_cameraOffsetY;
    GetLayers();
    MarkDrawnLayers();
    GetEntities();
    GetFigures(ot);
    captureMs = Now() - start;
}

const u16 (*Scene_ReadVram(void))[1024] {
    RECT all = {0, 0, 1024, 512};

    StoreImage(&all, (u_long*)vramCopy);
    DrawSync(0);
    return vramCopy;
}

static void CountCost(const SceneFrame* s) {
    static double capture, vram, worst;
    static int n, figures;
    double vramMs = Now();

    Scene_ReadVram();
    vramMs = Now() - vramMs;
    capture += captureMs;
    vram += vramMs;
    figures += s->nFigures;
    if (worst < captureMs + vramMs) {
        worst = captureMs + vramMs;
    }
    if (++n == 600) {
        printf("scene: %.3f ms a frame to look at %d figures, %.3f ms to read "
               "the VRAM, worst %.3f ms\n",
               capture / n, figures / n, vram / n, worst);
        capture = vram = worst = 0;
        n = figures = 0;
    }
}

void Scene_GetTileShape(int x, int y, u16 rows[16]) {
    Collider col;
    int i, j;

    // the game is asked in screen coordinates
    x = x * 16 - g_Tilemap.scrollX.i.hi;
    y = y * 16 - g_Tilemap.scrollY.i.hi;
    for (i = 0; i < 16; i++) {
        rows[i] = 0;
        for (j = 0; j < 16; j++) {
            g_api.CheckCollision(x + j, y + i, &col, 0);
            if (col.effects & EFFECT_SOLID) {
                rows[i] |= 0x8000 >> j;
            }
        }
    }
}

// PNG without compression, to depend on nothing

typedef struct {
    FILE* f;
    u32 crc, a, b;
} Png;

static void PngBytes(Png* png, const void* data, size_t len) {
    static u32 table[256];
    const u8* p = data;
    size_t i;
    u32 c;
    int j, k;

    if (!table[1]) {
        for (j = 0; j < 256; j++) {
            for (c = j, k = 0; k < 8; k++) {
                c = c & 1 ? 0xEDB88320 ^ (c >> 1) : c >> 1;
            }
            table[j] = c;
        }
    }
    for (i = 0; i < len; i++) {
        png->crc = table[(png->crc ^ p[i]) & 0xFF] ^ (png->crc >> 8);
    }
    fwrite(data, 1, len, png->f);
}

static void PngBe32(Png* png, u32 v) {
    u8 b[4] = {v >> 24, v >> 16, v >> 8, v};

    PngBytes(png, b, 4);
}

static void PngBegin(Png* png, const char* type, u32 len) {
    PngBe32(png, len);
    png->crc = 0xFFFFFFFF;
    PngBytes(png, type, 4);
}

static void PngEnd(Png* png) { PngBe32(png, ~png->crc); }

// palette: n colors of the PS1, or NULL for channels of a byte each
static bool WritePng(const char* path, const u8* pixels, int w, int h,
                     int bytesPerRow, int bits, int channels,
                     const u16* palette) {
    u8 rgb[256 * 3], alpha[256], head[5];
    int i, y, n = 1 << bits;
    Png png = {fopen(path, "wb")};

    if (!png.f) {
        return false;
    }
    fwrite("\x89PNG\r\n\x1a\n", 8, 1, png.f);
    PngBegin(&png, "IHDR", 13);
    PngBe32(&png, w);
    PngBe32(&png, h);
    head[0] = bits;
    head[1] = palette ? 3 : channels == 4 ? 6 : channels == 3 ? 2 : 0;
    head[2] = head[3] = head[4] = 0;
    PngBytes(&png, head, 5);
    PngEnd(&png);
    if (palette) {
        for (i = 0; i < n; i++) {
            for (y = 0; y < 3; y++) {
                head[0] = (palette[i] >> (y * 5)) & 0x1F;
                rgb[i * 3 + y] = head[0] << 3 | head[0] >> 2;
            }
            alpha[i] = !palette[i] ? 0 : palette[i] & 0x8000 ? 254 : 255;
        }
        PngBegin(&png, "PLTE", n * 3);
        PngBytes(&png, rgb, n * 3);
        PngEnd(&png);
        PngBegin(&png, "tRNS", n);
        PngBytes(&png, alpha, n);
        PngEnd(&png);
    }
    // one stored block per row
    PngBegin(&png, "IDAT", 2 + h * (5 + 1 + bytesPerRow) + 4);
    PngBytes(&png, "\x78\x01", 2);
    png.a = 1;
    png.b = 0;
    for (y = 0; y < h; y++) {
        n = 1 + bytesPerRow;
        head[0] = y == h - 1;
        head[1] = n;
        head[2] = n >> 8;
        head[3] = ~n;
        head[4] = ~n >> 8;
        PngBytes(&png, head, 5);
        PngBytes(&png, "", 1); // no filter
        PngBytes(&png, pixels + y * bytesPerRow, bytesPerRow);
        png.b = (png.b + png.a) % 65521;
        for (i = 0; i < bytesPerRow; i++) {
            png.a = (png.a + pixels[y * bytesPerRow + i]) % 65521;
            png.b = (png.b + png.a) % 65521;
        }
    }
    PngBe32(&png, png.b << 16 | png.a);
    PngEnd(&png);
    PngBegin(&png, "IEND", 0);
    PngEnd(&png);
    return !fclose(png.f);
}

static void WriteTexture(const char* dir, int tpage, int clut) {
    static u8 pixels[256][256 * 4];
    const int left = (tpage & 0xF) * 64, top = (tpage & 0x10) * 16;
    const int depth = (tpage >> 7) & 3;
    u16 palette[256], c;
    char path[700];
    int x, y, bytes = depth == 0 ? 128 : depth == 1 ? 256 : 1024;

    snprintf(path, sizeof(path), "%s/tex/%03X-%04X.png", dir, tpage, clut);
    for (y = 0; y < 256; y++) {
        for (x = 0; x < 256; x++) {
            if (depth >= 2) {
                c = vramCopy[top + y][(left + x) & 1023];
                pixels[y][x * 4] = (c & 0x1F) << 3 | (c & 0x1F) >> 2;
                pixels[y][x * 4 + 1] = (c >> 2 & 0xF8) | (c >> 7 & 7);
                pixels[y][x * 4 + 2] = (c >> 7 & 0xF8) | (c >> 12 & 7);
                pixels[y][x * 4 + 3] = !c ? 0 : c & 0x8000 ? 254 : 255;
            } else if (depth == 1) {
                c = vramCopy[top + y][(left + x / 2) & 1023];
                pixels[y][x] = x & 1 ? c >> 8 : c;
            } else if (!(x & 1)) {
                // in a PNG the pixel on the left has the upper bits
                c = vramCopy[top + y][(left + x / 4) & 1023] >> (x & 2) * 4;
                *((u8*)pixels + y * 128 + x / 2) = c << 4 | (c >> 4 & 0xF);
            }
        }
    }
    if (depth < 2) {
        for (x = 0; x < 256; x++) {
            c = vramCopy[clut >> 6 & 511][((clut & 63) * 16 + x) & 1023];
            palette[x] = c;
        }
        // depth 1 rows are 1024 bytes apart, pack them
        for (y = 1; depth && y < 256; y++) {
            memmove((u8*)pixels + y * 256, pixels[y], 256);
        }
    }
    WritePng(path, (u8*)pixels, 256, 256, bytes, depth ? 8 : 4,
             depth >= 2 ? 4 : 1, depth >= 2 ? NULL : palette);
}

// textures already written for this scene
static struct {
    u16 tpage, clut;
} written[2048];
static int nWritten;

static void UseTexture(const char* dir, int tpage, int clut, char* name) {
    int i;

    tpage &= 0x19F; // the blend mode is not about the texture
    if ((tpage >> 7) >= 2) {
        clut = 0;
    }
    sprintf(name, "%03X-%04X", tpage, clut);
    for (i = 0; i < nWritten; i++) {
        if (written[i].tpage == tpage && written[i].clut == clut) {
            return;
        }
    }
    if (nWritten < LEN(written)) {
        written[nWritten].tpage = tpage;
        written[nWritten++].clut = clut;
        WriteTexture(dir, tpage, clut);
    }
}

// names of enemies are ASCII minus 0x20, up to 0xFF
static void WriteGameText(FILE* f, const char* s) {
    int c, len;

    fputc('"', f);
    for (len = 0; s && (u8)*s != 0xFF && len < 64; s++, len++) {
        c = (u8)*s + 0x20;
        if (c == '"' || c == '\\') {
            fputc('\\', f);
        }
        fputc(c < 0x7F ? c : '?', f);
    }
    fputc('"', f);
}

#define BOOL(x) ((x) ? "true" : "false")

static void WriteLayer(FILE* f, const SceneFrame* s, const char* dir, int index,
                       bool first) {
    static u8 used[0x10000];
    const SceneLayer* l = &s->layers[index];
    char tex[16];
    int i, tile, tpage;
    bool comma;

    fprintf(f,
            "%s\n  {\"index\": %d, \"visible\": %s, \"wrap\": %s, "
            "\"blend\": %s, \"blendMode\": %d, \"order\": %d, "
            "\"scrollKind\": %d, \"parallax\": [%g, %g], \"scroll\": [%d, %d], "
            "\"w\": %d, \"h\": %d,\n   \"tiles\": [",
            first ? "" : ",", index, BOOL(l->visible), BOOL(l->wrap),
            BOOL(l->blend), l->blendMode, l->order, l->scrollKind, l->parallaxX,
            l->parallaxY, l->scrollX, l->scrollY, l->w, l->h);
    memset(used, 0, sizeof(used));
    for (i = 0; i < l->w * l->h; i++) {
        fprintf(f, "%s%d", i ? "," : "", l->tiles[i]);
        used[l->tiles[i]] = true;
    }
    fprintf(f, "],\n   \"tileset\": {");
    // tile 0 is never drawn, no matter what it has
    for (tile = 1, comma = false; tile < LEN(used); tile++) {
        if (!used[tile]) {
            continue;
        }
        tpage = l->tileset->gfxPage[tile] + l->modeBits;
        UseTexture(dir, tpage,
                   g_ClutIds[l->tileset->clut[tile] + l->altPalette * 0x100],
                   tex);
        fprintf(f, "%s\"%d\": {\"tex\": \"%s\", \"u\": %d, \"v\": %d, "
                   "\"order\": %d, \"pal\": %d}",
                comma ? ", " : "", tile, tex,
                (l->tileset->gfxIndex[tile] & 0xF) << 4,
                l->tileset->gfxIndex[tile] & 0xF0,
                l->order + l->tileset->gfxPage[tile],
                l->tileset->clut[tile] + l->altPalette * 0x100);
        comma = true;
    }
    fprintf(f, "}}");
}

static void WriteCollision(FILE* f, const SceneFrame* s) {
    const SceneLayer* l = &s->layers[0];
    static bool used[256];
    u16 rows[16];
    int i, j, type;
    bool comma;

    fprintf(f, "\"collision\": {\"w\": %d, \"h\": %d,\n \"types\": [", l->w,
            l->h);
    for (i = 0; s->collision && i < l->w * l->h; i++) {
        fprintf(f, "%s%d", i ? "," : "", s->collision[l->tiles[i]]);
    }
    // What a slope looks like depends on its neighbours, so the shape goes with
    // the tile and not with the type
    fprintf(f, "],\n \"slopes\": {");
    memset(used, 0, sizeof(used));
    for (i = 0, comma = false; s->collision && i < l->w * l->h; i++) {
        type = s->collision[l->tiles[i]];
        if (!(type & 0x80)) {
            continue;
        }
        Scene_GetTileShape(i % l->w, i / l->w, rows);
        fprintf(f, "%s\"%d\": [", comma ? ", " : "", i);
        for (j = 0; j < 16; j++) {
            fprintf(f, "%s%d", j ? "," : "", rows[j]);
        }
        fprintf(f, "]");
        comma = true;
    }
    fprintf(f, "}},\n");
}

static void WriteEntities(FILE* f, const SceneFrame* s) {
    static const char* const roles[] = {
        "player", "servant", "weapon", "enemy", "item", "effect", "scenery"};
    const SceneEntity* se;
    const Entity* e;
    int i;
    bool comma = false;

    fprintf(f, "\"entities\": [");
    for (i = 0; i < TOTAL_ENTITY_COUNT; i++) {
        se = &s->entities[i];
        e = se->entity;
        if (!e || (!e->entityId && !e->animSet && !se->drawn)) {
            continue;
        }
        fprintf(f, "%s\n  {\"slot\": %d, \"id\": %d, \"params\": %d, "
                   "\"name\": \"%s\", \"role\": \"%s\", "
                   "\"enemyId\": %d, \"enemyName\": ",
                comma ? "," : "", i, e->entityId, e->params, se->name,
                roles[se->role], e->enemyId);
        comma = true;
        WriteGameText(f, se->enemyName);
        fprintf(
            f,
            ", \"drawn\": %s, \"figures\": %d, \"x\": %g, \"y\": %g, "
            "\"facingLeft\": %s, \"step\": %d, \"animSet\": %d, "
            "\"animFrame\": %d, \"palette\": %d, \"blend\": %d, "
            "\"drawFlags\": %d, \"scale\": [%g, %g], \"rotate\": %g, "
            "\"pivot\": [%d, %d], \"opacity\": %d, \"priority\": %d, "
            "\"hitPoints\": %d, \"hitbox\": [%d, %d, %d, %d]}",
            BOOL(se->drawn), se->nFigures, se->x / 65536.0, se->y / 65536.0,
            BOOL(se->facingLeft), e->step, (u16)e->animSet,
            e->animCurFrame & 0x7FFF, e->palette, e->blendMode, e->drawFlags,
            e->drawFlags & ENTITY_SCALEX ? e->scaleX / 256.0 : 1.0,
            e->drawFlags & ENTITY_SCALEY ? e->scaleY / 256.0 : 1.0,
            e->drawFlags & ENTITY_ROTATE ? e->rotate * 360 / 4096.0 : 0.0,
            e->rotPivotX, e->rotPivotY,
            e->drawFlags & ENTITY_OPACITY ? e->opacity : 128, e->zPriority,
            e->hitPoints, e->hitboxOffX, e->hitboxOffY, e->hitboxWidth,
            e->hitboxHeight);
    }
    fprintf(f, "],\n");
}

static void WriteFigures(FILE* f, const SceneFrame* s, const char* dir) {
    static const char* const shapes[] = {"rect", "tri", "quad", "line", "fill"};
    static const char* const owners[] = {"none", "layer", "entity", "prim"};
    const SceneFigure* g;
    char tex[16];
    int i, j, n;

    fprintf(f, "\"figures\": [");
    for (i = 0; i < s->nFigures; i++) {
        g = &s->figures[i];
        n = g->shape == SCENE_LINE ? 2 : g->shape == SCENE_TRI ? 3 : 4;
        fprintf(f, "%s\n  {\"shape\": \"%s\", \"owner\": \"%s\", \"of\": %d, "
                   "\"part\": %d, \"prim\": %d, \"order\": %d, \"xy\": [",
                i ? "," : "", shapes[g->shape], owners[g->owner], g->ownerIndex,
                g->part, g->prim, g->order);
        for (j = 0; j < n; j++) {
            fprintf(f, "%s[%d,%d]", j ? "," : "", g->x[j], g->y[j]);
        }
        fprintf(f, "], \"rgb\": [");
        for (j = 0; j < n; j++) {
            fprintf(f, "%s[%d,%d,%d]", j ? "," : "", g->rgb[j][0], g->rgb[j][1],
                    g->rgb[j][2]);
        }
        fprintf(f, "]");
        if (g->textured) {
            UseTexture(dir, g->tpage, g->clut, tex);
            fprintf(f, ", \"tex\": \"%s\", \"shaded\": %s, \"uv\": [", tex,
                    BOOL(g->shaded));
            for (j = 0; j < n; j++) {
                fprintf(f, "%s[%d,%d]", j ? "," : "", g->u[j], g->v[j]);
            }
            fprintf(f, "]");
            if (g->window[0] != 0xFF || g->window[1] != 0xFF) {
                fprintf(f, ", \"window\": [%d,%d,%d,%d]", g->window[0],
                        g->window[1], g->window[2], g->window[3]);
            }
        }
        if (g->blend) {
            fprintf(f, ", \"blend\": %d", g->blendMode);
        }
        if (g->dither) {
            fprintf(f, ", \"dither\": true");
        }
        if (g->fixed) {
            fprintf(f, ", \"fixed\": true");
        }
        if (g->target) {
            fprintf(f, ", \"target\": %d", g->target);
        }
        fprintf(f, "}");
    }
    fprintf(f, "]\n");
}

bool Scene_Save(const SceneFrame* s, const char* dir) {
    char path[700];
    FILE* f;
    int i;
    bool first;

    snprintf(path, sizeof(path), "%s/tex", dir);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/scene.json", dir);
    f = fopen(path, "w");
    if (!f) {
        WARNF("cannot write '%s'", path);
        return false;
    }
    nWritten = 0;
    Scene_ReadVram();
    fprintf(f,
            "{\"version\": 1, \"timer\": %u, \"stage\": %d, \"stageName\": "
            "\"%s\", \"room\": {\"map\": [%d, %d], \"size\": [%d, %d]},\n"
            "\"camera\": [%d, %d], \"shake\": [%d, %d], "
            "\"background\": [%d, %d, %d], \"unknown\": %d,\n\"targets\": [",
            s->timer, s->stageId, s->stageName, s->roomX, s->roomY, s->roomW,
            s->roomH, s->cameraX, s->cameraY, s->shakeX, s->shakeY,
            s->background[0], s->background[1], s->background[2], s->nUnknown);
    for (i = 0; i < s->nTargets; i++) {
        fprintf(f, "%s{\"clip\": [%d, %d, %d, %d], \"offset\": [%d, %d]}",
                i ? ", " : "", s->targets[i].x, s->targets[i].y,
                s->targets[i].w, s->targets[i].h, s->targets[i].offsetX,
                s->targets[i].offsetY);
    }
    fprintf(f, "],\n\"layers\": [");
    for (i = 0, first = true; i < SCENE_MAX_LAYERS; i++) {
        if (s->layers[i].tiles) {
            WriteLayer(f, s, dir, i, first);
            first = false;
        }
    }
    fprintf(f, "],\n");
    WriteCollision(f, s);
    WriteEntities(f, s);
    WriteFigures(f, s, dir);
    fprintf(f, "}\n");
    snprintf(path, sizeof(path), "%s/vram.png", dir);
    WritePng(path, (u8*)vramCopy, 2048, 512, 2048, 8, 1, NULL);
    return !fclose(f);
}

static void SavePhoto(const char* dir) {
    static u16 pixels[512 * 512];
    static u8 rgb[512 * 512 * 3];
    RECT rect = g_CurrentBuffer->draw.clip;
    char path[700];
    int i, j, c;

    if (rect.w <= 0 || rect.h <= 0 || rect.w * rect.h > LEN(pixels)) {
        return;
    }
    StoreImage(&rect, (u_long*)pixels);
    DrawSync(0);
    for (i = 0; i < rect.w * rect.h; i++) {
        for (j = 0; j < 3; j++) {
            c = pixels[i] >> (j * 5) & 0x1F;
            rgb[i * 3 + j] = c << 3 | c >> 2;
        }
    }
    snprintf(path, sizeof(path), "%s/photo.png", dir);
    WritePng(path, rgb, rect.w, rect.h, rect.w * 3, 8, 3, NULL);
}

static char saveTo[600]; // where the next frame that gets drawn goes

// since: frames after getting to spot, or -1 if there is no tour
void Scene_OnFrame(int now, const char* spot, int since) {
    const char* s = getenv("SOTN_SCENE");
    char dir[400];
    int len, at;
    bool ofSpot;

    if (!s || sscanf(s, "%399[^:]:%n", dir, &len) != 1) {
        return;
    }
    active = true;
    s += len;
    while (sscanf(s, "%d%n", &at, &len) == 1) {
        ofSpot = *s == '+';
        if (at == (ofSpot ? since : now)) {
            mkdir(dir, 0755);
            if (ofSpot) {
                snprintf(saveTo, sizeof(saveTo), "%s/%s-%d", dir, spot, at);
            } else {
                snprintf(saveTo, sizeof(saveTo), "%s/%d", dir, at);
            }
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}

// what the main loop of the game calls instead of DrawOTag
void Scene_DrawOTag(OT_TYPE* ot) {
    static bool checked;

    if (!checked) {
        checked = true;
        if (getenv("SOTN_SCENE_COST")) {
            Scene_SetRenderer(CountCost);
        }
    }
    if (sceneRenderer || saveTo[0]) {
        Capture(ot);
        if (saveTo[0]) {
            mkdir(saveTo, 0755);
            Scene_Save(&frame, saveTo);
        }
    }
    DrawOTag(ot);
    if (sceneRenderer) {
        DrawSync(0);
        sceneRenderer(&frame);
    }
    if (saveTo[0]) {
        SavePhoto(saveTo);
        INFOF("scene: %d figures, %d unknown in '%s'", frame.nFigures,
              frame.nUnknown, saveTo);
        saveTo[0] = '\0';
    }
}
