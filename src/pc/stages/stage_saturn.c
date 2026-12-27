// SPDX-License-Identifier: AGPL-3.0-or-later
#include <game.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef SATURN_STAGE_ROOM_TEST
#include <psyz/cd.h>
#include <psyz/gpu.h>
#include <psyz/module.h>
#include "pc.h"
#include "music/xa_config.h"
#ifdef SATURN_STAGE_HAS_BOSS
#include "boss/xa_config.h"
#endif
#endif
#include "overlay.h"
#ifndef SATURN_STAGE_ROOM_TEST
#include "../saturn/bridge.h"
#include "../saturn/guest.h"
#include "../saturn/st/satst.h"
#endif

#ifndef SATURN_STAGE_ASSET_DIR
#define SATURN_STAGE_ASSET_DIR "stage15_assets"
#endif

#include "saturn_stage_data.h"

// as many as the stages of the PS1 have: number 20 is for the familiar
static SpriteParts* s_SpriteBanks[24];
static u_long s_EmptyClut[] = {(u_long)-1};
static u_long* s_Cluts[] = {s_EmptyClut};
static GfxBank s_EmptyGfxBank = {.kind = GFX_BANK_NONE};
static GfxBank* s_GfxBanks[] = {&s_EmptyGfxBank};
static RoomDef* s_TileLayers;
static LayoutEntity* s_CurrentLayout;
static size_t s_CurrentLayoutCount;

static void Noop(void) {}

#ifndef SATURN_STAGE_ROOM_TEST
#define SATURN_STAGE_MASONRY_CLUT_SLOT 0x1FF

#define SATURN_STAGE_MASONRY_PIXEL_BYTES (24 * 16 / 2)
#define SATURN_STAGE_MASONRY_PALETTE_WORDS 16
static u8 s_SaturnStageMasonryPixels[SATURN_STAGE_MASONRY_PIXEL_BYTES]
    __attribute__((aligned(4)));
static u16 s_SaturnStageMasonryPalette[SATURN_STAGE_MASONRY_PALETTE_WORDS];
static u16 s_SaturnStageMasonryTpage;
static bool s_SaturnStageMasonryReady;
static bool s_SaturnStageMusicStarted;
static bool s_HasBossMusic;

static bool SaturnStageLoadMasonry(void) {
    s32 length;

    length = FileReadToBuf(
        SATURN_STAGE_ASSET_DIR "/masonry.chars.bin", s_SaturnStageMasonryPixels,
        0, sizeof(s_SaturnStageMasonryPixels));
    if (length != sizeof(s_SaturnStageMasonryPixels)) {
        return false;
    }
    length = FileReadToBuf(
        SATURN_STAGE_ASSET_DIR "/masonry.pal.bin", s_SaturnStageMasonryPalette,
        0, sizeof(s_SaturnStageMasonryPalette));
    return length == sizeof(s_SaturnStageMasonryPalette);
}

#ifndef SATURN_STAGE_ROOM_TEST
extern s32 g_CurCdPos;
extern XaMusicConfig g_XaMusicConfigs[];

enum {
    SATURN_STAGE_MUSIC = 0x533,
    SATURN_STAGE_MUSIC_LOOP_POINT,
    SATURN_BOSS_MUSIC,
    SATURN_BOSS_MUSIC_LOOP_POINT,
};

static void SetMusic(int id, u32 base, u32 intro, u32 loopSector, u32 loopTime,
                     int file, int channel, int volume) {
    XaMusicConfig* config = &g_XaMusicConfigs[id - 0x300];

    config[0] = (XaMusicConfig){base, intro, file, channel, volume, 0, 1};
    config[1] = (XaMusicConfig){
        base + loopSector, loopTime, file, channel, volume, 0, 0};
}

static void SaturnStageConfigureMusic(void) {
    const u32 base = 0U - (u32)g_CurCdPos;
    char path[512];
    FILE* f;

    if ((f = SaturnFile_Open(
             SATURN_STAGE_ASSET_DIR "/music/audio.cue", path, sizeof(path)))) {
        fclose(f);
        Psyz_CdSetDiskPath(path);
    }
    SetMusic(SATURN_STAGE_MUSIC, base, SATURN_XA_INTRO_VSYNC,
             SATURN_XA_LOOP_SECTOR, SATURN_XA_LOOP_VSYNC, SATURN_XA_FILE_NUMBER,
             SATURN_XA_CHANNEL, SATURN_XA_VOLUME);
#ifdef SATURN_BOSS_XA_VOLUME
    s_HasBossMusic = false;
    if ((f = SaturnFile_Open(
             SATURN_STAGE_ASSET_DIR "/boss/audio.xa", path, sizeof(path)))) {
        int first = Psyz_CdAddTrack(path);

        fclose(f);
        s_HasBossMusic = first >= 0;
        SetMusic(SATURN_BOSS_MUSIC, base + first, SATURN_BOSS_XA_INTRO_VSYNC,
                 SATURN_BOSS_XA_LOOP_SECTOR, SATURN_BOSS_XA_LOOP_VSYNC,
                 SATURN_BOSS_XA_FILE_NUMBER, SATURN_BOSS_XA_CHANNEL,
                 SATURN_BOSS_XA_VOLUME);
    }
#endif
}

// The numbers are the ones of the files of the disc: 0x12B is SD2B.PCM. A boss
// asks for its own and then for the one of the stage.
#define ORDER_SKELETON_LEADER 0x12B
void SatStage_PlayMusic(u32 order) {
    s32 music = SATURN_STAGE_MUSIC;

    INFOF("saturn: music order %08X", order);
    if (order >> 28 != 0xE) {
        return;
    }
    if ((order & 0xFFFF) == ORDER_SKELETON_LEADER) {
        if (!s_HasBossMusic) {
            return;
        }
        music = SATURN_BOSS_MUSIC;
    }
    if (music != currentMusicId) {
        // the menu stops the music, and plays this one when it closes
        currentMusicId = music;
        g_api.PlaySfx(music);
    }
}
#endif

#ifdef SATURN_STAGE_ENTITY_LABELS
static void SaturnStageDrawEntityLabels(void) {
    LayoutEntity* layout;
    DR_MODE* drawMode;
    SPRT* sprite;
    TILE* tile;
    char label[24];
    const char* character;
    s32 characterIndex;
    s32 labelLength;
    s32 layoutIndex;
    s32 screenX;
    s32 screenY;
    s32 tpage;

    if (s_CurrentLayout == NULL || g_GpuUsage.drawModes >= MAX_DRAW_MODES) {
        return;
    }

    tpage = getTPage(0, 0, 0x380, 0x100);
    drawMode = &g_CurrentBuffer->drawModes[g_GpuUsage.drawModes];
    SetDrawMode(drawMode, 0, 0, tpage, NULL);

    for (layoutIndex = 0; layoutIndex < s_CurrentLayoutCount; layoutIndex++) {
        layout = &s_CurrentLayout[layoutIndex];
        screenX = layout->posX - g_Tilemap.scrollX.i.hi;
        screenY = layout->posY - g_Tilemap.scrollY.i.hi;
        if (screenX < -32 || screenX >= DISP_STAGE_W + 32 || screenY < -16 ||
            screenY >= DISP_STAGE_H + 16) {
            continue;
        }

        labelLength = snprintf(label, sizeof(label), "%d:%d",
                               layout->entityId & 0x3FF, layout->params);
        if (labelLength <= 0) {
            continue;
        }

        if (g_GpuUsage.tile + 3 <= MAX_TILE_COUNT) {
            tile = &g_CurrentBuffer->tiles[g_GpuUsage.tile++];
            SetTile(tile);
            SetSemiTrans(tile, false);
            setRGB0(tile, 0, 0, 0);
            setXY0(tile, screenX + g_cameraOffsetX + 3,
                   screenY + g_cameraOffsetY - 5);
            setWH(tile, labelLength * 8 + 2, 10);
            AddPrim(&g_CurrentBuffer->ot[0x1EF], tile);

            tile = &g_CurrentBuffer->tiles[g_GpuUsage.tile++];
            SetTile(tile);
            SetSemiTrans(tile, false);
            setRGB0(tile, 255, 64, 64);
            setXY0(
                tile, screenX + g_cameraOffsetX - 3, screenY + g_cameraOffsetY);
            setWH(tile, 7, 1);
            AddPrim(&g_CurrentBuffer->ot[0x1F0], tile);

            tile = &g_CurrentBuffer->tiles[g_GpuUsage.tile++];
            SetTile(tile);
            SetSemiTrans(tile, false);
            setRGB0(tile, 255, 64, 64);
            setXY0(
                tile, screenX + g_cameraOffsetX, screenY + g_cameraOffsetY - 3);
            setWH(tile, 1, 7);
            AddPrim(&g_CurrentBuffer->ot[0x1F0], tile);
        }

        for (character = label; *character != '\0'; character++) {
            if (g_GpuUsage.sp >= MAX_SPRT_COUNT) {
                break;
            }
            characterIndex = (u8)*character - 0x20;
            sprite = &g_CurrentBuffer->sprite[g_GpuUsage.sp++];
            SetSprt8(sprite);
            SetSemiTrans(sprite, false);
            SetShadeTex(sprite, true);
            setRGB0(sprite, 128, 128, 128);
            sprite->x0 =
                screenX + 4 + (character - label) * 8 + g_cameraOffsetX;
            sprite->y0 = screenY - 4 + g_cameraOffsetY;
            sprite->u0 = (characterIndex & 0xF) * 8;
            sprite->v0 = (characterIndex >> 4) * 8;
            sprite->clut = getClut(0x380, 0x180);
            AddPrim(&g_CurrentBuffer->ot[0x1F0], sprite);
        }
    }

    AddPrim(&g_CurrentBuffer->ot[0x1F0], drawMode);
    g_GpuUsage.drawModes++;
}
#endif

static s32 SaturnStageCurrentRoom(void) {
    s32 room;

    for (room = 0; room < LEN(s_SaturnStageRoomBounds); room++) {
        if (g_Tilemap.left == s_SaturnStageRoomBounds[room][0] &&
            g_Tilemap.top == s_SaturnStageRoomBounds[room][1] &&
            g_Tilemap.right == s_SaturnStageRoomBounds[room][2] &&
            g_Tilemap.bottom == s_SaturnStageRoomBounds[room][3]) {
            return room;
        }
    }
    return -1;
}

#endif

#ifdef SATURN_STAGE_NATIVE_8X8
#define SATURN_STAGE_NATIVE_LAYERS 3
#define SATURN_STAGE_NATIVE_CHARS_SIZE                                         \
    (SATURN_STAGE_MAX_LAYER_PAGES * 256 * 256 / 2)
#define SATURN_STAGE_NATIVE_MAP_WORDS (360 * 64 + 2)
#define SATURN_STAGE_NATIVE_PAL_WORDS (16 * 16)
#define SATURN_STAGE_CHAR_SIZE 8
#define SATURN_STAGE_ATLAS_COLUMNS 31
#define SATURN_STAGE_PAGE_CHARS                                                \
    (SATURN_STAGE_ATLAS_COLUMNS * SATURN_STAGE_ATLAS_COLUMNS)
#define SATURN_STAGE_PAGE_BYTES (256 * 256 / 2)
#define SATURN_STAGE_MAX_LAYER_PAGES 2
#define SATURN_STAGE_MAX_ROOM_PAGES 4
#define SATURN_STAGE_PAGE_VRAM_X 0x200
#define SATURN_STAGE_PAGE_VRAM_W 0x40
#define SATURN_STAGE_SATURN_W 320
#define SATURN_STAGE_TO_SATURN_X(x) ((x) * SATURN_STAGE_SATURN_W / DISP_STAGE_W)
#define SATURN_STAGE_GRID_OPCODE 0x04u

typedef struct {
    u_long chars[SATURN_STAGE_NATIVE_CHARS_SIZE / sizeof(u_long)];
    u16 map[SATURN_STAGE_NATIVE_MAP_WORDS];
    u16 palettes[SATURN_STAGE_NATIVE_PAL_WORDS];
    u16 cluts[16];
    u16 tpages[SATURN_STAGE_MAX_LAYER_PAGES];
    s32 pageCount;
    u8 characterVisible[SATURN_STAGE_MAX_LAYER_PAGES * SATURN_STAGE_PAGE_CHARS];
    s32 paletteCount;
    u16 width;
    u16 height;
} SaturnStageNativeLayer;

typedef struct {
    O_TAG;
    u_long code[1];
} SaturnStageGridCommand;

#ifdef SATURN_STAGE_ROOM_TEST
#define g_WideMargin 0
#define Wide_Shift() 0
#endif
// the columns that show, which are more in the wide screen, see wide.c
#define SATURN_STAGE_LEFT (-g_WideMargin - Wide_Shift() - (g_WideMargin ? 4 : 0))
#define SATURN_STAGE_RIGHT                                                     \
    (DISP_STAGE_W + g_WideMargin - Wide_Shift() + (g_WideMargin ? 4 : 0))

static SaturnStageNativeLayer s_NativeLayers[SATURN_STAGE_NATIVE_LAYERS];
static SaturnStageGridCommand s_GridCommands[2][SATURN_STAGE_NATIVE_LAYERS][2];
// The polygons of the game are prepared once and only filled in afterwards, so
// they cannot be borrowed for another kind.
#define SATURN_STAGE_MAX_BLOCKS                                                \
    (SATURN_STAGE_NATIVE_LAYERS * (SATURN_STAGE_SATURN_W / 8 + 18) *           \
     (DISP_STAGE_H / 8 + 1))
static POLY_FT4 s_Blocks[2][SATURN_STAGE_MAX_BLOCKS];
static s32 s_BlockCount;
static s32 s_NativeRoom = -1;
static bool s_NativeReady;

static bool SaturnStageLoadNativeLayer(s32 room, s32 layer) {
    SaturnStageNativeLayer* native = &s_NativeLayers[layer];
    char path[256];
    s32 length;
    s32 entryCount;

    snprintf(path, sizeof(path),
             SATURN_STAGE_ASSET_DIR "/native_room%d_layer%d.chars.bin", room,
             layer);
    length = FileReadToBuf(path, native->chars, 0, sizeof(native->chars));
    if (length <= 0 || length % SATURN_STAGE_PAGE_BYTES) {
        return false;
    }
    native->pageCount = length / SATURN_STAGE_PAGE_BYTES;

    snprintf(path, sizeof(path),
             SATURN_STAGE_ASSET_DIR "/native_room%d_layer%d.pal.bin", room,
             layer);
    length = FileReadToBuf(path, native->palettes, 0, sizeof(native->palettes));
    if (length <= 0 || (length & 0x1)) {
        return false;
    }
    native->paletteCount = length / (16 * sizeof(u16));
    if (native->paletteCount > 16) {
        native->paletteCount = 16;
    }
    {
        const u8* pixels = (const u8*)native->chars;
        s32 character;
        s32 row;
        s32 byte;
        for (character = 0; character < LEN(native->characterVisible);
             character++) {
            native->characterVisible[character] = 0;
            for (row = 0; row < 8 && !native->characterVisible[character];
                 row++) {
                s32 index = character % SATURN_STAGE_PAGE_CHARS;
                s32 offset =
                    character / SATURN_STAGE_PAGE_CHARS *
                        SATURN_STAGE_PAGE_BYTES +
                    (index / SATURN_STAGE_ATLAS_COLUMNS * 8 + row) * 128 +
                    index % SATURN_STAGE_ATLAS_COLUMNS * 4;
                for (byte = 0; byte < 4; byte++) {
                    if (pixels[offset + byte] != 0) {
                        native->characterVisible[character] = 1;
                        break;
                    }
                }
            }
        }
    }
    snprintf(path, sizeof(path),
             SATURN_STAGE_ASSET_DIR "/native_room%d_layer%d.map.bin", room,
             layer);
    length = FileReadToBuf(path, native->map, 0, sizeof(native->map));
    if (length < 4 || (length & 0x1)) {
        return false;
    }
    native->width = native->map[0];
    native->height = native->map[1];
    entryCount = native->width * native->height;
    if (native->width == 0 || native->height == 0 ||
        entryCount > SATURN_STAGE_NATIVE_MAP_WORDS - 2 ||
        length < (entryCount + 2) * sizeof(u16)) {
        return false;
    }
    return true;
}

static bool SaturnStageLoadNativeRoom(s32 room) {
    RECT paletteRect;
    SaturnStageNativeLayer* native;
    s32 layer;
    s32 palette;
    s32 paletteSlot;
    s32 page;
    s32 vramPage = 0;

    s_NativeReady = false;
    s_NativeRoom = room;
    for (layer = 0; layer < SATURN_STAGE_NATIVE_LAYERS; layer++) {
        if (!SaturnStageLoadNativeLayer(room, layer)) {
            return false;
        }
    }

    for (layer = 0; layer < SATURN_STAGE_NATIVE_LAYERS; layer++) {
        native = &s_NativeLayers[layer];
        for (page = 0; page < native->pageCount; page++, vramPage++) {
            if (vramPage >= SATURN_STAGE_MAX_ROOM_PAGES) {
                return false;
            }
            native->tpages[page] = LoadTPage(
                &native->chars[page * SATURN_STAGE_PAGE_BYTES / sizeof(u_long)],
                0, 0,
                SATURN_STAGE_PAGE_VRAM_X + vramPage * SATURN_STAGE_PAGE_VRAM_W,
                0, 0x100, 0x100);
        }
    }
    for (layer = 0; layer < SATURN_STAGE_NATIVE_LAYERS; layer++) {
        native = &s_NativeLayers[layer];
        for (palette = 0; palette < native->paletteCount; palette++) {
            paletteSlot = layer * 16 + palette;
            paletteRect.x = 0x300 + (paletteSlot & 0xF) * 16;
            paletteRect.y = 0xF0 + (paletteSlot >> 4);
            paletteRect.w = 16;
            paletteRect.h = 1;
            native->cluts[palette] =
                LoadClut2((u_long*)&native->palettes[palette * 16],
                          paletteRect.x, paletteRect.y);
        }
    }
    s_NativeReady = true;
    return true;
}

static void SaturnStageDrawNativeBlock(
    SaturnStageNativeLayer* native, s32 order, s32 mapX, s32 mapY,
    s32 blockWidth, s32 blockHeight, s32 x0, s32 y0, s32 x1, bool flip) {
    POLY_FT4* poly;
    u16 pnd;
    u16 character;
    u16 palette;
    s32 index;
    u8 u0;
    u8 u1;
    u8 v0;
    u8 v1;
    bool blockVisible = false;
    s32 dx;
    s32 dy;

    if (x1 <= SATURN_STAGE_TO_SATURN_X(SATURN_STAGE_LEFT) ||
        x0 >= SATURN_STAGE_TO_SATURN_X(SATURN_STAGE_RIGHT) ||
        y0 <= -blockHeight * 8 ||
        y0 >= DISP_STAGE_H || s_BlockCount >= SATURN_STAGE_MAX_BLOCKS) {
        return;
    }
    pnd = native->map[2 + mapY * native->width + mapX];
    character = pnd & 0xFFF;
    palette = pnd >> 12;
    if (palette >= native->paletteCount) {
        return;
    }
    for (dy = 0; dy < blockHeight && !blockVisible; dy++) {
        for (dx = 0; dx < blockWidth; dx++) {
            u16 member =
                native->map[2 + (mapY + dy) * native->width + mapX + dx];
            if (native->characterVisible[member & 0xFFF]) {
                blockVisible = true;
                break;
            }
        }
    }
    if (!blockVisible) {
        return;
    }

    if (character >= native->pageCount * SATURN_STAGE_PAGE_CHARS) {
        return;
    }
    index = character % SATURN_STAGE_PAGE_CHARS;
    u0 = index % SATURN_STAGE_ATLAS_COLUMNS * SATURN_STAGE_CHAR_SIZE;
    v0 = index / SATURN_STAGE_ATLAS_COLUMNS * SATURN_STAGE_CHAR_SIZE;
    u1 = u0 + blockWidth * SATURN_STAGE_CHAR_SIZE;
    if (flip) {
        u1 = u0;
        u0 += blockWidth * SATURN_STAGE_CHAR_SIZE;
    }
    v1 = v0 + blockHeight * SATURN_STAGE_CHAR_SIZE;

    poly = &s_Blocks[g_CurrentBuffer == &g_GpuBuffers[0] ? 0 : 1]
                    [s_BlockCount++];
    setPolyFT4(poly);
    setShadeTex(poly, true);
    setSemiTrans(poly, false);
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->x0 = poly->x2 = x0 + SATURN_STAGE_TO_SATURN_X(g_cameraOffsetX);
    poly->x1 = poly->x3 = x1 + SATURN_STAGE_TO_SATURN_X(g_cameraOffsetX);
    poly->y0 = poly->y1 = y0 + g_cameraOffsetY;
    poly->y2 = poly->y3 = y0 + blockHeight * 8 + g_cameraOffsetY;
    poly->u0 = poly->u2 = u0;
    poly->u1 = poly->u3 = u1;
    poly->v0 = poly->v1 = v0;
    poly->v2 = poly->v3 = v1;
    poly->tpage = native->tpages[character / SATURN_STAGE_PAGE_CHARS];
    poly->clut = native->cluts[palette];
    AddPrim(&g_CurrentBuffer->ot[order], poly);
}

static int SaturnStageGridCommandHandler(
    const u_long* words, int available, void* userdata) {
    (void)userdata;
    if (available < 1 ||
        Psyz_GpuSetHorizontalGrid(words[0] & 0xFFFF, DISP_STAGE_W) < 0) {
        return 0;
    }
    return 1;
}

static void SaturnStageAddGridCommand(
    SaturnStageGridCommand* command, s32 order, u32 sourceWidth) {
    setlen(command, 1);
    command->code[0] = (SATURN_STAGE_GRID_OPCODE << 24) | sourceWidth;
    AddPrim(&g_CurrentBuffer->ot[order], command);
}

static void SaturnStageDrawNativeLayer(s32 layer, s32 order, bool wrap) {
    SaturnStageNativeLayer* native = &s_NativeLayers[layer];
    SaturnStageGridCommand* grid =
        s_GridCommands[g_CurrentBuffer == &g_GpuBuffers[0] ? 0 : 1][layer];
    s32 scrollX = SATURN_STAGE_TO_SATURN_X(g_Tilemap.scrollX.i.hi);
    s32 scrollY = g_Tilemap.scrollY.i.hi;
    s32 startX;
    s32 startY;
    s32 endX;
    s32 endY;
    s32 logicalX;
    s32 logicalY;
    s32 mapX;
    s32 mapY;
    s32 x0;
    s32 y0;
    bool flip;

    if (layer == 1) {
        // it stays where it is when the picture slides
        scrollX = SATURN_STAGE_TO_SATURN_X(Wide_Shift());
        scrollY = 10;
    }
    if (wrap) {
        scrollY %= native->height * SATURN_STAGE_CHAR_SIZE;
        if (scrollY < 0) {
            scrollY += native->height * SATURN_STAGE_CHAR_SIZE;
        }
    }
    SaturnStageAddGridCommand(&grid[1], order, DISP_STAGE_W);
    startX = (scrollX + SATURN_STAGE_TO_SATURN_X(SATURN_STAGE_LEFT)) >> 3;
    startY = scrollY / SATURN_STAGE_CHAR_SIZE;
    endX = startX +
           SATURN_STAGE_TO_SATURN_X(SATURN_STAGE_RIGHT - SATURN_STAGE_LEFT) /
               SATURN_STAGE_CHAR_SIZE +
           1;
    endY = startY + DISP_STAGE_H / SATURN_STAGE_CHAR_SIZE;
    for (logicalY = startY; logicalY <= endY; logicalY++) {
        mapY = wrap ? logicalY % native->height : logicalY;
        if (mapY < 0 || mapY >= native->height) {
            continue;
        }
        y0 = logicalY * SATURN_STAGE_CHAR_SIZE - scrollY;
        for (logicalX = startX; logicalX <= endX; logicalX++) {
            mapX = logicalX;
            // the sky is one screen wide: past it comes its reflection
            flip = wrap && (mapX < 0 || mapX >= native->width);
            if (flip) {
                mapX = mapX < 0 ? -1 - mapX : native->width * 2 - 1 - mapX;
            }
            if (mapX < 0 || mapX >= native->width) {
                continue;
            }
            x0 = logicalX * SATURN_STAGE_CHAR_SIZE - scrollX;
            SaturnStageDrawNativeBlock(native, order, mapX, mapY, 1, 1, x0, y0,
                                       x0 + SATURN_STAGE_CHAR_SIZE, flip);
        }
    }
    SaturnStageAddGridCommand(&grid[0], order, SATURN_STAGE_SATURN_W);
}

static void SaturnStageDrawBackScreen(void) {
    enum {
        BACKDROP_PRIORITY = 0x10,
        BACKDROP_RED = 0x31,
        BACKDROP_GREEN = 0x00,
        BACKDROP_BLUE = 0x29,
    };
    TILE* tile;

    if (g_GpuUsage.tile >= MAX_TILE_COUNT) {
        return;
    }
    tile = &g_CurrentBuffer->tiles[g_GpuUsage.tile++];
    SetTile(tile);
    SetSemiTrans(tile, false);
    setRGB0(tile, BACKDROP_RED, BACKDROP_GREEN, BACKDROP_BLUE);
    setXY0(tile, g_cameraOffsetX + SATURN_STAGE_LEFT, g_cameraOffsetY);
    setWH(tile, SATURN_STAGE_RIGHT - SATURN_STAGE_LEFT, DISP_STAGE_H);
    AddPrim(&g_CurrentBuffer->ot[BACKDROP_PRIORITY], tile);
}

static bool SaturnStageRenderLayers(void) {
    s32 room = SaturnStageCurrentRoom();

    if (room < 0) {
        return false;
    }
    if (room != s_NativeRoom && !SaturnStageLoadNativeRoom(room)) {
        return false;
    }
    if (!s_NativeReady) {
        return false;
    }
    if (g_Tilemap.hideTimer > 0) {
        g_Tilemap.hideTimer--;
        return true;
    }

    if (room < SATURN_STAGE_ORDINARY_ROOMS) {
#if SATURN_STAGE_HAS_BACK_SCREEN
        SaturnStageDrawBackScreen();
#endif
        SaturnStageDrawNativeLayer(1, 0x20, true);
    }
    SaturnStageDrawNativeLayer(2, 0x40, false);
    SaturnStageDrawNativeLayer(
        0, room >= SATURN_STAGE_ORDINARY_ROOMS ? 0xA0 : 0x60, false);
#ifdef SATURN_STAGE_ENTITY_LABELS
    SaturnStageDrawEntityLabels();
#endif
    return true;
}

static bool SaturnStageRender(void) {
    bool drawn;

    s_BlockCount = 0;
    drawn = SaturnStageRenderLayers();

#ifndef SATURN_STAGE_ROOM_TEST
    SatBridge_Draw();
#endif
    return drawn;
}
#endif

#ifndef SATURN_STAGE_ROOM_TEST
static void EntitySaturnStageMasonry(Entity* self) {
    static const s8 offsetsX[3] = {-14, 2, 18};
    Primitive* prim;
    s32 column;
    s32 primIndex;
    s32 row;
    s32 rows;

    if (!s_SaturnStageMasonryReady) {
        return;
    }
    rows = (self->params & 2) ? 6 : 2;
    g_ClutIds[SATURN_STAGE_MASONRY_CLUT_SLOT] = getClut(0x3F0, 0xF3);
    if (self->step == 0) {
        primIndex = g_api.AllocPrimitives(PRIM_GT4, rows * 3);
        if (primIndex == -1) {
            return;
        }
        self->primIndex = primIndex;
        self->flags |= FLAG_HAS_PRIMS;
        self->step = 1;
    }

    prim = &g_PrimBuf[self->primIndex];
    for (row = 0; row < rows; row++) {
        for (column = 0; column < 3; column++, prim = prim->next) {
            s32 centerX = self->posX.i.hi + offsetsX[column];
            s32 centerY = self->posY.i.hi - 8 - row * 16;

            prim->tpage = s_SaturnStageMasonryTpage;
            prim->clut = SATURN_STAGE_MASONRY_CLUT_SLOT;
            prim->u0 = prim->u2 = 0;
            prim->u1 = prim->u3 = 24;
            prim->v0 = prim->v1 = 0;
            prim->v2 = prim->v3 = 16;
            prim->x0 = prim->x2 = centerX - 10;
            prim->x1 = prim->x3 = centerX + 9;
            prim->y0 = prim->y1 = centerY - 8;
            prim->y2 = prim->y3 = centerY + 8;
            prim->priority = 0x80;
            prim->drawMode = DRAW_UNK02;
        }
    }
}

// Pillars that close the sides of the save room. In the rooms between stages the
// same kind of entity has nothing to show.
static void EntitySaturnStageSide(Entity* self) {
    if (SaturnStageCurrentRoom() == SATURN_STAGE_SAVE_ROOM) {
        EntitySaturnStageMasonry(self);
    }
}

// the game itself runs what this one does on the Saturn: coffin and loading
static void EntitySaturnStageSpecialController(Entity* self) { self->step = 1; }

void Update(void);
void UpdateStageEntities(void);
void HitDetection(void);
void UpdateRoomPosition(void);
void InitRoomEntities(s32 objLayoutId);
void EntityExplosion(Entity* self);
void EntityPrizeDrop(Entity* self);
void EntityDamageDisplay(Entity* self);
void EntityRedDoor(Entity* self);
void EntityIntenseExplosion(Entity* self);
void EntitySoulStealOrb(Entity* self);
void EntityRoomForeground(Entity* self);
void EntityStageNamePopup(Entity* self);
void EntityEquipItemDrop(Entity* self);
void EntityRelicOrb(Entity* self);
void EntityPersistentItemDrop(Entity* self);
void EntityEnemyBlood(Entity* self);
void EntityMessageBox(Entity* self);
extern u16 g_RedDoorTiles[2][8];
extern PfnEntityUpdate* PfnEntityUpdates;
extern LayoutEntity** g_pStObjLayoutHorizontal;
extern LayoutEntity** g_pStObjLayoutVertical;

PfnEntityUpdate EntityUpdates[0x80];
#define SATURN_STAGE_LAYOUTS LEN(s_SaturnStageObjLayouts)
static LayoutEntity* s_LayoutsByX[SATURN_STAGE_LAYOUTS];
static LayoutEntity* s_LayoutsByY[SATURN_STAGE_LAYOUTS];
static LayoutEntity s_NoLayout[] = {{0xFFFE, 0xFFFE}, {0xFFFF, 0xFFFF}};

// The Saturn draws the frame of the save and loading rooms by the castle that it
// is in, the PS1 has three more kinds of it for the inverted one
static void EntitySaturnStageForeground(Entity* self) {
    if (!self->step && g_StageId & STAGE_INVERTEDCASTLE_FLAG) {
        self->params += 3;
    }
    EntityRoomForeground(self);
}

// What is dropped inside of the ground goes away. The Venus Man Trap walks with
// its feet on the first dot of it, so in the Saturn it takes the shield along.
static void LiftDrop(Entity* self) {
    Collider collider;

    if (self->step != 1) {
        return;
    }
    g_api.CheckCollision(self->posX.i.hi, self->posY.i.hi, &collider, 0);
    if (collider.effects & EFFECT_NOTHROUGH_PLUS) {
        g_api.CheckCollision(
            self->posX.i.hi, self->posY.i.hi - 1, &collider, 0);
        if (!(collider.effects & EFFECT_NOTHROUGH_PLUS)) {
            self->posY.i.hi--;
        }
    }
}
static void EntitySaturnStagePrizeDrop(Entity* self) {
    LiftDrop(self);
    EntityPrizeDrop(self);
}
static void EntitySaturnStageItemDrop(Entity* self) {
    LiftDrop(self);
    EntityEquipItemDrop(self);
}

static void SaturnStageSetUpdates(void) {
    static const PfnEntityUpdate common[] = {
        EntitySaturn, // what candles are made of changes with the stage
        EntityExplosion,
        EntitySaturnStagePrizeDrop,
        EntityDamageDisplay,
        EntityRedDoor,
        EntityIntenseExplosion,
        EntitySoulStealOrb,
        EntitySaturnStageForeground,
        EntityStageNamePopup, // the Saturn has none in the inverted castle
        EntitySaturnStageItemDrop,
        EntityRelicOrb,
        EntityPersistentItemDrop,
        EntityEnemyBlood,
        EntityMessageBox,
        EntitySaturnStageSide,
        EntitySaturnStageSpecialController,
    };
    s32 i;

    for (i = 0; i < LEN(EntityUpdates); i++) {
        EntityUpdates[i] = i < LEN(common) ? common[i] : EntitySaturn;
    }
    PfnEntityUpdates = EntityUpdates;
}

static int SaturnStageCompareX(const void* a, const void* b) {
    return ((const LayoutEntity*)a)->posX - ((const LayoutEntity*)b)->posX;
}
static int SaturnStageCompareY(const void* a, const void* b) {
    return ((const LayoutEntity*)a)->posY - ((const LayoutEntity*)b)->posY;
}

// the lists that place entities as the camera goes, with a mark at both ends
static void SaturnStageSetLayouts(void) {
    LayoutEntity* list;
    size_t count;
    s32 i, axis;

    for (i = 0; i < SATURN_STAGE_LAYOUTS; i++) {
        count = s_SaturnStageObjLayoutCounts[i];
        for (axis = 0; axis < 2; axis++) {
            list = calloc(count + 2, sizeof(*list));
            if (list == NULL || s_SaturnStageObjLayouts[i] == NULL) {
                free(list);
                list = s_NoLayout;
            } else {
                list[0] = s_NoLayout[0];
                memcpy(&list[1], s_SaturnStageObjLayouts[i],
                       count * sizeof(*list));
                qsort(&list[1], count, sizeof(*list),
                      axis ? SaturnStageCompareY : SaturnStageCompareX);
                list[count + 1] = s_NoLayout[1];
            }
            (axis ? s_LayoutsByY : s_LayoutsByX)[i] = list;
        }
    }
    g_pStObjLayoutHorizontal = s_LayoutsByX;
    g_pStObjLayoutVertical = s_LayoutsByY;
}

static void SaturnStageFreeLayouts(void) {
    s32 i;

    for (i = 0; i < SATURN_STAGE_LAYOUTS; i++) {
        if (s_LayoutsByX[i] != s_NoLayout) {
            free(s_LayoutsByX[i]);
        }
        if (s_LayoutsByY[i] != s_NoLayout) {
            free(s_LayoutsByY[i]);
        }
        s_LayoutsByX[i] = s_LayoutsByY[i] = NULL;
    }
}

// Closed doors are walls made of four tiles. What the tiles look like does not
// matter here, only that they are solid.
static void SaturnStageSetDoorTiles(void) {
    s32 tile, i;

    if (g_Tilemap.tileDef == NULL) {
        return;
    }
    for (tile = 0; tile < 0x1000; tile++) {
        if (g_Tilemap.tileDef->collision[tile] == 3) {
            break;
        }
    }
    for (i = 0; i < 4; i++) {
        g_RedDoorTiles[0][i] = g_RedDoorTiles[1][i] = tile < 0x1000 ? tile : 0;
    }
}

static void SaturnStageUpdate(void) {
    if (!s_SaturnStageMusicStarted) {
        s_SaturnStageMusicStarted = true;
        g_api.PlaySfx(SATURN_STAGE_MUSIC);
    }
    SatBridge_BeginFrame();
    Update();
    SatBridge_EndFrame();
}

static void SaturnStageUpdateEntities(void) {
    SatBridge_BeginFrame();
    UpdateStageEntities();
    SatBridge_EndFrame();
}

static void SaturnStageInitRoomEntities(s32 layoutId) {
    s_CurrentLayout = layoutId >= 0 && layoutId < SATURN_STAGE_LAYOUTS
                          ? s_SaturnStageObjLayouts[layoutId]
                          : NULL;
    s_CurrentLayoutCount =
        s_CurrentLayout ? s_SaturnStageObjLayoutCounts[layoutId] : 0;
    SaturnStageSetDoorTiles();
    SatBridge_InitRoom();
    InitRoomEntities(layoutId);
}
#else
static void SaturnStageUpdate(void) {}
static void SaturnStageInitRoomEntities(s32 layoutId) { (void)layoutId; }
#define SaturnStageUpdateEntities Noop
#define HitDetection Noop
#define UpdateRoomPosition Noop
#endif

Overlay g_Overlay = {
    .Update = SaturnStageUpdate,
    .HitDetection = HitDetection,
    .UpdateRoomPosition = UpdateRoomPosition,
    .InitRoomEntities = SaturnStageInitRoomEntities,
    .rooms = s_SaturnStageRooms,
    .spriteBanks = s_SpriteBanks,
    .cluts = s_Cluts,
    .objLayoutHorizontal = s_SaturnStageObjLayouts,
    .tileLayers = s_SaturnStageTileLayers,
    .gfxBanks = s_GfxBanks,
    .UpdateStageEntities = SaturnStageUpdateEntities,
};

void Psyz_ModuleStart(void* param) {
    Overlay* o = param;

#ifdef SATURN_STAGE_NATIVE_8X8
    Psyz_GpuRegisterCommandHandler(
        SATURN_STAGE_GRID_OPCODE, SaturnStageGridCommandHandler, NULL);
#endif
    s_CurrentLayout = NULL;
    s_CurrentLayoutCount = 0;
    s_TileLayers = g_Overlay.tileLayers;
#ifndef SATURN_STAGE_ROOM_TEST
    if (!PcLoadStageChr(SATURN_STAGE_ASSET_DIR "/F_STAGE.BIN")) {
        ERRORF("could not load Stage 15 graphics");
    }
    SaturnStageSetUpdates();
    SaturnStageSetLayouts();
    SatBridge_Start(SATURN_STAGE_SOURCE, SATURN_STAGE_ID);
    SatSound_Load(SATURN_STAGE_ASSET_DIR "/sounds.bin");
    SaturnStageConfigureMusic();
    s_SaturnStageMusicStarted = false;
    s_SaturnStageMasonryReady = SaturnStageLoadMasonry();
    if (s_SaturnStageMasonryReady) {
        s_SaturnStageMasonryTpage = LoadTPage(
            (u_long*)s_SaturnStageMasonryPixels, 0, 0, 0x300, 0, 24, 16);
        g_ClutIds[SATURN_STAGE_MASONRY_CLUT_SLOT] =
            LoadClut2((u_long*)s_SaturnStageMasonryPalette, 0x3F0, 0xF3);
    }
#endif

    memcpy(o, &g_Overlay, sizeof(Overlay));
#ifdef SATURN_STAGE_NATIVE_8X8
    s_NativeRoom = -1;
    s_NativeReady = false;
    g_PcStageLayerRenderer = SaturnStageRender;
#endif
}

void Psyz_ModuleStop(void) {
#ifdef SATURN_STAGE_NATIVE_8X8
    Psyz_GpuRegisterCommandHandler(SATURN_STAGE_GRID_OPCODE, NULL, NULL);
#endif
#ifndef SATURN_STAGE_ROOM_TEST
    SatBridge_Stop();
    SatSound_Stop();
    SaturnStageFreeLayouts();
    Psyz_CdSetDiskPath(g_GameParams.diskPath);
#endif
}
