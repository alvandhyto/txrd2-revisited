# Courses: tables, road, driving line, scenery

Changelog
- 2026-12-28: §9.7: a corner sign is two marks on the road; the port shows it when either is in sight.
- 2026-12-27: §9.5: what the port leaves out when it draws farther than the game.
- 2026-12-23: §9.7: ours has the corner signs now; the posts of row 8 are in post_course.md.
- 2026-12-23: §9.7: the corner signs, and when a race has them. §9.8: the sun. §6.2: when the spectators are there. §9.1, §2.1 and the light
  record's sizes corrected for them; §5.1: the depth is cleared after the far scenery.
- 2026-12-23: §8.1, §9.6: the start and goal gates. §2.2: their entries, and gates without a model.
- 2026-12-23: §8, §9 corrected: fog set 7 is the mirror's, set 2 the second player's. View bit 2 is the mirror.
- 2026-12-23: §8, §9: view bit 8 is what cars reflect; the light record's fields 0x40–0x4C.
- 2026-12-23: §9.5: which groups and chunks are drawn from where; §2.3, §6.3: the common files, and the walls that hide scenery.
  §6.1: the table can leave slot numbers out.
- 2026-12-23: §8: each batch says which way round its triangles run; without it some of the road was missing.
- 2026-12-23: §9.4: the headlights on the road; material flag 0x01000000 confirmed.
- 2026-12-23: §9: the three colours and the direction of the sun; how the pictures are filtered (§9.2).
- 2026-12-22: §4 corrected: the points are three lists (centres, edges a, edges b), not three points per segment. With them read
  right, the block in the file is the one under the segment. §1.1: the race's course byte is the table row.
- 2026-12-22: §3 corrected from the routines that read it: an area holds its half size, the height of its middle and its
  bounds in x and z, not two corners; the second part holds a colour per vertex, not normals.
- 2026-12-22: measured against a GS dump of a night start on row 1 (§9.2). Corrects the vertex colours: 255 is full, not
  128, so everything drawn before this was twice too bright. New: what happens beyond the fog's end, and how the
  lamps' glow is turned and placed.
- 2026-12-23: material flag 0x10 is one-sided, and the depth the console compares (§7, §9.3).
- 2026-12-22: sky, fog, sprites and draw order (§5.1, §6.2, §7, §8, §9, §9.1), from the game's drawing code. Corrects the first
  version: the word at +8 of a material layer is PRIM, not TEX1; a material's "kind" is its place in the draw order; a
  mesh's "kind" is a mask of views; the third item of a group's index file holds sprites, not light patches.
- 2026-12-22: first version. Layouts from the game's loaders, checked against every file of all 21 courses with
  `txrd2rtool course <iso>` (no mismatches), and by drawing four start lines from the data.

Implementation: `src/formats/course.cpp`. Check: `txrd2rtool course <iso> [course]`.
Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). All values are
little-endian. Positions are in metres [I], y up. Names are ours.

## 1. The course table (0x3B2120) [C]

21 courses × 8 variants × 4 addresses: common files, scenery (§2), points (§2.2), fog and light (§9). The port reads
it from the player's executable.

### 1.1 Courses and variants (0x22B190, 0x22ADA0)

The table is in the order of the files. The game also numbers the courses 0–20 in another order. For table rows
0–20 the numbers are 2, 0, 7, 5, 3, 9, 8, 19, 20, 1, 4, 10, 6, 12, 13, 14, 15, 18, 16, 17, 11. The number decides how
the variant is chosen from the race's settings:

| Course number | Rows | Variant |
|---|---|---|
| 0–10 | 0–6, 9–12 | 4 at night, 0 by day, plus 0 for weather 0, 1 for weather 1 or 2, 2 for 3, 3 for 4 or 5 |
| 11–18 | 13–18, 20 | 0 |
| 19, 20 | 7, 8 | the weather number |

Variants 1–3 name the same files, as do 5–7, but each has its own fog and light record. So a big course has four
sets of files: dry and wet [I], day and night. Variants a course doesn't use name the files of row 4, variant 0. What
the weather numbers mean beyond that is open. [?]

The race's settings start with the bytes course (the table row), direction, weather, night, then two 16-bit numbers for the start
and goal; the word at +8 is the flag word that picks between alternative files (build_archive.md §2.3).

## 2. What a variant names

### 2.1 Scenery descriptor [C]

| Offset | Field |
|---|---|
| 0x00 | road surface file (§3), archive entry |
| 0x04 | driving line file (§4) |
| 0x08, 0x0C | the sun (§9.8): its picture set, and the first of its six pictures there, −1 = no sun |
| 0x10 | fixed scenery file (§5) |
| 0x14 | pictures in its first texture file; then its size in GS memory, then the number of uploads [I] |
| 0x20 | the same three numbers for its second texture file |
| 0x2C | number of scenery groups |
| 0x30 | per group, 36 bytes: index file (§6), first and last scenery chunk (§8), then the three numbers for each of the index file's two texture files |

An index file of −1 means the group has no files. A chunk's place in its group, and whether it replaces another one,
is in its archive tag (build_archive.md §2.3).

### 2.2 Points [C]

Five pairs {count, address}: starts and goals of direction A, starts and goals of direction B, corners.

- A start or goal is four words: area and segment of the driving line, marker number, archive entry of the gate's
  model (§8.1). The big courses have ten of each, the others two or three. One end of each list is unused: all zero, on the big
  courses the last start and the first goal of direction A and the reverse in B. Model −1 is none: rows 7 and 8 have no gates to see.
- A corner is five words: its number, the area and segment where it starts, the area and segment where it ends. On
  five courses the last corner of an area ends some segments past the area's last one (row 4: 645 of 602). How the
  game reads that is open. [?]

### 2.3 Common files

The first address leads to four words: two archive entries, then two numbers. [C] The same pair serves all eight variants of a course.

| Offset | Field |
|---|---|
| 0x00 | a pack of long point lists, 1.2 MB on row 4 [?] |
| 0x04 | the hiding walls (§6.3) [C] |
| 0x08, 0x0C | 0 and a number from 0 to 168 [?] |

## 3. Road surface file [C]

What the wheels stand on and what the car hits. Loader 0x190D20, relocation 0x190C30.

Header: area count, offset of the offset table (8), one offset per area. All offsets inside an area count from the
area's start.

| Offset | Field |
|---|---|
| 0x00 | u16 number of blocks |
| 0x02 | u16 offset of the outline points: pairs of floats x, z |
| 0x04 | six links of three s16: block here, area, block there; −1 = none |
| 0x28 | half its size and the height of its middle: the area is used from one less the other to the sum, 10 m more on each side (0x18FEE0) |
| 0x30 | bounds: least x, least z, greatest x, greatest z |
| 0x40 | six offsets: vertices (3 floats), colours (a u16 per vertex, five bits each), blocks, faces, walls, end |

Block, 28 bytes: u16 face count, first face, wall count, first wall; a zero word; four u16 outline points (the fourth
is 0xFFFF when there are three); float height; a zero word. A point is inside a block when it is inside the outline
and within 1,000 of the height (0x1924F0), so roads can pass over each other.

Face, 12 bytes: four u16 vertices (the fourth is 0xFFFF for a triangle), u16 surface kind (looked up together with
the race's settings, 0x1928B0), u16 flags, 0xFFFF on every face of the disc. Flag bit 0: a face of four corners is taken
as two pairs of triangles (0x190F40) instead of as flat. How the game finds a face and a height is in
specs/course_ground.md.

Wall, 8 bytes: two u16 vertices, u16 id, u16 zero. Id 0 stands, 17 to 26 are posts (on course 8 only), and any other is open
to cars. The walls beside a start or goal have the ids 2 × marker and 2 × marker − 1 and are closed by setting them to 0; bit
15 can switch them for other uses (0x18FBE0). See specs/course_walls.md.

Checked on all courses: blocks use the faces and walls in order with none left over, and every vertex, outline point
and link is in range.

## 4. Driving line file [C]

The middle and the edges of the road, in short segments. Loader 0x194FE0, relocation 0x194EE0.

Header: area count, byte 4 = 1 when points are packed, offset of the offset table (12), one offset per area.

| Offset | Field |
|---|---|
| 0x00 | u16 number of segments |
| 0x02 | u16 type; the low 4 bits select special handling for 2 and 4 [?] |
| 0x04 | bounds: min and max |
| 0x1C | three pairs of s16: area and segment that follow; −1 = none |
| 0x28 | three pairs of s16: area and segment before |
| 0x4C | per segment two u16: area and block of the road surface under its centre. 0xFFFF both = none |
| then | three lists of points of three floats, one point per segment: all centres, then all of edge a, then all of edge b |

Segments are 2.5 m apart. The block is the one under the centre or a neighbour of it: of 131,887 segments with road under them it is the
same one for 74,881 and within three for all but 9.

The packed form (a base point per 32 segments and 16-bit offsets, 0x1576C0) isn't on this disc: all courses use plain
floats. The port doesn't read it.

## 5. Fixed scenery file [C]

One pack (pack.md) of eight items, loaded for the whole race:

| Item | Contents |
|---|---|
| 0, 1 | texture files (TIM2): the course's picture sets 0 and 1 (§7) |
| 2, 3 | packs of {visibility, materials, chunk}: 2 is the sky, 3 the far scenery (§5.1) |
| 4 | pack of visibility tables (§6.1), one per group |
| 5 | 32 zero bytes on row 4 [?] |
| 6 | a small table [?] |
| 7 | pack: the corner signs (§9.7); none on rows 7 and 8 |

### 5.1 Sky and far scenery [C]

The sky is drawn around the camera, so it never comes nearer, and without writing depth. On most courses it has five
or six meshes, on some fewer. One of them can be a dome that only the view with mask 8 draws (§8). The far scenery stands at its place in the
world. It is drawn before the groups, and the depth buffer is cleared after it (0x162EA0), so everything near covers it.

## 6. Group index file [C]

A pack of four: picture sets 2 and 3 (§7; a set can be missing), a pack of sprite lists (§6.2), the materials (§7).

### 6.1 Visibility table

A word with the number of slots and 12 zero bytes, a box, then 128 bytes per slot: slot number, zero, number of
meshes, zero, box. A box is seven vectors of four floats: centre, four corners seen from above, min, max.

The mesh number is never smaller than the count in the slot's chunk, but where a slot has two alternative chunks it
can be larger. Entries are found by the slot number they hold, not by their place: one group each of rows 1 and 8 leaves a
number out, so that its last chunks lie past the table's length. [C]

The four corners run around the box; the first has its lowest x and z, the third its highest. [C]

### 6.2 Sprites [C]

Flat pictures that turn to the camera. One list per item of the pack: the number of kinds and 12 zero bytes, then
each kind followed by its sprites. All 507 lists that were checked fit this.

| Offset | Kind, 96 bytes |
|---|---|
| 0 | flags, below |
| 5, 6 | u8 picture set, u16 picture (§7) |
| 8, 16, 24, 32 | GS PRIM, ALPHA, CLAMP, TEST |
| 48 | number of sprites |
| 64, 80 | min and max |

Flags: bit 0 the main view; 2 the mirror; 8 what cars reflect; 0x20 the switch for people; 0x280 the switch for lamps; 0x40 the picture stands upright on its
point, without it the point is the middle and the picture faces the camera fully; 0x200 a lamp's glow.

A glow is drawn as a square of the given size, 1 m nearer to the camera than its point, turned in the picture by the
camera's heading, with alpha 255 whatever the file says. [C: §9.2, 15 glows]

The switch for people is on if the race has terms (its field 0xEE4 isn't 0) and there is one picture on the screen (0x13A8C0); a third
condition is open [?]. A test run has no terms, so nobody stands there; the dump of §9.2 has none either. [C]

A sprite is 48 bytes: position, size, colour and alpha as floats (128 = 1), then four floats that are open. [?]

The disc has two uses. Spectators (picture 0x161, size 1.8) are in the files by day and night and stand on the road surface:
the middle difference in height is 0.00 m on rows 4, 5 and 9. Glows (picture 0x38B on row 1, size 4 or 7, added to the picture) are
in the night files only, 0.08 m under a lamp.

### 6.3 Hiding walls [C]

A pack of up to sixteen lists, named by the common files (§2.3). Courses that need none have an empty one.

| Offset | Field |
|---|---|
| 0 | tag 0x48494445, the letters HIDE |
| 4 | version, 0x10000000 [I] |
| 8 | number of walls |
| 16, 32 | min and max of all of them, four floats each |
| 48 | per wall 32 bytes: its two ends, four floats each |

Only x and z count; y is always taken as 0. Nothing draws them. What they do is in §9.5.

## 7. Materials

A count and 12 zero bytes; 16 bytes per material that start with its draw order; 160 bytes per material. [C]

The draw order is 0–149, lower first (§9.1). On the disc: 50 and 51 (most of them), 0, 1, 2, 3, 52, 55, 100, 105. [C]

Record: a flags word, two colours of four floats (0x10, 0x20), then two layers of 48 bytes at 0x40 and 0x70. [C]

| Flag | Meaning |
|---|---|
| 0x02 | the vertices have colours; without it the colour at 0x20 is used |
| 0x40 | textured (always the same as bit 0x10 of PRIM) |
| 0x80 | has the second layer; on no material of the disc |
| 0x100000 | blended |
| 0x01000000 | lit by headlights [C: §9.4] |
| bit 25 | never treated as see-through (0x1A3890) |
| bit 26 | always treated as see-through (same place) |
| 0x10 | one-sided: a triangle is only drawn when its corners run anticlockwise on the screen; which triangles are taken the other way round is said by the batch (§8) [C: §9.3 and the vector unit's program] |
| 0x08 | open [?] |

A layer: [C]

| Offset | Field |
|---|---|
| 0 | u16 64, u16 flags; 0x20: the loader sets the alpha test's reference to 0x40 (0x1A38D0) |
| 4 | u16 picture set: 0x000, 0x100, 0x200 or 0x300 |
| 6 | u16 picture in that set |
| 8 | GS PRIM: 0x10 textured, 0x20 fog, 0x40 blended |
| 16 | GS ALPHA: 0x0A opaque, 0x44 mixed by alpha, 0x48 added, 0x42 subtracted |
| 24 | GS CLAMP |
| 32 | GS TEST: 0x5080D on cut-out materials; 0x51001 writes no depth |

Sets 0 and 1 are the course's (§5), 2 and 3 the group's (§6). Every picture number on the disc fits its set. [C]

A picture shares a larger texture with others: its TEX0 gives the size of the whole texture, tim2.md §6.2 its place
there. Texture coordinates count in the whole texture, and CLAMP (region repeat) keeps them inside the picture's
part of it. So a texel is found by scaling with the size in TEX0, applying CLAMP, then subtracting the picture's
place. [C: without this step hedges, walls and lane marks come out as streaks]

Cut-out materials are stored with the alpha test "greater than 0x80", but all of them have layer flag 0x20, so the game
draws them with "greater than 0x40". The tested alpha is the texture's multiplied by the vertex's. [C]

## 8. Scenery chunk [C]

A word with the number of meshes and 12 zero bytes. Per mesh 16 bytes: material, views, a leftover
address, zero. Then the meshes one after another:

The views word is a mask: a view draws the meshes that share a bit with it. Bit 0 is the main view, bit 3 (8) what
cars reflect (specs/race_camera.md §6), bit 1 (2) the driver's mirror (§7 there); 4 belongs to another small view
(fog set 5) [?]. The disc has 1, 3, 8, 9 and 11. [C]

| Offset | Field |
|---|---|
| 0 | vertices, batches, size in 16-byte units, zero |
| 16 | min and max, four floats each |
| 48 | the batches, as the DMA and VIF stream the console sends to its vector unit |
| then | 16 bytes that end the stream |

Each batch is one DMA tag with the size of what follows. Its data, by address in the vector unit's buffer:

| Address | Format | Contents |
|---|---|---|
| 0 | 2 × 4 floats | box; the last word is 0x8000 + number of vertices; the fourth is 1 or −1 (below) |
| 2 | 3 floats | positions |
| 3 | 2 × s16 | texture coordinates, 4,096 = 1; missing on meshes without a texture |
| 5 | 4 bytes, or 1 for all four | colour and alpha, 255 = full: drawn as floor(c × 128 / 255), 128 being 1 on the GS |

The vertices form triangle strips. The lowest bit of the alpha marks a vertex that completes no triangle: the first
two of a batch always have it, and a new strip inside a batch starts with two more.

The fourth word of a batch is the sense of its first triangle, 1 or −1, and the sense changes with every vertex, also where a new strip starts:
with 1 the triangles that end at an even vertex (from 0) are taken as they are and the others the other way round, with −1 the reverse. One-sided
materials (§7) need it. [C: the vector unit's program; with it all but 5 of 61,709 pieces of ground on row 4 face up, without it all but 410]

### 8.1 Gate models [C]

A gate (row 4's are archive entries 3,199–3,234; every course has its own) is a file of its own, an XVI0 like a car's (car_model.md §2), but its meshes are those above:

| Offset | Field |
|---|---|
| 0xCC | number of meshes |
| 0xD0, 0xE0 | min and max of all of them, four floats each |
| 0xF0 | the meshes, one after another |

A mesh is a material of 160 bytes (§7), then a mesh of §8 from its 48-byte header on. The material's word at 8 has what the
scenery keeps in its lists: the views in the top byte, the draw order in the one below. All 1,616 gates of the course table say 11 (all three
views) and 50 or 51. The positions are those on the course, so nothing has to be moved. The pictures are those of the course's
first set; the first variant of every course has them all.

## 9. Fog and light

The fourth address of a variant leads to a record of 0x150 bytes; the disc's table has 108 different ones.

| Offset | Field |
|---|---|
| 0x24, 0x28 | the sun's height and heading in degrees, for its sprite and for the light on cars [C] |
| 0x2C, 0x34 | size of the sun's picture, wide and high; the same for the view that shows another one (§9.8) [C] |
| 0x3C | size of the sun's glow [C] |
| 0x40, 0x44 | how bright cars reflect the scenery, 128 as full; the same for a second picture, use open (specs/race_camera.md §6) [C] |
| 0x48, 0x4C | strength and exponent of the lights' highlights on cars, a float and an integer (the same §) [C] |
| 0x50, 0x54, 0x58 | ambient, sun and sky colour, 0xRRGGBB with 128 as full: the light on cars (specs/race_camera.md §5) [C] |
| 0x5C | eight fog sets of 20 bytes [C] |
| 0x100 | floats [?] |

A fog set: draw distance, clear colour and fog colour (0xRRGGBB), fog start, fog end. The end used is never less than
1.1 × the draw distance. A surface keeps (end − depth) / (end − start) of its colour, held between 0 and 1; the rest
is the fog colour. For added and subtracted materials the fog colour is black (0x19A9E4). [C: 0x18F610, 0x1AEA70]

A mesh triangle with any corner beyond the end is not drawn at all. A glow beyond it is drawn, and its fog value, which
the console keeps in 8 bits, starts again from the top: a lamp just past the end is at full strength. [C: §9.2]

Which scenery is near enough to be drawn is in §9.5.

The pass picks the set (table 0x3B3030): 0 main view, 1 far scenery, 2 the second player's main view, 3 their far
scenery, 4 what cars reflect (mask 8), 5 the views numbered 1 and 3, 6 sky, 7 the mirror (mask 2). [C]

### 9.1 Order of drawing (0x18DE80) [C]

1. The sky, the far scenery.
2. Every visible group's materials of draw order 0–49, lowest first.
3. The same for 50–149, each group followed by its sprites.
4. The corner signs (§9.7), the gates (§9.6), and the posts of such a race (post_course.md).
5. After the cars, the sun and its light in the lens (§9.8).

Each step is a row of the pass table at 0x3B2D10, which names the view, the mask for meshes and the range of draw
orders.

### 9.2 Measured against the game

One GS dump shows a course: a night start of a test run on row 1, variant 4. The file's batches were found in it by their texture
coordinates.

| What | Result |
|---|---|
| Place of 9,742 vertices | median 0.016 pixels off; the scale is 1, so positions are metres |
| Camera | 55.0° wide, 43.5° high on 640 × 448 |
| Fog value | start 0, end 165 (row 1's set 0): equal on every vertex before the end |
| Vertex colours | 99.9 % equal with 128 / 255 |
| Sky | centred on the camera, no fog, same colours |
| Cut-out test | reference 0x40; ALPHA 0x18 on materials lit by headlights |
| Lamp glow | 15 glows, each within 0.002 m of the place in §6.2 |
| Picture, blocks of 16 pixels, above the car | median difference 2 of 255 |
| Start gate | drawn as in §9.6: median difference 2 of 255 against the picture saved with the dump |
| Filter | linear, from the full-size picture at every distance: no smaller copies |

The dump draws no spectators, though the files of this variant have 81: their switch is off in this kind of run. The
picture is drawn without the headlights and the meters. Our renderer (`src/render/gpu_course.*`) leaves out what lies
outside the picture by each part's box, which the game does by groups and chunks. [I] By day, in rain and on snow nothing has been compared.

### 9.3 What hides surfaces that lie in one place [C: the dump of §9.2]

Signs, guardrails and walls have a front and a back in the same place, as triangles of their own. Two things keep them from
fighting:

- *One-sided materials* (flag 0x10). Of the triangles of such materials that could be matched with the disc, 2,632 were drawn
  facing the camera and 6 facing away; without the flag both ways are drawn alike (5,173 and 6,753). Of 35 pairs of a front
  and a back, only the front was drawn each time.
- *A coarse depth.* The console compares depth in 16 bits: z = 32,609 / w − 216, w the distance ahead in metres, within 1 on
  1,442 vertices. That is a range of 65,000 steps from 0.5 m to the draw distance (150 m there); the sky has the same near end. A
  step is w² / 32,609 metres, 3 cm at 30 m, and on equal depth the later surface wins, so overlapping surfaces show the one
  that is drawn last.

Ours has the flag and a 16-bit depth from 0.5 m on. Seen from every eighth segment of all courses, both ways, with the camera
moved by a tenth of a millimetre, spots of guardrail and road that jumped with a 32-bit depth stay as they are.

### 9.4 The headlights on the road [C: the code and the dump of §9.2]

Surfaces whose material has flag 0x01000000 are drawn once more with a picture of light laid over them from above:
colour × (1 + light / 128), after the fog. The picture is archive entry 2,867, a TIM2 of 64 × 64 with the same value (0–127) in all
four channels. It lies in a plane that belongs to the car:

- It starts at a point 2 m ahead of the car's origin and 0.2 m above it, in the car's axes.
- It runs along forward × 0.998749 − up × d, made 1 long; d = 0.05 for the low beam, 0.07 for the high beam.
- The place in the picture is s = 0.5 − right / width, t = along / length, for the distances to the right and along that way.
  Nothing is lit where t is below 0 or above 1.

| beam | width | length |
|---|---|---|
| low | 12 m · L | 20 m · L |
| high | 13 m · L | 24 m · L |

L = 0.7, 0.8, 0.9 or 1.0 by the level of the car's LIGHT part (record +0x3D, 0 stock to 3). The high beam counts when it is lit, else the
low one (race_place.md §4), the same by day and at night. Fitted to the dump's own coordinates, the formula leaves less than 6e-4.

Ours does it in the course's shader in one pass (`src/game/car_lamps.*`, `src/render/gpu_course.*`), for the first car only, as in the game:
its table of views (0x3968B0) gives the light of car 0 to the main view, and no other car's to any [C].

### 9.5 Which scenery is drawn [C: 0x18F1A0, 0x18EEA0, 0x18EC10, 0x3692D0]

Every frame the game lists the groups and then the chunks to draw. All distances are along the ground.

A group's distance is 0 with the camera inside its box, half the draw distance if one of the four points half a draw
distance away in both x and z lies inside, else that to the nearest corner of the box. Farther than the draw distance + 70, the
group is left out with everything in it.

A chunk of a group that stays is left out if the nearest corner of its box is farther than the draw distance + 50, or if a
hiding wall (§6.3) stands between the camera and the middle of its box. A wall hides if

- the line from the camera to that middle crosses the wall, with the wall's first end on its right as the camera
  sees it (walls hide one way only), and
- the camera isn't right in front of the wall: straight before it and nearer than 6 m.

Both must also touch the view. The walls stand in hillsides. Without them scenery that lies behind a hill, which the draw
distance alone lets through, shows above it: on row 4 the plateau with the lake stood in the sky over the lower hairpins.

Checked against the dump of §9.2: the 9 chunks that show in it, recognised by their texture coordinates and by where they
lie in the picture, are all in our list, and what the list has beyond them lies outside the picture or past the fog. No wall comes into play there.

**Drawn farther than the game does** (the port's DRAW DISTANCE above ORIGINAL; `scenery_in_sight` in `src/render/course_sight.cpp`). The walls
were placed for the game's own draw distance, and there is no land between the bends of a road. So at 200 % pieces of the course hung in the sky:
on row 0 the trees of a bend 500 m away, whose ground can't be seen from below. What the game draws is always drawn. A chunk that only the longer distance
lets through must also

- show the upper side of its ground: the areas of its one-sided solid triangles, seen from the camera, add up to more than 0.03 of their size,
- have all four corners of its box in sight of the hiding walls, not only the middle,
- have no nearer chunk beside it that is left out by these rules, or a hill would stand on nothing, and
- go on from a chunk that is drawn, their boxes at most 3 m apart (for both).

Sprites keep the game's own distance, or lamps would hang there at night. The rules are ours, chosen by driving along all 21 courses both ways and
counting pixels far away with nothing under them: with the rules no more than a few % above the game's own distance on any course, on most as many or fewer. In a few places the end of a hillside
still stands free, as it does in the game.

### 9.6 The gates [C: 0x18E498]

A race loads two gate models: the one of the start it uses and the one of its goal (§2.2; 0x188970). Both are drawn in each view that
draws scenery: the main picture, what cars reflect and the mirror. They get the view's fog, and none of the headlights' light, though one
of their materials has the flag for it.

A gate is left out if its box lies outside the view, or if a hiding wall stands between the camera and the middle of its
box, as with a chunk (§9.5). The draw distance doesn't count; the fog's end does, for every triangle.

### 9.7 The corner signs [C: 0x18B8C0, 0x18D770, 0x13A8C0]

Item 7 of the fixed scenery is a pack. Its first item is a count and that many corner numbers, in the order of their decimal digits as text;
each of the others is the model of one of these corners, a file as in §8.1, already in its place on the course.

A race keeps a sign if the variant has its corner (§2.2) and the corner lies wholly between the start and the goal, whichever way the race
goes; places are compared by area, then by segment. Rows 2, 3 and 6 also have signs for corners the variant doesn't list, and those are never
kept. The signs are drawn like the gates, before them.

Only races whose kind (field 0xED0) is 1 or 6 draw them: the ones that give drift points in corners. TEST RUN sets kind 2, or 9 on the
test course and the gymkhana, so it has none.

A sign is two chequered marks that lie flat across the road, one where the bend starts and one where it ends, up to some 170 m apart, both in one
model. [C: the disc] The game tests its hiding walls (§9.5) against the middle of that model only, a point between the two that is often inside the hill.
So a mark straight ahead on an open road can be missing until the camera is 10 or 20 m from it.

**The port's own** (2026-12-28; not with `--no-extras`): a sign is also drawn if the middle or a corner of either mark is in sight
(`CourseThings::each_mark`). Everything the game draws is still drawn. Checked with a software renderer along every tenth metre of the courses, both
ways: a mark in open sight was left out in 181 of the 18,394 views, on 13 of the 19 courses with signs; with the rule in 1, on row 2.

### 9.8 The sun [C: 0x18C100, 0x18BDA0, 0x18BAC0]

Only variant 0, a fine day, has one. Its six pictures follow each other in the set (§2.1): the sun, a quarter of its glow, one for another
view, and three for the light in the lens. All are 64 × 64, but the one for another view 128 × 128.

**Place.** The sun stands 10,000 m from the camera, in the direction of the light record's height and heading: the same as for the light on
cars. If that is behind the camera, nothing is drawn. The same if the driver's mirror is shown and the sun's middle lies on it.

Everything is added light: colour × alpha / 128. Sizes are in pixels of 640 × 448, a picture's own size × the factor below, and all
heights × 0.9125, the shape of the pixels.

**The sun itself** has its middle on the place, factor 0x2C and 0x30 of the light record (1 on the disc), turned by the angle whose tangent is
its offset to the right of the picture's middle / its offset below it. It is drawn as far away as can be, after the cars, with the
depth test. So everything near hides it. The far scenery doesn't, because its depth is gone by then (§5.1).

**What is seen of it, *f*.** In a square of 16 × 16 pixels around the place, the share of pixels where neither the far scenery nor anything drawn
later has written depth. Pixels outside the picture count as hidden. The console reads it from the depth of the finished picture, so
the next picture uses it. If *f* is 0 the rest isn't drawn.

**The glow**: its picture four times, turned by 0, 90, 180 and 270° about its first corner, which lies on the place. Factor 0x3C (2 on
the disc) × *f*, colour 128. No depth test.

**The light in the lens**: twelve pictures with their middles on the line from the sun (0) through the middle of the picture (1) and on, not turned,
no depth test, alpha *f* × 128 (table 0x3B30A0):

| Factor | Place | Picture | Colour, 0xRRGGBB, 128 as full |
|---|---|---|---|
| 1 | 1.3 | 0 | 808080 |
| 3.2 | 0 | 1 | 707070 |
| 1.8 | 0.3 | 0 | 708078 |
| 0.92 | 0.6 | 1 | 607860 |
| 0.72 | 0.95 | 0 | 687878 |
| 0.72 | 1 | 0 | 606050 |
| 2.4 | 1 | 2 | 505050 |
| 0.36 | 1.1 | 0 | 807070 |
| 0.92 | 1.2 | 1 | 608080 |
| 0.8 | 1.5 | 0 | 705078 |
| 2.4 | 2 | 2 | 507050 |
| 1.6 | 2.3 | 0 | 507878 |

The port draws no sun in the mirror and in what cars reflect; which view shows the third picture is open. [?] No capture by day has been compared yet. [?]

## 10. Open points

- The first of the common files (§2.3).
- Material flag 0x08, the last four floats of a sprite, the rest of the fog and light record.
- A comparison by day, in rain and on snow.
- When groups are loaded during a race. How sprites are left out: the port uses the group's distance of §9.5 for each kind. [?]
