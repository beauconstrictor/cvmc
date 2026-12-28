#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tokeniser.h"
#include "parser.h"
#include "errors.h"
#include "syntax.h"

void highlight_line(const char *line, const char *path) {
  Colours cols = get_colours();

  Tokens toks = {0};
  Error lex_error = {0};

  if (lexer(line, path, &toks, &lex_error)) {
    size_t i = 0;
    size_t col = 0;
    size_t nesting = 0;

    while (line[col]) {
      while (i < toks.count) {
        Token tok = toks.items[i];

        if (tok.kind == TOKEN_STRING) tok.length += 2;
        if (tok.kind == TOKEN_DEFINITION) tok.length += 1;

        size_t start = tok.location.col - 1;
        size_t end = start + tok.length;

        if (col >= end) {
          fputs(cols.reset, stderr);
          i++;
          continue;
        }

        const char *colour = cols.reset;

        if (tok.kind == TOKEN_LSQUARE
            || tok.kind == TOKEN_LBRACE
            || tok.kind == TOKEN_LPARA)
            nesting++;

        switch (tok.kind) {
          case TOKEN_ASSIGN:
          case TOKEN_COLON:
          case TOKEN_ADDR:
          case TOKEN_BYTE:
          case TOKEN_EOF:
            colour = cols.reset;
            break;

          case TOKEN_LSQUARE:
          case TOKEN_RSQUARE:
          case TOKEN_LBRACE:
          case TOKEN_RBRACE:
          case TOKEN_LPARA:
          case TOKEN_RPARA:
            colour = brace_colour(nesting, cols);
            break;

          case TOKEN_STRING:
            colour = cols.green;
            break;
          case TOKEN_DEFINITION:
            colour = cols.cyan;
            break;
          case TOKEN_NUMBER:
          case TOKEN_FLOAT:
            colour = cols.magenta;
            break;
          case TOKEN_REQUIRE:
          case TOKEN_FEATURE:
          case TOKEN_INCLUDE:
          case TOKEN_OPTION:
          case TOKEN_CUSTOM:
          case TOKEN_REGION:
          case TOKEN_IMPORT:
          case TOKEN_STRUCT:
          case TOKEN_EXTEND:
          case TOKEN_STATIC:
          case TOKEN_CONST:
          case TOKEN_ENUM:
          case TOKEN_WORD:
          case TOKEN_TYPE:
          case TOKEN_VAR:
          case TOKEN_AS:
            colour = token_colour(tok.start, tok.length, cols);
        }

        if (tok.kind == TOKEN_RSQUARE
            || tok.kind == TOKEN_RBRACE
            || tok.kind == TOKEN_RPARA)
            nesting++;

        if (col == start)
          fputs(colour, stderr);

        break;
      }

      fputc(line[col++], stderr);
    }

    fputs(cols.reset, stderr);
  } else {
    fputs(line, stderr);
  }

  free(toks.items);
}

void print_error(const Error *error) {
  Colours cols = get_colours();

  fprintf(stderr, "%s%s:%zu:%zu: %serror: %s%s\n", cols.bold,
      error->location.path, error->location.line,
      error->location.col, cols.red, cols.reset, error->message);

  FILE *f = fopen(error->location.path, "r");

  // if we can't show the error line for whatever reason, we just
  // don't bother
  if (f == NULL) {
    fprintf(stderr, "\n");
    return;
  }

  char line[4096];

  for (size_t i = 1; i <= error->location.line; i++) {
    if (fgets(line, sizeof(line), f) == NULL) {
      fclose(f);
      fprintf(stderr, "\n");
      return;
    }
  }

  int col = error->location.col;

  fprintf(stderr, "%5zu%s | %s", error->location.line, cols.dim,
      cols.reset);

  highlight_line(line, error->location.path);
  
  fprintf(stderr, "%s%5s | %s%s%*c%s\n", cols.dim, "", cols.reset,
      cols.yellow, (int)col, '^', cols.reset);

  fclose(f);
}

void check_error(const Error *error) {
  if (error->set) {
    print_error(error);
  } else {
    perror("jalec");
  }
  exit(1);
}

void cli_error(const char *s, const char *binary) {
  Colours cols = get_colours();

  fprintf(stderr, "%s%s%s: %s", cols.red, cols.bold, binary, cols.reset);
  fprintf(stderr, "%s", s);
  fprintf(stderr, "\n");
  exit(1);
}

