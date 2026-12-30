// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_ART_TEXT_H
#define PC_ART_TEXT_H

#include <SDL3/SDL.h>
#include <game.h>
#include "art_json.h"

// Letters that each have a width of their own, and frames of any size: for
// dialogart.c and menuart.c, which say how both are in the effects.json.

#define ART_FIRST_CODE 0x20 // ASCII
#define ART_CODE_COUNT 0x60

typedef struct {
    bool isHere;
    float uv[4];  // in fractions: left, top, right and bottom
    float box[4]; // from the pen, in points of the game
    float advance;
} ArtLetter;

typedef struct {
    SDL_GPUTexture *picture, *shadow; // the shadows go under all the letters
    float base; // from the top of the line to where the letters stand
    float space;
    float dim[2][3]; // what makes the letters of two other colors
    ArtLetter letters[ART_CODE_COUNT];
} ArtFont;

typedef struct {
    SDL_GPUTexture* picture;
    float size[2];
    float out[4]; // how much of it is out of what it is around
    float slice[4]; // of each side, what is not stretched
} ArtFrame;

// Where a rectangle (left, top, right and bottom) goes when it is turned: the
// corners that it has there, in the order of POLY_GT4
typedef struct {
    float from[4], x[4], y[4];
} ArtPlace;

// How to draw it: a color for the letters, how much of them is gone and what
// can be drawn on (left, top, right and bottom), or NULL
typedef struct {
    const float* tint;
    float fade;
    const float* clip;
    float size; // how many times as big the letters are, or zero for one
    const ArtPlace* place; // or NULL. The clip is before that
} ArtStyle;

// "stages":["no3","np3"], as the folders of the rooms are called: what has it is
// only read when the player gets to one of them. With "player":"maria" it is also
// there wherever the player is Maria. Without any of the two, always
#define ART_STAGES 8
#define ART_STAGE_NAME 16
typedef struct {
    char names[ART_STAGES][ART_STAGE_NAME];
    int count;
    bool isOfMaria;
} ArtStages;
// False if it is not right
bool ArtText_ReadStages(const Json* value, ArtStages* stages);
bool ArtText_IsAlways(const ArtStages* stages);
bool ArtText_IsOfStage(
    const ArtStages* stages, const char* name, bool isMaria);

bool ArtText_ReadNumbers(const Json* list, float* to, int count);
// size and mean can be NULL. mean is the color of it, where it is opaque
SDL_GPUTexture* ArtText_ReadPicture(
    SDL_GPUDevice* gpu, const char* folder, const Json* file, int size[2],
    float mean[3]);
bool ArtText_ReadFont(
    SDL_GPUDevice* gpu, const char* folder, const Json* value, ArtFont* font);
// With "slice" and "anchor". inside is the size of what is around in the PNG,
// or NULL if it is as far from the right and bottom as from the left and top
bool ArtText_ReadFrame(SDL_GPUDevice* gpu, const char* folder,
                       const Json* value, const Json* picture,
                       const float inside[2], ArtFrame* frame);
void ArtText_FreeFont(SDL_GPUDevice* gpu, ArtFont* font);

// The next letter of a string in Shift JIS, as ASCII. Zero for what is not known
int ArtText_ReadCode(const u8** s);

bool ArtText_Has(const ArtFont* font, int code);
// How much the pen goes on
float ArtText_GetAdvance(const ArtFont* font, int code);
// These go between EffectArt_Begin and EffectArt_End. False if there is no
// place for it, but not when it is out of the clip.
bool ArtText_AddLetter(const ArtFont* font, SDL_GPUTexture* picture, int code,
                       float x, float y, const ArtStyle* style);
bool ArtText_AddPicture(SDL_GPUTexture* picture, const float box[4],
                        const float uv[4], const ArtStyle* style);
bool ArtText_AddFrame(
    const ArtFrame* frame, const float inside[4], const ArtStyle* style);

#endif
