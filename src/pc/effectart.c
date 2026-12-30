// SPDX-License-Identifier: AGPL-3.0-or-later
// Paintings for the effects, whoever draws them: what counts is the piece of
// the VRAM that a figure takes, and not the entity or the primitive.
//
// The flashes around Alucard when he changes shape, and the waves of his
// spells, are his own sprite once more, in strips or slices. They take the
// painting that he is drawn with, which spriteart.c has.
//
// Explosions, smoke, sparks and candles come from pieces that never change, in
// art/effects/effects.json or the folder named by SOTN_EFFECTS:
// {"version":1,"cells":[{"page":26,"uv":[32,0,32,32],"hash":305419896,
//    "anchor":[24,24],"scale":[6,6],"tones":true,"palettes":[368,405],
//    "solid":"ball.png","light":null}]}
//
// "page" and "uv" (left, top, width and height) are the piece, and a figure can
// take all of it or a part. "hash" is of what the disk has there, see
// tools/port/effect_pack.py: a stage with something else there keeps it.
// "anchor" is where the corner of the piece is in the PNG and "scale" how many
// points of the PNG a point of the game takes: what is out of the piece only
// shows at its edges. With "tones" the PNG is gray and says how hot each point
// is, and the palette of the moment gives the color: 10, 11, 13, 14 and 15,
// from the darkest to the lightest, or the five of "heat":[1,5,8,12,15].
// Otherwise it has its own. "palettes" are the only ones that it can take the
// place of, or all of them if there is none: the same piece can be there again
// for others, and the first one that fits is taken.
// "light" adds up on "solid", which then hides what is behind. "psx":true is
// for the lab exporter, as in spriteart.c. With "stages":["no3","np3"], as the
// folders of the rooms are called, it is only read when the player gets to one
// of them, and goes when he leaves. With "player":"maria", when she is the player,
// besides the stages that it has. The others are always there.
// "mask":true is for letters that the game then takes from the screen, to pass a
// light over them and not over what is behind.
// With "window" the piece is a texture of the size of a texture window: only
// the figures that take one whole turn of it have it, and it goes on around.
// With "mesh" it can be cut in any way, as Dracula is when he turns into the
// demon: his two bodies go from one to the other out of the screen, adding up,
// and what comes out is shown on it. Olrox does too, but the second one is what
// the game draws there before, painted already.
//
// What is on the screen all the time asks for more. "slice":[2,3] keeps those
// many points of the top and of the bottom as they are when a figure is
// stretched, as the ones that show how much life there is. "shifts":[[14,2]]
// moves the figures that start at that x, to have two numbers closer.
// "front":[0,0,32,8] is a part of the piece, or true for all of it, that goes
// over the box of the dialogs. "fit":[[24,115],[25.75,112.75]] takes the
// heights of the screen from the first two to the other two, for a tube that
// is not where the one of 1997 was. "peak":1.2 is how much light the brightest
// color of the game gives, where it is made for a darker picture: 255 gives
// two without it. "mana":true is for the tube of the mana of Alucard, which the
// game paints again all the time, as full as it is: "box":[31,29,80,34] is where
// all of it goes on the screen, and the picture is cut where the mana ends.
// "flat":true is for a triangle of one color of
// the stage in "stage": "corners" are where its three corners are in the PNG,
// and "full" the light of its color when the PNG is as it is.
//
// The same file can have the faces of the dialogs, "portraits":[{"hash":1,
// "solid":"a.png"}]. The game puts them in the VRAM as each scene goes, so
// what says who it is are its 48 by 72 points, and the whole PNG is the face.
//
// And the icons of the inventory, on the ground, in the menu and in the shop:
// "icons":[{"icon":146,"palette":151,"solid":"b.png"}], by the two numbers that
// the item has for LoadEquipIcon. The PNG has 8 points for each of the game and
// one more point of the game around the 16 by 16 of the icon.
//
// The menu has pictures of 256 colors, as the one of Alucard: "menu":[{
// "page":156,"uv":[0,128,64,96],"hash":1,"solid":"c.png"}]. The whole PNG is
// that piece, which can be drawn in parts, and the hash is of its bytes, from
// left to right and from the top. A page of 16 colors will do too, and an
// "anchor" as above puts the picture somewhere else. With
// "cape":"c.cape.png" the cape in it takes the colors that the player gives to
// the one of Joseph, as spriteart.c does with the body and a map like that.
//
// The game also shows again what is in the screen, or what it draws out of it
// to bend it: the prologue breaks in squares when Dracula changes and becomes a
// photo at the end, and many bosses melt or burn that way. The PS1 takes it from
// the VRAM, where a painting has no more points than anything else. Here it is
// taken from what was drawn, with all of them. The pillar of light that Dracula
// comes in is made of lines, each in a color of its own: here one goes into the
// next.
//
// The mist that he becomes has no picture: the game takes whatever there is in
// a part of the VRAM. Here it is noise that moves, in the same figures.
//
// Blood, dust and sparks are squares of one color, of up to four points. They
// have no picture either: here each one is a drop or a soft grain, made here
// too, with the same color and in the same place.
//
// "from":{"solid":"a.png","light":null} is what a piece of the big crosses of
// Richter was before, with the size of the other picture. Each cross comes up
// small and blue and grows, and then a light goes from its sapphire to the ends
// of its arms and leaves the crucifix behind.
//
// SOTN_EFFECTS_USES=a.txt counts which pieces, palettes and so on were drawn,
// new or old. SOTN_EFFECTS_LAB=15f is the palette (hex) that the "psx" pictures
// of the body were made with, and SOTN_EFFECTS_SKIP=1 leaves out what has a
// painting, to see where it falls. SOTN_EFFECTS_NO_MIST=1 leaves the mist as
// the game has it, which the pictures of the lab can be compared with, and
// SOTN_EFFECTS_NO_GRAINS=1 does the same with the squares, and
// SOTN_EFFECTS_NO_SCREENS=1 with the screen that is shown again.
#include "effectart.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <psyz/gpu.h>
#include <stdlib.h>
#include <string.h>
#include "art_json.h"
#include "art_text.h"
#include "art_texture.h"
#include "dialogart.h"
#include "mapart.h"
#include "menuart.h"
#include "pc.h"
#include "roomart.h"
#include "screenart.h"
#include "spriteart.h"
#include "spriteart_draw.h"
#include "view3d.h"
#include "vramcopy.h"

#define MAX_FIGURES 1024 // in a frame
#define MAX_PIECES 2048
#define MAX_LOOKS 128
#define LOOKS_BACK 16 // how far to look for the same one
#define PAGE_BITS 0x19F // of a tpage: where it is and how many colors it has
#define DEFAULT_FOLDER "art/effects"
#define MANIFEST_LIMIT (8u << 20)
#define MAX_CELLS 8192 // of all the stages: just to not take any number
#define OLD_FRAMES 3 // that can still show the pieces of the last stage
#define MAX_CELL_PALETTES 16
#define MAX_PORTRAITS 32
#define MAX_ICONS 512
#define ICON_PAGE 0x1A
#define MAX_MENU_PIECES 8
#define ICON_PALETTE 0x1D0 // of the first place
#define ICON_SIZE 16
#define MAX_TRIANGLES 64 // in a frame
#define PORTRAIT_WIDTH 48
#define PORTRAIT_HEIGHT 72
#define MAX_TRIES 10 // each one takes a frame
#define MAX_LINES 128
#define MAX_SHIFTS 10
#define MANA_X 31 // where the game has it on the screen
#define MANA_Y 26
#define MAX_MESHES 2
#define MAX_CORNERS 512 // of all of them
#define SCREEN_SIZE 256   // of what is taken from the screen
#define PAGE_COUNT 32
#define MIST_PALETTE 0x10F
#define DOUBLE_MIST_PALETTE 0x20F
#define MIST_X 0x60 // the middle of what the mist takes from the body page
#define MIST_Y 0xA0
#define MIST_RADIUS 32
#define MIST_SIZE 256 // of the noise, which goes on where it starts
#define MAX_CROSSES 8
#define CROSS_FACES 46
#define CROSS_SMALL 0.27f // the one that he throws, for the size of these
// Frames of the life of a cross, which has 69. It turns too: its back is what
// shows until 21, then its front until 43, and it is the closest at 32.
#define CROSS_GROWS 8
#define CROSS_GROWN 26
#define CROSS_BURNS 23
#define CROSS_BURNT 40
#define HALO_SIZE 64
#define GRAIN_SIZE 64  // of each of its shapes
#define GRAIN_SHAPES 6 // a soft one, a light, and then the drops
#define GRAIN_DROP 2   // the first of them
#define GRAIN_LIMIT 4  // points of the game
#define GRAIN_BASE 0.62f // of the light of a drop, for it to shine somewhere

typedef struct {
    O_TAG;
    u_long code;
} Packet;

// Part of a figure, with the corners in the order of a POLY_GT4
typedef struct {
    int look;
    float x[4], y[4], u[4], v[4]; // u, v as the shader wants them
    float tint[4][3];
    float fade; // how much of it is gone
} Piece;

typedef struct {
    Packet packet;
    const POLY_GT4* original;
    int first, count;
    int firstLine, lineCount; // see AddPillar
} Figure;

typedef struct {
    int x, top, bottom;
    float tint[2][3];
} Line;

// How to draw a piece: the picture and its colors
typedef struct {
    SpriteDrawQuad quad;
    bool isWolf;
    enum LookFilter { LOOK_PLAIN, LOOK_MIPS, LOOK_WRAPS } filter;
    unsigned wolf;   // see SpriteArt_DrawWolf
    unsigned screen; // the page that has what was drawn, or zero
} Look;

typedef struct {
    Figure figures[MAX_FIGURES];
    Piece pieces[MAX_PIECES];
    Look looks[MAX_LOOKS];
    POLY_GT4 triangles[MAX_TRIANGLES]; // with the last corner twice
    Line lines[MAX_LINES];
    int figureCount, pieceCount, lookCount, triangleCount;
    int meshFigures[MAX_MESHES], corner; // of the one being added, or -1
    int lineCount, left, right; // the last two are of the last pillar
    OT_TYPE* pillarAt;
    u32 timer;
} Frame;

// The figure of the game, with u and v that grow along with the picture
typedef struct {
    float x[4], y[4], u[4], v[4], tint[4][3];
} Source;

typedef struct {
    char *solidName, *lightName;
    SDL_GPUTexture *solid, *light;
    int w, h; // of the picture
    int page, rect[4];
    float anchor[2], scale[2];
    bool tones, psx, window, mesh, flat, isSliced, hasFront, isMask;
    float slice[2], front[4]; // left, top, right and bottom
    float shifts[MAX_SHIFTS][2];
    int shiftCount;
    bool hasFit;
    float fit[2][2]; // from, to
    float peak;      // or zero
    bool isMana;
    float box[4]; // of the mana: left, top, right and bottom
    int stage; // of a flat one
    float corners[3][2], full;
    bool isKnown, isHere; // whether the VRAM has now what it is of
    int next;             // in the same page, or -1
    u16 palettes[MAX_CELL_PALETTES];
    int paletteCount;
    u8 heat[5]; // colors of the palette for the tones
    u32 hash;
    SDL_GPUTexture *before, *after; // of a cross, with their light in them
    char *beforeName, *beforeLight;
    ArtStages stages;
    bool isListed;  // in firstCells: the others are up to the workers
    SDL_GPUTexture* cape;           // what is lining and what is outside
} Cell;

// What is in each of the two places that the dialogs have for a face
typedef struct {
    const Cell* cell;
    unsigned page;
    bool isKnown;
    int tries; // to read it from the GPU
} Portrait;

// One of the big crosses of Richter
typedef struct {
    int primIndex, age;
    SVECTOR* const* corners;
    float center[2], gem[2], depth; // on the screen, and how far away it is
} Cross;

typedef struct {
    enum EffectArtOrigin origin;
    unsigned page, clut;
    int rect[4], blend;
    bool isNew;
    unsigned draws;
} Use;

bool IsScreenBlack(void); // src/dra/624DC.c

static SDL_GPUDevice* device;
static bool ready;
static Frame frames[2];
static bool isSkipped, hasMist, hasGrains, hasScreens;
static Use* uses;
static unsigned useCount;
static Cell* cells;
static int cellCount, firstCells[PAGE_COUNT];
static char cellStage[ART_STAGE_NAME]; // whose pieces are here
static bool isCellMaria; // and if the ones of Maria, the player, are too
static SDL_Thread* stageWorker;
static SDL_AtomicInt isStageRead;
static int oldTime; // frames until what is not of cellStage goes
static Cell portraits[MAX_PORTRAITS];
static int portraitCount;
static struct {
    int icon, palette;
    Cell cell;
} icons[MAX_ICONS];
static int iconCount;
static struct {
    int icon, palette;
} iconPlaces[ICON_SLOT_NUM]; // what each one has now
static Portrait places[2];
static Cell menuPieces[MAX_MENU_PIECES];
static int menuPieceCount;
static float fractions[MAX_CORNERS][2];
static int fractionCount;
static struct {
    unsigned page, clut;
    int first, count; // figures
} meshes[MAX_MESHES];
static int meshCount;
static struct {
    SDL_GPUTexture* texture;
    int size;
} screens[2]; // the second one is for the test builds, which draw at 1x too
static SDL_Thread* worker;
static SDL_AtomicInt areCellsRead;
static bool areCellsReady;
static SDL_GPUSampler *mipSampler, *wrapSampler;
static SDL_GPUTexture *mist, *white;
static Cross crosses[MAX_CROSSES];
static int crossCount;
static SDL_GPUTexture *halo, *grains;

static Frame* GetFrame(void) {
    Frame* f = &frames[g_CurrentBuffer == &g_GpuBuffers[1]];

    if (f->timer != g_Timer) {
        f->timer = g_Timer;
        f->figureCount = f->pieceCount = f->lookCount = 0;
        f->triangleCount = f->lineCount = 0;
        memset(f->meshFigures, 0, sizeof(f->meshFigures));
        f->pillarAt = NULL;
    }
    return f;
}

// Notes for the tests how many times each thing was drawn, old or new.
static void CountUse(const POLY_GT4* p, unsigned clut,
                     enum EffectArtOrigin origin, bool isNew) {
    static int wanted = -1;
    const int u[4] = {p->u0, p->u1, p->u2, p->u3};
    const int v[4] = {p->v0, p->v1, p->v2, p->v3};
    Use use = {.origin = origin,
               .page = p->tpage & PAGE_BITS,
               .clut = clut,
               .rect = {255, 255, 0, 0},
               .blend = getcode(p) & 2 ? (p->tpage >> 5) & 3 : -1,
               .isNew = isNew};
    unsigned i;

    if (wanted < 0) {
        wanted = getenv("SOTN_EFFECTS_USES") != NULL;
    }
    if (!wanted) {
        return;
    }
    for (i = 0; i < 4; i++) {
        use.rect[0] = SDL_min(use.rect[0], u[i]);
        use.rect[1] = SDL_min(use.rect[1], v[i]);
        use.rect[2] = SDL_max(use.rect[2], u[i]);
        use.rect[3] = SDL_max(use.rect[3], v[i]);
    }
    for (i = 0; i < useCount; i++) {
        if (uses[i].origin == use.origin && uses[i].page == use.page &&
            uses[i].clut == use.clut && uses[i].blend == use.blend &&
            uses[i].isNew == use.isNew &&
            !memcmp(uses[i].rect, use.rect, sizeof(use.rect))) {
            break;
        }
    }
    if (i == useCount) {
        Use* bigger = realloc(uses, (useCount + 1) * sizeof(*uses));

        if (!bigger) {
            return;
        }
        uses = bigger;
        uses[useCount++] = use;
    }
    uses[i].draws++;
}

static void SaveUses(void) {
    const char* path = getenv("SOTN_EFFECTS_USES");
    FILE* f = path && useCount ? fopen(path, "w") : NULL;

    if (!f) {
        return;
    }
    fprintf(f, "origin page left top right bottom clut blend new draws\n");
    for (unsigned i = 0; i < useCount; i++) {
        const Use* u = &uses[i];

        fprintf(f, "%c %x %d %d %d %d %x %d %d %u\n",
                u->origin == EFFECTART_ENTITY ? 'E' : 'P', u->page, u->rect[0],
                u->rect[1], u->rect[2], u->rect[3], u->clut, u->blend, u->isNew,
                u->draws);
    }
    fclose(f);
}

// Some pieces in a row with the same look, which is a lot faster than each one
// alone.
static void DrawPieces(
    const PsyzDrawTarget_SDL3GPU* t, SDL_GPURenderPass* pass, const Piece* p,
    int count, const SpriteDrawQuad* look) {
    // see SpriteDraw_Draw: the screen is as Psyz draws it too
    const bool isShifted = look->psx || look->mode == SPRITE_DRAW_SCREEN;
    const float shift = isShifted ? 0.5f : 0.0f;
    struct {
        float positionUv[4][4], tint[4][4];
    } quads[SPRITE_DRAW_QUADS];

    for (int i = 0; i < count * 4; i++) {
        const Piece* q = &p[i / 4];
        const int corner = i % 4;
        const float x = t->x + q->x[corner] * t->scale + shift;
        const float y = t->y + q->y[corner] * t->scale + shift;
        float* to = quads[i / 4].positionUv[corner];

        to[0] = 2 * x / t->w - 1;
        to[1] = 1 - 2 * y / t->h;
        to[2] = q->u[corner];
        to[3] = q->v[corner];
        to = quads[i / 4].tint[corner];
        memcpy(to, q->tint[corner], sizeof(q->tint[corner]));
        to[3] = q->fade;
    }
    SDL_PushGPUVertexUniformData(t->cmd, 0, quads, count * sizeof(quads[0]));
    if (look->blend == 2) {
        SpriteDraw_DrawPass(
            t->cmd, pass, look, t->scale, SPRITE_DRAW_SUBTRACT, count);
    }
    if (look->blend != 2 || look->psx ||
        (look->isMask && look->mode == SPRITE_DRAW_SCREEN)) {
        SpriteDraw_DrawPass(
            t->cmd, pass, look, t->scale, SPRITE_DRAW_OVER, count);
    }
    if (look->psx || (look->isMask && look->mode != SPRITE_DRAW_SCREEN)) {
        SpriteDraw_DrawPass(
            t->cmd, pass, look, t->scale, SPRITE_DRAW_MASK, count);
    }
}

// How many from that one on can go together: with more than one pass each one
// has to be finished before the next.
static int CountPieces(const Piece* p, int left, const SpriteDrawQuad* look) {
    int count = 1;

    while (count < left && count < SPRITE_DRAW_QUADS && !look->psx &&
           !look->isMask && p[count].look == p->look) {
        count++;
    }
    return count;
}

typedef struct {
    const Frame* frame;
    int figures[MAX_FIGURES], count;
} Batch;

// first is always a piece, even when nothing of the figure is drawn
static const Look* GetLook(const Frame* f, int figure) {
    return &f->looks[f->pieces[f->figures[figure].first].look];
}

// all in a single pass: starting one is what takes the longest
static void DrawBatch(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    const Batch* batch = data;
    const SDL_GPUColorTargetInfo target = {
        .texture = t->texture,
        .load_op = SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass* pass;
    SDL_GPUTexture* screen = screens[t->scale == 1].texture;
    int bound = -1;

    for (int i = 0; i < batch->count; i++) {
        const Figure* f = &batch->frame->figures[batch->figures[i]];
        const Look* look = GetLook(batch->frame, batch->figures[i]);

        if (f->count && look->isWolf) { // it has passes of its own
            SpriteArt_DrawWolf(t, look->wolf);
        }
    }
    if (!(pass = SDL_BeginGPURenderPass(t->cmd, &target, 1, NULL))) {
        return;
    }
    SDL_SetGPUScissor(pass, &t->area);
    for (int i = 0; i < batch->count; i++) {
        const Figure* f = &batch->frame->figures[batch->figures[i]];

        for (int j = f->first, count; j < f->first + f->count; j += count) {
            const Piece* p = &batch->frame->pieces[j];
            const Look* style = &batch->frame->looks[p->look];
            const SpriteDrawQuad* look = &style->quad;
            SDL_GPUTexture* picture = style->isWolf
                                          ? SpriteArt_DrawWolf(t, style->wolf)
                                      : style->screen ? screen
                                                      : look->picture;

            count = CountPieces(p, f->first + f->count - j, look);
            if (!picture) {
                continue;
            }
            if (p->look != bound) {
                SDL_GPUSampler* own =
                    SpriteDraw_GetSampler(look->sharp || look->psx);
                SDL_GPUSampler* sampler =
                    style->filter == LOOK_MIPS    ? mipSampler
                    : style->filter == LOOK_WRAPS ? wrapSampler
                                                  : own;
                const SDL_GPUTextureSamplerBinding textures[2] = {
                    {.texture = picture, .sampler = sampler},
                    {.texture = look->cape ? look->cape : picture,
                     .sampler = sampler},
                };

                SDL_BindGPUFragmentSamplers(pass, 0, textures, 2);
                bound = p->look;
            }
            DrawPieces(t, pass, p, count, look);
        }
    }
    SDL_EndGPURenderPass(pass);
}

// What is drawn can also be what gets drawn on, so it takes a copy.
static void DrawScreen(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    const Batch* batch = data;
    const unsigned page = GetLook(batch->frame, batch->figures[0])->screen;
    const int scale = t->scale, x = (page & 15) * 64;
    const int size = SCREEN_SIZE * scale;
    SDL_GPUTexture** to = &screens[scale == 1].texture;
    SDL_GPUBlitInfo copy = {
        .source = {.texture = t->vram,
                   .x = x * scale,
                   .y = (page & 16 ? 256 : 0) * scale,
                   .w = SDL_min(SCREEN_SIZE, 1024 - x) * scale,
                   .h = size},
        .load_op = SDL_GPU_LOADOP_DONT_CARE,
        .filter = SDL_GPU_FILTER_NEAREST,
    };

    if (*to && screens[scale == 1].size != size) {
        SDL_ReleaseGPUTexture(device, *to);
        *to = NULL;
    }
    if (!*to) {
        const SDL_GPUTextureCreateInfo info = {
            .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
            .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER |
                     SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
            .width = size,
            .height = size,
            .layer_count_or_depth = 1,
            .num_levels = 1,
        };

        *to = SDL_CreateGPUTexture(device, &info);
        screens[scale == 1].size = size;
    }
    if (*to) {
        copy.destination.texture = *to;
        copy.destination.w = copy.source.w;
        copy.destination.h = copy.source.h;
        SDL_BlitGPUTexture(t->cmd, &copy);
        DrawBatch(t, data);
    }
}

// The game changes the drawing mode between some figures. One that nothing
// uses until the next is of no consequence, and would end the batch.
static int SkipModes(const u_long* words, int available) {
    int i = 0;

    while (i < available &&
           ((words[i] >> 24 & 0xFF) == 0xE1 ||
            (words[i] >> 24 & 0xFF) == 0xE2 || !(u32)words[i])) {
        i++;
    }
    return i < available && (words[i] >> 24 & 0xFF) == EFFECTART_OPCODE ? i : 0;
}

static void AddStrip(Frame* f, int look, const Line* left, float leftX,
                     const Line* right, float rightX) {
    Piece* p =
        f->pieceCount < MAX_PIECES ? &f->pieces[f->pieceCount++] : NULL;

    for (int i = 0; p && i < 4; i++) {
        const Line* line = i & 1 ? right : left;

        p->look = look;
        p->fade = 0;
        p->x[i] = line->x + (i & 1 ? rightX : leftX);
        p->y[i] = i >> 1 ? line->bottom : line->top;
        p->u[i] = p->v[i] = 0.5f;
        memcpy(p->tint[i], line->tint[i >> 1], sizeof(p->tint[i]));
    }
}

// Only when it is drawn all of its lines are known.
static void FinishPillar(Frame* f, Figure* figure) {
    Line* lines = &f->lines[figure->firstLine];
    const int count = figure->lineCount;
    const int look = f->pieces[figure->first].look;
    const int first = f->pieceCount;

    figure->lineCount = 0;
    for (int i = 1; i < count; i++) {
        for (int j = i; j && lines[j].x < lines[j - 1].x; j--) {
            const Line line = lines[j];

            lines[j] = lines[j - 1];
            lines[j - 1] = line;
        }
    }
    // from the middle of each line to the middle of the next one
    for (int i = 0; i <= count; i++) {
        const Line* left = i ? &lines[i - 1] : NULL;
        const Line* right = i < count ? &lines[i] : NULL;

        if (left && right && left->top < right->bottom &&
            right->top < left->bottom) {
            AddStrip(f, look, left, 0.5f, right, 0.5f);
            continue;
        }
        if (left) {
            AddStrip(f, look, left, 0.5f, left, 1);
        }
        if (right) {
            AddStrip(f, look, right, 0, right, 0.5f);
        }
    }
    figure->count = f->pieceCount - first;
    if (figure->count) { // or there was no place for more
        figure->first = first;
    }
}

static int OnCommand(const u_long* words, int available, void* ignored) {
    static Batch batch;
    unsigned screen = 0;
    int used = 0;

    (void)ignored;
    batch.count = 0;
    while (used < available && batch.count < MAX_FIGURES &&
           (words[used] >> 24 & 0xFF) == EFFECTART_OPCODE) {
        Frame* f = &frames[(words[used] >> 23) & 1];
        const int n = words[used] & 0x7FFFFF;

        if (n >= f->figureCount || (batch.count && f != batch.frame)) {
            break;
        }
        // two that take the same place out of the screen can go together, but
        // not if it is on the screen: the second one has the first one too
        if (batch.count && (screen != GetLook(f, n)->screen ||
                            screen == 0x100 || screen == 0x104)) {
            break;
        }
        screen = GetLook(f, n)->screen;
        if (f->figures[n].lineCount) {
            FinishPillar(f, &f->figures[n]);
        }
        batch.frame = f;
        batch.figures[batch.count++] = n;
        used++;
        used += SkipModes(&words[used], available - used);
    }
    if (batch.count && screen) {
        Psyz_DrawFromVram_SDL3GPU(DrawScreen, &batch);
    } else if (batch.count) {
        Psyz_Draw_SDL3GPU(DrawBatch, &batch);
    }
    return used;
}

static float Bilinear(const float p[4], float a, float b) {
    return (p[0] + (p[1] - p[0]) * a) * (1 - b) +
           (p[2] + (p[3] - p[2]) * a) * b;
}

// From the page to the picture. u, v are in it as the shader wants them.
static void SetUv(Piece* p, int i, const EffectView* view, float u, float v) {
    const float* c = view->corner[0];
    const float ax = view->corner[1][0] - c[0], ay = view->corner[1][1] - c[1];
    const float bx = view->corner[2][0] - c[0], by = view->corner[2][1] - c[1];
    const float area = ax * by - ay * bx;

    u -= c[0];
    v -= c[1];
    p->u[i] = (u * by - v * bx) / area;
    p->v[i] = (v * ax - u * ay) / area;
    if (view->look.psx) {
        p->u[i] /= view->look.pixel[0];
        p->v[i] /= view->look.pixel[1];
    }
}

static Piece* NewPiece(Frame* f, int look) {
    Piece* p;

    if (f->pieceCount == MAX_PIECES) {
        return NULL;
    }
    p = &f->pieces[f->pieceCount++];
    p->look = look;
    p->fade = 0;
    return p;
}

// The same for the four corners of the picture in the page
static void GetPictureBox(const EffectView* view, float box[4]) {
    for (int axis = 0; axis < 2; axis++) {
        const float a = view->corner[0][axis], b = view->corner[1][axis];
        const float c = view->corner[2][axis], d = b + c - a;

        box[axis] = SDL_min(SDL_min(a, b), SDL_min(c, d));
        box[axis + 2] = SDL_max(SDL_max(a, b), SDL_max(c, d));
    }
}

// Where to cut a figure along an axis, from 0 to 1 on it: the part that a
// painting has out of the original goes with the edges of the original, and
// only with those. The colors of the corners do not go on out there.
static int GetCuts(float cuts[4], float from, float to, const float box[2],
                   const float picture[2], bool isEven) {
    const float size = to - from;
    // the game cuts a line off some pieces, not to show the ones next to them
    const float slack = fabsf(size) * 2 > box[1] - box[0] ? 1 : 0;
    const float low = SDL_min(from, to), high = SDL_max(from, to);
    float start = 0, end = 1;
    int count = 0;

    if (low <= box[0] + slack && picture[0] < SDL_min(low, box[0])) {
        *(size > 0 ? &start : &end) = (picture[0] - from) / size;
    }
    if (high >= box[1] - slack && picture[1] > SDL_max(high, box[1])) {
        *(size > 0 ? &end : &start) = (picture[1] - from) / size;
    }
    cuts[count++] = start;
    if (!isEven && start < 0) {
        cuts[count++] = 0;
    }
    if (!isEven && end > 1) {
        cuts[count++] = 1;
    }
    cuts[count++] = end;
    return count;
}

static bool SameTint(const Source* s, int a, int b) {
    return !memcmp(s->tint[a], s->tint[b], sizeof(s->tint[a]));
}

static bool AddRectangle(
    Frame* f, const Source* s, const EffectView* view, int look) {
    float picture[4], across[4], down[4];
    int columns, rows;

    GetPictureBox(view, picture);
    columns = GetCuts(across, s->u[0], s->u[1],
                      (float[]){view->box[0], view->box[2]},
                      (float[]){picture[0], picture[2]},
                      SameTint(s, 0, 1) && SameTint(s, 2, 3));
    rows = GetCuts(down, s->v[0], s->v[2],
                   (float[]){view->box[1], view->box[3]},
                   (float[]){picture[1], picture[3]},
                   SameTint(s, 0, 2) && SameTint(s, 1, 3));
    for (int i = 0; i < (columns - 1) * (rows - 1); i++) {
        Piece* p = NewPiece(f, look);
        const float left = across[i % (columns - 1)];
        const float right = across[i % (columns - 1) + 1];
        const float top = down[i / (columns - 1)];
        const float bottom = down[i / (columns - 1) + 1];

        if (!p) {
            return false;
        }
        for (int j = 0; j < 4; j++) {
            const float a = j & 1 ? right : left;
            const float b = j >> 1 ? bottom : top;

            p->x[j] = Bilinear(s->x, a, b);
            p->y[j] = Bilinear(s->y, a, b);
            SetUv(p, j, view, s->u[0] + (s->u[1] - s->u[0]) * a,
                  s->v[0] + (s->v[2] - s->v[0]) * b);
            for (int c = 0; c < 3; c++) {
                const float tint[4] = {s->tint[0][c], s->tint[1][c],
                                       s->tint[2][c], s->tint[3][c]};

                p->tint[j][c] = Bilinear(
                    tint, SDL_clamp(a, 0, 1), SDL_clamp(b, 0, 1));
            }
        }
    }
    return true;
}

// A slice of a pie: its first two corners are on an edge of the original, and
// the others are together somewhere in the middle, which moves.
static bool AddSlice(
    Frame* f, const Source* s, const EffectView* view, int look) {
    float picture[4], away[2], start = 0, end = 1, x, y, side;
    const float du = s->u[1] - s->u[0], dv = s->v[1] - s->v[0];
    const float length = fabsf(du) + fabsf(dv); // one of them is zero
    const bool isFlat = !dv;
    const bool isDark = !s->tint[0][0] && !s->tint[0][1] && !s->tint[0][2] &&
                        SameTint(s, 0, 1);
    float out = 0;
    Piece* p = NewPiece(f, look);

    if (!p || !length || (du && dv)) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        p->x[i] = s->x[i];
        p->y[i] = s->y[i];
        SetUv(p, i, view, s->u[i], s->v[i]);
        memcpy(p->tint[i], s->tint[i], sizeof(p->tint[i]));
    }
    if (isDark) {
        return true; // and so would be what is out of the edge
    }
    GetPictureBox(view, picture);
    for (int i = 0; i < 4; i++) { // left, top, right, bottom
        const float at = i & 1 ? s->v[0] : s->u[0];

        if (isFlat == (i & 1) && fabsf(at - view->box[i]) <= 1) {
            out = picture[i] - at;
        }
    }
    if (!out) {
        return true;
    }
    if (isFlat) { // these also take the corners
        const float at[2] = {s->u[0], s->u[1]};

        for (int i = 0; i < 2; i++) {
            float* cut = i ? &end : &start;

            if (fabsf(at[i] - view->box[0]) <= 1) {
                *cut = (picture[0] - at[0]) / du;
            } else if (fabsf(at[i] - view->box[2]) <= 1) {
                *cut = (picture[2] - at[0]) / du;
            }
        }
    }
    // the same distance to the side of the edge where the middle is not
    x = (s->x[1] - s->x[0]) / length;
    y = (s->y[1] - s->y[0]) / length;
    side = (s->x[2] - s->x[0]) * y - (s->y[2] - s->y[0]) * x > 0 ? -1 : 1;
    away[0] = y * side * fabsf(out);
    away[1] = -x * side * fabsf(out);
    if (!(p = NewPiece(f, look))) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        const float a = i & 1 ? end : start, b = i >> 1 ? 0 : 1;

        p->x[i] = s->x[0] + (s->x[1] - s->x[0]) * a + away[0] * b;
        p->y[i] = s->y[0] + (s->y[1] - s->y[0]) * a + away[1] * b;
        SetUv(p, i, view, s->u[0] + du * a + (isFlat ? 0 : out * b),
              s->v[0] + dv * a + (isFlat ? out * b : 0));
        memcpy(p->tint[i], s->tint[i & 1], sizeof(p->tint[i]));
    }
    return true;
}

static bool SameLook(const Look* a, const Look* b) {
    const SpriteDrawQuad *p = &a->quad, *q = &b->quad;

    return p->picture == q->picture && p->cape == q->cape &&
           p->mode == q->mode && p->blend == q->blend &&
           a->isWolf == b->isWolf && a->wolf == b->wolf &&
           a->screen == b->screen &&
           a->filter == b->filter &&
           !memcmp(p->colors, q->colors, sizeof(p->colors)) &&
           !memcmp(p->outline, q->outline, sizeof(p->outline));
}

static int AddLook(
    Frame* f, const EffectView* view, int blend, enum LookFilter filter) {
    Look* look = &f->looks[f->lookCount];

    if (f->lookCount == MAX_LOOKS) {
        return -1;
    }
    *look = (Look){
        .quad = view->look, .isWolf = view->isWolf, .wolf = view->wolf};
    look->quad.blend = blend;
    look->filter = filter;
    // strips come one after the other, and in the menu the letters and their
    // shadows take turns
    for (int i = 1; i <= SDL_min(f->lookCount, LOOKS_BACK); i++) {
        if (SameLook(look - i, look)) {
            return f->lookCount - i;
        }
    }
    return f->lookCount++;
}

// As it is, with nothing out of the original
static bool AddPlain(
    Frame* f, const Source* s, const EffectView* view, int look) {
    Piece* p = NewPiece(f, look);

    if (!p) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        p->x[i] = s->x[i];
        p->y[i] = s->y[i];
        SetUv(p, i, view, s->u[i], s->v[i]);
        memcpy(p->tint[i], s->tint[i], sizeof(p->tint[i]));
    }
    return true;
}

// A sprite can end where its page does, which does not fit in a corner. They are
// never mirrored.
static bool isSprite;
static int GetEdge(u8 edge, u8 start) {
    return edge + (isSprite && edge <= start ? 256 : 0);
}

static void ReadSource(Source* s, const POLY_GT4* p) {
    const s16 x[4] = {p->x0, p->x1, p->x2, p->x3};
    const s16 y[4] = {p->y0, p->y1, p->y2, p->y3};
    const int u[4] = {
        p->u0, GetEdge(p->u1, p->u0), p->u2, GetEdge(p->u3, p->u0)};
    const int v[4] = {
        p->v0, p->v1, GetEdge(p->v2, p->v0), GetEdge(p->v3, p->v0)};
    const u8 rgb[4][3] = {{p->r0, p->g0, p->b0},
                          {p->r1, p->g1, p->b1},
                          {p->r2, p->g2, p->b2},
                          {p->r3, p->g3, p->b3}};

    for (int i = 0; i < 4; i++) {
        s->x[i] = x[i];
        s->y[i] = y[i];
        s->u[i] = u[i];
        s->v[i] = v[i];
        for (int c = 0; c < 3; c++) {
            s->tint[i][c] = (getcode(p) & 1 ? 128 : rgb[i][c]) / 127.5f;
        }
    }
}

static void Turn(Source* s) {
    float* const lists[] = {s->x, s->y, s->u, s->v};
    float tint[3];

    for (int i = 0; i < LEN(lists); i++) {
        const float second = lists[i][1];

        lists[i][1] = lists[i][2];
        lists[i][2] = second;
    }
    memcpy(tint, s->tint[1], sizeof(tint));
    memcpy(s->tint[1], s->tint[2], sizeof(tint));
    memcpy(s->tint[2], tint, sizeof(tint));
}

static void PlaceOnCross(Source* s, const POLY_GT4* poly);

static bool AddView(Frame* f, const POLY_GT4* poly, const EffectView* view,
                    int blend, enum LookFilter filter) {
    Source s;
    const int look = AddLook(f, view, blend, filter);

    if (look < 0) {
        return false;
    }
    ReadSource(&s, poly);
    if (view->look.mode == SPRITE_DRAW_CROSS) {
        PlaceOnCross(&s, poly);
    }
    if (poly >= f->triangles && poly < f->triangles + MAX_TRIANGLES) {
        return AddPlain(f, &s, view, look);
    }
    if (s.u[0] == s.u[1] && s.u[2] == s.u[3] && s.v[0] == s.v[2] &&
        s.v[1] == s.v[3]) {
        Turn(&s); // a quarter of the way
    }
    if (s.u[0] == s.u[2] && s.u[1] == s.u[3] && s.v[0] == s.v[1] &&
        s.v[2] == s.v[3] && s.u[0] != s.u[1] && s.v[0] != s.v[2]) {
        // A mirrored figure counts from the last point to one before the
        // first: a painting has no points of that size. Some are off by one
        // and take the first point of what comes next.
        const bool mirrorX = s.u[0] > s.u[1] && s.u[0] < view->box[2];
        const bool mirrorY = s.v[0] > s.v[2] && s.v[0] < view->box[3];

        for (int i = 0; i < 4 && !view->look.psx; i++) {
            s.u[i] += mirrorX;
            s.v[i] += mirrorY;
        }
        return AddRectangle(f, &s, view, look);
    }
    if (s.x[2] == s.x[3] && s.y[2] == s.y[3] && s.u[2] == s.u[3] &&
        s.v[2] == s.v[3]) {
        const float onScreen = (s.x[1] - s.x[0]) * (s.y[2] - s.y[0]) -
                               (s.y[1] - s.y[0]) * (s.x[2] - s.x[0]);
        const float inPage = (s.u[1] - s.u[0]) * (s.v[2] - s.v[0]) -
                             (s.v[1] - s.v[0]) * (s.u[2] - s.u[0]);

        // the game mirrors these by where the corners are
        for (int i = 0; i < 4 && !view->look.psx; i++) {
            s.x[i] += (onScreen < 0) != (inPage < 0);
        }
        return AddSlice(f, &s, view, look);
    }
    return false;
}

// ---- the mist

static float GetGradient(u32 x, u32 y, u32 seed, float dx, float dy) {
    u32 hash = (x * 0x8DA6B343u) ^ (y * 0xD8163841u) ^ (seed * 0xCB1AB31Fu);
    float angle;

    hash = (hash ^ hash >> 13) * 0x5BD1E995u;
    hash ^= hash >> 15;
    angle = (hash & 0xFFFF) * (2 * SDL_PI_F / 0x10000);
    return SDL_cosf(angle) * dx + SDL_sinf(angle) * dy;
}

// Between about -0.7 and 0.7, the same again after that many cells
static float GetNoise(float x, float y, u32 cells, u32 seed) {
    const u32 left = x, top = y;
    const float a = x - left, b = y - top;
    const float u = a * a * a * (a * (a * 6 - 15) + 10);
    const float v = b * b * b * (b * (b * 6 - 15) + 10);
    float corner[4];

    for (int i = 0; i < 4; i++) {
        corner[i] = GetGradient((left + (i & 1)) % cells,
                                (top + (i >> 1)) % cells, seed, a - (i & 1),
                                b - (i >> 1));
    }
    return Bilinear(corner, u, v);
}

static void MakeMist(void) {
    u8* pixels = malloc(MIST_SIZE * MIST_SIZE * 4);

    for (int i = 0; pixels && i < MIST_SIZE * MIST_SIZE; i++) {
        const float x = (i % MIST_SIZE + 0.5f) / MIST_SIZE;
        const float y = (i / MIST_SIZE + 0.5f) / MIST_SIZE;
        // bent by more noise, or it would be clouds and not wisps
        const float bentX = x + 0.10f * GetNoise(x * 3, y * 3, 3, 1) + 1;
        const float bentY = y + 0.10f * GetNoise(x * 3, y * 3, 3, 2) + 1;
        float value = 0.5f, strength = 0.62f;

        for (int octave = 0; octave < 5; octave++) {
            const u32 cells = 4u << octave;

            value += strength * GetNoise(fmodf(bentX, 1) * cells,
                                         fmodf(bentY, 1) * cells, cells,
                                         octave + 3);
            strength *= 0.5f;
        }
        value = SDL_clamp((value - 0.18f) / 0.64f, 0, 1);
        value = value * value * (3 - 2 * value);
        // no holes, for the player to see where he is, and no peaks, which
        // on a light floor would be all white
        memset(&pixels[i * 4], (int)(80 + value * 105), 3);
        pixels[i * 4 + 3] = 255;
    }
    if (pixels) {
        mist = Art_CreateTexture(
            device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, MIST_SIZE, MIST_SIZE,
            true, pixels, MIST_SIZE * MIST_SIZE * 4);
    }
    free(pixels);
}

// The colors that the mist has now, or NULL if that is no palette of it: the
// Doppelganger has his own.
static const u16* GetMistColors(unsigned clut) {
    if (clut != MIST_PALETTE &&
        (clut != DOUBLE_MIST_PALETTE ||
         (g_StageId != STAGE_BO4 && g_StageId != STAGE_RBO5))) {
        return NULL;
    }
    return &g_Clut[clut >> 8][(clut & 0xFF) * COLORS_PER_PAL];
}

// How much of a figure is mist, from 0 to 1. The slices of the body start in
// its colors, over nothing, and end in the ones of the mist, over them too.
static float GetMist(const POLY_GT4* p, unsigned clut) {
    const u16* now = GetMistColors(clut);
    int behind = 0, highest = 1;

    // the page of the wolf has colors and not numbers: he only fades away
    if (!now || !mist || !areCellsReady ||
        !(getcode(p) & 2) || (p->tpage & PAGE_BITS) == EFFECTART_WOLF_PAGE) {
        return 0;
    }
    if ((p->tpage & PAGE_BITS) == EFFECTART_BODY_PAGE &&
        p->v0 >= MIST_Y - MIST_RADIUS && p->v3 >= MIST_Y - MIST_RADIUS) {
        return 1; // the body is above that
    }
    for (int i = 0; i < 3; i++) {
        behind = SDL_max(behind, now[0] >> i * 5 & 31);
        highest = SDL_max(highest, now[6] >> i * 5 & 31);
    }
    // the lightest of the mist is 6, and what is behind is two thirds of it
    return SDL_min(behind * 1.6f / highest, 1);
}

// The same figure with less light
static POLY_GT4 Dim(const POLY_GT4* poly, float light) {
    POLY_GT4 p = *poly;
    u8* const colors[] = {&p.r0, &p.g0, &p.b0, &p.r1, &p.g1, &p.b1,
                          &p.r2, &p.g2, &p.b2, &p.r3, &p.g3, &p.b3};

    for (int i = 0; i < LEN(colors); i++) {
        *colors[i] = *colors[i] * light;
    }
    return p;
}

// Two layers that go different ways add up, so that it never looks the same.
static bool AddMist(
    Frame* f, const POLY_GT4* poly, const u16* now, int blend) {
    static const struct {
        float size, x, y;
    } layers[2] = {{0.30f, 0.0011f, -0.0016f}, {0.47f, -0.0013f, -0.0007f}};
    const EffectView view = {.look = {.picture = mist}};
    const int look = AddLook(f, &view, blend, LOOK_WRAPS);
    float color[3] = {0, 0, 0};
    Source s;

    if (look < 0) {
        return false;
    }
    // most of what the game takes there is color zero
    for (int i = 0; i < COLORS_PER_PAL * 3; i++) {
        color[i % 3] += (now[i / 3] >> i % 3 * 5 & 31) / 31.0f *
                        (i < 3 ? 0.5f : 0.5f / (COLORS_PER_PAL - 1));
    }
    ReadSource(&s, poly);
    if (poly->v0 < MIST_Y - MIST_RADIUS || poly->v3 < MIST_Y - MIST_RADIUS) {
        // a slice of the body, from its middle
        for (int i = 0; i < 4; i++) {
            s.u[i] += MIST_X - poly->u3;
            s.v[i] += MIST_Y - poly->v3;
        }
        for (int i = 0; i < 3; i++) {
            color[i] *= 0.5f; // the rest of the mist is there too
        }
    }
    for (int layer = 0; layer < LEN(layers); layer++) {
        const float time = g_GameTimer % 0x100000;
        Piece* p = NewPiece(f, look);

        if (!p) {
            return false;
        }
        memcpy(p->x, s.x, sizeof(p->x));
        memcpy(p->y, s.y, sizeof(p->y));
        for (int i = 0; i < 4; i++) {
            p->u[i] = (s.u[i] - MIST_X) / MIST_RADIUS * layers[layer].size +
                      fmodf(time * layers[layer].x, 1) + layer * 0.37f;
            p->v[i] = (s.v[i] - MIST_Y) / MIST_RADIUS * layers[layer].size +
                      fmodf(time * layers[layer].y, 1) + layer * 0.61f;
            for (int c = 0; c < 3; c++) {
                p->tint[i][c] = s.tint[i][c] * color[c];
            }
        }
    }
    return true;
}

// ---- the pieces that never change

// The PS1 only has whole points, and in between a mesh that changes would go in
// steps. The figures come in the order of the corners. All of them count, those
// without a painting too.
static int FindCorner(Frame* f, unsigned page, unsigned clut) {
    for (int i = 0; i < meshCount; i++) {
        if (meshes[i].page == page && meshes[i].clut == clut &&
            f->meshFigures[i] < meshes[i].count) {
            return (meshes[i].first + f->meshFigures[i]++) * 4;
        }
    }
    return -1;
}

static bool AddMesh(
    Frame* f, const POLY_GT4* poly, const EffectView* view, int look) {
    Source s;

    ReadSource(&s, poly);
    for (int i = 0; i < 4 && !view->look.psx && f->corner >= 0; i++) {
        s.x[i] += fractions[f->corner + i][0];
        s.y[i] += fractions[f->corner + i][1];
    }
    return look >= 0 && AddPlain(f, &s, view, look);
}

void EffectArt_KeepMesh(const Primitive* first, const s32 (*points)[2],
                        const u8* corners, int count) {
    if (!first) {
        fractionCount = meshCount = 0;
        return;
    }
    if (meshCount == MAX_MESHES || fractionCount + count * 4 > MAX_CORNERS) {
        return;
    }
    meshes[meshCount].page = first->tpage & PAGE_BITS;
    meshes[meshCount].clut = first->clut;
    meshes[meshCount].first = fractionCount / 4;
    meshes[meshCount++].count = count;
    for (int i = 0; i < count * 4; i++) {
        const s32* point = points[corners[i]];

        fractions[fractionCount][0] = (point[0] & 0xFFFF) / 65536.0f;
        fractions[fractionCount++][1] = (point[1] & 0xFFFF) / 65536.0f;
    }
}

static bool ReadNumbers(const Json* list, float* to, int count) {
    const Json* one = list && list->kind == JSON_ARRAY ? list->first : NULL;

    for (int i = 0; i < count; i++, one = one->next) {
        if (!one || one->kind != JSON_NUMBER) {
            return false;
        }
        to[i] = one->number;
    }
    return !one;
}

static bool ReadExtras(Cell* c, const Json* value) {
    const Json* slice = ArtJson_Get(value, "slice");
    const Json* shifts = ArtJson_Get(value, "shifts");
    const Json* corners = ArtJson_Get(value, "corners");
    const Json* fit = ArtJson_Get(value, "fit");
    const Json* mana = ArtJson_Get(value, "mana");
    const Json* one;
    int i = 0;

    c->peak = ArtJson_Number(value, "peak", 0);
    c->isMana = mana && mana->kind == JSON_TRUE;
    if (c->isMana && !ReadNumbers(ArtJson_Get(value, "box"), c->box, 4)) {
        return false;
    }
    c->hasFit = fit != NULL;
    for (one = fit ? fit->first : NULL; one; one = one->next) {
        if (i == LEN(c->fit) || !ReadNumbers(one, c->fit[i++], 2)) {
            return false;
        }
    }
    if (c->hasFit && (i != LEN(c->fit) || c->fit[0][0] == c->fit[0][1])) {
        return false;
    }
    i = 0;

    c->isSliced = slice != NULL;
    if (slice && !ReadNumbers(slice, c->slice, 2)) {
        return false;
    }
    for (one = shifts ? shifts->first : NULL; one; one = one->next) {
        if (c->shiftCount == MAX_SHIFTS ||
            !ReadNumbers(one, c->shifts[c->shiftCount++], 2)) {
            return false;
        }
    }
    for (one = corners ? corners->first : NULL; one; one = one->next) {
        if (i == LEN(c->corners) || !ReadNumbers(one, c->corners[i++], 2)) {
            return false;
        }
    }
    c->stage = ArtJson_Number(value, "stage", -1);
    c->full = ArtJson_Number(value, "full", 96);
    return !corners || (i == LEN(c->corners) && c->full > 0);
}

static char* CopyText(const Json* value) {
    return value && value->kind == JSON_TEXT ? strdup(value->text) : NULL;
}

static bool ReadCell(Cell* c, const Json* value) {
    const Json* solid = ArtJson_Get(value, "solid");
    const Json* light = ArtJson_Get(value, "light");
    const Json* tones = ArtJson_Get(value, "tones");
    const Json* psx = ArtJson_Get(value, "psx");
    const Json* window = ArtJson_Get(value, "window");
    const Json* mesh = ArtJson_Get(value, "mesh");
    const Json* list = ArtJson_Get(value, "palettes");
    const Json* heat = ArtJson_Get(value, "heat");
    const Json* one;
    float rect[4], colors[5] = {10, 11, 13, 14, 15};
    const Json* flat = ArtJson_Get(value, "flat");
    const Json* front = ArtJson_Get(value, "front");
    const Json* from = ArtJson_Get(value, "from");
    const Json* mask = ArtJson_Get(value, "mask");

    c->page = ArtJson_Number(value, "page", -1);
    c->hash = ArtJson_Number(value, "hash", 0);
    c->tones = tones && tones->kind == JSON_TRUE;
    c->psx = psx && psx->kind == JSON_TRUE;
    c->window = window && window->kind == JSON_TRUE;
    c->isMask = mask && mask->kind == JSON_TRUE;
    c->mesh = mesh && mesh->kind == JSON_TRUE;
    for (one = list && list->kind == JSON_ARRAY ? list->first : NULL; one;
         one = one->next) {
        if (c->paletteCount == MAX_CELL_PALETTES) {
            return false;
        }
        c->palettes[c->paletteCount++] = one->number;
    }
    if (heat && !ReadNumbers(heat, colors, LEN(colors))) {
        return false;
    }
    for (int i = 0; i < LEN(colors); i++) {
        if (colors[i] < 0 || colors[i] >= COLORS_PER_PAL) {
            return false;
        }
        c->heat[i] = colors[i];
    }
    if (c->page < 0 || c->page >= PAGE_COUNT || !c->hash || !solid ||
        solid->kind != JSON_TEXT ||
        !ReadNumbers(ArtJson_Get(value, "uv"), rect, 4) ||
        !ReadNumbers(ArtJson_Get(value, "anchor"), c->anchor, 2) ||
        !ReadNumbers(ArtJson_Get(value, "scale"), c->scale, 2) ||
        c->scale[0] <= 0 || c->scale[1] <= 0 || rect[0] < 0 || rect[1] < 0 ||
        rect[2] < 1 || rect[3] < 1 || rect[0] + rect[2] > 256 ||
        rect[1] + rect[3] > 256) {
        return false;
    }
    c->rect[0] = rect[0];
    c->rect[1] = rect[1];
    c->rect[2] = rect[0] + rect[2];
    c->rect[3] = rect[1] + rect[3];
    if (!ReadExtras(c, value)) {
        return false;
    }
    c->hasFront = front != NULL;
    if (front && front->kind == JSON_TRUE) {
        c->front[2] = rect[2];
        c->front[3] = rect[3];
    } else if (front) {
        if (!ReadNumbers(front, c->front, 4)) {
            return false;
        }
        c->front[2] += c->front[0];
        c->front[3] += c->front[1];
    }
    if (!ArtText_ReadStages(value, &c->stages)) {
        return false;
    }
    c->flat = flat && flat->kind == JSON_TRUE;
    c->solidName = CopyText(solid);
    c->lightName = CopyText(light);
    c->beforeName = CopyText(ArtJson_Get(from, "solid"));
    c->beforeLight = CopyText(ArtJson_Get(from, "light"));
    return c->solidName != NULL;
}

static SDL_GPUTexture* ReadPicture(
    const char* folder, const char* name, Cell* c) {
    SDL_GPUTexture* texture = NULL;
    SDL_Surface* s;
    char path[1024];

    snprintf(path, sizeof(path), "%s/%s", folder, name);
    s = Art_ReadPicture(path, !c->psx);
    if (s && (!c->w || (s->w == c->w && s->h == c->h))) {
        c->w = s->w;
        c->h = s->h;
        texture = Art_CreateTexture(
            device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, s->w, s->h, !c->psx,
            s->pixels, s->w * s->h * 4);
    }
    if (!texture) {
        WARNF("effectart: cannot read '%s': %s", path, SDL_GetError());
    }
    SDL_DestroySurface(s);
    return texture;
}

// A picture with its light already added, or NULL
static SDL_GPUTexture* ReadLit(
    const char* folder, const char* solid, const char* light, const Cell* c) {
    SDL_Surface* s[2] = {NULL, NULL};
    SDL_GPUTexture* texture = NULL;
    const char* names[2] = {solid, light};
    char path[1024];
    bool isGood = true;

    for (int i = 0; i < 2 && names[i]; i++) {
        snprintf(path, sizeof(path), "%s/%s", folder, names[i]);
        s[i] = Art_ReadPicture(path, true);
        isGood = isGood && s[i] && s[i]->w == c->w && s[i]->h == c->h;
    }
    if (isGood && s[0]) {
        u8* to = s[0]->pixels;
        const u8* from = s[1] ? s[1]->pixels : NULL;

        for (int i = 0; from && i < c->w * c->h * 4; i++) {
            to[i] = i % 4 == 3 ? to[i] : SDL_min(to[i] + from[i], 255);
        }
        texture = Art_CreateTexture(
            device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, c->w, c->h, true, to,
            c->w * c->h * 4);
    }
    if (!texture) {
        WARNF("effectart: cannot use '%s' as what a cross was", solid);
    }
    SDL_DestroySurface(s[0]);
    SDL_DestroySurface(s[1]);
    return texture;
}

static void MakeHalo(void) {
    static u8 pixels[HALO_SIZE * HALO_SIZE * 4];

    for (int i = 0; i < HALO_SIZE * HALO_SIZE; i++) {
        const float x = (i % HALO_SIZE + 0.5f) / HALO_SIZE * 2 - 1;
        const float y = (i / HALO_SIZE + 0.5f) / HALO_SIZE * 2 - 1;
        const float light = SDL_max(1 - sqrtf(x * x + y * y), 0);

        memset(&pixels[i * 4], (int)(light * light * 255), 3);
        pixels[i * 4 + 3] = 255;
    }
    halo = Art_CreateTexture(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                             HALO_SIZE, HALO_SIZE, true, pixels,
                             sizeof(pixels));
}

static float Ease(float from, float to, float at) {
    const float t = SDL_clamp((at - from) / (to - from), 0, 1);

    return t * t * (3 - 2 * t);
}

// Light and how much there is of a point of a shape, which goes from -1 to 1. A
// drop goes to the right: it is a few balls, x, y and radius, that stick
// together when they are close.
static void GetGrain(int shape, float x, float y, float* light, float* part) {
    static const float balls[GRAIN_SHAPES - GRAIN_DROP][5][3] = {
        {{0.42f, 0, 0.25f},
         {0.12f, 0.03f, 0.17f},
         {-0.18f, 0, 0.11f},
         {-0.5f, -0.02f, 0.06f}},
        {{0.4f, -0.06f, 0.21f},
         {0.05f, 0.08f, 0.17f},
         {-0.32f, 0.18f, 0.09f},
         {-0.68f, 0.3f, 0.055f},
         {0.1f, -0.5f, 0.075f}},
        {{0.22f, 0, 0.29f},
         {-0.12f, 0.05f, 0.13f},
         {-0.62f, -0.12f, 0.07f},
         {-0.2f, -0.52f, 0.085f},
         {0.45f, 0.6f, 0.05f}},
        {{0.6f, 0.02f, 0.15f},
         {0.32f, 0.06f, 0.17f},
         {0.02f, 0, 0.12f},
         {-0.3f, -0.06f, 0.12f},
         {-0.7f, 0.02f, 0.06f}},
    };
    const float(*drop)[3] = balls[SDL_max(shape - GRAIN_DROP, 0)];
    const float *head = drop[0], radius = head[2];
    float full = 0;

    if (shape < GRAIN_DROP) {
        *light = 1;
        *part = 1 - (shape ? Ease(0, 1, hypotf(x, y))
                           : Ease(0.35f, 0.85f, hypotf(x, y)));
        return;
    }
    for (int i = 0; i < LEN(balls[0]); i++) {
        const float* b = drop[i];

        full += powf(b[2] / SDL_max(hypotf(x - b[0], y - b[1]), 0.001f), 3);
    }
    *part = full > 1;
    // darker at its edge, and it shines a little at the head
    x = hypotf(x - head[0] - 0.05f, y - head[1] + radius * 0.35f) / radius;
    *light = GRAIN_BASE * (0.72f + 0.4f * Ease(1, 2.6f, full)) +
             (1 - GRAIN_BASE) * 0.9f * (1 - Ease(0.1f, 0.45f, x));
}

static void MakeGrains(void) {
    enum { WIDTH = GRAIN_SIZE * GRAIN_SHAPES, FINE = 4 };
    static u8 pixels[WIDTH * GRAIN_SIZE * 4];

    for (int i = 0; i < WIDTH * GRAIN_SIZE; i++) {
        float sum = 0, total = 0;

        for (int j = 0; j < FINE * FINE; j++) {
            const float x = i % GRAIN_SIZE + (j % FINE + 0.5f) / FINE;
            const float y = i / WIDTH + (j / FINE + 0.5f) / FINE;
            float light, part;

            GetGrain(i % WIDTH / GRAIN_SIZE, x / GRAIN_SIZE * 2 - 1,
                     y / GRAIN_SIZE * 2 - 1, &light, &part);
            sum += SDL_min(light, 1) * part;
            total += part;
        }
        memset(&pixels[i * 4], (int)(sum / (FINE * FINE) * 255 + 0.5f), 3);
        pixels[i * 4 + 3] = (int)(total / (FINE * FINE) * 255 + 0.5f);
    }
    grains = Art_CreateTexture(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                               WIDTH, GRAIN_SIZE, true, pixels, sizeof(pixels));
}

static void ReadCross(const char* folder, Cell* c) {
    if (!c->solid || c->psx || !c->beforeName) {
        return;
    }
    c->before = ReadLit(folder, c->beforeName, c->beforeLight, c);
    if (c->before) {
        c->after = ReadLit(folder, c->solidName, c->lightName, c);
    }
    if (c->after && !halo) {
        MakeHalo();
    }
}

static const char* GetFolder(void) {
    const char* folder = getenv("SOTN_EFFECTS");

    return folder && *folder ? folder : DEFAULT_FOLDER;
}

static void ReadCellPictures(Cell* c) {
    const char* folder = GetFolder();

    c->solid = ReadPicture(folder, c->solidName, c);
    if (c->lightName && c->solid) {
        c->light = ReadPicture(folder, c->lightName, c);
    }
    ReadCross(folder, c);
}

static void ReadPortraits(const char* folder, const Json* list) {
    const Json* one = list && list->kind == JSON_ARRAY ? list->first : NULL;

    for (int number = 1; one; one = one->next, number++) {
        const Json* solid = ArtJson_Get(one, "solid");
        const Json* psx = ArtJson_Get(one, "psx");
        Cell c = {.page = -1,
                  .rect = {0, 0, PORTRAIT_WIDTH, PORTRAIT_HEIGHT},
                  .hash = ArtJson_Number(one, "hash", 0),
                  .psx = psx && psx->kind == JSON_TRUE};

        if (!c.hash || !solid || solid->kind != JSON_TEXT) {
            WARNF("effectart: portrait %d is invalid", number);
            continue;
        }
        if (portraitCount == MAX_PORTRAITS) {
            WARNF("effectart: more than %d portraits", MAX_PORTRAITS);
            break;
        }
        if ((c.solid = ReadPicture(folder, solid->text, &c))) {
            c.scale[0] = (float)c.w / PORTRAIT_WIDTH;
            c.scale[1] = (float)c.h / PORTRAIT_HEIGHT;
            portraits[portraitCount++] = c;
        }
    }
}

// How many points of a page are in one of the VRAM
static int GetPacking(const Cell* c) { return c->page & 0x80 ? 2 : 4; }

// The map says how much of a point is of the cape, as if it was all painted
static SDL_GPUTexture* ReadCape(
    const char* folder, const char* name, const char* solid, const Cell* c) {
    SDL_GPUTexture* texture = NULL;
    SDL_Surface *map, *painting;
    char path[1024];

    snprintf(path, sizeof(path), "%s/%s", folder, name);
    map = Art_ReadPicture(path, false);
    snprintf(path, sizeof(path), "%s/%s", folder, solid);
    painting = Art_ReadPicture(path, true);
    if (map && painting && map->w == c->w && map->h == c->h &&
        painting->w == c->w && painting->h == c->h) {
        u8* part = map->pixels;
        const u8* color = painting->pixels;

        for (int i = 0; i < c->w * c->h * 4; i++) {
            part[i] = part[i] * color[i | 3] / 255;
        }
        texture = Art_CreateTexture(
            device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, c->w, c->h, true,
            part, c->w * c->h * 4);
    }
    if (!texture) {
        WARNF("effectart: '%s' does not go with '%s'", name, solid);
    }
    SDL_DestroySurface(map);
    SDL_DestroySurface(painting);
    return texture;
}

static void ReadMenu(const char* folder, const Json* list) {
    const Json* one = list && list->kind == JSON_ARRAY ? list->first : NULL;

    for (int number = 1; one; one = one->next, number++) {
        const Json* solid = ArtJson_Get(one, "solid");
        Cell c = {.page = ArtJson_Number(one, "page", -1),
                  .heat = {10, 11, 13, 14, 15},
                  .hash = ArtJson_Number(one, "hash", 0)};
        const Json* cape = ArtJson_Get(one, "cape");
        const Json* anchor = ArtJson_Get(one, "anchor");
        const int packing = GetPacking(&c);
        float rect[4];

        if (!solid || solid->kind != JSON_TEXT || !c.hash ||
            c.page & 0x100 || c.page & ~PAGE_BITS ||
            (cape && cape->kind != JSON_TEXT) ||
            (anchor && !ReadNumbers(anchor, c.anchor, 2)) ||
            !ReadNumbers(ArtJson_Get(one, "uv"), rect, 4) || rect[0] < 0 ||
            rect[1] < 0 || rect[2] < packing || rect[3] < 1 ||
            (int)rect[0] % packing || (int)rect[2] % packing ||
            rect[0] + rect[2] > 64 * packing || rect[1] + rect[3] > 256) {
            WARNF("effectart: menu picture %d is invalid", number);
            continue;
        }
        if (menuPieceCount == MAX_MENU_PIECES) {
            WARNF("effectart: more than %d menu pictures", MAX_MENU_PIECES);
            break;
        }
        if ((c.solid = ReadPicture(folder, solid->text, &c))) {
            c.rect[0] = rect[0];
            c.rect[1] = rect[1];
            c.rect[2] = rect[0] + rect[2];
            c.rect[3] = rect[1] + rect[3];
            c.scale[0] = c.w / rect[2];
            c.scale[1] = c.h / rect[3];
            if (cape && !(c.cape = ReadCape(
                              folder, cape->text, solid->text, &c))) {
                // it would never change its colors
                SDL_ReleaseGPUTexture(device, c.solid);
                continue;
            }
            menuPieces[menuPieceCount++] = c;
        }
    }
}

static void ReadIcons(const char* folder, const Json* list) {
    const Json* one = list && list->kind == JSON_ARRAY ? list->first : NULL;

    for (int number = 1; one; one = one->next, number++) {
        const Json* solid = ArtJson_Get(one, "solid");
        Cell c = {.page = ICON_PAGE, .heat = {10, 11, 13, 14, 15}};

        if (!solid || solid->kind != JSON_TEXT) {
            WARNF("effectart: icon %d is invalid", number);
            continue;
        }
        if (iconCount == MAX_ICONS) {
            WARNF("effectart: more than %d icons", MAX_ICONS);
            break;
        }
        if ((c.solid = ReadPicture(folder, solid->text, &c))) {
            for (int i = 0; i < 2; i++) {
                c.scale[i] = (i ? c.h : c.w) / (ICON_SIZE + 2.0f);
                c.anchor[i] = c.scale[i];
            }
            icons[iconCount].icon = ArtJson_Number(one, "icon", -1);
            icons[iconCount].palette = ArtJson_Number(one, "palette", -1);
            icons[iconCount++].cell = c;
        }
    }
}

static int SDLCALL ReadCells(void* ignored) {
    const char* folder = GetFolder();
    const Json *list, *one;
    Json* root = NULL;
    SDL_PathInfo info;
    char path[1024], *text;

    (void)ignored;
    snprintf(path, sizeof(path), "%s/effects.json", folder);
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE) {
        text = info.size <= MANIFEST_LIMIT ? SDL_LoadFile(path, NULL) : NULL;
        root = text ? ArtJson_Parse(text) : NULL;
        SDL_free(text);
        if (ArtJson_Number(root, "version", 0) != 1) {
            WARNF("effectart: '%s' is too big, has a syntax error or is of "
                  "another version: everything stays as in the disk",
                  path);
        }
    }
    if (ArtJson_Number(root, "version", 0) == 1) {
        // the title comes long before all the rest is needed
        ScreenArt_Read(device, folder, ArtJson_Get(root, "screens"),
                       ArtJson_Get(root, "screenText"),
                       ArtJson_Get(root, "scrollText"));
    }
    list = ArtJson_Get(root, "cells");
    if (ArtJson_Number(root, "version", 0) == 1 && list &&
        list->kind == JSON_ARRAY) {
        int room = 0;

        for (one = list->first; one && room < MAX_CELLS; one = one->next) {
            room++;
        }
        cells = calloc(room, sizeof(*cells));
        for (one = list->first; cells && one; one = one->next) {
            if (cellCount == room) {
                WARNF("effectart: more than %d pieces", MAX_CELLS);
                break;
            }
            Cell* c = &cells[cellCount++];

            if (!ReadCell(c, one)) {
                WARNF("effectart: piece %d is invalid", cellCount);
                free(c->solidName); // without a picture it is never drawn
                c->solidName = NULL;
            } else if (ArtText_IsAlways(&c->stages)) {
                ReadCellPictures(c);
            }
        }
    }
    if (ArtJson_Number(root, "version", 0) == 1) {
        ReadPortraits(folder, ArtJson_Get(root, "portraits"));
        DialogArt_Read(device, folder, ArtJson_Get(root, "dialog"));
        ReadIcons(folder, ArtJson_Get(root, "icons"));
        ReadMenu(folder, ArtJson_Get(root, "menu"));
        MenuArt_Read(device, folder, ArtJson_Get(root, "menuText"));
        MapArt_Read(device, ArtJson_Get(root, "map"));
    }
    ArtJson_Free(root);
    if (hasMist) {
        MakeMist();
    }
    if (hasGrains) {
        MakeGrains();
    }
    INFOF("effectart: %d pieces, %d portraits and %d icons in '%s'", cellCount,
          portraitCount, iconCount, path);
    SDL_SetAtomicInt(&areCellsRead, 1);
    return 0;
}

static bool IsWritten(unsigned page, int left, int top, int right, int bottom,
                      int x, int y, int w, int h) {
    const int pageX = (page & 15) * 64, pageY = page & 16 ? 256 : 0;

    return pageX + left < x + w && pageX + right > x && pageY + top < y + h &&
           pageY + bottom > y;
}

// left, top is where the page starts in those pixels
static u32 HashCell(
    const Cell* c, const u8* pixels, int pitch, int left, int top) {
    u32 hash = 2166136261u;

    for (int y = c->rect[1]; y < c->rect[3]; y++) {
        for (int x = left + c->rect[0]; x < left + c->rect[2]; x++) {
            hash ^= pixels[(top + y) * pitch + x / 2] >> (x & 1) * 4 & 15;
            hash *= 16777619u;
        }
    }
    return hash;
}

// Stages, rooms and dialogs bring their pictures at any time: what was seen in
// a part of the VRAM only counts until something else is loaded there.
static void OnVramWrite(int x, int y, int w, int h, const void* pixels) {
    // the icon of the subweapon comes in every frame, and to read it back would
    // take longer than all the rest
    const bool isSmall = pixels && w <= 16 && h <= 64;

    VramCopy_OnWrite(x, y, w, h, pixels);
    DialogArt_OnWrite(x, y, w, h);
    MenuArt_OnWrite(x, y, w, h);
    MapArt_OnWrite(x, y, w, h);
    for (int i = 0; areCellsReady && i < cellCount; i++) {
        Cell* c = &cells[i];

        if (c->isListed && !c->isMana &&
            IsWritten(c->page, c->rect[0] / 4, c->rect[1],
                      (c->rect[2] + 3) / 4, c->rect[3], x, y, w, h)) {
            const int left = ((c->page & 15) * 64 - x) * 4;
            const int top = (c->page & 16 ? 256 : 0) - y;

            c->isKnown = isSmall && left + c->rect[0] >= 0 &&
                         top + c->rect[1] >= 0 &&
                         left + c->rect[2] <= w * 4 && top + c->rect[3] <= h;
            if (c->isKnown) {
                c->isHere = HashCell(c, pixels, w * 2, left, top) == c->hash;
            }
        }
    }
    for (int i = 0; areCellsReady && i < menuPieceCount; i++) {
        Cell* c = &menuPieces[i];
        const int packing = GetPacking(c);

        if (IsWritten(c->page, c->rect[0] / packing, c->rect[1],
                      c->rect[2] / packing, c->rect[3], x, y, w, h)) {
            c->isKnown = false;
        }
    }
    for (int i = 0; i < LEN(places); i++) {
        if (IsWritten(places[i].page, i * 32, 0, i * 32 + PORTRAIT_WIDTH / 2,
                      PORTRAIT_HEIGHT, x, y, w, h)) {
            places[i].isKnown = false;
            places[i].tries = 0;
        }
    }
}

// Does the VRAM have what the paintings of that page are of?
static void CheckPage(int page) {
    static u8 pixels[256 * 128];
    RECT rect = {(page & 15) * 64, page & 16 ? 256 : 0, 64, 256};
    int count = 0, accepted = 0;

    VramCopy_Read(&rect, pixels);
    for (int i = firstCells[page]; i >= 0; i = cells[i].next) {
        Cell* c = &cells[i];

        if (!c->isKnown) {
            c->isHere = HashCell(c, pixels, 128, 0, 0) == c->hash;
            c->isKnown = true;
        }
        count++;
        accepted += c->isHere;
    }
    INFOF("effectart: stage %X has %d of the %d pieces of page %02x", g_StageId,
          accepted, count, page);
}

static void SetCellColor(float to[4], u16 color) {
    for (int i = 0; i < 3; i++) {
        // as color_5to8 of psyz
        to[i] = (((color >> (i * 5)) & 31) * 255 + 15) / 31 / 255.0f;
    }
    to[3] = color ? 1 : 0;
}

// All of a picture, or a part of it, in a rectangle of the screen
static bool AddBox(Frame* f, int look, const float box[4], const float uv[4],
                   const float tint[3], float fade) {
    Piece* p = NewPiece(f, look);

    if (!p) {
        return false;
    }
    p->fade = fade;
    for (int i = 0; i < 4; i++) {
        p->x[i] = box[i & 1 ? 2 : 0];
        p->y[i] = box[i >> 1 ? 3 : 1];
        p->u[i] = uv[i & 1 ? 2 : 0];
        p->v[i] = uv[i >> 1 ? 3 : 1];
        memcpy(p->tint[i], tint, sizeof(p->tint[i]));
    }
    return true;
}

// Only the middle is stretched: what fits in between the ends
static float Fit(const Cell* c, float y) {
    const float* from = c->fit[0];
    const float* to = c->fit[1];

    return c->hasFit ? to[0] + (y - from[0]) * (to[1] - to[0]) /
                                   (from[1] - from[0])
                     : y;
}

static bool AddSliced(
    Frame* f, const POLY_GT4* poly, const Cell* c, int look) {
    const float all = c->h / c->scale[1];
    const float left = poly->x0 - c->anchor[0] / c->scale[0];
    const float top = Fit(c, poly->y0) - c->anchor[1] / c->scale[1];
    const float bottom = Fit(c, poly->y2);
    const float height = bottom - top;
    const float ends = c->slice[0] + c->slice[1];
    const float shrink = height < ends ? height / ends : 1;
    const float y[4] = {top, top + c->slice[0] * shrink,
                        bottom - c->slice[1] * shrink, bottom};
    const float v[4] = {0, c->slice[0] / all, 1 - c->slice[1] / all, 1};
    Source s;

    if (poly->y2 <= poly->y0) {
        return true; // there is nothing left
    }
    ReadSource(&s, poly);
    for (int i = 0; i < 3; i++) {
        const float box[4] = {
            left, y[i], left + c->w / c->scale[0], y[i + 1]};
        const float uv[4] = {0, v[i], 1, v[i + 1]};

        if (!AddBox(f, look, box, uv, s.tint[0], 0)) {
            return false;
        }
    }
    return true;
}

// The picture goes along with three corners of its own
static bool AddFlat(Frame* f, const POLY_GT4* poly, const Cell* c, int look) {
    const float (*at)[2] = c->corners;
    const float ax = at[1][0] - at[0][0], ay = at[1][1] - at[0][1];
    const float bx = at[2][0] - at[0][0], by = at[2][1] - at[0][1];
    const float area = ax * by - ay * bx;
    Piece* p = NewPiece(f, look);
    Source s;

    if (!p || !area) {
        return false;
    }
    ReadSource(&s, poly);
    for (int i = 0; i < 4; i++) {
        const float x = (i & 1 ? c->w : 0) - at[0][0];
        const float y = (i >> 1 ? c->h : 0) - at[0][1];
        const float a = (x * by - y * bx) / area;
        const float b = (y * ax - x * ay) / area;
        const float light =
            SDL_max(poly->r0, SDL_max(poly->g0, poly->b0)) / c->full;

        p->x[i] = s.x[0] + (s.x[1] - s.x[0]) * a + (s.x[2] - s.x[0]) * b;
        p->y[i] = s.y[0] + (s.y[1] - s.y[0]) * a + (s.y[2] - s.y[0]) * b;
        p->u[i] = i & 1;
        p->v[i] = i >> 1;
        for (int k = 0; k < 3; k++) {
            p->tint[i][k] = SDL_min(light, 1) * 256 / 255;
        }
    }
    return true;
}

// The game has it as a texture that is lying down, with as many of its 50 rows
// as there is mana
static bool AddMana(Frame* f, const POLY_GT4* poly, const Cell* c, int look) {
    // the whole panel moves in a wide window
    const float x = SDL_min(poly->x0, poly->x3) - MANA_X;
    const float y = SDL_min(poly->y0, poly->y3) - MANA_Y;
    const float part =
        g_Status.mpMax > 0
            ? SDL_clamp((float)g_Status.mp / g_Status.mpMax, 0, 1)
            : 0;
    const float box[4] = {x + c->box[0], y + c->box[1],
                          x + c->box[0] + (c->box[2] - c->box[0]) * part,
                          y + c->box[3]};
    const float uv[4] = {0, 0, part, 1};
    Source s;

    ReadSource(&s, poly);
    return !part || AddBox(f, look, box, uv, s.tint[0], 0);
}

// two numbers that are closer than in the game
static float GetShift(const Cell* c, const POLY_GT4* poly) {
    const int x = poly->x0 + g_WideShift + g_WideMargin; // see wide.c

    for (int i = 0; i < c->shiftCount; i++) {
        if (c->shifts[i][0] == x) {
            return c->shifts[i][1];
        }
    }
    return 0;
}

static enum LookFilter GetFilter(const Cell* c) {
    return c->psx ? LOOK_PLAIN : c->window ? LOOK_WRAPS : LOOK_MIPS;
}

// The colors that a palette of the game has now. Lightning in the background
// makes a number stand for another palette, see src/st/e_background_lightning.h
const u16* EffectArt_GetColors(unsigned clut) {
    const int id = g_ClutIds[clut];
    const int x = id & 63, y = (id >> 6) - 0xF0;
    // see func_800EAD7C for how they are in the VRAM
    const int bank = x >= 32 ? 0 : x < 16 ? 1 : 2;

    if (y < 0 || y > 15 || x >= 48) {
        return g_Clut[0] + clut * COLORS_PER_PAL;
    }
    return &g_Clut[bank][(y * 16 + x % 16) * COLORS_PER_PAL];
}

// The picture with the colors of the moment, and how it goes on the screen
static bool ViewCell(
    EffectView* view, const Cell* c, unsigned clut, int* blend) {
    const u16* now;
    int transparent = 0;

    if (clut >= LEN(g_Clut) << 8) {
        return false;
    }
    now = EffectArt_GetColors(clut);
    *view = (EffectView){
        .look = {.picture = c->solid,
                 .psx = c->psx,
                 .wraps = c->window,
                 .isMask = c->isMask},
        .box = {c->rect[0], c->rect[1], c->rect[2], c->rect[3]}};
    view->look.pixel[0] = c->scale[0] / c->w;
    view->look.pixel[1] = c->scale[1] / c->h;
    EffectView_Place(view, c->rect[0], c->rect[1], c->anchor, c->scale);
    if (c->tones && !c->psx) {
        const bool goesAround =
            clut >= PAL_CC_FIRE_EFFECT && clut <= PAL_CC_BLUE_EFFECT_B;

        // these have the same five all over, in an order that keeps changing
        if (goesAround) {
            SpriteArt_SetTones(&view->look, clut);
            view->look.outline[3] = 0;
        }
        for (int i = 0; i < 5 && !goesAround; i++) {
            SetCellColor(view->look.colors[i], now[c->heat[i]]);
        }
        view->look.mode = SPRITE_DRAW_TONES;
    }
    if (c->cape) {
        view->look.cape = c->cape;
        view->look.mode = SPRITE_DRAW_CAPE;
        for (int i = 0; i < 4; i++) {
            SetCellColor(view->look.colors[i], now[6 + i]);
        }
    }
    // the PS1 only makes transparent the colors that have this bit
    for (int i = 0; i < 5; i++) {
        transparent += now[c->heat[i]] >> 15;
    }
    if (!c->psx && !c->flat && (c->light || transparent < 3)) {
        *blend = -1;
    }
    return true;
}

static bool AddCell(Frame* f, const POLY_GT4* poly, const Cell* c,
                    unsigned clut, int blend) {
    const enum LookFilter filter = GetFilter(c);
    const int first = f->pieceCount;
    const float shift = GetShift(c, poly);
    EffectView view;
    bool isAdded;

    if (!ViewCell(&view, c, clut, &blend)) {
        return false;
    }
    if (c->mesh) {
        view.look.mode = c->psx ? SPRITE_DRAW_PAINTED : SPRITE_DRAW_FADED;
        return AddMesh(f, poly, &view, AddLook(f, &view, blend, filter));
    }
    if (c->flat || c->isSliced || c->isMana) {
        const int look = AddLook(f, &view, blend, filter);

        isAdded = look >= 0 && (c->flat     ? AddFlat(f, poly, c, look)
                                : c->isMana ? AddMana(f, poly, c, look)
                                            : AddSliced(f, poly, c, look));
    } else {
        isAdded = AddView(f, poly, &view, blend, filter);
        if (isAdded && c->light) {
            view.look.mode = SPRITE_DRAW_PAINTED;
            view.look.picture = c->light;
            isAdded = AddView(f, poly, &view, 1, filter);
        }
    }
    for (int i = first; i < f->pieceCount; i++) {
        Piece* p = &f->pieces[i];

        for (int j = 0; j < 4; j++) {
            p->x[j] += shift;
            if (c->hasFit && !c->isSliced) {
                p->y[j] = Fit(c, p->y[j]);
            }
            for (int k = 0; c->peak && !(getcode(poly) & 1) && k < 3; k++) {
                p->tint[j][k] *= c->peak / 2;
            }
        }
    }
    return isAdded;
}

// The part of it that goes over the box of the dialogs
static bool AddFront(Frame* f, const POLY_GT4* poly, const Cell* c,
                     unsigned clut, int blend) {
    const float w = c->w / c->scale[0], h = c->h / c->scale[1];
    const float x = c->anchor[0] / c->scale[0], y = c->anchor[1] / c->scale[1];
    const bool isWhole =
        !c->front[0] && !c->front[1] &&
        c->front[2] == c->rect[2] - c->rect[0] &&
        c->front[3] == c->rect[3] - c->rect[1];
    // in points of the game, from the corner of the PNG
    const float part[4] = {isWhole ? 0 : x + c->front[0],
                           isWhole ? 0 : y + c->front[1],
                           isWhole ? w : x + c->front[2],
                           isWhole ? h : y + c->front[3]};
    const float left =
        poly->x0 - x - (poly->u0 - c->rect[0]) + GetShift(c, poly);
    const float top = poly->y0 - y - (poly->v0 - c->rect[1]);
    const float box[4] = {
        left + part[0], top + part[1], left + part[2], top + part[3]};
    const float uv[4] = {part[0] / w, part[1] / h, part[2] / w, part[3] / h};
    EffectView view;
    Source s;
    int look;

    if (c->psx || !ViewCell(&view, c, clut, &blend)) {
        return false;
    }
    look = AddLook(f, &view, blend, GetFilter(c));
    ReadSource(&s, poly);
    return look >= 0 && AddBox(f, look, box, uv, s.tint[0], 0);
}

static bool TakesPalette(const Cell* c, unsigned clut) {
    for (int i = 0; i < c->paletteCount; i++) {
        if (c->palettes[i] == clut) {
            return true;
        }
    }
    return !c->paletteCount;
}

// What a figure takes of the page: left, top, right and bottom
static void GetTaken(const POLY_GT4* p, int box[4]) {
    // the first and the last corners are always opposite, see AddView for what
    // mirrored figures take
    const int right = GetEdge(p->u3, p->u0), bottom = GetEdge(p->v3, p->v0);

    box[0] = p->u0 > right ? right + 1 : p->u0;
    box[1] = p->v0 > bottom ? bottom + 1 : p->v0;
    box[2] = SDL_max(p->u0, right);
    box[3] = SDL_max(p->v0, bottom);
}

static bool HasCorners(const Cell* c, const POLY_GT4* p) {
    const u8 u[4] = {p->u0, p->u1, p->u2, p->u3};
    const u8 v[4] = {p->v0, p->v1, p->v2, p->v3};

    for (int i = 0; i < 4; i++) {
        if (u[i] < c->rect[0] || u[i] > c->rect[2] || v[i] < c->rect[1] ||
            v[i] > c->rect[3]) {
            return false;
        }
    }
    return true;
}

static bool IsInCell(const Cell* c, const int box[4]) {
    if (c->window) {
        return box[2] - box[0] == c->rect[2] - c->rect[0] &&
               box[3] - box[1] == c->rect[3] - c->rect[1];
    }
    return box[0] >= c->rect[0] && box[1] >= c->rect[1] &&
           box[2] <= c->rect[2] && box[3] <= c->rect[3];
}

static const Cell* FindCell(
    const POLY_GT4* p, unsigned clut, bool isTriangle) {
    const unsigned page = p->tpage & PAGE_BITS;
    int box[4];

    if (!areCellsReady || !cellCount || page >= PAGE_COUNT) {
        return NULL;
    }
    GetTaken(p, box);
    for (int i = firstCells[page]; i >= 0; i = cells[i].next) {
        const Cell* c = &cells[i];

        // light has no triangles, and the title of the prologue is one that
        // takes a point of it
        if ((isTriangle || c->mesh ? HasCorners(c, p) : IsInCell(c, box)) &&
            !(isTriangle && c->tones) && TakesPalette(c, clut) &&
            (!c->flat || (isTriangle && c->stage == g_StageId))) {
            if (c->isMana) {
                if (g_PlayableCharacter == PLAYER_ALUCARD &&
                    g_StageId != STAGE_ST0) {
                    return c;
                }
                continue;
            }
            if (!c->isKnown) {
                CheckPage(page);
            }
            if (c->isHere) {
                return c;
            }
        }
    }
    return NULL;
}

// ---- the icons of the inventory

void EffectArt_SetIcon(int place, int icon, int palette) {
    iconPlaces[place].icon = icon;
    iconPlaces[place].palette = palette;
}

// The same picture stands for a place or another: this one only lasts until the
// next call
static const Cell* FindIcon(const POLY_GT4* p, unsigned clut) {
    static Cell found;
    const int place = clut - ICON_PALETTE;
    const int left = place % 8 * ICON_SIZE;
    const int top = 128 + place / 8 * ICON_SIZE;

    if (!areCellsReady || place < 0 || place >= ICON_SLOT_NUM ||
        (p->tpage & PAGE_BITS) != ICON_PAGE) {
        return NULL;
    }
    for (int i = 0; i < iconCount; i++) {
        if (icons[i].icon == iconPlaces[place].icon &&
            icons[i].palette == iconPlaces[place].palette) {
            found = icons[i].cell;
            found.rect[0] = left;
            found.rect[1] = top;
            found.rect[2] = left + ICON_SIZE;
            found.rect[3] = top + ICON_SIZE;
            return HasCorners(&found, p) ? &found : NULL;
        }
    }
    return NULL;
}

// ---- the pictures of the menu

static bool IsMenuPieceHere(const Cell* c) {
    static u8 pixels[256 * 128];
    const int packing = GetPacking(c);
    RECT rect = {(c->page & 15) * 64 + c->rect[0] / packing,
                 (c->page & 16 ? 256 : 0) + c->rect[1],
                 (c->rect[2] - c->rect[0]) / packing, c->rect[3] - c->rect[1]};
    u32 hash = 2166136261u;

    VramCopy_Read(&rect, pixels);
    for (int i = 0; i < rect.w * 2 * rect.h; i++) {
        hash = (hash ^ pixels[i]) * 16777619u;
    }
    if (hash != c->hash) {
        INFOF("effectart: the menu has %u in page %02x", hash, c->page);
    }
    return hash == c->hash;
}

bool EffectArt_AddMenu(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut) {
    for (int i = 0; EffectArt_IsReady() && i < menuPieceCount; i++) {
        Cell* c = &menuPieces[i];

        if (c->page == (poly->tpage & PAGE_BITS) && HasCorners(c, poly) &&
            (!c->cape || clut == PAL_ALUCARD)) {
            const int first = EffectArt_Begin();

            if (!c->isKnown) {
                c->isHere = IsMenuPieceHere(c);
                c->isKnown = true;
            }
            return c->isHere && first >= 0 &&
                   EffectArt_End(
                       ot, first, AddCell(GetFrame(), poly, c, clut, -1));
        }
    }
    return false;
}

// ---- the faces of the dialogs

// isSure is false if none was found in what came from the GPU
static const Cell* ReadPortrait(unsigned page, int place, bool* isSure) {
    static u8 pixels[PORTRAIT_WIDTH * PORTRAIT_HEIGHT];
    RECT rect = {(page & 15) * 64 + place * 32, page & 16 ? 256 : 0,
                 PORTRAIT_WIDTH / 2, PORTRAIT_HEIGHT};
    u32 hash = 2166136261u;

    *isSure = VramCopy_Read(&rect, pixels);
    for (int i = 0; i < sizeof(pixels); i++) {
        hash = (hash ^ pixels[i]) * 16777619u;
    }
    for (int i = 0; i < portraitCount; i++) {
        if (portraits[i].hash == hash) {
            *isSure = true;
            return &portraits[i];
        }
    }
    INFOF("effectart: no painting for the portrait %u", hash);
    return NULL;
}

static const Cell* FindPortrait(const POLY_GT4* p) {
    const unsigned page = p->tpage & PAGE_BITS;
    const int place = SDL_min(p->u0, p->u1) / 64;
    Portrait* now = &places[place & 1];

    if (!areCellsReady || !portraitCount || (page & 0x180) != 0x80 ||
        place > 1 || SDL_min(p->u0, p->u1) % 64 ||
        abs(p->u1 - p->u0) != PORTRAIT_WIDTH - 1 || p->u0 != p->u2 ||
        p->u1 != p->u3 || p->v0 || p->v1 || p->v2 != PORTRAIT_HEIGHT ||
        p->v3 != PORTRAIT_HEIGHT) {
        return NULL;
    }
    if (now->page != page || !now->isKnown) {
        bool isSure;

        now->cell = ReadPortrait(page, place, &isSure);
        now->tries = now->page == page ? now->tries + 1 : 1;
        now->page = page;
        now->isKnown = isSure || now->tries == MAX_TRIES;
    }
    return now->cell;
}

static bool AddPortrait(Frame* f, const POLY_GT4* poly, const Cell* c) {
    const float place = SDL_min(poly->u0, poly->u1);
    const bool mirrored = poly->u0 > poly->u1;
    EffectView view = {.look = {.picture = c->solid, .psx = c->psx}};
    const int look =
        (view.look.pixel[0] = 1.0f / PORTRAIT_WIDTH,
         view.look.pixel[1] = 1.0f / PORTRAIT_HEIGHT,
         AddLook(f, &view, -1, c->psx ? LOOK_PLAIN : LOOK_MIPS));
    Source s;

    if (look < 0) {
        return false;
    }
    EffectView_Place(&view, 0, 0, c->anchor, c->scale);
    ReadSource(&s, poly);
    for (int i = 0; i < 4; i++) {
        s.u[i] = c->psx ? s.u[i] - place
                        : ((i & 1) != mirrored) * PORTRAIT_WIDTH;
    }
    return AddPlain(f, &s, &view, look);
}

// ---- the screen, shown again

static bool TakesScreen(const POLY_GT4* p) {
    return (p->tpage & 0x180) == 0x100 && hasScreens &&
           (p->tpage & PAGE_BITS) != EFFECTART_WOLF_PAGE;
}

static bool AddScreen(Frame* f, const POLY_GT4* poly, int blend) {
    static const float corner[2] = {0, 0}, scale[2] = {1, 1};
    EffectView view = {.look = {.mode = SPRITE_DRAW_SCREEN,
                                .sharp = true,
                                .pixel = {1.0f / SCREEN_SIZE,
                                          1.0f / SCREEN_SIZE}}};
    const bool isMirrored = poly->u0 > poly->u1;
    const bool isShort = poly->u0 - poly->u1 == poly->x1 - poly->x0 - 1;
    Look* look = &f->looks[f->lookCount];
    Source s;

    if (f->lookCount == MAX_LOOKS) {
        return false;
    }
    *look = (Look){
        .quad = view.look, .screen = poly->tpage & PAGE_BITS};
    look->quad.blend = blend;
    // in the prologue all of it blends, painted or not
    look->quad.isMask = blend >= 0 && g_StageId != STAGE_ST0;
    if (!f->lookCount || !SameLook(look - 1, look)) {
        f->lookCount++;
    }
    EffectView_Place(&view, 0, 0, corner, scale);
    ReadSource(&s, poly);
    for (int i = 0; i < 4; i++) { // and what it takes, between two points
        // As in AddView, but some mirrored ones do not count the last point,
        // and still the PS1 goes on by one at a time
        s.u[i] += isMirrored ? !(isShort && (i & 1)) - 1.0f / 512 : 1.0f / 512;
        s.v[i] += 1.0f / 512;
        if (f->corner >= 0) { // Olrox turns into what the game drew there
            s.x[i] += fractions[f->corner + i][0];
            s.y[i] += fractions[f->corner + i][1];
        }
    }
    return AddPlain(f, &s, &view, f->lookCount - 1);
}

// ---- the big crosses of Richter

// All of this is only how they look: where they hit does not change.
void EffectArt_KeepCross(const Entity* self, SVECTOR* const* corners) {
    static u32 timer;
    const float unit = 2 * SDL_PI_F / 4096;
    const float around = self->ext.giantcross.unk7C * unit;
    const float turn = self->ext.giantcross.unk7E * unit, lean = 0x40 * unit;
    // the sapphire is at 0, -24, -4 of the model
    const float x = 24 * SDL_sinf(lean), y = -24 * SDL_cosf(lean), z = -4;
    const float depth = SDL_sinf(around) * 0x60 + 0x180;
    const float far = depth - SDL_sinf(turn) * x + SDL_cosf(turn) * z;
    Cross* c;

    if (timer != g_Timer) {
        timer = g_Timer;
        crossCount = 0;
    }
    if (crossCount == MAX_CROSSES) {
        return;
    }
    c = &crosses[crossCount++];
    *c = (Cross){.primIndex = self->primIndex,
                 .age = self->ext.giantcross.unk7C / 0x60,
                 .corners = corners,
                 .depth = depth};
    if (c->age == 1) { // for the tests to find it
        INFOF("effectart: stage %X, a big cross comes up at %u", g_StageId,
              g_Timer);
    }
    c->center[0] = self->posX.i.hi + self->hitboxOffX;
    c->center[1] = self->posY.i.hi + self->hitboxOffY;
    c->gem[0] = self->posX.i.hi +
                (SDL_cosf(turn) * x + SDL_sinf(turn) * z -
                 SDL_cosf(around) * 0x60) * 320 / far;
    c->gem[1] = 120 + (y + self->posY.i.hi - 0x80) * 320 / far;
}

// From 0 to 1, slow at both ends
static float GetCrossSize(const Cross* c) {
    return CROSS_SMALL +
           (1 - CROSS_SMALL) * Ease(CROSS_GROWS, CROSS_GROWN, c->age);
}

// Which cross a figure is of, and which face of it
static const Cross* FindCross(const POLY_GT4* p, SVECTOR* const** face) {
    const int x = g_cameraOffsetX, y = g_cameraOffsetY;

    for (int i = 0; i < crossCount; i++) {
        const Primitive* prim = &g_PrimBuf[crosses[i].primIndex];

        for (int j = 0; prim && j < CROSS_FACES; j++, prim = prim->next) {
            if (prim->drawMode != DRAW_HIDE && p->x0 == prim->x0 + x &&
                p->y0 == prim->y0 + y && p->x1 == prim->x1 + x &&
                p->y1 == prim->y1 + y && p->x2 == prim->x2 + x &&
                p->y2 == prim->y2 + y && p->x3 == prim->x3 + x &&
                p->y3 == prim->y3 + y && p->u0 == prim->u0 &&
                p->v0 == prim->v0 && p->u3 == prim->u3 && p->v3 == prim->v3) {
                *face = &crosses[i].corners[j * 4];
                return &crosses[i];
            }
        }
    }
    return NULL;
}

// Where the corners are in the model goes to the shader as their color, which
// is the same in all of them.
static void PlaceOnCross(Source* s, const POLY_GT4* poly) {
    SVECTOR* const* face;
    const Cross* c = FindCross(poly, &face);

    for (int i = 0; c && i < 4; i++) {
        const SVECTOR* corner = face[i ^ i >> 1]; // these go around
        const float size = GetCrossSize(c);
        const float x = c->center[0] + g_cameraOffsetX;
        const float y = c->center[1] + g_cameraOffsetY;

        s->x[i] = x + (s->x[i] - x) * size;
        s->y[i] = y + (s->y[i] - y) * size;
        s->tint[i][0] = corner->vx;
        s->tint[i][1] = corner->vy;
        s->tint[i][2] = corner->vz;
    }
}

// The points of the halo of thorns that are behind the cross come after it in
// the game, and cover a part of what a painting has there.
static bool IsBehindCross(const POLY_GT4* poly) {
    SVECTOR* const* face;
    const Cross* c = FindCross(poly, &face);

    return c && face > c->corners && face <= c->corners + 4 * 4;
}

static void AddHalo(Frame* f, const Cross* c) {
    const float size = GetCrossSize(c);
    const float cold = 1 - Ease(CROSS_GROWS + 6, CROSS_BURNS, c->age);
    const float hot = Ease(CROSS_BURNS, CROSS_BURNS + 6, c->age) *
                      (1 - Ease(CROSS_BURNS + 6, CROSS_BURNT, c->age));
    const float radius = 78 * 320 / c->depth * (size * 0.8f + 0.2f);
    const EffectView view = {.look = {.picture = halo}};
    const int look = halo ? AddLook(f, &view, 1, LOOK_MIPS) : -1;
    Piece* p = look >= 0 ? NewPiece(f, look) : NULL;
    static const float blue[3] = {0.10f, 0.34f, 0.80f};
    static const float gold[3] = {0.80f, 0.56f, 0.26f};

    for (int i = 0; p && i < 4; i++) {
        const float middle[2] = {
            c->center[0] + (c->gem[0] - c->center[0]) * size + g_cameraOffsetX,
            c->center[1] + (c->gem[1] - c->center[1]) * size + g_cameraOffsetY};

        p->u[i] = i & 1;
        p->v[i] = i >> 1;
        p->x[i] = middle[0] + (i & 1 ? radius : -radius);
        p->y[i] = middle[1] + (i >> 1 ? radius : -radius);
        for (int j = 0; j < 3; j++) {
            p->tint[i][j] = blue[j] * cold + gold[j] * hot;
        }
    }
}

static bool IsLastFace(const Cross* c, SVECTOR* const* face) {
    const Primitive* prim = &g_PrimBuf[c->primIndex];

    for (int i = 0; prim && i < CROSS_FACES; i++, prim = prim->next) {
        if (c->corners + i * 4 > face && prim->drawMode != DRAW_HIDE) {
            return false;
        }
    }
    return true;
}

// False when it is a crucifix already, or when it is not known what it is of
static bool AddCross(Frame* f, const POLY_GT4* poly, const Cell* cell) {
    EffectView view = {
        .look = {.picture = cell->after,
                 .cape = cell->before,
                 .mode = SPRITE_DRAW_CROSS},
        .box = {cell->rect[0], cell->rect[1], cell->rect[2], cell->rect[3]}};
    const int first = f->pieceCount;
    SVECTOR* const* face;
    Source s;
    const Cross* c = cell->after ? FindCross(poly, &face) : NULL;

    if (!c || c->age >= CROSS_BURNT) {
        return false;
    }
    ReadSource(&s, poly);
    view.look.pixel[0] = cell->scale[0] / cell->w;
    view.look.pixel[1] = cell->scale[1] / cell->h;
    // how far the light is, to 1.4 for what it leaves behind to go out too
    view.look.colors[0][0] = c->age < CROSS_BURNS
                                 ? -1
                                 : (c->age - CROSS_BURNS) * 1.46f /
                                           (CROSS_BURNT - CROSS_BURNS) -
                                       0.08f;
    view.look.colors[0][1] = 1 - 0.7f * Ease(CROSS_GROWS, CROSS_GROWN, c->age);
    memcpy(view.look.colors[1], s.tint[0], sizeof(s.tint[0]));
    EffectView_Place(
        &view, cell->rect[0], cell->rect[1], cell->anchor, cell->scale);
    if (IsLastFace(c, face)) { // which is the first one to be drawn
        AddHalo(f, c);
    }
    if (!AddView(f, poly, &view, -1, LOOK_MIPS)) {
        f->pieceCount = first;
        return false;
    }
    return true;
}

static void StartCells(void) {
    SDL_GPUSamplerCreateInfo sampler = {
        .min_filter = SDL_GPU_FILTER_LINEAR,
        .mag_filter = SDL_GPU_FILTER_LINEAR,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .max_lod = 16,
    };

    mipSampler = SDL_CreateGPUSampler(device, &sampler);
    sampler.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    wrapSampler = SDL_CreateGPUSampler(device, &sampler);
    worker = mipSampler && wrapSampler
                 ? SDL_CreateThread(ReadCells, "effect art", NULL)
                 : NULL;
}

// The ones that are of the stage and have a picture, in the order of the file
static void ListCells(void) {
    for (int i = 0; i < PAGE_COUNT; i++) {
        firstCells[i] = -1;
    }
    for (int i = cellCount - 1; i >= 0; i--) {
        Cell* c = &cells[i];
        const bool isNew = !c->isListed;

        // a worker may be with those that were not there yet
        c->isListed = ArtText_IsOfStage(&c->stages, cellStage, isCellMaria) &&
                      (stageWorker ? c->isListed : c->solid != NULL);
        if (c->isListed) {
            c->isKnown = c->isKnown && !isNew;
            c->next = firstCells[c->page];
            firstCells[c->page] = i;
        }
    }
}

static void FinishCells(void) {
    if (worker) {
        SDL_WaitThread(worker, NULL);
        worker = NULL;
        ListCells();
        areCellsReady = true;
    }
}

static int SDLCALL ReadStage(void* ignored) {
    const Uint64 start = SDL_GetTicks();
    int count = 0;

    (void)ignored;
    for (int i = 0; i < cellCount; i++) {
        Cell* c = &cells[i];

        if (!ArtText_IsAlways(&c->stages) && c->solidName &&
            ArtText_IsOfStage(&c->stages, cellStage, isCellMaria)) {
            if (!c->solid) {
                ReadCellPictures(c);
            }
            count++;
        }
    }
    ScreenArt_ReadStage(device, GetFolder(), cellStage, isCellMaria);
    INFOF("effectart: %d of the %d pieces are of '%s', in %d ms", count,
          cellCount, cellStage, (int)(SDL_GetTicks() - start));
    SDL_SetAtomicInt(&isStageRead, 1);
    return 0;
}

static void FinishStage(void) {
    if (stageWorker) {
        SDL_WaitThread(stageWorker, NULL);
        stageWorker = NULL;
        ListCells();
    }
}

static void ReleaseCell(Cell* c) {
    SDL_ReleaseGPUTexture(device, c->solid);
    SDL_ReleaseGPUTexture(device, c->light);
    SDL_ReleaseGPUTexture(device, c->before);
    SDL_ReleaseGPUTexture(device, c->after);
    c->solid = c->light = c->before = c->after = NULL;
}

// The number of the stage changes before the game reads it from the disk. If
// the pieces take longer than the black screen, the game waits as it does for
// the room, or for a screen that is already there. "sel" is the title and the
// screens before the game, that stay for a while after the number changes.
static void UpdateStage(void) {
    static bool wasBlack;
    const bool isBlack = IsScreenBlack();
    const bool isTitle =
        g_GameState == Game_Title || g_GameState == Game_MainMenu;
    const bool isMissed = ScreenArt_TakeMissed();
    // not while a game is chosen: there is a fade and the disk before it starts
    const bool waits = getenv("SOTN_SPRITES_WAIT") && !isTitle;
    const bool isMaria = g_PlayableCharacter == PLAYER_MARIA;
    char stage[ART_STAGE_NAME];

    if (stageWorker && (SDL_GetAtomicInt(&isStageRead) ||
                        (wasBlack && !isBlack && g_GameState == Game_Play) ||
                        isMissed || waits)) {
        FinishStage();
    }
    wasBlack = isBlack;
    if (oldTime && !(isTitle && strcmp(cellStage, "sel")) && !--oldTime) {
        for (int i = 0; i < cellCount; i++) {
            if (!ArtText_IsOfStage(&cells[i].stages, cellStage, isCellMaria)) {
                ReleaseCell(&cells[i]);
            }
        }
        ScreenArt_LeaveStages(device, cellStage, isCellMaria);
    }
    RoomArt_GetStageName(g_StageId, stage);
    if (stageWorker || (!strcmp(stage, cellStage) && isMaria == isCellMaria)) {
        return;
    }
    strcpy(cellStage, stage);
    isCellMaria = isMaria;
    oldTime = OLD_FRAMES;
    SDL_SetAtomicInt(&isStageRead, 0);
    stageWorker = SDL_CreateThread(ReadStage, "effect art", NULL);
    ListCells();
    if (!stageWorker) {
        ReadStage(NULL);
        ListCells();
    } else if (waits) {
        FinishStage();
    }
}

static void FreeCells(void) {
    FinishCells();
    FinishStage();
    cellStage[0] = 0;
    SDL_ReleaseGPUTexture(device, white);
    white = NULL;
    for (int i = 0; i < cellCount; i++) {
        ReleaseCell(&cells[i]);
        free(cells[i].solidName);
        free(cells[i].lightName);
        free(cells[i].beforeName);
        free(cells[i].beforeLight);
    }
    for (int i = 0; i < portraitCount; i++) {
        SDL_ReleaseGPUTexture(device, portraits[i].solid);
    }
    for (int i = 0; i < LEN(screens); i++) {
        SDL_ReleaseGPUTexture(device, screens[i].texture);
        screens[i].texture = NULL;
    }
    for (int i = 0; i < iconCount; i++) {
        SDL_ReleaseGPUTexture(device, icons[i].cell.solid);
    }
    for (int i = 0; i < menuPieceCount; i++) {
        SDL_ReleaseGPUTexture(device, menuPieces[i].solid);
        SDL_ReleaseGPUTexture(device, menuPieces[i].cape);
    }
    DialogArt_Free(device);
    MenuArt_Free(device);
    ScreenArt_Free(device);
    MapArt_Free();
    free(cells);
    cells = NULL;
    cellCount = portraitCount = iconCount = menuPieceCount = 0;
    areCellsReady = false;
    SDL_ReleaseGPUTexture(device, mist);
    SDL_ReleaseGPUTexture(device, halo);
    SDL_ReleaseGPUTexture(device, grains);
    halo = grains = NULL;
    SDL_ReleaseGPUSampler(device, mipSampler);
    SDL_ReleaseGPUSampler(device, wrapSampler);
    mist = NULL;
    mipSampler = wrapSampler = NULL;
}

// ----

unsigned EffectArt_GetLabPalette(void) {
    const char* lab = getenv("SOTN_EFFECTS_LAB");

    return lab ? strtoul(lab, NULL, 16) : 0;
}

// with the pieces from that one on
static void CommitFigure(
    Frame* f, OT_TYPE* ot, const POLY_GT4* original, int first) {
    Figure* figure = &f->figures[f->figureCount];

    *figure = (Figure){
        .original = original, .first = first, .count = f->pieceCount - first};
    setlen(&figure->packet, 1);
    figure->packet.code = (u_long)EFFECTART_OPCODE << 24 |
                          (f == &frames[1]) << 23 | f->figureCount++;
    if (!isSkipped) {
        addPrim(ot, &figure->packet);
    }
}

static bool AddFigure(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut,
                      enum EffectArtOrigin origin, bool isTriangle) {
    const unsigned page = poly->tpage & PAGE_BITS;
    const int blend = getcode(poly) & 2 ? (poly->tpage >> 5) & 3 : -1;
    Frame* f = GetFrame();
    const EffectView* view = NULL;
    const Cell *cell = NULL, *portrait = NULL;
    const float mistPart = GetMist(poly, clut);
    bool isNew, isScreen = false;

    // the title and others have other things in the same pages. When the player
    // dies the last picture of the stage stays for a while
    if (!ready || !SpriteArt_IsOn() ||
        (g_GameState != Game_Play && g_GameState != Game_GameOver)) {
        CountUse(poly, clut, origin, false);
        return false;
    }
    f->corner = isTriangle ? -1 : FindCorner(f, page, clut);
    if (mistPart == 1 || (GetMistColors(clut) && !mist)) {
        // no picture is needed, or there is no mist yet
    } else if (!isTriangle && origin == EFFECTART_PRIMITIVE &&
               (isScreen = TakesScreen(poly))) {
        // no picture either
    } else if (!isTriangle && (portrait = FindPortrait(poly))) {
        // it is never another thing
    } else if (!isTriangle && (cell = FindIcon(poly, clut))) {
        // nor is this one
    } else if (!(cell = FindCell(poly, clut, isTriangle)) && !isTriangle &&
               origin == EFFECTART_PRIMITIVE && g_GameState == Game_Play &&
               (page == EFFECTART_BODY_PAGE || page == EFFECTART_WOLF_PAGE ||
                page == EFFECTART_BOSS_PAGE)) {
        view = SpriteArt_View(page, clut);
    }
    // the picture of the wolf has a background, which only adds nothing
    if (view && view->isWolf && !view->isBent && blend != 1 && blend != 3) {
        view = NULL;
    }
    ot -= cell && cell->after && IsBehindCross(poly);
    isNew = f->figureCount < MAX_FIGURES &&
            (mistPart == 1 || cell || view || portrait || isScreen);
    if (isNew) {
        const int was = f->pieceCount;
        const POLY_GT4 body = Dim(poly, sqrtf(1 - mistPart));
        const POLY_GT4 fog = Dim(poly, mistPart);

        isNew = mistPart == 1 ? AddMist(f, poly, GetMistColors(clut), blend)
                : mistPart    ? (cell ? AddCell(f, &body, cell, clut, blend)
                                     : AddView(f, &body, view, blend,
                                               LOOK_PLAIN)) &&
                                 AddMist(f, &fog, GetMistColors(clut), blend)
                : portrait    ? AddPortrait(f, poly, portrait)
                : isScreen    ? AddScreen(f, poly, blend)
                : cell        ? AddCross(f, poly, cell) ||
                                    AddCell(f, poly, cell, clut, blend)
                              : AddView(f, poly, view, blend, LOOK_PLAIN);
        if (isNew) {
            f->pillarAt = NULL;
            CommitFigure(f, ot, poly, was);
            if (cell && cell->hasFront && DialogArt_IsOpen()) {
                const int front = f->pieceCount;

                if (f->figureCount < MAX_FIGURES &&
                    AddFront(f, poly, cell, clut, blend)) {
                    CommitFigure(f, DialogArt_GetFront(), NULL, front);
                } else {
                    f->pieceCount = front;
                }
            }
        } else {
            f->pieceCount = was;
        }
    }
    CountUse(poly, clut, origin, isNew);
    return isNew;
}

bool EffectArt_Add(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut,
                   enum EffectArtOrigin origin) {
    return AddFigure(ot, poly, clut, origin, false);
}

bool EffectArt_AddTriangle(OT_TYPE* ot, const POLY_GT3* p, unsigned clut) {
    Frame* f = GetFrame();
    POLY_GT4* poly = &f->triangles[f->triangleCount];

    if (!ready || f->triangleCount == MAX_TRIANGLES) {
        return false;
    }
    setPolyGT4(poly);
    setcode(poly, getcode(poly) | (getcode(p) & 3));
    setRGB0(poly, p->r0, p->g0, p->b0);
    setRGB1(poly, p->r1, p->g1, p->b1);
    setRGB2(poly, p->r2, p->g2, p->b2);
    setRGB3(poly, p->r2, p->g2, p->b2);
    setXY4(poly, p->x0, p->y0, p->x1, p->y1, p->x2, p->y2, p->x2, p->y2);
    setUV4(poly, p->u0, p->v0, p->u1, p->v1, p->u2, p->v2, p->u2, p->v2);
    poly->tpage = p->tpage;
    poly->clut = p->clut;
    if (!AddFigure(ot, poly, clut, EFFECTART_PRIMITIVE, true)) {
        return false;
    }
    f->triangleCount++;
    return true;
}

// It grows a line to each side. Others, as what a whip leaves, are alone.
static bool IsPillar(const Primitive* prim) {
    const Primitive* next = prim->next;

    return next && next->next && next->x0 == prim->x0 - 1 &&
           next->x1 == next->x0 && next->next->x0 == prim->x0 + 1 &&
           next->next->x1 == next->next->x0;
}

bool EffectArt_AddLine(
    OT_TYPE* ot, const LINE_G2* p, int blend, const Primitive* prim) {
    static const u8 pixel[4] = {255, 255, 255, 255};
    Frame* f = GetFrame();
    Figure* figure;
    Line* line;
    const u8 rgb[2][3] = {{p->r0, p->g0, p->b0}, {p->r1, p->g1, p->b1}};
    const bool isDown = p->y1 >= p->y0;

    if (!ready || !SpriteArt_IsOn() || g_GameState != Game_Play ||
        g_StageId != STAGE_ST0 || p->x0 != p->x1 || !(getcode(p) & 2) ||
        blend == 2 || f->lineCount == MAX_LINES || View3D_IsShowing()) {
        return false; // the 3D view shows the lines
    }
    if (!white) {
        white = Art_CreateTexture(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                  1, 1, false, pixel, sizeof(pixel));
    }
    if (f->pillarAt == ot && (p->x0 == f->left - 1 || p->x0 == f->right + 1)) {
        figure = &f->figures[f->figureCount - 1];
    } else if (!IsPillar(prim)) {
        f->pillarAt = NULL;
        return false;
    } else {
        const EffectView view = {.look = {.picture = white}};
        const int look = AddLook(f, &view, blend, LOOK_PLAIN);
        Piece* piece = look >= 0 ? NewPiece(f, look) : NULL;

        if (!white || !piece || f->figureCount == MAX_FIGURES) {
            return false;
        }
        figure = &f->figures[f->figureCount];
        *figure = (Figure){
            .first = piece - f->pieces, .firstLine = f->lineCount};
        setlen(&figure->packet, 1);
        figure->packet.code = (u_long)EFFECTART_OPCODE << 24 |
                              (f == &frames[1]) << 23 | f->figureCount++;
        addPrim(ot, &figure->packet);
        f->pillarAt = ot;
        f->left = f->right = p->x0;
    }
    f->left = SDL_min(f->left, p->x0);
    f->right = SDL_max(f->right, p->x0);
    line = &f->lines[f->lineCount++];
    figure->lineCount++;
    line->x = p->x0;
    line->top = isDown ? p->y0 : p->y1 - 1; // the same as Psyz
    line->bottom = isDown ? p->y1 + 1 : p->y0;
    for (int i = 0; i < 3; i++) {
        // the PS1 takes half of a color away on average
        line->tint[!isDown][i] = SDL_max(rgb[0][i] - 3.5f, 0) / 127.5f * 0.5f;
        line->tint[isDown][i] = SDL_max(rgb[1][i] - 3.5f, 0) / 127.5f * 0.5f;
    }
    return true;
}

static bool AddGrain(Frame* f, const TILE* p, int look, bool isSolid,
                     const Primitive* prim) {
    const FakePrim* moving = (const FakePrim*)prim;
    const int most = SDL_max(p->r0, SDL_max(p->g0, p->b0));
    const int least = SDL_min(p->r0, SDL_min(p->g0, p->b0));
    // many keep where they are and where they go here, with more precision
    const bool isMoving = p->w == p->h && moving->posX.i.hi == prim->x0 &&
                          moving->posY.i.hi == prim->y0;
    const float vx = isMoving ? moving->velocityX.val / 65536.0f : 0;
    const float vy = isMoving ? moving->velocityY.val / 65536.0f : 0;
    const float speed = hypotf(vx, vy);
    const float toX = speed ? vx / speed : 1, toY = speed ? vy / speed : 0;
    const bool isDrop = isSolid && isMoving && p->w > 1 && least * 2 < most;
    static const float sizes[] = {1.4f, 2.1f, 1.7f, 1.2f, 1.9f, 1.5f, 2.3f};
    const int nth = prim - g_PrimBuf; // not all the drops are the same
    const int shape = isDrop ? GRAIN_DROP + nth % (GRAIN_SHAPES - GRAIN_DROP)
                             : !isSolid;
    const float size =
        isDrop ? sizes[nth % LEN(sizes)] : isSolid ? 0.95f : 1.25f;
    const float stretch = isDrop ? 0.85f + SDL_min(speed * 0.22f, 1.1f)
                                 : 1 + SDL_min(speed * 0.15f, 0.8f);
    const float across = p->h * size, along = p->w * size * stretch;
    const float ahead = isDrop ? -0.3f * along : 0; // its head is the square
    const float middle[2] = {
        p->x0 + p->w * 0.5f + toX * ahead +
            (isMoving ? (moving->posX.val & 0xFFFF) / 65536.0f : 0),
        p->y0 + p->h * 0.5f + toY * ahead +
            (isMoving ? (moving->posY.val & 0xFFFF) / 65536.0f : 0)};
    const float light = 255 * (isDrop ? GRAIN_BASE : 1);
    Piece* piece = NewPiece(f, look);

    for (int i = 0; piece && i < 4; i++) {
        const float a = i & 1 ? along : -along, b = i >> 1 ? across : -across;

        piece->x[i] = middle[0] + toX * a - toY * b;
        piece->y[i] = middle[1] + toY * a + toX * b;
        piece->u[i] = (shape + (i & 1)) / (float)GRAIN_SHAPES;
        piece->v[i] = i >> 1;
        piece->tint[i][0] = p->r0 / light;
        piece->tint[i][1] = p->g0 / light;
        piece->tint[i][2] = p->b0 / light;
    }
    return piece;
}

bool EffectArt_AddTile(
    OT_TYPE* ot, const TILE* p, int blend, const Primitive* prim) {
    Frame* f = GetFrame();
    Figure* last = f->figureCount ? &f->figures[f->figureCount - 1] : NULL;
    const EffectView view = {.look = {.picture = grains}};
    int first, look;

    if (!grains || !EffectArt_IsReady() || p->w <= 0 || p->w > GRAIN_LIMIT ||
        p->h <= 0 || p->h > GRAIN_LIMIT || (prim->drawMode & DRAW_MENU)) {
        return false;
    }
    first = EffectArt_Begin();
    look = first >= 0 ? AddLook(f, &view, blend, LOOK_MIPS) : -1;
    if (look < 0 || !AddGrain(f, p, look, blend < 0, prim)) {
        return false;
    }
    // all of a burst go together if nothing else came in between
    if (last && getaddr(ot) == (u_long)&last->packet &&
        last->first + last->count == first &&
        f->looks[f->pieces[last->first].look].quad.picture == grains) {
        last->count++;
        return true;
    }
    f->pillarAt = NULL;
    CommitFigure(f, ot, NULL, first);
    return true;
}

bool EffectArt_AddSprite(
    OT_TYPE* ot, const SPRT* s, unsigned tpage, unsigned clut) {
    POLY_GT4 poly;
    const Cell* cell;
    int first;
    bool isAdded;

    if (!EffectArt_IsReady()) {
        return false;
    }
    setPolyGT4(&poly);
    setcode(&poly, getcode(&poly) | (getcode(s) & 3));
    setRGB0(&poly, s->r0, s->g0, s->b0);
    setRGB1(&poly, s->r0, s->g0, s->b0);
    setRGB2(&poly, s->r0, s->g0, s->b0);
    setRGB3(&poly, s->r0, s->g0, s->b0);
    setXYWH(&poly, s->x0, s->y0, s->w, s->h);
    setUVWH(&poly, s->u0, s->v0, s->w, s->h);
    poly.tpage = tpage;
    isSprite = true;
    cell = FindIcon(&poly, clut);
    cell = cell ? cell : FindCell(&poly, clut, false);
    first = cell ? EffectArt_Begin() : -1;
    isAdded = first >= 0 &&
              EffectArt_End(
                  ot, first,
                  AddCell(GetFrame(), &poly, cell, clut,
                          getcode(s) & 2 ? (tpage >> 5) & 3 : -1));
    isSprite = false;
    return isAdded;
}

// ---- for dialogart.c and the others that write

bool EffectArt_IsReady(void) {
    return ready && areCellsReady && SpriteArt_IsOn() &&
           g_GameState == Game_Play && !View3D_IsShowing();
}

bool EffectArt_IsReadyForScreens(void) {
    return ready && SpriteArt_IsOn() && !View3D_IsShowing() &&
           (g_GameState == Game_Title || g_GameState == Game_MainMenu ||
            g_GameState == Game_PrologueEnd || g_GameState == Game_GameOver);
}

bool EffectArt_HasRoom(int pieces) {
    const Frame* f = GetFrame();

    return f->figureCount + 2 <= MAX_FIGURES && f->lookCount + 2 <= MAX_LOOKS &&
           f->pieceCount + pieces <= MAX_PIECES;
}

int EffectArt_Begin(void) {
    Frame* f = GetFrame();

    return f->figureCount < MAX_FIGURES ? f->pieceCount : -1;
}

bool EffectArt_AddPicture(SDL_GPUTexture* picture, const float box[4],
                          const float uv[4], const float tint[3], float fade) {
    Frame* f = GetFrame();
    const EffectView view = {.look = {.picture = picture}};
    const int look = AddLook(f, &view, -1, LOOK_MIPS);

    return look >= 0 && AddBox(f, look, box, uv, tint, fade);
}

bool EffectArt_AddQuad(
    SDL_GPUTexture* picture, const float x[4], const float y[4],
    const float uv[4], const float tint[3], float fade) {
    const float box[4] = {x[0], y[0], x[3], y[3]};
    Frame* f = GetFrame();

    if (!EffectArt_AddPicture(picture, box, uv, tint, fade)) {
        return false;
    }
    memcpy(f->pieces[f->pieceCount - 1].x, x, 4 * sizeof(float));
    memcpy(f->pieces[f->pieceCount - 1].y, y, 4 * sizeof(float));
    return true;
}

OT_TYPE* EffectArt_End(OT_TYPE* ot, int first, bool isKept) {
    Frame* f = GetFrame();

    if (isKept && f->pieceCount > first) {
        f->pillarAt = NULL;
        CommitFigure(f, ot, NULL, first);
        return (OT_TYPE*)&f->figures[f->figureCount - 1].packet;
    }
    f->pieceCount = first;
    return NULL;
}

const POLY_GT4* EffectArt_GetOriginal(u32 word) {
    const Frame* f = &frames[(word >> 23) & 1];
    const int n = word & 0x7FFFFF;

    return n < f->figureCount ? f->figures[n].original : NULL;
}

void EffectArt_Init(SDL_GPUDevice* gpu) {
    device = gpu;
    isSkipped = getenv("SOTN_EFFECTS_SKIP") != NULL;
    hasMist = getenv("SOTN_EFFECTS_NO_MIST") == NULL;
    hasGrains = getenv("SOTN_EFFECTS_NO_GRAINS") == NULL;
    hasScreens = getenv("SOTN_EFFECTS_NO_SCREENS") == NULL;
}

void EffectArt_OnFrame(void) {
    static int frame;

    DialogArt_OnFrame();
    MapArt_OnFrame();
    if (++frame % 60 == 0) {
        SaveUses();
    }
    if (worker && SDL_GetAtomicInt(&areCellsRead)) {
        FinishCells();
    }
    if (areCellsReady) {
        UpdateStage();
    }
    if (ready || !device || !SpriteArt_IsOn()) {
        return;
    }
    ready = SpriteDraw_Init(device);
    if (!ready) {
        WARNF("effectart: cannot initialize GPU: %s", SDL_GetError());
        device = NULL;
        return;
    }
    Psyz_GpuRegisterCommandHandler(EFFECTART_OPCODE, OnCommand, NULL);
    Psyz_OnVramWrite(OnVramWrite);
    Psyz_OnVramMove(VramCopy_OnMove);
    StartCells();
    if (getenv("SOTN_SPRITES_WAIT")) {
        FinishCells();
    }
}

void EffectArt_Destroy(void) {
    SaveUses();
    Psyz_GpuRegisterCommandHandler(EFFECTART_OPCODE, NULL, NULL);
    Psyz_OnVramWrite(NULL);
    Psyz_OnVramMove(NULL);
    if (ready) {
        FreeCells();
    }
    ready = false;
    device = NULL;
}
