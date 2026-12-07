#!/usr/bin/env python3
"""Which of the game's methods read a float field at a given offset: finds every `ldr sN, [xM, #off]` and every
`ldp sN, sK, [xM, #off]` covering that offset in the game's code (ARM64), and names the method each sits in. A field's
offset alone matches any class with a float there, so give several offsets of one class: the methods that read all of
a group (offsets joined with +) are the class's real users. Fast (numpy over the instruction words, no disassembler).

  python3 tools/dev/field_scan.py UnityFramework script.json 0xe8 0x68+0x6c 0xe8,0x68+0x6c ...

Each argument is a group: offsets joined with + must all be read by a method (any one of offsets joined with ,).
The iOS build's game report runs it with its FIELD_SCAN groups (script.json from Il2CppDumper)."""
import bisect, json, struct, sys

import numpy as np


def segments(data):
    ncmds = struct.unpack_from('<I', data, 16)[0]
    off, segs = 32, []
    for _ in range(ncmds):
        cmd, size = struct.unpack_from('<II', data, off)
        if cmd == 0x19:
            name = data[off + 8:off + 24].rstrip(b'\0').decode()
            vmaddr, vmsize, fileoff, filesize = struct.unpack_from('<QQQQ', data, off + 24)
            segs.append((name, vmaddr, vmsize, fileoff, filesize))
        off += size
    return segs


def readers(words, base_va, off):
    """Addresses (VA) of 32-bit float loads that read `off`."""
    hits = []
    if off % 4 == 0 and off // 4 < 4096:   # LDR St, [Xn, #imm12*4]
        want = 0xBD400000 | ((off // 4) << 10)
        hits.append(np.nonzero((words & 0xFFFFFC00) == want)[0])
    for first in (off, off - 4):           # LDP St, St2, [Xn, #imm7*4] (signed offset), either half
        if first < 0 or first % 4 or first // 4 > 63:
            continue
        want = 0x2D400000 | ((first // 4) << 15)
        hits.append(np.nonzero((words & 0xFFFF8000) == want)[0])
    idx = np.unique(np.concatenate(hits)) if hits else np.array([], dtype=np.int64)
    return [base_va + 4 * int(i) for i in idx]


def main():
    binp, scriptp = sys.argv[1], sys.argv[2]
    groups = sys.argv[3:]
    data = open(binp, 'rb').read()
    segs = segments(data)
    base = next(s[1] for s in segs if s[0] == '__TEXT')
    text = next(s for s in segs if s[0] == '__TEXT')
    fo, size = text[3], text[4] & ~3
    words = np.frombuffer(data, dtype='<u4', count=size // 4, offset=fo)
    sj = json.load(open(scriptp))
    meth = sorted((m['Address'], m['Name']) for m in sj.get('ScriptMethod', []))
    starts = [a for a, _ in meth]

    def method_of(rva):
        i = bisect.bisect_right(starts, rva) - 1
        return meth[i][1] if i >= 0 else '?'

    cache = {}

    def users(off):
        if off not in cache:
            found = {}
            for va in readers(words, text[1] - fo + fo, off):
                rva = va - base
                found.setdefault(method_of(rva), []).append(rva)
            cache[off] = found
        return cache[off]

    for g in groups:
        alts = [[int(x, 0) for x in part.split('+')] for part in g.split(',')]
        result = {}
        for need in alts:
            sets = [set(users(o)) for o in need]
            common = set.intersection(*sets) if sets else set()
            for m in common:
                result.setdefault(m, set()).update(need)
        print(f'== methods reading float field(s) {g}: {len(result)}')
        for m in sorted(result):
            print(f'  {m}  ({", ".join(hex(o) for o in sorted(result[m]))})')
        print()


if __name__ == '__main__':
    main()
