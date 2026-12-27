// SPDX-License-Identifier: AGPL-3.0-or-later
// In-game debug menu rendered with Dear ImGui on top of the
// PSY-Z SDL3+SDL_GPU backend. Toggle with F1 or a gamepad touchpad click.
#include <game.h>
#include <items.h>
#include <sfx.h>

#include <SDL3/SDL.h>
#include <psyz/overlay.h>
#include <psyz/overlay_sdl3.h>
#include <psyz/overlay_sdl3_gpu.h>

#include "cimgui.h"
#include "cimgui_impl.h"

#include "debug_item_names.h"
#include "pc.h"
#include <psyz/input.h>
#include "roomart.h"
#include "effectart.h"
#include "wideshot.h"
#include "spriteart.h"
#include "view3d.h"
#include <psyz/log.h>
#include <psyz/spu.h>
#include <stdlib.h>
#include <string.h>

// imgui_impl_sdlgpu3 is compiled with IMGUI_IMPL_API=extern "C" but has no
// generated cimgui binding, so its C-linkage API is declared by hand here.
typedef struct {
    SDL_GPUDevice* Device;
    SDL_GPUTextureFormat ColorTargetFormat;
    SDL_GPUSampleCount MSAASamples;
    SDL_GPUSwapchainComposition SwapchainComposition;
    SDL_GPUPresentMode PresentMode;
} DebugImplSDLGPU3_InitInfo;
extern bool ImGui_ImplSDLGPU3_Init(DebugImplSDLGPU3_InitInfo* info);
extern void ImGui_ImplSDLGPU3_Shutdown(void);
extern void ImGui_ImplSDLGPU3_NewFrame(void);
extern void ImGui_ImplSDLGPU3_PrepareDrawData(
    ImDrawData* draw_data, SDL_GPUCommandBuffer* command_buffer);
extern void ImGui_ImplSDLGPU3_RenderDrawData(
    ImDrawData* draw_data, SDL_GPUCommandBuffer* command_buffer,
    SDL_GPURenderPass* render_pass, SDL_GPUGraphicsPipeline* pipeline);

static SDL_GPUDevice* s_device;
static bool s_ready;
static bool s_open;
static bool s_godMode;
static bool s_frameActive;
static bool s_autoKit;
static const char* s_message;
static Uint64 s_messageUntil;
static int s_gainVoice = 100; // effects and sequenced music (SPU)
static int s_gainCd = 45;     // music of the stages (CD-DA/XA)
static int s_gainSpeech = 45; // voices of the scenes, also from the CD

static const char* s_relicNames[NUM_RELICS] = {
    "Soul of Bat",      "Fire of Bat",     "Echo of Bat",
    "Force of Echo",    "Soul of Wolf",    "Power of Wolf",
    "Skill of Wolf",    "Form of Mist",    "Power of Mist",
    "Gas Cloud",        "Cube of Zoe",     "Spirit Orb",
    "Gravity Boots",    "Leap Stone",      "Holy Symbol",
    "Faerie Scroll",    "Jewel of Open",   "Merman Statue",
    "Bat Card",         "Ghost Card",      "Faerie Card",
    "Demon Card",       "Sword Card",      "Sprite Card (JP)",
    "Nosedevil Card (JP)", "Heart of Vlad", "Tooth of Vlad",
    "Rib of Vlad",      "Ring of Vlad",    "Eye of Vlad",
};

static const char* s_statNames[4] = {"STR", "CON", "INT", "LCK"};

static void InputS32(const char* label, s32* value) {
    int v = (int)*value;
    if (igInputInt(label, &v, 1, 10, 0)) {
        *value = (s32)v;
    }
}

static void InputU32(const char* label, u32* value) {
    int v = (int)*value;
    if (igInputInt(label, &v, 1, 10, 0)) {
        if (v < 0) {
            v = 0;
        }
        *value = (u32)v;
    }
}

// set when what Alucard wears changes behind the game's back
static bool s_gearChanged;

static void InputItem(
    const char* label, u32* value, const char** names, int numNames) {
    u32 before = *value;

    InputU32(label, value);
    if (*value != before) {
        // the game reads its tables of items with this number
        if (*value >= (u32)numNames) {
            *value = numNames - 1;
        }
        s_gearChanged = true;
    }
    igSameLine(0.0f, -1.0f);
    igTextDisabled(
        "%s", *value < (u32)numNames ? names[*value] : "???");
}

// Learn every spell through the game's own path. With spellsLearnt set to ~0
// directly, the visible list in g_Status.spells[] stays empty and LearnSpell
// refuses the spell when the player performs it.
static void LearnAllSpells(void) {
    s32 s;

    g_Status.spellsLearnt = 0;
    for (s = 0; s < LEN(g_Status.spells); s++) {
        g_Status.spells[s] = 0;
    }
    for (s = SPELL_DARK_METAMORPHOSIS; s <= SPELL_SWORD_BROTHERS; s++) {
        g_api.LearnSpell(s);
    }
}

static void GiveAllItems99(void) {
    int i;

    for (i = 1; i < HAND_SLOTS; i++) {
        g_Status.equipHandCount[HAND_ITEM_OF_SLOT(i)] = 99;
    }
    for (i = 1; i < BODY_SLOTS; i++) {
        g_Status.equipBodyCount[i] = 99;
    }
    for (i = 0; i < LEN(g_Status.equipHandOrder); i++) {
        g_Status.equipHandOrder[i] = HAND_ITEM_OF_SLOT(i);
    }
    for (i = 0; i < LEN(g_Status.equipBodyOrder); i++) {
        g_Status.equipBodyOrder[i] = (u8)i;
    }
}

// The test loadout: everything maxed so that reaching any part of the game is
// never the obstacle. Applied automatically when the game starts with --kit.
static void GiveTestLoadout(void) {
    int i;

    g_Status.hpMax = g_Status.hp = 9999;
    g_Status.mpMax = g_Status.mp = 9999;
    // The panel of Richter and Maria has room for two digits: 999 would be
    // drawn as 39 there. They start as in the game, with 30 of 99, so that the
    // hearts they pick up count.
    g_Status.heartsMax = g_PlayableCharacter == PLAYER_ALUCARD ? 999 : 99;
    g_Status.hearts = g_PlayableCharacter == PLAYER_ALUCARD ? 999 : 30;
    for (i = 0; i < 4; i++) {
        g_Status.statsBase[i] = 999;
    }
    g_Status.level = 99;
    g_Status.gold = 999999;

    g_Status.equipment[LEFT_HAND_SLOT] = ITEM_CRISSAEGRIM;
    g_Status.equipment[RIGHT_HAND_SLOT] = ITEM_ALUCARD_SHIELD;
    g_Status.wornEquipment[0] = ITEM_WIZARD_HAT;
    g_Status.wornEquipment[1] = ITEM_GODS_GARB;
    g_Status.wornEquipment[2] = ITEM_TWILIGHT_CLOAK;
    g_Status.wornEquipment[3] = ITEM_RING_OF_VARDA;
    g_Status.wornEquipment[4] = ITEM_RING_OF_VARDA;
    s_gearChanged = true;
    GiveAllItems99();

    // Owning every relic is fine; having every relic *active* is a state the
    // game never produces and does not survive. The familiar cards from
    // RELIC_BAT_CARD on are mutually exclusive, and Gas Cloud changes how Form
    // of Mist behaves. So follow the game's own all-relics setup in
    // src/dra/demo.c: active up to the cards, merely owned from there.
    for (i = 0; i < RELIC_BAT_CARD; i++) {
        g_Status.relics[i] = RELIC_FLAG_FOUND | RELIC_FLAG_ACTIVE;
    }
    for (; i < NUM_RELICS; i++) {
        g_Status.relics[i] = RELIC_FLAG_FOUND;
    }
    g_Status.relics[RELIC_GAS_CLOUD] = RELIC_FLAG_FOUND;
    // Spells are not learned here: the menu stays gray until the player
    // performs each one. The button "Learn every spell" is the shortcut.
}

// Alucard as the game hands him to you at the start: level 1, 80 HP, every
// stat at 10, nothing equipped. For testing a function from a clean slate.
// Values taken from the game's own starting-Alucard block in src/dra/demo.c.
static void RevertToLevel1(void) {
    int i;

    g_Status.hp = g_Status.hpMax = 80;
    g_Status.mpMax = 20;
    g_Status.mp = g_Status.mpMax;
    g_Status.hearts = 30;
    g_Status.heartsMax = 99;
    for (i = 0; i < 4; i++) {
        g_Status.statsBase[i] = 10;
    }
    g_Status.level = 1;
    g_Status.exp = 0;
    g_Status.gold = 0;

    g_Status.equipment[LEFT_HAND_SLOT] = ITEM_EMPTY_HAND;
    g_Status.equipment[RIGHT_HAND_SLOT] = ITEM_EMPTY_HAND;
    g_Status.wornEquipment[0] = ITEM_EMPTY_HEAD;
    g_Status.wornEquipment[1] = ITEM_NO_ARMOR;
    g_Status.wornEquipment[2] = ITEM_NO_CAPE;
    g_Status.wornEquipment[3] = ITEM_NO_ACCESSORY;
    g_Status.wornEquipment[4] = ITEM_NO_ACCESSORY;
    s_gearChanged = true;
}

void DebugMenu_Notify(const char* message) {
    s_message = message;
    s_messageUntil = SDL_GetTicks() + 2500;
}

static void DrawMessage(void) {
    ImVec2 pos = {24.0f, 24.0f};
    ImVec2 pivot = {0.0f, 0.0f};

    igSetNextWindowPos(pos, ImGuiCond_Always, pivot);
    if (igBegin("##message", NULL,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                    ImGuiWindowFlags_AlwaysAutoResize |
                    ImGuiWindowFlags_NoFocusOnAppearing)) {
        igTextUnformatted(s_message, NULL);
    }
    igEnd();
}

static void DrawPanel(void) {
    ImVec2 initSize = {560.0f, 980.0f};
    ImVec2 zero = {0.0f, 0.0f};
    int i;

    igSetNextWindowSize(initSize, ImGuiCond_FirstUseEver);
    if (!igBegin("Debug menu", &s_open, 0)) {
        igEnd();
        return;
    }
    igTextDisabled("F1 or a click on the touchpad opens and closes");
    {
        bool art = RoomArt_IsOn();

        if (igCheckbox("New art of the rooms (F3)", &art)) {
            RoomArt_Toggle();
        }
    }
    {
        bool art = SpriteArt_IsOn();

        if (igCheckbox("New characters (F10)", &art)) {
            SpriteArt_Toggle();
        }
    }
    {
        bool wide = Wide_IsOn();

        if (igCheckbox("Wide screen (F2)", &wide)) {
            Wide_Set(wide);
        }
    }
    igTextDisabled("F8 switches 2D and 3D, F7 changes the 3D angle");
    if (igButton("Save here (F5)", zero)) {
        QuickSave_RequestSave();
    }
    igSameLine(0.0f, -1.0f);
    if (igButton("Back to the save (F9)", zero)) {
        QuickSave_RequestLoad();
    }

#ifdef ENABLE_SATURN_STAGES
    igCheckbox("Doors to the Saturn stages", &g_SaturnDoors);
    igSameLine(0.0f, -1.0f);
    igTextDisabled("from the next stage on");
#endif

    if (igCollapsingHeader_TreeNodeFlags(
            "Vitals", ImGuiTreeNodeFlags_DefaultOpen)) {
        InputS32("HP", &g_Status.hp);
        InputS32("HP max", &g_Status.hpMax);
        InputS32("MP", &g_Status.mp);
        InputS32("MP max", &g_Status.mpMax);
        InputS32("Hearts", &g_Status.hearts);
        InputS32("Hearts max", &g_Status.heartsMax);
        if (igButton("Fill all", zero)) {
            g_Status.hp = g_Status.hpMax;
            g_Status.mp = g_Status.mpMax;
            g_Status.hearts = g_Status.heartsMax;
        }
        igSameLine(0.0f, -1.0f);
        igCheckbox("God Mode", &s_godMode);
    }

    if (igCollapsingHeader_TreeNodeFlags(
            "Stats and progress", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (i = 0; i < 4; i++) {
            InputS32(s_statNames[i], &g_Status.statsBase[i]);
        }
        InputS32("Level", &g_Status.level);
        InputU32("EXP", &g_Status.exp);
        InputS32("Gold", &g_Status.gold);
        if (igButton("+100,000 gold", zero)) {
            g_Status.gold += 100000;
        }
        igSameLine(0.0f, -1.0f);
        if (igButton("Learn every spell", zero)) {
            LearnAllSpells();
        }
        if (igButton("Back to level 1", zero)) {
            s_autoKit = false;
            RevertToLevel1();
        }
        igSameLine(0.0f, -1.0f);
        igTextDisabled("80 HP, stats 10, no equipment");
        igCheckbox("Test loadout again if the game resets the stats", &s_autoKit);
    }

    if (igCollapsingHeader_TreeNodeFlags(
            "Relics", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (igButton("All", zero)) {
            // same rule as GiveTestLoadout: cards get owned, not activated
            for (i = 0; i < RELIC_BAT_CARD; i++) {
                g_Status.relics[i] = RELIC_FLAG_FOUND | RELIC_FLAG_ACTIVE;
            }
            for (; i < NUM_RELICS; i++) {
                g_Status.relics[i] = RELIC_FLAG_FOUND;
            }
            g_Status.relics[RELIC_GAS_CLOUD] = RELIC_FLAG_FOUND;
            if (g_Exclusivos) {
                g_Status.godspeed = RELIC_FLAG_FOUND | RELIC_FLAG_ACTIVE;
            }
        }
        igSameLine(0.0f, -1.0f);
        if (igButton("None", zero)) {
            for (i = 0; i < NUM_RELICS; i++) {
                g_Status.relics[i] = 0;
            }
            g_Status.godspeed = 0;
        }
        for (i = 0; i < NUM_RELICS; i++) {
            bool owned = g_Status.relics[i] != 0;
            if (igCheckbox(s_relicNames[i], &owned)) {
                u8 on = i >= RELIC_BAT_CARD || i == RELIC_GAS_CLOUD
                            ? RELIC_FLAG_FOUND
                            : (RELIC_FLAG_FOUND | RELIC_FLAG_ACTIVE);
                g_Status.relics[i] = owned ? on : 0;
            }
        }
        if (g_Exclusivos) {
            bool owned = g_Status.godspeed != 0;
            if (igCheckbox("God Speed Shoes (Saturn)", &owned)) {
                g_Status.godspeed =
                    owned ? RELIC_FLAG_FOUND | RELIC_FLAG_ACTIVE : 0;
            }
        }
    }

    if (igCollapsingHeader_TreeNodeFlags(
            "Equipment", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (igButton("Test loadout (everything)", zero)) {
            s_autoKit = true;
            GiveTestLoadout();
        }
        igSameLine(0.0f, -1.0f);
        if (igButton("99 of every item", zero)) {
            GiveAllItems99();
        }
        InputItem("Hand 1", &g_Status.equipment[0], s_handItemNames,
            LEN(s_handItemNames));
        InputItem("Hand 2", &g_Status.equipment[1], s_handItemNames,
            LEN(s_handItemNames));
        InputItem("Head", &g_Status.wornEquipment[0], s_bodyItemNames,
            LEN(s_bodyItemNames));
        InputItem("Body", &g_Status.wornEquipment[1], s_bodyItemNames,
            LEN(s_bodyItemNames));
        InputItem("Cloak", &g_Status.wornEquipment[2], s_bodyItemNames,
            LEN(s_bodyItemNames));
        InputItem("Accessory 1", &g_Status.wornEquipment[3], s_bodyItemNames,
            LEN(s_bodyItemNames));
        InputItem("Accessory 2", &g_Status.wornEquipment[4], s_bodyItemNames,
            LEN(s_bodyItemNames));
        InputU32("Subweapon", &g_Status.subWeapon);
    }

    if (igCollapsingHeader_TreeNodeFlags(
            "Sound", ImGuiTreeNodeFlags_DefaultOpen)) {
        igSliderInt("Music (CD)", &s_gainCd, 0, 200, "%d%%", 0);
        igSliderInt("Voices of the scenes (CD)", &s_gainSpeech, 0, 200, "%d%%", 0);
        igSliderInt("Effects (SPU)", &s_gainVoice, 0, 200, "%d%%", 0);
        if (igButton("Balanced (default)", zero)) {
            s_gainCd = s_gainSpeech = 45;
            s_gainVoice = 100;
        }
        igSameLine(0.0f, -1.0f);
        if (igButton("Same as the PS1", zero)) {
            s_gainCd = s_gainSpeech = 100;
            s_gainVoice = 100;
        }
        igTextDisabled("Music and voices come from the CD, effects from the SPU");
    }

    igText("Play time: %02d:%02d:%02d", g_Status.timerHours,
        g_Status.timerMinutes, g_Status.timerSeconds);
    igEnd();
}

static void OnInit(SDL_Window* window, SDL_GPUDevice* device) {
    DebugImplSDLGPU3_InitInfo info;

    s_device = device;
    s_autoKit = !g_GameParams.vanilla;
    View3D_Init(device);
    RoomArt_Init(device);
    SpriteArt_Init(device);
    EffectArt_Init(device);
    WideShot_Init(device);
    igCreateContext(NULL);
    ImGui_ImplSDL3_InitForSDLGPU(window);
    info.Device = device;
    info.ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(device, window);
    if (info.ColorTargetFormat == SDL_GPU_TEXTUREFORMAT_INVALID) {
        const char* driver = SDL_GetCurrentVideoDriver();

        if (!driver || strcmp(driver, "offscreen")) {
            ERRORF("the graphics driver cannot show anything in a window: %s",
                   SDL_GetError());
            ERRORF("update the driver of your graphics card (Vulkan on Linux)");
            exit(1);
        }
        // without a window nothing is drawn with it, but it asks for one
        info.ColorTargetFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    }
    info.MSAASamples = SDL_GPU_SAMPLECOUNT_1;
    info.SwapchainComposition = SDL_GPU_SWAPCHAINCOMPOSITION_SDR;
    info.PresentMode = SDL_GPU_PRESENTMODE_VSYNC;
    if (ImGui_ImplSDLGPU3_Init(&info)) {
        s_ready = true;
    }
    // The music is much louder than the effects, so it starts lower. With both
    // at 100 it is all at the level of the console, as measured
    // against the original running in an emulator.
    Psyz_SpuSetMixGains(s_gainVoice, s_gainCd);
}

static void OnEvent(const SDL_Event* event) {
    if (!s_ready) {
        return;
    }
    ImGui_ImplSDL3_ProcessEvent(event);
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
        event->key.key == SDLK_F1) {
        s_open = !s_open;
    }
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) {
        if (event->key.key == SDLK_F5) {
            QuickSave_RequestSave();
        } else if (event->key.key == SDLK_F9) {
            QuickSave_RequestLoad();
        } else if (event->key.key == SDLK_F8) {
            View3D_Toggle();
        } else if (event->key.key == SDLK_F7) {
            View3D_NextAngle();
        } else if (event->key.key == SDLK_F3) {
            RoomArt_Toggle();
        } else if (event->key.key == SDLK_F2) {
            Wide_Set(!Wide_IsOn());
        } else if (event->key.key == SDLK_F10) {
            SpriteArt_Toggle();
        }
    }
    // Touchpad click: the game itself never reads it, so it cannot collide
    // with an in-game action (Create/Select is the map).
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
        event->gbutton.button == SDL_GAMEPAD_BUTTON_TOUCHPAD) {
        s_open = !s_open;
    }
}

// Backspace, Enter and the arrows edit the number selected in the panel, and
// are also Select, Start and the D-pad
void DebugMenu_FilterInput(void) {
    static const char released[] = {0, 0x41, 0xFF, 0xFF};

    if (s_ready && s_open && igGetIO_Nil()->WantTextInput) {
        Psyz_PadsSet(0, released, sizeof(released));
    }
}

bool LoadWeaponPrg(s32 equipIndex);
void InitWeapon(s32 itemSlot);
void CheckWeaponCombo(void);
void UpdateCapePalette(void);
void make_all(void); // recalculates the stats
extern s32 g_PrevEquippedWeapons[2];

// Each weapon is a program, which the game loads with the stage and when the
// pause menu closes. Without this, a weapon chosen here in the middle of a
// stage is shown in the hand but attacks as the previous one.
void DebugMenu_ApplyGear(void) {
    s32 i;

    if (!s_gearChanged || g_GameState != Game_Play ||
        g_GameStep != Play_Default || g_GameEngineStep != Engine_Normal ||
        g_DemoMode != Demo_None) {
        return;
    }
    s_gearChanged = false;
    if (g_PlayableCharacter != PLAYER_ALUCARD || g_StageId == STAGE_ST0) {
        return;
    }
    for (i = LEFT_HAND_SLOT; i <= RIGHT_HAND_SLOT; i++) {
        // it holds the weapon of the last time the pause menu was opened, and
        // InitWeapon would skip that one
        g_PrevEquippedWeapons[i] = -1;
        LoadWeaponPrg(i);
        InitWeapon(i);
    }
    CheckWeaponCombo();
    UpdateCapePalette();
    make_all();
}

// Music and speech come from the same CD stream, and what tells them apart is
// the number of the track: every song comes before the first line of speech.
#define FIRST_SPEECH_TRACK (JP_VO_NARRATOR_KATSUTE - 0x300)
extern s16 g_PlayingXaBgmId;
static void ApplyMix(void) {
    static int voice = -1, cd = -1;
    int newCd =
        g_PlayingXaBgmId >= FIRST_SPEECH_TRACK ? s_gainSpeech : s_gainCd;

    // only when it changes, or SOTN_MIX would not last
    if (voice != s_gainVoice || cd != newCd) {
        voice = s_gainVoice;
        cd = newCd;
        Psyz_SpuSetMixGains(voice, cd);
    }
}

static void OnFrame(void) {
    ImDrawData* drawData;

    if (!s_ready) {
        return;
    }
    ApplyMix();
    SpriteArt_OnFrame();
    EffectArt_OnFrame();
    RoomArt_OnFrame();
    // Apply the test loadout as soon as the game has initialized g_Status, so
    // that nobody has to open a menu before testing something. The game re-runs its own init whenever it starts a run,
    // so this stays armed instead of firing once: any time the stats come back
    // below the maximum, such as after loading a save, put the loadout back.
    // Reverting to level 1 disarms it, otherwise the revert would be undone on
    // the next frame. A demonstration comes with its own stats and equipment,
    // which its recorded buttons were made for.
    if (s_autoKit && g_DemoMode == Demo_None &&
        g_Status.hpMax > 0 && g_Status.hpMax < 9999) {
        GiveTestLoadout();
        DEBUGF("test loadout applied");
    }
    // --servant N: activate the matching familiar card once the status
    // exists; the game derives g_Servant from the active card at stage load.
    if (g_GameParams.servant > 0 && g_Status.hpMax > 0) {
        g_Status.relics[RELIC_BAT_CARD + g_GameParams.servant - 1] =
            RELIC_FLAG_FOUND | RELIC_FLAG_ACTIVE;
        DEBUGF("servant card %d activated", g_GameParams.servant);
        g_GameParams.servant = 0;
    }
    if (s_godMode && g_DemoMode == Demo_None && g_Status.hpMax > 0) {
        g_Status.hp = g_Status.hpMax;
    }
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    igNewFrame();
    if (s_open) {
        DrawPanel();
    }
    if (s_message && SDL_GetTicks() < s_messageUntil) {
        DrawMessage();
    }
    igRender();
    s_frameActive = true;

    // Uploading vertex/index buffers opens a copy pass, which is illegal
    // inside the swapchain render pass the render callback runs in, so the
    // upload is submitted on its own command buffer beforehand.
    drawData = igGetDrawData();
    if (drawData != NULL && drawData->CmdListsCount > 0) {
        SDL_GPUCommandBuffer* upload = SDL_AcquireGPUCommandBuffer(s_device);
        if (upload != NULL) {
            ImGui_ImplSDLGPU3_PrepareDrawData(drawData, upload);
            SDL_SubmitGPUCommandBuffer(upload);
        }
    }
}

static void OnRender(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
    ImDrawData* drawData;

    if (!s_ready || !s_frameActive) {
        return;
    }
    s_frameActive = false;
    drawData = igGetDrawData();
    if (drawData != NULL && drawData->CmdListsCount > 0) {
        ImGui_ImplSDLGPU3_RenderDrawData(drawData, cmd, pass, NULL);
    }
}

static void OnDestroy(void) {
    View3D_Destroy();
    RoomArt_Destroy();
    EffectArt_Destroy();
    WideShot_Destroy();
    SpriteArt_Destroy();
    if (!s_ready) {
        return;
    }
    s_ready = false;
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    igDestroyContext(NULL);
}

void DebugMenu_Install(void) {
    Psyz_OverlayInit_SDL3GPU(OnInit);
    Psyz_OverlayEvent_SDL3(OnEvent);
    Psyz_OverlayFrameCB(OnFrame);
    Psyz_OverlayRender_SDL3GPU(OnRender);
    Psyz_OverlayDestroyCB(OnDestroy);
}
