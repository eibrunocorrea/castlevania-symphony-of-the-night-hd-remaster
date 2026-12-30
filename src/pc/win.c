// SPDX-License-Identifier: AGPL-3.0-or-later
// What the port needs of Windows and the headers of the game cannot be along
// with: both have their own RECT, BYTE and others.
#include <windows.h>
#include <stdio.h>

static const char* NearestExport(
    const BYTE* base, DWORD wanted, DWORD* distance) {
    const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)base;
    const IMAGE_NT_HEADERS* nt =
        (const IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY* dir =
        &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    const IMAGE_EXPORT_DIRECTORY* exports;
    const DWORD *functions, *names;
    const WORD* ordinals;
    const char* best = NULL;
    DWORD i, rva;

    if (!dir->Size) {
        return NULL;
    }
    exports = (const IMAGE_EXPORT_DIRECTORY*)(base + dir->VirtualAddress);
    functions = (const DWORD*)(base + exports->AddressOfFunctions);
    names = (const DWORD*)(base + exports->AddressOfNames);
    ordinals = (const WORD*)(base + exports->AddressOfNameOrdinals);
    for (i = 0; i < exports->NumberOfNames; i++) {
        rva = functions[ordinals[i]];
        if (rva <= wanted && (!best || wanted - rva < *distance)) {
            best = (const char*)(base + names[i]);
            *distance = wanted - rva;
        }
    }
    return best;
}

static const BYTE* ModuleOf(const void* address) {
    HMODULE module = NULL;

    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)address, &module);
    return (const BYTE*)module;
}

// The name of a function of the game or of an overlay. The ones that are
// static have none.
const char* Win_FunctionName(const void* address) {
    const BYTE* base = ModuleOf(address);
    DWORD distance = 0;
    const char* name;

    if (!base) {
        return NULL;
    }
    name = NearestExport(base, (DWORD)((const BYTE*)address - base), &distance);
    return distance ? NULL : name;
}

static const int* s_Frame;

static LONG WINAPI PrintCrash(EXCEPTION_POINTERS* info) {
    void* stack[24];
    const BYTE* base;
    const char* name;
    char path[MAX_PATH];
    DWORD distance;
    int i, n;

    fprintf(stderr, "crash: exception %08lX at %p, frame %d\n",
            info->ExceptionRecord->ExceptionCode,
            info->ExceptionRecord->ExceptionAddress, *s_Frame);
    n = CaptureStackBackTrace(0, 24, stack, NULL);
    for (i = -1; i < n; i++) {
        const BYTE* at =
            i < 0 ? info->ExceptionRecord->ExceptionAddress : stack[i];

        distance = 0;
        name = NULL;
        path[0] = '\0';
        if ((base = ModuleOf(at))) {
            GetModuleFileNameA((HMODULE)base, path, sizeof(path));
            path[sizeof(path) - 1] = '\0';
            name = NearestExport(base, (DWORD)(at - base), &distance);
        }
        fprintf(stderr, "  %p %s %s+0x%lx\n", (const void*)at, path,
                name ? name : "?", distance);
    }
    fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}

// frame: the counter of the test, to tell when it happened
void Win_ReportCrashes(const int* frame) {
    s_Frame = frame;
    SetUnhandledExceptionFilter(PrintCrash);
}
