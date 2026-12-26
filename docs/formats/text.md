# Text banks

Changelog
- 2026-12-23: §3: the codes for thousands and for titles, how decimals are rounded, and the player's name as an argument.
- 2026-12-23: §1: 19,076 is the bank of a race.
- 2026-12-02: first version, from the data and the game's text loader (0x208AB0) and its two load callbacks
  (0x208900, 0x2089D0), and the string getter (0x208C20).

Implementation: `src/formats/text.cpp`. Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.

## 1. Files [C]

| Entry | Strings | Holds |
|---|---|---|
| 19,074 | 709 | short names: car makers and models, parts |
| 19,075 | 9,589 | everything else: menus, help lines, mail, BBS, rival lines |
| 19,076 | 1,005 | the race's bank, loaded there in place of 19,075 (0x200A80). It starts like it (the same strings up to about id 943); ids after that mean other strings |

Each file is a list of 16-bit words: glyph numbers (font.md §2) and control codes, strings separated by 0xFFFF.

## 2. String ids [C]

The game addresses strings by one number:
- id < 709: string *id* of 19,074 (the text before the first separator is string 0),
- id ≥ 709: string *id* − 709 of 19,075.

The loader builds a table of 10,298 offsets for this: exactly 709 + 9,589, the two files' string counts (disc test
`main_menu_strings_by_id`). Every glyph in both banks (491,016) has a cell in font slot 2 (disc test
`font_slots_load`). Examples: 2,589 is "CONQUEST MODE" (19,075 string 1,880),
2,595 "CONTINUE".

## 3. Control codes [C for the layout code, I for meanings]

| Code | Meaning |
|---|---|
| 0xFFFF | end of string |
| 0xFFFE | new line |
| 0xFFFD *n* | switch to palette *n*: in a drawn string the next word is *n*; in a format string *n* is the next argument (§3.1) [C] |
| 0xFFFC *n* | takes an argument word; meaning open [?] |
| 0xFFFB | insert a string argument [C]; −1 a blank one, −2 the player's name [C] |
| 0xFFFA − *k*, *k* = 0…9 | insert a number argument, padded with spaces to *k* digits (*k* = 0: as is) [C for the codes, I for the padding: "/ 8400" from 0xFFF5] |
| 0xFFE6 − *k*, *k* = 0…9 | insert a number argument, padded with zeros to *k* digits (0xFFE3 the "000" groups of a price, 0xFFE5 one decimal) [C for the codes, I for the padding] |
| 0xFFF0 − *k*, *k* = 0…9 | insert a fractional number (a double) with *k* decimals (0xFFED: three, GEAR RATIO's 2957): the whole part, then the rest · 10^*k* + 0.5, cut; a full rest is carried [C: run on 20,000 values, and one decimal on 33,929 shares of a hundred] |
| 0xFFD6 | insert a number argument and three zeros after it, but only "0" for 0: an amount kept in thousands [C] |
| 0xFFD5 | insert a player's two titles, strings 1616 and 1672 + the argument's halves [C]; ours takes one ready string, the two with 816 between |
| 0xFFDC − *k*, *k* = 0…5 | rewritten to 0xFFFD *k* before drawing (palette *k*) [C] |

### 3.1 Format strings (0x2072E0) [C]

The expansion walks the format and takes the next argument (8 bytes each) for every argument code, palette switches
included: 0xFFFD in a format is written out as 0xFFFD and the argument. So the units of the spec strings (757
"{number}{FFFD}kg" …) and the "CP"/"cp" sign of a price (800–804, glyph 0x21) are drawn in a palette the caller
gives — navy (4) on the screenshots. Prices: 800 "0", 802 one group, 803 two, 804 three, each group of three digits
after the first zero-padded (0xFFE3) and a final ",000" (the amount is in thousands); used with palettes 0 / 4 in the
money header (0x229300) and the dealer's price, 3 / 4 in the car list (0x222A40). Ours: `format_text` and `cp_text`.
