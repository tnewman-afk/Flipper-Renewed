#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

// Worker-local circular buffer. Positive and negative durations are high and low.
// The scene takes a copy and never touches the worker while drawing.
#define SCHOOL_PULSES 24
#define SCHOOL_TRACES 4

typedef struct {
    int32_t values[SCHOOL_PULSES];
    uint8_t head;
    uint8_t count;
} SchoolTrace;

static inline void school_push(SchoolTrace* trace, bool high, uint32_t duration) {
    if(!duration || duration > INT32_MAX) {
        trace->count = 0;
        return;
    }
    trace->values[trace->head] = high ? (int32_t)duration : -(int32_t)duration;
    trace->head = (trace->head + 1) % SCHOOL_PULSES;
    if(trace->count < SCHOOL_PULSES) ++trace->count;
}

static inline int32_t school_pulse(const SchoolTrace* trace, unsigned index) {
    if(index >= trace->count) return 0;
    return trace->values[(trace->head + SCHOOL_PULSES - trace->count + index) % SCHOOL_PULSES];
}

typedef struct {
    SchoolTrace traces[SCHOOL_TRACES];
    uint16_t indices[SCHOOL_TRACES];
    uint8_t next;
} SchoolHistory;

static inline void
    school_remember(SchoolHistory* history, uint16_t index, const SchoolTrace* trace) {
    history->traces[history->next] = *trace;
    history->indices[history->next] = index;
    history->next = (history->next + 1) % SCHOOL_TRACES;
}

static inline void school_remove(SchoolHistory* history, uint16_t index) {
    for(unsigned i = 0; i < SCHOOL_TRACES; ++i) {
        if(history->indices[i] == index) history->traces[i].count = 0;
        if(history->indices[i] > index) --history->indices[i];
    }
}

static inline SchoolTrace school_lookup(const SchoolHistory* history, uint16_t index) {
    for(unsigned i = 0; i < SCHOOL_TRACES; ++i) {
        if(history->indices[i] == index && history->traces[i].count) return history->traces[i];
    }
    return (SchoolTrace){{0}, 0, 0};
}

typedef struct {
    uint32_t hz;
    uint32_t bits;
    char name[32];
    char preset[20];
    uint8_t data[8];
    bool fixed;
    bool dynamic;
    bool has_data;
} SchoolReading;

static inline bool school_compatible(const SchoolReading* a, const SchoolReading* b) {
    return a->bits && a->bits == b->bits && a->hz == b->hz && a->fixed == b->fixed &&
           a->dynamic == b->dynamic && !strcmp(a->name, b->name) && !strcmp(a->preset, b->preset);
}

// Compare only the visible, right-aligned bits of fixed-format readings.
static inline int school_changes(const SchoolReading* a, const SchoolReading* b) {
    if(!school_compatible(a, b) || !a->fixed || !a->has_data || !b->has_data) return -1;
    int changed = 0;
    for(unsigned i = 0; i < 64 && i < a->bits; ++i) {
        const unsigned at = 7 - i / 8;
        if((a->data[at] ^ b->data[at]) & (1u << (i % 8))) ++changed;
    }
    return changed;
}
