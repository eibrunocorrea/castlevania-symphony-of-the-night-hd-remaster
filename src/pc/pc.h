// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_H
#define PC_H

#define LEN(x) ((s32)(sizeof(x) / sizeof(*(x))))

const char* SaturnStageOverlay(int stageId);

enum CustomStageId {
    STAGE_ID_SATURN_15 = 0x4C,
    STAGE_ID_SATURN_16 = 0x4D,
    STAGE_ID_REVERSE_SATURN_15 = 0x6C,
    STAGE_ID_REVERSE_SATURN_16 = 0x6D,
    STAGE_ID_USER_MOD_FIRST = 0x51,
};

#ifndef PLATFORM_PSYZ
#define PLATFORM_PSYZ
#endif

#include <stdio.h>
#include <types.h>
#include <psyz/log.h>
#include <psyz/types.h>

#define DISP_WIDTH 256
#define DISP_HEIGHT 256

#define VRAM_W 1024
#define VRAM_H 512
#define VRAM_STRIDE 2048

enum TestMode {
    NO_TEST,
    TEST_SNDLIB,
};
struct InitGameParams {
    const char* diskPath;
    enum TestMode testMode;
    int stage;
    const char* stageName;
    bool stageOwnsAssets;
    int player;
    int demo;
    int scale;
    const char* recordPath;
    const char* replayPath;
    const char* spawnPoint;
    bool exitAfterReplay;
    bool replayBoundlessFramerate;
    int servant;  // familiar card to activate at boot, 0 = none
    bool vanilla; // no test loadout, unless --kit asks for it
    bool wide;    // 16:9 picture, see wide.c
};

struct FileOpenRead {
    const char* filename;
    FILE* file;
    size_t length;
    void* param;
};

struct FileAsString {
    const char* filename;
    const char* content;
    size_t length;
    void* param;
};

typedef struct FileUseContent {
    const char* filename;
    void* content;
    size_t length;
    void* param;
} FileLoad;

// Folders of what is made out of its disc, in the one of the game or in the
// one of the build: the four stages, and the ones that have a door to them
#define SATURN_STAGES "saturn_stages"
#define SATURN_ITEMS "saturn_items"
#define SATURN_STITCHES "saturn_stitches/disks/us"
FILE* SaturnFile_Open(const char* name, char* resolved, size_t size);

#ifdef ENABLE_SATURN_STAGES
// Doors to the stages that only the Saturn has. Off by default: the castle is
// then the one of the PS1, file by file. Takes effect in the next stage that
// loads.
extern bool g_SaturnDoors;
// the same, for the stage that is loaded now
extern bool g_SaturnDoorsNow;
void SaturnMap_Open(void);
#endif

extern struct InitGameParams g_GameParams;
bool InitGame(struct InitGameParams* params);
void TestMode_Init(void);
void TestMode_OnFrame(void);
void Wide_Init(void);
bool Wide_IsOn(void);
void Wide_Set(bool on);
int Wide_Shift(void);
void QuickSave_OnFrame(void);
void QuickSave_RequestSave(void);
void QuickSave_RequestLoad(void);
bool QuickSave_IsWaiting(void); // to save
// a scene has the control, and the player cannot do anything until it is over
bool QuickSave_IsTalking(void);
void QuickSave_Teleport(s32 stageId, s32 left, s32 top, s32 x, s32 y);
void QuickSave_OnRoomEntities(s32 layoutId);
void DebugMenu_Notify(const char* message);
void DebugMenu_FilterInput(void);
void DebugMenu_ApplyGear(void);
void MainGame(void);
void ResetGame(void);

// Controller input record/replay (src/pc/replay.c)
void Replay_Init(const struct InitGameParams* params);
void Replay_Reset(void);
void Replay_OnFrame(void);
bool Replay_DidDrift(void);
bool Replay_DemoAborted(void);

const char* DataPath(const char* filename, char* out, size_t size);
#ifdef _WIN32
// src/pc/win.c: what dladdr and the signals do elsewhere
const char* Win_FunctionName(const void* address);
void Win_ReportCrashes(const int* frame);
#endif
bool PcLoadStageChr(const char* path);

bool FileOpenRead(
    bool (*cb)(const struct FileOpenRead*), const char* filename, void* param);
int FileReadToBuf(const char* filename, void* dst, int offset, size_t maxlen);
bool FileAsString(bool (*cb)(const struct FileAsString* file),
                  const char* filename, void* param);
bool FileUseContent(bool (*cb)(const struct FileUseContent* file, void* param),
                    const char* filename, void* param);

typedef struct {
    const void* pcAddr; // equivalent of symbol address on PC
    unsigned psxAddr;   // equivalent of symbol address on PSX
    unsigned size;      // symbol size in bytes
} CutsceneSymbolRange;

void CutscenePcAlloc(const CutsceneSymbolRange* symbols, int count);
u8* CutsceneAddrToPc(u32 psxAddr);

#endif
