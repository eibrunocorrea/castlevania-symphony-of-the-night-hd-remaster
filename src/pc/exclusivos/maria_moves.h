// SPDX-License-Identifier: AGPL-3.0-or-later
// The moves of the Maria of the Saturn, see maria_moves.c
#ifndef PC_EXCLUSIVOS_MARIA_MOVES_H
#define PC_EXCLUSIVOS_MARIA_MOVES_H

// numbers that hers leave free
#define PL_S_KICK PL_S_29
#define PL_S_DIVE_KICK PL_S_30
#define E_MARIA_MOVES E_DUMMY_51

int MariaMoves_IsOn(void);
void MariaMoves_Init(void);
void MariaMoves_Update(void);
int MariaMoves_GetPoseCount(void);
int MariaMoves_JumpAgain(void);
int MariaMoves_IsKickLow(void);
void MariaMoves_StepKick(void);
void MariaMoves_StepDive(void);
void MariaMoves_Entity(Entity* self);

#endif
