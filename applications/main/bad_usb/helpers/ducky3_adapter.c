#include "ducky3_adapter.h"
#include <notification/notification_messages.h>
#include <ctype.h>

static bool mode_enabled(File* file) {
    storage_file_seek(file, 0, true);
    static const char marker[] = "REM DUCKY3";
    size_t matched = 0;
    bool invalid = false, found = false;
    uint8_t bytes[128];
    size_t count;
    do {
        count = storage_file_read(file, bytes, sizeof(bytes));
        for(size_t i = 0; i <= count; i++) {
            if(i == count && count == sizeof(bytes)) break;
            char c = i < count ? bytes[i] : '\n';
            if(c == '\n') {
                if(!invalid && matched == sizeof(marker) - 1) found = true;
                matched = 0;
                invalid = false;
            } else if(!invalid) {
                if(!matched && isspace((unsigned char)c)) continue;
                if(matched == sizeof(marker) - 1) {
                    if(!isspace((unsigned char)c)) invalid = true;
                } else if(c == marker[matched])
                    matched++;
                else
                    invalid = true;
            }
        }
    } while(count == sizeof(bytes));
    storage_file_seek(file, 0, true);
    return found;
}

static bool read_line(void* context, uint16_t line, char* buffer, size_t size) {
    BadUsbScript* script = context;
    if(line >= script->ducky3_line_count) return false;
    if(!storage_file_seek(script->ducky3_file, script->ducky3_offsets[line], true)) return false;
    uint32_t start = script->ducky3_offsets[line];
    uint64_t end = line + 1 < script->ducky3_line_count ? script->ducky3_offsets[line + 1] :
                                                          storage_file_size(script->ducky3_file);
    if(end < start || end - start > size + 1) return false;
    size_t length = end - start;
    size_t used = MIN(length, size);
    if(storage_file_read(script->ducky3_file, buffer, used) != used) return false;
    if(length > size) {
        char last;
        if(storage_file_read(script->ducky3_file, &last, 1) != 1 || last != '\n' || !used ||
           buffer[used - 1] != '\r')
            return false;
        used--;
    } else {
        if(used && buffer[used - 1] == '\n') used--;
        if(used && buffer[used - 1] == '\r') used--;
    }
    if(used >= size) return false;
    buffer[used] = 0;
    return true;
}
static bool read_builtin(void* context, const char* name, uint16_t* value) {
    BadUsbScript* script = context;
    if(!strcmp(name, "_CURRENT_VID") || !strcmp(name, "_CURRENT_PID")) {
        if(*script->interface != BadUsbHidInterfaceUsb) return false;
        uint16_t id = !strcmp(name, "_CURRENT_VID") ? script->hid_cfg->usb.vid :
                                                      script->hid_cfg->usb.pid;
        *value = (id << 8) | (id >> 8);
        return true;
    }
    if(!strcmp(name, "_CURRENT_ATTACKMODE")) {
        *value = 1;
        return true;
    }
    // Upstream BLE HID does not expose host LED replies.
    if(*script->interface != BadUsbHidInterfaceUsb) return false;
    uint8_t leds = script->hid->get_led_state(script->hid_inst);
    if(!strcmp(name, "_CAPSLOCK_ON"))
        *value = (leds & HID_KB_LED_CAPS) != 0;
    else if(!strcmp(name, "_NUMLOCK_ON"))
        *value = (leds & HID_KB_LED_NUM) != 0;
    else if(!strcmp(name, "_SCROLLLOCK_ON"))
        *value = (leds & HID_KB_LED_SCROLL) != 0;
    else if(!strcmp(name, "_SAVED_CAPSLOCK_ON"))
        *value = (script->ducky3_saved_leds & HID_KB_LED_CAPS) != 0;
    else if(!strcmp(name, "_SAVED_NUMLOCK_ON"))
        *value = (script->ducky3_saved_leds & HID_KB_LED_NUM) != 0;
    else if(!strcmp(name, "_SAVED_SCROLLLOCK_ON"))
        *value = (script->ducky3_saved_leds & HID_KB_LED_SCROLL) != 0;
    else
        return false;
    return true;
}
static uint32_t random_number(void* context) {
    UNUSED(context);
    return furi_hal_random_get();
}

bool ducky3_adapter_prepare(BadUsbScript* script, File* file) {
    if(!mode_enabled(file)) return true;
    script->ducky3_file = file;
    script->ducky3_offsets = calloc(DUCKY3_MAX_LINES, sizeof(uint32_t));
    if(!script->ducky3_offsets) {
        ducky_error(script, "Not enough memory for DuckyScript 3");
        return false;
    }
    uint32_t offset = 0;
    uint16_t count = 0;
    bool beginning = true;
    uint8_t bytes[128];
    size_t read;
    storage_file_seek(file, 0, true);
    while((read = storage_file_read(file, bytes, sizeof(bytes)))) {
        for(size_t i = 0; i < read; i++, offset++) {
            if(beginning) {
                if(count == DUCKY3_MAX_LINES) {
                    ducky_error(script, "DuckyScript 3 limit: 2048 lines");
                    return false;
                }
                script->ducky3_offsets[count++] = offset;
                beginning = false;
            }
            if(bytes[i] == '\n') beginning = true;
        }
    }
    script->ducky3_line_count = count;
    Ducky3Callbacks callbacks = {
        .read_line = read_line,
        .read_builtin = read_builtin,
        .random = random_number,
        .context = script};
    script->ducky3 = ducky3_alloc(callbacks, count);
    if(!script->ducky3) {
        ducky_error(script, "Not enough memory for DuckyScript 3");
        return false;
    }
    if(!ducky3_prepare(script->ducky3)) {
        script->st.error_line = ducky3_line(script->ducky3);
        ducky_error(script, "%s", ducky3_error(script->ducky3));
        return false;
    }
    script->st.line_nb = count;
    storage_file_seek(file, 0, true);
    return true;
}
void ducky3_adapter_reset(BadUsbScript* script) {
    if(script->ducky3) ducky3_reset(script->ducky3);
    script->ducky3_wait_mask = 0;
    script->ducky3_saved_leds = script->ducky3 && script->hid_initialized &&
                                        *script->interface == BadUsbHidInterfaceUsb ?
                                    script->hid->get_led_state(script->hid_inst) :
                                    0;
}
void ducky3_adapter_free(BadUsbScript* script) {
    ducky3_free(script->ducky3);
    free(script->ducky3_offsets);
}

static int32_t extended_command(BadUsbScript* script, const char* line) {
    if(!strcmp(line, "RELEASE_ALL") || !strcmp(line, "MOMENTUM_RESTART")) {
        script->hid->release_all(script->hid_inst);
        script->key_hold_nb = 0;
        if(!strcmp(line, "MOMENTUM_RESTART")) {
            script->defdelay = script->stringdelay = script->defstringdelay = script->repeat_cnt =
                0;
            script->ducky3_wait_mask = 0;
            furi_string_reset(script->line);
            furi_string_reset(script->line_prev);
        }
        return 0;
    }
    if(!strcmp(line, "INJECT_MOD")) return 0; // Upstream already supports standalone modifiers.
    if(!strncmp(line, "INJECT_MOD ", 11)) {
        uint16_t modifier = ducky_get_modifier_keycode_by_name(line + 11);
        if(!modifier) return ducky_error(script, "Unknown modifier %s", line + 11);
        script->hid->kb_press(script->hid_inst, modifier);
        script->hid->kb_release(script->hid_inst, modifier);
        return 0;
    }
    if(!strncmp(line, "WAIT_FOR_", 9) && strcmp(line, "WAIT_FOR_BUTTON_PRESS")) {
        if(*script->interface != BadUsbHidInterfaceUsb)
            return ducky_error(script, "Lock-key waits require USB");
        const char* p = line + 9;
        uint8_t mask;
        if(!strncmp(p, "CAPS_", 5)) {
            mask = HID_KB_LED_CAPS;
            p += 5;
        } else if(!strncmp(p, "NUM_", 4)) {
            mask = HID_KB_LED_NUM;
            p += 4;
        } else if(!strncmp(p, "SCROLL_", 7)) {
            mask = HID_KB_LED_SCROLL;
            p += 7;
        } else
            return ducky_error(script, "Unsupported wait command");
        uint8_t mode;
        if(!strcmp(p, "ON"))
            mode = 1;
        else if(!strcmp(p, "OFF"))
            mode = 0;
        else if(!strcmp(p, "CHANGE"))
            mode = 2;
        else
            return ducky_error(script, "Unsupported lock-key wait");
        script->ducky3_wait_initial = script->hid->get_led_state(script->hid_inst) & mask;
        script->ducky3_wait_mask = mask;
        script->ducky3_wait_mode = mode;
        return 20;
    }
    if(!strcmp(line, "SAVE_HOST_KEYBOARD_LOCK_STATE") ||
       !strcmp(line, "RESTORE_HOST_KEYBOARD_LOCK_STATE")) {
        if(*script->interface != BadUsbHidInterfaceUsb)
            return ducky_error(script, "Lock-key state requires USB");
        uint8_t current = script->hid->get_led_state(script->hid_inst);
        if(!strcmp(line, "SAVE_HOST_KEYBOARD_LOCK_STATE"))
            script->ducky3_saved_leds = current;
        else {
            const uint8_t masks[] = {HID_KB_LED_CAPS, HID_KB_LED_NUM, HID_KB_LED_SCROLL};
            const uint16_t keys[] = {
                HID_KEYBOARD_CAPS_LOCK, HID_KEYBOARD_LOCK_NUM_LOCK, HID_KEYBOARD_LOCK_SCROLL_LOCK};
            for(size_t i = 0; i < COUNT_OF(masks); i++)
                if((current ^ script->ducky3_saved_leds) & masks[i]) {
                    script->hid->kb_press(script->hid_inst, keys[i]);
                    script->hid->kb_release(script->hid_inst, keys[i]);
                }
        }
        return 0;
    }
    if(!strcmp(line, "LED_R") || !strcmp(line, "LED_G") || !strcmp(line, "LED_OFF")) {
        NotificationApp* notification = furi_record_open(RECORD_NOTIFICATION);
        const NotificationSequence* sequence =
            !strcmp(line, "LED_R") ?
                &sequence_set_only_red_255 :
                (!strcmp(line, "LED_G") ? &sequence_set_only_green_255 : &sequence_reset_rgb);
        notification_message(notification, sequence);
        furi_record_close(RECORD_NOTIFICATION);
        return 0;
    }
    return SCRIPT_STATE_CMD_UNKNOWN;
}

// DuckyScript 3 mode rejects unknown keywords instead of typing their first letter.
static bool valid_key_line(const char* p) {
    if(ducky_get_mouse_keycode_by_name(p)) return true;
    while(ducky_get_next_modifier_keycode_by_name(&p)) {
        if(*p == ' ' || *p == '-') p++;
    }
    if(!*p) return true;
    if(strlen(p) == 1) return true;
    uint16_t key = ducky_get_keycode_by_name(p);
    if(!key) return false;
    return strchr(p, ' ') == NULL;
}
int32_t ducky3_adapter_next(BadUsbScript* script) {
    if(script->ducky3_wait_mask) {
        uint8_t current = script->hid->get_led_state(script->hid_inst) & script->ducky3_wait_mask;
        bool ready = script->ducky3_wait_mode == 2 ?
                         current != script->ducky3_wait_initial :
                         (current != 0) == (script->ducky3_wait_mode != 0);
        if(!ready) return 20; // Yield to the existing stoppable worker.
        script->ducky3_wait_mask = 0;
    }
    Ducky3Status status = ducky3_step(script->ducky3);
    script->st.line_cur = ducky3_line(script->ducky3);
    if(status == Ducky3Continue) return 0;
    if(status == Ducky3Done) return SCRIPT_STATE_END;
    if(status == Ducky3Error) {
        script->st.error_line = script->st.line_cur;
        return ducky_error(script, "%s", ducky3_error(script->ducky3));
    }
    const char* line = ducky3_command(script->ducky3);
    furi_string_set(script->line_prev, script->line);
    furi_string_set_str(script->line, line);
    int32_t result = extended_command(script, line);
    if(result == SCRIPT_STATE_CMD_UNKNOWN) result = ducky_execute_cmd(script, line);
    if(result == SCRIPT_STATE_CMD_UNKNOWN) {
        if(!valid_key_line(line))
            result = ducky_error(script, "Unknown command %.35s", line);
        else
            result = ducky_parse_line(script, script->line);
    }
    if(result == SCRIPT_STATE_ERROR) script->st.error_line = script->st.line_cur;
    if(result < 0) return result;
    if(script->defdelay > INT32_MAX - (uint32_t)result)
        return ducky_error(script, "Delay exceeds supported range");
    return result + (int32_t)script->defdelay;
}
