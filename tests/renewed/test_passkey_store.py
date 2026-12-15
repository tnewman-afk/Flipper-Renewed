"""Fault-inject the passkey store with a RAM filesystem, simulated enclave and real HMAC."""
import os
from pathlib import Path
import subprocess
import tempfile

from host import ROOT, compiler
from test_ctap2 import MBEDTLS

store = (ROOT / "applications/main/u2f/passkey_store.c").read_text()
source = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "applications/main/u2f/fido/fido_keys.h"
#include "applications/main/u2f/fido/passkeys.h"
#define PASSKEY_STORE_PATH "passkeys"
typedef int Storage;
typedef int FS_Error;
typedef char FuriString;
enum { FSE_OK, FSE_NOT_EXIST, FSE_ERROR };
typedef struct {
    bool exists;
    uint32_t count;
    uint8_t records[PASSKEYS_MAX][400], mac[32];
    size_t length;
} RecordFile;
typedef struct { RecordFile* file; size_t cursor; } FlipperFormat;
static RecordFile live, old, staging;
static bool fail_rename, fail_close, fail_stat, fail_encrypt;
static RecordFile* entry(const char* path) {
    return !strcmp(path,"passkeys") ? &live : !strcmp(path,"passkeys.tmp") ? &staging : &old;
}
#define furi_record_open(x) NULL
#define furi_record_close(x) ((void)0)
#define furi_string_alloc() calloc(64,1)
#define furi_string_free free
#define furi_string_equal_str(s,t) (!strcmp(s,t))
#define storage_file_exists(s,p) (entry(p)->exists)
#define storage_common_stat(s,p,i) (fail_stat ? FSE_ERROR : entry(p)->exists ? FSE_OK : FSE_NOT_EXIST)
static FS_Error storage_common_remove(Storage* s,const char* p) {
    (void)s;
    *entry(p)=(RecordFile){0};
    return FSE_OK;
}
static FS_Error storage_common_rename_safe(Storage* s,const char* a,const char* b) {
    (void)s;
    if(!entry(a)->exists || entry(b)->exists || (fail_rename && entry(a)==&staging)) return FSE_ERROR;
    *entry(b)=*entry(a);
    *entry(a)=(RecordFile){0};
    return FSE_OK;
}
#define flipper_format_file_alloc(s) calloc(1,sizeof(FlipperFormat))
#define flipper_format_file_open_existing(f,p) ((f)->file=entry(p),(f)->file->exists)
#define flipper_format_file_open_always(f,p) ((f)->file=entry(p),(f)->file->exists=true)
#define flipper_format_file_close(f) (!fail_close)
#define flipper_format_write_header_cstr(f,t,v) true
#define flipper_format_read_header(f,t,v) (strcpy(t,STORE_TYPE),*(v)=STORE_VERSION,true)
#define flipper_format_read_uint32(f,k,v,l) (*(v)=(f)->file->count,true)
#define flipper_format_write_uint32(f,k,v,l) ((f)->file->count=*(v),true)
#define flipper_format_set_strict_mode(f,m) assert(m)
#define flipper_format_free free
static bool flipper_format_write_hex(FlipperFormat* f,const char* k,const uint8_t* data,size_t n) {
    if(!strcmp(k,"MAC")) memcpy(f->file->mac,data,n);
    else {
        assert(n<=400 && f->cursor<PASSKEYS_MAX);
        memcpy(f->file->records[f->cursor++],data,n);
        f->file->length=f->cursor;
    }
    return true;
}
static bool flipper_format_read_hex(FlipperFormat* f,const char* k,uint8_t* data,size_t n) {
    if(!strcmp(k,"MAC")) memcpy(data,f->file->mac,n);
    else {
        if(f->cursor>=f->file->length) return false;
        memcpy(data,f->file->records[f->cursor++],n);
    }
    return true;
}
// Only the enclave boundary is simulated. Integrity and record encoding use production code.
static uint8_t iv_byte;
static void furi_hal_random_fill_buf(uint8_t* p,size_t len) { memset(p,++iv_byte,len); }
#define furi_hal_crypto_enclave_load_key(slot,iv) ((void)(iv),true)
#define furi_hal_crypto_enclave_unload_key(slot) ((void)0)
static bool transform(const uint8_t* p,uint8_t* out,size_t n) {
    for(size_t i=0;i<n;i++) out[i]=p[i]^0x55;
    return !fail_encrypt;
}
#define furi_hal_crypto_encrypt transform
#define furi_hal_crypto_decrypt transform
""" + store[store.index("#define TAG"):] + r"""
int main(void) {
    uint8_t key[32]={3}, other[32]={1};
    PasskeyList a={0}, b={0};
    assert(passkey_store_load(&a,key) && !a.count);
    a.count=24;
    for(size_t i=0;i<a.count;++i) a.keys[i].nonce[3]=(uint8_t)i;
    strcpy(a.keys[0].user_name,"A User");
    assert(passkey_store_save(&a,key));
    assert(passkey_store_load(&b,key) && !memcmp(&a,&b,sizeof(a)));
    assert(!passkey_store_load(&b,other) && !b.count);
    live.records[4][0]^=1;
    assert(!passkey_store_load(&b,key) && !b.count);
    live.records[4][0]^=1;
    live.records[9][25]^=1;
    assert(!passkey_store_load(&b,key) && !b.count);
    live.records[9][25]^=1;
    live.length--;
    assert(!passkey_store_load(&b,key) && !b.count);
    live.length++;
    live.count--;
    assert(!passkey_store_load(&b,key) && !b.count);
    live.count++;
    fail_stat=true;
    assert(!passkey_store_load(&b,key));
    fail_stat=false;
    old=live; live=(RecordFile){0};
    assert(passkey_store_load(&b,key) && b.count==24 && !old.exists);
    b.count=1;
    fail_close=true;
    assert(!passkey_store_save(&b,key) && !staging.exists);
    fail_close=false; fail_encrypt=true;
    assert(!passkey_store_save(&b,key));
    fail_encrypt=false; fail_rename=true;
    assert(!passkey_store_save(&b,key));
    fail_rename=false;
    assert(passkey_store_load(&b,key) && !memcmp(&a,&b,sizeof(a)));
    b.count=0;
    assert(passkey_store_save(&b,key) && passkey_store_load(&b,key) && !b.count);
    live.mac[2]^=1;
    assert(!passkey_store_load(&b,key));
    puts("Passkey store: 24 records, MAC, wrong key, truncation, read/write and swap failures passed");
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "test.c"
    path.write_text(source, encoding="utf-8")
    exe = path.with_suffix(".exe" if os.name == "nt" else "")
    subprocess.run([compiler(), "-std=gnu11", "-O1", "-w", "-D_CRT_SECURE_NO_WARNINGS",
                    '-DMBEDTLS_CONFIG_FILE="mbedtls_cfg.h"', "-I", str(ROOT),
                    "-I", str(ROOT / "lib"), "-I", str(ROOT / "lib/mbedtls/include"),
                    str(path), str(ROOT / "applications/main/u2f/fido/fido_keys.c"),
                    *(str(ROOT / f"lib/mbedtls/library/{n}.c") for n in MBEDTLS),
                    "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True, timeout=30)
