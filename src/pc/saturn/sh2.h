// SPDX-License-Identifier: AGPL-3.0-or-later
// Interpreter for the SH-2, the CPU of the Saturn. It exists to run the entity
// code of the four stages that only the Saturn has, straight from the disc of
// the player, until each of those functions is available in C.
#ifndef PC_SATURN_SH2_H
#define PC_SATURN_SH2_H

#include <stdbool.h>
#include <stdint.h>

#define SH2_WORK_RAM_H 0x06000000u
#define SH2_WORK_RAM_L 0x00200000u
#define SH2_VDP1_RAM 0x05C00000u
#define SH2_VDP2_RAM 0x05E00000u
#define SH2_VDP2_COLOR 0x05F00000u

typedef struct {
    uint32_t r[16];
    uint32_t pc, pr, gbr, vbr, mach, macl;
    uint32_t t, s, q, m, imask;
} Sh2;

extern Sh2 g_Sh2;

// memory is kept in the byte order of the Saturn
uint8_t* Sh2_Ptr(uint32_t addr);
uint32_t Sh2_Read8(uint32_t addr);
uint32_t Sh2_Read16(uint32_t addr);
uint32_t Sh2_Read32(uint32_t addr);
void Sh2_Write8(uint32_t addr, uint32_t v);
void Sh2_Write16(uint32_t addr, uint32_t v);
void Sh2_Write32(uint32_t addr, uint32_t v);

void Sh2_Reset(void);
// Run this host function instead of the code at that address. Arguments are in
// r[4] to r[7], the result goes in r[0].
typedef void (*Sh2Hook)(void);
void Sh2_SetHook(uint32_t addr, Sh2Hook hook);
// The same, but the Saturn code at that address runs too, after it.
void Sh2_SetWatch(uint32_t addr, Sh2Hook hook);
// Call a function and wait for it to return. False when it went off the rails:
// the reason is printed and the caller must give up on what it was doing.
bool Sh2_Call(uint32_t addr, uint32_t a, uint32_t b, uint32_t c, uint32_t d);

#endif
