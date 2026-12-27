<p align="center">
  <a href="https://jalec.beauconstrictor.com"><img src="https://raw.githubusercontent.com/beauconstrictor/jalec/refs/heads/main/assets/icon.png" alt="Icon" height=170></a>
</p>

<h1 align="center">Jalec</h1>

<div align="center">
  <span>Explicit</span>
  <span>&nbsp;&nbsp;•&nbsp;&nbsp;</span>
    <span>Expressive</span>
  <span>&nbsp;&nbsp;•&nbsp;&nbsp;</span>
    <span>Orthogonal</span>
  <br />  <br />
</div>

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

```lua
import time
import rand
import io

-- this declares a function, called main. the main function is
-- automatically executed when your program starts.
{:main
  (io.puts "jalec/demos - PRNG
you have 5 attempts to guess a random number between 1 and 10.

")

  -- this a prefix function call. we are passing the result of
  -- 'time.ticks' into 'rand.seed'.
  (rand.seed time.ticks)

  -- variables do not have initialisers, so it is common practice
  -- to immediately assign them on the same line.
  var n: int (put (inc (mod rand.next 10)) n)
  -- if you don't store anything in a variable, it is automatically
  -- intialised to 0.
  var correct: bool

  -- times accepts a variable to use as a loop counter. here, we
  -- pass nil since each iteration behaves identically, so we don't
  -- care which iteration we're on.
  (times nil 5 {
    var buf[256]: char
    (io.puts "your guess [between 1-10]: ")
    (io.gets buf (size buf))

    (nip (io.geti buf))

    (if-else (eq dup (get n)) {
      (set correct)
      -- 'stop' tells times to exit the loop once this iteration 
      -- finishes. it does NOT break from the loop immediately.
      drop stop
    } {
      (if-else (lt (get n)) {
        (io.puts "wrong, too low!\n")
      } {
        (io.puts "wrong, too high!\n")
      })
    })
  })

  -- previously, we used 'get' and 'put' to read and write
  -- variables. those functions are specifically designed
  -- for 16-bit values. since booleans are only a single
  -- byte, you must use 'store' and 'load' instead.
  (if-else (load correct) {
    (io.puts "correct, well done!\n")
  } {
    (io.puts "you ran out of attempts.\n")
  })
}

```

## Do I need Jalec?

As is all too common in software, it depends. Jalec is not a general-purpose programming language, and its use case is fairly constrained. Jalec is excellent as a language to target homebrew 8- and 16-bit machines, as the VM is intentionally easy to implement, and the compiler doesn't make any assumptions about what capabilities the target supports, besides serial I/O. In contrast, Jalec is poorly suited to modern hardware as it has fixed 16-bit words and makes wider arithmetic a chore.

## Getting started

Visit the [Jalec website](https://jalec.beauconstrictor.com) to learn more.
Or, [Install Jalec](https://jalec.beauconstrictor.com/install.gmi) today.

## License

`jalec` and the Jalec project are licensed under the open-source MIT license. As a result, you may use any compatible license (essentially any license) for your own programs develoepd with Jalec. You are explicitly permitted to develop commercial applications using Jalec.

Copyright (C) 2026 [Beau Constrictor](https://beauconstrictor.com).
 
