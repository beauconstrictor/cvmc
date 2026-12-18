#ifndef SYNTAX_H
#define SYNTAX_H

#include <stdlib.h>

#include "parser.h"

const char *token_colour(const char *text, size_t length,
    Colours cols);
const char *brace_colour(size_t nesting, Colours cols);

#endif // SYNTAX_H
