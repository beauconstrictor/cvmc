#ifndef ARENA_H
#define ARENA_H

#include <stdlib.h>

struct ArenaAllocation {
  struct ArenaAllocation *next;
  struct ArenaAllocation *prev;
  void *buf;
};

typedef struct ArenaAllocation ArenaAllocation;

typedef struct {
  ArenaAllocation *latest;
} Arena;

void *arena_alloc(Arena *arena, size_t size);
void arena_free(Arena *arena);
char *arena_sprintf(Arena *arena, const char *fmt, ...);

#endif // ARENA_H
