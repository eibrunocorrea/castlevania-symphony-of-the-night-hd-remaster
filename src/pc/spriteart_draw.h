// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef SPRITEART_DRAW_H
#define SPRITEART_DRAW_H

#include <SDL3/SDL.h>
#include <psyz/overlay_sdl3_gpu.h>

enum SpriteDrawMode {
    SPRITE_DRAW_PAINTED,
    SPRITE_DRAW_CAPE,  // the cape takes the four colors
    SPRITE_DRAW_TONES, // everything takes the five colors
    SPRITE_DRAW_SCREEN = 6, // the picture is what was drawn, see effectart.c
    SPRITE_DRAW_FADED,      // painted, with the PS1 rounding of dark light
    SPRITE_DRAW_CROSS,      // the cape burns into the picture, see effectart.c
};

// What the game did to its copy of the sprite, see spriteart.frag.glsl
typedef struct {
    Uint32 points[640], around[8];
    float dark[4];
} SpriteDrawErased;

// How far each point of a body goes, to the right and down, for its feet to
// follow a slope: all of it from the ankles down, and nothing from the waist
// up. And how far down all of him goes. In PS1 pixels, as the corners.
#define SPRITE_BEND_KNOTS 6
typedef struct {
    int count; // of the points between which it changes evenly, or zero
    float x[SPRITE_BEND_KNOTS], side[SPRITE_BEND_KNOTS], down[SPRITE_BEND_KNOTS];
    float drop;
    float waist, ankle;
    // an arm that is as low as the feet goes down with them, and is not made
    // shorter or longer: from the first x to the second one, and on. They are
    // the same if there is none.
    float arm[2];
} SpriteBend;

typedef struct {
    SDL_GPUTexture *picture, *cape;
    SpriteBend bend;
    float x[4], y[4]; // POLY_GT4 order, in PS1 pixels
    Uint8 rgb[4][3];  // 128 leaves the texel unchanged
    float uv[4];      // left, top, right and bottom in it, in PS1 pixels
    bool sharp, flip, psx, isErased;
    bool wraps; // the picture goes on where it ends
    bool isMask; // the game looks for it in the screen later: it gets the STP
                 // bit. If it is the screen itself, only what has it blends
    int blend; // -1: opaque, 0 through 3: PS1 ABR
    enum SpriteDrawMode mode;
    float pixel[2];     // of the game, in fractions of the picture
    float colors[5][4]; // see spriteart.frag.glsl
    float outline[4];
    float corner[2]; // of the sprite in the picture, in PS1 pixels
    SpriteDrawErased erased;
} SpriteDrawQuad;

// A painting in the place of something that the game keeps in the VRAM, for the
// effects that take it from there: see effectart.c
typedef struct {
    SpriteDrawQuad look; // the picture and its colors, and not the rest
    float corner[3][2];  // of the picture in the page: left and top, right and
                         // top, left and bottom
    float box[4]; // of the original: left, top, right and bottom
    bool isWolf;  // the picture is the one of SpriteArt_DrawWolf
    bool isBent;  // and it is a body on a slope, see BendView
    unsigned wolf;
} EffectView;

// x, y is where in the page the corner of the original is, which the anchor is
// too in the picture.
static inline void EffectView_Place(EffectView* view, float x, float y,
                                    const float anchor[2],
                                    const float scale[2]) {
    const float left = x - anchor[0] / scale[0], top = y - anchor[1] / scale[1];

    for (int i = 0; i < 3; i++) {
        view->corner[i][0] = left + (i == 1 ? 1 / view->look.pixel[0] : 0);
        view->corner[i][1] = top + (i == 2 ? 1 / view->look.pixel[1] : 0);
    }
}

// The painting of what is in that page, for that palette, or NULL
const EffectView* SpriteArt_View(unsigned page, unsigned clut);
bool SpriteArt_SetTones(SpriteDrawQuad* quad, unsigned clut);
SDL_GPUTexture* SpriteArt_DrawWolf(
    const PsyzDrawTarget_SDL3GPU* t, unsigned list);

enum SpriteDrawPass {
    SPRITE_DRAW_OVER,
    SPRITE_DRAW_SUBTRACT,
    SPRITE_DRAW_MASK,
    SPRITE_DRAW_PASS_COUNT,
};

// spriteart.c has these, and effectart.c draws with them too
bool SpriteDraw_Init(SDL_GPUDevice* gpu);
SDL_GPUSampler* SpriteDraw_GetSampler(bool sharp);
#define SPRITE_DRAW_QUADS 32 // that can go at once, as in the vertex shader
void SpriteDraw_DrawPass(
    SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const SpriteDrawQuad* q,
    int scale, enum SpriteDrawPass drawPass, int count);

#endif

#ifdef SPRITEART_DRAW_IMPLEMENTATION
#undef SPRITEART_DRAW_IMPLEMENTATION
#include "shaders/spriteart_shaders.h"

static SDL_GPUDevice* spriteDrawDevice;
static SDL_GPUGraphicsPipeline* spriteDrawPipes[SPRITE_DRAW_PASS_COUNT];
static SDL_GPUGraphicsPipeline* spriteShapePipes[SPRITE_DRAW_PASS_COUNT];
static SDL_GPUSampler *spriteDrawSharp, *spriteDrawSmooth;

static SDL_GPUShader* SpriteDraw_CreateShader(
    SDL_GPUShaderStage stage, bool shape) {
    bool vertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(spriteDrawDevice);
    SDL_GPUShaderCreateInfo info = {
        .stage = stage,
        .num_samplers = vertex ? 0 : 2,
        .num_uniform_buffers = vertex ? 1 : shape ? 3 : 2,
    };
    if (formats & SDL_GPU_SHADERFORMAT_MSL) {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = spriteart_msl;
        info.code_size = spriteart_msl_len;
        info.entrypoint = vertex  ? "spriteart_vertex"
                          : shape ? "spriteart_shape"
                                  : "spriteart_fragment";
    } else if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = vertex  ? spriteart_vert
                    : shape ? spriteart_shape
                            : spriteart_frag;
        info.code_size = vertex  ? spriteart_vert_len
                         : shape ? spriteart_shape_len
                                 : spriteart_frag_len;
        info.entrypoint = "main";
    } else {
        SDL_SetError("The sprite renderer needs Metal or SPIR-V shaders");
        return NULL;
    }
    return SDL_CreateGPUShader(spriteDrawDevice, &info);
}

static void SpriteDraw_Destroy(void) {
    if (!spriteDrawDevice) {
        return;
    }
    for (int i = 0; i < SPRITE_DRAW_PASS_COUNT; i++) {
        SDL_ReleaseGPUGraphicsPipeline(spriteDrawDevice, spriteDrawPipes[i]);
        SDL_ReleaseGPUGraphicsPipeline(spriteDrawDevice, spriteShapePipes[i]);
        spriteDrawPipes[i] = spriteShapePipes[i] = NULL;
    }
    SDL_ReleaseGPUSampler(spriteDrawDevice, spriteDrawSharp);
    SDL_ReleaseGPUSampler(spriteDrawDevice, spriteDrawSmooth);
    spriteDrawSharp = spriteDrawSmooth = NULL;
    spriteDrawDevice = NULL;
}

bool SpriteDraw_Init(SDL_GPUDevice* gpu) {
    SDL_GPUColorTargetDescription target = {
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        .target_info = {.color_target_descriptions = &target,
                        .num_color_targets = 1},
    };
    static const SDL_GPUColorTargetBlendState blend[SPRITE_DRAW_PASS_COUNT] = {
        [SPRITE_DRAW_OVER] =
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
        [SPRITE_DRAW_SUBTRACT] =
            {
                .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT,
                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
                .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                .enable_blend = true,
            },
        [SPRITE_DRAW_MASK] =
            {
                .color_write_mask = SDL_GPU_COLORCOMPONENT_A,
                .enable_color_write_mask = true,
            },
    };
    SDL_GPUSamplerCreateInfo sampler = {
        .min_filter = SDL_GPU_FILTER_NEAREST,
        .mag_filter = SDL_GPU_FILTER_NEAREST,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    };

    if (spriteDrawDevice) {
        return spriteDrawDevice == gpu;
    }
    spriteDrawDevice = gpu;
    info.vertex_shader =
        SpriteDraw_CreateShader(SDL_GPU_SHADERSTAGE_VERTEX, false);
    for (int shape = 0; shape < 2; shape++) {
        SDL_GPUGraphicsPipeline** pipes =
            shape ? spriteShapePipes : spriteDrawPipes;

        info.fragment_shader =
            SpriteDraw_CreateShader(SDL_GPU_SHADERSTAGE_FRAGMENT, shape);
        if (info.vertex_shader && info.fragment_shader) {
            for (int i = 0; i < SPRITE_DRAW_PASS_COUNT; i++) {
                target.blend_state = blend[i];
                pipes[i] = SDL_CreateGPUGraphicsPipeline(gpu, &info);
                if (!pipes[i]) {
                    break;
                }
            }
        }
        SDL_ReleaseGPUShader(gpu, info.fragment_shader);
    }
    SDL_ReleaseGPUShader(gpu, info.vertex_shader);
    if (spriteDrawPipes[SPRITE_DRAW_MASK] &&
        spriteShapePipes[SPRITE_DRAW_MASK]) {
        spriteDrawSharp = SDL_CreateGPUSampler(gpu, &sampler);
        sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
        spriteDrawSmooth = SDL_CreateGPUSampler(gpu, &sampler);
        if (spriteDrawSharp && spriteDrawSmooth) {
            return true;
        }
    }
    SpriteDraw_Destroy();
    return false;
}

SDL_GPUSampler* SpriteDraw_GetSampler(bool sharp) {
    return sharp ? spriteDrawSharp : spriteDrawSmooth;
}

void SpriteDraw_DrawPass(
    SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const SpriteDrawQuad* q,
    int scale, enum SpriteDrawPass drawPass, int count) {
    struct {
        Sint32 blend, psxScale, pass, mode;
        float pixel[2], corner[2];
        Sint32 erased, partly, wraps, unused;
        float colors[5][4], outline[4];
    } options = {
        q->blend,   q->psx ? scale : 0,         drawPass,
        q->mode,    {q->pixel[0], q->pixel[1]}, {q->corner[0], q->corner[1]},
        q->isErased, q->isMask,                 q->wraps};

    memcpy(options.colors, q->colors, sizeof(options.colors));
    memcpy(options.outline, q->outline, sizeof(options.outline));
    SDL_BindGPUGraphicsPipeline(pass, spriteDrawPipes[drawPass]);
    SDL_PushGPUFragmentUniformData(cmd, 0, &options, sizeof(options));
    if (q->isErased) {
        SDL_PushGPUFragmentUniformData(cmd, 1, &q->erased, sizeof(q->erased));
    }
    SDL_DrawGPUPrimitives(pass, 4, count, 0, 0);
}

typedef struct {
    float positionUv[4][4], tint[4][4]; // as in the vertex shader
} SpriteDrawVertices;

#define SPRITE_BEND_ROWS 9 // from the waist to the ankles
#define SPRITE_BEND_CELLS ((SPRITE_BEND_ROWS + 2) * (SPRITE_BEND_KNOTS + 1))

static float SpriteBend_GetLeg(const SpriteBend* b, float y) {
    const float a =
        SDL_clamp((y - b->waist) / (b->ankle - b->waist), 0.0f, 1.0f);

    // a softer curve would fold the leg that goes up the most
    return a * (0.5f + a * (1.5f - a));
}

static float SpriteBend_GetWeight(const SpriteBend* b, float x, float y) {
    const float leg = SpriteBend_GetLeg(b, y);
    const float length = b->arm[1] - b->arm[0];
    const float arm =
        length ? SDL_clamp((x - b->arm[0]) / length, 0.0f, 1.0f) *
                     SDL_clamp((y - b->waist) / 8, 0.0f, 1.0f)
               : 0;

    return leg + (1 - leg) * arm;
}

// of a list with a number for each of its points
static float SpriteBend_At(const SpriteBend* b, const float* list, float x) {
    int i = 1;

    while (i < b->count - 1 && x > b->x[i]) {
        i++;
    }
    x = SDL_clamp(x, b->x[0], b->x[b->count - 1]);
    return list[i - 1] + (list[i] - list[i - 1]) * (x - b->x[i - 1]) /
                             (b->x[i] - b->x[i - 1]);
}

static void SpriteBend_Move(
    const SpriteBend* b, float x, float y, float move[2]) {
    move[0] = SpriteBend_At(b, b->side, x) * SpriteBend_GetLeg(b, y);
    move[1] =
        b->drop + SpriteBend_At(b, b->down, x) * SpriteBend_GetWeight(b, x, y);
}

// Cuts a picture that is upright in the pieces that the bend needs. The ones
// that touch have the same corners, so there is nothing between them.
static int SpriteBend_Cut(const SpriteBend* b, const SpriteDrawVertices* whole,
                          const float x[4], const float y[4],
                          const float unit[2],
                          SpriteDrawVertices cells[SPRITE_BEND_CELLS]) {
    float column[SPRITE_BEND_KNOTS + 2], row[SPRITE_BEND_ROWS + 3];
    int columns = 0, rows = 0, count = 0;

    column[columns++] = SDL_min(x[0], x[1]);
    for (int i = 0; i < b->count; i++) {
        if (b->x[i] > column[0] && b->x[i] < SDL_max(x[0], x[1])) {
            column[columns++] = b->x[i];
        }
    }
    column[columns++] = SDL_max(x[0], x[1]);
    row[rows++] = SDL_min(y[0], y[2]);
    for (int i = 0; i <= SPRITE_BEND_ROWS; i++) {
        const float at =
            b->waist + (b->ankle - b->waist) * i / SPRITE_BEND_ROWS;

        if (at > row[0] && at < SDL_max(y[0], y[2])) {
            row[rows++] = at;
        }
    }
    row[rows++] = SDL_max(y[0], y[2]);
    for (int j = 0; j < rows - 1; j++) {
        for (int i = 0; i < columns - 1; i++) {
            SpriteDrawVertices* cell = &cells[count++];

            for (int k = 0; k < 4; k++) {
                const float atX = column[i + (k & 1)], atY = row[j + (k >> 1)];
                const float a = (atX - x[0]) / (x[1] - x[0]);
                const float c = (atY - y[0]) / (y[2] - y[0]);
                float move[2];

                for (int n = 0; n < 4; n++) {
                    const float(*from)[4] = whole->positionUv;
                    const float(*tint)[4] = whole->tint;

                    cell->positionUv[k][n] =
                        (from[0][n] * (1 - a) + from[1][n] * a) * (1 - c) +
                        (from[2][n] * (1 - a) + from[3][n] * a) * c;
                    cell->tint[k][n] =
                        (tint[0][n] * (1 - a) + tint[1][n] * a) * (1 - c) +
                        (tint[2][n] * (1 - a) + tint[3][n] * a) * c;
                }
                SpriteBend_Move(b, atX, atY, move);
                cell->positionUv[k][0] += move[0] * unit[0];
                cell->positionUv[k][1] -= move[1] * unit[1];
            }
        }
    }
    return count;
}

static void SpriteDraw_Draw(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    const SpriteDrawQuad* q = data;
    const SDL_GPUColorTargetInfo target = {
        .texture = t->texture,
        .load_op = SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPUSampler* sampler =
        q->sharp || q->psx ? spriteDrawSharp : spriteDrawSmooth;
    const SDL_GPUTextureSamplerBinding textures[2] = {
        {.texture = q->picture, .sampler = sampler},
        {.texture = q->cape ? q->cape : q->picture, .sampler = sampler},
    };
    // Psyz shifts polygons by half a physical pixel at every scale and the
    // lab pictures do the same. A painting is stored at the size it is drawn:
    // without the shift each of its points falls on one of the screen.
    const float shift = q->psx ? 0.5f : 0.0f;
    SpriteDrawVertices vertices = {0}, cells[SPRITE_BEND_CELLS];
    const SpriteDrawVertices* first = &vertices;
    int count = 1;

    // The strip uses the same diagonal (corners 1 and 2) as a PS1 quad.
    for (int i = 0; i < 4; i++) {
        float x = t->x + q->x[i] * t->scale + shift;
        float y = t->y + q->y[i] * t->scale + shift;
        vertices.positionUv[i][0] = 2 * x / t->w - 1;
        vertices.positionUv[i][1] = 1 - 2 * y / t->h;
        x = q->uv[(i & 1) ^ q->flip ? 2 : 0];
        y = q->uv[i >> 1 ? 3 : 1];
        if (q->psx) {
            x -= q->flip; // a flipped GT4 counts from width - 1 to -1
        } else {
            x *= q->pixel[0];
            y *= q->pixel[1];
        }
        vertices.positionUv[i][2] = x;
        vertices.positionUv[i][3] = y;
        for (int channel = 0; channel < 3; channel++) {
            vertices.tint[i][channel] = q->rgb[i][channel] / 127.5f;
        }
    }

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(t->cmd, &target, 1, NULL);
    if (!pass) {
        return;
    }
    SDL_SetGPUScissor(pass, &t->area);
    SDL_BindGPUFragmentSamplers(pass, 0, textures, 2);
    if (q->bend.count) {
        const float unit[2] = {2.0f * t->scale / t->w, 2.0f * t->scale / t->h};

        first = cells;
        count = SpriteBend_Cut(&q->bend, &vertices, q->x, q->y,
                               unit, cells);
    }
    for (int i = 0; i < count; i += SPRITE_DRAW_QUADS) {
        const int now = SDL_min(count - i, SPRITE_DRAW_QUADS);

        SDL_PushGPUVertexUniformData(
            t->cmd, 0, &first[i], now * sizeof(*first));
        if (q->blend == 2) {
            SpriteDraw_DrawPass(
                t->cmd, pass, q, t->scale, SPRITE_DRAW_SUBTRACT, now);
        }
        if (q->blend != 2 || q->psx) {
            SpriteDraw_DrawPass(
                t->cmd, pass, q, t->scale, SPRITE_DRAW_OVER, now);
        }
        if (q->psx) {
            SpriteDraw_DrawPass(
                t->cmd, pass, q, t->scale, SPRITE_DRAW_MASK, now);
        }
    }
    SDL_EndGPURenderPass(pass);
}

static void SpriteDraw_Submit(const SpriteDrawQuad* q) {
    if (spriteDrawDevice && q->picture) {
        Psyz_Draw_SDL3GPU(SpriteDraw_Draw, (void*)q);
    }
}

// From here on, everything but the body of Alucard: the same drawing with a
// map that says which color of the palettes each point is, and with the two
// halves of a sprite that turns going each its own way, as the PS1 does it.

#define SPRITE_SHAPE_COLORS 64 // four palettes
enum {                         // more of SpriteDrawMode, see the shader
    SPRITE_SHAPE_MAP = 3,
    SPRITE_SHAPE_REGIONS, // light: a number of a color in each point
    SPRITE_SHAPE_RAMP,    // or how far it is from a color to the next one
};

// Of a picture that takes the shape of a curve: its two edges, and how far in
// the picture that is, from 0 to 1.
typedef struct {
    float x[2], y[2], u;
} SpriteShapeSection;

typedef struct {
    SpriteDrawQuad quad; // with the map in the place of the cape
    const SpriteShapeSection* sections; // if there are, instead of the corners
    int sectionCount;
    int halves;
    bool partly;            // transparent only where its color has the STP bit
    bool upside;            // as quad.flip, from top to bottom
    float shift[2];         // of the picture, in fractions of it
    float part[4]; // left, top, right and bottom of what is drawn of it, also
                   // in fractions, or zeros for all of it
    float x[2][4], y[2][4]; // corners of the picture as each half has them
    float corner[3][2];     // of the sprite: the second and the third are what
                        // divides the halves, and the first one is in the first
    Uint32 pairs[SPRITE_SHAPE_COLORS], ramps[SPRITE_SHAPE_COLORS];
    bool isFree; // each corner has its own place in the picture
    float free[4][2];
} SpriteShapeQuad;

static void SpriteShape_Draw(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    const SpriteShapeQuad* s = data;
    const SpriteDrawQuad* q = &s->quad;
    const SDL_GPUColorTargetInfo target = {
        .texture = t->texture,
        .load_op = SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    const SDL_GPUTextureSamplerBinding textures[2] = {
        {.texture = q->picture,
         .sampler = q->sharp || q->psx ? spriteDrawSharp : spriteDrawSmooth},
        {.texture = q->cape ? q->cape : q->picture, .sampler = spriteDrawSharp},
    };
    const float shift = q->psx ? 0.5f : 0.0f; // see SpriteDraw_Draw
    struct {
        Sint32 blend, psxScale, pass, mode;
        float pixel[2], corner[2];
        Sint32 erased, partly, unused[2];
        float colors[5][4], outline[4];
    } options = {.blend = q->blend,
                 .partly = s->partly,
                 .psxScale = q->psx ? t->scale : 0,
                 .mode = q->mode,
                 .pixel = {q->pixel[0], q->pixel[1]},
                 .corner = {q->corner[0], q->corner[1]},
                 .erased = q->isErased};
    struct {
        float side[4];
        Uint32 pairs[SPRITE_SHAPE_COLORS], ramps[SPRITE_SHAPE_COLORS];
    } shape = {0};
    float edge[3][2];
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(t->cmd, &target, 1, NULL);

    if (!pass) {
        return;
    }
    for (int i = 0; i < 3; i++) {
        edge[i][0] = t->x + s->corner[i][0] * t->scale + shift;
        edge[i][1] = t->y + s->corner[i][1] * t->scale + shift;
    }
    if (s->halves > 1 && !s->sectionCount) {
        // negative where the first half is
        float a = edge[1][1] - edge[2][1], b = edge[2][0] - edge[1][0];
        float c = -a * edge[1][0] - b * edge[1][1];
        float sign = a * edge[0][0] + b * edge[0][1] + c > 0 ? -1 : 1;

        shape.side[0] = a * sign;
        shape.side[1] = b * sign;
        shape.side[2] = c * sign;
    }
    memcpy(options.colors, q->colors, sizeof(options.colors));
    memcpy(shape.pairs, s->pairs, sizeof(shape.pairs));
    memcpy(shape.ramps, s->ramps, sizeof(shape.ramps));
    SDL_SetGPUScissor(pass, &t->area);
    SDL_BindGPUFragmentSamplers(pass, 0, textures, 2);
    for (int half = 0;
         half < (s->sectionCount ? s->sectionCount - 1 : s->halves); half++) {
        SpriteDrawVertices vertices = {0}, cells[SPRITE_BEND_CELLS];
        const SpriteDrawVertices* first = &vertices;
        int count = 1;

        for (int i = 0; i < 4; i++) {
            const SpriteShapeSection* section =
                s->sectionCount ? &s->sections[half + (i & 1)] : NULL;
            float x = section ? section->x[i >> 1] : s->x[half][i];
            float y = section ? section->y[i >> 1] : s->y[half][i];

            x = t->x + x * t->scale + shift;
            y = t->y + y * t->scale + shift;
            vertices.positionUv[i][0] = 2 * x / t->w - 1;
            vertices.positionUv[i][1] = 1 - 2 * y / t->h;
            x = section ? section->u : (i & 1) ^ q->flip;
            y = (i >> 1) ^ s->upside;
            if (q->psx) { // see SpriteDraw_Draw
                x = x / q->pixel[0] - q->flip;
                y /= q->pixel[1];
            }
            if (s->part[2] > 0) {
                x = s->part[(i & 1) ^ q->flip ? 2 : 0];
                y = s->part[(i >> 1) ^ s->upside ? 3 : 1];
                x = q->psx ? x / q->pixel[0] - q->flip : x;
                y = q->psx ? y / q->pixel[1] - s->upside : y;
            }
            if (s->isFree) {
                x = q->psx ? s->free[i][0] / q->pixel[0] : s->free[i][0];
                y = q->psx ? s->free[i][1] / q->pixel[1] : s->free[i][1];
            }
            vertices.positionUv[i][2] = x + s->shift[0];
            vertices.positionUv[i][3] = y + s->shift[1];
            for (int channel = 0; channel < 3; channel++) {
                vertices.tint[i][channel] = q->rgb[i][channel] / 127.5f;
            }
        }
        // no point is in both halves, or in none: only this one changes
        shape.side[3] =
            s->sectionCount || s->halves == 1 ? 0 : half ? 1 : -1;
        if (q->bend.count) { // only with one half, see SetBend
            const float unit[2] = {
                2.0f * t->scale / t->w, 2.0f * t->scale / t->h};

            first = cells;
            count = SpriteBend_Cut(&q->bend, &vertices, s->x[0], s->y[0],
                                   unit, cells);
        }
        for (int i = 0; i < SPRITE_DRAW_PASS_COUNT; i++) {
            if (i == SPRITE_DRAW_OVER ? q->blend == 2 && !q->psx && !s->partly
                : i == SPRITE_DRAW_SUBTRACT ? q->blend != 2
                                            : !q->psx) {
                continue;
            }
            options.pass = i;
            SDL_BindGPUGraphicsPipeline(pass, spriteShapePipes[i]);
            SDL_PushGPUFragmentUniformData(
                t->cmd, 0, &options, sizeof(options));
            SDL_PushGPUFragmentUniformData(t->cmd, 1, &shape, sizeof(shape));
            if (q->isErased) {
                SDL_PushGPUFragmentUniformData(
                    t->cmd, 2, &q->erased, sizeof(q->erased));
            }
            for (int j = 0; j < count; j += SPRITE_DRAW_QUADS) {
                const int now = SDL_min(count - j, SPRITE_DRAW_QUADS);

                SDL_PushGPUVertexUniformData(
                    t->cmd, 0, &first[j], now * sizeof(*first));
                SDL_DrawGPUPrimitives(pass, 4, now, 0, 0);
            }
        }
    }
    SDL_EndGPURenderPass(pass);
}

static void SpriteShape_Submit(const SpriteShapeQuad* s) {
    if (spriteDrawDevice && s->quad.picture) {
        Psyz_Draw_SDL3GPU(SpriteShape_Draw, (void*)s);
    }
}

#endif
