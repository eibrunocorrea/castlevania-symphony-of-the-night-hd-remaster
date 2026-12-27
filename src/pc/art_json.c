// SPDX-License-Identifier: AGPL-3.0-or-later
#include "art_json.h"
#include <SDL3/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

void ArtJson_Free(Json* j) {
    Json* next;

    for (; j; j = next) {
        next = j->next;
        ArtJson_Free(j->first);
        free(j->text);
        free(j->key);
        free(j);
    }
}

static const char* SkipSpace(const char* s) {
    while (isspace((unsigned char)*s)) {
        s++;
    }
    return s;
}

static int ReadHex(const char** s) {
    const char* digits = "0123456789abcdef";
    const char* digit;
    int value = 0;

    for (int i = 0; i < 4; i++) {
        if (!**s || !(digit = strchr(digits, tolower((unsigned char)**s)))) {
            return -1;
        }
        value = value * 16 + (int)(digit - digits);
        ++*s;
    }
    return value;
}

static char* ReadText(const char** s) {
    const char* end = ++*s;
    const char* escapes = "\\\"/bfnrt";
    const char* escape;
    char *text, *dest;
    int code, low;

    while (*end && *end != '"') {
        if (*end++ == '\\' && *end) {
            end++;
        }
    }
    if (!*end || !(dest = text = malloc(end - *s + 1))) {
        return NULL;
    }
    while (*s < end) {
        if ((unsigned char)**s < 0x20) {
            goto invalid;
        }
        if (**s != '\\') {
            *dest++ = *(*s)++;
            continue;
        }
        ++*s;
        if (**s == 'u') {
            ++*s;
            code = ReadHex(s);
            if (code >= 0xD800 && code <= 0xDBFF && !strncmp(*s, "\\u", 2)) {
                *s += 2;
                low = ReadHex(s);
                if (low < 0xDC00 || low > 0xDFFF) {
                    goto invalid;
                }
                code = 0x10000 + (code - 0xD800) * 0x400 + low - 0xDC00;
            }
            // A NUL in a file name would end its C string prematurely.
            if (code <= 0 || (code >= 0xD800 && code <= 0xDFFF)) {
                goto invalid;
            }
            dest = SDL_UCS4ToUTF8(code, dest);
        } else if (**s && (escape = strchr(escapes, **s))) {
            *dest++ = "\\\"/\b\f\n\r\t"[escape - escapes];
            ++*s;
        } else {
            goto invalid;
        }
    }
    *dest = '\0';
    ++*s;
    return text;

invalid:
    free(text);
    return NULL;
}

static Json* ReadValue(const char** s, int depth) {
    Json* j;
    Json** last;
    char *end, close, *key;

    if (depth > 32 || !(j = calloc(1, sizeof(*j)))) {
        return NULL;
    }
    *s = SkipSpace(*s);
    if (**s == '{' || **s == '[') {
        close = **s == '{' ? '}' : ']';
        j->kind = close == '}' ? JSON_OBJECT : JSON_ARRAY;
        last = &j->first;
        *s = SkipSpace(*s + 1);
        if (**s == close) {
            ++*s;
            return j;
        }
        while (**s) {
            key = NULL;
            if (close == '}') {
                if (**s != '"' || !(key = ReadText(s))) {
                    break;
                }
                *s = SkipSpace(*s);
                if (**s != ':') {
                    free(key);
                    break;
                }
                ++*s;
            }
            *last = ReadValue(s, depth + 1);
            if (!*last) {
                free(key);
                break;
            }
            (*last)->key = key;
            last = &(*last)->next;
            *s = SkipSpace(*s);
            if (**s == close) {
                ++*s;
                return j;
            }
            if (**s != ',') {
                break;
            }
            *s = SkipSpace(*s + 1);
        }
    } else if (**s == '"') {
        j->kind = JSON_TEXT;
        if ((j->text = ReadText(s))) {
            return j;
        }
    } else if (!strncmp(*s, "true", 4)) {
        *s += 4;
        j->kind = JSON_TRUE;
        return j;
    } else if (!strncmp(*s, "false", 5)) {
        *s += 5;
        return j;
    } else if (!strncmp(*s, "null", 4)) {
        *s += 4;
        return j;
    } else if (**s == '-' || isdigit((unsigned char)**s)) {
        j->number = strtod(*s, &end);
        if (end != *s && isfinite(j->number)) {
            *s = end;
            j->kind = JSON_NUMBER;
            return j;
        }
    }
    ArtJson_Free(j);
    return NULL;
}

Json* ArtJson_Parse(const char* text) {
    Json* j = ReadValue(&text, 0);

    if (*SkipSpace(text)) {
        ArtJson_Free(j);
        return NULL;
    }
    return j;
}

const Json* ArtJson_Get(const Json* j, const char* key) {
    for (j = j ? j->first : NULL; j; j = j->next) {
        if (j->key && !strcmp(j->key, key)) {
            return j;
        }
    }
    return NULL;
}

double ArtJson_Number(const Json* j, const char* key, double otherwise) {
    j = ArtJson_Get(j, key);
    return j && j->kind == JSON_NUMBER ? j->number : otherwise;
}
