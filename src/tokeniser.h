#ifndef TOKENISER_H
#define TOKENISER_H

#include <stdio.h>
#include <stdlib.h>

#include "errors.h"

#define REQUIRE_WORD "require"
#define FEATURE_WORD "feature"
#define INCLUDE_WORD "include"
#define REGION_WORD "region"
#define IMPORT_WORD "import"
#define OPTION_WORD "option"
#define CUSTOM_WORD "custom"
#define EXTEND_WORD "extend"
#define STRUCT_WORD "struct"
#define STATIC_WORD "static"
#define CONST_WORD "const"
#define TYPE_WORD "type"
#define ENUM_WORD "enum"
#define VAR_WORD "var"
#define AS_WORD "as"

#define TOKEN_TYPES \
  X(DEFINITION) \
  X(FEATURE) \
  X(LSQUARE) \
  X(RSQUARE) \
  X(REQUIRE) \
  X(INCLUDE) \
  X(REGION) \
  X(OPTION) \
  X(CUSTOM) \
  X(IMPORT) \
  X(EXTEND) \
  X(NUMBER) \
  X(STRING) \
  X(LBRACE) \
  X(RBRACE) \
  X(ASSIGN) \
  X(STRUCT) \
  X(STATIC) \
  X(LPARA) \
  X(RPARA) \
  X(CONST) \
  X(COLON) \
  X(FLOAT) \
  X(WORD) \
  X(ADDR) \
  X(ENUM) \
  X(TYPE) \
  X(BYTE) \
  X(VAR) \
  X(EOF) \
  X(AS)

#define X(name) TOKEN_##name,

typedef enum {
  TOKEN_TYPES
} TokenKind;

#undef X

typedef struct {
  TokenKind kind;
  const char *start;
  size_t length;
  Location location;
} Token;

typedef struct {
  Token *items;
  size_t count;
  size_t capacity;
} Tokens;

bool append_token(Token tok, Tokens *tokens);
bool insert_token(Tokens *tokens, size_t index, Token tok);
bool remove_token(Tokens *tokens, size_t index);

const char *token_kind_name(TokenKind kind);
bool lexer(const char *s, const char *path, Tokens *tokens, Error *error);
void delexer(Tokens *toks, FILE *f);

#endif // TOKENISER_H
