/**
 * @file menu_rows.h
 * GUI: rows under menu items, shown by the Ribbon menu style.
 *
 * Firmware-internal (not in the SDK): the main menu uses it to list, under each app, what that
 * app can open directly. Row 0 is always the item itself ("Open"); the provider supplies the
 * rows after it. Menus without a provider show only row 0.
 */
#pragma once

#include "menu.h"
#include <gui/icon.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /** Rows after "Open" under the item with this index */
    size_t (*count)(void* context, uint32_t index);
    /** Label and icon (may be NULL) of a row, 0 being the first after "Open" */
    void (*get)(void* context, uint32_t index, size_t row, const char** label, const Icon** icon);
    /** A row was chosen with OK */
    void (*select)(void* context, uint32_t index, size_t row);
    /** The item normally lists files, so an empty list can say where they come from */
    bool (*lists_files)(void* context, uint32_t index);
} MenuRowsProvider;

/** Attach a rows provider; it must outlive the menu or be detached with NULL */
void menu_set_rows_provider(Menu* menu, const MenuRowsProvider* provider, void* context);

#ifdef __cplusplus
}
#endif
