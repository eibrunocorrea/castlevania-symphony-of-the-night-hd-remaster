// SPDX-License-Identifier: AGPL-3.0-or-later
// New art for the rooms, over the logic and the collision of the game.
//
// When there is a file art/<stage>-<left>-<top>/room.json, with the place of the
// room in the castle map (no3-4-40 is the first corridor), the pictures it
// lists are drawn instead of the layers of 16x16 tiles. Sprites, effects and
// the HUD are the ones of the game and keep their place, in front of or behind
// each picture. It is off until F3 or the F1 menu turn it on. SOTN_ART is another
// folder, and has it on from the start.
//
// With the doors to the stages of the Saturn, np3_sat-2-41 is tried before
// np3-2-41, for the rooms that they change. Pictures of a room with another size
// are left out.
//
//   {"version": 1, "size": [1792, 256],
//    "actors": {"x": 224, "w": 455, "dy": 5, "shadow": 0.6},
//    "pieces": [{"file": "parede.png", "layer": 0, "x": 0, "y": 0,
//                "scale": 4, "order": 101}, ...],
//    "layers": {"0": {"tiles": [...], "light": {"12": [r, g, b], ...}}, ...}}
//
// pieces, each drawn at its own depth:
//   file     a PNG in the same folder. Its alpha is used
//   layer    what it replaces and moves along with: 0 is the room, 1 and on are
//            the backgrounds. A layer without pieces is drawn as always
//   x, y     where its corner goes, in pixels of that layer
//   scale    how many pixels of the picture make one of the game. Or else
//   w, h     how big it is in the game. Around it, the original tiles stay
//   order    depth in the ordering table: the smaller is the farther. Alucard is
//            148. At the same depth, the last of the list goes on top. Those of
//            a layer with the same one are cheaper to draw
//   wrap     true to repeat it in all directions, "x" only to the sides
//   filter   "pixel" for hard pixels, anything else is smooth
//   light    what to do when the game changes the light, see below: "tile" does
//            it for every tile (the default), "room" the same for the whole
//            picture, "none" ignores it. Or else, for what stands for a figure
//            of the game, {"palette": 23, "normal": [r, g, b]}: the palette of
//            that figure and the sum of its colors when the picture was made
//   soft     true to never burn when it gets brighter, for a sky that is
//            already bright
//   parallax [x, y] to follow the camera at another pace than the layer
//   leaf     [id, x] for one half of a window that opens: it turns along with
//            the EntityShuttingWindow with that id whose middle is at that x of
//            the room. x, y, w and h are where it is when closed
//   when     [[1241, 1006], ...] for what only shows once the game has changed
//            some tiles, as a wall that breaks: where each one is in the layer
//            (x + y * width, in tiles) and its new number. With all of them
//            there, it takes the place of the original tiles, in the hole that
//            they make in the other pictures. "tile" is then one light for all
//            of it, the mean of those tiles
// hide, a list of ids: entities of the stage whose figures are not drawn, since
// there is a picture instead
// actors, for a floor that is seen a bit from above. Only what gets drawn moves:
//   x, w     from where to where, in pixels of the room. It goes in and out
//            little by little
//   dy       how many pixels lower everybody stands. Or a list of [x, dy] when it
//            is not the same everywhere, such as on stairs
//   shadow   how dark their shadows are, from 0 to 1
// layers, how the original was when the pictures were made:
//   tiles    the number of every tile. Where the game changes one, such as a
//            wall that breaks, there is a hole in the new art and the original
//            tile shows
//   light    sum of the colors of every palette. The game makes lightning and
//            dark rooms by changing palettes, and the pictures get as much
//            brighter or darker as the palette of the tile below them
//
// Pictures are read in the background. Those of the rooms next to this one are
// read ahead and kept, so that the painting is up when a room shows. Whoever
// arrives otherwise (a save, a teleport, another stage) waits for it while the
// screen is still black. Only with the art on in the middle of a room does the
// original show until the pictures are ready. For tests, SOTN_ART_WAIT=1 always
// waits.
//
// tools/scene/room_art.py makes a folder like that with the original art.
#include <SDL3/SDL.h>
#include <psyz/gpu.h>
#include <psyz/overlay_sdl3_gpu.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../dra/dra.h"
#include "art_json.h"
#include "art_texture.h"
#include "pc.h"
#include "roomart.h"
#include "scene.h"
#include "shaders/roomart_shaders.h"
#include "view3d.h"

#define MAX_PIECES 64 // with the ones that are not showing
#define MAX_AT_ONCE 50 // in a packet, which has to fit in the queue of the GPU
#define MAX_CHANGES 32
#define NUM_LAYERS SCENE_MAX_LAYERS
#define NUM_PALETTES 0x200
#define MAX_SHADOWS 16
#define MAX_DROPS 16
#define MAX_HIDDEN 8
#define SHADOW_SIZE 64
#define ACTORS_RAMP 24    // pixels until everybody is as low as they get
#define SHADOW_REACH 64.0f // no shadow for those who are higher than this
#define PLAYER_ORDER 148
#define FIRST_ROOM_LEFT 2 // of NO3, where Alucard comes in
#define FIRST_ROOM_TOP 38
#define ACTION_ORDER 0x60  // under this, the game draws backgrounds
#define HUD_ORDER 0x1E0
// The corridor takes 40 MB of the GPU (7168x1024 and two rails, and a third
// more for the smaller sizes), and the largest one so far, the hall of the cave
// in no3, takes 110. This keeps three of that size: the one on the screen, the
// one the player came from and the one ahead. Past it, the one unused for
// longest goes. The one on the screen stays whatever its size.
#define BYTE_BUDGET (384u << 20)
#define MAX_KEPT 8
#define MAX_READERS 4 // threads for the pictures of all the rooms
#define MAX_PAINTED 1024

extern Lba g_StagesLba[];
extern bool IsScreenBlack(void); // src/dra/624DC.c

// ---- the art of a room

typedef struct {
    SDL_GPUTexture* texture;
    int layer, order;
    float x, y, w, h; // in pixels of the game
    float scale;      // of the picture, when w and h are 0
    enum { LIGHT_TILE, LIGHT_ROOM, LIGHT_NONE, LIGHT_PALETTE } light;
    int palette, normal[3];
    enum { WRAP_NONE, WRAP_ALL, WRAP_X } wrap;
    bool sharp, soft, hasParallax;
    float parallax[2];
    int leafEntity; // 0 when it is not the leaf of a window
    float leafX;
    int nChanges, changes[MAX_CHANGES][2]; // tile of the layer, new number
} Piece;

typedef struct {
    bool replaced;
    int w, h; // in tiles, when it was exported
    u16* tiles;
    int light[NUM_PALETTES][3];
    bool hasLight[NUM_PALETTES];
    // what goes to the GPU: how much brighter each tile is, and alpha 0 for the
    // tiles that the game has changed. Half floats
    u16 (*gains)[4];
    bool changed;
    float average[3];
    SDL_GPUTexture* texture;
} Layer;

// what is being read. The pictures belong to the threads until it says READY.
// The rest is under jobsLock: once the room is dropped, the last thread that
// still has a picture of it frees the job
enum { LOADING, READY };
typedef struct Job {
    SDL_AtomicInt state;
    struct Job* following;
    Uint64 wanted; // the higher, the sooner
    bool isLeft;
    int next, done;
    int n;
    char paths[MAX_PIECES][600];
    bool sharp[MAX_PIECES];
    SDL_GPUTexture* textures[MAX_PIECES];
    int w[MAX_PIECES], h[MAX_PIECES];
} Job;

typedef struct {
    int stage, left, top;
    Uint64 used; // the later, the longer it stays. 0: nothing here
    size_t bytes;
    bool found;
    Job* job;
    Uint64 start;
    int nPieces;
    Piece pieces[MAX_PIECES];
    Layer layers[NUM_LAYERS];
    float actorsX, actorsW, shadow;
    int nDrops;
    float drops[MAX_DROPS][2]; // x of the room, pixels
    int nHidden, hidden[MAX_HIDDEN];
    int floorOrder; // depth of the floor that the shadows go on
} Room;

#define COMMAND_WORDS 5
typedef struct {
    O_TAG;
    u_long code[COMMAND_WORDS];
} Packet;

// the pictures of a layer that go at the same depth
typedef struct {
    O_TAG;
    u_long code[COMMAND_WORDS * MAX_PIECES];
} PiecesPacket;

static SDL_GPUDevice* device;
static SDL_GPUGraphicsPipeline* pipeline;
static SDL_GPUSampler *sharpSampler, *smoothSampler, *repeatSampler,
    *repeatXSampler;
static Room kept[MAX_KEPT];
static Room* room; // the one on the screen, or NULL when it has no new art
static int roomStage = -1, roomLeft, roomTop; // where the player is
static Uint64 useCount;
static bool enabled;
typedef struct {
    char stage[16];
    int left, top;
    float w, h; // in screens
} Painted;
static Painted painted[MAX_PAINTED];
static int paintedCount;
static SDL_AtomicInt isPaintedKnown;
static SDL_AtomicInt reading; // threads at work
static SDL_Mutex* jobsLock;
static Job* jobs; // with something still to read
static Room* wayBack; // the last one before this, while others are asked for
static SDL_GPUTexture *shadowPicture, *noLight;
static PiecesPacket packets[2][MAX_PIECES];
static Packet shadows[2][MAX_SHADOWS];

static void FreeJob(Job* job) {
    int i;

    for (i = 0; i < job->n; i++) {
        SDL_ReleaseGPUTexture(device, job->textures[i]);
    }
    free(job);
}

static void LeaveJob(Job* job);

static void ReleaseRoom(Room* r) {
    int i;

    if (r->job) {
        LeaveJob(r->job);
    }
    // the GPU still draws with them: SDL frees each one when it is done
    for (i = 0; i < r->nPieces; i++) {
        SDL_ReleaseGPUTexture(device, r->pieces[i].texture);
    }
    for (i = 0; i < NUM_LAYERS; i++) {
        SDL_ReleaseGPUTexture(device, r->layers[i].texture);
        free(r->layers[i].tiles);
        free(r->layers[i].gains);
    }
    memset(r, 0, sizeof(*r));
}

// the one unused for longest that is not on the screen, or NULL
static Room* FindOldest(bool onlyWithPictures) {
    Room *r, *oldest = NULL;

    for (r = kept; r < &kept[MAX_KEPT]; r++) {
        if (r != room && (r != wayBack || onlyWithPictures) &&
            (r->bytes || !onlyWithPictures) &&
            (!oldest || r->used < oldest->used)) {
            oldest = r;
        }
    }
    return oldest;
}

static void KeepWithinBudget(void) {
    size_t total;
    Room* r;
    int i;

    for (;;) {
        for (total = 0, i = 0; i < MAX_KEPT; i++) {
            total += kept[i].bytes;
        }
        r = total > BYTE_BUDGET ? FindOldest(true) : NULL;
        if (!r) {
            return;
        }
        ReleaseRoom(r);
    }
}

// The one that is wanted the most and has a picture left. Needs the lock
static Job* FindJob(void) {
    Job* found = NULL;

    for (Job* job = jobs; job; job = job->following) {
        if (job->next < job->n && (!found || job->wanted > found->wanted)) {
            found = job;
        }
    }
    return found;
}

// Needs the lock, with every picture of it read or given up
static void EndJob(Job* job) {
    Job** at = &jobs;

    while (*at != job) {
        at = &(*at)->following;
    }
    *at = job->following;
    if (job->isLeft) {
        FreeJob(job);
    } else {
        SDL_SetAtomicInt(&job->state, READY);
    }
}

// The pictures go to the GPU from here too: for the corridor that takes longer
// than a frame, and SDL_GPU lets every thread send its own commands. There are
// a few of these for all the rooms, a picture at a time, and the room on the
// screen goes first
static int SDLCALL ReadPictures(void* ignored) {
    Job* job;

    (void)ignored;
    SDL_LockMutex(jobsLock);
    while ((job = FindJob())) {
        const int i = job->next++;
        SDL_Surface* s;

        SDL_UnlockMutex(jobsLock);
        s = Art_ReadPicture(job->paths[i], true);
        if (s) {
            job->w[i] = s->w;
            job->h[i] = s->h;
            job->textures[i] = Art_CreateTexture(
                device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, s->w, s->h,
                !job->sharp[i], s->pixels, s->h * s->pitch);
            SDL_DestroySurface(s);
        } else {
            ERRORF("room art: cannot read '%s': %s", job->paths[i],
                   SDL_GetError());
        }
        SDL_LockMutex(jobsLock);
        if (++job->done == job->n) {
            EndJob(job);
        }
    }
    // under the lock: who adds a job after this starts another thread
    SDL_AddAtomicInt(&reading, -1);
    SDL_UnlockMutex(jobsLock);
    return 0;
}

static void StartReading(Job* job) {
    int count;

    if (!job->n) {
        SDL_SetAtomicInt(&job->state, READY);
        return;
    }
    SDL_LockMutex(jobsLock);
    job->following = jobs;
    jobs = job;
    // those at work go on with this one when they are done
    count = SDL_min(MAX_READERS - SDL_GetAtomicInt(&reading), job->n);
    SDL_AddAtomicInt(&reading, count);
    SDL_UnlockMutex(jobsLock);
    for (int i = 0; i < count; i++) {
        SDL_Thread* thread = SDL_CreateThread(ReadPictures, "room art", NULL);

        if (thread) {
            SDL_DetachThread(thread);
        } else {
            ReadPictures(NULL);
        }
    }
}

// What was not read yet is given up
static void LeaveJob(Job* job) {
    SDL_LockMutex(jobsLock);
    if (SDL_GetAtomicInt(&job->state) == READY) {
        FreeJob(job);
    } else {
        job->isLeft = true;
        job->done += job->n - job->next;
        job->next = job->n;
        if (job->done == job->n) {
            EndJob(job);
        }
    }
    SDL_UnlockMutex(jobsLock);
}

static bool LoadLayer(Layer* l, const Json* j) {
    const Json* n;
    const Json* tiles = ArtJson_Get(j, "tiles");
    int i, count = 0, palette;

    l->w = ArtJson_Number(j, "w", 0);
    l->h = ArtJson_Number(j, "h", 0);
    for (n = tiles ? tiles->first : NULL; n; n = n->next) {
        count++;
    }
    if (l->w <= 0 || l->h <= 0 || count != l->w * l->h) {
        return false;
    }
    l->tiles = malloc(count * sizeof(*l->tiles));
    l->gains = calloc(count, sizeof(*l->gains));
    for (i = 0, n = tiles->first; n; n = n->next) {
        l->tiles[i++] = n->number;
    }
    n = ArtJson_Get(j, "light");
    for (n = n ? n->first : NULL; n; n = n->next) {
        palette = n->key ? atoi(n->key) : -1;
        if (palette < 0 || palette >= NUM_PALETTES || !n->first ||
            !n->first->next || !n->first->next->next) {
            continue;
        }
        l->hasLight[palette] = true;
        l->light[palette][0] = n->first->number;
        l->light[palette][1] = n->first->next->number;
        l->light[palette][2] = n->first->next->next->number;
    }
    const SDL_GPUTextureCreateInfo info = {
        .format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = l->w,
        .height = l->h,
        .layer_count_or_depth = 1,
        .num_levels = 1,
    };
    l->texture = SDL_CreateGPUTexture(device, &info);
    return l->texture != NULL;
}

static void LoadPiece(Room* r, const Json* j, const char* dir) {
    Piece* p = &r->pieces[r->nPieces];
    const Json* n = ArtJson_Get(j, "file");
    const int layer = ArtJson_Number(j, "layer", 0);
    int i;

    if (r->nPieces >= MAX_PIECES || !n || !n->text || layer < 0 ||
        layer >= NUM_LAYERS || !r->layers[layer].texture) {
        WARNF("room art: a piece of '%s' has no file or no layer", dir);
        return;
    }
    p->layer = layer;
    snprintf(r->job->paths[r->nPieces], sizeof(r->job->paths[0]), "%s/%s", dir,
             n->text);
    p->x = ArtJson_Number(j, "x", 0);
    p->y = ArtJson_Number(j, "y", 0);
    p->w = ArtJson_Number(j, "w", 0);
    p->h = ArtJson_Number(j, "h", 0);
    p->scale = ArtJson_Number(j, "scale", 1);
    p->order = ArtJson_Number(j, "order", 0);
    n = ArtJson_Get(j, "wrap");
    p->wrap = !n                     ? WRAP_NONE
              : n->kind == JSON_TRUE ? WRAP_ALL
              : n->text && !strcmp(n->text, "x") ? WRAP_X
                                                 : WRAP_NONE;
    n = ArtJson_Get(j, "light");
    p->light = !n || !n->text              ? LIGHT_TILE
               : !strcmp(n->text, "room") ? LIGHT_ROOM
               : !strcmp(n->text, "none") ? LIGHT_NONE
                                          : LIGHT_TILE;
    if (n && n->kind == JSON_OBJECT) {
        p->light = LIGHT_PALETTE;
        p->palette = ArtJson_Number(n, "palette", 0);
        n = ArtJson_Get(n, "normal");
        n = n ? n->first : NULL;
        for (i = 0; i < 3 && n; i++, n = n->next) {
            p->normal[i] = n->number;
        }
    }
    n = ArtJson_Get(j, "leaf");
    if (n && n->first && n->first->next) {
        p->leafEntity = n->first->number;
        p->leafX = n->first->next->number;
    }
    n = ArtJson_Get(j, "when");
    for (n = n ? n->first : NULL; n; n = n->next) {
        const Layer* l = &r->layers[layer];
        const int at = n->first ? n->first->number : -1;

        if (p->nChanges == MAX_CHANGES || at < 0 || at >= l->w * l->h ||
            !n->first->next) {
            WARNF("room art: '%s' has a wrong tile in \"when\"",
                  r->job->paths[r->nPieces]);
            return;
        }
        p->changes[p->nChanges][0] = at;
        p->changes[p->nChanges++][1] = n->first->next->number;
    }
    n = ArtJson_Get(j, "filter");
    p->sharp = n && n->text && !strcmp(n->text, "pixel");
    n = ArtJson_Get(j, "soft");
    p->soft = n && n->kind == JSON_TRUE;
    n = ArtJson_Get(j, "parallax");
    if (n && n->first && n->first->next) {
        p->hasParallax = true;
        p->parallax[0] = n->first->number;
        p->parallax[1] = n->first->next->number;
    }
    if (p->scale <= 0 || p->order < 0 || p->order >= OTSIZE) {
        WARNF("room art: '%s' has a wrong scale or order",
              r->job->paths[r->nPieces]);
        return;
    }
    r->nPieces++;
}

// back in the main thread, with all the pictures in the GPU
static void FinishRoom(Room* r) {
    Job* job = r->job;
    Piece* p;
    int i;

    r->job = NULL;
    for (i = 0, p = r->pieces; i < r->nPieces; i++, p++) {
        p->texture = job->textures[i];
        job->textures[i] = NULL; // now it goes with the room
        if (!p->texture) {
            ERRORF("room art: without '%s', the room stays as it was",
                   job->paths[i]);
            break;
        }
        p->w = p->w ? p->w : job->w[i] / p->scale;
        p->h = p->h ? p->h : job->h[i] / p->scale;
        // the smaller sizes add a third
        r->bytes += (size_t)job->w[i] * job->h[i] * (p->sharp ? 12 : 16) / 3;
        r->layers[p->layer].replaced = true;
        if (p->layer == 0 && p->order < PLAYER_ORDER &&
            p->order > r->floorOrder) {
            r->floorOrder = p->order;
        }
    }
    r->found = r->nPieces > 0 && i == r->nPieces;
    INFOF("room art: %d pictures from '%s' in %d ms", i, job->paths[0],
          (int)(SDL_GetTicks() - r->start));
    FreeJob(job);
    KeepWithinBudget();
}

static void LoadDrops(Room* r, const Json* j) {
    if (j && j->kind == JSON_NUMBER) {
        r->nDrops = 1;
        r->drops[0][1] = j->number;
    }
    for (j = j ? j->first : NULL; j && r->nDrops < MAX_DROPS; j = j->next) {
        if (j->first && j->first->next) {
            r->drops[r->nDrops][0] = j->first->number;
            r->drops[r->nDrops++][1] = j->first->next->number;
        }
    }
}

static const char* GetRoot(void) {
    const char* root = getenv("SOTN_ART");

    return root && *root ? root : "art";
}

// "no3", from its number
void RoomArt_GetStageName(int stage, char name[16]) {
    const char* saturn = SaturnStageOverlay(stage);

    // the title and others have numbers past the end of the table
    snprintf(name, 16, "%s",
             saturn                                ? saturn
             : stage == STAGE_SEL                  ? "sel"
             : stage < 0 || stage > STAGE_TOP_ALT  ? ""
             : !g_StagesLba[stage].ovlName         ? ""
                                                   : g_StagesLba[stage].ovlName);
    for (int i = 0; name[i]; i++) {
        name[i] = tolower((unsigned char)name[i]);
    }
}

// The room of that stage that starts there, from memory or else read in the
// background. NULL when there is no new art for it
static Room* RequestRoom(int stage, int left, int top) {
    const char* s;
    char dir[512], path[600], name[16], *text;
    const Json* n;
    Json* j;
    size_t size;
    Room* r;
    int i;

    if (stage > STAGE_TOP_ALT) {
        return NULL; // the title and others, which are not in g_StagesLba
    }
    for (r = kept; r < &kept[MAX_KEPT]; r++) {
        if (r->used && r->stage == stage && r->left == left &&
            r->top == top) {
            r->used = ++useCount;
            return r;
        }
    }
    RoomArt_GetStageName(stage, name);
    text = NULL;
#ifdef ENABLE_SATURN_STAGES
    // the rooms that its doors change may have pictures of their own
    if (g_SaturnDoorsNow) {
        snprintf(dir, sizeof(dir), "%s/%s_sat-%d-%d", GetRoot(), name, left,
                 top);
        snprintf(path, sizeof(path), "%s/room.json", dir);
        text = SDL_LoadFile(path, &size);
    }
#endif
    if (!text) {
        snprintf(dir, sizeof(dir), "%s/%s-%d-%d", GetRoot(), name, left, top);
        snprintf(path, sizeof(path), "%s/room.json", dir);
        text = SDL_LoadFile(path, &size);
    }
    if (!text) {
        return NULL;
    }
    r = FindOldest(false);
    ReleaseRoom(r);
    r->stage = stage;
    r->left = left;
    r->top = top;
    r->used = ++useCount;
    r->start = SDL_GetTicks();
    s = text;
    j = ArtJson_Parse(s);
    if (!j) {
        WARNF("room art: '%s' has a syntax error", path);
    }
    n = ArtJson_Get(j, "layers");
    for (n = n ? n->first : NULL; n; n = n->next) {
        i = n->key ? atoi(n->key) : -1;
        if (i < 0 || i >= NUM_LAYERS || !LoadLayer(&r->layers[i], n)) {
            WARNF("room art: layer %d of '%s' is not right", i, path);
        }
    }
    r->job = calloc(1, sizeof(Job));
    n = ArtJson_Get(j, "pieces");
    for (n = n ? n->first : NULL; n; n = n->next) {
        LoadPiece(r, n, dir);
        // whatever was read of a piece that was not right
        memset(&r->pieces[r->nPieces], 0,
               r->nPieces < MAX_PIECES ? sizeof(Piece) : 0);
    }
    n = ArtJson_Get(j, "actors");
    r->actorsX = ArtJson_Number(n, "x", 0);
    r->actorsW = ArtJson_Number(n, "w", 0);
    LoadDrops(r, ArtJson_Get(n, "dy"));
    r->shadow = ArtJson_Number(n, "shadow", 0);
    n = ArtJson_Get(j, "hide");
    for (n = n ? n->first : NULL; n && r->nHidden < MAX_HIDDEN; n = n->next) {
        r->hidden[r->nHidden++] = n->number;
    }
    r->job->n = r->nPieces;
    for (i = 0; i < r->nPieces; i++) {
        r->job->sharp[i] = r->pieces[i].sharp;
    }
    StartReading(r->job);
    ArtJson_Free(j);
    SDL_free(text);
    return r;
}

// Where every painted room is in the map, from the names of the folders and the
// size that each one has in its file. Read once, on a thread
static int SDLCALL ListPainted(void* ignored) {
    char path[600], **found;

    (void)ignored;
    found = SDL_GlobDirectory(GetRoot(), "*-*-*", 0, NULL);
    for (int i = 0; found && found[i] && paintedCount < MAX_PAINTED; i++) {
        Painted* p = &painted[paintedCount];
        const Json* n;
        Json* j;
        char* text;
        int end = 0;

        if (sscanf(found[i], "%15[a-z0-9]-%d-%d%n", p->stage, &p->left, &p->top,
                   &end) != 3 ||
            found[i][end]) {
            continue;
        }
        snprintf(path, sizeof(path), "%s/%s/room.json", GetRoot(), found[i]);
        text = SDL_LoadFile(path, NULL);
        j = text ? ArtJson_Parse(text) : NULL;
        n = ArtJson_Get(j, "size");
        if (n && n->first && n->first->next) {
            p->w = n->first->number / 256;
            p->h = n->first->next->number / 256;
            paintedCount++;
        }
        ArtJson_Free(j);
        SDL_free(text);
    }
    SDL_free(found);
    SDL_SetAtomicInt(&isPaintedKnown, 1);
    return 0;
}

// The way out to another stage is a room of this one with the place in the map
// of the room that it leads to. The rooms of that stage are not in memory yet
static int ReadAheadOutside(const RoomHeader* h) {
    const RoomTeleport* to = ROOM_TELEPORT(h->load.tileLayoutId);
    const int stage = to->stageId ^ (g_StageId & STAGE_INVERTEDCASTLE_FLAG);
    char name[16];
    int count = 0;

    if (stage > STAGE_TOP_ALT || !SDL_GetAtomicInt(&isPaintedKnown)) {
        return 0;
    }
    RoomArt_GetStageName(stage, name);
    for (int i = 0; i < paintedCount; i++) {
        const Painted* p = &painted[i];

        if (!strcmp(p->stage, name) && h->left >= p->left &&
            h->left < p->left + p->w && h->top >= p->top &&
            h->top < p->top + p->h) {
            count += RequestRoom(stage, p->left, p->top) != NULL;
        }
    }
    return count;
}

// The rooms that a door, a hole or a stair of this one may lead to
static void ReadAhead(void) {
    const RoomHeader *h, *other;
    const LayerDef* layer;
    int count = 0;

    // the one on the screen and the one before stay
    for (h = g_api.o.rooms; h->left != 0x40 && count < MAX_KEPT - 2; h++) {
        if (h->load.tileLayoutId == 0xFF || h->left > g_Tilemap.right + 1 ||
            h->right + 1 < g_Tilemap.left || h->top > g_Tilemap.bottom + 1 ||
            h->bottom + 1 < g_Tilemap.top) {
            continue;
        }
        if (h->load.tilesetId == 0xFF) {
            count += ReadAheadOutside(h);
            continue;
        }
        layer = g_api.o.tileLayers[h->load.tileLayoutId].fg;
        // some stand for another one, see Engine_3 in src/dra/5087C.c
        if (layer && (layer->rect.params & 0x80)) {
            other = &g_api.o.rooms[layer->rect.params & 0x7F];
            layer = g_api.o.tileLayers[other->load.tileLayoutId].fg;
        }
        if (layer && (layer->rect.left != roomLeft ||
                      layer->rect.top != roomTop)) {
            count += RequestRoom(g_StageId, layer->rect.left,
                                 layer->rect.top) != NULL;
        }
    }
}

// Nothing of the room shows, and the game can go on without its art
static bool IsHidden(void) {
    const int titleFadeout = 0x19; // of ST0: the prologue starts under it
    const Entity* e;

    if (IsScreenBlack()) {
        return true;
    }
    for (e = &g_Entities[STAGE_ENTITY_START];
         g_StageId == STAGE_ST0 && e < &g_Entities[TOTAL_ENTITY_COUNT]; e++) {
        if (e->entityId == titleFadeout && e->step < 5) {
            return true;
        }
    }
    return false;
}

// Follows the player from room to room
static void UpdateRooms(void) {
    static bool wasHidden;
    Room *r, *back;
    bool isHidden;

    if (roomStage != g_StageId || roomLeft != g_Tilemap.left ||
        roomTop != g_Tilemap.top) {
        roomStage = g_StageId;
        roomLeft = g_Tilemap.left;
        roomTop = g_Tilemap.top;
        Scene_ForgetNames();
        back = room;
        room = RequestRoom(g_StageId, roomLeft, roomTop);
        if (room && room->job) {
            SDL_LockMutex(jobsLock);
            room->job->wanted = ++useCount;
            SDL_UnlockMutex(jobsLock);
        }
        wayBack = back;
        ReadAhead();
        wayBack = NULL;
        // of those off the screen, the way back is the last one to go
        if (back && back->used) {
            back->used = ++useCount;
        }
    }
    if (room) {
        room->used = ++useCount;
        // only if there is still something to read when the room is about to
        // show does the game wait
        isHidden = IsHidden();
        while (room->job && SDL_GetAtomicInt(&room->job->state) == LOADING &&
               ((wasHidden && !isHidden) || getenv("SOTN_ART_WAIT"))) {
            SDL_Delay(1);
        }
        wasHidden = isHidden;
    }
    for (r = kept; r < &kept[MAX_KEPT]; r++) {
        if (r->job && SDL_GetAtomicInt(&r->job->state) == READY) {
            FinishRoom(r);
        }
    }
}

// Whoever loads a save arrives without walking there, and who has read the text
// after the prologue too, but the game knows where to before it loads the stage.
// To read it from then on takes less than what it has to do until the room shows
void RoomArt_OnFrame(void) {
    static int stage = -1, left, top;
    int wasStage = stage, wasLeft = left, wasTop = top;
    Room* r;

    stage = -1;
    if (!pipeline || !enabled) {
        return;
    }
    if (g_GameState == Game_NowLoading &&
        (D_8003C730 == 1 || D_8003C730 == 2)) {
        stage = g_StageId;
        left = g_Tilemap.left;
        top = g_Tilemap.top;
    } else if (g_GameState == Game_PrologueEnd && g_StageId == STAGE_ST0) {
        stage = STAGE_NO3;
        left = FIRST_ROOM_LEFT;
        top = FIRST_ROOM_TOP;
    }
    if (stage < 0 || (stage == wasStage && left == wasLeft && top == wasTop)) {
        return;
    }
    r = RequestRoom(stage, left, top);
    if (r && r->job) {
        SDL_LockMutex(jobsLock);
        r->job->wanted = ++useCount;
        SDL_UnlockMutex(jobsLock);
    }
}

// ---- light

static u16 ToHalf(float v) {
    int exponent = 15;

    if (v < 1.0f / 1024) {
        return 0;
    }
    v = v > 8 ? 8 : v;
    while (v >= 2) {
        v /= 2;
        exponent++;
    }
    while (v < 1) {
        v *= 2;
        exponent--;
    }
    return exponent << 10 | (int)((v - 1) * 1024);
}

// the same sum that room_art.py does: 16 colors, a channel at a time
static void SumPalette(int palette, int sum[3]) {
    const int id = g_ClutIds[palette & 0x1FF];
    const int x = (id & 63) * 16, y = (id >> 6) - 0xF0;
    // see func_800EAD7C for how the VRAM is split
    const int bank = x >= 0x200 ? 0 : x < 0x100 ? 1 : 2;
    const u16* colors;
    int i, j;

    sum[0] = sum[1] = sum[2] = 0;
    if (y < 0 || y > 15) {
        return;
    }
    colors = &g_Clut[bank][y * 0x100 + (x & 0xFF)];
    for (i = 0; i < 16; i++) {
        for (j = 0; j < 3; j++) {
            sum[j] += colors[i] >> (j * 5) & 0x1F;
        }
    }
}

// Did the game make the change that this piece is for?
static bool IsInPlace(const Piece* p) {
    const BgLayer* bg = p->layer ? &g_BgLayers[p->layer - 1] : NULL;
    const u16* tiles = bg ? bg->layout : g_Tilemap.fg;
    const int w = (bg ? bg->w : g_Tilemap.hSize) * 16;

    for (int i = 0; i < p->nChanges; i++) {
        if (w != room->layers[p->layer].w ||
            tiles[p->changes[i][0]] != p->changes[i][1]) {
            return false;
        }
    }
    return true;
}

static void UpdateLight(Layer* l, const u16* tiles, int w, int h,
                        const TileDefinition* tileset, int altPalette) {
    static float gains[NUM_PALETTES][3];
    static bool known[NUM_PALETTES];
    static u16 out[0x4000][4];
    float average[3] = {0};
    int i, j, sum[3], palette, count = 0;
    const int total = l->w * l->h;

    if (total > LEN(out)) {
        return;
    }
    memset(known, 0, sizeof(known));
    for (i = 0; i < total; i++) {
        palette = tileset->clut[l->tiles[i]] + altPalette;
        if (!l->tiles[i]) {
            continue;
        }
        if (!known[palette]) {
            known[palette] = true;
            SumPalette(palette, sum);
            for (j = 0; j < 3; j++) {
                gains[palette][j] =
                    l->hasLight[palette]
                        ? (sum[j] + 1.0f) / (l->light[palette][j] + 1.0f)
                        : 1;
            }
        }
        for (j = 0; j < 3; j++) {
            out[i][j] = ToHalf(gains[palette][j]);
            average[j] += gains[palette][j];
        }
        count++;
    }
    for (j = 0; j < 3; j++) {
        l->average[j] = count ? average[j] / count : 1;
    }
    for (i = 0; i < total; i++) {
        if (!l->tiles[i]) {
            for (j = 0; j < 3; j++) {
                out[i][j] = ToHalf(l->average[j]);
            }
        }
        out[i][3] =
            w == l->w && h == l->h && tiles[i] == l->tiles[i] ? 0x3C00 : 0;
    }
    if (memcmp(l->gains, out, total * sizeof(*out))) {
        memcpy(l->gains, out, total * sizeof(*out));
        l->changed = true;
    }
}

static void UploadLight(SDL_GPUCommandBuffer* cmd, Layer* l) {
    const u32 size = l->w * l->h * sizeof(*l->gains);
    const SDL_GPUTransferBufferCreateInfo info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size};
    SDL_GPUTransferBuffer* transfer;
    SDL_GPUCopyPass* copy;
    void* map;

    if (!l->changed) {
        return;
    }
    l->changed = false;
    transfer = SDL_CreateGPUTransferBuffer(device, &info);
    map = transfer ? SDL_MapGPUTransferBuffer(device, transfer, false) : NULL;
    if (map) {
        memcpy(map, l->gains, size);
        SDL_UnmapGPUTransferBuffer(device, transfer);
        copy = SDL_BeginGPUCopyPass(cmd);
        SDL_UploadToGPUTexture(
            copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = transfer},
            &(SDL_GPUTextureRegion){
                .texture = l->texture, .w = l->w, .h = l->h, .d = 1},
            true);
        SDL_EndGPUCopyPass(copy);
    }
    SDL_ReleaseGPUTransferBuffer(device, transfer);
}

// ---- drawing

typedef struct {
    SDL_GPUTexture* picture;
    SDL_GPUSampler* sampler;
    Layer* layer; // for the light and the tiles that changed, or NULL
    int wrap;
    bool tileLight, soft;
    float x, y, w, h;       // where it goes, in pixels of the PS1
    float angle, middle;    // of the leaf of a window
    float layerX, layerY;   // pixel of the layer that goes at 0, 0
    float tone[4];
} Quad;

// Where a corner of an open leaf is seen, with the numbers that the game gives
// to the PS1 in src/st/e_shutting_window.h: the eye is 0x400 away from the
// middle of the sill
static void TurnCorner(const Quad* q, float* x, float* y, float* depth) {
    const float hinge = q->x + q->w / 2 < q->middle ? q->x : q->x + q->w;
    const float sill = q->y + q->h;

    *depth = 1 + fabsf(*x - hinge) * sinf(q->angle) / 0x400;
    *x = hinge + (*x - hinge) * cosf(q->angle);
    *x = q->middle + (*x - q->middle) / *depth;
    *y = sill + (*y - sill) / *depth;
}

static void DrawQuad(
    const PsyzDrawTarget_SDL3GPU* t, SDL_GPURenderPass* pass, const Quad* q) {
    float left = q->x, top = q->y, right = q->x + q->w, bottom = q->y + q->h;
    float uv[4] = {0, 0, 1, 1};
    float x, y, depth;
    int i;

    if (q->wrap) {
        // all that can be drawn, however big
        left = (t->area.x - t->x) / t->scale;
        right = left + t->area.w / t->scale;
        if (q->wrap == WRAP_ALL) {
            top = (t->area.y - t->y) / t->scale;
            bottom = top + t->area.h / t->scale;
        }
        uv[0] = (left - q->x) / q->w;
        uv[1] = (top - q->y) / q->h;
        uv[2] = (right - q->x) / q->w;
        uv[3] = (bottom - q->y) / q->h;
    }
    struct {
        float corners[4][4], uv[4], cell[4];
    } place = {
        .uv = {uv[0], uv[1], uv[2], uv[3]},
        .cell = {(left + q->layerX) / 16, (top + q->layerY) / 16,
                 (right + q->layerX) / 16, (bottom + q->layerY) / 16},
    };
    for (i = 0; i < 4; i++) {
        x = i & 1 ? right : left;
        y = i & 2 ? bottom : top;
        depth = 1;
        if (q->angle > 0) {
            TurnCorner(q, &x, &y, &depth);
        }
        place.corners[i][0] = (t->x + x * t->scale) / t->w * 2 - 1;
        place.corners[i][1] = 1 - (t->y + y * t->scale) / t->h * 2;
        place.corners[i][2] = depth;
    }
    const float tone[8] = {q->tone[0], q->tone[1],   q->tone[2], q->tone[3],
                           q->tileLight, q->soft, 0, 0};
    const SDL_GPUTextureSamplerBinding textures[2] = {
        {.texture = q->picture, .sampler = q->sampler},
        {.texture = q->layer ? q->layer->texture : noLight,
         .sampler = smoothSampler},
    };
    SDL_BindGPUFragmentSamplers(pass, 0, textures, 2);
    SDL_PushGPUVertexUniformData(t->cmd, 0, &place, sizeof(place));
    SDL_PushGPUFragmentUniformData(t->cmd, 0, tone, sizeof(tone));
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
}

typedef struct {
    Quad quads[MAX_PIECES];
    int n;
} Quads;

// all in a single pass: starting one is what takes the longest
static void DrawQuads(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    const Quads* list = data;
    const SDL_GPUColorTargetInfo target = {
        .texture = t->texture,
        .load_op = SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass* pass;
    int i;

    for (i = 0; i < list->n; i++) {
        if (list->quads[i].layer) {
            UploadLight(t->cmd, list->quads[i].layer);
        }
    }
    pass = SDL_BeginGPURenderPass(t->cmd, &target, 1, NULL);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_SetGPUScissor(pass, &t->area);
    for (i = 0; i < list->n; i++) {
        DrawQuad(t, pass, &list->quads[i]);
    }
    SDL_EndGPURenderPass(pass);
}

// numbers travel among the GPU commands as 24.8
static u_long Pack(float v) { return (u32)(s32)(v * 256); }
static float Unpack(u_long v) { return (s32)(u32)v / 256.0f; }

#define SHADOW_BIT 0x80 // in the number of the piece

static float FromHalf(u16 v) {
    return v ? ldexpf(1 + (v & 0x3FF) / 1024.0f, (v >> 10) - 15) : 0;
}

static float GetMeanGain(const Piece* p, int channel) {
    float sum = 0;

    for (int i = 0; i < p->nChanges; i++) {
        sum += FromHalf(
            room->layers[p->layer].gains[p->changes[i][0]][channel]);
    }
    return sum / p->nChanges;
}

static bool ReadCommand(const u_long* words, Quad* q) {
    const int index = words[0] & 0xFF;
    const Piece* p;
    int i, sum[3];

    *q = (Quad){.tone = {1, 1, 1, 1}};
    q->x = Unpack(words[1]);
    q->y = Unpack(words[2]);
    if (index & SHADOW_BIT) {
        q->picture = shadowPicture;
        q->sampler = smoothSampler;
        q->w = Unpack(words[3]);
        q->h = q->w * 0.16f < 6 ? 6 : q->w * 0.16f;
        q->x -= q->w / 2;
        q->y -= q->h / 2;
        q->tone[3] = Unpack(words[4]);
        return true;
    }
    if (!room || index >= room->nPieces) {
        return false;
    }
    p = &room->pieces[index];
    q->picture = p->texture;
    q->sampler = p->wrap == WRAP_X ? repeatXSampler
                 : p->wrap         ? repeatSampler
                 : p->sharp        ? sharpSampler
                                   : smoothSampler;
    q->layer = &room->layers[p->layer];
    q->wrap = p->wrap;
    q->w = p->w;
    q->h = p->h;
    q->layerX = p->x - q->x;
    q->layerY = p->y - q->y;
    q->angle = Unpack(words[3]) * 2 * SDL_PI_F / 0x1000;
    q->middle = p->leafX - q->layerX;
    q->tileLight = p->light == LIGHT_TILE;
    q->soft = p->soft;
    if (p->light == LIGHT_PALETTE) {
        SumPalette(p->palette, sum);
        for (i = 0; i < 3; i++) {
            q->tone[i] = (sum[i] + 1.0f) / (p->normal[i] + 1.0f);
        }
    }
    if (p->nChanges) {
        // the light of those tiles says that nothing goes there
        for (i = 0; i < 3 && p->light == LIGHT_TILE; i++) {
            q->tone[i] = GetMeanGain(p, i);
        }
        q->tileLight = false;
        q->layer = NULL;
    }
    if (p->light == LIGHT_ROOM) {
        memcpy(q->tone, room->layers[p->layer].average,
               sizeof(room->layers[p->layer].average));
    }
    return true;
}

static int OnCommand(const u_long* words, int available, void* data) {
    static Quads list;
    int used = 0;

    (void)data;
    list.n = 0;
    while (used + COMMAND_WORDS <= available && list.n < MAX_PIECES &&
           (words[used] >> 24 & 0xFF) == ROOMART_OPCODE) {
        list.n += ReadCommand(&words[used], &list.quads[list.n]);
        used += COMMAND_WORDS;
    }
    if (list.n) {
        Psyz_Draw_SDL3GPU(DrawQuads, &list);
    }
    return used;
}

static void SetCommand(
    u_long* code, int index, float x, float y, float w, float strength) {
    code[0] = (u_long)ROOMART_OPCODE << 24 | index;
    code[1] = Pack(x);
    code[2] = Pack(y);
    code[3] = Pack(w);
    code[4] = Pack(strength);
}

// The 3D view shows the original art, where the floor is not lower
static bool IsActive(void) {
    const Layer* l = room ? &room->layers[0] : NULL;

    // Pictures of a room with another size are not of this one: the shaft of the
    // entrance gets longer with the doors of the Saturn
    return pipeline && enabled && !View3D_IsShowing() && room && room->found &&
           roomStage == g_StageId && roomLeft == g_Tilemap.left &&
           roomTop == g_Tilemap.top &&
           (!l->tiles ||
            (l->w == g_Tilemap.hSize * 16 && l->h == g_Tilemap.vSize * 16));
}

bool RoomArt_LowersActors(void) { return IsActive() && room->nDrops; }

// how open is the window that a leaf belongs to: 0x400 would be a right angle
static float GetLeafAngle(const Piece* p) {
    const Entity* e = &g_Entities[STAGE_ENTITY_START];

    if (!p->leafEntity) {
        return 0;
    }
    for (; e < &g_Entities[TOTAL_ENTITY_COUNT]; e++) {
        if (e->entityId == p->leafEntity && e->step &&
            fabsf(e->posX.i.hi + g_Tilemap.scrollX.i.hi - p->leafX) < 8) {
            return e->ext.shuttingWindow.unk80;
        }
    }
    return 0;
}

// a picture of the room and those after it with the same layer and depth, in a
// single packet, but for those off the screen
static void AddPieces(OT_TYPE* ot, int first, int scrollX, int scrollY) {
    PiecesPacket* const ofFrame =
        packets[g_CurrentBuffer == &g_GpuBuffers[1]];
    PiecesPacket* used[MAX_PIECES / MAX_AT_ONCE + 1];
    const int order = room->pieces[first].order;
    const int layer = room->pieces[first].layer;
    const Piece* p;
    int i, n = 0, count = 0;
    float x, y;

    for (i = first; i < room->nPieces; i++) {
        p = &room->pieces[i];
        if (p->layer != layer || p->order != order || !IsInPlace(p)) {
            continue;
        }
        x = p->x - scrollX;
        y = p->y - scrollY;
        if (p->hasParallax) {
            x = p->x - g_Tilemap.scrollX.i.hi * p->parallax[0];
            y = p->y - g_Tilemap.scrollY.i.hi * p->parallax[1];
        }
        x += g_cameraOffsetX;
        y += g_cameraOffsetY;
        if (!p->wrap && (x + p->w < -WIDE_MORE - 16 ||
                         x > DISP_STAGE_W + WIDE_MORE + 16)) {
            continue;
        }
        if (n % MAX_AT_ONCE == 0) {
            used[count++] = &ofFrame[i]; // nobody else starts with that one
        }
        SetCommand(
            &used[count - 1]->code[COMMAND_WORDS * (n % MAX_AT_ONCE)], i, x, y,
            GetLeafAngle(p), 0);
        n++;
        setlen(used[count - 1], COMMAND_WORDS * ((n - 1) % MAX_AT_ONCE + 1));
    }
    // the last one to be added is the first to be drawn
    while (count) {
        AddPrim(&ot[order], used[--count]);
    }
}

void RoomArt_AddLayer(int layer, OT_TYPE* ot, int shift) {
    const BgLayer* bg = layer ? &g_BgLayers[layer - 1] : NULL;
    const int scrollX = bg ? bg->scrollX.i.hi : g_Tilemap.scrollX.i.hi;
    const int scrollY = bg ? bg->scrollY.i.hi : g_Tilemap.scrollY.i.hi;
    const u32 flags = bg ? bg->flags : g_Tilemap.flags;
    bool isFirst;
    int i, j;

    if (!pipeline || !enabled) {
        return;
    }
    UpdateRooms();
    if (!IsActive() || !room->layers[layer].replaced) {
        return;
    }
    if (bg) {
        UpdateLight(&room->layers[layer], bg->layout, bg->w * 16, bg->h * 16,
                    bg->tileDef, flags & LAYER_CLUT_ALT ? 0x100 : 0);
    } else {
        UpdateLight(&room->layers[layer], g_Tilemap.fg, g_Tilemap.hSize * 16,
                    g_Tilemap.vSize * 16, g_Tilemap.tileDef,
                    flags & LAYER_CLUT_ALT ? 0x100 : 0);
    }
    for (i = 0; i < room->nPieces; i++) {
        if (room->pieces[i].layer == layer) {
            isFirst = true;
            for (j = 0; j < i; j++) {
                isFirst &= room->pieces[j].layer != layer ||
                           room->pieces[j].order != room->pieces[i].order;
            }
            if (isFirst) {
                AddPieces(ot, i, scrollX - shift, scrollY);
            }
        }
    }
}

// is that tile, all of it, under a picture?
bool RoomArt_Covers(int layer, int x, int y, int tile) {
    const Layer* l;
    const Piece* p;
    int i;

    if (!IsActive()) {
        return false;
    }
    l = &room->layers[layer];
    for (i = 0, p = room->pieces; i < room->nPieces; i++, p++) {
        for (int j = 0; j < p->nChanges && p->layer == layer; j++) {
            if (p->changes[j][0] == y * l->w + x) {
                if (p->changes[j][1] == tile && IsInPlace(p)) {
                    return true;
                }
                break;
            }
        }
    }
    if (!l->replaced || x >= l->w || y >= l->h ||
        l->tiles[y * l->w + x] != tile) {
        return false;
    }
    for (i = 0, p = room->pieces; i < room->nPieces; i++, p++) {
        if (p->layer == layer && !p->hasParallax && !p->leafEntity &&
            !p->nChanges &&
            (p->wrap == WRAP_ALL || (x * 16 >= p->x && y * 16 >= p->y &&
                         x * 16 + 16 <= p->x + p->w &&
                         y * 16 + 16 <= p->y + p->h))) {
            return true;
        }
    }
    return false;
}

// ---- those who walk on the new floor

static s8 primDrops[MAX_PRIM_COUNT];
static bool primHasActor[MAX_PRIM_COUNT], primHidden[MAX_PRIM_COUNT];
static u32 actorsTimer; // of the frame that primDrops is about
static int nShadows;

// Is something at that x of the screen on the new floor? From 0 to 1, since it
// gets there little by little
static float GetPresence(int x) {
    const float at = x + g_Tilemap.scrollX.i.hi - room->actorsX;
    float t = ACTORS_RAMP;

    // where the room ends there is nothing to be in step with
    if (at < t && room->actorsX > 0) {
        t = at;
    }
    if (room->actorsW - at < t &&
        room->actorsX + room->actorsW < g_Tilemap.width) {
        t = room->actorsW - at;
    }
    t = t < 0 ? 0 : t / ACTORS_RAMP;
    return t * t * (3 - 2 * t);
}

// and how much lower must it be drawn
static int GetDrop(int x) {
    const float at = x + g_Tilemap.scrollX.i.hi;
    float (*d)[2] = room->drops;
    int i = 0;
    float drop;

    if (!room->nDrops) {
        return 0;
    }
    while (i < room->nDrops && d[i][0] <= at) {
        i++;
    }
    if (i == 0 || i == room->nDrops) {
        drop = d[i ? i - 1 : 0][1];
    } else {
        drop = d[i - 1][1] + (d[i][1] - d[i - 1][1]) * (at - d[i - 1][0]) /
                                 (d[i][0] - d[i - 1][0]);
    }
    return floorf(drop * GetPresence(x) + 0.5f);
}

// While Richter talks to Dracula, the player is hidden and an entity of the
// stage takes his place.
static bool IsPlayerOrDouble(const Entity* e) {
    return e == &PLAYER ||
           (g_StageId == STAGE_ST0 && (u16)e->animSet == ANIMSET_OVL(5));
}

// under the pictures of an entity, from the packets that draw them
static void AddShadow(const Entity* e, int first, int last) {
    const POLY_GT4* p;
    int x0 = 0x7FFF, x1 = -0x7FFF, bottom = -0x7FFF, i, x, y;
    float height, near, center, width;
    int drop;
    Collider col;
    Packet* shadow;

    for (i = first; i < last; i++) {
        p = &g_CurrentBuffer->polyGT4[i];
        x0 = MIN(x0, MIN(p->x0, p->x1));
        x1 = MAX(x1, MAX(p->x0, p->x1));
        bottom = MAX(bottom, MAX(p->y2, p->y3));
    }
    if (x1 - x0 < 8 || nShadows >= MAX_SHADOWS) {
        return;
    }
    x = e->posX.i.hi;
    y = e->posY.i.hi;
    drop = GetDrop(x);
    for (i = 0; i < 2 * SHADOW_REACH; i++) {
        g_api.CheckCollision(x, y + i, &col, 0);
        if (col.effects & EFFECT_SOLID) {
            break;
        }
    }
    height = y + i + g_cameraOffsetY + drop - bottom;
    near = 1 - (height < 0 ? 0 : height) / SHADOW_REACH;
    if (!i || near <= 0 || !(col.effects & EFFECT_SOLID)) {
        return;
    }
    // the cloak of the player is not what stands on the floor
    center = IsPlayerOrDouble(e) ? x + g_cameraOffsetX : (x0 + x1) / 2.0f;
    width = IsPlayerOrDouble(e) ? 40 : (x1 - x0) * 0.95f;
    shadow = &shadows[g_CurrentBuffer == &g_GpuBuffers[1]][nShadows];
    SetCommand(shadow->code, SHADOW_BIT | nShadows, center,
               y + i + g_cameraOffsetY + drop, width * (0.6f + 0.4f * near),
               room->shadow * near * GetPresence(x));
    setlen(shadow, COMMAND_WORDS);
    AddPrim(&g_CurrentBuffer->ot[room->floorOrder + 1], shadow);
    nShadows++;
}

// index: entity that is about to be drawn, or TOTAL_ENTITY_COUNT after them all
int RoomArt_NextActor(int index) {
    static int previous, first;
    Entity* e = &g_Entities[index];
    Primitive* prim;
    int i, drop = 0;
    bool hidden = false;

    if (!IsActive() ||
        (!room->nDrops && !room->shadow && !room->nHidden)) {
        return 0;
    }
    if (!index) {
        actorsTimer = g_Timer;
        nShadows = 0;
        previous = -1;
        memset(primHasActor, 0, sizeof(primHasActor));
        memset(primHidden, 0, sizeof(primHidden));
    }
    if (previous >= 0 && room->shadow > 0) {
        AddShadow(&g_Entities[previous], first, g_GpuUsage.gt4);
    }
    previous = -1;
    first = g_GpuUsage.gt4;
    if (index >= TOTAL_ENTITY_COUNT ||
        (!e->entityId && !e->animSet && !(e->flags & FLAG_HAS_PRIMS))) {
        return 0;
    }
    i = Scene_GetEntityRole(index);
    if ((i != SCENE_SCENERY || IsPlayerOrDouble(e)) &&
        e->zPriority >= ACTION_ORDER) {
        drop = GetDrop(e->posX.i.hi);
        if (GetPresence(e->posX.i.hi) > 0 && !(e->drawFlags & ENTITY_BLINK) &&
            (IsPlayerOrDouble(e) || i == SCENE_SERVANT ||
             (i == SCENE_ENEMY && e->hitPoints > 0))) {
            previous = index;
        }
    }
    if ((e->flags & FLAG_HAS_PRIMS) && e->primIndex >= 0 &&
        e->primIndex < MAX_PRIM_COUNT) {
        for (i = 0; i < room->nHidden && index >= STAGE_ENTITY_START; i++) {
            hidden |= e->entityId == room->hidden[i];
        }
        prim = &g_PrimBuf[e->primIndex];
        for (i = 0; prim >= g_PrimBuf && prim < &g_PrimBuf[MAX_PRIM_COUNT] &&
                    i < MAX_PRIM_COUNT;
             prim = prim->next, i++) {
            primHasActor[prim - g_PrimBuf] = true;
            primDrops[prim - g_PrimBuf] = drop;
            primHidden[prim - g_PrimBuf] = hidden;
        }
    }
    return drop;
}

bool RoomArt_HidesPrim(int index) {
    return IsActive() && actorsTimer == g_Timer && primHidden[index];
}

int RoomArt_GetPrimDrop(int index) {
    const Primitive* prim = &g_PrimBuf[index];

    if (!IsActive() || !room->nDrops || actorsTimer != g_Timer ||
        prim->priority < ACTION_ORDER || prim->priority >= HUD_ORDER) {
        return 0;
    }
    // something as wide as the screen is not in the room
    if ((prim->type & 0xF) == PRIM_G4 || (prim->type & 0xF) == PRIM_GT4) {
        if (abs(prim->x1 - prim->x0) > 200) {
            return 0;
        }
    } else if ((prim->type & 0xF) == PRIM_TILE && prim->u0 > 200) {
        return 0;
    }
    return primHasActor[index] ? primDrops[index] : GetDrop(prim->x0);
}

// ---- life

static SDL_GPUShader* CreateShader(SDL_GPUShaderStage stage) {
    const bool isVertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShaderCreateInfo info = {
        .stage = stage,
        .num_samplers = isVertex ? 0 : 2,
        .num_uniform_buffers = 1,
    };

    if (SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_MSL) {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = roomart_msl;
        info.code_size = roomart_msl_len;
        info.entrypoint = isVertex ? "roomart_vertex" : "roomart_fragment";
    } else if (SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = isVertex ? roomart_vert : roomart_frag;
        info.code_size = isVertex ? roomart_vert_len : roomart_frag_len;
        info.entrypoint = "main";
    } else {
        return NULL;
    }
    return SDL_CreateGPUShader(device, &info);
}

static void CreateShadow(void) {
    static const u16 one[4] = {0x3C00, 0x3C00, 0x3C00, 0x3C00};
    static u8 pixels[SHADOW_SIZE][SHADOW_SIZE][4];
    float dx, dy, d;
    int x, y;

    for (y = 0; y < SHADOW_SIZE; y++) {
        for (x = 0; x < SHADOW_SIZE; x++) {
            dx = (x + 0.5f) / SHADOW_SIZE * 2 - 1;
            dy = (y + 0.5f) / SHADOW_SIZE * 2 - 1;
            d = 1 - (dx * dx + dy * dy);
            pixels[y][x][3] = d > 0 ? d * d * (3 - 2 * d) * 255 : 0;
        }
    }
    shadowPicture = Art_CreateTexture(
        device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SHADOW_SIZE, SHADOW_SIZE,
        false, pixels, sizeof(pixels));
    noLight =
        Art_CreateTexture(device, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, 1,
                          1, false, one, sizeof(one));
}

void RoomArt_Init(SDL_GPUDevice* gpu) {
    const SDL_GPUColorTargetDescription target = {
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .blend_state =
            {
                .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_color_blendfactor =
                    SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                .color_blend_op = SDL_GPU_BLENDOP_ADD,
                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_alpha_blendfactor =
                    SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                .enable_blend = true,
            },
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        .target_info =
            {.color_target_descriptions = &target, .num_color_targets = 1},
    };
    SDL_GPUSamplerCreateInfo samplerInfo = {
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    };

    device = gpu;
    enabled = getenv("SOTN_ART") && *getenv("SOTN_ART");
    info.vertex_shader = CreateShader(SDL_GPU_SHADERSTAGE_VERTEX);
    info.fragment_shader = CreateShader(SDL_GPU_SHADERSTAGE_FRAGMENT);
    sharpSampler = SDL_CreateGPUSampler(device, &samplerInfo);
    samplerInfo.address_mode_u = samplerInfo.address_mode_v =
        SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    repeatSampler = SDL_CreateGPUSampler(device, &samplerInfo);
    samplerInfo.address_mode_u = samplerInfo.address_mode_v =
        SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    samplerInfo.min_filter = samplerInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
    samplerInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    samplerInfo.max_lod = 16;
    smoothSampler = SDL_CreateGPUSampler(device, &samplerInfo);
    samplerInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    repeatXSampler = SDL_CreateGPUSampler(device, &samplerInfo);
    CreateShadow();
    if (info.vertex_shader && info.fragment_shader && sharpSampler &&
        repeatSampler && repeatXSampler && smoothSampler && shadowPicture &&
        noLight) {
        pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    }
    SDL_ReleaseGPUShader(device, info.vertex_shader);
    SDL_ReleaseGPUShader(device, info.fragment_shader);
    if (!pipeline) {
        WARNF("no new art for the rooms: %s", SDL_GetError());
    }
    Psyz_GpuRegisterCommandHandler(ROOMART_OPCODE, OnCommand, NULL);
    jobsLock = SDL_CreateMutex();
    if (!SDL_GetAtomicInt(&isPaintedKnown)) {
        SDL_Thread* thread =
            SDL_CreateThread(ListPainted, "room list", NULL);

        if (thread) {
            SDL_DetachThread(thread);
        } else {
            ListPainted(NULL);
        }
    }
}

void RoomArt_Destroy(void) {
    if (!device) {
        return;
    }
    for (int i = 0; i < MAX_KEPT; i++) {
        ReleaseRoom(&kept[i]);
    }
    // those still reading use the device
    while (SDL_GetAtomicInt(&reading) || !SDL_GetAtomicInt(&isPaintedKnown)) {
        SDL_Delay(1);
    }
    // the last one to stop may still be letting it go
    SDL_LockMutex(jobsLock);
    SDL_UnlockMutex(jobsLock);
    SDL_DestroyMutex(jobsLock);
    jobsLock = NULL;
    room = NULL;
    roomStage = -1;
    SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
    SDL_ReleaseGPUTexture(device, shadowPicture);
    SDL_ReleaseGPUTexture(device, noLight);
    shadowPicture = noLight = NULL;
    SDL_ReleaseGPUSampler(device, sharpSampler);
    SDL_ReleaseGPUSampler(device, repeatSampler);
    SDL_ReleaseGPUSampler(device, repeatXSampler);
    SDL_ReleaseGPUSampler(device, smoothSampler);
    pipeline = NULL;
    sharpSampler = repeatSampler = repeatXSampler = smoothSampler = NULL;
    device = NULL;
}

bool RoomArt_IsOn(void) { return enabled; }

void RoomArt_Toggle(void) {
    if (!pipeline) {
        DebugMenu_Notify("This GPU cannot show the new art");
        return;
    }
    enabled = !enabled;
    DebugMenu_Notify(enabled ? "New art, in the rooms that have it (F3 goes back)"
                             : "Original art");
}
