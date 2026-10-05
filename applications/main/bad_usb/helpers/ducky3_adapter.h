#pragma once
#include "ducky_script_i.h"
#include <storage/storage.h>
bool ducky3_adapter_prepare(BadUsbScript* script, File* file);
int32_t ducky3_adapter_next(BadUsbScript* script);
void ducky3_adapter_reset(BadUsbScript* script);
void ducky3_adapter_free(BadUsbScript* script);
