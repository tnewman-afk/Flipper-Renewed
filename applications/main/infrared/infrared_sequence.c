#include "infrared_sequence.h"
#include <flipper_format/flipper_format.h>

#define SEQUENCE_TYPE    "IR sequence"
#define SEQUENCE_VERSION 1
#define MIN_DELAY        100
#define MAX_DELAY        10000

static size_t signal_timings(const InfraredSignal* signal) {
    return infrared_signal_is_raw(signal) ? infrared_signal_get_raw_signal(signal)->timings_size :
                                            0;
}

void infrared_sequence_undo(InfraredSequence* seq) {
    if(!seq->count) return;
    InfraredSequenceStep* step = &seq->steps[--seq->count];
    seq->timings -= signal_timings(step->signal);
    infrared_signal_free(step->signal);
    step->signal = NULL;
}

void infrared_sequence_clear(InfraredSequence* seq) {
    while(seq->count)
        infrared_sequence_undo(seq);
}

bool infrared_sequence_add(
    InfraredSequence* seq,
    const InfraredSignal* signal,
    const char* name,
    uint32_t elapsed_ms) {
    if(seq->count >= IR_SEQUENCE_MAX_STEPS || !infrared_signal_is_valid(signal) || !name[0])
        return false;
    const size_t timings = signal_timings(signal);
    if(timings > IR_SEQUENCE_MAX_TIMINGS - seq->timings) return false;
    if(timings) {
        const InfraredRawSignal* raw = infrared_signal_get_raw_signal(signal);
        // Back is processed between steps, so bound the duration of one RAW transmission.
        uint32_t budget = 2000000;
        for(size_t i = 0; i < timings; ++i) {
            if(!raw->timings[i] || raw->timings[i] > budget) return false;
            budget -= raw->timings[i];
        }
    }
    InfraredSequenceStep* step = &seq->steps[seq->count];
    step->signal = infrared_signal_alloc();
    infrared_signal_set_signal(step->signal, signal);
    strlcpy(step->name, name, sizeof(step->name));
    if(elapsed_ms < MIN_DELAY) elapsed_ms = MIN_DELAY;
    if(elapsed_ms > MAX_DELAY) elapsed_ms = MAX_DELAY;
    step->delay_ms = seq->count ? elapsed_ms : 0;
    seq->timings += timings;
    ++seq->count;
    return true;
}

bool infrared_sequence_save(const InfraredSequence* seq, Storage* storage, const char* path) {
    if(!seq->count) return false;
    FlipperFormat* file = flipper_format_file_alloc(storage);
    const uint32_t count = seq->count;
    const bool created = flipper_format_file_open_new(file, path);
    bool ok = created && flipper_format_write_header_cstr(file, SEQUENCE_TYPE, SEQUENCE_VERSION) &&
              flipper_format_write_uint32(file, "Steps", &count, 1);
    for(size_t i = 0; ok && i < count; ++i) {
        const InfraredSequenceStep* step = &seq->steps[i];
        ok = flipper_format_write_uint32(file, "Delay", &step->delay_ms, 1) &&
             !INFRARED_ERROR_PRESENT(infrared_signal_save(step->signal, file, step->name));
    }
    if(created) ok = flipper_format_file_close(file) && ok;
    flipper_format_free(file);
    if(created && !ok) storage_common_remove(storage, path);
    return ok;
}

bool infrared_sequence_load(InfraredSequence* seq, Storage* storage, const char* path) {
    // Parse and validate the entire file before making any step available to Run.
    infrared_sequence_clear(seq);
    FlipperFormat* file = flipper_format_file_alloc(storage);
    flipper_format_set_strict_mode(file, true);
    FuriString* name = furi_string_alloc();
    InfraredSignal* signal = infrared_signal_alloc();
    uint32_t version, count = 0;
    bool ok = flipper_format_file_open_existing(file, path) &&
              flipper_format_read_header(file, name, &version) &&
              furi_string_equal_str(name, SEQUENCE_TYPE) && version == SEQUENCE_VERSION &&
              flipper_format_read_uint32(file, "Steps", &count, 1) && count &&
              count <= IR_SEQUENCE_MAX_STEPS;
    for(size_t i = 0; ok && i < count; ++i) {
        uint32_t delay;
        ok = flipper_format_read_uint32(file, "Delay", &delay, 1) &&
             (!i ? delay == 0 : delay >= MIN_DELAY && delay <= MAX_DELAY) &&
             !INFRARED_ERROR_PRESENT(infrared_signal_read(signal, file, name)) &&
             infrared_sequence_add(seq, signal, furi_string_get_cstr(name), delay);
    }
    if(!ok) infrared_sequence_clear(seq);
    infrared_signal_free(signal);
    furi_string_free(name);
    flipper_format_free(file);
    return ok;
}
