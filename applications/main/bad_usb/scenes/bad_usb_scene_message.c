#include "../bad_usb_app_i.h"

/* A title and a few lines of text: results of export and import, and why something was refused.
 * OK or Back returns to the Devices list when it is open, else to the previous screen. */

static void bad_usb_scene_message_callback(GuiButtonType type, InputType input, void* context) {
    BadUsbApp* app = context;
    if(input == InputTypeShort) view_dispatcher_send_custom_event(app->view_dispatcher, type);
}

void bad_usb_scene_message_on_enter(void* context) {
    BadUsbApp* app = context;
    FuriString* text = furi_string_alloc_printf(
        "\e#%s\e#\n%s",
        furi_string_get_cstr(app->message_title),
        furi_string_get_cstr(app->message));
    widget_add_text_box_element(
        app->widget, 0, 0, 128, 52, AlignCenter, AlignTop, furi_string_get_cstr(text), false);
    furi_string_free(text);
    widget_add_button_element(
        app->widget, GuiButtonTypeCenter, "OK", bad_usb_scene_message_callback, app);
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewWidget);
}

bool bad_usb_scene_message_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    if(event.type == SceneManagerEventTypeCustom || event.type == SceneManagerEventTypeBack) {
        if(!scene_manager_search_and_switch_to_previous_scene(app->scene_manager, BadUsbSceneDevices)) {
            scene_manager_previous_scene(app->scene_manager);
        }
        return true;
    }
    return false;
}

void bad_usb_scene_message_on_exit(void* context) {
    BadUsbApp* app = context;
    widget_reset(app->widget);
}
