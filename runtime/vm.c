#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>

#include "error.h"
#include "vm.h"
#include "debug.h"
#include "memory.h"
#include "value.h"
#include "ast.h"
#include "stringPool.h"
#include "object.h"
#include "stringPool.h"
#include "hashmap.h"

#define STRING_CONCAT_MAX_STACK_LIMIT 4096
#define GET_COUNT(VM) (((VM)->stackTop - (VM)->stack->values))

#define IS_OBJ(value) (value.type == VAL_OBJ)
#define IS_NUMERIC(value) (value.type == VAL_FLOAT || value.type == VAL_INT)
#define IS_BOOL(value) (value.type == VAL_BOOL)
#define IS_NIL(value) (value.type == VAL_NIL)
#define IS_FUNCTION(value) isObjType(value, OBJ_FUNCTION)
#define IS_NATIVE(value) isObjType(value, OBJ_NATIVE)

char *val_type_to_str[] = {
    [VAL_BOOL] = "Boolean",
    [VAL_FLOAT] = "Float",
    [VAL_INT] = "Integer",
    [VAL_NIL] = "Nil",
};

char *obj_type_to_str[] = {
    [OBJ_NATIVE] = "Native Function",
    [OBJ_FUNCTION] = "Function",
    [OBJ_STRING] = "String",
};

static inline int isObjType(Value value, ObjType type)
{
    return IS_OBJ(value) && value.obj->type == type;
}

#define IS_STRING(value) (isObjType(value, OBJ_STRING))
#define AS_STRING(value) ((ObjString *)value.obj)
#define AS_FUNCTION(value) ((ObjFunction *)value.obj)
#define AS_NATIVE(value) \
    (((ObjNative *) value.obj)->function)

#define BOOL_VAL(value) ((Value){.type = VAL_BOOL, .bool_val = value})
#define OBJ_VAL(object) ((Value){.type = VAL_OBJ, .obj = (Obj *)object})

#define NIL_VAL ((Value){.type = VAL_NIL})

#define IS_FALSEY(value) (IS_NIL(value) || (IS_BOOL(value) && !(value).bool_val))
#define IS_TRUTHY(value) (!IS_FALSEY(value))

static void printObjInfo(Value value) {
    Obj *obj = value.obj;
    switch (obj->type) {
        case OBJ_STRING:
            printf("Value: %.*s\n", AS_STRING(value)->len, AS_STRING(value)->lexeme);
            break;
        case OBJ_FUNCTION:
            printf("Name: %.*s\n", AS_FUNCTION(value)->name->len, AS_FUNCTION(value)->name->lexeme);
            printf("Number of parameters: %d\n", AS_FUNCTION(value)->arity);
            break;
        case OBJ_NATIVE: {
            ObjNative *native = (ObjNative *) value.obj;
            printf("Name: %s\n", native->name);
            
            if (native->arity == -1) {
                printf("Number of parameters: Any\n");
            } else {
                printf("Number of parameters: %d\n", native->arity);
            }
            break;
        }
    }
}

static void printValueInfo(Value value) {
    switch (value.type) {
        case VAL_BOOL:
            printf("Value: %s\n", (value.bool_val == 1) ? "true" : "false");
            break;
        case VAL_FLOAT:
            printf("Value: %g\n", value.float_val);
            break;
        case VAL_INT:
            printf("Value: %lld\n", value.int_val);
            break;
        case VAL_NIL:
            printf("Value: nil\n");
            break;
    }
}

static void printObject(Value value)
{
    Obj *obj = value.obj;
    switch (obj->type)
    {
    case OBJ_STRING:
    {
        ObjString *string = AS_STRING(value);
        printf("String: '%.*s'", string->len, string->lexeme);
        break;
    }
    case OBJ_FUNCTION:
    {
        ObjFunction *function = AS_FUNCTION(value);

        if (function->name == NULL)
        {
            printf("<script>");
            return;
        }

        printf("<Function: %.*s>", function->name->len, function->name->lexeme);
        break;
    }
    case OBJ_NATIVE:
        printf("<Native function>");
        break;
    }
}

static void printObjectWithoutType(Value value)
{
    Obj *obj = value.obj;
    switch (obj->type)
    {
    case OBJ_STRING:
    {
        ObjString *string = AS_STRING(value);
        printf("%.*s", string->len, string->lexeme);
        break;
    }
    case OBJ_FUNCTION:
    {
        ObjFunction *function = AS_FUNCTION(value);

        if (function->name == NULL)
        {
            printf("<script>");
            return;
        }

        printf("<Function: %.*s>", function->name->len, function->name->lexeme);
        break;
    }
    case OBJ_NATIVE:
        printf("<Native function>");
        break;
    }
}

static void printValue(Value value)
{
    switch (value.type)
    {
    case VAL_INT:
        printf("Integer: '%lld'", value.int_val);
        break;
    case VAL_FLOAT:
        printf("Float: '%g'", value.float_val);
        break;
    case VAL_OBJ:
        printObject(value);
        break;
    case VAL_BOOL:
        printf("Boolean: ");
        printf((value.bool_val == 1) ? "true" : "false");
        break;
    case VAL_NIL:
        printf("nil");
        break;
    }
}

static void printValueWithoutType(Value value)
{
    switch (value.type)
    {
    case VAL_INT:
        printf("%lld", value.int_val);
        break;
    case VAL_FLOAT:
        printf("%g", value.float_val);
        break;
    case VAL_OBJ:
        printObjectWithoutType(value);
        break;
    case VAL_BOOL:
        printf((value.bool_val == 1) ? "true" : "false");
        break;
    case VAL_NIL:
        printf("nil");
        break;
    }
}

static void objToString(Value value, char *buffer, size_t size)
{
    Obj *obj = value.obj;

    switch (obj->type)
    {
    case OBJ_STRING:
    {
        ObjString *string = AS_STRING(value);
        snprintf(buffer, size, "String: '%.*s'", string->len, string->lexeme);
        break;
    }
    case OBJ_FUNCTION:
    {
        ObjFunction *function = AS_FUNCTION(value);
        ObjString *string = function->name;

        snprintf(buffer, size, "<Function: %.*s>", string->len, string->lexeme);
        break;
    }
    case OBJ_NATIVE: {
        snprintf(buffer, size, "<Native function>");
    }
    }
}

static void valueAsString(Value value, char *buffer, size_t size)
{
    switch (value.type)
    {
    case VAL_INT:
        snprintf(buffer, size, "Integer: %lld", value.int_val);
        break;
    case VAL_FLOAT:
        snprintf(buffer, size, "Float: %g", value.float_val);
        break;
    case VAL_OBJ:
        return objToString(value, buffer, size);
    case VAL_BOOL:
        snprintf(buffer, size, "Boolean: %s", (value.bool_val == 1) ? "true" : "false");
        break;
    case VAL_NIL:
        snprintf(buffer, size, "nil");
        break;
    }
}

static void runtimeError(VM *vm, int code, const char *message, ...)
{
    va_list args;
    va_start(args, message);

    fprintf(stderr, "\n");
    vfprintf(stderr, message, args);
    va_end(args);
    fprintf(stderr, "\n\n");

    CallFrame *outer = &vm->frames[vm->frameCount - 1];
    ObjFunction *offending = outer->function;

    SourceSpan outerSpan = offending->chunk.spans[outer->ip - offending->chunk.code - 1];

    fprintf(stderr, "The error occurred here:\n");
    fprintf(stderr, "   ");

    if (offending->name == NULL)
    {
        fprintf(stderr, "script");
    }
    else
    {
        fprintf(stderr, "%.*s()", offending->name->len, offending->name->lexeme);
    }
    fprintf(stderr, " - line %d, column %d", outerSpan.startline, outerSpan.startcol);

    if (vm->frameCount > 1) {
        fprintf(stderr, "\n\nCall stack:\n");
        for (int i = vm->frameCount - 2; i >= 0; i--)
        {
            CallFrame *frame = &vm->frames[i];
            ObjFunction *function = frame->function;
            size_t instruction = frame->ip - function->chunk.code - 1;

            SourceSpan span = function->chunk.spans[instruction];

            fprintf(stderr, "   ");
            if (function->name == NULL)
            {
                fprintf(stderr, "%-8s", "script");
            }
            else
            {
                char name[function->name->len + 3];
                snprintf(name, sizeof(name), "%.*s()", function->name->len, function->name->lexeme);

                fprintf(stderr, "%-8s", name);
            }
            fprintf(stderr, " - called from line %d, column %d\n", span.startline, span.startcol);
        }
    }

    fprintf(stderr, "\n");
    exit(code);
}

static int objsEqual(Value a, Value b)
{
    if (a.obj->type != b.obj->type)
        return 0;

    switch (a.obj->type)
    {
    case OBJ_STRING:
        return AS_STRING(a)->lexeme == AS_STRING(b)->lexeme;
    }

    return 0;
}

static int valuesEqual(Value a, Value b)
{
    if (IS_NUMERIC(a) && IS_NUMERIC(b))
    {
        double a_val = (a.type == VAL_FLOAT) ? a.float_val : (double)a.int_val;
        double b_val = (b.type == VAL_FLOAT) ? b.float_val : (double)b.int_val;

        return a_val == b_val;
    }

    if (a.type != b.type)
        return 0;
    switch (a.type)
    {
    case VAL_BOOL:
        return a.bool_val == b.bool_val;
    case VAL_NIL:
        return 1;
    case VAL_OBJ:
        return objsEqual(a, b);
    default:
        return 0;
    }
}

static void concatenate(VM *vm)
{
    ObjString *b = AS_STRING(pop(vm));
    ObjString *a = AS_STRING(pop(vm));

    int final_len = a->len + b->len;

    ObjString *final;
    if (final_len <= STRING_CONCAT_MAX_STACK_LIMIT)
    {
        char concat[final_len];

        memcpy(concat, a->lexeme, a->len);
        memcpy(concat + a->len, b->lexeme, b->len);
        final = allocateString(vm, concat, final_len);
    }
    else
    {
        char *concat = malloc(final_len);
        if (!concat)
            runtimeError(vm, 501, "MemoryError: Unable to allocate memory for string");

        memcpy(concat, a->lexeme, a->len);
        memcpy(concat + a->len, b->lexeme, b->len);

        final = allocateString(vm, concat, final_len);
        free(concat);
    }

    push(vm, OBJ_VAL(final));
}

static Value clockNative(VM *vm, int argCount, Value *args) {
    if (argCount > 0)
        runtimeError(vm, 507, "Native function 'clock()' expects no arguments, instead got %d", argCount);
    return (Value) {.type = VAL_FLOAT, .float_val = (double)clock() / CLOCKS_PER_SEC};
}

static Value printNative(VM *vm, int argCount, Value *args) {
    for (int i = 0; i < argCount; i++) {
        printValueWithoutType(args[i]);
    }
    printf("\n");
    
    return (Value) {.type = VAL_NIL};
}

static Value debugNative(VM *vm, int argCount, Value *args) {
    if (argCount > 1)
        runtimeError(vm, 507, "Native function 'debug' expects 1 argument, instead got %d", argCount);
    Value arg = args[0];
    printf("[Debug]\n");
    printf("Type: ");
    if (arg.type == VAL_OBJ) {
        printf("%s\n", obj_type_to_str[arg.obj->type]);
        printObjInfo(arg);
    }
    else {
        printf("%s\n", val_type_to_str[arg.type]);
        printValueInfo(arg);
    }

    return (Value) {.type = VAL_NIL};
}

static void defineNative(VM *vm, char *name, int len, NativeFn function, int arity) {
    push(vm, OBJ_VAL(allocateString(vm, name, len)));
    push(vm, OBJ_VAL(newNative(vm, function, arity, name)));

    vm->globals[vm->globalCount++] = vm->stackTop[-1];

    pop(vm);
    pop(vm);
}

static int call(VM *vm, ObjFunction *function, int argCount, SourceSpan span)
{
    if (argCount != function->arity)
    {
        runtimeError(vm, 505, "Runtime Error: Expected %d arguments, got %d", function->arity, argCount);
    }
    if (vm->frameCount == FRAMES_MAX)
        runtimeError(vm, 506, "Runtime Error: Stack Overflow");

    CallFrame *frame = &vm->frames[vm->frameCount++];
    frame->function = function;
    frame->ip = function->chunk.code;
    frame->slots = (size_t)(vm->stackTop - vm->stack->values - argCount - 1);

    return 1;
}

static int callValue(VM *vm, Value callee, int argCount, SourceSpan span)
{
    if (IS_OBJ(callee))
    {
        switch (OBJ_TYPE(callee))
        {
        case OBJ_FUNCTION:
            return call(vm, AS_FUNCTION(callee), argCount, span);
        case OBJ_NATIVE: {
            NativeFn native = AS_NATIVE(callee);
            Value result = native(vm, argCount, vm->stackTop - argCount);
            vm->stackTop -= argCount + 1;
            push(vm, result);
            return 1;
        }
        default:
            break;
        }
    }

    char buffer[1024];
    valueAsString(callee, buffer, 1024);
    runtimeError(vm, 505, "Runtime Error: Can only call functions, instead got %s", buffer);
    return 0;
}

VM *initVM()
{
    printf("initiate vm...\n");
    VM *vm = malloc(sizeof(VM));
    if (!vm)
        runtimeError(vm, 500, "MemoryError: Unable to allocate memory for virtual machine");

    ValueStack *stack = malloc(sizeof(ValueStack));
    if (!stack)
        runtimeError(vm, 500, "MemoryError: Unable to allocate memory for value stack");

    Value *values = malloc(sizeof(Value) * 1024);
    if (!values)
        runtimeError(vm, 500, "MemoryError: Unable to allocate memory for value stack");
    
    Value *globals = calloc(16, sizeof(Value));
    if (!globals) 
        runtimeError(vm, 500, "MemoryError: Unable to allocate memory for global table");

    vm->stack = stack;
    vm->stack->values = values;
    vm->stackTop = vm->stack->values;
    vm->stack->capacity = 64;
    vm->objs = NULL;

    vm->strings = initPool();

    vm->globals = globals;
    vm->globalCount = 0;
    vm->globalCapacity = 16;

    vm->frameCount = 0;
    
    defineNative(vm, "clock", 5, clockNative, 0);
    defineNative(vm, "print", 5, printNative, -1);
    defineNative(vm, "debug", 5, debugNative, 1);

    return vm;
}

static InterpretResult run(VM *vm)
{
    printf("VM initiate run...\n\n");

    static void *dispatch_table[] = {
        [OP_DEFINE_GLOBAL] = &&op_define_global,
        [OP_GET_GLOBAL] = &&op_get_global,
        [OP_SET_GLOBAL] = &&op_set_global,

        [OP_GET_LOCAL] = &&op_get_local,
        [OP_SET_LOCAL] = &&op_set_local,

        [OP_JUMP_IF_FALSE] = &&op_jump_if_false,
        [OP_JUMP_IF_TRUE] = &&op_jump_if_true,
        [OP_JUMP] = &&op_jump,
        [OP_LOOP] = &&op_loop,

        [OP_NEGATE] = &&op_negate,
        [OP_NOT] = &&op_not,

        [OP_ADD] = &&op_add,
        [OP_IADD] = &&op_iadd,
        [OP_CONCAT] = &&op_concat,
        [OP_SUBTRACT] = &&op_subtract,
        [OP_MULTIPLY] = &&op_multiply,
        [OP_DIVIDE] = &&op_divide,
        [OP_MOD] = &&op_mod,

        [OP_GREATER] = &&op_greater,
        [OP_GREATER_EQUAL] = &&op_greater_equal,
        [OP_LESS] = &&op_less,
        [OP_LESS_EQUAL] = &&op_less_equal,

        [OP_CONSTANT] = &&op_constant,
        [OP_TRUE] = &&op_true,
        [OP_FALSE] = &&op_false,
        [OP_NIL] = &&op_nil,

        [OP_EQUAL] = &&op_equal,
        [OP_NOT_EQUAL] = &&op_not_equal,

        [OP_POP] = &&op_pop,
        [OP_POPN] = &&op_popn,

        [OP_CALL] = &&op_call,
        [OP_RETURN] = &&op_return,
    };

    CallFrame *frame = &vm->frames[vm->frameCount - 1];
    register uint8_t *ip = frame->ip;
#define READ_BYTE() (*ip++)
#define READ_U16()            \
    ((uint16_t)READ_BYTE()) | \
        ((uint16_t)READ_BYTE() << 8)
#define READ_CONSTANT() (frame->function->chunk.constants.values[READ_U16()])
#define GET_INDEX() (ip - frame->function->chunk.code - 1)

#define READ_STRING() AS_STRING(READ_CONSTANT())
#define DISPATCH() goto *dispatch_table[READ_BYTE()]

#define BINARY_OP(op)                                                                                                                          \
    do                                                                                                                                         \
    {                                                                                                                                          \
        Value b = pop(vm);                                                                                                                     \
        Value a = pop(vm);                                                                                                                     \
        SourceSpan span = frame->function->chunk.spans[GET_INDEX()];                                                                           \
                                                                                                                                               \
        if (!IS_NUMERIC(a) || !IS_NUMERIC(b))                                                                                                  \
        {                                                                                                                                      \
            char buffer_a[1024];                                                                                                               \
            char buffer_b[1024];                                                                                                               \
            valueAsString(a, buffer_a, 1024);                                                                                                  \
            valueAsString(b, buffer_b, 1024);                                                                                                  \
            runtimeError(vm, 501, "Runtime Error: Operands of operator '%s' must be numeric, instead got %s and %s", #op, buffer_a, buffer_b); \
        }                                                                                                                                      \
        else if (a.type == VAL_FLOAT || b.type == VAL_FLOAT)                                                                                   \
        {                                                                                                                                      \
            double val_a = (a.type == VAL_FLOAT) ? a.float_val : (double)a.int_val;                                                            \
            double val_b = (b.type == VAL_FLOAT) ? b.float_val : (double)b.int_val;                                                            \
                                                                                                                                               \
            if (#op[0] == '>' || #op[0] == '<')                                                                                                \
            {                                                                                                                                  \
                push(vm, BOOL_VAL(val_a op val_b));                                                                                            \
                break;                                                                                                                         \
            }                                                                                                                                  \
            else                                                                                                                               \
                push(vm, (Value){.type = VAL_FLOAT, .float_val = val_a op val_b});                                                             \
            break;                                                                                                                             \
        }                                                                                                                                      \
        else                                                                                                                                   \
        {                                                                                                                                      \
            if (#op[0] == '>' || #op[0] == '<' || (#op[0] == '>' && #op[1] == '=') || (#op[0] == '<' && #op[1] == '='))                        \
            {                                                                                                                                  \
                push(vm, BOOL_VAL(a.int_val op b.int_val));                                                                                    \
                break;                                                                                                                         \
            }                                                                                                                                  \
            else if (#op[0] == '/')                                                                                                            \
            {                                                                                                                                  \
                if (b.int_val == 0)                                                                                                            \
                    runtimeError(vm, 504, "Runtime Error: Division by 0");                                                                     \
                push(vm, (Value){.type = VAL_FLOAT, .float_val = (double)a.int_val op(double) b.int_val});                                     \
            }                                                                                                                                  \
            else                                                                                                                               \
                push(vm, (Value){.type = VAL_INT, .int_val = a.int_val op b.int_val});                                                         \
        }                                                                                                                                      \
    } while (0)

    DISPATCH();

    op_define_global: {
        uint16_t slot = READ_U16();

        if (slot > vm->globalCapacity - 1) {
            vm->globalCapacity = slot + 1;

            Value *temp = realloc(vm->globals, sizeof(Value) * vm->globalCapacity);
            if (!temp)
                runtimeError(vm, 500, "MemoryError: Unable to allocate memory for global table");
            
            vm->globals = temp;
        }

        if (slot > vm->globalCapacity - 1)
            runtimeError(vm, 502, "Runtime Error: Unable to assign global to slot %d", slot);
            
        vm->globals[slot] = vm->stackTop[-1];
        pop(vm);

        vm->globalCount++;
        DISPATCH();
    }
    
    op_get_global: {
        uint16_t slot = READ_U16();
        if (slot > vm->globalCapacity - 1)
            runtimeError(vm, 502, "Runtime Error: Unable to find global at slot %d", slot);

        push(vm, vm->globals[slot]);
        DISPATCH();
    }

    op_set_global: {
        uint16_t slot  = READ_U16();
        if (slot > vm->globalCapacity - 1 || slot >= vm->globalCount)
            runtimeError(vm, 502, "Runtime Error: Unable to find global at slot %d", slot);
        
        vm->globals[slot] = vm->stackTop[-1];
        DISPATCH();
    }

    op_get_local: {
        uint16_t slot = READ_U16();
        push(vm, vm->stack->values[frame->slots + slot]);
        DISPATCH();
    }

    op_set_local: {
        uint16_t slot = READ_U16();
        vm->stack->values[frame->slots + slot] = vm->stackTop[-1];
        DISPATCH();
    }
    
    op_jump_if_false: {
        uint16_t offset = READ_U16();
        if (IS_FALSEY(vm->stackTop[-1]))
            ip += offset;
        frame->ip = ip;
        DISPATCH();
    }
    
    op_jump_if_true: {
        uint16_t offset = READ_U16();
        if (IS_TRUTHY(vm->stackTop[-1]))
            ip += offset;
        frame->ip = ip;
        DISPATCH();
    }

    op_jump: {
        uint16_t offset = READ_U16();
        ip += offset;
        frame->ip = ip;
        DISPATCH();
    }
    
    op_loop: {
        uint16_t offset = READ_U16();
        ip -= offset;
        frame->ip = ip;
        DISPATCH();
    }
    
    op_negate: {
        Value top = vm->stackTop[-1];

        if (!IS_NUMERIC(top))
        {
            char buffer[1024];
            valueAsString(top, buffer, 1024);
            runtimeError(vm, 501, "Runtime Error: Operand of operator '-' must be numeric, instead got %s", buffer);
        }

        if (top.type == VAL_INT)
            top.int_val = -top.int_val;
        else
            top.float_val = -top.float_val;

        vm->stackTop[-1] = top;
        DISPATCH();
    }

    op_not: {
        vm->stackTop[-1] = BOOL_VAL(IS_FALSEY(vm->stackTop[-1]));
        DISPATCH();
    }

    op_add: {
        Value b = vm->stackTop[-1];
        Value a = vm->stackTop[-2];

        if (IS_STRING(a) && IS_STRING(b))
            concatenate(vm);
        else
            BINARY_OP(+);

        DISPATCH();
    }

    op_iadd: {
        Value b = vm->stackTop[-1];
        Value a = vm->stackTop[-2];
        
        push(vm, (Value) {.type = VAL_INT, .int_val = b.int_val + a.int_val});
        DISPATCH();
    }
    
    op_concat: {
        concatenate(vm);
        DISPATCH();
    }

    op_subtract:
        BINARY_OP(-);
        DISPATCH();
    
    op_multiply:
        BINARY_OP(*);
        DISPATCH();
    
    op_divide:
        BINARY_OP(/);
        DISPATCH();
    
    op_greater:
        BINARY_OP(>);
        DISPATCH();

    op_greater_equal:
        BINARY_OP(>=);
        DISPATCH();

    op_less:
        BINARY_OP(<);
        DISPATCH();

    op_less_equal:
        BINARY_OP(<=);
        DISPATCH();

    op_mod: {
        Value b = pop(vm);
        Value a = pop(vm);

        if ((a.type != VAL_INT && a.type != VAL_FLOAT) || (b.type != VAL_INT && b.type != VAL_FLOAT))
            runtimeError(vm, 501, "Runtime Error: Operands of '%%' operator must be numeric");

        double val_a = (a.type == VAL_FLOAT) ? a.float_val : (double)a.int_val;
        double val_b = (b.type == VAL_FLOAT) ? b.float_val : (double)b.int_val;

        push(vm, (Value){.type = VAL_FLOAT, .float_val = fmod(val_a, val_b)});
        DISPATCH();
    }

    op_constant: {
        push(vm, READ_CONSTANT());
        DISPATCH();
    }

    op_true:
        push(vm, BOOL_VAL(1));
        DISPATCH();

    op_false:
        push(vm, BOOL_VAL(0));
        DISPATCH();

    op_nil:
        push(vm, NIL_VAL);
        DISPATCH();

    op_equal: {
        Value b = pop(vm);
        Value a = pop(vm);
        push(vm, BOOL_VAL(valuesEqual(a, b)));
        DISPATCH();
    }

    op_not_equal: {
        Value b = pop(vm);
        Value a = pop(vm);
        push(vm, BOOL_VAL(!valuesEqual(a, b)));
        DISPATCH();
    }

    op_pop:
        pop(vm);
        DISPATCH();

    op_popn: {
        uint16_t count = READ_U16();
        vm->stackTop = &vm->stackTop[-count];
        DISPATCH();
    }

    op_call: {
        int argCount = READ_U16();
        frame->ip = ip;
        SourceSpan span = frame->function->chunk.spans[GET_INDEX()];
        
        if (!callValue(vm, vm->stackTop[-argCount - 1], argCount, span))
        {
            return INTERPRET_RUNTIME_ERROR;
        }
        frame = &vm->frames[vm->frameCount - 1];

        ip = frame->ip;
        DISPATCH();
    }

    op_return: {
        Value result = pop(vm);

        if (--vm->frameCount == 0)
        {
            pop(vm);
            printf("       []\n");
            return INTERPRET_OK;
        }

        vm->stackTop = &vm->stack->values[frame->slots];
        push(vm, result);
        frame = &vm->frames[vm->frameCount - 1];
        ip = frame->ip;
        DISPATCH();
    }

#undef READ_BYTE
#undef READ_U16
#undef READ_CONSTANT
#undef GET_INDEX
#undef BINARY_OP
#undef READ_STRING
}

InterpretResult interpret(VM *vm, ObjFunction *function)
{
    push(vm, OBJ_VAL(function));
    SourceSpan sourceSpan;
    sourceSpan.startline = function->chunk.spans[0].startline;
    sourceSpan.startcol = function->chunk.spans[0].startcol;
    sourceSpan.endline = function->chunk.spans[function->chunk.count - 1].endline;
    sourceSpan.endcol = function->chunk.spans[function->chunk.count - 1].endcol;

    call(vm, function, 0, sourceSpan);

    return run(vm);
}

void push(VM *vm, Value value)
{
    int count = vm->stackTop - vm->stack->values;

    if (count + 1 > vm->stack->capacity)
    {
        vm->stack->capacity *= 2;

        Value *temp = realloc(vm->stack->values, sizeof(Value) * vm->stack->capacity);
        if (!temp)
            runtimeError(vm, 500, "MemoryError: Unable to allocate memory for value stack");

        vm->stack->values = temp;
        vm->stackTop = &vm->stack->values[count];
    }

    *vm->stackTop++ = value;
}

Value pop(VM *vm)
{
    return *--vm->stackTop;
}

static void freeObj(Obj *obj)
{
    switch (obj->type)
    {
    case OBJ_STRING:
    {
        ObjString *string = (ObjString *)obj;
        free(string);
        break;
    }
    case OBJ_FUNCTION:
    {
        ObjFunction *function = (ObjFunction *)obj;
        free(function);
        break;
    }
    case OBJ_NATIVE:
    {
        ObjNative *native = (ObjNative *)obj;
        free(native);
        break;
    }
    }
}

static void freeObjs(VM *vm)
{
    Obj *object = vm->objs;
    if (object == NULL)
        return;

    while (object != NULL)
    {
        Obj *next = object->next;

        freeObj(object);
        object = next;
    }
}

void freeVM(VM *vm)
{
    freeObjs(vm);
    free(vm->stack->values);
    free(vm->stack);
    free_pool(&vm->strings);
    free(vm->globals);

    free(vm);
}