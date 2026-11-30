#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>

#include "errno.h"

#include "arena.h"

void *arena_alloc(Arena *arena, size_t size) {
  void *buf = malloc(size);
  ArenaAllocation *alloc = malloc(sizeof(ArenaAllocation));
  if (buf == NULL || alloc == NULL) {
    free(buf);
    errno = ENOMEM;
    return NULL;
  }

  alloc->prev = arena->latest;
  alloc->next = NULL;
  alloc->buf = buf;

  if (arena->latest != NULL) arena->latest->next = alloc;
  arena->latest = alloc;

  return buf;
}

void arena_free(Arena *arena) {
  ArenaAllocation *alloc = arena->latest;
  while (alloc != NULL) {
    free(alloc->buf);
    ArenaAllocation *prev = alloc->prev;
    free(alloc);
    alloc = prev;
  }
  arena->latest = NULL;
}

char *arena_sprintf(Arena *arena, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);

    va_list args_copy;
    va_copy(args_copy, args);
    int size = vsnprintf(NULL, 0, fmt, args_copy);
    va_end(args_copy);

    if (size < 0) {
        va_end(args);
        return NULL;
    }

    char *buffer = arena_alloc(arena, (size_t)size + 1);
    if (!buffer) {
        va_end(args);
        return NULL;
    }

    vsnprintf(buffer, (size_t)size + 1, fmt, args);
    va_end(args);

    return buffer;
}
