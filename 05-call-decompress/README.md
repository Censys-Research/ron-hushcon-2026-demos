# 05-call-decompress

HushCon demo: drive the program's own functions from gdb with `call` -
compress data inside the target, tamper with the result in memory, and
play it back to crash the program. One binary, two functions.

    ./compressr compress      plaintext on stdin  -> base64 blob on stdout
    ./compressr decompress    base64 blob on stdin -> plaintext on stdout
    ./compressr compressbin   plaintext on stdin  -> raw wire on stdout
    ./compressr decompressbin raw wire on stdin   -> plaintext on stdout

The bug (deliberate): the blob carries a 2-byte little-endian header
declaring its decompressed length. `heap_decompress()` mallocs exactly
that many bytes, then copies whatever the RLE data actually expands to.
Shrink the declared length and the copy overflows the heap chunk - glibc
aborts loudly at free() time.

Build:

    make

## Normal use

```
$ echo -n "AAAAABBBBBBBBBBCCCCCCDDDDDDDDDDEEEEEEEEEEFFFFFFFFFFGGGGGGGGGG" | ./compressr compress
PQAFQQpCBkMKRApFCkYKRw==
$ echo "PQAFQQpCBkMKRApFCkYKRw==" | ./compressr decompress
AAAAABBBBBBBBBBCCCCCCDDDDDDDDDDEEEEEEEEEEFFFFFFFFFFGGGGGGGGGG
```

Multi-line input works end to end (`./compressr compress < /etc/passwd |
./compressr decompress` round-trips the whole file).

## The four functions (the gdb interface)

```
unsigned char *bin_compress(const unsigned char *data, size_t len,
                            size_t *out_len);
unsigned char *bin_decompress(const unsigned char *bin, size_t bin_len,
                              size_t *out_len);
unsigned char *heap_compress(const unsigned char *data, size_t len,
                             size_t *out_len);
unsigned char *heap_decompress(const unsigned char *b64, size_t *out_len);
```

- `bin_compress(data, len, *out_len)`: raw data in, raw wire out (heap,
  NUL-terminated). The wire is `[2-byte LE declared len][RLE pairs]` -
  no base64 layer. THE one to call from gdb when tampering bytes.
- `bin_decompress(bin, bin_len, *out_len)`: raw wire in, plaintext out.
  Contains the bug.
- `heap_compress` / `heap_decompress`: same wire, wrapped in base64 -
  the text-safe transport the stdin/stdout `compress`/`decompress` modes
  use. Same bug in `heap_decompress`.

## The gdb workflow - the whole demo lives in one session

```
$ gdb ./compressr
(gdb) break do_compressbin
(gdb) run compressbin
Breakpoint 1, do_compressbin () at compressr.c:282

# 1. compress inside the target using the target's own code - RAW bytes,
#    no base64 layer to fight with:
(gdb) call (unsigned char *) bin_compress("the magic word", 13, (size_t *)($rsp-8))
$1 = (unsigned char *) 0x405060
(gdb) x/28xb $1
0x405060: 0x0d 0x00 0x01 0x74 0x01 0x68 0x01 0x65
          ... header 0d 00 then RLE pairs ...
(gdb) print *(size_t *)($rsp-8)
$2 = 28

# 2. tamper: byte 0 IS the declared length low byte. 0x0d -> 0x01:
(gdb) set {unsigned char}($1) = 0x01

# 3. play it back through the target's own decompressor:
(gdb) call (unsigned char *) bin_decompress($1, *(size_t *)($rsp-8), (size_t *)($rsp-16))
$3 = (unsigned char *) 0x405390 "the magic wor"   # 13 bytes into a malloc(2) chunk
```

(13 bytes fits in the rounded-up chunk's slack, so that small tamper
overflows silently - the demo of WHY you check sizes. For the loud
crash, feed a bigger payload - see below.)

### Tamper the easy way

With `bin_compress` the tamper is one `set` byte - the header is plain
memory, no base64 in the way. For the crash, forge a wire with declared
length 1 and a payload big enough to clobber the next chunk header
(61 bytes is the minimum):

### Or crash via stdin, no gdb tampering needed

```
$ echo -n "AAAAABBBBBBBBBBCCCCCCDDDDDDDDDDEEEEEEEEEEFFFFFFFFFFGGGGGGGGGG" | ./compressr compress | python3 -c "
import sys,base64
raw=bytearray(base64.b64decode(sys.stdin.read())); raw[0:2]=b'\x01\x00'
print(base64.b64encode(bytes(raw)).decode())" > /tmp/evil.txt
$ ./compressr decompress < /tmp/evil.txt
malloc(): corrupted top size
Aborted (core dumped)
```

For the full /etc/passwd blob with header patched to 1:
`malloc(): invalid size (unsorted)` - message varies with overflow size,
always an unmissable allocator abort.

## Watching the overflow in slow motion

```
$ gdb ./compressr
(gdb) break do_decompressbin
(gdb) run decompressbin < /tmp/evil.bin
(gdb) continue
# inside bin_decompress, after the malloc:
(gdb) next
...
(gdb) x/4xg $rax            # the 0x20 chunk: header + 8 usable bytes
(gdb) continue              # copy loop runs
malloc(): invalid size (unsorted)
Program received signal SIGABRT
(gdb) bt
#4 __libc_message_impl (fmt="%s\n") ... "malloc(): invalid size (unsorted)"
...
# free -> _int_free -> malloc_printerr -> abort
```

## Details worth knowing for questions

- The allocation size comes from the wire header - attacker-controlled
  bytes at offset 0 of the raw wire (before the RLE pairs). With the
  bin* path there is no encoding between you and those bytes.
- Tiny overflows don't crash: `malloc(1)` rounds up to a 0x20 chunk with
  spare slack. You need enough write to clobber the NEXT chunk's header -
  a 61-byte payload already does it; the full passwd is comedy.
- `bin_compress`/`heap_compress` always write the TRUE length in the
  header; the only way to get a lying header is to tamper after the
  fact - one `set {unsigned char}($1) = 0x01` in gdb, or a `dd` byte
  patch on a file.
- The stdin/stdout `compressbin` path writes raw bytes, so the crash via
  CLI is: pipe through `./compressr compressbin`, flip byte 0 to 1
  (`python3 -c "d=bytearray(open('/tmp/e.bin','rb').read()); d[0]=1; open('/tmp/e.bin','wb').write(bytes(d))"`),
  then `./compressr decompressbin < /tmp/e.bin`. Or keep the base64
  forge for the text modes.
- This version has no stack-protector story - the crash is heap-side.
  The old `-fstack-protector-all` flag is gone from the Makefile.
