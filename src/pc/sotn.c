// SPDX-License-Identifier: AGPL-3.0-or-later
#include "pc.h"
#include "spawn_point.h"
#include "dra.h"
#include "psyz/log.h"
#include "psyz/system.h"
#include "stage.h"
#include "dra_bss.h"
#include "servant.h"
#ifdef _WIN32
#include <io.h>
#define access _access
#define R_OK 4
#else
#include <unistd.h>
#endif
#include <scratchpad.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef HARD_LINK

u8 g_Scratchpad[SP_LEN];

u16 g_RawVram[VRAM_W * VRAM_H];
GameApi g_ApiInit = {0};
u8 g_DemoRecordingBuffer[DEMO_MAX_LEN];
extern bool g_IsQuitRequested;

PfnEntityUpdate* PfnEntityUpdates;
LayoutEntity** g_pStObjLayoutHorizontal;
LayoutEntity** g_pStObjLayoutVertical;

ServantDesc g_ServantDesc;

GfxBank* g_FakeGfxBank = NULL;
GfxBank** g_GfxStageBank[0x40] = {
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
    &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank, &g_FakeGfxBank,
};
extern u_long* D_800A3BB8[];

FactoryBlueprint g_FactoryBlueprints[0xC0] = {0};
u8 g_BmpCastleMap[0x20000];
u8 g_DemoRecordingBuffer[DEMO_MAX_LEN];

extern u16 g_PalEquipIcon[320 * 16];

// list of exposed API
void FreePrimitives(s32 index);
s16 AllocPrimitives(u8 primType, s32 count);
void ShakeCamera(cameraShakeTypes);
void SetSpeedX(s32 speed);
Entity* GetFreeEntity(s16 start, s16 end);
void GetEquipProperties(s32 handId, Equipment* res, s32 equipId);
s32 func_800EA5E4(u32);
void LoadGfxAsync(s32 gfxId);
void PlaySfx(s16 sfxId);
void func_800EA538(s32 arg0);
void func_800EA5AC(u16 a, u8 r, u8 g, u8 b);
void SetFadeMode(u32 arg0);
void func_800EB758(s16 px, s16 py, Entity* e, u8 flags, POLY_GT4* p, u8 flipX);
bool func_80131F68(void);
DR_ENV* func_800EDB08(Primitive* prim);
u16* func_80106A28(u16 ch, u16 kind);
void func_80118894(Entity* self);
Entity* func_80118970(void);
s16 func_80118B18(Entity* ent1, Entity* ent2, s16 facingLeft);
s32 UpdateUnarmedAnim(s8* frameProps, u16** frames);
void PlayAnimation(s8* frameProps, AnimationFrame** frames);
void func_80118C28(s32 arg0);
void func_8010E168(s32 arg0, s16 arg1);
void func_8010DFF0(s32 arg0, s32 arg1);
u16 DealDamage(Entity* enemyEntity, Entity* attackerEntity);
void LoadEquipIcon(s32 equipIcon, s32 palette, s32 index);
void AddHearts(s32 value);
bool LoadMonsterLibrarianPreview(s32 monsterId);
s32 TimeAttackController(TimeAttackEvents eventId, TimeAttackActions action);
void ForceAfterImageOn(void);
s32 func_800FE044(s32 amount, s32 type);
void AddToInventory(u16 itemId, EquipKind itemCategory);
void InitStatsAndGear(bool isDeathTakingItems);
s32 PlaySfxVolPan(s16 sfxId, u16 sfxVol, s16 sfxPan);
s32 SetVolumeCommand22_23(s16 vol, s16 distance);
u32 CheckEquipmentItemCount(u32 itemId, u32 equipType);
void GetPlayerSensor(Collider* col);
void RevealSecretPassageAtPlayerPositionOnMap(s32 arg0);
void func_800F2288(s32 arg0);
s32 func_800FF460(s32 arg0);
s32 func_800FF494(EnemyDef* arg0);
bool CdSoundCommandQueueEmpty(void);
bool func_80133950(void);
bool func_800F27F4(s32 arg0);
s32 GetStatBuffTimer(s32 arg0);
bool CalcPlayerDamage(DamageParam* damage);
void LearnSpell(s32 spellId);
void DebugInputWait(const char* msg);

// called before MainGame
bool InitPlatform(void);
bool InitEquipDefs(const char* jsonContent);
bool InitAccessoryDefs(const char* jsonContent);
void InitRelicDefs(void);
void InitEnemyDefs(void);
void InitSubwpnDefs(void);
bool InitDraData(void);

s32 func_800EDB58(u8 primType, s32 count);

static void GameLoopCallback(void) {
    if (g_GameParams.stageOwnsAssets && g_GameState == Game_Play &&
        g_GameStep == Play_Init && g_GameEngineStep == Engine_Init &&
        D_8003C730 == 0) {
        // load state after Play_Reset initialization
        D_8003C730 = 3;
    }
    DebugMenu_FilterInput();
    DebugMenu_ApplyGear();
    Replay_OnFrame();
    QuickSave_OnFrame();
    SpawnPoint_OnFrame();
    TestMode_OnFrame();
}

// The descriptions of the items use the font of the console, whose letters are
// narrower than the ones of the built-in replacement: without it, long texts
// are cut at the border of their window.
static void LoadBiosFont(void) {
    static const char* paths[] = {
        "disks/SCPH1001.BIN", "disks/SCPH5501.BIN", "disks/SCPH7001.BIN",
        "disks/SCPH5500.BIN", "disks/SCPH5502.BIN", "disks/SCPH7502.BIN",
    };
    int i;

    for (i = 0; i < LEN(paths); i++) {
        if (Psyz_KromFontLoad(paths[i]) == 0) {
            INFOF("font of the console loaded from '%s'", paths[i]);
            return;
        }
    }
    WARNF("no BIOS dump in 'disks', texts will use a wider font");
}

#define DEFAULT_DISK_PATH "disks/sotn.us.cue"
struct InitGameParams g_GameParams;
// The overlays call these with ints, as g_api says. On macOS the caller clears
// the upper bits of a u8 or a s16, so somebody has to do it in between: when
// optimized, the function uses all the bits it gets.
static s16 ApiAllocPrimitives(PrimitiveType type, s32 count) {
    return AllocPrimitives(type, count);
}
static void ApiPlaySfx(s32 sfxId) { PlaySfx(sfxId); }
static s16 Api_func_800EDB58(u8 primType, s32 count) {
    return func_800EDB58(primType, count);
}
static void Api_func_800EA5AC(u32 a, u32 r, u32 g, u32 b) {
    func_800EA5AC(a, r, g, b);
}
static void Api_func_800EB758(
    s16 px, s16 py, Entity* e, u16 flags, POLY_GT4* p, u16 flipX) {
    func_800EB758(px, py, e, flags, p, flipX);
}
static u16* Api_func_80106A28(u32 ch, u16 kind) {
    return func_80106A28(ch, kind);
}
static s16 Api_func_80118B18(Entity* ent1, Entity* ent2, s32 facingLeft) {
    return func_80118B18(ent1, ent2, facingLeft);
}
static void ApiAddToInventory(u32 id, EquipKind kind) {
    AddToInventory(id, kind);
}
static s32 ApiPlaySfxVolPan(s32 sfxId, s32 sfxVol, s32 sfxPan) {
    return PlaySfxVolPan(sfxId, sfxVol, sfxPan);
}
static s32 ApiSetVolumeCommand22_23(s32 vol, s32 distance) {
    return SetVolumeCommand22_23(vol, distance);
}

bool InitGame(struct InitGameParams* params) {
    g_GameParams = *params;
    Replay_Init(params);
    SpawnPoint_Init(params);
    TestMode_Init();
    Psyz_SetVSyncCb(GameLoopCallback);
    if (!g_GameParams.diskPath && access(DEFAULT_DISK_PATH, R_OK) == 0) {
        // without a disc there is no music, voices or movies
        g_GameParams.diskPath = DEFAULT_DISK_PATH;
    }
    params = &g_GameParams;
    if (params->diskPath) {
        if (Psyz_CdSetDiskPath(params->diskPath) < 0) {
            WARNF("failed to parse CD layout at '%s'. Music will be disabled",
                  params->diskPath);
        }
    }
    if (!InitPlatform()) {
        ERRORF("the game cannot start: it needs a screen, and a graphics card "
               "with a driver for Metal (macOS) or Vulkan (Linux)");
        return false;
    }
    LoadBiosFont();

    // These two are necessary to make HandleTitle working
    GameApi api;
    api.FreePrimitives = FreePrimitives;
    api.AllocPrimitives = ApiAllocPrimitives;
    api.CheckCollision = CheckCollision;
    api.ShakeCamera = ShakeCamera;
    api.UpdateAnim = UpdateAnim;
    api.SetSpeedX = SetSpeedX;
    api.GetFreeEntity = GetFreeEntity;
    api.GetEquipProperties = GetEquipProperties;
    api.func_800EA5E4 = func_800EA5E4;
    api.LoadGfxAsync = LoadGfxAsync;
    api.PlaySfx = ApiPlaySfx;
    api.func_800EDB58 = Api_func_800EDB58;
    api.func_800EA538 = func_800EA538;
    api.func_800EA5AC = Api_func_800EA5AC;
    api.SetFadeMode = SetFadeMode;
    api.func_800EB758 = Api_func_800EB758;
    api.CreateEntFactoryFromEntity = CreateEntFactoryFromEntity;
    api.func_80131F68 = func_80131F68;
    api.func_800EDB08 = func_800EDB08;
    api.func_80106A28 = Api_func_80106A28;
    api.func_80118894 = func_80118894;
    api.enemyDefs = g_EnemyDefs;
    api.func_80118970 = func_80118970;
    api.func_80118B18 = Api_func_80118B18;
    api.UpdateUnarmedAnim = UpdateUnarmedAnim;
    api.PlayAnimation = PlayAnimation;
    api.func_80118C28 = func_80118C28;
    api.func_8010E168 = func_8010E168;
    api.func_8010DFF0 = func_8010DFF0;
    api.DealDamage = DealDamage;
    api.LoadEquipIcon = LoadEquipIcon;
    api.equipDefs = g_EquipDefs;
    api.accessoryDefs = g_AccessoryDefs;
    api.AddHearts = AddHearts;
    api.LoadMonsterLibrarianPreview = LoadMonsterLibrarianPreview;
    api.TimeAttackController = TimeAttackController;
    api.ForceAfterImageOn = ForceAfterImageOn;
    api.func_800FE044 = func_800FE044;
    api.AddToInventory = ApiAddToInventory;
    api.relicDefs = g_RelicDefs;
    api.InitStatsAndGear = InitStatsAndGear;
    api.PlaySfxVolPan = ApiPlaySfxVolPan;
    api.SetVolumeCommand22_23 = ApiSetVolumeCommand22_23;
    api.MakeAll = make_all;
    api.CheckEquipmentItemCount = CheckEquipmentItemCount;
    api.GetPlayerSensor = GetPlayerSensor;
    api.RevealSecretPassageAtPlayerPositionOnMap =
        RevealSecretPassageAtPlayerPositionOnMap;
    api.func_800F2288 = func_800F2288;
    api.GetServantStats = GetServantStats;
    api.func_800FF460 = func_800FF460;
    api.func_800FF494 = func_800FF494;
    api.CdSoundCommandQueueEmpty = CdSoundCommandQueueEmpty;
    api.func_80133950 = func_80133950;
    api.func_800F27F4 = func_800F27F4;
    api.GetStatBuffTimer = GetStatBuffTimer;
    api.func_800FD664 = func_800FD664;
    api.CalcPlayerDamage = CalcPlayerDamage;
    api.LearnSpell = LearnSpell;
    api.DebugInputWait = DebugInputWait;
    api.CalcDealDamageMaria = func_800FD664;
    api.CalcPlayerDamageMaria = CalcPlayerDamage;
    api.func_psp_0913FA28 = NULL;
    api.func_psp_0913F960 = NULL;
    api.unused13C = NULL;
    memset(&g_ApiInit.o, 0, sizeof(Overlay));
    memcpy(&g_ApiInit, &api, sizeof(g_ApiInit));

    // forcing g_Vram values while waiting to import the data
    g_Vram.D_800ACD98.x = 0x0380;
    g_Vram.D_800ACD98.y = 0x0180;
    g_Vram.D_800ACD98.w = 0x0010;
    g_Vram.D_800ACD98.h = 0x0001;
    g_Vram.D_800ACDA0.x = 0;
    g_Vram.D_800ACDA0.y = 0;
    g_Vram.D_800ACDA0.w = 0x0200;
    g_Vram.D_800ACDA0.h = 0x0200;
    g_Vram.D_800ACDA8.x = 0;
    g_Vram.D_800ACDA8.y = 0x00F0;
    g_Vram.D_800ACDA8.w = 0x0100;
    g_Vram.D_800ACDA8.h = 0x0010;

    if (!InitDraData()) {
        ERRORF("the files of the disc are not in the folder 'data' next to the "
               "game: see BUILDING.md");
        return false;
    }
    // the walls of the castle map: the PS1 boot executable loads them, and
    // without them every explored room is painted as a plain block
    if (FileReadToBuf(SOTN_DATA_DIR "/F_MAP.BIN", g_BmpCastleMap, 0, 0x8000) !=
        0x8000) {
        WARNF("failed to load F_MAP.BIN, the castle map will have no walls");
    }
    return true;
}

void ResetPlatform(void);
void ResetGame(void) {
    Replay_Reset();
    ResetPlatform();
}

int MyClearImage(RECT* rect, u_char r, u_char g, u_char b) {
    u16* vram = g_RawVram;
    vram += rect->x + rect->y * VRAM_W;

    for (int i = 0; i < rect->h; i++) {
        for (int j = 0; j < rect->w; j++) {
            vram[j] = (r >> 3 << 5) | (g >> 3 << 10) | (b >> 3 << 15) | 0x8000;
        }
        vram += VRAM_W;
    }
    return 0;
}

int MyStoreImage(RECT* rect, u_long* p) {
    DEBUGF("(%X, %X, %X, %X): %p", rect->x, rect->y, rect->w, rect->h, p);
    u16* mem = (u16*)p;
    u16* vram = g_RawVram;
    vram += rect->x + rect->y * VRAM_W;

    for (int i = 0; i < rect->h; i++) {
        memcpy(mem, vram, rect->w * 2);
        mem += rect->w;
        vram += VRAM_W;
    }
    return 0;
}

static bool ReadFromDra(u32 addr, void* dst, size_t len) {
    const char* path = SOTN_DATA_DIR "/DRA.BIN";
    int readlen = FileReadToBuf(path, dst, addr - DRA_PRG_PTR, len);
    if (readlen < 0 || (size_t)readlen != len) {
        ERRORF("file read for '%s' at %08X failed (%d/%zu)", path, addr,
               readlen, len);
        return false;
    }
    return true;
}

bool InitDraData(void) {
    bool ok = true;

    ok &= ReadFromDra(0x800D88D4, g_PalEquipIcon, sizeof(g_PalEquipIcon));
    ok &= ReadFromDra(0x8013B6A0, D_8013B6A0, LEN(D_8013B6A0));
    ok &= ReadFromDra(0x8017D350, D_8017D350, LEN(D_8017D350));
    ok &= ReadFromDra(0x8018B4E0, D_8018B4E0, LEN(D_8018B4E0));
    ok &= ReadFromDra(0x801A9C80, D_801A9C80, LEN(D_801A9C80));
    // songs that came with the game but that nothing in it plays
    ok &= ReadFromDra(0x800BA07C, aPqes_1, 8961);
    ok &= ReadFromDra(0x800BC37D, aPqes, 1862);
    ok &= ReadFromDra(0x800BCAC3, aPqes_0, 1465);
    return ok;
}
