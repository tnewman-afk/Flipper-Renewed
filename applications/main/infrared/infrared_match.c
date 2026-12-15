#include "infrared_match.h"
#include <string.h>

void infrared_match_add(InfraredMatch* match, const char* name, uint32_t command, uint32_t learned) {
    if(!*name || strlen(name) >= sizeof(match->buttons[0].name)) return;
    for(size_t i = 0; i < match->count; ++i) {
        InfraredMatchButton* b = &match->buttons[i];
        if(strcmp(b->name, name)) continue;
        if(b->command != command) {
            if(command == learned) b->command = command;
            b->ambiguous = b->command != learned;
        }
        if(command == learned) match->matched = true;
        return;
    }
    if(match->count == IR_MATCH_MAX) return;
    InfraredMatchButton* b = &match->buttons[match->count++];
    memcpy(b->name, name, strlen(name) + 1);
    b->command = command;
    if(command == learned) match->matched = true;
}

void infrared_match_finish(InfraredMatch* match) {
    size_t used = 0;
    if(match->matched) {
        for(size_t i = 0; i < match->count; ++i) {
            if(!match->buttons[i].ambiguous) match->buttons[used++] = match->buttons[i];
        }
    }
    match->count = used;
}
