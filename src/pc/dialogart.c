// SPDX-License-Identifier: AGPL-3.0-or-later
// The box of the dialogs, with a painted frame and letters that each have a
// width of their own.
//
// Every stage has its own copy of the code of the dialogs, but all of them
// write in the same way: each letter is moved from the font to a line in the
// VRAM, 8 by 8 points, and each line is a sprite of 192 by 12. Here the letters
// of a line are the ones that look the same in the font. When each one comes,
// and where a line ends, is still up to the game.
//
// It is in the effects.json of effectart.c, made by tools/port/dialog_pack.py:
// "dialog":{"text":{"picture":"a.png","shadow":"b.png","scale":[12,9.6],
//   "base":8.4,"space":2.1,"letters":[[65,0,0,40,60,-2,50,5.1]]},
//   "name":{...},"panel":"c.png","frame":"d.png","scale":8,"anchor":[22,33],
//   "slice":[20.5,22,20.5,22],"center":"e.png","centerAnchor":[122,80]}
//
// "scale" is how many points of the PNG a point of the game takes, and "base"
// how far down the line the letters stand. Each letter is its code, where it is
// in both PNG (left, top, width and height), how far its corner is to the left
// of the pen and above the base, in points of the PNG, and how much the pen
// goes on, in points of the game. The shadows go under all the letters. "panel"
// goes on the blue of the game, to have the text easier to read. "anchor" is
// where the corner of the box is in the PNG of the frame, and "slice" how many
// points of the game each side of it has (left, top, right and bottom) that are
// not stretched, as the box gets smaller when it closes. "center" is optional
// and goes in the middle of the lower side, with that point of it on the edge.
#include "dialogart.h"
#include <SDL3/SDL.h>
#include <psyz/gpu.h>
#include <string.h>
#include "art_text.h"
#include "effectart.h"
#include "pc.h"
#include "vramcopy.h"

#define FONT_PAGE 0x1E
#define FONT_X 0x380 // in the VRAM
#define FONT_Y 0x100
#define FIRST_CODE ART_FIRST_CODE
#define CODE_COUNT ART_CODE_COUNT // 6 rows of 16
#define LETTER_SIZE 8
#define LINE_WIDTH 192
#define LINE_HEIGHT 12
#define COLUMNS (LINE_WIDTH / LETTER_SIZE)
#define MAX_LINES 8
#define MAX_TRIES 10 // each one takes a frame
#define MAX_NAME 32
#define STRIP_Y 0xD4 // see BottomCornerText in src/st/popup.h
#define STRIP_ORDER 0x1F0
#define STRIP_BASE 5.3f // from there to where the letters stand, with the small
                        // ones in the middle of the strip
#define STRIP_SIZE 1.3f
#define STRIP_ROOM 8 // that is left between the letters and the ends of it
#define NAME_PALETTE PAL_UNK_196
#define BOX_WIDTH 0xF4
#define BOX_HEIGHT 0x48
#define BOX_ORDER 0x1FD
#define FRAME_ORDER 0x1FF // over the faces

typedef struct {
    int x, y; // in the VRAM
    bool isKnown;
    bool isStrange; // it has something that is not in the font
    int tries;      // to read it from the GPU
    u8 codes[COLUMNS]; // zero if there is none
    unsigned used;
} VramLine;

static ArtFont text, name;
static ArtFrame frame;
static SDL_GPUTexture *panel, *center;
// in points of the game
static float centerSize[2], centerAnchor[2];
static bool isRead;
static VramLine lines[MAX_LINES];
static unsigned now, seenAt;
static OT_TYPE* framePacket; // of this frame, once it is there
typedef struct {
    int code, x, y;
    SPRT* sprite;
} NameLetter;
typedef struct {
    NameLetter letters[MAX_NAME];
    int count;
    bool isStrange; // it has something that is not in the font
    OT_TYPE* order;
} NameList;
static NameList names, stripName;

// ---- reading

void DialogArt_Read(
    SDL_GPUDevice* gpu, const char* folder, const Json* dialog) {
    static const float box[2] = {BOX_WIDTH, BOX_HEIGHT};
    const Json* middle = ArtJson_Get(dialog, "center");
    const float scale = ArtJson_Number(dialog, "scale", 0);
    int size[2] = {0};

    if (!dialog) {
        return;
    }
    panel = ArtText_ReadPicture(
        gpu, folder, ArtJson_Get(dialog, "panel"), NULL, NULL);
    center = middle ? ArtText_ReadPicture(gpu, folder, middle, size, NULL)
                    : NULL;
    if (!panel || scale <= 0 ||
        !ArtText_ReadFrame(gpu, folder, dialog, ArtJson_Get(dialog, "frame"),
                           box, &frame) ||
        (middle &&
         (!center || !ArtText_ReadNumbers(ArtJson_Get(dialog, "centerAnchor"),
                                          centerAnchor, 2))) ||
        !ArtText_ReadFont(gpu, folder, ArtJson_Get(dialog, "text"), &text) ||
        !ArtText_ReadFont(gpu, folder, ArtJson_Get(dialog, "name"), &name)) {
        WARNF("dialogart: the dialog in '%s' is invalid", folder);
        return;
    }
    for (int i = 0; i < 2; i++) {
        centerSize[i] = size[i] / scale;
        centerAnchor[i] /= scale;
    }
    isRead = true;
}

void DialogArt_Free(SDL_GPUDevice* gpu) {
    ArtText_FreeFont(gpu, &text);
    ArtText_FreeFont(gpu, &name);
    SDL_ReleaseGPUTexture(gpu, frame.picture);
    SDL_ReleaseGPUTexture(gpu, panel);
    SDL_ReleaseGPUTexture(gpu, center);
    frame = (ArtFrame){0};
    panel = center = NULL;
    isRead = false;
}

// ---- what each line of the VRAM has

static bool Touches(const VramLine* l, int x, int y, int w, int h) {
    return l->used && l->x < x + w && l->x + LINE_WIDTH / 4 > x &&
           l->y < y + h && l->y + LINE_HEIGHT > y;
}

void DialogArt_OnWrite(int x, int y, int w, int h) {
    for (int i = 0; i < MAX_LINES; i++) {
        VramLine* l = &lines[i];

        if (Touches(l, x, y, w, h)) {
            l->isKnown = false;
            l->tries = 0;
        }
    }
}

// False if there is something that is not in the font. isSure is false if it
// came from the GPU.
static bool ReadLine(VramLine* l, bool* isSure) {
    static u8 font[CODE_COUNT / 16 * LETTER_SIZE][64];
    static u8 pixels[LINE_HEIGHT][LINE_WIDTH / 2];
    RECT from = {FONT_X, FONT_Y, 32, CODE_COUNT / 16 * LETTER_SIZE};
    RECT rect = {l->x, l->y, LINE_WIDTH / 4, LINE_HEIGHT};

    *isSure = VramCopy_Read(&from, font);
    *isSure &= VramCopy_Read(&rect, pixels);
    memset(l->codes, 0, sizeof(l->codes));
    for (int i = 0; i < COLUMNS; i++) {
        bool isEmpty = true;

        for (int y = 0; y < LETTER_SIZE; y++) {
            for (int x = 0; x < 4; x++) {
                isEmpty &= !pixels[y][i * 4 + x];
            }
        }
        for (int c = 0; !isEmpty && !l->codes[i]; c++) {
            bool isSame = true;

            if (c == CODE_COUNT) {
                return false;
            }
            for (int y = 0; y < LETTER_SIZE; y++) {
                isSame &= !memcmp(&pixels[y][i * 4],
                                  &font[c / 16 * LETTER_SIZE + y][c % 16 * 4],
                                  4);
            }
            if (isSame) {
                l->codes[i] = FIRST_CODE + c;
            }
        }
    }
    return true;
}

static const VramLine* FindLine(int x, int y) {
    VramLine* found = &lines[0];

    for (int i = 0; i < MAX_LINES; i++) {
        if (lines[i].used && lines[i].x == x && lines[i].y == y) {
            found = &lines[i];
            break;
        }
        if (lines[i].used < found->used) {
            found = &lines[i];
        }
    }
    if (!found->used || found->x != x || found->y != y) {
        *found = (VramLine){.x = x, .y = y};
    }
    found->used = now;
    if (!found->isKnown) {
        bool isSure;

        found->isStrange = !ReadLine(found, &isSure);
        if (found->isStrange) {
            INFOF("dialogart: the line at %d,%d is not of the font", x, y);
        }
        found->isKnown =
            isSure || !found->isStrange || ++found->tries == MAX_TRIES;
    }
    return found->isStrange ? NULL : found;
}

// ---- drawing

static const float all[4] = {0, 0, 1, 1};

static bool AddLine(
    OT_TYPE* ot, const VramLine* l, float left, float top, float fade) {
    const int first = EffectArt_Begin();
    bool isAdded = first >= 0;
    int count = 0;

    for (int i = 0; i < COLUMNS; i++) {
        if (l->codes[i]) {
            count = i + 1;
            isAdded &= ArtText_Has(&text, l->codes[i]);
        }
    }
    for (int pass = 0; isAdded && pass < 2; pass++) {
        float pen = left;

        // the first one is empty in all of them
        for (int i = !l->codes[0]; i < count; i++) {
            const int code = l->codes[i] ? l->codes[i] : ' ';

            isAdded = isAdded &&
                      ArtText_AddLetter(
                          &text, pass ? text.picture : text.shadow, code, pen,
                          top + text.base, &(ArtStyle){.fade = fade});
            pen += ArtText_GetAdvance(&text, code);
        }
    }
    if (first >= 0) {
        EffectArt_End(ot, first, isAdded);
    }
    return isAdded;
}

// Each letter is a sprite, and they do not come from left to right when the
// game had no place for all of them together: they wait for the last one. The
// ones of the game are there until then, for a name that can't be written here
static void AddName(NameList* list, OT_TYPE* ot, SPRT* s) {
    const int code = FIRST_CODE + s->v0 / LETTER_SIZE * 16 + s->u0 / 8;
    NameLetter* l = list->letters;
    int i = list->count;

    if (list->count == MAX_NAME || !ArtText_Has(&name, code)) {
        list->isStrange = true;
        return;
    }
    for (; i && (l[i - 1].y > s->y0 ||
                 (l[i - 1].y == s->y0 && l[i - 1].x > s->x0));
         i--) {
        l[i] = l[i - 1];
    }
    l[i] = (NameLetter){code, s->x0, s->y0, s};
    list->count++;
    list->order = ot;
}

// How much the pen goes on because of where the letter is after the one before
// it, or negative if it starts somewhere else
static float GetSpace(const NameList* list, int i) {
    const NameLetter* l = &list->letters[i];
    const int ahead = i && l[-1].y == l->y ? l->x - l[-1].x : 0;

    return ahead == FONT_GAP                ? 0
           : ahead == FONT_GAP + FONT_SPACE ? name.space
                                            : -1;
}

// The one of an item or of an enemy is alone in its strip: a bit bigger, and in
// the middle of what the letters of the game take
static float PlaceInStrip(const NameList* list, float* size) {
    const float left = list->letters[0].x;
    const float right = list->letters[list->count - 1].x + LETTER_SIZE;
    float width = 0;

    for (int i = 0; i < list->count; i++) {
        width += SDL_max(GetSpace(list, i), 0) +
                 ArtText_GetAdvance(&name, list->letters[i].code);
    }
    *size = SDL_min(STRIP_SIZE, (right - left + STRIP_ROOM) / width);
    return (left + right - width * *size) / 2;
}

static void EndNames(NameList* list, bool isStrip) {
    const int first =
        list->count && !list->isStrange ? EffectArt_Begin() : -1;
    float size = 1;
    const float start =
        first >= 0 && isStrip ? PlaceInStrip(list, &size) : 0;
    const ArtStyle style = {.size = size};
    bool isAdded = first >= 0;

    for (int pass = 0; isAdded && pass < 2; pass++) {
        SDL_GPUTexture* picture = pass ? name.picture : name.shadow;
        float pen = start;

        for (int i = 0; i < list->count; i++) {
            const NameLetter* l = &list->letters[i];
            const float space = GetSpace(list, i);

            if (space >= 0) {
                pen += space * size;
            } else if (!isStrip) {
                pen = l->x;
            }
            isAdded =
                isAdded &&
                ArtText_AddLetter(&name, picture, l->code, pen,
                                  l->y + (isStrip ? STRIP_BASE : name.base),
                                  &style);
            pen += ArtText_GetAdvance(&name, l->code) * size;
        }
    }
    if (first >= 0) {
        isAdded = EffectArt_End(list->order, first, isAdded) != NULL;
    }
    for (int i = 0; isAdded && i < list->count; i++) {
        setlen(list->letters[i].sprite, 0); // it stays in the table, empty
    }
    list->count = 0;
    list->isStrange = false;
}

void DialogArt_EndSprites(void) {
    EndNames(&names, false);
    EndNames(&stripName, true);
}

bool DialogArt_AddSprite(
    OT_TYPE* ot, SPRT* s, unsigned tpage, unsigned clut) {
    const VramLine* l;
    const bool isStrip = ot == &g_CurrentBuffer->ot[STRIP_ORDER] &&
                         s->y0 == STRIP_Y + g_cameraOffsetY;
    int bottom;

    if (!isRead || !(isStrip || DialogArt_IsOpen()) || !EffectArt_IsReady() ||
        (tpage & 0x180)) {
        return false;
    }
    if (clut == NAME_PALETTE && (tpage & 0x1F) == FONT_PAGE &&
        s->w == LETTER_SIZE && s->h == LETTER_SIZE &&
        s->v0 < CODE_COUNT / 16 * LETTER_SIZE && s->u0 < 128) {
        AddName(isStrip ? &stripName : &names, ot, s);
        return false;
    }
    if (isStrip) {
        stripName.isStrange = true; // or half of it would be of each font
        return false;
    }
    // the first line leaves from its top, and its end stays where it is
    bottom = s->v0 + s->h;
    if (s->w != LINE_WIDTH || !s->h || s->h > LINE_HEIGHT || s->u0 % 8 ||
        bottom < LINE_HEIGHT) {
        return false;
    }
    l = FindLine((tpage & 15) * 64 + s->u0 / 4,
                 (tpage & 16 ? 256 : 0) + bottom - LINE_HEIGHT);
    return l && AddLine(ot, l, s->x0, s->y0 - (LINE_HEIGHT - s->h),
                        1 - (float)s->h / LINE_HEIGHT);
}

static bool AddFrame(const float inside[4], float fade) {
    const ArtStyle style = {.fade = fade};

    if (!ArtText_AddFrame(&frame, inside, &style)) {
        return false;
    }
    if (center) {
        const float left = (inside[0] + inside[2]) / 2 - centerAnchor[0];
        const float top = inside[3] - centerAnchor[1];
        const float box[4] = {
            left, top, left + centerSize[0], top + centerSize[1]};

        return ArtText_AddPicture(center, box, all, &style);
    }
    return true;
}

void DialogArt_AddBox(OT_TYPE* ot, const POLY_G4* p, int priority) {
    // it comes in red
    const float fade = SDL_min(p->r0 / 128.0f, 1);
    const float inside[4] = {p->x0, p->y0, p->x1, p->y2};
    int first;

    if (!isRead || priority != BOX_ORDER || p->x1 - p->x0 != BOX_WIDTH ||
        p->x2 != p->x0 || p->x3 != p->x1 || p->y1 != p->y0 ||
        p->y3 != p->y2 || p->y2 <= p->y0 || !(getcode(p) & 2) ||
        !EffectArt_IsReady()) {
        return;
    }
    seenAt = now;
    first = EffectArt_Begin();
    if (first >= 0) {
        EffectArt_End(ot, first,
                      ArtText_AddPicture(
                          panel, inside, all, &(ArtStyle){.fade = fade}));
    }
    first = EffectArt_Begin();
    if (first >= 0) {
        framePacket = EffectArt_End(
            ot + FRAME_ORDER - BOX_ORDER, first, AddFrame(inside, fade));
    }
}

bool DialogArt_IsOpen(void) { return isRead && seenAt && now - seenAt < 2; }

// What is added last is drawn first, so what comes before the frame has nothing
// to do: the frame goes under it
OT_TYPE* DialogArt_GetFront(void) {
    return framePacket ? framePacket : &g_CurrentBuffer->ot[FRAME_ORDER];
}

void DialogArt_OnFrame(void) {
    now++;
    framePacket = NULL;
}
