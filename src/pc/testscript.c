// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN_SCRIPT=file drives the game through menus and dialogs, one command per
// line, each starting when the previous one is over:
//   wait 60              let that many frames go by
//   tap down 3           press and let go, 3 times (once without the number)
//   hold up+square 30    keep the buttons down for that many frames.
//                        "hold left 900 until scene" stops when that place is reached
//   until play|menu|map|title|select|over|scene|control
//                        wait for the game to be there and in control
//   shot name            save name.png and, in test builds, name-1x.png with
//                        the same frame drawn at 1x
//   tp 02 31 5 100 132   go to a spot: stage (hex), left, top, x, y
//   go 12 0 0 236 116    the same without waiting to be in control: cutscenes
//   walk 128             walk to that x of the screen
//   set gold 500         write one of the values in s_Vars
//   give hand 12 1       amount of a hand (or body) item, by its id
//   relic 3 1            flags of a relic
//   explore              the whole map of both castles is known
//   state 3              go to that g_GameState from its first step: 3 in the
//                        prologue is the text that comes after it
//   learn 0              learn a spell
//   castle 3d 1          a flag of the castle, by its hex id
//   settle               skip the "until" patience: go on when it times out
//   key f1               press a function key of the keyboard
//   size 1920 800        pretend that there is a window of that size. Also with
//                        PSYZ_FAKE_WINDOW=1920x800
//   window name          save name.png with all that such window shows
//   save, load           save state
//   log text             print the text and where the game is
//   exit                 quit
// "#" starts a comment. A command that never ends is reported as STUCK and
// quits the run with status 3.
#include <game.h>
#include <SDL3/SDL.h>
#include <psyz/input.h>
#include <psyz/overlay_sdl3_gpu.h>
#include <psyz/video.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"

#define TAP_DOWN 4
#define TAP_UP 8
#define PATIENCE 3600

#ifdef PSYZ_SHADOW_1X
unsigned char* Psyz_VideoAllocShadowFrame(int* w, int* h);
void SavePng(const char* path, const u8* rgb, int w, int h);
#endif

static const struct {
    const char* name;
    u16 mask;
} s_Buttons[] = {
    {"up", PAD_UP},         {"down", PAD_DOWN},     {"left", PAD_LEFT},
    {"right", PAD_RIGHT},   {"cross", PAD_CROSS},   {"circle", PAD_CIRCLE},
    {"square", PAD_SQUARE}, {"tri", PAD_TRIANGLE},  {"l1", PAD_L1},
    {"r1", PAD_R1},         {"l2", PAD_L2},         {"r2", PAD_R2},
    {"start", PAD_START},   {"select", PAD_SELECT},
};

static const struct {
    const char* name;
    s32* value;
} s_Vars[] = {
    {"gold", &g_Status.gold},
    {"level", &g_Status.level},
    {"exp", (s32*)&g_Status.exp},
    {"hp", &g_Status.hp},
    {"hpmax", &g_Status.hpMax},
    {"mp", &g_Status.mp},
    {"mpmax", &g_Status.mpMax},
    {"hearts", &g_Status.hearts},
    {"heartsmax", &g_Status.heartsMax},
    {"kills", (s32*)&g_Status.killCount},
    {"rooms", (s32*)&g_RoomCount},
    {"sub", (s32*)&g_Status.subWeapon},
    {"clear", &g_GameClearFlag},
    {"tactics", &g_Settings.D_8003CB00},
    {"mono", &g_Settings.isSoundMono},
};

static FILE* s_File;
static char s_Line[256];
static int s_Frames, s_Number;
static bool s_Settle;

// Same idea as the fight robot: a wall stops a plain hold, so hop.
static u16 GoOver(u16 keys) {
    static int lastX, still, hop;
    int x = PLAYER.posX.i.hi;

    // in a menu he never moves, and that button would confirm something
    if (!s_Frames || g_GameState != Game_Play ||
        g_GameEngineStep != Engine_Normal) {
        still = hop = 0;
        lastX = x;
        return keys;
    }
    still = abs(x - lastX) < 1 && (keys & (PAD_LEFT | PAD_RIGHT)) ? still + 1
                                                                  : 0;
    lastX = x;
    if (still > 12) {
        still = 0;
        hop = 40;
    }
    if (hop > 0 && --hop != 20) {
        keys |= PAD_CROSS;
    }
    return keys;
}

static void Press(u16 buttons) {
    char pad[4] = {0, 0x41, 0, 0}; // digital pad

    pad[2] = ~(buttons >> 8);
    pad[3] = ~buttons;
    Psyz_PadsSet(0, pad, sizeof(pad));
}

static u16 ParseButtons(char* s) {
    u16 mask = 0;
    char* one;
    int i;

    for (one = strtok(s, "+"); one; one = strtok(NULL, "+")) {
        for (i = 0; i < LEN(s_Buttons); i++) {
            if (!strcmp(one, s_Buttons[i].name)) {
                mask |= s_Buttons[i].mask;
                break;
            }
        }
        if (i == LEN(s_Buttons)) {
            printf("script: unknown button '%s'\n", one);
        }
    }
    return mask;
}

static void Shot(const char* name) {
#ifdef PSYZ_SHADOW_1X
    char path[300];
    int w, h;
    u8* pixels = Psyz_VideoAllocCapturedFrame(&w, &h);

    if (pixels) {
        snprintf(path, sizeof(path), "shots/%s.png", name);
        SavePng(path, pixels, w, h);
    }
    free(pixels);
    pixels = Psyz_VideoAllocShadowFrame(&w, &h);
    if (pixels) {
        snprintf(path, sizeof(path), "shots/%s-1x.png", name);
        SavePng(path, pixels, w, h);
    }
    free(pixels);
#endif
}

static void WindowShot(const char* name) {
#ifdef PSYZ_SHADOW_1X
    char path[300];
    int w, h;
    u8* pixels = Psyz_AllocFakeWindowFrame_SDL3GPU(&w, &h);

    if (pixels) {
        snprintf(path, sizeof(path), "shots/%s.png", name);
        SavePng(path, pixels, w, h);
    }
    free(pixels);
#endif
}

static void Where(const char* text) {
    printf("script: %s | game %d.%d engine %d menu %d stage %X room %d,%d "
           "at %d,%d gold %d hp %d/%d clear %d\n",
           text, g_GameState, g_GameStep, g_GameEngineStep, g_MenuStep,
           g_StageId, g_Tilemap.left, g_Tilemap.top, PLAYER.posX.i.hi,
           PLAYER.posY.i.hi, g_Status.gold, g_Status.hp, g_Status.hpMax,
           g_GameClearFlag);
}

static bool IsAt(const char* place) {
    bool playing = g_GameState == Game_Play && g_GameStep == Play_Default;

    if (!strcmp(place, "play")) {
        return playing && g_GameEngineStep == Engine_Normal &&
               !g_CutsceneHasControl;
    }
    if (!strcmp(place, "menu")) {
        return playing && g_GameEngineStep == Engine_Menu;
    }
    if (!strcmp(place, "map")) {
        return playing && g_GameEngineStep == Engine_Map;
    }
    if (!strcmp(place, "title")) {
        return g_GameState == Game_Title;
    }
    if (!strcmp(place, "select")) {
        return g_GameState == Game_MainMenu;
    }
    if (!strcmp(place, "over")) {
        return g_GameState == Game_GameOver;
    }
    if (!strcmp(place, "scene")) {
        return g_CutsceneHasControl;
    }
    if (!strcmp(place, "control")) {
        return playing && !g_CutsceneHasControl && !g_IsUsingCd;
    }
    printf("script: unknown place '%s'\n", place);
    return true;
}

static void PressKey(const char* name) {
    SDL_Event event;

    SDL_zero(event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_F1 + atoi(name + 1) - 1;
    event.key.down = true;
    SDL_PushEvent(&event);
}

// runs the command of the current line, true when it is over
static bool Step(void) {
    char cmd[16] = "", arg[64] = "";
    int n = 1, a, b, c, d, i;

    sscanf(s_Line, "%15s %63s %d", cmd, arg, &n);
    if (!cmd[0] || cmd[0] == '#') {
        return true;
    }
    if (!strcmp(cmd, "wait")) {
        Press(0);
        return s_Frames >= atoi(arg);
    }
    if (!strcmp(cmd, "tap")) {
        i = s_Frames % (TAP_DOWN + TAP_UP);
        Press(i < TAP_DOWN ? ParseButtons(arg) : 0);
        return s_Frames + 1 >= n * (TAP_DOWN + TAP_UP);
    }
    if (!strcmp(cmd, "hold")) {
        char place[32];

        Press(GoOver(s_Frames < n ? ParseButtons(arg) : 0));
        place[0] = 0;
        // Walking into a boss room has no fixed length. Stop when the
        // cutscene (or whatever place was named) actually starts.
        if (sscanf(s_Line, "%*s %*s %*d until %31s", place) == 1 &&
            place[0] && IsAt(place)) {
            Press(0);
            return true;
        }
        return s_Frames >= n;
    }
    if (!strcmp(cmd, "until")) {
        Press(0);
        if (IsAt(arg)) {
            return true;
        }
        if (s_Frames > PATIENCE && s_Settle) {
            Where("gave up waiting");
            return true;
        }
        return false;
    }
    if (!strcmp(cmd, "shot")) {
        Shot(arg);
        return true;
    }
    if (!strcmp(cmd, "walk")) {
        a = atoi(arg);
        if (abs(PLAYER.posX.i.hi - a) <= 2) {
            Press(0);
            return true;
        }
        Press(PLAYER.posX.i.hi < a ? PAD_RIGHT : PAD_LEFT);
        return false;
    }
    if (!strcmp(cmd, "tp") || !strcmp(cmd, "go")) {
        if (!s_Frames &&
            sscanf(s_Line, "%*s %x %d %d %d %d", &i, &a, &b, &c, &d) == 5) {
            QuickSave_Teleport(i, a, b, c, d);
        }
        return cmd[0] == 'g' || (s_Frames >= 30 && IsAt("play"));
    }
    if (!strcmp(cmd, "set")) {
        for (i = 0; i < LEN(s_Vars); i++) {
            if (!strcmp(arg, s_Vars[i].name)) {
                *s_Vars[i].value = n;
                return true;
            }
        }
        printf("script: unknown value '%s'\n", arg);
        return true;
    }
    if (!strcmp(cmd, "give")) {
        if (sscanf(s_Line, "%*s %*s %d %d", &a, &b) == 2) {
            if (!strcmp(arg, "hand")) {
                g_Status.equipHandCount[a] = b;
            } else {
                g_Status.equipBodyCount[a] = b;
            }
        }
        return true;
    }
    if (!strcmp(cmd, "castle")) {
        g_CastleFlags[strtol(arg, NULL, 16)] = n;
        return true;
    }
    if (!strcmp(cmd, "relic")) {
        *Exclusivos_GetRelic(atoi(arg)) = n;
        return true;
    }
    if (!strcmp(cmd, "explore")) {
        memset(g_CastleMap, 0xFF, sizeof(g_CastleMap));
        return true;
    }
    if (!strcmp(cmd, "state")) {
        g_GameState = atoi(arg);
        g_GameStep = 0;
        return true;
    }
    if (!strcmp(cmd, "learn")) {
        g_api.LearnSpell(atoi(arg));
        return true;
    }
    if (!strcmp(cmd, "settle")) {
        s_Settle = true;
        return true;
    }
    if (!strcmp(cmd, "key")) {
        PressKey(arg);
        return true;
    }
    if (!strcmp(cmd, "size")) {
        Psyz_SetFakeWindow_SDL3GPU(atoi(arg), n);
        return true;
    }
    if (!strcmp(cmd, "window")) {
        WindowShot(arg);
        return true;
    }
    if (!strcmp(cmd, "save")) {
        QuickSave_RequestSave();
        return true;
    }
    if (!strcmp(cmd, "load")) {
        QuickSave_RequestLoad();
        return true;
    }
    if (!strcmp(cmd, "log")) {
        Where(s_Line + 4);
        printf("script: hands %d,%d with weapon programs %d,%d\n",
               g_Status.equipment[0], g_Status.equipment[1],
               g_EquippedWeaponIds[0], g_EquippedWeaponIds[1]);
        return true;
    }
    if (!strcmp(cmd, "exit")) {
        Where("finished");
        fflush(NULL);
        _Exit(0);
    }
    printf("script: unknown command '%s' in line %d\n", cmd, s_Number);
    return true;
}

void TestScript_OnFrame(void) {
    static bool checked;

    if (!checked) {
        checked = true;
        if (getenv("SOTN_SCRIPT")) {
            s_File = fopen(getenv("SOTN_SCRIPT"), "r");
            if (!s_File) {
                printf("script: cannot open '%s'\n", getenv("SOTN_SCRIPT"));
            }
        }
    }
    if (!s_File) {
        return;
    }
    // "shot", "set" and the like take no time
    while (Step()) {
        bool timed = s_Frames > 0;

        s_Frames = 0;
        if (!fgets(s_Line, sizeof(s_Line), s_File)) {
            strcpy(s_Line, "exit");
        }
        s_Line[strcspn(s_Line, "\r\n")] = '\0';
        s_Number++;
        if (timed) {
            // the next command starts in the next frame
            fflush(stdout);
            return;
        }
    }
    if (++s_Frames > PATIENCE * 2) {
        printf("script: STUCK in line %d, '%s'\n", s_Number, s_Line);
        Where("stuck");
        Shot("stuck");
        fflush(NULL);
        _Exit(3);
    }
}
