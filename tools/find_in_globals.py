#!/usr/bin/env python3
"""Find a text in a Hitchrail globals dump (the exp1 name search).

usage: find_in_globals.py dump.txt TEXT [TEXT ...] [--context N]

The dump has one "index value(hex)" line per non-zero 64-bit global. A script string is stored as packed bytes, so the bytes of each
run of consecutive slots (little-endian) are joined and searched for TEXT as ASCII and as UTF-16LE. Prints the slot index and the byte
offset inside that slot where the text starts, plus the next N slots (default 6) so the neighbouring fields are visible.

Typical use (exp1, names): name a horse QZNAMEONE at the game stable, dump, rename it QZNAMETWO, dump again, then
    find_in_globals.py dumpA.txt QZNAMEONE QZNAMETWO
    find_in_globals.py dumpB.txt QZNAMEONE QZNAMETWO
The same start index in both dumps (first dump finds ONE, second finds TWO) is the horse's name slot.
"""
import argparse
import struct
import sys


def load(path):
    slots = {}
    with open(path) as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            i, v = line.split()
            slots[int(i)] = int(v, 16)
    return slots


def runs(slots):
    """Yield (first_index, bytes) for every run of consecutive non-zero slots."""
    start = prev = None
    buf = bytearray()
    for i in sorted(slots):
        if start is None or i != prev + 1:
            if start is not None:
                yield start, bytes(buf)
            start, buf = i, bytearray()
        buf += struct.pack("<Q", slots[i])
        prev = i
    if start is not None:
        yield start, bytes(buf)


def find(slots, text, context):
    needles = [("ascii", text.encode("ascii", "replace")), ("utf16le", text.encode("utf-16-le"))]
    hits = 0
    for first, data in runs(slots):
        for kind, needle in needles:
            at = data.find(needle)
            while at != -1:
                hits += 1
                idx = first + at // 8
                print(f"  {text!r} as {kind}: slot {idx} byte {at % 8} (run starts at {first}, {len(data) // 8} slots)")
                for k in range(idx, idx + context):
                    if k in slots:
                        v = slots[k]
                        printable = "".join(chr(b) if 32 <= b < 127 else "." for b in struct.pack("<Q", v))
                        print(f"      {k:8d}  {v:#018x}  {printable}")
                at = data.find(needle, at + 1)
    return hits


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dump")
    ap.add_argument("text", nargs="+")
    ap.add_argument("--context", type=int, default=6)
    a = ap.parse_args()
    slots = load(a.dump)
    print(f"{a.dump}: {len(slots)} non-zero slots")
    total = 0
    for t in a.text:
        n = find(slots, t, a.context)
        if n == 0:
            print(f"  {t!r}: not found")
        total += n
    return 0 if total else 1


if __name__ == "__main__":
    sys.exit(main())
