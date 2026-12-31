#include <stdint.h>
#include <string.h>

#include "tokeniser.h"
#include "parser.h"

#include "machine.h"

#include "../build/sim.h"
#include "../build/ref.h"
#include "../build/s6.h"

bool consume_tok(Tokens *toks, Token *tok, size_t i, TokenKind kind,
    Error *error) {
  static char buf[256];

  *tok = toks->items[i];

  if (tok->kind != kind)
    GIVE_ERROR_WITH_LEXEME("unexpected '%.*s'", *tok);

  return remove_token(toks, i);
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
  if (!append_token_symbol(syms, &name, value, &redefined)) return false;
  if (redefined)
    GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", name);

  if (sym_toks != NULL) {
    if (!append_token(name, sym_toks)) return false;
  }

  return true;

}

char *read_builtin_machine(Arena *arena, const char *path) {
  if (strcmp(path, "s6") == 0)
    return arena_sprintf(arena, "%.*s", src_mach_s6_mach_len, src_mach_s6_mach);
  else if (strcmp(path, "sim") == 0)
    return arena_sprintf(arena, "%.*s", src_mach_sim_mach_len, src_mach_sim_mach);
  else if (strcmp(path, "ref") == 0)
    return arena_sprintf(arena, "%.*s", src_mach_ref_mach_len, src_mach_ref_mach);
  else
    return NULL;
}

bool read_machine_definition(Arena *arena, const char *path,
    Symbols *regions, Symbols *unsupported_features, Symbols *features,
    Symbols *consts, Symbols *options, Symbols *customs, Error *error,
    Symbols *extra_opcodes) {
  static char buf[256];

  char *source = read_file(arena, path);
  if (source == NULL) {
    source = read_builtin_machine(arena, path);
    if (source == NULL) return false;
  }

  Tokens toks = {0};
  if (!lexer(source, path, &toks, error)) return false;

  Tokens feature_toks = {0};
  Tokens region_toks = {0};
  Tokens option_toks = {0};

  size_t i = 0;

  while (i < toks.count) {
    Token tok = toks.items[i];
    if (tok.kind == TOKEN_EOF) break;

    switch (tok.kind) {
      case TOKEN_CONST: {
        if (!consume_assign(&toks, i, consts, NULL, error)) return false;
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

        if (start < 0 || start > UINT16_MAX)
          GIVE_ERROR("region start address out of range", start_tok);
        if (end < 0 || end > UINT16_MAX)
          GIVE_ERROR("region end address out of range", end_tok);
        if (start > end)
          GIVE_ERROR("region start must not exceed end", end_tok);

        bool redefined;
        uint32_t value = ((uint32_t)start << 16) | end;
        if (!append_token_symbol(regions, &name, value, &redefined)) return false;
        if (redefined)
          GIVE_ERROR_WITH_LEXEME("'%.*s' is already defined", name);

        if (!append_token(name, &region_toks)) return false;
      } break;

      case TOKEN_OPTION: {
        if (!consume_assign(&toks, i, options, &option_toks, error)) return false;
      } break;

      case TOKEN_FEATURE: {
        if (!consume_assign(&toks, i, features, &feature_toks, error)) return false;
      } break;

      case TOKEN_CUSTOM: {
        if (!consume_assign(&toks, i, customs, NULL, error)) return false;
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

  if (!lookup_symbol("code", sizeof("code")-1, regions, NULL))
    GIVE_ERROR("machine missing required region: 'code'", error_tok);
  if (!lookup_symbol("data", sizeof("data")-1, regions, NULL))
    GIVE_ERROR("machine missing required region: 'data'", error_tok);

  for (size_t i = 0; i < region_toks.count; i++) {
    Token tok = region_toks.items[i];
    if (tok.length != 4 ||
        (memcmp(tok.start, "code", 4) != 0 &&
         memcmp(tok.start, "data", 4) != 0))
      GIVE_ERROR_WITH_LEXEME("unsupported region: '%.*s'", tok);
  }

  #define REGISTER_SUPPORTED(inst_name, kind) \
    if(!append_symbol((Symbol){ \
      .name = inst_name, \
      .length = sizeof(inst_name)-1, \
    }, &supported_##kind##s, NULL)) return false;

  Symbols supported_features = {0};
  Symbols supported_options = {0};

  REGISTER_SUPPORTED("time.ticks", feature)

  REGISTER_SUPPORTED("abort", option)
  REGISTER_SUPPORTED("break", option)

  for (size_t i = 0; i < feature_toks.count; i++) {
    Token tok = feature_toks.items[i];
    if (!lookup_symbol(tok.start, tok.length, &supported_features, NULL))
      GIVE_ERROR_WITH_LEXEME("unknown feature: '%.*s'", tok);
  }

  for (size_t i = 0; i < supported_features.count; i++) {
    Symbol feat = supported_features.items[i];
    if (!lookup_symbol(feat.name, feat.length, features, NULL)) {
      if (!append_symbol(feat, unsupported_features, NULL)) return false;
    }
  }

  if (!append_symbol((Symbol){
    .name = "abort",
    .length = sizeof("abort")-1,
  }, &supported_options, NULL)) return false;
  if (!append_symbol((Symbol){
    .name = "break",
    .length = sizeof("break")-1,
  }, &supported_options, NULL)) return false;

  for (size_t i = 0; i < option_toks.count; i++) {
    Token tok = option_toks.items[i];
    if (!lookup_symbol(tok.start, tok.length, &supported_options, NULL))
      GIVE_ERROR_WITH_LEXEME("unknown option: '%.*s'", tok);
  }

  bool opcode_used[256] = {0};

  #define ADD_OPCODE_TYPE(opcodes) \
    for (size_t i = 0; i < opcodes->count; i++) { \
      Symbol sym = opcodes->items[i]; \
      if (sym.value < 0 || sym.value > UINT8_MAX) \
        cli_error("opcode out of range (0-255)", "jalec"); \
      if (sym.value < 0x10) \
        cli_error("opcode collides with base instruction set", "jalec"); \
      if (opcode_used[sym.value]) \
        cli_error("machine file contains duplicate opcodes", "jalec"); \
      opcode_used[sym.value] = true; \
      bool redefined = false; \
      if (!append_symbol(sym, extra_opcodes, &redefined)) return false; \
      if (redefined) cli_error("machine file contains duplicate mnemonics", "jalec"); \
    }

  ADD_OPCODE_TYPE(features);
  ADD_OPCODE_TYPE(options);
  ADD_OPCODE_TYPE(customs);

  #undef ADD_OPCODE_TYPE

  free(supported_features.items);
  free(feature_toks.items);
  free(region_toks.items);
  free(option_toks.items);
  free(toks.items);

  return true;
}
