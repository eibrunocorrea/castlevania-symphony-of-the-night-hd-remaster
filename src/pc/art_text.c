// SPDX-License-Identifier: AGPL-3.0-or-later
#include "art_text.h"
#include <game.h>
#include "art_texture.h"
#include "effectart.h"
#include "pc.h"

static const float white[3] = {1, 1, 1};

// ---- reading

bool ArtText_ReadStages(const Json* value, ArtStages* stages) {
    const Json* list = ArtJson_Get(value, "stages");
    const Json* player = ArtJson_Get(value, "player");

    stages->count = 0;
    stages->isOfMaria = player != NULL;
    if (player && (player->kind != JSON_TEXT || strcmp(player->text, "maria"))) {
        return false;
    }
    if (list && (list->kind != JSON_ARRAY || !list->first)) {
        return false;
    }
    for (list = list ? list->first : NULL; list; list = list->next) {
        if (list->kind != JSON_TEXT || stages->count == ART_STAGES) {
            return false;
        }
        SDL_strlcpy(
            stages->names[stages->count++], list->text, ART_STAGE_NAME);
    }
    return true;
}

bool ArtText_IsAlways(const ArtStages* stages) {
    return !stages->count && !stages->isOfMaria;
}

bool ArtText_IsOfStage(
    const ArtStages* stages, const char* name, bool isMaria) {
    if (stages->isOfMaria && isMaria) {
        return true;
    }
    for (int i = 0; i < stages->count; i++) {
        if (!SDL_strcmp(stages->names[i], name)) {
            return true;
        }
    }
    return ArtText_IsAlways(stages);
}

bool ArtText_ReadNumbers(const Json* list, float* to, int count) {
    const Json* one = list && list->kind == JSON_ARRAY ? list->first : NULL;

    for (int i = 0; i < count; i++, one = one->next) {
        if (!one || one->kind != JSON_NUMBER) {
            return false;
        }
        to[i] = one->number;
    }
    return !one;
}

static void GetMean(const SDL_Surface* s, float mean[3]) {
    const Uint8* pixel = s->pixels;
    double sum[3] = {0};
    int count = 0;

    for (int i = 0; i < s->w * s->h; i++, pixel += 4) {
        if (pixel[3] >= 200) {
            for (int c = 0; c < 3; c++) {
                sum[c] += pixel[c];
            }
            count++;
        }
    }
    for (int c = 0; c < 3; c++) {
        mean[c] = count ? SDL_max(sum[c] / count, 1) : 255;
    }
}

SDL_GPUTexture* ArtText_ReadPicture(
    SDL_GPUDevice* gpu, const char* folder, const Json* file, int size[2],
    float mean[3]) {
    SDL_GPUTexture* texture = NULL;
    SDL_Surface* s;
    char path[1024];

    if (!file || file->kind != JSON_TEXT) {
        return NULL;
    }
    snprintf(path, sizeof(path), "%s/%s", folder, file->text);
    s = Art_ReadPicture(path, true);
    if (s) {
        texture =
            Art_CreateTexture(gpu, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, s->w,
                              s->h, true, s->pixels, s->w * s->h * 4);
        if (size) {
            size[0] = s->w;
            size[1] = s->h;
        }
        if (mean) {
            GetMean(s, mean);
        }
    }
    if (!texture) {
        WARNF("art text: cannot read '%s': %s", path, SDL_GetError());
    }
    SDL_DestroySurface(s);
    return texture;
}

// One number for both directions, or two
static bool ReadScale(const Json* value, float scale[2]) {
    const Json* list = ArtJson_Get(value, "scale");

    if (!ArtText_ReadNumbers(list, scale, 2)) {
        scale[0] = scale[1] = ArtJson_Number(value, "scale", 0);
    }
    return scale[0] > 0 && scale[1] > 0;
}

bool ArtText_ReadFont(
    SDL_GPUDevice* gpu, const char* folder, const Json* value, ArtFont* f) {
    const Json* list = ArtJson_Get(value, "letters");
    const Json* dim = ArtJson_Get(value, "dim");
    float scale[2], mean[3];
    int size[2], other[2];

    f->picture = ArtText_ReadPicture(
        gpu, folder, ArtJson_Get(value, "picture"), size, mean);
    f->shadow = ArtText_ReadPicture(
        gpu, folder, ArtJson_Get(value, "shadow"), other, NULL);
    f->base = ArtJson_Number(value, "base", 0);
    f->space = ArtJson_Number(value, "space", 0);
    if (!f->picture || !f->shadow || size[0] != other[0] ||
        size[1] != other[1] || f->space <= 0 || !list ||
        list->kind != JSON_ARRAY || !ReadScale(value, scale)) {
        return false;
    }
    dim = dim ? dim->first : NULL;
    for (int i = 0; i < LEN(f->dim); i++) {
        float color[3] = {mean[0] / 2, mean[1] / 2, mean[2] / 2};

        if (dim) {
            if (!ArtText_ReadNumbers(dim, color, 3)) {
                return false;
            }
            dim = dim->next;
        }
        for (int c = 0; c < 3; c++) {
            f->dim[i][c] = color[c] / mean[c];
        }
    }
    for (const Json* one = list->first; one; one = one->next) {
        float n[8];

        if (!ArtText_ReadNumbers(one, n, LEN(n)) || n[0] < ART_FIRST_CODE ||
            n[0] >= ART_FIRST_CODE + ART_CODE_COUNT) {
            return false;
        }
        f->letters[(int)n[0] - ART_FIRST_CODE] = (ArtLetter){
            .isHere = true,
            .uv = {n[1] / size[0], n[2] / size[1], (n[1] + n[3]) / size[0],
                   (n[2] + n[4]) / size[1]},
            .box = {n[5] / scale[0], -n[6] / scale[1],
                    (n[5] + n[3]) / scale[0], (n[4] - n[6]) / scale[1]},
            .advance = n[7]};
    }
    return true;
}

bool ArtText_ReadFrame(SDL_GPUDevice* gpu, const char* folder,
                       const Json* value, const Json* picture,
                       const float inside[2], ArtFrame* f) {
    float scale[2], anchor[2];
    int size[2];

    f->picture = ArtText_ReadPicture(gpu, folder, picture, size, NULL);
    if (!f->picture || !ReadScale(value, scale) ||
        !ArtText_ReadNumbers(ArtJson_Get(value, "anchor"), anchor, 2) ||
        !ArtText_ReadNumbers(ArtJson_Get(value, "slice"), f->slice, 4)) {
        return false;
    }
    for (int i = 0; i < 2; i++) {
        f->size[i] = size[i] / scale[i];
        f->out[i] = anchor[i] / scale[i];
        f->out[i + 2] = inside ? f->size[i] - f->out[i] - inside[i] : f->out[i];
        if (f->slice[i] <= 0 || f->slice[i + 2] <= 0 ||
            f->slice[i] + f->slice[i + 2] >= f->size[i]) {
            return false;
        }
    }
    return true;
}

void ArtText_FreeFont(SDL_GPUDevice* gpu, ArtFont* f) {
    SDL_ReleaseGPUTexture(gpu, f->picture);
    SDL_ReleaseGPUTexture(gpu, f->shadow);
    *f = (ArtFont){0};
}

// ---- the strings of the game

int ArtText_ReadCode(const u8** s) {
    static const struct {
        u16 from;
        char to;
    } others[] = {{0x8140, ' '}, {0x8143, ','},  {0x8144, '.'}, {0x8146, ':'},
                  {0x8147, ';'}, {0x8148, '?'},  {0x8149, '!'}, {0x815E, '/'},
                  {0x8166, '\''}, {0x8169, '('}, {0x816A, ')'}, {0x816D, '['},
                  {0x816E, ']'}, {0x817B, '+'},  {0x817C, '-'}, {0x8193, '%'},
                  {0x8195, '&'}, {0x815D, '-'},  {0x8168, '"'}, {0x8167, '"'}};
    const int one = *(*s)++;
    int code;

    if (one < 0x80) {
        return SDL_isalpha(one) || one == ' ' ? one : 0;
    }
    if (!**s) {
        return 0;
    }
    code = one << 8 | *(*s)++;
    if (code == 0x8168 && (*s)[0] && (*s)[1]) {
        *s += 2; // as func_800F99B8 does
    }
    if (code >= 0x824F && code <= 0x8258) {
        return code - 0x824F + '0';
    }
    if (code >= 0x8260 && code <= 0x8279) {
        return code - 0x8260 + 'A';
    }
    if (code >= 0x8281 && code <= 0x829A) {
        return code - 0x8281 + 'a';
    }
    for (int i = 0; i < LEN(others); i++) {
        if (others[i].from == code) {
            return others[i].to;
        }
    }
    return 0;
}

// ---- drawing

bool ArtText_Has(const ArtFont* f, int code) {
    return code == ' ' || (code >= ART_FIRST_CODE &&
                           code < ART_FIRST_CODE + ART_CODE_COUNT &&
                           f->letters[code - ART_FIRST_CODE].isHere);
}

float ArtText_GetAdvance(const ArtFont* f, int code) {
    return code == ' ' ? f->space : f->letters[code - ART_FIRST_CODE].advance;
}

bool ArtText_AddPicture(SDL_GPUTexture* picture, const float box[4],
                        const float uv[4], const ArtStyle* style) {
    float cut[4], from[4];

    SDL_memcpy(cut, box, sizeof(cut));
    SDL_memcpy(from, uv, sizeof(from));
    for (int i = 0; style->clip && i < 2; i++) {
        const float size = box[i + 2] - box[i];

        if (size <= 0) {
            return true;
        }
        cut[i] = SDL_max(box[i], style->clip[i]);
        cut[i + 2] = SDL_min(box[i + 2], style->clip[i + 2]);
        if (cut[i] >= cut[i + 2]) {
            return true;
        }
        from[i] = uv[i] + (cut[i] - box[i]) / size * (uv[i + 2] - uv[i]);
        from[i + 2] =
            uv[i] + (cut[i + 2] - box[i]) / size * (uv[i + 2] - uv[i]);
    }
    if (style->place) {
        const ArtPlace* p = style->place;
        float x[4], y[4];

        for (int i = 0; i < 4; i++) {
            const float a = (cut[i & 1 ? 2 : 0] - p->from[0]) /
                            (p->from[2] - p->from[0]);
            const float b = (cut[i >> 1 ? 3 : 1] - p->from[1]) /
                            (p->from[3] - p->from[1]);

            x[i] = (p->x[0] * (1 - a) + p->x[1] * a) * (1 - b) +
                   (p->x[2] * (1 - a) + p->x[3] * a) * b;
            y[i] = (p->y[0] * (1 - a) + p->y[1] * a) * (1 - b) +
                   (p->y[2] * (1 - a) + p->y[3] * a) * b;
        }
        return EffectArt_AddQuad(
            picture, x, y, from, style->tint ? style->tint : white,
            style->fade);
    }
    return EffectArt_AddPicture(
        picture, cut, from, style->tint ? style->tint : white, style->fade);
}

bool ArtText_AddLetter(const ArtFont* f, SDL_GPUTexture* picture, int code,
                       float x, float y, const ArtStyle* style) {
    const ArtLetter* l = &f->letters[code - ART_FIRST_CODE];
    const float size = style->size ? style->size : 1;
    const float box[4] = {x + l->box[0] * size, y + l->box[1] * size,
                          x + l->box[2] * size, y + l->box[3] * size};

    return code == ' ' || ArtText_AddPicture(picture, box, l->uv, style);
}

// The corners as they are, and the rest from one to the other
bool ArtText_AddFrame(
    const ArtFrame* f, const float inside[4], const ArtStyle* style) {
    float at[2][4], from[2][4];

    for (int i = 0; i < 2; i++) {
        const float start = inside[i] - f->out[i];
        const float end = inside[i + 2] + f->out[i + 2];
        const float shrink =
            SDL_min((end - start) / (f->slice[i] + f->slice[i + 2]), 1);

        at[i][0] = start;
        at[i][1] = start + f->slice[i] * shrink;
        at[i][2] = end - f->slice[i + 2] * shrink;
        at[i][3] = end;
        from[i][0] = 0;
        from[i][1] = f->slice[i] / f->size[i];
        from[i][2] = 1 - f->slice[i + 2] / f->size[i];
        from[i][3] = 1;
    }
    for (int i = 0; i < 9; i++) {
        const int x = i % 3, y = i / 3;
        const float box[4] = {at[0][x], at[1][y], at[0][x + 1], at[1][y + 1]};
        const float uv[4] = {
            from[0][x], from[1][y], from[0][x + 1], from[1][y + 1]};

        if (i != 4 && !ArtText_AddPicture(f->picture, box, uv, style)) {
            return false;
        }
    }
    return true;
}
