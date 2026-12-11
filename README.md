# Don't Fear the Debugger: Taming gdb and ptrace - demos

Demo programs and gdb scripts for the Hushcon 2026-12 talk "Don't Fear the Debugger: Taming gdb and ptrace" by Ron ([iagox86](https://github.com/iagox86)).

Upstream: https://github.com/Censys-Research/ron-hushcon-2026-demos

Each numbered folder is one demo, in the order they appear in the talk, with its own README that walks through the steps. The programs are tiny on purpose, so you can read all of the source in a minute or two.

**Several of these programs are intentionally vulnerable (a stack overflow with no stack cookie, a crackme). They are for learning and for running on your own machine.**

## Demos

| Folder | What it shows |
| --- | --- |
| [`01-ptrace-whoami`](01-ptrace-whoami) | The smallest possible debugger: `fork`, `PTRACE_TRACEME`, `exec`, `waitpid`, `PTRACE_CONT` |
| [`02-show-software-breakpoint`](02-show-software-breakpoint) | What a software breakpoint looks like in memory (`0xcc`), plus a watchpoint |
| [`03-search-memory`](03-search-memory) | Searching the stack, heap and data with gdb's `find`, and a `findall` script that does it better |
| [`04-nop-crackme`](04-nop-crackme) | Bypassing a password check by NOPing a conditional jump from gdb |
| [`05-call-decompress`](05-call-decompress) | Calling a program's own functions with `call` to compress, tamper with and replay data |
| [`06-stack-overflow`](06-stack-overflow) | A textbook stack overflow, and loading the resulting core file in gdb |
| [`07-static-stack-overflow`](07-static-stack-overflow) | The same overflow, statically linked: used for the "Fakepoints" (`cc` / `eb fe`) tricks |
| [`08-self-modifying-code`](08-self-modifying-code) | A self-modifying program, traced with [Mandrake](https://github.com/iagox86/mandrake) |

## Scripts

Two Python gdb scripts live in [`scripts/`](scripts):

- `hexdump.py`: a `hexdump ADDR [LEN]` command that prints `hexdump -C` style output for any memory gdb can read
- `findall.py`: a `findall` command that searches all readable memory for a string or a list of bytes, skipping unmapped gaps

Load one for a single session:

```
(gdb) source /path/to/scripts/hexdump.py
```

Or load them for every session by copying them to `~/.config/gdb/` and adding a `source` line for each to `~/.gdbinit`.

## Binaries and building

The compiled binaries are included in the repo on purpose: with these demos the exact memory layout matters (addresses, offsets, the bytes of each function), and the READMEs and the talk quote values from these builds. Use the included binaries to follow along with the exact numbers.

To build your own, you need a C compiler, `make` and `gdb`. Demo 08 also needs `nasm`, and traces it with [Mandrake](https://github.com/iagox86/mandrake) (which needs a Rust toolchain). From a demo folder:

```
make
```

A fresh build will have different addresses and offsets, depending on your compiler and libc, and the dynamically linked demos also depend on your system's libc. The READMEs show how to find the values yourself instead of relying on the quoted ones.

## Slides

[hushcon-2026-dont-fear-the-debugger.pdf](hushcon-2026-dont-fear-the-debugger.pdf) - the slides from the talk. Each slide is shown in its final state, with all of its animation steps revealed.

## Related projects

- [Mandrake](https://github.com/iagox86/mandrake): run assembly and record the state of every register at every step
- [Linjector](https://github.com/iagox86/linjector)
