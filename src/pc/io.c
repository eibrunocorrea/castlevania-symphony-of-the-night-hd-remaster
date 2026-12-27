// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_filesystem.h>
#include "pc.h"

// What was extracted from the disc is in the folder "data" next to the
// executable, or in the one that SOTN_DATA says.
const char* DataPath(const char* filename, char* out, size_t size) {
    const size_t len = sizeof(SOTN_DATA_DIR) - 1;
    const char* folder = getenv("SOTN_DATA");
    const char* base = SDL_GetBasePath();

    if (strncmp(filename, SOTN_DATA_DIR "/", len + 1)) {
        snprintf(out, size, "%s", filename);
    } else if (folder && *folder) {
        snprintf(out, size, "%s%s", folder, filename + len);
    } else {
        snprintf(out, size, "%s%s", base ? base : "", filename);
    }
    return out;
}

#ifdef SATURN_BUILD_DIR
// What the build makes out of the disc of the Saturn: from the folder of the
// game, for the ones that are not where they were built, or from that one.
FILE* SaturnFile_Open(const char* name, char* resolved, size_t size) {
    static const char* const roots[] = {".", SATURN_BUILD_DIR};
    FILE* file = NULL;

    for (int i = 0; i < LEN(roots) && !file; i++) {
        snprintf(resolved, size, "%s/%s", roots[i], name);
        file = fopen(resolved, "rb");
    }
    return file;
}
#endif

static FILE* OpenFileRead(const char* filename, char* resolved, size_t size) {
#ifdef SATURN_BUILD_DIR
    const size_t dataDirLen = sizeof(SOTN_DATA_DIR) - 1;
    char name[256];
    FILE* file;

    if (g_SaturnDoorsNow &&
        !strncmp(filename, SOTN_DATA_DIR "/", dataDirLen + 1)) {
        snprintf(name, sizeof(name), SATURN_STITCHES "/%s",
                 filename + dataDirLen + 1);
        if ((file = SaturnFile_Open(name, resolved, size))) {
            return file;
        }
    }
    if (!strncmp(filename, SATURN_STAGES "/", sizeof(SATURN_STAGES))) {
        return SaturnFile_Open(filename, resolved, size);
    }
#endif
    return fopen(DataPath(filename, resolved, size), "rb");
}

struct FileAsStringCbParams {
    bool (*callback)(const struct FileAsString*);
    void* param;
};
static bool _FileAsStringCb(const struct FileOpenRead* f) {
    void* content = malloc(f->length + 1);
    if (!content) {
        ERRORF("unable to allocate %d bytes for '%s'", f->length, f->filename);
        fclose(f);
        return false;
    }

    size_t bytesread = fread(content, 1, f->length, f->file);
    if (bytesread != f->length) {
        ERRORF("unable to read %d bytes for '%s'", f->length, f->filename);
        fclose(f);
        free(content);
        return false;
    }
    ((char*)content)[f->length] = '\0';

    struct FileAsStringCbParams* p = (struct FileAsStringCbParams*)f->param;
    struct FileAsString fc = {
        .filename = f->filename,
        .content = (const char*)content,
        .length = f->length + 1,
        .param = p->param,
    };
    bool r = p->callback(&fc);
    free(content);
    return true;
}

struct FileUseContentCbParams {
    bool (*callback)(const struct FileUseContent*);
    void* param;
};
static bool _FileUseContentCb(const struct FileOpenRead* f) {
    void* content = malloc(f->length);
    if (!content) {
        ERRORF("unable to allocate %d bytes for '%s'", f->length, f->filename);
        return false;
    }

    size_t bytesread = fread(content, 1, f->length, f->file);
    if (bytesread != f->length) {
        ERRORF("unable to read %d bytes for '%s'", f->length, f->filename);
        free(content);
        return false;
    }

    struct FileAsStringCbParams* p = (struct FileAsStringCbParams*)f->param;
    struct FileUseContent fc = {
        .filename = f->filename,
        .content = content,
        .length = f->length,
        .param = p->param,
    };
    bool r = p->callback(&fc);
    free(content);
    return r;
};

// Simply open a binary file and pass the handler to a reader callback by
// performing error handling and ensuring the file always gets closed.
// The callback will receive file name and file size, it will need to return
// true if successful.
bool FileOpenRead(
    bool (*cb)(const struct FileOpenRead*), const char* filename, void* param) {
    char resolved[1024];
    FILE* f = OpenFileRead(filename, resolved, sizeof(resolved));
    INFOF("open '%s'", resolved);
    if (f == NULL) {
        ERRORF("unable to open '%s'", filename);
        return false;
    }
    fseek(f, 0, SEEK_END);
    size_t len = ftell(f);
    fseek(f, 0, SEEK_SET);

    struct FileOpenRead s = {
        .filename = resolved,
        .file = f,
        .length = len,
        .param = param,
    };
    bool r = cb(&s);
    fclose(f);
    return r;
}

// Read the content of a binary file into the specified buffer by maxlen bytes.
// The number of read bytes is returned; a negative value represents a failure.
int FileReadToBuf(const char* filename, void* dst, int offset, size_t maxlen) {
    char resolved[1024];
    FILE* f = OpenFileRead(filename, resolved, sizeof(resolved));
    INFOF("open '%s'", resolved);
    if (f == NULL) {
        ERRORF("unable to open '%s'", filename);
        return -1;
    }
    fseek(f, offset, SEEK_SET);
    size_t bytesRead = fread(dst, 1, maxlen, f);
    fclose(f);
    return (int)(bytesRead);
}

// Read the content of a file as a null-terminated string and pass it to
// the specified callback. The function will take care of both validation
// and allocation of the unmanaged resources.
// The callback needs to return true if the operation is successful.
bool FileAsString(bool (*cb)(const struct FileAsString* file),
                  const char* filename, void* param) {
    struct FileAsStringCbParams p = {cb, param};
    return FileOpenRead(_FileAsStringCb, filename, &p);
}

// Read the specified file into a buffer and pass it to the specified callback.
// The function will take care of both validation and deallocation.
// The callback needs to return true if the operation is successful.
bool FileUseContent(bool (*cb)(const struct FileUseContent* file, void* param),
                    const char* filename, void* param) {
    struct FileUseContentCbParams p = {cb, param};
    return FileOpenRead(_FileUseContentCb, filename, &p);
}
