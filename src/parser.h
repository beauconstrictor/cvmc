#ifndef PARSER_H
#define PARSER_H

#include <stdlib.h>

#include "tokeniser.h"
#include "arena.h"

#define GIVE_ERROR(msg, tok) \
  do { \
    *error = (Error) { \
      .location = (tok).location, \
      .message = msg, \
      .set = true, \
    }; \
    return false; \
  } while (false) \

#define GIVE_ERROR_WITH_LEXEME(msg, tok) \
  do { \
    snprintf(buf, sizeof(buf), msg, (int)(tok).length, (tok).start); \
    *error = (Error) { \
      .location = (tok).location, \
      .message = buf, \
      .set = true, \
    }; \
    return false; \
  } while (false) \

#define PRINT_TOKEN(tok) \
  printf("%s %.*s\n", token_kind_name((tok)->kind), \
      (int)(tok)->length, (tok)->start);

#define VERBOSE(stage, msg) \
  if (verbose) fprintf(stderr, "%s: \t%s\n", (stage), (msg));

typedef struct {
  const char *name;
  size_t length;
  long value;
} Symbol;

typedef struct {
  Symbol *items;
  size_t count;
  size_t capacity;
  bool lookup_ready;
} Symbols;

typedef struct {
    const char *magenta;
    const char *yellow;
    const char *green;
    const char *reset;
    const char *blue;
    const char *cyan;
    const char *bold;
    const char *red;
    const char *dim;
} Colours;

extern const int escapes[256];

bool append_symbol(Symbol sym, Symbols *syms, bool *redefined);
// uses the token's lexeme as the name
bool append_token_symbol(Symbols *syms, Token *tok, long value, bool *redefined);
bool lookup_symbol(const char *s, size_t length, Symbols *syms, long *value);
void sort_symbols(Symbols *syms); // sort the tokens

long read_number(const Token *tok, Error *error);

unsigned char *read_file_bin(Arena *arena, const char *path, size_t *size);
char *read_file(Arena *arena, const char *path);

bool colour_allowed(void);
Colours get_colours(void);

#endif // PARSER_H
