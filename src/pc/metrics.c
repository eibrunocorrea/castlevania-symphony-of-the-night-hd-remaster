// SPDX-License-Identifier: AGPL-3.0-or-later
// Measurements for tests, driven by environment variables:
//   SOTN_TIMES=a.bin          one record per frame with how long it took, see
//                             FrameTime. GPU time is only there when the
//                             process was started with the gputempo library
//   SOTN_STATE=a.bin          one record per frame with a hash of the state of
//                             the game, see StateHash. Along with
//                             PSYZ_LOCKSTEP=1 and PSYZ_TRACE_HASH=1 it tells if
//                             two builds play the very same game
//   SOTN_STATE_DUMP=100-110:a write down everything that is hashed at those
//                             frames in a.100, a.101... to look for what differs
#include <game.h>
#include <psyz/video.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"
#if defined(__APPLE__)
#include <dlfcn.h>
#include <time.h>

typedef struct {
    u32 frame;
    u16 spot;
    u8 stage, state, step, engineStep;
    u16 gpuBuffers;
    float frameUs; // since the previous one
    float workUs;  // of which, until the picture was ready to submit
    float cpuUs;   // processor time of the main thread
    float allUs;   // processor time of all the threads
    float gpuUs;
    // When the picture was ready, counted in refreshes of the display. Shown at
    // the next one; the fraction tells how close it was to miss it. Only
    // without PSYZ_LOCKSTEP
    double refresh;
    // see PsyzDrawCounts
    u16 batches, images, vramCopies, scaledCopies, waits, kiloPixels;
} FrameTime;

typedef struct {
    unsigned batches, images, imagePixels, vramCopies, scaledCopies, waits;
} DrawCounts;
extern DrawCounts psyz_draw_counts;

enum {
    GROUP_ENTITIES,
    GROUP_PLAYER,
    GROUP_STATUS,
    GROUP_TILEMAP,
    GROUP_PRIMS,
    GROUP_MISC,
    GROUP_DRAW,
    GROUP_AUDIO,
    GROUP_COUNT
};
typedef struct {
    u32 frame;
    u16 spot, stage;
    unsigned long long group[GROUP_COUNT];
} StateHash;

typedef struct {
    int group;
    void* data;
    u32 size;
} Region;

extern unsigned long long psyz_draw_hash, psyz_audio_hash;
unsigned long long Psyz_Hash(
    unsigned long long hash, const void* data, unsigned long len);

static const Region regions[] = {
    {GROUP_ENTITIES, g_Entities, sizeof(g_Entities)},
    {GROUP_PLAYER, &g_Player, sizeof(g_Player)},
    {GROUP_STATUS, &g_Status, sizeof(g_Status)},
    {GROUP_TILEMAP, &g_Tilemap, sizeof(g_Tilemap)},
    {GROUP_TILEMAP, g_BgLayers, sizeof(g_BgLayers)},
    {GROUP_PRIMS, g_PrimBuf, sizeof(g_PrimBuf)},
    {GROUP_MISC, &g_randomNext, sizeof(g_randomNext)},
    {GROUP_MISC, &g_Timer, sizeof(g_Timer)},
    {GROUP_MISC, &g_GameState, sizeof(g_GameState)},
    {GROUP_MISC, &g_GameStep, sizeof(g_GameStep)},
    {GROUP_MISC, &g_GameEngineStep, sizeof(g_GameEngineStep)},
    {GROUP_MISC, &g_StageId, sizeof(g_StageId)},
    {GROUP_MISC, g_CastleFlags, sizeof(g_CastleFlags)},
    {GROUP_MISC, g_CastleMap, sizeof(g_CastleMap)},
    {GROUP_MISC, g_Clut, sizeof(g_Clut)},
};

// A pointer has a different value in every run and in every build, so it is not
// hashed. What looks like one must only depend on the value: if it depended on
// where the game was loaded, the same number would be hashed in one run and not
// in another. These are the code and data of the game, and the heap of macOS.
static bool IsPointer(unsigned long long v) {
    static unsigned long long far; // where the last of those stages is
    const u32 high = v >> 32;
    Dl_info info;

    if (high == 1 || (high >= 0x6000 && high < 0x7000)) {
        return true;
    }
    // once in a while a stage is loaded past the libraries of the system. That
    // far, a small number in the game looks the same: ask who is there
    if (high < 2 || high > 15 || (u32)v < 0x10000) {
        return false;
    }
    if (far && v >= far && v < far + 0x1000000) {
        return true;
    }
    if (!dladdr((void*)v, &info) || !strncmp(info.dli_fname, "/System/", 8) ||
        !strncmp(info.dli_fname, "/usr/", 5)) {
        return false;
    }
    far = (unsigned long long)info.dli_fbase;
    printf("state: %s is at %p\n", info.dli_fname, info.dli_fbase);
    return true;
}

static u8 masked[0x100000];
static const u8* MaskPointers(const Region* r) {
    unsigned long long v;
    u32 i;

    // these have none
    if (r->group == GROUP_STATUS || r->group == GROUP_MISC ||
        r->size > sizeof(masked)) {
        return r->data;
    }
    memcpy(masked, r->data, r->size);
    // some structures of the game have pointers aligned by 4
    for (i = 0; i + 8 <= r->size; i += 4) {
        memcpy(&v, masked + i, 8);
        if (IsPointer(v)) {
            v = 1;
            memcpy(masked + i, &v, 8);
        } else if ((u32)v == (u32)(u64)&PLAYER) {
            // the parent of who used that memory before: only the upper half
            // of the pointer was written over
            memset(masked + i, 0, 4);
        }
    }
    return masked;
}

static void State(int frame, int spot) {
    static FILE* f;
    static bool off;
    static int dumpFrom = -1, dumpTo = -1;
    static char dumpPath[512];
    char path[540];
    StateHash h = {0};
    FILE* dump;
    int i;

    if (off) {
        return;
    }
    if (!f) {
        const char* s = getenv("SOTN_STATE");
        f = s ? fopen(s, "wb") : NULL;
        if (!f) {
            off = true;
            return;
        }
        s = getenv("SOTN_STATE_DUMP");
        if (s) {
            sscanf(s, "%d-%d:%511s", &dumpFrom, &dumpTo, dumpPath);
        }
    }
    dump = NULL;
    if (frame >= dumpFrom && frame <= dumpTo) {
        snprintf(path, sizeof(path), "%s.%d", dumpPath, frame);
        dump = fopen(path, "wb");
    }
    h.frame = frame;
    h.spot = spot;
    h.stage = g_StageId;
    for (i = 0; i < LEN(regions); i++) {
        const u8* data = MaskPointers(&regions[i]);
        h.group[regions[i].group] =
            Psyz_Hash(h.group[regions[i].group], data, regions[i].size);
        if (dump) {
            fwrite(&regions[i].group, 4, 1, dump);
            fwrite(&regions[i].size, 4, 1, dump);
            fwrite(data, regions[i].size, 1, dump);
        }
    }
    if (dump) {
        fclose(dump);
    }
    h.group[GROUP_DRAW] = psyz_draw_hash;
    h.group[GROUP_AUDIO] = psyz_audio_hash;
    fwrite(&h, sizeof(h), 1, f);
}

static double ProcessUs(void) {
    return clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID) / 1000.0;
}

void MacDisplay_Start(int x, int y);
bool MacDisplay_GetRefresh(double* since, double* period);

// the time of the picture that was just shown, in refreshes of the display
static double GetRefreshCount(double usAgo) {
    static uint64_t last;
    static double count;
    const uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    double since, period;
    uint64_t refresh;

    if (!MacDisplay_GetRefresh(&since, &period)) {
        return -1;
    }
    // counted from the previous frame: a display is never exactly as fast as
    // it says, and since the start of the game that would add up to refreshes
    refresh = now - (int64_t)since;
    count += last ? round((double)(int64_t)(refresh - last) / period) : 1000;
    last = refresh;
    return count + (since - usAgo * 1000) / period;
}

static void Times(int frame, int spot) {
    static FILE* f;
    static bool off;
    static double cpu, all, gpu;
    static double* gpuTotal;
    static int* gpuCount;
    static int count;
    static DrawCounts draw;
    PsyzVideoStats stats;
    FrameTime t = {0};
    double now;

    if (off) {
        return;
    }
    if (!f) {
        const char* s = getenv("SOTN_TIMES");
        f = s ? fopen(s, "wb") : NULL;
        if (!f) {
            off = true;
            return;
        }
        gpuTotal = dlsym(RTLD_DEFAULT, "gputempo_us");
        gpuCount = dlsym(RTLD_DEFAULT, "gputempo_buffers");
        cpu = clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID) / 1000.0;
        all = ProcessUs();
        draw = psyz_draw_counts;
        if (!getenv("PSYZ_LOCKSTEP")) {
            MacDisplay_Start(0, 0);
        }
        return;
    }
    Psyz_VideoStats(&stats);
    t.frame = frame;
    t.spot = spot;
    t.stage = g_StageId;
    t.state = g_GameState;
    t.step = g_GameStep;
    t.engineStep = g_GameEngineStep;
    t.frameUs = stats.last_frame_time_us;
    t.workUs = stats.last_draw_time_us;
    t.refresh = GetRefreshCount(t.frameUs - t.workUs);
    now = clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID) / 1000.0;
    t.cpuUs = now - cpu;
    cpu = now;
    now = ProcessUs();
    t.allUs = now - all;
    all = now;
    if (gpuTotal) {
        now = *gpuTotal;
        t.gpuUs = now - gpu;
        gpu = now;
        t.gpuBuffers = *gpuCount - count;
        count = *gpuCount;
    }
    t.batches = psyz_draw_counts.batches - draw.batches;
    t.images = psyz_draw_counts.images - draw.images;
    t.vramCopies = psyz_draw_counts.vramCopies - draw.vramCopies;
    t.scaledCopies = psyz_draw_counts.scaledCopies - draw.scaledCopies;
    t.waits = psyz_draw_counts.waits - draw.waits;
    t.kiloPixels = (psyz_draw_counts.imagePixels - draw.imagePixels) / 1024;
    draw = psyz_draw_counts;
    fwrite(&t, sizeof(t), 1, f);
}

void Metrics_OnFrame(int frame, int spot) {
    Times(frame, spot);
    State(frame, spot);
}
#else
void Metrics_OnFrame(int frame, int spot) {}
#endif
