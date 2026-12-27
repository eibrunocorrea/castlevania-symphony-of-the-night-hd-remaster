// SPDX-License-Identifier: AGPL-3.0-or-later
// The game in 3D, with its original art: blocks that have collision get a
// volume, the rest of the room hangs on the wall behind them, backgrounds are
// planes further away and sprites are cards. F8 goes from one view to the
// other, F7 changes the angle.
//
// It only looks at what scene.h tells: the game does not know about it and
// still draws every frame in 2D, which also keeps the textures it paints by
// itself up to date. Out of the action (title, movies, menus, map, loading,
// cutscenes) what gets shown is that 2D picture.
//
// Everything is measured in pixels of the PS1 from the middle of the screen: X
// goes right, Y down and Z into the screen. The action happens at Z 0, where
// a pixel is exactly as big as in 2D: seen from the front, sprites are where
// they have always been, and so is everything the player has to aim at.
//
// For tests:
//   SOTN_VIEW3D=0             start in 3D. The number is the angle
//   SOTN_VIEW3D_AT=300,600    go from one view to the other at those frames
//   SOTN_VIEW3D_COST=1        tell how long it takes
#include <game.h>
#include <SDL3/SDL.h>
#include <psyz/overlay_sdl3_gpu.h>
#include <psyz/video.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"
#include "roomart.h"
#include "scene.h"
#include "view3d.h"
#include "shaders/view3d_shaders.h"

#define TILE 16
#define FRONT (-16.0f) // the blocks go from here...
#define BACK 40.0f     // ...to here, where the wall is
#define EYE 384.0f     // from the camera to the action
#define NEAR_Z 32.0f
#define FAR_Z 8192.0f
#define PLAYER_ORDER 148
#define ACTION_ORDER 0x60 // what the game draws before this is background
#define MAX_QUADS 0x3FFF  // four vertices each, with indices of 16 bits
#define MAX_DRAWS 0x1000

typedef struct {
    float x, y, z;
    s16 u, v;
    u8 color[4]; // 128 leaves a texture as it is
    u16 tpage, clut;
    u8 window[4];
    u8 bounds[4];
    s8 normal[4];
} Corner;

#define UNTEXTURED 0x8000
#define OPAQUE 0xFF
#define BLENDED 0x80

typedef enum { MODE_ADD, MODE_SUB, MODE_SUB_OPAQUE, MODE_COUNT } BlendPass;
typedef enum {
    DEPTH_ROOM,  // hides what is behind
    DEPTH_BELOW, // can be hidden by the room
    DEPTH_ABOVE, // cannot
    DEPTH_COUNT,
} DepthMode;

typedef enum {
    VIEW_ROOM,
    VIEW_HUD, // stuck to the screen, on top of everything
    VIEW_SKY, // stuck to the screen, behind everything
} View;

typedef struct {
    u8 depth; // DepthMode
    u8 blend; // BlendPass. MODE_SUB is followed by a MODE_SUB_OPAQUE
    u8 view;  // View
    int firstQuad, nQuads;
} Draw;

typedef struct {
    float yaw, pitch;
    int marginX, marginY; // how many tiles out of the screen can be seen
} Angle;

static const Angle angles[] = {
    {0, 0, 2, 2},
    {-0.55f, 0.22f, 20, 7},
};

static SDL_GPUDevice* device;
static SDL_GPUGraphicsPipeline* pipes[DEPTH_COUNT][MODE_COUNT];
static SDL_GPUTexture *color, *samples, *depth;
static SDL_GPUBuffer *vertexBuffer, *indexBuffer;
static SDL_GPUTransferBuffer* transfer;
static SDL_GPUSampler* sampler;
static SDL_GPUTextureFormat depthFormat;
static SDL_GPUSampleCount sampleCount;
static int width, height;
static bool enabled, broken, showing;
static int angle;

static Corner vertices[MAX_QUADS * 4];
static int nQuads;
static Draw draws[MAX_DRAWS];
static int nDraws;
static float centerX, centerY; // of the screen, where figures have their 0, 0

// ---- geometry

static Corner* NewQuad(DepthMode depthMode, BlendPass blend, View view) {
    Draw* d = nDraws ? &draws[nDraws - 1] : NULL;

    if (nQuads >= MAX_QUADS) {
        return NULL;
    }
    // figures that subtract may overlap, so each one goes on its own
    if (!d || d->depth != depthMode || d->blend != blend || d->view != view ||
        blend == MODE_SUB) {
        if (nDraws >= MAX_DRAWS) {
            return NULL;
        }
        d = &draws[nDraws++];
        d->depth = depthMode;
        d->blend = blend;
        d->view = view;
        d->firstQuad = nQuads;
        d->nQuads = 0;
    }
    d->nQuads++;
    return &vertices[nQuads++ * 4];
}

typedef struct {
    u16 tpage, clut;
    u8 u, v;
} TileTexture;

static TileTexture GetTile(const SceneLayer* l, int tile) {
    TileTexture t;

    t.tpage = (l->tileset->gfxPage[tile] + l->modeBits) & 0x1FF;
    t.clut = g_ClutIds[l->tileset->clut[tile] + l->altPalette * 0x100];
    t.u = l->tileset->gfxIndex[tile] << 4;
    t.v = l->tileset->gfxIndex[tile] & 0xF0;
    return t;
}

// p: top left, top right, bottom left, bottom right. uv: the same, from the
// corner of the tile. Going over 16 repeats the tile
static void AddTile(Corner* q, TileTexture t, const float p[4][3],
                    const s16 uv[4][2], const s8 normal[3], int shade,
                    bool blend) {
    int i;

    for (i = 0; q && i < 4; i++, q++) {
        q->x = p[i][0];
        q->y = p[i][1];
        q->z = p[i][2];
        q->u = uv[i][0];
        q->v = uv[i][1];
        q->color[0] = q->color[1] = q->color[2] = shade;
        q->color[3] = blend ? BLENDED : OPAQUE;
        q->tpage = t.tpage;
        q->clut = t.clut;
        q->window[0] = q->window[1] = 0xF;
        q->window[2] = t.u;
        q->window[3] = t.v;
        // the last pixel of a tile seen from the front must not repeat the
        // first one
        q->bounds[0] = q->bounds[1] = 0;
        q->bounds[2] = uv[3][0] > TILE || uv[0][0] > TILE ? 0xFF : TILE - 1;
        q->bounds[3] = uv[3][1] > TILE || uv[0][1] > TILE ? 0xFF : TILE - 1;
        q->normal[0] = normal[0];
        q->normal[1] = normal[1];
        q->normal[2] = normal[2];
        q->normal[3] = 127;
    }
}

static const s16 plainUv[4][2] = {{0, 0}, {TILE, 0}, {0, TILE}, {TILE, TILE}};
static const s8 toCamera[3] = {0, 0, -127};
static const s8 up[3] = {0, -127, 0};
static const s8 down[3] = {0, 127, 0};
static const s8 left[3] = {-127, 0, 0};
static const s8 right[3] = {127, 0, 0};

static void AddFlatTile(Corner* q, TileTexture t, float x, float y, float z,
                        float scale, int shade, bool blend) {
    const float x1 = x + TILE * scale, y1 = y + TILE * scale;
    const float p[4][3] = {{x, y, z}, {x1, y, z}, {x, y1, z}, {x1, y1, z}};

    AddTile(q, t, p, plainUv, toCamera, shade, blend);
}

// The part of a tile that is solid. Slopes are taken as a straight line from
// the first column that has something to the last one
typedef struct {
    bool solid, whole;
    u8 first, last;      // columns
    u8 top[2], bottom[2]; // rows, at both of them
} Shape;

static Shape shapes[0x8000]; // by position in the room
static u32 shapeKeys[0x8000];

static Shape MeasureShape(int x, int y) {
    Shape s = {0};
    u16 rows[16], bit;
    int i, column, row;

    Scene_GetTileShape(x, y, rows);
    for (column = 0; column < TILE; column++) {
        bit = 0x8000 >> column;
        for (row = 0; row < TILE && !(rows[row] & bit); row++) {
        }
        if (row == TILE) {
            continue;
        }
        i = s.solid;
        if (!s.solid) {
            s.first = column;
            s.solid = true;
        }
        s.last = column;
        s.top[i] = row;
        for (row = TILE; !(rows[row - 1] & bit); row--) {
        }
        s.bottom[i] = row;
        if (!i) {
            s.top[1] = s.top[0];
            s.bottom[1] = s.bottom[0];
        }
    }
    return s;
}

static int TypeAt(const SceneFrame* f, int x, int y) {
    const SceneLayer* l = &f->layers[0];

    if (x < 0 || y < 0 || x >= l->w || y >= l->h) {
        return 0;
    }
    return f->collision[l->tiles[y * l->w + x]];
}

static Shape GetShape(const SceneFrame* f, int x, int y) {
    static const Shape whole = {true, true, 0, 15, {0, 0}, {16, 16}};
    static const Shape empty;
    const int type = TypeAt(f, x, y);
    const int at = (y * f->layers[0].w + x) % LEN(shapes);
    u32 key;

    if (!(type & 0x80)) {
        return type & EFFECT_SOLID ? whole : empty;
    }
    // how steep it is depends on what is above and below. Asking takes a while
    key = type | TypeAt(f, x, y - 1) << 8 | TypeAt(f, x, y + 1) << 16 |
          ((f->stageId + f->roomX * 7 + f->roomY * 31) & 0xFF) << 24;
    if (shapeKeys[at] != key) {
        shapeKeys[at] = key;
        shapes[at] = MeasureShape(x, y);
    }
    return shapes[at];
}

static bool IsWhole(const SceneFrame* f, int x, int y) {
    const SceneLayer* l = &f->layers[0];

    return x >= 0 && y >= 0 && x < l->w && y < l->h &&
           l->tiles[y * l->w + x] && !(TypeAt(f, x, y) & 0x80) &&
           (TypeAt(f, x, y) & EFFECT_SOLID);
}

static void AddBlock(const SceneFrame* f, TileTexture t, Shape s, int tx,
                     int ty, float x, float y) {
    const s16 deep = BACK - FRONT;
    const float x0 = x + s.first, x1 = x + s.last + 1;
    int side, edge, a, b;

    AddFlatTile(NewQuad(DEPTH_ROOM, MODE_ADD, VIEW_ROOM), t, x, y, FRONT, 1, 116,
                false);
    for (side = 0; side < 2; side++) {
        // the top and the bottom, with the picture of the tile lying down
        a = side ? s.bottom[0] : s.top[0];
        b = side ? s.bottom[1] : s.top[1];
        edge = side ? TILE : 0;
        if (a != edge || b != edge || !IsWhole(f, tx, ty + (side ? 1 : -1))) {
            const float p[4][3] = {{x0, y + a, BACK},
                                   {x1, y + b, BACK},
                                   {x0, y + a, FRONT},
                                   {x1, y + b, FRONT}};
            const s16 uv[4][2] = {{s.first, deep},
                                  {s.last + 1, deep},
                                  {s.first, 0},
                                  {s.last + 1, 0}};
            AddTile(NewQuad(DEPTH_ROOM, MODE_ADD, VIEW_ROOM), t, p, uv,
                    side ? down : up, side ? 60 : 104, false);
        }
        // the left and the right
        a = side ? s.top[1] : s.top[0];
        b = side ? s.bottom[1] : s.bottom[0];
        if (a < b && !IsWhole(f, tx + (side ? 1 : -1), ty)) {
            const float edgeX = side ? x1 : x0;
            const float p[4][3] = {{edgeX, y + a, BACK},
                                   {edgeX, y + a, FRONT},
                                   {edgeX, y + b, BACK},
                                   {edgeX, y + b, FRONT}};
            const s16 uv[4][2] = {{deep, a}, {0, a}, {deep, b}, {0, b}};
            AddTile(NewQuad(DEPTH_ROOM, MODE_ADD, VIEW_ROOM), t, p, uv,
                    side ? right : left, 84, false);
        }
    }
}

static int FloorDiv(int a, int b) { return a / b - (a % b < 0); }

static bool IsInFront(const SceneFrame* f) {
    return f->layers[0].order > PLAYER_ORDER;
}

static void AddRoom(const SceneFrame* f) {
    const SceneLayer* l = &f->layers[0];
    const Angle* a = &angles[angle];
    const int x0 = FloorDiv(l->scrollX, TILE) - a->marginX;
    const int y0 = FloorDiv(l->scrollY, TILE) - a->marginY;
    const float wall = IsInFront(f) ? FRONT - 1 : BACK;
    TileTexture t;
    Shape s;
    float x, y;
    int tx, ty, tile;

    for (ty = y0; ty <= y0 + TILE + 2 * a->marginY; ty++) {
        for (tx = x0; tx <= x0 + TILE + 2 * a->marginX; tx++) {
            if (tx < 0 || ty < 0 || tx >= l->w || ty >= l->h) {
                continue;
            }
            tile = l->tiles[ty * l->w + tx];
            if (!tile) {
                continue;
            }
            t = GetTile(l, tile);
            x = tx * TILE - l->scrollX + f->shakeX - centerX;
            y = ty * TILE - l->scrollY + f->shakeY - centerY;
            s = GetShape(f, tx, ty);
            if (s.solid) {
                AddBlock(f, t, s, tx, ty, x, y);
            } else {
                AddFlatTile(NewQuad(DEPTH_ROOM, MODE_ADD, VIEW_ROOM), t, x, y, wall,
                            1, 108, false);
            }
        }
    }
}

// Where a background is, so that the perspective moves it as much as the game
// does. One that goes along with the room is a wall behind the wall
static float GetLayerDepth(const SceneLayer* l) {
    float factor = l->parallaxX > l->parallaxY ? l->parallaxX : l->parallaxY;
    float z;

    factor = factor < 0.1f ? 0.1f : factor;
    z = EYE * (1 / factor - 1);
    return z < BACK + 8 ? BACK + 8 : z;
}

static void AddBackground(const SceneFrame* f, const SceneLayer* l,
                          DepthMode depthMode) {
    const Angle* a = &angles[angle];
    const float z = GetLayerDepth(l);
    const bool isWall = l->parallaxX == 1 && l->parallaxY == 1;
    const bool isSky = angle && !l->parallaxX && !l->parallaxY;
    const float scale = isWall || isSky ? 1 : (EYE + z) / EYE;
    const int x0 = FloorDiv(l->scrollX, TILE) - a->marginX;
    const int y0 = FloorDiv(l->scrollY, TILE) - a->marginY;
    int tx, ty, atX, atY, tile;
    BlendPass blend = MODE_ADD;

    if (l->blend && l->blendMode == 2) {
        blend = MODE_SUB;
    }
    for (ty = y0; ty <= y0 + TILE + 2 * a->marginY; ty++) {
        for (tx = x0; tx <= x0 + TILE + 2 * a->marginX; tx++) {
            atX = tx;
            atY = ty;
            if (l->wrap) {
                atX &= 15;
                atY &= 15;
            } else if (l->w <= 16 && angle) {
                // the game never shows what is next to it: more of the same
                atX &= 15;
            }
            if (atX < 0 || atY < 0 || atX >= l->w || atY >= l->h) {
                continue;
            }
            tile = l->tiles[atY * l->w + atX];
            if (tile) {
                AddFlatTile(
                    NewQuad(depthMode, blend, isSky ? VIEW_SKY : VIEW_ROOM),
                    GetTile(l, tile),
                    (tx * TILE - l->scrollX + f->shakeX - centerX) * scale,
                    (ty * TILE - l->scrollY + f->shakeY - centerY) * scale, z,
                    scale, 128, l->blend);
            }
        }
    }
}

// the color that the screen has before anything is drawn
static void AddClearColor(const SceneFrame* f) {
    const SceneTarget* t = &f->targets[SCENE_ON_SCREEN];
    Corner* q = NewQuad(DEPTH_BELOW, MODE_ADD, VIEW_SKY);
    int i;

    for (i = 0; q && i < 4; i++, q++) {
        memset(q, 0, sizeof(*q));
        q->x = (i & 1 ? 0.5f : -0.5f) * t->w;
        q->y = (i & 2 ? 0.5f : -0.5f) * t->h;
        memcpy(q->color, f->background, 3);
        q->color[3] = OPAQUE;
        q->tpage = UNTEXTURED;
    }
}

static void AddFigure(const SceneFigure* g, DepthMode depthMode, float z,
                      float scale, int light) {
    const bool sub = g->blend && g->blendMode == 2;
    Corner* q = NewQuad(depthMode, sub ? MODE_SUB : MODE_ADD,
                        g->fixed ? VIEW_HUD : VIEW_ROOM);
    float x[4], y[4];
    int i, k, umin = 255, vmin = 255, umax = 0, vmax = 0, u, v;
    int mirrorU = 0, mirrorV = 0;
    const int n = g->shape == SCENE_TRI ? 3 : 4;

    if (!q) {
        return;
    }
    for (i = 0; i < 4; i++) {
        k = i < n ? i : n - 1;
        x[i] = g->x[k];
        y[i] = g->y[k];
    }
    if (g->shape == SCENE_LINE) {
        // a pixel thick, along its longest side
        const float dx = g->x[1] - g->x[0], dy = g->y[1] - g->y[0];
        const bool wide = fabsf(dx) >= fabsf(dy);

        x[1] += wide && dx >= 0 ? 1 : 0;
        y[1] += !wide && dy >= 0 ? 1 : 0;
        x[2] = x[0] + !wide;
        y[2] = y[0] + wide;
        x[3] = x[1] + !wide;
        y[3] = y[1] + wide;
    }
    if (g->textured && g->shape != SCENE_RECT) {
        // the PS1 takes the texel at the start of a pixel, so the game writes
        // one less for pictures that go backwards
        mirrorU = g->u[0] > g->u[1];
        mirrorV = g->v[0] > g->v[2];
    }
    for (i = 0; g->textured && i < n; i++) {
        u = g->u[i] + mirrorU;
        v = g->v[i] + mirrorV;
        umin = u < umin ? u : umin;
        vmin = v < vmin ? v : vmin;
        umax = u > umax ? u : umax;
        vmax = v > vmax ? v : vmax;
    }
    for (i = 0; i < 4; i++, q++) {
        k = i < n ? i : n - 1;
        if (g->shape == SCENE_LINE) {
            k = i & 1;
        }
        q->x = (x[i] - centerX) * scale;
        q->y = (y[i] - centerY) * scale;
        q->z = z;
        q->u = g->u[k] + mirrorU;
        q->v = g->v[k] + mirrorV;
        if (g->textured && !g->shaded) {
            q->color[0] = q->color[1] = q->color[2] = 128;
        } else {
            memcpy(q->color, g->rgb[k], 3);
        }
        q->color[3] = g->blend ? BLENDED : OPAQUE;
        q->tpage = g->tpage | (g->textured ? 0 : UNTEXTURED);
        q->clut = g->clut;
        memcpy(q->window, g->window, 4);
        q->bounds[0] = umin;
        q->bounds[1] = vmin;
        q->bounds[2] = umax > umin ? (umax > 256 ? 255 : umax - 1) : umin;
        q->bounds[3] = vmax > vmin ? (vmax > 256 ? 255 : vmax - 1) : vmin;
        memcpy(q->normal, toCamera, 3);
        q->normal[3] = light;
    }
}

static void AddFigures(const SceneFrame* f, bool hud) {
    const int roomOrder = f->layers[0].tiles ? f->layers[0].order : 0;
    const SceneLayer* far = NULL; // the first background
    const SceneLayer* l;
    const SceneFigure* g;
    DepthMode depthMode;
    bool added[SCENE_MAX_LAYERS] = {false};
    float z;
    int i, role;

    for (i = 1; i < SCENE_MAX_LAYERS && !far; i++) {
        far = f->layers[i].drawn ? &f->layers[i] : NULL;
    }
    for (i = 0; i < f->nFigures; i++) {
        g = &f->figures[i];
        if (g->target != SCENE_ON_SCREEN || g->shape == SCENE_FILL ||
            g->fixed != hud) {
            continue;
        }
        if (g->owner == SCENE_OWNER_LAYER) {
            l = &f->layers[g->ownerIndex];
            if (l->blend && !added[g->ownerIndex]) {
                added[g->ownerIndex] = true;
                AddBackground(f, l, DEPTH_BELOW);
            }
            continue;
        }
        if (hud) {
            AddFigure(g, DEPTH_ABOVE, 0, 1, 0);
            continue;
        }
        if (g->order < ACTION_ORDER) {
            z = BACK + 4;
            if (far && g->order < far->order) {
                z = GetLayerDepth(far) + 8;
            }
            // as big as it was, no matter how far
            AddFigure(g, DEPTH_BELOW, z, (EYE + z) / EYE, 0);
            continue;
        }
        // Seen from the front nothing may get lost: what the game draws over
        // the room is over it. From an angle that would go through walls
        depthMode = g->order < roomOrder || angle ? DEPTH_BELOW : DEPTH_ABOVE;
        z = (PLAYER_ORDER - g->order) * 0.1f;
        if (g->order > roomOrder && IsInFront(f)) {
            z = FRONT - 2;
        }
        role = g->owner == SCENE_OWNER_ENTITY
                   ? f->entities[g->ownerIndex].role
                   : SCENE_EFFECT;
        AddFigure(g, depthMode, z, 1, role == SCENE_EFFECT || g->blend ? 0 : 40);
    }
}

// ---- drawing

static void Release(void) {
    int i, j;

    for (i = 0; i < DEPTH_COUNT; i++) {
        for (j = 0; j < MODE_COUNT; j++) {
            SDL_ReleaseGPUGraphicsPipeline(device, pipes[i][j]);
            pipes[i][j] = NULL;
        }
    }
    SDL_ReleaseGPUTexture(device, color);
    SDL_ReleaseGPUTexture(device, samples);
    SDL_ReleaseGPUTexture(device, depth);
    SDL_ReleaseGPUBuffer(device, vertexBuffer);
    SDL_ReleaseGPUBuffer(device, indexBuffer);
    SDL_ReleaseGPUTransferBuffer(device, transfer);
    SDL_ReleaseGPUSampler(device, sampler);
    color = samples = depth = NULL;
    vertexBuffer = indexBuffer = NULL;
    transfer = NULL;
    sampler = NULL;
    width = height = 0;
}

static SDL_GPUShader* CreateShader(SDL_GPUShaderStage stage) {
    const bool isVertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShaderCreateInfo info = {
        .stage = stage,
        .num_samplers = !isVertex,
        .num_uniform_buffers = 1,
    };

    if (SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_MSL) {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = view3d_msl;
        info.code_size = view3d_msl_len;
        info.entrypoint = isVertex ? "view3d_vertex" : "view3d_fragment";
    } else if (SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = isVertex ? view3d_vert : view3d_frag;
        info.code_size = isVertex ? view3d_vert_len : view3d_frag_len;
        info.entrypoint = "main";
    } else {
        return NULL;
    }
    return SDL_CreateGPUShader(device, &info);
}

static SDL_GPUGraphicsPipeline* CreatePipe(
    SDL_GPUShader* vs, SDL_GPUShader* fs, DepthMode depthMode, BlendPass blend) {
    // same formulas as the ones of the PS1 renderer: alpha is 1 for what is
    // solid, 0 for what gets added or subtracted
    static const SDL_GPUBlendFactor factors[MODE_COUNT][2] = {
        [MODE_ADD] = {SDL_GPU_BLENDFACTOR_ONE,
                      SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA},
        [MODE_SUB] = {SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                      SDL_GPU_BLENDFACTOR_ONE},
        [MODE_SUB_OPAQUE] = {SDL_GPU_BLENDFACTOR_SRC_ALPHA,
                             SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA},
    };
    const SDL_GPUVertexBufferDescription buffer = {.pitch = sizeof(Corner)};
    const SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Corner, x)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT2, offsetof(Corner, u)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
         offsetof(Corner, color)},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT2, offsetof(Corner, tpage)},
        {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(Corner, window)},
        {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(Corner, bounds)},
        {6, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM,
         offsetof(Corner, normal)},
    };
    const SDL_GPUColorTargetDescription target = {
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .blend_state =
            {
                .src_color_blendfactor = factors[blend][0],
                .dst_color_blendfactor = factors[blend][1],
                .color_blend_op = blend == MODE_SUB
                                      ? SDL_GPU_BLENDOP_REVERSE_SUBTRACT
                                      : SDL_GPU_BLENDOP_ADD,
                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
                .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                .enable_blend = true,
            },
    };
    const SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vs,
        .fragment_shader = fs,
        .vertex_input_state =
            {
                .vertex_buffer_descriptions = &buffer,
                .num_vertex_buffers = 1,
                .vertex_attributes = attributes,
                .num_vertex_attributes = LEN(attributes),
            },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.enable_depth_clip = true},
        .multisample_state = {.sample_count = sampleCount},
        .depth_stencil_state =
            {
                .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
                .enable_depth_test = depthMode != DEPTH_ABOVE,
                .enable_depth_write = depthMode == DEPTH_ROOM,
            },
        .target_info =
            {
                .color_target_descriptions = &target,
                .num_color_targets = 1,
                .depth_stencil_format = depthFormat,
                .has_depth_stencil_target = true,
            },
    };

    return SDL_CreateGPUGraphicsPipeline(device, &info);
}

static bool CreateBuffers(void) {
    static const u16 corners[6] = {0, 1, 2, 1, 3, 2};
    const u32 indexBytes = MAX_QUADS * 6 * sizeof(u16);
    const SDL_GPUBufferCreateInfo vertexInfo = {
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = sizeof(vertices)};
    const SDL_GPUBufferCreateInfo indexInfo = {
        .usage = SDL_GPU_BUFFERUSAGE_INDEX, .size = indexBytes};
    const SDL_GPUTransferBufferCreateInfo transferInfo = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = sizeof(vertices)};
    const SDL_GPUSamplerCreateInfo samplerInfo = {0};
    SDL_GPUCommandBuffer* cmd;
    SDL_GPUCopyPass* copy;
    u16* map;
    int i;

    vertexBuffer = SDL_CreateGPUBuffer(device, &vertexInfo);
    indexBuffer = SDL_CreateGPUBuffer(device, &indexInfo);
    transfer = SDL_CreateGPUTransferBuffer(device, &transferInfo);
    sampler = SDL_CreateGPUSampler(device, &samplerInfo);
    if (!vertexBuffer || !indexBuffer || !transfer || !sampler) {
        return false;
    }
    map = SDL_MapGPUTransferBuffer(device, transfer, false);
    cmd = map ? SDL_AcquireGPUCommandBuffer(device) : NULL;
    if (!cmd) {
        return false;
    }
    for (i = 0; i < MAX_QUADS * 6; i++) {
        map[i] = i / 6 * 4 + corners[i % 6];
    }
    SDL_UnmapGPUTransferBuffer(device, transfer);
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUBuffer(
        copy, &(SDL_GPUTransferBufferLocation){.transfer_buffer = transfer},
        &(SDL_GPUBufferRegion){.buffer = indexBuffer, .size = indexBytes},
        false);
    SDL_EndGPUCopyPass(copy);
    return SDL_SubmitGPUCommandBuffer(cmd);
}

static bool CreateResources(void) {
    static const SDL_GPUTextureFormat formats[] = {
        SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
        SDL_GPU_TEXTUREFORMAT_D16_UNORM};
    SDL_GPUShader *vs, *fs;
    bool ok;
    int i, j;

    for (i = 0; i < LEN(formats) - 1; i++) {
        if (SDL_GPUTextureSupportsFormat(
                device, formats[i], SDL_GPU_TEXTURETYPE_2D,
                SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
            break;
        }
    }
    depthFormat = formats[i];
    sampleCount = SDL_GPUTextureSupportsSampleCount(
                      device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                      SDL_GPU_SAMPLECOUNT_4) &&
                          SDL_GPUTextureSupportsSampleCount(
                              device, depthFormat, SDL_GPU_SAMPLECOUNT_4)
                      ? SDL_GPU_SAMPLECOUNT_4
                      : SDL_GPU_SAMPLECOUNT_1;
    vs = CreateShader(SDL_GPU_SHADERSTAGE_VERTEX);
    fs = CreateShader(SDL_GPU_SHADERSTAGE_FRAGMENT);
    ok = vs && fs && CreateBuffers();
    for (i = 0; ok && i < DEPTH_COUNT; i++) {
        for (j = 0; ok && j < MODE_COUNT; j++) {
            pipes[i][j] = CreatePipe(vs, fs, i, j);
            ok = pipes[i][j] != NULL;
        }
    }
    SDL_ReleaseGPUShader(device, vs);
    SDL_ReleaseGPUShader(device, fs);
    return ok;
}

static SDL_GPUTexture* CreateTarget(
    SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage,
    SDL_GPUSampleCount count) {
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = format,
        .usage = usage,
        .width = width,
        .height = height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = count,
    };

    return SDL_CreateGPUTexture(device, &info);
}

static bool SetSize(int w, int h) {
    if (w == width && h == height) {
        return true;
    }
    Psyz_PresentTexture_SDL3GPU(NULL, 0, 0);
    SDL_ReleaseGPUTexture(device, color);
    SDL_ReleaseGPUTexture(device, samples);
    SDL_ReleaseGPUTexture(device, depth);
    samples = NULL;
    width = w;
    height = h;
    color = CreateTarget(
        SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        SDL_GPU_SAMPLECOUNT_1);
    depth = CreateTarget(
        depthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, sampleCount);
    if (sampleCount != SDL_GPU_SAMPLECOUNT_1) {
        samples = CreateTarget(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                               SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, sampleCount);
        return color && depth && samples;
    }
    return color && depth;
}

// column by column
static void GetCamera(float m[16], int w, int h, View view) {
    const float yaw = angles[angle].yaw, pitch = angles[angle].pitch;
    const float cy = cosf(yaw), sy = sinf(yaw);
    const float cp = cosf(pitch), sp = sinf(pitch);
    // where the axis of the room end up
    const float axis[3][3] = {
        {cy, sp * sy, -cp * sy}, {0, cp, sp}, {sy, -sp * cy, cp * cy}};
    const float k = FAR_Z / (FAR_Z - NEAR_Z);
    int i;

    memset(m, 0, 16 * sizeof(float));
    if (view != VIEW_ROOM) {
        m[0] = 2.0f / w;
        m[5] = -2.0f / h;
        m[14] = view == VIEW_SKY ? 0.99999f : 0;
        m[15] = 1;
        return;
    }
    for (i = 0; i < 3; i++) {
        m[i * 4] = axis[i][0] * 2 * EYE / w;
        m[i * 4 + 1] = -axis[i][1] * 2 * EYE / h;
        m[i * 4 + 2] = axis[i][2] * k;
        m[i * 4 + 3] = axis[i][2];
    }
    m[14] = (EYE - NEAR_Z) * k;
    m[15] = EYE;
}

static bool Upload(SDL_GPUCommandBuffer* cmd) {
    const u32 size = nQuads * 4 * sizeof(Corner);
    SDL_GPUCopyPass* copy;
    void* map;

    map = SDL_MapGPUTransferBuffer(device, transfer, true);
    if (!map) {
        return false;
    }
    memcpy(map, vertices, size);
    SDL_UnmapGPUTransferBuffer(device, transfer);
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUBuffer(
        copy, &(SDL_GPUTransferBufferLocation){.transfer_buffer = transfer},
        &(SDL_GPUBufferRegion){.buffer = vertexBuffer, .size = size}, true);
    SDL_EndGPUCopyPass(copy);
    return true;
}

static void DrawAll(const SceneFrame* f, SDL_GPUCommandBuffer* cmd,
                    SDL_GPUTexture* vram, int scale) {
    const SceneTarget* t = &f->targets[SCENE_ON_SCREEN];
    const SDL_GPUColorTargetInfo target = {
        .texture = samples ? samples : color,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .clear_color = {0, 0, 0, 1},
        .store_op = samples ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE,
        .resolve_texture = samples ? color : NULL,
    };
    const SDL_GPUDepthStencilTargetInfo depthTarget = {
        .texture = depth,
        .clear_depth = 1,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    const SDL_Rect clip = {(t->x - t->offsetX) * scale,
                           (t->y - t->offsetY) * scale, t->w * scale,
                           t->h * scale};
    const SDL_GPUViewport viewport = {clip.x, clip.y, clip.w, clip.h, 0, 1};
    const Entity* player = f->entities[0].entity;
    const float light[8] = {
        // a lamp that goes with the player, a bit above and in front
        player->posX.i.hi + f->shakeX - centerX - 24,
        player->posY.i.hi + f->shakeY - centerY - 44, -90, 260, 0.75f, 0.6f,
        0.4f, 0};
    SDL_GPURenderPass* pass;
    float camera[16];
    int i, view = -1;
    const Draw* d;

    pass = SDL_BeginGPURenderPass(cmd, &target, 1, &depthTarget);
    SDL_SetGPUViewport(pass, &viewport);
    SDL_SetGPUScissor(pass, &clip);
    SDL_BindGPUVertexBuffers(
        pass, 0, &(SDL_GPUBufferBinding){.buffer = vertexBuffer}, 1);
    SDL_BindGPUIndexBuffer(
        pass, &(SDL_GPUBufferBinding){.buffer = indexBuffer},
        SDL_GPU_INDEXELEMENTSIZE_16BIT);
    SDL_BindGPUFragmentSamplers(
        pass, 0,
        &(SDL_GPUTextureSamplerBinding){.texture = vram, .sampler = sampler}, 1);
    SDL_PushGPUFragmentUniformData(cmd, 0, light, sizeof(light));
    for (i = 0, d = draws; i < nDraws; i++, d++) {
        if (view != d->view) {
            view = d->view;
            GetCamera(camera, t->w, t->h, view);
            SDL_PushGPUVertexUniformData(cmd, 0, camera, sizeof(camera));
        }
        SDL_BindGPUGraphicsPipeline(pass, pipes[d->depth][d->blend]);
        SDL_DrawGPUIndexedPrimitives(
            pass, d->nQuads * 6, 1, d->firstQuad * 6, 0, 0);
        if (d->blend == MODE_SUB &&
            !(vertices[d->firstQuad * 4].tpage & UNTEXTURED)) {
            SDL_BindGPUGraphicsPipeline(
                pass, pipes[d->depth][MODE_SUB_OPAQUE]);
            SDL_DrawGPUIndexedPrimitives(
                pass, d->nQuads * 6, 1, d->firstQuad * 6, 0, 0);
        }
    }
    SDL_EndGPURenderPass(pass);
}

static void CountCost(Uint64 start) {
    static double total, worst;
    static int n, quads;
    double ms;

    if (!getenv("SOTN_VIEW3D_COST")) {
        return;
    }
    ms = (SDL_GetPerformanceCounter() - start) * 1e3 /
         SDL_GetPerformanceFrequency();
    total += ms;
    worst = ms > worst ? ms : worst;
    quads += nQuads;
    if (++n == 600) {
        printf("view3d: %.3f ms a frame, worst %.3f, %d quads, %d draws\n",
               total / n, worst, quads / n, nDraws);
        total = worst = 0;
        n = quads = 0;
    }
}

static bool ShowsRoom(const SceneFrame* f) {
    int i;

    if (g_CutsceneHasControl) {
        return false; // dialogs are drawn for the 2D picture
    }
    for (i = 0; i < SCENE_MAX_LAYERS; i++) {
        if (f->layers[i].drawn) {
            return f->inRoom && g_CurrentBuffer->disp.disp.w == DISP_STAGE_W;
        }
    }
    return false;
}

static void OnScene(const SceneFrame* f) {
    const Uint64 start = SDL_GetPerformanceCounter();
    const SceneTarget* t = &f->targets[SCENE_ON_SCREEN];
    const int scale = Psyz_VideoGetInternalResolution();
    SDL_GPUCommandBuffer* cmd;
    SDL_GPUTexture* vram;
    const bool was2d = !showing; // and so was this frame when it was made
    int i;

    showing = false;
    if (!ShowsRoom(f)) {
        Psyz_PresentTexture_SDL3GPU(NULL, 0, 0);
        return;
    }
    // On the way into the 3D view (F8, back from a menu or a dialog) a frame of
    // a painted room has its people on the floor of the picture, not on the one
    // of the game. Show it as it is, and let the next one be made for the 3D
    if (was2d && !broken && RoomArt_LowersActors()) {
        showing = true;
        Psyz_PresentTexture_SDL3GPU(NULL, 0, 0);
        return;
    }
    if (!SetSize(DISP_STAGE_W * scale, DISP_STAGE_H * scale)) {
        broken = true;
    }
    centerX = t->x - t->offsetX + t->w / 2.0f;
    centerY = t->y - t->offsetY + t->h / 2.0f;
    nQuads = nDraws = 0;
    AddClearColor(f);
    if (f->layers[0].drawn && !f->layers[0].blend) {
        AddRoom(f);
    }
    for (i = 1; i < SCENE_MAX_LAYERS; i++) {
        if (f->layers[i].drawn && !f->layers[i].blend) {
            AddBackground(f, &f->layers[i], DEPTH_ROOM);
        }
    }
    AddFigures(f, false);
    AddFigures(f, true);

    vram = broken ? NULL : Psyz_GetVram_SDL3GPU(&cmd);
    if (!vram || !nQuads || !Upload(cmd)) {
        Psyz_PresentTexture_SDL3GPU(NULL, 0, 0);
        return;
    }
    DrawAll(f, cmd, vram, scale);
    Psyz_PresentTexture_SDL3GPU(color, width, height);
    showing = true;
    CountCost(start);
}

bool View3D_IsShowing(void) { return enabled && showing; }

void View3D_Init(SDL_GPUDevice* gpu) {
    const char* s = getenv("SOTN_VIEW3D");

    device = gpu;
    if (s) {
        angle = atoi(s) % LEN(angles);
        View3D_Toggle();
    }
}

void View3D_Destroy(void) {
    if (device) {
        Scene_SetRenderer(NULL);
        Psyz_PresentTexture_SDL3GPU(NULL, 0, 0);
        Release();
        device = NULL;
    }
}

void View3D_Toggle(void) {
    if (!enabled && device && !broken && !vertexBuffer) {
        broken = !CreateResources();
    }
    if (!device || broken) {
        ERRORF("no 3D view: %s", SDL_GetError());
        DebugMenu_Notify("This GPU cannot show it in 3D");
        return;
    }
    enabled = !enabled;
    showing = false;
    Scene_SetRenderer(enabled ? OnScene : NULL);
    if (!enabled) {
        Psyz_PresentTexture_SDL3GPU(NULL, 0, 0);
    }
    DebugMenu_Notify(enabled ? "3D (F8 goes back, F7 changes the angle)" : "2D");
}

void View3D_NextAngle(void) {
    if (enabled) {
        angle = (angle + 1) % LEN(angles);
    }
}

void View3D_OnFrame(int now) {
    const char* s = getenv("SOTN_VIEW3D_AT");
    int at, len;

    while (s && sscanf(s, "%d%n", &at, &len) == 1) {
        if (at == now) {
            View3D_Toggle();
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}
