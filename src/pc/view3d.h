// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_VIEW3D_H
#define PC_VIEW3D_H

#include <stdbool.h>

struct SDL_GPUDevice;

// See view3d.c. All of these can be called at any time
void View3D_Init(struct SDL_GPUDevice* device);
void View3D_Destroy(void);
void View3D_Toggle(void);    // 2D or 3D
void View3D_NextAngle(void); // from the front, or an angle to show it off
bool View3D_IsShowing(void); // 3D on the screen, not the 2D picture
void View3D_OnFrame(int now);

#endif
