#include "subghz_history.h"
#include <lib/subghz/receiver.h>
#include <lib/subghz/blocks/custom_btn.h>
#include <lib/subghz/protocols/alutech_at_4n.h>
#include <lib/subghz/protocols/came.h>
#include <lib/subghz/protocols/came_twee.h>
#include <lib/subghz/protocols/faac_slh.h>
#include <lib/subghz/protocols/keeloq.h>
#include <lib/subghz/protocols/nice_flor_s.h>

#include <furi.h>

#define TAG "SubGhzHistory"

typedef struct {
    FuriString* item_str;
    FlipperFormat* flipper_string;
    uint16_t tx_block;
    uint8_t type;
    SubGhzRadioPreset* preset;
    DateTime datetime;
    uint32_t hash_data;
    const SubGhzProtocol* protocol;
    uint16_t repeats;
    float latitude;
    float longitude;
} SubGhzHistoryItem;

ARRAY_DEF(SubGhzHistoryItemArray, SubGhzHistoryItem, M_POD_OPLIST) //-V658

#define M_OPL_SubGhzHistoryItemArray_t() ARRAY_OPLIST(SubGhzHistoryItemArray, M_POD_OPLIST)

typedef struct {
    SubGhzHistoryItemArray_t data;
} SubGhzHistoryStruct;

static void subghz_history_tx_block_refresh(SubGhzHistory* instance);

struct SubGhzHistory {
    SchoolHistory school;
    uint32_t last_update_air_time;
    uint16_t last_index_write;
    // 32-bit, not the decoders' 8-bit hash: far fewer distinct signals collide and get
    // dropped as repeats of each other
    uint32_t code_last_hash_data;
    bool code_last_hash_data_set;
    bool full;
    FuriString* tmp_string;
    SubGhzHistoryStruct* history;
};

SubGhzHistory* subghz_history_alloc(void) {
    SubGhzHistory* instance = malloc(sizeof(SubGhzHistory));
    instance->school = (SchoolHistory){0};
    instance->tmp_string = furi_string_alloc();
    instance->history = malloc(sizeof(SubGhzHistoryStruct));
    SubGhzHistoryItemArray_init(instance->history->data);
    instance->full = false;
    return instance;
}

void subghz_history_free(SubGhzHistory* instance) {
    furi_assert(instance);
    furi_string_free(instance->tmp_string);
    for
        M_EACH(item, instance->history->data, SubGhzHistoryItemArray_t) {
            furi_string_free(item->item_str);
            furi_string_free(item->preset->name);
            free(item->preset);
            flipper_format_free(item->flipper_string);
            item->type = 0;
        }
    SubGhzHistoryItemArray_clear(instance->history->data);
    free(instance->history);
    free(instance);
}

uint32_t subghz_history_get_hash_data(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->hash_data;
}

const SubGhzProtocol* subghz_history_get_protocol(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->protocol;
}

uint16_t subghz_history_get_repeats(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->repeats;
}

float subghz_history_get_latitude(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->latitude;
}

float subghz_history_get_longitude(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->longitude;
}

uint32_t subghz_history_get_frequency(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->preset->frequency;
}

SubGhzRadioPreset* subghz_history_get_radio_preset(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->preset;
}

const char* subghz_history_get_preset(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return furi_string_get_cstr(item->preset->name);
}

void subghz_history_reset(SubGhzHistory* instance) {
    furi_assert(instance);
    furi_string_reset(instance->tmp_string);
    for
        M_EACH(item, instance->history->data, SubGhzHistoryItemArray_t) {
            furi_string_free(item->item_str);
            furi_string_free(item->preset->name);
            free(item->preset);
            flipper_format_free(item->flipper_string);
            item->type = 0;
        }
    instance->school = (SchoolHistory){0};
    SubGhzHistoryItemArray_reset(instance->history->data);
    subghz_txrx_tx_block_reserve(SUBGHZ_TX_MIN_FREE_BLOCK_DEFAULT);
    instance->full = false;
    instance->last_index_write = 0;
    instance->code_last_hash_data = 0;
    instance->code_last_hash_data_set = false;
    instance->last_update_air_time = 0;
}

void subghz_history_delete_item(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);

    if(idx < SubGhzHistoryItemArray_size(instance->history->data)) {
        SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
        furi_string_free(item->item_str);
        furi_string_free(item->preset->name);
        free(item->preset);
        flipper_format_free(item->flipper_string);
        item->type = 0;
        school_remove(&instance->school, idx);
        SubGhzHistoryItemArray_remove_v(instance->history->data, idx, idx + 1);
        instance->last_index_write--;
        // Something real changed, so the next check measures the heap as it is now
        instance->full = false;
        subghz_history_tx_block_refresh(instance);
    }
}

uint16_t subghz_history_get_item(SubGhzHistory* instance) {
    furi_assert(instance);
    return instance->last_index_write;
}

uint8_t subghz_history_get_type_protocol(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    return item->type;
}

const char* subghz_history_get_protocol_name(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    if(!item || !item->flipper_string) {
        FURI_LOG_E(TAG, "Missing Item");
        furi_string_reset(instance->tmp_string);
        return furi_string_get_cstr(instance->tmp_string);
    }
    flipper_format_rewind(item->flipper_string);
    if(!flipper_format_read_string(item->flipper_string, "Protocol", instance->tmp_string)) {
        FURI_LOG_E(TAG, "Missing Protocol");
        furi_string_reset(instance->tmp_string);
    }
    return furi_string_get_cstr(instance->tmp_string);
}

DateTime subghz_history_get_datetime(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    if(item) {
        return item->datetime;
    } else {
        return (DateTime){};
    }
}

FlipperFormat* subghz_history_get_raw_data(SubGhzHistory* instance, uint16_t idx) {
    furi_assert(instance);
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    if(item->flipper_string) {
        return item->flipper_string;
    } else {
        return NULL;
    }
}
// The held send block only has to cover the widest protocol still in the list, so it is
// resized whenever that changes. Growing can fail, which is what turns a signal away
static void subghz_history_tx_block_refresh(SubGhzHistory* instance) {
    size_t need = 0;
    for(size_t i = 0; i < SubGhzHistoryItemArray_size(instance->history->data); i++) {
        const uint16_t item_need =
            SubGhzHistoryItemArray_get(instance->history->data, i)->tx_block;
        if(item_need > need) need = item_need;
    }
    subghz_txrx_tx_block_reserve((need != 0) ? need : SUBGHZ_TX_MIN_FREE_BLOCK_DEFAULT);
}

// Is there heap left for one more signal of this type, with a send still possible. The
// slack is what a history that already reads full has to get back before it reads otherwise
static bool subghz_history_has_room_for(uint8_t type, size_t slack) {
    const bool raw = (type == SubGhzProtocolTypeBinRAW);
    const size_t reserve =
        (raw ? SUBGHZ_HISTORY_RESERVE_RAW : SUBGHZ_HISTORY_RESERVE_ITEM) + slack;
    size_t block = raw ? SUBGHZ_HISTORY_BLOCK_RAW : SUBGHZ_HISTORY_BLOCK_ITEM;
    // Only what the record itself asks for is measured here. Whether a send is still
    // possible is the send block's business and the popup's: a receiver that stops
    // receiving because a send might not fit is the wrong way round, and the block it
    // would be waiting for is one that dropping records cannot produce
    block += slack + SUBGHZ_HISTORY_BLOCK_OVERHEAD;
    return (memmgr_get_free_heap() >= reserve) && (memmgr_heap_get_max_free_block() >= block);
}

bool subghz_history_is_full(SubGhzHistory* instance, uint8_t type) {
    furi_assert(instance);
    if(instance->last_index_write >= SUBGHZ_HISTORY_CAPACITY) return true;
    instance->full =
        !subghz_history_has_room_for(type, instance->full ? SUBGHZ_HISTORY_FULL_CLEAR_SLACK : 0);
    return instance->full;
}

bool subghz_history_needs_heap(SubGhzHistory* instance, uint8_t type) {
    furi_assert(instance);
    const size_t reserve = (type == SubGhzProtocolTypeBinRAW) ? SUBGHZ_HISTORY_RESERVE_RAW :
                                                                SUBGHZ_HISTORY_RESERVE_ITEM;
    return memmgr_get_free_heap() < reserve;
}

bool subghz_history_get_text_space_left(
    SubGhzHistory* instance,
    FuriString* output,
    uint8_t type,
    bool unlimited,
    bool show_sats,
    uint8_t sats) {
    furi_assert(instance);
    if(!unlimited && subghz_history_is_full(instance, type)) {
        if(output != NULL) furi_string_printf(output, "   Memory is FULL");
        return true;
    }
    if(output != NULL) {
        if(show_sats) {
            furi_string_printf(output, "%u", sats);
        } else {
            furi_string_printf(output, "%02u", instance->last_index_write);
        }
    }
    return false;
}

uint16_t subghz_history_get_last_index(SubGhzHistory* instance) {
    return instance->last_index_write;
}
void subghz_history_get_text_item_menu(SubGhzHistory* instance, FuriString* output, uint16_t idx) {
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    furi_string_set(output, item->item_str);
}

void subghz_history_get_time_item_menu(SubGhzHistory* instance, FuriString* output, uint16_t idx) {
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_get(instance->history->data, idx);
    DateTime* t = &item->datetime;
    furi_string_printf(output, "%.2d:%.2d:%.2d", t->hour, t->minute, t->second);
}

/* Several decoders carry more than one remote family, and each names the one it just decoded
 * on its info screen. The list has to agree, or the same remote reads as two different things
 * depending on where you look. Everything here is read from the serialized signal except the
 * SLH maker, which is resolved from the keystore and deliberately not written to the file. */
static void
    subghz_history_name_variant(FuriString* name, FlipperFormat* fff, FuriString* scratch) {
    const char* protocol = furi_string_get_cstr(name);
    uint32_t bits = 0;

    if(!flipper_format_rewind(fff) || !flipper_format_read_uint32(fff, "Bit", &bits, 1)) {
        bits = 0;
    }

    if(!strcmp(protocol, SUBGHZ_PROTOCOL_KEELOQ_NAME)) {
        if(flipper_format_rewind(fff) && flipper_format_read_string(fff, "Manufacture", scratch)) {
            uint32_t te = 0;
            if(flipper_format_rewind(fff) && flipper_format_read_uint32(fff, "TE", &te, 1) &&
               (te == KEELOQ_TE_FAST)) {
                furi_string_printf(name, "KL HR %s", furi_string_get_cstr(scratch));
            } else {
                furi_string_printf(name, "KL %s", furi_string_get_cstr(scratch));
            }
        }
    } else if(!strcmp(protocol, SUBGHZ_PROTOCOL_CAME_NAME)) {
        // These display helpers are private to the firmware in API 88.38.
        if(bits == 25 || bits == 42) {
            furi_string_set_str(name, "Prastel");
        } else if(bits == 18) {
            furi_string_set_str(name, "Airforce");
        }
    } else if(!strcmp(protocol, SUBGHZ_PROTOCOL_NICE_FLOR_S_NAME)) {
        uint8_t ic[2] = {0};
        uint32_t no_ic = 0;
        const bool o_code =
            (flipper_format_rewind(fff) && flipper_format_read_hex(fff, "IC", ic, sizeof(ic))) ||
            (flipper_format_rewind(fff) && flipper_format_read_uint32(fff, "No_IC", &no_ic, 1));
        if(o_code) {
            furi_string_set_str(name, "Nice O-Code");
        } else if(bits == 72) {
            furi_string_set_str(name, "Nice One");
        }
    }
}

static bool subghz_history_is_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

// Find "<key>[0x]<HEX>" bounded by whitespace/EOL (skips words like "Btn:left" or "Cnt:????")
static bool subghz_history_find_hex(
    const char* text,
    const char* key,
    const char** start_out,
    size_t* len_out) {
    const size_t klen = strlen(key);
    const char* p = text;
    while((p = strstr(p, key)) != NULL) {
        if((p == text) || (p[-1] == ' ') || (p[-1] == '\n') || (p[-1] == '\r')) {
            const char* v = p + klen;
            if((v[0] == '0') && ((v[1] == 'x') || (v[1] == 'X'))) v += 2;
            const char* end = v;
            while(subghz_history_is_hex(*end)) {
                end++;
            }
            if((end > v) &&
               ((*end == '\0') || (*end == ' ') || (*end == '\r') || (*end == '\n'))) {
                *start_out = v;
                *len_out = (size_t)(end - v);
                return true;
            }
        }
        p += klen;
    }
    return false;
}

static bool subghz_history_all_zeros(const char* s, size_t len) {
    for(size_t i = 0; i < len; i++) {
        if(s[i] != '0') return false;
    }
    return true;
}

static bool subghz_history_format_dynamic_item(
    SubGhzProtocolDecoderBase* decoder_base,
    FuriString* scratch,
    FuriString* name,
    FuriString* out_item) {
    furi_string_reset(scratch);
    if(!subghz_protocol_decoder_base_get_string(decoder_base, scratch)) return false;
    subghz_custom_btns_reset();

    const char* text = furi_string_get_cstr(scratch);
    // Reuse the existing detail line "<maker> <digits>bit" for the SLH label.
    if(!strcmp(decoder_base->protocol->name, SUBGHZ_PROTOCOL_FAAC_SLH_NAME)) {
        const char* end = strchr(text, '\r');
        if(end && end - text > 5 && !strncmp(end - 3, "bit", 3)) {
            const char* digits = end - 3;
            while(digits > text && digits[-1] >= '0' && digits[-1] <= '9')
                digits--;
            if(digits < end - 3 && digits > text + 1 && digits[-1] == ' ')
                furi_string_printf(name, "%.*s", (int)(digits - text - 1), text);
        }
    }
    const char* display_name = furi_string_get_cstr(name);
    const char* id = NULL;
    size_t id_len = 0;
    bool from_fix = false;

    if(!subghz_history_find_hex(text, "Sn:", &id, &id_len) &&
       !subghz_history_find_hex(text, "Serial:", &id, &id_len) &&
       !subghz_history_find_hex(text, "Id:", &id, &id_len)) {
        if(!subghz_history_find_hex(text, "Fix:", &id, &id_len)) return false;
        from_fix = true;
    }

    const char* proto = decoder_base->protocol->name;
    // KeeLoq's Fix is 4-bit btn + 28-bit serial; strip the button nibble to show actual Sn
    if(from_fix && (id_len == 8) && !strcmp(proto, SUBGHZ_PROTOCOL_KEELOQ_NAME)) {
        id++;
        id_len--;
    }

    const char* btn = NULL;
    size_t btn_len = 0;
    if(!subghz_history_find_hex(text, "Btn:", &btn, &btn_len)) {
        subghz_history_find_hex(text, "SwID:", &btn, &btn_len);
    }

    // Missing rainbow table/keystore causes decoders to zero both Sn and Btn; fall back to Key
    if(subghz_history_all_zeros(id, id_len) && (!btn || subghz_history_all_zeros(btn, btn_len))) {
        return false;
    }

    while(btn && (btn_len > 1) && (*btn == '0')) {
        btn++;
        btn_len--;
    }

    // \t lets receiver trim protocol name to keep Sn whole; \v keeps full name (Alutech AT-4N)
    const char sep = (!strcmp(proto, SUBGHZ_PROTOCOL_ALUTECH_AT_4N_NAME)) ? '\v' : '\t';
    if(btn) {
        furi_string_printf(
            out_item, "%s%c%.*s/%.*s", display_name, sep, (int)id_len, id, (int)btn_len, btn);
    } else {
        furi_string_printf(out_item, "%s%c%.*s", display_name, sep, (int)id_len, id);
    }
    return true;
}

SchoolTrace subghz_history_get_trace(SubGhzHistory* instance, uint16_t idx) {
    return school_lookup(&instance->school, idx);
}

bool subghz_history_add_to_history(
    SubGhzHistory* instance,
    void* context,
    SubGhzRadioPreset* preset,
    const SchoolTrace* trace,
    uint32_t air_time) {
    furi_assert(instance);
    furi_assert(context);

    SubGhzProtocolDecoderBase* decoder_base = context;
    if(subghz_history_is_full(instance, decoder_base->protocol->type)) return false;

    uint32_t code_hash_data = subghz_protocol_decoder_base_get_hash_data_long(decoder_base);
    //the "have we seen anything at all" flag matters: without it a signal whose hash is
    //zero would match the value the filter starts out with and never reach the history
    //
    //the window is measured in air time, not wall time. a transmitter repeats its frame
    //for as long as the button is held, and the decoders only report a frame once they
    //see the gap that ends it - for the last repeat of a burst that gap is the silence
    //afterwards, which is not measured until the receiver picks up an edge again, so the
    //repeat can be reported seconds after it was actually sent. air time counts what was
    //decoded, so it puts the repeat right next to the ones before it
    //
    //600 rather than 500: Hormann BiSecur remotes leave a longer gap between repeats
    if(instance->code_last_hash_data_set && (instance->code_last_hash_data == code_hash_data) &&
       ((air_time - instance->last_update_air_time) < 600)) {
        instance->last_update_air_time = air_time;
        return false;
    }

    // How many times this exact signal was seen before, shown next to it in the list
    uint16_t repeats = 0;
    for(size_t i = SubGhzHistoryItemArray_size(instance->history->data); i-- > 0;) {
        const SubGhzHistoryItem* search = SubGhzHistoryItemArray_cget(instance->history->data, i);
        if(search->hash_data == code_hash_data && search->protocol == decoder_base->protocol) {
            repeats = search->repeats + 1;
            break;
        }
    }

    // Widen the held block so this signal stays sendable. A repeat that was just suppressed
    // never gets here, so it cannot widen it for a record nobody keeps. Failing is allowed:
    // the record is kept either way and the send says so if it comes to that, which beats
    // turning away signals over a block no amount of deleting can produce. The size is
    // remembered with the record so a later delete can try again
    const size_t tx_block = subghz_txrx_tx_block_need(decoder_base->protocol->name);
    if(tx_block > subghz_txrx_tx_block_size()) {
        subghz_txrx_tx_block_reserve(tx_block);
    }

    instance->code_last_hash_data = code_hash_data;
    instance->code_last_hash_data_set = true;
    instance->last_update_air_time = air_time;

    FuriString* text = furi_string_alloc();
    SubGhzHistoryItem* item = SubGhzHistoryItemArray_push_raw(instance->history->data);
    item->preset = malloc(sizeof(SubGhzRadioPreset));
    // Per-signal, so a protocol with more than one frame format gets the right icon
    item->type = subghz_protocol_decoder_base_get_type(decoder_base);
    item->tx_block = (uint16_t)tx_block;
    item->preset->frequency = preset->frequency;
    item->preset->name = furi_string_alloc();
    furi_string_set(item->preset->name, preset->name);
    item->preset->data = preset->data;
    item->preset->data_size = preset->data_size;
    item->preset->latitude = preset->latitude;
    item->preset->longitude = preset->longitude;
    furi_hal_rtc_get_datetime(&item->datetime);
    item->hash_data = code_hash_data;
    school_remember(&instance->school, instance->last_index_write, trace);
    item->protocol = decoder_base->protocol;
    item->repeats = repeats;
    item->latitude = preset->latitude;
    item->longitude = preset->longitude;

    item->item_str = furi_string_alloc();
    item->flipper_string = flipper_format_string_alloc();
    subghz_protocol_decoder_base_serialize(decoder_base, item->flipper_string, preset);

    // A decoder that can describe its signal in one line knows better than the generic
    // name + key formatting below
    if(decoder_base->protocol->decoder && decoder_base->protocol->decoder->get_string_brief) {
        decoder_base->protocol->decoder->get_string_brief(decoder_base, item->item_str);
        furi_string_free(text);
        instance->last_index_write++;
        return true;
    }

    do {
        if(!flipper_format_rewind(item->flipper_string)) {
            FURI_LOG_E(TAG, "Rewind error");
            break;
        }
        if(!flipper_format_read_string(item->flipper_string, "Protocol", instance->tmp_string)) {
            FURI_LOG_E(TAG, "Missing Protocol");
            break;
        }
        if(!flipper_format_rewind(item->flipper_string)) {
            FURI_LOG_E(TAG, "Rewind error");
            break;
        }
        uint8_t key_data[sizeof(uint64_t)] = {0};
        if(!flipper_format_read_hex(item->flipper_string, "Key", key_data, sizeof(uint64_t))) {
            FURI_LOG_D(TAG, "No Key");
        }
        uint64_t data = 0;
        for(uint8_t i = 0; i < sizeof(uint64_t); i++) {
            data = (data << 8) | key_data[i];
        }
        subghz_history_name_variant(instance->tmp_string, item->flipper_string, text);
        const bool show_sn = (item->type == SubGhzProtocolTypeDynamic) ||
                             !strcmp(decoder_base->protocol->name, SUBGHZ_PROTOCOL_CAME_TWEE_NAME);
        if(show_sn && subghz_history_format_dynamic_item(
                          decoder_base, text, instance->tmp_string, item->item_str)) {
            // Formatted as protocol name + Sn[/Btn]
        } else if(data != 0) {
            if(!(uint32_t)(data >> 32)) {
                furi_string_printf(
                    item->item_str,
                    "%s %lX",
                    furi_string_get_cstr(instance->tmp_string),
                    (uint32_t)(data & 0xFFFFFFFF));
            } else {
                furi_string_printf(
                    item->item_str,
                    "%s %lX%08lX",
                    furi_string_get_cstr(instance->tmp_string),
                    (uint32_t)(data >> 32),
                    (uint32_t)(data & 0xFFFFFFFF));
            }
        } else {
            furi_string_printf(item->item_str, "%s", furi_string_get_cstr(instance->tmp_string));
        }

    } while(false);

    furi_string_free(text);
    instance->last_index_write++;
    return true;
}

void subghz_history_remove_duplicates(SubGhzHistory* instance) {
    furi_assert(instance);

    // Keep the newest record of every signal. Indices rather than iterators or element
    // pointers: a delete shifts everything after it down by one, including the record that
    // is being compared against
    for(size_t i = SubGhzHistoryItemArray_size(instance->history->data); i-- > 0;) {
        for(size_t j = i; j-- > 0;) {
            const SubGhzHistoryItem* newest =
                SubGhzHistoryItemArray_cget(instance->history->data, i);
            const SubGhzHistoryItem* older =
                SubGhzHistoryItemArray_cget(instance->history->data, j);
            if(older->hash_data == newest->hash_data && older->protocol == newest->protocol) {
                subghz_history_delete_item(instance, j);
                i--; // the newest record moved down into the gap
            }
        }
    }
}
