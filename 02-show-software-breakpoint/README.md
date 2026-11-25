# 02: What a gdb software breakpoint looks like in memory

A small demo for the HushCon gdb talk. `breakpoint_demo.c` prints the first 8
bytes of its own `target()` function twice: once at startup, then again after
you wait 5 seconds. If a breakpoint is set on `target()` in between, the second
dump shows the first byte replaced by `0xcc` (the x86 `int3` opcode gdb plants
on your behalf).

## Build

```
make
```

Compiles with `cc -O0 -g -no-pie`. `-no-pie` keeps the code at a fixed
address so the address printed by the program and the one gdb sees for
`target` are the same.

## Demo flow (attach)

1. Start the program:

   ```
   ./breakpoint_demo
   ```

   Note the address it prints, e.g. `target function is at 0x401136`, and
   leave it waiting at the 5-second sleep.

2. In a second terminal, attach and set the breakpoint on `target` (symbol
   lookup works because of `-g`):

   ```
   gdb -q -p $(pgrep breakpoint_demo)
   (gdb) break target
   (gdb) continue
   ```

   Detach the shell the program is stopped in first if gdb grabs it
   (`set follow-fork-mode` is not needed here; just `continue` in gdb and
   switch back to the program's terminal).

3. Wait for the sleep to expire (or skip it). Compare the two dumps:

   ```
   first 8 bytes of target() at startup:
     0x400509: 55 48 89 e5 bf 34 12 40
   ...
   first 8 bytes of target() after the wait:
     0x400509: 55 48 89 e5 cc 34 12 40
   ```

   The byte at offset 4 became `cc`: that is gdb's `int3`. gdb does not
   plant it on the function's first instruction -- `break target` skips
   the prologue (`push rbp; mov rbp,rsp`) and lands 4 bytes in, so the
   `cc` shows up at `target+4`, not `target+0`. gdb tells you the exact
   spot when you set it (`Breakpoint 1 at 0x40050d`). If you want the
   `cc` as the first byte, use `break *target` (or `break *&target`) to
   break on the raw address.

Alternative flow: run it under gdb directly (`gdb ./breakpoint_demo`, then
`break target`, `run`), and inspect memory with a second helper or by reading
`/proc/<pid>/mem`; gdb itself will show the shadowed bytes (see below).

## Gotcha: gdb's `x` command lies to you

When you inspect the breakpoint address from inside gdb with `x/8bx target`
or `disassemble target`, gdb shows the *original* bytes (`f3 0f 1e fa ...`),
not the `0xcc` it actually wrote. gdb saves the shadow copy when it inserts
the breakpoint and substitutes it on every read so disassembly stays sane.
Only a read that bypasses gdb -- like this program reading its own memory, or
`cat /proc/<pid>/mem` -- shows the real `0xcc` in place.

## Watchpoint half of the demo (screenshot material)

The program also has a `counter` variable and a `bump()` function that
increments it three times. In gdb:

```
(gdb) break bump
(gdb) run
(gdb) watch counter
(gdb) continue
...
Hardware watchpoint 3: counter

Old value = 0
New value = 1
bump () at breakpoint_demo.c:22
(gdb) continue
...
Old value = 1
New value = 2
```

Point to make on stage: a breakpoint stops at a PLACE (an address); a
watchpoint stops at an EVENT ("this memory changed"). Same underlying
machinery - the tracer gets told first - but watching memory instead of
execution. The first `continue` after `watch counter` stops on the
watchpoint (0 -> 1), and the next stops on breakpoint 2 again (place):
the two mechanisms interleave in one session.

Note: gdb reports it as "Hardware watchpoint" because the x86-64 debug
registers handle it; on targets without hardware watchpoints gdb falls
back to software checks. Ties into the hardware-vs-software breakpoint
discussion.

## Conditional watchpoint (one-command filtering)

To stop ONLY when counter reaches a specific value:

```
(gdb) watch counter if counter == 2
(gdb) info b
Num     Type           Disp Enb Address    What
1       hw watchpoint  keep y              counter
    stop only if counter == 2
(gdb) run
```

Verified behavior (gdb on Fedora, x86-64):

- The change that makes the condition TRUE stops and reports normally
  (Old value / New value banner, stopped in bump()).
- Non-matching changes produce NOTHING - no stop, no pause, no need to
  press continue. gdb checks the condition at each trap and resumes
  silently. (Verified with `if counter == 5`: the program runs to
  completion with zero watchpoint stops.)
- The condition is evaluated against the NEW value at the moment of the
  change (the trap fires after the write commits).

Note the contrast with a PLAIN watchpoint (`watch counter` with no if):
that one stops on every change. To auto-skip stops of a plain watchpoint
(e.g. skipping known-noise changes on a hot variable), use the commands
block trick:

```
(gdb) commands 2
silent
if <not interesting>
  continue
end
end
```

Conditional breakpoints work the same way (`break bump if counter == 2`),
but they only see the state AT that code location - a watchpoint catches
the change no matter which code performed it.
