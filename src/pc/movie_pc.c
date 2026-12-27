// SPDX-License-Identifier: AGPL-3.0-or-later
// Plays the movies of the disc: logo, opening and the two of the endings.
// st/sel/stream.c streams them through the interrupts of the CD drive, which
// the runtime does not have. Here the sound is streamed as any other XA track,
// and the sector it is at tells which picture is due, so that the two never
// drift apart.
#include <game.h>
#include <libcd.h>
#include <libpress.h>
#include <libsnd.h>
#include <psyz/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"

#define RAW_SECTOR 2352
#define SUBHEADER 16
#define SUBMODE_AUDIO 0x04
#define USER_DATA 24
#define VIDEO_MAGIC 0x0160
#define VIDEO_HEADER 32
#define VIDEO_CHUNK 2016
#define MAX_CHUNKS 32
#define MOVIE_W 320
#define MOVIE_H 240
#define SLICE_W 24 // 16 pixels of 24 bits, in VRAM units
#define SECTORS_PER_SECOND 150
#define MODE_RGB24_STP 3

static struct {
    FILE* file;
    s32 sector; // next one to read
    s32 frame;  // number of the current picture
    u8 bitstream[MAX_CHUNKS * VIDEO_CHUNK + 16];
} s_Movie;

// Reads up to the end of the next picture
static bool ReadPicture(void) {
    u8 raw[RAW_SECTOR];
    const StHEADER* header = (StHEADER*)&raw[USER_DATA];
    s32 got = 0;

    while (fread(raw, sizeof(raw), 1, s_Movie.file) == 1) {
        s_Movie.sector++;
        if (raw[SUBHEADER + 2] & SUBMODE_AUDIO || header->id != VIDEO_MAGIC ||
            header->secCount >= MAX_CHUNKS) {
            continue;
        }
        memcpy(&s_Movie.bitstream[header->secCount * VIDEO_CHUNK],
               &raw[USER_DATA + VIDEO_HEADER], VIDEO_CHUNK);
        if (++got == header->nSectors) {
            s_Movie.frame = header->frameCount;
            return true;
        }
    }
    return false;
}

static void DrawPicture(s32 y) {
    static u_long runLevel[0x10000 / sizeof(u_long) * 4];
    static u_long pixels[SLICE_W * 2 * MOVIE_H / sizeof(u_long)];
    RECT slice = {0, y, SLICE_W, MOVIE_H};

    if (DecDCTvlc((u_long*)s_Movie.bitstream, runLevel)) {
        WARNF("movie: picture %d is not valid", s_Movie.frame);
        return;
    }
    DecDCTin(runLevel, MODE_RGB24_STP);
    for (; slice.x < MOVIE_W * 3 / 2; slice.x += SLICE_W) {
        DecDCTout(pixels, sizeof(pixels) / 4);
        DecDCToutSync(0);
        LoadImage(&slice, pixels);
    }
    DrawSync(0);
}

static void ShowPicture(s32 y) {
    DISPENV disp;
    DRAWENV draw;

    SetDefDispEnv(&disp, 0, y, MOVIE_W, MOVIE_H);
    disp.isrgb24 = 1;
    // the buffer that is not on screen
    SetDefDrawEnv(&draw, 0, y ? 0 : 256, MOVIE_W, MOVIE_H);
    PutDispEnv(&disp);
    PutDrawEnv(&draw);
    SetDispMask(1);
}

void Movie_Play(const char* name, s32 frameCount) {
    char inData[64], path[1024];
    u8 raw[RAW_SECTOR];
    u8 mode = CdlModeStream | CdlModeSpeed | CdlModeRT;
    u8 position[8];
    CdlLOC start;
    CdlFILTER filter = {1, 1};
    s32 startSector, now, prevNow, ticks, volume;
    s32 y = 256; // of the picture on screen
    bool pending, skip = false;
    // a test without the frame limiter does not wait for the sound
    bool fast = getenv("SOTN_FAST") != NULL;

    memset(&s_Movie, 0, sizeof(s_Movie));
    snprintf(inData, sizeof(inData), "%s/%s", SOTN_DATA_DIR, name);
    DataPath(inData, path, sizeof(path));
    s_Movie.file = fopen(path, "rb");
    if (!s_Movie.file || fread(raw, sizeof(raw), 1, s_Movie.file) != 1) {
        WARNF("movie: cannot read '%s'", path);
        if (s_Movie.file) {
            fclose(s_Movie.file);
        }
        return;
    }
    // every raw sector tells its place in the disc
    start.minute = raw[12];
    start.second = raw[13];
    start.sector = raw[14];
    start.track = 0;
    startSector = CdPosToInt(&start);
    rewind(s_Movie.file);

    SetDispMask(0);
    volume = 0x7F;
    SsSetSerialVol(SS_SERIAL_A, volume, volume);
    SsSetSerialAttr(SS_SERIAL_A, SS_MIX, SS_SON);
    DecDCTReset(0);
    CdControl(CdlSetfilter, (u_char*)&filter, NULL);
    CdControl(CdlSetmode, &mode, NULL);
    CdControl(CdlSetloc, (u_char*)&start, NULL);
    CdControl(CdlReadS, NULL, NULL);

    ticks = prevNow = 0;
    pending = ReadPicture();
    while (pending && volume > 0) {
        // The sound moves in steps, and is missing without a disc: count the
        // time in between
        CdControl(CdlGetlocL, NULL, position);
        now = CdPosToInt((CdlLOC*)position) - startSector;
        if (now != prevNow && now > 0 && !fast) {
            ticks = now * 60 / SECTORS_PER_SECOND;
            prevNow = now;
        }
        if (s_Movie.sector <= ticks * SECTORS_PER_SECOND / 60) {
            y ^= 256;
            DrawPicture(y);
            ShowPicture(y);
            pending = s_Movie.frame < frameCount && ReadPicture();
        }
        VSync(0);
        ticks++;
        if (PadRead(1) & (PAD_START | PAD_CROSS)) {
            skip = true;
        }
        if (skip) {
            volume = MAX(volume - 0x20, 0);
            SsSetSerialVol(SS_SERIAL_A, volume, volume);
        }
    }
    INFOF("movie: '%s' %s at picture %d", path, skip ? "skipped" : "finished",
          s_Movie.frame);
    CdControl(CdlPause, NULL, NULL);
    fclose(s_Movie.file);
}
