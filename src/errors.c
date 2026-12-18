#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tokeniser.h"
#include "parser.h"
#include "errors.h"
#include "syntax.h"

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

  Tokens toks = {0};
  Error lex_error = {0};

  fprintf(stderr, "%5zu%s | %s", error->location.line, cols.dim,
      cols.reset);

  if (lexer(line, error->location.path, &toks, &lex_error)) {
    size_t i = 0;
    size_t col = 0;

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

        const char *colour;
        if (tok.kind == TOKEN_STRING)
          colour = cols.green;
        else if (tok.kind == TOKEN_DEFINITION)
          colour = cols.cyan;
        else
          colour = token_colour(tok.start, tok.length, cols);

        if (col == start) fputs(colour, stderr);

        break;
      }

      fputc(line[col++], stderr);
    }
  } else {
    fputs(line, stderr);
  }
  
  fprintf(stderr, "%s%5s | %s%s%*c%s\n", cols.dim, "", cols.reset,
      cols.yellow, (int)col, '^', cols.reset);

  free(toks.items);
  fclose(f);
}

void check_error(const Error *error) {
  if (error->set) {
    print_error(error);
  } else {
    perror("cvmc");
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

