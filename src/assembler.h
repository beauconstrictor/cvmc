#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <stdio.h>

#include "errors.h"
#include "parser.h"
#include "tokeniser.h"

#define ENTRY_POINT "__start"
#define USER_ENTRY_POINT "main"

// base instructions:

#define OPCODE_RET   0x00
#define OPCODE_CALL  0x01
#define OPCODE_PUSH  0x02

#define OPCODE_IF    0x03
#define OPCODE_WHIL  0x04

#define OPCODE_SUB   0x05
#define OPCODE_GT    0x06

#define OPCODE_DUP   0x07
#define OPCODE_DROP  0x08
#define OPCODE_ROT   0x09

#define OPCODE_GET   0x0a
#define OPCODE_PUT   0x0b
#define OPCODE_LOAD  0x0c
#define OPCODE_STORE 0x0d

#define OPCODE_PUTC  0x0e
#define OPCODE_GETS  0x0f

// options:

#define OPCODE_ABORT 0x10
#define OPCODE_BREAK 0x11

// features:

#define OPCODE_TICKS 0x12

// only base instructions are always present, se we can list them all
// here:

#define INSTRUCTIONS                     \
  X("call",    OPCODE_CALL)              \
  X("if-else", OPCODE_IF)                \
  X("while",   OPCODE_WHIL)              \
                                         \
  X("sub",     OPCODE_SUB)               \
                                         \
  X("gt",      OPCODE_GT)                \
                                         \
  X("dup",     OPCODE_DUP)               \
  X("drop",    OPCODE_DROP)              \
  X("rot",     OPCODE_ROT)               \
                                         \
  X("get",     OPCODE_GET)               \
  X("put",     OPCODE_PUT)               \
  X("load",    OPCODE_LOAD)              \
  X("store",   OPCODE_STORE)             \
                                         \
  X("__putc",  OPCODE_PUTC)              \
  X("__gets",  OPCODE_GETS)              \

bool verify_syntax(Tokens *toks, Error *error, Symbols *custom_opcodes);
// make sure to verify syntax before calling!
bool assemble(Arena *arena, FILE *f, Symbols *syms, Symbols *vars,
    Tokens *toks, Error *error, Symbols *custom_opcodes, bool verbose,
    Symbols *machine, Symbols *unsupported_features,
    Symbols *imported, bool nostdlib);

extern const char *mnemonics[];

#endif // ASSEMBLER_H
