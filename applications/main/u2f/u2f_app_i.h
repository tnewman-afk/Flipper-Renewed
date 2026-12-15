#pragma once

#include "u2f_app.h"
#include "scenes/u2f_scene.h"

#include <gui/gui.h>
#include <assets_icons.h>
#include <gui/view_dispatcher.h>
#include <gui/scene_manager.h>
#include <gui/modules/submenu.h>
#include <dialogs/dialogs.h>
#include <notification/notification_messages.h>
#include <gui/modules/variable_item_list.h>
#include <gui/modules/widget.h>
#include "views/u2f_view.h"
#include "views/u2f_pin_view.h"
#include "u2f_hid.h"
#include "u2f.h"
#include "fido/passkeys.h"

typedef enum {
    U2fAppErrorNoFiles,
} U2fAppError;

typedef enum {
    U2fCustomEventNone,

    U2fCustomEventConnect,
    U2fCustomEventDisconnect,
    U2fCustomEventDataError,

    U2fCustomEventRegister,
    U2fCustomEventAuth,
    U2fCustomEventAuthSuccess,
    U2fCustomEventWink,

    U2fCustomEventTimeout,

    U2fCustomEventConfirm,

    U2fCustomEventErrorBack,

    // FIDO2
    U2fCustomEventCtapAsk,
    U2fCustomEventCtapDone,
    U2fCustomEventCtapSuccess,
    U2fCustomEventCtapFailed,
    U2fCustomEventChoose,
    U2fCustomEventDelete,
    U2fCustomEventCancel,
    U2fCustomEventPasskeys,
    U2fCustomEventPin,
} U2fCustomEvent;

typedef enum {
    U2fAppViewError,
    U2fAppViewMain,
    U2fAppViewSubmenu,
    U2fAppViewPin,
} U2fAppView;

/** The FIDO2 request on screen, copied from the USB worker */
typedef struct {
    uint32_t id;
    CtapAskKind kind;
    bool passkey;
    bool need_uv;
    char site[PASSKEY_RP_LEN];
    char account[PASSKEY_NAME_LEN];
    char accounts[CTAP2_ACCOUNTS_MAX][PASSKEY_NAME_LEN];
    size_t account_count;
    size_t chosen;
} U2fRequest;

// Keep key verification failures independent of the desktop wipe setting.
#define U2F_PIN_FAIL_LIMIT 3

struct U2fApp {
    Gui* gui;
    ViewDispatcher* view_dispatcher;
    SceneManager* scene_manager;
    NotificationApp* notifications;
    Widget* widget;
    Submenu* submenu;
    FuriTimer* timer;
    U2fHid* u2f_hid;
    U2fView* u2f_view;
    U2fPinView* pin_view;
    U2fData* u2f_instance;
    U2fCustomEvent event_cur;
    bool u2f_ready;
    U2fAppError error;

    bool connected;
    bool store_ready;
    uint32_t next_id;
    U2fRequest pending; // written by HID under request_mutex
    // The displayed copy belongs to the UI, even if USB cancels and sends a new request.
    size_t passkey_count;
    PasskeyList passkeys;
    FuriMutex* passkeys_mutex; // the USB worker reads passkeys while a request runs
    FuriMutex* request_mutex;
    U2fRequest request;
    Passkey selected;
    bool delete_failed;
    size_t passkey_selected;
};

/** Answer the FIDO2 request on screen */
void u2f_app_answer(U2fApp* app, CtapAnswerKind kind, bool verified);

/** Leave a request screen (accounts, PIN) for the main screen */
void u2f_app_back_to_main(U2fApp* app);
