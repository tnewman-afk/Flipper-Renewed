#include "u2f_app_i.h"
#include "u2f_data.h"
#include "passkey_store.h"
#include <furi.h>
#include <furi_hal.h>
#include <storage/storage.h>

static bool u2f_app_custom_event_callback(void* context, uint32_t event) {
    furi_assert(context);
    U2fApp* app = context;
    if(event == U2fCustomEventCtapAsk) {
        furi_check(furi_mutex_acquire(app->request_mutex, FuriWaitForever) == FuriStatusOk);
        app->request = app->pending;
        furi_mutex_release(app->request_mutex);
        if(!app->request.id) return true;
    }
    if(event == U2fCustomEventCtapDone || event == U2fCustomEventCtapSuccess ||
       event == U2fCustomEventCtapFailed) {
        app->request.id = 0;
    }
    if(event == U2fCustomEventConnect || event == U2fCustomEventDisconnect) {
        app->connected = event == U2fCustomEventConnect;
    }
    if(event == U2fCustomEventCtapAsk || event == U2fCustomEventCtapDone ||
       event == U2fCustomEventCtapSuccess || event == U2fCustomEventCtapFailed ||
       event == U2fCustomEventRegister || event == U2fCustomEventAuth ||
       event == U2fCustomEventDataError) {
        u2f_app_back_to_main(app);
    }
    return scene_manager_handle_custom_event(app->scene_manager, event);
}

static bool u2f_app_back_event_callback(void* context) {
    furi_assert(context);
    U2fApp* app = context;
    return scene_manager_handle_back_event(app->scene_manager);
}

static void u2f_app_tick_event_callback(void* context) {
    furi_assert(context);
    U2fApp* app = context;
    scene_manager_handle_tick_event(app->scene_manager);
}

void u2f_app_answer(U2fApp* app, CtapAnswerKind kind, bool verified) {
    CtapAnswer answer = {.kind = kind, .verified = verified};
    furi_check(furi_mutex_acquire(app->request_mutex, FuriWaitForever) == FuriStatusOk);
    if(app->request.id && app->request.id == app->pending.id) {
        answer.chosen = app->request.chosen;
        app->pending.id = 0;
        u2f_hid_answer(app->u2f_hid, &answer);
    }
    app->request.id = 0;
    furi_mutex_release(app->request_mutex);
}

void u2f_app_back_to_main(U2fApp* app) {
    if(scene_manager_get_current_scene(app->scene_manager) != U2fSceneMain) {
        scene_manager_search_and_switch_to_previous_scene(app->scene_manager, U2fSceneMain);
    }
}

static void u2f_app_ask_callback(const CtapAsk* ask, uint8_t status, void* context) {
    // USB worker thread: copy what the screen needs, then hand over to the app thread
    U2fApp* app = context;
    furi_check(furi_mutex_acquire(app->request_mutex, FuriWaitForever) == FuriStatusOk);
    U2fRequest* request = &app->pending;
    if(ask) {
        memset(request, 0, sizeof(*request));
        request->id = ++app->next_id;
        request->kind = ask->kind;
        request->passkey = ask->passkey;
        request->need_uv = ask->need_uv;
        strlcpy(request->site, ask->rp_id ? ask->rp_id : "", sizeof(request->site));
        strlcpy(request->account, ask->user_name ? ask->user_name : "", sizeof(request->account));
        request->account_count = ask->account_count;
        for(size_t i = 0; i < ask->account_count && i < CTAP2_ACCOUNTS_MAX; i++) {
            strlcpy(request->accounts[i], ask->accounts[i], sizeof(request->accounts[i]));
        }
    } else {
        request->id = 0;
    }
    furi_mutex_release(app->request_mutex);
    uint32_t event = U2fCustomEventCtapDone;
    if(ask)
        event = U2fCustomEventCtapAsk;
    else if(status == CTAP2_OK)
        event = U2fCustomEventCtapSuccess;
    else if(status == CTAP1_ERR_OTHER || status == CTAP2_ERR_KEY_STORE_FULL)
        event = U2fCustomEventCtapFailed;
    view_dispatcher_send_custom_event(app->view_dispatcher, event);
}

static void u2f_app_u2f_event_callback(U2fNotifyEvent evt, void* context) {
    furi_assert(context);
    U2fApp* app = context;
    static const U2fCustomEvent events[] = {
        [U2fNotifyRegister] = U2fCustomEventRegister,
        [U2fNotifyAuth] = U2fCustomEventAuth,
        [U2fNotifyAuthSuccess] = U2fCustomEventAuthSuccess,
        [U2fNotifyWink] = U2fCustomEventWink,
        [U2fNotifyConnect] = U2fCustomEventConnect,
        [U2fNotifyDisconnect] = U2fCustomEventDisconnect,
        [U2fNotifyError] = U2fCustomEventDataError,
    };
    if(evt < COUNT_OF(events))
        view_dispatcher_send_custom_event(app->view_dispatcher, events[evt]);
}

static void u2f_app_timer_callback(void* context) {
    furi_assert(context);
    U2fApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, U2fCustomEventTimeout);
}

static void u2f_app_start_key(U2fApp* app) {
    app->u2f_instance = u2f_alloc();
    app->u2f_ready = u2f_init(app->u2f_instance);
    if(app->u2f_ready) {
        app->store_ready =
            passkey_store_load(&app->passkeys, u2f_get_device_key(app->u2f_instance));
        app->passkey_count = app->passkeys.count;
        u2f_set_event_callback(app->u2f_instance, u2f_app_u2f_event_callback, app);
        app->u2f_hid = u2f_hid_start(
            app->u2f_instance,
            &app->passkeys,
            app->passkeys_mutex,
            app->store_ready,
            u2f_app_ask_callback,
            app);
    } else {
        u2f_free(app->u2f_instance);
        app->u2f_instance = NULL;
    }
}

static void u2f_app_stop_key(U2fApp* app) {
    if(app->u2f_ready) {
        u2f_hid_stop(app->u2f_hid);
        u2f_free(app->u2f_instance);
        app->u2f_ready = false;
    }
}

U2fApp* u2f_app_alloc(const char* args) {
    U2fApp* app = malloc(sizeof(U2fApp));
    memset(app, 0, sizeof(U2fApp));

    UNUSED(args);
    app->request_mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    app->passkeys_mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    app->timer = furi_timer_alloc(u2f_app_timer_callback, FuriTimerTypeOnce, app);

    app->gui = furi_record_open(RECORD_GUI);
    app->notifications = furi_record_open(RECORD_NOTIFICATION);

    app->view_dispatcher = view_dispatcher_alloc();
    app->scene_manager = scene_manager_alloc(&u2f_scene_handlers, app);
    view_dispatcher_set_event_callback_context(app->view_dispatcher, app);
    view_dispatcher_set_tick_event_callback(
        app->view_dispatcher, u2f_app_tick_event_callback, 500);

    view_dispatcher_set_custom_event_callback(app->view_dispatcher, u2f_app_custom_event_callback);
    view_dispatcher_set_navigation_event_callback(
        app->view_dispatcher, u2f_app_back_event_callback);

    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    // Custom Widget
    app->widget = widget_alloc();
    view_dispatcher_add_view(app->view_dispatcher, U2fAppViewError, widget_get_view(app->widget));

    app->u2f_view = u2f_view_alloc();
    view_dispatcher_add_view(
        app->view_dispatcher, U2fAppViewMain, u2f_view_get_view(app->u2f_view));

    app->submenu = submenu_alloc();
    view_dispatcher_add_view(
        app->view_dispatcher, U2fAppViewSubmenu, submenu_get_view(app->submenu));

    app->pin_view = u2f_pin_view_alloc();
    view_dispatcher_add_view(
        app->view_dispatcher, U2fAppViewPin, u2f_pin_view_get_view(app->pin_view));

    furi_hal_usb_unlock();
    if(u2f_data_check(true)) {
        u2f_app_start_key(app);
        scene_manager_next_scene(app->scene_manager, U2fSceneMain);
    } else {
        app->error = U2fAppErrorNoFiles;
        scene_manager_next_scene(app->scene_manager, U2fSceneError);
    }

    return app;
}

void u2f_app_free(U2fApp* app) {
    furi_assert(app);

    u2f_app_stop_key(app);
    furi_timer_stop(app->timer);
    furi_timer_free(app->timer);

    // Views
    view_dispatcher_remove_view(app->view_dispatcher, U2fAppViewMain);
    u2f_view_free(app->u2f_view);
    view_dispatcher_remove_view(app->view_dispatcher, U2fAppViewSubmenu);
    submenu_free(app->submenu);
    view_dispatcher_remove_view(app->view_dispatcher, U2fAppViewPin);
    u2f_pin_view_free(app->pin_view);

    // Custom Widget
    view_dispatcher_remove_view(app->view_dispatcher, U2fAppViewError);
    widget_free(app->widget);

    // View dispatcher
    view_dispatcher_free(app->view_dispatcher);
    scene_manager_free(app->scene_manager);

    // Close records
    furi_record_close(RECORD_GUI);
    furi_record_close(RECORD_NOTIFICATION);

    furi_mutex_free(app->request_mutex);
    furi_mutex_free(app->passkeys_mutex);
    memset(app, 0, sizeof(*app));
    free(app);
}

int32_t u2f_app(void* p) {
    U2fApp* u2f_app = u2f_app_alloc(p);

    view_dispatcher_run(u2f_app->view_dispatcher);

    u2f_app_free(u2f_app);

    return 0;
}
