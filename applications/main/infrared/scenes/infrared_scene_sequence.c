#include "../infrared_app_i.h"
#include "../infrared_sequence.h"
#include <toolbox/path.h>
#include <dolphin/dolphin.h>

typedef enum {
    SequenceHome,
    SequenceRecord,
    SequenceOptions,
    SequenceName,
    SequencePreview,
    SequenceSteps,
    SequencePlay,
    SequenceDiscard,
} SequencePage;

typedef enum {
    SeqNew,
    SeqSaved,
    SeqResume,
    SeqSave,
    SeqSwitch,
    SeqUndo,
    SeqDiscard,
    SeqButton = 1000,
} SequenceAction;

typedef struct InfraredSequenceScene {
    InfraredSequence data;
    SequencePage page;
    bool from_file;
    uint32_t last_tick;
    uint32_t selected;
    size_t playing;
    char title[24];
} InfraredSequenceScene;

static void sequence_select(void* context, uint32_t index) {
    InfraredApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

static void sequence_dialog(DialogExResult result, void* context) {
    sequence_select(context, result);
}

static void sequence_item(InfraredApp* app, const char* label, uint32_t index) {
    submenu_add_item(app->submenu, label, index, sequence_select, app);
}

static void sequence_home(InfraredApp* app) {
    InfraredSequenceScene* state = app->sequence;
    infrared_sequence_clear(&state->data);
    infrared_remote_reset(app->remote);
    state->page = SequenceHome;
    state->from_file = false;
    state->selected = 0;
    submenu_reset(app->submenu);
    submenu_set_header(app->submenu, "IR sequences");
    sequence_item(app, "Create sequence", SeqNew);
    sequence_item(app, "Saved sequences", SeqSaved);
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewSubmenu);
}

static bool sequence_pick(InfraredApp* app, const char* extension) {
    DialogsFileBrowserOptions options;
    dialog_file_browser_set_basic_options(&options, extension, &I_ir_10px);
    options.base_path = INFRARED_APP_FOLDER;
    furi_string_set_str(app->file_path, INFRARED_APP_FOLDER);
    return dialog_file_browser_show(app->dialogs, app->file_path, app->file_path, &options);
}

static void sequence_record_header(InfraredApp* app) {
    infrared_text_store_set(
        app,
        1,
        "REC %02u  %.13s",
        (unsigned)app->sequence->data.count,
        infrared_remote_get_name(app->remote));
    submenu_set_header(app->submenu, app->text_store[1]);
}

static void sequence_record(InfraredApp* app) {
    InfraredSequenceScene* state = app->sequence;
    state->page = SequenceRecord;
    state->last_tick = furi_get_tick();
    submenu_reset(app->submenu);
    sequence_record_header(app);
    sequence_item(app, "Stop / Options", SeqSave);
    for(size_t i = 0; i < infrared_remote_get_signal_count(app->remote); ++i)
        sequence_item(app, infrared_remote_get_signal_name(app->remote, i), SeqButton + i);
    submenu_set_selected_item(app->submenu, SeqButton + state->selected);
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewSubmenu);
}

static void sequence_pick_remote(InfraredApp* app) {
    if(!sequence_pick(app, INFRARED_APP_EXTENSION)) return;
    // Keep the previous remote usable if the next file is unreadable.
    InfraredRemote* remote = infrared_remote_alloc();
    if(INFRARED_ERROR_PRESENT(
           infrared_remote_load(remote, furi_string_get_cstr(app->file_path))) ||
       !infrared_remote_get_signal_count(remote)) {
        infrared_remote_free(remote);
        infrared_show_error_message(app, "Choose a remote\nwith buttons");
        return;
    }
    infrared_remote_free(app->remote);
    app->remote = remote;
    app->sequence->selected = 0;
    sequence_record(app);
}

static void sequence_options(InfraredApp* app) {
    InfraredSequenceScene* state = app->sequence;
    state->page = SequenceOptions;
    submenu_reset(app->submenu);
    infrared_text_store_set(app, 1, "Paused / %u steps", (unsigned)state->data.count);
    submenu_set_header(app->submenu, app->text_store[1]);
    if(state->data.count) sequence_item(app, "Stop and save", SeqSave);
    if(state->data.count < IR_SEQUENCE_MAX_STEPS) {
        sequence_item(app, "Keep recording", SeqResume);
        sequence_item(app, "Change remote", SeqSwitch);
    }
    if(state->data.count) sequence_item(app, "Undo last step", SeqUndo);
    sequence_item(app, "Discard", SeqDiscard);
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewSubmenu);
}

static void sequence_capture(InfraredApp* app, size_t index) {
    InfraredSequenceScene* state = app->sequence;
    if(index >= infrared_remote_get_signal_count(app->remote)) return;
    const uint32_t now = furi_get_tick();
    const uint32_t elapsed = (now - state->last_tick) * 1000ULL / furi_kernel_get_tick_frequency();
    const InfraredErrorCode error =
        infrared_remote_load_signal(app->remote, app->current_signal, index);
    if(INFRARED_ERROR_PRESENT(error) || !infrared_sequence_add(
                                            &state->data,
                                            app->current_signal,
                                            infrared_remote_get_signal_name(app->remote, index),
                                            elapsed)) {
        infrared_show_error_message(
            app, "Cannot add step.\nCheck signal or\nsave a shorter list.");
        sequence_options(app);
        return;
    }
    state->selected = index;
    state->last_tick = now;
    sequence_record_header(app);
    infrared_tx_send_once(app);
    if(state->data.count == IR_SEQUENCE_MAX_STEPS) sequence_options(app);
}

static void sequence_name(InfraredApp* app) {
    app->sequence->page = SequenceName;
    FuriString* free_name = furi_string_alloc();
    storage_get_next_filename(
        app->storage,
        INFRARED_APP_FOLDER,
        "Sequence",
        INFRARED_SEQUENCE_EXTENSION,
        free_name,
        INFRARED_MAX_REMOTE_NAME_LENGTH);
    infrared_text_store_set(app, 0, "%s", furi_string_get_cstr(free_name));
    furi_string_free(free_name);
    text_input_reset(app->text_input);
    text_input_set_header_text(app->text_input, "Name the sequence");
    text_input_set_result_callback(
        app->text_input,
        infrared_text_input_callback,
        app,
        app->text_store[0],
        INFRARED_MAX_REMOTE_NAME_LENGTH,
        true);
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewTextInput);
}

static void sequence_prompt(InfraredApp* app, const char* header, bool discard) {
    InfraredSequenceScene* state = app->sequence;
    state->page = discard ? SequenceDiscard : SequencePreview;
    if(discard)
        infrared_text_store_set(app, 1, "Discard %u steps?", (unsigned)state->data.count);
    else
        infrared_text_store_set(
            app, 1, "%.19s\n%u steps", state->title, (unsigned)state->data.count);
    DialogEx* dialog = app->dialog_ex;
    dialog_ex_reset(dialog);
    dialog_ex_set_header(dialog, header, 64, 3, AlignCenter, AlignTop);
    dialog_ex_set_text(dialog, app->text_store[1], 64, 18, AlignCenter, AlignTop);
    dialog_ex_set_center_button_text(dialog, discard ? "Keep" : "Run");
    dialog_ex_set_right_button_text(dialog, discard ? "Drop" : "Steps");
    dialog_ex_set_result_callback(dialog, sequence_dialog);
    dialog_ex_set_context(dialog, app);
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewDialogEx);
}

static void sequence_save(InfraredApp* app) {
    const char* name = app->text_store[0];
    if(!*name || name[0] == '.' || name[strcspn(name, "/\\:*?\"<>|")]) {
        infrared_show_error_message(app, "Invalid file name");
        return;
    }
    furi_string_printf(
        app->file_path, "%s/%s%s", INFRARED_APP_FOLDER, name, INFRARED_SEQUENCE_EXTENSION);
    if(!infrared_sequence_save(
           &app->sequence->data, app->storage, furi_string_get_cstr(app->file_path))) {
        infrared_show_error_message(app, "Cannot save.\nTry a new name\nor check SD card.");
        return;
    }
    dolphin_deed(DolphinDeedIrSave);
    strlcpy(app->sequence->title, name, sizeof(app->sequence->title));
    text_input_reset(app->text_input);
    sequence_prompt(app, "Sequence saved", false);
}

static void sequence_open(InfraredApp* app) {
    const char* path = furi_string_get_cstr(app->file_path);
    if(!infrared_sequence_load(&app->sequence->data, app->storage, path)) {
        infrared_show_error_message(app, "Invalid or incomplete\nIR sequence");
        sequence_home(app);
        return;
    }
    FuriString* name = furi_string_alloc();
    path_extract_filename(app->file_path, name, true);
    strlcpy(app->sequence->title, furi_string_get_cstr(name), sizeof(app->sequence->title));
    furi_string_free(name);
    sequence_prompt(app, "IR sequence", false);
}

static void sequence_steps(InfraredApp* app) {
    app->sequence->page = SequenceSteps;
    submenu_reset(app->submenu);
    submenu_set_header(app->submenu, "Wait / Button");
    for(size_t i = 0; i < app->sequence->data.count; ++i) {
        const InfraredSequenceStep* step = &app->sequence->data.steps[i];
        infrared_text_store_set(app, 0, "%lums  %s", step->delay_ms, step->name);
        submenu_add_item(app->submenu, app->text_store[0], i, NULL, NULL);
    }
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewSubmenu);
}

// One transmission per tick at most. Waiting between steps never blocks Back.
static void sequence_tick(InfraredApp* app) {
    InfraredSequenceScene* state = app->sequence;
    if(state->playing == state->data.count) {
        sequence_prompt(app, "Sequence done", false);
        return;
    }
    const InfraredSequenceStep* step = &state->data.steps[state->playing];
    uint32_t now = furi_get_tick();
    if(now - state->last_tick < furi_ms_to_ticks(step->delay_ms)) return;
    state->last_tick = now;
    ++state->playing;
    infrared_text_store_set(
        app, 0, "Sending %u / %u", (unsigned)state->playing, (unsigned)state->data.count);
    infrared_text_store_set(app, 1, "%.19s\nBack to stop", step->name);
    popup_set_header(app->popup, app->text_store[0], 64, 7, AlignCenter, AlignTop);
    popup_set_text(app->popup, app->text_store[1], 64, 27, AlignCenter, AlignTop);
    infrared_signal_set_signal(app->current_signal, step->signal);
    infrared_tx_send_once(app);
}

void infrared_scene_sequence_on_enter(void* context) {
    InfraredApp* app = context;
    app->sequence = calloc(1, sizeof(InfraredSequenceScene));
    if(furi_string_end_withi(app->file_path, INFRARED_SEQUENCE_EXTENSION)) {
        app->sequence->from_file = true;
        sequence_open(app);
    } else {
        sequence_home(app);
    }
}

bool infrared_scene_sequence_on_event(void* context, SceneManagerEvent event) {
    InfraredApp* app = context;
    InfraredSequenceScene* state = app->sequence;
    if(event.type == SceneManagerEventTypeTick) {
        if(state->page == SequencePlay) sequence_tick(app);
        return true;
    }
    if(event.type == SceneManagerEventTypeBack) {
        switch(state->page) {
        case SequenceHome:
            return false;
        case SequenceRecord:
            if(state->data.count)
                sequence_options(app);
            else
                sequence_home(app);
            break;
        case SequenceOptions:
            sequence_record(app);
            break;
        case SequenceName:
        case SequenceDiscard:
            sequence_options(app);
            break;
        case SequenceSteps:
            sequence_prompt(app, "IR sequence", false);
            break;
        case SequencePlay:
            sequence_prompt(app, "Stopped", false);
            break;
        case SequencePreview:
            if(state->from_file) return false;
            sequence_home(app);
            break;
        }
        return true;
    }
    if(event.type != SceneManagerEventTypeCustom) return false;
    const uint32_t action = event.event;
    switch(state->page) {
    case SequenceHome:
        if(action == SeqNew)
            sequence_pick_remote(app);
        else if(action == SeqSaved && sequence_pick(app, INFRARED_SEQUENCE_EXTENSION))
            sequence_open(app);
        break;
    case SequenceRecord:
        if(action == SeqSave)
            sequence_options(app);
        else if(action >= SeqButton)
            sequence_capture(app, action - SeqButton);
        break;
    case SequenceOptions:
        if(action == SeqSave && state->data.count)
            sequence_name(app);
        else if(action == SeqResume)
            sequence_record(app);
        else if(action == SeqSwitch)
            sequence_pick_remote(app);
        else if(action == SeqDiscard)
            sequence_prompt(app, "Unsaved sequence", true);
        else if(action == SeqUndo) {
            infrared_sequence_undo(&state->data);
            sequence_options(app);
        }
        break;
    case SequenceName:
        if(action == InfraredCustomEventTypeTextEditDone) sequence_save(app);
        break;
    case SequenceDiscard:
        if(action == DialogExResultRight)
            sequence_home(app);
        else
            sequence_options(app);
        break;
    case SequencePreview:
        if(action == DialogExResultCenter) {
            state->playing = 0;
            state->page = SequencePlay;
            popup_reset(app->popup);
            view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewPopup);
            sequence_tick(app);
        } else if(action == DialogExResultRight)
            sequence_steps(app);
        break;
    default:
        break;
    }
    return true;
}

void infrared_scene_sequence_on_exit(void* context) {
    InfraredApp* app = context;
    submenu_reset(app->submenu);
    dialog_ex_reset(app->dialog_ex);
    popup_reset(app->popup);
    text_input_reset(app->text_input);
    infrared_remote_reset(app->remote);
    infrared_sequence_clear(&app->sequence->data);
    free(app->sequence);
    app->sequence = NULL;
}
