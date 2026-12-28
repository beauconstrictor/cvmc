# This is a minimal implementation of the Jalec VM in Python. It
# implements the base ISA, but no additional Features. 

import sys

memory = bytearray(65536)
stack: list[int] = []
pc = 0

def call(pc: int) -> None:
    while True:
        opcode = memory[pc]
        match opcode:
            case 0x00: # RET
                return
            case 0x01: # CALL
                call(stack.pop())
            case 0x02: # PUSH
                stack.append((memory[pc+1] << 8) | memory[pc+2])
                pc += 2
            case 0x03: # IF
                c = stack.pop()
                b = stack.pop()
                a = stack.pop()
                call(c if a == 0 else b)
            case 0x04: # WHIL
                b = stack.pop()
                a = stack.pop()
                call(a)
                while stack.pop():
                    call(b)
                    call(a)
            case 0x05: # SUB
                a = stack.pop()
                stack.append((stack.pop() - a) & 0xffff)
            case 0x06: # GT
                b = stack.pop()
                a = stack.pop()
                b = b - 0x10000 if b & 0x8000 else b
                a = a - 0x10000 if a & 0x8000 else a
                stack.append(int(a > b))
            case 0x07: # DUP
                stack.append(stack[-1])
            case 0x08: # DROP
                _ = stack.pop()
            case 0x09: # ROT
                stack.append(stack.pop(-3))
            case 0x0a: # GET
                a = stack.pop()
                stack.append((memory[a] << 8) | memory[a+1])
            case 0x0b: # PUT
                b = stack.pop()
                a = stack.pop()
                memory[b] = a >> 8
                memory[b+1] = a & 0xff
            case 0x0c: # LOAD
                stack.append(memory[stack.pop()])
            case 0x0d: # STORE
                a = stack.pop()
                memory[a] = stack.pop() & 0xff
            case 0x0e: # PUTC
                print(chr(stack.pop() & 0xff), end="", flush=True)
            case 0x0f: # GETS
                b = stack.pop()
                a = stack.pop()
                b = max(0, min(b, len(memory) - a))
                s = (input() + '\0')[:b].encode("ascii")
                memory[a:a + len(s)] = s
            case _:
                print("unsupported instruction")
                sys.exit(1)
        
        pc += 1

with open(sys.argv[1], "r") as f:
    bytecode = f.read()

for l in bytecode.splitlines():
    l = l.strip()
    if l == "T": continue
    toks = l.split()
    for tok in toks:
        if tok == ";": continue
        if tok.startswith(":"):
            pc = int(tok[1:], 16)
        elif tok.startswith("!"):
            call(int(tok[1:], 16))
        else:
            memory[pc] = int(tok, 16)
            pc += 1
