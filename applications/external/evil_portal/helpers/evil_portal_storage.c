#include "evil_portal_storage.h"

static Storage* evil_portal_open_storage() {
    return furi_record_open(RECORD_STORAGE);
}

static void evil_portal_close_storage() {
    furi_record_close(RECORD_STORAGE);
}

void evil_portal_read_index_html(void* context) {
    Evil_PortalApp* app = context;
    Storage* storage = evil_portal_open_storage();
    FileInfo fi;

    if(!storage_common_exists(storage, EVIL_PORTAL_INDEX_SAVE_PATH)) {
        FuriString* tmp = furi_string_alloc_set(EVIL_PORTAL_INDEX_DEFAULT_PATH);
        evil_portal_replace_index_html(tmp);
        furi_string_free(tmp);
    }

    if(storage_common_stat(storage, EVIL_PORTAL_INDEX_SAVE_PATH, &fi) == FSE_OK) {
        File* index_html = storage_file_alloc(storage);
        if(storage_file_open(
               index_html, EVIL_PORTAL_INDEX_SAVE_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
            app->index_html = malloc((size_t)fi.size + 1);
            uint8_t* buf_ptr = app->index_html;
            size_t read = 0;
            while(read < fi.size) {
                size_t to_read = fi.size - read;
                if(to_read > UINT16_MAX) to_read = UINT16_MAX;
                uint16_t now_read = storage_file_read(index_html, buf_ptr, (uint16_t)to_read);
                read += now_read;
                buf_ptr += now_read;
            }
            *buf_ptr = '\0';
        }
        storage_file_close(index_html);
        storage_file_free(index_html);
    } else {
        char* html_error = "<b>Evil portal</b><br>"
                           "Unable to read the html file.<br>"
                           "Is the SD Card set up correctly?<br>"
                           "Place HTML files in <code>apps_data/evil_portal/html<code><br>"
                           "Then use <code>Select HTML<code> in app!";
        app->index_html = (uint8_t*)html_error;
    }

    evil_portal_close_storage();
}

void evil_portal_replace_index_html(FuriString* path) {
    Storage* storage = evil_portal_open_storage();
    FS_Error error;
    error = storage_common_remove(storage, EVIL_PORTAL_INDEX_SAVE_PATH);
    if(error != FSE_OK) {
        FURI_LOG_D("EVIL PORTAL", "Error removing file");
    } else {
        FURI_LOG_D("EVIL PORTAL", "Error removed file");
    }
    error = storage_common_copy(storage, furi_string_get_cstr(path), EVIL_PORTAL_INDEX_SAVE_PATH);
    if(error != FSE_OK) {
        FURI_LOG_D("EVIL PORTAL", "Error copying file");
    }
    evil_portal_close_storage();
}

void evil_portal_create_html_folder_if_not_exists() {
    Storage* storage = evil_portal_open_storage();
    if(storage_common_stat(storage, HTML_FOLDER, NULL) == FSE_NOT_EXIST) {
        FURI_LOG_D("Evil Portal", "Directory %s doesn't exist. Will create new.", HTML_FOLDER);
        if(!storage_simply_mkdir(storage, HTML_FOLDER)) {
            FURI_LOG_E("Evil Portal", "Error creating directory %s", HTML_FOLDER);
        }
    }
    evil_portal_close_storage();
}

void evil_portal_create_profiles_folder_if_not_exists() {
    Storage* storage = evil_portal_open_storage();
    if(storage_common_stat(storage, PROFILES_FOLDER, NULL) == FSE_NOT_EXIST) {
        FURI_LOG_D(
            "Evil Portal", "Directory %s doesn't exist. Will create new.", PROFILES_FOLDER);
        if(!storage_simply_mkdir(storage, PROFILES_FOLDER)) {
            FURI_LOG_E("Evil Portal", "Error creating directory %s", PROFILES_FOLDER);
        }
    }
    evil_portal_close_storage();
}

bool evil_portal_activate_profile(const char* profile_name) {
    if(profile_name == NULL) return false;
    Storage* storage = evil_portal_open_storage();
    bool applied = false;
    FuriString* src = furi_string_alloc();

    // AP config: profiles/<name>/ap.config.txt -> active ap.config.txt
    furi_string_printf(src, "%s/%s/%s", PROFILES_FOLDER, profile_name, PROFILE_AP_FILE);
    if(storage_file_exists(storage, furi_string_get_cstr(src))) {
        storage_common_remove(storage, EVIL_PORTAL_AP_SAVE_PATH);
        if(storage_common_copy(storage, furi_string_get_cstr(src), EVIL_PORTAL_AP_SAVE_PATH) ==
           FSE_OK) {
            applied = true;
        }
    }

    // HTML: profiles/<name>/index.html -> active index.html
    furi_string_printf(src, "%s/%s/%s", PROFILES_FOLDER, profile_name, PROFILE_HTML_FILE);
    if(storage_file_exists(storage, furi_string_get_cstr(src))) {
        storage_common_remove(storage, EVIL_PORTAL_INDEX_SAVE_PATH);
        storage_common_copy(storage, furi_string_get_cstr(src), EVIL_PORTAL_INDEX_SAVE_PATH);
    }

    furi_string_free(src);
    evil_portal_close_storage();
    return applied;
}

bool evil_portal_save_current_as_profile(const char* profile_name) {
    if(profile_name == NULL || profile_name[0] == '\0') return false;
    Storage* storage = evil_portal_open_storage();
    bool saved = false;
    FuriString* dir = furi_string_alloc();
    FuriString* dst = furi_string_alloc();

    storage_simply_mkdir(storage, PROFILES_FOLDER);
    furi_string_printf(dir, "%s/%s", PROFILES_FOLDER, profile_name);
    storage_simply_mkdir(storage, furi_string_get_cstr(dir));

    // active ap.config.txt -> profiles/<name>/ap.config.txt
    furi_string_printf(dst, "%s/%s", furi_string_get_cstr(dir), PROFILE_AP_FILE);
    if(storage_file_exists(storage, EVIL_PORTAL_AP_SAVE_PATH)) {
        storage_common_remove(storage, furi_string_get_cstr(dst));
        if(storage_common_copy(storage, EVIL_PORTAL_AP_SAVE_PATH, furi_string_get_cstr(dst)) ==
           FSE_OK) {
            saved = true;
        }
    }

    // active index.html -> profiles/<name>/index.html
    furi_string_printf(dst, "%s/%s", furi_string_get_cstr(dir), PROFILE_HTML_FILE);
    if(storage_file_exists(storage, EVIL_PORTAL_INDEX_SAVE_PATH)) {
        storage_common_remove(storage, furi_string_get_cstr(dst));
        storage_common_copy(storage, EVIL_PORTAL_INDEX_SAVE_PATH, furi_string_get_cstr(dst));
    }

    furi_string_free(dir);
    furi_string_free(dst);
    evil_portal_close_storage();
    return saved;
}

void evil_portal_read_ap_name(void* context) {
    Evil_PortalApp* app = context;
    Storage* storage = evil_portal_open_storage();
    FileInfo fi;

    if(storage_common_stat(storage, EVIL_PORTAL_AP_SAVE_PATH, &fi) == FSE_OK) {
        File* ap_name = storage_file_alloc(storage);
        if(storage_file_open(ap_name, EVIL_PORTAL_AP_SAVE_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
            app->ap_name = malloc((size_t)fi.size + 1);
            uint8_t* buf_ptr = app->ap_name;
            size_t read = 0;
            while(read < fi.size) {
                size_t to_read = fi.size - read;
                if(to_read > UINT16_MAX) to_read = UINT16_MAX;
                uint16_t now_read = storage_file_read(ap_name, buf_ptr, (uint16_t)to_read);
                read += now_read;
                buf_ptr += now_read;
            }
            *buf_ptr = '\0';
        }
        storage_file_close(ap_name);
        storage_file_free(ap_name);
    } else {
        char* app_default = "Evil Portal";
        app->ap_name = (uint8_t*)app_default;
    }
    evil_portal_close_storage();
}

void evil_portal_write_ap_name(void* context) {
    Evil_PortalApp* app = context;
    Storage* storage = evil_portal_open_storage();

    File* ap_name = storage_file_alloc(storage);
    if(storage_file_open(ap_name, EVIL_PORTAL_AP_SAVE_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        storage_file_write(ap_name, app->text_store[0], strlen(app->text_store[0]));
    }
    storage_file_close(ap_name);
    storage_file_free(ap_name);
    evil_portal_close_storage();
}

char* sequential_file_resolve_path(
    Storage* storage,
    const char* dir,
    const char* prefix,
    const char* extension) {
    if(storage == NULL || dir == NULL || prefix == NULL || extension == NULL) {
        return NULL;
    }

    char file_path[256];
    int file_index = 0;

    do {
        if(snprintf(
               file_path, sizeof(file_path), "%s/%s_%d.%s", dir, prefix, file_index, extension) <
           0) {
            return NULL;
        }
        file_index++;
    } while(storage_file_exists(storage, file_path));

    return strdup(file_path);
}

void write_logs(FuriString* portal_logs) {
    Storage* storage = evil_portal_open_storage();

    if(!storage_file_exists(storage, EVIL_PORTAL_LOG_SAVE_PATH)) {
        storage_simply_mkdir(storage, EVIL_PORTAL_LOG_SAVE_PATH);
    }

    char* seq_file_path =
        sequential_file_resolve_path(storage, EVIL_PORTAL_LOG_SAVE_PATH, "log", "txt");

    File* file = storage_file_alloc(storage);

    if(storage_file_open(file, seq_file_path, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        storage_file_write(file, furi_string_get_cstr(portal_logs), furi_string_size(portal_logs));
    }
    storage_file_close(file);
    storage_file_free(file);
    evil_portal_close_storage();
}
