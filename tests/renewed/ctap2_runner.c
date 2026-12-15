/* Host driver for the security key's CTAP2 code. Reads lines from stdin:
 *   key <64 hex>              device key
 *   uv <0|1>                  a Flipper PIN is set
 *   answer <yes|no|timeout|cancel> [verified] [choose N]   what the person will do
 *   req <hex>                 a CTAPHID_CBOR payload; prints "resp <hex>" and "ask <...>"
 *   count                     prints "passkeys N"
 * Randomness is a fixed stream so runs repeat. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "applications/main/u2f/fido/ctap2.h"

static uint8_t device_key[32];
static PasskeyList passkeys;
static uint32_t counter = 41;
static CtapAnswer next = {.kind = CtapAnswerYes};
static uint32_t rng_state = 0x1234567;

static CtapAnswer host_ask(void* context, const CtapAsk* ask) {
    (void)context;
    printf(
        "ask kind=%d rp=%s user=%s passkey=%d uv=%d accounts=%u\n",
        ask->kind,
        ask->rp_id,
        ask->user_name ? ask->user_name : "-",
        ask->passkey,
        ask->need_uv,
        (unsigned)ask->account_count);
    for(size_t i = 0; i < ask->account_count; i++)
        printf("account %u %s\n", (unsigned)i, ask->accounts[i]);
    return next;
}

static void host_random(void* context, uint8_t* out, size_t len) {
    (void)context;
    for(size_t i = 0; i < len; i++) {
        rng_state = rng_state * 1103515245u + 12345u;
        out[i] = (uint8_t)(rng_state >> 16);
    }
}

static bool host_counter(void* context, uint32_t* value) {
    (void)context;
    *value = ++counter;
    return true;
}

static bool save_ok = true;
static bool host_passkeys_changed(void* context) {
    (void)context;
    return save_ok;
}

static bool host_reset(void* context) {
    (void)context;
    host_random(NULL, device_key, sizeof(device_key));
    memset(&passkeys, 0, sizeof(passkeys));
    return true;
}

static size_t unhex(const char* s, uint8_t* out, size_t cap) {
    size_t n = 0;
    while(s[0] && s[1] && n < cap) {
        unsigned v;
        if(sscanf(s, "%2x", &v) != 1) break;
        out[n++] = (uint8_t)v;
        s += 2;
    }
    return n;
}

int main(void) {
    static char line[20000];
    static uint8_t req[8192], resp[2048];
    bool uv = false;
    bool can_reset = false;
    while(fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        if(!strncmp(line, "key ", 4)) {
            unhex(line + 4, device_key, sizeof(device_key));
        } else if(!strcmp(line, "allow_reset")) {
            can_reset = true;
        } else if(!strncmp(line, "save ", 5)) {
            save_ok = line[5] == '1';
        } else if(!strncmp(line, "uv ", 3)) {
            uv = line[3] == '1';
        } else if(!strncmp(line, "answer ", 7)) {
            const char* a = line + 7;
            next = (CtapAnswer){0};
            next.kind = !strncmp(a, "yes", 3)     ? CtapAnswerYes :
                        !strncmp(a, "no", 2)      ? CtapAnswerNo :
                        !strncmp(a, "timeout", 7) ? CtapAnswerTimeout :
                                                    CtapAnswerCancelled;
            next.verified = strstr(a, "verified") != NULL;
            const char* choose = strstr(a, "choose ");
            if(choose) next.chosen = (size_t)atoi(choose + 7);
        } else if(!strncmp(line, "req ", 4)) {
            const size_t len = unhex(line + 4, req, sizeof(req));
            CtapPlatform p = {
                .context = NULL,
                .ask = host_ask,
                .random = host_random,
                .counter_next = host_counter,
                .passkeys_changed = host_passkeys_changed,
                .reset = can_reset ? host_reset : NULL,
                .device_key = device_key,
                .passkeys = &passkeys,
                .uv_configured = uv,
                .now = 1765800000 + counter,
            };
            const size_t n = ctap2_handle(&p, req, len, resp, sizeof(resp));
            printf("resp ");
            for(size_t i = 0; i < n; i++)
                printf("%02x", resp[i]);
            printf("\n");
        } else if(!strcmp(line, "count")) {
            printf("passkeys %u\n", (unsigned)passkeys.count);
        }
        fflush(stdout);
    }
    return 0;
}
