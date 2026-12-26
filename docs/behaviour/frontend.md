# Front end

What the player sees between the title screen and a race. Research details: [../specs/frontend.md](../specs/frontend.md).

## 1. Pages
The front end is a set of pages. Most pages sit on the same frame (a status bar at the top with the in-game day,
three counters and a weather icon, and a help bar with the button hints at the bottom), plus their own screens.
The main menu covers the frame with its own full-screen background.

## 2. Main menu
Arriving from the title screen shows the main menu: the "Kaido – Mountain Legend" title art over a blue panel
with two cars, and a row of six mode icons. A caption above the icons names the highlighted mode. Picking a mode
may open a short list of choices below the icons.

The caption reads CONQUEST MODE, RECORD CHALLENGE, RECORD TOUR, VS BATTLE, REPLAY THEATER or GAME OPTION,
for the mode under the cursor. Conquest Mode's list offers CONTINUE, NEW GAME and, once unlocked, NEW GAME PLUS.

When the menu opens, the background parts slide and fade in and the icons pop in; then the art for the selected
mode appears on the right. A gold frame pulses behind the selected icon. Moving the cursor changes the caption at
once and wipes the old art away to reveal the new mode's picture (a car photo for Conquest, a track for Record
Challenge, a championship for Record Tour, two cars for VS Battle, a replay shot, a speedometer for options).

### 2.0 Music
The main menu plays the "home" theme (HOME_DAY, or HOME_NIGHT depending on the save), about ten minutes
long, looping.

### 2.1 Controls
- Circle or Cross confirms; Triangle or Square goes back. The d-pad and the left stick move.
- On the icon row, left and right move the cursor. It wraps from the last icon to the first and back, and skips
  icons that can't be picked.
- VS BATTLE can only be picked with two controllers connected; otherwise its icon is dimmed and the cursor skips it.
- Confirming CONQUEST MODE or RECORD TOUR opens the list below the icons. In the list, up and down move (wrapping),
  back returns to the icons. CONTINUE is dimmed and skipped when there is nothing to continue, so the cursor starts
  on NEW GAME. NEW GAME PLUS only appears for Conquest once unlocked.
- Back on the icon row does nothing but play the "refused" sound.
- Each action has a sound: confirm, back, cursor move, and a "refused" sound when the cursor can't move.

### 2.2 Where the modes lead
RECORD CHALLENGE, VS BATTLE, REPLAY THEATER and GAME OPTION each open their own page; Conquest's and Record
Tour's list entries open theirs. Coming back to the main menu puts the cursor on the mode you came from.

### 2.3 Help bar
A grey bar along the bottom shows the copyright and three button hints: SELECT SHORT CUT MENU, ○✕ OK and △□
CANCEL. Hints that do nothing on the current screen are greyed: on the icon row only OK is lit; in the list OK
and CANCEL are.

### 2.4 Opening and closing the list
Confirming Conquest or Record Tour fades the icons out, leaving only the gold frame of the chosen mode; then the
list slides in. Going back fades the list out and the icons pop back in. The menu ignores the buttons while
either animation plays.

Not reproduced yet: the fade when leaving the page, and most of the pages the modes lead to (GAME OPTION is in,
§3).

## 3. GAME OPTION
The main menu's last icon opens the option page: a grey background, a large "OPTION" title and a row of seven
icons. The pill above them names the highlighted one: GAME CONFIG, SOUND CONFIG, BUTTON CONFIG, VIEW CONFIG, LOAD
SYSTEM DATA, SAVE SYSTEM DATA, ALL DEFAULT; the help bar explains it in a sentence. A gold frame pulses behind the
highlighted icon. Left and right move it, wrapping around.

Confirming one of the first four opens its section under a tab reading "OPTION │ <section>"; the icons fade away and
the section's rows slide in. In a section:
- up and down pick a row (wrapping); left and right change the row's value (wrapping, except the volume sliders,
  which stop at 0 and 15 with the "refused" sound);
- the selected row has arrows and a pulsing marker on its value; on every row the chosen value's text is in orange;
- the help bar describes the selected row;
- R1 (shown as "R1 DEFAULT" in the corner) puts the section's default values back on screen;
- Circle or Cross keeps the changes and returns to the icons; Triangle or Square drops them and returns.

GAME CONFIG: VIBRATION, COURSE PICT, COURSE GUIDE, COURSE BAR, METER, CAUTION BAR, BACK MIRROR, GHOST (each ON or
OFF), MISSION (AT or MT) and CA SIGN (MAN, WOMAN or SE). Defaults: all ON, AT, MAN.

SOUND CONFIG: BGM VOLUME and SFX VOLUME from 0 to 15 (default 15), and WINDOW, CLOSE or OPEN (whether sound effects
are heard from outside the car; default CLOSE). The volumes change as you move them: the music gets louder or
quieter at once, and so do the menu sounds. Backing out puts the old volumes back.

VIEW CONFIG: VIEW, DRIVER'S or BEHIND, and VIEW POINT 1–5 (the camera position in the behind view) with a picture
of each. Defaults: DRIVER'S, 3.

Back on the icon row returns to the main menu, with its cursor on GAME OPTION.

ALL DEFAULT asks "Restore all option settings to default?" in a window that grows over the icons, with YES and NO
(up and down pick; a gold frame pulses on the answer). NO, or back then confirm, closes the window and changes
nothing. YES swaps it for "Restored all option settings to default."; confirming that closes it, and every option
is back to its default (volumes included). Buttons do nothing while a window grows or shrinks.

BUTTON CONFIG first asks which device: CONTROLLER, Driving Force or Driving Force Pro, with a drawing of it.
For the controller, two switches come next: "right analog stick" (accelerate with the right stick; default OFF)
and "D/A SETUP" (analog pressure for each button; default ON). Confirming those opens the button assignment: ten
driving functions (ACCEL, BRAKE, SIDE BRAKE, SHIFT UP, SHIFT DOWN, BACK, VIEW CHANGE, BACK VIEW, PASSING, LIGHT)
with the button for each, player 1 on the left and player 2 on the right. Left and right change the button (ACCEL
and BRAKE can't use L3 or R3). If two functions get the same button both rows turn red, the help bar says "Some
buttons are redundant." and confirm is refused. Confirming keeps the buttons and both switches and returns to the
device list; R1 puts player 1's default buttons back.

Not reproduced yet: the Driving Force wheels (their settings, calibration and the Pro's buttons), player 2's
column (shown, but the second controller doesn't drive it), the buttons taking effect in a race (there are no
races yet), and LOAD and SAVE SYSTEM DATA. Confirming the missing ones plays the confirm sound and does nothing. The
settings aren't saved yet: they start at their defaults each time the game starts.

## 4. Kaido World (the Conquest hub)
The page Conquest Mode starts from (spec §10). A status panel with the player's name, and the HOME bar along the
bottom: GARAGE, SHOP, GO PASS, TIE-UP SPONSOR, GO NIGHT TIME, OPTION, then KAIDO THEATER once it's open, and END
GAME. The help bar explains the highlighted item.

### 4.1 The first visit
A new game starts without a car, so only SHOP, OPTION and END GAME can be picked; the others are dimmed. On the
first visit a window explains Kaido World ("Welcome to Kaido World! First, let's buy your new ride! …"), one page
per press of OK. Later messages (after the first car, at night, when a Slasher appears …) use the same window.

### 4.2 Controls
Left and right move over the items that can be picked; OK opens the item's page. CANCEL doesn't leave Kaido World:
it moves the cursor to END GAME. END GAME asks "End Conquest Mode?" (NO first), then "Save?": YES saves to the memory
card, NO returns to the main menu without saving. CANCEL steps back through these questions.

## 5. SHOP
From Kaido World's SHOP: NEW CAR DEALER, USED CAR DEALER, TUNED CAR DEALER, PARTS SHOP and DRESS UP SHOP, with a
line of help for each. Before the first car only the two car dealers can be picked. Coming back from a shop puts
the cursor on it; CANCEL returns to Kaido World. Sometimes a rival is waiting at a shop ("RIVAL ENCOUNTER!!") and
challenges the player (spec §11, not done yet).

**DRESS UP SHOP** is for the current car.
- *CUTTING SHEET TUNE*: decals for the bonnet and the body, five layers each. STAMP ON places single designs (and lets the player choose
  the colour of most), SET STAMP ON ready-made sets. Some ART designs have to be won from rivals; the maker's logos go on the top layer. Start puts the work on
  the car, NORMAL or with LUSTER, and asks whether to keep it. INSPECT SHEET and INSPECT BODY only show. Decals are free.
- *STICKER TUNE*: the logos of the sponsors with a contract on sixteen places, with what each place pays.
- *BODY COLOR CHANGE*: a dealer's colour, MAZIORA, which changes with the angle, or one of the player's own, for 150,000 CP.

## 5a. TUNED CAR DEALER
Pick a layout: FF, FR, MR or 4WD. Each has one car with parts already on it, and better cars come once later courses are open. After the
colour, BUY asks how to pay as at the NEW CAR DEALER; STATE CAR shows its specifications and its parts. A car traded in can go with its
parts or without them, for less; most parts then stay in the inventory. After buying, the game asks whether to switch to the car
and whether to give it a number plate (spec §22).

## 5b. GO PASS: racing
Pick a course, CATEGORY RACE, and a kind: NORMAL, GYMKHANA, ADVANCE (races opened by earlier wins) or MASTER (against a rival).
The entry page shows the races held there today with their prizes; CATEGORY HELP tells what the race is about and which of your cars may take
part. ENTRY asks about the shift assist and starts. There are races for drift points in the bends, against the clock, and against the clock
with an SP bar that shrinks when you touch a wall. GYMKHANA goes round nine numbered posts, with arrows on the ground, for time or for drift points.
Afterwards you are back on the entry page, which first tells what you won (spec §25).

## 5c. PARTS SHOP
BUY goes through eight kinds of parts; each row shows what the car has now, and the line at the bottom how the part under the cursor would
change the car. The shop warns before a part that is no better than the one fitted. After buying, the part can be fitted at once or go to
the PARTS LIBRARY. A car without a turbo can have one bolted on, and only such a turbo can be taken off again. Tyres and wheels are
sold per axle. SELL takes parts off the car or out of the PARTS LIBRARY for 60% of the price. As in the original, selling tyres or wheels
from both axles at once brings no money; one axle at a time does (spec §24, parts.md §7).

## 5b. USED CAR DEALER
BUY CAR shows up to seven used cars, each with its own mileage and some with parts on. A car stays a few days, then another takes its
place. The further the player has come, the more parts the cars carry. Some days bring a cheaper car, and rarely one comes with all the
best parts for nothing. The price drops with wear. BUY, the test drive and paying work as at the other dealers.
SELL CAR offers any garage car but the one in use, and none when it is the only one. SELL ALL pays for the car and its parts, SELL CAR ONLY for
the car, and most parts stay in the inventory. STATE CAR shows the car first. Parts are worth a little more here than at the other
dealers (spec §13).

## 6. NEW CAR DEALER
Pick a maker, then browse its cars left and right. A new game has about fifty cars on sale and more come later; the price is shown with the player's CP. A new game starts with
2,000 CP, enough for a small first car (the MIDGET II R type costs 599 CP). On days 21–25 of each 28-day month the
dealer has a sale (3–8 % off). OK on a car asks how to pay: CASH (refused with "Insufficient funds." when the CP
aren't there), TRADE (trade in a car you own) or CANCEL; then "Switch to this car?". After the first
car Kaido World opens up: every icon can be picked, and the next tutorial message follows (spec §12).

