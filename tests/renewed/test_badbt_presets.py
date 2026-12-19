"""Drive the production preset input callback with a simulated link and storage."""
from host import section, exercise

src = "applications/main/bad_usb/views/bad_bt_presets.c"
exercise("""
#include <assert.h>
#include <string.h>
#include "applications/main/bad_usb/helpers/bad_bt_pad.h"
typedef enum {InputKeyUp, InputKeyDown, InputKeyLeft, InputKeyRight, InputKeyOk, InputKeyBack} InputKey;
enum {InputTypePress, InputTypeRelease, InputTypeShort, InputTypeRepeat};
typedef struct { InputKey key; int type; } InputEvent;
""" + section(src,'typedef enum','static const char* const names') + """
typedef struct {PadModel* pad_view; void* remote_ble; BadBtProfile profile;} BadUsbApp;
#define with_view_model(view,decl,block,redraw) do{decl=(view);block}while(0)
#define bad_usb_profiles_active(app) (&(app)->profile)
#define bad_usb_profiles_save(app) save_ok
static bool save_ok, connected;
static int presses, releases, media, stops;
static bool linked(void* ctx){(void)ctx;return connected;}
static void press(void* ctx,uint16_t key){(void)ctx; assert(key==HID_KEYBOARD_4); presses++;}
static void release(void* ctx,uint16_t key){(void)ctx; assert(key==HID_KEYBOARD_4); releases++;}
static void music(void* ctx,uint16_t key){(void)ctx; assert(key==HID_CONSUMER_PLAY_PAUSE); media++;}
static void stop(void* ctx){(void)ctx;stops++;}
typedef struct {
    bool (*is_connected)(void*);
    void (*kb_press)(void*,uint16_t), (*kb_release)(void*,uint16_t),
         (*consumer_press)(void*,uint16_t), (*consumer_release)(void*,uint16_t);
    void (*release_all)(void*);
} BadUsbHidApi;
static const BadUsbHidApi fake_api={linked,press,release,music,music,stop};
#define bad_usb_hid_get_interface(mode) (&fake_api)
""" + section(src,'static int pad_button','static void pad_draw') +
section(src,'static void pad_send','static uint32_t pad_previous') +
section(src,'void bad_bt_presets_link','void bad_bt_presets_close') + """
#define key(k,t) pad_input(&(InputEvent){InputKey##k,InputType##t},&app)
#define tap(k) key(k,Short)
int main(void){
    PadModel m={0};
    BadUsbApp app={.pad_view=&m};
    BadBtMappings damaged;
    memset(&damaged,255,sizeof(damaged));
    pad_validate(&damaged);
    assert(damaged.selected==0 && pad_binding(&damaged,4)==1);
    tap(Right); tap(Right); tap(Back);
    assert(m.mode==PadList && m.map.action[0][0]==0);
    tap(Right); tap(Down); tap(Right); tap(Ok);
    assert(m.failed && m.mode==PadEdit && app.profile.mappings.action[0][1]==0);
    save_ok=true;
    tap(Ok);
    assert(!m.failed && m.mode==PadList && app.profile.mappings.action[0][1]==1);
    tap(Ok);
    key(Up,Press);
    assert(!m.held && !presses);
    connected=true;
    bad_bt_presets_link(&app,true);
    key(Down,Press); key(Down,Release);
    key(Up,Press); key(Ok,Press); key(Up,Repeat); key(Ok,Release);
    assert(presses==1 && !releases && !media);
    key(Up,Release);
    assert(releases==1);
    key(Up,Press);
    bad_bt_presets_link(&app,false);
    assert(stops==1 && !m.held);
    bad_bt_presets_link(&app,true);
    key(Up,Release);
    assert(releases==1 && presses==2);
    tap(Back); tap(Up); tap(Ok);
    assert(app.profile.mappings.selected==2);
    key(Ok,Press); key(Ok,Release);
    assert(media==2);
    tap(Back); assert(!tap(Back));
}
""", includes=("lib/libusb_stm32/inc",))
print("Preset edit, save rollback, link state and keyboard/media release passed.")
