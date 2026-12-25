#!/usr/bin/env python3
"""Query the output of analyze.py.

    python3 -I tools/re/query.py <analysis-dir> func    <addr|name>        function info and its disassembly
    python3 -I tools/re/query.py <analysis-dir> xref    <addr|name>        everything that references an address
    python3 -I tools/re/query.py <analysis-dir> str     <regex>            strings matching, with referencing functions
    python3 -I tools/re/query.py <analysis-dir> callers <addr|name>        direct callers
    python3 -I tools/re/query.py <analysis-dir> callees <addr|name>        direct callees
    python3 -I tools/re/query.py <analysis-dir> tree    <addr|name> [depth] call tree below a function (default depth 3)
    python3 -I tools/re/query.py <analysis-dir> find    <regex>            functions whose name matches

Addresses may be written 0x3d6698 or 3d6698. The output is for reading; keep it outside the repository.
"""

import bisect
import collections
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import re_common  # noqa: E402


class Analysis:
    def __init__(self, path):
        self.path = path
        self.functions = {}
        for r in re_common.read_tsv(os.path.join(path, "functions.tsv")):
            r["start_i"] = int(r["start"], 16)
            r["end_i"] = int(r["end"], 16)
            self.functions[r["start_i"]] = r
        self.starts = sorted(self.functions)
        self.by_name = {r["name"]: s for s, r in self.functions.items()}

        self.calls = list(re_common.read_tsv(os.path.join(path, "calls.tsv")))
        self.callers = collections.defaultdict(set)
        self.callees = collections.defaultdict(set)
        for c in self.calls:
            if c["callee"] != "?":
                caller, callee = int(c["caller"], 16), int(c["callee"], 16)
                self.callers[callee].add(caller)
                self.callees[caller].add(callee)

        self.xrefs = collections.defaultdict(list)
        for x in re_common.read_tsv(os.path.join(path, "xrefs.tsv")):
            self.xrefs[int(x["to"], 16)].append(x)
        self.strings = {int(r["addr"], 16): r["text"] for r in re_common.read_tsv(os.path.join(path, "strings.tsv"))}

    def resolve(self, text):
        if text in self.by_name:
            return self.by_name[text]
        try:
            return re_common.parse_addr(text)
        except ValueError:
            raise SystemExit("unknown function or address: " + text)

    def function_at(self, addr):
        i = bisect.bisect_right(self.starts, addr) - 1
        if i >= 0:
            r = self.functions[self.starts[i]]
            if addr < r["end_i"]:
                return r
        return None

    def name(self, addr):
        r = self.functions.get(addr)
        return r["name"] if r else "0x%08x" % addr

    def describe(self, addr):
        r = self.function_at(addr)
        if r is None:
            return "0x%08x" % addr
        off = addr - r["start_i"]
        return r["name"] + ("+0x%x" % off if off else "")

    def disasm(self, start):
        name = self.functions[start]["name"]
        marker = "# ---- %s  0x%08x" % (name, start)
        out, inside = [], False
        with open(os.path.join(self.path, "disasm.s"), encoding="utf-8") as f:
            for line in f:
                if line.startswith("# ---- "):
                    if inside:
                        break
                    inside = line.startswith(marker)
                if inside:
                    out.append(line.rstrip("\n"))
        return out


def cmd_func(a, args):
    start = a.resolve(args[0])
    r = a.function_at(start)
    if r is None:
        raise SystemExit("no function at 0x%08x" % start)
    s = r["start_i"]
    print("%s  0x%08x-0x%08x  %s bytes  kind=%s  flags=%s" % (r["name"], s, r["end_i"], r["size"],
                                                              r["kind"] or "?", r["flags"] or "-"))
    print("callers: " + (", ".join(sorted(a.name(c) for c in a.callers[s])) or "-"))
    print("callees: " + (", ".join(sorted(a.name(c) for c in a.callees[s])) or "-"))
    strs = sorted({int(x["to"], 16) for xs in a.xrefs.values() for x in xs
                   if int(x["function"], 16) == s and int(x["to"], 16) in a.strings})
    for addr in strs:
        print('string:  0x%08x "%s"' % (addr, a.strings[addr][:100]))
    print()
    print("\n".join(a.disasm(s)))


def cmd_xref(a, args):
    target = a.resolve(args[0])
    for c in a.calls:
        if c["callee"] != "?" and int(c["callee"], 16) == target:
            print("%s  %-6s from %s" % (c["site"], c["kind"], a.describe(int(c["site"], 16))))
    for x in sorted(a.xrefs.get(target, []), key=lambda x: x["from"]):
        where = a.describe(int(x["from"], 16)) if x["kind"] != "dataptr" else "data"
        print("%s  %-6s from %s" % (x["from"], x["kind"], where))


def cmd_str(a, args):
    rx = re.compile(args[0])
    for addr in sorted(a.strings):
        if rx.search(a.strings[addr]):
            users = sorted({a.describe(int(x["from"], 16)) for x in a.xrefs.get(addr, [])})
            print('0x%08x "%s"  <- %s' % (addr, a.strings[addr][:100], ", ".join(users) or "-"))


def cmd_callers(a, args):
    for c in sorted(a.callers[a.resolve(args[0])]):
        print("0x%08x %s" % (c, a.name(c)))


def cmd_callees(a, args):
    for c in sorted(a.callees[a.resolve(args[0])]):
        print("0x%08x %s" % (c, a.name(c)))


def cmd_tree(a, args):
    root = a.resolve(args[0])
    depth = int(args[1]) if len(args) > 1 else 3
    seen = set()

    def walk(f, d, indent):
        mark = " (seen)" if f in seen else ""
        kind = a.functions.get(f, {}).get("kind", "")
        print("%s0x%08x %s%s%s" % (indent, f, a.name(f), " [%s]" % kind if kind else "", mark))
        if f in seen or d == 0:
            return
        seen.add(f)
        for c in sorted(a.callees[f]):
            walk(c, d - 1, indent + "  ")

    walk(root, depth, "")


def cmd_find(a, args):
    rx = re.compile(args[0])
    for s in a.starts:
        r = a.functions[s]
        if rx.search(r["name"]):
            print("0x%08x %s [%s]" % (s, r["name"], r["kind"] or "?"))


COMMANDS = {"func": cmd_func, "xref": cmd_xref, "str": cmd_str, "callers": cmd_callers, "callees": cmd_callees,
            "tree": cmd_tree, "find": cmd_find}


def main():
    if len(sys.argv) < 4 or sys.argv[2] not in COMMANDS:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    COMMANDS[sys.argv[2]](Analysis(sys.argv[1]), sys.argv[3:])
    return 0


if __name__ == "__main__":
    sys.exit(main())
