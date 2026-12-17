"""Turns the STB_GNU_UNIQUE symbols of a 64 bit little endian ELF object into
ordinary global ones, in place, because objcopy can only hide ordinary ones.

Usage: elf_unique_to_global.py <object>
"""

import struct
import sys

SHT_SYMTAB = 2
STB_GLOBAL = 1
STB_GNU_UNIQUE = 10
SYMBOL_SIZE = 24


def rebind(path: str) -> int:
    with open(path, "rb") as source:
        data = bytearray(source.read())
    if data[:6] != b"\x7fELF\x02\x01":
        raise SystemExit(f"{path} is not a 64 bit little endian ELF object")
    table = struct.unpack_from("<Q", data, 40)[0]
    entry, count = struct.unpack_from("<HH", data, 58)
    count = count or struct.unpack_from("<Q", data, table + 32)[0]
    changed = 0
    for index in range(count):
        header = table + index * entry
        if struct.unpack_from("<I", data, header + 4)[0] != SHT_SYMTAB:
            continue
        offset, size = struct.unpack_from("<QQ", data, header + 24)
        for info in range(offset + 4, offset + size, SYMBOL_SIZE):
            if data[info] >> 4 == STB_GNU_UNIQUE:
                data[info] = (STB_GLOBAL << 4) | (data[info] & 15)
                changed += 1
    with open(path, "wb") as target:
        target.write(data)
    return changed


if __name__ == "__main__":
    print(f"rebound {rebind(sys.argv[1])} unique symbols")
