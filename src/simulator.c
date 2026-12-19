#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "assembler.h"
#include "parser.h"

#include "simulator.h"

int hex_nibble(char c) {
  if (c >= '0' && c <= '9')
      return c - '0';
  if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
  if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
  return -1;
}

uint8_t read_hex(const char *s) {
  // we don't actually check it's valid hex because this it always is
  // as it comes directly from the assembler
  int val = hex_nibble(*s++) << 4;
  val |= hex_nibble(*s);
  return val; 
}

uint16_t read_hex_addr(const char *s) {
  // we don't actually check it's valid hex because this it always is
  // as it comes directly from the assembler
  int val = read_hex(s) << 8;
  s += 2;
  return val | read_hex(s);
}

typedef struct {
  uint16_t data[1024];
  size_t head;
} DStack;

bool dstack_push(DStack *dstack, uint16_t val) {
  if (dstack->head >= 1024) return false;
  dstack->data[dstack->head++] = val;
  return true;
}

bool dstack_pop(DStack *dstack, uint16_t *val) {
  if (dstack->head == 0) return false;
  *val = dstack->data[--dstack->head];
  return true;
}

typedef enum {
  DEBUGGER_CONTINUE,
  DEBUGGER_STEP
} DebuggerMode;

typedef struct {
  const char *mnemonic;
  uint16_t a;
  uint16_t b;
  uint16_t c;
  bool a_is_callable;
  bool b_is_callable;
  bool c_is_callable;
  int op_count;
} Instruction;

void dump_stack(FILE *f, DStack *dstack) {
  Colours cols = get_colours();

  fprintf(f, "%s<", cols.bold);
  for (size_t i = 0; i < dstack->head; i++)
    fprintf(f, "%d ", dstack->data[i]);
  if (dstack->head > 0) fprintf(f, "\b");
  fprintf(f, ">%s\n", cols.reset);
}


const char *get_name(Arena *arena, uint16_t addr, int *len,
    Symbols *syms) {
  const char *name = NULL;

  for (size_t i = 0; i < syms->count; i++) {
    Symbol s = syms->items[i];
    if (s.value != addr) continue;
    name = s.name;
    *len = s.length;
    break;
  }
  if (name != NULL) return name;

  *len = snprintf(NULL, 0, "%d (0x%04x)", addr, addr) ;
  char *backup = arena_alloc(arena, *len + 1);
  snprintf(backup, *len + 1, "%d (0x%04x)", addr, addr);
  return backup;
}

void dump_inst(Arena *arena, FILE *f, Instruction *inst,
    Symbols *syms) {
  Colours cols = get_colours();

  #define PRINT_OPERAND(letter) \
    do { \
      if (inst->letter##_is_callable) {\
        name = get_name(arena, inst->letter, &len, syms); \
        fprintf(f, "%.*s ", len, name); \
      } else { \
        fprintf(f, "%d ", inst->letter); \
      } \
    } while (false)

  int len;
  const char *name;

  fprintf(f, "%s%s%s ", cols.yellow, inst->mnemonic, cols.reset);
  if (inst->op_count > 0) PRINT_OPERAND(a);
  if (inst->op_count > 1) PRINT_OPERAND(b);
  if (inst->op_count > 2) PRINT_OPERAND(c);

  #undef PRINT_OPERAND
}

DebuggerMode debugger(Arena *arena, Instruction inst, DStack *dstack,
    Symbols *syms) {
  static char buf[256];

  #define COMMAND(name) \
    (strcmp(buf, name) == 0 || (buf[0] == name[0] && buf[1] == '\0'))
  fflush(stdout);

  Colours cols = get_colours();
 
  dump_inst(arena, stderr, &inst, syms);
  fprintf(stderr, "\t%sresulting stack: %s", cols.dim, cols.reset);
  dump_stack(stderr, dstack);

  fprintf(stderr, "%stype 'help' for help %s%s(dbg) %s", cols.dim,
      cols.reset, cols.bold, cols.reset);

  char inp[256];
  fgets(inp, sizeof(inp), stdin);
  inp[strcspn(inp, "\n")] = '\0';
  if (strlen(inp) > 0) strcpy(buf, inp);

  if (COMMAND("help")) {
    fprintf(stderr, "help - show this help\n");
    fprintf(stderr, "step - execute a single instruction\n");
    fprintf(stderr, "continue - resume program\n");
    fprintf(stderr, "abort - exit to command line\n");
    return debugger(arena, inst, dstack, syms);
  } else if (COMMAND("step")) {
    return DEBUGGER_STEP;
  } else if (COMMAND("continue")) {
    return DEBUGGER_CONTINUE;
  } else if (COMMAND("abort")) {
    cli_error("abort", "dbg");
    exit(0); 
    return DEBUGGER_CONTINUE;
  } else {
    fprintf(stderr, "%s%sdbg: %sunknown command\n", cols.red, cols.bold, cols.reset);
    return debugger(arena, inst, dstack, syms);
  }
}

void set_locals_len(uint8_t *memory, uint16_t addr, uint16_t val) {
  memory[addr] = val >> 8;
  memory[addr+1] = val & 0xff;
}

uint16_t get_locals_len(uint8_t *memory, uint16_t addr) {
  return (memory[addr] << 8) | memory[addr+1];
}

uint16_t inc_locals_len(uint8_t *memory, uint16_t addr) {
  uint16_t orig = get_locals_len(memory, addr);
  set_locals_len(memory, addr, orig+1);
  return orig;
}

const char *execute(Arena *arena, DStack *dstack, uint16_t addr,
    uint8_t *memory, int memsize, Symbols *syms, Symbols *vars,
    size_t stack_depth, size_t max_depth, uint16_t sentinel) {
  char buf[256];

  int name_len;
  const char *name = get_name(arena, addr, &name_len, syms);

  Colours cols = get_colours();

  #define THROW(msg) \
        do { \
          const char *err_msg = arena_sprintf(arena, \
              "  %sat%s '%s%.*s%s'\n\n%s%scvmc: %s%s in '%s%.*s%s'", \
              cols.dim, cols.reset, cols.yellow, (int)name_len, name, \
              cols.reset, cols.red, cols.bold, cols.reset, msg, \
              cols.yellow, (int)name_len, name, cols.reset)+1; \
          return err_msg; \
        } while (false)

  #define POP(var) \
        do { \
          if (!dstack_pop(dstack, &var)) \
            THROW("stack underflow"); \
        } while (false)

  #define PUSH(var) \
        do { \
          if (!dstack_push(dstack, var)) \
            THROW("stack overflow"); \
        } while (false)

  #define BINARY_OPERATOR(opcode, operation) \
        case OPCODE_##opcode: { \
          uint16_t ub; \
          POP(ub); \
          uint16_t ua; \
          POP(ua); \
          int16_t a = ua; \
          int16_t b = ub; \
          PUSH(operation); \
          inst = (Instruction){ \
            .mnemonic = #operation, \
            .a = a, \
            .b = b, \
            .op_count = 2, \
          }; \
        } break;

  #define CALL(addr) \
    do { \
        const char *error = execute(arena, dstack, addr, memory, \
            memsize, syms, vars, stack_depth+1, max_depth, sentinel); \
        if (error != NULL) { \
          size_t size = snprintf(NULL, 0, "  %sat%s '%s%.*s%s'\n%s", \
              cols.dim, cols.reset, cols.yellow, (int)name_len, \
              name, cols.reset, error) + 1; \
          char *msg = arena_alloc(arena, size); \
          snprintf(msg, size, "  %sat%s '%s%.*s%s'\n%s", cols.dim, \
              cols.reset, cols.yellow, (int)name_len, name, \
              cols.reset, error); \
          return msg; \
        } \
    } while (false)

  if (stack_depth > max_depth)
    THROW("call stack exhausted");

  bool single_step = false;

  Instruction inst = {
    .mnemonic = "call",
    .a = addr,
    .b = 0,
    .c = 0,
    .a_is_callable = true,
    .b_is_callable = false,
    .c_is_callable = false,
    .op_count = 1,
  };

  long locals_addr;
  if (!lookup_symbol("__locals", sizeof("__locals")-1, vars, &locals_addr))
    THROW("undefined symbol '__locals'");
  uint8_t *locals = memory + locals_addr;

  long l_len_addr;
  if (!lookup_symbol("__locals-len", sizeof("__locals-len")-1, vars, &l_len_addr))
    THROW("undefined symbol '__locals-len'");

  for (;;) {
    if (addr >= memsize) return "segmentation fault";
    uint8_t opcode = memory[addr];

    switch (opcode) {
      case OPCODE_CALL: {
        uint16_t subroutine;
        POP(subroutine);

        inst = (Instruction){
          .mnemonic = "call",
          .a = subroutine,
          .a_is_callable = true,
          .op_count = 1,
        };

        CALL(subroutine);
      } break;

      case OPCODE_PUSH: {
        if (addr >= memsize - 2) return "segmentation fault";
        uint16_t val = (memory[addr+1] << 8) | memory[addr + 2];
        addr += 2;
        PUSH(val);

        inst = (Instruction){
          .mnemonic = "number",
          .a = val,
          .op_count = 1,
        };
      } break;

      case OPCODE_RET: {
        inst = (Instruction){
          .mnemonic = "ret",
        };

        return NULL;
      } break;

      case OPCODE_IF: {
        uint16_t false_block;
        POP(false_block);
        uint16_t true_block;
        POP(true_block);
        uint16_t condition;
        POP(condition);

        inst = (Instruction){
          .mnemonic = "if-else",
          .a = condition,
          .b = true_block,
          .c = false_block,
          .a_is_callable = 1,
          .op_count = 3,
        };

        if (condition == 0)
          CALL(false_block);
        else
          CALL(true_block);
      } break;

      case OPCODE_WHIL: {
        uint16_t subroutine;
        POP(subroutine);
        uint16_t checker;
        POP(checker);
        uint16_t condition;
 
        inst = (Instruction){
          .mnemonic = "while",
          .a = checker,
          .b = subroutine,
          .a_is_callable = 1,
          .op_count = 2,
        };

        CALL(checker);
        POP(condition);

        while (condition) {
          CALL(subroutine);
          CALL(checker);
          POP(condition);
        }
      } break;

      BINARY_OPERATOR(ADD, a + b)
      BINARY_OPERATOR(SUB, a - b)

      BINARY_OPERATOR(GT,  a > b)

      case OPCODE_DUP: {
        uint16_t val;
        POP(val);
        PUSH(val);
        PUSH(val);

        inst = (Instruction){
          .mnemonic = "dup",
          .a = val,
          .op_count = 1,
        };
      } break;

      case OPCODE_DROP: {
        uint16_t val;
        POP(val);

        inst = (Instruction){
          .mnemonic = "drop",
          .a = val,
          .op_count = 1,
        };
      } break;

      case OPCODE_SWAP: {
        uint16_t b;
        POP(b);
        uint16_t a;
        POP(a);
        PUSH(b);
        PUSH(a);

        inst = (Instruction){
          .mnemonic = "swap",
          .a = a,
          .b = b,
          .op_count = 2,
        };
      } break;

      case OPCODE_ROT: {
        uint16_t c;
        POP(c);
        uint16_t b;
        POP(b);
        uint16_t a;
        POP(a);
        PUSH(b);
        PUSH(c);
        PUSH(a);

        inst = (Instruction){
          .mnemonic = "rot",
          .a = a,
          .b = b,
          .c = c,
          .op_count = 3,
        };
      } break;

      case OPCODE_LOAD: {
        uint16_t a;
        POP(a);
        PUSH(memory[a]);

        inst = (Instruction){
          .mnemonic = "load",
          .a = a,
          .op_count = 1,
        };
      } break;

      case OPCODE_STORE: {
        uint16_t a;
        POP(a);
        uint16_t val;
        POP(val);
        memory[a] = val & 0xff;
        
        inst = (Instruction){
          .mnemonic = "store",
          .a = a,
          .b = val,
          .op_count = 2,
        };
      } break;

      case OPCODE_GET: {
        uint16_t a;
        POP(a);

        if (a == 65535)
          return "memory read out of bounds";

        PUSH((memory[a] << 8) | memory[a+1]);

        inst = (Instruction){
          .mnemonic = "get",
          .a = a,
          .op_count = 1,
        };
      } break;

      case OPCODE_PUT: {
        uint16_t a;
        POP(a);
        uint16_t val;
        POP(val);

        if (a == 65535)
          return "memory write out of bounds";

        memory[a] = val >> 8;
        memory[a+1] = val & 0xff;

        inst = (Instruction){
          .mnemonic = "put",
          .a = a,
          .b = val,
          .op_count = 2,
        };
      } break;

      case OPCODE_PUTC: {
        uint16_t val;
        POP(val);
        fputc(val, stdout);
        fflush(stdout);

        inst = (Instruction){
          .mnemonic = "putc",
          .a = val,
          .op_count = 1,
        };
      } break;

      case OPCODE_GETS: {
        uint16_t size;
        POP(size);
        uint16_t addr;
        POP(addr);
        if (addr+size > 65536)
          return "gets buffer too large";
        assert(sizeof(char) == sizeof(uint8_t));
        char *buf = (char *)(memory + addr);
        if (fgets(buf, size, stdin) == NULL && size > 0)
          buf[0] = '\0';
        else if (size > 0)
          buf[strcspn(buf, "\n")] = '\0';

        inst = (Instruction){
          .mnemonic = "gets",
          .a = addr,
          .b = size,
          .op_count = 2,
        };

      } break;

      case OPCODE_ABORT: {
        uint16_t ptr;
        POP(ptr);
        const char *msg = (const char *)memory + ptr;
        char buf[256];
        snprintf(buf, sizeof(buf), "%.*s", 65535-ptr, msg);
        THROW(buf);
      } break;

      case OPCODE_BREAK: {
        Colours cols = get_colours();
        int name_len;
        const char *name = get_name(arena, addr, &name_len, syms);

        fprintf(stderr, "%s%sdbg: %sbreakpoint hit in '%s%.*s%s' (address %d) \n",
            cols.red, cols.bold, cols.reset,
            cols.yellow, name_len, name, cols.reset,
            addr);

        DebuggerMode mode = debugger(arena, inst, dstack, syms);

        if (mode == DEBUGGER_STEP) 
          single_step = true;

      } break;

      // NOTE: these locals instructions aren't mentioned in the
      //       assembler's mnemonic list. this means that they are
      //       disabled by default and the language's implementations
      //       are used instead. as they are a common source of bugs,
      //       it may be worthwhile to re-enable these functions if
      //       a bug is proving hard to track down. to do this, just
      //       add the relevant mnemonics to the INSTRUCTIONS x-macro
      //       (opcodes are already defined).

      case OPCODE_PUSH_LOCAL: {
        uint16_t size;
        POP(size);
        uint16_t uid;
        POP(uid);

        for (uint16_t i = 0; i < size; i++)
          locals[inc_locals_len(memory, l_len_addr)] = 0;

        locals[inc_locals_len(memory, l_len_addr)] = size >> 8;
        locals[inc_locals_len(memory, l_len_addr)] = size & 0xff;
        locals[inc_locals_len(memory, l_len_addr)] = uid >> 8;
        locals[inc_locals_len(memory, l_len_addr)] = uid & 0xff;

        if (get_locals_len(memory, l_len_addr) > 1024)
          THROW("locals overflow");
      } break;

      case OPCODE_PUSH_FRAME: {
        locals[inc_locals_len(memory, l_len_addr)] = 0;
        locals[inc_locals_len(memory, l_len_addr)] = 0;
        locals[inc_locals_len(memory, l_len_addr)] = sentinel >> 8;
        locals[inc_locals_len(memory, l_len_addr)] = sentinel & 0xff;

        if (get_locals_len(memory, l_len_addr) > 1024)
          THROW("locals overflow");
      } break;

      case OPCODE_DROP_FRAME: {
        bool found = false;

        int i = (int)get_locals_len(memory, l_len_addr) - 1;

        while (i >= 3) {
          uint16_t uid = locals[i--];
          uid |= (uint16_t)locals[i--] << 8;
          uint16_t size = locals[i--];
          size |= (uint16_t)locals[i--] << 8;

          int var_addr = i - (int)size + 1;
          if (var_addr < 0) break;

          if (uid == sentinel && size == 0) {
            set_locals_len(memory, l_len_addr, i + 1);
            found = true;
            break;
          }

          i -= (int)size;
        }

        if (!found)
          set_locals_len(memory, l_len_addr, 0);
      } break;

      case OPCODE_REF_LOCAL: {
        uint16_t var;
        POP(var);

        int i = (int)get_locals_len(memory, l_len_addr) - 1;
        bool found = false;
        uint16_t addr = 0;

        while (i >= 3) {
          uint16_t uid = locals[i--];
          uid |= (uint16_t)locals[i--] << 8;
          uint16_t size = locals[i--];
          size |= (uint16_t)locals[i--] << 8;

          int var_addr = i - (int)size + 1;
          if (var_addr < 0) break;

          if (uid == var) {
            addr = (uint16_t)var_addr;
            found = true;
            break;
          }

          i -= (int)size;
        }
  
        if (!found) THROW("reference to non-existent variable, most likely a result of memory corruption");
        addr += locals_addr;
        PUSH(addr);
      } break;

      default: {
        inst = (Instruction){
          .mnemonic = "unknown",
          .a = 0,
          .b = 0,
          .c = 0,
          .a_is_callable = false,
          .b_is_callable = false,
          .c_is_callable = false,
          .op_count = 0,
        };

        snprintf(buf, sizeof(buf), "unsupported opcode: 0x%02x", opcode);
        THROW(buf);
      } break;
    }

    if (single_step && memory[addr] != OPCODE_BREAK) {
      DebuggerMode mode = debugger(arena, inst, dstack, syms);
      single_step = mode == DEBUGGER_STEP;
    }

    addr++;
  }

  #undef PUSH
  #undef POP
  #undef CALL
  #undef THROW
}

bool simulate(Arena *arena, const char *s, Symbols *syms,
    Symbols *vars, size_t depth) {
  int addr = -1;

  uint8_t memory[65536] = {0};

  DStack dstack = {0};

  long sentinel;
  if (!lookup_symbol("locals.sentinel", sizeof("locals.sentinel")-1,
        vars, &sentinel))
    cli_error("locals.sentinel is undefined", "cvmc");

  while (*s) {
    char c = *s++;

    if (strchr("\n T", c)) continue;

    if (c == ';') {
      addr = -1;
    } else if (addr >= 0) {
      memory[addr++] = read_hex(s - 1);
      s += 1;
    } else if (c == ':') {
      addr = read_hex_addr(s);
      s += 4;
    } else if (c == '!') {
      const char *error = execute(arena, &dstack, read_hex_addr(s), memory,
          sizeof(memory), syms, vars, 0, depth, sentinel);
      if (error) {
        Colours cols = get_colours();
        fprintf(stderr, "%straceback (most recent call last): %s\n", cols.magenta, cols.reset);
        fprintf(stderr, "%s\n", error);
        return false;
      }
    }
  }

  return true;
}
