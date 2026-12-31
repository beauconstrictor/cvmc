#ifndef DESUGARER_H
#define DESUGARER_H

#include "tokeniser.h"
#include "parser.h"
#include "errors.h"

#define ANON_PREFIX "block @ "
#define SCOPE_PREFIX "__scope_"

bool desugar(Arena *arena, Tokens *toks, Symbols *syms,
    Error *error, int stage, bool verbose, Symbols *machine,
    Symbols *imported, bool nostdlib);

#endif // DESUGARER_H
