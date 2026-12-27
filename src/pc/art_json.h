// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef PC_ART_JSON_H
#define PC_ART_JSON_H

typedef struct Json {
    enum {
        JSON_OTHER,
        JSON_NUMBER,
        JSON_TEXT,
        JSON_ARRAY,
        JSON_OBJECT,
        JSON_TRUE
    } kind;
    double number;
    char* text;
    char* key; // when it is in an object
    struct Json *first, *next;
} Json;

Json* ArtJson_Parse(const char* text);
void ArtJson_Free(Json* j);
const Json* ArtJson_Get(const Json* j, const char* key);
double ArtJson_Number(const Json* j, const char* key, double fallback);

#endif
