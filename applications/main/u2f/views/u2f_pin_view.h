#pragma once
/* The Flipper PIN, entered with the arrow buttons as on the lock screen, to verify the person
 * before a site gets a signature. */

#include <gui/view.h>

typedef struct U2fPinView U2fPinView;

typedef enum {
    U2fPinEventSubmit,
    U2fPinEventCancel,
} U2fPinEvent;

typedef void (*U2fPinCallback)(U2fPinEvent event, void* context);

U2fPinView* u2f_pin_view_alloc(void);
void u2f_pin_view_free(U2fPinView* pin);
View* u2f_pin_view_get_view(U2fPinView* pin);
void u2f_pin_view_set_callback(U2fPinView* pin, U2fPinCallback callback, void* context);

/** Clear the entry; site names who is asking, note is shown below (e.g. tries left) */
void u2f_pin_view_reset(U2fPinView* pin, const char* site, const char* note);

/** The entry packed the way the desktop stores its PIN (two bits a press, length on top) */
uint32_t u2f_pin_view_get_packed(U2fPinView* pin);
