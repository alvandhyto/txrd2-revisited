#!/usr/bin/env python3
"""Guard against committing the original program or game data (CLAUDE.md section 1).

Usage:  python3 -I tools/check_program_code.py <repo-dir> <game.iso>

Reads the boot executable from the player's disc, collects every pair of consecutive words (other than the fill
values 0 and 0xFFFFFFFF) from its executable segment, which also holds the game's data, then scans the
repository for them:
  * binary contents: any 8-byte window, at any alignment, equal to such a pair (either byte order)
  * text: two hex numbers in a row (0x1234abcd, 1234abcd or "12 34 ab cd ..." byte runs) that form such a pair
Also flags binary files (anything containing a NUL byte), which are not allowed in the repository unless listed
in tools/allowed_binaries.txt.

Prints one line per finding and exits 1 if there are any. Prints nothing and exits 0 when clean.
Nothing from the disc is written anywhere.
"""

import os
import re
import struct
import sys

SECTOR = 2048
SKIP_DIRS = {".git", "build", "build-make", "__pycache__"}
SKIP_FILES = {".DS_Store"}  # macOS Finder metadata, git-ignored, never committed


def iso_find(f, path):
    f.seek(16 * SECTOR)
    pvd = f.read(SECTOR)
    if pvd[1:6] != b"CD001":
        raise SystemExit("not an ISO9660 image")
    lba, size = struct.unpack_from("<I", pvd, 158)[0], struct.unpack_from("<I", pvd, 166)[0]
    for part in path.split("/"):
        f.seek(lba * SECTOR)
        data = f.read(size)
        pos, found = 0, None
        while pos < len(data):
            n = data[pos]
            if n == 0:
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            rec = data[pos:pos + n]
            name = rec[33:33 + rec[32]].decode("latin-1").split(";")[0]
            if name.upper() == part.upper():
                found = (struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0])
                break
            pos += n
        if not found:
            raise SystemExit("not found on disc: " + path)
        lba, size = found
    f.seek(lba * SECTOR)
    return f.read(size)


def code_pairs(iso_path):
    with open(iso_path, "rb") as f:
        cnf = iso_find(f, "SYSTEM.CNF").decode("latin-1")
        m = re.search(r"BOOT2\s*=\s*cdrom0:\\?([^;\r\n]+)", cnf)
        if not m:
            raise SystemExit("no BOOT2 in SYSTEM.CNF")
        exe = iso_find(f, m.group(1).strip("\\"))
    if exe[:4] != b"\x7fELF":
        raise SystemExit("boot executable is not ELF")
    phoff, = struct.unpack_from("<I", exe, 28)
    phentsize, phnum = struct.unpack_from("<HH", exe, 42)
    pairs = set()
    for i in range(phnum):
        p_type, p_offset, _, _, p_filesz, _, p_flags, _ = struct.unpack_from("<8I", exe, phoff + i * phentsize)
        if p_type != 1 or not (p_flags & 1):
            continue
        seg = exe[p_offset:p_offset + p_filesz]
        words = struct.unpack_from("<%dI" % (len(seg) // 4), seg)
        # The segment holds data as well as code. 0 and 0xFFFFFFFF are fill values, never meaningful code, and
        # pairs containing them only produce false positives on numbers like "0xFFFFFFFF" in prose.
        for a, b in zip(words, words[1:]):
            if a not in (0, 0xFFFFFFFF) and b not in (0, 0xFFFFFFFF):
                pairs.add((a, b))
    return pairs


HEX_WORD = re.compile(r"\b(?:0[xX])?([0-9a-fA-F]{8})\b")
HEX_BYTES = re.compile(r"(?:\b[0-9a-fA-F]{2}[ ,]){7,}[0-9a-fA-F]{2}\b")


def scan_binary(data, pairs):
    for off in range(0, max(0, len(data) - 7)):
        a, b = struct.unpack_from("<II", data, off)
        if (a, b) in pairs:
            return off
        a, b = struct.unpack_from(">II", data, off)
        if (a, b) in pairs:
            return off
    return None


def scan_text(text, pairs):
    hits = []
    words = [(m.start(), int(m.group(1), 16)) for m in HEX_WORD.finditer(text)]
    for (pos, a), (_, b) in zip(words, words[1:]):
        if (a, b) in pairs:
            hits.append(pos)
    for m in HEX_BYTES.finditer(text):
        raw = bytes(int(x, 16) for x in re.split(r"[ ,]", m.group(0)))
        if scan_binary(raw, pairs) is not None:
            hits.append(m.start())
    return hits


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[2], file=sys.stderr)
        return 2
    repo, iso = sys.argv[1], sys.argv[2]
    pairs = code_pairs(iso)
    if not pairs:
        raise SystemExit("no code found in the executable; refusing to report clean")

    allowed = set()
    allow_file = os.path.join(repo, "tools", "allowed_binaries.txt")
    if os.path.exists(allow_file):
        with open(allow_file) as f:
            allowed = {l.strip() for l in f if l.strip() and not l.startswith("#")}

    findings = 0
    for root, dirs, files in os.walk(repo):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS and not d.startswith("build-")]  # build-*/: git-ignored build trees
        files = [f for f in files if f not in SKIP_FILES]
        for name in files:
            path = os.path.join(root, name)
            rel = os.path.relpath(path, repo)
            with open(path, "rb") as f:
                data = f.read()
            if b"\0" in data:
                if rel not in allowed:
                    print("%s: binary file not in tools/allowed_binaries.txt" % rel)
                    findings += 1
                off = scan_binary(data, pairs)
                if off is not None:
                    print("%s: offset %d: matches original program code" % (rel, off))
                    findings += 1
                continue
            text = data.decode("utf-8", errors="replace")
            for pos in scan_text(text, pairs):
                print("%s:%d: hex data matches original program code" % (rel, line_of(text, pos)))
                findings += 1
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
