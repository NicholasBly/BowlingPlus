#!/usr/bin/env python3
"""The patched game, for the emulator trial only: ARM "wait for event" hints made NOPs.

The x86_64 emulator runs the arm64-only game through Android's ARM translator (libndk_translation), which stops on
SEVL ("Undefined instruction 0xd50320bf", SIGILL in the game's "Background Job." thread): the hint in the spin-wait
locks of the game's native code. SEVL and WFE are hints (a CPU may treat them as NOPs; the loops around them check
their condition again), so here they become NOPs, in the code (executable segments) of the arm64 libraries only, at
instruction boundaries. Then the APK is written, aligned and signed again (a throwaway key) with
android/tools/patch_apk.py's own steps. Never for the APK people install.

    python3 tools/emu/nop_hints.py android/out/BowlingPlus.apk android/out/BowlingPlus-emu.apk \\
        [--apksigner PATH] [--zipalign PATH]
    python3 tools/emu/nop_hints.py --selftest
"""
import argparse
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "android", "tools"))

NOP = struct.pack("<I", 0xD503201F)
HINTS = {"SEVL": struct.pack("<I", 0xD50320BF), "WFE": struct.pack("<I", 0xD503205F)}


def exec_ranges(elf):
    """(start, end) file ranges of an ELF64 little-endian file's executable PT_LOAD segments."""
    if elf[:4] != b"\x7fELF" or elf[4] != 2 or elf[5] != 1:
        return []
    phoff, = struct.unpack_from("<Q", elf, 0x20)
    phentsize, phnum = struct.unpack_from("<HH", elf, 0x36)
    out = []
    for i in range(phnum):
        p_type, p_flags, p_offset, _vaddr, _paddr, p_filesz = struct.unpack_from("<IIQQQQ", elf, phoff + i * phentsize)
        if p_type == 1 and p_flags & 1:                    # PT_LOAD, PF_X
            out.append((p_offset, p_offset + p_filesz))
    return out


def nop_hints(elf):
    """The ELF with SEVL / WFE made NOPs in its code; and how many of each."""
    data = bytearray(elf)
    counts = {k: 0 for k in HINTS}
    for start, end in exec_ranges(elf):
        for name, pat in HINTS.items():
            i = data.find(pat, start, end)
            while i >= 0:
                if (i - start) % 4 == 0:                   # an instruction, not 4 bytes across two
                    data[i:i + 4] = NOP
                    counts[name] += 1
                i = data.find(pat, i + 1, end)
    return bytes(data), counts


def selftest():
    def fake(code, flags):                                 # an ELF64 with one PT_LOAD holding `code` at 0x100
        hdr = bytearray(0x100)
        hdr[:6] = b"\x7fELF\x02\x01"
        struct.pack_into("<Q", hdr, 0x20, 0x40)            # e_phoff
        struct.pack_into("<HH", hdr, 0x36, 56, 1)          # e_phentsize, e_phnum
        struct.pack_into("<IIQQQQ", hdr, 0x40, 1, flags, 0x100, 0, 0, len(code))
        return bytes(hdr) + code
    sevl, wfe, add = HINTS["SEVL"], HINTS["WFE"], struct.pack("<I", 0x8B000000)
    code = sevl + wfe + add + b"\x00\x00" + sevl + b"\x00\x00" + sevl
    out, n = nop_hints(fake(code, 5))
    body = out[0x100:]
    ok = (body[0:4] == NOP and body[4:8] == NOP and body[8:12] == add and body[14:18] == sevl
          and body[20:24] == NOP and n == {"SEVL": 2, "WFE": 1})
    out2, n2 = nop_hints(fake(code, 4))                    # not executable: left alone
    ok2 = out2 == fake(code, 4) and n2 == {"SEVL": 0, "WFE": 0}
    print("nop hints: %s, %s" % ("ok" if ok else "FAIL", "ok" if ok2 else "FAIL (data segment)"))
    return 0 if ok and ok2 else 1


def main():
    if "--selftest" in sys.argv:
        sys.exit(selftest())
    ap = argparse.ArgumentParser()
    ap.add_argument("apk")
    ap.add_argument("out")
    ap.add_argument("--apksigner")
    ap.add_argument("--zipalign")
    args = ap.parse_args()
    import patch_apk
    entries = patch_apk.read_entries(args.apk)
    for name in list(entries):
        if name.startswith("lib/arm64-v8a/") and name.endswith(".so"):
            data, info = entries[name]
            new, counts = nop_hints(data)
            if new != data:
                entries[name] = (new, info)
            print("  %s: %s" % (name, ", ".join("%s %d" % kv for kv in counts.items())))
    work = tempfile.mkdtemp(prefix="bp_emu_")
    try:
        unsigned, aligned = os.path.join(work, "unsigned.apk"), os.path.join(work, "aligned.apk")
        patch_apk.write_zip(entries, unsigned)
        zipalign = patch_apk.find_tool("zipalign", args.zipalign)
        try:
            patch_apk.run([zipalign, "-P", "16", "-f", "4", unsigned, aligned])
        except subprocess.CalledProcessError:
            patch_apk.run([zipalign, "-p", "-f", "4", unsigned, aligned])
        patch_apk.sign(aligned, args.out, types.SimpleNamespace(apksigner=args.apksigner, ks_pass="android",
                                                                keystore=None, ks_alias="bowlingplus"), work)
        print("done: %s" % args.out)
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
