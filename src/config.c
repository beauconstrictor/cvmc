#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "parser.h"

static unsigned long read_hex(const char *s) {
  char buf[9];
  int j = 0;

  while (*s && *s != '\n' && j < 8) {
    if (!isspace((unsigned char)*s))
      buf[j++] = *s;
    s++;
  }

  buf[j] = '\0';
  return strtoul(buf, NULL, 16);
}

Symbols read_config(Arena *arena, const char *s) {
  Symbols syms = {0};

  while (s && *s) {
    const char *newline = strchr(s, '\n');
    const char *end = strchr(s, '=');

    if (newline == s) {
      s = newline + 1;
      continue;
    }

    if (!end || (newline && end > newline)) {
      s = newline ? newline + 1 : NULL;
      continue;
    }

    char name[256];
    size_t len = 0;

    for (const char *p = s; p < end; p++)
      if (!isspace((unsigned char)*p)) name[len++] = *p;

    name[len] = '\0';

    if (len > 0)
      append_symbol((Symbol) {
        .name = arena_sprintf(arena, "%s", name),
        .length = len,
        .value = read_hex(end + 1),
      }, &syms, NULL);

    s = newline ? newline + 1 : NULL;
  }

  return syms;
}
