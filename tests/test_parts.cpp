// Tuning part ids (docs/specs/parts.md): the decode table, its inverse and the parts read from a car record. Unit
// tests only; no game data.

#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/parts.hpp"
#include "game/tuned_spec.hpp"
#include "vfs/vfs.hpp"
#include "save/save_state.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace txrd2r;

TXRD2R_TEST(part_ids_decode_and_encode)
{
    // every id 0-781 lands in exactly one leaf category and encodes back to itself (parts.md §1)
    for (int id = 0; id < kPartCount; ++id) {
        const PartCode p = decode_part(id);
        CHECK(p.category >= 1 && p.category <= 39);
        CHECK(encode_part(p.category, p.a, p.b, p.c, p.d) == id);
    }
    CHECK(decode_part(kPartCount).category == -1);
    // ENGINE PARTS A, layout S, maker AKP, level 4 (the "Equip" row of the PARTS screenshots)
    const PartCode e = decode_part(4);
    CHECK(e.category == 1 && e.b == 0 && e.c == 0 && e.d == 4);
    // H-ENGINE PARTS C, BAS, level 5
    const PartCode h = decode_part(317);
    CHECK(h.category == 3 && h.b == 2 && h.c == 2 && h.d == 5);
    CHECK(decode_part(366).category == 5 && decode_part(366).d == 4); // TURBO KIT LEVEL 4
    CHECK(decode_part(781).category == 39 && decode_part(781).d == 162); // the last wheel
    CHECK(encode_part(1, 0, 4, 0, 1) == -1);                              // no fifth layout
}

TXRD2R_TEST(part_fitted_from_record)
{
    std::vector<u8> rec(216, 0);
    rec[0x0A] = 0;  // layout S
    rec[0x0B] = 4;  // engine parts A: level 4
    rec[0x0C] = 0;  //   maker AKP
    rec[0x12] = 3;  // turbo kit level 3
    rec[0x2B] = 7;  // front wheel 7
    const std::vector<int> f = fitted_parts(rec);
    const auto has = [&](int id) { return std::find(f.begin(), f.end(), id) != f.end(); };
    CHECK(has(4));
    CHECK(has(encode_part(5, 0, 0, 0, 3)));
    CHECK(has(encode_part(39, 0, 0, 0, 7)));
    CHECK(!has(encode_part(2, 0, 0, 0, 0))); // level 0 is NORMAL, not a part
}

TXRD2R_TEST(part_fit_bytes_round_trip)
{
    // fitting a part writes the bytes fitted_parts() reads back (frontend.md §17.5)
    for (const int id : {4, 317, 366, 377, 486, 540, 570, 745}) {
        const PartCode p = decode_part(id);
        std::vector<u8> rec(216, 0);
        rec[0x0A] = static_cast<u8>(p.category >= 1 && p.category <= 3 ? p.b : 0);
        rec[0x19] = static_cast<u8>(p.category == 10 || p.category == 11 ? p.b : 0);
        int section = 0, row = 0;
        for (int s = 0; s < 8; ++s)
            for (int r = 0; r < 10; ++r) {
                const auto cats = slot_categories(s, r);
                if (std::find(cats.begin(), cats.end(), p.category) != cats.end() && section == 0 && row == 0 &&
                    !(s == 0 && r == 0 && p.category != 1)) {
                    section = s;
                    row = r;
                }
            }
        for (const auto& [offset, value] : fit_part_bytes(section, row, id)) rec[offset] = value;
        const std::vector<int> f = fitted_parts(rec);
        CHECK(std::find(f.begin(), f.end(), id) != f.end());
    }
}

TXRD2R_TEST(part_slot_take_off)
{
    // a part fitted into a row is that row's part, and clearing the row's bytes leaves NORMAL (frontend.md §17.7)
    for (int section = 0; section < 8; ++section)
        for (int row = 0; row < 10; ++row) {
            const std::vector<int> cats = slot_categories(section, row);
            if (cats.empty()) continue;
            int id = -1;
            for (int k = 0; k < kPartCount && id < 0; ++k) {
                const PartCode p = decode_part(k);
                if (std::find(cats.begin(), cats.end(), p.category) != cats.end() && p.d > 0 && p.b == 0) id = k;
            }
            CHECK(id >= 0);
            std::vector<u8> rec(216, 0);
            for (const auto& [offset, value] : fit_part_bytes(section, row, id)) rec[offset] = value;
            CHECK(slot_part(rec, section, row) == id);
            for (const u32 o : slot_bytes(section, row)) rec[o] = 0;
            CHECK(slot_part(rec, section, row) == -1);
        }
}

TXRD2R_TEST(part_slot_candidates)
{
    // a row's list: NORMAL where there is one, the owned parts, the fitted one owned or not (frontend.md §17.5)
    SaveState save;
    std::vector<u8> rec(216, 0);
    rec[0x0A] = 1; // V layout
    CHECK((slot_candidates(save, rec, 0, 0) == std::vector<int>{30}));
    CHECK(!slot_enabled(slot_candidates(save, rec, 0, 0)));
    // LIGHT has NORMAL, the GT WING hasn't
    CHECK((slot_candidates(save, rec, 7, 8) == std::vector<int>{613}));
    CHECK(slot_candidates(save, rec, 7, 7).empty());
    save.set_part_count(616, 1);
    CHECK((slot_candidates(save, rec, 7, 8) == std::vector<int>{613, 616}));
    CHECK(slot_enabled(slot_candidates(save, rec, 7, 8)));
    rec[0x39] = 2; // a GT WING that isn't in the inventory
    CHECK((slot_candidates(save, rec, 7, 7) == std::vector<int>{610}));
    // EYE-LINE: one part, not offered again while it is on the car
    save.set_part_count(605, 1);
    CHECK((slot_candidates(save, rec, 7, 5) == std::vector<int>{605}));
    rec[0x37] = 1;
    CHECK(slot_candidates(save, rec, 7, 5).empty());
}

TXRD2R_TEST(part_axle_candidates)
{
    // tyres and wheels: front and rear needs two copies, those on the car counted; one axle an owned part or its own
    SaveState save;
    std::vector<u8> rec(216, 0);
    const int wheel = encode_part(39, 0, 0, 0, 7), other = encode_part(39, 0, 0, 0, 150);
    const auto offers = [&](int row, int id) {
        const std::vector<int> c = slot_candidates(save, rec, kWheelSection, row);
        return std::find(c.begin(), c.end(), id) != c.end();
    };
    CHECK((slot_candidates(save, rec, kWheelSection, 0) == std::vector<int>{619}));
    save.set_part_count(wheel, 1);
    CHECK(!offers(0, wheel) && offers(1, wheel) && offers(2, wheel));
    rec[0x2F] = 7; // the other copy is on the rear axle
    CHECK(offers(0, wheel));
    rec[0x2B] = 150;
    CHECK(offers(1, other) && !offers(2, other) && !offers(0, other));
    // one NORMAL for the four kinds of tyres
    CHECK((slot_candidates(save, rec, kTireSection, 0) == std::vector<int>{566}));
}

TXRD2R_TEST(part_fit_swaps_inventory)
{
    SaveState save;
    std::vector<u8> before(216, 0);
    const int old_wheel = encode_part(39, 0, 0, 0, 3), wheel = encode_part(39, 0, 0, 0, 7);
    before[0x2B] = before[0x2F] = 3;
    save.set_part_count(wheel, 2);
    std::vector<u8> after = before;
    fit_part(after, kWheelSection, 0, wheel, fit_part_bytes(kWheelSection, 0, wheel));
    swap_inventory(save, before, after);
    CHECK(save.part_count(old_wheel) == 2 && save.part_owned(old_wheel));
    CHECK(save.part_count(wheel) == 0 && !save.part_owned(wheel));
    // ninety-nine is the most
    save.set_part_count(old_wheel, 99);
    swap_inventory(save, before, after);
    CHECK(save.part_count(old_wheel) == 99);
}

TXRD2R_TEST(part_turbo_kit_and_settings)
{
    // a new turbo kit sends the other three turbo parts back; a lower level puts the settings back
    SaveState save;
    std::vector<u8> rec(216, 0);
    rec[0x12] = 4;
    rec[0x13] = 3;
    rec[0x14] = 1;
    const int cooler = encode_part(6, 0, 0, 1, 3), kit = encode_part(5, 0, 0, 0, 5);
    save.set_part_count(kit, 1);
    std::vector<u8> after = rec;
    fit_part(after, 1, 0, kit, fit_part_bytes(1, 0, kit));
    CHECK(after[0x12] == 5 && after[0x13] == 0 && after[0x14] == 0);
    swap_inventory(save, rec, after);
    CHECK(save.part_count(cooler) == 1 && save.part_count(encode_part(5, 0, 0, 0, 4)) == 1 && save.part_count(kit) == 0);

    rec[0x24] = 4; // suspension level 4, a set-up
    rec[0x5C] = 3;
    after = rec;
    fit_part(after, 3, 3, encode_part(20, 0, 0, 0, 5), fit_part_bytes(3, 3, encode_part(20, 0, 0, 0, 5)));
    CHECK(after[0x24] == 5 && after[0x5C] == 3); // a higher level keeps it
    fit_part(after, 3, 3, encode_part(20, 0, 0, 0, 2), fit_part_bytes(3, 3, encode_part(20, 0, 0, 0, 2)));
    CHECK(after[0x24] == 2 && after[0x5C] == 0);
}

TXRD2R_TEST(part_take_off_all)
{
    SaveState save;
    std::vector<u8> rec(216, 0);
    rec[0x0A] = 1;                 // the engine's layout stays
    rec[0x0B] = 2;                 // engine parts A level 2
    rec[0x2B] = rec[0x2F] = 7;     // the same wheel twice
    rec[0x2C] = 1;                 // one inch up
    rec[0x38] = 1;                 // FULL AERO
    rec[0x39] = 2;                 // GT WING
    rec[0x6A] = 6;                 // its angle
    std::vector<u8> after = rec;
    take_off_all(after);
    CHECK(fitted_parts(after).empty());
    CHECK(after[0x0A] == 1 && after[0x2C] == 0 && after[0x6A] == 0);
    swap_inventory(save, rec, after);
    CHECK(save.part_count(encode_part(39, 0, 0, 0, 7)) == 2);
    CHECK(save.part_count(encode_part(1, 0, 1, 0, 2)) == 1);
    CHECK(save.part_count(encode_part(36, 0, 0, 0, 2)) == 1);
    CHECK(!save.part_owned(encode_part(35, 0, 0, 0, 1))); // lost
}

TXRD2R_TEST(part_wheel_sizes_and_bans)
{
    CHECK(wheel_size_rows(15, 15, 0) == 3);
    CHECK(wheel_size_rows(17, 19, 0) == 2 && wheel_size_rows(17, 19, 1) == 3 && wheel_size_rows(17, 19, 2) == 2);
    CHECK(wheel_size_rows(20, 20, 0) == 1);
    CHECK(wheel_size(19, 2) == 1 && wheel_size(17, 2) == 2 && wheel_size(21, 1) == 0);
    CHECK(car_takes_part(0x1FFF, 29) && car_takes_part(0, 20) && car_takes_part(0, 39));
    CHECK(!car_takes_part(0x1FFE, 29) && !car_takes_part(0x0FFF, 29) && car_takes_part(0x0FFF, 36));
    CHECK(!car_takes_part(0x1FFF & ~0x80u, 36));
}

// parts.md §6: the car as tuned. Expected values: the real game's EVO IV with these parts.
TXRD2R_DISC_TEST(tuned_spec_evo_iv)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    const CarSpec* car = db->car(47);
    REQUIRE(car != nullptr);

    const TunedSpec stock = stock_spec(*car);
    CHECK(static_cast<int>(stock.weight) == 1350 && static_cast<int>(stock.power) == 280);

    std::vector<u8> record(216);
    constexpr std::array<std::array<int, 2>, 32> kFitted{{
        {0x0B, 4}, {0x0D, 4}, {0x0E, 1}, {0x0F, 5}, {0x10, 3}, {0x12, 3}, {0x13, 3}, {0x14, 1},
        {0x15, 3}, {0x17, 3}, {0x18, 3}, {0x1A, 1}, {0x1B, 5}, {0x1C, 2}, {0x1D, 2}, {0x1E, 4},
        {0x1F, 4}, {0x20, 4}, {0x21, 5}, {0x24, 4}, {0x25, 5}, {0x27, 5}, {0x28, 5}, {0x2C, 1},
        {0x30, 1}, {0x31, 1}, {0x32, 1}, {0x33, 2}, {0x34, 3}, {0x37, 1}, {0x38, 1}, {0x6B, 10}}};
    for (const auto& [at, value] : kFitted) record[static_cast<std::size_t>(at)] = static_cast<u8>(value);
    record[0x2B] = record[0x2F] = 92;
    const TunedSpec tuned = tuned_spec(*car, record);
    CHECK(static_cast<int>(tuned.weight) == 1210);
    CHECK(static_cast<int>(tuned.power) == 495 && static_cast<int>(tuned.power_rpm) == 8400);
    CHECK(static_cast<int>(tuned.torque_tenths) == 504 && static_cast<int>(tuned.torque_rpm) == 5000);

    // ROM SETTINGS' curves (parts.md §6.1): the same peaks, and a curve that runs from its first point to its last
    const TunedCurve curve = tuned_curve(*car, record, 10);
    REQUIRE(curve.points.size() >= 4);
    CHECK(static_cast<int>(curve.power) == 495 && static_cast<int>(curve.torque_rpm) == 5000);
    const CurvePoint first = curve_at(curve.points, 0), last = curve_at(curve.points, 1);
    CHECK(std::abs(first.torque - curve.points.front().torque) < 0.01f && std::abs(first.rpm - curve.points.front().rpm) < 0.5f);
    CHECK(std::abs(last.torque - curve.points.back().torque) < 0.01f && std::abs(last.rpm - curve.points.back().rpm) < 0.5f);
    CHECK(tuned_curve(*car, record, -10).torque_rpm < curve.torque_rpm);

    record[0xC4] = 2; // a car of this kind keeps the database's values
    CHECK(static_cast<int>(tuned_spec(*car, record).weight) == static_cast<int>(stock.weight));
}

TXRD2R_TEST(rom_settings_part_lists)
{
    // frontend.md §20.2: NORMAL, the owned ones and the one worn; the car's layout only
    std::vector<u8> rec(216, 0);
    rec[0x0B] = 4; // ENGINE PARTS A level 4, AKP (id 4)
    SaveState save;
    for (int id = 0; id < kPartCount; ++id) save.set_part_count(id, 0);
    save.set_part_count(encode_part(1, 0, 0, 2, 3), 1);  // an owned one of the layout
    save.set_part_count(encode_part(1, 0, 1, 0, 1), 1);  // and one of another
    save.set_part_count(encode_part(11, 0, 0, 0, 2), 1); // a kind-H muffler
    CHECK((emulation_parts(save, rec, 1) == std::vector<int>{0, 4, encode_part(1, 0, 0, 2, 3)}));
    CHECK((emulation_parts(save, rec, 9) == std::vector<int>{encode_part(10, 0, 0, 0, 0), encode_part(11, 0, 0, 0, 2)}));
    CHECK((emulation_parts(save, rec, 5) == std::vector<int>{encode_part(5, 0, 0, 0, 0)}));
}
