#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define IR_MATCH_MAX 24

typedef struct {
    char name[24];
    uint32_t command;
    bool ambiguous;
} InfraredMatchButton;

typedef struct {
    InfraredMatchButton buttons[IR_MATCH_MAX];
    size_t count;
    bool matched;
} InfraredMatch;

// Collect one protocol/address group from a single file. Require the actual
// learned command too, and never guess between conflicting names.
void infrared_match_add(InfraredMatch* match, const char* name, uint32_t command, uint32_t learned);
void infrared_match_finish(InfraredMatch* match);
