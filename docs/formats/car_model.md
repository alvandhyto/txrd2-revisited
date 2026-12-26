# Car models (archive entries 42–2,866)

Changelog
- 2026-12-26: §8 the record's colour, with MAZIORA; §9f row 3; §10 the stickers' LUSTER; §12 the views around the car. Implemented.
- 2026-12-26: §10 "Paint": which body parts take the car's colour; the lamps never do.
- 2026-12-24: §4: where the walk starts, and a mesh's word 3; §6a: TEST's threshold is changed as a mesh is loaded.
- 2026-12-24: §10: the muffler's tips are where a backfire comes out.
- 2026-12-24: §4: the shared entry's part 1 is the sun's shadow.
- 2026-12-24: §10: the high brake lamp goes with the stock wing.
- 2026-12-23: §10: part 16 is the stock wing's soft shadow on the boot lid, now drawn.
- 2026-12-23: §9f: item 0 of a studio is the dome that carries the lights' highlights.
- 2026-12-23: §10 which lamp of a car lights what in a race, and its glow on the road.
- 2026-12-22: §4 the diffuse row's alpha is an opacity; §10 the GT WING's base is its shadow. Implemented.
- 2026-12-22: §12 the wheels' three views, drawn by ours.
- 2026-12-22: the headlamps' lit part and their glow drawn for the LIGHT list (§10), the GT WING, EYE-LINE KIT and LIGHT views
  (§12); the carbon tile repeats every 32 rows of a 128-row buffer (§6a), and meshes alpha-test only when TEST's compare isn't "never" (§6a).
- 2026-12-22: the studios a car reflects (§9f; entries 2,856–2,866 are not rims) and which pages use which; the muffler
  picture of the S-MUFFLER lists (§11) and the car picture of the other categories (§12), drawn for BRAKE, RALLY KIT, the
  carbon parts, MUDFLAP and CANARD, its cameras and studio checked against captures; the lamps' glow measured (§10).
- 2026-12-22: §10 maker logos and stickers traced and drawn, the logo sheet matched to a dump exactly; what switches the
  lamp parts on (off in the garage).
- 2026-12-22: mufflers traced and matched to two dumps (§10); brakes traced: disc, drum, caliper and its colour (§9e).
- 2026-12-22: six garage dumps of the IMPREZA measured: toe's sense settled and drawn, the "large turn" of the front
  wheels was an error of the old fit; the viewer camera's table read literally (floor, 0.9125) (§8, §10). Plate
  colours confirmed in the EVO IV's garage and race dumps; the race draws it lit (§10).
- 2026-12-21: number plate traced and composed (0x3988B0 table, 0x17CBA0), matched the garage dump exactly. GT
  WING corrected (stand blend height / 3, the record term's sign) and matched to the dump; §6a the mesh's GS
  registers and the blades' carbon tile; CARBON TRUNKLID; meshes alpha-test only when their TEST says so; the
  car's pose (0x362450): FULL AERO track, RIDE HEIGHT and camber drawn.
- 2026-12-21: §10 the garage record's tuned wheels (+0x2B…+0x30) drive the rim, its colour and its size.
- 2026-12-14: corrected against a GS dump of the NEW dealer (§9d): tyre parts 0 and 1 are two whole mirrored tyres,
  not halves; tyre meshes sample the whole picture; tyre mesh 0 is the inner wall; mesh 1 the lip ring. Brake
  library found: entry 2,576 (§9e).
- 2026-12-11: stock rims are rims 0–218 by car id, shop rims 219–273 [I] (§9c); size classes and wheel axes
  (§9b, §9d).
- 2026-12-11: wheel centres (locators 2–5 of the shared entry, checked against the car database), wheel
  description in the model build, rims are 274 distinct designs; stock rim choice still open (§9a, §9b).
- 2026-12-08: checked on cars 0, 1, 122 (a low-detail entry too) and 190 (RIDOX SUPRA, its own red livery in the
  atlas): all rebuild textured. The root record's offset varies (header +0x2C).
- 2026-12-08: entries per car id (11 for ids 0–189, 6 for 190–263), the data item is a run of TIM2 pictures
  without the file header, texture slots in the mesh records, UVs in 1/4096, the record sequence (part nodes and
  meshes); car 0 renders textured correctly (UVs checked by eye).
- 2026-12-08: first version: entries per car, the XVI0 item's header, the batch layout (VIF packets), vertex
  format, strip restarts. The body of car 0 rebuilds correctly from these rules (checked by eye). Part table,
  materials and textures are open.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

## 1. Entries [C for the sizes' pattern, I for the mapping]

Car ids 0–189 have **11** consecutive pack entries from **42 + 11 × id** (car 0: 42–52); ids 190–263 (tuner and
rival cars) have **6** from **2,132 + 6 × (id − 190)**, ending at 2,575. From 2,576 on other models follow (wheels
[I]).

**Id → entries [C, 0x186A70 → 0x315E10 → 0x178810]:** a car's *model number* comes from the table at 0x3C8290
(264 × two shorts, indexed by car id; the second short is used when setup byte +0x38 ≠ 0). Ids 0–189 give 2·id / 2·id+1,
ids 190–263 give 190 + id (380–453). 0x178810(out, model, mask) then picks entries:
- model < 380: base = 42 + 11·(model ÷ 2), variant = model & 1; model ≥ 380: base = 2,132 + 6·(model − 380), variant 2.
- Row of the table at 0x398BE0 (6 words per variant): variant 0 = {10; 1, 3, 5, 7, 9}, variant 1 = {10; 0, 2, 4, 6, 8},
  variant 2 = {5; 0, 1, 2, 3, 4}. out+0 = base + first word (the shared entry, always loaded); for each bit k of
  mask (k = 0–4) out+0x14+0x14k = base + word k+1.
So each car has **two body variants × five levels of detail** plus one shared entry; rivals have one variant.
Car 0: variant 1 = 42, 44, 46, 48, 50 (728 KB → 5 KB), variant 0 = 43 … 51, shared = 52. Which setup flag +0x38 is
(body kit? left/right drive?) is open [?]; the mask is the set of LODs to load [I].

Every entry is a pack (pack.md) of two items: an **XVI0** item (geometry, §2–4) and a **texture item** (§5). The 11 are the two variants' five levels of detail and the shared entry (above).

## 2. XVI0 item header [C for the bytes, I for meanings]

| Offset | Value | |
|---|---|---|
| 0x00 | "0IVX" "00.1" | magic and version (the tag reads XVI0 byte-reversed) |
| 0x10 | "LDMX" "00.1" | a model block (XMDL reversed) |
| 0x18 | "MRON" "00.1" | a NORM block |
| 0x20 | 1, 43 (0x2B) | counts [?] (43 for car 0) |
| 0x2C | 0xB0 (car 0), 0x30 (car 190) | offset of the root record; the first mesh record starts 0xE0 bytes after it [C on four cars] |

The records from 0xB0 include bounding boxes (car 0: x −1.81…1.97, y 0…1.26, z −0.98…0.98: metres, y up) and a
per-part table not decoded yet [?].

## 3. Geometry batches [C]

Geometry is PS2 DMA/VIF data for a VU1 microprogram. A section is a DMA chain of `cnt` tags ending with a `ret`
tag (id 6). Each **batch** (≤ 50 vertices) is:

1. `FLUSHE`, `NOP`s (the last one's immediate is the vertex count), `STCYCL 2,2`
2. `UNPACK V4-32 ×2 @0`: the batch's bounding box min (x, y, z, 1) and max (x, y, z), the last word a GIF tag
   (NLOOP = vertex count, EOP)
3. `STCYCL 1,4` (cl 4, wl 1): each vertex takes 4 qwords, then per vertex:
   - `UNPACK V3-32 @2`: **position** (f32 x, y, z)
   - `UNPACK V4-16 @3` (two texture coordinate pairs) or `V2-16 @3` (one pair): u, v as 12.4 fixed point [I]
   - `UNPACK V3-8 @4`: **normal**, signed bytes, length about 127
   - sometimes `UNPACK S-8 @5` with the unsigned flag: one byte per vertex. **With mesh flag bit 0 (0x1, 0x11, 0x51 …)
     this byte is the strip flag: 255 = no triangle (strip start), 254 = draw** [C: rim 2600 and car 0 render
     clean only this way]; other meshes have 255 throughout and use the y bit below.
4. `MSCNT` (run the microprogram)

**Triangle strips.** The vertices of a batch form triangle strips. Unless mesh flag bit 0 is set (above), a vertex whose position **y has bit 0 of its raw
float bits set** draws no triangle (the GS's ADC bit): a new strip starts with two such vertices. [C: every
strip break in car 0 carries it]

## 4. Records: meshes and part nodes [C for the layout, I for meanings]

After the header the item is a sequence of records; a mesh record's DMA chain ends with a `ret` tag, and the next
record starts in the following qword. Car 0 has 50 `ret` tags.

- **Mesh record**: word 0 flags (0x4D0, 0x450, 0x410, 0x50 …), word 1 a layer or material class (1, 0x11, 0x21,
  0x200), then two colour rows at **+0x10 and +0x20** (RGBA floats, e.g. 0.2 0.2 0.2 1 and 1 1 1 1: ambient and diffuse [I]; tyre rubber 0.1 / 0.15, rim metal 0 / 0.7–0.8, glass and dark trim (layer 0x200) 0.1 / 0, the 0x011 meshes all 0; `ModelMesh::colour`), a zero qword, GS texture
  settings (two blocks like `00800040 00000100 0000003C 0`, `0000000A 0 007FC00A 000007FC`, `00050000` [?]),
  counts (car 0's first mesh: 0x73D, 0x26 = 38 batches, 0xB31), the mesh's bounding box, then its DMA chain
  (§3).
  The diffuse row's alpha (+0x2C) is an opacity [C: the VU1 programs multiply a vertex's whole RGBA by the row and by a common
  factor]: 1 on nearly every mesh, 0.7438 on car 2's shadow pieces (floor, mirrors, wing), 0.4 and 0.628 on part 13 of cars 50 and 42.
- **Part node**: word 0 = 0x30 or 0x50, word 1 = a **part id** (1 … 0x39, rising through the file), word 3 = 3;
  the meshes that follow belong to it [I]. Records with word 0 = 0 or 0x11 also occur. Part ids are what select
  aero variants (bumpers, wings, …) [I]; which ids a stock car shows is set by the game's model code, not traced
  [?].
- **Pivot** (0x50 bytes) [C for the walk]: word 0 = 0, word 1 = the part id of the node that follows it (≠ 0), word 3 = 0;
  +0x20 a position. Car 0 has four, at the top rear (x −1.68, y 1.07–1.09, z 0) before parts 35, 40, 45, 50: the
  four groups 35–38, 40–43, 45–48, 50–51 are **rear wing variants** (their boxes sit there), not per-wheel parts.
  A mesh can also have word 0 = 0 — the pivot test needs word 1 ≠ 0.
- Word 3 of a mesh is a float: the strength of its reflection where the mesh names its own picture for that (prize_model.md §3).
- **Walk [C on all 454 models]:** start at root + 0xE0, after the whole car's own node at root + 0x60; node (word 3 = 3) 0x80 bytes, pivot 0x50, otherwise a mesh
  (0xD0 header + DMA chain to `ret`). Every model's item is consumed to within 0x50 bytes of its end
  (`decode_car_model`, test `car_models_and_paints_on_disc`).
- The first record (0xB0–0x170) is the model's root: counts 3, 43, 1, a type 0x30, an identity transform, 9, and
  the whole car's bounding box.

Drawing every batch of car 0 shows body, glass, mirrors, wing, underbody and wheel housings, with alternative parts
overlapping. Wheels aren't in it (entry 2,869 is the wheel colour table — car_db.md §3).

## 4b. Vertex colours [C 2026-12-14]

Some meshes (flags 0x100013 on the body and the shared entry) unpack a **V4-8 RGBA per vertex at VU address 5**
(the S-8 slot of other meshes). RGB is 0 or 1: bit 0 of R is the strip flag (1 = this vertex draws no triangle), as
the S-8 byte's is; A is 0–200: the see-through share of
the black layer, scaled at draw time (× 0.5 for the mirror shadows, × 0.4 for the floor shadow, from the RX-8's GS
dump). The shared entry's part 0 is the floor shadow (a plane, alpha 200 inside, 0 at the edge); part 1 is a shell of the
car's shape for the shadow that the sun throws (specs/race_camera.md §4) [C].

## 5. The texture item [C]

A run of **TIM2 picture headers with their data, without the TIM2 file header** (tim2.md): each picture's
TotalSize leads to the next. Some pictures are **header only** (sizes 0, e.g. 256×256 and 512×256): slots the
game fills at run time (reflections; slot 2 = the licence plate, filled with the shared entry's picture 2 [C 2026-12-14]). Car 0: 512×512 8-bit (the body atlas, painted white:
the body colour is applied by the game), empty 256×256, empty 512×256, 128×128 8-bit (lights), 256×256 8-bit
(badges, fuel cap, grille), empty 256×256, 128×128 4-bit (texture 6, used by the rear-deck parts 18/19/24/25).
Tyres and rims (§9) carry an ordinary TIM2 file with its header instead. `decode_model_textures` reads both;
every car's most detailed model and all 274 rims decode (disc test).

## 6. Texture slots and UVs [C for car 0]

A mesh record's GS block `00800040 000X0100 …` names texture **X = the picture's position in the texture item,
empty ones counted** (byte +0x46 of the record); a second such block (+0x76) names a second layer (the body: 2,
the run-time 512×256 sheet, the body stickers of §10). Texture coordinates are **u, v / 4,096** over the picture, v counted down from the
picture's first row (V4-16: two pairs, V2-16: one).

**Mesh flags and texture coordinates [C for every mesh of car 0, rim 0 and the four tyres]:** flag **0x40** set ⇔ the
geometry carries texture coordinates (meshes without it — 0x010, 0x011, 0x410, 0x10010, 0x10011, 0x10410, 0x10002 —
are untextured: their colour comes from the record's colour rows or the paint [?]); flag **0x80** (0x4D0) ⇔ two
pairs per vertex. The **first pair maps the base texture** (+0x46): sampled at triangle centres, 0 % of car 0's
body triangles land on the atlas's transparent background with the first pair, 19–99 % with the second. The second
pair belongs to the second layer (+0x76) [I]. Car 0's 0x4D0 meshes with layer words 1, 0x11 and 0x21 (second layers 2, 1, 0) are **different geometry**
(1,426 / 109 / 176 vertices on level 0; correction 2026-12-12 — they were read as passes over one mesh): all are
drawn. Untextured meshes with both colour rows black (parts 11–13 on car 0, layers 0, 0x40, 0x100) cover the cabin
openings and parts of the body. They have **positions only** (V3-32 plus the S-8 strip byte; no texture
coordinates, no normals) — ours draws them as a see-through dark tint (55 %) [I: tinted glass / shadow overlay].

**Tyre textures [I]:** each tyre entry (2,578–2,581) holds one 128×128 picture made of four 64×64 quarters (flat
grey, sidewall rings, two tread gradients), while its meshes name slots 0–3. Read as quarter n of picture 0, the
tyres render plausibly; the GS settings that would confirm it (TEX0 base pointer / CLAMP region) are not decoded
yet [?].


### 6a. The first layer's GS registers [C: model data; GS dump of the IMPREZA 2026-12-21]

A mesh header holds, after the texture block at +0x40, the first layer's ALPHA (+0x50), CLAMP (+0x58) and TEST
(+0x60) register values, as the game uploads them. TEST in the data: 0x50000 (no alpha test) on nearly every mesh,
including the GT WING stands (slot 6) and the lamp pictures (slot 3); 0x5080D (alpha test) on decals (slots 4, 5);
0x51001 (test always failing, colour only) on the lamp glows. The game sets the threshold to 0x40 as it loads a mesh with bit 0x200000 at +0x40 (0x1A38D0), which is why a dump has 0x5040D. The stands in the IMPREZA dump are drawn whole with
TEST 0x50000; ours alpha-tested them away (and the HKS SILVIA's clear tail lamps on slot 3) until 2026-12-21 (dump: ALPHA 0x0A, TEST 0x50000; the body atlas meshes CLAMP
REGION_CLAMP 0…511). The second layer's block repeats this at +0x70 (+0x80, +0x88, +0x90). The GT WING blades
(parts 30, 35, 40, 45 on the IMPREZA) have CLAMP REGION_REPEAT with u mask 31, u fix 0, v mask 31, v fix 64: the
game draws them from the shared entry's texture buffer (TBP 0x3360 in the dump, the licence plate at rows 0–63),
which repeats the 32×32 4-bit **carbon tile** — the shared entry's picture 0, placed at (0, 64) by its TIM2 header —
with that picture's own palette (CSA 1). Ours: a mesh whose CLAMP is REGION_REPEAT draws the shared picture placed at
(u fix, v fix), tiled. The mesh's u and v span the whole buffer, 32 × 128 texels in the dumps' TEX0, so v runs over the tile four
times as fast as u; ours used the tile's own 32 rows for v until 2026-12-22, which made the pattern four times too coarse.

## 7. Car 0's parts [first look]

Meshes before the first part node are the body and glass (texture 0). Part nodes 1–3 use texture 3 (lights),
node 8 texture 4 (badges), 7 and 9 the run-time pictures; nodes 18, 19, 24, 25 are four copies of a 700-vertex
mesh on texture 6 at the rear deck (x −1.73…−1.48, y 0.75…1.07: wing parts; earlier read as wheels, but the
wheels are separate models, §9c); nodes 35–38, 40–43, 45–48, 50–51 are the rear wing variants (§4 pivots).
Nodes are positioned at run time (their records hold identity transforms), and the stock selection of variant
parts is open [?].

## 8. Car setup and the dealer viewer [C addresses, layout partly ?]

**Car setup** (0x362110, a0 = setup struct, car id short at +8) [C]:
1. record = car db (0x186610)(id); 0x361A20 copies the record's base data into the setup (+0x160 …, +0x240 floats, +0x2C4 …, +0x370 …).
2. Paint 1 → setup +0x564 (0x2C bytes: 8 + 6×4 + int +0x584, float +0x588, int +0x58C):
   if setup +0x2B ≠ 0 → paint table record #(+0x2B) (entry 2,869); else car id 199 → built-in preset; else the car record's own colour at record +0x1BC8.
   **[C 2026-12-14] this is the wheel's colour**, not the body's: see car_db.md §3 (the body's comes from the dealer colours).
3. Paint 2 → setup +0x590 (same layout, +0x5B0/+0x5B4/+0x5B8) from index byte +0x2F the same way.
   Car 199's presets are constants in code (hue-like short 0x34 / 0x167, int 2/5, float 3.0) [I].
**The record's colour [C]:** +0 s16, +2 s16, +4 u16 hue, +6 u8 saturation, +7 u8 value.
- +0 ≥ 0: that dealer colour (car_db.md §3).
- +0 = −2, OPTIONAL COLOR: the dealer colour +2 with its colours 1 and 3 replaced by hue, saturation and value of +4.
- +0 = −1, MAZIORA: the painted meshes get their colour from each vertex's unit normal *n* in the camera's axes (z into the
  screen), of 128 = full: with s = |min(0, n_z)|⁵, red 40 (1 − s), green 40 (s + n_x⁴ + n_y⁴), blue 40 (1 − n_x⁴ − n_y⁴).
  So it changes as the car turns. What isn't the car's colour takes grey (hue 0, saturation 0, value 128).

**Model build** 0x362FE0(setup, object, 1) [C callers]: 0x362BE0 first, then per part 0x17F5C0, 0x3634E0, 0x363330, 0x362950, 0x1869B0/0x1869F0 — next to trace (part selection, LOD, node placement).
Callers of setup: many (race, garage, dealer…); 0x3670C0 calls both setup and build.

**Front-end car viewer** (vtable 0x3E4950) [C]: 15 entries of 16 bytes at viewer +0x64 (state int, …, +0xC handle);
entries 10–14 are the 5 dealer car slots. Kind 1 request (0x3649C0) fills, per slot k, a 0x14-byte record at viewer +0x21C + 0x14k
from a 6-byte slot (short a → +0x10, short c → +4, byte of b → +0x12) and sets the entry state to 1 (valid, c ≠ −1) or −1.
Handle flag bit 0x10 = loaded (0x3254F0); 0x365190 = "all loaded". Per frame (0x364E10): loaded entries draw via 0x364810 / 0x180CF0(handle+0x40) and 0x3242F0.
**Viewer requests [C for the stores, I for meanings]:** method +8 (0x364C20, a1 = kind 0–10, a2 = data;
jump table 0x3E05D0): 0 → 0x364AF0, 1 → 0x3649C0 (slots, above), 2 → one int into the five slot entries and
+0x280, 3 → +0x284, 4 → +0x2F0 (selected slot), 5 → re-request the selected slot's model (0x1809D0, size 0x30),
6 → +0x288, 7 → four ints to +0x28C…+0x298, 8 → four ints to +0x29C…+0x2A8 (the constructor 0x365310 sets
both to 0, 0, 256, 256: rectangles [I: viewport / scissor]), **9 → eight floats to +0x2B0…+0x2CC, 10 → eight
floats to +0x2D0…+0x2EC**. Requests go through **0x210020(kind, data)** (front-end context +0x88, only while
context +0x8C = 2). One sender (0x25CC10) passes the same block to 9 and 10 right after int rectangles for 7 / 8,
from run-time tables at 0x3DA440… — so 9/10 are float rectangles too [I], not the camera. Each frame (0x364810) these are
copied into the draw record (handle +0x40) with the rectangle as floats. The viewer lives at front-end context
(0x501498) +0x88; the NEW CAR DEALER (0x28xxxx) sends kinds 1–4 only; where its camera comes from is open [?].
**Viewer camera and lights [C for the tables, I for meanings]:** the viewer's setup method 0x365240 (vtable +0x10)
calls 0x156090(object + 0x10, **0x3CBFC0**) and 0x156260(object + 0x110, **0x3CC010**). Camera table: eye
(0, 1.65, 10), target (0, 0.53, 0) twice, up (0, 1, 0), then 33.0 (field of view in degrees across the
screen), 1.0, 0.9125 (vertical over horizontal focal length, in pixels of the 640×448 picture). **[C: GS dumps
2026-12-21, one camera fitted to six IMPREZA views]:** focal 1,080.2 × 985.7 px, ratio 0.9125; distance 10.000; the
eye 1.333 above the wheel centres, i.e. 1.65 above the floor with the 0.317 tyre radius (EVO IV: 1.344). So eye and
target are heights above the floor the tyres stand on, not above the model's origin. Light table (seven vec4, copied by 0x156260): ambient (0.53, 0.53, 0.53); directions
(−20, −100, −60), (30, −90, 20), (0, 0, 10); colours (0.5, 0.5, 0.5), (0.5, 0.5, 0.5), (0, 0, 0). A second set
follows at 0x3CC080 (ambient 0.4, …) for another viewer [?] (not the floor image: that uses the first set, mirrored). Ours uses them in `showroom_camera` and the raster's
lighting; with them, paint values read as /255 (not /128) give the screenshots' brightness.
**Turning [C]:** 0x363690 lowers the angle at viewer object +0x84 by 0x3B8EFA35 (π/720 rad, 0.25°) once per frame
(when +0xD0 equals +0xD4) and adds 2π when it drops below −π; it is set to 0 when the car changes.
Who creates the handles is still open [?] (no direct store found in the viewer; 0x365F60 is a similar method on another object).

**Paint in the model [C, 0x1869B0 / 0x1869F0]:** a 44-byte paint record holds two layers. Layer 1 colours at +8 + 4i,
layer 2 at +0x14 + 4i, each {short hue, byte saturation, byte value} — **HSV**; plus one byte per layer (+0x10 / +0x1C,
150 / 250 seen) [?: gloss]. The model gets 6-byte colours {hue, s, v, layer byte, 0xFF}. Paint 1 white:
(0, 0, 128), (40, 5, 130). Value 128 = full brightness on the PS2 [I]. The body atlas is white and is tinted with these [I].

**Model description (0x362BE0(setup, desc, flag)) [C stores, meanings ?]:** desc+0 = model number; +4 … +0xC part
choices from setup bytes +0x3D, +0x3E, +0x37, +0x1B…0x1D (combined), +0x39…0x3C (combined), +0x35/+0x36, +0x31, +0x34,
+0xBC (5 → 4, 6 → 3 when flag = 0); +0x74 6 bytes from setup +0xBD; stickers 2 × 5 from setup +0x7C (32 B groups of
5 × 6 B, flags at +0x1C/+0x20, colours +0x24 + 8k); +0x7A 16 maker logos from setup +0x6C (§10 "Stickers"); 9 colours (6 B each) at +0x8A via
0x1868B0 from setup +0xD0 (jump table 0x3D5AF0 per colour slot). These setup bytes are the tuning parts (aero, wing,
etc.) — map them against the shop strings next.

## 9. Other models after the cars: tyres and rims [C decode, I roles]

Entries 2,576–2,866 are XVI0 packs too, all decoded by the same walk (`txrd2rtool model`), with one addition:
**mesh flag 0x10000** = an extra block at header +0xA0 (16-byte head: byte size, type 2; then the data, e.g. 0xE0
bytes of u16 = 8 for 112 vertices) before the counts and box; the DMA chain starts 0xD0 + 0x10 + size after the mesh.
- 2,576 / 2,577: packs of two XVI0 items + a TIM2 (84 small meshes, 544 vertices) [?].
- 2,578–2,581 (~190 KB): **tyres** [I by shape].
- 2,582–2,855 (35–110 KB, one XVI0 + a 8.5 KB TIM2 each): **rims** [I by shape]. The sheared look was the strip flag (§3), now fixed. Rim 2600: part 0 = hub and spokes (4 meshes),
  part 1 = a copy [?], parts 2–10 = three sizes of ring mesh, three each (72 / 24 / 4 vertices; the last a flat
  quad, likely a spin blur [I]). The extra block holds one u16 per vertex: **8** for hub/spoke vertices, **520 (0x208)** for
  vertices on the outer edge — the ones the game moves to the rim's diameter [I].
Which rim a stock car uses is still to trace (§9b).
- 2,856–2,866: **studios**, what a car reflects (§9f).
- 2,871: the S-MUFFLER picture's mufflers and the titanium tips' colour picture (§11).

### 9a. Where the wheels sit [C]

The 0x50-byte records the walk calls pivots are **locators**: word 1 is their own id (not a part's), +0x20 a
position. In a car's **shared entry** (base + 10, or + 5 for ids 190+) locators **2–5 are the wheel centres**:
car 0 (entry 52) has (±1.185, 0.172, ±0.76) front and (−1.185, 0.172, ±0.765) rear, x forward, z across. The
spacing is the real car's: 2.37 m wheelbase for the Garaiya and 1.84 m for the Midget II, as in the car database
(car_db.md §2a). Across all 264 cars the locators agree with the database's wheelbase and tracks to 5 cm for 232
cars; the rest differ by up to 0.1 m in track (the model's wheels sit slightly in or out).

Two cars' data repeats a locator: car 57 has locator 3 at locator 2's position, car 245 has 2, 3 and 4 at the same
point. Locators 2 (a front wheel) and 5 (a rear wheel) are right on every car, so ours mirrors those two
(`CarModel::wheel_centres`). How the game itself places wheels on those two cars is not traced. [?]

The wheel centre sits at y ≈ 0.17–0.22 while the tyre radius is ≈ 0.3 m, so the ground is below the model's y = 0
(the suspension's ride height) [I]. Other locators in the shared entry: 7/8 near the rear bumper (exhausts [I]),
77/78, 82/83, 85/86, 91/92 at the front and rear corners (lights [I]); in the body entries 34, 39, 44, 49 sit
above the rear deck (the wing mounts [I]).

### 9b. Wheels in the car setup [C for the code, I for meanings]

The car database gives each axle a tyre and rim size (car_db.md §2a), copied into the setup (0x361A20 via
0x186890: record +0xBD4 front, +0x1360 rear, 0x5C bytes to setup +0x4AC… / +0x508…; rim inches at setup
+0x4FC / +0x558).

The model build (0x362FE0) fills a 5-byte **wheel description** per axle at model description +0xC0 / +0xC5
(0x362950, defaults from 0x17F660: 0, 5, 0, 0, 0):
- +0 and +3 from the rim size (inches as an int, jump table 0x3E0570): below 12 → 0 / 0; 12–22 → index 1–11 and
  class 0,0,0,1,1,1,2,2,2,3,3; 23 and up → 12 / 3. So the classes are ≤14", 15–17", 18–20", ≥21" (`wheel_size`).
  Four classes for the four tyre models 2,578–2,581 [I].
- +4 = setup +0x274 (front) / +0x284 (rear) minus 1, or 2 when that byte is 0; +2 the same from +0x276 / +0x286;
  +1 from setup byte +0x26 (0–3) when +0x25 is set, otherwise +0x275 / +0x285 minus 1, or 6.
These bytes are the tuning shop's wheel choices [I]: the text bank lists 11 wheel makers after NORMAL (strings
2,336–2,346: 5ZIGEN, YOKOHAMA, ENKEI, … Prodrive) and 55 designs after NORMAL (2,348–2,402: FIRE-BALL … GC-05F),
with "UP +n INCH" (2,404–2,405) for larger rims.

**The rims (2,582–2,855, 274 entries) are 274 different designs**, all about 0.25 m in radius (`rimstat`: vertex
counts and shapes all differ, no size series): rim sizes come from scaling the edge vertices (§9), not from
separate models. A parts loader (object at 0x3FADF0, built by 0x176A40, resource kinds at 0x3E2050: 0x177300,
0x177970 rims → 0xA16 + n, 0x177FD0 tyres → 0xA12 + n, 0x178250 → 0xA10 + n, 0x17C590) loads them by index
through the task system at 0x325xxx. Which index a stock car's wheels use is not found in code yet (§9c).

### 9c. Stock and shop rims [I]

274 = **219 + 55**: car ids 0–218 are the production, tuner and special cars (car_db.md §1), and the shop lists
**55 designs** after NORMAL (strings 2,348–2,402). So rims 0–218 would be each car's own stock wheel and rims
219–273 the shop's designs, in the shop's order. Checked by eye: rim 1 (car 1, the Midget II microvan) is a plain
pressed-steel wheel with a small hubcap, rim 0 (car 0, Garaiya) a ten-spoke alloy. Rival cars (219+) have no rim
of their own; which one they use is open. [?] `stock_rim_index` in ours.

### 9d. Wheel geometry [C for the numbers, I for the fit]

Tyres and rims are modelled around the axle along **z**, outer face toward −z. **Each entry holds several parts,
not one wheel** (correction 2026-12-12: earlier renders drew them all on top of each other):

- **Rim entries** [C for the geometry]: parts 0 and 1 are the same rim, **vertex for vertex**, at two sizes — part 0
  out to about 0.162 m, part 1 to about 0.249 m (rim 0; rim 1: 0.143 / 0.223 m). Parts 2–4 (72 vertices, the face
  again, r ≤ 0.165), 5–7 (24 vertices, 0.12–0.23 m) and 8–10 (one 4-vertex quad at the rim edge) are textured
  overlays [I: motion-blur discs for speed, three levels]. The size is therefore a **blend between parts 0 and 1**
  [I]: ours blends by the rim's half-diameter (rim inches × 0.0127 m) against the two parts' outer radii — a 17"
  rim (0.216 m) is 62 % of the way from part 0 to part 1; a 10" rim is extrapolated below part 0.
- **Tyre entries** [C for the geometry]: parts 0 and 1 are **each a whole tyre**, part 1 the mirror image of part 0
  (correction 2026-12-14, GS dump: the game draws one per wheel; each has its lip ring and inner wall on one face),
  radius 0.086 → 0.215 m, ±0.068 m across; parts 2/3, 4/5, 6/7 are the same halves with the other texture
  slots (2, 0, 3, 1) [I: sidewall variants]; parts 8–10 are low-detail versions (flat). The size classes differ in
  the bead radius (0.087, 0.087, 0.098, 0.110 m) [I: rim size range of the class].
- **Tyre meshes [C from the GS dump 2026-12-14]:** mesh 0 (black, no normals) is the inner wall, a cone from the bead
  on the outer face (r 0.087, |z| 0.028) to the inner face (r 0.127, |z| 0.068) and a ring out to r 0.215; mesh 1
  (rows 0.5) is the **lip ring** — it samples the light top-left quarter of the tyre picture and covers the rim's
  spoke tips; the last mesh is the sidewall and tread. All tyre meshes name texture slot 2 but their coordinates span
  the whole 128×128 picture. Earlier reading, kept for the record: in each half, mesh 0 (untextured, black colour rows) is the sidewall and the
  last mesh the tread, both from the bead (0.087 m) to 0.215 m; **mesh 1 (grey 0.5, texture slot 2, 0.087–0.147 m)
  is the rim barrel** seen behind the spokes (without it the wheel looks hollow — user comparison with the real
  game, 2026-12-12). Rim mesh 0 (black colour rows) is a backing ring, mesh 1 the face/spokes (0.7), mesh 3 the lip
  (0.8).
- **Fit [C for the RX-7's 17″ wheel from the GS dump, I as rules]:** see dev/RENDER3D.md "Wheels from the GS dump":
  rim tips at 0.0130 m per inch, rim not stretched across and 0.029 outboard; lip ring moved out by rim radius −
  0.1307; sidewall linear from the ring to the tyre radius, ×(width / 0.139) across. Earlier fit: the bead goes onto the rim radius (inches × 0.0127 m), the tread onto the database tyre radius,
  across to the database width; the barrel ring is scaled to end at the rim radius; the rim is the 0/1 blend.
  The game's own rule (the 520-flag vertices) is not traced. [?]

### 9e. Brake library: entry 2,576 [C decode; C for the RX-7's choice from the GS dump; I as rules]

Entry 2,576 (and an identical 2,577) is a pack of three items: an XVI0 model, the same model mirrored across (z
negated), and a TIM2 with three pictures: 128×128 8-bit (gold caliper with a maker's logo, black caliper, drilled
sport disc, plain stock disc, in quarters), 64×64 4-bit (an orange ring: the hot-disc glow) and 64×64 4-bit (a dark
disc: the back face). Every part is one flat textured mesh around the wheel axle (z):

| Parts | What | Detail |
|---|---|---|
| 0–31 | calipers, 4 sizes × 8 | per size s (parts 8s…8s+7): gold upright, gold angled, black upright, black angled, each ahead (even) / behind (odd) the axle; offsets 0.099, 0.118, 0.137, 0.156 from the axle; one quad at z −0.006 |
| 32–83 | discs, 13 sizes × 4 | per size d (parts 32+4d…): plain stock, drilled, back face (picture 2), hot glow (picture 1, flag 0x100000 additive); each a square of half-side 0.115 … 0.190 (corner radius 0.162 … 0.269), two faces at z 0.010 / 0.020 |

What the game drew for the RX-7 (17″ rim) at the NEW dealer: per wheel the **stock disc of size 6** (part 56, corner
0.216 = the rim radius) and the **black caliper behind the axle** of size 1, upright at the front (part 13) and
angled at the rear (part 15); the disc 0.03 and the caliper 0.013 inboard of the wheel centre. 

**The choice [C: 0x362950 fills five bytes per axle, 0x181C90 draws them; matches the dumps of the RX-7, the EVO8 and the
tuned IMPREZA]:** from three bytes of the car record, +0x114 … +0x116 front and +0x124 … +0x126 rear, and the car's own rim
size (a bigger shop rim doesn't change the brakes):
- size = whole rim inches − 11, held to 0 … 12; caliper size 0 for sizes 0–3, 1 for 4–6, 2 for 7–9, 3 for 10–12.
- first byte: 0 = drum (part 32 + 4 · size + 2 and no caliper), 1 = plain disc (+ 0), 2 = drilled (+ 1).
- second byte: 1–5 = the big caliper in palette 0–4 (gold, red, blue, green, black), 6 = the plain caliper. When the
  garage record has a brake part (+0x25, its level, not 0), the maker +0x26 decides instead: 0 black, 1 red, 2 gold,
  3 blue.
- third byte: 1 = ahead of the axle, 2 = behind it.
- caliper part = 8 · caliper size + (plain ? 4 : 0) + 2 at the rear + (behind ? 1 : 0).
- the hot glow (part + 3) is added while the brake's heat isn't 0 (driving; not drawn by ours).

Check render (2026-12-11, `analysis/tools/trender.py`, our files only): car 0's level-2 body (entry 46) with rim 0
scaled by 0.87 and tyre 2,579 (class 1) scaled to the database's 0.302 m × 0.215 m, at the four locators: the
wheels sit in the arches and touch a common ground plane. Not yet right: the tyre and body textures need the
game's material rules (alpha as paint mask on the body, tyre colour from the vertex/GS settings), so the tyres
look white and the body shows its mask pattern. [?] **Resolved the same day:** the speckle was the check renderer
sampling the OBJ's flipped v, plus untextured meshes and the 0x11/0x21 passes drawn as textured; with those fixed
(`car0_wheels3.png`) body, lights, badges, rims and tyres render cleanly. Car 0's own colour is white (HSV 0, 0, 125),
so its untinted atlas is already right.

**Paint tint [I, check render only]:** mixing the layer-1 paint colour into the body atlas by the texel's alpha
(colour = texel × (1 − α + α × paint), paint = HSV with hue in degrees and s, v over 128) paints exactly the body
panels and leaves glass, vents, lights, grille and badges alone (`paint_pair.png`: car 2 at its own dark grey
V = 40, car 0 in a test red). The GS blend the game really uses (ALPHA register / vertex colour) is not decoded
yet, and the white rectangles some bodies show carry alpha 0. [?]

### 9f. Studios: entries 2,856–2,866 [C: loader and GS dumps unless tagged]

Entry 2,856 + id (0xB28 + id). Item 0 is a dome model about 10 m in radius (1,785 vertices) that adds
the lights' highlights in a race (specs/race_camera.md §6), item 1 a 256×256 picture, the first of the two sprites of the environment picture (RENDER3D.md §4). Entry
2,866 has no picture.

The front-end car viewer's request 2 picks a row of the table 0x3CC110 (12 bytes: id, then two floats):

| row | id | entry | floats | seen in |
|---|---|---|---|---|
| 0 | 1 | 2,857 | 0.5, 1.0 | GARAGE, PLAYER'S CAR, TUNE UP, the PARTS LIBRARY's car picture (§12) |
| 1 | 2 | 2,858 | 0.5, 1.0 | not seen |
| 2 | 3 | 2,859 | 0.5, 0.5 | NEW CAR DEALER |
| 3 | 5 | 2,861 | 0.5, 1.0 | DRESS UP SHOP, pages 6 to 8 [C: code] |
| 4 | 4 | 2,860 | 0.5, 1.0 | not seen (an earlier reading of the code gave it to the PARTS LIBRARY; two dumps there have 2,857) |

"Seen in" means that the picture in the dump's memory equals the entry's, with no difference. The senders 0x2F83D0,
0x2F8800 and 0x274610 choose row 1 instead of 0 when save byte +0xD14 is set (frontend.md §11 reads that byte as night [I]).
The S-MUFFLER picture uses 2,862 (§11). What the two floats do is open [?].

## 10. Tuning parts on the model [2026-12-21; C unless tagged]

The car setup the model build reads (0x362110 / 0x362FE0, §8) is the garage record itself (216 bytes, car id at +8).

**The car's pose (0x362450) [C for the code; ride height, the aero track and camber and toe drawn]:** the object it reads is the garage record with the car record copied from +0x160 (so +0x1C0 = car
+0x60, +0x378 = car +0x218 …) and each axle's wheel radius at +0x4D8 / +0x534.
- Each axle's height h = radius + 0.006 · RIDE HEIGHT (+0x62 front, +0x63 rear); the body is raised to (h_f + h_r) / 2
  and pitched by atan2(h_f − h_r, wheelbase). The wheels stand level, each at its own
  radius above the one floor. Ours does the same for cars shown and parked (`BodyPitch`, car_scene.cpp), keeping the
  model's axes; 43 stock cars have tyres of two sizes and pitch a little too, up to 3.7 cm over the wheelbase. On the
  road the physics places the body.
- Wheels at x = ± wheelbase / 2, z = ± (track / 2 + (record +0x38 ? car +0x224 / +0x228 : 0)): the FULL AERO body's
  wider track. Side 0 is at −z.
- Camber (degrees) = car +0x60 (front) / +0xA0 (rear) + 0.25 · CAMBER (+0x5A / +0x5B); toe (degrees) = car +0x64 /
  +0xA4 + atan((TOE / 2) / (2000 · radius)) · 180/π (TOE +0x58 / +0x59 in mm). Stock: −1.0° front, −1.667° rear on every
  car checked. Each wheel's matrix is turned by them (0x141A50 then 0x141970; side 0, the −z one, with both negated) before the
  body's inverse is applied. **Senses [C: the four wheels' axles in six GS dumps of the IMPREZA, 2026-12-21, tyre
  vertices rebuilt in 3D from their depth, residual 0.2 mm]:** camber measured −1.00° front / −1.67° rear (record
  −1.0 / −1.667), negative = the wheel's top leans toward the car; toe measured +0.03° / +0.07° (record 0.023 /
  0.068), positive = the front edges point in. The SETTINGS sheet's OUT … IN labels agree. The front wheels are
  not turned in the car view: the large angle an earlier fit asked for came from its method (the far side uses the
  mirrored tyre, part 1).

**Wheels [C: 0x362110, 0x362FE0, 0x363330]:** per axle the record holds tyre +0x29 / +0x2D, a wheel record +0x2B / +0x2F
and "+n INCH" +0x2C / +0x30 (signed).
- Rim (0x363100): wheel record 0 → rim = the car's id (rival cars 219+ therefore use shop rims); otherwise rim = 219 +
  the wheel record's design (entry 2,869, record +0x28). Entry = 2,582 + rim (0x177970: 0xA16 + n).
- Colour (0x362110): wheel record 0 → the car record's own (+0x1BC8; car 199 a preset), else the wheel record.
- Size (0x363330): rim inches + n, tyre width + 0.01 n m, the tyre's outer diameter (2 · width · aspect + 0.0254 ·
  rim) kept, so the aspect shrinks.

**Model description (0x362BE0) [C]:** +0 = model number (0x186A70: record +0x38 FULL AERO picks the second body,
§1); +4 = +0x3D (LIGHT) and +5 = +0x3D ? +0x3E + 1 : 0, both only for the lamps' glow sprites ("Lamps"); +6 = +0x37 (EYE-LINE KIT); +7 = muffler (from +0x1B…+0x1D);
+8 = GT WING (+0x39 ? (+0x39 − 1)·24 + +0x3A·12 + +0x3B·3 + +0x3C + 1 : 0); +9 = +0x35 ? +0x36 + 1 : 0 (CANARD);
+0xA = +0x31 (RALLY KIT); +0xB = +0x34 (MUDFLAP); +0xC = plate type; +0x14 = (+0x32 == 1), +0x18 = (+0x33 == 1)
(CARBON BONNET / TRUNKLID); +0x74 the plate's six characters; +0x7A the sixteen maker logos (+0x6C …); stickers from
+0x7C ("Stickers").

**Lamp glow [C: 0x180E20, 0x183520 and two dumps of the LIGHT list; ours: `add_glows`, `place_glows`]:** archive entry 18: item 0 has the
sprites' shapes, parts 0–6, item 1 six 64×64 pictures with four palettes each. Part = +4, palette = +5: NORMAL is 0 / 0, LEVEL 3 is 3 / 1.
Half-sides 0.4478, 0.5373, 0.6269, 0.6269 m for parts 0–3. A sprite sits at a shared locator (77–80), moved 0.5 m toward the
eye and facing it, added at vertex colour 0.5. Its size is multiplied by the cube of (view direction · the car's length axis);
at 0 or less it isn't drawn. A minimum size holds far away.

**Body parts attached (0x179D60) [C]:** twenty slots, each the body record with that part id (0x1A35A0): 0, 52 if
+6, 8, 14, 1, 2, 3, 55, 56, 51 if +0xA, 3 + (+9) if +9, 7, 10 if +0xB, 12, 11, 13, 9, the blended GT WING stand (+0x604
+ 32 · level of detail; 0x17A1D0), 57 if +8 else 17, 57. The MUDFLAP's first mesh gets its diffuse row from the table at 0x398BB0:
1 (1, 1, 0) YELLOW, 2 (0, 0, 1) BLUE, 3 (1, 0, 0) RED — the shop's order (strings 2,482–2,484).
On car 69 (body 802): 51 = roof vent and two antennas, 52 = the eye-lines, 4–6 = the canards, 10 = the mud
flaps, 15 = the stock wing, 17 = a 4-vertex light-texture quad on it, 18/19/24/25 = GT wing stands, 30–48 the GT
wing blades, 50 a GT wing base, 57 by the mirrors.
**Paint [C: 0x178F10, 0x17D370]:** the colours go over some of those twenty slots only, by the meshes' layer bits: parts 0, 52, 55,
56, 51, the canards and the GT WING's slot (17). The others keep their own rows even where a mesh has a paint bit: 8 (badges),
14 (the lamps), 1–3, 7, 10, 12, 9, 17, 57; parts 11 and 13 get the glass's colours (layers 0x40, 0x80; 0x100). It matters on the cars whose
lamps are marked layer 1: the CIVIC SiR II (car 9), INTEGRA, 180SX, PULSAR, some RX-7s and others. Ours painted those until 2026-12-26, so
a black CIVIC had black lamps. Parts 15 and 16 aren't in this list; ours paints them by their layer [I].
**Mufflers (0x362BE0 desc +7, 0x17AD20) [C; checked 2026-12-21: vertex distances in the GS dumps of the IMPREZA (parts 13 + 19)
and the EVO IV with FULL AERO (27 + 33) agree within about 0.1–0.2 mm]:** m = +0x1B (level) ? 1 + 6 · +0x1D + 2 · +0x1C + (+0x1B ≥ 4) : 0.
The models are in the **shared** entry. m = 0: part 6, the stock exhaust. Otherwise, with t = (m − 1) div 2 (TYPE 1–9 =
0–8): the pipe, part 13 + 7t, and the tips, that + 5 below level 4 and + 6 from level 4 (the same shape with more
vertices). The four parts after the first (+1 … +4) are locators at the tips, for the stock exhaust too (7 … 10); a backfire's flames come out there (specs/race_effects.md). The pipe and tip meshes with normals carry a
V4-8 colour per vertex (the burnt blue and purple); drawn colour = stored × (0.53 + the two lights), no texture and no
environment pass [C: same dumps]. The inside has no normals and is black.
Other shared parts attached (0x17A070): 0, 1, 76, 81, 84, 89, 90; the last five are additive lamp pieces (front 76
and 81, rear 84, 89 and 90 by position), drawn only while their lamp is on ("Lamps").
**GT WING (0x17A1D0, 0x17E6B0) [C; checked 2026-12-21 against the IMPREZA (car 110: type 4, centre stand, height 3,
end 1) in a GS dump of the garage CAR LIST: a projective fit of the dump's 698 stand vertices to our stand gives
0.015 px mean error, and of its 367 blade vertices to our blade 0.023 px]:** w = +0x39 ? (+0x39 − 1)·24 + +0x3A·12 +
+0x3B·3 + +0x3C + 1 : 0. No wing → parts 15 and 16, the stock wing and its soft shadow on the body, made
like the base 50 below (322 of the 325 models with a part 16; the night dump draws the EVO IV's, alpha 82 and 63 of 128). A wing of type k = +0x39 − 1:
- blade 30 + 5k and its variant blade + 1 + (+0x3C) (the end plates 31–33 …), the base 50, and a stand made by
  copying part 18 (+0x3A = 0, two side stands) or 24 (= 1, a centre stand) and blending its vertices toward 19 / 25
  by f = (+0x3B) / 3 (0x17A684 … 0x17A6E4; 0x17E6B0: v = (1 − f)·first + f·second, then the copy's box is
  recomputed). Height 3 is the second part itself (the shorter stand);
- the blade and its variant are moved up by (the blended stand's top y − the first stand's stored top y); for types
  3 and 4 on the centre stand (w ≥ 49) the game also adds (the blade's lowest y − record (34 + 5k).y) when the model
  has a record with that id (0x17AB9C … 0x17ABB0). IMPREZA: −0.097 − 0.045 = −0.142, as in the dump;
- the base is the wing's soft shadow on the body (black, vertex alpha 0–127); its meshes' diffuse alpha (+0x2C) is set to
  0.65 + 0.35 f, so the shadow is fainter under a taller wing;
- the blades (30, 35, 40, 45) are drawn with the shared entry's carbon tile (§6a), not the body atlas.
Correction 2026-12-21: f was given as 2 · height / 3 and the record term with the opposite sign; both were wrong.
Every GT WING in the save has +0x3B = 3 and +0x3C = 1.

**CARBON BONNET [C: 0x362BE0, 0x178F10; GS dump of the EVO IV in TUNE UP 2026-12-20 with the analysis tool
`txrd2rtool vram` on the dump's GS memory]:** desc +0x14 = (record +0x32 == 1). The bonnet is the body mesh with layer
0x11 (the trunk 0x21); it carries two texture-coordinate pairs and a second picture slot (+0x76: 1 on the EVO IV). The
game fills slot 1 with **archive entry 16** (a 256×256 8-bit carbon weave with two mipmaps; VRAM 0x35C0 matched it
texel for texel) and draws the mesh with the second coordinates: an opaque textured strip, modulated, alpha test ≥ 0x40,
then the usual environment pass. Vertex colours in the dump ≈ 0xB1 / 0x80. **CARBON TRUNKLID [C: 0x362BE0, 0x178F10, model data; not yet seen in a dump]:** desc +0x18 = (record +0x33 == 1).
0x178F10 colours the layer 0x10 meshes (bonnet, when desc +0x14) and the layer 0x20 meshes (trunk, when desc +0x18)
from the same colour slot, desc +0xA2 (the other slots: +0x8A, +0x90, +0x96, +0x9C for layer bits 1, 2, 4, 8 and
+0xBA for 0x200). The trunk mesh's second layer names no picture (+0x75 = 0) and repeats the shared buffer's carbon
tile (CLAMP REGION_REPEAT at (0, 64), §6a) where the bonnet's names slot 1 (+0x75 = 1, +0x76 = 1). Ours draws both
with their second layer; the reflection over it keeps the paint texture's strength (see "Stickers", drawing).
Open [?]: what desc +0xA2 holds (from setup +0xD0 via 0x1868B0) ; COLORED (= 2) leaves desc +0x14 / +0x18 at 0, so the panel stays painted [C], whether it
changes anything else is not traced.
**Number plate [C: 0x362BE0, 0x1788E0, 0x17B130, 0x17CBA0; checked on the EVO IV's plate in the garage GS dump of
2026-12-21: 0 of 4,096 bytes differing]:** desc +0xC = record +0xBC, except that when the model build's third
argument is 0 (unlit) types 6 and 5 become 4 and 3; desc +0x74 … +0x79 = record +0xBD … +0xC2. Type 0 keeps the
car's own plate (the shared entry's picture 2; the IMPREZA's "STi" and the HKS ALTEZZA's plates in the dumps are those
pictures byte for byte). Any other type indexes the 32-byte table at 0x3988B0: archive entry of the **background**
(128×64 4-bit), archive entry of the **font sheet** (240×160 4-bit: 12 × 5 cells of 20×32 — 0–9, A–L, M–X, Y Z,
then − + / X ¥ @ # $ · ? & %; cells 10 and 11 are blank), palette, threshold, x, y, cell width, cell height:

| type | bg | font | pal | thr | | type | bg | font | pal | thr |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 24 | 21 | 3 | 15 | | 10 | 41 | 21 | 0 | 15 |
| 2 | 33 | 21 | 0 | 15 | | 11 | 25 | 21 | 0 | 15 |
| 3 | 35 | 21 | 1 | 15 | | 12 | 26 | 21 | 2 | 15 |
| 4 | 37 | 21 | 2 | 15 | | 13 | 27 | 21 | 2 | 15 |
| 5 | 36 | 22 | 0 | 2 | | 14 | 28 | 21 | 2 | 15 |
| 6 | 38 | 23 | 0 | 2 | | 15 | 29 | 21 | 0 | 15 |
| 7 | 32 | 21 | 2 | 15 | | 16 | 30 | 21 | 0 | 15 |
| 8 | 34 | 21 | 2 | 15 | | 17 | 31 | 21 | 2 | 15 |
| 9 | 40 | 21 | 0 | 15 | | | | | | |

x = 4, y = 16, cells 20 × 32 for every type. The plate (0x17CBA0): start from the background's pixels; for each of
the six characters c (a font cell number, signed byte), copy the sheet's cell at ((20c) mod 240, 32 · (c div 12))
to (4 + 20i, 16), pixel by pixel, only where the sheet's slot is ≥ the threshold, keeping the slot number; then
palette slots threshold … 15 are taken from the sheet's palette *pal* (sheet 21 holds four 16-colour palettes).
In the garage the build is unlit (the EVO IV's type 6 drew as type 4) [C: dump]; the race passes 1 when a byte of
its setup is 1 [?: which; only a night race has been captured]. **Colours [C: GS dumps 2026-12-21]:** the EVO IV with
design 5: our unlit palette (background 204, 204, 204; letters 36, 67, 41) is in the garage dump byte for byte; our lit
palette (background 41, 41, 41; letters 1, 199, 81) and the whole lit picture are in the night race's dump byte for byte.
Design 6's palettes, lit or unlit, are in neither of these two dumps.
Correction: body entry 802 is car 69 (a SILVIA), not the EVO IV; the EVO IV is car 47 (body 559 with FULL AERO).

Ours composes the plate from the record (formats/number_plate.cpp).

**Stickers [C: 0x362BE0, 0x1785F0, 0x1787A0, 0x178CD0, 0x17B270, 0x17CF50, 0x176D30, 0x178F10; the logo sheet and the
second layer's GS state checked on the GS dump of a SKYLINE GT-R with logos and a CARBON BONNET, 2026-12-20]:** two
separate things.
- *Maker logos.* Record +0x6C … +0x7B (desc +0x7A …): sixteen signed bytes, −1 = none, else a picture number in archive
  **entry 19** (42 pictures, 128×32, 4-bit) for the nearest level of detail or **entry 20** (the same at 64×16) for the
  next; levels 2–4 have no logo sheet. The game lays them out in the body's empty picture slot 5 (256×256 / 128×128,
  8-bit): logo i at column i mod 2, row i div 2, its pixels + 16 i, its 16 colours as palette entries 16 i …; a missing
  logo fills its tile with 16 i and clears those colours. Body part 9 (door, rear side window and screen decals,
  alpha-tested) shows the sheet. Our sheet and the GT-R's in the dump: 0 of 65,536 pixels and 0 of 256 colours differ.
- *Stickers.* Two groups of five: bonnet at record +0x7C, body at +0x9C; each sticker 6 bytes {u16 hue, u8 saturation,
  u8 value, s16 design, −1 = none}; the group's byte +0x1E holds one flag bit per sticker. In the description: bit i
  (bonnet) / 5 + i (body) of +0x1C, {s32 design, u16 hue, u8 s, u8 v} at +0x24 + 8 i (body from +0x4C), and +0x20 bit 0 /
  bit 1 for the groups' flags.
  Pictures: bonnet = archive **entry 16**, 0x17800 bytes per page, design d on page d + 1 (page 0 is the carbon weave); body =
  **entry 17**, 0x2C800 bytes per page, design d on page d. A page holds the design at falling sizes, each an 8-bit TIM2
  (bonnet 256×256 at 0, then +0x10800, +0x15000, +0x16800; body 512×256 at 0, then +0x20800, +0x29000, +0x2B800); levels
  of detail 0 and 1 both use the first, 2 and 3 the next ones (sizes at 0x398870 / 0x398890). A page is the whole panel's
  picture, so the design carries its own place on the car.
- *Composition* (0x17CF50), into the body's empty slot 1 (bonnet, 256×256) or slot 2 (body, 512×256), cleared to 0
  first, in the order carbon weave, sticker 1 … 5. A sticker has 48 colours from palette entry 48 i, colour 0 see-through;
  the weave 16 colours from 0xF0. A pixel whose colour number is past the piece's share takes the first colour of the share
  with the same RGBA. It is written where the sheet is still 0; over an earlier piece only if its alpha is ≥ 0x40.
- *Colour* (0x176D30, HSV at 0x1CBBF0 / 0x1CBDD0 in whole numbers: hue 0–359, s and v 0–255). Hue ≥ 360: the design's own
  palette. Otherwise, over its colours with alpha > 0, take the highest hue H, highest and lowest s and v; every colour's
  hue moves by (hue − H), greys first taking the hue of the brightest entry that has one; s moves by
  R · (s' − (max · 255 div R)) / 255 with R = max + 255 − min and s' the record's value, v likewise; both are clamped. So
  s' and v' are sliders: 255 lifts even the lowest entry to 255.
- *Drawing* (0x178F10, 0x19AA80, 0x19A680): the body's two-layer meshes (flag 0x80) get their second layer switched on
  (mesh +8 bit 0x10): layer 0x10 (bonnet) when there is a bonnet sticker or the weave, layer 0x20 (trunk lid) only for the
  carbon one, the others when there is a body sticker. The painted mesh is drawn first, then the same strip with the second
  texture coordinates and the sheet: opaque, alpha test ≥ 0x40, vertex colours plain lit greys whatever the paint [C: dump,
  0x9B–0xB1 over the black first layer of a carbon bonnet], and **frame alpha protected** (FRAME mask 0xFF000000), so the
  reflection pass after it still uses the paint texture's alpha. That mask is bit 0x08000000 of the second block's
  first word (+0x70); a group's flag bit clears it, and the sticker's own alpha then sets the reflection's strength.
  The shop calls it LUSTER and sets all five bits of both groups (specs/dress_up_shop.md §4). One bit of a filled layer is enough for
  the whole sheet (0x362BE0). Every record on the user's card has the flags at 0.
Not checked against a dump: a car with stickers of the two groups (the GARAIYAs on the user's card have one of each; no capture
of it yet).

**Lamps [C: 0x182600 with its table 0x3D5A80, 0x1814F0, 0x183520, 0x367940, 0x366CF0; GS dumps]:** a 64-bit word at the
start of the car's per-frame state (car +0x190) switches the lamp parts on:

| bit | shared part | body part | glow sprites at the shared locators |
|---|---|---|---|
| 0x1 headlamps | 76 | | 77–80 |
| 0x2 | 81 | | 82, 83 |
| 0x8 tail lamps | 84 | | 85–88, red |
| 0x40 | 90 | 17 | 91–94, red |
| 0x80 | 89 | | |
| 0x4, 0x100, 0x200 | | 1, 2, 3 | |

Bits 0x1 and 0x2 also raise pop-up lamps (state +0x308, 0 … 1). LIGHT (+0x3D, +0x3E) picks the glow sprites' model and
colour, not the lamp parts. The front-end viewer sets the bits by request (0x367940): kind 9 = 0x1, 10 = 0x2, 11 = 0x4,
12 = 0x40, 13 = 0x80, 14 = 0x100, 15 = 0x200. **In the garage every lamp is off**; the PARTS LIBRARY and parts shop pages
(0x2A3FB0, 0x2B47A0) switch kind 9 on while the LIGHT category is chosen and kinds 14 and 15 for WINKER TUNE, for the car picture
beside the list (§12). The dumps agree: the garage draws none of these parts, the night race draws 76 or 81 (the same shape)
and 84 or 90 (likewise). Part 76's own texture slot is empty and its CLAMP is REGION_CLAMP: the game puts the body's
lamp picture (slot 3) there [C: both LIGHT dumps, equal pixel for pixel]. The number plate is lit with the headlamps [C: 0x3670C0].
In the parts pages ours draws 76, the glow and the lit plate, for the LIGHT list.

*In a race* [C: 0x180E20, 0x183520; the night GS dump]: 0x1 low beam, 0x2 high beam, 0x4 side lamps, 0x8 tail lamps, 0x40 brake, 0x80
reverse, 0x100 and 0x200 the winkers; race_place.md §4 says when. Each has a level that goes to 1 and back by 0.4 a frame (0x1,
0x2, 0x4) or 0.2 (the others). The lit parts are added to the picture as strongly as their level; body part 17, the high brake lamp, has
no level and is on or off; it goes with the stock wing, so a car with a GT WING hasn't got it [C: 0x179D60]. By night the car is built with a lit number plate (0x13A284).

The glows are added after the wheels, hidden by what is before them, and leave no depth:

| | shape and colour | strength by day | at night | facing |
|---|---|---|---|---|
| 0x1, 0x2 | those of LIGHT, at half brightness | level × 0.5 | level × 1.0 | (− car forward · view forward)³ |
| 0x8, 0x40 | shape 6 (0.2521 m to each side), red 0.5; on car 409 (0.2, 0, 1) | level × 0.5 | level × 0.6 | car forward · view forward |

The size is that of the shape × facing × max(1, 1 + 10 · depth / draw distance), nothing when facing is 0 or less. A glow stands
parallel to the picture, 0.5 m nearer to the eye than its lamp, and is turned by atan(height above the view's middle / depth):
below the middle clockwise. In the dump the size is 1.274 for 1.27, the turn 10.6°. Ours leaves out car 409's colour.

Ours draws, for a garage car: the exhaust, 0, 7–9, 11–16, 55–57, the traced options, logos and stickers.

## 11. The S-MUFFLER picture [2026-12-22; C: code and three GS dumps unless tagged]

Page 23's muffler lists (states 0x10–0x13) show one muffler to the right of the list, through a viewer of its own (methods
0x3E4920: request 0x364030, frame 0x364210, setup 0x3645C0, start 0x364790). Its requests: 0 view, 1 design, 2 titanium,
3 visible, 4 camera back to its start. It does not turn and has no floor, shadow or floor image.

**Models:** entry 2,871, a pack. Item 0 holds the mufflers of most cars; item 1 those of the 25 cars that 0x31C3E0 names (ids
6, 12, 21–24, 27, 28, 36, 38, 41, 93, 100–102, 127, 128, 134, 160–163, 179, 181, 185) [I: transverse engines]. Each
has 18 parts: part = 2 · (TYPE − 1) + (1 for levels 4 and 5, titanium). Item 2 is a 256×256 picture, the titanium tips' colours.

**In the parts list** the picture is TYPE 1 whatever the car wears, titanium for a level 4 or 5 row; in the design list it
is the cursor's TYPE.

**Camera** (table 0x3CC460, the same form as §8): eye (0, 0.6, 2.9), target (0, −0.05, 0), 35° across, vertical 0.9125 of
the horizontal focal length, picture centre 120 px right of the screen's. Then 0x154560 applies a pitch, a yaw, a move
toward the target and an offset (tables 0x3CC4C0, 0x3CC500): item 0 pitch 0.1, yaw 1.0, forward 1.1, offset
(−0.25, −0.05); item 1 pitch 0.1, yaw 0.7, forward 0.2, no offset. Item 0's vertices land within 0.063 px of the dump's
(median 0.046). No dump shows item 1.

**Light:** ambient 0.2 and two lights of 1.0 along the car viewer's directions (§8). The titanium meshes with a texture
have half that vertex colour (fitted: 0.096 ambient, 0.496 and 0.497). The dark meshes (flag 0x10) fit an ambient near
0.06 instead of 0.2; why is open [?].

**Reflection:** studio 2,862 (§9f) at full strength, with the highlight picture (RENDER3D.md §4) at vertex colour 255 instead of
the car's 127.

Ours against the dumps, over the muffler's pixels: median difference 5 or 6 of 255, mean 8 to 10.

## 12. The parts pages' car picture [2026-12-22; C from the code and ten captures of car 45 unless tagged]

For the dress-up categories and BRAKE, page 23 (and the parts shop) shows the car wearing the chosen part, through a second
car viewer (methods 0x3E49B0: request 0x367940, frame 0x367D80, setup 0x368250). The part goes into a copy of the garage
record (0x187110, 0x298350).

**Requests:** 0 and 1 the record, 2 the studio (§9f), 3 the camera, 4 the view, 5 apply (non-zero: jump to the view's start, then
ease to its end; 0: ease from where it is), 6 and 7 flags, 8 rotation from the pad, 9–15 the lamps (§10).

**Cameras** (0x3CC150, 48 bytes each): 0 = the garage's (§8); 1 = the same with target height 0.45, 40° across and
the centre 120 px to the right.

**Views** (0x3CC1B0, 32 bytes each): pitch, yaw, forward and turn speed at the start, then the same four at the end. Speed 1 is
0.25° per frame. Each frame the difference shrinks by a tenth, the turn speed's by a twentieth (0x368720).

| part | camera | view | start pitch, yaw, forward | end pitch, yaw, forward |
|---|---|---|---|---|
| FULL AERO | 0 | 0 | 0, 0, 0 (speed 2) | 0, 0, 0 (speed 1) |
| BRAKE | 1 | 5 | yaw −π | yaw −π |
| CARBON BONNET | 1 | 6 | 0.4, −1, 0 | 0.15, −2, 2 |
| CARBON TRUNKLID | 1 | 7 | 0.4, 1, 0 | 0.15, 2, 2 |
| MUDFLAP | 1 | 8 | 0, 1, −1 | 0, 2, 2 |
| EYE-LINE | 0 | 9 | 0.4, −π/2, 0 | 0.05, −2, 2.5 |
| CANARD | 1 | 10 | 0.4, −1, 0 | 0.15, −2, 3 |
| RALLY KIT | 0 | 11 | 0, 0, 8 (speed 30) | 0.2, 0, 0 (speed 1) |
| WINKER TUNE | 0 | 12 | 0, −2.2, 0 | 0, −2.2, 0 |
| GT WING | 1 | 13 | 0.2, 0, 1 | 0.2, −π/4, 6 |
| LIGHT | 1 | 14 | 0.4, −π/2, 0 | 0, −π/2, 3.5 |
| wheels: both, front, rear | 0 | 15, 16, 17 | all 0 for 15; 0.1, ∓π/6, 0 for 16, 17 (speed 0) | the same |

The senders are 0x29FAB0 (camera 1), 0x29F7A0 (camera 0) and 0x29EF20 (wheels). When the car has loaded, 0x367700 moves
some views to the part: 9 by 0.5 in x; 12 by 1.0 in x with forward 4.0; 13 to the car's wing mount (x − 0.15, y − 0.4);
16 and 17 to the wheel (its x, 0.4 toward the middle of the car; y −0.38) with forward 5.

DRESS UP SHOP uses studio row 3, view 0 for the arrival, and the views 1 to 4, which stand still: yaw −π/2 the front, π/2 the rear, −π the left side, 0
the right side. Request 8, the pad: 0.020944 rad (1.2°) a frame on the yaw, and on the pitch from 0 to 0.3927 (22.5°) (0x367B2C). [C]

**Checked against GS dumps:** BONNET, TRUNKLID, CANARD, GT WING, LIGHT and RALLY KIT: the car's vertices fall within 0.06 px
of these cameras. The studio is 2,857 with no texel different (BONNET, RALLY KIT), and the highlight picture (RENDER3D.md
§4) follows the moving camera: 0, 1 and 2 of 16,384 texels off in the BONNET, LIGHT and GT WING dumps.
The GT WING's offset there: x −2.2083, which is locator 34 of the **second** level of detail (−2.0583) less 0.15; y 0.542,
0.134 less than that locator's height gives [?]. Ours lowers the camera by 0.128, measured from the two dumps, until the
cause is found. A lead: 0x367700 reads the mount from the car object (pointer +0x5B8, x +0x5C0, y +0x5C4), not from the locator itself.
The blades also come out too bright in ours: an even 147 of 255 with fine stripes in the game [?].

**Ours** (`CarView::start_view`, `part_view_camera`, `light_environment`): RALLY KIT, CARBON BONNET, CARBON TRUNKLID, MUDFLAP, CANARD,
EYE-LINE KIT, GT WING, LIGHT, BRAKE and the wheels; no capture shows MUDFLAP, EYE-LINE, BRAKE or the wheels. Not drawn: FULL AERO and
WINKER TUNE, which only the shop offers.
