#!/usr/bin/env python3
"""List the C++ catch entry points recorded in main.dol's exception tables.

Writes "<function> <end> <landing>" lines (hex), one per place ExPPC_LongJump can land.
Usage: make_catches.py main.dol CATCHES.txt
"""
import struct
import sys

EXTABINDEX = 0x800127A0
EXTABINDEX_SIZE = 16256
# Size of each action record by type; None ends the walk.
SIZES = {1: 4, 2: 8, 3: 12, 4: 8, 5: 16, 6: 12, 7: 12, 8: 16, 9: 20, 10: 8, 11: 12, 12: 12, 13: 4, 14: 4, 15: 12, 16: 16}

dol = open(sys.argv[1], "rb").read()
sections = []
for i in range(18):
    offset, address, size = (struct.unpack_from(">I", dol, base + 4 * i)[0] for base in (0, 0x48, 0x90))
    if size:
        sections.append((offset, address, size))


def at(address, fmt):
    for offset, base, size in sections:
        if base <= address < base + size:
            return struct.unpack_from(">" + fmt, dol, offset + address - base)
    raise SystemExit(f"address {address:#x} is outside main.dol")


found = set()
kinds = {}
for entry in range(EXTABINDEX, EXTABINDEX + EXTABINDEX_SIZE, 12):
    function, size, table = at(entry, "III")
    if function in (0, EXTABINDEX):  # the list ends with its own descriptor
        break
    size &= 0xFFFFFF
    position = table + 4
    actions = set()
    while at(position, "I")[0] != 0:
        start, length, action = at(position, "IHH")
        if start >= size:
            raise SystemExit(f"bad range in table of {function:#x}")
        actions.add(action)
        position += 8
    for action in actions:
        current = table + action
        while action:
            raw = at(current, "B")[0]
            kind = raw & 0x7F
            kinds[kind] = kinds.get(kind, 0) + 1
            if kind == 12:
                landing = at(current + 8, "H")[0]
            elif kind == 16:
                landing = at(current + 8, "I")[0]
            elif kind == 15:
                landing = at(current + 4, "I")[0]
            else:
                landing = None
            if landing is not None:
                if not 0 < landing < size:
                    raise SystemExit(f"bad landing in {function:#x}")
                found.add((function, function + size, function + landing))
            if kind == 1:
                current = table + at(current + 2, "H")[0]
                continue
            if kind == 0 or raw & 0x80:
                break
            if kind not in SIZES:
                raise SystemExit(f"unknown action {kind} in {function:#x}")
            current += SIZES[kind]
with open(sys.argv[2], "w") as out:
    for function, end, landing in sorted(found):
        out.write(f"{function:08X} {end:08X} {landing:08X}\n")
print(f"{len(found)} landings in {len({f for f, _, _ in found})} functions; action kinds {dict(sorted(kinds.items()))}")
