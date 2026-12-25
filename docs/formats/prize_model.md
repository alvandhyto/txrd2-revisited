# The prizes: medals, shields and trophies in 3D (archive entries 18,821–18,860)

Changelog
- 2026-12-24: first version, implemented. Seen beside no picture of the original yet.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. All [C] from the program and the data unless tagged. Code: `src/formats/prize.*`, `src/render/gpu_prize.*`, `src/game/prize_view.*`.

A prize is what our other documents call a sticker, after its first reading: one of 40 things kept in 40 bits of the save (specs/race_rewards.md §3). Their names are strings 2,502 + n:
ten medals (0–9), ten shields (10–19), then cups and trophies.

## 1. The entries

Entry 18,821 + n is a pack of three: a model (XVI0), its pictures (one TIM2 file with a picture for each number a mesh can name), and the camera's way.

## 2. The model

A car's format (car_model.md §2–§4), with these differences:

- The first record, at the header's +0x2C and 0x60 more, is a root of 0x50 bytes with word 0 = 2 or 3 and word 3 = 0. In a car a part node stands there.
- Part nodes have 0x00010003 in word 3 (3 in a car). +0x10 is the node they hang on (all on the root), +0x20 a shift, +0x30 a turn and +0x40 a scale. On the 40, two parts are shifted by 9 and 22 mm, one is
  scaled by 1.02, none is turned.
- Every mesh has normals, and they point outwards but for two thirds of prize 24's. One without texture coordinates and with flag 0x100 is wrapped (§3).

Word 0 of a node says when its meshes are drawn: 0x20 with the solid ones, 0x40 with those that can be seen through, which come after and are sorted by the depth of the node's origin. A mesh is of the second
kind if it has flag 0x100000 (0x1A3890). Equal depths: in the order of the file [I].

As the game loads a mesh (0x1A38D0), a block at +0x40 with bit 0x200000 gets 0x40 as the threshold of its TEST, whatever the file says (0x80 in all of them). That goes for cars and courses too.

## 3. The surfaces

The vector unit's program at 0x3899F0 colours each corner. *n* is the normal, turned with the prize; *n'* the same as the camera sees it: x right, y down, z away.

| Flags | Colour of the corner | Place in the picture |
|---|---|---|
| neither 0x100 nor 0x400, or 0x400 | row 1 × (row 0 × ambient + Σ light × max(0, n · towards it)) | its own |
| 0x100 | row 1 | 0.5 + 0.497 *n'x*, 0.5 + 0.497 *n'y* |
| 0x400, a second time | grey, 1 + 2 (1 + *n'z*)² | the same, in the second picture |

Rows 0 and 1 are the mesh's at +0x10 and +0x20. A colour of 1 leaves the picture as it is and nothing goes over 255/128; without a picture 1 is white. The 0.497 is the cars' (dev/RENDER3D.md, measured) and the matrix is the same one.

- **Solid or not** is said by PRIM at +0x48: bit 0x40 mixes by alpha, picture's alpha × row 1's with 128 as full. Without it the mesh is solid even if its ALPHA mixes.
- **The reflection** (0x400) is added: picture × colour × alpha, where alpha is the picture's times word 3 of the mesh, a float of 0.05 to 0.7. Flag 0x80000 says that it is picture +0x76 of the model; a car reflects
  the page's studio instead (car_model.md §9f). All reflection pictures have 92 of 128 as their alpha. Word 3 is 0.5 on a car's body too, where something else sets the strength.
- Flag 0x10: seen from the front only. TEST and CLAMP are the first layer's (car_model.md §6a). Texture coordinates count in the picture's size rounded up to a power of two: the pictures of 424 × 512 are used up to u = 0.828.
- Fog: the meshes ask for it, but the viewer sets none [I].

**Light** (table 0x3CC080, laid out as car_model.md §8): ambient 0.4; shining along (−20, −20, −20) at 1, along (20, 0, 10) and along (0, 0, 10) at 0.5 each.

## 4. The camera's way and the viewer

Item 2: a count of frames (120), the offsets of ten curves, 0, then the curves: for each frame 16 bytes {frame from 1, value, two tangents}. At a whole frame the value is the key's (0x1549E0), so ours reads no tangents.

| Curve | |
|---|---|
| 0 | the whole angle of view from side to side, degrees |
| 1–3 | the camera's turn about x, y, z, degrees: its up is (0, 1, 0) turned about x, then y, then z |
| 4–6 | its place |
| 7–9 | what it looks at |

There are six different ways: prizes 0–9, 10–19, 20–24, 25–29, 30–34 and 35–39. A pixel is 0.9125 times as wide as high, as with the cars.

**The viewer** is kind 5 of the front end's (0x3E48C0; update 0x363690, draw 0x361690). Its settings: 1 the prize, 2 shown or not, 3 start again. The camera goes one frame further each frame and stays at the last.
Only then does the prize turn, by 0.00436 radians a frame from +z towards +x: once around in 24 seconds.

Asked for by the parking areas (specs/parking.md, state 19) and the race entry page (specs/frontend.md §25, state 12), over the backdrop of news and under the lines. The race entry page passes the prize's number as setting 3, so prize 0
might not start its camera again there; ours always does.
