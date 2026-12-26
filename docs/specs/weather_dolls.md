# The weather dolls: MYSTERIOUS SHOP (page 16) and the garage's DOLL (page 5)

**Changelog**
- 2026-12-26: first version; both pages built (`src/game/weather_dolls.hpp`, `mysterious_shop_page.cpp`, `doll_page.cpp`).

Tags: [C] read in the program or seen on data of the disc, [I] inferred, [?] open. Everything here is [C] unless tagged. Not compared with
pictures of the original yet.

## 1. What a doll is

Four dolls, numbered as the weathers: 0 fine, 1 cloudy, 2 rainy, 3 stormy. The save holds the ones the player has (+0xCDC, a bit each, bits 0–3) and the
one that is up (+0xCE0, 4 for none). While one is up, every change between day and night brings its weather (progress.md §4); it isn't used up. The header shows its
badge (frontend.md §12.5). The names are strings 3703 + doll (CLEAR, CLOUDY, RAINY, STORMY; 3707 NO), put before 3708 DOLL by string 863.

## 2. MYSTERIOUS SHOP (page 16)

Constructor 0x27E050, method table 0x3E3DE0 (state change 0x27D1B0, update 0x27D290, draw 0x27DE60, open 0x27DBA0, opening 0x27DA80, close 0x27D8C0), confirm 0x27CFB0, back
0x27CE80. Reached from the hub at night only (frontend.md §27.1), and leads back there (page 13, with the timer). Screens 367 (19,554, the room) and 368 (19,555, the shelf), and the shared windows.

- **How many are offered**: the stage of the last long course that is open (career stages 1 to 5, race_rewards.md), four at most (0x23C690). The others' tiles and frames are hidden.
- **Prices** (0x3DB970), in thousands of CP: 10,000, 8,000, 5,500 and 3,000.
- **State 0, the shelf**: left and right go round among the offered ones (sound 3; with one only, nothing). Tiles of dolls the player has stand at opacity 0.3; the cursor may stand on them, and confirming plays sound 4. Else the state is 1, or 3
  if the money is less than the price. Help 3709 + doll. Text 14 the name, 17 the price (digits palette 0, CP palette 4).
- **State 1**, the YES/NO window: the name, a new line (string 1025) and 1012 "Purchase?". It starts on YES. Up and down change the answer; back sets it to NO and closes nothing. YES → state 2, NO → state 0.
- **State 2**, the message window: the name and 1013 "Purchased.". Confirm or back closes it. As it goes the price is paid, the doll's bit is set and the cursor is 0; then state 0 comes in anew.
- **State 3**: 1011 "Insufficient funds."; then state 0 as it was. Help is 814 (blank) in states 1 to 3.
- **Pictures**: the room's sprites 18 (before) and 19 (now) show picture 2, 1, 3, 4 for the dolls 0 to 3. Another doll plays 425 (slot 13), after which both are the new one.
- **Animations**: as the page opens, and after a purchase, 423 (room, slot 1) and 426 (shelf, slot 1), which hold the input; 424 (room, slot 2) loops. Nothing is played on leaving. The frames are group 20, with pulse 583.

## 3. DOLL (page 5)

Constructor 0x258A00, method table 0x3E3A20 (state change 0x257370, update 0x2574A0, draw 0x258820, open 0x2583D0, opening 0x2582E0, close 0x258140), confirm 0x257100, back 0x256EC0. From GARAGE, where it
is dimmed without a doll (frontend.md §14.1), and back there without the timer. Screens 286 (19,678, the garage's backdrop) and 318 (19,553, one of the 21 shared ones); the current car turns between them.

- **The row**: the player's dolls in order, then NO DOLL. Tiles 7–11 show picture 2 + doll, or 6; frames 17–21; places not used are hidden. The cursor starts at the one that is up. Left and right go round.
- **Texts**: 29 the name under the cursor, 30 the one that is up, 31 (palette 3) the one under the cursor. Help 3694 + doll, 3698 for none. "Equip" (group 28, items 0–4) marks the one that is up, never NO DOLL; it is hidden while the row comes in.
- **The band** (groups 39 before, 40 now; sprites 24, 25 and 26, 27) shows pictures 7 + 2 *n* and 8 + 2 *n*, *n* = 1, 0, 3, 4 for the dolls and 2 for none. Another one plays 421 (slot 13).
- **Confirm** opens the message (state 1, help 814):

  | Under the cursor | It is up already | It isn't |
  |---|---|---|
  | a doll | 3701 "is currently set" (DOLL) | 3699 "was placed" (the doll's name) |
  | NO DOLL | 3702 "is not set" (DOLL) | 3700 "was removed" (the name of the one that was up) |

  Confirm or back closes it, and as it goes the choice is written to the save. If that changed anything the row comes in anew.
- **Animations**: 419 (slot 0) in, 420 (slot 1) out as the page is left for the garage [I: ours goes on to the garage without waiting for it, like the garage's own pages].

## 4. Open

- [?] What the page's music is (front end's music by page, 0x20D430).
