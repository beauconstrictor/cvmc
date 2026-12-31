// This is an implementation of the Jalec bytecode VM in C. It is
// not particularly safe, and omits a lot of possible error
// handling, but it's a quick and easy way to get your Jalec code
// running anywhere you can run C. Here is the Jalec machine
// definition for this VM:
//
// const locals-size = 8192
// const heap-size   = 16384
//
// region code = 0x0002 0x7fff
// region data = 0x8000 0xffff

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#define HELP \
  "Usage: %s BYTECODE\n" \
  "Execute Jalec bytecode programs." \
  "\n" \
  "Options:\n" \
  "\t-h     Show this message and exit\n"\

uint8_t memory[65536] = {0};
uint16_t dstack[256] = {0};
int sp = 0;

char *read_file(const char *path) {
  FILE *file = fopen(path, "rb");

  if (file == NULL)
    return NULL;

  fseek(file, 0, SEEK_END);
  long size = ftell(file);
  rewind(file);

  if (size < 0) {
    fclose(file);
    return NULL;
  }

  char *contents = malloc(size + 1);

  if (contents == NULL) {
    fclose(file);
    errno = ENOMEM;
    return NULL;
  }

  size_t bytes_read = fread(contents, 1, size, file);

  fclose(file);

  if (bytes_read != (size_t)size) {
    free(contents);
    return NULL;
  }

  contents[bytes_read] = '\0';

  return contents;
}

uint16_t pop(const char *bin) {
  if (sp <= 0) {
    fprintf(stderr, "%s: stack underflow\n", bin);
    exit(1);
  }

  return dstack[--sp];
}

void push(uint16_t val, const char *bin) {
  if (sp >= (int)(sizeof(dstack)/sizeof(dstack[0]))) {
    fprintf(stderr, "%s: stack overflow\n", bin);
    exit(1);
  }

  dstack[sp++] = val;
}

void call(uint16_t pc, const char *bin) {
  while (memory[pc]) {
    switch (memory[pc]) {
      case 0x01:
        call(pop(bin), bin);
        break;
      case 0x02:
        if (pc > 0xfffd) goto err;
        push((memory[pc + 1] << 8) | memory[pc + 2], bin);
        pc += 2;
        break;
      case 0x03: {
        uint16_t false = pop(bin);
        uint16_t true = pop(bin);
        uint16_t condition = pop(bin);
        if (condition == 0) call(false, bin);
        else call(true, bin);
      } break;
      case 0x04: {
        uint16_t body = pop(bin);
        uint16_t condition = pop(bin);
        call(condition, bin);
        while (pop(bin)) {
          call(body, bin);
          call(condition, bin);
        }
      } break;
      case 0x05: {
        uint16_t b = pop(bin);
        uint16_t a = pop(bin);
        push(a - b, bin);
      } break;
      case 0x06: {
        int16_t b = pop(bin);
        int16_t a = pop(bin);
        push(a > b, bin);
      } break;
      case 0x07: {
        uint16_t a = pop(bin);
        push(a, bin);
        push(a, bin);
      } break;
      case 0x08:
        pop(bin);
        break;
      case 0x09: {
        uint16_t c = pop(bin);
        uint16_t b = pop(bin);
        uint16_t a = pop(bin);
        push(b, bin);
        push(c, bin);
        push(a, bin);
      } break;
      case 0x0a: {
        uint16_t a = pop(bin);
        if (a <= 1 || a == 0xffff) goto err;
        push((memory[a] << 8) | memory[a+1], bin);
      } break;
      case 0x0b: {
        uint16_t a = pop(bin);
        uint16_t v = pop(bin);
        if (a <= 1 || a == 0xffff) goto err;
        memory[a] = v >> 8;
        memory[a+1] = v & 0xff;
      } break;
      case 0x0c: {
        uint16_t a = pop(bin);
        if (a <= 1) goto err;
        push(memory[a], bin);
      } break;
      case 0x0d: {
        uint16_t a = pop(bin);
        uint16_t v = pop(bin);
        if (a <= 1) goto err;
        memory[a] = v & 0xff;
      } break;
      case 0x0e:
        putchar(pop(bin));
        fflush(stdout);
        break;
      case 0x0f: {
        uint16_t siz = pop(bin);
        uint16_t a = pop(bin);

        if (a <= 1) goto err;
        if (a+siz > 65536) {
          fprintf(stderr, "%s: not enough memory for gets\n", bin);
          exit(1);
        }

        char *buf = (char *)(memory + a);
        if (fgets(buf, siz, stdin) == NULL && siz > 0)
          buf[0] = '\0';
        else if (siz > 0)
          buf[strcspn(buf, "\n")] = '\0';
      } break;
      default:
        fprintf(stderr, "%s: unsupported instruction\n", bin);
        exit(1);
    }

    pc++;
  }

  return;

err:
  fprintf(stderr, "%s: invalid pointer dereference\n", bin);
  exit(1);
}

void load(const char *s, const char *bin) {
  uint16_t pc = 0;

  while (*s) {
    switch (*s) {
      case 'T':
      case ';':
      case ' ':
      case '\n':
        s++;
        break;

      case ':':
        s++;
        pc = strtol(s, NULL, 16);
        if (s[0] && s[1] && s[2] && s[3]) s += 4;
        else goto err;
        break;

      case '!':
        s++;
        call(strtol(s, NULL, 16), bin);
        if (s[0] && s[1] && s[2] && s[3]) s += 4;
        else goto err;
        break;

      default:
        memory[pc++] = strtol(s, NULL, 16);
        if (s[1]) s += 2;
        else goto err;
    }
  }

  return;

err:
  fprintf(stderr, "%s: malformed bytecode\n", bin);
  exit(1);
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr,
        "%s: Usage: BYTECODE\nTry passing -h for more information.\n",
        argv[0]);
    return 1;
  }

  if (argv[1][0] == '-' && argv[1][1] == 'h' && argv[1][2] == '\0') {
    fprintf(stdout, HELP, argv[0]);
    return 0;
  }

  char *f = read_file(argv[1]);

  if (f == NULL) {
    perror(argv[0]);
    return 1;
  }

  load(f, argv[0]);

  free(f);

  return 0;
}
