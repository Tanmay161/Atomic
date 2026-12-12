#ifndef chunk_h
#define chunk_h

#include <stdint.h>
#include "value.h"
#include "ast.h"

typedef enum {
    OP_RETURN,
    OP_CONSTANT,
    OP_NEGATE,
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_MOD,
    OP_TRUE,
    OP_FALSE,
    OP_NIL,
    OP_NOT,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_GREATER,
    OP_GREATER_EQUAL,
    OP_LESS,
    OP_LESS_EQUAL,
    OP_POP,
    OP_POPN,
    OP_DEFINE_GLOBAL,
    OP_GET_GLOBAL,
    OP_SET_GLOBAL,
    OP_GET_LOCAL,
    OP_SET_LOCAL,
    OP_JUMP_IF_FALSE,
    OP_JUMP_IF_TRUE,
    OP_JUMP,
    OP_LOOP,
    OP_CALL,
    OP_INCREMENT,
    OP_DECREMENT,
    OP_IADD,
    OP_CONCAT,
} OpCode;

typedef struct {
    uint8_t *code;
    int count;
    int capacity;
    ValueArray constants;

    SourceSpan *spans;
} Chunk;

void initChunk(Chunk *chunk);
void freeChunk(Chunk *chunk);

void writeChunk(Chunk *chunk, uint8_t byte, SourceSpan span);
void writeU16(Chunk *chunk, int index, SourceSpan span);

uint16_t readU16(uint8_t low, uint8_t high);

int addConstant(Chunk *chunk, Value value);

#endif