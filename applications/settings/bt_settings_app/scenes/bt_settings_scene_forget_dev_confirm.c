#include "../bt_settings_app.h"
#include <furi_hal_bt.h>
#include <storage/storage.h>

void bt_settings_scene_forget_dev_confirm_dialog_callback(DialogExResult result, void* context) {
    furi_assert(context);
    BtSettingsApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, result);
}

// BadBT keeps one key file per profile (.bt_hid.keys, .bt_hid.<n>.keys) and can have any number
// of profiles, so remove every such file rather than a fixed list. Its profile list stays.
static void bt_settings_forget_badbt_profiles(Storage* storage) {
    const char* folder = EXT_PATH("apps_data/bad_kb");
    FuriString* names[64];
    size_t count = 0;
    File* dir = storage_file_alloc(storage);
    if(storage_dir_open(dir, folder)) {
        FileInfo info;
        char name[64];
        while(count < COUNT_OF(names) && storage_dir_read(dir, &info, name, sizeof(name))) {
            const size_t length = strlen(name);
            if(!file_info_is_dir(&info) && !strncmp(name, ".bt_hid.", 8) && length >= 12 &&
               !strcmp(name + length - 5, ".keys")) {
                names[count++] = furi_string_alloc_printf("%s/%s", folder, name);
            }
        }
    }
    storage_dir_close(dir);
    storage_file_free(dir);
    // Removing while the folder is open would upset the listing
    for(size_t i = 0; i < count; i++) {
        storage_simply_remove(storage, furi_string_get_cstr(names[i]));
        furi_string_free(names[i]);
    }
}

void bt_settings_scene_forget_dev_confirm_on_enter(void* context) {
    BtSettingsApp* app = context;
    DialogEx* dialog = app->dialog;
    dialog_ex_set_header(dialog, "Unpair All Devices?", 64, 0, AlignCenter, AlignTop);
    dialog_ex_set_text(
        dialog, "All previous pairings\nwill be lost!", 64, 14, AlignCenter, AlignTop);
    dialog_ex_set_left_button_text(dialog, "Cancel");
    dialog_ex_set_right_button_text(dialog, "Unpair");
    dialog_ex_set_context(dialog, app);
    dialog_ex_set_result_callback(dialog, bt_settings_scene_forget_dev_confirm_dialog_callback);

    view_dispatcher_switch_to_view(app->view_dispatcher, BtSettingsAppViewDialog);
}

bool bt_settings_scene_forget_dev_confirm_on_event(void* context, SceneManagerEvent event) {
    BtSettingsApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == DialogExResultLeft) {
            consumed = scene_manager_previous_scene(app->scene_manager);
        } else if(event.event == DialogExResultRight) {
            bt_keys_storage_set_default_path(app->bt);
            bt_forget_bonded_devices(app->bt);
            bt_profile_restore_default(app->bt);

            // also remove keys for apps
            const char* keys_paths[] = {
                EXT_PATH("apps_data/hid_ble/.bt_hid.keys"),
                EXT_PATH("apps_data/air_mouse/.bt_hid.keys"),
                EXT_PATH("apps_data/vgm_air_mouse/.bt_hid.keys"),
                EXT_PATH("apps_data/pc_monitor/.bt_serial.keys"),
                EXT_PATH("apps_data/totp/.bt_hid_00.keys"),
            };
            Storage* storage = furi_record_open(RECORD_STORAGE);
            for(size_t i = 0; i < COUNT_OF(keys_paths); i++) {
                storage_simply_remove(storage, keys_paths[i]);
            }
            bt_settings_forget_badbt_profiles(storage);
            furi_record_close(RECORD_STORAGE);

            scene_manager_next_scene(app->scene_manager, BtSettingsAppSceneForgetDevSuccess);
            consumed = true;
        }
    }

    return consumed;
}

void bt_settings_scene_forget_dev_confirm_on_exit(void* context) {
    BtSettingsApp* app = context;
    dialog_ex_reset(app->dialog);
}
