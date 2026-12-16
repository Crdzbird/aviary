#!/usr/bin/env python3
"""Prepares the COFF object `ld -r` made with cmake/windows_object.ld for
objcopy to make its symbols private, in place.

1. Clears the COMDAT flag the merged sections inherit. A reader looks for the
   name of the original section and refuses the file.
2. Resolves undefined symbols the object itself defines. ld leaves one for
   every copy of an inline function it dropped, and expects the final link to
   resolve it by name, which a private definition does not allow.

Usage: coff_prepare_private.py <object>
"""
import struct
import sys

HEADER = struct.Struct("<HHIIIHH")
SYMBOL = struct.Struct("<8sIhHBB")
SECTION_SIZE = 40
SECTION_FLAGS = 36
LNK_COMDAT = 0x1000
AMD64 = 0x8664
EXTERNAL = 2
STATIC = 3


def clear_comdat(data: bytearray, sections: int) -> None:
    for index in range(sections):
        at = HEADER.size + SECTION_SIZE * index + SECTION_FLAGS
        (flags,) = struct.unpack_from("<I", data, at)
        struct.pack_into("<I", data, at, flags & ~LNK_COMDAT)


def symbol_name(data: bytearray, raw: bytes, strings: int) -> bytes:
    if raw[:4] != b"\0\0\0\0":
        return raw.rstrip(b"\0")
    start = strings + struct.unpack("<I", raw[4:])[0]
    return bytes(data[start:data.index(0, start)])


def externals(data: bytearray, table: int, count: int):
    index = 0
    while index < count:
        at = table + SYMBOL.size * index
        raw, value, section, kind, storage, extra = SYMBOL.unpack_from(data, at)
        if storage == EXTERNAL:
            name = symbol_name(data, raw, table + SYMBOL.size * count)
            yield at, name, raw, value, section, kind, extra
        index += 1 + extra


def resolve(data: bytearray, table: int, count: int) -> int:
    found = list(externals(data, table, count))
    defined = {s[1]: (s[3], s[4]) for s in found if s[4] > 0}
    resolved = 0
    for at, name, raw, value, section, kind, extra in found:
        if section == 0 and value == 0 and name in defined:
            value, section = defined[name]
            SYMBOL.pack_into(data, at, raw, value, section, kind, STATIC, extra)
            resolved += 1
    return resolved


def main() -> None:
    path = sys.argv[1]
    with open(path, "rb") as source:
        data = bytearray(source.read())
    machine, sections, _, table, count, _, _ = HEADER.unpack_from(data)
    if machine != AMD64:
        raise SystemExit(f"{path} is not an x86-64 COFF object")
    clear_comdat(data, sections)
    resolve(data, table, count)
    with open(path, "wb") as target:
        target.write(data)


main()
