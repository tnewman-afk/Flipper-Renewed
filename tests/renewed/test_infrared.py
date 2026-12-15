"""Run the sequence code with a small in-memory file and exercise real library matches."""
from host import ROOT, exercise
import json
import re

src = ROOT / "applications/main/infrared"


def body(name):
    return "\n".join(line for line in (src / name).read_text().splitlines()
                     if not line.startswith("#include") and not line.startswith("#pragma once")) + "\n"


# The first TV group shares its protocol and address with conflicting groups later in the file.
library = (src / "resources/infrared/assets/tv.ir").read_text()
records = re.findall(r"(?m)^name: (.+)\ntype: parsed\nprotocol: (.+)\naddress: (.+)\ncommand: (.+)", library)
_, proto, addr, learned = records[0]
def number(hex_data):
    return int.from_bytes(bytes.fromhex(hex_data), "little")


examples = []
for name, protocol, address, command in records:
    if (protocol, address) == (proto, addr):
        examples.append(f"infrared_match_add(&m, {json.dumps(name)}, {number(command)}U, {number(learned)}U);")
    elif examples and not examples[-1].startswith("smart_finish_group"):
        examples.append('smart_finish_group(&smart, &m, "tv.ir");')
examples.append('smart_finish_group(&smart, &m, "tv.ir");')
finish = body("scenes/infrared_scene_smart_learn.c").split("} InfraredSmartLearn;", 1)[1]
finish = finish.split("static void smart_scan_file", 1)[0]
scene = body("scenes/infrared_scene_sequence.c")


def part(start, end):
    return scene[scene.index(start):scene.index(end, scene.index(start))]


# Drive the actual recorder, replay timer and Back handler with a fake remote and clock.
controls = part("typedef enum {", "static void sequence_select") + r"""
typedef struct { InfraredSequenceScene* sequence; InfraredSignal* current_signal; } InfraredApp;
typedef struct { int type; uint32_t event; } SceneManagerEvent;
typedef int InfraredErrorCode;
enum { SceneManagerEventTypeCustom, SceneManagerEventTypeBack, SceneManagerEventTypeTick,
       DialogExResultCenter, DialogExResultRight, InfraredCustomEventTypeTextEditDone };
static uint32_t clock_tick, sent;
static int last;
#define furi_get_tick() clock_tick
#define furi_ms_to_ticks(t) (t)
#define furi_kernel_get_tick_frequency() 1000U
#define sequence_record_header(app) ((void)0)
#define sequence_pick_remote(app) ((app)->sequence->page=SequenceRecord)
#define sequence_record(app) sequence_pick_remote(app)
#define sequence_options(app) ((app)->sequence->page=SequenceOptions)
#define sequence_home(app) ((app)->sequence->page=SequenceHome)
#define sequence_name(app) ((app)->sequence->page=SequenceName)
#define sequence_save(app) ((app)->sequence->page=SequencePreview)
#define sequence_prompt(app,text,drop) ((app)->sequence->page=(drop)?SequenceDiscard:SequencePreview)
#define sequence_steps(app) ((app)->sequence->page=SequenceSteps)
#define sequence_pick(app,ext) true
#define sequence_open(app) ((app)->sequence->page=SequencePreview)
#define infrared_text_store_set(...) ((void)0)
#define popup_set_header(...) ((void)0)
#define popup_set_text(...) ((void)0)
#define popup_reset(...) ((void)0)
#define view_dispatcher_switch_to_view(...) ((void)0)
#define infrared_remote_get_signal_count(remote) 2U
#define infrared_remote_load_signal(remote,signal,index) ((signal)->command=(int)(40+(index)),0)
#define infrared_remote_get_signal_name(remote,index) ((index)?"Input":"Power")
#define infrared_show_error_message(...) assert(false)
static void infrared_tx_send_once(InfraredApp* app) {
    sent++;
    last = app->current_signal->command;
}
""" + part("static void sequence_capture", "static void sequence_name") + part(
    "static void sequence_tick", "void infrared_scene_sequence_on_enter") + part(
    "bool infrared_scene_sequence_on_event", "void infrared_scene_sequence_on_exit") + r"""
static void verify_controls(void) {
    InfraredSequenceScene state = {0};
    InfraredSignal signal = {0};
    InfraredApp app = {&state, &signal};
    const SceneManagerEvent back = {SceneManagerEventTypeBack,0};
    const SceneManagerEvent tick = {SceneManagerEventTypeTick,0};
    #define press(a) assert(infrared_scene_sequence_on_event(&app, (SceneManagerEvent){SceneManagerEventTypeCustom,a}))
    press(SeqNew);
    assert(state.page == SequenceRecord && !sent);
    press(SeqButton);
    clock_tick = 500;
    press(SeqButton + 1);
    assert(sent == 2 && last == 41 && state.data.count == 2 && state.data.steps[1].delay_ms == 500);
    assert(infrared_scene_sequence_on_event(&app, back) && state.page == SequenceOptions);
    press(SeqUndo);
    press(SeqSwitch);
    clock_tick = 800;
    press(SeqButton + 1);
    press(SeqSave);
    assert(state.page == SequenceOptions && state.data.count == 2);
    press(SeqSave);
    assert(state.page == SequenceName);
    press(InfraredCustomEventTypeTextEditDone);
    assert(state.page == SequencePreview && sent == 3);
    press(DialogExResultRight);
    assert(infrared_scene_sequence_on_event(&app, back) && state.page == SequencePreview && sent == 3);
    clock_tick = UINT32_MAX - 50;
    press(DialogExResultCenter);
    assert(state.page == SequencePlay && sent == 4 && last == 40);
    clock_tick += 299;
    assert(infrared_scene_sequence_on_event(&app, tick) && sent == 4);
    clock_tick++;
    assert(infrared_scene_sequence_on_event(&app, tick) && sent == 5 && last == 41);
    assert(infrared_scene_sequence_on_event(&app, tick) && state.page == SequencePreview);
    press(DialogExResultCenter);
    assert(sent == 6);
    assert(infrared_scene_sequence_on_event(&app, back) && state.page == SequencePreview);
    clock_tick += 20000;
    assert(infrared_scene_sequence_on_event(&app, tick) && sent == 6);
    state.from_file = true;
    assert(!infrared_scene_sequence_on_event(&app, back));
    infrared_sequence_clear(&state.data);
    puts("IR recorder, preview, playback across tick wrap and stop passed");
}
"""
exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "applications/main/infrared/infrared_match.h"

typedef struct { size_t timings_size; uint32_t timings[2]; } InfraredRawSignal;
typedef struct { InfraredRawSignal raw; int command; } InfraredSignal;
typedef int Storage;
typedef char FuriString;
typedef struct {
    bool exists, fail;
    unsigned count, read, written;
    struct { uint32_t delay; char name[24]; InfraredSignal signal; } entry[32];
} FlipperFormat;
static FlipperFormat disk;
#define INFRARED_ERROR_PRESENT(x) ((x) != 0)
#define strlcpy(d,s,n) snprintf(d,n,"%s",s)
#define infrared_signal_alloc() calloc(1,sizeof(InfraredSignal))
#define infrared_signal_free(s) free(s)
#define infrared_signal_set_signal(to,from) (*(to) = *(from))
#define infrared_signal_is_raw(s) ((s)->raw.timings_size > 0)
#define infrared_signal_get_raw_signal(s) (&(s)->raw)
#define infrared_signal_is_valid(s) ((s)->command >= 0)
#define flipper_format_file_alloc(storage) ((void)(storage), &disk)
#define flipper_format_free(f) ((void)(f))
#define flipper_format_file_open_existing(f,path) ((void)(path),(f)->read=0,(f)->exists)
#define flipper_format_file_open_new(f,path) ((void)(path),!(f)->exists && ((f)->exists=true))
#define flipper_format_file_close(f) (!(f)->fail)
#define storage_common_remove(storage,path) (disk.exists=false)
#define flipper_format_write_header_cstr(f,s,v) true
#define flipper_format_read_header(f,s,v) (strcpy(s,"IR sequence"), *(v)=1,true)
#define flipper_format_set_strict_mode(f,v) assert(v)
#define furi_string_alloc() calloc(40,1)
#define furi_string_free(s) free(s)
#define furi_string_get_cstr(s) (s)
#define furi_string_equal_str(s,t) (!strcmp(s,t))
static bool flipper_format_write_uint32(FlipperFormat* f, const char* key, const uint32_t* n, int len) {
    assert(len==1);
    if(!strcmp(key,"Steps")) f->count=*n;
    else f->entry[f->written].delay=*n;
    return true;
}
static bool flipper_format_read_uint32(FlipperFormat* f, const char* key, uint32_t* n, int len) {
    assert(len==1);
    if(!strcmp(key,"Steps")) *n=f->count;
    else if(f->read >= f->written) return false;
    else *n=f->entry[f->read].delay;
    return true;
}
static int infrared_signal_save(const InfraredSignal* signal, FlipperFormat* f, const char* name) {
    strcpy(f->entry[f->written].name,name);
    f->entry[f->written++].signal=*signal;
    return 0;
}
static int infrared_signal_read(InfraredSignal* signal, FlipperFormat* f, char* name) {
    strcpy(name,f->entry[f->read].name);
    *signal=f->entry[f->read++].signal;
    return 0;
}
""" + body("infrared_sequence.h") + body("infrared_sequence.c") + r"""
typedef struct { InfraredMatch result; char source[24]; } InfraredSmartLearn;
""" + finish + controls + r"""
int main(void) {
    verify_controls();
    InfraredSequence seq={0};
    InfraredSignal key={.command=7}, raw={.raw={2,{1000,2000}}};
    assert(!infrared_sequence_save(&seq,NULL,"test"));
    assert(infrared_sequence_add(&seq,&key,"Power",999));
    key.command=8;
    assert(infrared_sequence_add(&seq,&key,"Input",1));
    assert(infrared_sequence_add(&seq,&raw,"RAW",11000));
    assert(seq.timings==2);
    infrared_sequence_undo(&seq);
    assert(seq.timings==0 && seq.count==2);
    assert(infrared_sequence_add(&seq,&raw,"RAW",11000));
    disk.fail=true;
    assert(!infrared_sequence_save(&seq,NULL,"test") && !disk.exists);
    disk=(FlipperFormat){0};
    assert(infrared_sequence_save(&seq,NULL,"test"));
    assert(!infrared_sequence_save(&seq,NULL,"test") && disk.exists);
    assert(infrared_sequence_load(&seq,NULL,"test") && seq.count==3);
    assert(seq.steps[0].signal->command==7 && seq.steps[0].delay_ms==0);
    assert(seq.steps[1].signal->command==8 && seq.steps[1].delay_ms==100);
    assert(seq.steps[2].delay_ms==10000 && !strcmp(seq.steps[2].name,"RAW"));
    assert(seq.steps[2].signal->raw.timings[1]==2000);
    disk.count=4;
    assert(!infrared_sequence_load(&seq,NULL,"test") && !seq.count);
    disk.count=33;
    assert(!infrared_sequence_load(&seq,NULL,"test"));
    disk.count=3;
    disk.entry[2].delay=UINT32_MAX;
    assert(!infrared_sequence_load(&seq,NULL,"test") && !seq.count);
    raw.raw.timings[1]=UINT32_MAX;
    assert(!infrared_sequence_add(&seq,&raw,"RAW",0));
    raw.raw.timings_size=2049;
    assert(!infrared_sequence_add(&seq,&raw,"RAW",0));
    for(size_t i=0; i<IR_SEQUENCE_MAX_STEPS; ++i)
        assert(infrared_sequence_add(&seq,&key,"Power",250));
    assert(!infrared_sequence_add(&seq,&key,"Overflow",0));
    infrared_sequence_clear(&seq);

    InfraredMatch m={0};
    infrared_match_add(&m,"Power",10,3);
    infrared_match_finish(&m);
    assert(m.count==0);
    m=(InfraredMatch){0};
    infrared_match_add(&m,"Power",3,3);
    infrared_match_add(&m,"Power",4,3);
    infrared_match_add(&m,"Input",10,3);
    infrared_match_add(&m,"Input",11,3);
    infrared_match_add(&m,"Mute",12,3);
    infrared_match_add(&m,"Mute",12,3);
    infrared_match_finish(&m);
    assert(m.count==2 && m.buttons[0].command==3 && m.buttons[1].command==12);
    m=(InfraredMatch){0};
    InfraredSmartLearn smart={0};
""" + "\n".join(examples) + r"""
    m=smart.result;
    assert(m.count==6 && !strcmp(smart.source,"tv.ir"));
    assert(!strcmp(m.buttons[1].name,"Vol_up") && m.buttons[1].command==0x12);
    printf("IR steps, undo, timing, round trip, storage failures and Smart Learn passed. First TV match: %u buttons\n",(unsigned)m.count);
    return 0;
}
""", "applications/main/infrared/infrared_match.c")
