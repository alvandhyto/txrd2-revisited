# Method

How this project learns what the original game does without copying it. CLAUDE.md is the authority. This is the
short working version.

## Rules

1. Nothing from the original program and no game data goes in the repository: no disassembly, no instruction
   words, no extracted files, no hex dumps. Tests that need real data read the player's disc at run time
   (`TXRD2R_DISC`) and skip without it.
2. Facts are fine: layouts, constants, algorithms described in prose, observed behaviour, and the original's
   addresses as citations.
3. Always two steps: study the original, write down *what it does* in `docs/`, then implement from the doc.
4. Analysis output goes **outside** the repository. Our convention is `../analysis/`, next to `txrd2r/`.
5. `python3 -I tools/check_program_code.py . <disc>` must print nothing before every commit.

## Evidence tags

Every claim in `docs/formats` and `docs/specs` carries a tag:
- **[C] confirmed**: checked against the disc or the executable, ideally by a test that would fail if it were
  wrong
- **[I] inferred**: fits everything seen so far, but not proven
- **[?] open**: unknown; written down so it isn't forgotten

## Worked example: the UCL method byte

Every BUILD.DAT container says method `0x2B` (8-bit bit buffer), but decoding it that way fails immediately. A
32-bit little-endian bit buffer decodes every entry exactly. We recorded the observation as [C], implemented what
the data actually contains, and left an open question ([?]) about the game's own decoder. That's the pattern:
the disc decides, and docs keep track of what is proven.

## Addresses

Addresses quoted in docs are NTSC-U (`SLUS_213.94`) virtual addresses. A file offset in the executable maps to
a virtual address as `0x00100000 + (offset − 0x80)`.
