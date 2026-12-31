#!/usr/bin/env node

// This is an implementation of the Jalec bytecode VM in JS. It is
// not particularly safe, and omits a lot of possible error
// handling, but it's a quick and easy way to get your Jalec code
// running anywhere you can run JS. Here is the Jalec machine
// definition for this VM:
//
// const locals-size = 8192
// const heap-size   = 16384
//
// region code = 0x0002 0x7fff
// region data = 0x8000 0xffff

const fs = require("node:fs");
const path = require("node:path");

const HELP = (bin) =>
  `Usage: ${bin} BYTECODE\n` +
  `Execute Jalec bytecode programs.\n\n` +
  `Options:\n` +
  `\t-h     Show this message and exit\n`;

const memory = new Uint8Array(65536);
const dstack = new Uint16Array(256);
let sp = 0;

function die(bin, msg) {
  process.stderr.write(`${bin}: ${msg}\n`);
  process.exit(1);
}

function pop(bin) {
  if (sp <= 0) die(bin, "stack underflow");
  return dstack[--sp];
}

function push(val, bin) {
  if (sp >= dstack.length) die(bin, "stack overflow");
  dstack[sp++] = val;
}

function readLineStdin() {
  const bytes = [];
  const buf = Buffer.alloc(1);
  while (true) {
    let bytesRead = 0;
    try {
      bytesRead = fs.readSync(0, buf, 0, 1, null);
    } catch {
      break;
    }
    if (bytesRead === 0 || buf[0] === 0x0a) break;
    if (buf[0] !== 0x0d) bytes.push(buf[0]);
  }
  return Buffer.from(bytes);
}

function call(pc, bin) {
  while (memory[pc] !== 0) {
    switch (memory[pc]) {
      case 0x01:
        call(pop(bin), bin);
        break;
      case 0x02:
        if (pc > 0xfffd) die(bin, "invalid pointer dereference");
        push((memory[pc + 1] << 8) | memory[pc + 2], bin);
        pc = (pc + 2) & 0xffff;
        break;
      case 0x03: {
        const falseAddr = pop(bin);
        const trueAddr = pop(bin);
        const condition = pop(bin);
        call(condition === 0 ? falseAddr : trueAddr, bin);
      } break;
      case 0x04: {
        const body = pop(bin);
        const condition = pop(bin);
        call(condition, bin);
        while (pop(bin) !== 0) {
          call(body, bin);
          call(condition, bin);
        }
      } break;
      case 0x05: {
        const b = pop(bin);
        const a = pop(bin);
        push(a - b, bin);
      } break;
      case 0x06: {
        const b = (pop(bin) << 16) >> 16;
        const a = (pop(bin) << 16) >> 16;
        push(a > b ? 1 : 0, bin);
      } break;
      case 0x07: {
        const a = pop(bin);
        push(a, bin);
        push(a, bin);
      } break;
      case 0x08:
        pop(bin);
        break;
      case 0x09: {
        const c = pop(bin);
        const b = pop(bin);
        const a = pop(bin);
        push(b, bin);
        push(c, bin);
        push(a, bin);
      } break;
      case 0x0a: {
        const a = pop(bin);
        if (a <= 1 || a === 0xffff) die(bin, "invalid pointer dereference");
        push((memory[a] << 8) | memory[a + 1], bin);
      } break;
      case 0x0b: {
        const a = pop(bin);
        const v = pop(bin);
        if (a <= 1 || a === 0xffff) die(bin, "invalid pointer dereference");
        memory[a] = (v >> 8) & 0xff;
        memory[a + 1] = v & 0xff;
      } break;
      case 0x0c: {
        const a = pop(bin);
        if (a <= 1) die(bin, "invalid pointer dereference");
        push(memory[a], bin);
      } break;
      case 0x0d: {
        const a = pop(bin);
        const v = pop(bin);
        if (a <= 1) die(bin, "invalid pointer dereference");
        memory[a] = v & 0xff;
      } break;
      case 0x0e:
        process.stdout.write(String.fromCharCode(pop(bin) & 0xff));
        break;
      case 0x0f: {
        const siz = pop(bin);
        const a = pop(bin);
        if (a <= 1) die(bin, "invalid pointer dereference");
        if (a + siz > 65536) die(bin, "not enough memory for gets");

        if (siz > 0) {
          const line = readLineStdin();
          const len = Math.min(line.length, siz - 1);
          memory.set(line.subarray(0, len), a);
          memory[a + len] = 0;
        }
      } break;

      default:
        die(bin, "unsupported instruction");
    }

    pc = (pc + 1) & 0xffff;
  }
}

function load(s, bin) {
  let pc = 0;
  let i = 0;

  while (i < s.length) {
    const ch = s[i];

    if (ch === "T" || ch === ";" || ch === " " || ch === "\n" || ch === "\r") {
      i++;
    } else if (ch === ":") {
      const hex = s.slice(i + 1, i + 5);
      if (!/^[0-9a-fA-F]{4}$/.test(hex)) die(bin, "malformed bytecode");
      pc = parseInt(hex, 16);
      i += 5;
    } else if (ch === "!") {
      const hex = s.slice(i + 1, i + 5);
      if (!/^[0-9a-fA-F]{4}$/.test(hex)) die(bin, "malformed bytecode");
      const entry = parseInt(hex, 16);
      i += 5;
      call(entry, bin);
    } else {
      const hex = s.slice(i, i + 2);
      if (!/^[0-9a-fA-F]{2}$/.test(hex)) die(bin, "malformed bytecode");
      memory[pc] = parseInt(hex, 16);
      pc = (pc + 1) & 0xffff;
      i += 2;
    }
  }
}

function main() {
  const bin = path.basename(process.argv[1] || "jalec.js");
  const args = process.argv.slice(2);

  if (args.length !== 1) {
    process.stderr.write(
      `${bin}: Usage: BYTECODE\nTry passing -h for more information.\n`
    );
    process.exit(1);
  }

  if (args[0] === "-h") {
    process.stdout.write(HELP(bin));
    process.exit(0);
  }

  let source;
  try {
    source = fs.readFileSync(args[0], "utf8");
  } catch (err) {
    process.stderr.write(`${bin}: ${err.message}\n`);
    process.exit(1);
  }

  load(source, bin);
}

main();
