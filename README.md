# CVMC - CVM Compiler

`cvmc` is a compiler for the CVM (Compact Virtual Machine) programming language, designed to produce extremely small, cross-platform binaries targeting the Compact Virtual Machine. The CVM is a minimal bytecode VM that can quickly be implemented on custom, limited hardware, immediately providing an expressive, high-level programming environment for that machine. It is then easy to create custom modules, allowing programs to leverage unique hardware or OS interfaces.

Here is CVM's 'Hello, world!' program:

```lisp
import io

{:main
  (io.puts "Hello, world!\n")
}
```

The design of the language closely mimics the design of the virtual machine itself, making binary size easy to predict and minimise. See the `demos/` directory for more code samples.

There is a reference manual in the works that will provide more thorough details on programming in CVM, and how to use the compiler, `cvmc`.

## Installation

To install `cvmc` in Linux on x86_64 processors, just run this command:

```sh
$ curl -L -o cvmc https://github.com/beauconstrictor/cvmc/releases/latest/download/cvmc-linux-x86_64
$ chmod +x ./cvmc
```

This will create a binary called `cvmc` in your current directory. If you are not on linux or are using a different architecture, then you will need to build `cvmc`.

## Building

To build `cvmc`, you will need to install `git`, `clang`,  `make` and `xxd` (usually packaged with `vim`). Then, just run these commands to build a binary which you can move into your PATH:

```sh
$ git clone https://github.com/beauconstrictor/cvmc
$ cd cvmc/
$ make
```

If you use Vim, there is also a syntax highlighter included in this repo, called `cvm.vim`.

## Contributing

Bug reports are welcome, but please refrain from making feature requests or pull requests.

## License

This project is licensed under the FOSS MIT license.
