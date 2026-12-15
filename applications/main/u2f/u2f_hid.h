#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <furi.h>
#include "u2f.h"
#include "fido/ctap2.h"

typedef struct U2fHid U2fHid;

/** A CTAP2 request needs the person (ask), or no longer does (NULL). Called from the USB
 *  worker thread; the ask and its strings are valid until the next call. */
typedef void (*U2fHidAskCallback)(const CtapAsk* ask, uint8_t status, void* context);

/** passkeys_mutex is held while a request reads or writes the passkeys */
U2fHid* u2f_hid_start(
    U2fData* u2f_inst,
    PasskeyList* passkeys,
    FuriMutex* passkeys_mutex,
    bool store_ready,
    U2fHidAskCallback callback,
    void* context);

void u2f_hid_stop(U2fHid* u2f_hid);

/** The person's answer to the request on screen */
void u2f_hid_answer(U2fHid* u2f_hid, const CtapAnswer* answer);

#ifdef __cplusplus
}
#endif
