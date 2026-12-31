#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "parser.h"

#include "syntax.h"

static bool word_in(
    const char *text,
    size_t length,
    const char *const *words,
    size_t count
) {
    for (size_t i = 0; i < count; i++) {
        if (strlen(words[i]) == length &&
            memcmp(text, words[i], length) == 0) {
            return true;
        }
    }

    return false;
}


const char *token_colour(const char *text, size_t length,
   #define MATCHES(words) \
      word_in(text, length, words, sizeof(words) / sizeof(words[0]))

  Colours cols) {
  static const char *const loops[] = {
    "while", "do-while", "forever", "range", "times", "stop"
  };

  static const char *const conditionals[] = {
    "if", "unless", "if-else", "try", "catch",
    "raise", "reraise", "ignore"
  };

  static const char *const keywords[] = {
    "width", "size", "len",
    "var", "const", "enum", "extend", "struct", "type", "static",
    "region", "feature", "option", "custom",
    "import", "require", "include", "as",
    "get", "put", "load", "store", "at", "set", "unset",
    "do", "do8",
    "break", "abort", "assert",
    "exception", "exceptions.nameof",
    "drop-exception", "raised", "exception-was",
    "exception-name",
    "push-frame", "drop-frame", "push-local", "ref-local",
    "bind", "call", "icall"
  };

  static const char *const builtins[] = {
    "neg", "abs", "sgn", "set-sgn",
    "add", "sub", "inc", "dec", "mul",
    "div-mod", "div", "mod", "udiv-mod", "udiv", "umod",
    "pow", "sqrt", "nroot",

    "memset",

    "bit.shl", "bit.shr", "bit.not", "bit.and",
    "bit.nand", "bit.or", "bit.nor", "bit.xor",
    "bit.wise",

    "gt", "lt", "ge", "le", "eq", "ne", "bw", "ucmp",
    "min", "max", "clamp",

    "norm", "not", "and", "nand", "or", "nor", "xor",
    "dup", "drop", "swap", "over", "rot", "nip", "tuck",

    "alloc",

    "io.putc", "io.puti", "io.putu", "io.puts",
    "io.putl", "io.putb", "io.putf",
    "io.gets", "io.getc", "io.geti", "io.getf",

    "str.len", "str.end", "str.cpy", "str.cmp",

    "is.digit", "is.lower", "is.upper",
    "is.alpha", "is.alnum", "is.space",

    "time.ticks", "time.measure", "time.check",

    "rand.seed", "rand.next", "rand.state", "rand.range", "rand.float",

    "heap.alloc", "heap.free",

    "float.neg", "float.mul", "float.div",
    "float.add", "float.sub", "float.put",
    "float.repr", "float.from-int"
  };

  static const char *const types[] = {
    "byte", "char", "bool", "i8", "u8",
    "word", "int", "uint", "i16", "u16",
    "ptr", "func", "str", "exceptions", "locals",
    "size-t", "float", "time-t",
  };

  static const char *const enums_and_constants[] = {
    "exceptions.success",
    "exceptions.div-zero",
    "exceptions.root-neg",
    "exceptions.pow-neg",
    "exceptions.not-implemented",
    "exceptions.small-buf",
    "exceptions.no-mem",
    "exceptions.invalid-float",

    "locals.sentinel",
    "locals.alloc",
    "locals.stop",
    "locals.timestamp",

    "float.pi",
    "float.e"
  };

  static const char *const modules[] = {
    "float", "time", "rand", "heap", "bit", "str", "io", "is"
  };

  static const char *const booleans[] = {
    "true", "false"
  };

  static const char *const nulls[] = {
    "nil"
  };

  if (MATCHES(loops)
      || MATCHES(conditionals)
      || MATCHES(keywords))
    return cols.red;

  if (MATCHES(builtins))
    return cols.green;

  if (MATCHES(types) || MATCHES(modules))
    return cols.yellow;

  if (MATCHES(enums_and_constants)
      || MATCHES(booleans)
      || MATCHES(nulls))
    return cols.magenta;

  return cols.reset;

  #undef MATCHES
}

const char *brace_colour(size_t nesting, Colours cols) {
  const char *delimiter_colours[] = {
    cols.red,
    cols.yellow,
    cols.blue,
    cols.cyan,
    cols.green,
    cols.magenta,
  };

  return delimiter_colours[nesting
    % (sizeof(delimiter_colours)
      / sizeof(delimiter_colours[0]))];
}
