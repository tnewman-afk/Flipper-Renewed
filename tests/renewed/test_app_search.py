"""Exercise the real App Search dispatcher callbacks against a simulated SD directory."""
from host import exercise, section

src = "applications/system/app_search/app_search.c"
exercise(r"""
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include "applications/system/app_search/app_search_rank.h"

#define RECENTS_MAX 200
#define EXT_PATH(p) "/ext/" p
#define FAP_MANIFEST_MAX_ICON_SIZE 32
typedef int TextBox, InputType;
enum {InputTypeShort, InputTypeLong};
typedef int ViewDispatcher, TextInput, Submenu, Storage, DirWalk, Loader, FileInfo, DirWalkResult;
typedef char FuriString;
enum {DirWalkOK, DirWalkLast, LoaderDeferredLaunchFlagGui};
#define furi_string_get_cstr(s) (s)
#define furi_string_printf sprintf
#define furi_string_cat_printf(s,...) sprintf((s)+strlen(s),__VA_ARGS__)
#define furi_string_set strcpy
#define furi_record_open(x) NULL
#define furi_record_close(x) ((void)0)
#define view_dispatcher_stop(x) ((void)0)
#define view_dispatcher_switch_to_view(d,v) ((void)0)
#define file_info_is_dir(i) (*(i))
#define dir_walk_close(w) ((void)0)
#define recents_add(path) ((void)0)
#define text_box_reset(t) ((void)0)
#define text_box_set_text(t,s) ((void)0)
#define submenu_add_item_ex submenu_add_item
#define submenu_reset(m) ((void)0)
#define submenu_set_header(m,h) strcpy(header,h)
#define submenu_add_item(m,l,i,fn,a) strcpy(labels[i],l)
static char labels[21][160],header[100],launched[100];
static int cursor;
static bool card=true,exists=true,renamed=false;
#define dir_walk_open(w,p) (cursor=0,card)
#define storage_file_exists(s,t) (exists)
static const struct { const char *name, *path; }
    FLIPPER_APPS[]={{"Internal",NULL}},
    FLIPPER_SETTINGS_APPS[]={{"Clock","/ext/apps/assets/clock.fap"}},
    FLIPPER_EXTERNAL_APPS[]={{"Sub-GHz","/ext/apps/Radio/sub.fap"}};
enum {FLIPPER_APPS_COUNT=1, FLIPPER_SETTINGS_APPS_COUNT=1, FLIPPER_EXTERNAL_APPS_COUNT=1};

static void loader_enqueue_launch(Loader* l,const char* target,void* arg,int flags){
    (void)l; (void)arg; (void)flags; strcpy(launched,target);
}
static int dir_walk_read(DirWalk* w,char* path,int* info){
    (void)w; *info=0;
    if(cursor==301) return DirWalkLast;
    if(cursor==300) strcpy(path,"/ext/apps/assets/app_search.fap");
    else if(cursor==0) strcpy(path,FLIPPER_EXTERNAL_APPS[0].path);
    else if(cursor==1) strcpy(path,FLIPPER_SETTINGS_APPS[0].path);
    else if(cursor==299 && renamed) strcpy(path,"/ext/apps/New/changed.FAP");
    else sprintf(path,"/ext/apps/Tools/%03d.fap",cursor);
    cursor++;
    return DirWalkOK;
}
static bool flipper_application_load_name_and_icon(char* path,Storage* s,uint8_t** i,char* name){
    (void)path; (void)s; (void)i;
    if(cursor>=299) strcpy(name,"Test Meter");
    else sprintf(name,"Test %03d",cursor);
    return true;
}
""" + section(src, "typedef enum", "int32_t app_search_main") + r"""
static void run(AppSearch* app,const char* query){
    strcpy(app->query,query); search_submit(app);
    while(app->view==SearchProgress) search_tick(app);
}
int main(void){
    assert(search_score("subghz","Sub-GHz")==400);
    assert(search_score(" .-_","A")==0);
    assert(search_score("Ghz","Sub-GHz")==200);
    assert(search_score("gb","Sub-GHz")==0);
    assert(search_score("sgh","Sub-GHz")>0);
    assert(search_score("sgh","Sub-GHz")<search_score("ghz","Sub-GHz"));
    char path[120], name[160];
    AppSearch app={.path=path,.name=name};
    search_recent("/ext/apps/Tools/299.fap",999,&app);
    run(&app,"test");
    assert(app.scanned==300 && app.results.total==298 && app.results.count==20);
    assert(!strcmp(labels[0],"Test Meter") || strstr(labels[0],"Test Meter ("));
    assert(!strcmp(app.results.hits[0].target,"/ext/apps/Tools/299.fap"));
    search_back(&app);
    run(&app,"Meter");
    assert(app.results.count==2 && strcmp(labels[0],labels[1]));
    search_result(&app,InputTypeLong,0);
    assert(app.view==SearchDetails && strstr(name,"/ext/apps/Tools/299.fap") && !*launched);
    search_back(&app); assert(app.view==SearchList && app.results.count==2);
    exists=false; search_result(&app,InputTypeShort,0);
    assert(!*launched && strstr(header,"missing"));
    search_back(&app); renamed=exists=true;
    run(&app,"Meter");
    assert(!app.results.hits[0].popularity && !app.results.hits[1].popularity);
    search_result(&app,InputTypeShort,0);
    assert(!strcmp(launched,"/ext/apps/New/changed.FAP"));
    search_back(&app);
    run(&app,"sub ghz"); assert(app.results.count==1 && !strcmp(labels[0],"Sub-GHz"));
    search_back(&app);
    run(&app,"clock"); assert(app.results.count==1 && !strcmp(labels[0],"Clock"));
    search_back(&app);
    search_submit(&app); search_tick(&app); assert(app.view==SearchProgress && cursor==8);
    search_back(&app); assert(app.view==SearchKeyboard && !app.results.count);
    card=false;
    run(&app,"Internal"); assert(strstr(header,"SD") && app.results.count==1);
    search_select(&app,0); assert(!strcmp(launched,"Internal"));
    search_back(&app); assert(!search_back(&app));
    run(&app,"test"); assert(!app.results.count && strstr(header,"SD"));
    search_clear(&app.results);
}
""")
print("App Search passed with 300 apps, duplicate names, renames, cancellation and no card.")
