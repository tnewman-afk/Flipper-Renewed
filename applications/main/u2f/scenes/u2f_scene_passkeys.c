#include "../u2f_app_i.h"
#include "../passkey_store.h"

static void select_passkey(void* context, uint32_t index) {
    U2fApp* app = context;
    app->passkey_selected = index;
    view_dispatcher_send_custom_event(app->view_dispatcher, U2fCustomEventChoose);
}

static const char* account_name(const Passkey* key) {
    return key->user_name[0]    ? key->user_name :
           key->display_name[0] ? key->display_name :
                                  "Passkey";
}

void u2f_scene_passkeys_on_enter(void* context) {
    U2fApp* app = context;
    submenu_set_header(app->submenu, app->delete_failed ? "Could not delete" : "Saved passkeys");
    app->delete_failed = false;
    // Never wait here for a worker which may itself be awaiting user input.
    if(furi_mutex_acquire(app->passkeys_mutex, 50) == FuriStatusOk) {
        FuriString* label = furi_string_alloc();
        for(size_t i = 0; i < app->passkeys.count; ++i) {
            const Passkey* key = &app->passkeys.keys[i];
            furi_string_printf(label, "%s / %s", key->rp_id, account_name(key));
            submenu_add_item(app->submenu, furi_string_get_cstr(label), i, select_passkey, app);
        }
        if(!app->passkeys.count) submenu_add_item(app->submenu, "No passkeys yet", 0, NULL, NULL);
        furi_string_free(label);
        furi_mutex_release(app->passkeys_mutex);
    } else {
        submenu_add_item(app->submenu, "Key busy, try again", 0, NULL, NULL);
    }
    view_dispatcher_switch_to_view(app->view_dispatcher, U2fAppViewSubmenu);
}

bool u2f_scene_passkeys_on_event(void* context, SceneManagerEvent event) {
    U2fApp* app = context;
    if(event.type != SceneManagerEventTypeCustom || event.event != U2fCustomEventChoose)
        return false;
    if(furi_mutex_acquire(app->passkeys_mutex, 50) == FuriStatusOk) {
        const bool valid = app->passkey_selected < app->passkeys.count;
        if(valid) app->selected = app->passkeys.keys[app->passkey_selected];
        furi_mutex_release(app->passkeys_mutex);
        if(valid) scene_manager_next_scene(app->scene_manager, U2fScenePasskeyDelete);
    }
    return true;
}

void u2f_scene_passkeys_on_exit(void* context) {
    U2fApp* app = context;
    submenu_reset(app->submenu);
}

static void delete_callback(GuiButtonType button, InputType type, void* context) {
    U2fApp* app = context;
    if(type == InputTypeShort)
        view_dispatcher_send_custom_event(
            app->view_dispatcher,
            button == GuiButtonTypeRight ? U2fCustomEventDelete : U2fCustomEventCancel);
}

void u2f_scene_passkey_delete_on_enter(void* context) {
    U2fApp* app = context;
    widget_add_string_element(
        app->widget, 64, 2, AlignCenter, AlignTop, FontPrimary, "Delete passkey?");
    widget_add_string_element(
        app->widget, 64, 17, AlignCenter, AlignTop, FontSecondary, app->selected.rp_id);
    widget_add_string_element(
        app->widget, 64, 30, AlignCenter, AlignTop, FontSecondary, account_name(&app->selected));
    widget_add_button_element(app->widget, GuiButtonTypeLeft, "Cancel", delete_callback, app);
    widget_add_button_element(app->widget, GuiButtonTypeRight, "Delete", delete_callback, app);
    view_dispatcher_switch_to_view(app->view_dispatcher, U2fAppViewError);
}

bool u2f_scene_passkey_delete_on_event(void* context, SceneManagerEvent event) {
    U2fApp* app = context;
    if(event.type != SceneManagerEventTypeCustom) return false;
    if(event.event == U2fCustomEventDelete) {
        app->delete_failed = true;
        if(furi_mutex_acquire(app->passkeys_mutex, 100) == FuriStatusOk) {
            PasskeyList* list = &app->passkeys;
            const int i = passkeys_find(list, app->selected.rp_id_hash, app->selected.nonce);
            if(i >= 0) {
                passkeys_remove(list, i);
                app->delete_failed =
                    !passkey_store_save(list, u2f_get_device_key(app->u2f_instance));
                if(app->delete_failed) passkeys_put(list, &app->selected);
            }
            furi_mutex_release(app->passkeys_mutex);
        }
    } else if(event.event != U2fCustomEventCancel) {
        return false;
    }
    scene_manager_previous_scene(app->scene_manager);
    return true;
}

void u2f_scene_passkey_delete_on_exit(void* context) {
    U2fApp* app = context;
    widget_reset(app->widget);
    memset(&app->selected, 0, sizeof(app->selected));
}
