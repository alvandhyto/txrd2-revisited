# 3D rendering (our implementation)

Changelog
- 2026-12-26: "What a course costs a phone": a picture of a course is one pass, and what isn't cut out has a shader without the alpha test. The pictures are
  the same to the pixel.
- 2026-12-26: "The shadow of the car's own shape", for GRAPHICS' SHADOWS.
- 2026-12-26: all that tyres throw up and leave behind (specs/race_effects.md §3 to §5): `effects_seen` makes the triangles, in batches by picture and
  blend, `GpuCourseRenderer::set_effects` uploads them. Marks are drawn under the cars, the rest over them. (It replaces `smoke_triangles` and `set_smoke`.)
- 2026-12-24: the smoke of sliding tyres (specs/race_effects.md §3): `smoke_triangles` turns the squares to a camera, `GpuCourseRenderer::set_smoke`
  uploads them, and they are drawn after the cars in the main picture and in the mirror, with the course's own shaders.
- 2026-12-23: the sun (formats/course.md §9.8): `sun.vert`/`sun.frag`, `CourseScene::sun`, drawn at the end of the main picture. How much of
  it is seen comes from a second, tiny picture: the same scenery drawn black into the 16 × 16 pixels around the sun, which the vertex shader adds
  up in the next picture. Unlike on the console, cars, lamps and people don't count in it, and the sun's place isn't rounded to whole pixels.
- 2026-12-23: the gates (formats/course.md §9.6): `CourseScene::models`, drawn after all groups in the main picture, the reflection and the
  mirror.
- 2026-12-23: the driver's mirror (specs/race_camera.md §7): `GpuCourseRenderer::draw_mirror` draws it from `RaceCamera::mirror()` as a
  picture of its own, which `CarRunMode` puts under the frame of the meters.
- 2026-12-23: a race's car reflects its course (specs/race_camera.md §6): `GpuCourseRenderer::draw_reflection` draws the small
  picture from `RaceCamera::reflection()`, `CarReflection` hands it to `GpuCarRenderer::draw_on_road`, and `car.frag` dims it and adds
  the highlights. A mirrored `CourseCamera` hides the other side of one-sided materials. The shader's unused mirror switch is gone.
- 2026-12-22: the headlamps' glow (`CarScene::glows`, `place_glows`): added sprites that turn to the camera, also in the floor
  image; `GpuCarRenderer::set_glows` uploads them when the view moves. `ModelUse::empty_image` fills a mesh's empty picture slot.
  Tiled meshes scale uv by the texture buffer's size, not the tile's.
- 2026-12-22: the PARTS LIBRARY's car pictures: `part_view_camera`, `CarView::start_view` (the camera's move) and
  `light_environment`, which rebuilds the environment picture when the camera turns; `GpuCarRenderer::set_environment` uploads it.
  The scene keeps its decoded studio picture for that.
- 2026-12-22: the floor image drawn as the game does ("Floor image" below): the whole car mirrored, lit alike, under a
  white veil from the disc. Our own dimming by height is gone. The floor is `CarScene::floor_y()`, where the car stands,
  not the scene's lowest point. The veil also brightens the floor beside the car, which had been too dark.
- 2026-12-22: the environment picture's highlight is computed as the game does (§4; the two-spot stand-in is gone) and the
  studio depends on the page: the garage pages had been reflecting the dealer's. `CarScene` carries its lights
  and `Camera3D::centre_x` moves the picture's centre, for the S-MUFFLER picture (`build_muffler_scene`,
  `muffler_camera`, `CarView::show_muffler`; car_model.md §11). The reflection ramp of 2026-12-12 is removed: that
  picture is the mufflers' titanium colours.
- 2026-12-22: maker logos and stickers from the garage record (formats/car_stickers.cpp, car_model.md §10): the logo sheet
  in body slot 5; the bonnet and body sheets as `SceneTri::overlay` triangles, each right after its painted triangle at
  the same depth. The GPU path needs nothing new: sticker pictures come after the body's, and its depth test lets equal
  depths through.
- 2026-12-22: mufflers from the garage record, with their per-vertex colours (`SceneTri::vcolour`; the car shader's
  diffuse input is no longer `flat`), and traced brakes: drums, caliper place and colour (car_model.md §9e, §10). Part 13
  is no longer drawn on stock cars.
- 2026-12-26: the body pitches when front and rear ride heights (or tyre radii) differ, with all wheels on the floor;
  before, the higher axle's wheels hung in the air (car_model.md §10 "The car's pose").
- 2026-12-22: toe drawn (stock + setting) and the car view's camera corrected: heights are above the floor
  (`CarScene::ground_y`) and the vertical focal length is the table's 0.9125 of the horizontal one on 448 lines
  (`Camera3D::y_scale`); cars had been about 2.3 % too tall. Checked against five IMPREZA dumps (car_model.md §8, §10).
- 2026-12-21: wheels follow the garage record: FULL AERO cars' wider track (car +0x224 / +0x228) and RIDE HEIGHT
  (first order, no pitch until 2026-12-26), and camber (stock + setting, sense checked on the IMPREZA dump).
- 2026-12-21: per-triangle alpha test from the mesh's TEST register (car_model.md §6a): the GT WING stands and the
  HKS SILVIA's tail lamps were cut away by our blanket alpha test on non-atlas pictures. Rims follow the same rule.
- 2026-12-21: garage cars with a NUMBER PLATE design get the composed plate in body slot 2 (formats/number_plate.cpp,
  car_model.md §10); always unlit for now. GT WING fixed and matched to the IMPREZA's GS dump (stand blend, blade
  drop, the blades' carbon tile from the shared entry; car_model.md §6a, §10).
- 2026-12-21: GT WING from 0x17A1D0 (blade, trim, stand blended by height, blade raised); `carshot` takes a card's
  garage car with TXRD2R_CARD=<card folder>:<position>.
- 2026-12-21: CARBON BONNET: archive entry 16 in body slot 1, layer 0x10 meshes on their second UV set (GS dump).
  Research tools: `txrd2rtool vram` (a texture from a GS memory image), `txrd2rtool garage` (a card's garage records).
- 2026-12-21: body parts from the traced attach list (0x179D60): RALLY KIT, EYE-LINE, CANARD, MUDFLAP (coloured),
  FULL AERO body; rims traced (0x363100: wheel record 0 → the car's own id) and +n″ widens the tyre (0x363330).
- 2026-12-21: tuned wheels from the garage record (`CarTuning`, car_model.md §10): per-axle wheel record and +n″;
  the garage, PLAYER'S CAR and TUNE UP pass the record; the viewer rebuilds the car when they change.
- 2026-12-20: **AE86 floor shadow**: on cars 143-150 the floor-shadow piece is stored with normals (flags 0x100012)
  and was taken for clear glass, so nothing was drawn. The floor-shadow pass now treats every coloured piece as a
  shadow layer (`ModelUse::shadow`) [I: drawn like the others; checked by eye on the TRUENO].
- 2026-12-14: **shadow strips**: in the V4-8 meshes with flag bit 0 the strip flag is the colour's bit 0, not the
  position's y bit; read from y, the floor shadows of some cars (GTO) came out as jagged stray triangles and others
  (MIRAGE ASTI) drew nothing. **Glass culled too**: the far side's windows, turned away, reflect up to twice as much
  and showed through the near glass as hard white patches. [?] window reflections at some angles still need a dump.
- 2026-12-14 (RX-8 dump, continued):
  - **Vertex colours**: meshes with a V4-8 unpack at VU address 5 carry an RGBA per vertex (car_model.md §4b). The
    flags 0x100013 pieces are black layers drawn see-through with that alpha: the soft shadows under the wing
    mirrors (bytes 20–44 → 10–22/128 in the dump: × 0.5) — drawn at an even 0.15 they made hard-edged dark shapes
    on the doors — and the floor shadow.
  - **Floor shadow**: the shared entry's part 0 (alpha byte 200 inside, 0 at the edge; × 0.4 → 80/128), black,
    z-tested, no depth write, not in the floor image, laid on the floor (its projection matches the dump at the
    tyres' bottom, not at its own y 0.02). Replaces the stand-in ellipse (kept for scenes without it).
  - **Back faces culled**: about half of each body mesh's triangles reach the GS in the dumps (the game culls faces
    turned away). Ours drew them all: through the glass the insides of the roof and pillars showed as harsh light
    and dark shapes (the "interior shadow"). Now a body triangle turned away by its winding is not drawn (the strips'
    winding agrees with the vertex normals on every body mesh of the EVO8: `TXRD2R_WINDING_STATS`); `TXRD2R_NO_CULL`
    turns it off. (A first version tested the vertex normals; it cut holes along the silhouettes as the car turned.) With it, the RX-8's rear
    window shows the dark cabin with the seats faintly, as in the dump; the RX-7's fit is unchanged (17.5).
  - Open [?]: the glass reflection streak is fainter than the game's (not measured
    again since the highlight is the game's, 2026-12-22).
  - **Tyre spikes**: the lip-ring branch of the tyre map is chosen by mesh, not by radius (the sidewall's bead
    vertices on its inner face took it), and the inner wall stays inside the tyre's inner face: both made thin black
    spikes under the car seen from the front or rear.
  - The 18–20″ tyre (entry 2,580) has a second lip ring (mesh 2, layer 2, r 0.098–0.119).
  - Research switches: `TXRD2R_TRI_OWNER` (which mesh each scene triangle comes from), `TXRD2R_BG` (carshot's
    background grey), `TXRD2R_PROBE_ENV`.
- 2026-12-14 (GS dump of the RX-8 at the NEW dealer; tyres of the RX-7, RX-8, GALANT and AE86 rebuilt in 3D from
  their dumps' depths and camera fits):
  - **Wheels across**: the tyre is centred on half the record's track (front / rear), not on the shared model's
    locator: game tyre centres 0.728 / 0.750 / 0.726 / 0.678 against half-tracks 0.730 / 0.750 / 0.728 / 0.681;
    the locators said 0.748 / 0.725 / 0.740 / 0.676 (the RX-8's wheels sat 2.5 cm inside the arches). Lengthwise
    and in height the locators match the dumps (lip-ring circle fits, 2 mm).
  - **Lip ring, rim and brakes follow the tyre width**: the lip ring's outer face is 0.0135 inside the tyre's
    (0.105 / 0.102 / 0.080 / 0.082 from the centre in the dumps; ours now 0.104 / 0.099 / 0.084 / 0.084); rim face
    0.047 + (width − 0.235)/2 outboard of the centre, brakes moved with it (the RX-7 is unchanged: 17.4 mean error).
  - **Exhaust**: the shared pipes are drawn as stored (black inside); the visible tip is the body's own. They were
    drawn as light metal: white discs.
- 2026-12-14: **licence plates**. Body part 7 (one quad at the front, one at the rear) names texture slot 2, a slot
  the game fills at run time with the shared entry's picture 2 (128×64 4-bit, black with the car's name) [C: the
  RX-8 dump's plate picture at GS 13152 has the same 4-bit pixels as the shared entry 448's picture 2]. No alpha
  test. Brightness: the dumps' plates are vertex colour 67–101 / 128 (AE86, GALANT, RX-7, RX-8) — neither the rows
  nor the viewer's lights explain it; ours uses 0.69 [placeholder].
- 2026-12-14 (five GS dumps of the tuning shop's wheel screen: EVO8 with TE37 "1"/"2", CE28N "1"/"2"/"3"):
  - **Wheel colours**: rims are coloured by a wheel colour record (car_db.md §3): the car record's own at +0x1BC8
    for the stock wheel, entry 2,869 for shop rims; rim layer-1/2 meshes and the tyre's lip ring take its HSV
    (value / 128), the environment strengths come from its two extra bytes. All five match the dumps' colours.
    `TXRD2R_WHEEL_COLOUR=<record>` draws a shop rim for research (its rim = 219 + the record's design).
  - **Wheels on the other side are turned 180°**, not mirrored: the TE37's "RAYS" decal read backwards.
  - Brake caliper colour. The brake picture has five 256-colour palettes; the EVO8's caliper is drawn
    with the second (red), the RX-7's and GALANT's with the first. What picks it: traced 2026-12-22 (car_model.md §9e).
- 2026-12-14 (GS dumps of the GALANT VR-4 15″ and AE86 14″ at the NEW dealer):
  - **Mirror fixed**: the camera's screen x was the left; the car was drawn mirrored (side lettering backwards). The
    dealer's yaw is now the game's angle as it is (§3).
  - **Rim mesh 0 not drawn**: the black run before each tyre in all three dealer dumps is the tyre's inner wall (it
    lies behind the brake disc and the rim dish, 25–47 depth steps). Between the spokes the game shows rim mesh 3
    and the brake disc; our black mesh 0 covered them.
  - **Lip ring environment 48/128** (GALANT, AE86, EVO8); the RX-7 dump has 64/128 [?].
  - **Two-tone paint**: body layer bit 1 takes the dealer colour's second HSV, bit 2 the third; those meshes carry
    magenta / green placeholder rows (the AE86 came out magenta and green) [C for bit 1: the dump's lower body is
    drawn with vertex colour 3–4/128, i.e. its black].
  - Rim size rule checked at 14″ and 15″: spoke diameter / tyre diameter 0.51 (AE86) and 0.546 (GALANT) in the
    dumps against our 0.539 and 0.565, the same ≈0.02 low reading as the RX-7 (0.672 against 0.687 fitted) —
    measured from pixel extents, so within 1 px; the rule holds [C to ±3 %].
- 2026-12-14: lamps and glass (section "Lamps and glass"): the body atlas is not alpha-tested; alpha test is
  "> 0x40"; lamp covers (layer 0x100) get no black layer; the software path keeps premultiplied alpha.
- 2026-12-14: wheel size rules checked on three more GS dumps (EVO8 in the tuning shop with the TE37 at 17/18/19″):
  rim blend 0.15 per inch from 13″; tyre ring and bead grow with the inches, tread fixed; disc by the stock size.
- 2026-12-14: GPU renderer for the dealer car (SDL_GPU: Vulkan / Metal), section "GPU renderer"; SDL 3.4.22; the
  car turns per game tick, not per drawn frame. Not yet run on a GPU by us (no GPU on the dev VM): first test on
  the user's Mac.
- 2026-12-14: tyre drawn without an alpha test [C: TEST 0x50000 on every tyre triangle in the RX-7 dump]. Its
  picture's lip-ring quarter has alpha 46/128, so the rims' and lamps' test (> 0x40) dropped the whole lip ring: the
  light ring round the rim was missing (most visible on 15″ rims, where the rim face is small; GALANT VR-4).
- 2026-12-14: tyre sidewall and tread without the environment pass (matte rubber, as the dump).
- 2026-12-14: brakes from the brake library (stock disc + caliper); tyre inner wall drawn; one tyre part per wheel.
- 2026-12-14: wheels rebuilt from the GS dump (section "Wheels from the GS dump"): rim size 0.0130 m/inch and no
  stretch across; tyre lip ring moved out over the spoke tips; tyre picture sampled whole (not by quarter); rim
  mesh 0 black. Untextured lit meshes now output their vertex colour at the GS scale (half of a white texel).
- 2026-12-13: **measured against a PCSX2 GS dump of the NEW dealer (RX-7 FD3S, car 35)**, section "Checked against
  the GS dump" below: camera, environment pass, glass, part selection. Our dealer car now differs from the
  dump's frame by 11.7 mean / 5 median (0–255) over the body pixels, from 57 / 35 before.
- 2026-12-12: the game's viewer camera and lights (car_model.md §8) replace ours: full-screen 4:3 view, eye
  (0, 1.65, 10) → (0, 0.53, 0), 33°; ambient 0.53 + two 0.5 directional lights; lighting in display space (no
  gamma), material rows × lights, paint value /255. Turning is the game's too (−0.25°/frame from 0 for each car, about the model origin). Still ours: the
  reflection stand-in (the game's run-time environment picture is not decoded) and the floor reflection/shadow
  (entry 2,871, a three-part "0IVX/LDMX/MRON" container loaded by the parts loader 0x1762C0, is a candidate for
  the showroom floor [?]).
- 2026-12-12: showroom framing matched by eye to the real-game screenshots (rectangle (20, 84, 600×340), distance
  1.65 × radius / view half-height); R1 tab hidden in the car step; torque unit written "kgm/" to fit its box.
- 2026-12-12: showroom: `raster_car_showroom` (mirror-floor reflection fading 0.38·e^(−3·depth), soft elliptic
  shadow, then the car) and `showroom_camera` (low front-left three-quarter view fitting the turning car).
- 2026-12-12: wheels rebuilt from the right parts (rim = blend of its two size parts, tyre = its two halves
  stretched to the rim and the database tyre); quality: 2×2 (dealer) / 3×3 (`carshot`) supersampling, bilinear
  textures, smooth normals, linear-light shading with a key light, fill, specular and a stand-in sky reflection on
  paint and glass, see-through glass pass; the 0x11/0x21 body meshes are drawn; run-time texture slots and the
  wing stands (parts 18, 19, 24, 25) are left out.
- 2026-12-11: the NEW CAR DEALER draws the highlighted car turning in its circle (`car_dealer_page.cpp`).
- 2026-12-11: first 3D path: `CarScene` (car assembled from the disc) and a software rasteriser; `txrd2rtool carshot`.

## What exists
- `render/car_scene.*` — `build_car_scene(vfs, db, car id, lod)` loads the car's level-of-detail entry and shared
  entry (car_model.md §1), decodes its textures, paints the body atlas with the car's own colour (record +0x1BC8,
  layer 1 colour 1; car_model.md §6 [I]) and adds the four wheels: stock rim (§9c [I]), tyre by size class, placed at
  the shared entry's wheel locators (§9a), scaled to the database's rim inches and tyre size (§9d [I]). Output is a
  flat list of triangles in model space (x forward, y up, z across) plus RGBA images.
- `render/soft_raster.*` — z-buffered (1/z), perspective-correct, bilinear-textured triangles, supersampled
  (`RasterTarget::resize(w, h, samples)` + `resolve()`), shaded per pixel in linear light: (texel or white) ×
  (ambient + diffuse × (0.6 key + fill)) + gloss × (specular + Fresnel-weighted sky); glass triangles in a second,
  blended pass without depth writes. Used for headless
  screenshots and tests; it is the reference the GPU backend has to match.
- NEW CAR DEALER: the scene is built when the highlighted car changes; each frame it is rasterised at output
  resolution (`Renderer2D::pixels_per_unit`) into the named streaming texture "dealer-car" and drawn over the
  rectangle (290, 70, 340×300) on the circle. Placeholders: `camera_for` (three-quarter view fitting the car's
  bounding sphere), 0.6° per frame turning, the rectangle itself. Headless check:
  `analysis/tools/dealer_shot.sh out.png [frame]`.
- `txrd2rtool carshot <iso> <id> <out.png> [WxH] [yaw] [lod]`.

- `render/course_sight.*` — `chunks_in_sight(...)`: which chunks of a group are near enough and not behind a hiding wall (course.md §9.5)
- `render/course_scene.*` — `build_course_scene(vfs, exe, course, variant)`: every triangle, picture, sprite and draw order of one course
  (formats/course.md), and `render/gpu_course.*`, which draws it: sky, far scenery, then the visible groups. The cars are drawn into the
  same pass by a callback, after the course's solid parts.
- `render/gpu_prize.*` draws a medal, shield or trophy (formats/prize_model.md §3), with shaders of its own that light the corners as the console does.
- `GpuCarRenderer::draw_on_road` draws a `CarScene` built with `loose_wheels`: body, wheels, calipers and shadow each have a place of their
  own (`PartPlace`), and the light is the course's (`CarLight`, specs/race_camera.md §4 and §5).

The settings that change how all this is drawn (resolution, samples, filter, distance, reflections, widescreen) are in dev/APP.md "Graphics settings".

## The shadow of the car's own shape
An addition of the port (2026-12-26), `src/render/gpu_shadow.*`: the original's shadow of the sun is a coarse shell with hard edges. SHADOWS at
ORIGINAL still draws the game's two models (specs/race_camera.md §4). Otherwise, for each car and picture:
1. `shadow_cast`: the car's solid and glass triangles, wheels too, are thrown onto the plane of the road, into a picture of that piece of it
   (512 x 320, VERY HIGH 1024 x 640, 4 samples). The places of the original's two shadows (`shadow_places`) say how, so the plane, the way of the light and
   the strengths are the game's. Red and green hold the sun's shadow, blue and alpha the one from straight above: whether something is there, and how low.
2. `shadow_soften`: both are softened, the more the higher the thing is that throws them, and put together. Smaller copies of the picture keep that
   smooth with few samples. The sun's is softer in dull weather. How soft is by eye.
3. `shadow_lay`: one rectangle on the road, tested against the depth like the original's.
Only the third step depends on the window's size. The shadow falls on the plane of the road alone, not on walls or other cars. The dealers and the garage keep the
game's soft sheet. If the device can't, the original's are drawn.

## What a course costs a phone
A phone's graphics chip (and Apple's in a Mac) draws a picture tile by tile, in memory of its own. Two things follow from that for `GpuCourseRenderer`:
- **One pass.** With several samples a pixel, a second pass over the same picture first writes all samples to memory, then reads them back: at 200 % on an iPhone 16 Pro Max
  some 240 MB each way with 4 samples. So the depth between the sky with the far scenery and the rest is forgotten by a triangle over the whole picture
  (`forget.vert`), not by a new pass, and only the finished picture leaves the chip.
- **No alpha test where nothing is cut out.** The chip skips what lies hidden behind solid things, but not if a shader could leave pixels out. `course.frag` is therefore built
  twice, with and without the test (`course_cut.frag` in `tools/build_shaders.py`).
- **Shadows.** `shadow_soften.frag` first looks at a tiny copy of the shape, which tells where there is nothing to soften: most of the picture.
On an M4 Mac at 2868 x 1320 with everything at its highest, one pass and the two shaders brought the graphics time of a night race from 4.6 to 3.5 ms (2026-12-26);
the resolution then costs the most, the finest shadow and the samples follow, and textures, distance and reflections next to nothing.
`--timing` (APP.md "Headless runs") measures it.

## Placeholders and known gaps (each also marked in code)
- Lamp parts are off, as in the game's garage (car_model.md §10 "Lamps"); part 16 is not drawn.
- A sticker group's "own reflection" flag has no effect yet (car_model.md §10 "Stickers"); the paint's reflection
  strength under carbon and stickers is taken per triangle, not per pixel.
- The stock plate's brightness is ours.
- No near-plane clipping (triangles behind the camera are dropped).

## Showroom shading changes (2026-12-12)
- Lighting: colour = texel × (ambient row × 0.53 + diffuse row × Σ 0.5·max(0, n·Lᵢ)); the ambient is no longer counted twice.
- Meshes without normals (flag bit 0) are drawn unlit: texel × diffuse row [I].
- Flag 0x100000 = added layer [I]: textured ones (lamp glows, parts 1-3 of car 0) add their texel; untextured ones with
  normals and black rows (parts 11/13: clear glass) add only the stand-in reflection.
- Run-time slot 5 holds the maker logos (windscreen banner, side decals), not a reflection: drawn since 2026-12-22.
- Tyres: inside the seam at 0.147 m (barrel ring, mesh 1) keeps the rim's proportions (scaled by rim radius / 0.162);
  only the tyre outside it is stretched to the database radius. Mesh 0 (black, no normals, across the rim face) is left
  out [I]. The barrel uses the model's own grey rows.
- Meshes with no normals, no texture coordinates and black rows (flags 0x001/0x011: part 12 and part 0 mesh 6 on car 0,
  tyre mesh 0) are left out [I]: drawn, they blacked out the cabin. Probably shadow casters or masks; not traced.
- Layer 0x200 is exterior trim (window rubbers, canards, antenna), not the cabin; it keeps its dark rows.
- Open [?]: the run-time reflection picture (slot 1, second UV pair on the 4D0 meshes) is not traced, so headlight
  reflectors and chrome still use the stand-in sky.

## Reflection ramp and speed (2026-12-12)
**The ramp was removed on 2026-12-22**: entry 2,871 is the S-MUFFLER picture's (car_model.md §11).
- Entry 2871 is a pack: two small models and a 256×256 colour ramp (white → cream → pink → blue). The ramp is taken
  as the run-time reflection picture [I]: glossy surfaces add it, picked by 1 − |n·v| (facing = white end, grazing =
  blue end), × (0.35 + 0.65 fresnel) × gloss × 0.45. Not traced; the stand-in sky remains for clear glass.
- Speed: both passes (reflection, car) are turned, projected, sorted (solid nearest first) and binned into 16-row
  stripes once per frame; stripes go round-robin to all cores; each pixel is shaded once per triangle and shared by its
  2×2 samples; clear/resolve only touch the area drawn this frame and the last. The dealer renders at most 2× the
  game's size (1280 wide) and scales up. `TXRD2R_BENCH=1 txrd2rtool carshot … 1280x960` times it (21.5 ms per frame
  on the 4-core VM, 67 ms on one core); `TXRD2R_THREADS` overrides the thread count.
- 2026-12-13: every flag 0x100000 mesh without a texture is reflection-only glass, also without normals (flags
  0x100013, car 1 part with white rows: was drawn unlit white on the door). Without normals it adds a faint even
  sheen (0.06) [placeholder].

## Fitted to the real-game screenshots (2026-12-13)
Method: `TXRD2R_SHOWROOM=1 txrd2rtool carshot <iso> <car> out.png WxH <yaw>` draws what the dealer draws; compared
side by side with the user's captures (RX-7 FD3S = car 35, CELICA GT-FOUR = 156, FAIRLADY Z 300ZX = 98) and measured
in boxes. `TXRD2R_PROBE=x,y` prints the shading terms of one pixel; `TXRD2R_WHEEL_DEBUG` the rim morph.
- **Paint is a vertex colour** [I]: it scales the colour rows of body-shell meshes (layer bit 0: 1, 0x11, 0x21); the
  atlas is not tinted (its alpha is not a paint mask: the RX-7's side texels are 0.54 grey with alpha 0.54, and the
  real car shows full paint there). HSV value / 255.
- **Lighting** [I]: colour = texel × row × (0.53 + Σ 0.5·max(0, n·Lᵢ)), clamped at 2.0 (the PS2 vertex-colour range);
  the +0x10 row is not added. Measured: RX-7 door ours (7, 31, 67) vs real (11, 34, 74); bonnet (13, 62, 135) vs
  (14, 69, 156). The reflection ramp is off (it washed the sides out); a faint even reflection (0.06 × gloss × sky).
- **Wheels**: the rim is stretched across like the tyre (by width / 0.136 m); unscaled, its face sat inside the tyre and
  the tyre's dark bead band covered the dish, so rims looked half size. The tyre sidewall starts at the rim radius.
  Rims keep their black no-normal lip mesh (drawn as metal).
- **Exhaust**: the shared model's parts 6 and 13 (the first of nine exhaust sets under the floor) are drawn as metal.
- Open [?]: rim colour per car (the real RX-7's rims are dark, the 300ZX's too); the Celica's red mud flaps (body
  pieces with grey 0.5 rows hanging behind the wheels: their colour source isn't traced); which exhaust set a car
  uses; the shared model's part 0 (a floor plane — likely the game's shadow) and part 1.
- Later the same day: glass tinted (clear glass passes 0.3 plus the reflection; the black no-normal body meshes are the
  dark tinted windows again, 0.7 dark — leaving them out showed a white cabin); faces are lit by their own
  normal (no two-sided flip: undersides lit white); the dealer camera fitted to the screenshots (eye 2.6 m up, aim
  0.40 m, 30° across — the table 0x3CBFC0 reading gave a flatter, higher, smaller car); part 10 (mud flaps) off until
  their option and colour are traced. Research switches: TXRD2R_EY / TY / FOV, TXRD2R_GLASS, TXRD2R_TWO_SIDED,
  TXRD2R_ALL_PARTS, TXRD2R_RAMP.

## Wheels, against the NEW CAR DEALER screenshots (2026-12-13, RX-7 FD3S car 35, CELICA GT-FOUR car 156)
Probed pixel by pixel (`TXRD2R_PROBE`), zoomed side by side:
- The black ring between the spokes and the tyre was the tyre model's inner band (mesh 1) drawn with the tyre's
  rubber texture in front of the rim's dish. That band is the rim barrel seen between spokes and lip: it is drawn as
  plain metal (no texture, its own 0.5 rows).
- The tyre's sidewall now leaves the rim at the lip (the morphed rim's |z| near its edge × the width factor) and
  widens to the tyre's width over the first 40 % of its height; stretched evenly, its bead stood 3-4 cm outboard of
  the lip.
- Rim and barrel colour rows × 0.65: the screenshots' rims measure ≈ 77 grey, ours were ≈ 118, now ≈ 80.
- The rim's facing is right (`TXRD2R_WHEEL_FLIP` puts the face inside: clearly wrong).
- Open [?]: the RX-7's bonnet shows two dark openings the real one doesn't (pop-up headlight area; the pivot parts
  ≥ 30 are rear-wing pieces, not lids — `TXRD2R_PIVOTS` shows them); the white Celica reads a little bright.

## Checked against the GS dump (2026-12-13)

Source: the user's PCSX2 GS dump of the NEW CAR DEALER showing the RX-7 FD3S (car 35, blue, 3,848,000 CP), front
three-quarter view. The dump holds every GS primitive of the frame with its registers, so the game's own vertex
colours, texture coordinates and blend modes can be read off and matched to our model's vertices (by atlas
coordinate and by projected position). Analysis scripts and outputs stay outside the repository. Tags as in the
specs: [C] measured from the dump, [I] inferred, [?] open.

### 1. Order of drawing (one frame)
1. The environment picture is built in a 256×256 target (§4), upside down, and the **floor mirror image of the car**
   is drawn with it. Then the floor's veil (next section), the picture is rebuilt upright, and the **shadow** is
   drawn: 70 black triangles, GS blend (Cs − Cd)·As + Cd, alpha 0–79/128. [C]
2. **Body textures**: texture × vertex colour (GS modulate, 128 = 1), no blending. The texture's alpha goes into
   the frame's alpha. [C]
3. **Environment pass over the same triangles**: Cs × Ad + Cd, i.e. scaled by the alpha the body pass just wrote.
   So the atlas alpha is the reflection mask (≈127 on painted panels), not a paint mask. [C]
4. Untextured meshes (trim, cabin shell), then their environment pass with a fixed vertex alpha: Cs × As + Cd. [C]
5. Glass: black triangles blended (Cs − Cd)·As + Cd, then their environment pass. [C]
6. Lamps and badges (alpha-tested), rims (environment at As = 64/128), tyres. [C]

### 1a. Floor image [C: the EVO IV's dump `…20261221154100` measured; the same veil in the SKYLINE GT-R's and the NEW dealer's]
- The car mirrored in the floor it stands on, **opaque**, with every pass of the upright car. The lights are mirrored too:
  the body's vertex colours fit the car's own light table (§2) with both directions turned over, median error 0.9 of
  255, and nothing depends on the height (the fog value is 255 throughout).
- Then **the veil**: the picture of screen entry 19,594 (256×256, white, alpha growing from 2 to 76 of 128 over its upper
  60 %, constant below), stretched over the whole width from row 224 to 416 with the ordinary blend. It covers the
  backdrop as well, so it also makes the showroom floor bright.
- Then the shadow and the upright car.
- Ours against that dump, the floor under the car: median difference 2 to 3 of 255 (16 to 23 before). The car's muffler
  differs there because the imported save is older than the dump.
- In the GPU path the fragment shader's mirror switch stays off: the caller turns the lights and the lookup's down axis
  over instead. The switch and its dimming can go when the shaders are next rebuilt.

### 2. Lighting [C]
The base-pass vertex colours fit **colour = paint × colour row × (0.53 + 0.5·max(0, n·L1) + 0.5·max(0, n·L2))**,
on the 128 = 1 scale, with an error of 0.3 steps over 1,788 vertices. The two lights are the viewer table's (car_model.md §8),
fixed in the world (the car turns under them; the dump's car is turned 127.7°). This is what the code already did.

### 3. Camera [C]
The viewer's table (car_model.md §8) taken literally: eye 1.65 and target 0.53 above the floor, 10.0 from the turn axis,
33° across (1,080 px at 640 wide), vertical focal length 0.9125 of the horizontal one on 448 lines. The first fit
(2026-12-13, eye 1.473 and target 0.371 in the RX-7's model space, one focal length) is replaced. `showroom_camera`
adds the car's floor height. Our yaw is the game's angle (the dump's frame: 127.7°). Until 2026-12-14 our screen x
axis was up × forward, i.e. the left: every car was drawn mirrored and the yaw had to be 180° − the angle to line
the (nearly symmetric) RX-7 up. Fixed to forward × up; the RX-7 fit is unchanged (17.4 vs 17.1 mean error on the
body) and asymmetric details now read the right way (the GALANT's side lettering).

### 4. Environment picture [C]
Each frame: clear, then two sprites added with GS Cs × As + Cd (vertex colour 127):
- the studio picture, item 1 of a studio entry (car_model.md §9f; 2,859 in the NEW dealer, 2,857 on the garage pages; TIM2 256×256, 8-bit, 32-bit palette whose alpha reaches 212: above
  0x80 it brightens), upright for the car (upside down for its floor image);
- the highlight, a 128×128 grey picture with two soft spots, stretched to 256×256, upside down for the car.

**The highlight is computed at run time**: a ball seen from the front. For texel (x, y): n = ((x − 63.5) / 64.5,
(y − 63.5) / 64.5) and the z that makes it unit length; r = the view direction reflected about n; value =
min(127, floor(127.5 · Σ max(0, r · Lᵢ)³²)) over the two viewer lights in camera space; black outside the ball. [C: equals the
picture in eight dumps except at most 2 texels of 16,384, off by 1, whatever way the camera looks.] The car viewer computes it with the
lights mirrored in the floor and uses that one for the car too; the muffler viewer doesn't mirror them.
`build_environment` and `highlight_picture` do the same (car_scene.cpp).

Re-drawing the dump's own body triangles with this picture reproduces its screenshot to a median of 3 (mean 9.9);
without the highlight 16; with the other orientations 23 or worse.

### 5. Environment pass [C]
- Texture coordinates: u = 0.5 + 0.497·nₓ, v = 0.5 + 0.497·n_y, with n the vertex normal in camera space (x right,
  y down). Exact on the body and the glass (error < 0.001). Clamped addressing, bilinear.
- Vertex colour (grey): min(255, 128 + 255·(1 + n_z)²), n_z toward the screen; facing the camera = 128 (×1),
  edge-on and turned away up to 255 (×2). Fit error 0.35.
- Strength: body textures × texel alpha; untextured trim (layer 0x200) 50/128; glass 85/128; rims 64/128.
  Meshes with flag 0x400 and normals get the pass [I: flag 0x400 = environment, consistent over all RX-7 meshes].
- Our code shades it per pixel from the interpolated normal (the GS interpolates per-vertex values): slightly smoother
  on coarse meshes.

### 6. Glass [C, one placeholder]
Clear glass (flag 0x100000, untextured, normals): black at 85/128 (layer 0x40, 0x100) or 110/128 (0x80, the rear
window), then the environment at 85/128. The no-normal 0x100013 pieces carry per-vertex alpha 0–63/128 in the dump;
its source is not traced, drawn at an even 0.15 [placeholder]. The black no-normal meshes with flags 0x011 (part 12,
part 0 mesh 9) are drawn solid (cabin shell), not as glass.

### 7. Parts [C for the RX-7, I for the rest]
Drawn: 0, 7–9, 11–15, 55–56 (55/56 are the closed pop-up lamp lids; without them the bonnet showed two holes). Not
drawn: 1–6 (lamp glows and trim variants), 10, 18–51. Applied to every car until the part selection in the model
description (car_model.md §8) is traced; the Celica (car 156) renders cleanly with it.

### 8. Still different from the dump
- The licence plate (a run-time texture) is missing.
- The white highlight on the bonnet's front edge was stronger than the game's (the dump re-draw showed the same excess);
  not measured again since the highlight is the game's (2026-12-22) [?].
- Rims: same mean brightness (≈80), a little more contrast than the game's.
- Speed: 41 ms per frame at 1280×896 with 2×2 samples (the per-pixel environment lookup costs a few ms).

## Wheels from the GS dump (2026-12-14)

The ragged rim outline was geometry, not aliasing: our spoke tips (bare points, the rim model has no edge of its
own) were exposed. In the game they run under the tyre's light-grey lip ring. Measured on the RX-7's front wheel
(rim 2617 at 17″, tyre 2579), rebuilding the dump's tyre vertices in 3D from their depth (1/q = camera depth,
error 0.0001) and matching them to the tyre model by texture coordinate; the spokes (untextured, no q) from the GS
depth value calibrated against the same (z = 32,487.7 / depth − 61.1, error 0.3). [C for this wheel, I as rules]

- **Rim**: the two size parts are blended so the spoke tips reach **0.0130 m per inch** (0.2212 at 17″; part 0 is
  then 13″). Across, the rim keeps its own depth (fitted scale 1.02) and sits **0.029 outboard** of the wheel
  centre. Fit error 2.3 mm. Mesh 0 (black rows, no normals) is drawn black: the dark between the spokes.
- **Tyre picture**: the tyre meshes name texture slot 2, but their coordinates span the whole 128×128 picture: the
  light top-left quarter is the lip ring, the ring lines and tread fill the rest. (We had squeezed each mesh into
  one quarter: the tyre came out black and the lip was lost.)
- **Tyre lip ring** (mesh 1 of each half, model r 0.087–0.147): moved out unchanged in shape by **rim radius −
  0.1307** (so it spans 0.173–0.237 and covers the tips), keeping its depth, moved out to meet the sidewall's bead.
  Fit error 2.4 mm.
- **Sidewall and tread** (r 0.147–0.215): linear from the ring's outer edge to the database tyre radius; across,
  ×(width / 0.139). Fit error 3.7 mm.
- Tyre mesh 0 (black inner wall, a cone from the bead to the inner face): radially with the lip ring, across from
  |z| 0.059 at the bead to 0.155 at the inner face (×width/0.235). Only tyre part 0 is drawn: parts 0 and 1 are two
  whole mirrored tyres (drawing both put the mirrored inner wall in front of the spokes).
- Environment: spokes 48/128 (untextured rule 50/128), tyre lip ring 64/128, centre cap none. The sidewall and tread
  get **no** environment pass: in the dump it follows only the lip ring's runs (tyre texels in the picture's top-left
  quarter), and they are lit dark (vertex colour median 14/128, 5–95 % 10–26, against 47 on the lip ring). We had
  given the 64/128 pass to every textured tyre mesh, which made the rubber shine.

**Untextured meshes [C, GS semantics]**: a triangle without texture outputs its vertex colour as it is, where
lighting 1.0 = 128; a textured one gives texel × colour / 128, so a white texel under the same light gives 255. We
had drawn untextured meshes as if white-textured: spokes, trim and cabin were twice too bright (the eyeballed ×0.65
on the rims was compensating for that, now removed). Rim brightness now matches the game's (99th percentile 144 vs
145).

- Brakes (2026-12-14): the brake library, entry 2,576 (car_model.md §9e): stock disc and black caliper per wheel,
  0.018 inboard of the library's depths. With brakes and inner wall, the RX-7's wheels measure mean 68 / 59 (front /
  rear rim) and 49 (tyre) against the game's 70 / 60 / 46.

## GPU renderer (2026-12-14)

Why: the software car took ≈40 ms a frame at 1280×896 with 2×2 samples (≈25 fps), and the dealer turned the car
once per *drawn* frame, so a slow draw also slowed the turn. Now the turn is per game tick (60 Hz), and where a GPU
is available the car is drawn by `GpuCarRenderer` (`src/render/gpu_car.cpp`).

- **Device**: `main.cpp` creates an SDL_GPU device (SPIR-V or Metal shaders) and SDL 3.4's GPU renderer on it, so the
  2D front end and the car share one device. The car is drawn into its own premultiplied-RGBA texture (4×
  multisampled, resolved) and handed to `Renderer2D::wrap_gpu_texture()`, drawn like any picture. Headless runs,
  `TXRD2R_NO_GPU=1`, and machines without a usable GPU keep SDL's ordinary renderer and the software car;
  `TXRD2R_SOFT_CAR=1` forces the software car on a GPU renderer (comparison).
- **Passes** (same as `raster_car_showroom`): 1. the floor image (the car mirrored), depth
  cleared; 2. the floor's veil (`veil.vert` / `veil.frag`), the shadow, then the car: solid triangles with depth write, then
  lamps and clear glass, then tinted glass, both blended src + dst × (1 − src α) (lamps write α 0, glass its tint).
- **Shading**: `src/render/shaders/car.frag` is `raster_pass()`'s per-pixel shading rule for rule (lights, untextured
  = 128/255, environment pass, glass, the placeholder gloss for meshes without the environment pass). The
  software renderer stays the reference: any change to the shading goes into both.
- **Shaders**: GLSL 450 sources in `src/render/shaders/`; `tools/build_shaders.py` compiles them with glslang
  (SPIR-V) and SPIRV-Cross (Metal source, entry `main0`) into `shaders.inc`, which is checked in, so building needs
  no shader tools. Resource sets follow SDL_gpu.h (vertex uniforms set 1, fragment samplers set 2, uniforms set 3).
- **Resolution**: the window's own (up to 4× the game's 640 wide), where the software path stays capped at 2×.

Known gaps: not yet run on a GPU here (the dev VM has none); the first runs are on the user's Mac (Metal). Things to
look at there: the picture's orientation (Metal and Vulkan NDC are taken as y up), lamps and glass against the body
(depth bias −4 / slope −1 stands in for the software path's 0.999), and the per-frame time.

## Wheel sizes from the tuning-shop dumps (2026-12-14)

Three GS dumps of the tuning shop's wheel screen (EVO8, car 51, red; the TE37 shop rim, rim 246 = entry 2,828, at
NORMAL / +1 / +2 inch, i.e. 17/18/19″ on the stock 0.322 × 0.235 tyre). Same method as the dealer dump: the camera
from 325 body vertices (error 0.024 px; the shop's side view: eye 1.5145 up, 10 out, aimed at 0.3952, the same lens),
depths from q and the calibrated GS z (error 0.29), the rim identified by fitting all 274 rims' profiles (TE37:
1.9 mm; rim 202 is the same model).

| | 17″ | 18″ | 19″ |
|---|---|---|---|
| spoke tips (blend) | 0.2185 (0.601) | 0.2325 (0.752) | 0.2464 (0.901) |
| lip ring | 0.173–0.238 | 0.184–0.252 | 0.195–0.265 |
| sidewall from (bead) | 0.237 | 0.248 | 0.260 |
| tread | 0.324 | 0.323 | 0.322 |
| disc corner | 0.217 | 0.218 | 0.219 |

Rules now in `car_scene.cpp` [C for these sizes, I beyond 17–19″]:
- **Rim**: blend = 0.15 × (inches − 13): part 0 is the rim at 13″. (Replaces 0.0130 m per inch, which fitted only
  the RX-7 rim; with the new rule the RX-7's tips are at 0.2255, within 4 mm of that fit.)
- **Tyre**: ring from A = 0.1733 + 0.0109 (in − 17) to B = 0.2380 + 0.0134 (in − 17); sidewall from the bead
  Rb = 0.2367 + 0.0114 (in − 17) to the database radius. The tread doesn't move: a bigger rim gets a lower tyre.
- **Disc**: the largest whose corner fits inside 0.0127 m × the car's own rim inches (the same disc at +1″ / +2″).

Seen but not done: this EVO8 has the shop's big caliper (the gold picture with a red palette, CLUT at 15558, upright,
ahead of the axle: part 8s); the TE37 is white (shop rims take a colour from the car setup: not traced). Research
switches: `TXRD2R_RIM` (rim index), `TXRD2R_RIM_PLUS` (inches added).

## Lamps and glass (2026-12-14)

From the user's first GPU screenshots (Mirage, Accord Euro R, NSX-R: tail lamps black or in red blotches) and the
RX-7 dump's TEST registers and a pixel-by-pixel re-draw of its windscreen:

- **Body atlas: no alpha test** [C: the base pass runs with TEST 0x50000]. Its alpha is the environment mask, 0 on
  lamps, badges and trim; we had alpha-tested it, which cut the tail lamps (atlas areas) out of the car.
- **Alpha test = alpha > 0x40** [C: TEST 0x5040D on the lamp, badge, rim and brake textures]: half, where we used a
  quarter (the NSX's blotchy tail lamps).
- **Black glass layer only on the windows** (layers 0x40: 85/128, 0x80: 110/128) [C: the RX-7's lamp covers, layer
  0x100, have an environment pass and no black layer]. We had darkened lamp covers like windows.
- **Glass over nothing**: the GS adds the glass's reflection to whatever is behind, the backdrop included (the top
  of the RX-7's windscreen looks through the far-side windows). The GPU path blends premultiplied (glass writes its
  tint as coverage). The software path now keeps premultiplied alpha too (`RasterTarget::rgba`, the dealer's
  streaming texture blends premultiplied); before, a glass pixel with no coverage was dropped. A re-draw of the
  dump's own draws at the windscreen now matches ours pixel for pixel; what the game's screenshot adds is the light
  backdrop seen through the glass.
- Until 2026-12-22 the floor image faded every kind of surface by height, in both paths.

Open: the shading of other cars' windows and lamps is checked only by these rules; a GS dump of another car at the
dealer would confirm them.
