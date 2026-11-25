# 08-self-modifying-code

Minimal self-modifying-code demo, traced with mandrake: a stub copies a
tiny `write()`/`exit()` shellcode (plus its message) into an empty
buffer, then `jmp rsi` into what it just wrote.

    tiny.asm   the whole demo (NASM, Intel syntax, nasm -f bin)
    tiny.bin   the flat binary (161 bytes: 105-byte stub + 56-byte buffer)

Build:

    nasm -f bin -o tiny.bin tiny.asm

Get the byte string for mandrake:

    xxd -p tiny.bin | tr -d '\n'

Trace it:

    cd ~/tools/mandrake
    cargo run -- code '<hex from above>'

## What the trace shows

24 instructions, clean exit 0, stdout "hello self-mod!\n":

- Instructions 0-14: the stub - `lea rsi,[rel code_buf]`, seven
  `movabs rax, imm64` / `mov [rsi+N], rax` pairs, `jmp rsi`. The
  payload IS the immediates; `code_buf` is 56 zero bytes at rest.
- Instructions 15-23: the written bytes executing as code -
  `mov eax,1; mov edi,1; lea rsi,[rip+0x10]; mov edx,0x10; syscall`
  (the write), then `mov eax,0x3c; xor edi,edi; syscall` (exit).
- Same addresses, two meanings: statically the buffer disassembles as
  `add [rax],al` nonsense; dynamically it is a syscall sequence.

## Payload layout (7 qwords)

```
b8 01 00 00 00        mov eax, 1            ; sys_write
bf 01 00 00 00        mov edi, 1            ; fd = stdout
48 8d 35 10 00 00 00  lea rsi, [rip+0x10]   ; the message below
ba 10 00 00 00        mov edx, 0x10         ; length 16
0f 05                 syscall               ; write(1, "hello self-mod!\n", 16)
b8 3c 00 00 00        mov eax, 0x3c         ; sys_exit
31 ff                 xor edi, edi          ; exit code 0
0f 05                 syscall
"hello self-mod!\n"                         ; the message
90 90 90 90                                 ; qword padding
```

## Gotchas (all hit and fixed while building this)

- `mov al, 1` does NOT clear rax's upper bits - and rax was the movabs
  scratch, so the syscall number came out as 0x909090900a216401 and the
  write silently did nothing. Use full `mov eax, 1`.
- The payload's `lea rsi,[rip+...]` disp must be computed from the
  payload's own layout (msg at offset 33, lea ends at 17 -> disp 16).
- `movabs` immediates are stored little-endian: qword 1
  `0x1bf00000001b8` lands as `b8 01 00 00 00 bf 01 00` - the listing
  reads "backwards" but stores correctly.
- Hand-typing the hex string into mandrake risks typos - pipe the file's
  hex directly: `cargo run -- code "$(xxd -p tiny.bin | tr -d '\n')"`.

## Old version (archived)

The earlier, larger lab (XOR-decrypting blob: decryptor.asm, payload.asm,
build.py, loader.c, blob.bin) was moved to ~/tmp/09-self-modifying-code-archive/
in case it ever comes back. That version's story (static garbage -> live
syscall via a decryption loop) is now covered by the tiny demo in a
fraction of the trace length.
