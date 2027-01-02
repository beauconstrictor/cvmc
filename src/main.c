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

#define USAGE "Usage: %s [OPTION]... [MODE] FILE \n" \
              "Try passing '-h' for more information."

#define HELP "Usage: %s [OPTION]... [MODE] FILE \n" \
             "Compile Jalec (.jlec) programs.\n" \
             "\n" \
             "Options:\n" \
             "\t-h         Show this message and exit.\n" \
             "\t-v         Show version number and license information.\n" \
             "\t-V         Enable ouptut.\n" \
             "\t-t         When displaying IR, format as raw tokens.\n" \
             "\t-s:        File to write a table of symbols values, sizes and lengths and assembled function addresses to.\n" \
             "\t-o:        File to write binary/IR to.\n" \
             "\t-d         Set simulator's maximum call stack depth.\n" \
             "\t-m:        Machine definition file to use. Defaults to 'sim' if unspecified.\n" \
             "Modes:\n" \
             "\t-l         Stop compilation after lexing.\n" \
             "\t-pX        Stop compilation after a specific desugaring stage (0 for all).\n" \
             "\t-r         Run program after compilation, in the built-in VM.\n" \
             "\t-no:       Disable an optional feature to reduce binary size.\n" \
             "\t-i         Count total executed instructions when built-in VM exits.\n" \
             "\n" \
             "Built-in definitions:\n" \
             "\t'sim'      Targets the built-in VM implementation.\n" \
             "\t's6'       Targets the Ozpex S6's VM implementation.\n" \
             "\t'ref'      Targets any of the included reference VMs.\n" \
             "\n" \
             "Optiona lfeatures:\n" \
             "\t'nostdlib' Compile without the stdlib. All locals must be static, and '__start' is the entry point, not 'main'.  \n" \
             "\n" \
             "Use '-' in place of paths to use the standard output.\n" \

#define VERSION "%s (Jalec Compiler) version 0.5.0\n" \
                "Licensed under the open-source MIT license.\n" \
                "\n" \
                "Written by Beau Constrictor; see\n" \
                "<https://beauconstrictor.com/jalec>\n"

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
  bool nostdlib   = false;
  bool count_inst = false;
  int pp_stage   = 0;
  size_t call_stack_depth = DEFAULT_CALL_STACK_DEPTH;
  Symbols extra_opcodes = {0};
  char *machine_path = NULL;

  while ((opt = getopt(argc, argv, "hvo:tp:ld:rs:m:Vn:i")) != -1) {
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
      case 'n': {
        if (strcmp(optarg, "ostdlib") == 0)
          nostdlib = true;
        else
          cli_error(USAGE, argv[0]);
      } break;
      case 'i': {
        count_inst = true;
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

  if (count_inst && mode != MODE_INTERPRET)
    cli_error("'-i' option requires '-r'", argv[0]);

  Symbols unsupported_features = {0};
  Symbols features = {0};
  Symbols machine = {0};
  Symbols options = {0};
  Symbols customs = {0};
  Symbols vars = {0};

  VERBOSE("machine", "reading machine definition...");

  if (mode == MODE_INTERPRET && machine_path != NULL)
    cli_error("cannot specify a machine definition with '-m' when '-r' is set", argv[0]);

  if (machine_path == NULL)
    machine_path = "sim";

  if (!read_machine_definition(&arena, machine_path, &machine,
        &unsupported_features, &features, &vars, &options, &customs,
        &error, &extra_opcodes))
    check_error(&error);

  long heap_size;
  lookup_symbol("heap-size", sizeof("heap-size")-1, &vars, &heap_size);

  if (heap_size < 0)
    cli_error("negative heap sizes are not allowed", argv[0]);
  if (heap_size > 65280)
    cli_error("heap sizes greater than 65280 are not allowed", argv[0]);

  Symbols imported = {0};

  if (!desugar(&arena, &toks, &vars, &error, pp_stage, verbose,
        &machine, &imported, nostdlib)) check_error(&error);
  if (mode == MODE_PREPROCESS) {
    show_ir(&toks, mode, raw_tokens, dump_syms, argv[0], verbose);
    return 0;
  }

  if (!verify_syntax(&toks, &error, &extra_opcodes)) check_error(&error);

  Symbols syms = {0};
  FILE *out = get_handle(output, argv[0], false);

  if (!assemble(&arena, out, &syms, &vars, &toks, &error, &extra_opcodes,
        verbose, &machine, &unsupported_features, &imported, nostdlib))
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
    fprintf(syms_out, "\n");
    dump_symbols(&extra_opcodes, syms_out);
  }
  
  if (out != stdout) fclose(out);

  if (mode == MODE_INTERPRET) {
    char *tape = read_file(&arena, output);
    if (tape == NULL) cli_error("no such file", argv[0]);
    if (!simulate(&arena, tape, &syms, &vars, call_stack_depth,
          count_inst)) return 1;
  }

  arena_free(&arena);
  free(toks.items);
  free(syms.items);
  free(vars.items);
  free(customs.items);
  free(machine.items);
  free(options.items);
  free(features.items);
  free(imported.items);
  free(unsupported_features.items);

  #undef COPY_MACHINE_CONSTANT

  return 0;
}
