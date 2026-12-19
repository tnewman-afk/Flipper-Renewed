#include "../subghz_i.h"
#include "subghz_scene_start.h"
#include <dolphin/dolphin.h>

#include <lib/subghz/protocols/raw.h>

void subghz_scene_start_submenu_callback(void* context, uint32_t index) {
    SubGhz* subghz = context;
    view_dispatcher_send_custom_event(subghz->view_dispatcher, index);
}

void subghz_scene_start_on_enter(void* context) {
    SubGhz* subghz = context;

    // A save can return by way of the saved list, skipping the mode picker.
    // All plugin-owned scenes are off the stack by the time we get here.
    subghz_add_manually_plugin_unload(subghz);

    if(subghz->state_notifications == SubGhzNotificationStateStarting) {
        subghz->state_notifications = SubGhzNotificationStateIDLE;
    }

    //radio is always stopped here and nothing is being received, so this is the one
    //place that can afford to go looking for a module plugged back in
    subghz_txrx_radio_device_poll_reacquire(subghz->txrx);

    // Keep common tasks together, and put both creation modes one level down.
    Submenu* menu = subghz->submenu;
    submenu_add_item(
        menu, "Read signals", SubmenuIndexRead, subghz_scene_start_submenu_callback, subghz);
    submenu_add_item(
        menu, "Saved signals", SubmenuIndexSaved, subghz_scene_start_submenu_callback, subghz);
    submenu_add_item(
        menu,
        "Find frequency",
        SubmenuIndexFrequencyAnalyzer,
        subghz_scene_start_submenu_callback,
        subghz);
    submenu_add_item(
        menu, "Read RAW", SubmenuIndexReadRAW, subghz_scene_start_submenu_callback, subghz);
    submenu_add_item(
        menu, "Add manually", SubmenuIndexAddManually, subghz_scene_start_submenu_callback, subghz);
    submenu_add_item(
        menu,
        "Radio settings",
        SubmenuIndexExtSettings,
        subghz_scene_start_submenu_callback,
        subghz);
    submenu_add_item(
        menu, "Signal School", SubmenuIndexSchool, subghz_scene_start_submenu_callback, subghz);
    submenu_add_item(
        menu, "Quick guide", SubmenuIndexGuide, subghz_scene_start_submenu_callback, subghz);
    const uint32_t selected =
        scene_manager_get_scene_state(subghz->scene_manager, SubGhzSceneStart);
    submenu_set_selected_item(
        menu, selected == SubmenuIndexAddManuallyAdvanced ? SubmenuIndexAddManually : selected);

    view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdMenu);
}

bool subghz_scene_start_on_event(void* context, SceneManagerEvent event) {
    SubGhz* subghz = context;
    if(event.type == SceneManagerEventTypeBack) {
        //exit app
        scene_manager_stop(subghz->scene_manager);
        view_dispatcher_stop(subghz->view_dispatcher);
        return true;
    } else if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == SubmenuIndexReadRAW) {
            scene_manager_set_scene_state(
                subghz->scene_manager, SubGhzSceneStart, SubmenuIndexReadRAW);
            subghz_rx_key_state_set(subghz, SubGhzRxKeyStateIDLE);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneReadRAW);
            return true;
        } else if(event.event == SubmenuIndexRead) {
            subghz_rx_key_state_set(subghz, SubGhzRxKeyStateIDLE);
            scene_manager_set_scene_state(
                subghz->scene_manager, SubGhzSceneStart, SubmenuIndexRead);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneReceiver);
            return true;
        } else if(event.event == SubmenuIndexSaved) {
            scene_manager_set_scene_state(
                subghz->scene_manager, SubGhzSceneStart, SubmenuIndexSaved);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneSaved);
            return true;
        } else if(event.event == SubmenuIndexAddManually) {
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneAddChoice);
            return true;
        } else if(event.event == SubmenuIndexSchool) {
            scene_manager_set_scene_state(subghz->scene_manager, SubGhzSceneStart, event.event);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneSchool);
            return true;
        } else if(event.event == SubmenuIndexGuide) {
            scene_manager_set_scene_state(
                subghz->scene_manager, SubGhzSceneStart, SubmenuIndexGuide);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneGuide);
            return true;
        } else if(event.event == SubmenuIndexFrequencyAnalyzer) {
            scene_manager_set_scene_state(
                subghz->scene_manager, SubGhzSceneStart, SubmenuIndexFrequencyAnalyzer);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneFrequencyAnalyzer);
            dolphin_deed(DolphinDeedSubGhzFrequencyAnalyzer);
            return true;
        } else if(event.event == SubmenuIndexExtSettings) {
            scene_manager_set_scene_state(
                subghz->scene_manager, SubGhzSceneStart, SubmenuIndexExtSettings);
            scene_manager_next_scene(subghz->scene_manager, SubGhzSceneExtModuleSettings);
            return true;
        }
    }
    return false;
}

void subghz_scene_start_on_exit(void* context) {
    SubGhz* subghz = context;
    submenu_reset(subghz->submenu);
}

void subghz_scene_add_choice_on_enter(void* context) {
    SubGhz* subghz = context;
    subghz_add_manually_plugin_unload(subghz);
    submenu_set_header(subghz->submenu, "Add manually");
    submenu_add_item(
        subghz->submenu,
        "Standard",
        SubmenuIndexAddManually,
        subghz_scene_start_submenu_callback,
        subghz);
    submenu_add_item(
        subghz->submenu,
        "Advanced",
        SubmenuIndexAddManuallyAdvanced,
        subghz_scene_start_submenu_callback,
        subghz);
    const uint32_t selected =
        scene_manager_get_scene_state(subghz->scene_manager, SubGhzSceneStart);
    const uint32_t mode = selected == SubmenuIndexAddManuallyAdvanced ? selected :
                                                                        SubmenuIndexAddManually;
    scene_manager_set_scene_state(subghz->scene_manager, SubGhzSceneStart, mode);
    submenu_set_selected_item(subghz->submenu, mode);
    view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdMenu);
}

bool subghz_scene_add_choice_on_event(void* context, SceneManagerEvent event) {
    SubGhz* subghz = context;
    if(event.type != SceneManagerEventTypeCustom ||
       (event.event != SubmenuIndexAddManually && event.event != SubmenuIndexAddManuallyAdvanced))
        return false;
    scene_manager_set_scene_state(subghz->scene_manager, SubGhzSceneStart, event.event);
    scene_manager_next_scene(subghz->scene_manager, SubGhzSceneSetType);
    return true;
}

void subghz_scene_add_choice_on_exit(void* context) {
    SubGhz* subghz = context;
    submenu_reset(subghz->submenu);
}

void subghz_scene_guide_on_enter(void* context) {
    SubGhz* subghz = context;
    widget_add_string_element(
        subghz->widget, 64, 1, AlignCenter, AlignTop, FontPrimary, "Sub-GHz quick guide");
    widget_add_string_multiline_element(
        subghz->widget,
        2,
        14,
        AlignLeft,
        AlignTop,
        FontSecondary,
        "Read shows known signals.\nRAW keeps pulse timings.\nUnsure of the frequency?\nChoose Find frequency,\nthen OK to start Read.");
    view_dispatcher_switch_to_view(subghz->view_dispatcher, SubGhzViewIdWidget);
}

bool subghz_scene_guide_on_event(void* context, SceneManagerEvent event) {
    UNUSED(context);
    UNUSED(event);
    return false;
}

void subghz_scene_guide_on_exit(void* context) {
    SubGhz* subghz = context;
    widget_reset(subghz->widget);
}
