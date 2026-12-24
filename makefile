SANITIZERS = # -fsanitize=address,undefined,leak
SANITIZER_FLAGS = # -fno-omit-frame-pointer

CC = clang
CFLAGS = -Wall -Wextra -Werror -g $(SANITIZERS) $(SANITIZER_FLAGS)
DEPFLAGS = -MMD -MP
TARGET = build/cvmc

SRCS = $(wildcard src/*.c)
OBJS = $(patsubst src/%.c,build/%.o,$(SRCS))
STD_SRCS = $(wildcard src/std/*.cvm)
STDS = $(patsubst src/std/%.cvm,build/%.h,$(STD_SRCS))

.PHONY: all
all: $(TARGET)

build:
	mkdir -p build

build/%.h: src/std/%.cvm | build
	xxd -i $< $@

build/sim.h: src/machine/sim.txt
	xxd -i $< $@

build/%.o: src/%.c $(STDS) build/sim.h | build
	$(CC) $(CFLAGS) $(DEPFLAGS) -Isrc -c $< -o $@

$(TARGET): $(STDS) $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@

.PHONY: clean
clean:
	rm -rf build/

.PHONY: run
run: $(TARGET)
	ASAN_SYMBOLIZER_PATH=/usr/bin/llvm-symbolizer \
	ASAN_OPTIONS=symbolize=1:fast_unwind_on_malloc=0 \
	$(TARGET) -r demos/rpn-calculator.cvm -m src/machine/s6.txt

PHONY: test
test: $(TARGET) | build
	stdbuf -oL $(TARGET) -r demos/tests.cvm 2>&1 | tee build/tests.txt

.PHONY: dbg
dbg: $(TARGET)
	gdb $(TARGET)

DEPS = $(OBJS:.o=.d)
-include $(DEPS)
