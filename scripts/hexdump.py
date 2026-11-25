# hexdump.py - hexdump -C style memory dump for gdb
# Usage:   hexdump ADDR [LEN]
#          ADDR is any gdb expression (&var, $rsp, 0x403038, buf+8...)
#          LEN is bytes; default: dump until the end of the readable
#          mapping (stop on first unreadable address), Ctrl-C to abort.
#
# Install: copy to ~/.config/gdb/hexdump.py and add to ~/.gdbinit:
#            source ~/.config/gdb/hexdump.py
# Or load directly for one session:  (gdb) source /path/to/hexdump.py

import gdb


def _read_bytes(addr, n):
    """Read up to n bytes at addr; returns fewer if unmapped in between."""
    inf = gdb.selected_inferior()
    data = b""
    while n > 0:
        try:
            chunk = bytes(inf.read_memory(addr + len(data), min(n, 256)))
        except gdb.MemoryError:
            break
        if not chunk:
            break
        data += chunk
        n -= len(chunk)
    return data


def _dump(addr, length):
    inf = gdb.selected_inferior()
    data = _read_bytes(addr, length)
    if not data:
        print(f"0x{addr:08x}: <unreadable>")
        return
    for off in range(0, len(data), 16):
        chunk = data[off:off + 16]
        hexs = " ".join(f"{b:02x}" for b in chunk)
        if len(chunk) < 16:
            hexs += "   " * (16 - len(chunk))
        if len(chunk) > 8:
            hexs = hexs[:23] + " " + hexs[23:]
        asc = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        print(f"0x{addr + off:08x}  {hexs}  {asc}")
    if len(data) < length:
        print(f"0x{addr + len(data):08x}: <stopped: unreadable memory>")


class Hexdump(gdb.Command):
    """hexdump ADDR [LEN]

Print memory in 'hexdump -C' style: address, 16 hex bytes, ASCII gutter.
ADDR may be any gdb expression; LEN is bytes (default: until unreadable
memory)."""

    def __init__(self):
        super().__init__("hexdump", gdb.COMMAND_DATA)

    def invoke(self, arg, from_tty):
        argv = gdb.string_to_argv(arg)
        if not argv or len(argv) > 2:
            raise gdb.GdbError("usage: hexdump ADDR [LEN]")
        addr = int(gdb.parse_and_eval(argv[0])) & 0xFFFFFFFFFFFFFFFF
        if len(argv) == 2:
            length = int(gdb.parse_and_eval(argv[1]))
        else:
            length = 1 << 32          # effectively "until unreadable"
        if length <= 0:
            return
        _dump(addr, length)


Hexdump()
