// SPDX-License-Identifier: AGPL-3.0-or-later
// Automated test hooks, driven by environment variables so the game's own
// command line stays untouched:
//   SOTN_SHOTS=300:a.bmp,900:b.bmp  save the presented frame at those frames
//   SOTN_EXIT_FRAME=1000            quit once that many frames went by
//   SOTN_ENTITY=200:35:0:-40:-8     at that frame create the stage entity with
//                                   that hex id and params, at an offset from
//                                   the player. A sixth number makes another
//                                   one every that many frames
//   SOTN_KILL=500                   kill every enemy around at that frame
//   SOTN_NO_ENEMIES=1               take enemies away as soon as they appear,
//                                   to walk through a room without a stop
//   SOTN_SUBWPN=200:1:2:99          at that frame hold those subweapons, first
//                                   and second (Maria), with that many hearts
//   SOTN_CLEARED=1                  the name entry behaves as after an ending
//   SOTN_ENDING=300:5               at that frame go to that ending
//   SOTN_QUICK=600:s,900:l          save state (s) or go back to it (l) at
//                                   those frames
//   SOTN_GOTO=100:4:25:16:204:204   at that frame go to that stage (hex), room
//                                   (left and top) and position in the room
//   SOTN_VRAM=400:a.bin             save the 1024x512 VRAM, 16 bits per pixel
//   SOTN_SFX=300:204,330:60a        play those sounds (hex) at those frames, in
//                                   order
//   SOTN_KEYS=200-260:8000,300-303:8  hold those buttons (hex) in those ranges
//   SOTN_SOUND=a.raw                make the sound along with the frames rather
//                                   than with the clock, and save it (44100 Hz,
//                                   16 bits, stereo). The same run gives the
//                                   same file, even with SOTN_FAST
//   SOTN_SOUND_CHUNK=1024           make that sound in pieces of this size, as an
//                                   audio device does, up to 2048
//   SOTN_KEYLOG=a.bin               save every key-on and key-off of the sound
//                                   chip, with the registers of the voice,
//                                   and every effect that the game asks for
//   SOTN_MUSICLOG=a.txt             a line every time that the music changes:
//                                   frame, game state, engine step, stage, room
//                                   left and top, song wanted, song playing,
//                                   sequence playing, volume
//   SOTN_SPURAM=a.bin               save the memory of the sound chip and its
//                                   registers at the end of the test
//   SOTN_MIX=100:0                  volume of the sound chip and of the CD, in
//                                   percent, to record one without the other.
//                                   A third number is for speech, which comes
//                                   from the CD too
//   SOTN_TOUR=a.txt                 visit a list of spots, one per line as
//                                   "stage left top x y name", staying
//                                   SOTN_TOUR_STAY frames in each and up to
//                                   SOTN_TOUR_PATIENCE more for a cutscene to
//                                   end. Meant to go with the bot, which plays
//                                   in every one
//   SOTN_TOUR_LINGER=1              go on playing in the last spot instead of
//                                   quitting, up to SOTN_EXIT_FRAME
//   SOTN_TOUR_SHOTS=dir:40,110      in every spot of the tour, save in dir the
//                                   frames that come that long after arriving
//   SOTN_TOUR_KEYS=20-90:2000       in every spot of the tour, hold those
//                                   buttons (hex) that long after arriving.
//                                   The rooms and stages that leads to are
//                                   printed. The bot plays in the other frames
//   SOTN_SEEN=a.txt                 write down every entity that comes to life,
//                                   once per room, as "stage left top slot id
//                                   params x y frame"; slot is 0 for the ones
//                                   the room's own list did not create
//   SOTN_FATES=a.txt                write down every hit that an entity lands on
//                                   the player and every enemy that dies, as
//                                   "hit|dead stage left top id params enemy
//                                   frame"
//   SOTN_SERVANT_LOG=a.csv          every frame, what the familiar is doing and
//                                   how much of its mesh is on the screen
//   SOTN_SERVANT_LEVEL=70           level of every familiar, at least. 9:98 also
//                                   leaves them with that experience
//   SOTN_ENTITY_LOG=a.csv:40,41     what the entities with those ids (hex) are
//                                   doing: a line every time a step changes
//   SOTN_ENTITY_HP=2500:16:600      at that frame leave the entities with that
//                                   id (hex) with that much health
//   SOTN_HURT=300:203:20            at that frame hit the player with that kind
//                                   and element (hex) and that much damage
//   SOTN_BOT_MENUS=0                the bot does not open the menu nor the map
//   SOTN_BOT_HP=100                 the bot keeps the health there, not full
//   SOTN_COMPARE=dir:every          see compare.c
//   SOTN_TIMES, SOTN_STATE          see metrics.c
//   SOTN_WIDE=1                     same as --wide, for scripts that can not pass it
//   SOTN_WIDE_AUDIT=1               log what the wide screen gives away, see wide.c
//   SOTN_WIDE_AT=300:1,600:0        at those frames turn the wide screen on (1)
//                                   or off (0), as F2 does
//   SOTN_HASH=20                    every that many frames, log a number made out
//                                   of all entities: same numbers, same game
//   SOTN_SUMS=a.txt                 write down a checksum of the picture of every
//                                   frame, to find where two runs differ
//   SOTN_HP=900:1                   leave the player with that many hit points at
//                                   that frame, to see the game over
//   SOTN_MOVES=file                 see testmoves.c
//   SOTN_THINGS=file                see testthings.c
//   SOTN_SCENE=dir:900 or dir:+110  see scene.c
//   SOTN_TRACE=dir                  see trace.c
//   SOTN_CHECK=1                    log entities and primitives with a priority
//                                   past the end of the ordering table, which
//                                   overwrite the drawing buffer
//   SOTN_SCRIPT=file                go through menus, see testscript.c
//   SOTN_VIEW3D=0                   see view3d.c
//   SOTN_FAST=1                     run without the frame limiter, and print
//                                   where it was if it crashes
//   SOTN_FIGHT=file                 play a story, see fights.c
//   SOTN_FRAME_TIME=a.csv           a line every frame: frame, milliseconds it
//                                   took, game state, engine step, stage, room
//                                   left and top, camera and player
//   SOTN_ART_TOGGLE=300,360         press F3 (new art of the rooms) at those
//                                   frames
//   SOTN_SPRITES_TOGGLE=300,360     the same for F10 (new characters)
//   SOTN_WATCHED=1                  every scene counts as watched before, so
//                                   Start skips it the first time it plays
//   SOTN_SKIP_AT=200                press Start that many frames after a scene
//                                   takes the control. Either of the two keys
//                                   logs when a scene begins and ends
//   SOTN_BOT=1                      play by itself: chase the closest enemy,
//                                   attack, jump, dash. The value is the seed.
//                                   -1 only walks to the middle of the room and
//                                   confirms, to go through a save room.
//   SOTN_BOT_ITEMS=0-42             with the bot: wield every hand item in that
//                                   range, on both hands
//   SOTN_BOT_ROD=1                  with SOTN_BOT_ITEMS: Shield Rod on the left,
//                                   the item on the right, both buttons at once
#include <SDL3/SDL.h>
#include <game.h>
#include <items.h>
#include <psyz/audio.h>
#include <psyz/input.h>
#include <psyz/spu.h>
#include <psyz/video.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32)
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#endif
#include "pc.h"
#include "roomart.h"
#include "spriteart.h"
#include "view3d.h"

#ifndef __has_feature
#define __has_feature(x) 0
#endif
#include "../dra/dra.h"
#include "../dra/dra_bss.h"

bool LoadWeaponPrg(s32 equipIndex);
void InitWeapon(s32 itemSlot);
void CheckWeaponCombo(void);
void PlaySfx(s16 sfxId);
extern Lba g_StagesLba[];
#ifdef USE_PLAYER_MARIA
void func_psp_090E4C68(void);
#endif

static int frame;
static int exitFrame = -1;
static char tourSpot[160]; // where the tour is, once it got there
static int tourSince = -1; // frames since getting there, kept while it loads
static int tourNow;        // the same, or -1 in the frames that it loads
static const char* shots;
static unsigned botSeed;
static bool botSaves;
static int botItem = -1, botLastItem;
static bool botRod;
static bool botNoMenus;

static void PutLe32(unsigned char* dst, unsigned v) {
    dst[0] = v;
    dst[1] = v >> 8;
    dst[2] = v >> 16;
    dst[3] = v >> 24;
}

static void SaveBmp(const char* path) {
    unsigned char header[54] = {'B', 'M'};
    unsigned char* pixels;
    unsigned char* row;
    FILE* f;
    int w, h, x, y, stride;

    pixels = Psyz_VideoAllocCapturedFrame(&w, &h);
    if (!pixels) {
        WARNF("no frame to capture for '%s'", path);
        return;
    }
    stride = (w * 3 + 3) & ~3;
    row = calloc(1, stride);
    f = fopen(path, "wb");
    if (f && row) {
        PutLe32(header + 2, sizeof(header) + stride * h);
        PutLe32(header + 10, sizeof(header));
        PutLe32(header + 14, 40);
        PutLe32(header + 18, w);
        PutLe32(header + 22, h);
        header[26] = 1;
        header[28] = 24;
        fwrite(header, sizeof(header), 1, f);
        for (y = h - 1; y >= 0; y--) {
            for (x = 0; x < w; x++) {
                row[x * 3] = pixels[(y * w + x) * 3 + 2];
                row[x * 3 + 1] = pixels[(y * w + x) * 3 + 1];
                row[x * 3 + 2] = pixels[(y * w + x) * 3];
            }
            fwrite(row, stride, 1, f);
        }
    }
    if (f) {
        fclose(f);
    }
    free(row);
    free(pixels);
}

#ifdef PSYZ_SHADOW_1X
void SavePng(const char* path, const u8* rgb, int w, int h);
#endif
void Compare_OnFrame(int frame);
void TestScript_OnFrame(void);
void Compare_Spot(const char* next);
void Metrics_OnFrame(int frame, int spot);
void TestMoves_OnFrame(int frame);
void TestThings_OnFrame(int frame);
void Scene_OnFrame(int now, const char* spot, int since);
void Trace_OnFrame(void);
bool Fights_OnFrame(int frame);

void TestMode_SaveShot(const char* pathWithoutExtension) {
    char path[700];

#ifdef PSYZ_SHADOW_1X
    int w, h;
    unsigned char* pixels = Psyz_VideoAllocCapturedFrame(&w, &h);

    snprintf(path, sizeof(path), "%s.png", pathWithoutExtension);
    if (pixels) {
        SavePng(path, pixels, w, h);
    }
    free(pixels);
#else
    snprintf(path, sizeof(path), "%s.bmp", pathWithoutExtension);
    SaveBmp(path);
#endif
}

static void VramDump(void) {
    static u16 vram[1024 * 512];
    const char* s = getenv("SOTN_VRAM");
    RECT rect = {0, 0, 1024, 512};
    char path[512];
    FILE* f;
    int at;

    if (!s || sscanf(s, "%d:%511s", &at, path) != 2 || at != frame) {
        return;
    }
    StoreImage(&rect, (u_long*)vram);
    DrawSync(0);
    f = fopen(path, "wb");
    if (f) {
        fwrite(vram, sizeof(vram), 1, f);
        fclose(f);
    }
}

static unsigned BotRand(void) {
    // own generator, so that the game's random sequence stays untouched
    botSeed = botSeed * 1103515245 + 12345;
    return botSeed >> 16;
}

void TestMode_Press(u16 buttons) {
    char pad[4] = {0, 0x41, 0, 0}; // digital pad

    pad[2] = ~(buttons >> 8);
    pad[3] = ~buttons;
    Psyz_PadsSet(0, pad, sizeof(pad));
}

static FILE* keyLog;
static FILE* soundFile;
static u32 soundLen;
static void LogKey(int voice, int isOn, unsigned ticks, int env) {
    u32 data[8];

    data[0] = soundFile ? soundLen : ticks;
    data[1] = voice | isOn << 8;
    data[2] = Psyz_SpuRead(voice * 16 + 6) << 2; // in 16-bit words
    data[3] = Psyz_SpuRead(voice * 16 + 4);
    data[4] = Psyz_SpuRead(voice * 16);
    data[5] = Psyz_SpuRead(voice * 16 + 2);
    data[6] = Psyz_SpuRead(voice * 16 + 8) | Psyz_SpuRead(voice * 16 + 10) << 16;
    data[7] = env;
    fwrite(data, sizeof(data), 1, keyLog);
}

// "frame checksum spot", for every frame
static void LogSums(void) {
    static FILE* f;
    const char* path = getenv("SOTN_SUMS");
    unsigned char* pixels;
    unsigned long long sum = 14695981039346656037ull, word;
    int w, h, i;

    if (!path || (!f && !(f = fopen(path, "w")))) {
        return;
    }
    pixels = Psyz_VideoAllocCapturedFrame(&w, &h);
    for (i = 0; pixels && i + 8 <= w * h * 3; i += 8) {
        memcpy(&word, pixels + i, 8);
        sum = (sum ^ word) * 1099511628211ull;
    }
    free(pixels);
    fprintf(f, "%d %016llx %s\n", frame, sum, tourSpot);
    fflush(f);
}

// memory and registers of the sound chip when the test ends
static void SaveSoundChip(void) {
    const char* path = getenv("SOTN_SPURAM");
    FILE* f = path ? fopen(path, "wb") : NULL;
    u16 value;
    int i;

    if (!f) {
        return;
    }
    fwrite(Psyz_SpuGetRam(), PSYZ_SPU_RAM_SIZE, 1, f);
    for (i = 0; i < 0x200; i += 2) {
        value = Psyz_SpuRead(i);
        fwrite(&value, sizeof(value), 1, f);
    }
    fclose(f);
}

static void LogSfx(int id) {
    u32 data[8] = {soundLen, 0xFFFF, id, frame};

    if (keyLog) {
        fwrite(data, sizeof(data), 1, keyLog);
    }
}

// the effects asked for in the last frame, about to be handled by the game
static void LogRequests(void) {
    SfxRingBufferItem* item;
    s16 pos;
    u32 data[8] = {soundLen, 0xFFFE};

    if (!keyLog) {
        return;
    }
    for (pos = g_SfxRingBufferReadPos; pos != g_sfxRingBufferWritePos;
         pos = (pos + 1) % MAX_SND_COUNT) {
        item = &g_SfxRingBuffer[pos];
        data[2] = item->sndId;
        data[3] = frame;
        data[4] = (u16)item->sndVol;
        data[5] = (u16)item->sndPan;
        fwrite(data, sizeof(data), 1, keyLog);
    }
}

// Which song the game wants, which one is playing and how loud, whenever it
// changes
static void LogMusic(void) {
    static FILE* f;
    static bool started;
    static int last[9];
    int now[9] = {g_GameState,      g_GameEngineStep, g_StageId,
                  g_Tilemap.left,   g_Tilemap.top,    currentMusicId,
                  g_PlayingXaBgmId, g_SeqPlayingId,   g_CdVolume};

    if (!started) {
        started = true;
        if (getenv("SOTN_MUSICLOG")) {
            f = fopen(getenv("SOTN_MUSICLOG"), "w");
        }
    }
    if (!f || !memcmp(last, now, sizeof(now))) {
        return;
    }
    memcpy(last, now, sizeof(now));
    fprintf(f, "%d %d %d %X %d %d %X %X %X %d\n", frame, now[0], now[1], now[2],
            now[3], now[4], now[5], now[6], now[7], now[8]);
    fflush(f);
}

// How long every frame takes, to see if something makes the game stop
static void LogFrameTime(void) {
    static FILE* f;
    static bool started;
    static Uint64 last;
    const Uint64 now = SDL_GetPerformanceCounter();

    if (!started) {
        started = true;
        if (getenv("SOTN_FRAME_TIME")) {
            f = fopen(getenv("SOTN_FRAME_TIME"), "w");
        }
    }
    if (f && last) {
        fprintf(f, "%d %.3f %d %d %X %d %d %d %d\n", frame,
                (now - last) * 1000.0 / SDL_GetPerformanceFrequency(),
                g_GameState, g_GameEngineStep, g_StageId, g_Tilemap.left,
                g_Tilemap.top, g_Tilemap.scrollX.i.hi, PLAYER.posX.i.hi);
        fflush(f);
    }
    last = now;
}

static void ToggleTestArt(const char* s, void (*toggle)(void)) {
    int at, len;

    while (s && sscanf(s, "%d%n", &at, &len) == 1) {
        if (at == frame) {
            toggle();
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}

static void MakeSound(void) {
    static int rest;
    static bool started;
    static int chunk, lastVBlank;
    short samples[2048 * 2];
    int count, vblanks;

    if (!started) {
        started = true;
        if (getenv("SOTN_KEYLOG")) {
            keyLog = fopen(getenv("SOTN_KEYLOG"), "wb");
            Psyz_SpuSetKeyCB(keyLog ? LogKey : NULL);
        }
        if (getenv("SOTN_SOUND")) {
            soundFile = fopen(getenv("SOTN_SOUND"), "wb");
        }
    }
    LogRequests();
    if (!soundFile || !g_SoundInitialized) {
        return;
    }
    Psyz_AudioPause(); // the audio device takes no part
    if (!chunk) {
        chunk = getenv("SOTN_SOUND_CHUNK") ? atoi(getenv("SOTN_SOUND_CHUNK"))
                                           : -1;
    }
    // some scenes run at half the speed, two vertical blanks per frame
    vblanks = VSync(-1) - lastVBlank;
    lastVBlank += vblanks;
    vblanks = CLAMP(vblanks, 1, 4);
    rest += PSYZ_SPU_SAMPLE_RATE * 100 * vblanks;
    do {
        count = MIN(rest / 5994, 2048);
        if (chunk > 0) {
            count = count / chunk * chunk;
        }
        rest -= count * 5994;
        Psyz_SpuPullSamples(samples, count);
        fwrite(samples, 4, count, soundFile);
        soundLen += count;
    } while (chunk <= 0 && rest >= 5994);
}

static void SetTestMix(void) {
    const char* s = getenv("SOTN_MIX");
    int voice, cd, speech;
    int count = s ? sscanf(s, "%d:%d:%d", &voice, &cd, &speech) : 0;

    if (count == 3 && g_PlayingXaBgmId >= JP_VO_NARRATOR_KATSUTE - 0x300) {
        cd = speech;
    }
    if (count >= 2) {
        Psyz_SpuSetMixGains(voice, cd);
    }
}

static bool HoldTestKeys(void) {
    const char* s = getenv("SOTN_KEYS");
    int from, to, buttons, len, now = frame;
    bool held = false;

    if (getenv("SOTN_TOUR_KEYS")) {
        s = getenv("SOTN_TOUR_KEYS");
        now = tourSince;
    }
    if (!s) {
        return false;
    }
    while (sscanf(s, "%d-%d:%x%n", &from, &to, &buttons, &len) == 3) {
        if (now >= from && now <= to) {
            TestMode_Press(buttons);
            held = true;
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
    if (!held && !botSeed) {
        TestMode_Press(0);
    }
    return held;
}

// Enemies seen, killed and rooms crossed, so that a run tells how much of the
// game it went through instead of just "it did not crash"
static int botKills, botRooms, botStages, botPeakHp, botMenus;
static int menuFrames, botItemFrames;

static void BotFrame(void) {
    static s16 prevHp[TOTAL_ENTITY_COUNT];
    static u16 prevId[TOTAL_ENTITY_COUNT];
    static u16 held;
    static int heldFor, wander, prevStage = -1, prevLeft, prevTop;
    static u16 wanderDir = PAD_RIGHT;
    Entity* target = NULL;
    Entity* e;
    int i, dist, best = 0x7FFF;
    unsigned r;
    u16 buttons;
    char spot[16];

    if (g_GameState != Game_Play) {
        // title, menus and movies: start and confirm, one tap at a time
        buttons = 0;
        if (frame % 60 < 4) {
            buttons = PAD_START;
        } else if (frame % 60 >= 30 && frame % 60 < 34) {
            buttons = PAD_CROSS;
        }
        TestMode_Press(buttons);
        return;
    }
    if (botSaves) { // BotSave
        if (!g_PauseAllowed) { // the save dialog is open
            TestMode_Press(frame % 40 < 4 ? PAD_CROSS : 0);
        } else {
            TestMode_Press(PLAYER.posX.i.hi < 0x78   ? PAD_RIGHT
                     : PLAYER.posX.i.hi > 0x88 ? PAD_LEFT
                                               : PAD_UP);
        }
        return;
    }
    if (g_GameEngineStep == Engine_Menu || g_GameEngineStep == Engine_Map) {
        // browse and equip at random, then leave
        static const u16 keys[] = {PAD_DOWN,  PAD_UP,    PAD_CROSS, PAD_CROSS,
                                   PAD_RIGHT, PAD_DOWN,  PAD_LEFT,  PAD_DOWN,
                                   PAD_CROSS, PAD_TRIANGLE};
        static int menuKey;

        if (++menuFrames % 8 == 0) {
            menuKey = keys[BotRand() % LEN(keys)];
            if (menuFrames > 400) {
                menuKey = menuFrames % 16 ? PAD_TRIANGLE : PAD_START;
                // the menu does not close with an action left without button
                for (i = 0; i < BUTTON_COUNT; i++) {
                    g_Settings.buttonConfig[i] = i;
                }
            }
            if (g_GameEngineStep == Engine_Map) {
                menuKey = menuFrames % 48 ? 0 : PAD_SELECT;
            }
        }
        TestMode_Press(menuFrames % 8 < 4 ? menuKey : 0);
        botMenus += menuFrames == 1;
        return;
    }
    menuFrames = 0;
    botItemFrames++;
    if (botItem >= 0 && botItem <= botLastItem && botItemFrames % 110 == 0) {
        INFOF("bot: wielding item %d", botItem);
        snprintf(spot, sizeof(spot), "item_%d", botItem);
        Compare_Spot(spot);
        g_Status.equipHandCount[botItem] = 50; // some items are consumed
        g_Status.equipment[LEFT_HAND_SLOT] =
            botRod ? ITEM_SHIELD_ROD : botItem;
        g_Status.equipment[RIGHT_HAND_SLOT] = botItem;
        LoadWeaponPrg(LEFT_HAND_SLOT);
        InitWeapon(LEFT_HAND_SLOT);
        LoadWeaponPrg(RIGHT_HAND_SLOT);
        InitWeapon(RIGHT_HAND_SLOT);
        CheckWeaponCombo();
        botItem++;
    }
    g_Status.hp = getenv("SOTN_BOT_HP") ? atoi(getenv("SOTN_BOT_HP"))
                                          : g_Status.hpMax;
    g_Status.mp = g_Status.mpMax;
    if (g_PlayableCharacter == PLAYER_MARIA) {
        // her four animals and the doll, taking turns on both slots
        g_Status.hearts = g_Status.heartsMax = 99;
        if (frame % 250 == 0) {
            g_Status.subWeapon = frame / 250 % 5;
            g_Status.D_80097C40 = (frame / 250 + 2) % 5;
#ifdef USE_PLAYER_MARIA
            func_psp_090E4C68(); // refresh the icons
#endif
        }
    }
    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        if (prevId[i] && prevHp[i] > 0 && e->enemyId && e->hitPoints <= 0) {
            botKills++;
        }
        prevId[i] = e->enemyId;
        prevHp[i] = e->hitPoints;
        if (!e->entityId || !e->enemyId || e->hitPoints <= 0 ||
            e->hitPoints == 0x7FFF) {
            continue;
        }
        if (e->hitPoints > botPeakHp) {
            botPeakHp = e->hitPoints;
        }
        dist = abs(e->posX.i.hi - PLAYER.posX.i.hi);
        if (dist < best) {
            best = dist;
            target = e;
        }
    }
    if (g_StageId != prevStage) {
        prevStage = g_StageId;
        botStages++;
        INFOF("bot: stage %X at frame %d", g_StageId, frame);
    }
    if (g_Tilemap.left != prevLeft || g_Tilemap.top != prevTop) {
        prevLeft = g_Tilemap.left;
        prevTop = g_Tilemap.top;
        botRooms++;
    }
    if (--heldFor <= 0) {
        r = BotRand();
        heldFor = 6 + r % 20;
        held = 0;
        if (target) {
            if (best > 40) {
                held |= target->posX.i.hi > PLAYER.posX.i.hi ? PAD_RIGHT
                                                             : PAD_LEFT;
            }
        } else {
            if (--wander <= 0) {
                wander = 20 + BotRand() % 30;
                wanderDir = BotRand() % 3 ? wanderDir : wanderDir ^
                                                (PAD_RIGHT | PAD_LEFT);
            }
            held |= wanderDir;
        }
        switch (BotRand() % 8) {
        case 0:
        case 1:
            held |= PAD_CROSS;
            break;
        case 2:
            held |= PAD_UP | PAD_SQUARE;
            break;
        case 3:
            held |= PAD_DOWN;
            break;
        case 4:
            held |= PAD_TRIANGLE;
            break;
        }
    }
    buttons = held;
    if (botItem >= 0 || botNoMenus) {
        // no menus: they would change what is being tested
    } else if (frame % 900 >= 896) {
        buttons = PAD_START;
    } else if (frame % 900 >= 446 && frame % 900 < 450) {
        buttons = PAD_SELECT;
    }
    if (botRod) {
        // the shield spells only come out from a standstill
        buttons = botItemFrames >= 130 && botItemFrames % 450 >= 130 &&
                          botItemFrames % 450 < 134
                      ? PAD_SQUARE | PAD_CIRCLE
                      : 0;
    } else if (frame % 10 < 3) {
        buttons |= PAD_SQUARE; // tap, so that every press is a new attack
    } else if (botItem >= 0 && frame % 10 >= 5 && frame % 10 < 8) {
        buttons |= PAD_CIRCLE;
    }
    TestMode_Press(buttons);
}

#if !defined(_WIN32)
static void PrintCrash(int sig, siginfo_t* info, void* context) {
    void* frames[24];
    int n = backtrace(frames, LEN(frames));

    fprintf(stderr, "crash: signal %d at %p, frame %d\n", sig, info->si_addr,
            frame);
    backtrace_symbols_fd(frames, n, STDERR_FILENO);
    signal(sig, SIG_DFL);
    raise(sig);
}
#endif

void TestMode_Init(void) {
    const char* env;

#ifdef _WIN32
    Win_ReportCrashes(&frame); // there, nothing else tells where it was
#endif
    shots = getenv("SOTN_SHOTS");
    env = getenv("SOTN_EXIT_FRAME");
    if (env) {
        exitFrame = atoi(env);
    }
    env = getenv("SOTN_BOT");
    if (env) {
        botSeed = atoi(env);
        botSaves = atoi(env) < 0;
        if (!botSeed) {
            botSeed = 1;
        }
    }
    botRod = getenv("SOTN_BOT_ROD") != NULL;
    env = getenv("SOTN_BOT_MENUS");
    botNoMenus = env && !atoi(env);
    env = getenv("SOTN_BOT_ITEMS");
    if (env) {
        sscanf(env, "%d-%d", &botItem, &botLastItem);
    }
    if (getenv("SOTN_FAST")) {
        Psyz_VideoSetVsyncMode(PSYZ_VSYNC_LIMITLESS);
#if !defined(_WIN32) && !__has_feature(address_sanitizer)
        struct sigaction action = {0};
        action.sa_sigaction = PrintCrash;
        action.sa_flags = SA_SIGINFO;
        sigaction(SIGSEGV, &action, NULL);
        sigaction(SIGBUS, &action, NULL);
#endif
    }
}

extern PfnEntityUpdate* PfnEntityUpdates;

static void SpawnTestEntity(void) {
    static int at = -1, id, params, dx, dy, every;
    const char* env;
    Entity* e;

    if (at < 0) {
        at = 0;
        env = getenv("SOTN_ENTITY");
        if (env) {
            sscanf(env, "%d:%x:%x:%d:%d:%d", &at, &id, &params, &dx, &dy,
                   &every);
        }
    }
    if (!at || frame < at || (every ? (frame - at) % every : frame != at)) {
        return;
    }
    e = &g_Entities[STAGE_ENTITY_START + 32];
    DestroyEntity(e);
    e->entityId = id;
    e->pfnUpdate = PfnEntityUpdates[id - 1];
    e->params = params;
    e->posX = PLAYER.posX;
    e->posY = PLAYER.posY;
    e->posX.i.hi += dx;
    e->posY.i.hi += dy;
    INFOF("test: entity %X created", id);
}

static void LogFates(void) {
    static FILE* f;
    static u16 ids[TOTAL_ENTITY_COUNT];
    static u16 enemies[TOTAL_ENTITY_COUNT];
    static bool alive[TOTAL_ENTITY_COUNT];
    static int kills;
    const char* path = getenv("SOTN_FATES");
    const char* what;
    Entity* e;
    bool isAlive, killed = g_Status.killCount > kills;
    int i;

    if (!path || g_GameState != Game_Play || g_GameStep != Play_Default) {
        return;
    }
    if (!f && !(f = fopen(path, "a"))) {
        return;
    }
    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        isAlive = e->entityId && e->enemyId && e->hitPoints > 0 &&
                  !(e->flags & FLAG_DEAD);
        what = NULL;
        if (alive[i] && (e->entityId == ids[i] ? !isAlive : killed)) {
            what = "dead"; // some leave in the very frame of the hit
        } else if (e->entityId && PLAYER.unkB8 == e) {
            what = "hit";
        }
        if (what) {
            fprintf(f, "%s %X %d %d %X %X %d %d\n", what, g_StageId,
                    g_Tilemap.left, g_Tilemap.top,
                    *what == 'd' ? ids[i] : e->entityId, e->params,
                    *what == 'd' ? enemies[i] : e->enemyId, frame);
            fflush(f);
        }
        alive[i] = isAlive;
        ids[i] = e->entityId;
        enemies[i] = e->enemyId;
    }
    kills = g_Status.killCount;
    PLAYER.unkB8 = NULL; // to notice the next hit
}

static void LogSeenEntities(void) {
    static FILE* f;
    static u32 known[TOTAL_ENTITY_COUNT];
    static int left, top;
    const char* path = getenv("SOTN_SEEN");
    Entity* e;
    u32 what;
    int i;

    if (!path || g_GameState != Game_Play || g_GameStep != Play_Default) {
        return;
    }
    if (!f && !(f = fopen(path, "a"))) {
        return;
    }
    if (left != g_Tilemap.left || top != g_Tilemap.top) {
        left = g_Tilemap.left;
        top = g_Tilemap.top;
        memset(known, 0, sizeof(known));
    }
    for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        what = e->entityId ? e->entityRoomIndex << 16 | e->entityId : 0;
        if (what && what != known[i]) {
            fprintf(f, "%X %d %d %d %X %X %d %d %d\n", g_StageId, left, top,
                    e->entityRoomIndex, e->entityId, e->params,
                    e->posX.i.hi + g_Tilemap.scrollX.i.hi,
                    e->posY.i.hi + g_Tilemap.scrollY.i.hi, frame);
            fflush(f);
        }
        known[i] = what;
    }
}

static void StartTestEnding(void) {
    const char* s = getenv("SOTN_ENDING");
    int at, variant;

    if (s && sscanf(s, "%d:%d", &at, &variant) == 2 && at == frame) {
        g_EndingVariant = variant;
        g_GameState = Game_Ending;
        g_GameStep = 0;
    }
}

static void SetTestSubweapons(void) {
    const char* s = getenv("SOTN_SUBWPN");
    int at, first, second, hearts;

    if (getenv("SOTN_CLEARED") && g_GameState == Game_MainMenu &&
        g_GameClearFlag == SAVE_FLAG_NORMAL) {
        g_GameClearFlag = SAVE_FLAG_CLEAR;
    }
    if (s && sscanf(s, "%d:%d:%d:%d", &at, &first, &second, &hearts) == 4 &&
        at == frame) {
        g_Status.subWeapon = first;
        g_Status.D_80097C40 = second; // only Maria has a second one
        g_Status.hearts = g_Status.heartsMax = hearts;
#ifdef USE_PLAYER_MARIA
        func_psp_090E4C68(); // refresh the icons
#endif
    }
}

static void RemoveTestEnemies(void) {
    Entity* e;

    if (!getenv("SOTN_NO_ENEMIES")) {
        return;
    }
    for (e = &g_Entities[STAGE_ENTITY_START];
         e < &g_Entities[TOTAL_ENTITY_COUNT]; e++) {
        // the scenery has a number too, and 0x7FFF hit points
        if (e->entityId && e->enemyId && e->attack &&
            e->hitPoints != 0x7FFF) {
            DestroyEntity(e);
        }
    }
}

// what the game itself does to an enemy that runs out of hit points
static void KillTestEnemies(void) {
    const char* s = getenv("SOTN_KILL");
    Entity* e;

    if (!s || atoi(s) != frame) {
        return;
    }
    for (e = &g_Entities[STAGE_ENTITY_START]; e < &g_Entities[TOTAL_ENTITY_COUNT];
         e++) {
        if (e->entityId && e->enemyId && e->hitPoints > 0) {
            e->hitPoints = 0;
            e->hitParams = 1;
            e->flags |= FLAG_DEAD;
        }
    }
}

static void PlayTestSfx(void) {
    static const char* s;
    static bool started;
    char* end;
    int at, id;

    if (!started) {
        started = true;
        s = getenv("SOTN_SFX");
    }
    // the list is in the order of the frames, and can be a long one
    while (s && *s) {
        at = strtol(s, &end, 10);
        if (*end != ':' || at > frame) {
            return;
        }
        id = strtol(end + 1, &end, 16);
        if (at == frame) {
            PlaySfx(id);
            LogSfx(id);
        }
        s = *end == ',' ? end + 1 : NULL;
    }
}

#ifdef PSYZ_SHADOW_1X
unsigned char* Psyz_VideoAllocShadowFrame(int* w, int* h);
#endif

// How many pixels of the 1x picture, inside a box, have a color of the palette
// that the familiar uploads. That says if what the game asked for was drawn
static int ServantPixels(int x0, int y0, int x1, int y1) {
#ifdef PSYZ_SHADOW_1X
    unsigned char* img;
    int w, h, x, y, i, r, g, b, n = 0;
    u16 c;

    img = Psyz_VideoAllocShadowFrame(&w, &h);
    if (!img) {
        return -1;
    }
    for (y = MAX(y0, 0); y <= y1 && y < h; y++) {
        for (x = MAX(x0, 0); x <= x1 && x < w; x++) {
            r = img[(y * w + x) * 3] >> 3;
            g = img[(y * w + x) * 3 + 1] >> 3;
            b = img[(y * w + x) * 3 + 2] >> 3;
            for (i = 1; i < 16; i++) {
                c = g_Clut[1][CLUT_INDEX_SERVANT + i];
                if ((c & 0x1F) == r && ((c >> 5) & 0x1F) == g &&
                    ((c >> 10) & 0x1F) == b) {
                    n++;
                    break;
                }
            }
        }
    }
    free(img);
    return n;
#else
    return -1;
#endif
}

// Familiars live in the slots 4 to 7. The sword is a mesh of up to 96 triangles
static void ServantLog(void) {
    static FILE* f;
    static int box[4]; // of the frame before, the one in the picture
    const char* path = getenv("SOTN_SERVANT_LOG");
    const char* level = getenv("SOTN_SERVANT_LEVEL");
    Entity* e = &g_Entities[4];
    Primitive* prim;
    int count = 0, area = 0, x0 = 999, x1 = -999, y0 = 999, y1 = -999;
    int near = -999, far = 999;

    if (level && g_Status.hpMax > 0) {
        for (count = 0; count < NUM_FAMILIARS; count++) {
            if (g_Status.statsFamiliars[count].level < atoi(level)) {
                g_Status.statsFamiliars[count].level = atoi(level);
                g_Status.statsFamiliars[count].exp =
                    (atoi(level) - 1) * 100 +
                    (strchr(level, ':') ? atoi(strchr(level, ':') + 1) : 0);
            }
        }
        count = 0;
    }
    if (!path || g_GameState != Game_Play) {
        return;
    }
    if (!f) {
        f = fopen(path, "w");
        if (!f) {
            return;
        }
        fprintf(f, "frame,stage,left,top,engine,servant,id,step,x,y,flags,anim,"
                   "prims,area,x0,y0,x1,y1,far,near,gt4,id5,id6,id7,level,pixels,fade\n");
    }
    if (e->entityId && (e->flags & FLAG_HAS_PRIMS) && e->primIndex >= 0) {
        for (prim = &g_PrimBuf[e->primIndex]; prim; prim = prim->next) {
            if (prim->drawMode & DRAW_HIDE) {
                continue;
            }
            count++;
            area += abs((prim->x1 - prim->x0) * (prim->y2 - prim->y0) -
                        (prim->x2 - prim->x0) * (prim->y1 - prim->y0));
            x0 = MIN(x0, MIN(prim->x0, MIN(prim->x1, prim->x2)));
            x1 = MAX(x1, MAX(prim->x0, MAX(prim->x1, prim->x2)));
            y0 = MIN(y0, MIN(prim->y0, MIN(prim->y1, prim->y2)));
            y1 = MAX(y1, MAX(prim->y0, MAX(prim->y1, prim->y2)));
            far = MIN(far, prim->priority);
            near = MAX(near, prim->priority);
        }
    }
    fprintf(f, "%d,%X,%d,%d,%d,%d,%X,%d,%d,%d,%X,%X,%d,%d,%d,%d,%d,%d,%d,%d,%d,"
               "%X,%X,%X,%d,%d,%d\n",
            frame, g_StageId, g_Tilemap.left, g_Tilemap.top, g_GameEngineStep,
            g_Servant, e->entityId, e->step, e->posX.i.hi, e->posY.i.hi,
            e->flags, e->animCurFrame, count, area / 2, x0, y0, x1, y1, far,
            near, g_GpuUsage.gt4, g_Entities[5].entityId,
            g_Entities[6].entityId, g_Entities[7].entityId,
            g_Servant ? g_Status.statsFamiliars[g_Servant - 1].level : 0,
            ServantPixels(MIN(x0, box[0]) - 8, MIN(y0, box[1]) - 8,
                          MAX(x1, box[2]) + 8, MAX(y1, box[3]) + 8),
            D_8003C0EC[3]);
    box[0] = x0;
    box[1] = y0;
    box[2] = x1;
    box[3] = y1;
}

static void EntityLog(void) {
    static FILE* f;
    static u32 last[TOTAL_ENTITY_COUNT];
    const char* s = getenv("SOTN_ENTITY_LOG");
    char path[512];
    int len, id, i;
    u32 now;
    Entity* e;

    if (!s || sscanf(s, "%511[^:]:%n", path, &len) != 1) {
        return;
    }
    if (!f) {
        f = fopen(path, "w");
        if (!f) {
            return;
        }
        fprintf(f, "frame,slot,id,params,step,substep,x,y,hp,rotate\n");
    }
    for (s += len; sscanf(s, "%x%n", &id, &len) == 1; s += *s == ',') {
        s += len;
        for (i = STAGE_ENTITY_START; i < TOTAL_ENTITY_COUNT; i++) {
            e = &g_Entities[i];
            now = e->step << 16 | e->step_s | 1u << 31;
            if (e->entityId != id || last[i] == now) {
                continue;
            }
            last[i] = now;
            fprintf(f, "%d,%d,%X,%X,%d,%d,%d,%d,%d,%d\n", frame, i,
                    e->entityId, e->params, e->step, e->step_s, e->posX.i.hi,
                    e->posY.i.hi, e->hitPoints, e->rotate);
        }
    }
}

static void EntityHp(void) {
    const char* s = getenv("SOTN_ENTITY_HP");
    int at, id, hp, len, i;

    while (s && sscanf(s, "%d:%x:%d%n", &at, &id, &hp, &len) == 3) {
        for (i = STAGE_ENTITY_START; at == frame && i < TOTAL_ENTITY_COUNT;
             i++) {
            if (g_Entities[i].entityId == id) {
                g_Entities[i].hitPoints = hp;
            }
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}

static void HurtTest(void) {
    const char* s = getenv("SOTN_HURT");
    int at, params, amount, len;

    while (s && sscanf(s, "%d:%x:%d%n", &at, &params, &amount, &len) == 3) {
        if (at == frame) {
            PLAYER.hitParams = params;
            PLAYER.hitPoints = amount;
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}

static void QuickSaveTest(void) {
    const char* s = getenv("SOTN_QUICK");
    char what;
    int at, len;

    while (s && sscanf(s, "%d:%c%n", &at, &what, &len) == 2) {
        if (at == frame) {
            if (what == 's') {
                QuickSave_RequestSave();
            } else {
                QuickSave_RequestLoad();
            }
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}


static void WideTest(void) {
    const char* s = getenv("SOTN_WIDE_AT");
    int at, on, len;

    while (s && sscanf(s, "%d:%d%n", &at, &on, &len) == 2) {
        if (at == frame) {
            Wide_Set(on != 0);
            printf("wide: %s at frame %d\n", on ? "on" : "off", frame);
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}

static void GoToTest(void) {
    const char* s = getenv("SOTN_GOTO");
    int at, stage, left, top, x, y;

    if (s &&
        sscanf(s, "%d:%x:%d:%d:%d:%d", &at, &stage, &left, &top, &x, &y) == 6 &&
        at == frame) {
        QuickSave_Teleport(stage, left, top, x, y);
    }
}

// photographs of the current spot, since frames after getting there
static void TourShots(const char* spot, int since) {
    const char* s = getenv("SOTN_TOUR_SHOTS");
    char dir[512], path[640];
    int len, at;

    if (!s || sscanf(s, "%511[^:]:%n", dir, &len) != 1) {
        return;
    }
    s += len;
    while (sscanf(s, "%d%n", &at, &len) == 1) {
        if (at == since) {
            snprintf(path, sizeof(path), "%s/%s-%03d", dir, spot, at);
            TestMode_SaveShot(path);
            printf("shot: %s-%03d shift %d\n", spot, at, Wide_Shift());
            if (g_GameEngineStep != Engine_Normal) {
                // a black photograph may be just the way into the menu
                printf("tour: %s-%03d has engine step %d\n", spot, at,
                       g_GameEngineStep);
            }
        }
        s += len;
        if (*s++ != ',') {
            break;
        }
    }
}

static int tourStop;

// tell where walking from the spot led to
static void TourMoves(const char* spot, int since) {
    static int stage, left, top;

    if (since > 1 && (stage != g_StageId || left != g_Tilemap.left ||
                      top != g_Tilemap.top)) {
        printf("tour: %s walked to stage %X room %d,%d after %d frames\n", spot,
               g_StageId, g_Tilemap.left, g_Tilemap.top, since);
        fflush(stdout);
    }
    stage = g_StageId;
    left = g_Tilemap.left;
    top = g_Tilemap.top;
}

static void Tour(void) {
    static FILE* f;
    static char where[160];
    // patience: frames without the game being in control before the spot
    // counts as stuck
    static int next, blocked, stay = 200, patience = 1500, spot;
    char name[64];
    int stage, left, top, x, y, i;
    bool bossDefeated;

    if (!f) {
        if (spot < 0 || !getenv("SOTN_TOUR")) {
            return;
        }
        f = fopen(getenv("SOTN_TOUR"), "r");
        if (getenv("SOTN_TOUR_STAY")) {
            stay = atoi(getenv("SOTN_TOUR_STAY"));
        }
        if (getenv("SOTN_TOUR_PATIENCE")) {
            patience = atoi(getenv("SOTN_TOUR_PATIENCE"));
        }
        next = 60;
        if (!f) {
            spot = -1;
            return;
        }
    }
    if (g_GameState != Game_Play || g_GameStep != Play_Default) {
        if (tourSince < 0 || !getenv("SOTN_TOUR_KEYS")) {
            next = frame + stay; // still loading
        }
        return;
    }
    if (where[0]) {
        strcpy(tourSpot, where);
        tourSince = tourNow = frame - (next - stay);
        TourMoves(where, tourSince);
        TourShots(where, tourSince);
    }
    if (frame < next) {
        return;
    }
    if (g_GameEngineStep != Engine_Normal || g_CutsceneHasControl ||
        g_IsUsingCd) {
        if (++blocked < patience) {
            return;
        }
        printf("tour: STUCK after %d, stage %X room %d,%d engine %d menu %d "
               "cutscene %d\n",
               spot, g_StageId, g_Tilemap.left, g_Tilemap.top, g_GameEngineStep,
               g_MenuStep, g_CutsceneHasControl);
    } else if (blocked > 60) {
        printf("tour: back in control after %d frames\n", blocked);
    }
    blocked = 0;
    if (fscanf(f, "%x %d %d %d %d %63s", &stage, &left, &top, &x, &y, name) !=
        6) {
        if (getenv("SOTN_TOUR_LINGER")) {
            fclose(f);
            f = NULL;
            spot = -1;
            return;
        }
        Compare_Spot("fim");
        printf("tour: finished, %d spots in %d frames\n", spot, frame);
        fflush(NULL);
        _Exit(0);
    }
    tourStop = spot + 1;
    printf("tour: %d stage %X room %d,%d at %d,%d %s frame %d\n", ++spot,
           stage, left, top, x, y, name, frame);
    fflush(stdout);
    snprintf(where, sizeof(where), "%02X_%d_%d_%d_%d_%s", stage, left, top, x,
             y, name);
    Compare_Spot(where);
    next = frame + stay;
    tourSince = -1;
    // A boss that is still alive turns its room into another stage, so the
    // regular stages are visited as they are after the fight, unless the name
    // of the spot starts with "boss"
    bossDefeated = strncmp(g_StagesLba[stage].ovlName, "BO", 2) &&
                   strncmp(g_StagesLba[stage].ovlName, "RBO", 3) &&
                   strncmp(name, "boss", 4);
    for (i = 0; i < NUM_TIMEATTACK_EVENTS; i++) {
        g_Settings.timeAttackRecords[i] = bossDefeated;
    }
    QuickSave_Teleport(stage, left, top, x, y);
}

static void SetTestHp(void) {
    const char* s = getenv("SOTN_HP");
    int at, hp;

    if (s && sscanf(s, "%d:%d", &at, &hp) == 2 && at == frame) {
        g_Status.hp = hp;
    }
}

// the logic of the game, summed up in a number
static void LogHash(void) {
    const char* s = getenv("SOTN_HASH");
    u32 hash = 2166136261u;
    Entity* e;
    int i, j;

    if (!s || atoi(s) <= 0 || frame % atoi(s)) {
        return;
    }
    for (i = 0, e = g_Entities; i < TOTAL_ENTITY_COUNT; i++, e++) {
        s32 values[] = {e->posX.val,   e->posY.val, e->velocityX,
                        e->velocityY,  e->entityId, e->params,
                        e->step,       e->step_s,   e->hitPoints,
                        e->animCurFrame};
        for (j = 0; j < LEN(values); j++) {
            hash = (hash ^ (u32)values[j]) * 16777619u;
        }
    }
    hash = (hash ^ (u32)g_Status.hp) * 16777619u;
    hash = (hash ^ (u32)g_Tilemap.scrollX.val) * 16777619u;
    hash = (hash ^ (u32)g_Tilemap.scrollY.val) * 16777619u;
    printf("hash: %d %08X stage %X room %d,%d\n", frame, hash, g_StageId,
           g_Tilemap.left, g_Tilemap.top);
}

// AddressSanitizer cannot see these: the ordering table is in the middle of
// the drawing buffer
static void CheckPriorities(void) {
    static bool seen[TOTAL_ENTITY_COUNT + 1];
    static int enabled = -1;
    int i, owner;
    Primitive* prim;
    Entity* e;

    if (enabled < 0) {
        enabled = getenv("SOTN_CHECK") != NULL;
    }
    if (!enabled) {
        return;
    }
    for (i = 0; i < TOTAL_ENTITY_COUNT; i++) {
        e = &g_Entities[i];
        if (e->entityId && e->animSet && e->animCurFrame &&
            (u16)e->zPriority >= OTSIZE && !seen[i]) {
            seen[i] = true;
            printf("check: stage %X entity %d id %X z %X\n", g_StageId, i,
                   e->entityId, (u16)e->zPriority);
        }
    }
    for (i = 0; i < MAX_PRIM_ALLOC_COUNT; i++) {
        if (!g_PrimBuf[i].type || (g_PrimBuf[i].drawMode & DRAW_HIDE) ||
            (u16)g_PrimBuf[i].priority < OTSIZE) {
            continue;
        }
        for (owner = 0; owner < TOTAL_ENTITY_COUNT; owner++) {
            e = &g_Entities[owner];
            if (!(e->flags & FLAG_HAS_PRIMS) || e->primIndex < 0) {
                continue;
            }
            for (prim = &g_PrimBuf[e->primIndex];
                 prim && prim != &g_PrimBuf[i]; prim = prim->next) {
            }
            if (prim) {
                break;
            }
        }
        if (!seen[owner]) {
            seen[owner] = true;
            printf("check: stage %X prim %d type %X priority %X of entity %d "
                   "id %X\n",
                   g_StageId, i, g_PrimBuf[i].type,
                   (u16)g_PrimBuf[i].priority, owner,
                   owner < TOTAL_ENTITY_COUNT ? g_Entities[owner].entityId : 0);
        }
    }
}

static void SceneTest(void) {
    static int since = -1;
    const char* at = getenv("SOTN_SKIP_AT");
    bool watched = getenv("SOTN_WATCHED") != NULL;

    if (!at && !watched) {
        return;
    }
    if (watched && g_GameState == Game_Play) {
        g_Settings.D_8003CB04 = -1;
    }
    if (g_GameState != Game_Play || !g_CutsceneHasControl) {
        if (since >= 0) {
            printf("scene: ends at %d after %d frames, song %X\n", frame,
                   frame - since, currentMusicId);
        }
        since = -1;
        return;
    }
    if (since < 0) {
        since = frame;
        printf("scene: begins at %d, stage %X room %d,%d\n", frame, g_StageId,
               g_Tilemap.left, g_Tilemap.top);
    }
    if (at && frame - since == atoi(at)) {
        TestMode_Press(PAD_START);
        printf("scene: Start at %d\n", frame);
    } else if (at && frame - since == atoi(at) + 1) {
        TestMode_Press(0);
    }
}

void TestMode_OnFrame(void) {
    char path[512];
    const char* s;
    int at, len;
    bool held;

    frame++;
    LogFrameTime();
    ToggleTestArt(getenv("SOTN_ART_TOGGLE"), RoomArt_Toggle);
    ToggleTestArt(getenv("SOTN_SPRITES_TOGGLE"), SpriteArt_Toggle);
    Metrics_OnFrame(frame, tourStop);
    LogHash();
    SetTestHp();
    SpawnTestEntity();
    LogSeenEntities();
    LogFates();
    SetTestSubweapons();
    StartTestEnding();
    KillTestEnemies();
    RemoveTestEnemies();
    QuickSaveTest();
    WideTest();
    PlayTestSfx();
    held = HoldTestKeys();
    TestMoves_OnFrame(frame);
    TestThings_OnFrame(frame);
    TestScript_OnFrame();
    SetTestMix();
    GoToTest();
    tourNow = -1;
    HurtTest();
    ServantLog();
    EntityLog();
    EntityHp();
    LogMusic();
    MakeSound();
    Tour();
    Trace_OnFrame();
    Scene_OnFrame(frame, tourSpot, tourNow);
    CheckPriorities();
    View3D_OnFrame(frame);
    Compare_OnFrame(frame);
    VramDump();
    LogSums();
    if (!Fights_OnFrame(frame) && botSeed && !held) {
        BotFrame();
    }
    SceneTest(); // after the bot, or it would let go of Start
    for (s = shots; s && *s; s += len) {
        len = 0;
        if (sscanf(s, "%d:%511[^,]%n", &at, path, &len) != 2 || !len) {
            break;
        }
        if (at == frame) {
            SaveBmp(path);
        }
        if (s[len] == ',') {
            len++;
        }
    }
    if (exitFrame >= 0 && frame >= exitFrame) {
        Compare_Spot("fim");
        SaveSoundChip();
        printf("test: %d frames, stage %X, state %d\n", frame, g_StageId,
               g_GameState);
        if (botSeed) {
            printf("bot: %d kills, %d rooms, %d stages, toughest %d HP, "
                   "%d menus, weapons %d and %d\n",
                   botKills, botRooms, botStages, botPeakHp, botMenus,
                   g_Status.equipment[LEFT_HAND_SLOT],
                   g_Status.equipment[RIGHT_HAND_SLOT]);
        }
        fflush(NULL);
        _Exit(0);
    }
}
