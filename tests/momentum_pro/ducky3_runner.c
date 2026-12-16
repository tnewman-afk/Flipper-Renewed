#define _POSIX_C_SOURCE 200809L
#include "ducky3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    char** lines;
    uint16_t count;
} Source;
static bool read_source(void* context, uint16_t line, char* buffer, size_t size) {
    Source* source = context;
    if(line >= source->count || strlen(source->lines[line]) >= size) return false;
    snprintf(buffer, size, "%s", source->lines[line]);
    return true;
}
static bool builtin(void* context, const char* name, uint16_t* value) {
    (void)context;
    if(!strcmp(name, "_CAPSLOCK_ON"))
        *value = 1;
    else if(!strcmp(name, "_NUMLOCK_ON") || !strcmp(name, "_SCROLLLOCK_ON"))
        *value = 0;
    else if(!strcmp(name, "_CURRENT_VID"))
        *value = 0x6d04;
    else
        return false;
    return true;
}
static uint32_t random_number(void* context) {
    (void)context;
    // Tests expect a fixed value; replays of a script on a host ask for real variety
    static bool seeded = false;
    if(!getenv("DUCKY3_RANDOM")) return 1337;
    if(!seeded) {
        srand((unsigned)time(NULL));
        seeded = true;
    }
    return (uint32_t)rand();
}
int main(int argc, char** argv) {
    Source source = {.lines = calloc(DUCKY3_MAX_LINES, sizeof(char*))};
    if(!source.lines) return 5;
    char* line = NULL;
    size_t size = 0;
    ssize_t length;
    while((length = getline(&line, &size, stdin)) >= 0) {
        if(source.count == DUCKY3_MAX_LINES) {
            fprintf(stderr, "too many lines\n");
            free(line);
            return 4;
        }
        if(length && line[length - 1] == '\n') line[--length] = 0;
        source.lines[source.count++] = strdup(line);
    }
    free(line);
    Ducky3Callbacks callbacks = {
        .read_line = read_source,
        .read_builtin = builtin,
        .random = random_number,
        .context = &source};
    Ducky3* vm = ducky3_alloc(callbacks, source.count);
    int status = 0;
    if(!vm)
        status = 5;
    else if(!ducky3_prepare(vm))
        status = 2;
    else {
        for(unsigned i = 0; i < 100000; i++) {
            Ducky3Status result = ducky3_step(vm);
            if(result == Ducky3Command)
                printf("%s\n", ducky3_command(vm));
            else if(result == Ducky3Error) {
                status = 2;
                break;
            } else if(result == Ducky3Done)
                break;
            if(i == 99999) status = 3;
        }
        if(argc > 1 && !strcmp(argv[1], "reset") && !status) {
            ducky3_reset(vm);
            for(unsigned i = 0; i < 100000; i++) {
                Ducky3Status result = ducky3_step(vm);
                if(result == Ducky3Command)
                    printf("%s\n", ducky3_command(vm));
                else if(result == Ducky3Error) {
                    status = 2;
                    break;
                } else if(result == Ducky3Done)
                    break;
                if(i == 99999) status = 3;
            }
        }
    }
    if(status == 2) fprintf(stderr, "Line %u: %s\n", ducky3_line(vm), ducky3_error(vm));
    ducky3_free(vm);
    for(uint16_t i = 0; i < source.count; i++)
        free(source.lines[i]);
    free(source.lines);
    return status;
}
