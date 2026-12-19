#include "../subghz_i.h"
#include <dolphin/dolphin.h>
#include <lib/subghz/protocols/bin_raw.h>
#include <toolbox/name_generator.h>

#define TAG "SubGhzSceneReceiver"

// A GPS fix older than this no longer says where a signal was caught
#define SUBGHZ_GPS_FIX_STALE_S 15

const NotificationSequence subghz_sequence_rx = {
    &message_green_255,

    &message_display_backlight_on,

    &message_vibro_on,
    &message_note_c6,
    &message_delay_50,
    &message_sound_off,
    &message_vibro_off,

    &message_delay_50,
    NULL,
};

const NotificationSequence subghz_sequence_rx_locked = {
    &message_green_255,

    &message_display_backlight_on,

    &message_vibro_on,
    &message_note_c6,
    &message_delay_50,
    &message_sound_off,
    &message_vibro_off,

    &message_delay_500,

    &message_display_backlight_off,
    NULL,
};

const NotificationSequence subghz_sequence_tx_beep = {
    &message_vibro_on,
    &message_note_c6,
    &message_delay_50,
    &message_sound_off,
    &message_vibro_off,
    &message_delay_50,
    NULL,
};

// Four characters of the preset name fit while the count is two digits
static void subghz_scene_receiver_set_modulation(SubGhz* subghz, FuriString* out, size_t count) {
    FuriString* full = furi_string_alloc();
    subghz_txrx_get_frequency_and_modulation(subghz->txrx, NULL, full, true);
    furi_string_set_n(out, full, 0, (count > 2) ? 2 : 4);
    furi_string_free(full);
}

static void subghz_scene_receiver_update_statusbar(void* context) {
    SubGhz* subghz = context;
    FuriString* history_stat_str = furi_string_alloc();
    // With a GPS attached the counter alternates with the satellite count every second
    const bool show_sats = subghz->gps && (furi_hal_rtc_get_timestamp() % 2);
    // The ring keeps making room, so the history never reads as full while it is on
    subghz->history_full = subghz_history_get_text_space_left(
        subghz->history,
        history_stat_str,
        SubGhzProtocolTypeStatic,
        subghz->last_settings->delete_old_signals,
        show_sats,
        show_sats ? subghz->gps->satellites : 0);
    if(!subghz->history_full) {
        FuriString* frequency_str = furi_string_alloc();
        FuriString* modulation_str = furi_string_alloc();

#ifdef SUBGHZ_EXT_PRESET_NAME
        if(subghz_history_get_last_index(subghz->history) > 0) {
            subghz_txrx_get_frequency_and_modulation(subghz->txrx, frequency_str, NULL, false);
            subghz_scene_receiver_set_modulation(
                subghz, modulation_str, furi_string_size(history_stat_str));
        } else {
            FuriString* temp_str = furi_string_alloc();

            subghz_txrx_get_frequency_and_modulation(subghz->txrx, frequency_str, temp_str, true);
            furi_string_printf(
                modulation_str,
                "%s        Mod: %s",
                (subghz_txrx_radio_device_get(subghz->txrx) == SubGhzRadioDeviceTypeInternal) ?
                    "Int" :
                    "Ext",
                furi_string_get_cstr(temp_str));
            furi_string_free(temp_str);
        }
#else
        subghz_txrx_get_frequency_and_modulation(subghz->txrx, frequency_str, NULL, false);
        subghz_scene_receiver_set_modulation(
            subghz, modulation_str, furi_string_size(history_stat_str));
#endif

        subghz_view_receiver_add_data_statusbar(
            subghz->subghz_receiver,
            furi_string_get_cstr(frequency_str),
            furi_string_get_cstr(modulation_str),
            furi_string_get_cstr(history_stat_str),
            subghz_txrx_hopper_get_state(subghz->txrx) != SubGhzHopperStateOFF,
            READ_BIT(subghz->filter, SubGhzProtocolFlag_BinRAW) > 0,
            subghz->last_settings->delete_old_signals,
            show_sats,
            subghz->repeater);

        furi_string_free(frequency_str);
        furi_string_free(modulation_str);
    } else {
        subghz_view_receiver_add_data_statusbar(
            subghz->subghz_receiver,
            furi_string_get_cstr(history_stat_str),
            "",
            "",
            subghz_txrx_hopper_get_state(subghz->txrx) != SubGhzHopperStateOFF,
            READ_BIT(subghz->filter, SubGhzProtocolFlag_BinRAW) > 0,
            subghz->last_settings->delete_old_signals,
            show_sats,
            subghz->repeater);
        subghz->state_notifications = SubGhzNotificationStateIDLE;
    }
    furi_string_free(history_stat_str);

    subghz_view_receiver_set_radio_device_type(
        subghz->subghz_receiver, subghz_txrx_radio_device_get(subghz->txrx));
}

void subghz_scene_receiver_callback(SubGhzCustomEvent event, void* context) {
    furi_assert(context);
    SubGhz* subghz = context;
    view_dispatcher_send_custom_event(subghz->view_dispatcher, event);
}

// Runs on the timer thread, so it only queues the stop for the app's own thread to act on
static void subghz_scene_receiver_repeater_stop_callback(void* context) {
    SubGhz* subghz = context;
    view_dispatcher_send_custom_event(subghz->view_dispatcher, SubGhzCustomEventViewRepeaterStop);
}

// Drop the oldest signals until the incoming one fits, one at a time for as long as that
// gets closer to room. While plain heap is what is short it always does. Once a wide enough
// block is what is missing it only does when freed records merge, and a run of small ones
// never will, so the loop stops there rather than empty the list for nothing.
// Called with history_mutex held
static uint16_t subghz_scene_receiver_delete_old_signals(SubGhz* subghz, uint8_t type) {
    uint16_t deleted = 0;
    size_t widest = 0;
    while((subghz_history_get_last_index(subghz->history) > 0) &&
          subghz_history_is_full(subghz->history, type)) {
        // The signal that is open in Info is the one Send and Save act on, so it is never
        // the one that goes. When it has become the oldest, the one after it goes instead
        const bool open_is_oldest = subghz->history_item_open && (subghz->idx_menu_chosen == 0);
        const uint16_t drop = open_is_oldest ? 1 : 0;
        if(drop >= subghz_history_get_last_index(subghz->history)) break;

        const size_t free_block = memmgr_heap_get_max_free_block();
        if((deleted != 0) && (free_block <= widest) &&
           !subghz_history_needs_heap(subghz->history, type)) {
            break;
        }
        widest = free_block;
        if(deleted == 0) {
            subghz_view_receiver_disable_draw_callback(subghz->subghz_receiver);
        }
        subghz_history_delete_item(subghz->history, drop);
        subghz_view_receiver_delete_item(subghz->subghz_receiver, drop);
        deleted++;
        // The open signal slid down with everything above the hole
        if(subghz->history_item_open && (drop < subghz->idx_menu_chosen)) {
            subghz->idx_menu_chosen--;
        }
    }
    if(deleted != 0) {
        subghz_view_receiver_enable_draw_callback(subghz->subghz_receiver);
        subghz_scene_receiver_update_statusbar(subghz);
        // With the list on screen the index is only the cursor's, kept for the next dialog.
        // With a signal open it is that signal's, and the cursor cannot say where it went:
        // off screen, the cursor still jumps to every new signal that lands under it
        if(!subghz->history_item_open) {
            subghz->idx_menu_chosen = subghz_view_receiver_get_idx_menu(subghz->subghz_receiver);
        }
    }
    return deleted;
}

// "Remove duplicates": an older copy of the signal that just landed at idx goes, so the list
// holds every signal once, newest copy last. Returns where the new signal ended up.
// Called with history_mutex held
static uint16_t subghz_scene_receiver_remove_duplicates_of(SubGhz* subghz, uint16_t idx) {
    const uint32_t hash_data = subghz_history_get_hash_data(subghz->history, idx);
    const SubGhzProtocol* protocol = subghz_history_get_protocol(subghz->history, idx);
    bool deleted = false;
    for(uint16_t i = idx; i-- > 0;) {
        if(subghz_history_get_hash_data(subghz->history, i) == hash_data &&
           subghz_history_get_protocol(subghz->history, i) == protocol) {
            // Nothing is open while this runs from a live list, but stay out of the way of a
            // signal that is: Send and Save act on it
            if(subghz->history_item_open && (i == subghz->idx_menu_chosen)) continue;
            if(!deleted) {
                subghz_view_receiver_disable_draw_callback(subghz->subghz_receiver);
                deleted = true;
            }
            subghz_history_delete_item(subghz->history, i);
            subghz_view_receiver_delete_item(subghz->subghz_receiver, i);
            if(subghz->history_item_open && (i < subghz->idx_menu_chosen)) {
                subghz->idx_menu_chosen--;
            }
            idx--;
        }
    }
    if(deleted) {
        subghz_view_receiver_enable_draw_callback(subghz->subghz_receiver);
        if(!subghz->history_item_open) {
            subghz->idx_menu_chosen = subghz_view_receiver_get_idx_menu(subghz->subghz_receiver);
        }
    }
    return idx;
}

// Save a decoded signal straight to SD as it arrives. Called with history_mutex held
static void subghz_scene_receiver_autosave(SubGhz* subghz, uint16_t idx) {
    SubGhzHistory* history = subghz->history;
    const SubGhzProtocol* protocol = subghz_history_get_protocol(history, idx);
    // File name
    char file[SUBGHZ_MAX_LEN_NAME] = {0};
    const char* suf = (subghz->last_settings->protocol_file_names && protocol) ?
                          protocol->name :
                          SUBGHZ_APP_FILENAME_PREFIX;
    DateTime time = subghz_history_get_datetime(history, idx);
    name_generator_make_detailed_datetime(file, sizeof(file), suf, &time, true);
    // Dir name
    FuriString* path = furi_string_alloc_set(SUBGHZ_APP_FOLDER "/Autosave");
    char* dir = strdup(furi_string_get_cstr(path));
    // Find non-existent path
    const char* ext = SUBGHZ_APP_FILENAME_EXTENSION;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_get_next_filename(storage, dir, file, ext, path, sizeof(file));
    strlcpy(file, furi_string_get_cstr(path), sizeof(file));
    furi_string_printf(path, "%s/%s%s", dir, file, ext);
    furi_record_close(RECORD_STORAGE);
    free(dir);
    // Save
    subghz_save_protocol_to_file(
        subghz, subghz_history_get_raw_data(history, idx), furi_string_get_cstr(path));
    furi_string_free(path);
}

static void subghz_scene_add_to_history_callback(
    SubGhzReceiver* receiver,
    SubGhzProtocolDecoderBase* decoder_base,
    void* context) {
    furi_assert(context);
    SubGhz* subghz = context;

    // Ignored protocols are filtered in the receiver itself, see subghz_txrx_receiver_set_ignore_filter();
    // this only catches a decoder that was already mid-frame when the filter changed
    if((decoder_base->protocol->filter & subghz->ignore_filter) == 0) {
        // A decoded signal gets here on the radio worker thread (a BinRAW one from this
        // scene's tick), while the app's own thread reads the same list for Info, deletes
        // from it on Hold Right and rebuilds the view from it
        furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);

        SubGhzHistory* history = subghz->history;
        FuriString* item_name = furi_string_alloc();
        FuriString* item_time = furi_string_alloc();
        uint16_t idx = subghz_history_get_item(history);

        const bool ring = subghz->last_settings->delete_old_signals;
        SubGhzRadioPreset preset = subghz_txrx_get_preset(subghz->txrx);
        // Where it was caught, when a GPS module says so
        if(subghz->gps) {
            preset.latitude = subghz->gps->latitude;
            preset.longitude = subghz->gps->longitude;
        } else {
            preset.latitude = NAN;
            preset.longitude = NAN;
        }
        if(ring) {
            uint16_t deleted =
                subghz_scene_receiver_delete_old_signals(subghz, decoder_base->protocol->type);
            if(deleted != 0) {
                // Only lift the idle a full history left behind. The beep plays from the scene
                // tick, so a signal that landed less than a tick ago is still waiting on
                // RxDone - and every repeat of its burst comes through here and deletes again,
                // which is what used to eat it
                if(subghz->state_notifications == SubGhzNotificationStateIDLE) {
                    subghz->state_notifications = SubGhzNotificationStateRx;
                }
                idx -= deleted;
            }
        }
        if(subghz_history_add_to_history(
               history,
               decoder_base,
               &preset,
               subghz_txrx_trace(subghz->txrx),
               subghz_txrx_get_air_time_ms(subghz->txrx))) {
            furi_string_reset(item_name);
            furi_string_reset(item_time);

            if(subghz->repeater != SubGhzRepeaterStateOff) {
                // The repeater sends every signal straight back out instead of listing it
                view_dispatcher_send_custom_event(
                    subghz->view_dispatcher, SubGhzCustomEventViewRepeaterStart);
            } else {
                subghz->state_notifications = SubGhzNotificationStateRxDone;

                if(subghz->remove_duplicates) {
                    idx = subghz_scene_receiver_remove_duplicates_of(subghz, idx);
                }

                subghz_history_get_text_item_menu(history, item_name, idx);
                subghz_history_get_time_item_menu(history, item_time, idx);
                subghz_view_receiver_add_item_to_menu(
                    subghz->subghz_receiver,
                    furi_string_get_cstr(item_name),
                    furi_string_get_cstr(item_time),
                    subghz_history_get_type_protocol(history, idx),
                    subghz_history_get_repeats(history, idx));

                if((decoder_base->protocol->flag & SubGhzProtocolFlag_Save) &&
                   subghz->last_settings->autosave) {
                    subghz_scene_receiver_autosave(subghz, idx);
                }

                subghz_scene_receiver_update_statusbar(subghz);
                if(subghz_history_get_text_space_left(
                       subghz->history, NULL, SubGhzProtocolTypeStatic, ring, false, 0)) {
                    notification_message(subghz->notifications, &sequence_error);
                }
            }
            subghz_rx_key_state_set(subghz, SubGhzRxKeyStateAddKey);
        } else if(subghz_history_is_full(history, decoder_base->protocol->type)) {
            // The bar is only redrawn after a signal lands, so warn from here too. Every
            // refused signal buzzes, not just the first, so a full history is felt. Still full
            // with the ring on means deleting could not free enough - the signal is lost just
            // the same, but the next one may well fit, so RX is left running
            if(!ring) {
                subghz->state_notifications = SubGhzNotificationStateIDLE;
            }
            subghz_scene_receiver_update_statusbar(subghz);
            notification_message(subghz->notifications, &sequence_error);
        }
        subghz_receiver_reset(receiver);
        furi_string_free(item_name);
        furi_string_free(item_time);

        furi_mutex_release(subghz->history_mutex);
    } else {
        FURI_LOG_D(TAG, "%s protocol ignored", decoder_base->protocol->name);
    }
}

void subghz_scene_receiver_on_enter(void* context) {
    SubGhz* subghz = context;
    SubGhzHistory* history = subghz->history;

    FuriString* item_name = furi_string_alloc();
    FuriString* item_time = furi_string_alloc();

    if(subghz_rx_key_state_get(subghz) == SubGhzRxKeyStateIDLE) {
        subghz_txrx_set_preset_internal(
            subghz->txrx,
            subghz->last_settings->frequency,
            subghz->last_settings->preset_index,
            subghz->last_settings->tx_power);

        subghz->filter = subghz->last_settings->filter;
        subghz_txrx_receiver_set_filter(subghz->txrx, subghz->filter);
        subghz->ignore_filter = subghz->last_settings->ignore_filter;
        subghz_txrx_receiver_set_ignore_filter(subghz->txrx, subghz->ignore_filter);
        subghz->tx_power = subghz->last_settings->tx_power;

        // Usually RX is down by now, but turning the repeater on comes back here with it
        // still running, see the save prompt the Repeater setting raises
        furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);
        subghz_history_reset(history);
        furi_mutex_release(subghz->history_mutex);
        subghz_rx_key_state_set(subghz, SubGhzRxKeyStateStart);
        subghz->idx_menu_chosen = 0;
    } else {
        // Opening an older signal in ReceiverInfo loads its captured frequency/preset into txrx;
        // restore the configured Read frequency and modulation when returning to the list
        SubGhzSetting* setting = subghz_txrx_get_setting(subghz->txrx);
        const char* preset_name =
            subghz_setting_get_preset_name(setting, subghz->last_settings->preset_index);
        uint8_t* preset_data =
            subghz_setting_get_preset_data(setting, subghz->last_settings->preset_index);
        size_t preset_data_size =
            subghz_setting_get_preset_data_size(setting, subghz->last_settings->preset_index);
        subghz_txrx_set_tx_power(preset_data, preset_data_size, subghz->tx_power);
        subghz_txrx_set_preset(
            subghz->txrx,
            preset_name,
            subghz->last_settings->frequency,
            NAN,
            NAN,
            preset_data,
            preset_data_size);
    }

    subghz_view_receiver_set_mode(subghz->subghz_receiver, SubGhzViewReceiverModeLive);

    // Load history to receiver. RX is still running when this scene is returned to from
    // Info or Config, and the receive callback adds to both lists: a signal landing while
    // they are being matched up here would be listed twice, and every entry after it would
    // open the wrong signal
    furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);
    subghz_view_receiver_exit(subghz->subghz_receiver);
    for(uint16_t i = 0; i < subghz_history_get_item(history); i++) {
        furi_string_reset(item_name);
        furi_string_reset(item_time);
        subghz_history_get_text_item_menu(history, item_name, i);
        subghz_history_get_time_item_menu(history, item_time, i);
        subghz_view_receiver_add_item_to_menu(
            subghz->subghz_receiver,
            furi_string_get_cstr(item_name),
            furi_string_get_cstr(item_time),
            subghz_history_get_type_protocol(history, i),
            subghz_history_get_repeats(history, i));
        subghz_rx_key_state_set(subghz, SubGhzRxKeyStateAddKey);
    }
    // Under the same lock as the rebuild: the cursor goes back onto the signal that was
    // open, and only then does the index go back to following the cursor
    subghz_view_receiver_set_idx_menu(subghz->subghz_receiver, subghz->idx_menu_chosen);
    subghz->history_item_open = false;
    furi_mutex_release(subghz->history_mutex);
    furi_string_free(item_name);
    furi_string_free(item_time);

    subghz_view_receiver_set_callback(
        subghz->subghz_receiver, subghz_scene_receiver_callback, subghz);
    subghz_txrx_set_rx_callback(subghz->txrx, subghz_scene_add_to_history_callback, subghz);

    if(!subghz->history_full) {
        subghz->state_notifications = SubGhzNotificationStateRx;
    }

    // Check if hopping was enabled
    if(subghz->last_settings->enable_hopping) {
        subghz_txrx_hopper_set_state(subghz->txrx, SubGhzHopperStateRunning);
    } else {
        subghz_txrx_hopper_set_state(subghz->txrx, SubGhzHopperStateOFF);
    }

    // Check if Sound was enabled, and restart the Speaker.
    subghz_txrx_speaker_set_state(
        subghz->txrx,
        subghz->last_settings->enable_sound ? SubGhzSpeakerStateEnable :
                                              SubGhzSpeakerStateShutdown);

    // The repeater's send timer, freed with the app. Its own rather than the favourites
    // timeout's: that one belongs to the transmitter scene, which insists on creating it
    if(!subghz->repeater_timer) {
        subghz->repeater_timer = furi_timer_alloc(
            subghz_scene_receiver_repeater_stop_callback, FuriTimerTypeOnce, subghz);
    }

    // Remember if the repeater was loaded, and do cleanups we need.
    subghz->repeater = subghz->last_settings->repeater_state;

    // The repeater needs BinRAW to catch what nothing decodes. Remember whether the user had
    // it on, so turning the repeater off can put it back the way it was
    if(subghz->repeater != SubGhzRepeaterStateOff) {
        subghz->repeater_bin_raw_was_off =
            (subghz->last_settings->filter & SubGhzProtocolFlag_BinRAW) == 0;
        if((subghz->filter & SubGhzProtocolFlag_BinRAW) == 0) {
            subghz->filter = SubGhzProtocolFlag_Decodable | SubGhzProtocolFlag_BinRAW;
            subghz_txrx_receiver_set_filter(subghz->txrx, subghz->filter);
        }
    } else {
        subghz->repeater_bin_raw_was_off = false;
    }

    subghz_txrx_rx_start(subghz->txrx);

    //this scene is re-entered every time a scene on top of it is closed, and RX is
    //restarted from scratch above - drop whatever the decoders were in the middle of
    //when RX went down
    subghz_receiver_reset(subghz_txrx_get_receiver(subghz->txrx));

    //to use a universal decoder, we are looking for a link to it
    furi_check(
        subghz_txrx_load_decoder_by_name_protocol(subghz->txrx, SUBGHZ_PROTOCOL_BIN_RAW_NAME));

    // RX is running again by now, and the bar is worked out from the history
    furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);
    subghz_scene_receiver_update_statusbar(subghz);
    furi_mutex_release(subghz->history_mutex);

    subghz_view_receiver_set_lock(subghz->subghz_receiver, subghz_is_locked(subghz));

    view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdReceiver);
}

// Seconds of the minute only: the fix time is UTC and the clock is local, and only the
// seconds agree between the two. A fix is never older than a minute by the time it matters
static bool subghz_scene_receiver_gps_fix_stale(SubGhzGPS* gps) {
    DateTime now;
    furi_hal_rtc_get_datetime(&now);
    return ((now.second + 60 - gps->fix_second) % 60) > SUBGHZ_GPS_FIX_STALE_S;
}

bool subghz_scene_receiver_on_event(void* context, SceneManagerEvent event) {
    SubGhz* subghz = context;
    bool consumed = false;
    if(event.type == SceneManagerEventTypeCustom) {
        furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);
        // Save cursor position before going to any other dialog
        subghz->idx_menu_chosen = subghz_view_receiver_get_idx_menu(subghz->subghz_receiver);
        if(event.event == SubGhzCustomEventViewReceiverOK) {
            // Opened from this moment, not from when Info is entered: a signal landing in
            // between moves the cursor off the last entry, and the index would follow it.
            // Not opened at all if making room has just emptied the list
            subghz->history_item_open =
                (subghz->idx_menu_chosen < subghz_history_get_item(subghz->history));
        }
        furi_mutex_release(subghz->history_mutex);

        switch(event.event) {
        case SubGhzCustomEventViewReceiverBack:
            // Stop CC1101 Rx
            subghz->state_notifications = SubGhzNotificationStateIDLE;
            subghz_txrx_stop(subghz->txrx);
            subghz_txrx_hopper_set_state(subghz->txrx, SubGhzHopperStateOFF);
            subghz_txrx_set_rx_callback(subghz->txrx, NULL, subghz);

            // Asked about whenever there is anything to lose, which the key state does not
            // always say: the repeater adds and removes signals behind its back
            if(subghz_history_get_last_index(subghz->history)) {
                subghz_rx_key_state_set(subghz, SubGhzRxKeyStateExit);
                scene_manager_next_scene(subghz->scene_manager, SubGhzSceneNeedSaving);
            } else {
                subghz_rx_key_state_set(subghz, SubGhzRxKeyStateIDLE);
                subghz_txrx_set_default_preset(subghz->txrx, subghz->last_settings->frequency);
                scene_manager_search_and_switch_to_previous_scene(
                    subghz->scene_manager, SubGhzSceneStart);
            }
            consumed = true;
            break;
        case SubGhzCustomEventViewReceiverOK:
            // Show file info, scene: receiver_info
            if(subghz->history_item_open) {
                scene_manager_next_scene(subghz->scene_manager, SubGhzSceneReceiverInfo);
                dolphin_deed(DolphinDeedSubGhzReceiverInfo);
            }
            consumed = true;
            break;
        case SubGhzCustomEventViewReceiverDeleteItem:
            subghz->state_notifications = SubGhzNotificationStateRx;

            furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);
            // Read again now the lock is held, and used for both lists: a signal that landed
            // since the read above may have moved the cursor, and the history and the view
            // have to lose the same entry
            subghz->idx_menu_chosen = subghz_view_receiver_get_idx_menu(subghz->subghz_receiver);

            subghz_view_receiver_disable_draw_callback(subghz->subghz_receiver);

            subghz_history_delete_item(subghz->history, subghz->idx_menu_chosen);
            subghz_view_receiver_delete_item(subghz->subghz_receiver, subghz->idx_menu_chosen);
            subghz_view_receiver_enable_draw_callback(subghz->subghz_receiver);

            subghz_scene_receiver_update_statusbar(subghz);
            subghz->idx_menu_chosen = subghz_view_receiver_get_idx_menu(subghz->subghz_receiver);
            if(subghz_history_get_last_index(subghz->history) == 0) {
                subghz_rx_key_state_set(subghz, SubGhzRxKeyStateStart);
            }
            furi_mutex_release(subghz->history_mutex);
            consumed = true;
            break;
        case SubGhzCustomEventViewReceiverConfig:
            // Actually signals are received but SubGhzNotificationStateRx is not working inside Config Scene
            scene_manager_set_scene_state(
                subghz->scene_manager, SubGhzViewIdReceiver, SubGhzCustomEventManagerSet);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneReceiverConfig);
            consumed = true;
            break;
        case SubGhzCustomEventViewReceiverOffDisplay:
            notification_message(subghz->notifications, &sequence_display_backlight_off);
            consumed = true;
            break;
        case SubGhzCustomEventViewReceiverUnlock:
            subghz_unlock(subghz);
            consumed = true;
            break;
        case SubGhzCustomEventViewRepeaterStart: {
            // Stopping RX joins the worker, so the history needs no lock from here on: the
            // only other writer is this thread
            subghz_txrx_stop(subghz->txrx);
            subghz_txrx_hopper_pause(subghz->txrx);

            const uint16_t last = subghz_history_get_last_index(subghz->history);
            FlipperFormat* key_repeat_data =
                last ? subghz_history_get_raw_data(subghz->history, last - 1) : NULL;

            uint32_t tmpTe = 300;
            if(!key_repeat_data || !flipper_format_rewind(key_repeat_data)) {
                FURI_LOG_E(TAG, "Rewind error");
            } else if(!flipper_format_read_uint32(key_repeat_data, "TE", &tmpTe, 1)) {
                FURI_LOG_E(TAG, "Missing TE");
            }

            if(!key_repeat_data ||
               subghz_txrx_tx_start(subghz->txrx, key_repeat_data) != SubGhzTxRxStartTxStateOk) {
                view_dispatcher_send_custom_event(
                    subghz->view_dispatcher, SubGhzCustomEventViewRepeaterStop);
            } else {
                subghz->state_notifications = SubGhzNotificationStateTx;
                notification_message(subghz->notifications, &subghz_sequence_tx_beep);

                // The states are a plain sequence, not flags: compared, never masked
                const uint32_t repeatnormal = (tmpTe > 1000) ? 1 : 3;
                uint32_t repeat_time;
                switch(subghz->repeater) {
                case SubGhzRepeaterStateOnLong:
                    repeat_time = 2 * repeatnormal * tmpTe;
                    break;
                case SubGhzRepeaterStateOnShort:
                    repeat_time = tmpTe;
                    break;
                default:
                    repeat_time = repeatnormal * tmpTe;
                    break;
                }
                furi_timer_start(subghz->repeater_timer, repeat_time);
            }
            subghz_rx_key_state_set(subghz, SubGhzRxKeyStateTX);
            consumed = true;
            break;
        }
        case SubGhzCustomEventViewRepeaterStop: {
            subghz_txrx_stop(subghz->txrx);
            const uint16_t last = subghz_history_get_last_index(subghz->history);
            if(last) {
                subghz_history_delete_item(subghz->history, last - 1);
            }
            subghz_txrx_rx_start(subghz->txrx);
            subghz_txrx_hopper_unpause(subghz->txrx);
            subghz_rx_key_state_set(subghz, SubGhzRxKeyStateStart);
            subghz->state_notifications = SubGhzNotificationStateRx;
            consumed = true;
            break;
        }
        case SubGhzCustomEventViewReceiverOKLong: {
            // Hold OK on a signal in the list to send it until OK is let go
            subghz_txrx_stop(subghz->txrx);
            subghz_txrx_hopper_pause(subghz->txrx);
            const uint16_t idx = subghz_view_receiver_get_idx_menu(subghz->subghz_receiver);
            FlipperFormat* data = (idx < subghz_history_get_item(subghz->history)) ?
                                      subghz_history_get_raw_data(subghz->history, idx) :
                                      NULL;
            if(!data || subghz_txrx_tx_start(subghz->txrx, data) != SubGhzTxRxStartTxStateOk) {
                view_dispatcher_send_custom_event(
                    subghz->view_dispatcher, SubGhzCustomEventViewReceiverOKRelease);
            } else {
                subghz->state_notifications = SubGhzNotificationStateTx;
                notification_message(subghz->notifications, &subghz_sequence_tx_beep);
            }
            subghz_rx_key_state_set(subghz, SubGhzRxKeyStateTX);
            consumed = true;
            break;
        }
        case SubGhzCustomEventViewReceiverOKRelease:
            if(subghz_rx_key_state_get(subghz) == SubGhzRxKeyStateTX) {
                subghz_txrx_stop(subghz->txrx);
                subghz_txrx_rx_start(subghz->txrx);
                subghz_txrx_hopper_unpause(subghz->txrx);
                subghz_rx_key_state_set(
                    subghz,
                    subghz_history_get_last_index(subghz->history) ? SubGhzRxKeyStateAddKey :
                                                                     SubGhzRxKeyStateStart);
                subghz->state_notifications = SubGhzNotificationStateRx;
            }
            consumed = true;
            break;
        default:
            break;
        }
    } else if(event.type == SceneManagerEventTypeTick) {
        if(subghz_rx_key_state_get(subghz) != SubGhzRxKeyStateTX) {
            //a module unplugged while this screen is up is noticed here or not at all
            bool redraw = subghz_txrx_radio_device_poll_active(subghz->txrx);

            if(subghz_txrx_hopper_get_state(subghz->txrx) != SubGhzHopperStateOFF) {
                subghz_txrx_hopper_update(subghz->txrx, subghz->last_settings->hopping_threshold);
                redraw = true;
            }

            if(subghz->gps) {
                if(subghz_scene_receiver_gps_fix_stale(subghz->gps)) {
                    subghz->gps->latitude = NAN;
                    subghz->gps->longitude = NAN;
                    subghz->gps->satellites = 0;
                    subghz->gps->fix_hour = 0;
                    subghz->gps->fix_minute = 0;
                    subghz->gps->fix_second = 0;
                }
                // The satellite count alternates with the signal count
                redraw = true;
            }

            if(redraw) {
                // Taken after the hop above, never around it: a hop restarts RX
                furi_mutex_acquire(subghz->history_mutex, FuriWaitForever);
                subghz_scene_receiver_update_statusbar(subghz);
                furi_mutex_release(subghz->history_mutex);
            }

            SubGhzThresholdRssiData ret_rssi = subghz_threshold_get_rssi_data(
                subghz->threshold_rssi, subghz_txrx_radio_device_get_rssi(subghz->txrx));

            subghz_receiver_rssi(subghz->subghz_receiver, ret_rssi.rssi);
            // Feeding it is what makes it take its 10k of capture buffers
            if(READ_BIT(subghz->filter, SubGhzProtocolFlag_BinRAW)) {
                subghz_protocol_decoder_bin_raw_data_input_rssi(
                    (SubGhzProtocolDecoderBinRAW*)subghz_txrx_get_decoder(subghz->txrx),
                    ret_rssi.rssi);
            }
        }

        switch(subghz->state_notifications) {
        case SubGhzNotificationStateRx:
            if(subghz->gps) {
                // Green with a fix, red without: says whether signals get a location
                if(subghz->gps->satellites > 0) {
                    notification_message(subghz->notifications, &sequence_blink_green_10);
                } else {
                    notification_message(subghz->notifications, &sequence_blink_red_10);
                }
            } else {
                notification_message(subghz->notifications, &sequence_blink_cyan_10);
            }
            break;
        case SubGhzNotificationStateRxDone:
            if(!subghz_is_locked(subghz)) {
                notification_message(subghz->notifications, &subghz_sequence_rx);
            } else {
                notification_message(subghz->notifications, &subghz_sequence_rx_locked);
            }
            subghz->state_notifications = SubGhzNotificationStateRx;
            break;
        case SubGhzNotificationStateTx:
            notification_message(subghz->notifications, &sequence_blink_magenta_10);
            break;
        default:
            break;
        }
    }
    return consumed;
}

void subghz_scene_receiver_on_exit(void* context) {
    SubGhz* subghz = context;
    // A repeat still being sent ends with the scene, not on another scene's watch
    if(subghz->repeater_timer) {
        furi_timer_stop(subghz->repeater_timer);
    }
}
