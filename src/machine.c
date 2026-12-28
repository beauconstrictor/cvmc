#include <stdint.h>
#include <string.h>

#include "tokeniser.h"
#include "parser.h"

#include "machine.h"

#include "../build/sim.h"
#include "../build/s6.h"

bool consume_tok(Tokens *toks, Token *tok, size_t i, TokenKind kind,
    Error *error) {
  static char buf[256];

  *tok = toks->items[i];

  if (tok->kind != kind)
    GIVE_ERROR_WITH_LEXEME("unexpected '%.*s'", *tok);

  remove_token(toks, i);

  return true;
}

bool consume_assign(Tokens *toks, size_t i, Symbols *syms, Tokens *sym_toks, Error *error) {
  static char buf[256];

  if (!remove_token(toks, i)) return false;

  Token name;
  if (!consume_tok(toks, &name, i, TOKEN_WORD, error)) return false;
  Token assign;
  if (!consume_tok(toks, &assign, i, TOKEN_ASSIGN, error)) return false;
  Token number;
  if (!consume_tok(toks, &number, i, TOKEN_NUMBER, error)) return false;
 
  long value = read_number(&number, error);
  if (error->set) return false;
  bool redefined;
  append_token_symbol(syms, &name, value, &redefined);
  if (redefined)
    GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", name);

  if (sym_toks != NULL) append_token(name, sym_toks);

  return true;

}

char *read_builtin_machine(Arena *arena, const char *path) {
  if (strcmp(path, "s6") == 0)
    return arena_sprintf(arena, "%.*s", src_mach_s6_mach_len, src_mach_s6_mach);
  else if (strcmp(path, "sim") == 0)
    return arena_sprintf(arena, "%.*s", src_mach_sim_mach_len, src_mach_sim_mach);
  else
    return NULL;
}

bool read_machine_definition(Arena *arena, const char *path,
    Symbols *regions, Symbols *unsupported_features, Symbols *features,
    Symbols *consts, Symbols *options, Symbols *customs, Error *error) {
  static char buf[256];

  char *source = read_file(arena, path);
  if (source == NULL) {
    source = read_builtin_machine(arena, path);
    if (source == NULL) return false;
  }

  Tokens toks = {0};
  if (!lexer(source, path, &toks, error)) return false;

  Tokens feature_toks = {0};
  Tokens option_toks = {0};

  size_t i = 0;

  while (i < toks.count) {
    Token tok = toks.items[i];
    if (tok.kind == TOKEN_EOF) break;

    switch (tok.kind) {
      case TOKEN_CONST: {
        consume_assign(&toks, i, consts, NULL, error);
      } break;

      case TOKEN_REGION: {
        if (!remove_token(&toks, i)) return false;

        Token name;
        if (!consume_tok(&toks, &name, i, TOKEN_WORD, error)) return false;
        Token assign;
        if (!consume_tok(&toks, &assign, i, TOKEN_ASSIGN, error)) return false;
        Token start_tok;
        if (!consume_tok(&toks, &start_tok, i, TOKEN_NUMBER, error)) return false;
        Token end_tok;
        if (!consume_tok(&toks, &end_tok, i, TOKEN_NUMBER, error)) return false;
       
        long start = read_number(&start_tok, error);
        if (error->set) return false;
        long end = read_number(&end_tok, error);
        if (error->set) return false;
        bool redefined;
        uint32_t value = ((uint32_t)start << 16) | end;
        append_token_symbol(regions, &name, value, &redefined);
        if (redefined)
          GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", name);

        } break;

      case TOKEN_OPTION: {
        consume_assign(&toks, i, options, &option_toks, error);
      } break;

      case TOKEN_FEATURE: {
        consume_assign(&toks, i, features, &feature_toks, error);
      } break;

      case TOKEN_CUSTOM: {
        consume_assign(&toks, i, customs, NULL, error);
      } break;

      default: {
        GIVE_ERROR_WITH_LEXEME("expected declaration type, got: '%.*s'", tok);
      } break;
    }
  }

  Token error_tok = toks.items[toks.count-1];

  if (!lookup_symbol("locals-size", sizeof("locals-size")-1, consts, NULL))
    GIVE_ERROR("machine missing required constant: 'locals-size'", error_tok);
  if (!lookup_symbol("heap-size", sizeof("heap-size")-1, consts, NULL))
    GIVE_ERROR("machine missing required constant: 'heap-size'", error_tok);

  Symbols supported_features = {0};
  append_symbol((Symbol){
    .name = "time.ticks",
    .length = sizeof("time.ticks")-1,
  }, &supported_features, NULL);

  for (size_t i = 0; i < feature_toks.count; i++) {
    Token tok = feature_toks.items[i];
    if (!lookup_symbol(tok.start, tok.length, &supported_features, NULL))
      GIVE_ERROR("unknown feature", tok);
  }

  for (size_t i = 0; i < supported_features.count; i++) {
    Symbol feat = supported_features.items[i];
    if (!lookup_symbol(feat.name, feat.length, features, NULL))
      append_symbol(feat, unsupported_features, NULL);
  }

  Symbols supported_options = {0};
  append_symbol((Symbol){
    .name = "abort",
    .length = sizeof("abort")-1,
  }, &supported_options, NULL);
  append_symbol((Symbol){
    .name = "break",
    .length = sizeof("break")-1,
  }, &supported_options, NULL);

  for (size_t i = 0; i < option_toks.count; i++) {
    Token tok = option_toks.items[i];
    if (!lookup_symbol(tok.start, tok.length, &supported_options, NULL))
      GIVE_ERROR("unknown option", tok);
  }

  free(supported_features.items);
  free(feature_toks.items);
  free(option_toks.items);
  free(toks.items);

  return true;
}
