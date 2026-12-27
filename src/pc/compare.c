// SPDX-License-Identifier: AGPL-3.0-or-later
// Tells what an increased internal resolution (--scale) does to the picture.
// Test builds, compiled with PSYZ_SHADOW_1X and linked with zlib, draw every
// frame twice: at the resolution of the game and at 1x. Both come out of the
// very same frame of the same run, so whatever differs is about drawing.
//   SOTN_COMPARE=dir:every       look at one frame every that many. For every
//                                spot of the tour, log the worst frames and
//                                save in dir the pictures and the map of what
//                                differs. A frame can be the worst by
//                                  tiles  8x8 squares of a different colour:
//                                         something is missing or wrong
//                                  run    pixels in a row that only one of the
//                                         pictures has: cracks and stray lines
//                                  bad    pixels that only one of them has:
//                                         mostly finer edges
#include <game.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"

#ifdef PSYZ_SHADOW_1X
#include <zlib.h>
#include <psyz/video.h>

unsigned char* Psyz_VideoAllocShadowFrame(int* w, int* h);
int Psyz_VideoAllocVramPair(unsigned char** real, unsigned char** shadow);

// two levels of a PS1 colour: dithering and shading give one
#define TOLERANCE 17
// what happened to a PS1 pixel
enum { SAME, SHIFTED, ALIEN, LOST };

typedef struct {
    int count[4];
    int first; // the first sample of the pixel, where the PS1 looks, differs
    int tiles, worst, run;
} Diff;

static inline bool Near(const u8* a, const u8* b) {
    return abs(a[0] - b[0]) <= TOLERANCE && abs(a[1] - b[1]) <= TOLERANCE &&
           abs(a[2] - b[2]) <= TOLERANCE;
}

// is there anything like color in a square of side*2+1 around x, y?
static bool HasAround(
    const u8* img, int w, int h, int x0, int y0, int x1, int y1, const u8* c) {
    int x, y;

    x0 = MAX(x0, 0);
    y0 = MAX(y0, 0);
    x1 = MIN(x1, w - 1);
    y1 = MIN(y1, h - 1);
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            if (Near(img + (y * w + x) * 3, c)) {
                return true;
            }
        }
    }
    return false;
}

static void Compare(
    const u8* one, const u8* big, int w, int h, int n, u8* map, Diff* d) {
    int x, y, i, j, kind;
    const u8 *t, *s;
    bool hit, all;

    memset(d, 0, sizeof(*d));
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            t = one + (y * w + x) * 3;
            hit = false;
            all = true;
            for (j = 0; j < n; j++) {
                s = big + ((y * n + j) * w * n + x * n) * 3;
                for (i = 0; i < n; i++, s += 3) {
                    if (Near(t, s)) {
                        hit = true;
                    } else {
                        all = false;
                    }
                }
            }
            kind = SAME;
            if (!all) {
                s = big + (y * n * w * n + x * n) * 3;
                d->first += !Near(t, s);
                if (!hit) {
                    kind = HasAround(big, w * n, h * n, x * n - n, y * n - n,
                                     x * n + n * 2 - 1, y * n + n * 2 - 1, t)
                               ? SHIFTED
                               : LOST;
                }
                for (j = 0; j < n && kind < ALIEN; j++) {
                    s = big + ((y * n + j) * w * n + x * n) * 3;
                    for (i = 0; i < n; i++, s += 3) {
                        if (!Near(t, s) &&
                            !HasAround(one, w, h, x - 1, y - 1, x + 1, y + 1,
                                       s)) {
                            kind = ALIEN;
                            break;
                        }
                    }
                }
            }
            map[y * w + x] = kind;
            d->count[kind]++;
        }
    }
    for (y = 0; y < h; y++) {
        for (x = 0, i = 0; x < w; x++) {
            i = map[y * w + x] >= ALIEN ? i + 1 : 0;
            d->run = MAX(d->run, i);
        }
    }
    for (x = 0; x < w; x++) {
        for (y = 0, i = 0; y < h; y++) {
            i = map[y * w + x] >= ALIEN ? i + 1 : 0;
            d->run = MAX(d->run, i);
        }
    }
    for (y = 0; y + 8 <= h; y += 8) {
        for (x = 0; x + 8 <= w; x += 8) {
            int sum[3] = {0, 0, 0}, c, diff = 0;
            for (j = 0; j < 8; j++) {
                t = one + ((y + j) * w + x) * 3;
                for (i = 0; i < 24; i++) {
                    sum[i % 3] += t[i] * n * n;
                }
            }
            for (j = 0; j < 8 * n; j++) {
                s = big + ((y * n + j) * w * n + x * n) * 3;
                for (i = 0; i < 24 * n; i++) {
                    sum[i % 3] -= s[i];
                }
            }
            for (c = 0; c < 3; c++) {
                diff = MAX(diff, abs(sum[c]) / (64 * n * n));
            }
            d->tiles += diff >= 12;
            d->worst = MAX(d->worst, diff);
        }
    }
}

static void PutChunk(FILE* f, const char* type, const u8* data, u32 len) {
    u8 b[4];
    uLong crc = crc32(0, (const Bytef*)type, 4);

    if (len) {
        crc = crc32(crc, data, len);
    }
    b[0] = len >> 24, b[1] = len >> 16, b[2] = len >> 8, b[3] = len;
    fwrite(b, 4, 1, f);
    fwrite(type, 4, 1, f);
    fwrite(data, 1, len, f);
    b[0] = crc >> 24, b[1] = crc >> 16, b[2] = crc >> 8, b[3] = crc;
    fwrite(b, 4, 1, f);
}

void SavePng(const char* path, const u8* rgb, int w, int h) {
    static const u8 magic[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    u8 header[13] = {0, 0, w >> 8, w, 0, 0, h >> 8, h, 8, 2, 0, 0, 0};
    int stride = w * 3, x, y;
    u8* raw = malloc((size_t)(stride + 1) * h);
    uLongf len = compressBound((uLong)(stride + 1) * h);
    u8* packed = malloc(len);
    FILE* f = fopen(path, "wb");

    if (raw && packed && f) {
        for (y = 0; y < h; y++) {
            // each line as the difference from the one above
            u8* dst = raw + (size_t)(stride + 1) * y;
            const u8* src = rgb + (size_t)stride * y;
            *dst++ = 2;
            for (x = 0; x < stride; x++) {
                dst[x] = src[x] - (y ? src[x - stride] : 0);
            }
        }
        compress2(packed, &len, raw, (uLong)(stride + 1) * h, 3);
        fwrite(magic, sizeof(magic), 1, f);
        PutChunk(f, "IHDR", header, sizeof(header));
        PutChunk(f, "IDAT", packed, len);
        PutChunk(f, "IEND", header, 0);
    } else {
        WARNF("cannot write '%s'", path);
    }
    if (f) {
        fclose(f);
    }
    free(raw);
    free(packed);
}

// The textures the game sees must be the same in both, whatever the resolution
static void CompareVram(int frame) {
    u8 *real, *shadow;
    int page, x, y, n;

    if (Psyz_VideoAllocVramPair(&real, &shadow) == 0) {
        for (page = 0; page < 32; page++) {
            n = 0;
            for (y = page / 16 * 256; y < page / 16 * 256 + 256; y++) {
                for (x = page % 16 * 64; x < page % 16 * 64 + 64; x++) {
                    n += !Near(real + (y * VRAM_W + x) * 3,
                               shadow + (y * VRAM_W + x) * 3);
                }
            }
            if (n && page % 16 >= 4) { // the first pages are the screen
                printf("cmp-vram: frame %d stage %X room %d,%d page %d: %d\n",
                       frame, g_StageId, g_Tilemap.left, g_Tilemap.top, page,
                       n);
            }
        }
    }
    free(real);
    free(shadow);
}

// the worst frames of the current spot, by each criterion
enum { BY_TILES, BY_RUN, BY_BAD, CRITERIA };
static const char* criteria[] = {"tiles", "run", "bad"};
static const int minScore[] = {12, 10, 60};
typedef struct {
    int score, frame, w, h, n;
    Diff d;
    u8 *one, *big, *map;
} Worst;
static Worst s_Worst[CRITERIA];
static char s_Dir[512], s_Spot[200];
static int s_Looked;

static void SaveWorst(const Worst* v, const char* name) {
    char path[900];
    u8* rgb = malloc(v->w * v->h * 3);
    int i, len;

    for (i = 0; i < v->w * v->h; i++) {
        // dimmed picture, with red for lost, yellow for alien, blue for shifted
        memset(rgb + i * 3,
               (v->one[i * 3] + v->one[i * 3 + 1] + v->one[i * 3 + 2]) / 9, 3);
        if (v->map[i] >= ALIEN) {
            rgb[i * 3] = 255;
            rgb[i * 3 + 1] = v->map[i] == ALIEN ? 255 : 0;
            rgb[i * 3 + 2] = 0;
        } else if (v->map[i] == SHIFTED) {
            rgb[i * 3 + 2] = 255;
        }
    }
    len = snprintf(path, sizeof(path), "%s/%s-%s", s_Dir, s_Spot, name);
    strcpy(path + len, "-1x.png");
    SavePng(path, v->one, v->w, v->h);
    strcpy(path + len, "-3x.png");
    SavePng(path, v->big, v->w * v->n, v->h * v->n);
    strcpy(path + len, "-mapa.png");
    SavePng(path, rgb, v->w, v->h);
    free(rgb);
}

// the tour moves on: report about the spot it leaves
void Compare_Spot(const char* next) {
    int i, j;

    if (s_Looked) {
        printf("cmp-spot: %s looked %d", s_Spot, s_Looked);
        for (i = 0; i < CRITERIA; i++) {
            Worst* v = &s_Worst[i];
            printf(" | %s %d frame %d tiles %d worst %d run %d lost %d alien "
                   "%d shift %d first %d",
                   criteria[i], v->score, v->frame, v->d.tiles, v->d.worst,
                   v->d.run, v->d.count[LOST], v->d.count[ALIEN],
                   v->d.count[SHIFTED], v->d.first);
            for (j = 0; j < i && s_Worst[j].frame != v->frame; j++) {
            }
            if (v->score >= minScore[i] && j == i) {
                SaveWorst(v, criteria[i]);
            }
        }
        printf("\n");
    }
    for (i = 0; i < CRITERIA; i++) {
        s_Worst[i].score = s_Worst[i].frame = 0;
        memset(&s_Worst[i].d, 0, sizeof(Diff));
    }
    s_Looked = 0;
    snprintf(s_Spot, sizeof(s_Spot), "%s", next);
}

static void Keep(Worst* v, int score, int frame, const Diff* d, const u8* one,
                 const u8* big, const u8* map, int w, int h, int n) {
    if (score <= v->score) {
        return;
    }
    if (v->w != w || v->h != h || v->n != n) {
        free(v->one);
        free(v->big);
        free(v->map);
        v->one = malloc(w * h * 3);
        v->big = malloc(w * h * n * n * 3);
        v->map = malloc(w * h);
        v->w = w;
        v->h = h;
        v->n = n;
    }
    v->score = score;
    v->frame = frame;
    v->d = *d;
    memcpy(v->one, one, w * h * 3);
    memcpy(v->big, big, w * h * n * n * 3);
    memcpy(v->map, map, w * h);
}

void Compare_OnFrame(int frame) {
    static int every = -1, total;
    static u8* map;
    const char* env;
    u8 *one, *big;
    int w, h, bw, bh, n;
    Diff d;

    if (every < 0) {
        every = 0;
        env = getenv("SOTN_COMPARE");
        if (env && sscanf(env, "%511[^:]:%d", s_Dir, &every) != 2) {
            WARNF("SOTN_COMPARE is not valid");
            every = 0;
        }
        Compare_Spot("inicio");
    }
    if (every <= 0 || frame % every) {
        return;
    }
    one = Psyz_VideoAllocShadowFrame(&w, &h);
    if (!one) {
        return;
    }
    big = Psyz_VideoAllocCapturedFrame(&bw, &bh);
    if (!map) {
        map = malloc(1024 * 512);
    }
    n = bw / w;
    Compare(one, big, w, h, n, map, &d);
    s_Looked++;
    Keep(&s_Worst[BY_TILES], d.tiles ? d.tiles * 4 + d.worst : 0, frame, &d,
         one, big, map, w, h, n);
    Keep(&s_Worst[BY_RUN], d.run, frame, &d, one, big, map, w, h, n);
    Keep(&s_Worst[BY_BAD], d.count[LOST] + d.count[ALIEN], frame, &d, one, big,
         map, w, h, n);
    if (++total % 40 == 0) {
        CompareVram(frame);
    }
    free(one);
    free(big);
}
#else
void Compare_Spot(const char* next) {}
void Compare_OnFrame(int frame) {}
#endif
