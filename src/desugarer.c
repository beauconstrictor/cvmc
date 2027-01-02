/*
 * desugaring steps:
 *
 * 1.        deimportation: insert the contents of imported files
 * 2.      descopification: give all variables global names from their positions
 * 3.      desymbolisation: remove constants (resolve to their values)
 * 4.        deenumeration: replace all enum statements with consts
 * 5.       detypification: replace all type declarations with structs
 * 6.          destruction: replace all struct statements with consts and definitions
 * 7.   deparenthesisation: convert prefix expressions to postfix
 * 8.          deinclusion: create definitions for all included fuiles
 * 9.     deliteralisation: convert wide literals to blocks containing immediate bytes
 * 10.  dereflectification: evaluate compile-time reflection expressions
 * 11.     deglobalisation: statically allocate spaces for global variables
 * 12.   deanonymification:  extract nested anonymous blocks into the global scope
 * 13.      delocalisation: introduce stack frames for local variables
 */

#include <stdio.h>
#include <ctype.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <libgen.h>
#include <stdbool.h>

#include "tokeniser.h"
#include "assembler.h"
#include "parser.h"
#include "errors.h"
#include "data.h"

#include "desugarer.h"

struct Blocks {
  Tokens *items;
  size_t count;
  size_t capacity;
};

bool append_block(Tokens block, struct Blocks *blocks) {
  if (blocks->count < blocks->capacity) {
    blocks->items[blocks->count++] = block;
    return true;
  }

  size_t new_capa = blocks->capacity;
  new_capa = new_capa > 0 ? new_capa*2 : 1;
  Tokens *new = realloc(blocks->items, sizeof(Tokens) * new_capa);
  if (new == NULL) return false;

  blocks->items = new;
  blocks->capacity = new_capa;
  blocks->items[blocks->count++] = block;

  return true;
}

bool is_declaration(TokenKind kind) {
  return kind == TOKEN_EXTEND
      || kind == TOKEN_STRUCT
      || kind == TOKEN_CONST
      || kind == TOKEN_ENUM
      || kind == TOKEN_TYPE
      || kind == TOKEN_VAR
      || kind == TOKEN_AS;
}

bool namespace(Arena *arena, Tokens *toks, const char *namespace, size_t len) {
  if (strlen(namespace) == 0) return true;

  Symbols syms = {0};

  size_t nesting = 0;

  for (size_t i = 0; i < toks->count; i++) {
    Token *tok = toks->items + i;
    Token *name = NULL;

    if (tok->kind == TOKEN_LBRACE) nesting++;
    if (tok->kind == TOKEN_RBRACE) nesting--;

    if (nesting > 0 && tok->kind != TOKEN_DEFINITION) continue;

    if (tok->kind == TOKEN_IMPORT) {
      i++;
      continue;
    }

    if (tok->kind == TOKEN_DEFINITION)
      name = tok;
    else if (is_declaration(tok->kind) && tok->kind != TOKEN_EXTEND
        && i + 1 < toks->count)
          name = &toks->items[i + 1];
    else
      continue;

    char *prefix = arena_sprintf(arena, "%.*s.", (int)len, namespace);
    size_t prefix_len = strlen(prefix);
    
    if (name->length > prefix_len)
      if (strncmp(prefix, name->start, prefix_len) == 0)
        continue;

    append_token_symbol(&syms, name, 0, NULL);
    char *namespaced = arena_sprintf(arena, "%s%.*s", prefix,
        (int)name->length, name->start);
    if (namespaced == NULL) return false;
    name->start = namespaced;
    name->length = strlen(namespaced);
  }


  for (size_t i = 0; i < toks->count; i++) {
    Token *tok = toks->items + i;

    if (tok->kind != TOKEN_WORD) continue;
    if (!lookup_symbol(tok->start, tok->length, &syms, NULL)) continue;

    char *namespaced = arena_sprintf(arena, "%.*s.%.*s", (int)len,
        namespace, (int)tok->length, tok->start);
    if (namespaced == NULL) return false;
    tok->start = namespaced;
    tok->length = strlen(namespaced);
  }

  free(syms.items);

  return true;
}

bool deparenthesise(Tokens *toks, Error *error) {
  Tokens prefix_words = {0};
  
  size_t i = 0;

  int nesting = 0;

  while (i < toks->count) {
    Token tok = toks->items[i];

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;
    if (nesting == 0) continue;;

    if (tok.kind == TOKEN_LPARA) {
      if (i + 1 >= toks->count)
        GIVE_ERROR("expected word after '('", tok);

      if (!append_token(toks->items[i+1], &prefix_words)) return false;
      if (!remove_token(toks, i)) return false;
      if (!remove_token(toks, i)) return false;
      i--;
    } else if (tok.kind == TOKEN_RPARA) {
      if (!remove_token(toks, i--)) return false;
      if (prefix_words.count == 0)
        GIVE_ERROR("unexpected ')'", tok);

      Token word = prefix_words.items[prefix_words.count - 1];
      if (word.kind != TOKEN_WORD)
        GIVE_ERROR("expected word after '('", word);

      if (!remove_token(&prefix_words, prefix_words.count - 1))
        return false;
      if (!insert_token(toks, i+1, word)) return false;

      i += 2;
    } else {
      i++;
    }
  }

  if (prefix_words.count > 0) {
    Token location = prefix_words.items[prefix_words.count - 1];
    GIVE_ERROR("unterminated parenthesis", location);
  }

  free(prefix_words.items);

  return true;
}

const char *parse_float(const char *s, int *mantissa, int *exponent) {
  const char *start = s;

  bool significant = false;
  bool any_digit = false;
  bool negative = false;
  bool decimal = false;

  if (*s == '-') {
    negative = true;
    s++;
  }

  int digits = 0;
  int value = 0;
  int exp = 0;

  while ((isdigit((unsigned char)*s) || (*s == '.' && !decimal))) {
    if (*s == '.') {
      decimal = true;
    } else {
      any_digit = true;
      int digit = *s - '0';

      if (!significant && digit != 0)
        significant = true;

      if (significant && digits < 4) {
        value = value * 10 + digit;
        digits++;

        if (decimal) exp--;
      } else if (significant) {
        if (!decimal) exp++;
      } else if (decimal) {
        exp--;
      }
    }

    s++;
  }

  if (any_digit) {
    while (digits > 0 && digits < 4) {
      value *= 10;
      digits++;
      exp--;
    }

    *mantissa = negative ? -value : value;
    *exponent = exp;
  } else {
    s = start;
  }

  return s;
}

bool deliteralise(Arena *arena, Tokens *toks, Error *error) {
  int nesting = 0;

  for (size_t i = 0; i < toks->count; i++) {
    Token tok = toks->items[i];

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;
    if (nesting == 0) continue;;

    switch (tok.kind) {
      case TOKEN_FLOAT: {
        if (!insert_token(toks, i++, (Token) {
            .kind = TOKEN_LBRACE,
            .start = "{",
            .length = 1,
            .location = tok.location,
        })) return false;

        int mantissa;
        int exponent;

        const char *end = parse_float(tok.start, &mantissa, &exponent);
        size_t len = end - tok.start;

        if (len != tok.length) {
          *error = (Error) { \
            .location = {
              .path = tok.location.path,
              .line = tok.location.line,
              .col = tok.location.col + end - tok.start,
            },
            .message = "unexpected trailing garbage after float literal",
            .set = true,
          };
          return false;
        }

        const char *man_hi = arena_sprintf(arena, "%d", mantissa >> 8);
        const char *man_lo = arena_sprintf(arena, "%d", mantissa & 0xff);
        const char *exp_hi = arena_sprintf(arena, "%d", exponent >> 8);
        const char *exp_lo = arena_sprintf(arena, "%d", exponent & 0xff);

  
        #define EMIT_BYTE(val) \
          if (!insert_token(toks, i++, (Token) { \
              .kind = TOKEN_BYTE, \
              .start = (val), \
              .length = strlen((val)), \
              .location = tok.location, \
          })) return false

        EMIT_BYTE(man_hi);
        EMIT_BYTE(man_lo);
        EMIT_BYTE(exp_hi);
        EMIT_BYTE(exp_lo);

        #undef EMIT_BYTE

        if (!insert_token(toks, i++, (Token) {
            .kind = TOKEN_RBRACE,
            .start = "}",
            .length = 1,
            .location = tok.location,
        })) return false;

        if (!remove_token(toks, i--)) return false;
      } break;

      case TOKEN_STRING: {
        if (!insert_token(toks, i++, (Token) {
            .kind = TOKEN_LBRACE,
            .start = "{",
            .length = 1,
            .location = tok.location,
        })) return false;

        if (!remove_token(toks, i--)) return false;

        const char *s = tok.start;
        bool in_escape = false;

        while (s < tok.start + tok.length) {
          char *num = arena_alloc(arena, 4);
          if (num == NULL) return false;

          char c = *s;

          if (c == '\\' && !in_escape) {
            in_escape = true;
            s++;
            continue;
          }

          if (in_escape && c == 'x') {
            if (!isxdigit(s[1]) || !isxdigit(s[2])) {
              *error = (Error) {
                .location = {
                  .line = tok.location.line,
                  .col = tok.location.col + s - tok.start + 1,
                  .path = tok.location.path,
                },
                .message = "expected hexadecimal escape",
                .set = true,
              };
              return false;
            }
            c = strtol(s+1, NULL, 16);
            s += 2;
            in_escape = false;
          } else if (in_escape) {
            c = escapes[(unsigned char)c];
            if (c == 0) {
              static char err_msg[256];
              snprintf(err_msg, sizeof(err_msg), "invalid escape sequence: '\\%c'", *s);
              *error = (Error) {
                .location = {
                  .line = tok.location.line,
                  .col = tok.location.col + s - tok.start,
                  .path = tok.location.path,
                },
                .message = err_msg,
                .set = true,
              };
              return false;
            }
            if (c == -1) c = 0;
            in_escape = false;
          }

          int len = snprintf(num, 4, "%d", c);

          if (!insert_token(toks, ++i, (Token) {
              .kind = TOKEN_BYTE,
              .start = num,
              .length = len,
              .location = tok.location,
          })) return false;
          s++;
        }

        assert(OPCODE_RET == 0x00); // as long as the implicit return at
                                    // the end of all blocks is opcode 0,
                                    // then it serves as an automatic
                                    // null-terminator, so we don't need
                                    // to add one

        if (!insert_token(toks, ++i, (Token) {
            .kind = TOKEN_RBRACE,
            .start = "}",
            .length = 1,
            .location = tok.location,
        })) return false;
      } break;

      default: break;
    }
    
  }

  return true;
}

bool descopify(Arena *arena, Tokens *toks, Error *error, size_t start,
    const char *initial_prefix, bool is_nested) {
  static char buf[256];

  char prefix[1024] = "";

  if (toks->count > start && toks->items[start].kind == TOKEN_DEFINITION) {
    Token tok = toks->items[start];
    snprintf(prefix, sizeof(prefix), "%s%s%.*s", initial_prefix,
        strlen(initial_prefix) ? "." : "",
        (int)tok.length, tok.start);
  } else if (is_nested) {
    snprintf(prefix, sizeof(prefix), "%s." SCOPE_PREFIX "%zu", initial_prefix, start);
  }

  Symbols syms = {0};
  Symbols shadowed = {0};

  int nesting = 0;

  // gathers all definitions in the scope and prefixes the name with
  // the scope's name. then substitutes this new name to all
  // references of the variable, except where a variable with the same
  // name has been defined in a descendant scope that that reference
  // is in. then recursively processes all nested scopes.

  for (size_t i = start; i < toks->count; i++) {
    Token *tok = toks->items + i;

    bool has_next = toks->count > i+1;
    Token *next;
    if (has_next) next = toks->items + i+1;

    bool has_prev = i > 0;
    Token *prev;
    if (has_prev) prev = toks->items + i-1;

    if (tok->kind == TOKEN_LBRACE) nesting++;
    if (tok->kind == TOKEN_RBRACE) nesting--;

    if (nesting < 0) break;
    if (nesting == 0) shadowed = (Symbols){0};

    if (tok->kind == TOKEN_VAR && nesting == 0
        && has_next && next->kind == TOKEN_WORD) {
      bool redefined = false;
      if (!append_token_symbol(&syms, next, 0, &redefined)) return false;
      if (redefined)
        GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", *next);

      if (is_nested) {   
        char *prefixed = arena_sprintf(arena, "%s.%.*s", prefix,
            (int)next->length, next->start);
        if (prefixed == NULL) return false;
        next->length = strlen(prefixed);
        next->start  = prefixed;
      }

      i++;
    } else if (tok->kind == TOKEN_WORD
        && lookup_symbol(tok->start, tok->length, &syms, NULL)
        && strlen(prefix) > 0) {

      if (has_prev && prev->kind == TOKEN_VAR) {
        bool redefined = false;
        if (!append_token_symbol(&shadowed, tok, 0, &redefined)) return false;
        if (redefined)
          GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", *tok);
        continue;
      } else if (lookup_symbol(tok->start, tok->length, &shadowed, NULL)) {
        continue;
      }

      char *prefixed = arena_sprintf(arena, "%s.%.*s", prefix, (int)tok->length, tok->start);
      if (prefixed == NULL) return false;
      tok->length = strlen(prefixed);
      tok->start  = prefixed;
    }
  }

  nesting = 0;

  for (size_t i = start; i < toks->count; i++) {
    Token tok = toks->items[i];

    if (tok.kind == TOKEN_LBRACE)
      nesting++;
    if (tok.kind == TOKEN_RBRACE)
      nesting--;
    if (nesting < 0) break;

    if (tok.kind != TOKEN_LBRACE) continue;
    if (nesting == 1)
      if (!descopify(arena, toks, error, i+1, prefix, true)) return false;
  }

  free(syms.items);
  free(shadowed.items);

  return true;
}

bool substitute(Arena *arena, Tokens *toks, Symbols *syms) {
  for (size_t i = 0; i < toks->count; i++) {
    Token tok = toks->items[i];

    if (tok.kind != TOKEN_WORD) continue;

    bool has_prev = i > 0;
    if (has_prev) {
      Token prev = toks->items[i-1];
      if (is_declaration(prev.kind) || prev.kind == TOKEN_IMPORT) continue;
    }

    long value;
    if (!lookup_symbol(tok.start, tok.length, syms, &value)) continue;

    char *s = arena_sprintf(arena, "%ld", value);
    if (s == NULL) return false;

    if (!remove_token(toks, i)) return false;
    if (!insert_token(toks, i, (Token) {
        .kind = TOKEN_NUMBER,
        .start = s,
        .length = strlen(s),
        .location = tok.location,
    })) return false;
  }
  
  return true;
}

bool verify_symbol_name(Token *tok, Error *error) {
  if (memchr(tok->start, '@', tok->length))
    GIVE_ERROR("'@' is not allowed in symbol names", *tok);
  if (memchr(tok->start, '#', tok->length))
    GIVE_ERROR("'#' is not allowed in symbol names", *tok);
  if (memchr(tok->start, '$', tok->length))
    GIVE_ERROR("'$' is not allowed in symbol names", *tok);

  return true;
}

bool add_variable_sizes(Arena *arena, Symbols *syms, const char *name,
    size_t width, size_t size, size_t length) {
  char *width_name = arena_sprintf(arena, "@%s", name);
  char *size_name = arena_sprintf(arena, "#%s", name);
  char *len_name = arena_sprintf(arena, "$%s", name);

  bool redefined = false;
  append_symbol((Symbol) {
    .name = width_name,
    .length = strlen(width_name),
    .value = width,
  }, syms, &redefined);
  append_symbol((Symbol) {
    .name = size_name,
    .length = strlen(size_name),
    .value = size,
  }, syms, NULL);
  append_symbol((Symbol) {
    .name = len_name,
    .length = strlen(len_name),
    .value = length,
  }, syms, NULL);

  return !redefined;
}

bool read_var_declaration(Tokens *toks, size_t i, Error *error,
    Token *lval, Token *rval, size_t *_width, size_t *_size,
    size_t *_length, bool destroy, size_t *tok_count) {
  bool is_array = false;

  if (toks->count >= i + 7
   && toks->items[i+1].kind == TOKEN_WORD
   && toks->items[i+2].kind == TOKEN_LSQUARE
   && toks->items[i+3].kind == TOKEN_NUMBER
   && toks->items[i+4].kind == TOKEN_RSQUARE
   && toks->items[i+5].kind == TOKEN_COLON
   && toks->items[i+6].kind == TOKEN_NUMBER)
    is_array = true;
  
  if (!is_array) {
    if (toks->count < i + 4)
      GIVE_ERROR("expected declaration after " VAR_WORD, toks->items[i+0]);
    if (toks->items[i+1].kind != TOKEN_WORD)
      GIVE_ERROR("expected declaration after " VAR_WORD, toks->items[i+1]);
    if (toks->items[i+2].kind != TOKEN_COLON)
      GIVE_ERROR("expected declaration after " VAR_WORD, toks->items[i+2]);
    if (toks->items[i+3].kind != TOKEN_NUMBER)
      GIVE_ERROR("expected declaration after " VAR_WORD, toks->items[i+3]);
  }

  *lval = toks->items[i+1];
  *rval = is_array ? toks->items[i+6] : toks->items[i+3];

  if (!verify_symbol_name(lval, error)) return false;

  long width = read_number(rval, error);
  long length = 1;

  if (error->set) return false;
  if (is_array) {
    length = read_number(&toks->items[i+3], error);
    if (error->set) return false;
  }

  long size = width * length;

  if (size == 0)
    GIVE_ERROR("variables cannot have a size of 0", *lval);
  if (length < 0)
    GIVE_ERROR("arrays cannot have negative lengths", toks->items[i+3]);
  if (size < 0)
    GIVE_ERROR("variables cannot have negatives sizes", *lval);

  if (tok_count != NULL) {
    *tok_count = 4;
    if (is_array) *tok_count += 3;
  }

  if (destroy) {
    for (int x = 0; x < 4; x++)
      if (!remove_token(toks, i)) return false;
    if (is_array)
      for (int x = 0; x < 3; x++)
        if (!remove_token(toks, i)) return false;
  }

  if (_width != NULL) *_width = width;
  if (_size != NULL) *_size = size;
  if (_length != NULL) *_length = length;

  return true;
}

bool is_a_reflection(Token *tok) {
  #define CHECK_FUNCTION(name) \
    if (tok->length == sizeof(name)-1 && memcmp(tok->start, name, sizeof(name)-1) == 0) return true;

  CHECK_FUNCTION("width")
  CHECK_FUNCTION("size")
  CHECK_FUNCTION("len")

  #undef CHECK_FUNCTION

  return false;
}

static bool delocalise_inner(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error, size_t *i, long *uid) {
  (*i)++;
  size_t start = *i;

  char buf[256];

  // first, we find all declarations in a definition, counting their
  // sizes. we then use this to decide the size of the entire stack
  // frame.
  
  int nesting = 0;

  Symbols sizes = {0};
  Symbols uids = {0};

  size_t total_size = 0;

  while (*i < toks->count) {
    Token tok = toks->items[*i];

    if (tok.kind == TOKEN_LBRACE) {
      nesting++;
      (*i)++;
      continue;
    }
    if (tok.kind == TOKEN_RBRACE) {
      nesting--;
      if (nesting < 0) break;
      (*i)++;
      continue;
    }

    if (tok.kind != TOKEN_VAR) {
      (*i)++;
      continue;
    }

    Token lval;
    Token rval;

    size_t width;
    size_t size;
    size_t length;

    if (!read_var_declaration(toks, *i, error, &lval, &rval, &width,
          &size, &length, true, NULL)) return false;


    bool redefined;
    if (!append_token_symbol(&sizes, &lval, size, &redefined)) return false;
    if (!append_token_symbol(&uids, &lval, *uid, &redefined)) return false;
    if (!append_token_symbol(syms, &lval, *uid, &redefined)) return false;

    if (redefined)
      GIVE_ERROR_WITH_LEXEME("variable '%.*s' is already defined", lval);

    total_size += size;
    (*uid)++;
  }

  // if the size of the entire stack frame is > 0, we do a
  // (__push-frame) at the start of the definition, and a
  // (__drop-frame) at the end.

  if (total_size == 0) return true;

  if (!insert_token(toks, start, (Token) {
      .kind = TOKEN_WORD,
      .start = "push-frame",
      .length = sizeof("push-frame") - 1,
      .location = toks->items[start-1].location,
  })) return false;

  start++;
  (*i)++;

  // makes sure that the same index points to the same symbol by
  // sorting them both
  sort_symbols(&uids);
  sort_symbols(&sizes);

  for (size_t x = 0; x < uids.count; x++) {
    long uid = uids.items[x].value;
    long size = sizes.items[x].value;

    char *size_str = arena_sprintf(arena, "%zu", size);
    if (size_str == NULL) return false;
    char *uid_str = arena_sprintf(arena, "%ld", uid);
    if (uid_str == NULL) return false;

    if (!insert_token(toks, start, (Token) {
        .kind = TOKEN_WORD,
        .start = "push-local",
        .length = sizeof("push-local") - 1,
        .location = toks->items[start-1].location,
    })) return false;
    if (!insert_token(toks, start, (Token) {
        .kind = TOKEN_NUMBER,
        .start = size_str,
        .length = strlen(size_str),
        .location = toks->items[start-1].location,
    })) return false;
    if (!insert_token(toks, start, (Token) {
        .kind = TOKEN_NUMBER,
        .start = uid_str,
        .length = strlen(uid_str),
        .location = toks->items[start-1].location,
    })) return false;

    *i += 3;
  }
  
  size_t end = *i;

  if (!insert_token(toks, end, (Token) {
      .kind = TOKEN_WORD,
      .start = "drop-frame",
      .length = sizeof("drop-frame") - 1,
      .location = toks->items[start-1].location,
  })) return false;

  // then, we append all uses of any variables we identified earlier
  // within the definition with a (__ref-local).

  for (size_t x = 0; x < toks->count; x++) {
    Token tok = toks->items[x];

    bool has_next = toks->count > x+1;
    Token *next;
    if (has_next) next = toks->items + x+1;

    if (has_next && is_a_reflection(next)) continue;

    if (!lookup_symbol(tok.start, tok.length, &uids, NULL))
      continue;

    if (!insert_token(toks, x + 1, (Token) {
        .kind = TOKEN_WORD,
        .start = "ref-local",
        .length = sizeof("ref-local")-1,
        .location = toks->items[start-1].location,
    })) return false;

    end++;
  }

  bool result = substitute(arena, toks, &uids);

  free(sizes.items);
  free(uids.items);

  return result;
}

bool delocalise(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error, bool nostdlib) {
  size_t i = 0;
  long uid;

  if (nostdlib) {
    for (size_t i = 0; i < toks->count; i++) {
      Token tok = toks->items[i];

      if (tok.kind == TOKEN_VAR) {
        GIVE_ERROR("all local variables must be marked with 'static' when the '-nostdlib' option is set", tok);
      }
    }
  } else {
    if (!lookup_symbol("$locals", sizeof("$locals")-1, syms, &uid))
      GIVE_ERROR("missing required enum: locals", toks->items[0]);

    while (i < toks->count) {
      Token tok = toks->items[i];

      if (tok.kind == TOKEN_DEFINITION) {
        if (!delocalise_inner(arena, toks, syms, error, &i, &uid)) return false;
      } else {
        i++;
      }

    }
  }

  return true;
}

bool deenumerate(Arena *arena, Tokens *toks, Symbols *syms, Error *error) {
  static char buf[256];

  size_t nesting = 0;

  Tokens extended = {0}; 
  Symbols defined = {0};

  Symbols enums_indexes = {0};
  struct Blocks enums = {0};

  for (size_t i = 0; i < toks->count; i++) {
    Token tok = toks->items[i];

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;

    if (tok.kind != TOKEN_ENUM && tok.kind != TOKEN_EXTEND) continue;

    if (nesting > 0)
      GIVE_ERROR("enum definitions are not allowed inside functions", tok);

    if (toks->count < i + 4
        || toks->items[i+1].kind != TOKEN_WORD
        || toks->items[i+2].kind != TOKEN_COLON
        || toks->items[i+3].kind != TOKEN_LPARA)
      GIVE_ERROR_WITH_LEXEME("expected enum definition after '%.*s'", tok);

    Token name = toks->items[i+1];

    size_t counter_len = name.length + 1;
    char *counter_name = arena_alloc(arena, counter_len + 1);
    if (counter_name == NULL) return false;
    snprintf(counter_name, counter_len + 1, "$%.*s", (int)name.length, name.start);

    bool redefined;
    if (!append_token_symbol(syms, &name, 2, &redefined)) return false;

    if (tok.kind == TOKEN_ENUM && redefined)
      GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", name);

    long block_idx;
    if (!lookup_symbol(name.start, name.length, &enums_indexes, &block_idx)) {
      block_idx = enums_indexes.count;
      if (!append_block((Tokens){}, &enums)) return false;
      if (!append_symbol((Symbol) {
          .name = name.start,
          .length = name.length,
          .value = block_idx,
      }, &enums_indexes, NULL)) return false;
    }

    if (tok.kind == TOKEN_EXTEND) {
      if (!append_token(name, &extended)) return false;
    } else if (tok.kind == TOKEN_ENUM) {
      if (!append_token_symbol(&defined, &name, 0, NULL)) return false;
    }

    long enum_count;
    if (!lookup_symbol(counter_name, counter_len, syms,
        &enum_count))
      enum_count = 0;

    size_t x = i + 4;
    while (true) {
      if (x == toks->count)
        GIVE_ERROR("unterminated enum definition", tok);

      Token ele = toks->items[x];
  
      if (!remove_token(toks, x)) return false;

      if (ele.kind == TOKEN_RPARA) break;

      if (ele.kind != TOKEN_WORD)
          GIVE_ERROR_WITH_LEXEME("expected enum value, got '%.*s'", ele);

      char *value_name = arena_sprintf(arena, "%.*s.%.*s",
          (int)name.length, name.start, (int)ele.length,
          ele.start);
      if (value_name == NULL) return false;

      bool redefined = false;
      if (!append_symbol((Symbol) {
          .name = value_name,
          .length = strlen(value_name),
          .value = enum_count++,
      }, syms, &redefined)) return false;

      if (redefined)
        GIVE_ERROR_WITH_LEXEME("duplicate enum value: '%.*s'", ele);

      if (!append_token(ele, &enums.items[block_idx])) return false;
    }

    for (size_t y = 0; y < 4; y++)
      if (!remove_token(toks, i)) return false;

    if (!append_symbol((Symbol) {
        .name = counter_name,
        .length = counter_len,
        .value = enum_count,
    }, syms, NULL)) return false;

    i--;
  }

  for (size_t i = 0; i < extended.count; i++) {
    Token tok = extended.items[i];
    if (!lookup_symbol(tok.start, tok.length, &defined, NULL))
      GIVE_ERROR_WITH_LEXEME("'%.*s' is not an existing enum", tok);
  }

  for (size_t i = 0; i < enums_indexes.count; i++) {
    #define MAKE_TOK(type, lexeme, len) \
      do { \
        if (!append_token((Token) { \
          .kind = TOKEN_##type, \
          .start = lexeme, \
          .length = len, \
        }, toks)) return false; \
      } while (false)
    #define MAKE_TOK_LITERAL(type, lexeme) MAKE_TOK(type, lexeme, (sizeof(lexeme)-1))

    Symbol name = enums_indexes.items[i];

    MAKE_TOK_LITERAL(LBRACE, "{");
    const char *func_name = arena_sprintf(arena, "%.*s.nameof", (int)name.length, name.name);
    if (func_name == NULL) return false;
    MAKE_TOK(DEFINITION, func_name, strlen(func_name));
    MAKE_TOK_LITERAL(LBRACE, "{");

    Tokens enum_options = enums.items[name.value];

    for (size_t j = 0; j < enum_options.count; j++) {
      Token option = enum_options.items[j];

      const char *option_name = arena_sprintf(arena, "%.*s.%.*s",
          (int)name.length, name.name, (int)option.length,
          option.start);
      if (option_name == NULL) return false;

      MAKE_TOK(WORD, option_name, strlen(option_name));
      MAKE_TOK(STRING, option.start, option.length);
      MAKE_TOK_LITERAL(WORD, "__nameof-inner");
    }

    MAKE_TOK_LITERAL(RBRACE, "}");
    MAKE_TOK_LITERAL(WORD, "__nameof-outer");
    MAKE_TOK_LITERAL(RBRACE, "}");

    #undef MAKE_TOK
    #undef MAKE_TOK_LITERAL
  }

  append_token((Token) { \
    .kind = TOKEN_EOF, \
    .start = "EOF", \
    .length = 3, \
  }, toks); \

  free(extended.items);
  free(defined.items);
  free(enums_indexes.items);
  for (size_t i = 0; i < enums.count; i++)
      free(enums.items[i].items);
  free(enums.items);

  return substitute(arena, toks, syms);
}

bool detypify(Tokens *toks, Error *error) {
  char buf[256];

  size_t i = 0;

  int nesting = 0;

  while (i < toks->count) {
    Token tok = toks->items[i];

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;

    if (tok.kind != TOKEN_TYPE) {
      i++;
      continue;
    }

    if (nesting > 0)
      GIVE_ERROR("type definitions are not allowed within functions", tok);

    if (!remove_token(toks, i)) return false;
    if (!insert_token(toks, i++, (Token) {
      .kind = TOKEN_STRUCT,
      .start = STRUCT_WORD,
      .length = sizeof(STRUCT_WORD) - 1,
      .location = tok.location
    })) return false;

    if (i >= toks->count)
      GIVE_ERROR("expected type name after 'type'", tok);
    Token name = toks->items[i++];
    if (name.kind != TOKEN_WORD)
      GIVE_ERROR_WITH_LEXEME("expected type name, got '%.*s'", name);

    if (!insert_token(toks, i++, (Token) {
      .kind = TOKEN_COLON,
      .start = ":",
      .length = 1,
      .location = tok.location
    })) return false;
    if (!insert_token(toks, i++, (Token) {
      .kind = TOKEN_LPARA,
      .start = "(",
      .length = 1,
      .location = tok.location
    })) return false;
    if (!insert_token(toks, i++, (Token) {
      .kind = TOKEN_WORD,
      .start = "type",
      .length = sizeof("type")-1,
      .location = tok.location
    })) return false;

    if (toks->items[i].kind == TOKEN_LSQUARE)
      i += 3;
    i += 2;

    if (i > toks->count)
      GIVE_ERROR("expected type literal after type name", name);

    if (!insert_token(toks, i++, (Token) {
      .kind = TOKEN_RPARA,
      .start = ")",
      .length = 1,
      .location = tok.location
    })) return false;
  }

  return true;
}

bool destruct(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error) {
  static char buf[256];
  
  size_t i = 0;

  size_t nesting = 0;

  while (i < toks->count) {
    Token tok = toks->items[i];

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;

    if (tok.kind != TOKEN_STRUCT) {
      i++;
      continue;
    }

    if (nesting > 0)
      GIVE_ERROR("struct definitions are not allowed inside functions", tok);

    if (toks->count < i + 4
        || toks->items[i+1].kind != TOKEN_WORD
        || toks->items[i+2].kind != TOKEN_COLON
        || toks->items[i+3].kind != TOKEN_LPARA)
      GIVE_ERROR_WITH_LEXEME("expected struct definition after '%.*s'", tok);

    size_t total_size = 0;

    Token struct_name = toks->items[i+1];

    bool redefined;
    append_symbol((Symbol) {
      .name = struct_name.start,
      .length = struct_name.length,
      .value = 0,
    }, syms, &redefined);

    if (redefined)
      GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", struct_name);

    for (int x = 0; x < 4; x++)
      if (!remove_token(toks, i)) return false;
    
    while (toks->items[i].kind != TOKEN_RPARA) {

      Token name = toks->items[i];

      if (name.kind != TOKEN_WORD)
        GIVE_ERROR_WITH_LEXEME("expected field name, got '%.*s'", name);
      if (!remove_token(toks, i)) return false;

      size_t length = 1;

      Token brack = toks->items[i];
      if (brack.kind == TOKEN_LSQUARE) {
        if (!remove_token(toks, i)) return false;
        Token length_tok = toks->items[i];
        if (length_tok.kind != TOKEN_NUMBER)
          GIVE_ERROR_WITH_LEXEME("expected a number, got '%.*s'", length_tok);
        if (!remove_token(toks, i)) return false;
        Token closing_brack = toks->items[i];
        if (closing_brack.kind != TOKEN_RSQUARE)
          GIVE_ERROR_WITH_LEXEME("expected ']', got '%.*s'", closing_brack);
        if (!remove_token(toks, i)) return false;
        length = read_number(&length_tok, error);
        if (error->set) return false;
      }

      Token colon = toks->items[i];
      if (colon.kind != TOKEN_COLON)
        GIVE_ERROR_WITH_LEXEME("expected ':', got '%.*s'", colon);
      if (!remove_token(toks, i)) return false;

      Token size_tok = toks->items[i];
      if (size_tok.kind != TOKEN_NUMBER)
        GIVE_ERROR_WITH_LEXEME("expected a number, got '%.*s'", size_tok);
      if (!remove_token(toks, i)) return false;
      size_t width = read_number(&size_tok, error);
      size_t size = width * length;
      if (error->set) return false;

      char *field_name = arena_sprintf(arena, "%.*s.%.*s",
          (int)struct_name.length, struct_name.start,
          (int)name.length, name.start);
      if (field_name == NULL) return false;
      char *offset = arena_sprintf(arena, "%zu", total_size);
      if (offset == NULL) return false;

      if (!add_variable_sizes(arena, syms, field_name, width, size, length))
        GIVE_ERROR_WITH_LEXEME("duplicate struct field: '%.*s'", name);

      if (!insert_token(toks, i++, (Token) {
        .kind = TOKEN_LBRACE,
        .start = "{",
        .length = 1,
        .location = tok.location,
      })) return false;
      if (!insert_token(toks, i++, (Token) {
        .kind = TOKEN_DEFINITION,
        .start = field_name,
        .length = strlen(field_name),
        .location = tok.location,
      })) return false;

      if (total_size > 0) {
        if (!insert_token(toks, i++, (Token) {
          .kind = TOKEN_NUMBER,
          .start = offset,
          .length = strlen(offset),
          .location = tok.location,
        })) return false;
        if (!insert_token(toks, i++, (Token) {
          .kind = TOKEN_WORD,
          .start = "add",
          .length = 3,
          .location = tok.location,
        })) return false;
      }

      if (!insert_token(toks, i++, (Token) {
        .kind = TOKEN_RBRACE,
        .start = "}",
        .length = 1,
        .location = tok.location,
      })) return false;

      total_size += size;
    }

    append_symbol((Symbol) {
      .name = struct_name.start,
      .length = struct_name.length,
      .value = total_size,
    }, syms, NULL);

    if (!remove_token(toks, i)) return false;
    if (!substitute(arena, toks, syms)) return false;
  }

  return true;
}

bool desymbolise(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error) {
  static char buf[256]; // for lexeme error message

  size_t i = 0;

  while (i < toks->count) {
    Token tok = toks->items[i];

    if (tok.kind != TOKEN_CONST) {
      i++;
      continue;
    }

    if (toks->count < i + 4
        || toks->items[i+1].kind != TOKEN_WORD
        || toks->items[i+2].kind != TOKEN_ASSIGN)
      GIVE_ERROR("expected assignment after " CONST_WORD, tok);
    if (toks->items[i+3].kind != TOKEN_NUMBER)
      GIVE_ERROR_WITH_LEXEME("expected a number after '=' but got '%.*s'", toks->items[i+3]);

    Token lval  = toks->items[i+1];
    Token rval = toks->items[i+3];

    long value = read_number(&rval, error);
    if (error->set) return false;

    if (!verify_symbol_name(&lval, error)) return false;
    bool redefined = false;
    if (!append_token_symbol(syms, &lval, value, &redefined)) return false;
    if (redefined)
      GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", lval);

    // we have to make sure to delete them _after_ any errors.
    // otherwise their locations won't exist anymore to print them.
    for (int x = 0; x < 4; x++)
      if (!remove_token(toks, i)) return false;
  }

  if (!substitute(arena, toks, syms)) return false;

  return true;
}

bool deglobalise(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error, Symbols *machine) {
  static char buf[256];
  
  long region;
  lookup_symbol("data", 4, machine, &region);
  size_t alloc_end = (region >> 00) & 0xffff;
  size_t alloc_start = (region >> 16) & 0xffff;
  size_t allocator = alloc_start;

  size_t nesting = 0;
  size_t i = 0;

  while (i < toks->count) {
    Token tok = toks->items[i];

    bool has_prev = i > 0;
    Token prev;
    if (has_prev) prev = toks->items[i-1];

    bool is_static = has_prev && prev.kind == TOKEN_STATIC;

    if (tok.kind == TOKEN_LBRACE) {
      nesting++;
      i++;
      continue;
    }
    if (tok.kind == TOKEN_RBRACE) {
      nesting--;
      i++;
      continue;
    }

    if (nesting == 0 && is_static)
      GIVE_ERROR("'static' specifier has no effect on global variables", prev);

    if (tok.kind != TOKEN_VAR || (nesting > 0 && !is_static)) {
      i++;
      continue;
    }
    
    if (is_static) {
      remove_token(toks, --i);
    }

    Token lval;
    Token rval;

    size_t width;
    size_t size;
    size_t length;

    if (!read_var_declaration(toks, i, error, &lval, &rval, &width, &size,
          &length, true, NULL)) return false;

    if (allocator + size > alloc_end)
      GIVE_ERROR("static variable allocation space is exhausted", tok);
  
    bool redefined = false;
    if (!append_token_symbol(syms, &lval, allocator, &redefined)) return false;

    if (redefined)
      GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", lval);

    allocator += size;
  }

  if (!append_symbol((Symbol) {
    .name = "#data",
    .length = 5,
    .value = allocator - alloc_start,
  }, machine, NULL)) return false;

  return substitute(arena, toks, syms);
}

bool dereflectify(Arena *arena, Symbols *syms, Tokens *toks, Error *error) {
  static char buf[256];

  for (size_t i = 0; i < toks->count; i++) {
    Token tok = toks->items[i];
    if (tok.kind != TOKEN_VAR) continue;

    Token lval;
    Token rval;

    size_t width;
    size_t size;
    size_t length;

    size_t tok_count; 

    read_var_declaration(toks, i, error, &lval, &rval, &width, &size,
        &length, false, &tok_count);
    add_variable_sizes(arena, syms, arena_sprintf(arena, "%.*s",
          (int)lval.length, lval.start), width, size, length);
  }

  int nesting = 0;

  for (size_t i = 0; i < toks->count; i++) {
    Token *tok = toks->items + i;

    if (tok->kind == TOKEN_LBRACE) nesting++;
    if (tok->kind == TOKEN_RBRACE) nesting--;

    bool has_next = toks->count > i+1;
    Token *next;
    if (has_next) next = toks->items + i+1;

    if (!has_next) continue;
    if (tok->kind != TOKEN_WORD) continue;
    if (!is_a_reflection(next)) continue;

    char prefix;
    switch (*next->start) {
      case 'w': prefix = '@'; break;
      case 's': prefix = '#'; break;
      case 'l': prefix = '$'; break;
    }

    char *name = arena_sprintf(arena, "%c%.*s", prefix, (int)tok->length, tok->start);
    if (name == NULL) return false;

    if (nesting == 0)
      GIVE_ERROR_WITH_LEXEME("%.*s not allowed outside of functions", *next);

    if (!lookup_symbol(name, strlen(name), syms, NULL)) {
      snprintf(buf, sizeof(buf), "cannot take %.*s of: '%.*s'",
          (int)next->length, next->start,
          (int)tok->length, tok->start);
      GIVE_ERROR(buf, *tok);
    }

    tok->start = name;
    tok->length = strlen(name);

    if (!remove_token(toks, i+1)) return false;
  }

  return substitute(arena, toks, syms);
}

static bool deanonymify_inner(Arena *arena, Tokens *toks,
    struct Blocks *blocks, size_t *anon_count, Error *error) {
  size_t i = 0;

  while (i < toks->count) {
    if (toks->items[i].kind != TOKEN_LBRACE) {
      i++;
      continue;
    }

    Token opening = toks->items[i];

    size_t depth = 1;
    size_t end = i + 1;

    while (end < toks->count && depth > 0) {
      if (toks->items[end].kind == TOKEN_LBRACE)
        depth++;
      else if (toks->items[end].kind == TOKEN_RBRACE)
        depth--;

      end++;
    }

    if (depth != 0)
      GIVE_ERROR("unterminated block", opening);

    Tokens block = {0};

    for (size_t x = i + 1; x < end - 1; x++) {
      if (!append_token(toks->items[x], &block)) return false;
    }

    if (!deanonymify_inner(arena, &block, blocks, anon_count, error))
      return false;

    bool named =
      block.count > 0 &&
      block.items[0].kind == TOKEN_DEFINITION;

    if (named) {
      for (size_t x = i + 1; x < end - 1; x++)
        if (!remove_token(toks, i + 1)) {
          free(block.items);
          return false;
        }

      for (size_t x = 0; x < block.count; x++)
        if (!insert_token(toks, i + 1 + x, block.items[x])) {
          free(block.items);
          return false;
        }

      free(block.items);

      i += block.count + 2;
      continue;
    }

    Location loc = opening.location;
    char *name = arena_sprintf(arena, ANON_PREFIX "%s:%zu:%zu [%zu]",
        loc.path, loc.line, loc.col, (*anon_count)++);
    if (name == NULL) return false;
    size_t len = strlen(name);

    insert_token(&block, 0, (Token) {
        .start = name,
        .length = len,
    });

    if (!append_block(block, blocks)) return false;

    for (size_t x = i; x < end; x++)
      if (!remove_token(toks, i)) return false;

    if (!insert_token(toks, i++, (Token) {
      .kind = TOKEN_ADDR,
      .start = "&",
      .length = 1,
      .location = opening.location,
    })) return false;

    if (!insert_token(toks, i, (Token) {
      .kind = TOKEN_WORD,
      .start = name,
      .length = len,
      .location = opening.location,
    })) return false;

    i++;
  }

  return true;
}

bool deanonymify(Arena *arena, Tokens *toks, Error *error) {
  int nesting = 0;

  for (size_t i = 0; i < toks->count; i++) {
    Token tok = toks->items[i];

    bool has_next = toks->count > i+1;
    Token *next;
    if (has_next) next = toks->items + i+1;

    if (nesting == 0 && tok.kind == TOKEN_LBRACE
        && has_next && next->kind != TOKEN_DEFINITION)
      GIVE_ERROR("anonymous functions are not allowed outside of named functions", tok);

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;
  }

  struct Blocks blocks = {0};
  size_t anon_count = 0;

  if (!deanonymify_inner(arena, toks, &blocks, &anon_count, error))
    return false;

  // add back the anonymous blocks the the end of the main
  // token stream
  for (size_t i = 0; i < blocks.count; i++) {
    const char *name = blocks.items[i].items[0].start;
    if (name == NULL) return false;

    if (!append_token((Token) {
      .kind = TOKEN_LBRACE,
      .start = "{",
      .length = 1,
    }, toks)) return false;

    if (!append_token((Token) {
      .kind = TOKEN_DEFINITION,
      .start = name,
      .length = strlen(name),
    }, toks)) return false;

    for (size_t j = 1; j < blocks.items[i].count; j++)
      if (!append_token(blocks.items[i].items[j], toks)) return false;

    if (!append_token((Token) {
      .kind = TOKEN_RBRACE,
      .start = "}",
      .length = 1,
    }, toks)) return false;
  }

  for (size_t i = 0; i < blocks.count; i++) {
    free(blocks.items[i].items);
  }
  free(blocks.items);

  return true;
}

char *read_module(Arena *arena, const char *name, const char *from,
    bool nostdlib, Token *tok, Error *error) {
  bool is_std = false;
  char *buf;
  size_t len;

  #define CONCAT3(a, b, c) a##b##c
  #define STD_MODULE(module) \
      if (!is_std && strcmp(name, #module ".jlec") == 0) { \
        if (nostdlib) { \
          static char buf[256]; \
          GIVE_ERROR_WITH_LEXEME("cannot import module '%.*s' with the '-nostdlib' option set", *tok); \
        } \
        buf = (char *)CONCAT3(src_std_, module, _jlec); \
        len = CONCAT3(src_std_, module, _jlec_len); \
        is_std = true; \
      }

  STD_MODULE(prelude)
  STD_MODULE(limits)
  STD_MODULE(float)
  STD_MODULE(time)
  STD_MODULE(rand)
  STD_MODULE(heap)
  STD_MODULE(bit)
  STD_MODULE(str)
  STD_MODULE(fmt)
  STD_MODULE(is)
  STD_MODULE(io)

  if (is_std) {
    char *source = arena_alloc(arena, len + 1);
    // TODO: return an error somehow
    memcpy(source, buf, len);
    source[len] = '\0';

    return source;
  }

  if (from) {
    char *from_copy = strdup(from);
    char *dir = dirname(from_copy);

    char *path = arena_sprintf(arena, "%s/%s", dir, name);

    free(from_copy);

    return read_file(arena, path);
  } else {
    return read_file(arena, name);
  }
}

bool deinclude(Arena *arena, Tokens *toks, Symbols *syms, Error *error) {
  static char buf[256];

  size_t i = 0;
  int nesting = 0;

  Symbols included = {0};

  while (i < toks->count) {
    Token tok = toks->items[i];

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;

    if (tok.kind != TOKEN_INCLUDE) {
      i++;
      continue;
    }
  
    if (nesting > 0)
      GIVE_ERROR("include statements are not allowed within functions", tok);

    if (toks->count - i < 4)
      GIVE_ERROR("expected filename, 'as', and alias after " INCLUDE_WORD, toks->items[i]);
    if (toks->items[i+1].kind != TOKEN_STRING)
      GIVE_ERROR("expected filename after " INCLUDE_WORD, toks->items[i+1]);
    if (toks->items[i+2].kind != TOKEN_AS)
      GIVE_ERROR("expected 'as' after filename", toks->items[i+2]);
    if (toks->items[i+3].kind != TOKEN_WORD)
      GIVE_ERROR("expected alias after 'as'", toks->items[i+3]);

    Token filename = toks->items[i+1];
    Token alias = toks->items[i+3];

    for (int x = 0; x < 4; x++)
      remove_token(toks, i);

    char *from_copy = strdup(filename.location.path);
    char *dir = dirname(from_copy);
    char *path = arena_sprintf(arena, "%s/%.*s", dir, (int)filename.length, filename.start);
    free(from_copy);

    long size;
    const unsigned char *bytes = read_file_bin(arena, path, &size);

    if (bytes == NULL)
      GIVE_ERROR_WITH_LEXEME("failed to open '%.*s'", filename);

    insert_token(toks, i++, (Token) {
      .start = "{",
      .length = 1,
      .kind = TOKEN_LBRACE,
      .location = tok.location,
    });

    // HACK: we give it this prefixed name so that it isn't replaced.
    //       this is because we have to add the alias to the symbol
    //       table so that later stages know it is defined, but this
    //       means that it would get substituted with its placeholder
    //       value, so we rename the definition and everywhere it's
    //       referenced to include.*.
    char *name = arena_sprintf(arena, "include.%.*s", (int)alias.length, alias.start);

    insert_token(toks, i++, (Token) {
      .start = name,
      .length = strlen(name),
      .kind = TOKEN_DEFINITION,
        .location = alias.location,
    });

    for (long x = 0; x < size; x++) {
      char *byte = arena_sprintf(arena, "%d", bytes[x]);
      insert_token(toks, i++, (Token) {
        .start = byte,
        .length = strlen(byte),
        .kind = TOKEN_BYTE,
        .location = tok.location,
      });
    }

    insert_token(toks, i++, (Token) {
      .start = "}",
      .length = 1,
      .kind = TOKEN_RBRACE,
      .location = tok.location,
    });

    bool redefined;
    append_token_symbol(syms, &alias, 0, &redefined);

    if (redefined)
      GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", alias);

    append_token_symbol(&included, &alias, 0, NULL);

    char *size_name = arena_sprintf(arena, "#include.%.*s", (int)alias.length, alias.start);
    append_symbol((Symbol) {
        .name = size_name,
        .length = strlen(size_name),
        .value = size + 1, // (including the implicit null terminator)
    }, syms, NULL);

    char *length_name = arena_sprintf(arena, "$include.%.*s", (int)alias.length, alias.start);
    append_symbol((Symbol) {
        .name = length_name,
        .length = strlen(length_name),
        .value = size + 1, // (including the implicit null terminator)
    }, syms, NULL);

    char *width_name = arena_sprintf(arena, "@include.%.*s", (int)alias.length, alias.start);
    append_symbol((Symbol) {
        .name = width_name,
        .length = strlen(width_name),
        .value = 1,
    }, syms, NULL);
  }

  i = 0;

  while (i < toks->count) {
    Token *tok = toks->items + i;
    if (tok->kind != TOKEN_WORD) {
      i++;
      continue;
    }

    bool has_prev = i > 0;
    if (has_prev) {
      Token prev = toks->items[i-1];
      if (is_declaration(prev.kind) || prev.kind == TOKEN_IMPORT) {
        i++;
        continue;
      }
    }

    bool has_next = toks->count > i+1;
    Token *next;
    if (has_next) next = toks->items + i+1;

    if (!lookup_symbol(tok->start, tok->length, &included, NULL)) {
      i++;
      continue;
    }

    char *name = arena_sprintf(arena, "include.%.*s", (int)tok->length, tok->start);
    tok->start = name;
    tok->length = strlen(name);

    if (!has_next || !is_a_reflection(next))
      insert_token(toks, i++, (Token) {
        .start = "&",
        .length = 1,
        .kind = TOKEN_ADDR
      });

    i++;
  }

  free(included.items);

  return true;
}

bool import(Arena *arena, Tokens *toks, Symbols *imported,
    const char *name, size_t len, size_t position, Error *error,
    bool perform_namespacing, const char *from, bool nostdlib, Token *tok) {
  char *path = arena_alloc(arena, PATH_MAX);
  if (path == NULL) return false;
  Tokens new_toks = {0};
  size_t path_len = snprintf(path, PATH_MAX, "%.*s.jlec",
      (int)len, name);
  if (path_len >= PATH_MAX) return false;

  if (memchr(tok->start, '/', tok->length)  != NULL)
    GIVE_ERROR("module names cannot include a slash", *tok);

  bool reimported = false;
  if (!append_symbol((Symbol) {
      .name = name,
      .length = len,
      .value = 0
  }, imported, &reimported)) return false;

  if (reimported) return true;

  char *source = read_module(arena, path, from, nostdlib, tok, error);
  if (source == NULL) return false;

  if (!lexer(source, path, &new_toks, error)) return false;

  if (perform_namespacing)
    if (!namespace(arena, &new_toks, name, len)) return false;

  for (size_t x = 0; x < new_toks.count; x++)
    if (!insert_token(toks, position++, new_toks.items[x])) return false;

  free(new_toks.items);

  return true;
}

static void find_referenced_inner(Symbols *referenced, Tokens *toks,
    const char *func, size_t len) {
  if (lookup_symbol(func, len, referenced, NULL)) return;

  Token definition;
  bool found = false;
  size_t idx = 0;
  for (size_t i = 0; i < toks->count; i++) {
    definition = toks->items[i];
    if (definition.kind != TOKEN_DEFINITION) continue;
    if (definition.start[definition.length-1] == '*') definition.length--;
    if (definition.length != len
        || memcmp(definition.start, func, len) != 0)
      continue;
    found = true;
    idx = i;
    break;
  }
  if (!found) return;

  bool redefined;
  append_token_symbol(referenced, &definition, 0, &redefined);

  for (size_t i = idx; i < toks->count; i++) {
    Token tok = toks->items[i];
    if (tok.kind == TOKEN_RBRACE) break;
    if (tok.kind != TOKEN_WORD) continue;
    find_referenced_inner(referenced, toks, tok.start, tok.length);
  }
}

static Symbols find_referenced(Tokens *toks) {
  Symbols referenced = {0};
  find_referenced_inner(&referenced, toks, ENTRY_POINT, sizeof(ENTRY_POINT)-1);
  return referenced;
}

bool deimport(Arena *arena, Tokens *toks, Error *error,
    Symbols *imported, bool nostdlib) {
  static char buf[256];

  Tokens globally_required = {0};

  struct Blocks per_func_required = {0};
  bool block_created = false;
  Token definition = (Token) { .kind = TOKEN_EOF };

  if (!nostdlib) {
    if (!import(arena, toks, imported, "prelude", 7, 0, error, false,
          NULL, nostdlib, &((Token){0}))) return false;
  }

  size_t i = 0;
  size_t nesting = 0;
  while (i < toks->count) {
    Token tok = toks->items[i];
    Token next;
    bool has_next = i < toks->count - 1;
    if (has_next) next = toks->items[i+1];

    if (tok.kind == TOKEN_LBRACE) nesting++;
    if (tok.kind == TOKEN_RBRACE) nesting--;

    if (tok.kind == TOKEN_DEFINITION) definition = tok;

    if (tok.kind == TOKEN_REQUIRE && (!has_next || next.kind != TOKEN_WORD))
        GIVE_ERROR_WITH_LEXEME("expected module name after '%.*s'", tok);

    if (tok.kind == TOKEN_REQUIRE && nesting == 0) {
      if (!insert_token(&globally_required, 0, next)) return false;
    }

    if (nesting == 0) {
      definition = (Token) {.kind = TOKEN_EOF };
      block_created = false;
    }

    if (tok.kind == TOKEN_REQUIRE && nesting > 0 && definition.kind != TOKEN_EOF) {
      if (!block_created) {
        Tokens block = {0};
        if (!append_token(definition, &block)) return false;
        if (!append_block(block, &per_func_required)) return false;
        block_created = true;
      }
      Tokens *toks = per_func_required.items + per_func_required.count-1;
      if (!append_token(next, toks)) return false;
    }

    if (tok.kind == TOKEN_REQUIRE) {
      if (!remove_token(toks, i)) return false;
      if (!remove_token(toks, i)) return false;
      continue;
    }

    if (tok.kind != TOKEN_IMPORT) {
      i++;
      continue;
    }

    if (!has_next)
      GIVE_ERROR("expected name after import", tok);
    else if (next.kind != TOKEN_WORD)
      GIVE_ERROR("expected name after import", next);

    if (!remove_token(toks, i)) return false;
    if (!remove_token(toks, i)) return false;

    if (!import(arena, toks, imported, next.start, next.length, i,
          error, true, tok.location.path, nostdlib, &next))  {
      if (error->set) return false;
      GIVE_ERROR_WITH_LEXEME("failed to import '%.*s'", next);
    }
  }

  for (size_t i = 0; i < globally_required.count; i++) {
      Token tok = globally_required.items[i];
      if (!lookup_symbol(tok.start, tok.length, imported, NULL)) {
        const char *module = tok.location.path;

        for (const char *p = module; *p != '\0'; ++p) {
            if (*p == '/' || *p == '\\')
                module = p + 1;
        }
        int len = strlen(module);
        if (len >= 4 && memcmp(tok.location.path + len - 4, ".jal", 4) == 0)
            len -= 4;

        snprintf(buf, sizeof(buf),
            "module '%.*s' requires module '%.*s', but it was never imported",
            len, module, (int)tok.length, tok.start);
        GIVE_ERROR(buf, tok);
      }
  }

  Symbols referenced = find_referenced(toks);

  for (size_t x = 0; x < per_func_required.count; x++) {
    Tokens toks = per_func_required.items[x];
    Token definition = toks.items[0];
    if (!lookup_symbol(definition.start, definition.length,
          &referenced, NULL)) {
      free(toks.items);
      continue;
    }

    for (size_t y = 1; y < toks.count; y++) {
      Token tok = toks.items[y];
      if (!lookup_symbol(tok.start, tok.length, imported, NULL)) {
        snprintf(buf, sizeof(buf),
            "function '%.*s' requires module '%.*s', but it was never imported",
            (int)definition.length, definition.start, (int)tok.length,
            tok.start);
        GIVE_ERROR(buf, tok);
      }
    }

    free(toks.items);
  }

  free(referenced.items);
  free(globally_required.items);
  free(per_func_required.items);

  return true;
}

bool desugar(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error, int stage, bool verbose, Symbols *machine,
    Symbols *imported, bool nostdlib) {

  int i = 1;

  VERBOSE("desugarer", "desugaring imports...");
  if (!deimport(arena, toks, error, imported, nostdlib)) return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring lexical scopes...");
  if (!descopify(arena, toks, error, 0, "",
        false))                                return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring constants...");
  if (!desymbolise(arena, toks, syms, error))  return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring enums...");
  if (!deenumerate(arena, toks, syms, error))  return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring types...");
  if (!detypify(toks, error))                  return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring structs...");
  if (!destruct(arena, toks, syms, error))     return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring parenthetical expressions...");
  if (!deparenthesise(toks, error))            return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring inclusions...");
  if (!deinclude(arena, toks, syms, error))    return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring string literals...");
  if (!deliteralise(arena, toks, error))        return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring compile-time reflections...");
  if (!dereflectify(arena, syms, toks, error)) return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring global variables...");
  if (!deglobalise(arena, toks, syms, error, machine)) return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring anonymous blocks...");
  if (!deanonymify(arena, toks, error))        return false;
  if (stage == i++)                            return true;

  VERBOSE("desugarer", "desugaring local variables...");
  if (!delocalise(arena, toks, syms, error, nostdlib)) return false;
  if (stage == i++)                            return true;

  return true;
}
