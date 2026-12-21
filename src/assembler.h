#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <stdio.h>

#include "errors.h"
#include "parser.h"
#include "tokeniser.h"

#define ENTRY_POINT "__start"
#define USER_ENTRY_POINT "main"

// mandatory instructions

#define OPCODE_RET   0x00
#define OPCODE_CALL  0x01
#define OPCODE_PUSH  0x02

#define OPCODE_IF    0x03
#define OPCODE_WHIL  0x04

#define OPCODE_SUB   0x05
#define OPCODE_GT    0x06

#define OPCODE_DUP   0x07
#define OPCODE_DROP  0x08
#define OPCODE_SWAP  0x09
#define OPCODE_ROT   0x0a

#define OPCODE_GET   0x0b
#define OPCODE_PUT   0x0c
#define OPCODE_LOAD  0x0d
#define OPCODE_STORE 0x0e

#define OPCODE_PUTC  0x1f
#define OPCODE_GETS  0x10

// optional, recommended instructions:

#define OPCODE_TICKS 0x11

// specialised instructions, not useful in the majority of vms:

#define OPCODE_ABORT 0x80
#define OPCODE_BREAK 0x81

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
  X("swap",    OPCODE_SWAP)              \
  X("rot",     OPCODE_ROT)               \
                                         \
  X("get",     OPCODE_GET)               \
  X("put",     OPCODE_PUT)               \
  X("load",    OPCODE_LOAD)              \
  X("store",   OPCODE_STORE)             \
                                         \
  X("__putc",  OPCODE_PUTC)              \
  X("__gets",  OPCODE_GETS)              \
                                         \
  X("ticks",   OPCODE_TICKS)             \
                                         \
  X("abort",   OPCODE_ABORT)             \
  X("break",   OPCODE_BREAK)             \

bool verify_syntax(Tokens *toks, Error *error, Symbols *custom_opcodes);
// make sure to verify syntax before calling!
bool assemble(FILE *f, Symbols *syms, Symbols *vars, Tokens *toks,
    Error *error, Symbols *custom_opcodes, bool verbose, Symbols *machine);

extern const char *mnemonics[];

#endif // ASSEMBLER_H
