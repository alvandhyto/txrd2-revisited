# CONNECTION NET: the news, the BBS and MAIL (pages 3, 17, 18, 19)

**Changelog**
- 2026-12-26: §4, boxes whose lists are broken.
- 2026-12-26: the team's letters (team.md) and all kinds of values. A weekly letter's three parts are all in the writer's strings; we had taken one of three strings by part.
- 2026-12-26: START on a post opens RIVAL INFO.
- 2026-12-26: first version; everything built (`src/game/connection_net.hpp`, `connection_text.hpp`, `net_page.hpp`, `connection_page.cpp`, `news_page.cpp`, `boards_page.cpp`, `mail_page.cpp`).

Tags: [C] read in the program or seen on data of the disc, [I] inferred, [?] open. Everything here is [C] unless tagged. A real save of the original on
its 195th day, with 123 letters, was used to check the layouts. Not compared with pictures of the original yet. How things get there: progress.md §2.

## 1. News

Records of 16 bytes at +0x5844, 295 at most, their count at +0x6AB4. Bytes 0 to 5: second, minute, hour, day, month and year (from 2000) of the console's clock, plain
numbers; word +8 whether it was read; word +12 the piece's number. The port takes the computer's local time.

## 2. The boards

Twenty: 0 is everybody's (BE FREE), *n* the course *n* − 1's. The save has 8 bytes for each post from +0x6AE0: byte 0 is 0 not there, 1 new, 2 read, 3 answered; word +4 the
day it came. On the disc a post has 16 bytes: word 0 not 0 when it is the player's own; word +4 flags (8 a challenge, 16 a reply); short +8 the thread, +10 the depth in
it (0 begins one), +12 the driver who wrote it or −1.

| Board | From +0x6AE0 | Posts | Entry | | Board | From +0x6AE0 | Posts | Entry |
|---|---|---|---|---|---|---|---|---|
| 0 | 0 | 274 | 3105 | | 10 | 6072 | 56 | 3114 |
| 1 | 2192 | 51 | 3106 | | 11 | 6976 | 64 | 3116 |
| 2 | 2600 | 55 | 3107 | | 12 | 7488 | 29 | 3117 |
| 3 | 3040 | 59 | 3108 | | 13 | 7720 | 31 | 3118 |
| 4 | 3512 | 58 | 3109 | | 14 | 7968 | 29 | 3119 |
| 5 | 3976 | 62 | 3112 | | 15 | 8200 | 28 | 3120 |
| 6 | 4472 | 63 | 3110 | | 16 | 8424 | 17 | 3121 |
| 7 | 4976 | 70 | 3111 | | 17 | 8560 | 28 | 3122 |
| 8 | 5536 | 67 | 3113 | | 18 | 8976 | 21 | 3124 |
| 9 | 6520 | 57 | 3115 | | 19 | 8784 | 24 | 3123 |

**The list** (0x341370, 0x341A48) has the posts that came. Threads stay whole, in the order of the day their first post came, the latest first (days count to 999; the same
day: the lower number first); in a thread the depth goes up.

**Answering a challenge** (0x27E6A0): the post becomes 3, then the events are looked at, but only those all of whose conditions are of the kind "a post of this board
was answered" (0x238610). That is how the player's own reply and the driver come.

## 3. Letters

Two boxes of 8,140 bytes, IMPORTANT at +0x8EA8 and NORMAL after it. A box begins with **127** nodes of two shorts, the next node and the letter's place. At +508 the first free
node (−1 beside it), at +512 the list's first (−1 beside it), at +516 how many there are, from +520 the letters of 60 bytes:

| At | What |
|---|---|
| 0 | 0 new, 1 read, 2 challenge accepted |
| 1 | how many parts its text has, 3 at most |
| 2 | the flags it has on the disc |
| 4 | the day it came |
| 8 | which letter |
| 12 | the parts, 16 bytes each: the part's text and three values to fill in |

Entry 3125 describes the 127 letters in 12 bytes each: flags (8 a challenge, 0x40 for the box IMPORTANT), the driver who writes or −1 at +4, and the kinds of its three values from +8 (−1 none).
0–114 come by the events; 115–126 are written by the sponsors' team, the last three every week and out of three parts (team.md).

- **A letter comes** (0x340C90) on top of its box. A box holds 120: a full one first loses the last letter that was read, or its last if none was.
- **Values** (0x233100, 0x31B1A0): kind 0 the player's name; 29 a car (+0x568C); 44 a course (+0x566E); 47 and 48 battles won and lost (+0x24, +0x26). The weekly letters have
  more: 26 a car; 32, 35, 38, 41 courses; 33, 36, 39, 42 a driver by string 1728, 34, 37, 40, 43 by string 1087; 15, 16, 17 with decimals: a hundred times the second rank's races won, placed and unplaced over all of the **third** rank's, as the program has it; 27 and 28 the torque (kg·m) and power (PS) of the
  car in use, 30 and 31 those of the team's car; the others whole numbers.
- **Accepting a challenge** (0x233AD0): the letter becomes 2, then the events all of whose conditions are of the kinds 52–59 or 68. For letters 118–120 the team's
  state (+0x566D) goes from 4 to 5, or else to 7 (team.md §4).

## 4. The port's older saves

Before round 93 the port set the boxes up with 120 nodes and only noted which letters had come. Such a save, known by the missing −1s, gets new boxes with all the
letters it should have had. A save of the original that was played on in the port gets the challenges it missed, and no others, as the player may have deleted them. This happens once; the unused short at +518 of the first box remembers it.

**Broken boxes.** NEW GAME before round 93 over an imported save rewrote the first 120 nodes but not the original's ends at +508 to +517, and those have the −1s. The count
was the imported game's and the box full of empty letters; the first new letter led to the imported game's last one and that one back to it, so MAIL showed the two in turn. So a box
is checked whenever the hub opens: the used and the free nodes must be all 127, each once, and the count right. If not, both are laid out anew with the letters of this
game they still lead to (at least one part, no later day than today, noted unless weekly), over those that were noted but are missing, which get today's day.

## 5. Words

- News: 4394 + number; "No." 3749 with number + 1; the time 3750.
- Posts: subjects, writers and texts of BE FREE from 9641, 9367 and 9093, those of the courses' boards from the tables at 0x3DB980, 0x3DB9D0 and 0x3DBA20.
- Letters: subject 4013, sender 4140, text 4267 + letter. The weekly ones' parts: 10113, 10014 or 9915 + part (99 each) for letters 124, 125 and 126, their values' kinds in entries 3128, 3129 and 3130, three bytes a part.
- A driver is written by 3795: the writer's string, a stroke, string 1728 + driver. Letters from 115 on are by the drivers 447, 467 and 487 in turn. The player's own posts have the player's name.
- A day: 3755 + weekday with the day, 999 at most. New subjects are in palette 3.

## 6. The pages

All stand on 19,378: its slot 0 plays 131 when one comes from the garage, slots 2 and 3 repeat 132 and 133. Lists stop at their ends (sound 4; 3 when they move). An arrow
group blinks with 584, from the start again whenever the list moves. Texts, marks and arrows that depend on the state show only while nothing comes or goes.

### 6.1 Page 3, the menu

19,375 the icons (129 in, 130 out; the chosen one's background is group 14), 19,376 the name (51, 52), 19,377 the title (53, 54). INFORMATION, BBS, MAIL (3743 and help 3746 + item) lead to pages 18, 17, 19; the cursor stands on the one
that one comes back from. Items 0 to 2 are the NEW marks. The name's bar stays on the way to and from the BBS. Back is the garage.

### 6.2 Page 18, INFORMATION

19,390 (154, 155), title 19,379 (134, 135; picture 0), arrows 19,380. Four pieces show, the latest first; Up and Down move by one (157, 156), L2 and R2 by four at once. Confirm and Back both leave, and what was on
the screen until then counts as read.

### 6.3 Page 17, the BBS

| State | Screens | Pad |
|---|---|---|
| 0 which | 19,318 (49, 50), name 19,319, title 19,320 (53, 54) | BE FREE, LONG COURSE, SHORT COURSE (3751–3753), round its ends; the last is dimmed and passed over until a short course is open |
| 1 course | 19,321 (55, 56; slides 57, 58), title 19,322 (59, 60; picture 0 long, 1 short), map 19,323 (61, 62; the dot repeats 63) | the open courses, seven rows |
| 2 threads | 19,324 (64, 65; slides 66, 67), arrows 19,381, title 19,379 (picture 1) | six rows; R2 and L2 run to the next and the last thread's beginning, a row at a time |
| 3 a post | 19,325 (68, 69) | R1, L1 in the thread; R2, L2 the threads; Confirm on a challenge asks; START is RIVAL INFO |
| 4 the question 3765 | the YES/NO window | YES first; Back goes to NO first |

A post is read when it is left. After YES the next post, the player's reply, shows. A reply stands 8 pixels to the right with a line to its thread (items 44 on). The icons' property 23 is 1 for a challenge not answered yet. The
original also takes the page's title away after YES [I: a slip]; the port leaves it. START works on a post a driver wrote, and coming back from RIVAL INFO (rival_info.md) the page opens on that post (0x282B64).

### 6.4 Page 19, MAIL

The list 19,399 (177, 178; slides 179, 180; arrows 19,382), a letter 19,401 (184, 185; arrows 19,383 when it has more than seven lines), the DELETE menu 19,400 (182, 183), title 19,379 (picture 2, hidden in NORMAL, where R1's sign stands instead).

- The box is chosen with Left and Right, Confirm goes into its list, a letter opens (sound 6 if it is new) and is read when it is left. R2 and L2 turn a page in the list and a letter in a letter; Up and Down move its text by a line.
- Confirm on a challenge not accepted yet asks 3792 (YES first), then 3793.
- **Deleting** is for NORMAL alone, by R1. In the list a menu: DELETE the letter under the cursor (3787), SELECT DELETE, ALL DELETE (3786). In SELECT DELETE L1 marks letters, in the list or an
  open one, and R1 asks 3785, or says 3791 when none is marked. In a letter R1 asks 3784. NO is first in all of them. Afterwards the list is back, or the boxes when nothing is left.
