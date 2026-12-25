# Analysis tools (`tools/re/`)

Python scripts that study the executable on the player's own disc. Their output always goes **outside** the
repository: `analyze.py` refuses an output directory inside it. Nothing these tools print or write may be
committed (CLAUDE.md §1).

## Setup

The tools need `rabbitizer`, an R5900-aware MIPS instruction decoder. `python3 -I` ignores packages installed with
`pip --user`, so use a virtual environment outside the repository:

```bash
python3 -m venv ~/txrd2r-re && ~/txrd2r-re/bin/pip install rabbitizer
alias re-py="~/txrd2r-re/bin/python -I"
re-py tools/re/test_re.py                      # self-test on a synthetic executable, no game data
```

## Running

```bash
re-py tools/re/analyze.py game.iso ../analysis/re --labels tools/re/labels_us.tsv
re-py tools/re/query.py ../analysis/re str 'BUILD'
re-py tools/re/query.py ../analysis/re func archive_open
re-py tools/re/query.py ../analysis/re xref 0x3fb070
re-py tools/re/query.py ../analysis/re tree archive_open 2
```

A full run takes about 10 seconds. Outputs: `summary.txt`, `functions.tsv`, `calls.tsv`, `strings.tsv`,
`xrefs.tsv`, `disasm.s`, and `ghidra_symbols.txt` (load it with Ghidra's `ImportSymbolsScript.py`).

## Labels

`tools/re/labels_us.tsv` is where function names build up. Add `address<TAB>name  # [C|I] where documented`
whenever a function's role is understood, and pass the file on every run. It holds addresses and our own names
only. Those are facts and citations, so they are allowed in the repository.

## How `analyze.py` works

1. **Load.** Takes the boot executable from the ISO (via `SYSTEM.CNF`) or a file. Finds its executable
   `PT_LOAD` segment and reads `$gp` from `.reginfo`.
2. **Find functions.** Recursive descent from the entry point. Each function follows branches, delay slots and
   switch tables, and stops at `jr $ra`, at tail calls, or when it would run into another known function.
   - New starts come from `jal` targets, tail-call targets, and "pointer seeds": any word in the segment that
     points at an uncovered `addiu $sp,$sp,-N` prologue. So do "gap seeds": a prologue right after the end of a
     known function.
   - This repeats until nothing new turns up. A final pass re-explores everything with the complete set of starts.
3. **Find switch tables.** The instructions before a `jr $reg` are replayed with a small constant tracker
   (`lui`/`addiu` → `addu` with the index → `lw`) to recover the table address. The entry count comes from the
   `sltiu` bounds check.
4. **Track references.** Each function is replayed in address order, tracking constant registers (`lui`, `addiu`,
   `ori`, `$gp`). A load or store with a known base becomes a read or write reference; a formed address becomes
   an `addr` or `fnptr` reference. Words in data that equal a function start become `dataptr` references.
5. **Find strings.** Looks at NUL-terminated runs outside code. It accepts ASCII, or Shift-JIS made only of kana,
   kanji, full-width forms and ASCII (at least 6 bytes, so binary data doesn't pass as Japanese).
6. **Name functions**, strongest evidence first:
   1. user labels;
   2. kernel syscall wrappers, by call number (`kernel`);
   3. SDK functions named by their own messages, e.g. a function that prints `"sceGsSyncPath: ..."` (`sdk`);
   4. unknown functions sandwiched within 0x2000 bytes between two SDK functions (`sdk?`);
   5. functions only called from SDK or kernel code (`sdk?`).

## What we know about the executable (NTSC-U)

- Compiler: Metrowerks CodeWarrior MIPS C 2.4.1.01 (from `.comment`). It is C, so there's no C++ RTTI or vtables
  to recover.
- Sony SDK 3.0.x libraries: libgraph, libdma, libipu, libkernl, libcdvd (3000); libmc, libdbc, libpad2 (3020).
  Plus Logitech's liblgdev 1.11.036 for the wheel.
- Code runs from 0x100008 to about 0x389260, data from 0x389260 to 0x3E0C00, then a little more code up to about
  0x3E1944.
- First run: 5,222 functions; 85% of the segment is covered by functions; 459 switch tables; about 43k direct
  calls and about 1k indirect call sites.

## Known gaps

- Leaf functions without a stack frame that are only reached through pointers built at run time are missed.
- Register tracking doesn't merge values across control flow, so a few references are missed or misattributed.
- One function (0x109B88) runs into invalid instructions. It is probably hand-written assembly or data mixed into
  code. Not investigated.
- SDK labelling covers only functions that name themselves in messages, plus their close neighbours. Matching
  library functions by their code (signatures) would label far more. That's for later.
