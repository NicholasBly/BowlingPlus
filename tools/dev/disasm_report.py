#!/usr/bin/env python3
"""Disassembles chosen classes of the game (ARM64) with every call and metadata reference named, and lists who calls
them: how the game drives an object, without the game on a device.

  python3 tools/dev/disasm_report.py UnityFramework script.json dump.cs out.txt Class [Class ...]

script.json and dump.cs come from Il2CppDumper (net6 release) run on the same UnityFramework and global-metadata.dat.
The iOS build workflow runs it in its "game report" step (classes listed there)."""
import bisect, os, json, re, struct, sys, time


def macho_segments(data):
    magic = struct.unpack_from('<I', data, 0)[0]
    if magic != 0xFEEDFACF:
        raise SystemExit('not a thin 64-bit Mach-O (magic %x)' % magic)
    ncmds = struct.unpack_from('<I', data, 16)[0]
    off, segs, text = 32, [], None
    for _ in range(ncmds):
        cmd, size = struct.unpack_from('<II', data, off)
        if cmd == 0x19:  # LC_SEGMENT_64
            name = data[off + 8:off + 24].rstrip(b'\0').decode()
            vmaddr, vmsize, fileoff, filesize = struct.unpack_from('<QQQQ', data, off + 24)
            segs.append((name, vmaddr, vmsize, fileoff, filesize))
            nsects = struct.unpack_from('<I', data, off + 64)[0]
            for k in range(nsects):
                so = off + 72 + 80 * k
                sname = data[so:so + 16].rstrip(b'\0').decode()
                saddr, ssize, soff = struct.unpack_from('<QQI', data, so + 32)
                if sname == '__text':
                    text = (saddr, ssize, soff)
        off += size
    return segs, text


def main():
    binp, scriptp, dumpp, outp = sys.argv[1:5]
    classes = sys.argv[5:]
    t0 = time.time()
    data = open(binp, 'rb').read()
    segs, text = macho_segments(data)
    base = next(s[1] for s in segs if s[0] == '__TEXT')
    out = open(outp, 'w')

    def fileoff(rva):
        va = base + rva
        for name, vmaddr, vmsize, fo, fs in segs:
            if vmaddr <= va < vmaddr + fs:
                return fo + (va - vmaddr)
        return None

    sj = json.load(open(scriptp))
    meth = sorted((m['Address'], m['Name']) for m in sj.get('ScriptMethod', []))
    starts = [a for a, _ in meth]
    names = {a: n for a, n in meth}
    refs = {}
    for m in sj.get('ScriptMetadataMethod', []):
        refs[m['Address']] = 'MethodInfo ' + m['Name']
    for m in sj.get('ScriptMetadata', []):
        refs[m['Address']] = 'Type ' + m['Name']
    for m in sj.get('ScriptString', []):
        refs[m['Address']] = 'str ' + json.dumps(m['Value'])[:80]
    out.write(f'== disassembly of {classes} ({len(meth)} methods in script.json, base {base:#x})\n\n')

    # dump.cs: the classes' declarations
    dump = open(dumpp, encoding='utf-8', errors='replace').read()
    for c in classes:
        m = re.search(r'\n(// Namespace:[^\n]*\n)?[^\n]*\b(class|struct|enum) ' + re.escape(c) + r'\b[^\n]*\n\{.*?\n\}\n', dump, re.S)
        if m:
            out.write(m.group(0).strip() + '\n\n')

    from capstone import Cs, CS_ARCH_ARM64, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM64, CS_MODE_ARM)

    def name_at(a):
        if a in names:
            return names[a]
        i = bisect.bisect_right(starts, a) - 1
        return f'{names[starts[i]]}+{a - starts[i]:#x}' if i >= 0 else f'{a:#x}'

    def disasm(addr, label):
        i = bisect.bisect_right(starts, addr)
        end = starts[i] if i < len(starts) else addr + 0x400
        end = min(end, addr + 0x1800)
        fo = fileoff(addr)
        if fo is None:
            out.write(f'  ({label}: no file offset)\n'); return
        code = data[fo:fo + (end - addr)]
        out.write(f'---- {label} @ {addr:#x} ({end - addr} bytes)\n')
        page = {}
        for ins in md.disasm(code, addr):
            s = f'{ins.address:#x}: {ins.mnemonic} {ins.op_str}'
            note = ''
            ops = ins.op_str.replace(' ', '').split(',')
            if ins.mnemonic in ('bl', 'b') and ops and ops[0].startswith('#'):
                note = name_at(int(ops[0][1:], 16))
            elif ins.mnemonic == 'adrp':
                page[ops[0]] = int(ops[1][1:], 16)
            elif ins.mnemonic in ('ldr', 'add', 'ldrsw', 'str') and len(ops) >= 2:
                m2 = re.match(r'\[?(x\d+)(?:,#(0x[0-9a-f]+|\d+))?\]?', ','.join(ops[1:]))
                if m2 and m2.group(1) in page:
                    a = page[m2.group(1)] + int(m2.group(2) or '0', 0)
                    if a - base in refs:
                        note = refs[a - base]
                    elif a in refs:
                        note = refs[a]
                    if ins.mnemonic != 'add':
                        page.pop(m2.group(1), None)
            out.write(s + (f'    ; {note}' if note else '') + '\n')
        out.write('\n')

    # which engine methods the game still has (Unity strips the ones it never calls)
    for k in ('UnityEngine.Material$$', 'UnityEngine.Renderer$$', 'UnityEngine.LineRenderer$$', 'UnityEngine.Texture2D$$.ctor'):
        have = sorted({n[len(k.split('$$')[0]) + 2:] for _, n in meth if n.startswith(k)})
        out.write(f'have {k} {", ".join(have)}\n')
    want = ('UnityEngine.Material$$SetVector', 'UnityEngine.Material$$set_renderQueue', 'UnityEngine.Material$$.ctor',
            'UnityEngine.Texture2D$$.ctor', 'UnityEngine.LineRenderer$$set_startWidth', 'UnityEngine.Renderer$$set_material',
            'UnityEngine.Renderer$$get_sharedMaterial', 'UnityEngine.Shader$$Find')
    for m in sj.get('ScriptMethod', []):
        if m['Name'] in want:
            out.write(f"sig {m['Name']}: {m.get('Signature', '')}\n")
    out.write('\n')
    # a class (every method) or Class$$Method (that method, all its overloads)
    targets = {a: n for a, n in meth if any(n == c or n.startswith(c + '$$') if '$$' not in c else n == c for c in classes)}
    for a in sorted(targets):
        disasm(a, targets[a])

    # who calls them: every BL in __text whose target is one of them
    # the whole segment holding the classes' code (the game's code isn't all in __text)
    first = min(targets) if targets else text[0]
    seg = next((s for s in segs if s[1] <= base + first < s[1] + s[4]), None)
    saddr, ssize, soff = (seg[1], seg[4] & ~3, seg[3]) if seg else text
    words = memoryview(data)[soff:soff + ssize].cast('I')
    callers = {}
    try:
        import numpy as np
        w = np.frombuffer(data, dtype='<u4', count=ssize // 4, offset=soff)
        idx = np.nonzero(((w & 0xFC000000) == 0x94000000) | ((w & 0xFC000000) == 0x14000000))[0]   # BL and B (tail calls)
        imm = (w[idx] & 0x03FFFFFF).astype(np.int64)
        imm = np.where(imm & 0x02000000, imm - 0x04000000, imm)
        tgt = (saddr - base) + idx.astype(np.int64) * 4 + imm * 4
        tset = np.array(sorted(targets), dtype=np.int64)
        hit = np.isin(tgt, tset)
        out.write(f'(scan: __text {saddr:#x}+{ssize:#x} at file {soff:#x}, {len(idx)} branches, {int(hit.sum())} into the classes)\n')
        for i, t in zip(idx[hit], tgt[hit]):
            src = (saddr - base) + int(i) * 4
            callers.setdefault(int(t), []).append(src)
    except ImportError:
        out.write('(numpy missing: no callers)\n')
    out.write('== callers\n')
    seen = set()
    for t in sorted(callers):
        for src in callers[t]:
            out.write(f'  {name_at(src)} -> {targets[t]}\n')
            j = bisect.bisect_right(starts, src) - 1
            if j >= 0:
                seen.add(starts[j])
    out.write('\n')
    for a in sorted(seen)[:int(os.environ.get('CALLERS_MAX', '60'))]:
        if a not in targets:
            disasm(a, 'caller ' + names[a])
    out.write(f'(done in {time.time() - t0:.0f} s)\n')


if __name__ == '__main__':
    main()
