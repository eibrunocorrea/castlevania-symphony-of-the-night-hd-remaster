// SPDX-License-Identifier: AGPL-3.0-or-later
// Which functions of the Saturn stages run in C and which are interpreted.
// SAT_ASM: not decompiled yet. SAT_C: src/saturn has it, for the Saturn's own
// memory layout. Either is interpreted until it gets a line in s_Native.
#include "guest.h"
#include <string.h>

typedef struct {
    const char* stage;
    uint32_t address;
    Sh2Hook function;
} Native;
static const Native s_Native[] = {
    {NULL, 0, NULL},
};

#define SAT_ASM(address, size, name) {address, size, #name, NULL},
#define SAT_C(address, size, name) {address, size, #name, NULL},
#define SAT_QUEUE_STAGE_15
static SatFunction s_Stage15[] = {
#include "functions.inc"
};
#undef SAT_QUEUE_STAGE_15
#define SAT_QUEUE_STAGE_16
static SatFunction s_Stage16[] = {
#include "functions.inc"
};
#undef SAT_QUEUE_STAGE_16
#define SAT_QUEUE_RSTAGE15
static SatFunction s_RStage15[] = {
#include "functions.inc"
};
#undef SAT_QUEUE_RSTAGE15
#define SAT_QUEUE_RSTAGE16
static SatFunction s_RStage16[] = {
#include "functions.inc"
};
#undef SAT_QUEUE_RSTAGE16

#define COUNT(x) ((int)(sizeof(x) / sizeof(*(x))))

const SatFunction* SatFunctions_Get(const char* stage, int* count) {
    static const struct {
        const char* stage;
        SatFunction* functions;
        int count;
    } queues[] = {
        {"STAGE_15", s_Stage15, COUNT(s_Stage15)},
        {"STAGE_16", s_Stage16, COUNT(s_Stage16)},
        {"RSTAGE15", s_RStage15, COUNT(s_RStage15)},
        {"RSTAGE16", s_RStage16, COUNT(s_RStage16)},
    };
    int i, j, k;

    for (i = 0; i < COUNT(queues); i++) {
        if (strcmp(queues[i].stage, stage)) {
            continue;
        }
        for (j = 0; s_Native[j].stage; j++) {
            for (k = 0; k < queues[i].count; k++) {
                if (!strcmp(s_Native[j].stage, stage) &&
                    queues[i].functions[k].address == s_Native[j].address) {
                    queues[i].functions[k].native = s_Native[j].function;
                }
            }
        }
        *count = queues[i].count;
        return queues[i].functions;
    }
    *count = 0;
    return NULL;
}
