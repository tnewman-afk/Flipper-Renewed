#pragma once

#include <lib/infrared/signal/infrared_signal.h>
#include <storage/storage.h>

#define IR_SEQUENCE_MAX_STEPS   32
#define IR_SEQUENCE_MAX_TIMINGS 2048

typedef struct {
    InfraredSignal* signal;
    char name[24];
    uint32_t delay_ms;
} InfraredSequenceStep;

typedef struct {
    InfraredSequenceStep steps[IR_SEQUENCE_MAX_STEPS];
    size_t count;
    size_t timings;
} InfraredSequence;

void infrared_sequence_clear(InfraredSequence* seq);
void infrared_sequence_undo(InfraredSequence* seq);
bool infrared_sequence_add(
    InfraredSequence* seq,
    const InfraredSignal* signal,
    const char* name,
    uint32_t elapsed_ms);
bool infrared_sequence_save(const InfraredSequence* seq, Storage* storage, const char* path);
bool infrared_sequence_load(InfraredSequence* seq, Storage* storage, const char* path);
