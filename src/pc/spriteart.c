// SPDX-License-Identifier: AGPL-3.0-or-later
// Optional art for the Alucard body and its three afterimages, and for the
// enemies and the other shapes of Alucard, which are after it.
//
// art/sprites/alucard/sprites.json, or the folder named by SOTN_SPRITES:
// {"version":1,"sprites":{"18":{"anchor":[12,6],"scale":[6,6],
//    "frames":["idle.png","idle-next.png"],"filter":"linear"}}}
//
// Keys are drawing numbers in decimal. The anchor is the position in the PNG
// of the original sprite's top-left corner before any flip or transform.
// Scale is image pixels per game pixel, separately for X and Y. Frames share
// this anchor and scale. The frames of a drawing lead to the drawing that
// follows it, one per game tick. An animation that holds the pose for more or
// less time, up to twice as long, spreads them over it; a longer rest plays
// them as they are and keeps the last. One that goes backwards, from a drawing
// to the one before it, plays the frames of the latter in reverse. Linear is
// the default filter; "pixel" selects nearest. "psx":true is for the lab
// exporter: alpha 128 carries the PS1 STP bit, 255 is solid and 0 is empty.
//
// Next to idle.png there can be an idle.cape.png, made by
// tools/port/sprite_mask.py: red says how much of the point is the lining of
// the cape and green how much is its outside. They take the colors that the
// game has for those, which change with the cape and with time. The painting
// keeps its own if there is none.
//
// When the body dies or breaks out of stone, the game takes points away from
// its own copy of the sprite. The painting loses the same ones.
//
// Pictures are stored at the size in which the game draws them, or smaller
// when they do not all fit in TEXTURE_BUDGET.
//
// Any other folder of art/sprites, or of the one named by SOTN_SPRITES_ROOT, is
// of whatever a sprite bank has. Its sprites.json has more:
// {"version":2,"banks":["no3:7","np3:7"],"palette":723,"palettes":[723,724],
//  "colors":{"0":[0,2048,33, ... 16 of them]},"ramps":[[3,4,5,6]],
//  "required":["1","2"],
//  "sprites":{"1":{"anchor":[272,400],"scale":[16,16],"frames":["1.png"]}}}
//
// Banks are the overlay and the number that comes in animSet, or "dra" for the
// ones that every stage has. "weapon45:1" is the first bank of that weapon
// program, whichever hand holds it: its palettes count from the first one of
// the hand, and it is always kept in memory. Keys are poses of the bank, with a
// "+" for the pieces that the game puts in front of the others. All the pieces
// of a pose are one painting, and the anchor is the point of the entity in it.
// "ric:16" to "ric:19" are the ones that Richter brings when he is the player,
// also in the prologue, and "maria:16" to "maria:22" the ones of Maria. The
// game keeps them where Alucard has his weapons.
// "servant3:20" is the bank of the familiar of the program tt_003, in any stage
// and only while Alucard has that one with him.
// "sat15:060F43C4" is a bank of the disc of the Saturn, with its address in
// that stage; the others are "sat16", "rsat15" and "rsat16". The points are the
// ones of that console, and so are the colors and the offsets of the palettes.
// Neither "palette" nor "palettes" is needed: the map takes whatever colors
// there are. A painting without a map is only for the colors of "0", if given.
// "mirror" is for a painting that faces the other way. Nothing of it is shown
// until all that is required is there. Only what the stage needs is kept in
// memory.
//
// Next to 1.png there can be an 1.map.png, with a number in every point: 16
// times the offset of the palette of that piece, plus the color, or 255 for
// nothing. "palette" is the one that the painting was made for, "colors" what
// the disk has in it and in the ones after it, "palettes" all that the entity
// can take, as they are in it. With another palette, or one that changes,
// the painting takes from the map what changed in each point. "ramps" are lists
// of numbers of the map, from the darkest to the lightest, that are the same
// thing. A drawing with other palettes than the rest of its bank can have any
// of these four for itself. When the game makes the sprite transparent, the
// painting is so only where its color has the STP bit. With "psx" the colors
// come from the map and the palette alone.
//
// "light" is for what has no painting, only the map, with the colors that the
// palette has at that moment. "regions" is a map as the others, but the number
// is only the color: the palette is the one of the piece, plus "row". With
// "ramp" the map has 16 times the number of a color, and what is between two
// numbers is between two colors. The bigger the map, the better.
//
// With "primitive":[0,0,64,64] the character is not of an entity but of a
// primitive that shows that part of the pictures of the weapon, left, top,
// width and height as the left hand has them. Its only drawing is "0".
//
// Some enemies jump or die as a primitive that shows a piece of the VRAM, all of
// it or in strips. "textures":[{"sprite":"17","page":18,"uv":[0,56,32,56],
// "at":[-15,-17],"row":0}] says which drawing is of that piece (left, top,
// width and height), where its corner is from the point of the entity, and how
// many palettes after the one of the entity it has. The spells of the shields
// are primitives too, so the character of a weapon can have them: the piece is
// then as the left hand has it, and the palettes count from the first one of
// the hand. In white it is only its outline, whatever its palettes. A piece that
// the game has lying in the VRAM is painted lying too. Of these, some can be
// "light".
//
// "sheet":84 is for what the bank of a stage shows with other pictures: the
// same poses, from the page that unk5A says. True Olrox is 0x50, and the bones
// that he leaves 0x54. A bank can have one of these besides the one without it,
// which is for all the others.
//
// A bank of Richter can have more. With a sprite in each pose, "38+" is what
// goes over him while he has the whip out: its handle. "ring":[26.5,-6] is then
// where the whip comes out of it, from the point of the entity, when he looks
// right, and "way" where to, in degrees from the right to below as it looks.
// The arm that he turns the whip with has both too. "rope" is for the whip, of 15 entities in a row that the game draws
// with the same sprite, 30, and the ball at the end, 31. It is a list with two
// drawings like the ones of "sprites", and they go in the place of those: the
// rope, that lies from left to right and here takes the curve of the 15, and
// what is at the end of it, that looks right. "ring" is there where the rope
// ends. Both are as wide as they look: the points of the game are not square.
//
// SOTN_SPRITES_USES=a.txt counts in what poses, palettes and so on each thing
// was drawn, new or old.
#include "spriteart.h"
#include <SDL3/SDL.h>
#include <psyz/gpu.h>
#include <psyz/video.h>
#include <stdlib.h>
#include <string.h>
#include <weapon.h>
#include "art_json.h"
#include "art_texture.h"
#include "effectart.h"
#include "exclusivos/exclusivos.h"
#include "pc.h"
#define SPRITEART_DRAW_IMPLEMENTATION
#include "spriteart_draw.h"

#define SHAPES_ROOT "art/sprites"
#define DEFAULT_FOLDER SHAPES_ROOT "/alucard"
#define DRAWING_COUNT 218
#define ACTOR_COUNT (E_AFTERIMAGE_3 + 1)
#define TRAIL_COUNT 6 // MaxAfterImages
#define PIECE_COLUMNS 6
#define PIECE_COUNT 36 // of the statue, in EntityPlayerDissolves
#define DOUBLE ACTOR_COUNT // the Doppelganger, and what he leaves behind
#define DRAWN_COUNT (DOUBLE + 4)
#define DOUBLE_DRAW 8 // the g_PlayerDraw of the first one
#define QUAD_COUNT (DRAWN_COUNT + 2 * PIECE_COUNT)
#define STONE_FIRST 0xA6
#define STONE_LAST 0xA8
#define MAX_SCALE 6 // more than that does not show
#define MAX_READERS 4
#define TEXTURE_BUDGET (256u << 20)
#define MANIFEST_LIMIT (1u << 20)
#define MAX_FRAMES 1024
#define MAX_DIMENSION 4096
#define MAX_COLUMNS 256 // of the game, in the painting of a body
#define PAL_MIST 0x10F
#define PAL_DOUBLE 0x200 // and the one with a red outline
#define PAL_DOUBLE_MIST 0x20D
#define PAL_DOUBLE_WAVES 0x20F // of him too, as he becomes mist
#define TURNED (ENTITY_SCALEX | ENTITY_SCALEY | ENTITY_ROTATE)

// What a painting has at the bottom, from its corner and in points of the
// game: where a body stands.
typedef struct {
    float top, bottom;   // of all of it
    float feet[2][2];    // from and to, the one to the left first
    int footCount;       // zero if it has nothing
} Stance;

typedef struct {
    char* name;
    float scale[2];
    bool sharp, psx;
    int w, h, storedW, storedH;
    Stance stance;
    bool hasCape;
    SDL_GPUTexture *texture, *cape;
} Picture;

typedef struct {
    Picture** pictures; // many drawings can share one
    unsigned count;
    float anchor[2], scale[2];
    bool sharp, psx;
} Drawing;

// The pose of a drawing in the animation that shows it
typedef struct {
    unsigned id;    // one plus its number, or zero if there is no body drawing
    unsigned next;  // the same for the pose that comes after it
    unsigned ticks; // that it lasts, or zero if not known
    int shift[2];   // from the corner of its sprite to the one of the next
    bool back;      // the animation came here from the drawing that follows
} Step;

typedef struct {
    Step step;
    u32 entered;
} SpriteAge;

// How the feet of the player go where the floor is. From his point.
typedef struct {
    SpriteBend bend;
    unsigned pose; // one plus it, or zero if this is not known
} Posture;

typedef struct {
    Step step;
    unsigned age, pose;
    bool isNew;
    Posture posture;
} Trail;

// a sprite of the VRAM that the game has the copy of
typedef struct {
    unsigned id; // one plus the number of the drawing, or zero
    enum { COPY_WHOLE, COPY_ERASED, COPY_UNKNOWN } state;
    SpriteDrawErased erased;
} Copy;

typedef struct {
    O_TAG;
    u_long code;
} Packet;

extern u16 D_800DB1F4[];             // first CLUT is the normal Alucard body
extern AnimationFrame* D_800B01B8[]; // the animations of Alucard
extern AnimationFrame* D_800B0594[]; // pieces that many of them share

static SDL_GPUDevice* device;
static SDL_Thread* worker;
static SDL_AtomicInt stopReading, state, nextPicture;
static bool enabled, gpuReady, trace, announce;
static unsigned loaded, refused;
static int storedScale;
static char manifest[1024], problem[200];
static Drawing drawings[DRAWING_COUNT];
static Picture** pictures;
static unsigned pictureCount;
static SpriteAge ages[DRAWN_COUNT];
static u32 lastTick;
static unsigned shapesFrame; // as SpriteArt_OnFrame counts
static Trail trails[TRAIL_COUNT];
static int trailShown[ACTOR_COUNT];
static float floorTicks; // of the game, since the frame before
static float standing; // how long he has been on the floor: 1 is for good
static Posture posture;
static float bodyCorner[2]; // of the sprite of Alucard, from his point
static Copy copies[SPRITEART_DOUBLE_STATUE + 1];
static Packet packets[2][QUAD_COUNT];
static SpriteDrawQuad quads[2][QUAD_COUNT];
static const POLY_GT4* originals[2][QUAD_COUNT];

enum { STATE_NOTHING, STATE_READING, STATE_READY, STATE_FAILED };

// everything but the body of Alucard, at the end of this file
static bool HasShapes(void);
static void UpdateShapes(void);
static void ObserveShapes(void);
static void DestroyShapes(void);
static void ForgetWhole(void);
static void Retire(SDL_GPUTexture** texture);
static void KeepWholeErased(int which, const void* copy);
static const EffectView* ViewShapes(unsigned page, unsigned clut);

static void ReleaseAll(void) {
    for (unsigned i = 0; i < DRAWING_COUNT; i++) {
        free(drawings[i].pictures);
    }
    memset(drawings, 0, sizeof(drawings));
    for (unsigned i = 0; i < pictureCount; i++) {
        SDL_ReleaseGPUTexture(device, pictures[i]->texture);
        SDL_ReleaseGPUTexture(device, pictures[i]->cape);
        free(pictures[i]->name);
        free(pictures[i]);
    }
    free(pictures);
    pictures = NULL;
    pictureCount = loaded = refused = 0;
}

static bool ReadPair(const Json* value, float pair[2], double min, double max) {
    const Json* x = value ? value->first : NULL;
    const Json* y = x ? x->next : NULL;

    if (!value || value->kind != JSON_ARRAY || !y || y->next ||
        x->kind != JSON_NUMBER || y->kind != JSON_NUMBER || x->number < min ||
        x->number > max || y->number < min || y->number > max) {
        return false;
    }
    pair[0] = x->number;
    pair[1] = y->number;
    return true;
}

static bool RelativePng(const char* name) {
    const char* sep;
    size_t len = strlen(name);

    if (len < 5 || SDL_strcasecmp(name + len - 4, ".png") ||
        strchr(name, ':') || strchr(name, '\\')) {
        return false;
    }
    while ((sep = strchr(name, '/'))) {
        len = sep - name;
        if (!len || (len == 1 && name[0] == '.') ||
            (len == 2 && name[0] == '.' && name[1] == '.')) {
            return false;
        }
        name = sep + 1;
    }
    return true;
}

static bool GetPath(char path[1024], const char* name, const char* suffix) {
    const int folder = strrchr(manifest, '/') - manifest + 1;
    const int stem = strlen(name) - 4; // without .png
    const int n = snprintf(
        path, 1024, "%.*s%.*s%s", folder, manifest, stem, name, suffix);

    return n > 0 && n < 1024;
}

// the size is at a fixed place in the header
static bool GetPngSize(const char* path, int* w, int* h) {
    u8 head[24];
    SDL_IOStream* file = SDL_IOFromFile(path, "rb");
    const bool complete =
        file && SDL_ReadIO(file, head, sizeof(head)) == sizeof(head);

    if (file) {
        SDL_CloseIO(file);
    }
    if (!complete || memcmp(head, "\x89PNG\r\n\x1a\n", 8)) {
        return false;
    }
    *w = head[16] << 24 | head[17] << 16 | head[18] << 8 | head[19];
    *h = head[20] << 24 | head[21] << 16 | head[22] << 8 | head[23];
    return *w > 0 && *h > 0 && *w <= MAX_DIMENSION && *h <= MAX_DIMENSION;
}

static Picture* AddPicture(const char* name, const Drawing* drawing) {
    Picture* p;
    Picture** list;
    SDL_PathInfo info;
    char path[1024];

    for (unsigned i = 0; i < pictureCount; i++) {
        p = pictures[i];
        if (!strcmp(p->name, name) && p->sharp == drawing->sharp &&
            p->psx == drawing->psx && p->scale[0] == drawing->scale[0] &&
            p->scale[1] == drawing->scale[1]) {
            return p;
        }
    }
    p = calloc(1, sizeof(*p));
    list = realloc(pictures, (pictureCount + 1) * sizeof(*pictures));
    if (list) {
        pictures = list;
    }
    if (!p || !list || !(p->name = strdup(name)) ||
        !GetPath(path, name, ".png") || !GetPngSize(path, &p->w, &p->h)) {
        WARNF("spriteart: cannot read '%s'", name);
        if (p) {
            free(p->name);
        }
        free(p);
        return NULL;
    }
    p->scale[0] = drawing->scale[0];
    p->scale[1] = drawing->scale[1];
    p->sharp = drawing->sharp;
    p->psx = drawing->psx;
    p->hasCape = !p->psx && GetPath(path, name, ".cape.png") &&
                 SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
    pictures[pictureCount++] = p;
    return p;
}

static bool AddDrawing(Drawing* drawing, const Json* value) {
    const Json* frames = ArtJson_Get(value, "frames");
    const Json* filter = ArtJson_Get(value, "filter");
    const Json* psx = ArtJson_Get(value, "psx");
    const Json* png;
    Drawing d = {0};
    unsigned count = 0;

    if (!frames || frames->kind != JSON_ARRAY || !frames->first ||
        !ReadPair(ArtJson_Get(value, "anchor"), d.anchor, -4096, 4096) ||
        !ReadPair(ArtJson_Get(value, "scale"), d.scale, 0.0625, 4096)) {
        return false;
    }
    if (filter &&
        (filter->kind != JSON_TEXT ||
         (strcmp(filter->text, "pixel") && strcmp(filter->text, "linear")))) {
        return false;
    }
    d.psx = psx && psx->kind == JSON_TRUE;
    d.sharp = d.psx || (filter && !strcmp(filter->text, "pixel"));
    for (png = frames->first; png; png = png->next) {
        if (++count > MAX_FRAMES || png->kind != JSON_TEXT ||
            !RelativePng(png->text)) {
            return false;
        }
    }
    if (!(d.pictures = calloc(count, sizeof(*d.pictures)))) {
        return false;
    }
    for (png = frames->first; png; png = png->next) {
        if (!(d.pictures[d.count++] = AddPicture(png->text, &d))) {
            free(d.pictures);
            return false;
        }
    }
    *drawing = d;
    return true;
}

// How many bytes everything takes with so many points per game pixel. The
// ones that must stay sharp keep the size that they have.
static size_t SetStoredScale(int scale) {
    size_t bytes = 0;

    for (unsigned i = 0; i < pictureCount; i++) {
        Picture* p = pictures[i];

        p->storedW = p->w;
        p->storedH = p->h;
        if (!p->sharp) {
            p->storedW = SDL_lroundf(p->w / p->scale[0] * scale);
            p->storedH = SDL_lroundf(p->h / p->scale[1] * scale);
            p->storedW = SDL_clamp(p->storedW, 1, p->w);
            p->storedH = SDL_clamp(p->storedH, 1, p->h);
        }
        bytes += (size_t)p->storedW * p->storedH * (p->hasCape ? 6 : 4);
    }
    return bytes;
}

// Every point becomes the average of the ones that it covers.
static void ShrinkRow(const u8* from, int w, float* to, int toW, int channels) {
    const float step = (float)w / toW;

    for (int x = 0; x < toW; x++) {
        const float start = x * step, end = SDL_min(start + step, w);

        for (int c = 0; c < channels; c++) {
            to[x * channels + c] = 0;
        }
        for (int i = start; i < end; i++) {
            const float part = SDL_min(end, i + 1) - SDL_max(start, i);

            for (int c = 0; c < channels; c++) {
                to[x * channels + c] += from[i * channels + c] * part / step;
            }
        }
    }
}

static u8* Shrink(
    const u8* from, int w, int h, int toW, int toH, int channels) {
    const int n = toW * channels;
    const float step = (float)h / toH;
    u8* to = malloc((size_t)n * toH);
    float* row = malloc(n * sizeof(float) * 2);
    float* sum = row + n;
    int done = -1;

    if (!to || !row) {
        free(to);
        free(row);
        return NULL;
    }
    for (int y = 0; y < toH; y++) {
        const float start = y * step, end = SDL_min(start + step, h);

        memset(sum, 0, n * sizeof(float));
        for (int i = start; i < end; i++) {
            const float part = SDL_min(end, i + 1) - SDL_max(start, i);

            if (i != done) {
                ShrinkRow(
                    from + (size_t)i * w * channels, w, row, toW, channels);
                done = i;
            }
            for (int x = 0; x < n; x++) {
                sum[x] += row[x] * part / step;
            }
        }
        for (int x = 0; x < n; x++) {
            to[y * n + x] = SDL_min(sum[x] + 0.5f, 255.0f);
        }
    }
    free(row);
    return to;
}

static SDL_GPUTexture* Upload(const u8* from, const Picture* p,
                              SDL_GPUTextureFormat format, int channels) {
    u8* small = Shrink(from, p->w, p->h, p->storedW, p->storedH, channels);
    SDL_GPUTexture* texture =
        small ? Art_CreateTexture(device, format, p->storedW, p->storedH, false,
                                  small, p->storedW * p->storedH * channels)
              : NULL;

    free(small);
    return texture;
}

#define FOOT_HEIGHT 4 // from the lowest point
#define GROUND 24     // from the point of the player
#define ANKLE 4       // from the ground
#define FOOT_WIDTH 12
#define POINT_WIDTH 1.25f // how wide a point of the game looks, by its height
#define LOW_HAND 8 // from the point of the player

// premultiplied or not, w by h
static void ReadStance(Stance* s, const u8* rgba, int w, int h,
                       const float scale[2]) {
    const int columns = SDL_min(w / scale[0], MAX_COLUMNS);
    const int step = SDL_max(scale[0] / 4, 1);
    int bottom[MAX_COLUMNS], lowest = 0, top = h, from = -1, to = -1;

    *s = (Stance){0};
    for (int i = 0; i < columns; i++) {
        bottom[i] = 0;
        for (int x = i * scale[0]; x < (int)((i + 1) * scale[0]); x += step) {
            const u8* alpha = rgba + x * 4 + 3;
            int y = h;

            while (y > bottom[i] && alpha[(size_t)(y - 1) * w * 4] < 128) {
                y--;
            }
            bottom[i] = SDL_max(bottom[i], y);
            y = 0;
            while (y < top && alpha[(size_t)y * w * 4] < 128) {
                y++;
            }
            top = SDL_min(top, y);
        }
        lowest = SDL_max(lowest, bottom[i]);
    }
    for (int i = 0; i <= columns; i++) {
        const bool isLow =
            i < columns && bottom[i] >= lowest - FOOT_HEIGHT * scale[1];

        if (isLow) {
            from = from < 0 ? i : from;
            to = i + 1;
        } else if (from >= 0 && (i == columns || i - to >= 2)) {
            // the first one and the last one, if they are more than a corner
            if (to - from > 1) {
                const int foot = SDL_min(s->footCount, 1);

                s->feet[foot][0] = from;
                s->feet[foot][1] = to;
                s->footCount = foot + 1;
            }
            from = -1;
        }
    }
    s->top = top / scale[1];
    s->bottom = lowest / scale[1];
}

static void LoadPicture(Picture* p) {
    SDL_Surface *image, *cape = NULL;
    char path[1024];

    GetPath(path, p->name, ".png");
    image = Art_ReadPicture(path, !p->psx);
    if (!image || image->w != p->w || image->h != p->h) {
        WARNF("spriteart: cannot read '%s': %s", path, SDL_GetError());
        SDL_DestroySurface(image);
        return;
    }
    ReadStance(&p->stance, image->pixels, p->w, p->h, p->scale);
    if (p->hasCape) {
        GetPath(path, p->name, ".cape.png");
        cape = Art_ReadPicture(path, false);
        if (cape && cape->w == p->w && cape->h == p->h) {
            const u8* color = image->pixels;
            const u8* part = cape->pixels;
            u8* packed = cape->pixels;

            for (int i = 0; i < p->w * p->h; i++) {
                packed[i * 2] = part[i * 4] * color[i * 4 + 3] / 255;
                packed[i * 2 + 1] = part[i * 4 + 1] * color[i * 4 + 3] / 255;
            }
            p->cape = Upload(packed, p, SDL_GPU_TEXTUREFORMAT_R8G8_UNORM, 2);
        } else {
            WARNF("spriteart: '%s' does not go with its painting", path);
        }
        SDL_DestroySurface(cape);
    }
    p->texture =
        Upload(image->pixels, p, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 4);
    SDL_DestroySurface(image);
}

static int SDLCALL LoadPictures(void* ignored) {
    int i;

    (void)ignored;
    while (!SDL_GetAtomicInt(&stopReading) &&
           (i = SDL_AddAtomicInt(&nextPicture, 1)) < (int)pictureCount) {
        LoadPicture(pictures[i]);
    }
    return 0;
}

static void ReadManifest(void) {
    const Json *table, *entry;
    Json* root = NULL;
    SDL_PathInfo info;
    char *text, *end;
    unsigned long id;

    if (SDL_GetPathInfo(manifest, &info) && info.type == SDL_PATHTYPE_FILE &&
        info.size <= MANIFEST_LIMIT && (text = SDL_LoadFile(manifest, NULL))) {
        root = ArtJson_Parse(text);
        SDL_free(text);
    }
    table = ArtJson_Get(root, "sprites");
    if (ArtJson_Number(root, "version", 0) != 1 || !table ||
        table->kind != JSON_OBJECT) {
        snprintf(problem, sizeof(problem), "sprites.json is not valid");
        table = NULL;
    }
    for (entry = table ? table->first : NULL;
         entry && !SDL_GetAtomicInt(&stopReading); entry = entry->next) {
        if (entry->key[0] < '0' || entry->key[0] > '9') {
            continue;
        }
        id = strtoul(entry->key, &end, 10);
        if (*end || id >= DRAWING_COUNT || drawings[id].count) {
            continue;
        }
        if (AddDrawing(&drawings[id], entry)) {
            loaded++;
        } else {
            WARNF("spriteart: drawing %lu is invalid", id);
            refused++;
        }
    }
    ArtJson_Free(root);
}

static int SDLCALL ReadDrawings(void* ignored) {
    SDL_Thread* helpers[MAX_READERS - 1] = {0};
    const int readers =
        SDL_clamp(SDL_GetNumLogicalCPUCores() / 2, 1, MAX_READERS);
    const Uint64 start = SDL_GetTicks();
    size_t bytes = 0;
    int i;

    (void)ignored;
    problem[0] = '\0';
    ReadManifest();
    storedScale = SDL_clamp(Psyz_VideoGetInternalResolution(), 1, MAX_SCALE);
    while ((bytes = SetStoredScale(storedScale)) > TEXTURE_BUDGET &&
           storedScale > 1) {
        storedScale--;
    }
    if (bytes > TEXTURE_BUDGET) {
        snprintf(problem, sizeof(problem), "the drawings do not fit in memory");
        loaded = 0;
    } else {
        SDL_SetAtomicInt(&nextPicture, 0);
        for (i = 0; i < readers - 1; i++) {
            helpers[i] = SDL_CreateThread(LoadPictures, "sprite art", NULL);
        }
        LoadPictures(NULL);
        for (i = 0; i < readers - 1; i++) {
            SDL_WaitThread(helpers[i], NULL);
        }
        // a drawing with an instant missing stays with the original sprite
        for (i = 0; i < DRAWING_COUNT; i++) {
            for (unsigned j = 0; j < drawings[i].count; j++) {
                if (!drawings[i].pictures[j]->texture) {
                    WARNF("spriteart: drawing %d is not complete", i);
                    drawings[i].count = 0;
                    loaded--;
                    refused++;
                }
            }
        }
    }
    if (!loaded && !problem[0]) {
        snprintf(problem, sizeof(problem), "no drawing could be read");
    }
    INFOF("spriteart: %u drawings, %u refused, %u pictures at %dx, %zu bytes "
          "of textures, %u ms",
          loaded, refused, pictureCount, storedScale, bytes,
          (unsigned)(SDL_GetTicks() - start));
    SDL_SetAtomicInt(&state, loaded ? STATE_READY : STATE_FAILED);
    return 0;
}

static int OnCommand(const u_long* words, int available, void* ignored) {
    const unsigned index = words[0] & 0xFF;
    const unsigned buffer = (words[0] >> 8) & 1;

    (void)ignored;
    if (available < 1 || index >= QUAD_COUNT) {
        return 0;
    }
    SpriteDraw_Submit(&quads[buffer][index]);
    return 1;
}

static void Finish(void) {
    if (worker) {
        SDL_WaitThread(worker, NULL);
        worker = NULL;
    }
}

static void StartLoading(void) {
    const char* folder = getenv("SOTN_SPRITES");
    const char* root = getenv("SOTN_SPRITES_ROOT");
    char inRoot[1024];
    SDL_PathInfo info;
    int written;

    SDL_SetAtomicInt(&state, STATE_FAILED); // until it is not

    // The default off path never looks at the filesystem.
    if (!folder || !*folder) {
        folder = DEFAULT_FOLDER;
        if (root && *root) {
            snprintf(inRoot, sizeof(inRoot), "%s/alucard", root);
            folder = inRoot;
        }
    }
    written = snprintf(manifest, sizeof(manifest), "%s/sprites.json", folder);
    if (!device || written < 0 || written >= (int)sizeof(manifest) ||
        !SDL_GetPathInfo(manifest, &info) || info.type != SDL_PATHTYPE_FILE) {
        snprintf(problem, sizeof(problem), "%.150s/sprites.json is missing", folder);
        return;
    }
    if (!gpuReady) {
        gpuReady = SpriteDraw_Init(device);
        if (!gpuReady) {
            WARNF("spriteart: cannot initialize GPU: %s", SDL_GetError());
            snprintf(problem, sizeof(problem), "the GPU refused the pipeline");
            return;
        }
        Psyz_GpuRegisterCommandHandler(SPRITEART_OPCODE, OnCommand, NULL);
    }
    Finish();
    ReleaseAll(); // what is left of an attempt that failed
    SDL_SetAtomicInt(&state, STATE_READING);
    worker = SDL_CreateThread(ReadDrawings, "sprite art", NULL);
    if (!worker) {
        SDL_SetAtomicInt(&state, STATE_FAILED);
        snprintf(problem, sizeof(problem), "the reader did not start");
        return;
    }
    if (getenv("SOTN_SPRITES_WAIT")) {
        Finish();
    }
}

static void Announce(void) {
    static char text[260];

    if (SDL_GetAtomicInt(&state) == STATE_READING) {
        DebugMenu_Notify("Reading the new characters...");
        return;
    }
    announce = false;
    if (SDL_GetAtomicInt(&state) != STATE_READY && HasShapes()) {
        snprintf(text, sizeof(text),
                 "New characters, except Alucard: %s (F10 goes back)", problem);
        WARNF("spriteart: %s", text);
    } else if (SDL_GetAtomicInt(&state) != STATE_READY) {
        enabled = false;
        snprintf(text, sizeof(text), "No new characters: %s", problem);
        WARNF("spriteart: %s", text);
    } else if (refused) {
        snprintf(text, sizeof(text),
                 "New characters, except %u bad drawings (F10 goes back)",
                 refused);
    } else {
        snprintf(text, sizeof(text), "New characters (F10 goes back)");
    }
    DebugMenu_Notify(text);
}

void SpriteArt_Init(SDL_GPUDevice* gpu) {
    const char* folder = getenv("SOTN_SPRITES");
    const char* root = getenv("SOTN_SPRITES_ROOT");

    device = gpu;
    trace = getenv("SOTN_SPRITES_TRACE") != NULL;
    // the internal resolution is not known yet: OnFrame starts the reading
    enabled = (folder && *folder) || (root && *root);
}

void SpriteArt_Destroy(void) {
    DestroyShapes();
    if (!gpuReady) {
        SpriteDraw_Destroy();
        device = NULL;
        return;
    }
    SDL_SetAtomicInt(&stopReading, 1);
    Finish();
    Psyz_GpuRegisterCommandHandler(SPRITEART_OPCODE, NULL, NULL);
    ReleaseAll();
    SpriteDraw_Destroy();
    SDL_SetAtomicInt(&stopReading, 0);
    SDL_SetAtomicInt(&state, STATE_NOTHING);
    enabled = gpuReady = false;
    device = NULL;
}

bool SpriteArt_IsOn(void) { return enabled; }

void SpriteArt_Toggle(void) {
    if (enabled) {
        enabled = announce = false;
        DebugMenu_Notify("Original characters");
        return;
    }
    enabled = announce = true;
    if (SDL_GetAtomicInt(&state) != STATE_READING &&
        SDL_GetAtomicInt(&state) != STATE_READY) {
        StartLoading();
    }
    Announce();
}

void SpriteArt_OnFrame(void) {
    int now;

    if (enabled && SDL_GetAtomicInt(&state) == STATE_NOTHING) {
        StartLoading();
    }
    UpdateShapes();
    now = SDL_GetAtomicInt(&state);
    if (enabled && now != STATE_READING &&
        (announce || (now != STATE_READY && !HasShapes()))) {
        Announce();
    }
}

static unsigned GetId(s16* const* poses, unsigned pose) {
    static unsigned poseCount;

    // The DRA table starts and ends with NULL.
    if (!poseCount) {
        for (poseCount = 1; poses[poseCount]; poseCount++) {
        }
    }
    return pose && pose < poseCount && (poses[pose][0] & 0x8000)
               ? (poses[pose][0] & 0x7FFF) + 1
               : 0;
}

// Entry of an animation, counted with the shared pieces opened as
// PlayAnimation does it, or NULL if the animation ends before it. A duration
// of 0 loops, 0xFFFF stops, 0xFFFE goes to another animation and 0xFFFD brings
// in a shared piece.
static const AnimationFrame* GetEntry(unsigned anim, unsigned index) {
    const AnimationFrame* f;
    unsigned n = 0;

    for (f = D_800B01B8[anim];; f++) {
        if (f->duration == 0xFFFD) {
            const AnimationFrame* shared = D_800B0594[f->pose & 0xFF];

            for (; shared->duration != 0xFFFF; shared++) {
                if (n++ == index) {
                    return shared;
                }
            }
        } else if (n++ == index) {
            return f;
        } else if (!f->duration || f->duration >= 0xFFFE) {
            return NULL;
        }
    }
}

// where the corner of the sprite of a pose is, from the point of the player
static void GetCorner(s16* const* poses, unsigned pose, int corner[2]) {
    const s16* frame = poses[pose];
    const u8* sprite = ((u8**)SPRITESHEET_PTR)[frame[0] & 0x7FFF];

    corner[0] = frame[1] + sprite[2];
    corner[1] = frame[2] + sprite[3];
}

// How long the body keeps the drawing of its pose, which may take several
// entries in a row, and what comes after it. The step stays as it was if the
// animation does not agree with what is on the screen.
static void ReadNext(s16* const* poses, Step* step) {
    unsigned anim = PLAYER.ext.player.anim;
    unsigned index = PLAYER.pose;
    const unsigned pose = PLAYER.animCurFrame & 0x7FFF;
    const AnimationFrame* now = GetEntry(anim, index);
    const AnimationFrame* next = now;
    unsigned ticks = 0;
    int here[2], there[2];

    if (!now || !now->duration || now->duration >= 0xFFFD ||
        (now->pose & 0x1FF) != pose) {
        return;
    }
    // the limit is for an animation that never leaves the drawing
    do {
        ticks += next->duration;
        next = GetEntry(anim, ++index);
        if (next && !next->duration) {
            index = next->pose;
            next = GetEntry(anim, index);
        } else if (next && next->duration == 0xFFFF) {
            next = now;
        } else if (next && next->duration == 0xFFFE) {
            anim = next->pose & 0xFF;
            index = next->pose >> 8;
            next = GetEntry(anim, index);
        }
        if (!next) {
            return;
        }
    } while (next != now && ticks < 1000 &&
             GetId(poses, next->pose & 0x1FF) == step->id);
    // the timer goes on if the animation is changed in the middle of a pose
    if (!step->ticks) {
        step->ticks = ticks;
    }
    step->next = GetId(poses, next->pose & 0x1FF);
    if (step->next) {
        GetCorner(poses, pose, here);
        GetCorner(poses, next->pose & 0x1FF, there);
        step->shift[0] = there[0] - here[0];
        step->shift[1] = there[1] - here[1];
    }
}

// Who has just come to the floor takes some frames to stand on it as it is.
static void ObserveFloor(void) {
    static int isFlat = -1; // to compare
    const u32 ticks = g_GameTimer - lastTick;

    posture.pose = 0; // until he is drawn
    floorTicks = SDL_min(ticks, 4);
    if (isFlat < 0) {
        isFlat = getenv("SOTN_SPRITES_FLAT") != NULL;
    }
    if (isFlat || !(g_Player.vram_flag & TOUCHING_GROUND) ||
        (g_Player.status &
         (PLAYER_STATUS_TRANSFORM | PLAYER_STATUS_AXEARMOR))) {
        standing = 0;
    } else if (ticks) {
        standing = SDL_min(standing + 0.25f * SDL_min(ticks, 4), 1);
    }
}

// How far down the floor is there, from where the player has it: only as much
// as a slope can take it. False if there is a wall or a hole.
static bool GetFloor(float x, int* down, bool* isSlope) {
    const int reach = SDL_fabsf(x) + 3;
    const int atX = PLAYER.posX.i.hi + (int)SDL_floorf(x);
    const int atY = PLAYER.posY.i.hi + GROUND + 1;
    Collider col;

    for (int i = -reach; i <= reach; i++) {
        g_api.CheckCollision(atX, atY + i, &col, 0);
        if (col.effects & EFFECT_SOLID) {
            *down = i;
            *isSlope = (col.effects & EFFECT_UNK_8000) != 0;
            return i > -reach;
        }
    }
    return false;
}

// For both edges of a foot, from the floor under the player. They stay level
// where nothing says how they should be.
static void GetFloors(const float foot[2], int here, bool isOnSlope,
                      float down[2]) {
    int at[2];
    bool isSlope[2], isKnown[2];

    for (int i = 0; i < 2; i++) {
        isKnown[i] = GetFloor(foot[i] - i, &at[i], &isSlope[i]) &&
                     (isOnSlope || isSlope[i]);
        down[i] = isKnown[i] ? at[i] - here : 0;
    }
    if (isKnown[0] != isKnown[1]) {
        down[isKnown[0]] = down[!isKnown[0]];
    }
}

// What the legs of who stands on a slope can take, by their length
#define LEG_LONGER 1.15f
#define LEG_SHORTER 0.7f
#define FOOT_TURN 0.25f // of what the floor does: more would make it longer
#define FEET_CLOSER 0.5f // how near they can come, by how far they are
#define MOST_DROP 3      // points, of all of him

typedef struct {
    float edges[2], middle;
    float down, turn; // where the floor has it
    float length;     // of its leg, upright
} Foot;

static float GetLength(float x, float y) {
    x *= POINT_WIDTH; // as it looks
    return SDL_sqrtf(x * x + y * y);
}

// How far down the ankle of a leg of that length is, that far to the side
static float GetReach(float length, float x) {
    x *= POINT_WIDTH;
    return length > SDL_fabsf(x) ? SDL_sqrtf(length * length - x * x) : 0;
}

// Puts the feet nearer to each other, or as they are if near is 1. Says if the
// legs can take what the floor asks from them there.
static bool PlaceFeet(Foot* feet, int count, float near, float leg, int here,
                      bool isOnSlope) {
    bool isGood = true;

    for (int i = 0; i < count; i++) {
        Foot* f = &feet[i];
        const float move = f->middle * (near - 1);
        const float edges[2] = {f->edges[0] + move, f->edges[1] + move};
        float down[2], length;

        GetFloors(edges, here, isOnSlope, down);
        f->down = (down[0] + down[1]) / 2;
        f->turn = (down[1] - down[0]) / (edges[1] - edges[0]);
        length = GetLength(f->middle * near, leg + f->down);
        isGood &= length <= f->length * LEG_LONGER &&
                  length >= f->length * LEG_SHORTER;
    }
    return isGood;
}

static float GoTo(float now, float to, float step) {
    return SDL_clamp(to, now - step, now + step);
}

// The legs of the player go where the floor is, only in the picture: the game
// has him upright on one point of it. As on any stairs, he puts his feet nearer
// to each other, and bends the leg that is higher: the lower one is not much
// longer than it was. The body, not an arm or a coat, says where the feet are.
// left, top: of the picture, from the point of the player.
// hand: where he has the handle of the whip, or NULL.
static void SetPosture(const Stance* s, float left, float width, float top,
                       bool flip, unsigned pose, const float* hand) {
    static float near = 1, drop;
    SpriteBend* b = &posture.bend;
    // the feet of who is in the air are not to follow anything
    const float height = GROUND - top - s->top;
    const float crouch = SDL_clamp((42 - height) / 5, 0.0f, 1.0f);
    // a knee that is on the ground would lean as much as the slope
    const float strength =
        standing * (1 - 0.4f * crouch) *
        SDL_clamp((top + s->bottom - (GROUND - 10)) / 10, 0.0f, 1.0f);
    int count = s->footCount, here;
    Foot feet[2];
    float leg, nearest = FEET_CLOSER, to = 1, lack = 0, over = -GROUND;
    float far = 15; // from the feet, where nothing moves
    // the side of an arm that is as low as the feet, or none
    const int arm = hand && hand[1] > LOW_HAND ? (hand[0] > 0) != flip : -1;
    bool isOnSlope;

    posture = (Posture){.pose = pose + 1};
    if (!strength || !count || height <= 8 ||
        !GetFloor(0, &here, &isOnSlope)) {
        near = 1;
        drop = 0;
        return;
    }
    for (int i = 0; i < count; i++) {
        Foot* f = &feet[flip ? count - 1 - i : i];

        f->edges[0] = left + (flip ? width - s->feet[i][1] : s->feet[i][0]);
        f->edges[1] = left + (flip ? width - s->feet[i][0] : s->feet[i][1]);
    }
    if (count == 1 && feet[0].edges[1] - feet[0].edges[0] > FOOT_WIDTH * 1.5f) {
        // both of them, with a cape, a hand or a knee between them
        count = 2;
        far = height < 40 ? 8 : 15; // the arm of who crouches is that low
        feet[1].edges[1] = feet[0].edges[1];
        feet[1].edges[0] = feet[0].edges[1] - FOOT_WIDTH;
        feet[0].edges[1] = feet[0].edges[0] + FOOT_WIDTH;
    }
    b->ankle = GROUND - ANKLE;
    // the legs of who is crouching are short, and more of him has to give
    b->waist = GROUND - SDL_min(28, height * (0.53f + 0.22f * crouch));
    leg = b->ankle - b->waist;
    for (int i = 0; i < count; i++) {
        feet[i].middle = (feet[i].edges[0] + feet[i].edges[1]) / 2;
        feet[i].length = GetLength(feet[i].middle, leg);
    }
    if (count == 2) { // one does not go over the other
        nearest = SDL_max(
            nearest, 1 - (feet[1].edges[0] - feet[0].edges[1] - 1) /
                             (feet[1].middle - feet[0].middle));
        nearest = SDL_min(nearest, 1);
    }
    while (!PlaceFeet(feet, count, to, leg, here, isOnSlope) && to > nearest) {
        to = SDL_max(to - 1 / 16.0f, nearest);
    }
    near = SDL_max(GoTo(near, to, 0.1f * floorTicks), nearest);
    PlaceFeet(feet, count, 1 + (near - 1) * strength, leg, here, isOnSlope);
    if (!feet[0].down && !feet[0].turn && !feet[count - 1].down &&
        !feet[count - 1].turn && near == 1 && !drop) {
        return;
    }
    for (int i = 0; i < count; i++) {
        const float x = feet[i].middle * (1 + (near - 1) * strength);

        lack = SDL_max(lack, leg + feet[i].down -
                                 GetReach(feet[i].length * LEG_LONGER, x));
        over = SDL_max(over, GetReach(feet[i].length * LEG_SHORTER, x) - leg -
                                 feet[i].down);
    }
    // the more he goes down, the more the higher foot is inside of its step
    lack = SDL_clamp(SDL_min(lack, (lack - over) / 2), 0, MOST_DROP);
    drop = GoTo(drop, lack, 0.5f * floorTicks);
    b->drop = drop * strength;
    for (int i = 0; i < count; i++) {
        const Foot* f = &feet[i];
        const float between =
            (feet[0].edges[1] + feet[count - 1].edges[0]) / 2;
        const float side = f->middle * (near - 1) * strength;
        const float longest =
            GetReach(f->length * LEG_LONGER, f->middle + side) - leg;
        const float shortest =
            GetReach(f->length * LEG_SHORTER, f->middle + side) - leg;
        const float all = f->down * strength - b->drop;
        const float turn = FOOT_TURN * f->turn * strength;
        float at[4] = {f->edges[0] - far, f->edges[0] - 3, f->edges[1] + 3,
                       f->edges[1] + far};
        int from = 0, last = 4;

        if (count == 2 && i == 0) {
            last = 3;
            at[2] = SDL_max(SDL_min(f->edges[1], between - 3), f->middle);
        } else if (count == 2) {
            from = 1;
            at[1] = SDL_min(SDL_max(f->edges[0], between + 3), f->middle);
        }
        // Up, the arm would be thinner or take his head with it: there it is
        // only in front of the steps, and the foot goes less not to cut it.
        const bool hasArm = arm >= 0 && (count == 1 || arm == i);
        const bool isUp = hasArm && all < 0;
        const float down = SDL_clamp(
            all, isUp ? SDL_max(shortest, -0.25f * leg) : shortest, longest);

        if (hasArm && !isUp) {
            b->arm[0] = at[arm ? 1 : 2];
            b->arm[1] = at[arm ? 2 : 1];
        }
        for (int j = from; j < last; j++) {
            const int edge = SDL_clamp(j, 1, 2);
            // a cape far from the feet stays where it is
            const bool goes =
                edge == j || (hasArm && !isUp && arm == (j == 3));

            b->x[b->count] = at[j];
            b->side[b->count] = edge == j ? side : 0;
            b->down[b->count++] =
                goes ? down + turn * (at[edge] - f->middle) : 0;
        }
        if (trace) {
            printf("spriteart: leg pose=%u foot=%d x=%.1f side=%.1f floor=%.1f "
                   "down=%.1f drop=%.1f length=%.1f now=%.1f\n",
                   pose, i, f->middle, side, f->down, down, b->drop, f->length,
                   GetLength(f->middle + side, leg + down));
        }
    }
}

// The body is drawn before what it leaves behind, which stays as it was.
static void SetBend(SpriteBend* b, const Stance* s, int entity, unsigned pose,
                    float x, float y, float left, float width, float top,
                    bool flip, const float* hand) {
    const Posture* p = &posture;

    if (entity == PLAYER_CHARACTER) {
        SetPosture(s, left - x, width, top - y, flip, pose, hand);
        for (int i = 0; i < TRAIL_COUNT; i++) {
            if (!trails[i].posture.pose && trails[i].pose == pose) {
                trails[i].posture = posture;
            }
        }
    } else {
        p = &trails[trailShown[entity]].posture;
    }
    *b = p->pose == pose + 1 ? p->bend : (SpriteBend){0};
    for (int i = 0; i < b->count; i++) {
        b->x[i] += x;
    }
    b->arm[0] += x;
    b->arm[1] += x;
    b->waist += y;
    b->ankle += y;
}

// He has the same drawings as Alucard with the same numbers, in his own bank.
static bool HasDouble(void) {
    return g_StageId == STAGE_BO4 || g_StageId == STAGE_RBO5;
}

// Which one of the bodies that this knows an entity is, or -1
static int GetActor(int entity) {
    const Entity* e = &g_Entities[entity];
    const int n = e->unk5A - DOUBLE_DRAW;

    if (entity < ACTOR_COUNT) {
        return entity;
    }
    return HasDouble() && (u16)e->animSet == ANIMSET_OVL(1) && n >= 0 &&
                   n < DRAWN_COUNT - DOUBLE
               ? DOUBLE + n
               : -1;
}

static void ObserveActor(int actor, unsigned id) {
    // g_Timer counts presentations even in a menu. g_GameTimer only
    // advances on gameplay ticks, regardless of the display rate.
    if (id != ages[actor].step.id || (s32)(g_GameTimer - lastTick) < 0) {
        const bool back = id && ages[actor].step.id == id + 1;

        ages[actor] = (SpriteAge){
            .step = {.id = id, .back = back}, .entered = g_GameTimer};
    }
}

static void ObserveDouble(void) {
    unsigned ids[DRAWN_COUNT - DOUBLE] = {0};

    if (HasDouble()) {
        s16*** banks = (s16***)g_api.o.spriteBanks;

        for (int i = ACTOR_COUNT; i < TOTAL_ENTITY_COUNT; i++) {
            const int actor = GetActor(i);
            const unsigned pose = g_Entities[i].animCurFrame & 0x7FFF;

            if (actor >= 0 && pose && (banks[1][pose][0] & 0x8000)) {
                ids[actor - DOUBLE] = (banks[1][pose][0] & 0x7FFF) + 1;
            }
        }
    }
    for (int i = DOUBLE; i < DRAWN_COUNT; i++) {
        ObserveActor(i, ids[i - DOUBLE]);
    }
}

void SpriteArt_Observe(s16* const* poses) {
    static u16 palette;
    const bool alucard =
        g_PlayableCharacter == PLAYER_ALUCARD && g_StageId != STAGE_ST0;
    const SpriteAge before = ages[PLAYER_CHARACTER];
    const u32 beforeTick = lastTick;

    ObserveShapes();
    ObserveFloor();
    // Tracking runs before culling and also while the replacement is off, for
    // a toggle mid-animation.
    for (int i = PLAYER_CHARACTER; i < ACTOR_COUNT; i++) {
        const Entity* entity = &g_Entities[i];
        unsigned id = 0;

        if (alucard && entity->animSet == ANIMSET_DRA(1) &&
            entity->unk5A == i) {
            id = GetId(poses, entity->animCurFrame & 0x7FFF);
        }
        ObserveActor(i, id);
    }
    ObserveDouble();
    if (ages[PLAYER_CHARACTER].step.id) {
        ReadNext(poses, &ages[PLAYER_CHARACTER].step);
    }
    lastTick = g_GameTimer;
    if (trace && palette != PLAYER.palette) {
        palette = PLAYER.palette;
        printf("spriteart: timer=%u palette=%04x\n", g_Timer, palette);
    }

    // The copy was made before the body moved on to the pose of this frame,
    // or after: it has the instant in which the body showed that pose.
    for (int i = 0; i < TRAIL_COUNT; i++) {
        Trail* t = &trails[i];

        if (!t->isNew) {
            continue;
        }
        t->isNew = false;
        t->step = (Step){.id = GetId(poses, t->pose)};
        t->age = 0;
        if (t->step.id == ages[PLAYER_CHARACTER].step.id) {
            t->step = ages[PLAYER_CHARACTER].step;
            t->age = g_GameTimer - ages[PLAYER_CHARACTER].entered;
        } else if (t->step.id == before.step.id) {
            t->step = before.step;
            t->age = beforeTick - before.entered;
        }
    }
}

void SpriteArt_KeepTrail(int slot) {
    trails[slot] = (Trail){.pose = PLAYER.animCurFrame & 0x7FFF,
                           .isNew = true,
                           .posture = posture};
    if (posture.pose != trails[slot].pose + 1) {
        trails[slot].posture.pose = 0; // it is not drawn yet
    }
}

void SpriteArt_ShowTrail(int entity, int slot) { trailShown[entity] = slot; }

static const Step* GetStep(int entity, unsigned* age) {
    const Trail* t;

    if (entity >= DOUBLE) {
        *age = 0; // his animations are not read: each pose is a picture
        return &ages[entity].step;
    }
    t = &trails[trailShown[entity]];

    if (entity != PLAYER_CHARACTER && t->step.id == ages[entity].step.id) {
        *age = t->age;
        return &t->step;
    }
    *age = g_GameTimer - ages[entity].entered;
    return &ages[entity].step;
}

static unsigned GetInstant(unsigned age, unsigned count, unsigned ticks) {
    if (ticks && ticks <= count * 2) {
        // to the nearest one when some have to be skipped
        age = (age * count + (ticks < count ? ticks / 2 : 0)) / ticks;
    }
    return age < count ? age : count - 1;
}

// The picture for this instant of a pose. drawing is the one that it belongs
// to, which is the next one when the animation goes backwards.
static const Picture* PickPicture(
    const Step* step, unsigned age, const Drawing** drawing) {
    const Drawing* now = &drawings[step->id - 1];

    *drawing = now;
    if (step->next && step->next + 1 == step->id) {
        const Drawing* to = &drawings[step->next - 1];
        unsigned k;

        // one that only holds its first picture has nothing to play
        if (to->count && to->pictures[to->count - 1] != to->pictures[0] &&
            (k = GetInstant(age, to->count, step->ticks))) {
            *drawing = to;
            return to->pictures[to->count - k];
        }
        return now->pictures[0];
    }
    // the last pose of a way back holds still: its frames lead where it was
    if (step->back && step->next != step->id + 1) {
        return now->pictures[0];
    }
    return now->pictures[GetInstant(age, now->count, step->ticks)];
}

const POLY_GT4* SpriteArt_GetOriginal(u32 word) {
    return originals[(word >> 8) & 1][(word & 0xFF) % QUAD_COUNT];
}

static bool IsStone(unsigned id) {
    return id >= STONE_FIRST && id <= STONE_LAST;
}

// The copy has 128 by 80 points, or 64 by 64 for the Doppelganger, and the
// sprite starts at 4, 1: around it there is what is left of the ones before. The game takes away points at the same
// place of all blocks of 16 by 16 of the copy, and that goes on for the
// painting out of the original silhouette. The statue also gets loose points
// in the first color, before it breaks.
static bool FindErased(SpriteDrawErased* erased, const u8* sprite,
                       const u8* now, bool isDouble) {
    const int w = isDouble ? 64 : 128, h = isDouble ? 64 : 80;
    unsigned was, is, i;

    memset(erased, 0, sizeof(*erased));
    for (int y = 1; y < MIN(h, 1 + sprite[1]); y++) {
        for (int x = 4; x < MIN(w, 4 + sprite[0]); x++) {
            const int from = (y - 1) * sprite[0] + x - 4;

            was = sprite[4 + from / 2] >> (from & 1) * 4 & 15;
            is = now[(y * w + x) / 2] >> (x & 1) * 4 & 15;
            if (is == was) {
                continue;
            }
            i = y * 128 + x;
            if (is == 1) {
                erased->points[i / 16] |= 2u << i % 16 * 2;
            } else if (!is) {
                i = y % 16 * 16 + x % 16;
                erased->around[i / 32] |= 1u << i % 32;
            } else {
                return false; // it is not this drawing
            }
        }
    }
    for (i = 0; i < 128 * 80; i++) {
        const unsigned at = i / 128 % 16 * 16 + i % 16;

        if (i % 128 < w && i / 128 < h &&
            (erased->around[at / 32] >> at % 32 & 1) &&
            !(erased->points[i / 16] >> i % 16 * 2 & 2)) {
            erased->points[i / 16] |= 1u << i % 16 * 2;
        }
    }
    return true;
}

static bool IsDouble(enum SpriteArtCopy which) {
    return which == SPRITEART_DOUBLE || which == SPRITEART_DOUBLE_STATUE;
}

static const u8* GetSprite(enum SpriteArtCopy which, unsigned id) {
    return IsDouble(which) ? ((u8**)g_api.o.unk2C)[id]
                           : ((u8**)SPRITESHEET_PTR)[id];
}

void SpriteArt_KeepErased(enum SpriteArtCopy which, const void* copy) {
    Copy* c;
    unsigned id;

    if (which == SPRITEART_BOSS ||
        (which == SPRITEART_BODY && !copies[which].id)) {
        KeepWholeErased(which == SPRITEART_BOSS, copy);
        return;
    }
    c = &copies[which];
    if (which == SPRITEART_STATUE || which == SPRITEART_DOUBLE_STATUE) {
        // the body goes on to other drawings while the pieces fall
        id = copies[which - 1].id;
        c->id = id && IsStone(id - 1) ? id : c->id;
    }
    if (!c->id) {
        return;
    }
    c->state =
        FindErased(&c->erased, GetSprite(which, c->id - 1), copy,
                   IsDouble(which))
            ? COPY_ERASED
            : COPY_UNKNOWN;
    if (trace && c->state == COPY_UNKNOWN) {
        printf("spriteart: the copy is not of %u\n", c->id - 1);
    }
}

static void SetColor(float to[4], u16 color) {
    for (int i = 0; i < 3; i++) {
        // as color_5to8 of psyz
        to[i] = (((color >> (i * 5)) & 31) * 255 + 15) / 31 / 255.0f;
    }
    to[3] = color ? 1.0f : 0.0f; // the PS1 does not draw color zero
}

static void SetErased(SpriteDrawQuad* quad, const Copy* copy, unsigned clut) {
    const u16 dark = g_Clut[0][clut * COLORS_PER_PAL + 1];

    quad->isErased = copy->state == COPY_ERASED;
    if (quad->isErased) {
        quad->erased = copy->erased;
        SetColor(quad->erased.dark, dark);
        if (dark & 0x8000) {
            quad->erased.dark[3] = 128 / 255.0f; // as in the "psx" pictures
        }
    }
}

static int Brightness(u16 color) {
    return (color & 31) * 299 + ((color >> 5) & 31) * 587 +
           ((color >> 10) & 31) * 114;
}

// Five tones that go around, or black, or white. The noise that they make on
// the sprite becomes light and shadow on the painting. False if this palette
// is not one of those.
bool SpriteArt_SetTones(SpriteDrawQuad* quad, unsigned clut) {
    const u16* now = &g_Clut[0][clut * COLORS_PER_PAL];
    u16 tones[5];

    if (clut != PAL_ALUCARD_BLUE_OUTLINE_MASK &&
        clut != PAL_ALUCARD_GRAY_OUTLINE_MASK && clut != PAL_FILL_WHITE &&
        (clut < PAL_CC_FIRE_EFFECT || clut > PAL_CC_BLUE_EFFECT_B)) {
        return false;
    }
    quad->mode = SPRITE_DRAW_TONES;
    for (int i = 0; i < 5; i++) {
        int j = i;

        for (; j && Brightness(tones[j - 1]) > Brightness(now[1 + i]); j--) {
            tones[j] = tones[j - 1];
        }
        tones[j] = now[1 + i];
    }
    for (int i = 0; i < 5; i++) {
        SetColor(quad->colors[i], tones[i]);
    }
    SetColor(quad->outline, now[10]);
    return true;
}

// Tells how to give the painting the colors that the game has at this moment,
// if there is a way.
static bool SetColors(
    SpriteDrawQuad* quad, const Drawing* drawing, unsigned clut) {
    const u16* now = &g_Clut[0][clut * COLORS_PER_PAL];
    const unsigned id = drawing - drawings;

    quad->mode = SPRITE_DRAW_PAINTED;
    memset(quad->outline, 0, sizeof(quad->outline));
    if (IsStone(id) && (clut == PAL_UNK_19E || clut == PAL_UNK_19F)) {
        // painted in the color of the stone, and has no cape
        return !drawing->psx ||
               clut == (id == STONE_FIRST + 1 ? PAL_UNK_19F : PAL_UNK_19E);
    }
    if (drawing->psx && EffectArt_GetLabPalette()) {
        return clut == EffectArt_GetLabPalette();
    }
    if (drawing->psx) {
        return (clut == PAL_ALUCARD || (HasDouble() && clut == PAL_DOUBLE)) &&
               !memcmp(now, D_800DB1F4, COLORS_PER_PAL * sizeof(u16));
    }
    if (clut == PAL_ALUCARD || clut == PAL_ALUCARD_RED_OUTLINE ||
        (HasDouble() && (clut == PAL_DOUBLE || clut == PAL_DOUBLE + 1 ||
                         clut == PAL_DOUBLE_MIST))) {
        // UpdateCapePalette only writes on colors 6 to 9; 10 is an outline
        if (memcmp(&now[1], &D_800DB1F4[1], 5 * sizeof(u16)) ||
            memcmp(&now[11], &D_800DB1F4[11], 5 * sizeof(u16))) {
            return false;
        }
        if (quad->cape) {
            quad->mode = SPRITE_DRAW_CAPE;
        }
        for (int i = 0; i < 4; i++) {
            SetColor(quad->colors[i], now[6 + i]);
        }
    } else {
        return SpriteArt_SetTones(quad, clut);
    }
    SetColor(quad->outline, now[10]);
    return true;
}

static float At(const s16 p[4], float u, float v) {
    return (p[0] + (p[1] - p[0]) * u) * (1 - v) +
           (p[2] + (p[3] - p[2]) * u) * v;
}

// Everything that depends on the packet of the game, which it replaces
static void Submit(
    SpriteDrawQuad* quad, unsigned index, OT_TYPE* ot, const POLY_GT4* poly,
    const Picture* picture, const Drawing* drawing, const float shift[2]) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    const int code = getcode(poly);
    Packet* packet = &packets[buffer][index];

    quad->pixel[0] = drawing->scale[0] / picture->w;
    quad->pixel[1] = drawing->scale[1] / picture->h;
    quad->corner[0] = drawing->anchor[0] / drawing->scale[0] - shift[0];
    quad->corner[1] = drawing->anchor[1] / drawing->scale[1] - shift[1];
    quad->sharp = drawing->sharp;
    quad->psx = drawing->psx;
    quad->blend = code & 2 ? (poly->tpage >> 5) & 3 : -1;
    if (code & 1) {
        memset(quad->rgb, 0x80, sizeof(quad->rgb));
    } else {
        const u8 rgb[4][3] = {{poly->r0, poly->g0, poly->b0},
                              {poly->r1, poly->g1, poly->b1},
                              {poly->r2, poly->g2, poly->b2},
                              {poly->r3, poly->g3, poly->b3}};

        memcpy(quad->rgb, rgb, sizeof(rgb));
    }

    originals[buffer][index] = poly;
    setlen(packet, 1);
    packet->code = (u_long)SPRITEART_OPCODE << 24 | buffer << 8 | index;
    addPrim(ot, packet);
}

bool SpriteArt_Add(OT_TYPE* ot, const POLY_GT4* poly, int entity, unsigned id,
                   unsigned clut, int width, int height, bool flip, int atX,
                   int atY) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    const Drawing* drawing;
    const Picture* picture;
    SpriteDrawQuad* quad;
    const Step* step;
    unsigned age;
    float shift[2] = {0, 0};
    float u0, u1, v0, v1, u, v;
    const int actor = GetActor(entity);
    const bool isKept =
        actor >= 0 && (g_Entities[entity].animCurFrame & ANIM_FRAME_LOAD) != 0;
    // the one that the VRAM keeps, if it is not an afterimage
    Copy* copy = actor == PLAYER_CHARACTER ? &copies[SPRITEART_BODY]
                 : actor == DOUBLE         ? &copies[SPRITEART_DOUBLE]
                                           : NULL;

    if (entity == PLAYER_CHARACTER && !isKept) {
        // the sprite has just been loaded again
        ForgetWhole();
    }
    if (copy && !isKept) {
        *copy = (Copy){.id = ages[actor].step.id};
    } else if (HasDouble() && g_Entities[entity].unk5A == DOUBLE_DRAW &&
               !(g_Entities[entity].animCurFrame & ANIM_FRAME_LOAD)) {
        copies[SPRITEART_DOUBLE].id = 0; // the VRAM has him as a bat
    }
    if (!enabled || actor < 0 || id >= DRAWING_COUNT ||
        ages[actor].step.id != id + 1 ||
        SDL_GetAtomicInt(&state) != STATE_READY || !drawings[id].count ||
        !width || !height) {
        return false;
    }
    if (isKept &&
        (!copy || copy->id != id + 1 || copy->state == COPY_UNKNOWN)) {
        return false;
    }
    const s16 x[4] = {poly->x0, poly->x1, poly->x2, poly->x3};
    const s16 y[4] = {poly->y0, poly->y1, poly->y2, poly->y3};

    step = GetStep(actor, &age);
    picture = PickPicture(step, age, &drawing);
    if (drawing != &drawings[id]) {
        shift[0] = step->shift[0];
        shift[1] = step->shift[1];
    }
    quad = &quads[buffer][actor];
    quad->picture = picture->texture;
    quad->cape = picture->cape;
    if (!SetColors(quad, drawing, clut)) {
        return false;
    }
    quad->uv[0] = quad->uv[1] = 0;
    quad->uv[2] = picture->w / drawing->scale[0];
    quad->uv[3] = picture->h / drawing->scale[1];
    quad->flip = flip;
    quad->isErased = false;
    if (copy) {
        SetErased(quad, copy, clut);
    }

    u0 = (shift[0] - drawing->anchor[0] / drawing->scale[0]) / width;
    v0 = (shift[1] - drawing->anchor[1] / drawing->scale[1]) / height;
    u1 = u0 + picture->w / (drawing->scale[0] * width);
    v1 = v0 + picture->h / (drawing->scale[1] * height);
    if (flip) {
        u = 1 - u1;
        u1 = 1 - u0;
        u0 = u;
    }
    for (int i = 0; i < 4; i++) {
        u = (i & 1) ? u1 : u0;
        v = (i & 2) ? v1 : v0;
        quad->x[i] = At(x, u, v);
        quad->y[i] = At(y, u, v);
    }
    if (entity == PLAYER_CHARACTER) {
        bodyCorner[0] = flip ? atX - (poly->x1 - 1) : poly->x0 - atX;
        bodyCorner[1] = poly->y0 - atY;
    }
    quad->bend.count = 0;
    if (actor < ACTOR_COUNT && !drawing->psx &&
        !(g_Entities[entity].drawFlags & TURNED)) {
        SetBend(&quad->bend, &picture->stance, entity,
                g_Entities[entity].animCurFrame & 0x7FFF, atX, atY, quad->x[0],
                quad->x[1] - quad->x[0], quad->y[0], flip, NULL);
    }
    Submit(quad, actor, ot, poly, picture, drawing, shift);
    if (trace) {
        printf("spriteart: timer=%u game=%u entity=%d id=%u age=%u ticks=%u "
               "next=%d picture=%s clut=%03x copy=%d erased=%d\n",
               g_Timer, g_GameTimer, entity, id, age, step->ticks,
               (int)step->next - 1, picture->name, clut,
               entity && entity < ACTOR_COUNT ? trailShown[entity] : -1,
               quad->isErased);
    }
    return true;
}

#define WOLF_TPAGE 0x138 // see WolfLayer
#define WEAPON_TPAGE 0x19
static bool AddWolf(OT_TYPE* ot, const POLY_GT4* poly);
static bool AddPrimitive(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut);
static bool AddTexture(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut);

bool SpriteArt_AddPiece(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut) {
    static const float still[2] = {0, 0};
    const bool isDouble =
        HasDouble() && (poly->tpage & 0x1F) == EFFECTART_BOSS_PAGE;
    const int which = isDouble ? SPRITEART_DOUBLE_STATUE : SPRITEART_STATUE;
    const Copy* copy = &copies[which];
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    const Drawing* drawing;
    const Picture* picture;
    const u8* sprite;
    SpriteDrawQuad* quad;
    int column, row, way, index;
    float left, top, right, bottom, from, x0, x1;

    if (poly->tpage == WOLF_TPAGE) {
        return AddWolf(ot, poly);
    }
    if ((poly->tpage & ~0x60) == WEAPON_TPAGE) {
        return AddPrimitive(ot, poly, clut) || AddTexture(ot, poly, clut);
    }
    if (AddTexture(ot, poly, clut)) {
        return true;
    }
    if (!enabled || SDL_GetAtomicInt(&state) != STATE_READY || !copy->id ||
        copy->state != COPY_ERASED ||
        poly->tpage != (isDouble ? EFFECTART_BOSS_PAGE : 0x18) ||
        poly->u0 < 0x84 || !poly->v0 || !IsStone(copy->id - 1) ||
        (clut != PAL_UNK_19E && clut != PAL_UNK_19F)) {
        return false;
    }
    drawing = &drawings[copy->id - 1];
    sprite = GetSprite(which, copy->id - 1);
    if (!drawing->count || sprite[0] < PIECE_COLUMNS ||
        sprite[1] < PIECE_COUNT / PIECE_COLUMNS) {
        return false;
    }
    left = poly->u0 - 0x84;
    right = poly->u1 - 0x84;
    top = poly->v0 - 1;
    bottom = poly->v2 - 1;
    column = left / (sprite[0] / PIECE_COLUMNS);
    row = top / (sprite[1] / (PIECE_COUNT / PIECE_COLUMNS));
    if (column >= PIECE_COLUMNS || row >= PIECE_COUNT / PIECE_COLUMNS) {
        return false;
    }
    index = DRAWN_COUNT + row * PIECE_COLUMNS + column;
    index += isDouble ? PIECE_COUNT : 0;
    quad = &quads[buffer][index];
    picture = drawing->pictures[drawing->count - 1];
    quad->picture = picture->texture;
    if (!SetColors(quad, drawing, clut)) {
        return false;
    }
    quad->cape = NULL;
    // The game mirrors the statue by the corners of each piece, and then its
    // points are one more to the side than those of the body.
    quad->flip = poly->x1 < poly->x0;
    way = quad->flip ? -1 : 1;
    left += quad->flip;
    right += quad->flip;
    from = left;
    if (!drawing->psx) {
        // the pieces of the edges have what the painting has out of the sprite
        const float start = -drawing->anchor[0] / drawing->scale[0];
        const float end = start + picture->w / drawing->scale[0];
        const float above = -drawing->anchor[1] / drawing->scale[1];
        const float below = above + picture->h / drawing->scale[1];

        left = column && left > start ? left : start;
        right = column < PIECE_COLUMNS - 1 && right < end ? right : end;
        top = row && top > above ? top : above;
        bottom = row < PIECE_COUNT / PIECE_COLUMNS - 1 && bottom < below
                     ? bottom
                     : below;
    }
    x0 = poly->x0 + (left - from) * way;
    x1 = poly->x0 + (right - from) * way;
    for (int i = 0; i < 4; i++) {
        quad->x[i] = (i & 1) ^ quad->flip ? x1 : x0; // the left one first
        quad->y[i] = poly->y0 + (i & 2 ? bottom : top) - (poly->v0 - 1);
    }
    SetErased(quad, copy, clut);
    Submit(quad, index, ot, poly, picture, drawing, still);
    quad->uv[0] = left + quad->corner[0];
    quad->uv[1] = top + quad->corner[1];
    quad->uv[2] = right + quad->corner[0];
    quad->uv[3] = bottom + quad->corner[1];
    if (trace) {
        printf("spriteart: timer=%u piece=%d,%d id=%u clut=%03x\n", g_Timer,
               column, row, copy->id - 1, clut);
    }
    return true;
}

// Bodies that follow a slope, for the effects that take them from the VRAM:
// these cut the picture in many ways, so it has to be another one, already
// bent and with its colors.
#define BENT_FIRST 3 // after the lists of the wolf
#define BENT_COUNT 4 // in a frame
#define BENT_LONGER 16 // how far down a leg can go
static struct {
    SpriteDrawQuad quad; // from the corner of its picture
    int w, h;
    unsigned frame;
} bents[2][BENT_COUNT];
static struct {
    SDL_GPUTexture* texture;
    int w, h;
    unsigned id, frame;
} bentPictures[2][BENT_COUNT]; // as wolfPictures
static unsigned bentCounts[2];

static bool IsSameBody(const SpriteDrawQuad* a, const SpriteDrawQuad* b) {
    return a->picture == b->picture && a->mode == b->mode &&
           !memcmp(&a->bend, &b->bend, sizeof(a->bend)) &&
           !memcmp(a->colors, b->colors, sizeof(a->colors)) &&
           !memcmp(a->outline, b->outline, sizeof(a->outline));
}

// left, top: of the picture in the page, where the point of the player is x, y
static void BendView(
    EffectView* view, float left, float top, float x, float y) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    const float w = 1 / view->look.pixel[0], h = 1 / view->look.pixel[1];
    typeof(bents[0][0]) bent = {.quad = view->look, .w = SDL_ceilf(w),
                                .h = SDL_ceilf(h) + BENT_LONGER};
    SpriteDrawQuad* q = &bent.quad;
    unsigned i = 0;

    if (view->look.psx || !posture.bend.count ||
        posture.pose != (PLAYER.animCurFrame & 0x7FFF) + 1) {
        return;
    }
    q->bend = posture.bend;
    for (int j = 0; j < q->bend.count; j++) {
        // the page never has it the other way
        const int from = PLAYER.facingLeft ? q->bend.count - 1 - j : j;

        q->bend.x[j] = x - left + (PLAYER.facingLeft ? -1 : 1) *
                                      posture.bend.x[from];
        q->bend.down[j] = posture.bend.down[from];
        q->bend.side[j] =
            PLAYER.facingLeft ? -posture.bend.side[from] : posture.bend.side[from];
    }
    for (int j = 0; j < 2; j++) {
        q->bend.arm[j] = x - left + (PLAYER.facingLeft ? -1 : 1) *
                                        posture.bend.arm[j];
    }
    q->bend.waist += y - top;
    q->bend.ankle += y - top;
    q->x[1] = q->x[3] = q->uv[2] = w;
    q->y[2] = q->y[3] = q->uv[3] = h;
    q->blend = -1;
    memset(q->rgb, 0x80, sizeof(q->rgb));
    bent.frame = shapesFrame;
    while (i < bentCounts[buffer] && !IsSameBody(&bents[buffer][i].quad, q)) {
        i++;
    }
    if (i == BENT_COUNT) {
        return; // it stays upright
    }
    if (i == bentCounts[buffer]) {
        bents[buffer][bentCounts[buffer]++] = bent;
    }
    view->look = (SpriteDrawQuad){.sharp = q->sharp,
                                  .pixel = {1.0f / bent.w, 1.0f / bent.h}};
    view->isWolf = view->isBent = true;
    view->wolf = BENT_FIRST + buffer * BENT_COUNT + i;
    view->corner[0][0] = view->corner[2][0] = left;
    view->corner[0][1] = view->corner[1][1] = top;
    view->corner[1][0] = left + bent.w;
    view->corner[2][1] = top + bent.h;
}

static SDL_GPUTexture* DrawBent(const PsyzDrawTarget_SDL3GPU* t, unsigned id) {
    const typeof(bents[0][0])* b = &bents[id / BENT_COUNT][id % BENT_COUNT];
    typeof(bentPictures[0][0])* p =
        &bentPictures[t->scale == 1][id % BENT_COUNT];
    const int w = b->w * t->scale, h = b->h * t->scale;

    if (p->texture && (p->w != w || p->h != h)) {
        Retire(&p->texture);
    }
    if (!p->texture) {
        const SDL_GPUTextureCreateInfo info = {
            .type = SDL_GPU_TEXTURETYPE_2D,
            .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
            .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET |
                     SDL_GPU_TEXTUREUSAGE_SAMPLER,
            .width = w,
            .height = h,
            .layer_count_or_depth = 1,
            .num_levels = 1,
        };

        p->texture = SDL_CreateGPUTexture(device, &info);
        p->w = w;
        p->h = h;
        p->frame = b->frame - 1;
    }
    if (p->texture && (p->frame != b->frame || p->id != id)) {
        const PsyzDrawTarget_SDL3GPU picture = {
            .cmd = t->cmd,
            .texture = p->texture,
            .w = w,
            .h = h,
            .area = {0, 0, w, h},
            .scale = t->scale,
        };
        const SDL_GPUColorTargetInfo clear = {
            .texture = p->texture,
            .load_op = SDL_GPU_LOADOP_CLEAR,
            .store_op = SDL_GPU_STOREOP_STORE,
        };
        SDL_GPURenderPass* pass =
            SDL_BeginGPURenderPass(t->cmd, &clear, 1, NULL);

        if (!pass) {
            return NULL;
        }
        SDL_EndGPURenderPass(pass);
        SpriteDraw_Draw(&picture, &b->quad);
        p->frame = b->frame;
        p->id = id;
    }
    return p->texture;
}

// Many effects take the sprite of the player from where the game put it in the
// VRAM, whatever it was when they were made. These are the paintings of what
// is there, with the colors of a palette. The game puts the parts of the wolf
// together at another place.
const EffectView* SpriteArt_View(unsigned page, unsigned clut) {
    static EffectView view;
    const bool isDouble = HasDouble() && page == EFFECTART_BOSS_PAGE;
    const int which = isDouble ? SPRITEART_DOUBLE : SPRITEART_BODY;
    const int actor = isDouble ? DOUBLE : PLAYER_CHARACTER;
    const Copy* copy = &copies[which];
    const Step* step = &ages[actor].step;
    const Drawing* drawing;
    const Picture* picture;
    const u8* sprite;
    SpriteDrawQuad* look = &view.look;
    float shift[2] = {0, 0};

    if (!enabled) {
        return NULL;
    }
    // it starts as this one, see GetMist for the rest
    if (clut == PAL_MIST) {
        clut = PAL_ALUCARD;
    } else if (isDouble && clut == PAL_DOUBLE_WAVES) {
        clut = PAL_DOUBLE;
    }
    if ((page != EFFECTART_BODY_PAGE && !isDouble) || !copy->id) {
        return ViewShapes(page, clut);
    }
    drawing = &drawings[copy->id - 1];
    if (SDL_GetAtomicInt(&state) != STATE_READY || !drawing->count ||
        copy->state != COPY_WHOLE) {
        return NULL;
    }
    picture = drawing->pictures[0];
    if (step->id == copy->id) {
        const unsigned age = g_GameTimer - ages[actor].entered;

        picture = PickPicture(step, isDouble ? 0 : age, &drawing);
        if (drawing != &drawings[copy->id - 1]) {
            shift[0] = step->shift[0];
            shift[1] = step->shift[1];
        }
    }
    *look = (SpriteDrawQuad){.picture = picture->texture,
                             .cape = picture->cape,
                             .sharp = drawing->sharp,
                             .psx = drawing->psx};
    if (!SetColors(look, drawing, clut)) {
        return NULL;
    }
    look->pixel[0] = drawing->scale[0] / picture->w;
    look->pixel[1] = drawing->scale[1] / picture->h;
    sprite = GetSprite(which, copy->id - 1);
    EffectView_Place(&view, 4 + shift[0], 1 + shift[1], drawing->anchor,
                     drawing->scale);
    view.box[0] = 4;
    view.box[1] = 1;
    view.box[2] = 4 + sprite[0];
    view.box[3] = 1 + sprite[1];
    view.isWolf = view.isBent = false;
    if (!isDouble && step->id == copy->id) {
        BendView(&view, view.corner[0][0], view.corner[0][1],
                 4 - bodyCorner[0], 1 - bodyCorner[1]);
    }
    return &view;
}

// ---------------------------------------------------------------------------
// Everything but the body of Alucard: whatever the game puts together out of
// the pieces of a sprite bank, and the bat that he becomes. What is different
// is where the original goes from: the point of the entity, and all its pieces
// at once.

#define SHAPE_BUDGET (256u << 20) // the paintings of Alucard are not in it
#define SHAPE_COMMANDS 512        // in a frame
#define SHAPE_BANKS 16
#define STAGE_BANKS 64 // with the ones after the 8 of the player
#define WEAPON_BANKS 2 // of each hand, from SHAPE_BANKS on
#define WEAPON_PREFIX "weapon"
#define SERVANT_PREFIX "servant"
#define SERVANT_BANK 20 // of all the familiars, one at a time
#define WEAPON_PALETTE 0x110 // N_WEAPON_PAL for each hand
#define ESTOC_SHIFT 5
#define SHAPE_POSES 256
#define BOSS_DRAW 8 // the g_PlayerDraw of Richter or Maria as a boss
#define BODY_BANKS 7 // of Richter or Maria, from SHAPE_BANKS on too
#define WHIP_LINK 30 // poses of its bank
#define WHIP_BALL 31
#define WHIP_LENGTH 15
#define WHIP_HANDLE 6 // how far in front of Richter, over the first links
#define ROPE_STEP 0.8f    // from a section to the next one, in points as seen
#define ROPE_SECTIONS 256
#define ROPE_SOFTNESS 20
#define ROPE_LEAD 16 // sections of the handle, that the first ones follow
#define SHAPE_ROWS (SPRITE_SHAPE_COLORS / COLORS_PER_PAL)
#define SHAPE_OFFSETS 16 // from the palette of the entity to the one of a piece
#define SHAPE_PALETTES 32
#define SHAPE_NOTHING 255 // in a map
#define SHAPE_TEXTURES 48
#define CLUT_COUNT 0x300
#define RELEASE_AFTER 3 // frames: the ones before still point to the textures

// who the player is
enum Body { BODY_ALUCARD, BODY_RICHTER, BODY_MARIA };
static const char* const bodyNames[] = {NULL, "ric", "maria"};

enum ShapeLight { LIGHT_NONE, LIGHT_REGIONS, LIGHT_RAMP };

typedef struct {
    char* name;
    float scale[2];
    enum ShapeLight light;
    bool sharp, psx, hasMap;
    int w, h, storedW, storedH;
    Stance stance;
    u8 rows[SHAPE_ROWS]; // offsets of the palettes that the map names
    unsigned rowCount;
    SDL_GPUTexture *texture, *map;
} Painting;

typedef struct {
    u16 palette, palettes[SHAPE_PALETTES];
    unsigned paletteCount;
    u16 colors[SHAPE_OFFSETS][COLORS_PER_PAL];  // of the disk
    u8 ramps[SHAPE_OFFSETS][COLORS_PER_PAL][2]; // color darker, lighter
} ShapeColors;

typedef struct {
    Painting** paintings;
    unsigned count;
    ShapeColors* colors; // if not the ones of the character
    float anchor[2], scale[2];
    enum ShapeLight light;
    unsigned row; // of the palettes, for light
    bool sharp, psx, mirror, isRequired, hasRing;
    float ring[2], way; // see above
} Shape;

typedef struct {
    char overlay[12];
    unsigned number;
} Bank;

// a piece of the VRAM that a primitive takes
typedef struct {
    const Shape* shape;
    int page, uv[4], at[2], row;
} Texture;

typedef struct {
    char folder[1024];
    Bank banks[SHAPE_BANKS];
    unsigned bankCount;
    ShapeColors colors;
    Shape shapes[SHAPE_POSES][2];               // [1] goes in front
    Painting** paintings;
    unsigned paintingCount;
    int storedScale;
    int primitive[4]; // left, top, width and height, or zeros
    Texture textures[SHAPE_TEXTURES];
    unsigned textureCount;
    Shape rope[2]; // of the whip, and what is at the end of it
    int sheet; // unk5A of the entities that it is for, or 0 for any
    bool isBroken, isHere, isReady, isWeapon, isSaturn;
} Character;

typedef struct {
    u32 key, entered;
} ShapeAge;

// what a command draws, and the original in case that something asks for it
typedef struct {
    Packet packet;
    SpriteShapeQuad quad;
    const POLY_GT4* first;
    unsigned step;
    u64 pieces;
    bool isWolf; // one of those: only quad.quad is in use
} ShapeCommand;

typedef struct {
    int left, top, right, bottom; // from the point of the entity
    u64 pieces;
    const Shape* shape;
    const Painting* painting;
    const ShapeColors* colors;
} FoundLayer;

// The game also draws the wolf in a corner of the VRAM: all the wolves that it
// leaves behind when it runs are that picture, as it was in the frame before.
// Past some speed so is the one in front, and nothing else of him is drawn.
#define WOLF_BANK ANIMSET_DRA(15)
#define WOLF_PALETTE 0x104
#define WOLF_SIZE 0x3F // D_800ACE60, what the game keeps of it
#define WOLF_TOP 0xC0  // in the page of WOLF_TPAGE
#define WOLF_LAYERS 32

typedef struct {
    SpriteShapeQuad quad; // from the corner of that picture
    int priority;
} WolfLayer;

typedef struct {
    char bank[16];
    int pose, layer, instant;
    unsigned palette, draws;
    bool flip, turned, isNew;
    int blend;
} ShapeUse;

extern Lba g_StagesLba[];
extern s32 D_8013AEBC[4]; // how far the wolf goes: right, down, left and up
void func_800EB758(
    s16 pivotX, s16 pivotY, Entity* e, u8 flags, POLY_GT4* p, u8 flipX);

static Character** characters;
static unsigned characterCount;
// of the banks of DRA, of the stage, and of the stage for only one unk5A
static const Character* owners[3][STAGE_BANKS];
static const Character* weaponOwners[2][WEAPON_BANKS];
static const Character* primitiveOwners[2]; // of each hand
static const Character* bodyOwners[BODY_BANKS]; // of Richter or Maria
static unsigned weaponPrograms[2];          // of each hand
static bool hasNewWeapon;
static bool hasLooked;
static char shapesRoot[1024];
static SDL_Thread* shapesWorker;
static SDL_AtomicInt stopShapes, shapesDone, nextPainting;
static Painting** toRead;
static unsigned toReadCount;
static int shapesStage = -1, shapesScale, shapesServant;
static enum Body shapesBody;
static ShapeAge shapeAges[TOTAL_ENTITY_COUNT];
static u32 saturnKeys[TOTAL_ENTITY_COUNT], saturnEntered[TOTAL_ENTITY_COUNT];
static ShapeCommand shapeCommands[2][SHAPE_COMMANDS];
static unsigned shapeCounts[2];
static const u16 (*saturnColors)[COLORS_PER_PAL]; // instead of g_Clut
static bool hasSaturn; // some of the commands of this frame are already there
static SpriteShapeSection ropeSections[2][ROPE_SECTIONS * 4];
static unsigned ropeCounts[2];
static FoundLayer found[2];
// One list for each buffer, and the last that had more than the body: when he
// goes back to be a man the game only draws that, over what it had. The first
// layer is drawn first.
#define WOLF_KEPT 2
static WolfLayer wolfLayers[3][WOLF_LAYERS];
static unsigned wolfCounts[3], wolfFrames[3]; // as SpriteArt_OnFrame counts
static bool isWolfWhole[2];
static unsigned wolfDrawn;                    // which of the two
static bool isWolfOld[2];                     // something of it has no painting
// the one of the screen and, in the test builds, the one of the 1x picture
static struct {
    SDL_GPUTexture* texture;
    int scale;
    unsigned frame;
} wolfPictures[2];
// What the VRAM has of the ones with a single sprite: the player, if he is not
// the usual Alucard, and Richter when he is the boss.
static struct {
    u16 bank;
    int pose;
    FoundLayer layer;
    Copy copy; // without its id
    bool hasRing; // the handle of the whip is on the screen
    float ring[2], way[2];
} wholes[2];
static struct {
    SDL_GPUTexture* texture;
    int frames;
}* retired;
static unsigned retiredCount, retiredSize;
static ShapeUse* uses;
static unsigned useCount;

static bool GetShapePath(
    char path[1024], const Character* c, const char* name, const char* suffix) {
    const int stem = strlen(name) - 4; // without .png
    const int n =
        snprintf(path, 1024, "%s/%.*s%s", c->folder, stem, name, suffix);

    return n > 0 && n < 1024;
}

static Painting* AddPainting(
    Character* c, const char* name, const Shape* shape) {
    Painting *p, **list;
    SDL_PathInfo info;
    char path[1024];

    for (unsigned i = 0; i < c->paintingCount; i++) {
        p = c->paintings[i];
        if (!strcmp(p->name, name) && p->sharp == shape->sharp &&
            p->psx == shape->psx && p->light == shape->light &&
            p->scale[0] == shape->scale[0] && p->scale[1] == shape->scale[1]) {
            return p;
        }
    }
    p = calloc(1, sizeof(*p));
    list = realloc(c->paintings, (c->paintingCount + 1) * sizeof(*list));
    if (list) {
        c->paintings = list;
    }
    if (!p || !list || !(p->name = strdup(name)) ||
        !GetShapePath(path, c, name, shape->light ? ".map.png" : ".png") ||
        !GetPngSize(path, &p->w, &p->h)) {
        if (p) {
            free(p->name);
        }
        free(p);
        return NULL;
    }
    p->scale[0] = shape->scale[0];
    p->scale[1] = shape->scale[1];
    p->sharp = shape->sharp;
    p->psx = shape->psx;
    p->light = shape->light;
    p->hasMap = GetShapePath(path, c, name, ".map.png") &&
                SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
    c->paintings[c->paintingCount++] = p;
    return p;
}

static bool ReadColors(ShapeColors* c, const Json* root);

static bool AddShape(Character* c, Shape* shape, const Json* value) {
    const Json* frames = ArtJson_Get(value, "frames");
    const Json* filter = ArtJson_Get(value, "filter");
    const Json* psx = ArtJson_Get(value, "psx");
    const Json* mirror = ArtJson_Get(value, "mirror");
    const Json* light = ArtJson_Get(value, "light");
    const Json* png;
    Shape s = {.isRequired = shape->isRequired};
    unsigned count = 0;

    if (!frames || frames->kind != JSON_ARRAY || !frames->first ||
        !ReadPair(ArtJson_Get(value, "anchor"), s.anchor, -4096, 4096) ||
        !ReadPair(ArtJson_Get(value, "scale"), s.scale, 0.0625, 4096)) {
        return false;
    }
    if (filter &&
        (filter->kind != JSON_TEXT ||
         (strcmp(filter->text, "pixel") && strcmp(filter->text, "linear")))) {
        return false;
    }
    if (light) {
        if (light->kind != JSON_TEXT) {
            return false;
        }
        s.light = !strcmp(light->text, "regions") ? LIGHT_REGIONS
                  : !strcmp(light->text, "ramp")  ? LIGHT_RAMP
                                                  : LIGHT_NONE;
        s.row = ArtJson_Number(value, "row", 0);
        if (!s.light || s.row >= N_WEAPON_PAL) {
            return false;
        }
    }
    s.psx = !light && psx && psx->kind == JSON_TRUE;
    s.sharp = s.psx || (filter && !strcmp(filter->text, "pixel"));
    s.mirror = mirror && mirror->kind == JSON_TRUE;
    s.hasRing = ReadPair(ArtJson_Get(value, "ring"), s.ring, -256, 256);
    s.way = ArtJson_Number(value, "way", 0) * SDL_PI_F / 180;
    for (png = frames->first; png; png = png->next) {
        if (++count > MAX_FRAMES || png->kind != JSON_TEXT ||
            !RelativePng(png->text)) {
            return false;
        }
    }
    if (!(s.paintings = calloc(count, sizeof(*s.paintings)))) {
        return false;
    }
    for (png = frames->first; png; png = png->next) {
        if (!(s.paintings[s.count++] = AddPainting(c, png->text, &s))) {
            free(s.paintings);
            return false;
        }
    }
    if (ArtJson_Get(value, "palette") || ArtJson_Get(value, "palettes") ||
        ArtJson_Get(value, "colors") || ArtJson_Get(value, "ramps")) {
        s.colors = malloc(sizeof(*s.colors));
        if (s.colors) {
            *s.colors = c->colors;
        }
        if (!s.colors || !ReadColors(s.colors, value) ||
            (!c->isSaturn && !s.colors->paletteCount)) {
            free(s.colors);
            free(s.paintings);
            return false;
        }
    }
    *shape = s;
    return true;
}

// "12", or "12+" for the pieces of that pose that go in front of the others
static Shape* GetShape(Character* c, const char* key) {
    char* end;
    const unsigned long pose = strtoul(key, &end, 10);
    const bool front = *end == '+';

    return key[0] >= '0' && key[0] <= '9' && !end[front] && pose < SHAPE_POSES
               ? &c->shapes[pose][front]
               : NULL;
}

static bool IsWeapon(const Bank* bank) {
    return !strncmp(bank->overlay, WEAPON_PREFIX, strlen(WEAPON_PREFIX));
}

static bool IsServant(const Bank* bank) {
    return !strncmp(bank->overlay, SERVANT_PREFIX, strlen(SERVANT_PREFIX));
}

// whether it is of the familiar that ChooseShapes found
static bool IsServantHere(const Bank* bank) {
    return IsServant(bank) && shapesBody == BODY_ALUCARD && shapesServant &&
           strtol(bank->overlay + strlen(SERVANT_PREFIX), NULL, 10) ==
               shapesServant - 1;
}

static bool IsSaturn(const Bank* bank) {
    return !strncmp(bank->overlay, "sat", 3) ||
           !strncmp(bank->overlay, "rsat", 4);
}

static bool IsBody(const Bank* bank, enum Body body) {
    return bodyNames[body] && !strcmp(bank->overlay, bodyNames[body]);
}

// The banks of the weapons, or of who the player is, are among the ones of the
// stage.
static bool IsOfPlayer(unsigned bank) {
    return bank >= SHAPE_BANKS && bank < SHAPE_BANKS + 8;
}

static bool IsOfStage(const Bank* bank) {
    return !IsWeapon(bank) && !IsServant(bank) && !IsSaturn(bank) &&
           !IsBody(bank, BODY_RICHTER) && !IsBody(bank, BODY_MARIA) &&
           strcmp(bank->overlay, "dra");
}

static bool ReadBank(Character* c, const Json* value) {
    Bank* bank = &c->banks[c->bankCount];
    const char* sep =
        value->kind == JSON_TEXT ? strchr(value->text, ':') : NULL;
    char* end;
    unsigned long number, first = 1, last = SHAPE_BANKS - 1;

    if (!sep || c->bankCount == SHAPE_BANKS ||
        sep - value->text >= (int)sizeof(bank->overlay)) {
        return false;
    }
    SDL_strlcpy(bank->overlay, value->text, sep - value->text + 1);
    if (IsWeapon(bank)) {
        c->isWeapon = true;
        last = WEAPON_BANKS;
    } else if (IsBody(bank, BODY_RICHTER) || IsBody(bank, BODY_MARIA)) {
        first = SHAPE_BANKS;
        last = SHAPE_BANKS + BODY_BANKS - 1;
    } else if (IsServant(bank)) {
        first = last = SERVANT_BANK;
    } else if (strcmp(bank->overlay, "dra")) {
        last = STAGE_BANKS - 1;
    }
    if (IsSaturn(bank)) {
        c->isSaturn = true;
        last = ~0u;
    }
    number = strtoul(sep + 1, &end, IsSaturn(bank) ? 16 : 10);
    if (end == sep + 1 || *end || number < first || number > last ||
        (last == STAGE_BANKS - 1 && IsOfPlayer(number))) {
        return false;
    }
    bank->number = number;
    c->bankCount++;
    return true;
}

// Colors of the same thing, for the tones that the painting has in between.
static void ReadRamp(ShapeColors* c, const Json* ramp) {
    const Json* one;
    u8* last = NULL;
    unsigned before = 0;

    for (one = ramp->kind == JSON_ARRAY ? ramp->first : NULL; one;
         one = one->next) {
        const unsigned at = one->kind == JSON_NUMBER ? one->number : 0;

        if (at < SHAPE_NOTHING) {
            u8* color = c->ramps[at / COLORS_PER_PAL][at % COLORS_PER_PAL];

            if (last) {
                color[0] = before;
                last[1] = at;
            }
            last = color;
            before = at;
        }
    }
}

// What is not there stays as it was.
static bool ReadColors(ShapeColors* c, const Json* root) {
    const Json* list = ArtJson_Get(root, "palettes");
    const Json* one;

    c->palette = ArtJson_Number(root, "palette", c->palette);
    if (list) {
        c->paletteCount = 0;
    }
    for (one = list && list->kind == JSON_ARRAY ? list->first : NULL;
         one && c->paletteCount < SHAPE_PALETTES; one = one->next) {
        c->palettes[c->paletteCount++] = one->number;
    }
    list = ArtJson_Get(root, "colors");
    for (one = list && list->kind == JSON_OBJECT ? list->first : NULL; one;
         one = one->next) {
        const unsigned long offset = strtoul(one->key, NULL, 10);
        const Json* color = one->kind == JSON_ARRAY ? one->first : NULL;
        int i;

        for (i = 0; i < COLORS_PER_PAL && color && offset < SHAPE_OFFSETS; i++,
            color = color->next) {
            c->colors[offset][i] = color->number;
        }
        if (i < COLORS_PER_PAL || color) {
            return false;
        }
    }
    list = ArtJson_Get(root, "ramps");
    if (list) {
        memset(c->ramps, SHAPE_NOTHING, sizeof(c->ramps));
    }
    for (one = list && list->kind == JSON_ARRAY ? list->first : NULL; one;
         one = one->next) {
        ReadRamp(c, one);
    }
    return true;
}

static bool ReadIntegers(const Json* list, int* to, int count) {
    const Json* one = list && list->kind == JSON_ARRAY ? list->first : NULL;

    for (; count && one && one->kind == JSON_NUMBER; count--, one = one->next) {
        *to++ = one->number;
    }
    return !count && !one;
}

static bool ReadTexture(Character* c, const Json* value) {
    const Json* sprite = ArtJson_Get(value, "sprite");
    Texture t = {.page = ArtJson_Number(value, "page", -1),
                 .row = ArtJson_Number(value, "row", 0)};

    if (c->textureCount == LEN(c->textures) || !sprite ||
        sprite->kind != JSON_TEXT || !(t.shape = GetShape(c, sprite->text)) ||
        !ReadIntegers(ArtJson_Get(value, "uv"), t.uv, 4) ||
        !ReadIntegers(ArtJson_Get(value, "at"), t.at, 2) || t.uv[2] <= 0 ||
        t.uv[3] <= 0) {
        return false;
    }
    c->textures[c->textureCount++] = t;
    return true;
}

static void FreeCharacter(Character* c) {
    for (unsigned i = 0; i < SHAPE_POSES * 2; i++) {
        free(c->shapes[i / 2][i & 1].paintings);
        free(c->shapes[i / 2][i & 1].colors);
    }
    for (unsigned i = 0; i < LEN(c->rope); i++) {
        free(c->rope[i].paintings);
        free(c->rope[i].colors);
    }
    for (unsigned i = 0; i < c->paintingCount; i++) {
        SDL_ReleaseGPUTexture(device, c->paintings[i]->texture);
        SDL_ReleaseGPUTexture(device, c->paintings[i]->map);
        free(c->paintings[i]->name);
        free(c->paintings[i]);
    }
    free(c->paintings);
    free(c);
}

// The disc has black as nothing or with the STP bit, and that bit in others.
// Here black is 0x8000 and the rest does not have it, as in saturn/bridge.c.
static void CleanColors(ShapeColors* c) {
    for (int i = 0; c && i < SHAPE_OFFSETS; i++) {
        for (int j = 1; j < COLORS_PER_PAL; j++) {
            c->colors[i][j] = c->colors[i][j] & 0x7FFF
                                  ? c->colors[i][j] & 0x7FFF
                                  : 0x8000;
        }
    }
}

static void ReadCharacter(const char* folder, const char* name) {
    Json* root = NULL;
    const Json *one, *list;
    Character *c = NULL, **bigger;
    SDL_PathInfo info;
    Shape* shape;
    char path[1100], *text;

    snprintf(path, sizeof(path), "%s/%s/sprites.json", folder, name);
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE &&
        info.size <= MANIFEST_LIMIT && (text = SDL_LoadFile(path, NULL))) {
        root = ArtJson_Parse(text);
        SDL_free(text);
    }
    if (ArtJson_Number(root, "version", 0) != 2) { // the one of Alucard is 1
        ArtJson_Free(root);
        return;
    }
    c = calloc(1, sizeof(*c));
    bigger = realloc(characters, (characterCount + 1) * sizeof(*characters));
    if (bigger) {
        characters = bigger;
    }
    if (!c || !bigger) {
        free(c);
        ArtJson_Free(root);
        return;
    }
    characters[characterCount++] = c;
    snprintf(c->folder, sizeof(c->folder), "%s/%s", folder, name);
    memset(c->colors.ramps, SHAPE_NOTHING, sizeof(c->colors.ramps));
    c->isBroken = !ReadColors(&c->colors, root);
    list = ArtJson_Get(root, "banks");
    for (one = list ? list->first : NULL; one; one = one->next) {
        c->isBroken |= !ReadBank(c, one);
    }
    c->isBroken |= !c->isSaturn && (!c->colors.paletteCount ||
                                    (!c->colors.palette && !c->isWeapon));
    list = ArtJson_Get(root, "primitive");
    one = list ? list->first : NULL;
    for (int i = 0; list && i < LEN(c->primitive); i++) {
        c->isBroken |= !one || one->kind != JSON_NUMBER || !c->isWeapon;
        c->primitive[i] = one ? (int)one->number : 0;
        one = one ? one->next : NULL;
    }
    c->sheet = ArtJson_Number(root, "sheet", 0);
    for (unsigned i = 0; c->sheet && i < c->bankCount; i++) {
        c->isBroken |= !IsOfStage(&c->banks[i]);
    }
    list = ArtJson_Get(root, "textures");
    for (one = list ? list->first : NULL; one; one = one->next) {
        c->isBroken |= !ReadTexture(c, one);
    }
    list = ArtJson_Get(root, "required");
    for (one = list ? list->first : NULL; one; one = one->next) {
        shape = one->kind == JSON_TEXT ? GetShape(c, one->text) : NULL;
        if (shape) {
            shape->isRequired = true;
        } else {
            c->isBroken = true;
        }
    }
    if (c->isBroken) {
        WARNF("spriteart: '%s' is invalid", path);
    }
    list = ArtJson_Get(root, "sprites");
    if (!list || list->kind != JSON_OBJECT) {
        WARNF("spriteart: '%s' has no sprites", path);
        c->isBroken = true;
    }
    for (one = list ? list->first : NULL; one && !c->isBroken;
         one = one->next) {
        shape = GetShape(c, one->key);
        if (!shape || shape->count || !AddShape(c, shape, one)) {
            WARNF("spriteart: %s: drawing %s is invalid", name, one->key);
        }
    }
    list = ArtJson_Get(root, "rope");
    one = list ? list->first : NULL;
    for (int i = 0; one && i < LEN(c->rope) && !c->isBroken;
         i++, one = one->next) {
        if (!AddShape(c, &c->rope[i], one)) {
            WARNF("spriteart: %s: rope %d is invalid", name, i);
        }
    }
    if (c->isSaturn) {
        CleanColors(&c->colors);
        for (int i = 0; i < SHAPE_POSES; i++) {
            CleanColors(c->shapes[i][0].colors);
        }
    }
    ArtJson_Free(root);
}

static bool HasBank(const Character* c, const Bank* bank) {
    for (unsigned i = 0; i < c->bankCount; i++) {
        if (c->banks[i].number == bank->number &&
            !SDL_strcasecmp(c->banks[i].overlay, bank->overlay)) {
            return true;
        }
    }
    return false;
}

// A bank has one owner: with two, what only the other one has stays as it was.
static void WarnOfRepeated(const Character* a, const Character* b) {
    if (a->isBroken || b->isBroken || a->sheet != b->sheet ||
        !a->primitive[2] != !b->primitive[2]) {
        return;
    }
    for (unsigned i = 0; i < a->bankCount; i++) {
        if (HasBank(b, &a->banks[i])) {
            WARNF("spriteart: '%s' and '%s' are both of the bank %s:%u, and "
                  "only one of them shows",
                  a->folder, b->folder, a->banks[i].overlay,
                  a->banks[i].number);
        }
    }
}

static SDL_EnumerationResult SDLCALL OnFolder(
    void* ignored, const char* folder, const char* name) {
    char clean[1024];
    size_t len = SDL_strlcpy(clean, folder, sizeof(clean));

    (void)ignored;
    while (len > 1 && (clean[len - 1] == '/' || clean[len - 1] == '\\')) {
        clean[--len] = '\0';
    }
    if (name[0] != '.') {
        ReadCharacter(clean, name);
    }
    return SDL_GetAtomicInt(&stopShapes) ? SDL_ENUM_SUCCESS : SDL_ENUM_CONTINUE;
}

// Every point of the smaller map is one of the original: these are numbers of
// colors, and there is nothing between two of them. The palettes that it
// names are counted from zero.
static u8* ShrinkMap(Painting* p, const u8* rgba) {
    u8* to = malloc((size_t)p->storedW * p->storedH);

    p->rowCount = 0;
    for (int y = 0; to && y < p->storedH; y++) {
        const int fromY = (y * 2 + 1) * p->h / (p->storedH * 2);

        for (int x = 0; x < p->storedW; x++) {
            const int fromX = (x * 2 + 1) * p->w / (p->storedW * 2);
            const u8 value = rgba[((size_t)fromY * p->w + fromX) * 4];
            unsigned row = 0;

            if (value != SHAPE_NOTHING) {
                while (row < p->rowCount && p->rows[row] != value >> 4) {
                    row++;
                }
                if (row == SHAPE_ROWS) {
                    free(to);
                    return NULL;
                }
                if (row == p->rowCount) {
                    p->rows[p->rowCount++] = value >> 4;
                }
            }
            to[(size_t)y * p->storedW + x] =
                value == SHAPE_NOTHING ? SHAPE_NOTHING
                                       : row * COLORS_PER_PAL + (value & 15);
        }
    }
    return to;
}

static u8* CopyMap(const Painting* p, const u8* rgba) {
    const size_t size = (size_t)p->w * p->h;
    u8* to = malloc(size);

    for (size_t i = 0; to && i < size; i++) {
        to[i] = rgba[i * 4];
    }
    return to;
}

static void LoadPainting(const Character* c, Painting* p) {
    SDL_Surface* image;
    char path[1024];
    u8* small;

    if (p->hasMap) {
        GetShapePath(path, c, p->name, ".map.png");
        image = Art_ReadPicture(path, false);
        small = image && image->w == p->w && image->h == p->h
                    ? p->light ? CopyMap(p, image->pixels)
                               : ShrinkMap(p, image->pixels)
                    : NULL;
        if (small) {
            p->map = Art_CreateTexture(
                device, SDL_GPU_TEXTUREFORMAT_R8_UNORM, p->storedW, p->storedH,
                false, small, p->storedW * p->storedH);
        }
        free(small);
        SDL_DestroySurface(image);
        if (!p->map) {
            WARNF("spriteart: '%s' does not go with its painting", path);
            return;
        }
    }
    if ((p->psx || p->light) && p->hasMap) {
        return; // it says it all
    }
    GetShapePath(path, c, p->name, ".png");
    image = Art_ReadPicture(path, !p->psx);
    if (image && image->w == p->w && image->h == p->h) {
        ReadStance(&p->stance, image->pixels, p->w, p->h, p->scale);
        small = Shrink(image->pixels, p->w, p->h, p->storedW, p->storedH, 4);
        if (small) {
            p->texture = Art_CreateTexture(
                device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, p->storedW,
                p->storedH, false, small, p->storedW * p->storedH * 4);
        }
        free(small);
    }
    if (!p->texture) {
        WARNF("spriteart: cannot read '%s': %s", path, SDL_GetError());
    }
    SDL_DestroySurface(image);
}

static int SDLCALL LoadPaintings(void* ignored) {
    unsigned i;

    (void)ignored;
    while (!SDL_GetAtomicInt(&stopShapes) &&
           (i = SDL_AddAtomicInt(&nextPainting, 1)) < toReadCount) {
        for (unsigned j = 0; j < characterCount; j++) {
            const Character* c = characters[j];

            // they are in the order of the characters
            if (c->isHere && !c->isReady) {
                if (i < c->paintingCount) {
                    LoadPainting(c, c->paintings[i]);
                    break;
                }
                i -= c->paintingCount;
            }
        }
    }
    return 0;
}

static int SDLCALL ReadShapes(void* ignored) {
    SDL_Thread* helpers[MAX_READERS - 1] = {0};
    const int readers =
        SDL_clamp(SDL_GetNumLogicalCPUCores() / 2, 1, MAX_READERS);

    (void)ignored;
    if (!hasLooked) {
        SDL_EnumerateDirectory(shapesRoot, OnFolder, NULL);
        for (unsigned i = 0; i < characterCount; i++) {
            for (unsigned j = 0; j < i; j++) {
                WarnOfRepeated(characters[j], characters[i]);
            }
        }
    } else {
        SDL_SetAtomicInt(&nextPainting, 0);
        for (int i = 0; i < readers - 1; i++) {
            helpers[i] = SDL_CreateThread(LoadPaintings, "sprite art", NULL);
        }
        LoadPaintings(NULL);
        for (int i = 0; i < readers - 1; i++) {
            SDL_WaitThread(helpers[i], NULL);
        }
    }
    SDL_SetAtomicInt(&shapesDone, 1);
    return 0;
}

static void Retire(SDL_GPUTexture** texture) {
    if (*texture && retiredCount == retiredSize) {
        const unsigned size = retiredSize * 2 + 64;
        void* bigger = realloc(retired, size * sizeof(*retired));

        if (!bigger) {
            return; // it stays until the end
        }
        retired = bigger;
        retiredSize = size;
    }
    if (*texture) {
        retired[retiredCount].texture = *texture;
        retired[retiredCount++].frames = RELEASE_AFTER;
        *texture = NULL;
    }
}

static void RetireCharacter(Character* c) {
    c->isReady = false;
    wolfCounts[WOLF_KEPT] = 0; // it can be of these
    for (unsigned i = 0; i < c->paintingCount; i++) {
        Retire(&c->paintings[i]->texture);
        Retire(&c->paintings[i]->map);
    }
}

static enum Body GetBody(void) {
    return g_PlayableCharacter == PLAYER_MARIA ? BODY_MARIA
           : g_PlayableCharacter == PLAYER_RICHTER || g_StageId == STAGE_ST0
               ? BODY_RICHTER
               : BODY_ALUCARD;
}

// The title, the ending and others have numbers past the end of the table.
static const char* GetStageName(int stage) {
    const char* name = stage >= 0 && stage <= STAGE_TOP_ALT
                           ? g_StagesLba[stage].ovlName
                           : NULL;

    return name ? name : "";
}

// In her fight Maria has the same banks as when she is the player, but with the
// numbers from 3 on: she takes the paintings of those.
#define FIGHT_BANK 3
#define BAT_BANK 2 // of the Doppelganger

static bool IsInFight(const Bank* bank) {
    return shapesStage == STAGE_CEN && Exclusivos_HasMariaFight() &&
           IsBody(bank, BODY_MARIA);
}

static void SetOwners(void) {
    memset(owners, 0, sizeof(owners));
    memset(bodyOwners, 0, sizeof(bodyOwners));
    memset(weaponOwners, 0, sizeof(weaponOwners));
    memset(primitiveOwners, 0, sizeof(primitiveOwners));
    hasNewWeapon = false;
    for (unsigned i = 0; i < characterCount; i++) {
        const Character* c = characters[i];

        for (unsigned j = 0; c->isReady && j < c->bankCount; j++) {
            const Bank* bank = &c->banks[j];

            if (IsSaturn(bank)) {
                continue; // see FindSaturn
            }
            if (IsWeapon(bank)) {
                const char* program = bank->overlay + strlen(WEAPON_PREFIX);

                for (int hand = 0; hand < 2; hand++) {
                    if (strtoul(program, NULL, 10) != weaponPrograms[hand]) {
                        continue;
                    }
                    if (c->primitive[2]) {
                        primitiveOwners[hand] = c;
                    } else {
                        weaponOwners[hand][bank->number - 1] = c;
                    }
                }
            } else if (!strcmp(bank->overlay, "dra")) {
                owners[0][bank->number] = c;
            } else if (IsBody(bank, shapesBody) || IsServantHere(bank)) {
                bodyOwners[bank->number - SHAPE_BANKS] = c;
            } else if (IsInFight(bank)) {
                owners[1][bank->number - SHAPE_BANKS + FIGHT_BANK] = c;
            } else if (
                !SDL_strcasecmp(bank->overlay, GetStageName(shapesStage))) {
                owners[c->sheet ? 2 : 1][bank->number] = c;
            }
        }
    }
}

static size_t SetPaintingSize(Painting* p, int scale, bool isFinal) {
    int w = p->w, h = p->h;

    if (!p->sharp && !p->light) {
        w = SDL_clamp(SDL_lroundf(p->w / p->scale[0] * scale), 1, p->w);
        h = SDL_clamp(SDL_lroundf(p->h / p->scale[1] * scale), 1, p->h);
    }
    if (isFinal) {
        p->storedW = w;
        p->storedH = h;
    }
    return (size_t)w * h *
           (p->light || (p->psx && p->hasMap) ? 1
            : p->hasMap                       ? 5
                                              : 4);
}

static size_t SetShapesSize(int scale, bool isFinal) {
    size_t bytes = 0;

    for (unsigned i = 0; i < characterCount; i++) {
        Character* c = characters[i];

        for (unsigned j = 0; c->isHere && j < c->paintingCount; j++) {
            bytes +=
                SetPaintingSize(c->paintings[j], scale, isFinal && !c->isReady);
        }
        if (c->isHere && isFinal) {
            c->storedScale = scale;
        }
    }
    return bytes;
}

// The four stages have the name of their files in the overlay: "rstage16"
static bool IsSaturnHere(const Bank* bank) {
    const char* stage = SaturnStageOverlay(shapesStage);
    const bool isInverted = bank->overlay[0] == 'r';

    return IsSaturn(bank) && stage && (stage[0] == 'r') == isInverted &&
           !strcmp(stage + strlen(stage) - 2, bank->overlay + 3 + isInverted);
}

// What a stage needs, once it is known which one it is.
static bool ChooseShapes(void) {
    const int wanted =
        SDL_clamp(Psyz_VideoGetInternalResolution(), 1, MAX_SCALE);
    int scale = wanted;
    size_t bytes;

    shapesStage = g_StageId;
    shapesBody = GetBody();
    shapesServant = g_Servant;
    shapesScale = wanted;
    for (unsigned i = 0; i < characterCount; i++) {
        Character* c = characters[i];

        c->isHere = false;
        for (unsigned j = 0; !c->isBroken && j < c->bankCount; j++) {
            c->isHere |=
                c->isWeapon || !strcmp(c->banks[j].overlay, "dra") ||
                IsBody(&c->banks[j], shapesBody) ||
                IsServantHere(&c->banks[j]) ||
                IsSaturnHere(&c->banks[j]) || IsInFight(&c->banks[j]) ||
                !SDL_strcasecmp(c->banks[j].overlay, GetStageName(shapesStage));
        }
    }
    while ((bytes = SetShapesSize(scale, false)) > SHAPE_BUDGET && scale > 1) {
        scale--;
    }
    if (bytes > SHAPE_BUDGET) {
        WARNF("spriteart: the drawings of %s do not fit in the memory",
              GetStageName(shapesStage));
    }
    toReadCount = 0;
    for (unsigned i = 0; i < characterCount; i++) {
        Character* c = characters[i];

        c->isHere &= bytes <= SHAPE_BUDGET;
        if (c->isReady && (!c->isHere || c->storedScale != scale)) {
            RetireCharacter(c);
        }
        if (c->isHere && !c->isReady) {
            toReadCount += c->paintingCount;
        }
    }
    SetShapesSize(scale, true);
    SetOwners(); // the ones that this stage shares with the one before
    INFOF("spriteart: %s: %u pictures to read at %dx, %zu bytes of textures "
          "in all",
          GetStageName(shapesStage), toReadCount, scale, bytes);
    return toReadCount;
}

// False if some picture of it could not be read
static bool IsComplete(const Shape* s) {
    for (unsigned i = 0; i < s->count; i++) {
        const Painting* p = s->paintings[i];

        // the map is enough only for what has no colors of its own
        if (!p->texture && !((p->psx || p->light) && p->map)) {
            return false;
        }
    }
    return true;
}

static void AcceptShapes(void) {
    for (unsigned i = 0; i < characterCount; i++) {
        Character* c = characters[i];
        unsigned drawn = 0;

        if (!c->isHere || c->isReady) {
            continue;
        }
        for (unsigned j = 0; j < SHAPE_POSES * 2; j++) {
            Shape* s = &c->shapes[j / 2][j & 1];

            if (!IsComplete(s)) {
                s->count = 0;
            }
            drawn += s->count != 0;
            // new and old in turns would be worse than old
            if (s->isRequired && !s->count) {
                WARNF("spriteart: %s: drawing %u%s is missing", c->folder,
                      j / 2, j & 1 ? "+" : "");
                c->isBroken = true;
            }
        }
        if (!IsComplete(&c->rope[0]) || !IsComplete(&c->rope[1])) {
            c->rope[0].count = c->rope[1].count = 0;
        }
        if (c->isBroken) {
            RetireCharacter(c);
            c->isHere = false;
            continue;
        }
        c->isReady = true;
        INFOF("spriteart: %s: %u drawings", c->folder, drawn);
    }
    SetOwners();
}

static bool StartShapes(void) {
    SDL_SetAtomicInt(&shapesDone, 0);
    shapesWorker = SDL_CreateThread(ReadShapes, "sprite art", NULL);
    return shapesWorker != NULL;
}

// All of the wolf in a picture of its own, so that its parts do not show
// through one another. No pass can be open.
SDL_GPUTexture* SpriteArt_DrawWolf(
    const PsyzDrawTarget_SDL3GPU* t, unsigned list) {
    const unsigned frame = list < BENT_FIRST ? wolfFrames[list] : 0;
    const int scale = t->scale, size = WOLF_SIZE * scale;
    typeof(wolfPictures[0])* p = &wolfPictures[scale == 1];

    if (list >= BENT_FIRST) {
        return DrawBent(t, list - BENT_FIRST);
    }
    if (p->texture && p->scale != scale) {
        Retire(&p->texture);
    }
    if (!p->texture) {
        const SDL_GPUTextureCreateInfo info = {
            .type = SDL_GPU_TEXTURETYPE_2D,
            .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
            .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET |
                     SDL_GPU_TEXTUREUSAGE_SAMPLER,
            .width = size,
            .height = size,
            .layer_count_or_depth = 1,
            .num_levels = 1,
        };

        p->texture = SDL_CreateGPUTexture(device, &info);
        p->scale = scale;
        p->frame = frame - 1;
    }
    if (!p->texture) {
        return NULL;
    }
    if (p->frame != frame) {
        const PsyzDrawTarget_SDL3GPU picture = {
            .cmd = t->cmd,
            .texture = p->texture,
            .w = size,
            .h = size,
            .area = {0, 0, size, size},
            .scale = scale,
        };
        const SDL_GPUColorTargetInfo clear = {
            .texture = p->texture,
            .clear_color = {0, 0, 0, 1}, // all that is in it adds up later
            .load_op = SDL_GPU_LOADOP_CLEAR,
            .store_op = SDL_GPU_STOREOP_STORE,
        };
        SDL_GPURenderPass* pass =
            SDL_BeginGPURenderPass(t->cmd, &clear, 1, NULL);

        if (!pass) {
            return NULL;
        }
        SDL_EndGPURenderPass(pass);
        for (unsigned i = 0; i < wolfCounts[list]; i++) {
            SpriteShape_Draw(&picture, &wolfLayers[list][i].quad);
        }
        p->frame = frame;
    }
    return p->texture;
}

// and that picture where the game wants it
static void DrawWolf(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    SpriteDrawQuad quad = *(const SpriteDrawQuad*)data;

    quad.picture = SpriteArt_DrawWolf(t, wolfDrawn);
    if (quad.picture) {
        SpriteDraw_Draw(t, &quad);
    }
}

static int OnShape(const u_long* words, int available, void* ignored) {
    const unsigned buffer = (words[0] >> 23) & 1;
    const unsigned n = words[0] & 0x7FFFFF;

    (void)ignored;
    if (available < 1 || n >= shapeCounts[buffer]) {
        return 0;
    }
    if (shapeCommands[buffer][n].isWolf) {
        wolfDrawn = !buffer;
        Psyz_Draw_SDL3GPU(DrawWolf, &shapeCommands[buffer][n].quad.quad);
    } else {
        SpriteShape_Submit(&shapeCommands[buffer][n].quad);
    }
    return 1;
}

static void SaveUses(void) {
    const char* path = getenv("SOTN_SPRITES_USES");
    FILE* f = path && useCount ? fopen(path, "w") : NULL;

    if (!f) {
        return;
    }
    fprintf(f, "bank pose layer palette flip turned blend instant new draws\n");
    for (unsigned i = 0; i < useCount; i++) {
        const ShapeUse* u = &uses[i];

        fprintf(f, "%s %d %s %x %d %d %d %d %d %u\n", u->bank, u->pose,
                u->layer ? "+" : "-", u->palette, u->flip, u->turned, u->blend,
                u->instant, u->isNew, u->draws);
    }
    fclose(f);
}

bool IsScreenBlack(void); // 624DC.c

static void UpdateShapes(void) {
    static bool wasHidden;
    bool isHidden, waits = getenv("SOTN_SPRITES_WAIT") != NULL;
    const char* root = getenv("SOTN_SPRITES_ROOT");

    for (unsigned i = 0; i < retiredCount;) {
        if (--retired[i].frames > 0) {
            i++;
        } else {
            SDL_ReleaseGPUTexture(device, retired[i].texture);
            retired[i] = retired[--retiredCount];
        }
    }
    if (++shapesFrame % 60 == 0) {
        SaveUses();
    }
    // the ones of the Saturn come from far, with a black screen in between:
    // like the art of the rooms, wait if it is about to end without them
    isHidden = IsScreenBlack();
    waits |= wasHidden && !isHidden && SaturnStageOverlay(g_StageId) != NULL;
    wasHidden = isHidden;
    do {
        if (shapesWorker) {
            if (!waits && !SDL_GetAtomicInt(&shapesDone)) {
                return;
            }
            SDL_WaitThread(shapesWorker, NULL);
            shapesWorker = NULL;
            if (hasLooked) {
                AcceptShapes();
            }
            hasLooked = true;
        }
        if (!enabled || !device) {
            return;
        }
        if (!hasLooked) {
            snprintf(shapesRoot, sizeof(shapesRoot), "%s",
                     root && *root ? root : SHAPES_ROOT);
            if (!SpriteDraw_Init(device)) {
                hasLooked = true; // and found nothing
                return;
            }
            Psyz_GpuRegisterCommandHandler(SPRITESHAPE_OPCODE, OnShape, NULL);
        } else if (!characterCount ||
                   (g_StageId == shapesStage && GetBody() == shapesBody &&
                    g_Servant == shapesServant &&
                    shapesScale == SDL_clamp(Psyz_VideoGetInternalResolution(),
                                             1, MAX_SCALE))) {
            return;
        } else if (!ChooseShapes()) {
            return;
        }
    } while (StartShapes() && waits);
}

static bool HasShapes(void) { return !hasLooked || characterCount; }

static void ForgetWhole(void) { wholes[0].layer.shape = NULL; }

static const EffectView* ViewShapes(unsigned page, unsigned clut) {
    static EffectView view;
    const typeof(wholes[0])* w = &wholes[page == EFFECTART_BOSS_PAGE];
    const Shape* s = w->layer.shape;
    const Painting* p;
    unsigned normal; // the palette that it is painted for

    if (page == EFFECTART_BOSS_PAGE && g_StageId != STAGE_BO6 && !HasDouble()) {
        return NULL;
    }
    if (page == EFFECTART_WOLF_PAGE) {
        // as in the frame before, see AddWolf
        const unsigned last = g_CurrentBuffer != &g_GpuBuffers[1];
        const bool isNow =
            wolfCounts[last] && !isWolfOld[last] && isWolfWhole[last];
        const unsigned list = isNow ? last : WOLF_KEPT;

        if (PLAYER.animSet != WOLF_BANK || !wolfCounts[list]) {
            return NULL;
        }
        view = (EffectView){
            .look = {.pixel = {1.0f / WOLF_SIZE, 1.0f / WOLF_SIZE}},
            .isWolf = true,
            .wolf = list,
            .corner = {{0, WOLF_TOP},
                       {WOLF_SIZE, WOLF_TOP},
                       {0, WOLF_TOP + WOLF_SIZE}},
            .box = {PLAYER.facingLeft ? 0x14 : 0x2C, WOLF_TOP + 0x18,
                    PLAYER.facingLeft ? 0x14 : 0x2C, WOLF_TOP + 0x18},
        };
        view.box[0] += D_8013AEBC[2];
        view.box[1] += D_8013AEBC[3];
        view.box[2] += D_8013AEBC[0];
        view.box[3] += D_8013AEBC[1];
        return &view;
    }
    if (!s || !w->layer.painting->texture || w->copy.state != COPY_WHOLE) {
        return NULL;
    }
    p = w->layer.painting;
    view = (EffectView){0};
    view.look = (SpriteDrawQuad){
        .picture = p->texture, .sharp = s->sharp, .psx = s->psx};
    normal = w->layer.colors->palette & 0x7FFF;
    if (HasDouble() && page == EFFECTART_BOSS_PAGE && clut == PAL_DOUBLE) {
        normal = PAL_DOUBLE; // that has the same colors
    }
    if (s->psx && EffectArt_GetLabPalette()) {
        normal = EffectArt_GetLabPalette();
    }
    if (clut != normal &&
        (s->psx || !SpriteArt_SetTones(&view.look, clut))) {
        return NULL;
    }
    view.look.pixel[0] = s->scale[0] / p->w;
    view.look.pixel[1] = s->scale[1] / p->h;
    EffectView_Place(&view, 4 - w->layer.left, 1 - w->layer.top, s->anchor,
                     s->scale);
    view.box[0] = 4;
    view.box[1] = 1;
    view.box[2] = 4 + w->layer.right - w->layer.left;
    view.box[3] = 1 + w->layer.bottom - w->layer.top;
    if (w == wholes) {
        BendView(&view, view.corner[0][0], view.corner[0][1],
                 4 - w->layer.left, 1 - w->layer.top);
    }
    return &view;
}

static void DestroyShapes(void) {
    SDL_SetAtomicInt(&stopShapes, 1);
    if (shapesWorker) {
        SDL_WaitThread(shapesWorker, NULL);
        shapesWorker = NULL;
    }
    SaveUses();
    Psyz_GpuRegisterCommandHandler(SPRITESHAPE_OPCODE, NULL, NULL);
    for (unsigned i = 0; i < characterCount; i++) {
        FreeCharacter(characters[i]);
    }
    free(characters);
    for (unsigned i = 0; i < retiredCount; i++) {
        SDL_ReleaseGPUTexture(device, retired[i].texture);
    }
    free(retired);
    for (int i = 0; i < LEN(wolfPictures); i++) {
        SDL_ReleaseGPUTexture(device, wolfPictures[i].texture);
        wolfPictures[i].texture = NULL;
        for (int j = 0; j < BENT_COUNT; j++) {
            SDL_ReleaseGPUTexture(device, bentPictures[i][j].texture);
            bentPictures[i][j].texture = NULL;
        }
    }
    characters = NULL;
    retired = NULL;
    characterCount = retiredCount = retiredSize = 0;
    hasLooked = false;
    shapesStage = -1;
    memset(owners, 0, sizeof(owners));
    memset(weaponOwners, 0, sizeof(weaponOwners));
    memset(primitiveOwners, 0, sizeof(primitiveOwners));
    memset(bodyOwners, 0, sizeof(bodyOwners));
    memset(wholes, 0, sizeof(wholes));
    memset(wolfCounts, 0, sizeof(wolfCounts));
    hasNewWeapon = true; // the hands still hold them
    SDL_SetAtomicInt(&stopShapes, 0);
}

// The game has just put the code of another weapon in that hand: from now on
// its banks are of that one.
void SpriteArt_SetWeapon(int hand, unsigned program) {
    weaponPrograms[hand] = program;
    hasNewWeapon = true;
}

// Richter and Maria have their bodies in the banks and the pictures that are
// of the weapons of Alucard.
static bool HasWeapons(void) { return GetBody() == BODY_ALUCARD; }

// The hand of an entity that is of a weapon, or -1.
static int GetHand(const Entity* entity) {
    const unsigned bank = (entity->animSet & 0x7FFF) - SHAPE_BANKS;

    return (entity->animSet & 0x8000) && bank < 2 * WEAPON_BANKS &&
                   HasWeapons()
               ? (int)(bank / WEAPON_BANKS)
               : -1;
}

static const Character* GetOwner(const Entity* entity) {
    const unsigned bank = entity->animSet & 0x7FFF;
    const bool isStage = (entity->animSet & 0x8000) != 0;
    const int hand = GetHand(entity);

    if (hand >= 0) {
        return weaponOwners[hand][bank % WEAPON_BANKS];
    }
    if (isStage && IsOfPlayer(bank)) {
        // the same with who the player is
        return bank < SHAPE_BANKS + BODY_BANKS && GetBody() == shapesBody &&
                       (shapesBody != BODY_ALUCARD ||
                        g_Servant == shapesServant)
                   ? bodyOwners[bank - SHAPE_BANKS]
                   : NULL;
    }
    // the stage can change while the paintings of another are being read
    if (bank >= STAGE_BANKS || (isStage && g_StageId != shapesStage)) {
        return NULL;
    }
    if (isStage && owners[2][bank] && owners[2][bank]->sheet == entity->unk5A) {
        return owners[2][bank];
    }
    return owners[isStage][bank];
}

// Before the entities are drawn, also with the replacement off.
static void ObserveShapes(void) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];

    if (isWolfWhole[!buffer] && !isWolfOld[!buffer]) {
        wolfCounts[WOLF_KEPT] = wolfCounts[!buffer];
        wolfFrames[WOLF_KEPT] = wolfFrames[!buffer];
        memcpy(wolfLayers[WOLF_KEPT], wolfLayers[!buffer],
               wolfCounts[!buffer] * sizeof(wolfLayers[0][0]));
    }
    if (!hasSaturn) {
        shapeCounts[buffer] = 0;
    }
    hasSaturn = false;
    wolfCounts[buffer] = ropeCounts[buffer] = 0;
    bentCounts[buffer] = 0;
    isWolfOld[buffer] = isWolfWhole[buffer] = false;
    wholes[0].hasRing = wholes[1].hasRing = false; // until they are drawn
    wolfFrames[buffer] = shapesFrame;
    if (!characterCount) {
        return;
    }
    if (hasNewWeapon && hasLooked) {
        SetOwners();
    }
    for (int i = 0; i < TOTAL_ENTITY_COUNT; i++) {
        const Entity* e = &g_Entities[i];
        const u32 key = (u32)(u16)e->animSet << 16 | (e->animCurFrame & 0x7FFF);

        if (key != shapeAges[i].key ||
            (s32)(g_GameTimer - shapeAges[i].entered) < 0) {
            shapeAges[i] = (ShapeAge){.key = key, .entered = g_GameTimer};
        }
    }
}

static const Painting* PickPainting(const Shape* shape, int entity) {
    const u32 age = g_GameTimer - shapeAges[entity].entered;

    return shape->paintings[age < shape->count ? age : shape->count - 1];
}

// Notes for the tests how many times each thing was drawn, old or new.
static void CountUse(const Entity* e, int layer, bool isNew, int instant) {
    static int wanted = -1;
    ShapeUse use = {
        .pose = e->animCurFrame & 0x7FFF,
        .layer = layer,
        .instant = instant,
        .palette = e->palette,
        .flip = e->facingLeft,
        .turned = (e->drawFlags & TURNED) != 0,
        .blend = e->blendMode ? e->blendMode & BLEND_QUARTER : -1,
        .isNew = isNew};
    unsigned i;

    if (wanted < 0) {
        wanted = getenv("SOTN_SPRITES_USES") != NULL;
    }
    if (!wanted) {
        return;
    }
    if (GetHand(e) >= 0) {
        snprintf(use.bank, sizeof(use.bank), WEAPON_PREFIX "%u:%d",
                 weaponPrograms[GetHand(e)], (e->animSet & 1) + 1);
    } else if ((u16)e->animSet == ANIMSET_OVL(SERVANT_BANK) &&
               GetBody() == BODY_ALUCARD) {
        snprintf(use.bank, sizeof(use.bank), SERVANT_PREFIX "%d:%d",
                 (g_Servant - 1) & 7, SERVANT_BANK);
    } else {
        const char* overlay =
            !(e->animSet & 0x8000)            ? "dra"
            : IsOfPlayer(e->animSet & 0x7FFF) ? bodyNames[GetBody()]
                                              : GetStageName(shapesStage);

        snprintf(use.bank, sizeof(use.bank), "%.8s:%d",
                 overlay ? overlay : "", e->animSet & 0x7FFF);
    }
    for (i = 0; i < useCount; i++) {
        const ShapeUse* u = &uses[i];

        if (!strcmp(u->bank, use.bank) && u->pose == use.pose &&
            u->layer == use.layer && u->instant == use.instant &&
            u->palette == use.palette && u->flip == use.flip &&
            u->turned == use.turned && u->blend == use.blend &&
            u->isNew == use.isNew) {
            break;
        }
    }
    if (i == useCount) {
        ShapeUse* bigger = realloc(uses, (useCount + 1) * sizeof(*uses));

        if (!bigger) {
            return;
        }
        uses = bigger;
        uses[useCount++] = use;
    }
    uses[i].draws++;
}

static const ShapeColors* GetColors(const Character* c, const Shape* s) {
    return s->colors ? s->colors : &c->colors;
}

static const u16* GetPalette(unsigned n) {
    if (saturnColors) {
        return saturnColors[n % SHAPE_OFFSETS];
    }
    return EffectArt_GetColors(n);
}

// The ones of light come straight from the palette, whatever it has.
static bool SetLightColors(
    SpriteShapeQuad* q, enum ShapeLight light, unsigned clut) {
    if (clut >= CLUT_COUNT) {
        return false;
    }
    q->quad.mode =
        light == LIGHT_RAMP ? SPRITE_SHAPE_RAMP : SPRITE_SHAPE_REGIONS;
    memset(q->pairs, 0, sizeof(q->pairs));
    for (int i = 0; i < COLORS_PER_PAL; i++) {
        q->pairs[i] = (u32)GetPalette(clut)[i] << 16;
    }
    return true;
}

// as CleanColors leaves the ones that were not given
static bool IsBlank(const u16* colors) {
    int i;

    for (i = 1; i < COLORS_PER_PAL && colors[i] == 0x8000; i++) {
    }
    return i == COLORS_PER_PAL;
}

// All of it with the colors of a hit
static void SetHurtColors(SpriteShapeQuad* q, const u16* now, bool isShadow) {
    static const u8 numbers[2][5] = {{1, 2, 3, 4, 5}, {7, 7, 14, 6, 5}};
    u16 tones[5];

    // as SetColors does, without the outline: color 10 is in the body
    for (int i = 0; i < 5; i++) {
        const u16 color = now[numbers[isShadow][i]];
        int j = i;

        for (; j && Brightness(tones[j - 1]) > Brightness(color); j--) {
            tones[j] = tones[j - 1];
        }
        tones[j] = color;
    }
    for (int i = 0; i < 5; i++) {
        SetColor(q->quad.colors[i], tones[i]);
    }
    q->quad.mode = SPRITE_DRAW_TONES;
}

// How far the palettes of Maria, 0x114 to 0x11E, are when she is fought.
static unsigned GetFightPalette(unsigned palette) {
    return palette >= PAL_FLAG(0x240) && palette <= PAL_FLAG(0x24A) &&
                   shapesStage == STAGE_CEN && Exclusivos_HasMariaFight()
               ? 0x240 - 0x114
               : 0;
}

// The colors of this moment, if the painting can take them.
// hand is -1 for what is not a weapon.
static bool SetShapeColors(SpriteShapeQuad* q, const ShapeColors* c,
                           const Painting* p, unsigned palette, int hand) {
    const unsigned first = palette & 0x7FFF;
    const bool isHurt =
        (palette & PAL_UNK_FLAG) && first >= PAL_CC_FIRE_EFFECT &&
        first <= PAL_CC_BLUE_EFFECT_B;
    // Richter turns into a shadow while the guardians give him their power:
    // everything of him is the same dark blue, lighter or darker
    const bool isShadow =
        (palette & PAL_UNK_FLAG) && first == PAL_UNK_13D && hand < 0;
    // as in the lists of the character, which have 16 bits: the Chakram takes a
    // palette of Alucard, that comes before the ones of the weapons
    const u16 listed = hand < 0
                           ? palette - GetFightPalette(palette)
                           : palette - WEAPON_PALETTE - hand * N_WEAPON_PAL;
    bool isListed = isHurt || palette == PAL_FLAG(PAL_FILL_WHITE),
         isOwn = false, isSame = true;

    q->quad.mode = SPRITE_DRAW_PAINTED;
    if (p->psx && !p->hasMap) {
        // for the lab: the same whatever happens, or only for one palette
        return !EffectArt_GetLabPalette() || first == EffectArt_GetLabPalette();
    }
    for (unsigned i = 0; i < c->paletteCount; i++) {
        isOwn |= c->palettes[i] == listed;
    }
    isListed |= isOwn || saturnColors != NULL;
    if (!isListed || first >= CLUT_COUNT) {
        return false;
    }
    if (palette == PAL_FLAG(PAL_FILL_WHITE) && !p->psx) {
        SpriteArt_SetTones(&q->quad, first); // black is white too
        return true;
    }
    // the Cave Troll has its symbols in the colors of a hit, that he lists
    if (((isHurt && !isOwn) || isShadow) && !p->psx) {
        SetHurtColors(q, GetPalette(first), isShadow);
        return true;
    }
    if (!p->hasMap && saturnColors) {
        // another one of its kind, with other colors, stays as it was
        return IsBlank(c->colors[0]) ||
               !memcmp(c->colors[0], saturnColors[0], sizeof(c->colors[0]));
    }
    if (!p->hasMap) {
        // what is not of a hand has the same colors for both
        return listed == c->palette || (hand >= 0 && first < WEAPON_PALETTE);
    }
    memset(q->ramps, 0xFF, sizeof(q->ramps));
    for (unsigned row = 0; row < p->rowCount; row++) {
        const unsigned offset = p->rows[row];
        const unsigned clut = first + (palette & PAL_UNK_FLAG ? 0 : offset);
        const u16* was = c->colors[offset];
        const u16* now;

        if (clut >= CLUT_COUNT) {
            return false;
        }
        now = GetPalette(clut);
        isSame &= !memcmp(was, now, COLORS_PER_PAL * sizeof(u16));
        for (int i = 0; i < COLORS_PER_PAL; i++) {
            const u8* ramp = c->ramps[offset][i];
            unsigned next[2] = {SHAPE_NOTHING, SHAPE_NOTHING};

            for (int j = 0; j < 2; j++) {
                if (ramp[j] >> 4 == offset) {
                    next[j] = row * COLORS_PER_PAL + (ramp[j] & 15);
                }
            }
            q->pairs[row * COLORS_PER_PAL + i] = was[i] | (u32)now[i] << 16;
            q->ramps[row * COLORS_PER_PAL + i] = next[0] | next[1] << 8;
        }
    }
    if (p->psx || !isSame) {
        q->quad.mode = SPRITE_SHAPE_MAP;
    }
    return true;
}

static ShapeCommand* GetCommand(int ahead) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    const unsigned n = shapeCounts[buffer] + ahead;

    if (n >= SHAPE_COMMANDS) {
        return NULL;
    }
    shapeCommands[buffer][n].quad.quad.bend.count = 0; // see BendWhole
    return &shapeCommands[buffer][n];
}

// The whip of Richter: which of the 15 is this one, or -1. The game makes them
// one after the other, first the ones from his hand to the ball, every two
// points, and then the ones that go in between.
static int GetLink(int index) {
    const Entity* e = &g_Entities[index];
    const int pose = e->animCurFrame & 0x7FFF, link = e->params & 0xFF;
    const unsigned bank = (u16)e->animSet;
    const bool isWhip =
        (bank == ANIMSET_OVL(18) && GetBody() == BODY_RICHTER) ||
        (bank == ANIMSET_OVL(3) && g_StageId == STAGE_BO6);

    return isWhip && (pose == WHIP_LINK || pose == WHIP_BALL) &&
                   link < WHIP_LENGTH && index >= link &&
                   index - link + WHIP_LENGTH <= TOTAL_ENTITY_COUNT
               ? link
               : -1;
}

// Its place in the chain, counted from the hand
static int GetLinkOrder(int link) {
    const int last = WHIP_LENGTH / 2;

    return link <= last ? link * 2 : (link - last) * 2 - 1;
}

// Where the rope comes out of the handle, and which way
static void PlaceRing(
    const Entity* e, const Shape* s, float ring[2], float way[2]) {
    const int side = e->facingLeft ? -1 : 1;

    ring[0] = e->posX.i.hi + s->ring[0] * side;
    ring[1] = e->posY.i.hi + s->ring[1];
    way[0] = SDL_cosf(s->way) * side;
    way[1] = SDL_sinf(s->way);
}

// It is in the painting of his body or in the one of his arm.
static bool GetRing(const Entity* first, float ring[2], float way[2]) {
    const typeof(wholes[0])* w =
        &wholes[(u16)first->animSet != ANIMSET_OVL(18)];

    if (w->hasRing) {
        memcpy(ring, w->ring, sizeof(w->ring));
        memcpy(way, w->way, sizeof(w->way));
        return true;
    }
    for (int i = 0; i < TOTAL_ENTITY_COUNT; i++) {
        const Entity* e = &g_Entities[i];
        const int pose = e->animCurFrame & 0x7FFF;
        const Character* c = e->animSet == first->animSet ? GetOwner(e) : NULL;

        if (c && pose && pose < WHIP_LINK && c->shapes[pose][0].count &&
            c->shapes[pose][0].hasRing) {
            PlaceRing(e, &c->shapes[pose][0], ring, way);
            return true;
        }
    }
    return false;
}

typedef struct {
    int first; // of the 15: the ones before are inside of the handle
    int count;
    float at[ROPE_SECTIONS][2], length[ROPE_SECTIONS]; // from the handle
    int edges[WHIP_LENGTH + 1]; // where the part of each of them starts
    float way[2];               // of the end of it
} Rope;

static void SetWay(float way[2], const float from[2], const float to[2]) {
    const float x = to[0] - from[0], y = to[1] - from[1];
    const float length = SDL_sqrtf(x * x + y * y);

    if (length > 0.01f) { // or as it was
        way[0] = x / length;
        way[1] = y / length;
    }
}

// The curve that goes from the handle to the end of the whip by all of the 15,
// in points as seen. Close to his hand they are one over the other in any
// order, and none of that can show.
static void LayRope(const Entity* first, Rope* rope) {
    static float line[ROPE_LEAD + ROPE_SECTIONS][2];
    float points[WHIP_LENGTH][2], place[WHIP_LENGTH], ring[2], way[2];
    float total = 0, step;
    const bool hasRing = GetRing(first, ring, way);
    const int from = hasRing ? 2 : 0, last = WHIP_LENGTH - 1;

    rope->first = from;
    for (int i = from; i <= last; i++) {
        const Entity* e = first + i / 2 + (i & 1 ? WHIP_LENGTH / 2 + 1 : 0);
        const float part = SDL_clamp(1 - (i - 2) / 6.0f, 0, 1);

        points[i][0] = e->posX.val / 65536.0f;
        points[i][1] = e->posY.val / 65536.0f;
        if (hasRing) { // less and less in the ones that follow
            points[i][0] += (ring[0] - first[1].posX.val / 65536.0f) * part;
            points[i][1] += (ring[1] - first[1].posY.val / 65536.0f) * part;
        }
        points[i][0] *= POINT_WIDTH;
        if (hasRing) {
            // and none of the first ones is back over the handle
            const float ahead = (points[i][0] - points[from][0]) * way[0] +
                                (points[i][1] - points[from][1]) * way[1];

            points[i][0] -= way[0] * SDL_min(ahead, 0) * part;
            points[i][1] -= way[1] * SDL_min(ahead, 0) * part;
        }
        if (i > from) {
            const float x = points[i][0] - points[i - 1][0];
            const float y = points[i][1] - points[i - 1][1];

            total += SDL_sqrtf(x * x + y * y);
        }
        place[i] = total;
    }
    rope->count = SDL_clamp((int)(total / ROPE_STEP) + 2, 2, ROPE_SECTIONS);
    for (int i = 0, next = from + 1; i < rope->count; i++) {
        const float at = total * i / (rope->count - 1);
        float part;

        while (next < last && place[next] < at) {
            next++;
        }
        part = place[next] - place[next - 1];
        part = part > 0 ? SDL_min((at - place[next - 1]) / part, 1) : 1;
        for (int j = 0; j < 2; j++) {
            line[ROPE_LEAD + i][j] =
                points[next - 1][j] +
                (points[next][j] - points[next - 1][j]) * part;
        }
    }
    step = total / (rope->count - 1);
    for (int i = 0; i < ROPE_LEAD; i++) {
        const int far = ROPE_LEAD - i;
        const float* other = line[ROPE_LEAD + SDL_min(far, rope->count - 1)];

        for (int j = 0; j < 2; j++) {
            line[i][j] = hasRing ? points[from][j] - way[j] * step * far
                                 : points[from][j] * 2 - other[j];
        }
    }
    for (int n = 0; n < ROPE_SOFTNESS; n++) {
        float before[2] = {line[0][0], line[0][1]};

        for (int i = 1; i < ROPE_LEAD + rope->count - 1; i++) {
            for (int j = 0; j < 2; j++) {
                const float was = line[i][j];

                line[i][j] = (before[j] + was * 2 + line[i + 1][j]) / 4;
                before[j] = was;
            }
        }
    }
    for (int i = 0; i < rope->count; i++) {
        // and it still comes out of the same place
        const float part = SDL_max(1 - i * step / 2.5f, 0);

        for (int j = 0; j < 2; j++) {
            rope->at[i][j] =
                line[ROPE_LEAD + i][j] +
                (points[from][j] - line[ROPE_LEAD][j]) * part * part;
        }
    }
    rope->length[0] = 0;
    for (int i = 1; i < rope->count; i++) {
        const float x = rope->at[i][0] - rope->at[i - 1][0];
        const float y = rope->at[i][1] - rope->at[i - 1][1];

        rope->length[i] = rope->length[i - 1] + SDL_sqrtf(x * x + y * y);
    }
    for (int i = from; i <= last; i++) {
        const float middle = i > from ? (place[i - 1] + place[i]) / 2 : 0;

        rope->edges[i] =
            total > 0 ? SDL_lroundf(middle / total * (rope->count - 1)) : 0;
    }
    rope->edges[last + 1] = rope->count - 1;
    rope->way[0] = first->facingLeft ? -1 : 1;
    rope->way[1] = 0;
    SetWay(rope->way, rope->at[SDL_max(rope->count - 8, 0)],
           rope->at[rope->count - 1]);
}

static bool HasWhip(const Entity* e) {
    const u16 bank = e == &PLAYER ? ANIMSET_OVL(18) : ANIMSET_OVL(3);

    for (int i = 0; i < TOTAL_ENTITY_COUNT; i++) {
        if ((u16)g_Entities[i].animSet == bank && GetLink(i) == 0) {
            return true;
        }
    }
    return false;
}

// Richter as a boss leaves his whip without a palette in the last frame of the
// attack, and the PS1 shows it in the colors of the stage.
static unsigned GetWhipPalette(int index, unsigned palette) {
    return !palette && g_StageId == STAGE_BO6 && GetLink(index) >= 0
               ? PAL_FLAG(0x238)
               : palette;
}

// Is there a painting for this layer of the entity, with that palette?
static bool FindPainting(
    SpriteShapeQuad* q, int index, int layer, unsigned palette) {
    const Entity* e = &g_Entities[index];
    const Character* c = GetOwner(e);
    const unsigned pose = e->animCurFrame & 0x7FFF;
    FoundLayer* f = &found[layer];

    f->shape = NULL;
    if (!enabled || !c || pose >= SHAPE_POSES || f->right <= f->left ||
        f->bottom <= f->top) {
        return false;
    }
    f->shape = c->rope[0].count && GetLink(index) >= 0
                   ? &c->rope[pose == WHIP_BALL]
                   : &c->shapes[pose][layer];
    if (!f->shape->count) {
        f->shape = NULL;
        return false;
    }
    f->painting = PickPainting(f->shape, index);
    f->colors = GetColors(c, f->shape);
    if (f->shape->light) {
        return SetLightColors(
            q, f->shape->light,
            (palette & 0x7FFF) + (palette & PAL_UNK_FLAG ? 0 : f->shape->row));
    }
    if (!f->painting->psx) {
        palette = GetWhipPalette(index, palette);
    }
    return SetShapeColors(q, f->colors, f->painting, palette, GetHand(e));
}

// The command keeps what it finds, and AddLayer has to come next.
static bool FindLayer(int index, int layer, int ahead) {
    const Entity* e = &g_Entities[index];
    const Character* c = GetOwner(e);
    ShapeCommand* command = GetCommand(ahead);
    const FoundLayer* f = &found[layer];
    const bool isFound =
        command && FindPainting(&command->quad, index, layer, (u16)e->palette);

    if (enabled && c) {
        CountUse(e, layer, isFound,
                 isFound ? (int)SDL_min(g_GameTimer - shapeAges[index].entered,
                                        f->shape->count - 1)
                         : 0);
    }
    return isFound;
}

// What the original would draw, for the tests.
static void TracePieces(
    const FoundLayer* f, const POLY_GT4* first, unsigned step, bool flip) {
    for (int i = 0; i < 64; i++) {
        const POLY_GT4* p = &first[i * step];

        if (f->pieces >> i & 1) {
            printf("spriteart: piece %d,%d %d,%d %d,%d %d,%d "
                   "uv %d,%d %d,%d %d,%d %d,%d page %02x clut %03x flip %d "
                   "of %d blend %d\n",
                   p->x0, p->y0, p->x1, p->y1, p->x2, p->y2, p->x3, p->y3,
                   p->u0, p->v0, p->u1, p->v1, p->u2, p->v2, p->u3, p->v3,
                   p->tpage & 31, p->clut, flip,
                   __builtin_popcountll(f->pieces), (getcode(p) & 2) != 0);
        }
    }
}

// Where the picture goes: u and v are its edges, from 0 to 1 in the original,
// which can have any shape.
static void PlaceShape(SpriteShapeQuad* q, const POLY_GT4* corners,
                       const float u[2], const float v[2]) {
    const float x[4] = {corners->x0, corners->x1, corners->x2, corners->x3};
    const float y[4] = {corners->y0, corners->y1, corners->y2, corners->y3};

    q->isFree = false;
    q->halves =
        x[0] + x[3] != x[1] + x[2] || y[0] + y[3] != y[1] + y[2] ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        const float a = u[i & 1], b = v[i >> 1];

        q->x[0][i] = x[0] + (x[1] - x[0]) * a + (x[2] - x[0]) * b;
        q->y[0][i] = y[0] + (y[1] - y[0]) * a + (y[2] - y[0]) * b;
        q->x[1][i] = x[3] + (x[2] - x[3]) * (1 - a) + (x[1] - x[3]) * (1 - b);
        q->y[1][i] = y[3] + (y[2] - y[3]) * (1 - a) + (y[1] - y[3]) * (1 - b);
    }
    for (int i = 0; i < 3; i++) {
        q->corner[i][0] = x[i];
        q->corner[i][1] = y[i];
    }
}

// corners: where the original goes, all of it, already turned. first: its
// pieces, or the ones of the entity, of which this has the ones in f->pieces.
static void SetShapeQuad(
    SpriteShapeQuad* q, const FoundLayer* f, const POLY_GT4* corners,
    const POLY_GT4* first, bool flip) {
    const Painting* p = f->painting;
    const Shape* s = f->shape;
    const float width = f->right - f->left, height = f->bottom - f->top;
    float left = -s->anchor[0] / s->scale[0];
    float right = left + p->w / s->scale[0];
    float u[2], v[2], swap;
    const int code = getcode(first);

    if (s->mirror) { // around the middle of the point of the entity
        swap = 1 - right;
        right = 1 - left;
        left = swap;
    }
    u[0] = (left - f->left) / width;
    u[1] = (right - f->left) / width;
    v[0] = (-s->anchor[1] / s->scale[1] - f->top) / height;
    v[1] = v[0] + p->h / (s->scale[1] * height);
    if (flip) {
        swap = 1 - u[1];
        u[1] = 1 - u[0];
        u[0] = swap;
    }
    PlaceShape(q, corners, u, v);
    q->quad.picture = p->texture ? p->texture : p->map;
    q->quad.cape = p->map;
    q->quad.pixel[0] = s->scale[0] / p->w;
    q->quad.pixel[1] = s->scale[1] / p->h;
    q->quad.corner[0] = s->anchor[0] / s->scale[0] + f->left;
    q->quad.corner[1] = s->anchor[1] / s->scale[1] + f->top;
    q->quad.isErased = false;
    q->quad.sharp = s->sharp;
    q->quad.psx = s->psx;
    q->quad.flip = flip != s->mirror;
    q->quad.blend = code & 2 ? (first->tpage >> 5) & 3 : -1;
    q->partly = q->quad.blend >= 0 && p->hasMap && !s->psx &&
                q->quad.mode != SPRITE_DRAW_TONES;
    q->upside = false;
    q->shift[0] = q->shift[1] = 0;
    q->sectionCount = 0;
    memset(q->part, 0, sizeof(q->part));
    if (code & 1) {
        memset(q->quad.rgb, 0x80, sizeof(q->quad.rgb));
    } else {
        const u8 rgb[4][3] = {{first->r0, first->g0, first->b0},
                              {first->r1, first->g1, first->b1},
                              {first->r2, first->g2, first->b2},
                              {first->r3, first->g3, first->b3}};

        memcpy(q->quad.rgb, rgb, sizeof(rgb));
    }
}

static void AddCommand(
    OT_TYPE* ot, const POLY_GT4* first, unsigned step, u64 pieces) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    ShapeCommand* command = GetCommand(0);

    command->first = first;
    command->step = step;
    command->pieces = pieces;
    setlen(&command->packet, 1);
    command->packet.code =
        (u_long)SPRITESHAPE_OPCODE << 24 | buffer << 23 | shapeCounts[buffer]++;
    addPrim(ot, &command->packet);
}

static void AddLayer(OT_TYPE* ot, const FoundLayer* f, const POLY_GT4* corners,
                     const POLY_GT4* first, unsigned step, bool flip) {
    ShapeCommand* command = GetCommand(0);

    SetShapeQuad(&command->quad, f, corners, first, flip);
    command->isWolf = false;
    if (trace) {
        TracePieces(f, first, step, flip);
    }
    AddCommand(ot, first, step, f->pieces);
}

// What each layer of a pose takes, all its pieces together.
static void MeasureLayers(const s16* pieces, int count) {
    memset(found, 0, sizeof(found));
    for (int i = 0; i < count; i++, pieces += 11) {
        const int flags = pieces[0];
        FoundLayer* f = &found[(flags & 0x100) != 0];
        int x = pieces[1], y = pieces[2], w = pieces[3], h = pieces[4];

        // the same as RenderEntities
        x += (flags & 6) == 6;
        w -= (flags & 4) != 0;
        y += (flags & 9) == 9;
        h -= (flags & 8) != 0;
        x += (flags & 0x12) == 0x10;
        w -= (flags & 0x10) != 0;
        y += (flags & 0x21) == 0x20;
        h -= (flags & 0x20) != 0;
        if (!f->pieces) {
            f->left = f->top = 0x7FFF;
            f->right = f->bottom = -0x7FFF;
        }
        f->left = SDL_min(f->left, x);
        f->top = SDL_min(f->top, y);
        f->right = SDL_max(f->right, x + w);
        f->bottom = SDL_max(f->bottom, y + h);
        f->pieces |= 1ull << i;
    }
}

static void GetBox(const FoundLayer* f, Entity* e, int x, int y, bool flip,
                   POLY_GT4* box) {
    box->x0 = box->x2 = flip ? x - f->right + 1 : x + f->left;
    box->x1 = box->x3 = flip ? x - f->left + 1 : x + f->right;
    box->y0 = box->y1 = y + f->top;
    box->y2 = box->y3 = y + f->bottom;
    if (e->drawFlags & TURNED) {
        func_800EB758(x, y, e, e->drawFlags, box, flip ? 2 : 0);
    }
}

int SpriteArt_Find(int entity, const s16* pieces, int count) {
    const int step = g_Entities[entity].animSet == ANIMSET_DRA(15) ? 2 : 1;
    int layers = 0, ahead = 0;

    if (!enabled || !GetOwner(&g_Entities[entity]) || count < 1 || count > 64 ||
        g_GpuUsage.gt4 + count * step > MAX_POLY_GT4_COUNT) {
        return 0;
    }
    MeasureLayers(pieces, count);
    for (int layer = 0; layer < 2; layer++) {
        if (found[layer].pieces && FindLayer(entity, layer, ahead)) {
            layers |= 1 << layer;
            ahead++;
        }
    }
    return layers;
}

// The part of the rope that goes with one of the 15, which has its own palette
static void AddRope(OT_TYPE* ot, int entity, int order, const Rope* rope,
                    const float move[2], const POLY_GT4* first) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    const Entity* e = &g_Entities[entity];
    const Character* c = GetOwner(e);
    const float all = rope->length[rope->count - 1];
    const float end = all + SDL_min(c->rope[1].ring[0], 0);
    const float side = e->facingLeft ? -1 : 1; // the light comes from above
    int from = rope->edges[order], to = rope->edges[order + 1];
    ShapeCommand* command = GetCommand(0);
    FoundLayer f = {.right = 1, .bottom = 1, .shape = &c->rope[0]};
    SpriteShapeSection* sections = &ropeSections[buffer][ropeCounts[buffer]];
    float way[2] = {side, 0}, half, longer;

    f.painting = f.shape->paintings[0];
    while (to > from && rope->length[to - 1] >= end) {
        to--; // the rest is behind what is at the end
    }
    if (to <= from || !command ||
        ropeCounts[buffer] + to - from + 1 > LEN(ropeSections[buffer]) ||
        !SetShapeColors(&command->quad, GetColors(c, f.shape), f.painting,
                        GetWhipPalette(entity, (u16)e->palette), -1)) {
        return;
    }
    half = f.painting->h / f.shape->scale[1] / 2;
    longer = f.painting->w / f.shape->scale[0];
    longer = 1 / SDL_max(longer, all);
    for (int i = from; i <= to; i++) {
        SpriteShapeSection* s = &sections[i - from];

        SetWay(way, rope->at[SDL_max(i - 2, 0)],
               rope->at[SDL_min(i + 2, rope->count - 1)]);
        for (int j = 0; j < 2; j++) {
            const float far = (j ? half : -half) * side;

            s->x[j] = (rope->at[i][0] - way[1] * far) / POINT_WIDTH + move[0];
            s->y[j] = rope->at[i][1] + way[0] * far + move[1];
        }
        s->u = rope->length[i] * longer;
    }
    SetShapeQuad(&command->quad, &f, first, first, false);
    command->quad.sections = sections;
    command->quad.sectionCount = to - from + 1;
    ropeCounts[buffer] += to - from + 1;
    command->isWolf = false;
    AddCommand(ot, first, 1, 0);
}

// What is at the end goes the way of the rope.
static void TurnEnd(SpriteShapeQuad* q, const Shape* s, const Painting* p,
                    const Rope* rope, const float move[2], bool left) {
    const float* end = rope->at[rope->count - 1];
    const float side = left ? -1 : 1;

    q->halves = 1;
    for (int i = 0; i < 4; i++) {
        const float x = ((i & 1 ? p->w : 0) - s->anchor[0]) / s->scale[0];
        const float y = ((i >> 1 ? p->h : 0) - s->anchor[1]) / s->scale[1];

        q->x[0][i] = (end[0] + rope->way[0] * x - rope->way[1] * y * side) /
                         POINT_WIDTH +
                     move[0];
        q->y[0][i] =
            end[1] + rope->way[1] * x + rope->way[0] * y * side + move[1];
    }
}

// The thrust of the Estoc is away from the hand in the game too, which shows
// more with a painted hand. In points, only where it is drawn.
static int GetEstocShift(const Entity* e) {
    const int thrust = 202, estoc = 8; // pose of the body, weapon of w_051.c

    if (e->animSet != ANIMSET_DRA(10) || (e->params & 0x7FFF) >> 8 != estoc ||
        (PLAYER.animCurFrame & 0x7FFF) != thrust ||
        PLAYER.ext.player.anim < 0xD6) {
        return 0;
    }
    return e->facingLeft ? ESTOC_SHIFT : -ESTOC_SHIFT;
}

static void DropWeapon(SpriteShapeQuad* q, float drop) {
    for (int i = 0; i < 4; i++) {
        q->y[0][i] += drop;
        q->y[1][i] += drop;
    }
    for (int i = 0; i < 3; i++) {
        q->corner[i][1] += drop;
    }
}

void SpriteArt_AddLayers(
    OT_TYPE* ot, int entity, int layers, int x, int y, const POLY_GT4* first) {
    Entity* e = &g_Entities[entity];
    const int step = e->animSet == ANIMSET_DRA(15) ? 2 : 1;
    const bool flip = e->facingLeft != 0;
    const int link = GetLink(entity);

    if (link >= 0 && GetOwner(e)->rope[0].count) {
        const float move[2] = {x - e->posX.i.hi, y - e->posY.i.hi};
        const int order = GetLinkOrder(link);
        SpriteShapeQuad* q = &GetCommand(0)->quad;
        static Rope rope;
        POLY_GT4 box;

        LayRope(e - link, &rope);
        if (order == WHIP_LENGTH - 1) {
            GetBox(&found[0], e, x, y, false, &box);
            AddLayer(&ot[e->zPriority + 1], &found[0], &box, first, 1, false);
            TurnEnd(
                q, found[0].shape, found[0].painting, &rope, move, flip);
        }
        if (order >= rope.first) {
            AddRope(&ot[e->zPriority], entity, order, &rope, move, first);
        }
        return;
    }
    for (int layer = 0; layer < 2; layer++) {
        const FoundLayer* f = &found[layer];
        // the arm that turns the whip has the handle in its hand
        const int over = layers & (1 << layer) && f->shape->hasRing
                             ? WHIP_HANDLE
                             : layer * 4;
        POLY_GT4 box;

        if (layers & (1 << layer)) {
            SpriteShapeQuad* q = &GetCommand(0)->quad;

            GetBox(f, e, x + GetEstocShift(e), y, flip, &box);
            AddLayer(&ot[e->zPriority + over], f, &box, first, step, flip);
            if (GetHand(e) >= 0 && posture.bend.count) {
                DropWeapon(q, posture.bend.drop); // it is in his hand
            }
        }
    }
}

void SpriteArt_KeepWolf(int entity, const s16* pieces, int count, int x, int y,
                        const POLY_GT4* first) {
    const unsigned buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    Entity* e = &g_Entities[entity];
    WolfLayer* list = wolfLayers[buffer];

    isWolfWhole[buffer] |= entity != PLAYER_CHARACTER;
    if (!enabled || !GetOwner(e) || count < 1 || count > 64) {
        isWolfOld[buffer] = true;
        return;
    }
    MeasureLayers(pieces, count);
    // the corner where the game draws it
    x += (e->facingLeft ? 0x14 : 0x2C) - PLAYER.posX.i.hi;
    y += 0x18 - PLAYER.posY.i.hi;
    for (int layer = 0; layer < 2; layer++) {
        WolfLayer wolf = {.priority = e->zPriority + layer * 4};
        unsigned at = 0;
        POLY_GT4 box;

        if (!found[layer].pieces) {
            continue;
        }
        if (wolfCounts[buffer] == WOLF_LAYERS ||
            !FindPainting(&wolf.quad, entity, layer, WOLF_PALETTE)) {
            isWolfOld[buffer] = true;
            return;
        }
        GetBox(&found[layer], e, x, y, e->facingLeft != 0, &box);
        SetShapeQuad(
            &wolf.quad, &found[layer], &box, first, e->facingLeft != 0);
        // as in the ordering table: the last one goes behind its equals
        while (at < wolfCounts[buffer] && list[at].priority < wolf.priority) {
            at++;
        }
        memmove(&list[at + 1], &list[at],
                (wolfCounts[buffer]++ - at) * sizeof(*list));
        list[at] = wolf;
    }
}

// One of the pictures of the wolf, instead of the ones that the game has in
// the VRAM.
static bool AddWolf(OT_TYPE* ot, const POLY_GT4* poly) {
    const unsigned last = g_CurrentBuffer != &g_GpuBuffers[1];
    ShapeCommand* command = GetCommand(0);
    SpriteDrawQuad* q;

    // after more than a frame its paintings can have been released
    if (!enabled || !command || !wolfCounts[last] || isWolfOld[last] ||
        shapesFrame - wolfFrames[last] >= RELEASE_AFTER || poly->u0 ||
        poly->u2 || poly->u1 != WOLF_SIZE || poly->u3 != WOLF_SIZE ||
        poly->v0 != WOLF_TOP || poly->v1 != WOLF_TOP ||
        poly->v2 != WOLF_TOP + WOLF_SIZE || poly->v3 != WOLF_TOP + WOLF_SIZE ||
        !(getcode(poly) & 2) || (getcode(poly) & 1)) {
        return false;
    }
    q = &command->quad.quad;
    *q = (SpriteDrawQuad){
        .x = {poly->x0, poly->x1, poly->x2, poly->x3},
        .y = {poly->y0, poly->y1, poly->y2, poly->y3},
        .rgb = {{poly->r0, poly->g0, poly->b0},
                {poly->r1, poly->g1, poly->b1},
                {poly->r2, poly->g2, poly->b2},
                {poly->r3, poly->g3, poly->b3}},
        .uv = {0, 0, WOLF_SIZE, WOLF_SIZE},
        .pixel = {1.0f / WOLF_SIZE, 1.0f / WOLF_SIZE},
        .sharp = true, // it is as big as on the screen
        .blend = (poly->tpage >> 5) & 3,
    };
    command->isWolf = true;
    AddCommand(ot, poly, 1, 1);
    return true;
}

// What a weapon draws without an entity: a quad with a part of its pictures,
// which can go any way and have any shape, with the palette as its only change.
static bool AddPrimitive(OT_TYPE* ot, const POLY_GT4* poly, unsigned clut) {
    const int hand = poly->v0 >= 128;
    const Character* c = primitiveOwners[hand];
    const Shape* s = c ? &c->shapes[0][0] : NULL;
    ShapeCommand* command = GetCommand(0);
    const int code = getcode(poly);
    SpriteShapeQuad* q;
    int left, right, top, bottom;

    if (!enabled || !HasWeapons() || !command || !s || !s->count ||
        !s->light || poly->u0 != poly->u2 || poly->u1 != poly->u3 || poly->v0 != poly->v1 ||
        poly->v2 != poly->v3) {
        return false;
    }
    left = SDL_min(poly->u0, poly->u1) - c->primitive[0];
    right = SDL_max(poly->u0, poly->u1) - c->primitive[0];
    top = SDL_min(poly->v0, poly->v2) - c->primitive[1] - hand * 128;
    bottom = SDL_max(poly->v0, poly->v2) - c->primitive[1] - hand * 128;
    q = &command->quad;
    if (left || top || right != c->primitive[2] || bottom != c->primitive[3] ||
        !SetLightColors(q, s->light, clut)) {
        return false;
    }
    q->sectionCount = 0;
    q->halves = 1; // the strip has the two triangles of the original
    q->upside = poly->v0 > poly->v2;
    q->quad.flip = poly->u0 > poly->u1;
    // the PS1 counts from the far edge, one more than the last point
    q->shift[0] = q->quad.flip ? 1.0f / c->primitive[2] : 0;
    q->shift[1] = q->upside ? 1.0f / c->primitive[3] : 0;
    memset(q->part, 0, sizeof(q->part));
    for (int i = 0; i < 4; i++) {
        const s16* corner =
            i == 0   ? &poly->x0
            : i == 1 ? &poly->x1
            : i == 2 ? &poly->x2
                     : &poly->x3;
        const u8* rgb = i == 0   ? &poly->r0
                        : i == 1 ? &poly->r1
                        : i == 2 ? &poly->r2
                                 : &poly->r3;

        q->x[0][i] = corner[0];
        q->y[0][i] = corner[1];
        for (int j = 0; j < 3; j++) {
            q->quad.rgb[i][j] = code & 1 ? 0x80 : rgb[j];
        }
    }
    q->quad.picture = q->quad.cape = s->paintings[0]->map;
    q->quad.pixel[0] = s->scale[0] / s->paintings[0]->w;
    q->quad.pixel[1] = s->scale[1] / s->paintings[0]->h;
    q->quad.sharp = q->quad.psx = q->quad.isErased = q->isFree = false;
    q->quad.blend = code & 2 ? (poly->tpage >> 5) & 3 : -1;
    q->partly = q->quad.blend >= 0;
    command->isWolf = false;
    if (trace) {
        printf("spriteart: primitive of weapon%u clut %03x flip %d upside %d "
               "blend %d at %d,%d %d,%d %d,%d %d,%d\n",
               weaponPrograms[hand], clut, q->quad.flip, q->upside,
               q->quad.blend, poly->x0, poly->y0, poly->x1, poly->y1, poly->x2,
               poly->y2, poly->x3, poly->y3);
    }
    AddCommand(ot, poly, 1, 1);
    return true;
}

// One side of a primitive that shows a piece of the VRAM. from, to: the points
// at its two edges. start, size: the piece. first, length: the painting, which
// can go beyond the piece and does so only at the edges of it. slack: how far
// from its end that already counts as an edge. Gives where the painting starts
// and ends in the primitive, and what part of it that is.
static bool CutTexture(int from, int to, int start, int size, int slack,
                       float first, float length, float place[2],
                       float part[2]) {
    const int mirrored = from > to; // the PS1 counts from the far edge
    const float low = SDL_min(from, to) + mirrored;
    const float high = SDL_max(from, to) + mirrored;
    const float left = low <= start + mirrored ? first : SDL_max(low, first);
    const float right = high >= start + size - slack
                            ? first + length
                            : SDL_min(high, first + length);

    if (from == to || low < start || high > start + size + mirrored ||
        left >= right) {
        return false;
    }
    place[0] = (left - low) / (high - low);
    place[1] = (right - low) / (high - low);
    if (mirrored) {
        const float swap = 1 - place[1];

        place[1] = 1 - place[0];
        place[0] = swap;
    }
    part[0] = (left - first) / length;
    part[1] = (right - first) / length;
    return true;
}

// The same figure with its picture standing, if the VRAM has it lying: only the
// two corners in the middle change places.
static POLY_GT4 Stand(const POLY_GT4* poly) {
    POLY_GT4 p = *poly;

    if (p.u0 == p.u1 && p.u2 == p.u3 && p.v0 == p.v2 && p.v1 == p.v3) {
        setXY4(&p, poly->x0, poly->y0, poly->x2, poly->y2, poly->x1, poly->y1,
               poly->x3, poly->y3);
        setUV4(&p, poly->u0, poly->v0, poly->u2, poly->v2, poly->u1, poly->v1,
               poly->u3, poly->v3);
        setRGB1(&p, poly->r2, poly->g2, poly->b2);
        setRGB2(&p, poly->r1, poly->g1, poly->b1);
    }
    return p;
}

// A figure that takes any triangles of the piece, as the slices of a disc.
static bool PlaceFree(SpriteShapeQuad* q, const POLY_GT4* poly,
                      const Texture* t, int start, float left, float top,
                      bool isWeapon) {
    const Painting* p = t->shape->paintings[0];
    // the limb of an enemy is cut with some of what is next to it
    const int middle[2] = {(poly->u0 + poly->u1 + poly->u2 + poly->u3) / 4,
                           (poly->v0 + poly->v1 + poly->v2 + poly->v3) / 4};
    const int corners[4][2] = {{poly->u0, poly->v0 - start},
                               {poly->u1, poly->v1 - start},
                               {poly->u2, poly->v2 - start},
                               {poly->u3, poly->v3 - start}};

    for (int i = 0; i < 4; i++) {
        const int* at = corners[i];
        const int* in = isWeapon ? at : middle;

        if (in[0] < t->uv[0] || in[0] > t->uv[0] + t->uv[2] ||
            in[1] < t->uv[1] || in[1] > t->uv[1] + t->uv[3]) {
            return false;
        }
        q->free[i][0] = (at[0] - left) * t->shape->scale[0] / p->w;
        q->free[i][1] = (at[1] - top) * t->shape->scale[1] / p->h;
    }
    return true;
}

static bool SetTextureColors(SpriteShapeQuad* q, const Character* c,
                             const Texture* t, unsigned clut, int hand) {
    const Shape* s = t->shape;
    // the same one for all of it: what is hit, or the white of a weapon
    const bool isWhole =
        hand >= 0 ? clut == PAL_FILL_WHITE
                  : clut >= PAL_CC_FIRE_EFFECT && clut <= PAL_CC_BLUE_EFFECT_B;

    if (s->light) {
        return SetLightColors(q, s->light, clut);
    }
    return SetShapeColors(q, GetColors(c, s), s->paintings[0],
                          isWhole ? PAL_FLAG(clut) : clut - t->row, hand);
}

static bool AddTexture(OT_TYPE* ot, const POLY_GT4* original, unsigned clut) {
    const POLY_GT4 standing = Stand(original), *poly = &standing;
    const int code = getcode(poly), page = poly->tpage & 0x19F;
    const int hand = page == WEAPON_TPAGE ? poly->v0 >= 128 : -1;
    const Character* const* bank = hand < 0 ? owners[1] : weaponOwners[hand];
    // with the ones for only one unk5A, that come next
    const int bankCount = hand < 0 ? 2 * STAGE_BANKS : WEAPON_BANKS;
    // the primitives of the weapons do not count the last point of a piece
    const int slack = hand >= 0, start = hand > 0 ? 128 : 0;
    ShapeCommand* command = GetCommand(0);
    const Character* c = NULL;
    const Texture* t = NULL;
    const Painting* p;
    const Shape* s;
    SpriteShapeQuad* q;
    float u[2], v[2], across[2], down[2], left, top;

    const bool isFree = poly->u0 != poly->u2 || poly->u1 != poly->u3 ||
                        poly->v0 != poly->v1 || poly->v2 != poly->v3;

    if (!enabled || !command ||
        (hand < 0 ? g_StageId != shapesStage : !HasWeapons())) {
        return false;
    }
    q = &command->quad;
    for (int i = 0; i < bankCount * SHAPE_TEXTURES && !t; i++) {
        c = bank[i / SHAPE_TEXTURES];
        if (!c || i % SHAPE_TEXTURES >= c->textureCount) {
            // on to the next bank
            i += SHAPE_TEXTURES - 1 - i % SHAPE_TEXTURES;
            continue;
        }
        t = &c->textures[i % SHAPE_TEXTURES];
        s = t->shape;
        if (t->page != page || !s->count || (s->light && hand < 0) ||
            s->mirror) {
            t = NULL;
            continue;
        }
        p = s->paintings[0];
        left = t->uv[0] - t->at[0] - s->anchor[0] / s->scale[0];
        top = t->uv[1] - t->at[1] - s->anchor[1] / s->scale[1];
        if ((isFree ? !PlaceFree(q, poly, t, start, left, top, hand >= 0)
                    : !CutTexture(poly->u0, poly->u1, t->uv[0], t->uv[2], slack,
                                  left, p->w / s->scale[0], u, across) ||
                          !CutTexture(poly->v0 - start, poly->v2 - start,
                                      t->uv[1], t->uv[3], slack, top,
                                      p->h / s->scale[1], v, down)) ||
            !SetTextureColors(q, c, t, clut, hand)) {
            t = NULL;
        }
    }
    if (!t) {
        return false;
    }
    if (clut == PAL_FILL_WHITE && !s->psx && !s->light) {
        SpriteArt_SetTones(&q->quad, clut); // black is white too
    }
    if (isFree) {
        u[0] = v[0] = 0;
        u[1] = v[1] = 1;
    }
    PlaceShape(q, poly, u, v);
    q->isFree = isFree;
    if (isFree) {
        q->halves = 1; // the strip has the two triangles of the original
        across[0] = down[0] = across[1] = down[1] = 0;
        q->x[0][3] = poly->x3; // they need not make a parallelogram
        q->y[0][3] = poly->y3;
    }
    q->sectionCount = 0;
    q->quad.picture = p->texture ? p->texture : p->map;
    q->quad.cape = p->map;
    q->quad.pixel[0] = s->scale[0] / p->w;
    q->quad.pixel[1] = s->scale[1] / p->h;
    q->quad.isErased = false;
    q->quad.sharp = s->sharp;
    q->quad.psx = s->psx;
    q->quad.flip = poly->u0 > poly->u1;
    q->upside = poly->v0 > poly->v2;
    q->quad.blend = code & 2 ? (poly->tpage >> 5) & 3 : -1;
    q->partly = q->quad.blend >= 0 && (p->hasMap || s->light) && !s->psx &&
                q->quad.mode != SPRITE_DRAW_TONES;
    q->shift[0] = q->shift[1] = 0;
    q->part[0] = across[0];
    q->part[1] = down[0];
    q->part[2] = across[1];
    q->part[3] = down[1];
    for (int i = 0; i < 4; i++) {
        const float a = u[i & 1], b = v[i >> 1];
        const u8* rgb[4] = {&poly->r0, &poly->r1, &poly->r2, &poly->r3};

        for (int j = 0; j < 3; j++) {
            const float above = rgb[0][j] + (rgb[1][j] - rgb[0][j]) * a;
            const float below = rgb[2][j] + (rgb[3][j] - rgb[2][j]) * a;
            const float color = above + (below - above) * b;

            q->quad.rgb[i][j] = code & 1 ? 0x80 : SDL_clamp(color, 0, 255);
        }
    }
    command->isWolf = false;
    if (trace) {
        printf("spriteart: texture %d,%d %d,%d clut %03x blend %d at %d,%d "
               "%d,%d\n",
               poly->u0, poly->v0, poly->u3, poly->v3, clut, q->quad.blend,
               poly->x0, poly->y0, poly->x3, poly->y3);
    }
    AddCommand(ot, original, 1, 1);
    return true;
}

// Which of the two is this entity, or -1
static int GetWhole(int entity) {
    const Entity* e = &g_Entities[entity];

    if (entity == PLAYER_CHARACTER) {
        return 0;
    }
    return e->unk5A == BOSS_DRAW &&
                   ((g_StageId == STAGE_BO6 &&
                     (u16)e->animSet == ANIMSET_OVL(1)) ||
                    (HasDouble() && (u16)e->animSet == ANIMSET_OVL(BAT_BANK)) ||
                    (g_StageId == STAGE_CEN && Exclusivos_HasMariaFight() &&
                     (u16)e->animSet == ANIMSET_OVL(FIGHT_BANK)))
               ? 1
               : -1;
}

// The sprite that the VRAM has for it, as RenderEntities finds it
static const u8* GetWholeSprite(const typeof(wholes[0])* w) {
    s16*** banks = (s16***)g_api.o.spriteBanks;
    const s16* frame;

    if (w->bank != ANIMSET_OVL(1) && w->bank != ANIMSET_OVL(BAT_BANK) &&
        w->bank != ANIMSET_OVL(FIGHT_BANK) && w->bank != ANIMSET_OVL(16)) {
        return NULL;
    }
    frame = banks[w->bank & 0x7FFF][w->pose];
    if (!(frame[0] & 0x8000)) {
        return NULL;
    }
    return (w->bank == ANIMSET_OVL(1)            ? (u8**)g_api.o.unk2C
            : w->bank == ANIMSET_OVL(16) ? (u8**)SPRITESHEET_PTR
                                         : (u8**)g_api.o.unk30)[frame[0] &
                                                                0x7FFF];
}

static void KeepWholeErased(int which, const void* copy) {
    typeof(wholes[0])* w = &wholes[which];
    const u8* sprite = GetWholeSprite(w);

    w->copy.state = sprite && FindErased(&w->copy.erased, sprite, copy, false)
                        ? COPY_ERASED
                        : COPY_UNKNOWN;
}

// Only for the body of the player and what it leaves behind.
static void BendWhole(SpriteShapeQuad* q, const FoundLayer* f, int entity,
                      const POLY_GT4* poly, bool flip) {
    const Entity* e = &g_Entities[entity];
    const float x = flip ? poly->x1 - 1 + f->left : poly->x0 - f->left;

    if (entity < ACTOR_COUNT && IsOfPlayer(e->animSet & 0x7FFF) &&
        (e->animSet & 0x8000) && !f->shape->psx && !f->shape->light &&
        !(e->drawFlags & TURNED)) {
        const unsigned pose = e->animCurFrame & 0x7FFF;
        const Shape* arm = &GetOwner(e)->shapes[pose][1];

        SetBend(&q->quad.bend, &f->painting->stance, entity, pose, x,
                poly->y0 - f->top, q->x[0][0], q->x[0][1] - q->x[0][0],
                q->y[0][0], q->quad.flip, arm->hasRing ? arm->ring : NULL);
    }
}

bool SpriteArt_AddWhole(OT_TYPE* ot, const POLY_GT4* poly, int entity, int left,
                        int top, int width, int height, bool flip) {
    const Entity* e = &g_Entities[entity];
    const int pose = e->animCurFrame & 0x7FFF, which = GetWhole(entity);
    typeof(wholes[0])* w = which < 0 ? NULL : &wholes[which];
    ShapeCommand* command = GetCommand(0);
    const SpriteBend* bend;
    const bool isKept = (e->animCurFrame & ANIM_FRAME_LOAD) != 0;
    bool isFound;

    if (isKept && (!w || w->bank != (u16)e->animSet || w->pose != pose ||
                   w->copy.state == COPY_UNKNOWN)) {
        return false; // the VRAM has something else
    }
    if (w && !isKept) {
        w->bank = e->animSet;
        w->pose = pose;
        w->layer.shape = NULL;
        w->copy.state = COPY_WHOLE;
    }
    if (!enabled || !GetOwner(e)) {
        return false;
    }
    found[0] = (FoundLayer){
        .left = left,
        .top = top,
        .right = left + width,
        .bottom = top + height,
        .pieces = 1,
    };
    isFound = FindLayer(entity, 0, 0);
    if (w) {
        w->layer = found[0];
        // if he is not painted now, the flashes around him are not either. The
        // bat is, and so are the pictures of the lab, see ViewShapes.
        if (!isFound && w->bank != ANIMSET_DRA(13) &&
            !EffectArt_GetLabPalette()) {
            w->layer.shape = NULL;
        }
    }
    if (!isFound || (isKept && found[0].shape->mirror)) {
        return false;
    }
    AddLayer(ot, &found[0], poly, poly, 1, flip);
    BendWhole(&command->quad, &found[0], entity, poly, flip);
    bend = &command->quad.quad.bend;
    if (isKept && w->copy.state == COPY_ERASED) {
        command->quad.quad.isErased = true;
        command->quad.quad.erased = w->copy.erased;
    } else if (w && GetOwner(e)->shapes[pose][1].count && HasWhip(e)) {
        found[1] = found[0];
        if (FindLayer(entity, 1, 0)) {
            const Shape* s = found[1].shape;

            command = GetCommand(0);
            AddLayer(ot + WHIP_HANDLE, &found[1], poly, poly, 1, flip);
            command->quad.quad.bend = *bend; // the arm goes with the body
            w->hasRing = s->hasRing;
            PlaceRing(e, s, w->ring, w->way);
            if (bend->count) {
                // the picture is where the screen has the entity
                const float x = w->ring[0] - e->posX.i.hi +
                                (flip ? poly->x1 - 1 + left : poly->x0 - left);
                const float y =
                    w->ring[1] - e->posY.i.hi + poly->y0 - top;

                float move[2];

                SpriteBend_Move(bend, x, y, move);
                w->ring[0] += move[0];
                w->ring[1] += move[1];
            }
        }
    }
    return true;
}

static const Character* GetSaturnOwner(u32 address) {
    for (unsigned i = 0; g_StageId == shapesStage && i < characterCount; i++) {
        const Character* c = characters[i];

        for (unsigned j = 0; c->isSaturn && c->isReady && j < c->bankCount;
             j++) {
            if (c->banks[j].number == address && IsSaturnHere(&c->banks[j])) {
                return c;
            }
        }
    }
    return NULL;
}

void SpriteArt_BeginSaturn(void) {
    shapeCounts[g_CurrentBuffer == &g_GpuBuffers[1]] = 0;
    hasSaturn = true;
}

bool SpriteArt_FindSaturn(const SpriteArtSaturn* s) {
    const Character* c = enabled ? GetSaturnOwner(s->bank) : NULL;
    const u32 key = s->bank << 8 | s->pose;
    ShapeAge* age = &shapeAges[s->slot];
    ShapeCommand* command = GetCommand(0);
    bool isFound;

    if (!c || !command || s->pose < 0 || s->pose >= SHAPE_POSES ||
        !c->shapes[s->pose][0].count) {
        return false;
    }
    // ObserveShapes does not know what these show
    if (saturnKeys[s->slot] != key ||
        (s32)(g_GameTimer - saturnEntered[s->slot]) < 0) {
        saturnKeys[s->slot] = key;
        saturnEntered[s->slot] = g_GameTimer;
    }
    age->entered = saturnEntered[s->slot];
    found[0] = (FoundLayer){
        .left = s->left,
        .top = s->top,
        .right = s->right,
        .bottom = s->bottom,
        .shape = &c->shapes[s->pose][0],
    };
    found[0].painting = PickPainting(found[0].shape, s->slot);
    found[0].colors = GetColors(c, found[0].shape);
    saturnColors = s->colors;
    isFound = found[0].shape->light
                  ? SetLightColors(&command->quad, found[0].shape->light,
                                   found[0].shape->row)
                  : SetShapeColors(&command->quad, found[0].colors,
                                   found[0].painting, 0, -1);
    saturnColors = NULL;
    if (isFound && s->isHurt && !found[0].painting->psx &&
        !found[0].shape->light) {
        SetHurtColors(&command->quad, s->colors[0], false);
    }
    return isFound;
}

void SpriteArt_AddSaturn(
    OT_TYPE* ot, const SpriteArtSaturn* s, const POLY_GT4* first, int count) {
    SpriteShapeQuad* q = &GetCommand(0)->quad;

    found[0].pieces = count < 64 ? (1ull << count) - 1 : ~0ull;
    AddLayer(ot, &found[0], &s->corners, first, 1, s->flip);
    // the horizontal grid is only for what the PS1 draws
    for (int i = 0; i < 4; i++) {
        q->x[0][i] *= 0.8f;
        q->x[1][i] *= 0.8f;
    }
    for (int i = 0; i < 3; i++) {
        q->corner[i][0] *= 0.8f;
    }
}

const POLY_GT4* SpriteArt_GetPiece(u32 word, int n) {
    const unsigned buffer = (word >> 23) & 1;
    const ShapeCommand* command = &shapeCommands[buffer][word & 0x7FFFFF];

    if ((word & 0x7FFFFF) >= shapeCounts[buffer]) {
        return NULL;
    }
    for (int i = 63; i >= 0; i--) { // the last one is the first to be drawn
        if ((command->pieces >> i & 1) && !n--) {
            return &command->first[i * command->step];
        }
    }
    return NULL;
}
