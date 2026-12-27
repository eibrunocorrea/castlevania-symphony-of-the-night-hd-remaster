// SPDX-License-Identifier: AGPL-3.0-or-later
// It never leaves the GPU: pixels go from the canvas of the wide screen to a
// texture of the same size and back, with the resolution that they were drawn
// in, with nothing blended or stretched.
#include "wideshot.h"
#include <SDL3/SDL.h>
#include <psyz/gpu.h>
#include <psyz/overlay_sdl3_gpu.h>
#include <string.h>
#include "pc.h"

#define MAX_PARTS 512
#define PUT_BIT 1

typedef struct {
    O_TAG;
    u_long code;
} Packet;

static SDL_GPUDevice* device;
static SDL_GPUTexture* shot;
static int shotW, shotH;
static float shotX, shotY, shotScale;
static Packet packets[2][2];
static WidePart parts[2][MAX_PARTS];
static int counts[2];

// the pictures of 1x that the test builds keep are of the VRAM, not of a canvas
static bool IsCanvas(const PsyzDrawTarget_SDL3GPU* t) {
    return t->w < 1024 * t->scale;
}

static void Take(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    const SDL_GPUTextureCreateInfo info = {
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = t->w,
        .height = t->h,
        .layer_count_or_depth = 1,
        .num_levels = 1,
    };
    SDL_GPUCopyPass* pass;

    (void)data;
    if (!IsCanvas(t)) {
        return;
    }
    if (shot && (shotW != t->w || shotH != t->h)) {
        SDL_ReleaseGPUTexture(device, shot);
        shot = NULL;
    }
    if (!shot && !(shot = SDL_CreateGPUTexture(device, &info))) {
        WARNF("wide: cannot keep the picture: %s", SDL_GetError());
        return;
    }
    shotW = t->w;
    shotH = t->h;
    shotX = t->x;
    shotY = t->y;
    shotScale = t->scale;
    pass = SDL_BeginGPUCopyPass(t->cmd);
    SDL_CopyGPUTextureToTexture(
        pass, &(SDL_GPUTextureLocation){.texture = t->texture},
        &(SDL_GPUTextureLocation){.texture = shot}, t->w, t->h, 1, false);
    SDL_EndGPUCopyPass(pass);
}

// The part of from + size, and as much of to, that is inside of both
static int Clip(int* from, int* to, int size, int fromEnd, int toStart,
                int toEnd) {
    const int cut = SDL_max(SDL_max(-*from, toStart - *to), 0);

    *from += cut;
    *to += cut;
    size -= cut;
    return SDL_min(size, SDL_min(fromEnd - *from, toEnd - *to));
}

static void Put(const PsyzDrawTarget_SDL3GPU* t, void* data) {
    const int buffer = *(const int*)data;
    const int scale = t->scale;
    SDL_GPUCopyPass* pass;

    // the window can have changed since
    if (!IsCanvas(t) || !shot || shotW != t->w || shotH != t->h ||
        shotScale != t->scale) {
        return;
    }
    pass = SDL_BeginGPUCopyPass(t->cmd);
    for (int i = 0; i < counts[buffer]; i++) {
        const WidePart* p = &parts[buffer][i];
        int x = shotX + p->x * scale, y = shotY + p->y * scale;
        int toX = t->x + p->toX * scale, toY = t->y + p->toY * scale;
        const int w = Clip(&x, &toX, p->w * scale, shotW, 0, t->w);
        const int h = Clip(&y, &toY, p->h * scale, shotH, t->area.y,
                           t->area.y + t->area.h);

        if (w > 0 && h > 0) {
            SDL_CopyGPUTextureToTexture(
                pass, &(SDL_GPUTextureLocation){.texture = shot, .x = x, .y = y},
                &(SDL_GPUTextureLocation){
                    .texture = t->texture, .x = toX, .y = toY},
                w, h, 1, false);
        }
    }
    SDL_EndGPUCopyPass(pass);
}

static int OnCommand(const u_long* words, int available, void* data) {
    int buffer = words[0] >> 1 & 1;

    (void)available;
    (void)data;
    Psyz_Draw_SDL3GPU(words[0] & PUT_BIT ? Put : Take, &buffer);
    return 1;
}

static void Add(OT_TYPE* ot, int put) {
    const int buffer = g_CurrentBuffer == &g_GpuBuffers[1];
    Packet* p = &packets[buffer][put];

    setlen(p, 1);
    p->code = (u_long)WIDESHOT_OPCODE << 24 | buffer << 1 | put;
    addPrim(ot, p);
}

void WideShot_Take(OT_TYPE* ot) {
    if (device) {
        Add(ot, 0);
    }
}

void WideShot_Put(OT_TYPE* ot, const WidePart* from, int count) {
    const int buffer = g_CurrentBuffer == &g_GpuBuffers[1];

    if (device && count > 0) {
        counts[buffer] = SDL_min(count, MAX_PARTS);
        memcpy(parts[buffer], from, counts[buffer] * sizeof(*from));
        Add(ot, PUT_BIT);
    }
}

void WideShot_Init(SDL_GPUDevice* gpu) {
    device = gpu;
    Psyz_GpuRegisterCommandHandler(WIDESHOT_OPCODE, OnCommand, NULL);
}

void WideShot_Destroy(void) {
    Psyz_GpuRegisterCommandHandler(WIDESHOT_OPCODE, NULL, NULL);
    SDL_ReleaseGPUTexture(device, shot);
    shot = NULL;
    device = NULL;
}
