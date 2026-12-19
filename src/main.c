#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <limits.h>

#include "config.h"
#include "parser.h"
#include "tokeniser.h"
#include "assembler.h"
#include "simulator.h"
#include "desugarer.h"

#include "defs.h"

/*
 * TODO:  remove duplicated subroutines (by content, not name)
 * TODO:  add 'include "file" as name to make a definition containing
 *        inline bytes of a binary (or not) file
 * TODO:  make float operations more precise
 * TODO:  order-independent struct definitions
 * FIXME: there is a memory leak if you get a throw in the simulator
 * TODO:  come up with some ingenious way to keep syntax.c and
 *        cvm.vim in sync
 * TODO:  make str.cpy throw if the buffer is too small (or truncate)
 * TODO:  somehow implement a variadic function called bind that
 *        takes a function pointer and a series of stack arguments
 *        and returns a new (dynamically allocated, so must be freed)
 *        function pointer that calls the original function but
 *        automatically pushes those stack arguments first.
 *
 * before v1.0.0:
 *
 * TODO:  implement a proper first-fit allocator in heap
 * TODO:  local variables inside anonymous blocks should create their
 *        own stack frames, and then increment all the offsets for
 *        locals from outer scopes during the duration of that scope
 *        by the size of the new stack frame
 * TODO:  allow hexadecimal escapes
 */

#define USAGE "Usage: %s [OPTION]... [MODE] FILE \n" \
              "Try passing '-h' for more information.\n"

#define HELP "Usage: %s [OPTION]... [MODE] FILE \n" \
             "Compile CVM programs.\n" \
             "\n" \
             "Options:\n" \
             "\t-h     Show this message and exit\n" \
             "\t-v     Show version number and license information\n" \
             "\t-V     Enable ouptut\n" \
             "\t-t     When displaying IR, format as raw tokens\n" \
             "\t-s:    File to write a table of symbols values, sizes and lengths and assembled function addresses to\n" \
             "\t-o:    File to write binary/IR to\n" \
             "\t-d     Debugger's maximum call stack depth\n" \
             "\t-m:    Machine definition file to use. Defaults to S6 if unspecified.\n" \
             "Modes:\n" \
             "\t-l     Stop compilation after lexing\n" \
             "\t-pX    Stop compilation after a specific desugaring stage (0 for all)\n" \
             "\t-r     Run program after compilation\n" \
             "\n" \
             "Built-in definitions:\n" \
             "\t's6'  Targets the Ozpex S6\n" \
             "\n" \
             "Use '-' in place of paths to use the standard output.\n" \

#define VERSION "%s (Compact Virtual Machine Compiler) version 0.1.0\n" \
                "Licensed under the FOSS MIT license.\n" \
                "\n" \
                "Written by Beau Constrictor; see\n" \
                "<https://github.com/beauconstrictor/cvmc>\n"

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

Symbols load_machine_definition(Arena *arena, const char *path, const char *binary) {
  char *s;

  if (strcmp(path, "s6") == 0) {
    s = arena_alloc(arena, src_machine_s6_txt_len+1);
    memcpy(s, src_machine_s6_txt, src_machine_s6_txt_len);
    s[src_machine_s6_txt_len] = '\0';
  } else {
    s = read_file(arena, path);
    if (s == NULL)
      cli_error("unable to read machine definition", binary);
  }

  return read_config(arena, s);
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
  Symbols machine = {0};
  bool machine_specified = false;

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
        machine = load_machine_definition(&arena, optarg, argv[0]);
        machine_specified = true;
      } break;
    }
  }

  if (!machine_specified)
    machine = load_machine_definition(&arena, "s6", argv[0]);

  if (!lookup_symbol("code", 4, &machine, NULL))
    cli_error("machine definition missing required range: code", argv[0]);
  if (!lookup_symbol("data", 4, &machine, NULL))
    cli_error("machine definition missing required range: data", argv[0]);

  for (size_t i = 0; i < machine.count; i++) {
    Symbol sym = machine.items[i];
    if ((sym.length == 4 && !memcmp(sym.name, "code", 4)) ||
        (sym.length == 4 && !memcmp(sym.name, "data", 4)) ||
        (sym.length == 4 && !memcmp(sym.name, "heap", 4)) ||
        (sym.length == 6 && !memcmp(sym.name, "locals", 6)))
      continue;

    if (sym.value < 0x00 | sym.value > 0xff)
      cli_error("opcodes for custom instructions must be in the range 0x00-0xff", argv[0]);
    bool redefined;
    append_symbol(sym, &custom_opcodes, &redefined);
    if (redefined)
      cli_error("duplicate custom instruction instruction definitions are not allowed", argv[0]);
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

  Symbols vars = {0};

  COPY_MACHINE_CONSTANT("locals", "__call-stack-size")
  COPY_MACHINE_CONSTANT("heap",   "__heap-size")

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
        verbose, &machine))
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
  free(machine.items);

  #undef COPY_MACHINE_CONSTANT

  return 0;
}
