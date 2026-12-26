# Spec: the sponsors' contracts (page 43, TIE-UP SPONSOR)

Changelog
- 2026-12-26: §6, SPONSOR INFO (page 40): traced and implemented. No capture yet.
- 2026-12-24: first version. Seen beside no picture of the original yet: only positions and texts from the disc's own screens.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. All [C] unless tagged. Addresses are NTSC-U (`SLUS_213.94`). Code: `src/game/sponsor_page.cpp` (§2, §3),
`src/game/sponsors.*` (§1), `src/game/race_session.*` (§4), `src/game/parking_page.cpp` (§5). What a sponsor pays is race_rewards.md §4, their row formats/race_table.md §3.

The page is made at 0x20F984 (constructor 0x2FDCA0, methods 0x3E4430): loading 0x2FD690, keys 0x2FA0C0, OK 0x2F9920, Back 0x2F9760, a state is entered at 0x2FC6E0, its ways in and out
are 0x2FC200 and 0x2FBD70, drawing 0x2FD5C0.

## 1. In the save

| at | what |
|---|---|
| +0xCE4C, two words | a bit for each sponsor who is in the list: met in a parking area (parking.md §4), or invited, for the first 20 (progress.md) |
| +0xCE54, two words | a bit for each contract, 16 at most |
| +0xC20 | how many were ever signed |

Ending a contract (0x239AE0) clears its bit and takes the sponsor's sticker off all sixteen places of every car in the garage.

## 2. The states

| state | what | OK | Back |
|---|---|---|---|
| 0 | the list, left and right | 3 with a contract; else 2 when it isn't fine (+0xCD8) and the course is one of 11 to 18; else 5 | page 12 |
| 1 | nobody in the list: 3879 | page 12 | page 12 |
| 2 | 3894, not in this weather | back | back |
| 3 | the name and 3881, end the contract? Starts on NO | YES 4, NO back | moves to NO |
| 4 | the name and 3882; the contract is over as this opens | the list | – |
| 5 | the test's sheet: GO BATTLE, COURSE DATA (3886 +, help 3888 +), left and right; R1 opens 7 | 6, or page 4 | back, or page 9 when it came from there |
| 6 | "Enable shift assist?" (835), as in the parking areas, for the test's car | the race | back |
| 7 | the rules of the kind of race | back | back; R1 too |
| 8 | lost: the name and 3884 | the list | – |
| 9 | won, but there are 16 contracts: 3880, end one? Starts on YES | YES 11, NO 10 | moves to NO |
| 10 | the name and 3885, no contract then | the list | – |
| 11 | the contracts, to choose the one to end | 12 | back |
| 12 | the name and 3881. Starts on NO | YES 13, NO back | moves to NO |
| 13 | the name and 3882 | this one is ended now, the new one signed: 14 | nothing |
| 14 | won: the name and 3883, and the funds | the list | – |

All questions answer to up and down. "The list" forgets the way there.

Page 43 begins with 5 for the sponsor who stands at the place looked at when it comes from page 9; with 5 again, the cursor on COURSE DATA, from page 4; else with 0 or 1. After a race the list of things to tell (frontend.md §10.2) has an
entry of type 4 with a result and the sponsor: 0 leads to 14, 1 to 8, 2 to 9.

**The lists** go round their ends; the sponsors' list doesn't with fewer than three (sound 4). They slide as every list with a name does (0x221060, 0x220BF0): the first of two animations for a higher number, the second for a lower one, and round an end
the way of the key.

## 3. The screens

| entry | what | in, out (loop) |
|---|---|---|
| 19,453 | backdrop | 279 |
| 19,454 | the list's plate: names 2 and 3, contracts 4, funds 7, the sign 26 and 9 | 280, 281; slides 282, 283; arrows group 21 with 584 |
| 19,455 | the logos, four of them for the slide | 284, 285; slides 286, 287 |
| 19,456 | the sheet's backdrop | 288 at once (289) |
| 19,457 | its two icons | 290, 291; frame 583 on group 11 |
| 19,458 | course, way, kind of race, what is asked for | 292, 293 |
| 19,459 | a logo: item 0 for 14, 1 for 8, 2 for 10 | 294, 295 |
| 19,460 | SUCCESS | 296, 297 (298) |
| 19,461 | FAILURE | 299, 300 |
| 19,462 | the rules | 301, 302 |
| 19,463 | state 10 | 869, 870 |
| 19,464 | state 9 | 303, 304; frame on group 36 |

The windows of states 1 to 4, 6, 12 and 13 are the shared 19,588 and 19,589, the line about the car 19,585. The logo of 19,459 lies on the window: its items' layer is the nearer one.

The sheet shows the test's car turning in the dealers' studio. What is asked for: the points for kind 1, the sum of the row of points for kind 6 (0x3C86C0), a time for kinds 2, 5 and 7, nothing for the others. Kind 7 has the name 742, GYMKHANA, and
no way (881); else the way is 819 when the goal's gate is the lower one, 820 if not.
Help: 3890 with a contract and 3891 without, 3892 in state 11, blank (814) in the messages.

## 4. The test (0x2FD740; from the parking areas 0x272070, the same)

- Course, gates and kind of race are the row's of the sponsor's driver (397 + the short at +0x22 of the sponsor's row), weather and hour the day's. Bit 29 of the row's days is the way round.
- **The player drives the sponsor's car**, ready-made car 357 + the short at +0x20. The rival is there in kinds 0, 3 and 4 alone. The tyres go by the weather for both.
- Kind 7 is held on the lot with the posts, from gate 0 to 1.
- The race's terms (+0xEE4) are 3: a limit counts, walls hit don't (race_rules.md §2), the player's car and figures are left alone, and the menu after it is that of a race of the calendar, CONTINUE and REPLAY (race_results.md §5b).
- What it does to the save is race_rewards.md's (an invitation): the sponsor leaves the parking area either way, and with 16 contracts the win waits for state 9.

## 5. From the parking areas

A sponsor's driver there leads to page 43 while there are fewer than 16 contracts (parking.md §3, state 5). Back from the sheet the lot and the place are as they were. After the race page 9 tells the result itself, before all other news: states 22 and 24 there,
with the screens and texts of 14 and 8 over 19,650. Result 2 can't come up.

## 6. SPONSOR INFO (page 40)

The garage's page of contracts (`src/game/sponsor_info_page.cpp`). Constructor 0x2F6BD0, method table 0x3E4370 (state switch 0x2F5520, update 0x2F56B0, draw 0x2F6940, open 0x2F6620, opening 0x2F6490, close 0x2F6270); confirm 0x2F5320, back 0x2F5110.

| state | what | OK | Back |
|---|---|---|---|
| 0 | the contracts, left and right; help 3689 | 1 | page 10 |
| 1 | 3688, end the contract? | YES 2, NO 0 | moves to NO |
| 2 | 3687, and the sign changes; the contract ends as the state is left | 0; 3 when it was the last | the same |
| 3 | 3690, no contract | page 10 | page 10 |

- It begins with 0, or 3 without a contract. The answer to 1 is YES at first and then stays as it was.
- The list goes round with three or more. With two it stops at its ends (sound 4), with one the keys do nothing.
- Screens: 19,453 and 19,455 as in §3, and 19,552 (in 417, out 418, slides 282 and 283): names 2 and 3, 4 FUNDS (3877), 5 the funds, 6 the contracts of 16 (3878), 7 their label (3876), arrows 21, 25 the hint to cancel (state 0 only), 26 the sign, picture 0, or 1 once ended. After 1
  nothing comes in anew; after 2 the plate and the logos go and come.

## 7. Open

- The first word of a sponsor's row is 1 for the first 20 and 0 for the others. [?]
- REPLAY after the race, as everywhere.
