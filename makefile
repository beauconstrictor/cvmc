SANITIZERS = # -fsanitize=address,undefined,leak
SANITIZER_FLAGS = # -fno-omit-frame-pointer

CC = clang
WINCC = /ucrt64/bin/x86_64-w64-mingw32-gcc.exe
CFLAGS = -Wall -Wextra -Werror $(SANITIZERS) $(SANITIZER_FLAGS)
LDFLAGS = 
DEPFLAGS = -MMD -MP
TARGET = build/jalec

SRCS = $(wildcard src/*.c)
OBJS = $(patsubst src/%.c,build/%.o,$(SRCS))
STD_SRCS = $(wildcard src/std/*.jlec)
STDS = $(patsubst src/std/%.jlec,build/%.h,$(STD_SRCS))
DEFS_SRCS = $(wildcard src/mach/*.mach)
DEFS = $(patsubst src/mach/%.mach,build/%.h,$(DEFS_SRCS))

.PHONY: all
all: $(TARGET)

build:
	mkdir -p build

build/%.h: src/std/%.jlec | build
	xxd -i $< $@

build/%.h: src/mach/%.mach | build
	xxd -i $< $@

build/%.o: src/%.c $(STDS) $(DEFS) | build
	$(CC) $(CFLAGS) $(DEPFLAGS) -Isrc -c $< -o $@

$(TARGET): $(STDS) $(DEFS) $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@ $(LDFLAGS)

.PHONY: clean
clean:
	rm -rf build/

.PHONY: run
run: $(TARGET)
	#ASAN_SYMBOLIZER_PATH=/usr/bin/llvm-symbolizer \
	#ASAN_OPTIONS=symbolize=1:fast_unwind_on_malloc=0 \
	#$(TARGET) -r demos/primes.jlec
	$(CC) $(CFLAGS) vms/c.c -o build/vm
	./vms/javscript.js a.out

.PHONY: msys2
msys2: clean
	$(MAKE) CC=$(WINCC) LDFLAGS="$(LDFLAGS) -static" all

.PHONY: dbg
dbg: $(TARGET)
	gdb $(TARGET)

DEPS = $(OBJS:.o=.d)
-include $(DEPS)
