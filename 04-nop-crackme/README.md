# 04 - NOP Crackme (HushCon gdb demo)

A tiny crackme. It reads a password, compares it against a hardcoded
string with `strcmp` inside a `check_password()` helper, and takes an
explicit if/else branch that compiles at `-O0` to an obvious
`test eax,eax` + `je` right after the call. The bypass is to NOP that
conditional jump in gdb.

Build:

    make

The binary is built with `-no-pie`, so addresses are fixed across runs,
which makes live patching during the demo easy. Exact addresses differ
per compiler/libc build, so the procedure below locates them at demo
time rather than hardcoding anything.

## The bypass, step by step

Addresses in this listing are from this machine's build (gcc -O0 -g
-no-pie) and are used only as a shape reference. Yours will differ.

```
0x400544 <+103>: call   0x4004b6 <check_password>
0x400549 <+108>: test   eax,eax
0x40054b <+110>: je     0x400559        ; <-- the branch to kill
0x40054d <+112>: mov    edi,0x40132b    ; "Access granted"
0x400552 <+117>: call   0x400370 <puts@plt>
```

1. Start gdb and disassemble main:

       gdb ./crackme
       disassemble main

   Find the conditional jump immediately after the
   `call <check_password>`. Here it is a `je` (opcode `74`, a 2-byte
   short jcc: opcode byte + rel8 displacement). In this build the bytes
   at `0x40054b` are `74 0c`. If your build emitted `jne` (opcode `75`)
   instead, the same procedure applies unchanged.

2. Break on main, run, then NOP the whole 2-byte jcc in one write:

       break main
       run
       set {unsigned short}0x40054b = 0x9090

   Byte-exactness matters. A naive `set *(unsigned char*)0x40054b =
   0x90` overwrites only the opcode byte and leaves the old
   displacement byte (`0c`) dangling: the CPU then misinterprets the
   following instructions and you get a SIGSEGV inside the "granted"
   branch. A jcc is 2 bytes; NOP both bytes together (or patch the
   displacement, see the note at the end).

3. Continue and feed a wrong password:

       continue
       wrongpass

4. The `je` is gone, so execution falls straight into the
   "Access granted" `puts` call. You should see:

       Access granted

   despite never typing the real password. The program then exits
   normally.

## Non-interactive verification (one shot)

The patch must be applied while the process is live, so `break main`
first, run, patch, then continue. Substituting the jcc address found in
step 1:

    printf 'wrongpass\n' | gdb -batch \
        -ex 'break main' \
        -ex run \
        -ex 'set {unsigned short}0x<je-address> = 0x9090' \
        -ex continue \
        ./crackme

Expected output ends with `Access granted` despite the wrong password.

Verified on this build:

    printf 'wrongpass\n' | gdb -batch -ex 'break main' -ex run \
        -ex 'set {unsigned short}0x40054b = 0x9090' -ex continue ./crackme
    ...
    Enter password: Access granted
    [Inferior 1 (process ...) exited normally]

## Alternative: patch the displacement instead of NOPing

If you prefer a 1-byte write, patch the jcc's displacement byte (jcc
address + 1). The branch must be redirected to a real instruction
boundary, not an arbitrary offset. Good targets in this layout:

- `+0x01` (here `set *(unsigned char*)0x40054c = 0x01`): jumps to
  `0x40054e`, the `mov edi,0x40132b` that loads the "Access granted"
  string - a clean unconditional bypass.
- `+0x0b`: jumps to the `jmp` at the end of the granted branch.

Blind values like `0x02` land mid-instruction and crash, which is a
useful thing to demo if someone asks why the byte matters.
