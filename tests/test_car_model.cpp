// Car model entries and the paint table (formats/car_model.md §1, §8).
#include "test.hpp"
#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "render/car_scene.hpp"
#include "render/soft_raster.hpp"
#include "formats/car_model.hpp"
#include "formats/number_plate.hpp"
#include "formats/pack.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>

using namespace txrd2r;

TXRD2R_TEST(car_model_entry_mapping)
{
    CHECK(car_model_number(0, false) == 0 && car_model_number(0, true) == 1);
    CHECK(car_model_number(122, false) == 244 && car_model_number(190, true) == 380);
    CHECK(car_model_number(263, false) == 453 && car_model_number(264, false) == -1);
    const auto a = car_model_entries(0);  // variant 0: odd entries
    REQUIRE(a.has_value());
    CHECK(a->shared == 52 && a->lod[0] == 43 && a->lod[4] == 51);
    const auto b = car_model_entries(1);  // variant 1: even entries
    REQUIRE(b.has_value());
    CHECK(b->shared == 52 && b->lod[0] == 42 && b->lod[4] == 50);
    const auto r = car_model_entries(380);
    REQUIRE(r.has_value());
    CHECK(r->shared == 2137 && r->lod[0] == 2132 && r->lod[4] == 2136);
    CHECK(car_model_entries(453)->shared == 2575);
    CHECK(!car_model_entries(454).has_value());
}

TXRD2R_DISC_TEST(car_models_and_paints_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto paints = PaintTable::load(vfs, &error);
    REQUIRE(paints.has_value());
    CHECK(paints->size() == 162);
    const Paint* p = paints->paint(1);
    REQUIRE(p != nullptr);
    CHECK(p->code == "ZIG00_W" && p->layer1[0].value == 128 && p->layer1[1].hue == 40 && p->param == 3.0f);
    CHECK(paints->paint(0) == nullptr && paints->paint(163) == nullptr);
    // Every model's most detailed level is a pack of two items: geometry and textures.
    for (int id = 0; id < kCarIdCount; ++id) {
        for (int alt = 0; alt < (id < 190 ? 2 : 1); ++alt) {
            const auto e = car_model_entries(car_model_number(id, alt != 0));
            REQUIRE(e.has_value());
            const auto data = vfs.load(e->lod[0], &error);
            REQUIRE(data.has_value());
            const auto items = parse_pack(*data);
            CHECK(items.has_value() && items->size() == 2);
            if (!items || items->empty()) continue;
            const auto& it = (*items)[0];
            const auto m = decode_car_model(ByteSpan(*data).subspan(it.offset, it.size), &error);
            if (!m) std::printf("    model %d/%d: %s\n", id, alt, error.c_str());
            CHECK(m.has_value() && m->vertex_count() > 0 && it.size - m->bytes_walked < 0x50);
            if (id == 0 && alt == 1 && m) { // entry 42 (formats/car_model.md §4)
                CHECK(m->mesh_count() == 50);
                CHECK(m->parts.front().meshes.size() == 9);
            }
        }
    }
    // Tyres and rims after the cars (car_model.md §9): every entry's first item decodes and is walked to the end.
    for (u32 e = 2576; e <= 2866; ++e) {
        const auto data = vfs.load(e, &error);
        REQUIRE(data.has_value());
        const auto items = parse_pack(*data);
        CHECK(items.has_value() && !items->empty());
        if (!items || items->empty()) continue;
        const auto& it = (*items)[0];
        const auto m = decode_car_model(ByteSpan(*data).subspan(it.offset, it.size), &error);
        CHECK(m.has_value() && m->vertex_count() > 0 && it.size - m->bytes_walked < 0x50);
    }
}

// car_model.md §9a, car_db.md §2a: the shared entry's locators 2–5 are the wheel centres, and the car database gives
// each axle's tyre radius, width and rim size. Checked against two real cars' wheelbases (Garaiya 2,370 mm,
// Midget II 1,840 mm).
TXRD2R_DISC_TEST(car_wheels_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    int with_wheels = 0, bad = 0, agree = 0;
    for (int id = 0; id < kCarIdCount; ++id) {
        const auto e = car_model_entries(car_model_number(id, false));
        REQUIRE(e.has_value());
        const auto data = vfs.load(e->shared, &error);
        REQUIRE(data.has_value());
        const auto items = parse_pack(*data);
        REQUIRE(items.has_value() && !items->empty());
        const auto& it = (*items)[0];
        const auto m = decode_car_model(ByteSpan(*data).subspan(it.offset, it.size), &error);
        REQUIRE(m.has_value());
        float w[4][3];
        if (!m->wheel_centres(w)) continue;
        ++with_wheels;
        // The model's wheels agree with the database's wheelbase and tracks (within 5 cm).
        const CarSpec* c = db->car(id);
        const bool ok = std::fabs((w[0][0] - w[2][0]) - c->wheelbase) < 0.05f &&
                        std::fabs(2 * w[1][2] - c->track_front) < 0.05f && std::fabs(2 * w[3][2] - c->track_rear) < 0.05f;
        if (!ok && bad++ < 5)
            std::printf("    car %d: model %.3f / %.3f / %.3f, database %.3f / %.3f / %.3f\n", id, w[0][0] - w[2][0],
                        2 * w[1][2], 2 * w[3][2], c->wheelbase, c->track_front, c->track_rear);
        if (ok) ++agree;
        CHECK(c->front.radius > 0.2f && c->front.radius < 0.45f && c->rear.rim_inch >= 10.0f);
        if (id == 0) CHECK(std::fabs((w[0][0] - w[2][0]) - 2.37f) < 0.005f && c->front.rim_inch == 17.0f);
        if (id == 1) CHECK(std::fabs((w[0][0] - w[2][0]) - 1.84f) < 0.005f && c->front.rim_inch == 10.0f);
    }
    std::printf("    %d of %d cars have wheel locators; %d agree with the database\n", with_wheels, kCarIdCount, agree);
    CHECK(with_wheels == kCarIdCount);
    CHECK(agree >= 230); // 232 on the NTSC-U disc; the rest differ by up to 0.1 m in track (car_model.md §9a)
}

TXRD2R_TEST(wheel_size_classes)
{
    // car_model.md §9b (0x362950).
    CHECK(wheel_size(10.0f).size_class == 0 && wheel_size(10.0f).index == 0);
    CHECK(wheel_size(13.0f).size_class == 0 && wheel_size(13.0f).index == 2);
    CHECK(wheel_size(17.0f).size_class == 1 && wheel_size(17.0f).index == 6);
    CHECK(wheel_size(18.0f).size_class == 2 && wheel_size(22.0f).size_class == 3 && wheel_size(22.0f).index == 11);
    CHECK(wheel_size(24.0f).size_class == 3 && wheel_size(24.0f).index == 12);
    CHECK(stock_rim_index(0) == 0 && stock_rim_index(218) == 218 && stock_rim_index(263) == 263 && stock_rim_index(274) == -1);
}

// car_model.md §5: car 0's texture item (entry 42, second item): seven slots, three filled at run time.
TXRD2R_DISC_TEST(car_textures_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    auto texture_item = [&](u32 entry) -> std::optional<std::vector<ModelTexture>> {
        const auto data = vfs.load(entry, &error);
        if (!data) return std::nullopt;
        const auto items = parse_pack(*data);
        if (!items || items->size() < 2) return std::nullopt;
        const auto& it = (*items)[1];
        return decode_model_textures(ByteSpan(*data).subspan(it.offset, it.size), &error);
    };
    const auto car0 = texture_item(42);
    if (!car0) std::printf("    %s\n", error.c_str());
    REQUIRE(car0.has_value());
    CHECK(car0->size() == 7);
    CHECK(!(*car0)[0].empty && (*car0)[0].picture.width == 512 && (*car0)[0].picture.rgba.size() == 512 * 512 * 4);
    CHECK((*car0)[1].empty && (*car0)[2].empty && (*car0)[5].empty && (*car0)[2].picture.width == 512);
    CHECK(!(*car0)[6].empty && (*car0)[6].picture.width == 128);
    // Every car's most detailed model and every rim has a texture item that decodes.
    int failures = 0;
    for (int id = 0; id < kCarIdCount; ++id) {
        const auto e = car_model_entries(car_model_number(id, false));
        if (!texture_item(e->lod[0]) && failures++ < 3) std::printf("    car %d: %s\n", id, error.c_str());
    }
    for (u32 e = kFirstRimEntry; e < kFirstRimEntry + kRimCount; ++e)
        if (!texture_item(e) && failures++ < 6) std::printf("    rim entry %u: %s\n", e, error.c_str());
    CHECK(failures == 0);
}

// car_model.md §6: mesh flag 0x40 <=> texture coordinates present, 0x80 <=> two pairs. Checked on every car's most
// detailed model and on all rims and tyres.
TXRD2R_DISC_TEST(mesh_flags_match_uv_pairs_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    int meshes = 0, bad = 0;
    auto check = [&](u32 entry) {
        const auto data = vfs.load(entry, &error);
        if (!data) return;
        const auto items = parse_pack(*data);
        if (!items || items->empty()) return;
        const auto model = decode_car_model(ByteSpan(*data).subspan((*items)[0].offset, (*items)[0].size), &error);
        if (!model) return;
        for (const auto& p : model->parts)
            for (const auto& m : p.meshes) {
                if (m.batches.empty()) continue;
                ++meshes;
                const int want = (m.flags & 0x40) ? ((m.flags & 0x80) ? 2 : 1) : 0;
                if (want != m.uv_pairs && ++bad <= 3)
                    std::printf("    entry %u part %u: flags %X, %u pairs\n", entry, p.id, m.flags, m.uv_pairs);
            }
    };
    for (int id = 0; id < kCarIdCount; ++id)
        if (const auto e = car_model_entries(car_model_number(id, false))) check(e->lod[0]);
    for (u32 e = kFirstTyreEntry; e < kFirstRimEntry + kRimCount; ++e) check(e);
    std::printf("    %d meshes, %d disagree\n", meshes, bad);
    CHECK(meshes > 10000);
    CHECK(bad == 0);
}

// docs/formats/car_model.md §11: the S-MUFFLER picker's camera (its eye measured from a GS dump) and the cars that
// take the second set.
TXRD2R_TEST(muffler_picture_camera)
{
    const Camera3D c = muffler_camera(false, 4.0f / 3.0f);
    CHECK(std::fabs(c.eye[0] + 1.74498f) < 1e-4f && std::fabs(c.eye[1] - 0.48973f) < 1e-4f &&
          std::fabs(c.eye[2] - 0.95992f) < 1e-4f);
    CHECK(c.target[0] == -0.25f && std::fabs(c.target[1] + 0.1f) < 1e-6f && c.target[2] == 0.0f);
    CHECK(c.centre_x == 0.1875f);
    int transverse = 0;
    for (int id = 0; id < kCarIdCount; ++id) transverse += muffler_is_transverse(id) ? 1 : 0;
    CHECK(transverse == 25);
    CHECK(muffler_is_transverse(0xB9) && !muffler_is_transverse(47));
}

// docs/formats/car_model.md §12: the PARTS LIBRARY's car cameras. With no turn they are the garage's own; the end of the
// CARBON BONNET's move has the eye 8 of its 10 metres out, 0.15 rad further up and 2 rad round.
TXRD2R_TEST(part_view_cameras)
{
    CarScene scene;
    scene.ground_y = -0.3f;
    const Camera3D garage = showroom_camera(scene, 4.0f / 3.0f), still = part_view_camera(scene, {}, false, 4.0f / 3.0f);
    for (int j = 0; j < 3; ++j)
        CHECK(std::fabs(garage.eye[j] - still.eye[j]) < 1e-5f && std::fabs(garage.target[j] - still.target[j]) < 1e-5f);
    CHECK(std::fabs(garage.fov_y_deg - still.fov_y_deg) < 1e-4f && still.centre_x == 0.0f);
    const Camera3D c = part_view_camera(scene, {0.15f, -2.0f, 2.0f}, true, 4.0f / 3.0f);
    CHECK(std::fabs(c.target[1] - 0.15f) < 1e-6f && c.centre_x == 0.1875f);
    const float d[3] = {c.eye[0] - c.target[0], c.eye[1] - c.target[1], c.eye[2] - c.target[2]};
    const float full = std::sqrt(1.2f * 1.2f + 100.0f);
    CHECK(std::fabs(std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) - (full - 2.0f)) < 1e-4f);
    CHECK(std::fabs(std::atan2(d[0], d[2]) - 2.0f) < 1e-4f);
    CHECK(std::fabs(std::asin(d[1] / (full - 2.0f)) - (std::atan2(1.2f, 10.0f) + 0.15f)) < 1e-4f);
}

// docs/dev/RENDER3D.md §4: the highlights in the environment follow the camera, and come back with it.
TXRD2R_DISC_TEST(environment_follows_camera_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    auto scene = build_car_scene(vfs, *db, 45, 0, &error, -1, nullptr, kGarageStudioEntry);
    REQUIRE(scene.has_value());
    const auto before = scene->environment.rgba;
    REQUIRE(before.size() == 256u * 256u * 4u);
    const float side[3] = {1.0f, -0.2f, 0.3f}, front[3] = {0.0f, -1.12f, -10.0f};
    light_environment(*scene, side);
    CHECK(scene->environment.rgba != before);
    light_environment(*scene, front);
    CHECK(scene->environment.rgba == before);
}

// The mufflers themselves: both sets have nine designs in two finishes, and TYPE 1 lands where the real game's
// capture has it (right of the middle, x 293-613, y 91-240 of 640x448).
// docs/dev/RENDER3D.md "Floor image": the veil from the disc, drawn across the whole width over the mirrored car.
TXRD2R_DISC_TEST(floor_veil_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    const auto scene = build_car_scene(vfs, *db, 0, 0, &error);
    REQUIRE(scene.has_value());
    const SceneImage& veil = scene->floor_veil;
    REQUIRE(veil.width == 256 && veil.height == 256 && veil.rgba.size() == 256u * 256u * 4u);
    const auto alpha = [&](u32 x, u32 y) { return veil.rgba[(static_cast<std::size_t>(y) * 256 + x) * 4 + 3]; };
    CHECK(alpha(128, 0) < 8 && alpha(128, 255) > 140 && alpha(128, 255) < 160);
    for (u32 y = 1; y < 256; ++y) CHECK(alpha(128, y) + 2 >= alpha(128, y - 1));
    RasterTarget target;
    target.resize(640, 448);
    target.clear();
    raster_car_showroom(*scene, showroom_camera(*scene, 4.0f / 3.0f), 0.0f, target);
    target.resolve();
    const auto drawn = [&](u32 x, u32 y) { return target.rgba[(static_cast<std::size_t>(y) * 640 + x) * 4 + 3]; };
    CHECK(drawn(2, 200) == 0 && drawn(2, 430) == 0); // outside the band
    CHECK(drawn(2, 400) > 140 && drawn(637, 400) > 140);
}

TXRD2R_DISC_TEST(muffler_pictures_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    for (int transverse = 0; transverse < 2; ++transverse)
        for (int k = 0; k < 18; ++k) {
            const auto s = build_muffler_scene(vfs, k / 2, k % 2 != 0, transverse != 0, &error);
            REQUIRE(s.has_value());
            bool textured = false;
            for (const auto& t : s->tris) textured = textured || t.image >= 0;
            CHECK(textured == (k % 2 != 0)); // only the titanium ones have the coloured picture
            CHECK(!s->environment.rgba.empty());
        }
    CHECK(!build_muffler_scene(vfs, 9, false, false, &error).has_value());
    const auto scene = build_muffler_scene(vfs, 0, true, false, &error);
    REQUIRE(scene.has_value());
    Camera3D cam = muffler_camera(false, 640.0f / 448.0f);
    cam.y_scale = 0.9125f;
    RasterTarget target;
    target.resize(640, 448);
    target.clear();
    raster_car_scene(*scene, cam, 0.0f, target);
    int x0 = 640, y0 = 448, x1 = 0, y1 = 0;
    for (int y = 0; y < 448; ++y)
        for (int x = 0; x < 640; ++x)
            if (target.depth[static_cast<std::size_t>(y) * 640 + static_cast<std::size_t>(x)] > 0) {
                x0 = std::min(x0, x), x1 = std::max(x1, x);
                y0 = std::min(y0, y), y1 = std::max(y1, y);
            }
    std::printf("    TYPE 1 covers x %d-%d, y %d-%d\n", x0, x1, y0, y1);
    CHECK(std::abs(x0 - 293) <= 2 && std::abs(x1 - 612) <= 2 && std::abs(y0 - 91) <= 2);
}

// docs/dev/RENDER3D.md: every car assembles with body and four wheels, and the software rasteriser covers pixels.
TXRD2R_DISC_TEST(car_scenes_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    int built = 0;
    for (int id = 0; id < kCarIdCount; ++id) {
        const auto scene = build_car_scene(vfs, *db, id, 2, &error);
        if (scene && scene->tris.size() > 1000) ++built;
        else if (id - built < 3) std::printf("    car %d: %s\n", id, error.c_str());
    }
    CHECK(built == kCarIdCount);
    // car_model.md §10 "Paint": the CIVIC SiR II's lamps (part 14) carry the paint's layer bit but keep their own colours.
    {
        const auto entries = car_model_entries(car_model_number(9, false));
        const auto data = vfs.load(entries->lod[0], &error);
        const auto items = parse_pack(*data);
        const auto model = decode_car_model(ByteSpan(*data).subspan((*items)[0].offset, (*items)[0].size), &error);
        const auto civic = build_car_scene(vfs, *db, 9, 0, &error, 0);
        REQUIRE(model.has_value() && civic.has_value());
        const auto lamps = std::ranges::find(model->parts, 14u, &ModelPart::id);
        REQUIRE(lamps != model->parts.end() && (lamps->meshes.at(0).layer & 1) != 0);
        const float* corner = lamps->meshes[0].batches.at(0).at(0).pos;
        int found = 0, painted = 0;
        for (const auto& t : civic->tris)
            for (const auto& p : t.pos)
                if (t.uv[0][0] != 0 && std::equal(p, p + 3, corner)) {
                    ++found;
                    painted += t.diffuse[0] != 1.0f || t.diffuse[1] != 1.0f || t.diffuse[2] != 1.0f;
                }
        CHECK(found > 0 && painted == 0);
    }
    // car_db.md §2b: the dealer's first colours, as the real game shows them (Garaiya orange, Midget II green,
    // Mira TR-XX black, Mazda6 yellow).
    CHECK(db->car(0)->dealer_colours.size() == 6 && db->car(0)->dealer_colours[0][0].hue == 15);
    CHECK(db->car(1)->dealer_colours[0][0].hue == 160);
    CHECK(db->car(2)->dealer_colours[0][0].value == 13);
    CHECK(db->car(30)->dealer_colours[0][0].hue == 47);
    const auto scene = build_car_scene(vfs, *db, 0, 0, &error);
    REQUIRE(scene.has_value());
    RasterTarget target;
    target.resize(160, 112);
    target.clear();
    raster_car_scene(*scene, Camera3D{}, 0.0f, target);
    std::size_t covered = 0;
    for (float d : target.depth) covered += d > 0 ? 1u : 0u;
    CHECK(covered > 160 * 112 / 10); // the car fills a good part of the frame
    float c[3];
    paint_to_rgb(0, 0, 255, c);
    CHECK(c[0] == 1.0f && c[1] == 1.0f && c[2] == 1.0f);
    paint_to_rgb(120, 255, 128, c);
    CHECK(c[0] == 0.0f && std::fabs(c[1] - 128.0f / 255.0f) < 1e-6f && c[2] == 0.0f);
}

// car_model.md §10 "Number plate": the unlit backlit designs, and every design composes from the disc's pictures.
TXRD2R_TEST(plate_draw_types)
{
    CHECK(plate_draw_type(6, false) == 4 && plate_draw_type(5, false) == 3);
    CHECK(plate_draw_type(6, true) == 6 && plate_draw_type(1, false) == 1);
    CHECK(plate_style(0) == nullptr && plate_style(18) == nullptr && plate_style(17)->background == 31);
}

TXRD2R_DISC_TEST(number_plates_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const u8 blank[kPlateChars] = {10, 10, 10, 10, 10, 10};
    const u8 digits[kPlateChars] = {0, 1, 2, 3, 4, 5};
    for (int type = 1; type < kPlateTypeCount; ++type)
        for (bool lit : {false, true}) {
            const auto empty = compose_number_plate(vfs, type, blank, lit, &error);
            const auto full = compose_number_plate(vfs, type, digits, lit, &error);
            if (!empty || !full) std::printf("    type %d: %s\n", type, error.c_str());
            REQUIRE(empty.has_value() && full.has_value());
            CHECK(empty->width == 128 && empty->height == 64 && empty->indices.size() == 128 * 64);
            // a blank cell copies nothing; the digits change pixels, only to slots ≥ the threshold
            int changed = 0, below = 0;
            const int threshold = plate_style(plate_draw_type(type, lit))->threshold;
            for (std::size_t p = 0; p < full->indices.size(); ++p)
                if (full->indices[p] != empty->indices[p]) {
                    ++changed;
                    below += full->indices[p] < threshold;
                }
            CHECK(changed > 0 && below == 0);
        }
}

// car_model.md §10 "The car's pose": positive TOE turns the wheels' front edges in, on both sides and on its own axle
// only; §8: the viewer's camera stands 1.65 above the floor the tyres touch.
TXRD2R_DISC_TEST(wheel_toe_and_viewer_floor)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    CarTuning straight, toed;
    toed.toe[0] = 40;
    const auto a = build_car_scene(vfs, *db, 47, 0, &error, -1, &straight);
    const auto b = build_car_scene(vfs, *db, 47, 0, &error, -1, &toed);
    REQUIRE(a.has_value() && b.has_value() && a->tris.size() == b->tris.size() && a->ground_y.has_value());
    float lowest = 1e9f;
    double n[2]{}, sx[2]{}, sz[2]{}, sxx[2]{}, sxz[2]{};
    int rear_moved = 0;
    for (std::size_t t = 0; t < a->tris.size(); ++t)
        for (int v = 0; v < 3; ++v) {
            const float* p = a->tris[t].pos[v];
            const float* q = b->tris[t].pos[v];
            const double dx = q[0] - p[0], dz = q[2] - p[2];
            if (std::fabs(dx) < 1e-6 && std::fabs(dz) < 1e-6) continue;
            lowest = std::min(lowest, p[1]);
            rear_moved += p[0] < 0;
            const int side = p[2] > 0;
            n[side] += 1, sx[side] += p[0], sz[side] += dz, sxx[side] += double{p[0]} * p[0], sxz[side] += p[0] * dz;
        }
    CHECK(rear_moved == 0);
    for (int side = 0; side < 2; ++side) {
        REQUIRE(n[side] > 1000);
        const double slope = (sxz[side] - sx[side] * sz[side] / n[side]) / (sxx[side] - sx[side] * sx[side] / n[side]);
        const double inward = side == 1 ? -slope : slope; // 40 mm: 0.01 / radius, a radius of 0.28–0.36
        CHECK(inward > 0.01 / 0.36 && inward < 0.01 / 0.28);
    }
    CHECK(std::fabs(lowest - *a->ground_y) < 0.01f);
    const Camera3D camera = showroom_camera(*a, 640.0f / 480.0f);
    CHECK(std::fabs(camera.eye[1] - *a->ground_y - 1.65f) < 1e-5f && camera.eye[2] == 10.0f);
}

// car_model.md §10 "Lamps": the high brake lamp is on the stock wing, and goes with it.
TXRD2R_DISC_TEST(high_brake_lamp_goes_with_the_wing)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    const auto lit = [&](int wing, int lamp) {
        CarTuning tuning;
        tuning.wing_type = wing;
        const auto scene = build_car_scene(vfs, *db, 110, 0, &error, -1, &tuning, kDealerStudioEntry, CarUse::Driven);
        return scene ? std::ranges::count_if(scene->tris, [&](const auto& t) { return t.lamp == lamp; }) : -1;
    };
    CHECK(lit(0, kBodyBrakeLamp) > 0 && lit(4, kBodyBrakeLamp) == 0);
    CHECK(lit(4, kBrakeLamp) > 0 && lit(0, kBrakeLamp) == lit(4, kBrakeLamp));
}

// car_model.md §9e: the library parts for the RX-7's and the EVO8's 17" wheels as the GS dumps show them, a drum, and
// the shop calipers' colours.
TXRD2R_TEST(brake_part_choice)
{
    const BrakeParts rx7_front = brake_parts(0, 1, 6, 2, 17.0f, 0, 0), rx7_rear = brake_parts(1, 1, 6, 2, 17.0f, 0, 0);
    CHECK(rx7_front.disc == 56 && rx7_front.caliper == 13 && rx7_front.palette == 0);
    CHECK(rx7_rear.disc == 56 && rx7_rear.caliper == 15);
    const BrakeParts evo8 = brake_parts(0, 1, 2, 1, 17.0f, 0, 0);
    CHECK(evo8.caliper == 8 && evo8.palette == 1);
    const BrakeParts drum = brake_parts(1, 0, 0, 0, 13.0f, 5, 3);
    CHECK(drum.disc == 42 && drum.caliper == -1);
    CHECK(brake_parts(0, 1, 1, 2, 17.0f, 5, 3).palette == 2 && brake_parts(0, 1, 6, 1, 16.0f, 5, 1).palette == 1);
    CHECK(brake_parts(0, 1, 1, 2, 17.0f, 5, 0).palette == 4 && brake_parts(0, 1, 6, 1, 16.0f, 5, 2).palette == 0);
}

// car_model.md §10 "Mufflers": 0x362BE0's number from the record's level and design.
TXRD2R_TEST(muffler_from_record)
{
    std::vector<u8> record(216, 0);
    record[0x1C] = 2, record[0x1D] = 2;
    CHECK(car_tuning(record).muffler == 0); // no muffler fitted: the design doesn't count
    record[0x1B] = 3;
    CHECK(car_tuning(record).muffler == 17);
    record[0x1B] = 5;
    CHECK(car_tuning(record).muffler == 18);
}

// car_model.md §10 "Stickers": logos and the two groups of five in the garage record.
TXRD2R_TEST(stickers_from_record)
{
    std::vector<u8> record(216, 0);
    for (std::size_t i = 0; i < 16; ++i) record[0x6C + i] = 0xFF;
    record[0x6C + 3] = 20;
    for (std::size_t i = 0; i < 10; ++i) {
        u8* r = &record[0x7C + i / 5 * 0x20 + i % 5 * 6];
        r[0] = 0x68, r[1] = 1, r[4] = 0xFF, r[5] = 0xFF;
    }
    record[0x7C + 6] = 0x34, record[0x7C + 7] = 0, record[0x7C + 8] = 9, record[0x7C + 9] = 8, record[0x7C + 10] = 2, record[0x7C + 11] = 1;
    record[0x9C + 4] = 7, record[0x9C + 5] = 0;
    const CarTuning t = car_tuning(record);
    CHECK(t.logos[3] == 20 && t.logos[0] == -1 && t.logos[15] == -1);
    CHECK((t.bonnet_stickers[1] == CarSticker{258, 0x34, 9, 8}));
    CHECK((t.bonnet_stickers[0] == CarSticker{} && t.bonnet_stickers[4] == CarSticker{}));
    CHECK((t.body_stickers[0] == CarSticker{7, 360, 0, 0} && t.body_stickers[1] == CarSticker{}));
}

TXRD2R_TEST(sticker_colours)
{
    for (int r = 0; r < 256; r += 51)
        for (int g = 0; g < 256; g += 51)
            for (int b = 0; b < 256; b += 51) {
                u8 out[3];
                hsv8_to_rgb(rgb_to_hsv8(static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b)), out);
                CHECK(std::abs(out[0] - r) <= 6 && std::abs(out[1] - g) <= 6 && std::abs(out[2] - b) <= 6);
            }
    // red, half red, white, a see-through green that doesn't count, and entry 0 left alone → asked for blue
    u8 pal[5 * 4] = {1, 2, 3, 0, 255, 0, 0, 0x80, 128, 0, 0, 0x80, 0, 0, 0, 0x80, 0, 255, 0, 0};
    recolour_sticker_palette(pal, 5, 0, CarSticker{0, 240, 127, 127}); // 127: no change with a range of 0-255
    CHECK(pal[0] == 1 && pal[1] == 2 && pal[2] == 3 && pal[3] == 0);
    CHECK(pal[4] == 0 && pal[5] == 0 && pal[6] > 250 && pal[7] == 0x80);
    CHECK(pal[8] == 0 && pal[9] == 0 && pal[10] > 120 && pal[10] < 135);
    CHECK(pal[19] == 0); // alpha kept
    recolour_sticker_palette(pal, 5, 0, CarSticker{0, 240, 127, 255}); // the slider's end lifts even black to full
    CHECK(pal[6] > 250 && pal[10] > 250 && pal[14] > 250);
}

TXRD2R_DISC_TEST(stickers_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    std::int8_t logos[kCarLogos];
    std::fill(logos, logos + kCarLogos, static_cast<std::int8_t>(-1));
    CHECK(!compose_logo_sheet(vfs, logos, 0, &error));
    logos[3] = 20; // second column, second row
    for (int lod = 0; lod < 2; ++lod) {
        const auto sheet = compose_logo_sheet(vfs, logos, lod, &error);
        REQUIRE(sheet.has_value() && sheet->width == 256u >> lod && sheet->height == 256u >> lod);
        std::size_t inside = 0, outside = 0;
        for (u32 y = 0; y < sheet->height; ++y)
            for (u32 x = 0; x < sheet->width; ++x)
                if (sheet->rgba[(static_cast<std::size_t>(y) * sheet->width + x) * 4 + 3])
                    ++(x >= 128u >> lod && y >= 32u >> lod && y < 64u >> lod ? inside : outside);
        CHECK(inside > 0 && outside == 0);
    }
    const CarSticker none[kStickersPerSheet];
    CHECK(!compose_sticker_sheet(vfs, StickerSheet::Body, none, false, 0, 512, 256, &error));
    // the carbon weave alone is archive entry 16's first picture
    const auto weave = compose_sticker_sheet(vfs, StickerSheet::Bonnet, none, true, 0, 256, 256, &error);
    const auto data = vfs.load(16, &error);
    REQUIRE(weave.has_value() && data.has_value());
    const auto tim = decode_tim2(*data, &error);
    REQUIRE(tim.has_value());
    CHECK(weave->rgba == tim->pictures.front().rgba);

    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    CarTuning plain, with;
    with.body_stickers[0].design = 7;
    const auto a = build_car_scene(vfs, *db, 0, 0, &error, 0, &plain);
    const auto b = build_car_scene(vfs, *db, 0, 0, &error, 0, &with);
    REQUIRE(a.has_value() && b.has_value());
    CHECK(b->images.size() == a->images.size() + 1);
    std::size_t layers = 0;
    for (std::size_t i = 1; i < b->tris.size(); ++i)
        if (b->tris[i].overlay) {
            ++layers;
            CHECK(!b->tris[i - 1].overlay && std::equal(&b->tris[i].pos[0][0], &b->tris[i].pos[0][0] + 9, &b->tris[i - 1].pos[0][0]));
        }
    std::printf("    %zu sticker triangles, %zu / %zu in all\n", layers, a->tris.size(), b->tris.size());
    CHECK(layers > 500 && b->tris.size() == a->tris.size() + layers);
}

TXRD2R_TEST(light_from_record)
{
    // car_model.md §10: LIGHT +0x3D picks the glow, its colour +0x3E the palette, 0 for NORMAL; the lamps stay off
    std::vector<u8> record(216, 0);
    record[0x3E] = 2;
    CHECK(car_tuning(record).light_level == 0 && car_tuning(record).light_palette == 0);
    record[0x3D] = 3;
    const CarTuning t = car_tuning(record);
    CHECK(t.light_level == 3 && t.light_palette == 3 && !t.lamps);
}

TXRD2R_TEST(headlamp_glow_placement)
{
    CarScene scene;
    scene.glow_half = 0.5f;
    scene.glows = {{2, 0, 0}};
    scene.tris.resize(2);
    const float eye[3] = {6, 0, 0}, ahead[3] = {-1, 0, 0}, away[3] = {0, 0, 1};
    // half a metre toward the eye, as large as it gets when seen from straight ahead
    CHECK(place_glows(scene, eye, ahead, 0));
    for (const auto& t : scene.tris)
        for (const auto& p : t.pos)
            CHECK(std::fabs(p[0] - 2.5f) < 1e-5f && std::fabs(std::fabs(p[1]) - 0.5f) < 1e-5f && std::fabs(std::fabs(p[2]) - 0.5f) < 1e-5f);
    // gone from the side
    CHECK(place_glows(scene, eye, away, 0));
    CHECK(std::fabs(scene.tris[0].pos[0][1]) < 1e-5f);
    CarScene none;
    CHECK(!place_glows(none, eye, ahead, 0));
}

// WHEEL OFFSET (the port's own): two bytes the game leaves free, held within the sheet's reach whatever a friend sends
TXRD2R_TEST(wheel_offset_from_the_record)
{
    std::vector<u8> record(216, 0);
    CHECK(car_tuning(record).offset[0] == 0 && car_tuning(record).offset[1] == 0);
    record[0xC6] = 10;
    record[0xC7] = static_cast<u8>(-5);
    CHECK(car_tuning(record).offset[0] == 10 && car_tuning(record).offset[1] == -5);
    record[0xC6] = 127;
    record[0xC7] = 128;
    CHECK(car_tuning(record).offset[0] == CarTuning::kMostOffset && car_tuning(record).offset[1] == -CarTuning::kMostOffset);
}

// It moves the wheels of its axle straight out, in the showroom and on the road, and nothing else.
TXRD2R_DISC_TEST(wheel_offset_moves_the_wheels)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    CarTuning plain, out;
    out.offset[1] = 20;
    for (const CarUse use : {CarUse::Shown, CarUse::Driven, CarUse::Parked}) {
        const auto a = build_car_scene(vfs, *db, 47, 0, &error, -1, &plain, kDealerStudioEntry, use);
        const auto b = build_car_scene(vfs, *db, 47, 0, &error, -1, &out, kDealerStudioEntry, use);
        REQUIRE(a.has_value() && b.has_value() && a->tris.size() == b->tris.size());
        int moved = 0, wrong = 0;
        for (std::size_t t = 0; t < a->tris.size(); ++t)
            for (int v = 0; v < 3; ++v) {
                const float *p = a->tris[t].pos[v], *q = b->tris[t].pos[v];
                const float dx = q[0] - p[0], dy = q[1] - p[1], dz = q[2] - p[2];
                if (std::fabs(dx) + std::fabs(dy) + std::fabs(dz) < 1e-5f) continue;
                ++moved;
                wrong += std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f || std::fabs(std::fabs(dz) - 0.04f) > 1e-4f;
                if (use == CarUse::Driven) {
                    const u8 part = a->tris[t].part;
                    wrong += part != kWheelPart + 2 && part != kWheelPart + 3 && part != kCaliperPart + 2 && part != kCaliperPart + 3;
                    wrong += (dz > 0) != (part == kWheelPart + 2 || part == kCaliperPart + 2);
                } else {
                    wrong += p[0] > 0;
                }
            }
        CHECK(moved > 1000 && wrong == 0);
    }
}

// The wheels stand on one floor whatever the ride heights, and the body tilts to the lower axle.
TXRD2R_DISC_TEST(ride_height_tilts_the_body)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    const CarSpec* spec = db->car(47);
    REQUIRE(spec != nullptr);
    for (const CarUse use : {CarUse::Shown, CarUse::Parked})
        for (const auto& [front, rear] : {std::pair{-10, 0}, std::pair{0, -10}, std::pair{-10, -10}}) {
            CarTuning plain, set;
            set.ride[0] = front, set.ride[1] = rear;
            const auto a = build_car_scene(vfs, *db, 47, 0, &error, -1, &plain, kDealerStudioEntry, use);
            const auto b = build_car_scene(vfs, *db, 47, 0, &error, -1, &set, kDealerStudioEntry, use);
            REQUIRE(a.has_value() && b.has_value() && a->tris.size() == b->tris.size() && b->ground_y.has_value());
            float lowest[2] = {1e9f, 1e9f}; // of the front and of the rear half
            for (const SceneTri& t : b->tris)
                for (const auto& p : t.pos) lowest[p[0] < 0] = std::min(lowest[p[0] < 0], p[1]);
            CHECK(std::fabs(lowest[0] - lowest[1]) < 0.003f);
            CHECK(std::fabs(std::min(lowest[0], lowest[1]) - *b->ground_y) < 0.003f);
            // the first triangles are the body's: its slope, and its height over the floor
            const float slope = 0.006f * static_cast<float>(front - rear) / spec->wheelbase;
            const float rise = 0.003f * static_cast<float>(front + rear);
            int wrong = 0;
            const float* first = a->tris[0].pos[0];
            const float* moved = b->tris[0].pos[0];
            for (std::size_t t = 0; t < 1000; ++t) {
                const float *p = a->tris[t].pos[1], *q = b->tris[t].pos[1];
                wrong += std::fabs((q[1] - p[1]) - (moved[1] - first[1]) - slope * (p[0] - first[0])) > 0.001f;
            }
            CHECK(wrong == 0);
            const float over = (moved[1] - *b->ground_y) - (first[1] - *a->ground_y);
            const float middle = 0.5f * ((*a->wheel_x)[0] + (*a->wheel_x)[1]);
            CHECK(std::fabs(over - rise - slope * (first[0] - (use == CarUse::Parked ? 0 : middle))) < 0.001f);
        }
}
