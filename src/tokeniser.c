#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdbool.h>

#include "errors.h"

#include "tokeniser.h"

#define LOWER_LETTERS "abcdefghijklmnopqrstuvwxyz"
#define UPPER_LETTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define DIGITS "0123456789"

const char *token_kind_name(TokenKind kind) {
    switch (kind) {
        #define X(name) case TOKEN_##name: return #name;
        TOKEN_TYPES
        #undef X

        default: return "UNKNOWN";
    }
}

bool append_token(Token tok, Tokens *tokens) {
  if (tokens->count < tokens->capacity) {
    tokens->items[tokens->count++] = tok;
    return true;
  }

  size_t new_capa = tokens->capacity;
  new_capa = new_capa > 0 ? new_capa*2 : 1;
  Token *new = realloc(tokens->items, sizeof(Token) * new_capa);
  if (new == NULL) {
    errno = ENOMEM;
    return false;
  }

  tokens->items = new;
  tokens->capacity = new_capa;
  tokens->items[tokens->count++] = tok;

  return true;
}

bool insert_token(Tokens *tokens, size_t index, Token tok) {
  if (index > tokens->count) {
    errno = EINVAL;
    return false;
  }

if (tokens->count == tokens->capacity) {
    size_t new_capa = tokens->capacity ? tokens->capacity * 2 : 1;
    Token *new = realloc(tokens->items, sizeof(Token) * new_capa);
    if (new == NULL) {
      errno = ENOMEM;
      return false;
    }

    tokens->items = new;
    tokens->capacity = new_capa;
  }

  memmove(&tokens->items[index + 1], &tokens->items[index],
    (tokens->count - index) * sizeof(Token));

  tokens->items[index] = tok;
  tokens->count++;

  return true;
}

bool remove_token(Tokens *tokens, size_t index) {
  if (index >= tokens->count) {
    errno = EINVAL;
    return false;
  }

  memmove(&tokens->items[index], &tokens->items[index + 1],
    (tokens->count - index - 1) * sizeof(Token));

  tokens->count--;
  return true;
}

bool isaspace(char c) {
  return c == ',' || isspace((unsigned char)c);
}

bool lexer(const char *s, const char *path, Tokens *toks, Error *error) {
  const char *start = s;
  const char *linestart = s;
  int    line = 1;

  while (*s) {
    if (*s == '\n') {
      line++;
      linestart = s+1;
    }
    if (*s != '\t') {
      s++;
      continue;
    }
    *error = (Error) {
      .location = {
        .path = path,
        .line = line,
        .col = s - linestart + 1,
      },
      .message = "tabs are not allowed in source",
      .set = true,
    };
    return false;
  }

  s = start;
  linestart = s;
  line = 1;

  #define FLUSH_TOK(type) \
    do { \
      if (start < s)  { \
        Token tok = (Token) { \
          .kind = type, \
          .start = start, \
          .length = s - start, \
          .location = { \
            .path = path, \
            .line = line, \
            .col = start - linestart + 1, \
          } \
        }; \
        if (!append_token(tok, toks)) return false; \
      } \
      start = s; \
    } while (false)
  #define FLUSH_WITH_BRACK(type) \
    do { \
      if (start < s) FLUSH_TOK(TOKEN_WORD); \
      Token tok = (Token) { \
        .kind = TOKEN_##type, \
        .start = s, \
        .length = 1, \
          .location = { \
            .path = path, \
            .line = line, \
            .col = s- linestart + 1, \
          } \
        }; \
      start = s + 1; \
      if (!append_token(tok, toks)) return false; \
    } while (false)

  #define EXHAUST(func) \
    do { \
      while (func((unsigned char)*++s)) {} \
    } while (false)

  #define EXHAUST_UNTIL(chrs) \
    do { \
      while (!strchr(chrs, *++s)) {} \
    } while (false)

  #define EXHAUST_CHRS(chrs) \
    do { \
      while (strchr(chrs, *++s)) {} \
    } while (false)

  #define SPECIAL_WORD(name, kind) \
      if (start == s && strncmp(s, name " ", sizeof(name)) == 0) { \
        s += sizeof(name); \
        FLUSH_TOK(kind); \
        toks->items[toks->count-1].length -= 1; /* remove the space */ \
        continue; \
      }

  int comment_level = 0;
  bool single_line_comment = false;

  while (*s) {
    if (*s == '<' && !single_line_comment) {
      if (comment_level == 0) FLUSH_TOK(TOKEN_WORD);
      comment_level++;
    }

    if (*s == '>' && !single_line_comment) {
      if (comment_level == 0) {
        *error = (Error) {
          .location = {
            .line = line,
            .col = s - linestart + 1,
            .path = path,
          },
          .message = "unexpected '>' outside of comment",
          .set = true,
        };
        return false;
      }
      comment_level--;
    }

    if (!single_line_comment && comment_level == 0
        && s[0] == '-' && s[1] == '-')
      single_line_comment = true;

    if (comment_level > 0 || single_line_comment || *s == '>') {
      if (*s == '\n') {
        line++;
        linestart = s + 1;
        if (single_line_comment)
          single_line_comment = false;
      }
      s++;
      start = s;
      continue;
    };

    if (*s == '{') FLUSH_WITH_BRACK(LBRACE);
    if (*s == '}') FLUSH_WITH_BRACK(RBRACE);
    if (*s == '(') FLUSH_WITH_BRACK(LPARA);
    if (*s == ')') FLUSH_WITH_BRACK(RPARA);
    if (*s == '[') FLUSH_WITH_BRACK(LSQUARE);
    if (*s == ']') FLUSH_WITH_BRACK(RSQUARE);

    if (*s == '=') FLUSH_WITH_BRACK(ASSIGN);
    if (*s == '&') FLUSH_WITH_BRACK(ADDR);

    if (*s == '\n') {
      FLUSH_TOK(TOKEN_WORD);
      line++;
      linestart = s + 1;
      start = s + 1;
      s++;
      continue;
    } if (isaspace(*s)) {
      FLUSH_TOK(TOKEN_WORD);
      start = s + 1;
    } else if (s[0] == '0' && s[1] == 'x' && start == s) {
      s++;
      EXHAUST_CHRS("0123456789abcdefABCDEF");
      FLUSH_TOK(TOKEN_NUMBER);
      continue;
    } else if (s[0] == '0' && s[1] == 'b' && start == s) {
      s++;
      EXHAUST_CHRS("01");
      FLUSH_TOK(TOKEN_NUMBER);
      continue;
    } else if ((isdigit((unsigned char)*s)
        || (*s == '-' && isdigit((unsigned char)s[1])))
        && start == s) {
      if (*s == '-') s++;

      while (isdigit((unsigned char)*s)) s++;

      bool is_float = false;
      if (*s == '.' && isdigit((unsigned char)s[1])) {
        is_float = true;
        s++;
        while (isdigit((unsigned char)*s)) s++;
      }

      FLUSH_TOK(is_float ? TOKEN_FLOAT : TOKEN_NUMBER);
      continue;
    } else if ((*s == '\'' && s[1] == '\\' && s[2] == 'x'
        && isxdigit((unsigned char)s[3])
        && isxdigit((unsigned char)s[4]) && s[5] == '\'')
    || (*s == '\'' && s[1] && s[2] == '\'')
    || (*s == '\'' && s[1] == '\\' && s[2] && s[3] == '\'')) {
      EXHAUST_UNTIL("'");
      s++;
      FLUSH_TOK(TOKEN_NUMBER);
      continue;
    } else if (*s == ':'
        && (isalnum((unsigned char)s[1]) || s[1] == '_')
        && start == s) {
      EXHAUST_CHRS(UPPER_LETTERS LOWER_LETTERS DIGITS "-_.*");
      start++;
      FLUSH_TOK(TOKEN_DEFINITION);
      continue;
    } else if (s[0] == '"' && s[1] == '"' && start == s) {
        Token tok = (Token) {
          .kind = TOKEN_STRING,
          .start = "",
          .length = 0,
          .location = {
            .path = path,
            .line = line,
            .col = start - linestart + 1,
          }
        };
        if (!append_token(tok, toks)) return false;
        s += 2;
        start = s;
        continue;
    } else if (*s == '"' && start == s) {
      while (true) {
        s++;

        if (*s == '\n') {
          line++;
          linestart = s + 1;
        }

        if (s[-1] != '\\' && *s == '"') break;
        if (*s == '\0') {
          *error = (Error) {
            .location = {
              .line = line,
              .col = s - linestart + 1,
              .path = path,
            },
            .message = "unterminated string literal",
            .set = true,
          };
          return false;
        }
      }

      start++;
      FLUSH_TOK(TOKEN_STRING);
      start++; // move past final quote
      s++;
      continue;
    }

    if (*s == ':') FLUSH_WITH_BRACK(COLON);

    SPECIAL_WORD(REQUIRE_WORD, TOKEN_REQUIRE);
    SPECIAL_WORD(FEATURE_WORD, TOKEN_FEATURE);
    SPECIAL_WORD(INCLUDE_WORD, TOKEN_INCLUDE);
    SPECIAL_WORD(CUSTOM_WORD, TOKEN_CUSTOM);
    SPECIAL_WORD(OPTION_WORD, TOKEN_OPTION);
    SPECIAL_WORD(REGION_WORD, TOKEN_REGION);
    SPECIAL_WORD(IMPORT_WORD, TOKEN_IMPORT);
    SPECIAL_WORD(EXTEND_WORD, TOKEN_EXTEND);
    SPECIAL_WORD(STRUCT_WORD, TOKEN_STRUCT);
    SPECIAL_WORD(STATIC_WORD, TOKEN_STATIC);
    SPECIAL_WORD(CONST_WORD, TOKEN_CONST);
    SPECIAL_WORD(TYPE_WORD, TOKEN_TYPE);
    SPECIAL_WORD(ENUM_WORD, TOKEN_ENUM);
    SPECIAL_WORD(VAR_WORD, TOKEN_VAR);
    SPECIAL_WORD(AS_WORD, TOKEN_AS);

    s++;
  }

  if (comment_level) {
    *error = (Error) {
      .location = {
        .line = line,
        .col = s - linestart + 1,
        .path = path,
      },
      .message = "unterminated comment",
      .set = true,
    };
    return false;
  }

  if (start < s) FLUSH_TOK(TOKEN_WORD);

  append_token((Token) {
    .kind = TOKEN_EOF,
    .start = "EOF",
    .length = 3,
    .location = (Location) {
      .line = line,
      .col = s - linestart + 1,
      .path = path,
    }
  }, toks);

  #undef FLUSH_TOK
  #undef FLUSH_WITH_BRACK
  #undef EXHAUST
  #undef EXHAUST_UNTIL

  return true;
}

void delexer(Tokens *toks, FILE *f) {
  int nesting = 0;
  bool declaration = false;

  for (size_t i = 0; i < toks->count; i++) {
    Token tok = toks->items[i];

    Token next;
    bool has_next = i < toks->count-1;
    if (has_next) {
      next = toks->items[i+1];
    }

    #define PRINT_NESTING() \
      do { \
        for (int x = 0; x < nesting; x++) { \
          fprintf(f, "  "); \
        } \
      } while (false)

    switch (tok.kind) {
      case TOKEN_DEFINITION: {
      } break;

      case TOKEN_BYTE: {
        fprintf(f, "_%.*s ", (int)tok.length, tok.start);
      } break;

      case TOKEN_COLON:
      case TOKEN_ASSIGN: {
        fprintf(f, "%.*s ", (int)tok.length, tok.start);
        declaration = true;
      } break;

      case TOKEN_ADDR: {
        fprintf(f, "&");
      } break;

      case TOKEN_STRING: {
        fprintf(f, "\"%.*s\" ", (int)tok.length, tok.start);
      } break;

      case TOKEN_LBRACE: {
        nesting++;
        fprintf(f, "{");

        if (has_next && next.kind == TOKEN_DEFINITION)
          fprintf(f, ":%.*s", (int)next.length, next.start);

        fprintf(f, "\n");
        PRINT_NESTING();
      } break;

      case TOKEN_RBRACE: {
        fprintf(f, "\n");
        nesting--;
        PRINT_NESTING();
        fprintf(f, "} ");
      } break;

      default: {
        fprintf(f, "%.*s ", (int)tok.length, tok.start);
      } break;
    }

    if (declaration && tok.kind != TOKEN_ASSIGN
        && tok.kind != TOKEN_COLON) {
      fprintf(f, "\n");
      PRINT_NESTING();
      declaration = false;
    }
  }
}
