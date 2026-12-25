# Boot

What the player sees from switching on to the main menu. Research details: [../specs/boot.md](../specs/boot.md).

## 1. Disc check
The game starts only from a supported disc image. Today that is the NTSC-U release. Any other disc is refused
with a message naming what was found.

## 2. Boot pictures
Five full-screen pictures, one after another, each fading in from black over half a second and out to black
over half a second:
1. Genki logo, about 1.5 seconds in all
2. Genki Racing Project logo, about 1.5 seconds
3. disclaimer about the real manufacturers and cars, about 2.5 seconds
4. trademark notices, part 1, about 2.5 seconds
5. trademark notices, part 2, about 2.5 seconds

Skipping a picture fades it out from wherever it is, rather than cutting to black. The button that skips is not
confirmed yet; Start skips for now.

## 3. Opening movie
The opening movie (`00_OP.PSS`) plays after the pictures. There is no sound yet. Start skips it.

## 4. Title screen
The title screen is a movie with the logo and "PRESS START BUTTON". It loops. Start goes to the main menu, which is
still a placeholder.
