# Jalec - Explicit, expressive, orthogonal.

Jalec is a low-level, untyped, concatenative programming language designed for resource-constrained systems. Its minimal execution model, ease of implementation, and extensible language constructs make it particularly suited to homebrew computers and other ad-hoc targets.

### Explicit

* The syntax makes normally implicit (yet costly on limited hardware) operations, like variable lookup, memory management and stack manipulation, explicit.
* There is no hidden runtime, so there is nothing in the background, chewing through CPU cycles, besides your own code.
* Function bodies consist entirely of calls to functions, giving your code a one-to-one correspondence with the binary it compiles to.
* Functions can declare their dependencies rather than importing them directly, forcing consumers to acknowledge and consider the cost of taking those dependencies on.

### Expressive

* Jalec is a stack-based language, like Forth, Factor or Joy, enabling certain algorithms to be expressed through very little code.
* The Lisp-like prefix syntax makes complex, nested expressions much easier to parse in your head than the conventional RPN syntax usually found in stack-based languages. You can even mix and match and use whichever is clearer.
* The language is powerful enough that the variable system, exception system, and entire standard library, for that matter, is implemented in-language, without compiler magic.
* Enums are extensible, allowing multiple modules to contribute to shared namespaces like `exceptions`.

### Orthogonal

* There are only a few syntactic constructs which compose naturally, namely: structs, enums, variables & functions.
* There is no distinction in the syntax between variable references, function calls and type reflections, allowing them to be used almost interchangeably.
* The Jalec bytecode ISA isn't set in stone, and different implementations can implement more or less instructions, while the compiler falls back gracefully to software implementations. You can even define custom instructions to interface with custom hardware features.

## A simple example

Here's a small example of what Jalec code looks like:

![A Fibonacci program in Jalec](assets/fibonacci.png)

## Do I need Jalec?

As is all too common in software, it depends. Jalec is not a general-purpose programming language, and its use case is fairly constrained. Jalec is excellent as a language to target homebrew 8- and 16-bit machines, as the VM is intentionally easy to implement, and the compiler doesn't make any assumptions about what capabilities the target supports, besides serial I/O. In contrast, Jalec is poorly suited to modern hardware as it has fixed 16-bit words and makes wider arithmetic a chore.

## Getting started

* [https://jalec.beauconstrictor.com] Visit the Jalec website to learn more.
* [https://jalec.beauconstrictor.com/install.gmi] Install Jalec today.

## License

`jalec` and the Jalec project are licensed under the open-source MIT license. As a result, you may use any compatible license (essentially any license) for your own programs develoepd with Jalec. You are explicitly permitted to develop commercial applications using Jalec.

=> https://beauconstrictor.com Copyright (C) 2026 Beau Constrictor.
