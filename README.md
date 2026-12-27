# Jalec

`jalec` is a compiler for the Jalec programming language, designed to produce extremely small, cross-platform binaries for homebrew and ad-hoc computer systems. The VM is a minimal stack machine that can quickly be implemented on custom, limited hardware, immediately providing an expressive, high-level programming environment for that machine. It is then easy to register custom modules and instructions, allowing programs to leverage unique hardware or OS interfaces.

![A Fibonacci generator, written in Jalec](assets/fibonacci.png)

The design of the language closely mimics the design of the virtual machine itself, making binary size easy to predict and minimise. See the `demos/` directory for more code samples.

There is a reference manual in the works that will provide more thorough details on programming in Jalec, and how to use the compiler, `jalec`.

## Installation

To install `jalec` in Linux on x86_64 processors, just run this command:

```sh
$ curl -L -o jalec https://github.com/beauconstrictor/jalec/releases/latest/download/jalec-linux-x86_64
$ chmod +x ./jalec
```

This will create a binary called `jalec` in your current directory. If you are not on linux or are using a different architecture, then you will need to build `jalec`.

## Building

To build `jalec`, you will need to install `git`, `clang`,  `make` and `xxd` (usually packaged with `vim`). Then, just run these commands to build a binary which you can move into your PATH:

```sh
$ git clone https://github.com/beauconstrictor/jalec
$ cd jac/
$ make
```

If you use Vim, there is also a syntax highlighter included in this repo, called `jalec.vim`.

## Contributing

Bug reports are welcome, but please refrain from making feature requests or pull requests.

## License

This project is licensed under the open-source MIT license.
