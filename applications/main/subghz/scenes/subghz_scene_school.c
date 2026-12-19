// Receive-only lessons inspired by Baris Mert's Signal School.
// The radio and history remain owned by Sub-GHz. The UI uses an immutable snapshot.
#include "../subghz_i.h"
#include <gui/elements.h>
#include <lib/subghz/protocols/base.h>

typedef struct {
    SchoolReading reading;
    SchoolTrace trace;
    int changes;
    unsigned previous;
    uint8_t page;
    uint8_t cursor;
    bool demo;
    bool second;
} SchoolModel;

static void school_read(SubGhzHistory* history, uint16_t index, SchoolReading* reading) {
    *reading = (SchoolReading){0};
    const SubGhzProtocol* protocol = subghz_history_get_protocol(history, index);
    if(!protocol) return;
    strlcpy(reading->name, protocol->name, sizeof(reading->name));
    strlcpy(reading->preset, subghz_history_get_preset(history, index), sizeof(reading->preset));
    reading->hz = subghz_history_get_frequency(history, index);
    uint8_t type = subghz_history_get_type_protocol(history, index);
    reading->fixed = type == SubGhzProtocolTypeStatic;
    reading->dynamic = type == SubGhzProtocolTypeDynamic;
    FlipperFormat* raw = subghz_history_get_raw_data(history, index);
    if(!raw) return;
    if(flipper_format_rewind(raw)) flipper_format_read_uint32(raw, "Bit", &reading->bits, 1);
    if(reading->fixed && flipper_format_rewind(raw)) {
        reading->has_data =
            flipper_format_read_hex(raw, "Key", reading->data, sizeof(reading->data));
    }
    flipper_format_rewind(raw);
}

static void school_snapshot(SubGhz* app, SchoolModel* m) {
    furi_mutex_acquire(app->history_mutex, FuriWaitForever);
    uint16_t idx = app->idx_menu_chosen;
    if(idx < subghz_history_get_item(app->history)) {
        school_read(app->history, idx, &m->reading);
        m->trace = subghz_history_get_trace(app->history, idx);
        while(idx > 0) {
            --idx;
            if(subghz_history_get_frequency(app->history, idx) != m->reading.hz ||
               strcmp(subghz_history_get_preset(app->history, idx), m->reading.preset) ||
               subghz_history_get_protocol(app->history, idx) !=
                   subghz_history_get_protocol(app->history, app->idx_menu_chosen))
                continue;
            SchoolReading older;
            school_read(app->history, idx, &older);
            if(!school_compatible(&older, &m->reading)) continue;
            m->previous = idx + 1;
            m->changes = school_changes(&older, &m->reading);
            break;
        }
    }
    furi_mutex_release(app->history_mutex);
}

static void school_example(SchoolModel* m) {
    m->reading = (SchoolReading){
        .hz = 433920000,
        .bits = 24,
        .fixed = true,
        .has_data = true,
        .name = "Princeton",
        .preset = "AM650"};
    SchoolReading first = m->reading;
    first.data[7] = 1;
    m->reading.data[7] = m->second ? 2 : 1;
    m->previous = 1;
    m->changes = school_changes(&first, &m->reading);
    m->trace = (SchoolTrace){0};
    for(int bit = 7; bit >= 0; --bit) {
        bool one = m->reading.data[7] & (1u << bit);
        school_push(&m->trace, true, one ? 900 : 300);
        school_push(&m->trace, false, one ? 300 : 900);
    }
}

static void school_line(Canvas* c, int y, const char* text) {
    FuriString* line = furi_string_alloc_set(text);
    elements_string_fit_width(c, line, 126);
    canvas_draw_str(c, 1, y, furi_string_get_cstr(line));
    furi_string_free(line);
}

static void school_graph(Canvas* c, SchoolModel* m) {
    if(!m->trace.count) {
        school_line(c, 26, "No timing snapshot.");
        school_line(c, 40, "Last 4 readings only.");
        return;
    }
    uint32_t peak = 1;
    for(unsigned i = 0; i < m->trace.count; ++i) {
        uint32_t length = abs(school_pulse(&m->trace, i));
        if(length > peak) peak = length;
    }
    int x = 1;
    int prev = 0;
    for(unsigned i = 0; i < m->trace.count; ++i) {
        int32_t pulse = school_pulse(&m->trace, i);
        int y = pulse > 0 ? 17 : 29;
        int width = 2 + (uint64_t)abs(pulse) * 3 / peak;
        if(i) canvas_draw_line(c, x, prev, x, y);
        canvas_draw_line(c, x, y, x + width, y);
        if(i == m->cursor) canvas_draw_box(c, x, 32, width, 2);
        x += width;
        prev = y;
    }
    int32_t pulse = school_pulse(&m->trace, m->cursor);
    char label[42];
    snprintf(
        label,
        sizeof(label),
        "%u/%u  %s %lu us",
        m->cursor + 1,
        m->trace.count,
        pulse > 0 ? "High" : "Low",
        (unsigned long)abs(pulse));
    school_line(c, 46, label);
}

static void school_draw(Canvas* c, void* model) {
    SchoolModel* m = model;
    const SchoolReading* r = &m->reading;
    char line[64];
    const char* titles[] = {"Reading", "Explain", "Compare", "Pulses", "Learn"};
    canvas_set_font(c, FontSecondary);
    snprintf(
        line,
        sizeof(line),
        "%u/5  %s%s",
        m->page + 1,
        titles[m->page],
        m->demo ? (m->second ? "   Demo B" : "   Demo A") : "");
    school_line(c, 9, line);
    canvas_draw_line(c, 0, 12, 127, 12);
    if(m->page == 0) {
        school_line(c, 23, r->name[0] ? r->name : "Unknown protocol");
        snprintf(
            line,
            sizeof(line),
            "%lu.%03lu MHz  %s",
            (unsigned long)(r->hz / 1000000),
            (unsigned long)(r->hz % 1000000 / 1000),
            r->preset);
        school_line(c, 34, line);
        if(r->bits)
            snprintf(
                line,
                sizeof(line),
                "%lu bits   %s",
                (unsigned long)r->bits,
                r->fixed   ? "Fixed" :
                r->dynamic ? "Dynamic" :
                             "Other");
        else
            strlcpy(line, "Bit count unavailable", sizeof(line));
        school_line(c, 45, line);
    } else if(m->page == 1) {
        if(!strcmp(r->name, "Princeton") && r->bits == 24) {
            school_line(c, 23, "Common 24-bit layout");
            school_line(c, 34, "20 ID + 4 button bits.");
            school_line(c, 45, "Actual remotes vary.");
        } else if(r->dynamic) {
            school_line(c, 23, "Data can change on");
            school_line(c, 34, "each press. A repeat");
            school_line(c, 45, "may be one held press.");
        } else if(r->fixed) {
            school_line(c, 23, "A fixed button often");
            school_line(c, 34, "sends the same data");
            school_line(c, 45, "on separate presses.");
        } else {
            school_line(c, 23, "The preset describes");
            school_line(c, 34, "radio settings. It does");
            school_line(c, 45, "not identify a device.");
        }
    } else if(m->page == 2) {
        if(!m->previous) {
            school_line(c, 23, "No earlier match for");
            school_line(c, 34, "frequency, preset,");
            school_line(c, 45, "protocol and length.");
        } else {
            snprintf(line, sizeof(line), "Matched reading #%u", m->previous);
            school_line(c, 23, m->demo ? "Compared with demo A" : line);
            if(m->changes >= 0) {
                snprintf(
                    line,
                    sizeof(line),
                    "%d of %lu bits differ",
                    m->changes,
                    (unsigned long)(r->bits > 64 ? 64 : r->bits));
                school_line(c, 34, line);
                school_line(c, 45, r->bits > 64 ? "Partial data only" : "Shown data only");
            } else {
                school_line(c, 34, "Same radio settings");
                school_line(c, 45, "No fixed data to diff");
            }
        }
    } else if(m->page == 3) {
        school_graph(c, m);
    } else {
        school_line(c, 23, m->demo ? "OK swaps buttons A/B." : "Up/down picks a pulse.");
        school_line(c, 34, m->demo ? "Compare the changes." : "Widths are scaled.");
        school_line(c, 45, "Hold Left in Read info.");
    }
    elements_button_left(c, "Prev");
    if(m->demo) elements_button_center(c, "A/B");
    elements_button_right(c, "Next");
}

static bool school_input(InputEvent* event, void* context) {
    if(event->type != InputTypeShort && event->type != InputTypeRepeat) return false;
    SubGhz* app = context;
    if(event->key == InputKeyBack) return false;
    with_view_model(
        app->school_view,
        SchoolModel * m,
        {
            if(event->key == InputKeyLeft) m->page = (m->page + 4) % 5;
            if(event->key == InputKeyRight) m->page = (m->page + 1) % 5;
            if(event->key == InputKeyOk && m->demo && event->type == InputTypeShort) {
                m->second = !m->second;
                school_example(m);
            }
            if(m->page == 3 && m->trace.count) {
                if(event->key == InputKeyUp)
                    m->cursor = (m->cursor + m->trace.count - 1) % m->trace.count;
                if(event->key == InputKeyDown) m->cursor = (m->cursor + 1) % m->trace.count;
            }
        },
        true);
    return true;
}

void subghz_scene_school_on_enter(void* context) {
    SubGhz* app = context;
    app->school_view = view_alloc();
    View* view = app->school_view;
    view_allocate_model(view, ViewModelTypeLocking, sizeof(SchoolModel));
    view_set_context(view, app);
    view_set_draw_callback(view, school_draw);
    view_set_input_callback(view, school_input);
    with_view_model(
        view,
        SchoolModel * m,
        {
            *m = (SchoolModel){0};
            m->demo =
                !scene_manager_has_previous_scene(app->scene_manager, SubGhzSceneReceiverInfo);
            if(m->demo)
                school_example(m);
            else
                school_snapshot(app, m);
        },
        false);
    view_dispatcher_add_view(app->view_dispatcher, SubGhzViewIdSchool, view);
    view_dispatcher_switch_to_view(app->view_dispatcher, SubGhzViewIdSchool);
}

bool subghz_scene_school_on_event(void* context, SceneManagerEvent event) {
    UNUSED(context);
    UNUSED(event);
    return false;
}

void subghz_scene_school_on_exit(void* context) {
    SubGhz* app = context;
    // Removing the active view stops the dispatcher. Park it on a permanent view first.
    view_dispatcher_switch_to_view(app->view_dispatcher, SubGhzViewIdWidget);
    view_dispatcher_remove_view(app->view_dispatcher, SubGhzViewIdSchool);
    view_free(app->school_view);
    app->school_view = NULL;
}
