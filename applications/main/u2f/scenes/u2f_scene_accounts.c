#include "../u2f_app_i.h"

static void choose_account(void* context, uint32_t index) {
    U2fApp* app = context;
    app->request.chosen = index;
    view_dispatcher_send_custom_event(app->view_dispatcher, U2fCustomEventChoose);
}

void u2f_scene_accounts_on_enter(void* context) {
    U2fApp* app = context;
    submenu_set_header(app->submenu, "Choose account");
    for(size_t i = 0; i < app->request.account_count; ++i) {
        submenu_add_item(app->submenu, app->request.accounts[i], i, choose_account, app);
    }
    view_dispatcher_switch_to_view(app->view_dispatcher, U2fAppViewSubmenu);
}

bool u2f_scene_accounts_on_event(void* context, SceneManagerEvent event) {
    U2fApp* app = context;
    if(event.type == SceneManagerEventTypeBack) {
        u2f_app_answer(app, CtapAnswerNo, false);
    } else if(event.type == SceneManagerEventTypeCustom && event.event == U2fCustomEventChoose) {
        if(app->request.need_uv) {
            scene_manager_next_scene(app->scene_manager, U2fScenePin);
            return true;
        }
        u2f_app_answer(app, CtapAnswerYes, false);
    } else {
        return false;
    }
    u2f_app_back_to_main(app);
    return true;
}

void u2f_scene_accounts_on_exit(void* context) {
    U2fApp* app = context;
    submenu_reset(app->submenu);
}
