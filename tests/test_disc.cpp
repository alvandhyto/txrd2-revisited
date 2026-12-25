// Disc tests: run against the player's own disc (TXRD2R_DISC=/path/to/game.iso), skipped without it.
// They assert structure only; no game bytes are stored here.

#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/elf.hpp"
#include "disc/iso9660.hpp"
#include "formats/pack.hpp"
#include "formats/tim2.hpp"
#include "formats/ucl.hpp"

#include <algorithm>
#include <cstring>
#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <thread>

using namespace txrd2r;

namespace {

std::unique_ptr<IsoImage> open_disc()
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    if (!iso) std::fprintf(stderr, "    %s\n", error.c_str());
    return iso;
}

} // namespace

TXRD2R_DISC_TEST(disc_is_a_known_release)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc.has_value());
    REQUIRE(disc->release != nullptr);
    CHECK(disc->cnf.exe_name == disc->release->exe_name);
    CHECK(disc->cnf.version == disc->release->cnf_version);
}

TXRD2R_DISC_TEST(executable_is_a_loadable_mips_elf)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc.has_value());
    const auto exe = iso->read_all(disc->exe);
    REQUIRE(exe.has_value());
    const auto elf = parse_elf(*exe, &error);
    REQUIRE(elf.has_value());
    CHECK(elf->machine == 8);
    // The entry point must fall inside an executable PT_LOAD segment.
    bool entry_in_code = false;
    for (const auto& s : elf->segments)
        if (s.type == 1 && (s.flags & 1) && elf->entry >= s.vaddr && elf->entry < s.vaddr + s.file_size)
            entry_in_code = true;
    CHECK(entry_in_code);
}

TXRD2R_DISC_TEST(build_toc_layout_is_contiguous)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);

    // build_archive.md §2.2: internal entries are in sector order and each starts at the first sector after
    // the previous one ends, with nothing between them.
    u64 expected_sector = 0;
    std::size_t internal = 0;
    for (std::size_t i = 0; i < archive->count(); ++i) {
        if (archive->is_external(i)) continue;
        const auto& e = archive->entry(i);
        CHECK(e.sector == expected_sector);
        if (e.sector != expected_sector) {
            std::fprintf(stderr, "    entry %zu: sector %u, expected %llu\n", i, e.sector,
                         static_cast<unsigned long long>(expected_sector));
            return;
        }
        expected_sector = e.sector + (e.stored_size + kIsoSectorSize - 1) / kIsoSectorSize;
        ++internal;
    }
    CHECK(internal > 0);
    CHECK(expected_sector * kIsoSectorSize <= archive->dat().size);
}

TXRD2R_DISC_TEST(external_entries_match_movie_files)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    std::size_t external = 0, matched = 0;
    for (std::size_t i = 0; i < archive->count(); ++i) {
        if (!archive->is_external(i)) continue;
        ++external;
        if (const IsoEntry* f = archive->external_file(i)) {
            ++matched;
            CHECK(f->name.size() > 4 && f->name.substr(f->name.size() - 4) == ".PSS");
        }
    }
    CHECK(external > 0);
    CHECK(matched == external);
}

// build_archive.md §2.2: compressed entries are exactly one UCL container (end marker included) and unpack to
// the TOC's unpacked size. Runs over the whole archive on all cores.
TXRD2R_DISC_TEST(every_compressed_entry_unpacks)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);

    std::atomic<std::size_t> next{0}, failures{0}, checked{0};
    auto worker = [&] {
        for (;;) {
            const std::size_t i = next++;
            if (i >= archive->count()) return;
            if (archive->is_external(i) || !archive->entry(i).compressed()) continue;
            std::string err;
            if (!archive->read(i, &err)) {
                if (failures++ < 10) std::fprintf(stderr, "    entry %zu: %s\n", i, err.c_str());
            }
            ++checked;
        }
    };
    const unsigned n = std::max(1u, std::thread::hardware_concurrency());
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < n; ++t) threads.emplace_back(worker);
    for (auto& t : threads) t.join();
    std::fprintf(stderr, "    %zu compressed entries checked, %zu failed\n", checked.load(), failures.load());
    CHECK(checked > 0);
    CHECK(failures == 0);
}

// tim2.md §4: every TIM2 in the archive, whole entries and those embedded in other entries, decodes.
TXRD2R_DISC_TEST(every_tim2_decodes)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);

    std::atomic<std::size_t> next{0}, files{0}, pictures{0}, swizzled{0}, failures{0};
    auto worker = [&] {
        for (;;) {
            const std::size_t i = next++;
            if (i >= archive->count()) return;
            if (archive->is_external(i)) continue;
            std::string err;
            const auto data = archive->read(i, &err);
            if (!data) {
                ++failures;
                continue;
            }
            for (const std::size_t at : find_tim2(*data)) {
                const auto tim = decode_tim2(ByteSpan(*data).subspan(at), &err);
                if (!tim) {
                    if (failures++ < 10) std::fprintf(stderr, "    entry %zu +0x%zx: %s\n", i, at, err.c_str());
                    continue;
                }
                ++files;
                pictures += tim->pictures.size();
                for (const auto& p : tim->pictures) swizzled += p.swizzled ? 1 : 0;
            }
        }
    };
    const unsigned n = std::max(1u, std::thread::hardware_concurrency());
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < n; ++t) threads.emplace_back(worker);
    for (auto& t : threads) t.join();
    std::fprintf(stderr, "    %zu TIM2 files, %zu pictures (%zu swizzled), %zu failed\n", files.load(), pictures.load(),
                 swizzled.load(), failures.load());
    CHECK(files > 0);
    CHECK(swizzled > 0);
    CHECK(failures == 0);
}

// pack.md §3: every TIM2 embedded in a pack entry starts exactly at an item (or a nested pack's item), which
// shows the offset tables are real and not a coincidence of shape.
TXRD2R_DISC_TEST(pack_items_line_up_with_embedded_tim2)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);

    std::size_t packs = 0, aligned = 0, misaligned = 0;
    for (std::size_t i = 0; i < archive->count(); ++i) {
        if (archive->is_external(i)) continue;
        const auto data = archive->read(i, &error);
        REQUIRE(data.has_value());
        const auto items = parse_pack(*data);
        if (!items) continue;
        ++packs;
        std::vector<std::size_t> starts;
        for (const auto& it : *items) {
            starts.push_back(it.offset);
            if (const auto sub = parse_pack(ByteSpan(*data).subspan(it.offset, it.size)))
                for (const auto& s : *sub) starts.push_back(it.offset + s.offset);
        }
        for (const std::size_t at : find_tim2(*data)) {
            if (std::find(starts.begin(), starts.end(), at) != starts.end()) {
                ++aligned;
            } else {
                if (misaligned++ < 10) std::fprintf(stderr, "    entry %zu: TIM2 at +0x%zx is not an item start\n", i, at);
            }
        }
    }
    std::fprintf(stderr, "    %zu packs, %zu TIM2 at item starts, %zu elsewhere\n", packs, aligned, misaligned);
    CHECK(packs > 0);
    CHECK(aligned > 0);
    CHECK(misaligned == 0);
}

// tim2.md §4: entries that start with TIM2 are one or more TIM2 files back to back, separated only by zero
// padding.
TXRD2R_DISC_TEST(tim2_entries_are_back_to_back_files)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);

    std::size_t entries = 0, files = 0, bad = 0;
    for (std::size_t i = 0; i < archive->count(); ++i) {
        if (archive->is_external(i)) continue;
        const auto data = archive->read(i, &error);
        REQUIRE(data.has_value());
        if (data->size() < 4 || std::memcmp(data->data(), kTim2Magic, 4) != 0) continue;
        ++entries;
        std::size_t pos = 0;
        while (pos < data->size()) {
            // Skip zero padding in 16-byte steps (some entries align each file to 2048 bytes).
            while (pos + 16 <= data->size() &&
                   std::all_of(data->begin() + static_cast<std::ptrdiff_t>(pos),
                               data->begin() + static_cast<std::ptrdiff_t>(pos + 16), [](u8 b) { return b == 0; }))
                pos += 16;
            if (pos >= data->size()) break;
            const ByteSpan rest = ByteSpan(*data).subspan(pos);
            const auto tim = decode_tim2(rest, &error);
            if (!tim) {
                if (bad++ < 10) std::fprintf(stderr, "    entry %zu +0x%zx: %s\n", i, pos, error.c_str());
                break;
            }
            ++files;
            pos += (tim->size + 15) / 16 * 16;
        }
    }
    std::fprintf(stderr, "    %zu TIM2 entries holding %zu TIM2 files\n", entries, files);
    CHECK(entries > 0);
    CHECK(bad == 0);
}

// tim2.md §6: swizzled pictures come out smooth. For every swizzled picture, the colour difference between
// neighbouring pixels must be lower after rearranging than when the same bytes are read row by row (decoded with
// the flag cleared). Flat pictures, equal either way, are counted separately.
TXRD2R_DISC_TEST(swizzled_tim2_are_smoother_than_plain)
{
    auto iso = open_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);

    auto roughness = [](const Tim2Picture& p) {
        u64 sum = 0;
        for (u32 y = 0; y < p.height; ++y)
            for (u32 x = 0; x < p.width; ++x) {
                const u8* a = &p.rgba[(static_cast<std::size_t>(y) * p.width + x) * 4];
                for (int c = 0; c < 3; ++c) {
                    if (x + 1 < p.width) sum += static_cast<u64>(std::abs(a[c] - a[4 + c]));
                    if (y + 1 < p.height) sum += static_cast<u64>(std::abs(a[c] - a[p.width * 4 + c]));
                }
            }
        return sum;
    };

    std::atomic<std::size_t> next{0}, smoother{0}, flat{0}, worse{0};
    auto worker = [&] {
        for (;;) {
            const std::size_t i = next++;
            if (i >= archive->count()) return;
            if (archive->is_external(i)) continue;
            std::string err;
            const auto data = archive->read(i, &err);
            if (!data) continue;
            for (const std::size_t at : find_tim2(*data)) {
                const auto tim = decode_tim2(ByteSpan(*data).subspan(at), &err);
                if (!tim) continue;
                // A copy with every picture-format byte cleared decodes row by row.
                std::vector<u8> plain(data->begin() + static_cast<std::ptrdiff_t>(at),
                                      data->begin() + static_cast<std::ptrdiff_t>(at + tim->size));
                std::size_t pos = plain[5] == 1 ? 128 : 16;
                for (std::size_t n = 0; n < tim->pictures.size(); ++n) {
                    plain[pos + 16] = 0;
                    pos += read_le32(&plain[pos]);
                }
                const auto ref = decode_tim2(plain, &err);
                if (!ref) continue;
                for (std::size_t n = 0; n < tim->pictures.size(); ++n) {
                    if (!tim->pictures[n].swizzled) continue;
                    const u64 a = roughness(tim->pictures[n]), b = roughness(ref->pictures[n]);
                    if (a < b) ++smoother;
                    else if (a == b) ++flat;
                    else if (worse++ < 10) std::fprintf(stderr, "    entry %zu +0x%zx picture %zu: rougher\n", i, at, n);
                }
            }
        }
    };
    const unsigned n = std::max(1u, std::thread::hardware_concurrency());
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < n; ++t) threads.emplace_back(worker);
    for (auto& t : threads) t.join();
    std::fprintf(stderr, "    swizzled pictures: %zu smoother, %zu flat, %zu rougher\n", smoother.load(), flat.load(),
                 worse.load());
    CHECK(smoother > 0);
    CHECK(worse == 0);
}
