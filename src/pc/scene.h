// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_SCENE_H
#define PC_SCENE_H

#include <game.h>

// The bridge towards a second renderer: everything that is on screen in one
// frame, told in terms of the game (which entity, which layer, which frame of
// which animation) and not just as GPU packets. The game logic stays in charge,
// whoever draws only reads. See scene.c for the file format.

typedef enum {
    SCENE_OWNER_NONE,   // drawn by something that is not known
    SCENE_OWNER_LAYER,  // index in SceneFrame.layers
    SCENE_OWNER_ENTITY, // index in SceneFrame.entities
    SCENE_OWNER_PRIM,   // index in g_PrimBuf, not reachable from any entity
} SceneOwner;

typedef enum {
    SCENE_PLAYER,
    SCENE_SERVANT,
    SCENE_WEAPON, // weapons, spells and everything else the player creates
    SCENE_ENEMY,
    SCENE_ITEM,
    SCENE_EFFECT,
    SCENE_SCENERY,
} SceneRole;

typedef enum {
    SCENE_RECT, // aligned to the screen: x, y [0] is top left, [3] bottom right
    SCENE_TRI,
    SCENE_QUAD, // two triangles: 0, 1, 2 and 1, 3, 2
    SCENE_LINE,
    SCENE_FILL, // like RECT, but straight into the VRAM: no offset nor clip
} SceneShape;

#define SCENE_ON_SCREEN 0 // SceneFigure.target of what goes to the screen

typedef struct {
    u8 shape;     // SceneShape
    u8 target;    // index in SceneFrame.targets
    u8 textured;  // otherwise it is just rgb
    u8 shaded;    // texture multiplied by rgb / 128, otherwise as it is
    u8 blend;     // is it semi transparent? Textured: only colors with bit 15
    u8 blendMode; // 0: half and half, 1: add, 2: subtract, 3: add a quarter
    u8 dither;
    u8 fixed;  // stuck to the screen: menus, HUD and the like
    s16 x[4]; // in the screen, with g_cameraOffsetX and Y already in
    s16 y[4];
    s16 u[4]; // in the texture page, end not included
    s16 v[4];
    u8 rgb[4][3];
    u8 window[4]; // texel = (u & [0]) | [2], (v & [1]) | [3]
    u16 tpage;    // page and depth of the texture, as the PS1 takes it
    u16 clut;     // palette, as the PS1 takes it
    s16 order;    // ordering table: the smaller is the farther
    s16 owner;    // SceneOwner
    s16 ownerIndex;
    s16 part; // nth figure of that owner
    s16 prim; // index in g_PrimBuf, -1 when it comes from a sprite or a tile
} SceneFigure;

typedef struct {
    s16 x, y, w, h;         // clip area, in the VRAM
    s16 offsetX, offsetY; // where 0, 0 of the figures is, in the VRAM
} SceneTarget;

typedef struct {
    bool visible;
    bool drawn; // in this very frame: it is hidden for a moment on arrival
    bool wrap;       // repeats every 256 pixels
    bool blend;      // see SceneFigure
    u8 blendMode;    //
    bool altPalette; // uses the second set of palettes
    s32 order;       // ordering table of the page 0. The page goes on top
    s32 scrollKind;  // how it follows the camera, only for the background
    float parallaxX, parallaxY; // 1: moves with the room, 0: stands still
    s32 scrollX, scrollY; // which pixel of the layer is on the top left corner
    s32 w, h;             // in tiles of 16x16
    s32 modeBits;         // added to the page to get SceneFigure.tpage
    const u16* tiles;     // w * h
    const TileDefinition* tileset;
} SceneLayer;

typedef struct {
    bool drawn;       // has at least a figure in this frame
    u8 role;          // SceneRole
    const char* name; // of the function that updates it
    const char* enemyName; // in the encoding of the game, NULL if not an enemy
    s32 x, y;              // in the room, 16.16
    s32 facingLeft;
    s32 firstFigure, nFigures; // counting the ones of its primitives
    const Entity* entity;
} SceneEntity;

#define SCENE_MAX_LAYERS (1 + MAX_BG_LAYER_COUNT) // the room, then backgrounds
#define SCENE_MAX_FIGURES 0x1000
#define SCENE_MAX_TARGETS 32

typedef struct {
    u32 timer;
    bool inRoom; // false: menus of the title, loading... only figures count
    s32 stageId;
    const char* stageName;
    s32 roomX, roomY;   // where the room is in the castle map
    s32 roomW, roomH;   // in pixels
    s32 cameraX, cameraY; // room pixel on the top left corner of the screen
    s32 shakeX, shakeY;   // already in the figures
    u8 background[3];     // color of the screen before anything is drawn
    SceneLayer layers[SCENE_MAX_LAYERS]; // 0 is the one the collision is for
    const u8* collision; // for every tile of layers[0].tileset
    SceneEntity entities[TOTAL_ENTITY_COUNT];
    s32 nTargets;
    SceneTarget targets[SCENE_MAX_TARGETS];
    s32 nFigures;
    SceneFigure figures[SCENE_MAX_FIGURES]; // from the farthest to the closest
    s32 nUnknown; // GPU packets that are not in here
} SceneFrame;

// Textures and palettes, as they are before the game draws this frame. What the
// figures of a target other than the screen draw is not in there yet. It waits
// for the GPU, so it is for tools: a renderer is better off with the texture
// that psyz has
const u16 (*Scene_ReadVram(void))[1024];

// Draw every frame somewhere else too. NULL to stop. It gets called once the
// game has drawn, so whatever it renders into its own textures is there
typedef void (*SceneRenderer)(const SceneFrame* frame);
void Scene_SetRenderer(SceneRenderer renderer);

// SceneRole of an entity that is alive
SceneRole Scene_GetEntityRole(int index);
// Call it when the code of the stage may have changed
void Scene_ForgetNames(void);

// 16 rows, bit 15 is the leftmost pixel: which part of that tile of the room is
// solid. x and y are in tiles
void Scene_GetTileShape(int x, int y, u16 rows[16]);

// For the game: what comes next in the render loops belongs to that owner
void Scene_Owner(int owner, int index);
// For the game: DrawOTag, once the frame got looked at
void Scene_DrawOTag(OT_TYPE* ot);

// Write scene.json and the textures in an existing directory
bool Scene_Save(const SceneFrame* frame, const char* dir);

#endif
