// SPDX-License-Identifier: AGPL-3.0-or-later
// The map of the castle, with "map":true in the effects.json of effectart.c.
//
// There is no picture of it: the game keeps a sheet of 256 by 256 points in the
// VRAM, where it paints each room as the player gets there. Every place of the
// castle takes 4 by 4 points, with the points at its edges shared with the ones
// next to it: the ones with the color of a wall are a wall, and one with the
// color of a room is a way through. So everything comes from there, secret
// passages and all, and it is only drawn again when the sheet changes, on a
// thread. In the reverse castle the game turns the same sheet around.
#include "mapart.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>
#include "art_texture.h"
#include "effectart.h"
#include "pc.h"
#include "vramcopy.h"

#define SHEET_X 0x340 // in the VRAM
#define SHEET_Y 0x100
#define SHEET_PAGE 0x1D
#define SHEET_PALETTE 0x1C0
#define SHEET_SIZE 256
#define CELL_SIZE 4
#define CELLS (SHEET_SIZE / CELL_SIZE)
#define SCALE 6 // pixels of the picture for a point of the sheet
#define PICTURE_SIZE (SHEET_SIZE * SCALE)
#define EMPTY 0
#define BOUGHT_ROOM 3
#define BOUGHT_WALL 13
#define WALL 14
#define FAR 8.0f // points: more than what any light or shadow reaches
#define REACH 3  // points around that are looked at for a wall
#define LINE_HALF 0.26f
#define DISC_SIZE 64
#define OLD_FRAMES 3 // that can still show the picture before this one

typedef u8 Sheet[SHEET_SIZE][SHEET_SIZE];

enum Kind { NOTHING, ROOM, BOUGHT, SAVE, TELEPORT };
static const struct {
    float middle[3], edge[3], alpha;
} looks[] = {
    [ROOM] = {{46, 78, 186}, {13, 24, 84}, 0.95f},
    [BOUGHT] = {{58, 58, 99}, {34, 34, 64}, 0.75f},
    [SAVE] = {{255, 0, 0}, {150, 0, 0}, 0.95f},
    [TELEPORT] = {{255, 132, 0}, {166, 78, 0}, 0.95f},
};
static const float wallColor[3] = {238, 222, 184};
static const float boughtWallColor[3] = {148, 148, 160};

static SDL_GPUDevice* device;
static bool isOn;
static bool isStale;
static SDL_Thread* worker;
static SDL_AtomicInt isDone;
static Sheet sheet;           // of the worker while there is one
static enum Kind kinds[16];   // of each color of the sheet
static SDL_GPUTexture *picture, *fresh, *disc, *mark;
static SDL_GPUTexture* old; // the picture before this one
static int oldTime;         // frames until it goes

// ---- the picture

static bool IsWall(int x, int y) {
    return x >= 0 && y >= 0 && x < SHEET_SIZE && y < SHEET_SIZE &&
           (sheet[y][x] == WALL || sheet[y][x] == BOUGHT_WALL);
}

static enum Kind GetKind(int cx, int cy) {
    if (cx < 0 || cy < 0 || cx >= CELLS || cy >= CELLS) {
        return NOTHING;
    }
    return kinds[sheet[cy * CELL_SIZE + 2][cx * CELL_SIZE + 2]];
}

// Places where there is nothing can have the color of a wall all over, and
// their edges are only drawn next to a room.
static bool IsEdge(int cx, int cy, int otherX, int otherY) {
    return GetKind(cx, cy) != NOTHING || GetKind(otherX, otherY) != NOTHING;
}

// How far is the closest wall, and is it one of a room that was only bought?
// Walls go through the middle of the points, from one to the next.
static float FindWall(float x, float y, bool* isBought) {
    const int cx = floorf(x), cy = floorf(y);
    float best = FAR;

    for (int i = -REACH - 1; i <= REACH; i++) {
        for (int line = -1; line <= 1; line++) {
            // along a row and along a column of the edges
            const int row = (cy / CELL_SIZE + line) * CELL_SIZE;
            const int column = (cx / CELL_SIZE + line) * CELL_SIZE;

            if (IsWall(cx + i, row) && IsWall(cx + i + 1, row) &&
                IsEdge((cx + i) / CELL_SIZE, row / CELL_SIZE,
                       (cx + i) / CELL_SIZE, row / CELL_SIZE - 1)) {
                const float along =
                    x - SDL_clamp(x, cx + i + 0.5f, cx + i + 1.5f);
                const float d = hypotf(along, y - row - 0.5f);

                if (d < best) {
                    best = d;
                    *isBought = sheet[row][cx + i] == BOUGHT_WALL;
                }
            }
            if (IsWall(column, cy + i) && IsWall(column, cy + i + 1) &&
                IsEdge(column / CELL_SIZE, (cy + i) / CELL_SIZE,
                       column / CELL_SIZE - 1, (cy + i) / CELL_SIZE)) {
                const float along =
                    y - SDL_clamp(y, cy + i + 0.5f, cy + i + 1.5f);
                const float d = hypotf(along, x - column - 0.5f);

                if (d < best) {
                    best = d;
                    *isBought = sheet[cy + i][column] == BOUGHT_WALL;
                }
            }
        }
    }
    return best;
}

static float GetRandom(int x, int y) {
    const u32 hash = (x * 0x8DA6B343u) ^ (y * 0xD8163841u);

    return ((hash ^ hash >> 13) * 0x5BD1E995u >> 8 & 0xFFFF) / 65535.0f;
}

// Uneven, as something painted by hand
static float GetGrain(int x, int y) {
    const int size = 8, cx = x / size, cy = y / size;
    const float a = (x % size) / (float)size, b = (y % size) / (float)size;
    const float top = GetRandom(cx, cy) * (1 - a) + GetRandom(cx + 1, cy) * a;
    const float bottom =
        GetRandom(cx, cy + 1) * (1 - a) + GetRandom(cx + 1, cy + 1) * a;

    return 0.9f + 0.2f * (top * (1 - b) + bottom * b);
}

static void PaintPixel(u8* to, int px, int py, enum Kind kind) {
    const float x = (px + 0.5f) / SCALE, y = (py + 0.5f) / SCALE;
    bool isBought = false;
    const float d = FindWall(x, y, &isBought);
    const float line =
        SDL_clamp(0.5f + (LINE_HALF - d) * SCALE, 0, 1) * (isBought ? 0.8f : 1);
    const float* lineColor = isBought ? boughtWallColor : wallColor;
    float color[3] = {2, 3, 12};
    float alpha = 0.75f * expf(-d * d / 2);

    if (kind != NOTHING) {
        const float light = (1 - expf(-d * d / 1.6f)) * GetGrain(px, py);

        for (int i = 0; i < 3; i++) {
            color[i] = looks[kind].edge[i] +
                       (looks[kind].middle[i] - looks[kind].edge[i]) * light;
        }
        alpha = looks[kind].alpha;
    }
    // with its alpha in the colors, as the others are
    for (int i = 0; i < 3; i++) {
        to[i] = SDL_clamp(
            color[i] * alpha * (1 - line) + lineColor[i] * line, 0, 255);
    }
    to[3] = (alpha + (1 - alpha) * line) * 255;
}

static int SDLCALL Paint(void* ignored) {
    const int pitch = PICTURE_SIZE * 4, cell = CELL_SIZE * SCALE;
    u8* pixels = calloc(PICTURE_SIZE, pitch);

    (void)ignored;
    for (int cy = 0; pixels && cy < CELLS; cy++) {
        for (int cx = 0; cx < CELLS; cx++) {
            const enum Kind kind = GetKind(cx, cy);
            bool isNear = false;

            for (int i = 0; i < 9; i++) {
                isNear |= GetKind(cx + i % 3 - 1, cy + i / 3 - 1) != NOTHING;
            }
            for (int i = 0; isNear && i < cell * cell; i++) {
                // it starts in the middle of the points of its edge
                const int px = cx * cell + SCALE / 2 + i % cell;
                const int py = cy * cell + SCALE / 2 + i / cell;

                if (px < PICTURE_SIZE && py < PICTURE_SIZE) {
                    PaintPixel(&pixels[py * pitch + px * 4], px, py, kind);
                }
            }
        }
    }
    fresh = pixels ? Art_CreateTexture(
                         device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                         PICTURE_SIZE, PICTURE_SIZE, true, pixels,
                         PICTURE_SIZE * pitch)
                   : NULL;
    free(pixels);
    SDL_SetAtomicInt(&isDone, 1);
    return 0;
}

// What each color stands for is in the palette: the game has the rooms where it
// can be saved in red, and the ones that lead to others in orange
static void FindKinds(void) {
    const u16* colors = &g_Clut[1][(SHEET_PALETTE & 0xFF) * COLORS_PER_PAL];

    for (int i = 0; i < LEN(kinds); i++) {
        const int r = colors[i] & 31, g = colors[i] >> 5 & 31;
        const int b = colors[i] >> 10 & 31;

        kinds[i] = i == EMPTY || i == WALL || i == BOUGHT_WALL ? NOTHING
                   : i == BOUGHT_ROOM                          ? BOUGHT
                   : r < 24 || b > 12                          ? ROOM
                   : g > 8                                     ? TELEPORT
                                                               : SAVE;
    }
}

static void Finish(void) {
    if (worker) {
        SDL_WaitThread(worker, NULL);
        worker = NULL;
    }
    if (fresh) {
        old = picture;
        oldTime = OLD_FRAMES;
        picture = fresh;
        fresh = NULL;
    }
}

static void Start(void) {
    static u8 packed[SHEET_SIZE][SHEET_SIZE / 2];
    RECT rect = {SHEET_X, SHEET_Y, SHEET_SIZE / 4, SHEET_SIZE};

    VramCopy_Read(&rect, packed);
    for (int y = 0; y < SHEET_SIZE; y++) {
        for (int x = 0; x < SHEET_SIZE; x++) {
            sheet[y][x] = packed[y][x / 2] >> (x & 1) * 4 & 15;
        }
    }
    FindKinds();
    isStale = false;
    SDL_SetAtomicInt(&isDone, 0);
    worker = SDL_CreateThread(Paint, "map art", NULL);
    if (!worker) {
        Paint(NULL);
        Finish();
    }
}

// ---- for effectart.c

static SDL_GPUTexture* MakeDisc(bool isMark) {
    static u8 pixels[DISC_SIZE * DISC_SIZE][4];

    for (int i = 0; i < DISC_SIZE * DISC_SIZE; i++) {
        const float x = (i % DISC_SIZE + 0.5f) / DISC_SIZE * 2 - 1;
        const float y = (i / DISC_SIZE + 0.5f) / DISC_SIZE * 2 - 1;
        const float d = isMark ? fabsf(x) + fabsf(y) : hypotf(x, y);
        // the mark is light with a dark edge, and the disc fades out
        const float alpha = isMark ? SDL_clamp((0.96f - d) * 16, 0, 1)
                                   : SDL_clamp((1 - d) * 1.8f, 0, 1);
        const float light = isMark ? SDL_clamp((0.7f - d) * 16, 0, 1) : 1;
        const float dark[3] = {30, 14, 6}, bright[3] = {255, 250, 232};

        for (int j = 0; j < 3; j++) {
            pixels[i][j] = (isMark ? dark[j] + (bright[j] - dark[j]) * light
                                   : 255) *
                           alpha;
        }
        pixels[i][3] = alpha * 255;
    }
    return Art_CreateTexture(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                             DISC_SIZE, DISC_SIZE, true, pixels,
                             sizeof(pixels));
}

void MapArt_Read(SDL_GPUDevice* gpu, const Json* value) {
    device = gpu;
    if (value && value->kind == JSON_TRUE) {
        disc = MakeDisc(false);
        mark = MakeDisc(true);
        isStale = true;
        isOn = disc && mark;
    }
}

void MapArt_Free(void) {
    Finish();
    SDL_ReleaseGPUTexture(device, old);
    SDL_ReleaseGPUTexture(device, picture);
    SDL_ReleaseGPUTexture(device, disc);
    SDL_ReleaseGPUTexture(device, mark);
    old = picture = disc = mark = NULL;
    isOn = false;
}

void MapArt_OnWrite(int x, int y, int w, int h) {
    if (x < SHEET_X + SHEET_SIZE / 4 && x + w > SHEET_X &&
        y < SHEET_Y + SHEET_SIZE && y + h > SHEET_Y) {
        isStale = true;
    }
}

// A stage paints all of the map when it starts: this waits until it is done
void MapArt_OnFrame(void) {
    if (!isOn || !EffectArt_IsReady()) {
        return;
    }
    if (old && !--oldTime) {
        SDL_ReleaseGPUTexture(device, old);
        old = NULL;
    }
    if (worker && SDL_GetAtomicInt(&isDone)) {
        Finish();
    }
    if (isStale && !worker && !old) {
        Start();
    }
}

// ---- drawing

bool MapArt_Add(OT_TYPE* ot, const POLY_GT4* p, unsigned clut) {
    static const float white[3] = {1, 1, 1};
    // the point at each corner of the sheet is the last one that shows
    static const float uv[4] = {0, 0, 255.0f / 256, 255.0f / 256};
    // a figure that is turned around starts at the point after its corner
    const float moreX = p->x0 > p->x3, moreY = p->y0 > p->y3;
    const float box[4] = {
        p->x0 + moreX, p->y0 + moreY, p->x3 + moreX, p->y3 + moreY};
    int first;
    bool isAdded;

    if (!isOn || (p->tpage & 0x19F) != SHEET_PAGE || clut != SHEET_PALETTE ||
        !EffectArt_IsReady()) {
        return false;
    }
    // the last one stays for the moment that a new one takes
    if (!picture) {
        Finish();
        if (!picture && isStale) {
            Start();
            Finish();
        }
    }
    if (!picture || (first = EffectArt_Begin()) < 0) {
        return false;
    }
    // it comes and goes as light in the game, and here as something solid
    isAdded = EffectArt_AddPicture(
        picture, box, uv, white,
        getcode(p) & 1 ? 0 : SDL_clamp(1 - p->r0 / 128.0f, 0, 1));
    return EffectArt_End(ot, first, isAdded) != NULL;
}

bool MapArt_AddCursor(OT_TYPE* ot, int x, int y, int tick) {
    static const float white[3] = {1, 1, 1}, warm[3] = {1, 0.94f, 0.78f};
    static const float uv[4] = {0, 0, 1, 1};
    // round on the screen, where a point is wider than it is tall
    const float w = (16 - tick) * 1.2f + 1.5f, h = w * 1.25f;
    const float light[4] = {x - w, y - h, x + w, y + h};
    const float diamond[4] = {x - 1.5f, y - 2, x + 1.5f, y + 2};
    int first;
    bool isAdded;

    if (!isOn || !picture || !EffectArt_IsReady() ||
        (first = EffectArt_Begin()) < 0) {
        return false;
    }
    isAdded = EffectArt_AddPicture(
                  disc, light, uv, warm, 1 - (40 + 175 * tick / 15) / 255.0f) &&
              EffectArt_AddPicture(mark, diamond, uv, white, 0);
    return EffectArt_End(ot, first, isAdded) != NULL;
}
