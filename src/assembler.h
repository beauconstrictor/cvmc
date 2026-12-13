#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <stdio.h>

#include "errors.h"
#include "parser.h"
#include "tokeniser.h"

#define ENTRY_POINT "__start"
#define USER_ENTRY_POINT "main"

#define OPCODE_RET   0x00
#define OPCODE_CALL  0x01
#define OPCODE_PUSH  0x02

#define OPCODE_IF    0x03
#define OPCODE_WHIL  0x04

#define OPCODE_ADD   0x05
#define OPCODE_SUB   0x06

#define OPCODE_GT    0x07

#define OPCODE_DUP   0x08
#define OPCODE_DROP  0x09
#define OPCODE_SWAP  0x0a
#define OPCODE_ROT   0x0b

#define OPCODE_GET   0x0c
#define OPCODE_PUT   0x0d
#define OPCODE_LOAD  0x0e
#define OPCODE_STORE 0x0f

#define OPCODE_PUTC  0x10
#define OPCODE_GETS  0x11

// opcodes for 0x80 onward are reserved for debuggers

#define OPCODE_ABORT 0x80
#define OPCODE_BREAK 0x81

// temporary opcodes that i haven't implemented in the language
// itself yet

#define OPCODE_PUSH_LOCAL 0x40
#define OPCODE_PUSH_FRAME 0x41
#define OPCODE_DROP_FRAME 0x42
#define OPCODE_REF_LOCAL  0x43

#define INSTRUCTIONS                     \
  X("call",    OPCODE_CALL)              \
  X("if-else", OPCODE_IF)                \
  X("while",   OPCODE_WHIL)              \
                                         \
  X("add",     OPCODE_ADD)               \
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
  X("abort",   OPCODE_ABORT)             \
  X("break",   OPCODE_BREAK)             \
                                         \
  X("__push-local", OPCODE_PUSH_LOCAL)   \
  X("__push-frame", OPCODE_PUSH_FRAME)   \
  X("__drop-frame", OPCODE_DROP_FRAME)   \
  X("__ref-local",  OPCODE_REF_LOCAL)    \

bool verify_syntax(Tokens *toks, Error *error, Symbols *custom_opcodes);
// make sure to verify syntax before calling!
bool assemble(FILE *f, Symbols *syms, Symbols *vars, Tokens *toks,
    Error *error, Symbols *custom_opcodes, bool verbose, Symbols *machine);

extern const char *mnemonics[];

#endif // ASSEMBLER_H
