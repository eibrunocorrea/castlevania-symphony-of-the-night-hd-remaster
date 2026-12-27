// SPDX-License-Identifier: AGPL-3.0-or-later
// The title, the screens that come before the game, the text that goes up after
// the prologue and the end of the game, with paintings.
//
// They are in the effects.json of effectart.c:
// "screens":[{"name":"title","items":[{"picture":"a.png","page":136,"clut":16,
//   "cut":[0,0,128,240],"part":[0,0,480,1440]}]}],
// "screenText":{"text":{...},"label":{...},"info":{...},"gothic":{...},
//   "name":{...}}
//
// Each item is a piece of the VRAM, in points of its page (left, top, width and
// height), with the colors of one palette, and "part" is the same in the PNG,
// which can have the pieces that the game puts side by side. No hash is needed:
// nothing else is there in these screens. "margin":[6,6] is how many points of
// the game the part has all around that are out of the piece. What the game
// draws with half of its light goes that way too, but with "half":1 it is the
// PNG that says how much of what is behind shows, and with "light":1 all of it
// comes and goes with its light, as the letters at the end of the game.
//
// A screen that is only seen in some stages can have "stages":["st0"], to not
// be in the GPU all the time.
//
// A screen can also have "wide":[{"picture":"b.png","at":[-88,0,88,240]}], for
// what is out of the 4:3 picture on a wide screen, which is black otherwise. "at"
// is where it goes, in the points of that screen (left, top, width and height).
// It has the light of the first item, which has to be the background. Or else,
// with "over":[24,[0,0,255,144]], it goes along with the items that have that
// page and that cut, as something that moves in the background. With "along":1
// "at" is from the corner of that item, and goes where it goes. "part" is the
// same as in the items, for a picture with more than one of them.
//
// The fonts are as in dialogart.c. "text" is for the letters of 8 by 8 and for
// the numbers, "label" for the words in the summary of a file, "info" for the
// messages, "gothic" for the words of 16 by 16 and "name" for whose file it is.
// Where a name is written each letter has its own place, and stays there. The
// one of the text that goes up after the prologue is apart, in "scrollText".
#include "screenart.h"
#include <SDL3/SDL.h>
#include <string.h>
#include "art_text.h"
#include "effectart.h"
#include "pc.h"

#define MAX_ITEMS 1024
#define MAX_SIDES 128
#define MAX_PICTURES 256
#define PAGE_BITS 0x19F // of a tpage: where it is and how many colors it has
#define LINE_COUNT 16   // of the VRAM, for the messages
#define LINE_HEIGHT 16
#define LINE_PAGE 6
#define LINE_PALETTE 0x1A1
#define NAME_LINE 6
#define KIND_LINE 8
#define SMALL_NAME_LINE 10 // when it is asked again
#define SMALL_KIND_LINE 12
#define MAX_LETTERS 64
#define TEXT_ORDER 0x20 // see DrawGlyph
#define SIGN_PAGE 0xC
#define SIGN_PALETTE 0x200
#define SUMMARY_RIGHT 0x100
#define KIND_RIGHT 0x106
#define SUMMARY_TEXT 0xA4
#define SUMMARY_WIDTH 104 // from there
#define SUMMARY_MIDDLE 0xC0
#define CARD_MIDDLE 0x40 // the second one is a whole 0x100 to the right
#define TEXT_BASE 7
#define SCROLL_PAGE 8 // and the right side of the lines is in the next one
#define SCROLL_PALETTE 0x221
#define SCROLL_MIDDLE 251 // all of the lines are around it in the disk

typedef struct {
    char* name;
    void* texture; // or NULL while the player is in another stage
    int size[2];
    ArtStages stages;
} Picture;

typedef struct {
    Picture* picture;
    int page, clut;
    float cut[4]; // left, top, right and bottom
    float uv[4];
    float out[2], outUv[2];
    bool isHalf, isLight;
} Item;

typedef struct {
    Picture* picture;
    float at[4]; // left, top, right and bottom
    int first;   // item of the background
    int page;    // or what it is over, or -1
    float cut[4];
    float uv[4];
    bool isAlong;
} WideSide;

// What is in a line of the text that goes up: only the first ones are there yet
typedef struct {
    char text[MAX_LETTERS];
    int count;
} ScrollLine;

enum Side { SIDE_LEFT, SIDE_MIDDLE, SIDE_RIGHT };

static Item items[MAX_ITEMS];
static int itemCount;
static WideSide sides[MAX_SIDES];
static int sideCount;
static bool hasSides; // in this frame
static Picture pictures[MAX_PICTURES];
static int pictureCount;
static ArtFont text, label, info, gothic, name;
static bool hasText;
static SDL_AtomicInt isRead;
static bool isMissed; // something whose picture is not here yet
static char lines[LINE_COUNT][MAX_LETTERS];
static bool isLineKept[LINE_COUNT];
static ArtFont scroll;
static bool hasScroll;
static ScrollLine scrollLines[LINE_COUNT];

// ---- reading

// Only how big it is, from the start of the PNG
static bool ReadSize(const char* folder, const char* name, int size[2]) {
    static const u8 start[] = {0x89, 'P', 'N', 'G'};
    u8 head[24];
    char path[1024];
    SDL_IOStream* f;
    bool isRead;

    SDL_snprintf(path, sizeof(path), "%s/%s", folder, name);
    f = SDL_IOFromFile(path, "rb");
    isRead = f && SDL_ReadIO(f, head, sizeof(head)) == sizeof(head) &&
             !memcmp(head, start, sizeof(start));
    SDL_CloseIO(f);
    for (int i = 0; isRead && i < 2; i++) {
        const u8* at = &head[16 + i * 4];

        size[i] = at[0] << 24 | at[1] << 16 | at[2] << 8 | at[3];
        isRead = size[i] > 0;
    }
    if (!isRead) {
        WARNF("screenart: cannot read '%s'", path);
    }
    return isRead;
}

static SDL_GPUTexture* GetTexture(Picture* p) {
    return SDL_GetAtomicPointer(&p->texture);
}

static Picture* ReadPicture(SDL_GPUDevice* gpu, const char* folder,
                            const Json* file, const ArtStages* stages) {
    Picture* p = &pictures[pictureCount];

    if (!file || file->kind != JSON_TEXT) {
        return NULL;
    }
    for (int i = 0; i < pictureCount; i++) {
        if (!strcmp(pictures[i].name, file->text)) {
            return &pictures[i];
        }
    }
    if (pictureCount == MAX_PICTURES || !(p->name = SDL_strdup(file->text))) {
        return NULL;
    }
    // One that cannot be read is only tried once. The title can be the first
    // thing of all, and goes later if the game starts somewhere else
    p->stages = *stages;
    if (!ArtText_IsOfStage(stages, "sel", false)) {
        ReadSize(folder, p->name, p->size);
    } else {
        p->texture = ArtText_ReadPicture(gpu, folder, file, p->size, NULL);
        p->size[0] = p->texture ? p->size[0] : 0;
    }
    pictureCount++;
    return p;
}

static bool ReadItem(SDL_GPUDevice* gpu, const char* folder, const Json* value,
                     const ArtStages* stages, Item* to) {
    Picture* p =
        ReadPicture(gpu, folder, ArtJson_Get(value, "picture"), stages);
    const Json* margin = ArtJson_Get(value, "margin");
    float cut[4], part[4], out[2] = {0};

    *to = (Item){.page = ArtJson_Number(value, "page", -1),
                 .clut = ArtJson_Number(value, "clut", -1),
                 .isHalf = ArtJson_Number(value, "half", 0) != 0,
                 .isLight = ArtJson_Number(value, "light", 0) != 0};
    if (!p || !p->size[0] || to->page < 0 || to->clut < 0 ||
        !ArtText_ReadNumbers(ArtJson_Get(value, "cut"), cut, 4) ||
        !ArtText_ReadNumbers(ArtJson_Get(value, "part"), part, 4) ||
        (margin && !ArtText_ReadNumbers(margin, out, 2))) {
        return false;
    }
    for (int i = 0; i < 2; i++) {
        const float whole = cut[i + 2] + 2 * out[i];

        if (cut[i + 2] <= 0 || part[i + 2] <= 0 || part[i] < 0 || out[i] < 0 ||
            part[i] + part[i + 2] > p->size[i] + 1) { // it can be rounded
            return false;
        }
        to->cut[i] = cut[i];
        to->cut[i + 2] = cut[i] + cut[i + 2];
        to->out[i] = out[i];
        to->outUv[i] = out[i] / whole * part[i + 2] / p->size[i];
        to->uv[i] = part[i] / p->size[i] + to->outUv[i];
        to->uv[i + 2] =
            (part[i] + part[i + 2]) / p->size[i] - to->outUv[i];
    }
    to->picture = p;
    return true;
}

static bool ReadSide(SDL_GPUDevice* gpu, const char* folder, const Json* value,
                     const ArtStages* stages, int first, WideSide* to) {
    Picture* p =
        ReadPicture(gpu, folder, ArtJson_Get(value, "picture"), stages);
    const Json* over = ArtJson_Get(value, "over");
    const Json* piece = ArtJson_Get(value, "part");
    float part[4];

    *to = (WideSide){.first = first, .page = -1, .uv = {0, 0, 1, 1},
                     .isAlong = ArtJson_Number(value, "along", 0) != 0};
    if (!p || !p->size[0] ||
        !ArtText_ReadNumbers(ArtJson_Get(value, "at"), to->at, 4) ||
        (piece && !ArtText_ReadNumbers(piece, part, 4))) {
        return false;
    }
    for (int i = 0; piece && i < 2; i++) {
        to->uv[i] = part[i] / p->size[i];
        to->uv[i + 2] = (part[i] + part[i + 2]) / p->size[i];
    }
    if (over) {
        if (!over->first ||
            !ArtText_ReadNumbers(over->first->next, to->cut, 4)) {
            return false;
        }
        to->page = over->first->number;
    }
    for (int i = 0; i < 2; i++) {
        to->at[i + 2] += to->at[i];
        to->cut[i + 2] += to->cut[i];
    }
    to->picture = p;
    return true;
}

void ScreenArt_Read(SDL_GPUDevice* gpu, const char* folder, const Json* list,
                    const Json* words, const Json* scrollFont) {
    const struct {
        const char* name;
        ArtFont* font;
    } fonts[] = {{"text", &text},
                 {"label", &label},
                 {"info", &info},
                 {"gothic", &gothic},
                 {"name", &name}};
    const Json* screen =
        list && list->kind == JSON_ARRAY ? list->first : NULL;

    for (; screen; screen = screen->next) {
        const Json* one = ArtJson_Get(screen, "items");
        const int start = itemCount;
        ArtStages stages;
        int number = 1;

        if (!ArtText_ReadStages(screen, &stages)) {
            WARNF("screenart: the stages of a screen are invalid");
            continue;
        }

        for (one = one ? one->first : NULL; one; one = one->next, number++) {
            if (itemCount == MAX_ITEMS) {
                WARNF("screenart: more than %d pieces", MAX_ITEMS);
                break;
            }
            if (ReadItem(gpu, folder, one, &stages, &items[itemCount])) {
                itemCount++;
            } else {
                WARNF("screenart: piece %d is invalid", number);
            }
        }
        one = ArtJson_Get(screen, "wide");
        for (one = one ? one->first : NULL; one && itemCount > start;
             one = one->next) {
            if (sideCount == MAX_SIDES ||
                !ReadSide(
                    gpu, folder, one, &stages, start, &sides[sideCount])) {
                WARNF("screenart: a side of a wide screen is invalid");
                continue;
            }
            sideCount++;
        }
    }
    hasText = words != NULL;
    for (int i = 0; hasText && i < LEN(fonts); i++) {
        hasText = ArtText_ReadFont(
            gpu, folder, ArtJson_Get(words, fonts[i].name), fonts[i].font);
        if (!hasText) {
            WARNF("screenart: the letters '%s' are invalid", fonts[i].name);
        }
    }
    hasScroll = scrollFont && ArtText_ReadFont(gpu, folder, scrollFont, &scroll);
    if (scrollFont && !hasScroll) {
        WARNF("screenart: the letters 'scrollText' are invalid");
    }
    SDL_SetAtomicInt(&isRead, itemCount > 0 || hasText || hasScroll);
}

void ScreenArt_Free(SDL_GPUDevice* gpu) {
    ArtFont* const fonts[] = {&text, &label, &info, &gothic, &name, &scroll};

    SDL_SetAtomicInt(&isRead, 0);
    for (int i = 0; i < LEN(fonts); i++) {
        ArtText_FreeFont(gpu, fonts[i]);
    }
    for (int i = 0; i < pictureCount; i++) {
        SDL_ReleaseGPUTexture(gpu, pictures[i].texture);
        SDL_free(pictures[i].name);
        pictures[i] = (Picture){0};
    }
    pictureCount = itemCount = sideCount = 0;
    hasText = hasScroll = false;
}

void ScreenArt_ReadStage(
    SDL_GPUDevice* gpu, const char* folder, const char* stage, bool isMaria) {
    for (int i = 0; SDL_GetAtomicInt(&isRead) && i < pictureCount; i++) {
        Picture* p = &pictures[i];

        if (!ArtText_IsAlways(&p->stages) && p->size[0] && !GetTexture(p) &&
            ArtText_IsOfStage(&p->stages, stage, isMaria)) {
            const Json file = {.kind = JSON_TEXT, .text = p->name};
            int size[2];

            SDL_SetAtomicPointer(
                &p->texture,
                ArtText_ReadPicture(gpu, folder, &file, size, NULL));
        }
    }
}

void ScreenArt_LeaveStages(
    SDL_GPUDevice* gpu, const char* stage, bool isMaria) {
    for (int i = 0; i < pictureCount; i++) {
        if (!ArtText_IsOfStage(&pictures[i].stages, stage, isMaria)) {
            SDL_ReleaseGPUTexture(
                gpu, SDL_SetAtomicPointer(&pictures[i].texture, NULL));
        }
    }
}

static bool IsOn(void) {
    return EffectArt_IsReadyForScreens() && SDL_GetAtomicInt(&isRead);
}

// ---- figures

static const Item* FindItem(int page, int clut, const float taken[4]) {
    for (int i = 0; i < itemCount; i++) {
        const Item* t = &items[i];

        if (t->page == page && t->clut == clut && taken[0] >= t->cut[0] &&
            taken[1] >= t->cut[1] && taken[2] <= t->cut[2] &&
            taken[3] <= t->cut[3]) {
            if (GetTexture(t->picture)) {
                return t;
            }
            isMissed |= !ArtText_IsAlways(&t->picture->stages);
        }
    }
    return NULL;
}

bool ScreenArt_TakeMissed(void) {
    const bool wasMissed = isMissed;

    isMissed = false;
    return wasMissed;
}

// What goes along with that item on a wide screen
static bool AddSides(const Item* item, const float box[4], const float tint[3],
                     float fade) {
    bool isAdded = true;

    for (int i = 0; g_WideMargin && isAdded && i < sideCount; i++) {
        const WideSide* s = &sides[i];
        SDL_GPUTexture* picture = GetTexture(s->picture);
        const bool isOver =
            s->page == item->page && !memcmp(s->cut, item->cut, sizeof(s->cut));

        if (picture && (s->page < 0 ? item == &items[s->first] : isOver)) {
            float at[4];

            for (int j = 0; j < 4; j++) {
                at[j] = s->at[j] + (s->isAlong ? box[j & 1] : 0);
            }
            isAdded = EffectArt_AddPicture(picture, at, s->uv, tint, fade);
            hasSides |= isAdded && s->page < 0;
        }
    }
    return isAdded;
}

bool ScreenArt_TakesSides(void) {
    const bool had = hasSides;

    hasSides = false;
    return had;
}

// code and rgb as in the figure of the game, which box is on the screen
static bool AddItem(OT_TYPE* ot, const float box[4], const float taken[4],
                    int page, int clut, int code, const u8 rgb[3]) {
    const Item* t = FindItem(page, clut, taken);
    float to[4], uv[4], tint[3], fade;
    int first;
    bool isAdded;

    if (!t || (first = EffectArt_Begin()) < 0) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        const int axis = i & 1;
        const float size = t->cut[axis + 2] - t->cut[axis];
        const float at = (taken[i] - t->cut[axis]) / size;
        const int side = i < 2 ? -1 : 1;

        to[i] = box[i];
        uv[i] = t->uv[axis] + at * (t->uv[axis + 2] - t->uv[axis]);
        if (taken[i] == t->cut[i]) {
            to[i] += side * t->out[axis];
            uv[i] += side * t->outUv[axis];
        }
    }
    for (int i = 0; i < 3; i++) {
        tint[i] = code & 1 ? 1 : rgb[i] / 128.0f;
    }
    fade = (code & 2) && !t->isHalf ? 0.5f : 0;
    if (t->isLight) {
        fade = 1 - MIN(tint[0], 1);
        tint[0] = tint[1] = tint[2] = 1;
    }
    isAdded = EffectArt_AddPicture(
                  GetTexture(t->picture), to, uv, tint, fade) &&
              AddSides(t, box, tint, fade);
    EffectArt_End(ot, first, isAdded);
    return isAdded;
}

bool ScreenArt_AddPoly(OT_TYPE* ot, const POLY_GT4* p, unsigned clut) {
    const float box[4] = {p->x0, p->y0, p->x3, p->y3};
    const float taken[4] = {p->u0, p->v0, p->u3, p->v3};

    return IsOn() && p->x0 == p->x2 && p->x1 == p->x3 && p->y0 == p->y1 &&
           p->y2 == p->y3 && p->u0 == p->u2 && p->u1 == p->u3 &&
           p->v0 == p->v1 && p->v2 == p->v3 && p->u0 < p->u3 &&
           p->v0 < p->v3 &&
           AddItem(ot, box, taken, p->tpage & PAGE_BITS, clut, getcode(p),
                   &p->r0);
}

// ---- letters

// Negative if there is a letter that the font does not have
static float GetWidth(const ArtFont* f, const char* s) {
    float width = 0;

    for (int i = 0; s[i]; i++) {
        if (!ArtText_Has(f, s[i])) {
            return -1;
        }
        width += ArtText_GetAdvance(f, s[i]);
    }
    return width;
}

// Where x is depends on side, and y is where the letters stand
static bool AddLetters(OT_TYPE* ot, const ArtFont* f, const char* s, float x,
                       float y, enum Side side) {
    const ArtStyle style = {0};
    const float width = GetWidth(f, s);
    int first;
    bool isAdded = true;

    if (width < 0 || (first = EffectArt_Begin()) < 0) {
        return false;
    }
    x -= side == SIDE_LEFT ? 0 : side == SIDE_RIGHT ? width : width / 2;
    for (int pass = 0; pass < 2; pass++) {
        float pen = x;

        for (int i = 0; isAdded && s[i]; i++) {
            isAdded = ArtText_AddLetter(
                f, pass ? f->picture : f->shadow, s[i], pen, y, &style);
            pen += ArtText_GetAdvance(f, s[i]);
        }
    }
    EffectArt_End(ot, first, isAdded);
    return isAdded;
}

static OT_TYPE* GetOrder(void) { return &g_CurrentBuffer->ot[TEXT_ORDER]; }

// The strings of 8 by 8 are ASCII less 0x20, until 0xFF. How many there are, or
// -1 if they do not fit
static int ReadStr(const u8* s, char* to, int room) {
    int count = 0;

    for (; *s != 0xFF; s++) {
        if (count == room - 1 || *s >= ART_CODE_COUNT) {
            return -1;
        }
        to[count++] = *s + ART_FIRST_CODE;
    }
    to[count] = 0;
    return count;
}

bool ScreenArt_AddStr(const u8* str, int x, int y) {
    char s[MAX_LETTERS];

    if (!hasText || !IsOn() || ReadStr(str, s, LEN(s)) < 0) {
        return false;
    }
    // what is wrong with a card goes in the middle of it, and the rest is next
    // to a button
    return (x & 0xFF) < 0x30 || (x & 0xFF) == 0x36
               ? AddLetters(GetOrder(), &text, s, (x & 0x100) + CARD_MIDDLE,
                            y + TEXT_BASE, SIDE_MIDDLE)
               : AddLetters(
                     GetOrder(), &text, s, x - 1, y + TEXT_BASE, SIDE_LEFT);
}

bool ScreenArt_AddPlace(const u8* first, const u8* second, int x, int y) {
    char s[MAX_LETTERS];
    int count, space;

    if (!hasText || !IsOn() || (count = ReadStr(first, s, LEN(s) - 1)) < 0) {
        return false;
    }
    if (*second != 0xFF) {
        space = count;
        s[count++] = ' ';
        if (ReadStr(second, s + count, LEN(s) - count) < 0 ||
            GetWidth(&text, s) < 0) {
            return false;
        }
        if (GetWidth(&text, s) > SUMMARY_WIDTH) {
            s[space] = 0; // in two lines, as in the disk
            return AddLetters(
                       GetOrder(), &text, s, SUMMARY_TEXT, y + 8, SIDE_LEFT) &&
                   AddLetters(GetOrder(), &text, s + count, SUMMARY_TEXT,
                              y + 16.5f, SIDE_LEFT);
        }
    }
    return AddLetters(GetOrder(), &text, s, SUMMARY_TEXT, y + 12, SIDE_LEFT);
}

bool ScreenArt_AddWord(const char* str, int x, int y) {
    static const struct {
        const char *from, *to;
        int middle, base;
    } words[] = {{"select", "Select", 0x120, 10},
                 {"your", "your", 0x120, 10},
                 {"destiny", "Destiny", 0x120, 10},
                 {"new game", "New Game", SUMMARY_MIDDLE, 12},
                 {"no data", "No Data", SUMMARY_MIDDLE, 12},
                 {"used", "Used", SUMMARY_MIDDLE, 12},
                 {"no", "No", CARD_MIDDLE, 11},
                 {"card", "Card", CARD_MIDDLE, 11}};

    for (int i = 0; hasText && IsOn() && i < LEN(words); i++) {
        if (!strcmp(words[i].from, str)) {
            const int card =
                words[i].middle == CARD_MIDDLE ? x & 0x100 : 0;

            return AddLetters(GetOrder(), &gothic, words[i].to,
                              words[i].middle + card, y + words[i].base,
                              SIDE_MIDDLE);
        }
    }
    return false;
}

// ---- the summary of a file. Its last two lines are 8 points apart in the disk
// and a bit more here, and each thing of the time and of the rooms goes right
// after the one before it.

static float GetFirstBase(int y) { return y - 2.8f; }
static float GetSecondBase(int y) { return y + 2.2f; }

bool ScreenArt_AddNumber(int number, bool hasTwoDigits, int x, int y) {
    char s[12];
    const float digit = hasText ? ArtText_GetAdvance(&text, '0') : 0;
    const float colon = hasText ? ArtText_GetAdvance(&text, ':') : 0;
    float right, base = GetFirstBase(y);

    if (!hasText || !IsOn() || number < 0) {
        return false;
    }
    SDL_snprintf(s, sizeof(s), hasTwoDigits ? "%02d" : "%d", number);
    if (hasTwoDigits) {
        right = SUMMARY_RIGHT - (x == 0xF8 ? 0 : 2 * digit + colon);
    } else if (x == 0x94) { // the level
        right = 0xA0;
    } else if (x == 0xC8) { // hours
        right = SUMMARY_RIGHT - 4 * digit - 2 * colon;
    } else {
        base = GetSecondBase(y);
        right = x == 0xB4 ? 0xBC : SUMMARY_RIGHT;
        if (x != 0xB4) {
            right -= ArtText_GetAdvance(&text, '%');
        }
        if (x == 0xE8) {
            right -= digit + ArtText_GetAdvance(&text, '.');
        }
    }
    return AddLetters(GetOrder(), &text, s, right, base, SIDE_RIGHT);
}

// The words and signs that the disk has as pictures
static bool AddSign(OT_TYPE* ot, const SPRT* s) {
    static const struct {
        u8 u, v;
        const char* word;
    } signs[] = {{0x80, 0xF0, "NAME"}, {0xA8, 0xF0, "PLACE"},
                 {0xE0, 0x80, "LV"},   {0xE8, 0x80, "TIME"},
                 {0xE0, 0x88, ":"},    {0xE8, 0x88, "$"},
                 {0xF0, 0x88, "%"},    {0xE0, 0x8C, "."}};
    const float digit = ArtText_GetAdvance(&text, '0');
    const float left = 0x7D;
    int i = 0;

    while (i < LEN(signs) && (signs[i].u != s->u0 || signs[i].v != s->v0)) {
        i++;
    }
    switch (i) {
    case 0:
        return AddLetters(
            ot, &label, signs[i].word, left, s->y0 + 11.2f, SIDE_LEFT);
    case 1:
        return AddLetters(
            ot, &label, signs[i].word, left, s->y0 + 12.2f, SIDE_LEFT);
    case 2:
    case 3:
        return AddLetters(ot, &label, signs[i].word, i == 2 ? left : 0xAC,
                          GetFirstBase(s->y0), SIDE_LEFT);
    case 4:
        return AddLetters(
            ot, &text, signs[i].word,
            SUMMARY_RIGHT - 2 * digit -
                (s->x0 < 0xE0
                     ? 2 * digit + ArtText_GetAdvance(&text, ':')
                     : 0),
            GetFirstBase(s->y0), SIDE_RIGHT);
    case 5:
        return AddLetters(ot, &label, signs[i].word, 0x84,
                          GetSecondBase(s->y0), SIDE_LEFT);
    case 6:
        return AddLetters(ot, &text, signs[i].word, SUMMARY_RIGHT,
                          GetSecondBase(s->y0), SIDE_RIGHT);
    case 7:
        return AddLetters(
            ot, &text, signs[i].word,
            SUMMARY_RIGHT - ArtText_GetAdvance(&text, '%') - digit,
            GetSecondBase(s->y0 - 4), SIDE_RIGHT);
    }
    return false;
}

// ---- what the game writes in the VRAM

void ScreenArt_KeepText(int line, const char* str) {
    const u8* s = (const u8*)str;
    int count = 0;

    if (line < 0 || line >= LINE_COUNT) {
        return;
    }
    lines[line][0] = 0;
    isLineKept[line] = true;
    while (s && *s) {
        const int code = ArtText_ReadCode(&s);

        if (!code || count == MAX_LETTERS - 1) {
            isLineKept[line] = false; // what is there is drawn
            return;
        }
        lines[line][count++] = code;
    }
    // names have eight letters, even if they are blank
    while (count && lines[line][count - 1] == ' ') {
        count--;
    }
    lines[line][count] = 0;
}

// The game only has capital letters for a name
static void WriteName(const char* from, char to[MAX_LETTERS]) {
    bool isFirst = true;
    int i;

    for (i = 0; from[i]; i++) {
        to[i] = isFirst ? from[i] : SDL_tolower(from[i]);
        isFirst = !SDL_isalpha(from[i]) && from[i] != '\'';
    }
    to[i] = 0;
}

static bool AddLine(OT_TYPE* ot, int line, int x, int y) {
    char s[MAX_LETTERS];

    if (line == NAME_LINE || line == SMALL_NAME_LINE) {
        WriteName(lines[line], s);
        return AddLetters(ot, &name, s, SUMMARY_TEXT, y + 11, SIDE_LEFT);
    }
    if (line == KIND_LINE || line == SMALL_KIND_LINE) {
        // next to the name: the place takes the line that it has in the disk
        return AddLetters(ot, &text, lines[line], KIND_RIGHT,
                          y - 2 * LINE_HEIGHT + 11.2f, SIDE_RIGHT);
    }
    return AddLetters(ot, &info, lines[line], x, y + 12, SIDE_LEFT);
}

static bool AddLines(OT_TYPE* ot, const SPRT* s) {
    const int first = s->v0 / LINE_HEIGHT;
    const int end = (s->v0 + s->h) / LINE_HEIGHT;
    int added = 0;

    for (int i = first; i < end; i++) {
        if (i >= LINE_COUNT || !isLineKept[i]) {
            return false;
        }
    }
    for (int i = first; i < end; i++) {
        added += !lines[i][0] ||
                 AddLine(ot, i, s->x0, s->y0 + (i - first) * LINE_HEIGHT);
    }
    return added == end - first;
}

// ---- the text after the prologue. Each letter is written when its line gets to
// the bottom of the screen, and here it only shows from then on.

void ScreenArt_ClearScroll(int line) {
    if (line >= 0 && line < LINE_COUNT) {
        scrollLines[line].count = 0;
    }
}

void ScreenArt_TypeScroll(int line, const u8* str) {
    ScrollLine* l;
    int i = 0;

    if (line < 0 || line >= LINE_COUNT) {
        return;
    }
    l = &scrollLines[line];
    if (!l->count++) {
        for (; str[i] >= ART_FIRST_CODE && i < MAX_LETTERS - 1; i++) {
            l->text[i] = str[i];
        }
        l->text[i] = 0;
    }
}

// False if the letters of the game have to stay
static bool AddScroll(OT_TYPE* ot, const SPRT* s, unsigned page) {
    const ScrollLine* l = &scrollLines[s->v0 / LINE_HEIGHT];
    const float width = GetWidth(&scroll, l->text);
    const ArtStyle style = {0};
    int first;
    bool isAdded = true;

    if (!l->count) {
        return true;
    }
    if (width < 0) {
        return false;
    }
    if (page != SCROLL_PAGE) {
        return true; // it is all in the left side
    }
    first = EffectArt_Begin();
    for (int pass = 0; first >= 0 && pass < 2; pass++) {
        float pen = SCROLL_MIDDLE - width / 2;

        for (int i = 0; isAdded && i < l->count && l->text[i]; i++) {
            isAdded = ArtText_AddLetter(
                &scroll, pass ? scroll.picture : scroll.shadow, l->text[i], pen,
                s->y0 + scroll.base, &style);
            pen += ArtText_GetAdvance(&scroll, l->text[i]);
        }
    }
    if (first >= 0) {
        EffectArt_End(ot, first, isAdded);
    }
    return true;
}

bool ScreenArt_AddSprite(
    OT_TYPE* ot, const SPRT* s, unsigned tpage, unsigned clut) {
    const float box[4] = {s->x0, s->y0, s->x0 + s->w, s->y0 + s->h};
    const float taken[4] = {s->u0, s->v0, s->u0 + s->w, s->v0 + s->h};
    const unsigned page = tpage & PAGE_BITS;

    if (!IsOn()) {
        return false;
    }
    if (hasScroll && clut == SCROLL_PALETTE &&
        (page == SCROLL_PAGE || page == SCROLL_PAGE + 1)) {
        return AddScroll(ot, s, page);
    }
    if (hasText && page == LINE_PAGE && clut == LINE_PALETTE) {
        // the name of what is chosen in the first menu is there too, but only
        // one point of it shows out of Japan
        return s->w > 1 && AddLines(ot, s);
    }
    return (hasText && page == SIGN_PAGE && clut == SIGN_PALETTE &&
            AddSign(ot, s)) ||
           AddItem(ot, box, taken, page, clut, getcode(s), &s->r0);
}
