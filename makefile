SANITIZERS = # -fsanitize=address,undefined,leak
SANITIZER_FLAGS = # -fno-omit-frame-pointer

CC = clang
WINCC = /ucrt64/bin/x86_64-w64-mingw32-gcc.exe
CFLAGS = -Wall -Wextra -Werror -g $(SANITIZERS) $(SANITIZER_FLAGS)
LDFLAGS = 
DEPFLAGS = -MMD -MP
TARGET = build/cvmc

SRCS = $(wildcard src/*.c)
OBJS = $(patsubst src/%.c,build/%.o,$(SRCS))
STD_SRCS = $(wildcard src/std/*.cvm)
STDS = $(patsubst src/std/%.cvm,build/%.h,$(STD_SRCS))
DEFS_SRCS = $(wildcard src/machine/*.txt)
DEFS = $(patsubst src/machine/%.txt,build/%.h,$(DEFS_SRCS))

.PHONY: all
all: $(TARGET)

build:
	mkdir -p build

build/%.h: src/std/%.cvm | build
	xxd -i $< $@

build/%.h: src/machine/%.txt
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
	ASAN_SYMBOLIZER_PATH=/usr/bin/llvm-symbolizer \
	ASAN_OPTIONS=symbolize=1:fast_unwind_on_malloc=0 \
	$(TARGET) -r demos/fizzbuzz.cvm -m sim

.PHONY: msys2
msys2: clean
	$(MAKE) CC=$(WINCC) LDFLAGS="$(LDFLAGS) -static" all


PHONY: test
test: $(TARGET) | build
	stdbuf -oL $(TARGET) -r demos/tests.cvm 2>&1 | tee build/tests.txt

.PHONY: dbg
dbg: $(TARGET)
	gdb $(TARGET)

DEPS = $(OBJS:.o=.d)
-include $(DEPS)
