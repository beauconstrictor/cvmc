#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <limits.h>

#include "parser.h"
#include "machine.h"
#include "tokeniser.h"
#include "assembler.h"
#include "simulator.h"
#include "desugarer.h"

/*
 * TODO:  remove duplicated subroutines (by content, not name)
 * TODO:  make float operations more precise
 * TODO:  order-independent struct definitions
 * FIXME: there is a memory leak if you get a throw in the simulator
 * TODO:  write getting started guides
 * TODO:  write syntax and language feature documentation
 *
 * before v1.0.0:
 *
 * TODO:  implement a proper first-fit allocator in heap
 * TODO:  fully document the entire stdlib
 * TODO:  have the simulator detect calls in data region and memory
 *        access in code region (what about bind?)
 */

#define USAGE "Usage: %s [OPTION]... [MODE] FILE \n" \
              "Try passing '-h' for more information.\n"

#define HELP "Usage: %s [OPTION]... [MODE] FILE \n" \
             "Compile Jalec (.jlec) programs.\n" \
             "\n" \
             "Options:\n" \
             "\t-h     Show this message and exit\n" \
             "\t-v     Show version number and license information\n" \
             "\t-V     Enable ouptut\n" \
             "\t-t     When displaying IR, format as raw tokens\n" \
             "\t-s:    File to write a table of symbols values, sizes and lengths and assembled function addresses to\n" \
             "\t-o:    File to write binary/IR to\n" \
             "\t-d     Set simulator's maximum call stack depth\n" \
             "\t-m:    Machine definition file to use. Defaults to 'sim' if unspecified.\n" \
             "Modes:\n" \
             "\t-l     Stop compilation after lexing\n" \
             "\t-pX    Stop compilation after a specific desugaring stage (0 for all)\n" \
             "\t-r     Run program after compilation\n" \
             "\n" \
             "Built-in definitions:\n" \
             "\t'sim'  Targets the builtin VM implementation\n" \
             "\t's6'   Targets the Ozpex S6's VM implementation\n" \
             "\n" \
             "Use '-' in place of paths to use the standard output.\n" \

#define VERSION "%s (Jalec Compiler) version 0.2.2\n" \
                "Licensed under the open-source MIT license.\n" \
                "\n" \
                "Written by Beau Constrictor; see\n" \
                "<https://jalec.beauconstrictor.com>\n"

typedef enum {
  MODE_LEXER,
  MODE_PREPROCESS,
  MODE_COMPILE,
  MODE_INTERPRET,
} CompilationMode;

void show_help(const char *binary) {
  printf(HELP, binary);
}

void show_version(const char *binary) {
  printf(VERSION, binary);
}

void show_ir(Tokens *toks, CompilationMode mode, bool raw_tokens,
    bool dump_syms, const char *binary, bool verbose) {
  if (dump_syms) {
    if (mode == MODE_LEXER)
      cli_error("cannot generate a symbol table in lexing mode", binary);
    if (mode == MODE_PREPROCESS)
      cli_error("cannot generate a symbol table in preprocessing mode", binary);
  } else if (raw_tokens) {
    for (size_t i = 0; i < toks->count; i++) {
      Token tok = toks->items[i];
      printf("%s %.*s @ %s:%zu:%zu\n", token_kind_name(tok.kind),
          (int)tok.length, tok.start, tok.location.path,
          tok.location.line, tok.location.col);
    }

  } else {
    VERBOSE("lexer", "serialising source code...");
    delexer(toks, stdout);
    printf("\n");
  }
}

FILE *get_handle(const char *path, const char *binary, bool binmode) {
  if (strcmp(path, "-") == 0) return stdout;

  FILE *handle = fopen(path, binmode ? "wb" : "w");
  if (handle == NULL) {
    char buf[PATH_MAX];
    snprintf(buf, sizeof(buf), "%s: %s", binary, path);
    perror(buf);
    exit(1);
  }
  return handle;
}

void dump_symbols(Symbols *syms, FILE *f) {
  for (size_t i = 0; i < syms->count; i++) {
    Symbol sym = syms->items[i];
    if (strncmp(sym.name, ANON_PREFIX, sizeof(ANON_PREFIX)-1) == 0)
      continue;
    fprintf(f, "%.*s\t%ld\n", (int)sym.length, sym.name, sym.value);
  }
}

int main(int argc, char **argv) {
  #define COPY_MACHINE_CONSTANT(source, target) \
    do { \
      long value; \
      if (!lookup_symbol(source, strlen(source), &machine, &value)) \
        cli_error("definition missing required constant: locals", argv[0]); \
      append_symbol((Symbol) { \
            .name = target, \
            .length = strlen(target), \
            .value = value \
      }, &vars, NULL); \
    } while (false);

  int opt;
  char output[PATH_MAX] = "a.out";
  char symtable[PATH_MAX];
  CompilationMode mode = MODE_COMPILE;
  Arena arena = {0};
  bool raw_tokens = false;
  bool dump_syms  = false;
  bool verbose    = false;
  int pp_stage   = 0;
  size_t call_stack_depth = DEFAULT_CALL_STACK_DEPTH;
  Symbols custom_opcodes = {0};
  char *machine_path = "sim";

  while ((opt = getopt(argc, argv, "hvo:tp:ld:rs:m:V")) != -1) {
    switch (opt) {
      case 'h': {
        show_help(argv[0]);
        return 0;
      } break;
      case 'v': {
        show_version(argv[0]);
        return 0;
      } break;
      case 'o': {
        snprintf(output, sizeof(output), "%s", optarg);
      } break;
      case 'l': {
        mode = MODE_LEXER;
      } break;
      case 'p': {
        mode = MODE_PREPROCESS;
        if (strlen(optarg) > 0)
          pp_stage = atoi(optarg);
        else
          cli_error(USAGE, argv[0]);
      } break;
      case 'r': {
        mode = MODE_INTERPRET;
      } break;
      case 't': {
        raw_tokens = true;
      } break;
      case 'V': {
        verbose = true;
      } break;
      case 'd': {
        if (strlen(optarg) > 0)
          call_stack_depth = atoi(optarg);
        else
          cli_error(USAGE, argv[0]);
      } break;
      case 's': {
        dump_syms = true;
        snprintf(symtable, sizeof(symtable), "%s", optarg);
      } break;
      case 'm': {
        machine_path = optarg;
      } break;
    }
  }

  if (argc - optind != 1)
    cli_error(USAGE, argv[0]);
  char *filename = argv[optind];
  char *source = read_file(&arena, filename);

  if (source == NULL) cli_error(strerror(errno), argv[0]);

  Tokens toks = {0};
  Error error = {0};

  VERBOSE("lexer", "tokenising source code...");

  if (!lexer(source, filename, &toks, &error)) check_error(&error);
  if (mode == MODE_LEXER) {
    show_ir(&toks, mode, raw_tokens, dump_syms, argv[0], verbose);
    return 0;
  }

  Tokens machine_toks = {0};
  Symbols vars = {0};
  Symbols machine = {0};
  Symbols features = {0};
  Symbols unsupported_features = {0};
  Symbols options = {0};
  Symbols customs = {0};

  bool opcode_used[256] = {0};

  VERBOSE("machine", "reading machine definition...");

  if (!read_machine_definition(&arena, machine_path, &machine,
        &unsupported_features, &features, &vars, &options, &customs,
        &error))
    check_error(&error);

  #define ADD_OPCODE_TYPE(opcodes) \
    for (size_t i = 0; i < opcodes.count; i++) { \
      Symbol sym = opcodes.items[i]; \
      if (opcode_used[sym.value]) \
        cli_error("machine file contains duplicate opcodes", argv[0]); \
      opcode_used[sym.value] = true; \
      bool redefined = false; \
      append_symbol(sym, &custom_opcodes, &redefined); \
      if (redefined) cli_error("machine file contains duplicate mnemonics", argv[0]); \
    }

  ADD_OPCODE_TYPE(features)
  ADD_OPCODE_TYPE(options)
  ADD_OPCODE_TYPE(customs)

  #undef ADD_OPCODE_TYPE

  if (!desugar(&arena, &toks, &vars, &error, pp_stage, verbose,
        &machine)) check_error(&error);
  if (mode == MODE_PREPROCESS) {
    show_ir(&toks, mode, raw_tokens, dump_syms, argv[0], verbose);
    return 0;
  }

  if (!verify_syntax(&toks, &error, &custom_opcodes)) check_error(&error);

  Symbols syms = {0};
  FILE *out = get_handle(output, argv[0], false);

  if (!assemble(out, &syms, &vars, &toks, &error, &custom_opcodes,
        verbose, &machine, &unsupported_features))
    check_error(&error);

  long main_addr;
  if (!lookup_symbol(ENTRY_POINT, sizeof(ENTRY_POINT)-1, &syms, &main_addr))
    cli_error("missing '" ENTRY_POINT "' entry point", argv[0]);

  if (dump_syms) {
    FILE *syms_out = get_handle(symtable, argv[0], false);
    if (syms_out == out) fprintf(out, "\n");
  
    sort_symbols(&vars);
    sort_symbols(&syms);
    sort_symbols(&machine);

    dump_symbols(&vars, syms_out);
    fprintf(syms_out, "\n");
    dump_symbols(&syms, syms_out);
    fprintf(syms_out, "\n");
    dump_symbols(&machine, syms_out);
  }
  
  if (out != stdout) fclose(out);

  if (mode == MODE_INTERPRET) {
    char *tape = read_file(&arena, output);
    if (tape == NULL) cli_error("no such file", argv[0]);
    if (!simulate(&arena, tape, &syms, &vars, call_stack_depth)) return 1;
  }

  arena_free(&arena);
  free(toks.items);
  free(syms.items);
  free(vars.items);
  free(customs.items);
  free(machine.items);
  free(options.items);
  free(features.items);
  free(machine_toks.items);
  free(unsupported_features.items);

  #undef COPY_MACHINE_CONSTANT

  return 0;
}
