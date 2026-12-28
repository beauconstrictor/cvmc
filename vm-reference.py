# This is a minimal implementation of the Jalec VM in Python. It
# implements the base ISA, but no additional Features. 

import sys

memory = bytearray(65536)
stack: list[int] = []
pc = 0

def call(pc: int) -> None:
    while True:
        opcode = memory[pc]
        if opcode == 0x00: return
        elif opcode == 0x01: call(stack.pop()) # CALL
        elif opcode == 0x02: # PUSH
            stack.append((memory[pc+1] << 8) | memory[pc+2])
            pc += 2
        elif opcode == 0x03: # IF
            c = stack.pop()
            b = stack.pop()
            a = stack.pop()
            call(c if a == 0 else b)
        elif opcode == 0x04: # WHIL
            b = stack.pop()
            a = stack.pop()
            call(a)
            while stack.pop():
                call(b)
                call(a)
        elif opcode == 0x05: # SUB
            a = stack.pop()
            stack.append((stack.pop() - a) & 0xffff)
        elif opcode == 0x06: # GT
            stack.append(int(((stack.pop() + 0x8000) & 0xffff) < ((stack.pop() + 0x8000) & 0xffff)))
        if opcode == 0x07: stack.append(stack[-1]) # DUP
        if opcode == 0x08: _ = stack.pop() # DROP
        if opcode == 0x09: stack.append(stack.pop(-3)) # ROT
        elif opcode == 0x0a: # GET
            stack.append((memory[stack[-1]] << 8) | memory[stack.pop()+1])
        elif opcode == 0x0b: # PUT
            b = stack.pop()
            memory[b] = stack[-1] >> 8
            memory[b+1] = stack.pop() & 0xff
        elif opcode == 0x0c: # LOAD
            stack.append(memory[stack.pop()])
        elif opcode == 0x0d: # STORE
            a = stack.pop()
            memory[a] = stack.pop() & 0xff
        elif opcode == 0x0e: # PUTC
            print(chr(stack.pop() & 0xff), end="", flush=True)
        elif opcode == 0x0f: # GETS
            b = stack.pop()
            a = stack.pop()
            b = max(0, min(b, len(memory) - a))
            s = (input() + '\0')[:b].encode("ascii")
            memory[a:a + len(s)] = s
        
        pc += 1

with open(sys.argv[1], "r") as f:
    for l in (l.strip() for l in f.read().splitlines()):
        for tok in l.split():
            if tok.startswith(":"): pc = int(tok[1:], 16)
            elif tok.startswith("!"): call(int(tok[1:], 16))
            else:
                try: memory[pc] = int(tok, 16)
                except ValueError: pass
                pc += 1
