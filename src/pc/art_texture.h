// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_ART_TEXTURE_H
#define PC_ART_TEXTURE_H

#include <SDL3/SDL.h>

// Tightly packed image data. Upload and mipmap generation can run on a worker.
SDL_GPUTexture* Art_CreateTexture(
    SDL_GPUDevice* device, SDL_GPUTextureFormat format, int w, int h, bool mips,
    const void* bytes, Uint32 size);
SDL_Surface* Art_ReadPicture(const char* path, bool premultiply);

#endif
