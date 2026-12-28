#ifndef MACHINE_H
#define MACHINE_H

#include "parser.h"

bool read_machine_definition(Arena *arena, const char *path,
    Symbols *regions, Symbols *unsupported_features, Symbols *features,
    Symbols *consts, Symbols *options, Symbols *customs, Error *error);

#endif // MACHINE_H
