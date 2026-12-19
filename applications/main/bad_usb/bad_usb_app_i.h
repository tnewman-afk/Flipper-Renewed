#pragma once

#include "bad_usb_app.h"
#include "scenes/bad_usb_scene.h"
#include "helpers/ducky_script.h"
#include "helpers/bad_usb_hid.h"
#include "helpers/bad_usb_profiles.h"
#include "helpers/bad_bt_devices.h"
#include "views/bad_bt_devices_view.h"

#include <gui/gui.h>
#include <assets_icons.h>
#include <gui/view_dispatcher.h>
#include <gui/scene_manager.h>
#include <dialogs/dialogs.h>
#include <notification/notification_messages.h>
#include <gui/modules/variable_item_list.h>
#include <gui/modules/submenu.h>
#include <gui/modules/text_input.h>
#include <gui/modules/byte_input.h>
#include <gui/modules/loading.h>
#include <gui/modules/widget.h>
#include <gui/modules/popup.h>
#include "views/bad_usb_view.h"
#include <furi_hal_usb.h>

#define BAD_USB_APP_BASE_FOLDER        EXT_PATH("badusb")
#define BAD_USB_APP_PATH_LAYOUT_FOLDER BAD_USB_APP_BASE_FOLDER "/assets/layouts"
#define BAD_USB_APP_SCRIPT_EXTENSION   ".txt"
#define BAD_USB_APP_LAYOUT_EXTENSION   ".kl"

typedef enum {
    BadUsbAppErrorNoFiles,
} BadUsbAppError;

/** What the confirm screen is asking about */
typedef enum {
    BadUsbConfirmBleName,
    BadUsbConfirmMac,
    BadUsbConfirmRandomMac,
    BadUsbConfirmDefaults,
    BadUsbConfirmBonding,
    BadUsbConfirmPairing,
    BadUsbConfirmLabel,
    BadUsbConfirmDelete,
} BadUsbConfirm;

struct BadUsbApp {
    Gui* gui;
    ViewDispatcher* view_dispatcher;
    SceneManager* scene_manager;
    NotificationApp* notifications;
    DialogsApp* dialogs;
    Widget* widget;
    Popup* popup;
    VariableItemList* var_item_list;
    TextInput* text_input;
    ByteInput* byte_input;
    Loading* loading;

    char ble_name_buf[FURI_HAL_BT_ADV_NAME_LENGTH];
    uint8_t ble_mac_buf[GAP_MAC_ADDR_SIZE];
    char usb_name_buf[HID_MANUF_PRODUCT_NAME_LEN];
    uint16_t usb_vidpid_buf[2];

    BadUsbAppError error;
    FuriString* file_path;
    FuriString* keyboard_layout;
    BadUsb* bad_usb_view;
    BadUsbScript* bad_usb_script;

    BadUsbHidInterface interface;
    uint8_t ble_profile; // id of the profile in use
    BadBtProfileList profiles;
    BadUsbHidConfig user_hid_cfg;
    BadUsbHidConfig script_hid_cfg;

    // BadBT: devices each profile has connected to
    BadBtDevices devices;
    int connected_device; // index into devices, -1 while nothing is linked
    BadBtDevicesView* devices_view;
    Submenu* submenu;
    struct Hid* remote;
    void* remote_ble;
    bool remote_connected;
    View* dashboard;
    View* pad_view;
    bool dashboard_active;
    bool dashboard_direct;
    uint8_t history_position;
    uint32_t dashboard_updated;
    char device_name_buf[BAD_BT_DEVICE_NAME_LEN];
    uint8_t options_profile;
    int options_device;

    // A profile change waiting on its confirm screen
    BadBtProfile pending;
    BadUsbConfirm confirm;
    char label_buf[BAD_BT_PROFILE_LABEL_LEN];
    // Message screen
    FuriString* message_title;
    FuriString* message;
};

typedef enum {
    BadUsbAppViewWidget,
    BadUsbAppViewPopup,
    BadUsbAppViewWork,
    BadUsbAppViewConfig,
    BadUsbAppViewByteInput,
    BadUsbAppViewTextInput,
    BadUsbAppViewLoading,
    BadUsbAppViewDevices,
    BadUsbAppViewSubmenu,
    BadUsbAppViewDashboard,
    BadUsbAppViewPads,
} BadUsbAppView;

void bad_usb_remote_close(BadUsbApp* app);
void bad_usb_set_interface(BadUsbApp* app, BadUsbHidInterface interface);

/** Record a connection the Bluetooth thread reported, if any; true when the list changed */
bool bad_bt_app_take_connection(BadUsbApp* app);

/** Show the Devices list with the current profiles and connection */
void bad_bt_app_update_devices_view(BadUsbApp* app);

/** Name shown for a profile on the Flipper */
const char* bad_bt_app_profile_label(BadUsbApp* app, uint8_t profile);

/** Ask before changing the profile in pending: the confirm screen says what happens to its
 *  paired devices, and applies the change only on the user's say-so */
void bad_bt_app_confirm(BadUsbApp* app, BadUsbConfirm what);

/** Show a title and text until Back or OK */
void bad_bt_app_message(BadUsbApp* app, const char* title, const char* text);

void bad_usb_app_show_loading_popup(BadUsbApp* app, bool show);
