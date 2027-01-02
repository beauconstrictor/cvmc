#!/usr/bin/env python3

# This is an educational implementation of the Jalec bytecode VM in
# Python, which implements the base ISA. Here is the Jalec machine
# definition for this VM:
#
# const locals-size = 8192
# const heap-size   = 16384
#
# region code = 0x0002 0x7fff
# region data = 0x8000 0xffff

import argparse

parser = argparse.ArgumentParser(
        description="A fully compliant Jalec VM in under 100 LOC")

_ = parser.add_argument("filename")

args = parser.parse_args()

try:
    with open(args.filename, "r") as f:
        bytecode = f.read()
except FileNotFoundError:
    parser.error(f"no such file or directory: {args.filename}")

memory = bytearray(65536)
stack: list[int] = []
pc = 0

def call(pc: int) -> None:
    while memory[pc]:
        match memory[pc]:
            case 0x01:  # CALL
                call(stack.pop())
            case 0x02:  # PUSH
                stack.append((memory[pc+1] << 8) | memory[pc+2])
                pc += 2
            case 0x03:  # if-else
                c = stack.pop()
                b = stack.pop()
                a = stack.pop()
                call(c if a == 0 else b)
            case 0x04:  # while
                b = stack.pop()
                a = stack.pop()
                call(a)
                while stack.pop():
                    call(b)
                    call(a)
            case 0x05:  # sub
                a = stack.pop()
                stack.append((stack.pop() - a) & 0xffff)
            case 0x06:  # gt
                stack.append(int(((stack.pop() + 0x8000) & 0xffff) < ((stack.pop() + 0x8000) & 0xffff)))
            case 0x07:  # dup
                stack.append(stack[-1])
            case 0x08:  # drop
                _ = stack.pop()
            case 0x09:  # rot
                stack.append(stack.pop(-3))
            case 0x0a:  # get
                addr = stack.pop()
                stack.append((memory[addr] << 8) | memory[addr+1])
            case 0x0b:  # put
                addr = stack.pop()
                word = stack.pop()
                memory[addr] = word >> 8
                memory[addr+1] = word & 0xff
            case 0x0c:  # load
                stack.append(memory[stack.pop()])
            case 0x0d:  # store
                addr = stack.pop()
                memory[addr] = stack.pop() & 0xff
            case 0x0e:  # io.putc
                print(chr(stack.pop() & 0xff), end="", flush=True)
            case 0x0f:  # io.gets
                size = stack.pop()
                buf = stack.pop()
                size = max(0, min(size, len(memory) - buf))
                line = input()
                if size > 0:
                    s = (line[:size - 1] + '\0').encode("ascii")
                    memory[buf:buf + len(s)] = s
            case _:
                parser.error(f"unsupported instruction: {memory[pc]:02x}")
        
        pc += 1

for l in bytecode.splitlines():
    for token in l.strip().split():
        if token == "T" or token == ";":
            continue
        elif token.startswith(":"):
            pc = int(token[1:], 16)
        elif token.startswith("!"):
            call(int(token[1:], 16))
        else:
            memory[pc] = int(token, 16)
            pc += 1
