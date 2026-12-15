/**
 * @file recents.h
 * Files recently opened anywhere on the Flipper, newest first.
 *
 * Firmware-internal. The file browser dialog and run_with_default_app() record what people
 * open; the Ribbon main menu lists each app's recent files under it.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RECENTS_MAX 12

/** Remember a path if it is a kind of file an app can open directly */
void recents_add(const char* path);

/** Remove a path, for example after it failed to open */
void recents_remove(const char* path);

/** Visit remembered paths newest first; stop early by returning false */
void recents_foreach(bool (*callback)(const char* path, void* context), void* context);

#ifdef __cplusplus
}
#endif
