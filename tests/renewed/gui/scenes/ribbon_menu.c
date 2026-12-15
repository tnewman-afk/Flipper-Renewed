/* The real gui/modules/menu.c in the Ribbon style, driven by key presses.
 * Every state starts from Sub-GHz and replays its own presses, then draws.
 * The items follow the default main menu: Apps, the built-in apps, Renewed, Settings. */
#include "host_scene.h"
#include "host_view.h"
#include "applications/services/gui/modules/menu.c"

enum {
    ItemApps = 100,
    ItemSubGhz,
    ItemRfid,
    ItemNfc,
    ItemIr,
    ItemGpio,
    ItemIbutton,
    ItemBadBt,
    ItemKey,
    ItemRenewed,
    ItemSettings,
};

static const struct {
    uint32_t index;
    const char* label;
    const Icon* icon;
    const Icon* file_icon;
    const char* files[5];
} items[] = {
    {ItemApps, "Apps", &A_Plugins_14, &I_Apps_10px, {"Clock", "Snake"}},
    {ItemSubGhz, "Sub-GHz", &A_Sub1ghz_14, &I_sub1_10px, {"Garage", "Gate left", "Doorbell"}},
    {ItemRfid, "125 kHz RFID", &A_125khz_14, &I_125_10px, {0}},
    {ItemNfc, "NFC", &A_NFC_14, &I_Nfc_10px, {"Office badge", "Hotel room 412 for the conference"}},
    {ItemIr, "Infrared", &A_Infrared_14, &I_ir_10px, {"Living room TV", "Soundbar", "Movie night", "Fan", "Projector"}},
    {ItemGpio, "GPIO", &A_GPIO_14, NULL, {0}},
    {ItemIbutton, "iButton", &A_iButton_14, &I_ibutt_10px, {"Front door"}},
    {ItemBadBt, "[BT] Bad Bluetooth Keyboard", &A_BadUsb_14, &I_badusb_10px, {"Unlock Mac"}},
    {ItemKey, "Security Key", &A_U2F_14, NULL, {0}},
    {ItemRenewed, "Renewed", &A_Momentum_14, NULL, {0}},
    {ItemSettings, "Settings", &A_Settings_14, NULL, {"Bluetooth", "Desktop", "Display", "Power", "Storage"}},
};

static int find(uint32_t index) {
    for(size_t i = 0; i < COUNT_OF(items); i++)
        if(items[i].index == index) return (int)i;
    return -1;
}

static size_t rows_count(void* context, uint32_t index) {
    (void)context;
    int i = find(index);
    size_t n = 0;
    while(i >= 0 && n < 5 && items[i].files[n])
        n++;
    return n;
}

static void rows_get(void* context, uint32_t index, size_t row, const char** label, const Icon** icon) {
    (void)context;
    int i = find(index);
    *label = items[i].files[row];
    *icon = items[i].file_icon ? items[i].file_icon : &I_ButtonRight_4x7;
}

static char last_action[64];

static void rows_select(void* context, uint32_t index, size_t row) {
    (void)context;
    snprintf(last_action, sizeof(last_action), "row %u of %s", (unsigned)row, items[find(index)].label);
}

static bool rows_lists_files(void* context, uint32_t index) {
    (void)context;
    return items[find(index)].file_icon != NULL;
}

static const MenuRowsProvider provider = {rows_count, rows_get, rows_select, rows_lists_files};

static void item_callback(void* context, uint32_t index) {
    (void)context;
    snprintf(last_action, sizeof(last_action), "open %s", items[find(index)].label);
}

static Menu* menu_under_test(void) {
    static Menu* menu = NULL;
    if(!menu) {
        momentum_settings.menu_style = MenuStyleRibbon;
        menu = menu_alloc();
        for(size_t i = 0; i < COUNT_OF(items); i++)
            menu_add_item(menu, items[i].label, items[i].icon, items[i].index, item_callback, NULL);
        menu_set_rows_provider(menu, &provider, NULL);
    }
    return menu;
}

#define PRESS(key) host_view_press(view, key)

HOST_SCENE(ribbon_menu, 11) {
    Menu* menu = menu_under_test();
    View* view = menu_get_view(menu);
    menu_set_selected_item(menu, ItemSubGhz);
    last_action[0] = '\0';
    switch(state) {
    case 0: /* fresh: Sub-GHz, Open */
        break;
    case 1: /* Down twice: second recent file */
        PRESS(InputKeyDown);
        PRESS(InputKeyDown);
        break;
    case 2: /* Up from Open wraps to the last file */
        PRESS(InputKeyUp);
        break;
    case 3: /* Right resets to Open on the next app */
        PRESS(InputKeyDown);
        PRESS(InputKeyRight);
        PRESS(InputKeyRight);
        break;
    case 4: /* Infrared, scrolled to its fifth file */
        for(int i = 0; i < 3; i++)
            PRESS(InputKeyRight);
        for(int i = 0; i < 5; i++)
            PRESS(InputKeyDown);
        break;
    case 5: /* GPIO has no files: the legend */
        for(int i = 0; i < 4; i++)
            PRESS(InputKeyRight);
        break;
    case 6: /* Settings pages, Left wrapping past Apps; the wrap line follows the box */
        PRESS(InputKeyLeft);
        PRESS(InputKeyLeft);
        PRESS(InputKeyDown);
        PRESS(InputKeyDown);
        break;
    case 7: /* 125 kHz RFID: no files yet, but it normally has some */
        PRESS(InputKeyRight);
        break;
    case 8: /* A long file name, with OK on the file */
        PRESS(InputKeyRight);
        PRESS(InputKeyRight);
        PRESS(InputKeyDown);
        PRESS(InputKeyDown);
        PRESS(InputKeyOk);
        break;
    case 9: /* Bracketed FAP names lose their tag in the caption; OK on Open opens */
        for(int i = 0; i < 6; i++)
            PRESS(InputKeyRight);
        PRESS(InputKeyOk);
        break;
    default: /* Apps, the first item: the wrap line sits just before the box */
        PRESS(InputKeyLeft);
        break;
    }
    host_view_draw(view, canvas);
    if(last_action[0]) fprintf(stderr, "state %d: %s\n", state, last_action);
}

/* A custom menu of three: each app appears once, and a FAP brings its own 10 px icon */
HOST_SCENE(ribbon_short, 3) {
    static Menu* menu = NULL;
    if(!menu) {
        momentum_settings.menu_style = MenuStyleRibbon;
        menu = menu_alloc();
        menu_add_item(menu, "Apps", &A_Plugins_14, 0, NULL, NULL);
        menu_add_item(menu, "[GPIO] Flashlight", &I_Apps_10px, 1, NULL, NULL);
        menu_add_item(menu, "Settings", &A_Settings_14, 2, NULL, NULL);
    }
    menu_set_selected_item(menu, state);
    host_view_draw(menu_get_view(menu), canvas);
}
