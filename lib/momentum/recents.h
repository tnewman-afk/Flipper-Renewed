/**
 * @file recents.h
 * Files opened anywhere on the Flipper, with how often and how lately each was opened.
 *
 * The file browser dialog and run_with_default_app() record what people
 * open; the Ribbon main menu lists each app's files under it, most used first. App Search
 * adds the apps it launches and uses the scores to break ties.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Files remembered; the one opened longest ago makes room for a new one */
#define RECENTS_MAX 200

/** Count one more open of a path, if it is a kind of file an app can open directly */
void recents_add(const char* path);

/** Forget a path, for example after it was deleted */
void recents_remove(const char* path);

/**
 * Visit remembered paths, most recently opened first; stop early by returning false.
 * The score ranks how much a file is used: opens, each counting for less as it ages.
 */
void recents_foreach(
    bool (*callback)(const char* path, uint32_t score, void* context),
    void* context);

#ifdef __cplusplus
}
#endif
