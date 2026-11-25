# 03: Searching memory

One small target program that exercises gdb's `find` command across three
kinds of memory. The program prints the addresses of everything
interesting, then idles at a `getchar()` so you can search while it's
alive.

## Build and run

```
make
./searchme
```

It prints:

```
secret string:  0x4012e8  "the magic word is: xylophone"
binary pattern: 0x403048  (DE C0 AD DE 02 00 01 00)
mmap'd arena:   0x7ffff7fb9000  (copy of the secret at +0)
```

(arena address is stable under gdb - ASLR disabled - but varies outside it;
use the program's own printed addresses.)

Setup for all sessions below:

```
gdb ./searchme
(gdb) break getchar
(gdb) run
```

## a) Search for a string

```
(gdb) find 0x400000, 0x404000, {char[9]}"xylophone"
0x4012fb
1 pattern found.
```

The hit is the location of the *pattern*, inside the longer secret string.
To see the whole string around it:

```
(gdb) x/s 0x4012e8
0x4012e8:       "the magic word is: xylophone"
```

**The NUL gotcha (verified):** a bare quoted string in `find` - `find
START, END, "xylophone"` - includes a trailing NUL byte. That's why
`"xylophone"` matched (it sits at the END of the secret, followed by the
real NUL) but `"the"` or `"the magic word is: xylophone"`-as-bare-string
does NOT match mid-string occurrences: there's no `\0` after "the" in
memory. The fix is the typed form: `{char[LEN]}"text"` searches exactly
LEN bytes with no NUL. This is the #1 thing people get wrong with `find`.

**After a successful search:** gdb stores the match in `$_` and the count
in `$numfound`:

```
(gdb) find /b 0x400000, 0x404000, 0xde, 0xc0, 0xad, 0xde
0x403048 <header>
1 pattern found.
(gdb) print $_
$1 = (void *) 0x403048 <header>
(gdb) print $numfound
$2 = 1
```

## b) Search for a binary pattern

The "protocol header" `DE C0 AD DE 02 00 01 00` is not printable, so
string searching can't find it; byte search does:

```
(gdb) find /b 0x400000, 0x404000, 0xde, 0xc0, 0xad, 0xde
0x403048 <header>
1 pattern found.
```

Notes:

- `/b` makes each value a separate one-byte pattern element; the list is
  comma-separated.
- gdb SYMBOLIZED the hit (`<header>`) - it recognizes where it landed.
- **Endianness gotcha (verified):** with `/w` (32-bit words), the same
  bytes are searched as ONE little-endian dword - so you search for
  `0xdeadc0de`, NOT `0xdec0adde`:

  ```
  (gdb) find /w 0x400000, 0x404000, 0xdeadc0de
  0x403048 <header>
  1 pattern found.
  ```

- **The untyped-int gotcha (verified):** a bare `0xde` without a size
  letter searches as a 4-byte `(int) 0xde` = `de 00 00 00` - which does
  NOT match the byte `0xde` alone. Always use `/b` for byte patterns
  (or cast: `{char}0xde`).
- This is the same form used in the FortiOS work: sweeping regions for a
  known function prologue (`55 48 89 e5 ...`).

## c) Search somewhere unusual - the mmap'd region

The program mmaps its own anonymous region and stashes a copy of the
secret string there. Under gdb, ASLR is off, so the arena is
deterministic:

```
(gdb) find 0x7ffff7fb9000, +0x1000, {char[9]}"xylophone"
0x7ffff7fb9013
1 pattern found.
(gdb) x/s 0x7ffff7fb9000
0x7ffff7fb9000: "the magic word is: xylophone"
```

(The binary pattern is deliberately NOT in the mmap'd region anymore -
if you search for it there, `Pattern not found.` is the honest answer,
which is itself worth showing: absence of results is information too.)

Point: `find` works on ANY readable memory - loader-managed, mmap'd,
heap - same command, same range syntax (`START, +LEN` counts LEN bytes
from START).

## Bonus quirk: mapping-edge warnings

Searching a range that crosses into unmapped memory produces:

```
warning: Unable to access 4024 bytes of target memory at 0x403049, halting search.
1 pattern found.
```

The search STOPS at the mapping edge (the warning tells you how many
bytes it couldn't read), but any hits found so far are still reported.
Read the warning; don't fear it.

## Syntax cheat sheet (only VERIFIED forms)

```
find /b START, END, 0xde, 0xc0, 0xad, 0xde    # byte list (explicit size)
find /w START, END, 0xdeadc0de                # 32-bit word (little-endian!)
find START, END, {char[9]}"xylophone"         # exact string, no NUL
find START, END, "xylophone"                  # string WITH trailing NUL
```

Useful after any search: `$_` = last match address, `$numfound` = count.
