"""Shared helpers for the analysis tools in tools/re/ (run them with `python3 -I`).

Everything here reads the player's own disc or executable at run time and writes nothing into the repository.
"""

import hashlib
import os
import re
import struct

SECTOR = 2048


# ---------------------------------------------------------------------------------------------------------------
# Loading the executable


class Executable:
    """The boot executable: raw bytes plus where its code/data segment sits in memory."""

    def __init__(self, data, name):
        if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
            raise SystemExit("not a little-endian ELF32 file")
        self.data = data
        self.name = name
        self.sha1 = hashlib.sha1(data).hexdigest()
        self.entry, phoff, shoff = struct.unpack_from("<III", data, 24)
        phentsize, phnum, shentsize, shnum, shstrndx = struct.unpack_from("<HHHHH", data, 42)

        self.segments = []
        for i in range(phnum):
            p_type, off, vaddr, _, filesz, memsz, flags, _ = struct.unpack_from("<8I", data, phoff + i * phentsize)
            self.segments.append((p_type, off, vaddr, filesz, memsz, flags))
        loads = [s for s in self.segments if s[0] == 1 and s[5] & 1 and s[3]]
        if not loads:
            raise SystemExit("no executable PT_LOAD segment")
        _, self.seg_offset, self.base, self.seg_size, self.mem_size, _ = loads[0]
        self.end = self.base + self.seg_size  # end of initialised bytes
        self.mem_end = self.base + self.mem_size  # end including BSS

        # $gp from .reginfo (MIPS ELF): the compiler addresses small data relative to it.
        self.gp = None
        if shnum and shoff:
            secs = [struct.unpack_from("<10I", data, shoff + i * shentsize) for i in range(shnum)]
            strtab = secs[shstrndx]
            for s in secs:
                name = data[strtab[4] + s[0]:].split(b"\0", 1)[0]
                if name == b".reginfo" and s[5] >= 24:
                    self.gp = struct.unpack_from("<I", data, s[4] + 20)[0] or None

    def contains(self, addr):
        return self.base <= addr < self.end

    def in_memory(self, addr):
        return self.base <= addr < self.mem_end

    def offset(self, addr):
        return self.seg_offset + (addr - self.base)

    def word(self, addr):
        return struct.unpack_from("<I", self.data, self.offset(addr))[0]

    def bytes_at(self, addr, n):
        o = self.offset(addr)
        return self.data[o:o + max(0, min(n, self.end - addr))]

    def cstring(self, addr, limit=512):
        raw = self.bytes_at(addr, limit)
        return raw.split(b"\0", 1)[0]


def _iso_find(f, path):
    f.seek(16 * SECTOR)
    pvd = f.read(SECTOR)
    if pvd[1:6] != b"CD001":
        return None
    lba, size = struct.unpack_from("<I", pvd, 158)[0], struct.unpack_from("<I", pvd, 166)[0]
    for part in re.split(r"[\\/]+", path.strip("\\/")):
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
            if name.upper() == part.split(";")[0].upper():
                found = (struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0])
                break
            pos += n
        if not found:
            return None
        lba, size = found
    f.seek(lba * SECTOR)
    return f.read(size)


def load_executable(path):
    """Accepts the disc image (.iso) or an executable file extracted from it."""
    with open(path, "rb") as f:
        f.seek(16 * SECTOR + 1)
        if f.read(5) == b"CD001":
            cnf = _iso_find(f, "SYSTEM.CNF")
            if cnf is None:
                raise SystemExit("SYSTEM.CNF not found on the disc")
            m = re.search(rb"BOOT2\s*=\s*cdrom0:\\?([^;\r\n]+)", cnf)
            if not m:
                raise SystemExit("no BOOT2 line in SYSTEM.CNF")
            name = m.group(1).decode("latin-1").strip("\\")
            data = _iso_find(f, name)
            if data is None:
                raise SystemExit("boot executable not found: " + name)
            return Executable(data, name)
        f.seek(0)
        return Executable(f.read(), os.path.basename(path))


# ---------------------------------------------------------------------------------------------------------------
# Labels and analysis output


def parse_addr(text):
    return int(text, 16) if text.lower().startswith("0x") or re.fullmatch(r"[0-9a-fA-F]{8}", text) else int(text, 0)


def read_labels(path):
    """User label file: one `address<TAB>name` per line; `#` starts a comment."""
    labels = {}
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            parts = line.split(None, 1)
            if len(parts) != 2:
                raise SystemExit("%s:%d: expected 'address<TAB>name'" % (path, n))
            labels[parse_addr(parts[0])] = parts[1].strip()
    return labels


def repo_root():
    return os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def refuse_inside_repo(path):
    """Analysis output must stay outside the repository (CLAUDE.md section 1, rule 5)."""
    out = os.path.realpath(path)
    root = os.path.realpath(repo_root())
    if out == root or out.startswith(root + os.sep):
        raise SystemExit("refusing to write analysis output inside the repository: " + out)


def read_tsv(path):
    with open(path, encoding="utf-8") as f:
        header = f.readline().rstrip("\n").split("\t")
        for line in f:
            yield dict(zip(header, line.rstrip("\n").split("\t")))


def escape(s):
    return s.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")
