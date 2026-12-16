#include "wifi_marauder_ep_storage.h"
#include <storage/storage.h>
#include <string.h>

#define EP_TAG "WifiMarauderEP"

void wifi_marauder_ep_create_folders(WifiMarauderApp* app) {
    if(storage_common_stat(app->storage, EP_FOLDER, NULL) == FSE_NOT_EXIST) {
        storage_simply_mkdir(app->storage, EP_FOLDER);
    }
    if(storage_common_stat(app->storage, EP_PROFILES_FOLDER, NULL) == FSE_NOT_EXIST) {
        storage_simply_mkdir(app->storage, EP_PROFILES_FOLDER);
    }
}

void wifi_marauder_ep_read_ap_name(WifiMarauderApp* app, FuriString* out_name) {
    furi_string_reset(out_name);
    FileInfo fi;
    bool loaded = false;

    if(storage_common_stat(app->storage, EP_AP_SAVE_PATH, &fi) == FSE_OK && fi.size > 0) {
        File* file = storage_file_alloc(app->storage);
        if(storage_file_open(file, EP_AP_SAVE_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
            char buf[128];
            size_t total = fi.size < sizeof(buf) - 1 ? (size_t)fi.size : sizeof(buf) - 1;
            uint16_t read = storage_file_read(file, buf, (uint16_t)total);
            buf[read] = '\0';
            // Trim a trailing newline if the file was written with one.
            while(read > 0 && (buf[read - 1] == '\n' || buf[read - 1] == '\r')) {
                buf[--read] = '\0';
            }
            if(read > 0) {
                furi_string_set(out_name, buf);
                loaded = true;
            }
        }
        storage_file_close(file);
        storage_file_free(file);
    }

    if(!loaded) {
        furi_string_set(out_name, EP_AP_DEFAULT_NAME);
    }
}

bool wifi_marauder_ep_write_ap_name(WifiMarauderApp* app, const char* name) {
    if(name == NULL) return false;
    wifi_marauder_ep_create_folders(app);

    bool ok = false;
    File* file = storage_file_alloc(app->storage);
    if(storage_file_open(file, EP_AP_SAVE_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        size_t len = strlen(name);
        ok = (storage_file_write(file, name, len) == len);
    }
    storage_file_close(file);
    storage_file_free(file);
    return ok;
}

bool wifi_marauder_ep_set_html_from_path(WifiMarauderApp* app, const char* src_path) {
    if(src_path == NULL || src_path[0] == '\0') return false;
    wifi_marauder_ep_create_folders(app);

    storage_common_remove(app->storage, EP_INDEX_SAVE_PATH);
    return storage_common_copy(app->storage, src_path, EP_INDEX_SAVE_PATH) == FSE_OK;
}

bool wifi_marauder_ep_read_index_html(WifiMarauderApp* app, uint8_t** out_html, size_t* out_size) {
    *out_html = NULL;
    *out_size = 0;

    FileInfo fi;
    if(storage_common_stat(app->storage, EP_INDEX_SAVE_PATH, &fi) != FSE_OK || fi.size == 0) {
        return false;
    }

    bool ok = false;
    File* file = storage_file_alloc(app->storage);
    if(storage_file_open(file, EP_INDEX_SAVE_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        uint8_t* buf = malloc((size_t)fi.size + 1);
        uint8_t* buf_ptr = buf;
        size_t read = 0;
        while(read < fi.size) {
            size_t to_read = fi.size - read;
            if(to_read > UINT16_MAX) to_read = UINT16_MAX;
            uint16_t now_read = storage_file_read(file, buf_ptr, (uint16_t)to_read);
            if(now_read == 0) break;
            read += now_read;
            buf_ptr += now_read;
        }
        buf[read] = '\0';
        *out_html = buf;
        *out_size = read;
        ok = read > 0;
        if(!ok) {
            free(buf);
            *out_html = NULL;
        }
    }
    storage_file_close(file);
    storage_file_free(file);
    return ok;
}

uint32_t
    wifi_marauder_ep_profile_scan(Storage* storage, uint32_t want_index, FuriString* out_name) {
    uint32_t count = 0;
    File* dir = storage_file_alloc(storage);
    if(storage_dir_open(dir, EP_PROFILES_FOLDER)) {
        FileInfo info;
        char namebuf[128];
        while(storage_dir_read(dir, &info, namebuf, sizeof(namebuf))) {
            if(file_info_is_dir(&info)) {
                if(out_name && count == want_index) {
                    furi_string_set(out_name, namebuf);
                }
                count++;
            }
        }
    }
    storage_dir_close(dir);
    storage_file_free(dir);
    return count;
}

bool wifi_marauder_ep_activate_profile(WifiMarauderApp* app, const char* profile_name) {
    if(profile_name == NULL || profile_name[0] == '\0') return false;
    bool applied = false;
    FuriString* src = furi_string_alloc();

    // AP config: profiles/<name>/ap.config.txt -> active ap.config.txt
    furi_string_printf(src, "%s/%s/%s", EP_PROFILES_FOLDER, profile_name, EP_PROFILE_AP_FILE);
    if(storage_file_exists(app->storage, furi_string_get_cstr(src))) {
        storage_common_remove(app->storage, EP_AP_SAVE_PATH);
        if(storage_common_copy(app->storage, furi_string_get_cstr(src), EP_AP_SAVE_PATH) ==
           FSE_OK) {
            applied = true;
        }
    }

    // HTML: profiles/<name>/index.html -> active index.html
    furi_string_printf(src, "%s/%s/%s", EP_PROFILES_FOLDER, profile_name, EP_PROFILE_HTML_FILE);
    if(storage_file_exists(app->storage, furi_string_get_cstr(src))) {
        storage_common_remove(app->storage, EP_INDEX_SAVE_PATH);
        storage_common_copy(app->storage, furi_string_get_cstr(src), EP_INDEX_SAVE_PATH);
    }

    furi_string_free(src);
    return applied;
}

bool wifi_marauder_ep_save_current_as_profile(WifiMarauderApp* app, const char* profile_name) {
    if(profile_name == NULL || profile_name[0] == '\0') return false;
    wifi_marauder_ep_create_folders(app);

    bool saved = false;
    FuriString* dir = furi_string_alloc();
    FuriString* dst = furi_string_alloc();

    furi_string_printf(dir, "%s/%s", EP_PROFILES_FOLDER, profile_name);
    storage_simply_mkdir(app->storage, furi_string_get_cstr(dir));

    // active ap.config.txt -> profiles/<name>/ap.config.txt
    furi_string_printf(dst, "%s/%s", furi_string_get_cstr(dir), EP_PROFILE_AP_FILE);
    if(storage_file_exists(app->storage, EP_AP_SAVE_PATH)) {
        storage_common_remove(app->storage, furi_string_get_cstr(dst));
        if(storage_common_copy(app->storage, EP_AP_SAVE_PATH, furi_string_get_cstr(dst)) ==
           FSE_OK) {
            saved = true;
        }
    }

    // active index.html -> profiles/<name>/index.html
    furi_string_printf(dst, "%s/%s", furi_string_get_cstr(dir), EP_PROFILE_HTML_FILE);
    if(storage_file_exists(app->storage, EP_INDEX_SAVE_PATH)) {
        storage_common_remove(app->storage, furi_string_get_cstr(dst));
        storage_common_copy(app->storage, EP_INDEX_SAVE_PATH, furi_string_get_cstr(dst));
    }

    furi_string_free(dir);
    furi_string_free(dst);
    return saved;
}

void wifi_marauder_ep_push_config(WifiMarauderApp* app) {
    // 1) AP name -> "evilportal -c setap <name>"
    FuriString* ap_name = furi_string_alloc();
    wifi_marauder_ep_read_ap_name(app, ap_name);

    FuriString* cmd = furi_string_alloc();
    furi_string_printf(cmd, "evilportal -c setap %s\n", furi_string_get_cstr(ap_name));
    wifi_marauder_uart_tx(
        app->uart, (uint8_t*)furi_string_get_cstr(cmd), furi_string_size(cmd));
    furi_string_free(ap_name);
    furi_string_free(cmd);
    furi_delay_ms(300);

    // 2) HTML -> "evilportal -c sethtmlstr" then the HTML body
    uint8_t* html = NULL;
    size_t html_size = 0;
    if(wifi_marauder_ep_read_index_html(app, &html, &html_size)) {
        wifi_marauder_uart_tx(
            app->uart,
            (uint8_t*)("evilportal -c sethtmlstr\n"),
            strlen("evilportal -c sethtmlstr\n"));
        furi_delay_ms(300);
        wifi_marauder_uart_tx(app->uart, html, html_size);
        wifi_marauder_uart_tx(app->uart, (uint8_t*)("\n"), 1);
        free(html);
        furi_delay_ms(300);
    }
}
