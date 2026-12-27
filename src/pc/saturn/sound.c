// SPDX-License-Identifier: AGPL-3.0-or-later
// The effects that come from the sound bank of a stage of the Saturn. The ones
// that all the stages share are the ones of the PS1, with the same numbers.
// tools/saturn/assets/src/sfx.rs makes the file: how many there are, a record
// for each and the samples of all.
#include <game.h>
#include <psyz/spu.h>
#include <stdio.h>
#include <stdlib.h>
#include "../pc.h"
#include "guest.h"

#define RATE 44100
// the first place is for the voices of Maria
#define FIRST_CLIP 1
// As loud as the ones of the PS1: 33 of the shared ones, played by it and made
// from the disc of the Saturn, are this far apart.
#define GAIN(x) ((x) * 295 / 100)

typedef struct {
    u32 id, priority, channels, start, count; // none: silent in this stage
} Sound;

static struct {
    u32 count;
    Sound sounds[];
}* s_File;
static size_t s_SampleCount;
static const Sound* s_Playing[PSYZ_SPU_CLIPS];

void SatSound_Stop(void) {
    int i;

    for (i = FIRST_CLIP; i < PSYZ_SPU_CLIPS; i++) {
        Psyz_SpuPlayClipAt(i, NULL, 0, 1, RATE, 0, 0);
        s_Playing[i] = NULL;
    }
    free(s_File);
    s_File = NULL;
}

bool SatSound_Load(const char* name) {
    char path[512];
    FILE* f = SaturnFile_Open(name, path, sizeof(path));
    size_t head = 0;
    long size;

    SatSound_Stop();
    if (!f) {
        WARNF("saturn: '%s' is missing, its sounds are silent", name);
        return false;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    rewind(f);
    s_File = size > (long)sizeof(u32) ? malloc(size) : NULL;
    if (s_File && fread(s_File, 1, size, f) == size) {
        head = sizeof(u32) + (size_t)s_File->count * sizeof(Sound);
    }
    fclose(f);
    if (!head || head > size) {
        WARNF("saturn: '%s' is not what it should be", path);
        free(s_File);
        s_File = NULL;
        return false;
    }
    s_SampleCount = (size - head) / sizeof(s16);
    return true;
}

// Same one: it starts again. If there is no place left, the one that goes away
// is the least important, as in the Saturn.
static int FindPlace(const Sound* sound) {
    int i, place = -1;

    for (i = FIRST_CLIP; i < PSYZ_SPU_CLIPS; i++) {
        if (s_Playing[i] && !Psyz_SpuIsClipPlaying(i)) {
            s_Playing[i] = NULL;
        }
        if (s_Playing[i] == sound) {
            return i;
        }
    }
    for (i = FIRST_CLIP; i < PSYZ_SPU_CLIPS; i++) {
        if (!s_Playing[i]) {
            return i;
        }
        if (place < 0 || s_Playing[i]->priority < s_Playing[place]->priority) {
            place = i;
        }
    }
    return s_Playing[place]->priority <= sound->priority ? place : -1;
}

// True if it is one of the bank of the stage. volume: 0 to 127, pan: -8 to 8
bool SatSound_Play(u32 id, int volume, int pan) {
    const Sound* sound = NULL;
    const s16* samples;
    int i;

    for (i = 0; s_File && i < s_File->count; i++) {
        if (s_File->sounds[i].id == id) {
            sound = &s_File->sounds[i];
            break;
        }
    }
    if (!sound) {
        return false;
    }
    if (getenv("SOTN_SAT_LOG")) {
        INFOF("saturn: sfx %X of the stage, volume %d pan %d%s", id, volume, pan,
              sound->count ? "" : ", silent here");
    }
    if (!sound->count || (sound->channels != 1 && sound->channels != 2) ||
        sound->start + (size_t)sound->count * sound->channels > s_SampleCount) {
        return true;
    }
    i = FindPlace(sound);
    if (i < 0) {
        return true;
    }
    pan = CLAMP(pan, -8, 8);
    volume = GAIN(volume & 0x7F);
    samples = (const s16*)&s_File->sounds[s_File->count] + sound->start;
    s_Playing[i] = sound;
    Psyz_SpuPlayClipAt(
        i, samples, sound->count, sound->channels, RATE,
        pan > 0 ? volume * (8 - pan) / 8 : volume,
        pan < 0 ? volume * (8 + pan) / 8 : volume);
    return true;
}
