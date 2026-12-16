// Evil Portal profile storage + config push for the Marauder companion.
//
// Ported from the standalone [ESP32] Evil Portal app (bigbrodude6119) so the
// Marauder companion can configure the AP name + portal HTML and keep several
// "profiles" (AP name + HTML bundles) right on the Flipper, then stream the
// chosen one to a Marauder-firmware board over the serial pins.
#pragma once

#include "../wifi_marauder_app_i.h"

// Everything lives on the Flipper SD under the existing Marauder app folder.
// A "profile" is a subfolder under EP_PROFILES_FOLDER holding its own copy of
// ap.config.txt + index.html; the active files below are what "Start portal"
// actually streams to the board.
#define EP_FOLDER            MARAUDER_APP_FOLDER "/evil_portal"
#define EP_AP_SAVE_PATH      EP_FOLDER "/ap.config.txt"
#define EP_INDEX_SAVE_PATH   EP_FOLDER "/index.html"
#define EP_PROFILES_FOLDER   EP_FOLDER "/profiles"
#define EP_PROFILE_AP_FILE   "ap.config.txt"
#define EP_PROFILE_HTML_FILE "index.html"
// HTML files are browsed from the Marauder app's existing html folder.
#define EP_HTML_FOLDER       MARAUDER_APP_FOLDER_HTML
#define EP_HTML_EXTENSION    ".html"
#define EP_AP_DEFAULT_NAME   "Evil Portal"

// Create EP_FOLDER / EP_PROFILES_FOLDER if they don't exist yet.
void wifi_marauder_ep_create_folders(WifiMarauderApp* app);

// Read the active AP name into out_name (falls back to EP_AP_DEFAULT_NAME).
void wifi_marauder_ep_read_ap_name(WifiMarauderApp* app, FuriString* out_name);
// Overwrite the active AP name file. Returns true on success.
bool wifi_marauder_ep_write_ap_name(WifiMarauderApp* app, const char* name);
// Copy a chosen .html file over the active index.html. Returns true on success.
bool wifi_marauder_ep_set_html_from_path(WifiMarauderApp* app, const char* src_path);
// Read the active index.html into a freshly malloc'd, NUL-terminated buffer.
// On success the caller owns *out_html and must free() it. Returns false (and
// leaves *out_html NULL) when there is no HTML configured yet.
bool wifi_marauder_ep_read_index_html(WifiMarauderApp* app, uint8_t** out_html, size_t* out_size);

// Walk EP_PROFILES_FOLDER counting subfolders (each is one profile). If
// out_name is non-NULL, copy the name of the subfolder at want_index into it.
uint32_t wifi_marauder_ep_profile_scan(Storage* storage, uint32_t want_index, FuriString* out_name);
// Copy profiles/<name>/{ap.config.txt,index.html} over the active files so the
// next "Start portal" uses that profile. Returns true if it applied an AP name.
bool wifi_marauder_ep_activate_profile(WifiMarauderApp* app, const char* profile_name);
// Snapshot the current active AP name + HTML into profiles/<name>/.
bool wifi_marauder_ep_save_current_as_profile(WifiMarauderApp* app, const char* profile_name);

// Stream the active AP name + HTML to the board (setap + sethtmlstr + html).
// Does NOT send "evilportal -c start" - the console scene sends that itself so
// the normal dump/-serial handling still applies.
void wifi_marauder_ep_push_config(WifiMarauderApp* app);
