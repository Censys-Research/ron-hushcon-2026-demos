# 01: Simplest ptrace program

Twenty-ish lines of C that do what gdb does, minus everything else: fork,
PTRACE_TRACEME, exec, wait, PTRACE_CONT. Run it and `whoami` executes under
your own tracer.

## What it demonstrates

- ptrace is an ordinary syscall you can call yourself - not debugger magic
- The core loop every tracer is built on:
  1. child calls `ptrace(PTRACE_TRACEME)` - "debug me, dad"
  2. child `exec`s; the kernel stops it and wakes the tracer
  3. tracer inspects/continues via `PTRACE_CONT`
  4. `waitpid` receives the next stop (here: the exit)
- gdb is this loop + decades of features. strace is this loop + syscall
  printing. mandrake is this loop + JSON logging.

## Build and run

```
make
./trace-whoami
```

Expected output (interleaved):

```
ron
[tracer] child exec'd into whoami
[tracer] child done
```

(`whoami`'s stdout prints first/interleaved because both processes write
the same terminal.)

## Talk notes

- This is the punchline of the "Debug the debugger" section: after strace
  reveals what gdb does, this program IS what they saw - in miniature.
- PTRACE_TRACEME can only ever succeed once per process (one tracer per
  process) - which is exactly why the anti-debug self-check in 13 works.
- Extensions if time allows: swap PTRACE_CONT for single-stepping
  (PTRACE_SINGLESTEP) to see instruction-by-instruction execution; or read
  registers at the exec-stop with PTRACE_GETREGS.
