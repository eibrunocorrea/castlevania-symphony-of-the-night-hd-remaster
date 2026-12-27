// SPDX-License-Identifier: AGPL-3.0-or-later
#ifdef __linux__
#define _GNU_SOURCE // dl_iterate_phdr
#endif
#include <game.h>
#include <psyz/module.h>
#include "overlay.h"
#include "../spawn_point.h"

#if !defined(_WIN32) && defined(__has_feature)
#if __has_feature(address_sanitizer)
// AddressSanitizer never forgets the variables of a closed module: it crashes
// while looking for a name to put in the report if they are gone, and dyld
// trips on their red zones when the next module lands on the same address.
// Hold the place with blank memory, which also catches who still points there.
#ifdef __APPLE__
#include <dlfcn.h>
#include <mach-o/loader.h>
#else
#include <link.h>
#endif
#include <sanitizer/asan_interface.h>
#include <sys/mman.h>
#define HOLD_CLOSED_MODULES

typedef struct {
    char* base;
    size_t len;
} ModuleRange;

#ifdef __APPLE__
static ModuleRange GetModuleRange(void* entryPoint) {
    ModuleRange range = {0};
    Dl_info info;
    const struct mach_header_64* header;
    const struct load_command* cmd;
    const struct segment_command_64* seg;
    unsigned i;

    if (!entryPoint || !dladdr(entryPoint, &info)) {
        return range;
    }
    header = info.dli_fbase;
    range.base = info.dli_fbase;
    cmd = (const struct load_command*)(header + 1);
    for (i = 0; i < header->ncmds; i++) {
        if (cmd->cmd == LC_SEGMENT_64) {
            // modules are linked at address zero
            seg = (const struct segment_command_64*)cmd;
            range.len = MAX(range.len, seg->vmaddr + seg->vmsize);
        }
        cmd = (const struct load_command*)((const char*)cmd + cmd->cmdsize);
    }
    return range;
}
#else
typedef struct {
    ModuleRange range;
    char* entryPoint;
} ModuleSearch;

static int FindModule(struct dl_phdr_info* info, size_t size, void* data) {
    ModuleSearch* search = data;
    char* base = (char*)info->dlpi_addr;
    size_t len = 0;
    int i;

    for (i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type == PT_LOAD) {
            len = MAX(len, info->dlpi_phdr[i].p_vaddr +
                               info->dlpi_phdr[i].p_memsz);
        }
    }
    if (search->entryPoint < base || search->entryPoint >= base + len) {
        return 0;
    }
    // modules are mapped in whole pages
    search->range.base = base;
    search->range.len = (len + 0xFFF) & ~(size_t)0xFFF;
    return 1;
}

static ModuleRange GetModuleRange(void* entryPoint) {
    ModuleSearch search = {{0}, entryPoint};

    if (entryPoint) {
        dl_iterate_phdr(FindModule, &search);
    }
    return search.range;
}
#endif

static void HoldModuleRange(ModuleRange range) {
    void* p;

    if (!range.len) {
        return;
    }
    p = mmap(range.base, range.len, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == range.base) {
        __asan_poison_memory_region(range.base, range.len);
    } else {
        WARNF("the closed module is still there");
        munmap(p, range.len);
        __asan_unpoison_memory_region(range.base, range.len);
    }
}
#endif
#endif

static const char* OverlayPath(const char* name, char* buf, int len) {
    (void)buf;
    (void)len;
    return name;
}

// Psyz_ModuleOpen calls the overlay's Psyz_ModuleStart, which fills 'o'
static bool LoadOverlay(PsyzModule* current, const char* name, void* o) {
    char path[160];
    if (*current) {
#ifdef HOLD_CLOSED_MODULES
        // 'o' still has the functions of the module about to be closed
        ModuleRange range = GetModuleRange(*(void**)o);
#endif
        Psyz_ModuleClose(*current);
        *current = 0;
#ifdef HOLD_CLOSED_MODULES
        HoldModuleRange(range);
#endif
    }
    *current = Psyz_ModuleOpen(OverlayPath(name, path, sizeof(path)), o);
    if (!*current) {
        ERRORF("failed to load overlay '%s'", name);
        return false;
    }
    INFOF("loaded overlay '%s'", name);
    return true;
}

static PsyzModule CurrentStageOverlay;
bool LoadStageOverlay(const char* name, Overlay* o) {
    g_PcStageLayerRenderer = NULL;
    if (!LoadOverlay(&CurrentStageOverlay, name, o)) {
        return false;
    }
    SpawnPoint_HookOverlay(o);
    return true;
}

static PsyzModule CurrentServantOverlay;
bool LoadServantOverlay(const char* name, ServantDesc* o) {
    return LoadOverlay(&CurrentServantOverlay, name, o);
}

static PsyzModule CurrentWeaponOverlay[2];
bool LoadWeaponOverlay(const char* name, unsigned handId, Weapon* o) {
    if (handId >= LEN(CurrentWeaponOverlay)) {
        ERRORF("hand ID %d not valid", handId);
        return false;
    }
    return LoadOverlay(&CurrentWeaponOverlay[handId], name, o);
}
