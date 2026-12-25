#!/usr/bin/env python3
"""Self-test for the analysis tools, on a tiny synthetic executable (no game data).

    python3 -I tools/re/test_re.py

Instructions are assembled here from their documented MIPS field layouts, never written as raw words.
"""

import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import re_common  # noqa: E402

try:
    import analyze  # noqa: E402
except SystemExit as e:  # rabbitizer missing
    print("skipped: %s" % e)
    sys.exit(0)

ZERO, V1, A0, SP, RA = 0, 3, 4, 29, 31


def i_type(op, rs, rt, imm):
    return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF)


def addiu(rt, rs, imm):
    return i_type(9, rs, rt, imm)


def jal(target):
    return (3 << 26) | ((target >> 2) & 0x3FFFFFF)


def jr(rs):
    return (rs << 21) | 8


def syscall():
    return 12


NOP = 0
BASE = 0x00100000


def build_elf(words):
    """Minimal ELF32 LE MIPS file with one rwx PT_LOAD at BASE."""
    code = struct.pack("<%dI" % len(words), *words)
    ehdr = bytearray(52)
    ehdr[0:7] = b"\x7fELF\x01\x01\x01"
    struct.pack_into("<HHIIIIIHHHHHH", ehdr, 16, 2, 8, 1, BASE, 52, 0, 0, 52, 32, 1, 0, 0, 0)
    phdr = struct.pack("<8I", 1, 0x80, BASE, BASE, len(code), len(code), 7, 0x80)
    return bytes(ehdr) + phdr + b"\0" * (0x80 - 52 - 32) + code


def program():
    w = []
    # 0x100000: entry: calls f and the syscall wrapper, then returns
    w += [addiu(SP, SP, -16), jal(BASE + 0x20), NOP, jal(BASE + 0x30), NOP, jr(RA), addiu(SP, SP, 16), NOP]
    # 0x100020: f: leaf function
    w += [addiu(A0, A0, 1), jr(RA), NOP, NOP]
    # 0x100030: kernel wrapper for call number 0x40
    w += [addiu(V1, ZERO, 0x40), syscall(), jr(RA), NOP]
    return w


FAILURES = []


def check(cond, what):
    if not cond:
        FAILURES.append(what)
        print("FAILED: " + what)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "test.elf")
        with open(path, "wb") as f:
            f.write(build_elf(program()))
        exe = re_common.load_executable(path)
        check(exe.base == BASE and exe.entry == BASE, "ELF segment and entry")

        code = analyze.Code(exe)
        functions = analyze.discover(code, exe, lambda m: None)
        check(sorted(functions) == [BASE, BASE + 0x20, BASE + 0x30], "function starts %s" % sorted(map(hex, functions)))
        check(len(functions[BASE].calls) == 2, "two calls from entry")
        check(functions[BASE + 0x20].end == BASE + 0x2C, "leaf function ends after its delay slot")
        check(analyze.syscall_number(code, functions[BASE + 0x30]) == 0x40, "syscall number")

        analyze.name_functions(code, functions, {}, {}, {BASE: "entry"})
        check(functions[BASE].name == "entry", "user label applied")
        check(functions[BASE + 0x30].name == "CreateSema", "kernel wrapper named")

        labels = os.path.join(tmp, "labels.tsv")
        with open(labels, "w") as f:
            f.write("# comment\n0x00100020\tfoo\t# [I]\n")
        check(re_common.read_labels(labels) == {BASE + 0x20: "foo"}, "label file parsing")

    check(analyze.decode_string(b"BUILD.TOC") == "BUILD.TOC", "ascii string")
    check(analyze.decode_string("ドリフト".encode("shift_jis")) == "ドリフト", "shift-jis string")
    check(analyze.decode_string(b"\x9d\x4d") is None, "short binary is not a string")

    try:
        re_common.refuse_inside_repo(os.path.join(re_common.repo_root(), "x"))
        check(False, "refuses output inside the repository")
    except SystemExit:
        pass

    print("%s (%d failures)" % ("FAIL" if FAILURES else "ok", len(FAILURES)))
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
