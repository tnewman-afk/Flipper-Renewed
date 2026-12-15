#include "../evil_portal_app_i.h"
#include <flipper_format/flipper_format_i.h>
#include <lib/toolbox/stream/file_stream.h>
#include <stdlib.h>
#include <storage/storage.h>
#include <string.h>

#define PORTAL_FILE_DIRECTORY_PATH     EXT_PATH("apps_data/evil_portal")
#define HTML_EXTENSION                 ".html"
#define HTML_FOLDER                    PORTAL_FILE_DIRECTORY_PATH "/html"
#define EVIL_PORTAL_INDEX_SAVE_PATH    PORTAL_FILE_DIRECTORY_PATH "/index.html"
#define EVIL_PORTAL_INDEX_DEFAULT_PATH HTML_FOLDER "/example.html"
#define EVIL_PORTAL_AP_SAVE_PATH       PORTAL_FILE_DIRECTORY_PATH "/ap.config.txt"
#define EVIL_PORTAL_LOG_SAVE_PATH      PORTAL_FILE_DIRECTORY_PATH "/logs"

// A "profile" bundles an AP name + its portal HTML so you can keep several and
// switch the whole portal with one tap. Each profile is a subfolder on the
// Flipper SD under PROFILES_FOLDER, holding its own copy of these two files.
#define PROFILES_FOLDER   PORTAL_FILE_DIRECTORY_PATH "/profiles"
#define PROFILE_AP_FILE   "ap.config.txt"
#define PROFILE_HTML_FILE "index.html"

void evil_portal_read_index_html(void* context);
void evil_portal_read_ap_name(void* context);
void evil_portal_write_ap_name(void* context);
void evil_portal_replace_index_html(FuriString* path);
void evil_portal_create_html_folder_if_not_exists();
void evil_portal_create_profiles_folder_if_not_exists();
// Copy profiles/<name>/{ap.config.txt,index.html} over the active files so the
// next "Start portal" uses that profile. Returns true if an AP config was applied.
bool evil_portal_activate_profile(const char* profile_name);
// Snapshot the current active AP name + HTML into profiles/<name>/.
bool evil_portal_save_current_as_profile(const char* profile_name);
void write_logs(FuriString* portal_logs);
char* sequential_file_resolve_path(
    Storage* storage,
    const char* dir,
    const char* prefix,
    const char* extension);
