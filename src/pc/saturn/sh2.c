// SPDX-License-Identifier: AGPL-3.0-or-later
#include "sh2.h"
#include <stdio.h>
#include <string.h>

#define RAM_SIZE 0x100000u
#define VDP_RAM_SIZE 0x80000u
#define COLOR_SIZE 0x1000u
#define RETURN_ADDR 0x0E000000u
#define MAX_HOOKS 96
// far more than any entity needs in a frame
#define MAX_STEPS 20000000

Sh2 g_Sh2;

static uint8_t s_RamH[RAM_SIZE], s_RamL[RAM_SIZE];
static uint8_t s_Vdp1[VDP_RAM_SIZE], s_Vdp2[VDP_RAM_SIZE], s_Color[COLOR_SIZE];
static uint8_t s_Void[16];
static uint8_t s_HookAt[RAM_SIZE / 2];
static Sh2Hook s_Hooks[MAX_HOOKS];
static int s_HookCount;
static bool s_IsWatch[MAX_HOOKS];
static uint32_t s_Div[8];
static bool s_Fault;

uint8_t* Sh2_Ptr(uint32_t addr) {
    addr &= 0x07FFFFFF;
    switch (addr >> 20) {
    case 0x02:
        return &s_RamL[addr & (RAM_SIZE - 1)];
    case 0x5C:
        return &s_Vdp1[addr & (VDP_RAM_SIZE - 1)];
    case 0x5E:
        return &s_Vdp2[addr & (VDP_RAM_SIZE - 1)];
    case 0x5F:
        if (addr < SH2_VDP2_COLOR + COLOR_SIZE) {
            return &s_Color[addr & (COLOR_SIZE - 1)];
        }
        break;
    default:
        if (addr >= SH2_WORK_RAM_H) {
            return &s_RamH[addr & (RAM_SIZE - 1)];
        }
        break;
    }
    // registers of the video and sound chips, which nobody listens to
    memset(s_Void, 0, sizeof(s_Void));
    return s_Void;
}

// the division unit, used by the compiler's runtime and by the math library
static uint32_t OnChipRead(uint32_t addr) {
    if (addr >= 0xFFFFFF00 && addr < 0xFFFFFF20) {
        return s_Div[(addr - 0xFFFFFF00) >> 2];
    }
    return 0;
}

static void OnChipWrite(uint32_t addr, uint32_t v) {
    int64_t num, quot;
    int32_t den;
    int reg = (addr - 0xFFFFFF00) >> 2;

    if (addr < 0xFFFFFF00 || addr >= 0xFFFFFF20) {
        return;
    }
    s_Div[reg] = v;
    if (reg != 1 && reg != 5) {
        return;
    }
    den = (int32_t)s_Div[0];
    if (reg == 1) {
        num = (int32_t)v;
    } else {
        num = (int64_t)((uint64_t)s_Div[4] << 32 | v);
    }
    if (den == 0) {
        quot = num < 0 ? INT32_MIN : INT32_MAX;
        s_Div[4] = 0;
    } else if (den == -1) {
        quot = -num;
        s_Div[4] = 0;
    } else {
        quot = num / den;
        s_Div[4] = (uint32_t)(num % den);
    }
    if (quot > INT32_MAX) {
        quot = INT32_MAX;
    } else if (quot < INT32_MIN) {
        quot = INT32_MIN;
    }
    s_Div[1] = s_Div[5] = (uint32_t)quot;
}

#define ON_CHIP(addr) ((addr) >= 0xFFFFFE00)

uint32_t Sh2_Read8(uint32_t addr) {
    return ON_CHIP(addr) ? 0 : *Sh2_Ptr(addr);
}
uint32_t Sh2_Read16(uint32_t addr) {
    const uint8_t* p;

    if (ON_CHIP(addr)) {
        return 0;
    }
    p = Sh2_Ptr(addr);
    return p[0] << 8 | p[1];
}
uint32_t Sh2_Read32(uint32_t addr) {
    const uint8_t* p;

    if (ON_CHIP(addr)) {
        return OnChipRead(addr);
    }
    p = Sh2_Ptr(addr);
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}
void Sh2_Write8(uint32_t addr, uint32_t v) {
    if (!ON_CHIP(addr)) {
        *Sh2_Ptr(addr) = v;
    }
}
void Sh2_Write16(uint32_t addr, uint32_t v) {
    uint8_t* p;

    if (!ON_CHIP(addr)) {
        p = Sh2_Ptr(addr);
        p[0] = v >> 8;
        p[1] = v;
    }
}
void Sh2_Write32(uint32_t addr, uint32_t v) {
    uint8_t* p;

    if (ON_CHIP(addr)) {
        OnChipWrite(addr, v);
        return;
    }
    p = Sh2_Ptr(addr);
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

void Sh2_Reset(void) {
    memset(&g_Sh2, 0, sizeof(g_Sh2));
    memset(s_RamH, 0, sizeof(s_RamH));
    memset(s_RamL, 0, sizeof(s_RamL));
    memset(s_Vdp1, 0, sizeof(s_Vdp1));
    memset(s_Vdp2, 0, sizeof(s_Vdp2));
    memset(s_Color, 0, sizeof(s_Color));
    memset(s_HookAt, 0, sizeof(s_HookAt));
    s_HookCount = 0;
    s_Fault = false;
}

void Sh2_SetHook(uint32_t addr, Sh2Hook hook) {
    if (s_HookCount + 1 >= MAX_HOOKS) {
        fprintf(stderr, "sh2: no room for the hook at %08X\n", addr);
        return;
    }
    s_Hooks[++s_HookCount] = hook;
    s_IsWatch[s_HookCount] = false;
    s_HookAt[(addr & (RAM_SIZE - 1)) >> 1] = s_HookCount;
}

void Sh2_SetWatch(uint32_t addr, Sh2Hook hook) {
    Sh2_SetHook(addr, hook);
    s_IsWatch[s_HookAt[(addr & (RAM_SIZE - 1)) >> 1]] = true;
}

static void Fault(const char* what, uint32_t pc, uint32_t op) {
    fprintf(stderr, "sh2: %s %04X at %08X, pr %08X, r15 %08X\n", what, op, pc,
            g_Sh2.pr, g_Sh2.r[15]);
    s_Fault = true;
}

#define SR()                                                                   \
    (c->t | c->s << 1 | c->imask << 4 | c->q << 8 | c->m << 9)
#define SET_SR(v)                                                              \
    (c->t = (v) & 1, c->s = (v) >> 1 & 1, c->imask = (v) >> 4 & 15,            \
     c->q = (v) >> 8 & 1, c->m = (v) >> 9 & 1)
#define RN r[op >> 8 & 15]
#define RM r[op >> 4 & 15]
#define DISP4 (op & 15)
#define DISP8 (op & 255)
#define SIMM8 ((uint32_t)(int32_t)(int8_t)op)
#define EXT8(v) ((uint32_t)(int32_t)(int8_t)(v))
#define EXT16(v) ((uint32_t)(int32_t)(int16_t)(v))

static void Mac(Sh2* c, int64_t product, bool isLong) {
    int64_t mac = (int64_t)((uint64_t)c->mach << 32 | c->macl);

    if (!isLong && c->s) {
        int64_t sum = (int64_t)(int32_t)c->macl + product;
        if (sum > INT32_MAX) {
            sum = INT32_MAX;
        } else if (sum < INT32_MIN) {
            sum = INT32_MIN;
        }
        c->macl = (uint32_t)sum;
        return;
    }
    mac = (int64_t)((uint64_t)mac + (uint64_t)product);
    if (isLong && c->s) {
        if (mac > 0x7FFFFFFFFFFFll) {
            mac = 0x7FFFFFFFFFFFll;
        } else if (mac < -0x800000000000ll) {
            mac = -0x800000000000ll;
        }
    }
    c->mach = (uint32_t)((uint64_t)mac >> 32);
    c->macl = (uint32_t)mac;
}

static void Div1(Sh2* c, uint32_t op) {
    uint32_t* r = c->r;
    uint32_t oldQ = c->q, m = RM, before;
    uint32_t carry;

    c->q = RN >> 31;
    RN = RN << 1 | c->t;
    before = RN;
    if (oldQ == c->m) {
        RN -= m;
        carry = RN > before;
    } else {
        RN += m;
        carry = RN < before;
    }
    c->q = c->q ^ c->m ^ carry;
    c->t = c->q == c->m;
}

// everything but the branches, which are in Run
static void Execute(Sh2* c, uint32_t op, uint32_t pc) {
    uint32_t* r = c->r;
    uint32_t a, b;
    uint64_t wide;

    switch (op >> 12) {
    case 0x0:
        switch (op & 15) {
        case 0x2:
            RN = (op & 0xF0) == 0x00   ? SR()
                 : (op & 0xF0) == 0x10 ? c->gbr
                                       : c->vbr;
            return;
        case 0x4:
            Sh2_Write8(r[0] + RN, RM);
            return;
        case 0x5:
            Sh2_Write16(r[0] + RN, RM);
            return;
        case 0x6:
            Sh2_Write32(r[0] + RN, RM);
            return;
        case 0x7:
            c->macl = RN * RM;
            return;
        case 0x8:
            switch (op) {
            case 0x0008:
                c->t = 0;
                return;
            case 0x0018:
                c->t = 1;
                return;
            case 0x0028:
                c->mach = c->macl = 0;
                return;
            }
            break;
        case 0x9:
            if (op == 0x0009) {
                return;
            }
            if (op == 0x0019) {
                c->q = c->m = c->t = 0;
                return;
            }
            if ((op & 0xFF) == 0x29) {
                RN = c->t;
                return;
            }
            break;
        case 0xA:
            if ((op & 0xF0) <= 0x20) {
                RN = (op & 0xF0) == 0x00   ? c->mach
                     : (op & 0xF0) == 0x10 ? c->macl
                                           : c->pr;
                return;
            }
            break;
        case 0xB:
            if (op == 0x001B) { // sleep
                return;
            }
            break;
        case 0xC:
            RN = EXT8(Sh2_Read8(r[0] + RM));
            return;
        case 0xD:
            RN = EXT16(Sh2_Read16(r[0] + RM));
            return;
        case 0xE:
            RN = Sh2_Read32(r[0] + RM);
            return;
        case 0xF:
            a = Sh2_Read32(RN);
            RN += 4;
            b = Sh2_Read32(RM);
            RM += 4;
            Mac(c, (int64_t)(int32_t)a * (int32_t)b, true);
            return;
        }
        break;
    case 0x1:
        Sh2_Write32(RN + DISP4 * 4, RM);
        return;
    case 0x2:
        switch (op & 15) {
        case 0x0:
            Sh2_Write8(RN, RM);
            return;
        case 0x1:
            Sh2_Write16(RN, RM);
            return;
        case 0x2:
            Sh2_Write32(RN, RM);
            return;
        case 0x4:
            a = RM;
            RN -= 1;
            Sh2_Write8(RN, a);
            return;
        case 0x5:
            a = RM;
            RN -= 2;
            Sh2_Write16(RN, a);
            return;
        case 0x6:
            a = RM;
            RN -= 4;
            Sh2_Write32(RN, a);
            return;
        case 0x7:
            c->q = RN >> 31;
            c->m = RM >> 31;
            c->t = c->q ^ c->m;
            return;
        case 0x8:
            c->t = (RN & RM) == 0;
            return;
        case 0x9:
            RN &= RM;
            return;
        case 0xA:
            RN ^= RM;
            return;
        case 0xB:
            RN |= RM;
            return;
        case 0xC:
            a = RN ^ RM;
            c->t = !(a & 0xFF000000) || !(a & 0xFF0000) || !(a & 0xFF00) ||
                   !(a & 0xFF);
            return;
        case 0xD:
            RN = RM << 16 | RN >> 16;
            return;
        case 0xE:
            c->macl = (RN & 0xFFFF) * (RM & 0xFFFF);
            return;
        case 0xF:
            c->macl = (uint32_t)((int32_t)(int16_t)RN * (int16_t)RM);
            return;
        }
        break;
    case 0x3:
        switch (op & 15) {
        case 0x0:
            c->t = RN == RM;
            return;
        case 0x2:
            c->t = RN >= RM;
            return;
        case 0x3:
            c->t = (int32_t)RN >= (int32_t)RM;
            return;
        case 0x4:
            Div1(c, op);
            return;
        case 0x5:
            wide = (uint64_t)RN * RM;
            c->mach = wide >> 32;
            c->macl = (uint32_t)wide;
            return;
        case 0x6:
            c->t = RN > RM;
            return;
        case 0x7:
            c->t = (int32_t)RN > (int32_t)RM;
            return;
        case 0x8:
            RN -= RM;
            return;
        case 0xA:
            wide = (uint64_t)RN - RM - c->t;
            RN = (uint32_t)wide;
            c->t = wide >> 32 & 1;
            return;
        case 0xB:
            a = RN - RM;
            c->t = ((RN ^ RM) & (RN ^ a)) >> 31;
            RN = a;
            return;
        case 0xC:
            RN += RM;
            return;
        case 0xD:
            wide = (uint64_t)((int64_t)(int32_t)RN * (int32_t)RM);
            c->mach = wide >> 32;
            c->macl = (uint32_t)wide;
            return;
        case 0xE:
            wide = (uint64_t)RN + RM + c->t;
            RN = (uint32_t)wide;
            c->t = wide >> 32 & 1;
            return;
        case 0xF:
            a = RN + RM;
            c->t = (~(RN ^ RM) & (RN ^ a)) >> 31;
            RN = a;
            return;
        }
        break;
    case 0x4:
        if ((op & 15) == 15) {
            a = Sh2_Read16(RN);
            RN += 2;
            b = Sh2_Read16(RM);
            RM += 2;
            Mac(c, (int64_t)(int16_t)a * (int16_t)b, false);
            return;
        }
        switch (op & 0xFF) {
        case 0x00: // shll
        case 0x20: // shal
            c->t = RN >> 31;
            RN <<= 1;
            return;
        case 0x01:
            c->t = RN & 1;
            RN >>= 1;
            return;
        case 0x21:
            c->t = RN & 1;
            RN = (uint32_t)((int32_t)RN >> 1);
            return;
        case 0x04:
            c->t = RN >> 31;
            RN = RN << 1 | c->t;
            return;
        case 0x05:
            c->t = RN & 1;
            RN = RN >> 1 | c->t << 31;
            return;
        case 0x24:
            a = RN >> 31;
            RN = RN << 1 | c->t;
            c->t = a;
            return;
        case 0x25:
            a = RN & 1;
            RN = RN >> 1 | c->t << 31;
            c->t = a;
            return;
        case 0x08:
            RN <<= 2;
            return;
        case 0x18:
            RN <<= 8;
            return;
        case 0x28:
            RN <<= 16;
            return;
        case 0x09:
            RN >>= 2;
            return;
        case 0x19:
            RN >>= 8;
            return;
        case 0x29:
            RN >>= 16;
            return;
        case 0x10:
            RN--;
            c->t = RN == 0;
            return;
        case 0x11:
            c->t = (int32_t)RN >= 0;
            return;
        case 0x15:
            c->t = (int32_t)RN > 0;
            return;
        case 0x1B:
            a = Sh2_Read8(RN);
            c->t = a == 0;
            Sh2_Write8(RN, a | 0x80);
            return;
        case 0x02:
        case 0x12:
        case 0x22:
            RN -= 4;
            Sh2_Write32(RN, (op & 0xF0) == 0x00   ? c->mach
                            : (op & 0xF0) == 0x10 ? c->macl
                                                  : c->pr);
            return;
        case 0x03:
        case 0x13:
        case 0x23:
            RN -= 4;
            Sh2_Write32(RN, (op & 0xF0) == 0x00   ? SR()
                            : (op & 0xF0) == 0x10 ? c->gbr
                                                  : c->vbr);
            return;
        case 0x06:
            c->mach = Sh2_Read32(RN);
            RN += 4;
            return;
        case 0x16:
            c->macl = Sh2_Read32(RN);
            RN += 4;
            return;
        case 0x26:
            c->pr = Sh2_Read32(RN);
            RN += 4;
            return;
        case 0x07:
            a = Sh2_Read32(RN);
            RN += 4;
            SET_SR(a);
            return;
        case 0x17:
            c->gbr = Sh2_Read32(RN);
            RN += 4;
            return;
        case 0x27:
            c->vbr = Sh2_Read32(RN);
            RN += 4;
            return;
        case 0x0A:
            c->mach = RN;
            return;
        case 0x1A:
            c->macl = RN;
            return;
        case 0x2A:
            c->pr = RN;
            return;
        case 0x0E:
            a = RN;
            SET_SR(a);
            return;
        case 0x1E:
            c->gbr = RN;
            return;
        case 0x2E:
            c->vbr = RN;
            return;
        }
        break;
    case 0x5:
        RN = Sh2_Read32(RM + DISP4 * 4);
        return;
    case 0x6:
        switch (op & 15) {
        case 0x0:
            RN = EXT8(Sh2_Read8(RM));
            return;
        case 0x1:
            RN = EXT16(Sh2_Read16(RM));
            return;
        case 0x2:
            RN = Sh2_Read32(RM);
            return;
        case 0x3:
            RN = RM;
            return;
        case 0x4:
            a = EXT8(Sh2_Read8(RM));
            RM += 1;
            RN = a;
            return;
        case 0x5:
            a = EXT16(Sh2_Read16(RM));
            RM += 2;
            RN = a;
            return;
        case 0x6:
            a = Sh2_Read32(RM);
            RM += 4;
            RN = a;
            return;
        case 0x7:
            RN = ~RM;
            return;
        case 0x8:
            a = RM;
            RN = (a & 0xFFFF0000) | (a & 0xFF) << 8 | (a >> 8 & 0xFF);
            return;
        case 0x9:
            a = RM;
            RN = a << 16 | a >> 16;
            return;
        case 0xA:
            wide = 0ull - RM - c->t;
            RN = (uint32_t)wide;
            c->t = wide >> 32 & 1;
            return;
        case 0xB:
            RN = 0 - RM;
            return;
        case 0xC:
            RN = RM & 0xFF;
            return;
        case 0xD:
            RN = RM & 0xFFFF;
            return;
        case 0xE:
            RN = EXT8(RM);
            return;
        case 0xF:
            RN = EXT16(RM);
            return;
        }
        break;
    case 0x7:
        RN += SIMM8;
        return;
    case 0x8:
        switch (op >> 8 & 15) {
        case 0x0:
            Sh2_Write8(RM + DISP4, r[0]);
            return;
        case 0x1:
            Sh2_Write16(RM + DISP4 * 2, r[0]);
            return;
        case 0x4:
            r[0] = EXT8(Sh2_Read8(RM + DISP4));
            return;
        case 0x5:
            r[0] = EXT16(Sh2_Read16(RM + DISP4 * 2));
            return;
        case 0x8:
            c->t = r[0] == SIMM8;
            return;
        }
        break;
    case 0x9:
        RN = EXT16(Sh2_Read16(pc + 4 + DISP8 * 2));
        return;
    case 0xC:
        switch (op >> 8 & 15) {
        case 0x0:
            Sh2_Write8(c->gbr + DISP8, r[0]);
            return;
        case 0x1:
            Sh2_Write16(c->gbr + DISP8 * 2, r[0]);
            return;
        case 0x2:
            Sh2_Write32(c->gbr + DISP8 * 4, r[0]);
            return;
        case 0x4:
            r[0] = EXT8(Sh2_Read8(c->gbr + DISP8));
            return;
        case 0x5:
            r[0] = EXT16(Sh2_Read16(c->gbr + DISP8 * 2));
            return;
        case 0x6:
            r[0] = Sh2_Read32(c->gbr + DISP8 * 4);
            return;
        case 0x7:
            r[0] = ((pc + 4) & ~3u) + DISP8 * 4;
            return;
        case 0x8:
            c->t = (r[0] & DISP8) == 0;
            return;
        case 0x9:
            r[0] &= DISP8;
            return;
        case 0xA:
            r[0] ^= DISP8;
            return;
        case 0xB:
            r[0] |= DISP8;
            return;
        case 0xC:
            c->t = (Sh2_Read8(c->gbr + r[0]) & DISP8) == 0;
            return;
        case 0xD:
            a = c->gbr + r[0];
            Sh2_Write8(a, Sh2_Read8(a) & DISP8);
            return;
        case 0xE:
            a = c->gbr + r[0];
            Sh2_Write8(a, Sh2_Read8(a) ^ DISP8);
            return;
        case 0xF:
            a = c->gbr + r[0];
            Sh2_Write8(a, Sh2_Read8(a) | DISP8);
            return;
        }
        break;
    case 0xD:
        RN = Sh2_Read32(((pc + 4) & ~3u) + DISP8 * 4);
        return;
    case 0xE:
        RN = SIMM8;
        return;
    }
    Fault("unknown instruction", pc, op);
}

static void Run(void) {
    Sh2* c = &g_Sh2;
    uint32_t* r = c->r;
    uint32_t op, pc, target, hook;
    int32_t disp;
    bool jump;
    int steps;

    for (steps = 0; steps < MAX_STEPS && !s_Fault; steps++) {
        pc = c->pc;
        if (pc == RETURN_ADDR) {
            return;
        }
        if ((pc & 0x07F00000) != SH2_WORK_RAM_H || (pc & 1)) {
            Fault("jump to nowhere", pc, 0);
            return;
        }
        hook = s_HookAt[(pc & (RAM_SIZE - 1)) >> 1];
        if (hook && s_IsWatch[hook]) {
            s_Hooks[hook]();
        } else if (hook) {
            // the hook may call back into the Saturn code
            uint32_t pr = c->pr;
            s_Hooks[hook]();
            c->pc = c->pr = pr;
            continue;
        }
        op = Sh2_Read16(pc);
        target = 0;
        jump = true;
        switch (op >> 12) {
        case 0x0:
            if ((op & 0xFF) == 0x23) { // braf
                target = pc + 4 + RN;
            } else if ((op & 0xFF) == 0x03) { // bsrf
                target = pc + 4 + RN;
                c->pr = pc + 4;
            } else if (op == 0x000B) { // rts
                target = c->pr;
            } else if (op == 0x002B) { // rte
                Fault("return from interrupt", pc, op);
                return;
            } else {
                jump = false;
            }
            break;
        case 0x4:
            if ((op & 0xFF) == 0x0B) { // jsr
                target = RN;
                c->pr = pc + 4;
            } else if ((op & 0xFF) == 0x2B) { // jmp
                target = RN;
            } else {
                jump = false;
            }
            break;
        case 0x8:
            disp = (int32_t)(int8_t)op * 2;
            switch (op >> 8 & 15) {
            case 0x9: // bt
                c->pc = c->t ? pc + 4 + disp : pc + 2;
                continue;
            case 0xB: // bf
                c->pc = !c->t ? pc + 4 + disp : pc + 2;
                continue;
            case 0xD: // bt.s
                target = c->t ? pc + 4 + disp : pc + 4;
                break;
            case 0xF: // bf.s
                target = !c->t ? pc + 4 + disp : pc + 4;
                break;
            default:
                jump = false;
                break;
            }
            break;
        case 0xA:
        case 0xB:
            disp = (int32_t)(op << 20) >> 19;
            target = pc + 4 + disp;
            if (op >> 12 == 0xB) {
                c->pr = pc + 4;
            }
            break;
        case 0xC:
            if ((op & 0xFF00) == 0xC300) { // trapa
                Fault("trap", pc, op);
                return;
            }
            jump = false;
            break;
        default:
            jump = false;
            break;
        }
        if (jump) {
            c->pc = target;
            Execute(c, Sh2_Read16(pc + 2), pc + 2);
        } else {
            c->pc = pc + 2;
            Execute(c, op, pc);
        }
    }
    if (!s_Fault) {
        Fault("never returned", c->pc, 0);
    }
}

bool Sh2_Call(uint32_t addr, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    Sh2 before = g_Sh2;
    uint32_t result;

    s_Fault = false;
    g_Sh2.r[4] = a;
    g_Sh2.r[5] = b;
    g_Sh2.r[6] = c;
    g_Sh2.r[7] = d;
    g_Sh2.pc = addr;
    g_Sh2.pr = RETURN_ADDR;
    Run();
    result = g_Sh2.r[0];
    g_Sh2 = before;
    g_Sh2.r[0] = result;
    return !s_Fault;
}
