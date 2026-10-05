#include "ducky3.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define MAX_SYMBOLS     48
#define MAX_CONSTANTS   16
#define MAX_FUNCTIONS   16
#define MAX_TOKENS      64
#define MAX_BLOCK_DEPTH 32
#define NAME_SIZE       32
#define CONSTANT_SIZE   128
#define NO_LINE         UINT16_MAX

typedef enum {
    LineCommand,
    LineSkip,
    LineIf,
    LineElseIf,
    LineElse,
    LineEndIf,
    LineWhile,
    LineEndWhile,
    LineFunction,
    LineEndFunction,
    LineReturn,
    LineAssign,
    LineString,
    LineStringLn,
    LineExtension,
    LineEndExtension,
} LineKind;
typedef struct {
    uint16_t target, end;
    LineKind kind;
} LineInfo;
typedef struct {
    char name[NAME_SIZE];
    uint16_t value;
    bool defined;
} Symbol;
typedef struct {
    char name[NAME_SIZE], value[CONSTANT_SIZE];
} Constant;
typedef struct {
    char name[NAME_SIZE];
    uint16_t start, end;
} Function;
typedef enum {
    OpValue,
    OpVariable,
    OpCall,
    OpNegate,
    OpNot,
    OpInvert,
    OpAdd,
    OpSubtract,
    OpMultiply,
    OpDivide,
    OpModulo,
    OpPower,
    OpEqual,
    OpNotEqual,
    OpLess,
    OpLessEqual,
    OpGreater,
    OpGreaterEqual,
    OpAnd,
    OpOr,
    OpBitAnd,
    OpBitOr,
    OpShiftLeft,
    OpShiftRight,
    OpGuardAnd,
    OpGuardOr,
} Operator;
typedef struct {
    Operator op;
    uint16_t value;
} Token;
typedef enum {
    ActionAssign,
    ActionIf,
    ActionWhile,
    ActionReturn,
    ActionDelay
} Action;
typedef struct {
    Token tokens[MAX_TOKENS];
    uint16_t values[MAX_TOKENS];
    uint8_t count, position, size;
    uint8_t symbol;
    Action action;
    bool active;
} Evaluation;
typedef struct {
    Evaluation eval;
    uint16_t return_pc, end;
    bool return_value;
} Frame;
struct Ducky3 {
    Ducky3Callbacks cb;
    LineInfo* lines;
    uint16_t line_count, pc, reported_line;
    Symbol symbols[MAX_SYMBOLS];
    Constant constants[MAX_CONSTANTS];
    Function functions[MAX_FUNCTIONS];
    uint8_t symbol_count, constant_count, function_count, depth;
    Frame frames[DUCKY3_MAX_CALL_DEPTH + 1];
    bool failed, entering_branch;
    char error[96], raw[DUCKY3_LINE_SIZE], expanded[DUCKY3_OUTPUT_SIZE],
        command[DUCKY3_OUTPUT_SIZE];
    uint16_t random_min, random_max, jitter_max;
    bool jitter_enabled;
    uint32_t fallback_random;
};

static bool fail(Ducky3* vm, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(vm->error, sizeof(vm->error), format, args);
    va_end(args);
    vm->failed = true;
    return false;
}
static const char* spaces(const char* p) {
    while(*p == ' ' || *p == '\t' || *p == '\r')
        p++;
    return p;
}
static void trim_end(char* p) {
    size_t len = strlen(p);
    while(len && isspace((unsigned char)p[len - 1]))
        p[--len] = 0;
}
static bool word(const char* p, const char* name) {
    size_t len = strlen(name);
    return !strncmp(p, name, len) && (!p[len] || isspace((unsigned char)p[len]));
}
static bool exact(const char* p, const char* name) {
    return word(p, name) && !*spaces(p + strlen(name));
}
static bool name_char(char c) {
    return isalnum((unsigned char)c) || c == '_';
}
static bool read_name(const char** p, char* name) {
    size_t len = 0;
    if(!isalpha((unsigned char)**p) && **p != '_') return false;
    while(name_char(**p)) {
        if(len >= NAME_SIZE - 1) return false;
        name[len++] = *(*p)++;
    }
    name[len] = 0;
    return true;
}
static bool read_line(Ducky3* vm, uint16_t line) {
    vm->reported_line = line + 1;
    if(!vm->cb.read_line(vm->cb.context, line, vm->raw, sizeof(vm->raw)))
        return fail(vm, "Cannot read line or line exceeds 1023 bytes");
    size_t len = strlen(vm->raw);
    if(len && vm->raw[len - 1] == '\r') vm->raw[len - 1] = 0;
    return true;
}
static int symbol_index(Ducky3* vm, const char* name) {
    for(uint8_t i = 0; i < vm->symbol_count; i++)
        if(!strcmp(vm->symbols[i].name, name)) return i;
    if(vm->symbol_count == MAX_SYMBOLS) {
        fail(vm, "Too many variables (maximum 48)");
        return -1;
    }
    Symbol* symbol = &vm->symbols[vm->symbol_count];
    snprintf(symbol->name, sizeof(symbol->name), "%s", name);
    symbol->defined = false;
    return vm->symbol_count++;
}
static uint32_t random_value(Ducky3* vm) {
    if(vm->cb.random) return vm->cb.random(vm->cb.context);
    vm->fallback_random ^= vm->fallback_random << 13;
    vm->fallback_random ^= vm->fallback_random >> 17;
    vm->fallback_random ^= vm->fallback_random << 5;
    return vm->fallback_random;
}
static bool get_value(Ducky3* vm, const char* name, uint16_t* value) {
    if(!strcmp(name, "_RANDOM_MIN"))
        *value = vm->random_min;
    else if(!strcmp(name, "_RANDOM_MAX"))
        *value = vm->random_max;
    else if(!strcmp(name, "_RANDOM_INT")) {
        if(vm->random_min > vm->random_max) return fail(vm, "Random minimum exceeds maximum");
        *value = (uint16_t)(vm->random_min +
                            random_value(vm) % ((uint32_t)vm->random_max - vm->random_min + 1));
    } else if(!strcmp(name, "_JITTER_ENABLED"))
        *value = vm->jitter_enabled;
    else if(!strcmp(name, "_JITTER_MAX"))
        *value = vm->jitter_max;
    else if(name[0] == '_') {
        if(!vm->cb.read_builtin || !vm->cb.read_builtin(vm->cb.context, name, value))
            return fail(vm, "Unsupported internal variable $%s", name);
    } else {
        for(uint8_t i = 0; i < vm->symbol_count; i++) {
            if(!strcmp(vm->symbols[i].name, name) && vm->symbols[i].defined) {
                *value = vm->symbols[i].value;
                return true;
            }
        }
        return fail(vm, "Undefined variable $%s", name);
    }
    return true;
}
static bool set_value(Ducky3* vm, uint8_t index, uint16_t value) {
    const char* name = vm->symbols[index].name;
    if(!strcmp(name, "_RANDOM_MIN"))
        vm->random_min = value;
    else if(!strcmp(name, "_RANDOM_MAX"))
        vm->random_max = value;
    else if(!strcmp(name, "_JITTER_ENABLED"))
        vm->jitter_enabled = value != 0;
    else if(!strcmp(name, "_JITTER_MAX"))
        vm->jitter_max = value;
    else if(name[0] == '_')
        return fail(vm, "Read-only or unsupported variable $%s", name);
    else {
        vm->symbols[index].value = value;
        vm->symbols[index].defined = true;
    }
    return true;
}
static bool
    append(Ducky3* vm, char* out, size_t size, size_t* used, const char* text, size_t len) {
    if(*used + len >= size) return fail(vm, "Expanded line exceeds 2047 bytes");
    memcpy(out + *used, text, len);
    *used += len;
    out[*used] = 0;
    return true;
}
static bool expand_constants(
    Ducky3* vm,
    const char* src,
    char* out,
    size_t size,
    size_t* used,
    uint8_t depth) {
    if(depth > 8) return fail(vm, "Recursive constant or expansion depth exceeds 8");
    while(*src) {
        if(*src == '#') {
            const char* after = src + 1;
            char name[NAME_SIZE];
            if(read_name(&after, name)) {
                int found = -1;
                for(uint8_t i = 0; i < vm->constant_count; i++)
                    if(!strcmp(vm->constants[i].name, name)) found = i;
                if(found >= 0) {
                    if(!expand_constants(
                           vm, vm->constants[found].value, out, size, used, depth + 1))
                        return false;
                    src = after;
                    continue;
                }
            }
        }
        if(!append(vm, out, size, used, src++, 1)) return false;
    }
    return true;
}
static bool expanded_line(Ducky3* vm) {
    size_t used = 0;
    vm->expanded[0] = 0;
    return expand_constants(vm, vm->raw, vm->expanded, sizeof(vm->expanded), &used, 0);
}
static bool interpolate(Ducky3* vm, const char* src, char* out, size_t size) {
    size_t used = 0;
    out[0] = 0;
    while(*src) {
        if(*src == '$') {
            const char* after = src + 1;
            char name[NAME_SIZE];
            if(read_name(&after, name)) {
                uint16_t value;
                if(!get_value(vm, name, &value)) return false;
                char number[8];
                snprintf(number, sizeof(number), "%u", value);
                if(!append(vm, out, size, &used, number, strlen(number))) return false;
                src = after;
                continue;
            }
        }
        if(*src == '\\' && (src[1] == '$' || src[1] == '\\')) src++;
        if(!append(vm, out, size, &used, src++, 1)) return false;
    }
    return true;
}
static bool function_name(const char* p, char* name) {
    p = spaces(p);
    if(!read_name(&p, name)) return false;
    p = spaces(p);
    if(*p++ != '(') return false;
    p = spaces(p);
    if(*p++ != ')') return false;
    return !*spaces(p);
}
static int function_index(Ducky3* vm, const char* name) {
    for(uint8_t i = 0; i < vm->function_count; i++)
        if(!strcmp(vm->functions[i].name, name)) return i;
    return -1;
}
static bool unsupported(const char* p) {
    static const char* const names[] = {
        "ATTACKMODE",
        "SAVE_ATTACKMODE",
        "RESTORE_ATTACKMODE",
        "HIDE_PAYLOAD",
        "RESTORE_PAYLOAD",
        "EXFIL",
        "IF_DEFINED",
        "IF_NOT_DEFINED",
        "END_IF_DEFINED",
        "END_IF_NOT_DEFINED",
        "BUTTON_DEF",
        "END_BUTTON",
        "ENABLE_BUTTON",
        "DISABLE_BUTTON",
        "WAIT_FOR_STORAGE_ACTIVITY",
        "WAIT_FOR_STORAGE_INACTIVITY",
        "OS_DETECT",
    };
    for(size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if(word(p, names[i])) return true;
    return false;
}

Ducky3* ducky3_alloc(Ducky3Callbacks callbacks, uint16_t line_count) {
    if(!callbacks.read_line || !line_count || line_count > DUCKY3_MAX_LINES) return NULL;
    Ducky3* vm = calloc(1, sizeof(Ducky3));
    if(!vm) return NULL;
    vm->cb = callbacks;
    vm->line_count = line_count;
    vm->lines = calloc(line_count, sizeof(LineInfo));
    if(!vm->lines) {
        free(vm);
        return NULL;
    }
    ducky3_reset(vm);
    return vm;
}
void ducky3_free(Ducky3* vm) {
    if(vm) {
        free(vm->lines);
        free(vm);
    }
}
void ducky3_reset(Ducky3* vm) {
    vm->pc = 0;
    vm->reported_line = 1;
    vm->failed = false;
    vm->error[0] = 0;
    vm->symbol_count = 0;
    vm->depth = 0;
    vm->entering_branch = false;
    memset(vm->frames, 0, sizeof(vm->frames));
    vm->random_min = 0;
    vm->random_max = 9;
    vm->jitter_enabled = false;
    vm->jitter_max = 20;
    vm->fallback_random = 0x12345678;
}

bool ducky3_prepare(Ducky3* vm) {
    vm->constant_count = vm->function_count = 0;
    bool rem = false;
    int string = 0;
    // Constants are compile-time substitutions, including forward references.
    for(uint16_t i = 0; i < vm->line_count; i++) {
        if(!read_line(vm, i)) return false;
        const char* p = spaces(vm->raw);
        if(rem) {
            if(word(p, "END_REM")) rem = false;
            continue;
        }
        if(string) {
            if(word(p, string == 1 ? "END_STRING" : "END_STRINGLN")) string = 0;
            continue;
        }
        trim_end(vm->raw);
        if(word(p, "REM_BLOCK")) {
            rem = true;
            continue;
        }
        if(!strcmp(p, "STRING") || !strcmp(p, "STRINGLN")) {
            string = !strcmp(p, "STRING") ? 1 : 2;
            continue;
        }
        if(!word(p, "DEFINE")) continue;
        p = spaces(p + 6);
        char name[NAME_SIZE];
        if(*p++ != '#' || !read_name(&p, name) || !isspace((unsigned char)*p))
            return fail(vm, "Expected DEFINE #NAME value");
        p = spaces(p);
        if(strlen(p) >= CONSTANT_SIZE) return fail(vm, "Constant exceeds 127 bytes");
        for(uint8_t j = 0; j < vm->constant_count; j++)
            if(!strcmp(vm->constants[j].name, name))
                return fail(vm, "Duplicate constant #%s", name);
        if(vm->constant_count == MAX_CONSTANTS) return fail(vm, "Too many constants (maximum 16)");
        Constant* c = &vm->constants[vm->constant_count++];
        snprintf(c->name, sizeof(c->name), "%s", name);
        snprintf(c->value, sizeof(c->value), "%s", p);
    }
    struct {
        LineKind kind;
        uint16_t start, last;
        bool saw_else;
    } stack[MAX_BLOCK_DEPTH];
    uint8_t depth = 0;
    rem = false;
    string = 0;
    for(uint16_t i = 0; i < vm->line_count; i++) {
        LineInfo* info = &vm->lines[i];
        *info = (LineInfo){.kind = LineCommand, .target = NO_LINE, .end = NO_LINE};
        if(!read_line(vm, i)) return false;
        const char* p = spaces(vm->raw);
        if(rem) {
            info->kind = LineSkip;
            if(word(p, "END_REM")) rem = false;
            continue;
        }
        if(string) {
            info->kind = string == 1 ? LineString : LineStringLn;
            if(exact(p, string == 1 ? "END_STRING" : "END_STRINGLN")) {
                string = 0;
                info->kind = LineSkip;
            }
            continue;
        }
        trim_end(vm->raw);
        if(word(p, "REM_BLOCK")) {
            rem = true;
            info->kind = LineSkip;
            continue;
        }
        if(!strcmp(p, "STRING") || !strcmp(p, "STRINGLN")) {
            string = !strcmp(p, "STRING") ? 1 : 2;
            info->kind = LineSkip;
            continue;
        }
        if(!*p || word(p, "REM") || word(p, "DEFINE")) {
            info->kind = LineSkip;
            continue;
        }
        if(!expanded_line(vm)) return false;
        p = spaces(vm->expanded);
        if(word(p, "EXTENSION"))
            info->kind = LineExtension;
        else if(!strcmp(p, "END_EXTENSION"))
            info->kind = LineEndExtension;
        else if(word(p, "VERSION")) {
            bool inside = false;
            for(uint8_t j = 0; j < depth; j++)
                if(stack[j].kind == LineExtension) inside = true;
            if(!inside) return fail(vm, "VERSION outside an EXTENSION");
            info->kind = LineSkip;
        } else if(word(p, "IF"))
            info->kind = LineIf;
        else if(word(p, "ELSE IF"))
            info->kind = LineElseIf;
        else if(!strcmp(p, "ELSE"))
            info->kind = LineElse;
        else if(!strcmp(p, "END_IF"))
            info->kind = LineEndIf;
        else if(word(p, "WHILE"))
            info->kind = LineWhile;
        else if(!strcmp(p, "END_WHILE"))
            info->kind = LineEndWhile;
        else if(word(p, "FUNCTION"))
            info->kind = LineFunction;
        else if(!strcmp(p, "END_FUNCTION"))
            info->kind = LineEndFunction;
        else if(word(p, "RETURN"))
            info->kind = LineReturn;
        else if(word(p, "VAR") || *p == '$')
            info->kind = LineAssign;
        else if(!strcmp(p, "END_REM") || !strcmp(p, "END_STRING") || !strcmp(p, "END_STRINGLN"))
            return fail(vm, "Unexpected block terminator");
        else if(unsupported(p))
            return fail(vm, "Unsupported device command: %.40s", p);
        if(info->kind == LineFunction) {
            for(uint8_t j = 0; j < depth; j++)
                if(stack[j].kind == LineFunction)
                    return fail(vm, "Nested function declarations are unsupported");
            char name[NAME_SIZE];
            if(!function_name(p + 8, name)) return fail(vm, "Expected FUNCTION NAME()");
            if(function_index(vm, name) >= 0) return fail(vm, "Duplicate function %s", name);
            if(vm->function_count == MAX_FUNCTIONS)
                return fail(vm, "Too many functions (maximum 16)");
            Function* f = &vm->functions[vm->function_count++];
            snprintf(f->name, sizeof(f->name), "%s", name);
            f->start = i;
            f->end = NO_LINE;
        }
        if(info->kind == LineIf || info->kind == LineWhile || info->kind == LineFunction ||
           info->kind == LineExtension) {
            if(depth == MAX_BLOCK_DEPTH) return fail(vm, "Block nesting exceeds 32");
            stack[depth].kind = info->kind;
            stack[depth].start = stack[depth].last = i;
            stack[depth++].saw_else = false;
        } else if(info->kind == LineElse || info->kind == LineElseIf) {
            if(!depth || stack[depth - 1].kind != LineIf || stack[depth - 1].saw_else)
                return fail(vm, "ELSE without matching IF or after ELSE");
            vm->lines[stack[depth - 1].last].target = i;
            stack[depth - 1].last = i;
            stack[depth - 1].saw_else = info->kind == LineElse;
        } else if(
            info->kind == LineEndIf || info->kind == LineEndWhile ||
            info->kind == LineEndFunction || info->kind == LineEndExtension) {
            LineKind expected =
                info->kind == LineEndIf ?
                    LineIf :
                    (info->kind == LineEndWhile ?
                         LineWhile :
                         (info->kind == LineEndFunction ? LineFunction : LineExtension));
            if(!depth || stack[depth - 1].kind != expected)
                return fail(vm, "Mismatched block terminator");
            depth--;
            uint16_t start = stack[depth].start;
            vm->lines[start].end = i;
            info->target = start;
            if(expected == LineIf) {
                vm->lines[stack[depth].last].target = i + 1;
                for(uint16_t j = start; j < i; j++) {
                    if((vm->lines[j].kind == LineIf || vm->lines[j].kind == LineElseIf ||
                        vm->lines[j].kind == LineElse) &&
                       vm->lines[j].end == NO_LINE)
                        vm->lines[j].end = i;
                }
            } else if(expected == LineFunction) {
                for(uint8_t j = 0; j < vm->function_count; j++)
                    if(vm->functions[j].start == start) vm->functions[j].end = i;
            }
        }
    }
    if(rem || string || depth) return fail(vm, "Unterminated block");
    ducky3_reset(vm);
    return true;
}

typedef struct {
    Ducky3* vm;
    Evaluation* eval;
    const char* p;
    uint8_t depth;
} Parser;
static bool token(Parser* parser, Operator op, uint16_t value) {
    if(parser->eval->count == MAX_TOKENS) return fail(parser->vm, "Expression exceeds 64 tokens");
    parser->eval->tokens[parser->eval->count++] = (Token){op, value};
    return true;
}
static bool expression(Parser* parser, int minimum);
static bool primary(Parser* parser) {
    parser->p = spaces(parser->p);
    if(++parser->depth > 16) return fail(parser->vm, "Expression nesting exceeds 16");
    const char* p = parser->p;
    bool ok = false;
    if(*p == '(') {
        parser->p++;
        ok = expression(parser, 1);
        if(!ok) return false;
        parser->p = spaces(parser->p);
        if(*parser->p != ')') return fail(parser->vm, "Expected closing parenthesis");
        parser->p++;
    } else if(*p == '-' || *p == '!' || *p == '~' || *p == '+') {
        parser->p++;
        ok = primary(parser);
        if(ok && *p != '+')
            ok = token(parser, *p == '-' ? OpNegate : (*p == '!' ? OpNot : OpInvert), 0);
    } else if(isdigit((unsigned char)*p)) {
        char* end;
        unsigned long value =
            strtoul(p, &end, !strncmp(p, "0x", 2) || !strncmp(p, "0X", 2) ? 16 : 10);
        if(value > UINT16_MAX || end == p) return fail(parser->vm, "Integer must be 0..65535");
        parser->p = end;
        ok = token(parser, OpValue, (uint16_t)value);
    } else if(*p == '$') {
        p++;
        char name[NAME_SIZE];
        if(!read_name(&p, name)) return fail(parser->vm, "Invalid variable name");
        int index = symbol_index(parser->vm, name);
        if(index < 0) return false;
        parser->p = p;
        ok = token(parser, OpVariable, (uint16_t)index);
    } else {
        char name[NAME_SIZE];
        if(!read_name(&p, name)) return fail(parser->vm, "Expected integer, variable or function");
        parser->p = p;
        if(!strcmp(name, "TRUE") || !strcmp(name, "FALSE"))
            ok = token(parser, OpValue, !strcmp(name, "TRUE"));
        else {
            p = spaces(p);
            if(*p++ != '(' || *spaces(p) != ')')
                return fail(parser->vm, "Expected zero-argument function call");
            p = spaces(p) + 1;
            parser->p = p;
            int index = function_index(parser->vm, name);
            if(index < 0) return fail(parser->vm, "Unknown function %s", name);
            ok = token(parser, OpCall, (uint16_t)index);
        }
    }
    parser->depth--;
    return ok;
}
static int operation(const char* p, Operator* op, size_t* len) {
    static const struct {
        const char* text;
        Operator op;
        int priority;
    } ops[] = {
        {"||", OpOr, 1},
        {"&&", OpAnd, 2},
        {"==", OpEqual, 5},
        {"!=", OpNotEqual, 5},
        {"<=", OpLessEqual, 6},
        {">=", OpGreaterEqual, 6},
        {"<<", OpShiftLeft, 7},
        {">>", OpShiftRight, 7},
        {"|", OpBitOr, 3},
        {"&", OpBitAnd, 4},
        {"<", OpLess, 6},
        {">", OpGreater, 6},
        {"+", OpAdd, 8},
        {"-", OpSubtract, 8},
        {"*", OpMultiply, 9},
        {"/", OpDivide, 9},
        {"%", OpModulo, 9},
        {"^", OpPower, 10},
    };
    for(size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
        size_t n = strlen(ops[i].text);
        if(!strncmp(p, ops[i].text, n)) {
            *op = ops[i].op;
            *len = n;
            return ops[i].priority;
        }
    }
    return 0;
}
static bool expression(Parser* parser, int minimum) {
    if(!primary(parser)) return false;
    while(true) {
        parser->p = spaces(parser->p);
        Operator op = OpValue;
        size_t len = 0;
        int priority = operation(parser->p, &op, &len);
        if(priority < minimum) break;
        parser->p += len;
        uint8_t guard = parser->eval->count;
        if((op == OpAnd || op == OpOr) && !token(parser, op == OpAnd ? OpGuardAnd : OpGuardOr, 0))
            return false;
        if(!expression(parser, priority + (op != OpPower))) return false;
        if(!token(parser, op, 0)) return false;
        if(op == OpAnd || op == OpOr) parser->eval->tokens[guard].value = parser->eval->count;
    }
    return true;
}
static bool begin_expression(Ducky3* vm, const char* p, Action action, uint8_t symbol) {
    Evaluation* eval = &vm->frames[vm->depth].eval;
    memset(eval, 0, sizeof(*eval));
    eval->action = action;
    eval->symbol = symbol;
    Parser parser = {.vm = vm, .eval = eval, .p = p};
    if(!expression(&parser, 1) || *spaces(parser.p))
        return vm->failed ? false : fail(vm, "Unexpected expression text: %.40s", parser.p);
    eval->active = true;
    return true;
}
static bool call_function(Ducky3* vm, uint16_t index, bool return_value) {
    if(vm->depth == DUCKY3_MAX_CALL_DEPTH) return fail(vm, "Function call depth exceeds 8");
    uint16_t return_pc = vm->pc + !return_value;
    Frame* frame = &vm->frames[++vm->depth];
    memset(frame, 0, sizeof(*frame));
    frame->return_pc = return_pc;
    frame->return_value = return_value;
    frame->end = vm->functions[index].end;
    vm->pc = vm->functions[index].start + 1;
    return true;
}
static bool return_function(Ducky3* vm, uint16_t value) {
    if(!vm->depth) return fail(vm, "RETURN outside a function");
    Frame* frame = &vm->frames[vm->depth];
    uint16_t pc = frame->return_pc;
    bool return_value = frame->return_value;
    memset(frame, 0, sizeof(*frame));
    vm->depth--;
    vm->pc = pc;
    if(return_value) {
        Evaluation* parent = &vm->frames[vm->depth].eval;
        if(parent->size == MAX_TOKENS) return fail(vm, "Expression value stack overflow");
        parent->values[parent->size++] = value;
    }
    return true;
}
static bool calculate(Ducky3* vm, Operator op, uint16_t a, uint16_t b, uint16_t* value) {
    switch(op) {
    case OpAdd:
        *value = (uint32_t)a + b;
        break;
    case OpSubtract:
        *value = (uint32_t)a - b;
        break;
    case OpMultiply:
        *value = (uint32_t)a * b;
        break;
    case OpDivide:
        if(!b) return fail(vm, "Division by zero");
        *value = a / b;
        break;
    case OpModulo:
        if(!b) return fail(vm, "Modulo by zero");
        *value = a % b;
        break;
    case OpPower: {
        uint16_t result = 1;
        while(b) {
            if(b & 1) result = (uint32_t)result * a;
            a = (uint32_t)a * a;
            b >>= 1;
        }
        *value = result;
        break;
    }
    case OpEqual:
        *value = a == b;
        break;
    case OpNotEqual:
        *value = a != b;
        break;
    case OpLess:
        *value = a < b;
        break;
    case OpLessEqual:
        *value = a <= b;
        break;
    case OpGreater:
        *value = a > b;
        break;
    case OpGreaterEqual:
        *value = a >= b;
        break;
    case OpAnd:
        *value = a && b;
        break;
    case OpOr:
        *value = a || b;
        break;
    case OpBitAnd:
        *value = a & b;
        break;
    case OpBitOr:
        *value = a | b;
        break;
    case OpShiftLeft:
        *value = (uint16_t)(b < 16 ? (uint32_t)a << b : 0);
        break;
    case OpShiftRight:
        *value = (uint16_t)(b < 16 ? a >> b : 0);
        break;
    default:
        return fail(vm, "Invalid expression operator");
    }
    return true;
}
static Ducky3Status evaluate(Ducky3* vm) {
    vm->reported_line = vm->pc + 1;
    Evaluation* eval = &vm->frames[vm->depth].eval;
    while(eval->position < eval->count) {
        Token t = eval->tokens[eval->position++];
        if(t.op == OpCall) return call_function(vm, t.value, true) ? Ducky3Continue : Ducky3Error;
        uint16_t value;
        if(t.op == OpValue || t.op == OpVariable) {
            value = t.value;
            if(t.op == OpVariable && !get_value(vm, vm->symbols[t.value].name, &value))
                return Ducky3Error;
            if(eval->size == MAX_TOKENS) {
                fail(vm, "Expression value stack overflow");
                return Ducky3Error;
            }
            eval->values[eval->size++] = value;
        } else if(t.op == OpGuardAnd || t.op == OpGuardOr) {
            if(!eval->size) {
                fail(vm, "Invalid expression stack");
                return Ducky3Error;
            }
            value = eval->values[eval->size - 1];
            if((t.op == OpGuardAnd && !value) || (t.op == OpGuardOr && value)) {
                eval->values[eval->size - 1] = value != 0;
                eval->position = (uint8_t)t.value;
            }
        } else if(t.op == OpNegate || t.op == OpNot || t.op == OpInvert) {
            if(!eval->size) {
                fail(vm, "Invalid unary expression");
                return Ducky3Error;
            }
            value = eval->values[eval->size - 1];
            eval->values[eval->size - 1] =
                t.op == OpNegate ? 0u - value : (t.op == OpNot ? !value : (uint16_t)~value);
        } else {
            if(eval->size < 2) {
                fail(vm, "Invalid binary expression");
                return Ducky3Error;
            }
            uint16_t b = eval->values[--eval->size], a = eval->values[eval->size - 1];
            if(!calculate(vm, t.op, a, b, &value)) return Ducky3Error;
            eval->values[eval->size - 1] = value;
        }
    }
    if(eval->size != 1) {
        fail(vm, "Invalid expression result");
        return Ducky3Error;
    }
    uint16_t value = eval->values[0];
    Action action = eval->action;
    uint8_t symbol = eval->symbol;
    eval->active = false;
    vm->reported_line = vm->pc + 1;
    if(action == ActionAssign) {
        if(!set_value(vm, symbol, value)) return Ducky3Error;
        vm->pc++;
    } else if(action == ActionIf) {
        if(value)
            vm->pc++;
        else {
            vm->pc = vm->lines[vm->pc].target;
            vm->entering_branch = true;
        }
    } else if(action == ActionWhile) {
        vm->pc = value ? vm->pc + 1 : vm->lines[vm->pc].end + 1;
    } else if(action == ActionReturn) {
        if(!return_function(vm, value)) return Ducky3Error;
    } else if(action == ActionDelay) {
        snprintf(vm->command, sizeof(vm->command), "DELAY %u", value);
        vm->pc++;
        if(value) return Ducky3Command; /* DELAY 0 is a valid no-op in new mode. */
    }
    return Ducky3Continue;
}

Ducky3Status ducky3_step(Ducky3* vm) {
    if(vm->failed) return Ducky3Error;
    if(vm->frames[vm->depth].eval.active) return evaluate(vm);
    if(vm->pc >= vm->line_count) return Ducky3Done;
    if(!read_line(vm, vm->pc)) return Ducky3Error;
    LineInfo* info = &vm->lines[vm->pc];
    if(info->kind == LineSkip || info->kind == LineEndIf || info->kind == LineExtension ||
       info->kind == LineEndExtension) {
        vm->pc++;
        return Ducky3Continue;
    }
    if(info->kind == LineEndWhile) {
        vm->pc = info->target;
        return Ducky3Continue;
    }
    if(info->kind == LineFunction) {
        vm->pc = info->end + 1;
        return Ducky3Continue;
    }
    if(info->kind == LineEndFunction) return return_function(vm, 0) ? Ducky3Continue : Ducky3Error;
    if(info->kind != LineString && info->kind != LineStringLn) trim_end(vm->raw);
    if(!expanded_line(vm)) return Ducky3Error;
    const char* p = spaces(vm->expanded);
    if(info->kind == LineElse || info->kind == LineElseIf) {
        if(!vm->entering_branch) {
            vm->pc = info->end + 1;
            return Ducky3Continue;
        }
        vm->entering_branch = false;
        if(info->kind == LineElse) {
            vm->pc++;
            return Ducky3Continue;
        }
    } else
        vm->entering_branch = false;
    if(info->kind == LineIf || info->kind == LineElseIf || info->kind == LineWhile) {
        p += info->kind == LineWhile ? 5 : (info->kind == LineIf ? 2 : 7);
        p = spaces(p);
        if(info->kind != LineWhile) {
            size_t len = strlen(p);
            if(len < 4 || strcmp(p + len - 4, "THEN") ||
               (len > 4 && !isspace((unsigned char)p[len - 5]))) {
                fail(vm, "IF condition must end in THEN");
                return Ducky3Error;
            }
            vm->expanded[(size_t)(p - vm->expanded) + len - 4] = 0;
        }
        if(!begin_expression(vm, p, info->kind == LineWhile ? ActionWhile : ActionIf, 0))
            return Ducky3Error;
        return evaluate(vm);
    }
    if(info->kind == LineAssign) {
        if(word(p, "VAR")) p = spaces(p + 3);
        char name[NAME_SIZE];
        if(*p++ != '$' || !read_name(&p, name)) {
            fail(vm, "Expected VAR $NAME = expression");
            return Ducky3Error;
        }
        p = spaces(p);
        if(*p++ != '=' || *p == '=') {
            fail(vm, "Expected assignment operator");
            return Ducky3Error;
        }
        int index = symbol_index(vm, name);
        if(index < 0 || !begin_expression(vm, p, ActionAssign, (uint8_t)index)) return Ducky3Error;
        return evaluate(vm);
    }
    if(info->kind == LineReturn) {
        p = spaces(p + 6);
        if(!*p) return return_function(vm, 0) ? Ducky3Continue : Ducky3Error;
        if(!begin_expression(vm, p, ActionReturn, 0)) return Ducky3Error;
        return evaluate(vm);
    }
    if(info->kind == LineString || info->kind == LineStringLn) {
        const char* text = info->kind == LineString ? spaces(vm->expanded) :
                                                      vm->expanded + (vm->expanded[0] == '\t');
        const char* command = info->kind == LineString ? "STRING " : "STRINGLN ";
        size_t prefix = strlen(command);
        memcpy(vm->command, command, prefix);
        if(!interpolate(vm, text, vm->command + prefix, sizeof(vm->command) - prefix))
            return Ducky3Error;
        vm->pc++;
        return Ducky3Command;
    }
    char name[NAME_SIZE];
    if(function_name(p, name)) {
        int index = function_index(vm, name);
        if(index < 0) {
            fail(vm, "Unknown function %s", name);
            return Ducky3Error;
        }
        return call_function(vm, (uint16_t)index, false) ? Ducky3Continue : Ducky3Error;
    }
    if(word(p, "DELAY")) {
        if(!begin_expression(vm, spaces(p + 5), ActionDelay, 0)) return Ducky3Error;
        return evaluate(vm);
    }
    if(!strcmp(p, "STOP_PAYLOAD")) return Ducky3Done;
    if(!strcmp(p, "RESTART_PAYLOAD")) {
        ducky3_reset(vm);
        snprintf(vm->command, sizeof(vm->command), "MOMENTUM_RESTART");
        return Ducky3Command;
    }
    if(!strcmp(p, "RESET")) p = "RELEASE_ALL";
    static const struct {
        const char* name;
        const char* chars;
    } random_commands[] = {
        {"RANDOM_LOWERCASE_LETTER", "abcdefghijklmnopqrstuvwxyz"},
        {"RANDOM_UPPERCASE_LETTER", "ABCDEFGHIJKLMNOPQRSTUVWXYZ"},
        {"RANDOM_LETTER", "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"},
        {"RANDOM_NUMBER", "0123456789"},
        {"RANDOM_SPECIAL", "!@#$%^&*()"},
        {"RANDOM_CHAR",
         "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()"},
    };
    for(size_t i = 0; i < sizeof(random_commands) / sizeof(random_commands[0]); i++) {
        if(!strcmp(p, random_commands[i].name)) {
            const char* chars = random_commands[i].chars;
            snprintf(
                vm->command,
                sizeof(vm->command),
                "STRING %c",
                chars[random_value(vm) % strlen(chars)]);
            vm->pc++;
            return Ducky3Command;
        }
    }
    if(!interpolate(vm, p, vm->command, sizeof(vm->command))) return Ducky3Error;
    vm->pc++;
    return Ducky3Command;
}
const char* ducky3_command(const Ducky3* vm) {
    return vm->command;
}
const char* ducky3_error(const Ducky3* vm) {
    return vm->error;
}
uint16_t ducky3_line(const Ducky3* vm) {
    return vm->reported_line;
}
uint16_t ducky3_jitter(const Ducky3* vm) {
    return vm->jitter_enabled ? vm->jitter_max : 0;
}
