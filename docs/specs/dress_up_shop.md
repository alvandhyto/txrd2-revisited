# Spec: DRESS UP SHOP (front-end pages 8, 7 and 6)

Changelog
- 2026-12-26: first version, from the code; the screens seen in the port, not yet beside captures of the original.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). All three pages work on the current
car's record (216 bytes, frontend.md §11); its paint is in car_model.md §8 and its stickers in §10 there. Pages 7 and 6 go
back to page 8, page 8 to SHOP (39). Text numbers are the front end's bank, animations the archive's numbers.

## 1. The shop's menu [C]

Page 8 (object 0x265830, states below) shows a bar with three pictures side by side: CUTTING SHEET TUNE, STICKER TUNE (page 7) and
BODY COLOR CHANGE (page 6). Left and right go round. The cursor starts on the one the player comes back from; from page 6 its menu is open again.

- Car 186 is refused CUTTING SHEET TUNE.
- STICKER TUNE without a sponsor's contract tells so (3,175) and stays.
- BODY COLOR CHANGE opens a list: DEALER COLOR, MAZIORA COLOR, OPTIONAL COLOR (3,205 on, helps 3,208 on), 150,000 CP each. The row goes to page 6.
- CUTTING SHEET TUNE opens STAMP ON, SET STAMP ON, INSPECT SHEET, INSPECT BODY.
- SHOP itself doesn't offer the shop for a car with record byte +0xC4 = 2 or 3 (frontend.md §11).

## 2. States of page 8 [C]

| State | What | Goes to |
|---|---|---|
| 0 | the shop | 1, 3, 4, pages 6 and 7 |
| 1 / 3 / 4 | the decal menu / the colour menu / no contract | |
| 5 / 6 / 7 / 8 | STAMP ON / SET STAMP ON / INSPECT SHEET / INSPECT BODY | 1 |
| 9 | the colour of a decal (§7) | 5 |
| 11 / 20 | STAMP MENU from 5 / from 6 | 14–17 / 24, 25 |
| 12 / 22 | "Choose an application method": NORMAL, LUSTER | 13 / 23 |
| 13 / 23 | the car, wearing it | 18 / 26 |
| 14–17, 24, 25 | STRIP, STRIP ALL, INITIALIZE, INITIALIZE ALL: sure? (24 and 25 the two for all) | 11 / 20 |
| 18 / 26 | keep it? | YES 1, NO 5 / 6 |
| 19 / 27 | cancel? | YES 1, NO 5 / 6 |
| 21 | OVERWRITE or REATTACH | 6 |

States 2 and 10 are never entered. Every question starts on NO, and Back only moves the cursor to NO; in 12 and 22 Back returns to the list.

Screens (archive entries): 19,560 bar, 19,658 decal menu, 19,304 colour menu, 19,305–19,307 the desk with its titles and list, 19,308 the title
SET STAMP, 19,309 / 19,310 the two sheets of the bonnet / body, 19,315 / 19,316 the one sheet of INSPECT SHEET, 19,311 the keys, 19,312 STAMP MENU,
19,313 the sliders, 19,314 OVERWRITE, 19,317 the hints over the car. Backgrounds 19,656 (page 8) and 19,657 (6 and 7).
The desk has no header and no help line, but for STAMP MENU and INSPECT SHEET. The car is in studio row 3 (car_model.md §9f).
The hints of 19,317 have layer 10 and its backdrop 15, so the car stands between them.

## 3. The decals [C]

A car has two sides, bonnet and body, with five layers each, the last on top. There are 385 designs for the bonnet
and 415 for the body. The first design of each category (0x3DA8C0), and the end:

| | 0 STRIPE | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 ART | 11 MAKER-1 | 12 MAKER-2 | end |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| bonnet | 0 | 14 | 46 | 94 | 126 | 137 | 154 | 166 | 174 | 179 | 181 | 305 | 367 | 385 |
| body | 0 | 14 | 46 | 94 | 142 | 153 | 173 | 187 | 195 | 201 | 203 | 335 | 397 | 415 |

Names of the categories: 3,090 + number.

- The makers' categories 11 and 12 are for layer 5 only; on another layer the list falls back to category 0.
- MAKER-1 shows the designs of the car's own maker (starts by maker number at 0x3DA900); INSPECT SHEET shows all of them.
- ART's designs 17 to 61 have to be won: each belongs to a driver (0x3DAD10) and is there once the player has won a race from them
  (race_rewards.md §3). These numbers are the body's; the bonnet lacks eight of the designs, so its numbers are moved up by 6 from 11 on, by one more from
  27 and by one more from 58 (0x2645E0).
- The colour can be changed in categories 0 to 9 and from ART's 11th place on (0x264790).
- The sets: 0x3DA990 for the bonnet, 0x3DAB30 for the body, five s16 designs each, −1 = nothing on that layer.
- In the record: car_model.md §10 "Stickers". A design whose colour can be changed gets its own colour (§7) written with it.

## 4. CUTTING SHEET TUNE

**The desk [C].** Left and right change the layer (round), up and down the design (round, NO SHEET after the last), L1 and R1 the category, L2 and R2 bonnet or
body. Each layer remembers its category and each side its layer. The list shows ten rows and scrolls when the cursor is on
its first or last. A mark "E" stands at what the layer wears now, in INSPECT SHEET at what is on the car. Left sheet: the design
under the cursor. Right sheet: the whole side as it is being made. COLOR CHANGE has ○ or × for whether the design's colour can be changed (pictures, not keys).

- OK puts the design on the layer; if its colour can be changed, the sliders come first.
- For a set on an empty side OK puts it on; else OVERWRITE leaves the layers the set doesn't use, REATTACH empties them. Both are shown at once.
- STAMP MENU (Select): STRIP is refused on an empty layer, STRIP ALL on an empty side. INITIALIZE brings back what the car
  had when the desk was opened. For the sets there are only the two for all.
- Start ends the work. With no decal left the question of the method is skipped, and the question afterwards is 3,193.
- LUSTER (0x264640) can't be chosen with a design of MAKER-1. It sets the flag bits of all ten layers; what it does: car_model.md §10.
  The cursor starts on LUSTER when the bonnet's first bit is set.
- The record is written when the method is chosen, before the car is shown. NO at "Proceed?" goes back to the desk; YES at "Cancel?" there writes the original back. No price.
- On the car: the left stick or the d-pad turns the view by 1.2° a frame, up to 22.5° from above (car_model.md §12).

The sheets are drawn at: bonnet 192×192 at (224, 120) and (424, 120); body 384×96 at (232, 120) and (232, 232), the lower half of the
512×256 picture; INSPECT SHEET at (320, 120) and (232, 168) (0x25CC10).

## 5. STICKER TUNE: page 7 [C]

Sixteen places, one logo each, only of sponsors with a contract and each logo once per car. Screens 19,557 places, 19,558 logos, 19,559 pay.

| Place 1–16 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| byte of the record, +0x6C + | 1 | 0 | 2 | 9 | 10 | 3 | 4 | 5 | 14 | 15 | 13 | 11 | 12 | 6 | 7 | 8 |
| picture of 19,557, 10 + | 0 | 1 | 2 | 6 | 7 | 8 | 9 | 10 | 3 | 4 | 5 | 11 | 12 | 13 | 14 | 15 |

The camera shows the front for places 1–3, the left side for 4–8, the rear for 9–11 and the right side for 12–16.
States: 0 the place (left and right go round; R1 asks to take the logo off, 3,204), 1 the logo (three or more go round, two don't), 2 "already on this car" (3,203),
3 the question. ALL is the pay of all sixteen (sponsors.md) with the logo under the cursor, POINT that of the place alone. No price.

## 6. BODY COLOR CHANGE: page 6 [C]

One of three modes, by the row it was opened with. States 0, 1, 2 the modes, 3 the same colour as now (3,212), 4 the question (3,213, YES first), 5 no funds (1,011).
Dealer: left and right over the car's dealer colours (swatches as in the car dealer's). MAZIORA: only OK. Optional: §7's sliders, starting at the colour the car has.
A MAZIORA car takes any other colour. YES pays 150,000 CP, writes the record's first eight bytes (car_model.md §8 "The record's colour") and returns.

## 7. The sliders [C]

Hue 0–359 (goes round), Shade and Brightness 0–255 (stop at the ends), one step per press or repeat (input.md §2), and a row DEFAULT. A thumb
is at value × 248 / 360 or / 256 pixels. Shade's bar runs from saturation 0 to 255 at the hue and value, Brightness' from value 0 to 255.
DEFAULT is the car's colour of now on page 6 and the design's own colour here.

**A design's own colour [I]**: the original gets it from the car viewer (request 5), which wasn't traced. Ours takes the colour that the recolouring of
car_model.md §10 leaves unchanged.

## 8. Ours, and open

- Not seen beside the original: no capture or dump of any of the three pages. [?]
- The music is the front end's own, day or night, as on every page without an entry of its own (menu_music.cpp). [C]
