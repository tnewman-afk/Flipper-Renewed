"""Exercise the USB worker's real confirmation loop with deterministic events and time."""
from host import exercise, section

hid = "applications/main/u2f/u2f_hid.c"
exercise(r"""
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "applications/main/u2f/fido/ctap2.h"
#define HID_U2F_PACKET_LEN 64
#define FuriFlagError (1U << 31)
#define FuriFlagWaitAny 0
typedef void FuriTimer, FuriThread, FuriMutex, U2fData;
typedef void (*U2fHidAskCallback)(const CtapAsk*,uint8_t,void*);
typedef struct U2fHid U2fHid;
""" + section(hid, "#define U2F_HID_CBOR", "static void u2f_hid_event_callback") + r"""
static uint32_t now, queue[4], pos, cid;
static unsigned keepalives, processing, busy, closed;
static uint8_t command;
static uint32_t furi_get_tick(void) { return now; }
static uint32_t furi_ms_to_ticks(uint32_t value) { return value; }
static void furi_thread_flags_clear(uint32_t flag) { assert(flag==WorkerEvtAnswer); }
static uint32_t furi_thread_flags_wait(uint32_t mask, int mode, uint32_t timeout) {
    assert(mode==0 && timeout==100);
    now+=timeout;
    return pos<4 && queue[pos] ? (queue[pos++] & mask) : FuriFlagError;
}
static uint32_t furi_hal_hid_u2f_get_request(uint8_t* frame) {
    memset(frame,0,64);
    memcpy(frame,&cid,4);
    frame[4]=command;
    return 64;
}
static void u2f_set_state(U2fData* data, uint8_t value) {
    (void)data;
    assert(!value);
    ++closed;
}
static void furi_hal_hid_u2f_send_response(const uint8_t* frame, size_t len) {
    assert(len==64 && !frame[5] && frame[6]==1);
    if(frame[4]==0xBB) {
        assert(frame[0]==7);
        if(frame[7]==2) ++keepalives;
        else {assert(frame[7]==1); ++processing;}
    } else {
        assert(frame[0]==cid && frame[4]==0xBF && frame[7]==6);
        ++busy;
    }
}
static void show(const CtapAsk* ask, uint8_t status, void* context) {
    assert(ask && !status && !context);
}
""" + section(hid, "static void u2f_hid_send_frame", "static void u2f_hid_ctap_random") + r"""
static U2fHid h;
static CtapAnswerKind ask(uint32_t first, uint32_t second) {
    CtapAsk request={.kind=CtapAskSignIn};
    pos=keepalives=processing=busy=closed=0;
    queue[0]=first; queue[1]=second;
    h=(U2fHid){.packet.cid=7,.ask_callback=show,.answer.kind=CtapAnswerYes};
    return u2f_hid_ctap_ask(&h,&request).kind;
}
int main(void) {
    now=UINT32_MAX-800;
    assert(ask(0,0)==CtapAnswerTimeout && keepalives==300);
    assert(ask(WorkerEvtAnswer,0)==CtapAnswerYes && keepalives==1 && processing==1);
    cid=7; command=0x91;
    assert(ask(WorkerEvtAnswer|WorkerEvtRequest,0)==CtapAnswerCancelled && !processing);
    cid=8;
    assert(ask(WorkerEvtRequest,WorkerEvtAnswer)==CtapAnswerYes && busy==0);
    command=0x90;
    assert(ask(WorkerEvtRequest,WorkerEvtAnswer)==CtapAnswerYes && busy==1);
    assert(ask(WorkerEvtDisconnect,0)==CtapAnswerCancelled && closed==1);
    assert(ask(WorkerEvtStop,0)==CtapAnswerCancelled && h.stop_requested);
    puts("USB prompt, keepalive, timeout across tick wrap, concurrent cancel, busy, disconnect and stop passed");
    return 0;
}
""")
