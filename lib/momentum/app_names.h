#pragma once

#include <furi.h>
#include <string.h>

// Saved menu entries, shortcuts and the settings editor must agree on aliases.
// Leave paths and unrelated app names unchanged.
static inline const char* renewed_app_name(const char* name) {
    if(!strcmp(name, "Momentum")) return "Renewed";
    if(!strcmp(name, "Bad KB") || !strcmp(name, "Bad USB")) return "BadBT";
    if(!strcmp(name, "U2F") || !strcmp(name, "Security Key")) return "Flipkey";
    return name;
}

static inline void renewed_update_app_name(FuriString* entry) {
    const char* name = furi_string_get_cstr(entry);
    const char* updated = renewed_app_name(name);
    if(updated != name) furi_string_set_str(entry, updated);
}
