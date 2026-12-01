#ifndef DESUGARER_H
#define DESUGARER_H

#include "tokeniser.h"
#include "parser.h"
#include "errors.h"

#define ANON_PREFIX "___inline_"
#define SCOPE_PREFIX "___scope_"

bool desugar(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error, int stage, bool verbose, Symbols *machine);

#endif // DESUGARER_H
