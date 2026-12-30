// SPDX-License-Identifier: AGPL-3.0-or-later
// The menu with letters that each have a width of their own and painted frames.
//
// It is in the effects.json of effectart.c:
// "menuText":{"text":{...},"label":{...},"number":{...},"title":{...},
//   "info":{...},"signs":{"picture":"a.png","scale":[7.5,9],
//   "cells":[[224,0,0,72,72,6,0]]},"frame":{"picture":"b.png",
//   "scale":[7.5,9],"slice":[9.6,8,9.6,8],"anchor":[6,6]},"select":{...}}
//
// The fonts are as in dialogart.c, with "dim":[[r,g,b],[r,g,b]] for what can't
// be chosen: one color for what is off and one for what is less important.
// "label" is for words in capital letters, "number" for digits and the signs
// between them, "title" for ATT and DEF, and "info" for the longer texts, as
// the one in the last window. Each sign is its code, where it is in the PNG
// (left, top, width and height) and where in there the 8 by 8 of the letter
// starts: E0 to EB as in the font of the disk, and F0 to F3 for the buttons R2,
// L1, R1 and L2, as wide as two letters.
//
// The game cuts everything to the size that a window has while it opens and
// closes. So does this, except for the frames.
//
// What a relic, a door or the save point tells in the middle of the game has
// the letters of "info" and the frame of a window, over the box of the disk.
#include "menuart.h"
#include <SDL3/SDL.h>
#include <string.h>
#include "art_text.h"
#include "effectart.h"
#include "pc.h"

#define LETTER_SIZE 8
#define FIRST_SIGN 0xE0
#define SIGN_COUNT 0x14
#define SIGN_R2 0xF0
#define SIGN_L1 0xF1
#define SIGN_R1 0xF2
#define SIGN_L2 0xF3
#define SIGN_UP 0xE2
#define SIGN_DOWN 0xE6
#define MAX_TEXTS 64
#define MAX_LETTERS 64
#define TEXT_HEIGHT 16
#define PAGE_ORDER 0x40
#define FRAME_LEFT 1 // where its left side fits on the screen
#define BUTTON_PIECES 8 // enough for a button, however it is drawn
#define MAX_BLANK 4 // in the VRAM, of 4 points each
#define NOTICE_PAGE 0x10
#define NOTICE_Y 0x100 // of that page
#define NOTICE_PALETTE PAL_UNK_1A1
#define NOTICE_LINES 2
#define NOTICE_ROOM 5 // between the letters and the sides of the box
#define MAX_NOTICES 2
#define FONT_PAGE 0x1E
#define FONT_PALETTE PAL_UNK_196
#define FONT_COLOR 6 // the brightest of the letters, in all of its palettes
#define ARROW_PALETTE 0x17F
#define SIGN_PEAK 0xEB // a small triangle, that the shop has upside down too
#define SHOP_LAST_ASIDE 0x12 // up to there in the table, the shop draws out of
                             // the screen what a window shows later
#define SHOP_RISE 0.7f // or the windows cut the lower ends of their last line
#define MAX_SHOP_LETTERS 400
#define MAX_SHOP_TEXTS 16
#define MAX_SHOP_FRAMES 8

typedef struct {
    bool isHere;
    float uv[4];
    float box[4]; // from the corner of the letter
} Sign;

typedef struct {
    int x, y, w; // in the VRAM. w is zero if there is none
    bool isDrawn; // the last time
    char letters[MAX_LETTERS];
} Text;

static ArtFont text, label, number, title, info;
static ArtFrame frame, selection;
static SDL_GPUTexture* signPicture;
static Sign signs[SIGN_COUNT];
static bool isRead;
static Text texts[MAX_TEXTS];
static struct {
    int ch, x, y, dim;
    const MenuContext* ctx;
} button; // an L or R that waits for its number
typedef struct {
    int y;     // in the VRAM
    int width; // zero if there is none
    RECT box;
    char lines[NOTICE_LINES][MAX_LETTERS];
} Notice;
static Notice notices[MAX_NOTICES];
static struct {
    const Primitive *texts, *boxes, *lines; // NULL if there is none
} question;
typedef struct {
    int x, y, width; // in points. The width is zero if there is none
    int room; // for a line of a long text, or zero for a short one
    char letters[MAX_LETTERS];
} ShopText;
static ShopText shopTexts[MAX_SHOP_TEXTS];
typedef struct {
    const Primitive* lines; // NULL if there is none
    int count;
} ShopFrame;
static ShopFrame shopFrames[MAX_SHOP_FRAMES];
typedef struct {
    int code, x, y;
    unsigned clut;
    OT_TYPE* ot;
    SPRT* sprite;
} ShopLetter;
static ShopLetter shopLetters[MAX_SHOP_LETTERS];
static int shopLetterCount;

// ---- reading

static bool ReadSigns(
    SDL_GPUDevice* gpu, const char* folder, const Json* value) {
    const Json* list = ArtJson_Get(value, "cells");
    float scale[2];
    int size[2];

    signPicture = ArtText_ReadPicture(
        gpu, folder, ArtJson_Get(value, "picture"), size, NULL);
    if (!signPicture || !list ||
        !ArtText_ReadNumbers(ArtJson_Get(value, "scale"), scale, 2) ||
        scale[0] <= 0 || scale[1] <= 0) {
        return false;
    }
    for (const Json* one = list->first; one; one = one->next) {
        float n[7];

        if (!ArtText_ReadNumbers(one, n, LEN(n)) || n[0] < FIRST_SIGN ||
            n[0] >= FIRST_SIGN + SIGN_COUNT) {
            return false;
        }
        signs[(int)n[0] - FIRST_SIGN] = (Sign){
            .isHere = true,
            .uv = {n[1] / size[0], n[2] / size[1], (n[1] + n[3]) / size[0],
                   (n[2] + n[4]) / size[1]},
            .box = {-n[5] / scale[0], -n[6] / scale[1],
                    (n[3] - n[5]) / scale[0], (n[4] - n[6]) / scale[1]}};
    }
    return true;
}

void MenuArt_Read(SDL_GPUDevice* gpu, const char* folder, const Json* value) {
    const struct {
        const char* name;
        ArtFont* font;
    } fonts[] = {{"text", &text},
                 {"label", &label},
                 {"number", &number},
                 {"title", &title},
                 {"info", &info}};
    const Json* border = ArtJson_Get(value, "frame");
    const Json* chosen = ArtJson_Get(value, "select");

    if (!value) {
        return;
    }
    isRead = ReadSigns(gpu, folder, ArtJson_Get(value, "signs")) &&
             ArtText_ReadFrame(gpu, folder, border,
                               ArtJson_Get(border, "picture"), NULL, &frame) &&
             ArtText_ReadFrame(gpu, folder, chosen,
                               ArtJson_Get(chosen, "picture"), NULL,
                               &selection);
    for (int i = 0; isRead && i < LEN(fonts); i++) {
        isRead = ArtText_ReadFont(
            gpu, folder, ArtJson_Get(value, fonts[i].name), fonts[i].font);
    }
    if (!isRead) {
        WARNF("menuart: the menu in '%s' is invalid", folder);
    }
}

void MenuArt_Free(SDL_GPUDevice* gpu) {
    ArtFont* const fonts[] = {&text, &label, &number, &title, &info};

    for (int i = 0; i < LEN(fonts); i++) {
        ArtText_FreeFont(gpu, fonts[i]);
    }
    SDL_ReleaseGPUTexture(gpu, frame.picture);
    SDL_ReleaseGPUTexture(gpu, selection.picture);
    SDL_ReleaseGPUTexture(gpu, signPicture);
    frame = selection = (ArtFrame){0};
    signPicture = NULL;
    memset(signs, 0, sizeof(signs));
    isRead = false;
}

// ---- drawing

static bool IsOn(void) { return isRead && EffectArt_IsReady(); }

static void GetClip(const MenuContext* ctx, float clip[4]) {
    clip[0] = ctx->unk1.x;
    clip[1] = ctx->unk1.y;
    clip[2] = ctx->unk1.x + ctx->unk1.w;
    clip[3] = ctx->unk1.y + ctx->unk1.h;
}

static OT_TYPE* GetOrder(const MenuContext* ctx) {
    return &g_CurrentBuffer->ot[ctx->otIdx + 2];
}

typedef struct {
    u8 code, dim;
} Letter;

static float GetWidth(const ArtFont* f, const Letter* letters, int count) {
    float width = 0;

    for (int i = 0; i < count; i++) {
        width += ArtText_GetAdvance(f, letters[i].code);
    }
    return width;
}

// Without a shadow under them if it is out of the screen, where what is drawn
// is no longer transparent
static bool AddLettersIn(const ArtStyle* all, OT_TYPE* ot, const ArtFont* f,
                         const Letter* letters, int count, float x, float y,
                         bool hasShadow) {
    const float size = all->size ? all->size : 1;
    int first;
    bool isAdded = true;

    for (int i = 0; i < count; i++) {
        if (!ArtText_Has(f, letters[i].code)) {
            return false;
        }
    }
    first = EffectArt_Begin();
    if (first < 0) {
        return false;
    }
    for (int pass = !hasShadow; pass < 2; pass++) {
        SDL_GPUTexture* picture = pass ? f->picture : f->shadow;
        float pen = x;

        for (int i = 0; isAdded && i < count; i++) {
            const int dim = letters[i].dim;
            ArtStyle style = *all;

            style.tint = !pass ? NULL : dim ? f->dim[dim - 1] : all->tint;

            isAdded = ArtText_AddLetter(
                f, picture, letters[i].code, pen, y + f->base, &style);
            pen += ArtText_GetAdvance(f, letters[i].code) * size;
        }
    }
    EffectArt_End(ot, first, isAdded);
    return isAdded;
}

static bool AddLetters(const ArtFont* f, const Letter* letters, int count,
                       float x, float y, const MenuContext* ctx) {
    float clip[4];

    GetClip(ctx, clip);
    return AddLettersIn(&(ArtStyle){.clip = clip}, GetOrder(ctx), f, letters,
                        count, x, y, true);
}

static bool AddSign(int code, float x, float y, const MenuContext* ctx,
                    OT_TYPE* ot, const float* tint) {
    const Sign* s = &signs[code - FIRST_SIGN];
    const float box[4] = {
        x + s->box[0], y + s->box[1], x + s->box[2], y + s->box[3]};
    ArtStyle style = {.tint = tint};
    float clip[4];
    int first;
    bool isAdded;

    if (!s->isHere || (first = EffectArt_Begin()) < 0) {
        return false;
    }
    if (ctx) {
        GetClip(ctx, clip);
        style.clip = clip;
    }
    isAdded = ArtText_AddPicture(signPicture, box, s->uv, &style);
    EffectArt_End(ot, first, isAdded);
    return isAdded;
}

// In the middle of the place that it has in the disk, but for the word "or" of
// the spells, which comes in two
static bool AddAlone(
    const ArtFont* f, int code, int x, int y, const MenuContext* ctx, int dim) {
    const Letter letter = {code, dim};
    float left;

    if (!ArtText_Has(f, code)) {
        return false;
    }
    left = LETTER_SIZE - ArtText_GetAdvance(f, code);
    return AddLetters(
        f, &letter, 1,
        x + (code == 'r' ? 0 : code == 'o' ? left : left / 2), y, ctx);
}

// No number came after it
static void EndButton(void) {
    if (button.ctx) {
        AddAlone(&text, button.ch, button.x, button.y, button.ctx, button.dim);
        button.ctx = NULL;
    }
}

bool MenuArt_AddStr(const char* str, int x, int y, const MenuContext* ctx,
                    int dim, bool isCentered) {
    const u8* s = (const u8*)Exclusivos_GetFullName(str);
    const ArtFont* f;
    Letter letters[MAX_LETTERS];
    bool hasCapital = false, hasSmall = false;
    int count = 0;

    if (!IsOn()) {
        return false;
    }
    EndButton();
    for (;;) {
        int code = *s++, own = dim;

        // see MenuDrawStr
        if (s[0] == 0xC0 && s[1] == 0xD2) {
            own = 2;
            s += 2;
        }
        if (code == 0xFF) {
            if (!*s) {
                break;
            }
            return false; // a mark over the letter before it
        }
        code += 0x20;
        if (code >= ART_FIRST_CODE + ART_CODE_COUNT || count == MAX_LETTERS) {
            return false;
        }
        hasCapital |= code >= 'A' && code <= 'Z';
        hasSmall |= code >= 'a' && code <= 'z';
        letters[count++] = (Letter){code, own};
    }
    // TNT is the only item with a name like that
    if (count == 3 && letters[0].code == 'T' && letters[1].code == 'N') {
        hasSmall = true;
    }
    f = hasCapital && !hasSmall ? &label : &text;
    // where the game has it is the middle for the letters of the disk
    if (isCentered) {
        x = ctx->cursorX + ctx->w +
            (ctx->cursorW - GetWidth(f, letters, count)) / 2;
    }
    return AddLetters(f, letters, count, x, y, ctx);
}

bool MenuArt_AddNumber(int value, int digits, int x, int y,
                       const MenuContext* ctx, int dim) {
    Letter letters[12];
    int count = 0;

    if (!IsOn() || value < 0) {
        return false;
    }
    EndButton();
    do {
        letters[LEN(letters) - ++count] = (Letter){'0' + value % 10, dim};
        value /= 10;
    } while (count < LEN(letters) && (digits ? count < digits : value != 0));
    return AddLetters(
        &number, &letters[LEN(letters) - count], count,
        x + LETTER_SIZE -
            GetWidth(&number, &letters[LEN(letters) - count], count),
        y, ctx);
}

bool MenuArt_AddChar(int ch, int x, int y, const MenuContext* ctx, int dim) {
    const int code = ch + 0x20;

    if (!IsOn()) {
        return false;
    }
    if (button.ctx == ctx && button.x == x - LETTER_SIZE && button.y == y &&
        (code == '1' || code == '2')) {
        const int sign = button.ch == 'R' ? (code == '1' ? SIGN_R1 : SIGN_R2)
                                          : (code == '1' ? SIGN_L1 : SIGN_L2);

        if (AddSign(sign, button.x, y, ctx, GetOrder(ctx), NULL)) {
            button.ctx = NULL;
            return true;
        }
    }
    EndButton();
    if (ch >= FIRST_SIGN && ch < FIRST_SIGN + SIGN_COUNT) {
        return AddSign(ch, x, y, ctx, GetOrder(ctx), NULL);
    }
    // it is drawn later, and the game does not come back to it
    if ((code == 'L' || code == 'R') && ArtText_Has(&text, code) &&
        EffectArt_HasRoom(BUTTON_PIECES)) {
        button.ch = code;
        button.x = x;
        button.y = y;
        button.dim = dim;
        button.ctx = ctx;
        return true;
    }
    return AddAlone(ArtText_Has(&number, code) ? &number : &text, code, x, y,
                    ctx, dim);
}

bool MenuArt_AddTitle(
    const char* str, int x, int y, const MenuContext* ctx, bool isBright) {
    static const struct {
        char codes[4];
        Letter letters[3];
    } words[] = {{"\x00\x01\x01\xFF", {{'A'}, {'T'}, {'T'}}},
                 {"\x02\x03\x04\xFF", {{'D'}, {'E'}, {'F'}}}};

    if (!IsOn()) {
        return false;
    }
    EndButton();
    for (int i = 0; i < LEN(words); i++) {
        if (!memcmp(str, words[i].codes, sizeof(words[i].codes))) {
            Letter letters[3];

            for (int k = 0; k < LEN(letters); k++) {
                letters[k] = (Letter){words[i].letters[k].code, !isBright};
            }
            return AddLetters(&title, letters, LEN(letters), x, y, ctx);
        }
    }
    return false;
}

// ---- the texts that the game writes in the VRAM

void MenuArt_OnWrite(int x, int y, int w, int h) {
    for (int i = 0; i < MAX_TEXTS; i++) {
        Text* t = &texts[i];

        if (t->w && t->x < x + w && t->x + t->w > x && t->y < y + h &&
            t->y + TEXT_HEIGHT > y) {
            t->w = 0;
        }
    }
    for (int i = 0; i < MAX_NOTICES; i++) {
        Notice* n = &notices[i];

        if (n->width && x < (n->width + 3) / 4 && n->y < y + h &&
            n->y + TEXT_HEIGHT > y) {
            n->width = 0;
        }
    }
    for (int i = 0; i < MAX_SHOP_TEXTS; i++) {
        ShopText* t = &shopTexts[i];

        // the letters of a short one are moved there, and that is only told
        // some time after it was kept
        if (!t->room && w * 4 <= LETTER_SIZE && h <= LETTER_SIZE) {
            continue;
        }
        if (t->width && t->x < (x + w) * 4 && t->x + t->width > x * 4 &&
            t->y < y + h &&
            t->y + (t->room ? TEXT_HEIGHT : LETTER_SIZE) > y) {
            t->width = 0;
        }
    }
}

void MenuArt_KeepText(const char* str, int x, int y, int w) {
    const u8* s = (const u8*)str;
    Text* t = &texts[0];
    int count = 0;

    // with the art off nobody else tells that there is something new there
    MenuArt_OnWrite(x, y, w, TEXT_HEIGHT);
    for (int i = 0; i < MAX_TEXTS && t->w; i++) {
        t = &texts[i];
    }
    if (t->w) {
        return;
    }
    while (*s) {
        const int code = ArtText_ReadCode(&s);

        if (!code || count == MAX_LETTERS - 1) {
            return; // what is there is drawn
        }
        t->letters[count++] = code;
    }
    t->letters[count] = 0;
    t->x = x;
    t->y = y;
    t->w = w;
}

bool MenuArt_AddText(int vramX, int vramY, int x, int y,
                     const MenuContext* ctx, int dim) {
    if (!IsOn()) {
        return false;
    }
    for (int i = 0; i < MAX_TEXTS; i++) {
        Text* t = &texts[i];
        Letter letters[MAX_LETTERS];
        int count = 0;

        // some start with a few points of nothing
        if (!t->w || t->y != vramY || vramX < t->x - MAX_BLANK ||
            vramX >= t->x + t->w) {
            continue;
        }
        for (; t->letters[count]; count++) {
            letters[count] = (Letter){t->letters[count], dim};
            if (!ArtText_Has(&info, letters[count].code)) {
                return false;
            }
        }
        // the game takes it in pieces, and the first has all of it here
        if (vramX > t->x) {
            return t->isDrawn;
        }
        EndButton();
        t->isDrawn = AddLetters(
            &info, letters, count, x + (t->x - vramX) * 4, y, ctx);
        return t->isDrawn;
    }
    return false;
}

// ---- frames and the rest

static bool AddBorder(const ArtFrame* f, int x, int y, int w, int h,
                      OT_TYPE* ot, const float* tint) {
    const float inside[4] = {x, y, x + w, y + h};
    const ArtStyle style = {.tint = tint};
    int first;
    bool isAdded;

    if (!IsOn() || w <= 0 || h <= 0 || (first = EffectArt_Begin()) < 0) {
        return false;
    }
    isAdded = ArtText_AddFrame(f, inside, &style);
    EffectArt_End(ot, first, isAdded);
    return isAdded;
}

bool MenuArt_AddFrame(int x, int y, int w, int h, int order) {
    // some windows start where the screen does, and it would be cut
    const int inset = SDL_max(FRAME_LEFT - x, 0);

    return AddBorder(&frame, x + inset, y, w - inset, h,
                     &g_CurrentBuffer->ot[order], NULL);
}

bool MenuArt_AddSelection(int x, int y, int w, int h, int order, int light) {
    const float tint[3] = {light / 255.0f, light / 255.0f, light / 255.0f};

    return AddBorder(
        &selection, x, y, w, h, &g_CurrentBuffer->ot[order], tint);
}

bool MenuArt_AddPageButton(bool isDown, bool isPressed, int x, int y) {
    static const float pressed[3] = {1.5f, 1.4f, 1};
    OT_TYPE* ot = &g_CurrentBuffer->ot[PAGE_ORDER];
    const float* tint = isPressed ? pressed : NULL;

    // the arrow is on the side of what it shows
    return IsOn() && EffectArt_HasRoom(BUTTON_PIECES) &&
           signs[SIGN_R1 - FIRST_SIGN].isHere &&
           signs[SIGN_L1 - FIRST_SIGN].isHere &&
           signs[SIGN_UP - FIRST_SIGN].isHere &&
           signs[SIGN_DOWN - FIRST_SIGN].isHere &&
           AddSign(isDown ? SIGN_R1 : SIGN_L1, x, isDown ? y : y + 9, NULL, ot,
                   tint) &&
           AddSign(isDown ? SIGN_DOWN : SIGN_UP, x + 4, isDown ? y + 9 : y,
                   NULL, ot, tint);
}

void MenuArt_End(void) { EndButton(); }

// ---- what is told in the middle of the game

// Without the spaces that put it in the middle with the letters of the disk
static int GetLine(const char* str, Letter letters[MAX_LETTERS]) {
    int count = 0;

    while (*str == ' ') {
        str++;
    }
    for (; *str; str++) {
        letters[count++] = (Letter){*str};
        if (!ArtText_Has(&info, *str)) {
            return 0;
        }
    }
    while (count && letters[count - 1].code == ' ') {
        count--;
    }
    return count;
}

// In the middle of the box, and smaller if it does not fit
static bool AddLine(
    const char* str, const float box[4], float y, OT_TYPE* ot) {
    Letter letters[MAX_LETTERS];
    const int count = GetLine(str, letters);
    const float width = GetWidth(&info, letters, count);
    const float size =
        SDL_min(1, (box[2] - box[0] - NOTICE_ROOM * 2) / SDL_max(width, 1));

    return AddLettersIn(&(ArtStyle){.clip = box, .size = size}, ot, &info,
                        letters, count, (box[0] + box[2] - width * size) / 2, y,
                        true);
}

void MenuArt_KeepNotice(const char* str, const char* rest, int vramY, int width,
                        const RECT* box) {
    Notice* n = &notices[0];
    Notice kept = {.y = vramY, .width = width, .box = *box};
    const u8* s = (const u8*)str;
    int line = 0, count = 0;

    for (int i = 0; i < MAX_NOTICES; i++) {
        if (notices[i].y == vramY || !notices[i].width) {
            n = &notices[i];
        }
    }
    n->width = 0;
    while (*s || rest) {
        int code;

        if (!*s) {
            s = (const u8*)rest;
            rest = NULL;
            continue;
        }
        if (*s == 1 && line < NOTICE_LINES - 1) { // see EntityMessageBox
            s++;
            line++;
            count = 0;
            continue;
        }
        code = ArtText_ReadCode(&s);
        if (!code || count == MAX_LETTERS - 1) {
            return; // what is there is drawn
        }
        kept.lines[line][count++] = code;
    }
    *n = kept;
}

bool MenuArt_AddNotice(
    OT_TYPE* ot, const SPRT* s, unsigned tpage, unsigned clut) {
    if (clut != NOTICE_PALETTE || tpage != NOTICE_PAGE || s->u0 || !IsOn()) {
        return false;
    }
    for (int i = 0; i < MAX_NOTICES; i++) {
        const Notice* n = &notices[i];
        const float left = s->x0 + n->box.x, top = s->y0 + n->box.y;
        const float box[4] = {left, top, left + n->box.w, top + n->box.h};
        Letter letters[MAX_LETTERS];

        if (!n->width || n->y != NOTICE_Y + s->v0) {
            continue;
        }
        for (int k = 0; k < NOTICE_LINES; k++) {
            if (n->lines[k][0] && !GetLine(n->lines[k], letters)) {
                return false;
            }
        }
        for (int k = 0; k < NOTICE_LINES && n->lines[k][0]; k++) {
            if (!AddLine(n->lines[k], box, s->y0 + k * TEXT_HEIGHT, ot)) {
                return false;
            }
        }
        AddBorder(&frame, left, top, n->box.w, n->box.h, ot, NULL);
        return true;
    }
    return false;
}

void MenuArt_KeepQuestion(
    const Primitive* texts, const Primitive* boxes, const Primitive* lines) {
    question.texts = texts;
    question.boxes = boxes;
    question.lines = lines;
}

void MenuArt_EndQuestion(void) {
    question.texts = question.boxes = question.lines = NULL;
}

static const char* FindLine(int vramY) {
    for (int i = 0; i < MAX_TEXTS; i++) {
        if (texts[i].w && !texts[i].x && texts[i].y == vramY) {
            return texts[i].letters;
        }
    }
    return NULL;
}

// How many lines of text it shows, or zero if not all of it can be drawn here
static int CountLines(const Primitive* text) {
    Letter letters[MAX_LETTERS];
    const int count =
        (text->y2 - text->y0 + TEXT_HEIGHT - 1) / TEXT_HEIGHT;

    for (int i = 0; i < count; i++) {
        const char* str = FindLine(NOTICE_Y + text->v0 + i * TEXT_HEIGHT);

        if (!str || !GetLine(str, letters)) {
            return 0;
        }
    }
    return count;
}

bool MenuArt_AddQuestion(
    OT_TYPE* ot, const POLY_GT4* poly, const Primitive* text) {
    const Primitive *own = question.texts, *box = question.boxes;
    const int x = poly->x0 - text->x0, y = poly->y0 - text->y0;
    int count;

    if (!own || !IsOn()) {
        return false;
    }
    while (own && own != text) {
        own = own->next;
        box = box ? box->next : NULL;
    }
    if (!own || !box || !(count = CountLines(text))) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        const float inside[4] = {
            box->x0 + x, box->y0 + y, box->x1 + x, box->y2 + y};

        if (!AddLine(FindLine(NOTICE_Y + text->v0 + i * TEXT_HEIGHT), inside,
                     poly->y0 + i * TEXT_HEIGHT, ot)) {
            return false;
        }
    }
    AddBorder(&frame, box->x0 + x, box->y0 + y, box->x1 - box->x0,
              box->y2 - box->y0, ot, NULL);
    return true;
}

bool MenuArt_HasLine(const Primitive* line) {
    const Primitive *own = question.lines, *text = question.texts;

    if (!own || !IsOn()) {
        return false;
    }
    for (int i = 0; own && own != line; i++) {
        own = own->next;
        if (i % 4 == 3) {
            text = text ? text->next : NULL;
        }
    }
    return own && text && CountLines(text);
}

// ---- the shop of the library

static bool IsShop(void) { return g_StageId == STAGE_LIB && IsOn(); }

void MenuArt_KeepShopText(
    const char* str, const char* end, int vramX, int vramY, int room) {
    const u8 *s = (const u8*)str, *last = (const u8*)end;
    ShopText kept = {.x = vramX * 4, .y = vramY, .room = room};
    ShopText* t = &shopTexts[0];
    int count = 0;

    // a long one says with an @, or with a number, where the next line starts
    while (*s && s != last && !(room && (*s == '@' || *s < 8))) {
        const int code = room ? ArtText_ReadCode(&s) : *s++;

        if (!code || count == MAX_LETTERS - 1) {
            return; // what is there is drawn
        }
        kept.letters[count++] = code;
        kept.width += code == ' ' ? LETTER_SIZE / 2 : LETTER_SIZE;
    }
    // see MenuArt_KeepText
    MenuArt_OnWrite(vramX, vramY, kept.width / 4 + 1,
                    room ? TEXT_HEIGHT : LETTER_SIZE);
    for (int i = 0; i < MAX_SHOP_TEXTS && t->width; i++) {
        t = &shopTexts[i];
    }
    *t = kept;
}

void MenuArt_KeepShopFrame(const Primitive* lines, int count) {
    ShopFrame* f = &shopFrames[0];

    for (int i = 0; i < MAX_SHOP_FRAMES && f->lines != lines; i++) {
        if (shopFrames[i].lines == lines || !shopFrames[i].lines) {
            f = &shopFrames[i];
        }
    }
    *f = (ShopFrame){lines, count};
}

static float GetDistance(const Primitive* line) {
    const float x = line->x1 - line->x0, y = line->y1 - line->y0;

    return SDL_max(SDL_sqrtf(x * x + y * y), 1);
}

// The part from left to right of a frame of that size, between two lines that
// are its upper side and the lower one
static bool AddSides(OT_TYPE* ot, const Primitive* top, const Primitive* bottom,
                     const float move[2], const float size[2], float left,
                     float right) {
    const float inside[4] = {0, 0, size[0], size[1]};
    const float clip[4] = {left ? left : -LETTER_SIZE, -LETTER_SIZE,
                           right < size[0] ? right : size[0] + LETTER_SIZE,
                           size[1] + LETTER_SIZE};
    const ArtPlace place = {
        .from = {left, 0, right, size[1]},
        .x = {top->x0 + move[0], top->x1 + move[0], bottom->x0 + move[0],
              bottom->x1 + move[0]},
        .y = {top->y0 + move[1], top->y1 + move[1], bottom->y0 + move[1],
              bottom->y1 + move[1]}};

    return ArtText_AddFrame(
        &frame, inside, &(ArtStyle){.clip = clip, .place = &place});
}

bool MenuArt_AddShopLine(
    OT_TYPE* ot, const LINE_G2* line, const Primitive* prim) {
    const Primitive* own[6] = {0};
    ShopFrame* f = NULL;
    const float move[2] = {line->x0 - prim->x0, line->y0 - prim->y0};
    int place = -1, first;
    bool isAdded;

    if (!IsShop()) {
        return false;
    }
    for (int i = 0; i < MAX_SHOP_FRAMES && place < 0; i++) {
        const Primitive* p = shopFrames[i].lines;

        f = &shopFrames[i];
        for (int k = 0; p && k < f->count; k++, p = p->next) {
            own[k] = p;
            place = p == prim ? k : place;
        }
    }
    if (place < 0) {
        return false;
    }
    for (int k = 0; k < f->count; k++) {
        if (!own[k] || own[k]->type != prim->type || own[k]->r0 != 0x80 ||
            own[k]->drawMode != prim->drawMode) {
            f->lines = NULL; // it was of a window that is gone
            return false;
        }
    }
    if (place > 0) {
        return true;
    }
    first = EffectArt_Begin();
    if (first < 0) {
        return false;
    }
    if (f->count == 4) {
        const Primitive side = {.x0 = own[0]->x0, .y0 = own[0]->y0,
                                .x1 = own[3]->x0, .y1 = own[3]->y0};
        const float size[2] = {GetDistance(own[0]), GetDistance(&side)};

        isAdded = AddSides(ot, own[0], own[3], move, size, 0, size[0]);
    } else {
        // both turn on the side that they share, in the middle
        const float half = SDL_max(own[1]->x1 - own[1]->x0, 1);
        const float size[2] = {
            half * 2, SDL_max(own[2]->y1 - own[1]->y1, 1)};

        isAdded = AddSides(ot, own[1], own[2], move, size, 0, half) &&
                  AddSides(ot, own[4], own[5], move, size, half, size[0]);
    }
    EffectArt_End(ot, first, isAdded);
    return true;
}

// The ones with capital letters only have a font of their own, as in the menu
static const ArtFont* PickFont(const Letter* letters, int count) {
    bool hasCapital = false;
    bool hasSmall = false;

    for (int i = 0; i < count; i++) {
        hasCapital |= letters[i].code >= 'A' && letters[i].code <= 'Z';
        hasSmall |= letters[i].code >= 'a' && letters[i].code <= 'z';
    }
    return hasCapital && !hasSmall ? &label : &text;
}

// What it wrote there, in the middle of where the letters of the disk are if it
// is short
static bool AddShopText(OT_TYPE* ot, const ArtPlace* place, bool hasShadow) {
    ArtStyle style = {.clip = place->from, .place = place};
    bool isAny = false;

    for (int i = 0; i < MAX_SHOP_TEXTS; i++) {
        const ShopText* t = &shopTexts[i];
        Letter letters[MAX_LETTERS];
        const ArtFont* f = &info;
        float x = t->x, room, width;
        int count = 0;

        if (!t->width || t->x >= place->from[2] ||
            t->x + t->width <= place->from[0] || t->y >= place->from[3] ||
            t->y + LETTER_SIZE <= place->from[1]) {
            continue;
        }
        for (; t->letters[count]; count++) {
            letters[count] = (Letter){t->letters[count]};
            if (!ArtText_Has(f, letters[count].code)) {
                return false;
            }
        }
        f = t->room ? f : PickFont(letters, count);
        width = GetWidth(f, letters, count);
        room = SDL_min(t->room, place->from[2] - t->x);
        x += t->room ? 0 : (t->width - width) / 2;
        style.size = t->room && width > room ? room / width : 1;
        if (!AddLettersIn(&style, ot, f, letters, count, x, t->y, hasShadow)) {
            return false;
        }
        isAny = true;
    }
    return isAny;
}

static bool IsAside(const OT_TYPE* ot) {
    return ot <= &g_CurrentBuffer->ot[SHOP_LAST_ASIDE];
}

bool MenuArt_AddShopPoly(OT_TYPE* ot, const POLY_GT4* p, unsigned clut) {
    static const float gold[3] = {1.05f, 0.85f, 0.45f};
    const unsigned page = p->tpage & 0x19F;
    ArtPlace place = {.from = {p->u0, NOTICE_Y + p->v0, p->u1,
                               NOTICE_Y + p->v2},
                      .x = {p->x0, p->x1, p->x2, p->x3},
                      .y = {p->y0, p->y1, p->y2, p->y3}};

    if (!IsShop()) {
        return false;
    }
    if (page == FONT_PAGE && clut == ARROW_PALETTE &&
        p->u0 == (SIGN_PEAK & 15) * LETTER_SIZE) {
        // over the frame, that is in the same place of the table
        return AddSign(p->v0 < p->v2 ? SIGN_UP : SIGN_DOWN, p->x0, p->y0, NULL,
                       ot + 1, gold);
    }
    return page == NOTICE_PAGE && clut == NOTICE_PALETTE && p->u1 > p->u0 &&
           p->v2 > p->v0 && AddShopText(ot, &place, !IsAside(ot));
}

bool MenuArt_AddShopSprite(
    OT_TYPE* ot, SPRT* s, unsigned tpage, unsigned clut) {
    const int code = s->v0 / LETTER_SIZE * 16 + s->u0 / LETTER_SIZE + 0x20;
    ShopLetter* l = shopLetters;
    int i = shopLetterCount;

    if (!IsShop() || (tpage & 0x180)) {
        return false;
    }
    if (tpage == NOTICE_PAGE && clut == NOTICE_PALETTE) {
        const float right = s->x0 + s->w, bottom = s->y0 + s->h;
        const ArtPlace place = {
            .from = {s->u0, NOTICE_Y + s->v0, s->u0 + s->w,
                     NOTICE_Y + s->v0 + s->h},
            .x = {s->x0, right, s->x0, right},
            .y = {s->y0, s->y0, bottom, bottom}};

        return AddShopText(ot, &place, !IsAside(ot));
    }
    if (tpage != FONT_PAGE || !IsAside(ot) || s->w != LETTER_SIZE ||
        s->h != LETTER_SIZE || i == MAX_SHOP_LETTERS) {
        return false;
    }
    if (code >= FIRST_SIGN + 0x20) {
        return AddSign(code - 0x20, s->x0, s->y0, NULL, ot, NULL);
    }
    // from the top and from left to right
    for (; i && (l[i - 1].y > s->y0 ||
                 (l[i - 1].y == s->y0 && l[i - 1].x > s->x0));
         i--) {
        l[i] = l[i - 1];
    }
    l[i] = (ShopLetter){code, s->x0, s->y0, clut, ot, s};
    shopLetterCount++;
    return false;
}

// How many spaces there are before the next one, or -1 if it is of another word
static int CountSpaces(const ShopLetter* l) {
    const int ahead = l[1].x - l[0].x - LETTER_SIZE;

    // some letters are a bit closer, see func_us_801B1064, and a row of dashes
    // takes as much as in the disk
    return l[1].y != l[0].y || l[1].ot != l[0].ot || l[1].clut != l[0].clut ||
                   ahead > LETTER_SIZE / 2 ||
                   (l[0].code == 'x' && ArtText_Has(&number, l[1].code)) ||
                   (l[0].code == '-' && l[1].code == '-')
               ? -1
           : ahead > 0 ? 1
                       : 0;
}

static bool AddWords(const ShopLetter* l, int count) {
    const u16* white = EffectArt_GetColors(FONT_PALETTE);
    const u16 now = EffectArt_GetColors(l->clut)[FONT_COLOR];
    Letter letters[MAX_LETTERS];
    const ArtFont* f = &number;
    // see func_us_801B1064
    float tint[3], x = l->x + (strchr("ilfI", l->code) != NULL), width;
    int total = 0;

    for (int i = 0; i < count; i++) {
        if (i && CountSpaces(&l[i - 1])) {
            letters[total++] = (Letter){' '};
        }
        if (total >= MAX_LETTERS - 1) {
            return false;
        }
        letters[total++] = (Letter){l[i].code};
        if (!ArtText_Has(&text, l[i].code)) {
            return false;
        }
        if (l[i].code == ' ' || !ArtText_Has(&number, l[i].code)) {
            f = NULL;
        }
    }
    for (int c = 0; c < 3; c++) {
        const int whole = white[FONT_COLOR] >> (c * 5) & 31;

        tint[c] = (float)(now >> (c * 5) & 31) / SDL_max(whole, 1);
    }
    f = f ? f : PickFont(letters, total);
    width = GetWidth(f, letters, total);
    if (f == &number) { // they end where the ones of the disk do
        x = l[count - 1].x + LETTER_SIZE - width;
    } else if (count == 1) {
        x += (LETTER_SIZE - width) / 2;
    }
    return AddLettersIn(&(ArtStyle){.tint = tint}, l->ot, f, letters, total, x,
                        l->y - SHOP_RISE, false);
}

void MenuArt_EndShop(void) {
    for (int i = 0, count; i < shopLetterCount; i += count) {
        const ShopLetter* l = &shopLetters[i];

        for (count = 1; i + count < shopLetterCount &&
                        CountSpaces(&l[count - 1]) >= 0;
             count++) {
        }
        if (AddWords(l, count)) {
            for (int k = 0; k < count; k++) {
                setlen(l[k].sprite, 0); // it stays in the table, empty
            }
        }
    }
    shopLetterCount = 0;
}
