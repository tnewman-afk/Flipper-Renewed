#include "../subghz_i.h"
#include <lib/toolbox/value_index.h>

#define TAG "SubGhzSceneReceiverConfig"

#define SETTING_INDEX_NONE 0xFF

// Items move: Manual Freq only shows in debug mode, and Read RAW gets a shorter list. So
// whatever has to be found again is remembered by where it actually landed
static uint8_t item_index_manual_freq = SETTING_INDEX_NONE;
static uint8_t item_index_repeater = SETTING_INDEX_NONE;
static uint8_t item_index_remove_duplicates = SETTING_INDEX_NONE;
static uint8_t item_index_reset = SETTING_INDEX_NONE;
static uint8_t item_index_lock = SETTING_INDEX_NONE;

static VariableItem* frequency_item = NULL;
static VariableItem* manual_freq_item = NULL;
static VariableItem* hopping_item = NULL;
static VariableItem* bin_raw_item = NULL;

static bool freq_input_open = false;
static uint32_t manual_frequency = 0;

#define RAW_THRESHOLD_RSSI_COUNT 11
const char* const raw_threshold_rssi_text[RAW_THRESHOLD_RSSI_COUNT] = {
    "-----",
    "-85.0",
    "-80.0",
    "-75.0",
    "-70.0",
    "-65.0",
    "-60.0",
    "-55.0",
    "-50.0",
    "-45.0",
    "-40.0",

};
const float raw_threshold_rssi_value[RAW_THRESHOLD_RSSI_COUNT] = {
    -90.0f,
    -85.0f,
    -80.0f,
    -75.0f,
    -70.0f,
    -65.0f,
    -60.0f,
    -55.0f,
    -50.0f,
    -45.0f,
    -40.0f,
};

#define HOPPING_MODE_COUNT 12
const char* const hopping_mode_text[HOPPING_MODE_COUNT] = {
    "OFF",
    "-90dBm",
    "-85dBm",
    "-80dBm",
    "-75dBm",
    "-70dBm",
    "-65dBm",
    "-60dBm",
    "-55dBm",
    "-50dBm",
    "-45dBm",
    "-40dBm",

};
const float hopping_mode_value[HOPPING_MODE_COUNT] = {
    NAN,
    -90.0f,
    -85.0f,
    -80.0f,
    -75.0f,
    -70.0f,
    -65.0f,
    -60.0f,
    -55.0f,
    -50.0f,
    -45.0f,
    -40.0f,
};

#define COMBO_BOX_COUNT 2

const uint32_t hopping_value[COMBO_BOX_COUNT] = {
    SubGhzHopperStateOFF,
    SubGhzHopperStateRunning,
};

const uint32_t speaker_value[COMBO_BOX_COUNT] = {
    SubGhzSpeakerStateShutdown,
    SubGhzSpeakerStateEnable,
};

const uint32_t bin_raw_value[COMBO_BOX_COUNT] = {
    SubGhzProtocolFlag_Decodable,
    SubGhzProtocolFlag_Decodable | SubGhzProtocolFlag_BinRAW,
};

const char* const combobox_text[COMBO_BOX_COUNT] = {
    "OFF",
    "ON",
};

#define REPEATER_COUNT 4
const char* const repeater_text[REPEATER_COUNT] = {
    "OFF",
    "Normal",
    "Long",
    "Short",
};
const uint32_t repeater_value[REPEATER_COUNT] = {
    SubGhzRepeaterStateOff,
    SubGhzRepeaterStateOn,
    SubGhzRepeaterStateOnLong,
    SubGhzRepeaterStateOnShort,
};

static void subghz_scene_receiver_config_format_freq(char* buf, size_t size, uint32_t frequency) {
    if((frequency % 10000UL) != 0) {
        snprintf(buf, size, "%lu.%03lu", frequency / 1000000UL, (frequency % 1000000UL) / 1000UL);
    } else {
        snprintf(buf, size, "%lu.%02lu", frequency / 1000000UL, (frequency % 1000000UL) / 10000UL);
    }
}

static void
    subghz_scene_receiver_config_format_freq_khz(char* buf, size_t size, uint32_t frequency) {
    snprintf(buf, size, "%lu.%03lu", frequency / 1000000UL, (frequency % 1000000UL) / 1000UL);
}

static bool
    subghz_scene_receiver_config_frequency_in_list(SubGhzSetting* setting, uint32_t frequency) {
    for(size_t i = 0; i < subghz_setting_get_frequency_count(setting); i++) {
        if(frequency == subghz_setting_get_frequency(setting, i)) {
            return true;
        }
    }
    return false;
}

static void subghz_scene_receiver_config_set_ignore_filter(
    VariableItem* item,
    SubGhzProtocolFilter filter) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    variable_item_set_current_value_text(item, combobox_text[index]);

    if(index == 0) {
        CLEAR_BIT(subghz->ignore_filter, filter);
    } else {
        SET_BIT(subghz->ignore_filter, filter);
    }

    subghz->last_settings->ignore_filter = subghz->ignore_filter;
    // Ignored protocols are skipped by the receiver itself, not decoded and then dropped
    subghz_txrx_receiver_set_ignore_filter(subghz->txrx, subghz->ignore_filter);
}

uint8_t subghz_scene_receiver_config_next_frequency(const uint32_t value, void* context) {
    furi_assert(context);
    SubGhz* subghz = context;
    SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);
    size_t count = subghz_setting_get_frequency_count(setting);

    uint8_t nearest_index = subghz_setting_get_frequency_default_index(setting);
    uint32_t nearest_diff = UINT32_MAX;
    for(size_t i = 0; i < count; i++) {
        uint32_t freq = subghz_setting_get_frequency(setting, i);
        if(value == freq) {
            return i;
        }
        uint32_t diff = (value > freq) ? (value - freq) : (freq - value);
        if(diff < nearest_diff) {
            nearest_diff = diff;
            nearest_index = i;
        }
    }
    return nearest_index;
}

uint8_t subghz_scene_receiver_config_next_preset(const char* preset_name, void* context) {
    furi_assert(context);
    SubGhz* subghz = context;
    uint8_t index = 0;
    SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);

    for(size_t i = 0; i < subghz_setting_get_preset_count(setting); i++) {
        if(!strcmp(subghz_setting_get_preset_name(setting, i), preset_name)) {
            index = i;
            break;
        } else {
            //  index = subghz_setting_get_frequency_default_index(setting);
        }
    }
    return index;
}

uint8_t subghz_scene_receiver_config_hopper_value_index(void* context) {
    furi_assert(context);
    SubGhz* subghz = context;

    if(subghz_txrx_hopper_get_state(subghz->txrx) == SubGhzHopperStateOFF) {
        return 0;
    } else {
        if(frequency_item) {
            variable_item_set_current_value_text(frequency_item, " -----");
        }
        if(manual_freq_item) {
            variable_item_set_current_value_text(manual_freq_item, " -----");
        }
        return value_index_float(
            subghz->last_settings->hopping_threshold, hopping_mode_value, HOPPING_MODE_COUNT);
    }
}

static void subghz_scene_receiver_config_apply_manual_frequency(SubGhz* subghz, uint32_t freq) {
    SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);
    SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);

    // Selecting a manual frequency disables hopping so the radio tunes to it directly
    if(subghz_txrx_hopper_get_state(subghz->txrx) != SubGhzHopperStateOFF) {
        subghz_txrx_hopper_set_state(subghz->txrx, SubGhzHopperStateOFF);
        subghz->last_settings->enable_hopping = false;
        subghz->last_settings->hopping_threshold = hopping_mode_value[0];
        if(hopping_item) {
            variable_item_set_current_value_index(hopping_item, 0);
            variable_item_set_current_value_text(hopping_item, hopping_mode_text[0]);
            variable_item_set_item_label(hopping_item, "Hopping");
        }
    }

    subghz_txrx_set_tx_power(preset.data, preset.data_size, subghz->tx_power);
    subghz_txrx_set_preset(
        subghz->txrx,
        furi_string_get_cstr(preset.name),
        freq,
        NAN,
        NAN,
        preset.data,
        preset.data_size);

    preset = subghz_txrx_get_preset(subghz->txrx);
    subghz->last_settings->frequency = preset.frequency;
    if(subghz_scene_receiver_config_frequency_in_list(setting, preset.frequency)) {
        subghz_setting_set_default_frequency(setting, preset.frequency);
    }

    if(frequency_item) {
        char text_buf[12] = {0};
        subghz_scene_receiver_config_format_freq(text_buf, sizeof(text_buf), preset.frequency);
        variable_item_set_current_value_index(
            frequency_item, subghz_scene_receiver_config_next_frequency(preset.frequency, subghz));
        variable_item_set_current_value_text(frequency_item, text_buf);
    }
    if(manual_freq_item) {
        char text_buf[12] = {0};
        subghz_scene_receiver_config_format_freq_khz(text_buf, sizeof(text_buf), preset.frequency);
        variable_item_set_current_value_text(manual_freq_item, text_buf);
    }
}

// Receiving only needs a frequency the radio can tune to; whether it may also send there is
// the region's call, made when it sends
static bool subghz_scene_receiver_config_freq_validator(
    int32_t value_khz,
    FuriString* error,
    void* context) {
    SubGhz* subghz = context;
    const uint32_t freq_hz = (uint32_t)value_khz * 1000UL;
    if(subghz_txrx_radio_device_is_frequency_valid(subghz->txrx, freq_hz)) {
        return true;
    }
    const char* band;
    if(value_khz < 370000) {
        band = "Out of range\n281-361 MHz";
    } else if(value_khz < 615000) {
        band = "Out of range\n378-481 MHz";
    } else {
        band = "Out of range\n749-962 MHz";
    }
    furi_string_set_str(error, band);
    return false;
}

static void subghz_scene_receiver_config_freq_input_callback(void* context, int32_t value_khz) {
    SubGhz* subghz = context;
    manual_frequency = (uint32_t)value_khz * 1000UL;
    view_dispatcher_send_custom_event(subghz->view_dispatcher, SubGhzCustomEventWheelInputDone);
}

static void subghz_scene_receiver_config_set_frequency(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);

    if(subghz_txrx_hopper_get_state(subghz->txrx) == SubGhzHopperStateOFF) {
        char text_buf[12] = {0};
        uint32_t frequency = subghz_setting_get_frequency(setting, index);
        SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);

        subghz_scene_receiver_config_format_freq(text_buf, sizeof(text_buf), frequency);
        variable_item_set_current_value_text(item, text_buf);

        //Set TX Power
        subghz_txrx_set_tx_power(preset.data, preset.data_size, subghz->tx_power);

        //Set the preset now.
        subghz_txrx_set_preset(
            subghz->txrx,
            furi_string_get_cstr(preset.name),
            frequency,
            NAN,
            NAN,
            preset.data,
            preset.data_size);

        preset = subghz_txrx_get_preset(subghz->txrx);

        subghz->last_settings->frequency = preset.frequency;
        subghz_setting_set_default_frequency(setting, preset.frequency);

        if(manual_freq_item) {
            subghz_scene_receiver_config_format_freq_khz(
                text_buf, sizeof(text_buf), preset.frequency);
            variable_item_set_current_value_text(manual_freq_item, text_buf);
        }
    } else {
        variable_item_set_current_value_index(
            item, subghz_setting_get_frequency_default_index(setting));
    }
}

static void subghz_scene_receiver_config_set_preset(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);

    const char* preset_name = subghz_setting_get_preset_name(setting, index);
    variable_item_set_current_value_text(item, preset_name);
    //subghz->last_settings->preset = index;
    SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);
    uint8_t* preset_data = subghz_setting_get_preset_data(setting, index);
    size_t preset_data_size = subghz_setting_get_preset_data_size(setting, index);

    //Edit TX power, if necessary.
    subghz_txrx_set_tx_power(preset_data, preset_data_size, subghz->tx_power);

    subghz_txrx_set_preset(
        subghz->txrx, preset_name, preset.frequency, NAN, NAN, preset_data, preset_data_size);
    subghz->last_settings->preset_index = index;
}

static void subghz_scene_receiver_config_set_hopping(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);

    variable_item_set_current_value_text(item, hopping_mode_text[index]);

    if(index == 0) {
        char text_buf[12] = {0};
        uint32_t frequency = subghz->last_settings->frequency;
        if(!frequency || !subghz_txrx_radio_device_is_frequency_valid(subghz->txrx, frequency)) {
            frequency = subghz_setting_get_default_frequency(setting);
        }
        SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);

        subghz_scene_receiver_config_format_freq(text_buf, sizeof(text_buf), frequency);
        if(frequency_item) {
            variable_item_set_current_value_text(frequency_item, text_buf);
            variable_item_set_current_value_index(
                frequency_item, subghz_scene_receiver_config_next_frequency(frequency, subghz));
        }
        if(manual_freq_item) {
            subghz_scene_receiver_config_format_freq_khz(text_buf, sizeof(text_buf), frequency);
            variable_item_set_current_value_text(manual_freq_item, text_buf);
        }

        //Edit TX power, if necessary.
        subghz_txrx_set_tx_power(preset.data, preset.data_size, subghz->tx_power);

        // Maybe better add one more function with only with the frequency argument?
        subghz_txrx_set_preset(
            subghz->txrx,
            furi_string_get_cstr(preset.name),
            frequency,
            NAN,
            NAN,
            preset.data,
            preset.data_size);
        variable_item_set_item_label(item, "Hopping");
    } else {
        if(frequency_item) {
            variable_item_set_current_value_text(frequency_item, " -----");
            variable_item_set_current_value_index(
                frequency_item, subghz_setting_get_frequency_default_index(setting));
        }
        if(manual_freq_item) {
            variable_item_set_current_value_text(manual_freq_item, " -----");
        }

        variable_item_set_item_label(item, "Hopping RSSI");
    }
    subghz->last_settings->enable_hopping = index != 0;
    subghz->last_settings->hopping_threshold = hopping_mode_value[index];
    subghz_txrx_hopper_set_state(
        subghz->txrx, index != 0 ? SubGhzHopperStateRunning : SubGhzHopperStateOFF);
}

static void subghz_scene_receiver_config_set_speaker(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    variable_item_set_current_value_text(item, combobox_text[index]);
    subghz_txrx_speaker_set_state(subghz->txrx, speaker_value[index]);
    subghz->last_settings->enable_sound = (speaker_value[index] == SubGhzSpeakerStateEnable);
}

static void subghz_scene_receiver_config_set_bin_raw(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    variable_item_set_current_value_text(item, combobox_text[index]);
    subghz->filter = bin_raw_value[index];
    subghz_txrx_receiver_set_filter(subghz->txrx, subghz->filter);

    // We can set here, but during subghz_last_settings_save filter was changed to ignore BinRAW
    subghz->last_settings->filter = subghz->filter;

    // The user chose this, so turning the repeater off again leaves it alone
    subghz->repeater_bin_raw_was_off = false;
}

static void subghz_scene_receiver_config_set_repeater(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    // The repeater sends signals back out instead of listing them, so whatever is in the
    // list has to be saved or let go first
    if(subghz->repeater == SubGhzRepeaterStateOff &&
       subghz_history_get_last_index(subghz->history)) {
        scene_manager_set_scene_state(
            subghz->scene_manager, SubGhzSceneReceiverConfig, item_index_repeater);
        view_dispatcher_send_custom_event(
            subghz->view_dispatcher, SubGhzCustomEventSceneSettingRepeater);
        return;
    }

    variable_item_set_current_value_text(item, repeater_text[index]);

    subghz->repeater = repeater_value[index];
    subghz->last_settings->repeater_state = repeater_value[index];

    if(!bin_raw_item) return;

    if(repeater_value[index] != SubGhzRepeaterStateOff) {
        // BinRAW catches what nothing decodes, which is what lets the repeater send it all.
        // Remember turning it on, so turning the repeater off can put it back
        if((subghz->filter & SubGhzProtocolFlag_BinRAW) == 0) {
            variable_item_set_current_value_index(bin_raw_item, 1 /* ON */);
            subghz_scene_receiver_config_set_bin_raw(bin_raw_item);
            subghz->repeater_bin_raw_was_off = true;
        }
        variable_item_set_locked(bin_raw_item, true, "Turn off\nRepeater\nto do that!");
    } else {
        if(subghz->repeater_bin_raw_was_off) {
            variable_item_set_current_value_index(bin_raw_item, 0 /* OFF */);
            subghz_scene_receiver_config_set_bin_raw(bin_raw_item);
        }
        variable_item_set_locked(bin_raw_item, false, NULL);
    }
}

static void subghz_scene_receiver_config_set_raw_threshold_rssi(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    variable_item_set_current_value_text(item, raw_threshold_rssi_text[index]);
    subghz_threshold_rssi_set(subghz->threshold_rssi, raw_threshold_rssi_value[index]);

    subghz->last_settings->rssi = raw_threshold_rssi_value[index];
}

// RX keeps running under this screen, so the list is only touched under its lock
static void subghz_scene_receiver_config_remove_duplicates(SubGhz* subghz) {
    furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);
    subghz_history_remove_duplicates(subghz->history);
    furi_mutex_release(subghz->history_mutex);
}

static void subghz_scene_receiver_config_set_duplicates(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    variable_item_set_current_value_text(item, combobox_text[index]);

    subghz->last_settings->remove_duplicates = subghz->remove_duplicates = index;
    if(index) subghz_scene_receiver_config_remove_duplicates(subghz);
}

static void subghz_scene_receiver_config_set_delete_old_signals(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    variable_item_set_current_value_text(item, combobox_text[index]);

    subghz->last_settings->delete_old_signals = index == 1;
}

static void subghz_scene_receiver_config_set_autosave(VariableItem* item) {
    SubGhz* subghz = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);

    variable_item_set_current_value_text(item, combobox_text[index]);

    subghz->last_settings->autosave = index == 1;
}

static inline bool subghz_scene_receiver_config_ignore_filter_get_index(
    SubGhzProtocolFilter filter,
    SubGhzProtocolFilter flag) {
    return READ_BIT(filter, flag) > 0;
}

static void subghz_scene_receiver_config_set_reversrb2(VariableItem* item) {
    subghz_scene_receiver_config_set_ignore_filter(item, SubGhzProtocolFilter_ReversRB2);
}

static void subghz_scene_receiver_config_set_alarms(VariableItem* item) {
    subghz_scene_receiver_config_set_ignore_filter(item, SubGhzProtocolFilter_Alarms);
}

static void subghz_scene_receiver_config_set_sensors(VariableItem* item) {
    subghz_scene_receiver_config_set_ignore_filter(item, SubGhzProtocolFilter_Sensors);
}

static void subghz_scene_receiver_config_set_princeton(VariableItem* item) {
    subghz_scene_receiver_config_set_ignore_filter(item, SubGhzProtocolFilter_Princeton);
}

static void subghz_scene_receiver_config_set_niceflors(VariableItem* item) {
    subghz_scene_receiver_config_set_ignore_filter(item, SubGhzProtocolFilter_NiceFlorS);
}

static void subghz_scene_receiver_config_var_list_enter_callback(void* context, uint32_t index) {
    furi_assert(context);
    SubGhz* subghz = context;
    if(index == item_index_manual_freq) {
        SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);
        uint32_t init_freq = (subghz_txrx_hopper_get_state(subghz->txrx) != SubGhzHopperStateOFF) ?
                                 subghz->last_settings->frequency :
                                 preset.frequency;
        // The whole range the radio can tune; sending is still held to the region
        const int32_t min_khz = 281000;
        const int32_t max_khz = 962000;
        const int32_t cur_khz = init_freq ? (int32_t)((init_freq + 500UL) / 1000UL) : 433920;

        freq_input_open = true;
        wheel_input_reset(subghz->wheel_input);
        wheel_input_set_header_text(subghz->wheel_input, "Manual Frequency");
        wheel_input_set_format(subghz->wheel_input, 6, 3, "MHz");
        wheel_input_set_validator(
            subghz->wheel_input, subghz_scene_receiver_config_freq_validator, subghz);
        wheel_input_set_result_callback(
            subghz->wheel_input,
            subghz_scene_receiver_config_freq_input_callback,
            subghz,
            cur_khz,
            min_khz,
            max_khz);
        view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdWheelInput);
    } else if(index == item_index_remove_duplicates) {
        view_dispatcher_send_custom_event(
            subghz->view_dispatcher, SubGhzCustomEventSceneSettingRemoveDuplicates);
    } else if(index == item_index_lock) {
        view_dispatcher_send_custom_event(
            subghz->view_dispatcher, SubGhzCustomEventSceneSettingLock);
    } else if(index == item_index_reset) {
        // Reset all values to default state!
        subghz_txrx_set_preset_internal(
            subghz->txrx,
            SUBGHZ_LAST_SETTING_DEFAULT_FREQUENCY,
            SUBGHZ_LAST_SETTING_DEFAULT_PRESET,
            subghz->tx_power);

        SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);
        SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);
        const char* preset_name = furi_string_get_cstr(preset.name);
        const int default_index = 0;
        int preset_index = subghz_setting_get_inx_preset_by_name(setting, preset_name);
        if(preset_index < 0) {
            preset_index = default_index;
        }

        subghz->last_settings->frequency = preset.frequency;
        subghz->last_settings->preset_index = preset_index;

        subghz_threshold_rssi_set(subghz->threshold_rssi, raw_threshold_rssi_value[default_index]);
        subghz->filter = bin_raw_value[0];
        subghz->ignore_filter = 0x00;
        subghz->remove_duplicates = false;
        subghz_txrx_receiver_set_filter(subghz->txrx, subghz->filter);
        subghz_txrx_receiver_set_ignore_filter(subghz->txrx, subghz->ignore_filter);
        subghz->last_settings->remove_duplicates = subghz->remove_duplicates;
        subghz->last_settings->ignore_filter = subghz->ignore_filter;
        subghz->last_settings->filter = subghz->filter;
        subghz->last_settings->repeater_state = SubGhzRepeaterStateOff;
        subghz->repeater = SubGhzRepeaterStateOff;
        subghz->repeater_bin_raw_was_off = false;
        subghz->last_settings->delete_old_signals = false;
        subghz->last_settings->autosave = false;
        subghz->last_settings->tx_power = subghz->tx_power = 0;

        subghz_txrx_speaker_set_state(subghz->txrx, speaker_value[default_index]);
        subghz->last_settings->enable_sound = false;

        subghz_txrx_hopper_set_state(subghz->txrx, hopping_value[default_index]);
        subghz->last_settings->enable_hopping = hopping_value[default_index];

        variable_item_list_set_selected_item(subghz->variable_item_list, default_index);
        variable_item_list_reset(subghz->variable_item_list);

        subghz_last_settings_save(subghz->last_settings);

        view_dispatcher_send_custom_event(
            subghz->view_dispatcher, SubGhzCustomEventSceneSettingResetToDefault);
    }
}

void subghz_scene_receiver_config_on_enter(void* context) {
    SubGhz* subghz = context;
    VariableItem* item;
    uint8_t value_index;
    uint8_t item_count = 0;
    SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);
    SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);

    item_index_manual_freq = SETTING_INDEX_NONE;
    item_index_repeater = SETTING_INDEX_NONE;
    item_index_remove_duplicates = SETTING_INDEX_NONE;
    item_index_reset = SETTING_INDEX_NONE;
    item_index_lock = SETTING_INDEX_NONE;
    frequency_item = NULL;
    manual_freq_item = NULL;
    hopping_item = NULL;
    bin_raw_item = NULL;
    freq_input_open = false;

    const bool is_read_raw =
        (scene_manager_get_scene_state(subghz->scene_manager, SubGhzSceneReadRAW) ==
         SubGhzCustomEventManagerSet);

    item = variable_item_list_add(
        subghz->variable_item_list,
        "Frequency",
        subghz_setting_get_frequency_count(setting),
        subghz_scene_receiver_config_set_frequency,
        subghz);
    frequency_item = item;
    item_count++;
    value_index = subghz_scene_receiver_config_next_frequency(preset.frequency, subghz);
    variable_item_set_current_value_index(item, value_index);
    char text_buf[12] = {0};
    subghz_scene_receiver_config_format_freq(text_buf, sizeof(text_buf), preset.frequency);
    variable_item_set_current_value_text(item, text_buf);

    if(furi_hal_rtc_is_flag_set(FuriHalRtcFlagDebug)) {
        manual_freq_item =
            variable_item_list_add(subghz->variable_item_list, "Manual Freq", 1, NULL, subghz);
        item_index_manual_freq = item_count++;
        variable_item_set_current_value_index(manual_freq_item, 0);
        subghz_scene_receiver_config_format_freq_khz(text_buf, sizeof(text_buf), preset.frequency);
        variable_item_set_current_value_text(manual_freq_item, text_buf);
    }

    item = variable_item_list_add(
        subghz->variable_item_list,
        "Modulation",
        subghz_setting_get_preset_count(setting),
        subghz_scene_receiver_config_set_preset,
        subghz);
    item_count++;
    value_index =
        subghz_scene_receiver_config_next_preset(furi_string_get_cstr(preset.name), subghz);
    variable_item_set_current_value_index(item, value_index);
    variable_item_set_current_value_text(
        item, subghz_setting_get_preset_name(setting, value_index));

    if(!is_read_raw) {
        // Hopping
        value_index = subghz_scene_receiver_config_hopper_value_index(subghz);
        item = variable_item_list_add(
            subghz->variable_item_list,
            value_index ? "Hopping RSSI" : "Hopping",
            HOPPING_MODE_COUNT,
            subghz_scene_receiver_config_set_hopping,
            subghz);
        hopping_item = item;
        item_count++;

        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, hopping_mode_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Bin RAW",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_bin_raw,
            subghz);
        bin_raw_item = item;
        item_count++;

        value_index = value_index_uint32(subghz->filter, bin_raw_value, COMBO_BOX_COUNT);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);
        variable_item_set_locked(
            item, subghz->repeater != SubGhzRepeaterStateOff, "Turn off\nRepeater\nto do that!");

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Repeater",
            REPEATER_COUNT,
            subghz_scene_receiver_config_set_repeater,
            subghz);
        item_index_repeater = item_count++;

        value_index = value_index_uint32(subghz->repeater, repeater_value, REPEATER_COUNT);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, repeater_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Remove Duplicates",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_duplicates,
            subghz);
        item_index_remove_duplicates = item_count++;

        value_index = subghz->remove_duplicates;
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Delete Old Signals on Full Memory",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_delete_old_signals,
            subghz);
        item_count++;

        value_index = subghz->last_settings->delete_old_signals;
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Autosave",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_autosave,
            subghz);
        item_count++;

        value_index = subghz->last_settings->autosave;
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Ignore ReversRB2",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_reversrb2,
            subghz);
        item_count++;

        value_index = subghz_scene_receiver_config_ignore_filter_get_index(
            subghz->ignore_filter, SubGhzProtocolFilter_ReversRB2);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Ignore Alarms",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_alarms,
            subghz);
        item_count++;

        value_index = subghz_scene_receiver_config_ignore_filter_get_index(
            subghz->ignore_filter, SubGhzProtocolFilter_Alarms);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Ignore Sensors",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_sensors,
            subghz);
        item_count++;

        value_index = subghz_scene_receiver_config_ignore_filter_get_index(
            subghz->ignore_filter, SubGhzProtocolFilter_Sensors);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Ignore Princeton",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_princeton,
            subghz);
        item_count++;

        value_index = subghz_scene_receiver_config_ignore_filter_get_index(
            subghz->ignore_filter, SubGhzProtocolFilter_Princeton);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);

        item = variable_item_list_add(
            subghz->variable_item_list,
            "Ignore Nice Flor-S / Nice One",
            COMBO_BOX_COUNT,
            subghz_scene_receiver_config_set_niceflors,
            subghz);
        item_count++;

        value_index = subghz_scene_receiver_config_ignore_filter_get_index(
            subghz->ignore_filter, SubGhzProtocolFilter_NiceFlorS);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, combobox_text[value_index]);
    }

    // Enable speaker, will send all incoming noises and signals to speaker so you can listen how your remote sounds like :)
    item = variable_item_list_add(
        subghz->variable_item_list,
        "Sound",
        COMBO_BOX_COUNT,
        subghz_scene_receiver_config_set_speaker,
        subghz);
    item_count++;
    value_index = value_index_uint32(
        subghz_txrx_speaker_get_state(subghz->txrx), speaker_value, COMBO_BOX_COUNT);
    variable_item_set_current_value_index(item, value_index);
    variable_item_set_current_value_text(item, combobox_text[value_index]);

    if(!is_read_raw) {
        // Reset to default
        variable_item_list_add(subghz->variable_item_list, "Reset to Default", 1, NULL, NULL);
        item_index_reset = item_count++;

        // Lock keyboard
        variable_item_list_add(subghz->variable_item_list, "Lock Keyboard", 1, NULL, NULL);
        item_index_lock = item_count++;
    } else {
        item = variable_item_list_add(
            subghz->variable_item_list,
            "RSSI Threshold:",
            RAW_THRESHOLD_RSSI_COUNT,
            subghz_scene_receiver_config_set_raw_threshold_rssi,
            subghz);
        item_count++;
        value_index = value_index_float(
            subghz_threshold_rssi_get(subghz->threshold_rssi),
            raw_threshold_rssi_value,
            RAW_THRESHOLD_RSSI_COUNT);
        variable_item_set_current_value_index(item, value_index);
        variable_item_set_current_value_text(item, raw_threshold_rssi_text[value_index]);
    }

    variable_item_list_set_enter_callback(
        subghz->variable_item_list, subghz_scene_receiver_config_var_list_enter_callback, subghz);

    // Back on the item that sent us away, after the Repeater's save prompt
    variable_item_list_set_selected_item(
        subghz->variable_item_list,
        scene_manager_get_scene_state(subghz->scene_manager, SubGhzSceneReceiverConfig));
    scene_manager_set_scene_state(subghz->scene_manager, SubGhzSceneReceiverConfig, 0);

    view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdVariableItemList);
}

bool subghz_scene_receiver_config_on_event(void* context, SceneManagerEvent event) {
    SubGhz* subghz = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == SubGhzCustomEventSceneSettingRepeater) {
            subghz_rx_key_state_set(subghz, SubGhzRxKeyStateTX);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneNeedSaving);
            consumed = true;
        } else if(event.event == SubGhzCustomEventSceneSettingRemoveDuplicates) {
            subghz_scene_receiver_config_remove_duplicates(subghz);
            scene_manager_previous_scene(subghz->scene_manager);
            consumed = true;
        } else if(event.event == SubGhzCustomEventSceneSettingLock) {
            subghz_lock(subghz);
            scene_manager_previous_scene(subghz->scene_manager);
            consumed = true;
        } else if(event.event == SubGhzCustomEventSceneSettingResetToDefault) {
            scene_manager_previous_scene(subghz->scene_manager);
            consumed = true;
        } else if(event.event == SubGhzCustomEventWheelInputDone) {
            freq_input_open = false;
            subghz_scene_receiver_config_apply_manual_frequency(subghz, manual_frequency);
            wheel_input_reset(subghz->wheel_input);
            view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdVariableItemList);
            consumed = true;
        }
    } else if(event.type == SceneManagerEventTypeBack) {
        if(freq_input_open) {
            freq_input_open = false;
            wheel_input_reset(subghz->wheel_input);
            view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdVariableItemList);
            consumed = true;
        }
    }
    return consumed;
}

void subghz_scene_receiver_config_on_exit(void* context) {
    SubGhz* subghz = context;

    // BinRAW that only the repeater turned on is not what the user saved
    if(subghz->repeater_bin_raw_was_off) {
        subghz->last_settings->filter = bin_raw_value[0 /* BinRAW off */];
    }

    wheel_input_reset(subghz->wheel_input);
    freq_input_open = false;
    frequency_item = NULL;
    manual_freq_item = NULL;
    hopping_item = NULL;
    bin_raw_item = NULL;

    variable_item_list_set_selected_item(subghz->variable_item_list, 0);
    variable_item_list_reset(subghz->variable_item_list);

    subghz_last_settings_save(subghz->last_settings);
    scene_manager_set_scene_state(
        subghz->scene_manager, SubGhzSceneReadRAW, SubGhzCustomEventManagerNoSet);
}
