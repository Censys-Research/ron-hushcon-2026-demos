# findall.py - search all readable memory: strings or byte lists, skipping gaps
#
# Usage:  findall "text"                 # string: exact bytes, NO trailing NUL
#         findall /b 0xde, 0xc0, 0xad    # byte list
#         findall START END <pattern>    # limit to a range (string or bytes)
#
# That's the whole interface. The classic `find` typing gotchas (trailing
# NUL on strings, ints expanding to 4 bytes, /b+string searching pointer
# bytes) are all eliminated by design: strings are read as text and searched
# byte-wise; byte lists are searched byte-wise. Nothing is evaluated as a
# typed C expression, so the inferior's heap is never touched.
#
# Mappings come from `info proc mappings` (live process / core), falling
# back to `info files` regions (cores, remote stubs). Unmapped gaps between
# mappings are skipped instead of halting the sweep.
#
# Examples:
#   findall "the magic word is"
#   findall "xylophone"
#   findall /b 0xde, 0xc0, 0xad, 0xde
#   findall 0x400000 0x500000 "xylophone"
#
# Install: source ~/.config/gdb/findall.py   (from ~/.gdbinit)

import gdb
import re


def _merge(ranges):
    merged = []
    for s, e in sorted(ranges):
        if merged and s <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(merged[-1][1], e))
        else:
            merged.append((s, e))
    return merged


def _get_mappings():
    """Enumerate readable mappings without assuming /proc.

    1. `info proc mappings` (live Linux process, or a core's NT_FILE notes)
    2. `monitor info mem` (QEMU gdbstub; system-mode prints perms, so keep
       only readable ones)
    3. `info files` region table (cores, remote stubs)
    """
    maps = []

    try:
        out = gdb.execute("info proc mappings", to_string=True)
        for line in out.splitlines():
            m = re.match(r"\s*(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)\s", line)
            if m:
                maps.append((int(m.group(1), 16), int(m.group(2), 16)))
        if maps:
            return _merge(maps)
    except gdb.error:
        pass

    # QEMU's "monitor info mem" prints hex lines with no 0x prefixes:
    #   start-end size perms    (system mode, e.g. ur-)
    #   start-end size prot     (user mode, prot field may be absent)
    # Only keep regions the perms field marks readable; if there is no
    # perms/prot field, keep the region.
    try:
        out = gdb.execute("monitor info mem", to_string=True)
        for line in out.splitlines():
            m = re.match(r"^([0-9a-fA-F]+)-([0-9a-fA-F]+)\s+(\S+)(\s+(.*))?$",
                         line.strip())
            if not m:
                continue
            s, e = int(m.group(1), 16), int(m.group(2), 16)
            perms = m.group(5) or ""
            if perms and "r" not in perms.split()[0]:
                continue
            if e > s:
                maps.append((s, e))
        if maps:
            return _merge(maps)
    except gdb.error:
        pass

    out = gdb.execute("info files", to_string=True)
    for line in out.splitlines():
        m = re.match(r"\s*(0x[0-9a-fA-F]+)\s+-\s+(0x[0-9a-fA-F]+)\s+is ", line)
        if m:
            s, e = int(m.group(1), 16), int(m.group(2), 16)
            if e > s:
                maps.append((s, e))
    return _merge(maps)


class FindAll(gdb.Command):
    """findall ["text" | /b BYTE, BYTE, ...] [START END]

Search every readable memory mapping for a string (exact bytes, no trailing
NUL) or a byte list (/b). Unmapped gaps are skipped instead of halting."""

    def __init__(self):
        super().__init__("findall", gdb.COMMAND_DATA)

    def invoke(self, arg, from_tty):
        arg = arg.strip()

        start = end = None

        # optional leading range: two address-ish tokens
        m = re.match(r"^(0x[0-9a-fA-F]+|\d+)\s+(0x[0-9a-fA-F]+|\d+)\s+(.+)$",
                     arg, re.S)
        if m:
            try:
                start = int(gdb.parse_and_eval(m.group(1)))
                end = int(gdb.parse_and_eval(m.group(2)))
                arg = m.group(3)
            except gdb.error:
                start = end = None

        # string pattern (bare or {char[...]}-typed - both mean: these bytes)
        m = re.match(r'^\{char(?:\[(\d+|\*)\]|\*)?\}"(.*)"$', arg, re.S)
        if m:
            text = m.group(2)
        else:
            m = re.match(r'^"(.*)"$', arg, re.S)
            if not m:
                text = None
            else:
                text = m.group(1)
        if text is not None:
            pattern = text.encode().decode("unicode_escape").encode()
        else:
            # byte list: /b n, n, n...
            m = re.match(r"^(/b\s+|)(.+)$", arg, re.S)
            body = m.group(2) if m else arg
            try:
                pattern = bytes(
                    int(gdb.parse_and_eval(t.strip())) & 0xFF
                    for t in body.split(",") if t.strip())
            except (gdb.error, ValueError):
                raise gdb.GdbError(
                    "findall: pattern must be \"text\" or /b 0xde, 0xc0, ...")

        if not pattern:
            raise gdb.GdbError("findall: empty pattern")

        if start is None:
            mappings = _get_mappings()
        else:
            mappings = [(start, end)]

        total = 0
        for mstart, mend in mappings:
            if start is not None:
                if mend <= start or mstart >= end:
                    continue
                mstart = max(mstart, start)
                mend = min(mend, end)
            if mend <= mstart:
                continue
            # do the search in Python: read the mapping, scan for the bytes.
            # (No inferior allocation, no find-typing quirks, exact control.)
            inf = gdb.selected_inferior()
            addr = mstart
            remaining = mend - mstart
            while remaining > 0:
                chunk_len = min(remaining, 0x100000)
                try:
                    data = bytes(inf.read_memory(addr, chunk_len))
                except gdb.MemoryError:
                    # try page-by-page for the rest of this mapping
                    page = 0x1000
                    while addr < mend:
                        try:
                            data = bytes(inf.read_memory(addr, page))
                        except (gdb.MemoryError, gdb.error):
                            addr += page
                            continue
                        for i in range(len(data)):
                            if data[i:i + len(pattern)] == pattern:
                                print(f"0x{addr + i:x}")
                                total += 1
                        addr += page
                    break
                idx = 0
                while True:
                    idx = data.find(pattern, idx)
                    if idx < 0:
                        break
                    print(f"0x{addr + idx:x}")
                    total += 1
                    idx += 1
                addr += chunk_len
                remaining -= chunk_len
        print(f"{total} patterns found.")


FindAll()
