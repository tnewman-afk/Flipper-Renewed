#pragma once

#include <gui/view.h>

typedef struct U2fView U2fView;
/** OK confirms a request; Down opens the stored passkeys */
typedef void (*U2fOkCallback)(InputKey key, void* context);

typedef enum {
    U2fMsgNotConnected,
    U2fMsgIdle,
    U2fMsgRegister,
    U2fMsgAuth,
    U2fMsgSuccess,
    U2fMsgError,
    U2fMsgSaveError,
    U2fMsgPinLocked,
    // FIDO2 requests, with the site and account shown
    U2fMsgAskRegister,
    U2fMsgAskPasskey,
    U2fMsgAskSignIn,
    U2fMsgAskChoose,
    U2fMsgAskTouch,
    U2fMsgAskReset,
} U2fViewMsg;

U2fView* u2f_view_alloc(void);

void u2f_view_free(U2fView* u2f);

View* u2f_view_get_view(U2fView* u2f);

void u2f_view_set_ok_callback(U2fView* u2f, U2fOkCallback callback, void* context);

void u2f_view_set_state(U2fView* u2f, U2fViewMsg msg);

/** Site and account of the request on screen (either may be NULL) */
void u2f_view_set_request(U2fView* u2f, const char* site, const char* account);

/** Idle screen details: passkeys stored, and file error status */
void u2f_view_set_info(U2fView* u2f, size_t passkeys, bool store_error);
