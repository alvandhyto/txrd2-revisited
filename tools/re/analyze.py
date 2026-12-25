#!/usr/bin/env python3
"""Analyse the game's main executable from the player's own disc.

    python3 -I tools/re/analyze.py <game.iso | executable> <out-dir> [--labels file]... [--no-disasm]

<out-dir> must be outside the repository; the script refuses otherwise. It writes:

    summary.txt           counts, compiler, SDK library versions
    functions.tsv         every function found: start, end, size, name, kind, callers/callees counts
    calls.tsv             call sites: caller function, site, callee (direct, tail and pointer-table calls)
    strings.tsv           strings in the executable (ASCII and Shift-JIS)
    xrefs.tsv             references to data and code: from, function, to, kind
    disasm.s              annotated disassembly, one block per function, strings and calls commented
    ghidra_symbols.txt    "name address f" lines for Ghidra's ImportSymbolsScript.py

How it works is described in docs/dev/RE_TOOLS.md. Needs the `rabbitizer` package (R5900 instruction decoder).
"""

import argparse
import bisect
import collections
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import re_common  # noqa: E402

try:
    import rabbitizer
except ImportError:
    raise SystemExit("needs the rabbitizer package (pip install rabbitizer) in this Python environment")

R5900 = rabbitizer.InstrCategory.R5900
GP, SP, RA, ZERO = 28, 29, 31, 0
MAX_INTRA_JUMP = 0x10000  # a `j` further than this from the function start is treated as a tail call


def gpr(ins, field):
    """Register number in operand `field` ("rs", "rt"), or None if this instruction has no such GPR operand."""
    try:
        return getattr(ins, field).value
    except RuntimeError:
        return None


class Code:
    """Lazily decoded instructions over the executable's loaded segment."""

    def __init__(self, exe):
        self.exe = exe
        self.cache = {}

    def at(self, addr):
        ins = self.cache.get(addr)
        if ins is None:
            ins = rabbitizer.Instruction(self.exe.word(addr), vram=addr, category=R5900)
            self.cache[addr] = ins
        return ins

    def valid(self, addr):
        return self.exe.contains(addr) and addr % 4 == 0 and self.at(addr).isValid()

    def is_prologue(self, addr):
        """`addiu $sp, $sp, -N`: how almost every non-leaf function starts."""
        if not self.valid(addr):
            return False
        ins = self.at(addr)
        return (ins.uniqueId == rabbitizer.InstrId.cpu_addiu and gpr(ins, "rs") == SP and gpr(ins, "rt") == SP
                and ins.getProcessedImmediate() < 0)


class Function:
    __slots__ = ("start", "instrs", "calls", "tails", "jumptables", "bad", "name", "kind", "callers")

    def __init__(self, start):
        self.start = start
        self.instrs = set()
        self.calls = []  # (site, target or None)
        self.tails = []  # (site, target)
        self.jumptables = []  # (site, table address, targets)
        self.bad = False
        self.name = None
        self.kind = ""
        self.callers = set()

    @property
    def end(self):
        return max(self.instrs) + 4 if self.instrs else self.start + 4


def explore(code, start, starts):
    """Recursive descent from `start`, stopping at other known function starts."""
    fn = Function(start)
    work = [start]
    while work:
        pc = work.pop()
        while True:
            if pc in fn.instrs:
                break
            if pc != start and pc in starts:
                break  # fell through into the next function
            if not code.valid(pc):
                fn.bad = True
                break
            ins = code.at(pc)
            fn.instrs.add(pc)
            if not ins.hasDelaySlot():
                if ins.isTrap() and ins.getOpcodeName() in ("break",):
                    break
                pc += 4
                continue

            if code.valid(pc + 4):
                fn.instrs.add(pc + 4)
            if ins.isJrRa():
                break
            if ins.isFunctionCall():
                fn.calls.append((pc, ins.getInstrIndexAsVram() if ins.isJumpWithAddress() else None))
                pc += 8
                continue
            if ins.isJumpWithAddress():  # plain `j`
                target = ins.getInstrIndexAsVram()
                if target in starts or not (start <= target < start + MAX_INTRA_JUMP):
                    fn.tails.append((pc, target))
                else:
                    work.append(target)
                break
            if ins.isJrNotRa():
                table = find_jumptable(code, fn, pc)
                if table:
                    fn.jumptables.append(table)
                    work.extend(table[2])
                break
            if ins.isBranch():
                work.append(ins.getBranchVramGeneric())
                if ins.isUnconditionalBranch():
                    break
                pc += 8
                continue
            pc += 4
    return fn


def find_jumptable(code, fn, jr_pc):
    """Switch statements. The compiler forms the table address T with `lui`/`addiu` (or `lui` plus the load's
    offset), adds the scaled index with `addu`, loads the target with `lw` and jumps with `jr`. We replay the
    straight-line instructions before the `jr` with a small constant tracker to recover T, and take the entry count
    from the bounds check (`sltiu`) when there is one. Targets must stay near this function."""
    jr_reg = gpr(code.at(jr_pc), "rs")
    vals = {}  # reg -> ("const", v) | ("idx", v) | ("table", v)
    bound = None
    pc = max(fn.start, jr_pc - 4 * 40)
    while pc < jr_pc:
        if not code.valid(pc):
            vals.clear()
            pc += 4
            continue
        ins = code.at(pc)
        uid = ins.uniqueId
        rs, rt = gpr(ins, "rs"), gpr(ins, "rt")
        dest = ins.getDestinationGpr()
        dest = dest.value if dest is not None else None
        new = None
        if uid == rabbitizer.InstrId.cpu_lui:
            new = ("const", (ins.getProcessedImmediate() << 16) & 0xFFFFFFFF)
        elif uid in (rabbitizer.InstrId.cpu_addiu, rabbitizer.InstrId.cpu_daddiu) and vals.get(rs, ("",))[0] == "const":
            new = ("const", (vals[rs][1] + ins.getProcessedImmediate()) & 0xFFFFFFFF)
        elif uid in (rabbitizer.InstrId.cpu_addu, rabbitizer.InstrId.cpu_daddu):
            rd_ops = [vals.get(rs), vals.get(rt)]
            consts = [v for v in rd_ops if v and v[0] in ("const", "idx")]
            if len(consts) == 1:
                new = ("idx", consts[0][1])
        elif ins.doesLoad() and vals.get(rs, ("",))[0] in ("const", "idx") and rt is not None:
            new = ("table", (vals[rs][1] + ins.getProcessedImmediate()) & 0xFFFFFFFF)
        elif uid == rabbitizer.InstrId.cpu_sltiu:
            bound = ins.getProcessedImmediate()
        if dest is not None:
            if new is not None:
                vals[dest] = new
            else:
                vals.pop(dest, None)
        pc += 4
    v = vals.get(jr_reg)
    if not v or v[0] != "table":
        return None
    table = v[1]
    limit = bound if bound and 0 < bound <= 1024 else 1024
    targets = []
    addr = table
    while code.exe.contains(addr) and len(targets) < limit:
        t = code.exe.word(addr)
        if t % 4 or not (fn.start <= t < fn.start + MAX_INTRA_JUMP) or not code.valid(t):
            break
        targets.append(t)
        addr += 4
    return (jr_pc, table, targets) if targets else None


def discover(code, exe, log):
    """Find function starts until nothing new turns up. Seeds: the entry point, direct call targets, tail-call
    targets, and words anywhere in the segment that point at a stack-frame prologue (function pointers)."""
    starts = {exe.entry}
    functions = {}
    pending = [exe.entry]
    rounds = 0
    while True:
        rounds += 1
        while pending:
            s = pending.pop()
            fn = explore(code, s, starts)
            functions[s] = fn
            for _, t in fn.calls + fn.tails:
                if t is not None and t not in starts and code.valid(t):
                    starts.add(t)
                    pending.append(t)

        covered = set()
        for fn in functions.values():
            covered |= fn.instrs
        new = []
        # Pointer seeds: any aligned word in the segment whose value is an uncovered prologue.
        for addr in range(exe.base, exe.end - 3, 4):
            v = exe.word(addr)
            if exe.base <= v < exe.end and v % 4 == 0 and v not in starts and v not in covered and code.is_prologue(v):
                new.append(v)
        # Gap seeds: an uncovered prologue that directly follows the end of a function.
        ends = sorted(fn.end for fn in functions.values())
        for e in ends:
            a = e
            while a < exe.end and a not in covered and code.valid(a) and code.at(a).isNop():
                a += 4
            if a not in starts and a not in covered and code.is_prologue(a):
                new.append(a)
        new = sorted(set(new))
        log("  round %d: %d functions, %d new seeds" % (rounds, len(functions), len(new)))
        if not new:
            break
        for s in new:
            starts.add(s)
            pending.append(s)

    # Final pass with the complete set of starts so no function runs into the next one.
    final = {s: explore(code, s, starts) for s in sorted(starts)}
    return final


def track_references(code, exe, fn):
    """Linear pass over a function in address order tracking constant register values from `lui`/`addiu`/`ori`
    and $gp, yielding (site, address, kind). kind: addr (address formed), read, write. Approximate: values are
    not merged across control flow, so a few references may be missed or misattributed ([I] in docs)."""
    vals = {}
    for pc in sorted(fn.instrs):
        ins = code.at(pc)
        uid = ins.uniqueId
        rs = gpr(ins, "rs")
        rt = gpr(ins, "rt")

        if uid == rabbitizer.InstrId.cpu_lui:
            vals[rt] = (ins.getProcessedImmediate() << 16) & 0xFFFFFFFF
            continue
        base = exe.gp if rs == GP and exe.gp else vals.get(rs)
        if ins.doesLoad() or ins.doesStore():
            if base is not None:
                addr = (base + ins.getProcessedImmediate()) & 0xFFFFFFFF
                if exe.in_memory(addr):
                    yield pc, addr, "read" if ins.doesLoad() else "write"
            if ins.doesLoad() and rt is not None:
                vals.pop(rt, None)
            continue
        if uid in (rabbitizer.InstrId.cpu_addiu, rabbitizer.InstrId.cpu_daddiu) and base is not None:
            v = (base + ins.getProcessedImmediate()) & 0xFFFFFFFF
            vals[rt] = v
            if exe.in_memory(v) and rs != SP:
                yield pc, v, "addr"
            continue
        if uid == rabbitizer.InstrId.cpu_ori and base is not None:
            v = base | (ins.getImmediate() & 0xFFFF)
            vals[rt] = v
            if exe.in_memory(v):
                yield pc, v, "addr"
            continue
        dest = ins.getDestinationGpr()
        if dest is not None:
            vals.pop(dest.value, None)


# ---------------------------------------------------------------------------------------------------------------
# Strings

PRINTABLE = set(range(0x20, 0x7F)) | {0x09, 0x0A, 0x0D}


def _japanese_ok(ch):
    o = ord(ch)
    return (0x20 <= o < 0x7F or ch in "\t\n\r" or 0x3000 <= o <= 0x30FF or 0x4E00 <= o <= 0x9FFF
            or 0xFF01 <= o <= 0xFF5E)


def decode_string(raw):
    """ASCII, or Shift-JIS made only of ASCII, kana, kanji and full-width forms (at least 6 bytes), or None.
    The Shift-JIS rule keeps random binary data from passing as text."""
    if not raw:
        return None
    if all(b in PRINTABLE for b in raw):
        return raw.decode("ascii")
    if len(raw) < 6:
        return None
    try:
        s = raw.decode("shift_jis")
    except UnicodeDecodeError:
        return None
    return s if all(_japanese_ok(c) for c in s) else None


def find_strings(exe, covered, referenced):
    """Strings in non-code bytes: NUL-terminated, 4-byte aligned (as the compiler lays them out) and at least 4
    characters, or any length if code references the address."""
    out = {}
    data = exe.data
    base, off0 = exe.base, exe.seg_offset
    addr = base
    while addr < exe.end:
        if addr in covered:
            addr += 4
            continue
        o = off0 + (addr - base)
        nul = data.find(b"\0", o, o + 1024)
        if nul > o:
            raw = data[o:nul]
            s = decode_string(raw)
            if s is not None and (len(raw) >= 4 or addr in referenced):
                out[addr] = s
                addr = (base + (nul - off0) + 4) & ~3
                continue
        addr += 4
    for a in referenced:  # unaligned or short strings that code points at
        if a not in out and exe.contains(a) and a not in covered:
            raw = exe.cstring(a)
            s = decode_string(raw)
            if s is not None and len(raw) >= 2:
                out[a] = s
    return out


# ---------------------------------------------------------------------------------------------------------------
# Naming


NAME_IN_MESSAGE = re.compile(r"^\s*(_?sce[A-Z][A-Za-z0-9_]*|lgDev[A-Za-z0-9_]*)\s*(?:\(\)|:|\s)")

# EE kernel syscall numbers (public PS2 kernel interface, as documented by the homebrew SDK). Only the ones we
# are sure of; others are named syscall_0xNN.
SYSCALLS = {
    0x02: "SetGsCrt", 0x04: "Exit", 0x06: "LoadExecPS2", 0x07: "ExecPS2",
    0x10: "AddIntcHandler", 0x11: "RemoveIntcHandler", 0x12: "AddDmacHandler", 0x13: "RemoveDmacHandler",
    0x14: "_EnableIntc", 0x15: "_DisableIntc", 0x16: "_EnableDmac", 0x17: "_DisableDmac",
    0x20: "CreateThread", 0x21: "DeleteThread", 0x22: "StartThread", 0x23: "ExitThread",
    0x24: "ExitDeleteThread", 0x25: "TerminateThread", 0x29: "ChangeThreadPriority",
    0x2B: "RotateThreadReadyQueue", 0x2F: "GetThreadId", 0x30: "ReferThreadStatus", 0x32: "SleepThread",
    0x33: "WakeupThread", 0x37: "SuspendThread", 0x39: "ResumeThread", 0x3C: "InitMainThread",
    0x3D: "InitHeap", 0x3E: "EndOfHeap", 0x40: "CreateSema", 0x41: "DeleteSema", 0x42: "SignalSema",
    0x43: "iSignalSema", 0x44: "WaitSema", 0x45: "PollSema", 0x47: "ReferSemaStatus", 0x64: "FlushCache",
    0x71: "GsPutIMR", 0x77: "SifSetDma", 0x78: "SifSetDChain", 0x79: "SifSetReg", 0x7A: "SifGetReg",
}
SDK_SANDWICH = 0x2000  # unknown functions between two SDK functions closer than this are probably SDK too


def syscall_number(code, fn):
    """Kernel call wrappers are tiny: load $v1 with the call number, `syscall`, return."""
    if len(fn.instrs) > 6:
        return None
    v1 = None
    for pc in sorted(fn.instrs):
        ins = code.at(pc)
        if ins.uniqueId in (rabbitizer.InstrId.cpu_addiu, rabbitizer.InstrId.cpu_daddiu, rabbitizer.InstrId.cpu_ori) \
                and gpr(ins, "rt") == 3 and gpr(ins, "rs") == ZERO:
            v1 = ins.getProcessedImmediate()
        if ins.getOpcodeName() == "syscall" and v1 is not None:
            return v1
    return None


def name_functions(code, functions, strings, xrefs_by_func, labels):
    """Naming, strongest evidence first:
      1. user labels (--labels)
      2. kernel syscall wrappers, by call number                              kind "kernel"
      3. SDK functions named by their own messages ("sceGsSyncPath: ...")   kind "sdk"
      4. unknown functions sandwiched between two nearby SDK functions        kind "sdk?"
      5. unknown functions only ever called from SDK/kernel code              kind "sdk?"
    Everything else stays "fn_<address>" with an empty kind."""
    for fn in functions.values():
        n = syscall_number(code, fn)
        if n is not None:
            fn.kind = "kernel"
            fn.name = SYSCALLS.get(n) or ("syscall_%s0x%02x" % ("neg_" if n < 0 else "", abs(n)))

    claims = collections.defaultdict(set)
    for start, refs in xrefs_by_func.items():
        for _, to, _ in refs:
            s = strings.get(to)
            m = NAME_IN_MESSAGE.match(s) if s else None
            if m:
                claims[m.group(1)].add(start)
    for name, fns in claims.items():
        if len(fns) == 1:
            fn = functions[next(iter(fns))]
            if not fn.kind:
                fn.name, fn.kind = name, "sdk"

    starts = sorted(functions)
    sdk_starts = [s for s in starts if functions[s].kind == "sdk"]
    for a, b in zip(sdk_starts, sdk_starts[1:]):
        if b - a <= SDK_SANDWICH:
            for s in starts[bisect.bisect_right(starts, a):bisect.bisect_left(starts, b)]:
                if not functions[s].kind:
                    functions[s].kind = "sdk?"

    changed = True
    while changed:
        changed = False
        for fn in functions.values():
            if fn.kind or not fn.callers:
                continue
            if all(functions[c].kind in ("sdk", "sdk?", "kernel") for c in fn.callers if c in functions):
                fn.kind = "sdk?"
                changed = True

    for start, name in labels.items():
        if start in functions:
            functions[start].name = name
            if not functions[start].kind:
                functions[start].kind = "label"
    for fn in functions.values():
        if fn.name is None:
            fn.name = "fn_%08x" % fn.start
    # Names must be unique (query.py looks functions up by name): later duplicates get _2, _3, ...
    seen = collections.Counter()
    for start in sorted(functions):
        fn = functions[start]
        seen[fn.name] += 1
        if seen[fn.name] > 1:
            fn.name = "%s_%d" % (fn.name, seen[fn.name])


# ---------------------------------------------------------------------------------------------------------------


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("target", help="game.iso or the executable")
    ap.add_argument("out", help="output directory (outside the repository)")
    ap.add_argument("--labels", action="append", default=[], help="address<TAB>name file; repeatable")
    ap.add_argument("--no-disasm", action="store_true", help="skip disasm.s")
    args = ap.parse_args()

    re_common.refuse_inside_repo(args.out)
    os.makedirs(args.out, exist_ok=True)
    t0 = time.time()

    def log(msg):
        print("[%5.1fs] %s" % (time.time() - t0, msg), file=sys.stderr)

    exe = re_common.load_executable(args.target)
    labels = {}
    for path in args.labels:
        labels.update(re_common.read_labels(path))
    log("%s: segment 0x%08x-0x%08x, entry 0x%08x, gp %s" % (
        exe.name, exe.base, exe.end, exe.entry, "0x%08x" % exe.gp if exe.gp else "?"))

    code = Code(exe)
    log("discovering functions")
    functions = discover(code, exe, log)
    starts_sorted = sorted(functions)

    covered = set()
    for fn in functions.values():
        covered |= fn.instrs

    def owner(addr):
        i = bisect.bisect_right(starts_sorted, addr) - 1
        if i >= 0:
            fn = functions[starts_sorted[i]]
            if addr in fn.instrs:
                return fn
        for fn in functions.values():  # rare: instruction lies below its function's start (blocks reordered)
            if addr in fn.instrs:
                return fn
        return None

    log("call graph")
    calls = []
    for fn in functions.values():
        for site, target in fn.calls:
            calls.append((fn.start, site, target, "call"))
        for site, target in fn.tails:
            calls.append((fn.start, site, target, "tail"))
    for caller, site, target, kind in calls:
        if target in functions:
            functions[target].callers.add(caller)

    log("data references")
    xrefs = []
    xrefs_by_func = collections.defaultdict(list)
    for fn in functions.values():
        for site, to, kind in track_references(code, exe, fn):
            if kind == "addr" and to in functions:
                kind = "fnptr"
            xrefs.append((site, fn.start, to, kind))
            xrefs_by_func[fn.start].append((site, to, kind))
    # Function pointers stored in data (tables of handlers, callbacks).
    for addr in range(exe.base, exe.end - 3, 4):
        if addr in covered:
            continue
        v = exe.word(addr)
        if v in functions:
            xrefs.append((addr, 0, v, "dataptr"))
    referenced = {to for _, _, to, _ in xrefs}

    log("strings")
    strings = find_strings(exe, covered, referenced)

    log("naming")
    name_functions(code, functions, strings, xrefs_by_func, labels)

    sdk_versions = sorted({s for s in strings.values() if re.fullmatch(r"PsII\w+\s*\d{4}", s)})
    comment_section = ""
    m = re.search(rb"MW MIPS C Compiler \(([^)]*)\)", exe.data)
    if m:
        comment_section = "Metrowerks CodeWarrior MIPS C " + m.group(1).decode()

    log("writing %s" % args.out)
    with open(os.path.join(args.out, "functions.tsv"), "w", encoding="utf-8") as f:
        f.write("start\tend\tsize\tinstrs\tname\tkind\tcallers\tcallees\tflags\n")
        for s in starts_sorted:
            fn = functions[s]
            callees = {t for _, t in fn.calls + fn.tails if t is not None}
            flags = ",".join(x for x, on in (("bad", fn.bad), ("switch", fn.jumptables),
                                              ("indirect", any(t is None for _, t in fn.calls))) if on)
            f.write("0x%08x\t0x%08x\t%d\t%d\t%s\t%s\t%d\t%d\t%s\n" % (
                s, fn.end, fn.end - s, len(fn.instrs), fn.name, fn.kind, len(fn.callers), len(callees), flags))

    with open(os.path.join(args.out, "calls.tsv"), "w", encoding="utf-8") as f:
        f.write("caller\tsite\tcallee\tkind\n")
        for caller, site, target, kind in sorted(calls, key=lambda c: c[1]):
            f.write("0x%08x\t0x%08x\t%s\t%s\n" % (caller, site, "0x%08x" % target if target is not None else "?",
                                                  kind))

    with open(os.path.join(args.out, "strings.tsv"), "w", encoding="utf-8") as f:
        f.write("addr\tlength\ttext\n")
        for a in sorted(strings):
            f.write("0x%08x\t%d\t%s\n" % (a, len(strings[a]), re_common.escape(strings[a])))

    with open(os.path.join(args.out, "xrefs.tsv"), "w", encoding="utf-8") as f:
        f.write("from\tfunction\tto\tkind\n")
        for site, func, to, kind in sorted(xrefs):
            f.write("0x%08x\t0x%08x\t0x%08x\t%s\n" % (site, func, to, kind))

    with open(os.path.join(args.out, "ghidra_symbols.txt"), "w", encoding="utf-8") as f:
        for s in starts_sorted:
            f.write("%s 0x%08x f\n" % (functions[s].name, s))

    if not args.no_disasm:
        log("disassembly")
        names = {s: functions[s].name for s in functions}
        refs_at = collections.defaultdict(list)
        for site, _, to, kind in xrefs:
            refs_at[site].append((to, kind))
        with open(os.path.join(args.out, "disasm.s"), "w", encoding="utf-8") as f:
            for s in starts_sorted:
                fn = functions[s]
                targets = set()
                for pc in fn.instrs:
                    ins = code.at(pc)
                    if ins.isBranch():
                        targets.add(ins.getBranchVramGeneric())
                for _, _, tlist in fn.jumptables:
                    targets.update(tlist)
                f.write("\n# ---- %s  0x%08x  [%s] callers=%d\n%s:\n" % (
                    fn.name, s, fn.kind or "?", len(fn.callers), fn.name))
                prev = None
                for pc in sorted(fn.instrs):
                    if prev is not None and pc != prev + 4:
                        f.write("    # ... gap ...\n")
                    prev = pc
                    if pc in targets and pc != s:
                        f.write(".L%08x:\n" % pc)
                    ins = code.at(pc)
                    text = ins.disassemble()
                    notes = []
                    if ins.isJumpWithAddress():
                        t = ins.getInstrIndexAsVram()
                        notes.append(names.get(t, "0x%08x" % t))
                    for to, kind in refs_at.get(pc, ()):
                        if to in strings:
                            notes.append('"%s"' % re_common.escape(strings[to][:60]))
                        elif to in names:
                            notes.append("&" + names[to])
                        else:
                            notes.append("%s 0x%08x" % (kind, to))
                    f.write("  %08x  %-44s%s\n" % (pc, text, ("  # " + "; ".join(notes)) if notes else ""))

    kinds = collections.Counter(fn.kind or "unknown" for fn in functions.values())
    code_bytes = 4 * len(covered)
    with open(os.path.join(args.out, "summary.txt"), "w", encoding="utf-8") as f:
        f.write("executable     %s  sha1 %s\n" % (exe.name, exe.sha1))
        f.write("compiler       %s\n" % (comment_section or "?"))
        f.write("segment        0x%08x-0x%08x (bss to 0x%08x)  entry 0x%08x  gp %s\n" % (
            exe.base, exe.end, exe.mem_end, exe.entry, "0x%08x" % exe.gp if exe.gp else "?"))
        f.write("functions      %d  (%s)\n" % (len(functions), ", ".join("%s %d" % kv for kv in kinds.most_common())))
        f.write("code           %d bytes in functions (%.1f%% of the segment)\n" % (
            code_bytes, 100.0 * code_bytes / (exe.end - exe.base)))
        f.write("calls          %d direct/tail, %d indirect sites\n" % (
            sum(1 for c in calls if c[2] is not None), sum(1 for c in calls if c[2] is None)))
        f.write("switch tables  %d\n" % sum(len(fn.jumptables) for fn in functions.values()))
        f.write("strings        %d\n" % len(strings))
        f.write("xrefs          %d\n" % len(xrefs))
        f.write("bad functions  %d (ran into invalid instructions)\n" % sum(1 for fn in functions.values() if fn.bad))
        f.write("SDK libraries  %s\n" % ", ".join(sdk_versions))
    log("done")
    with open(os.path.join(args.out, "summary.txt"), encoding="utf-8") as f:
        sys.stdout.write(f.read())


if __name__ == "__main__":
    main()
