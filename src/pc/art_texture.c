// SPDX-License-Identifier: AGPL-3.0-or-later
#include "art_texture.h"
#include <string.h>

// takes bytes in rows, without gaps
SDL_GPUTexture* Art_CreateTexture(
    SDL_GPUDevice* device, SDL_GPUTextureFormat format, int w, int h, bool mips,
    const void* bytes, Uint32 size) {
    const SDL_GPUTransferBufferCreateInfo transferInfo = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size};
    SDL_GPUTextureCreateInfo info = {
        .format = format,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = w,
        .height = h,
        .layer_count_or_depth = 1,
        .num_levels = 1,
    };
    SDL_GPUTexture* texture;
    SDL_GPUTransferBuffer* transfer;
    SDL_GPUCommandBuffer* cmd;
    SDL_GPUCopyPass* copy;
    void* map;
    bool submitted;
    int i;

    if (mips) {
        info.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        for (i = w > h ? w : h; i > 1; i >>= 1) {
            info.num_levels++;
        }
    }
    texture = SDL_CreateGPUTexture(device, &info);
    transfer = SDL_CreateGPUTransferBuffer(device, &transferInfo);
    map = texture && transfer
              ? SDL_MapGPUTransferBuffer(device, transfer, false)
              : NULL;
    cmd = map ? SDL_AcquireGPUCommandBuffer(device) : NULL;
    if (!cmd) {
        SDL_ReleaseGPUTexture(device, texture);
        SDL_ReleaseGPUTransferBuffer(device, transfer);
        return NULL;
    }
    memcpy(map, bytes, size);
    SDL_UnmapGPUTransferBuffer(device, transfer);
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUTexture(
        copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = transfer},
        &(SDL_GPUTextureRegion){.texture = texture, .w = w, .h = h, .d = 1},
        false);
    SDL_EndGPUCopyPass(copy);
    if (mips) {
        SDL_GenerateMipmapsForGPUTexture(cmd, texture);
    }
    submitted = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device, transfer);
    if (!submitted) {
        SDL_ReleaseGPUTexture(device, texture);
        return NULL;
    }
    return texture;
}

SDL_Surface* Art_ReadPicture(const char* path, bool premultiply) {
    SDL_Surface* file = SDL_LoadPNG(path);
    SDL_Surface* s =
        file ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : NULL;

    SDL_DestroySurface(file);
    // alpha gets multiplied so that smoothing does not bring in the color of
    // transparent pixels
    if (!s || s->pitch != s->w * 4 ||
        (premultiply && !SDL_PremultiplySurfaceAlpha(s, false))) {
        SDL_DestroySurface(s);
        return NULL;
    }
    return s;
}
