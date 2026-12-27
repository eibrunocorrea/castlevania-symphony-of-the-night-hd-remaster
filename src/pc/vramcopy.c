// SPDX-License-Identifier: AGPL-3.0-or-later
// The paintings have to know what the VRAM has: whose face is in a dialog, what
// a line says, if the pieces of a page are the ones of the disk. All of that is
// loaded, cleared or moved by the CPU, so it is kept here as it goes. What the
// GPU draws is not seen: the frame buffers are never taken from here, wherever
// the stage, the menu or the title have them, and the rest of it only counts from
// the first time that something is loaded there, or read from the GPU.
#include "vramcopy.h"
#include <SDL3/SDL.h>
#include <psyz/overlay_sdl3_gpu.h>
#include <string.h>
#include "pc.h"

#ifndef PSYZ_VRAM_WRITE_HAS_FILL
#error "psyz is without its patch: run scripts/setup.sh"
#endif

#define WIDTH 1024
#define HEIGHT 512
#define SCREEN_HEIGHT 256 // of all that a frame buffer can take

static u16 copy[HEIGHT][WIDTH];
static bool isKnown[HEIGHT][WIDTH];
static unsigned readCount;
static RECT screens[2]; // where the frame buffers are now

// The menu and the title have larger ones, over what the stage uses for
// something else
static void FindScreens(void) {
    for (int i = 0; i < LEN(screens); i++) {
        const RECT* clip = &g_GpuBuffers[i].draw.clip;
        const RECT now = {clip->x, clip->y & ~(SCREEN_HEIGHT - 1), clip->w,
                          SCREEN_HEIGHT};

        if (!memcmp(&now, &screens[i], sizeof(now))) {
            continue;
        }
        screens[i] = now;
        for (int y = now.y; y < now.y + now.h && y < HEIGHT; y++) {
            for (int x = now.x; x < now.x + now.w && x < WIDTH; x++) {
                isKnown[y][x] = false;
            }
        }
    }
}

void VramCopy_OnWrite(int x, int y, int w, int h, const void* pixels) {
    const u16* from = pixels;
    const int start = SDL_max(x, 0), end = SDL_min(x + w, WIDTH);

    FindScreens();
    for (int row = SDL_max(y, 0); row < SDL_min(y + h, HEIGHT); row++) {
        if (start >= end) {
            return;
        }
        if (from) {
            memcpy(&copy[row][start], &from[(row - y) * w + start - x],
                   (end - start) * sizeof(*from));
        }
        memset(&isKnown[row][start], from != NULL, end - start);
        for (int i = 0; from && i < LEN(screens); i++) {
            const RECT* s = &screens[i];
            const int left = SDL_max(start, s->x);
            const int right = SDL_min(end, s->x + s->w);

            if (left < right && row >= s->y && row < s->y + s->h) {
                memset(&isKnown[row][left], false, right - left);
            }
        }
    }
}

void VramCopy_OnMove(int x, int y, int w, int h, int toX, int toY) {
    static u16 pixels[HEIGHT * WIDTH];

    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > WIDTH ||
        y + h > HEIGHT) {
        return; // OnWrite came first, and made it unknown
    }
    for (int i = 0; i < h; i++) {
        if (memchr(&isKnown[y + i][x], false, w)) {
            return;
        }
        memcpy(&pixels[i * w], &copy[y + i][x], w * sizeof(*pixels));
    }
    VramCopy_OnWrite(toX, toY, w, h, pixels);
}

bool VramCopy_Read(RECT* rect, void* to) {
    u16* pixels = to;
    bool isHere = rect->x >= 0 && rect->y >= 0 && rect->x + rect->w <= WIDTH &&
                  rect->y + rect->h <= HEIGHT;

    FindScreens();
    for (int i = 0; isHere && i < rect->h; i++) {
        const int row = rect->y + i;

        isHere = !memchr(&isKnown[row][rect->x], false, rect->w);
        memcpy(&pixels[i * rect->w], &copy[row][rect->x],
               rect->w * sizeof(*pixels));
    }
#ifdef PSYZ_SHADOW_1X
    if (isHere && getenv("SOTN_CHECK_COPY")) { // in test builds only
        static u16 real[HEIGHT * WIDTH];

        StoreImage(rect, (u_long*)real);
        DrawSync(0);
        if (memcmp(real, pixels, rect->w * rect->h * sizeof(*pixels))) {
            WARNF("vramcopy: %d,%d %dx%d is not what the GPU has", rect->x,
                  rect->y, rect->w, rect->h);
        }
    }
#endif
    if (!isHere) {
        INFOF("vramcopy: %d,%d %dx%d comes from the GPU, %u until now", rect->x,
              rect->y, rect->w, rect->h, ++readCount);
        StoreImage(rect, (u_long*)pixels);
        DrawSync(0);
        // so that it is only once
        VramCopy_OnWrite(rect->x, rect->y, rect->w, rect->h, pixels);
    }
    return isHere;
}
