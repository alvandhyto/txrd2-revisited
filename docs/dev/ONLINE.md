# VS BATTLE over a network

An addition of the port (2026-12-25), asked for by the owner: two players on two machines, each with their own disc, drive a race against each
other. `--no-extras` leaves it out; VS BATTLE is then the original's icon, which needs two controllers and leads nowhere yet.
What the original's own VS BATTLE looks like and does is in specs/vs_battle.md.

There is no server. One player opens a room and the other joins it; the packets go straight between the two. Nothing about the players leaves
their machines but the name of the save, the car's record and what they press.

## The menus

Main menu → VS BATTLE → HOST A RACE or JOIN A RACE, page 47 (`src/game/versus_page.cpp`).

- **The room**, the port's own: GAME CONFIG's lines (19,513) on VS BATTLE's background (19,299), and over them what is chosen, for both to see:
  1PLAYER's car, the course and 2PLAYER's car. The cars are the garage's turning ones with their parts, READY over the name of who is. The course is
  the picture behind its page (frontend.md §21.4: the movie or the still, by night where it has one) with its name and the icons of the way, the weather and the time (19,298).

| Row | Who | |
|---|---|---|
| ROOM CODE | host | LEFT and RIGHT go through the machine's addresses, the likeliest first. The help line has the address itself |
| CONNECTION | guest | the way there and back, ms |
| COURSE | host | LEFT and RIGHT, or OK for the original's pages: the course, then its conditions |
| CONDITIONS | host | the second of those |
| BATTLE MODE, COLLISION | host | LEFT and RIGHT, or OK for the original's page and question |
| CAR | both | OK opens PLAYER'S CAR as a list. With an empty garage LEFT and RIGHT go through the dealers' cars |
| SHIFT | both | AT or MT, as the original's question. A continuously variable gearbox has only AT |
| READY | both | the race starts when both are; whatever is changed takes both back |

- All 19 courses can be chosen, also those the save hasn't opened yet: which ones the original offers isn't traced. [?]
- **JOIN A RACE**: the name entry's keyboard. The computer's keyboard types too, also what the other hasn't got ("." and ":"), and Cmd+V
  or Ctrl+V pastes. The last room is remembered in the extras' file (`friend`).
- After a race both see who won, the time and the figures of the mode, and come back to the same room.
- From the command line: `--host [port]`, `--join <code or address>`.

## Battle modes

`battle_mode()` in `src/game/versus_lobby.cpp`. The first three are the original's; the kinds are those of race_rules.md §2.

| Mode | Kind | Who wins |
|---|---|---|
| Speed King | 2 | who reaches the goal first |
| CA King | 1 | who has more points once both have reached the goal |
| SP King | 0 | who has spirit left. The cars always touch |
| TAC | 5 | who reaches the goal first; walls and contact take spirit, and without any the race is lost |
| CAT | 6 | who reaches the goal first; every bend asks for its points, and one too few loses |
| FL | 3 | 1PLAYER starts in front and wins 200 m ahead; 2PLAYER wins 100 m ahead |
| LF | 4 | the other way round: 1PLAYER starts behind and wins 100 m ahead, 2PLAYER 150 m ahead |

The last four are the port's: the original has them only against its own drivers. They keep the rules and limits of those races, asked of both.
On the screen a race has the panel of its kind. CLEAR TIME stays empty, CLEAR POINT shows the other's points in CA King and those of the next bend in CAT.
Under the clock stands the other's name with the gap, points or spirit.

## The race

`src/game/versus_race.cpp` (the race), `src/net/rollback.cpp` (the network's side), `CarRunMode::tick_versus` (what is seen and heard).

- **Both machines work out the whole race**, from the same start and the same presses, 6 bytes a player and frame: the record the game itself keeps for
  replays. It comes out the same because the arithmetic is the port's own copy of the original's (`ee::Real`); a test holds the checksum of a minute's race, which was
  the same on x86-64 and on ARM.
- **Nobody waits for the other's presses.** Until they arrive the other is taken to go on as before. If that was wrong the race goes back to
  that frame and is worked out again, up to 14 frames; further ahead it waits. A step takes 0.3 to 0.5 ms. The own presses count one frame late, two on a slow line.
- **The clocks**: who is ahead lets a frame go by now and then (`Rollback::ready`).
- Every 30 frames the two compare a checksum. If it differs the race is broken off: it would be a different race on each side.
- In the race the host's car is always the first, on both machines: order matters for contacts and rules.
- The other's car is drawn a little beside its place after a wrong guess and slides back (`Driven::beside`).
- START shows the pause menu, but the race goes on under it and the car rolls. RETIRE is sent like any other press.
- A race counts for nothing in the save, and there is no RETRY: READY again does the same.
- The result is shown once no press can change it any more.

## The connection

`src/net/`: `udp_socket` (the only part that isn't the same on every system), `peer_link`, `room_code`.

- One UDP port, 47,624; if that is taken, any other, and the code gets three characters longer.
- **The room's code** is the host's address, and the port where it is another one, in letters and digits with a few bits to notice slips. It isn't looked up anywhere.
- **Reaching the host.** In one house the code is enough. Over the internet either both are in a private network such as Tailscale, whose address comes first
  in the list, or the host's router forwards UDP 47,624 and the guest types the router's public address. The game can't find that address by itself without asking a server.
- A guest is let in when both have the same `VersusLobby::kBuild` and the same disc (its program and car database). **Raise `kBuild` with every change that makes a race go
  differently**: physics, contacts, rules, walls, the order of a step, or the packets.
- Each side has a status with all that it has chosen; the newest one goes over until the other has it. After 12 s without a word the other is gone; the host's room stays open.
- What arrives is checked: settings a menu could have made, a known car, lengths. A test loads cars from random records under the address sanitizer.

## For more than two

`Rollback` and `VersusRace` have two players in their types, `PeerLink` one other. More need: a host that passes the presses on, a start order for more than two, rules
for more than two (the original has none), and a screen for them.

## Checked

Unit tests: `tests/test_net.cpp`, `tests/test_versus.cpp`, `tests/test_versus_room.cpp`. Two copies of the app on one machine with 80 to 120 ms there and back and 5 % of the packets lost.
Not checked: two real machines, the internet, Metal, sound, Windows.
