// txrd2rtool: command-line access to the player's own disc, for research.
// Output files are written where you say; keep them outside the repository (CLAUDE.md §1).
//
//   txrd2rtool info <iso>
//   txrd2rtool ls <iso> [dir]
//   txrd2rtool toc <iso> [first [count]] [--magic]
//   txrd2rtool extract <iso> <out-dir> [first [count]] [--stored]
//   txrd2rtool extract-file <iso> <path-on-disc> <out-file>
//   txrd2rtool tex <iso> <out-dir> [first [count]] [--list] [--opaque]
//   txrd2rtool pack <iso> <index>
//   txrd2rtool course <iso> [course]
//   txrd2rtool movie <iso> <path-on-disc> <out-dir> [every [max]]

#include "base/file.hpp"
#include "base/png.hpp"
#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/elf.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_model.hpp"
#include "formats/course.hpp"
#include "formats/gs_memory.hpp"
#include "formats/mpeg2.hpp"
#include "formats/pack.hpp"
#include "formats/pss.hpp"
#include "formats/music.hpp"
#include "formats/sound_bank.hpp"
#include "formats/screen.hpp"
#include "formats/text.hpp"
#include "formats/tim2.hpp"
#include "formats/ucl.hpp"
#include "formats/car_db.hpp"
#include "render/car_scene.hpp"
#include "vfs/vfs.hpp"
#include "render/soft_raster.hpp"
#include "save/ps2_card_image.hpp"
#include "save/system_data.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {

struct Command {
    const char* name;
    const char* usage;
    int (*run)(const std::vector<std::string>& args);
};

std::vector<Command>& commands()
{
    static std::vector<Command> list;
    return list;
}

struct CommandRegistrar {
    CommandRegistrar(const char* name, const char* usage, int (*run)(const std::vector<std::string>&))
    {
        commands().push_back({name, usage, run});
    }
};

#define TXRD2R_COMMAND(id, name, usage)                                                                                \
    static int cmd_##id(const std::vector<std::string>& args);                                                         \
    static CommandRegistrar registrar_##id(name, usage, cmd_##id);                                                     \
    static int cmd_##id(const std::vector<std::string>& args)

std::unique_ptr<IsoImage> open_iso(const std::string& path)
{
    std::string error;
    auto iso = IsoImage::open(path, &error);
    if (!iso) std::fprintf(stderr, "error: %s\n", error.c_str());
    return iso;
}

std::unique_ptr<BuildArchive> open_archive(const IsoImage& iso)
{
    std::string error;
    auto archive = BuildArchive::open(iso, &error);
    if (!archive) std::fprintf(stderr, "error: %s\n", error.c_str());
    return archive;
}

bool has_flag(const std::vector<std::string>& args, const char* flag)
{
    for (const auto& a : args)
        if (a == flag) return true;
    return false;
}

std::vector<std::string> positional(const std::vector<std::string>& args)
{
    std::vector<std::string> out;
    for (const auto& a : args)
        if (a.rfind("--", 0) != 0) out.push_back(a);
    return out;
}

// Parses a non-negative integer argument; exits with a message on garbage.
std::size_t parse_count(const std::string& s)
{
    char* end = nullptr;
    const unsigned long long v = std::strtoull(s.c_str(), &end, 0);
    if (s.empty() || *end != '\0') {
        std::fprintf(stderr, "error: not a number: %s\n", s.c_str());
        std::exit(2);
    }
    return static_cast<std::size_t>(v);
}

std::string magic_string(ByteSpan d)
{
    std::string s;
    for (std::size_t i = 0; i < 4 && i < d.size(); ++i) s += (d[i] >= 32 && d[i] < 127) ? static_cast<char>(d[i]) : '.';
    return s;
}

void range_args(const std::vector<std::string>& pos, std::size_t first_at, std::size_t total, std::size_t* first,
                std::size_t* count)
{
    *first = pos.size() > first_at ? parse_count(pos[first_at]) : 0;
    *count = pos.size() > first_at + 1 ? parse_count(pos[first_at + 1]) : (pos.size() > first_at ? 1 : total);
    if (*first > total) *first = total;
    if (*count > total - *first) *count = total - *first;
}

} // namespace

TXRD2R_COMMAND(info, "info", "info <iso>                      disc identity, executable and archive summary")
{
    if (args.size() != 1) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;

    std::string error;
    const auto disc = identify_disc(*iso, &error);
    if (!disc) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    std::printf("volume id     : '%s'\n", iso->volume_id().c_str());
    std::printf("BOOT2         : %s\n", disc->cnf.boot2.c_str());
    std::printf("VER / VMODE   : %s / %s\n", disc->cnf.version.c_str(), disc->cnf.vmode.c_str());
    std::printf("executable    : %s (%u bytes, sha1 %s)\n", disc->exe.name.c_str(), disc->exe.size,
                disc->exe_sha1.c_str());
    if (disc->release)
        std::printf("release       : %s, %s [%s]%s\n", disc->release->title, disc->release->region, disc->release->id,
                    disc->release->primary ? " (primary)" : "");
    else
        std::printf("release       : UNKNOWN (not in disc_id.cpp's table)\n");

    if (const auto exe = iso->read_all(disc->exe)) {
        if (const auto elf = parse_elf(*exe, &error)) {
            std::printf("ELF entry     : 0x%08x  machine %u  flags 0x%08x\n", elf->entry, elf->machine, elf->flags);
            for (const auto& s : elf->segments)
                std::printf("  segment     : type %u  vaddr 0x%08x  file 0x%x  mem 0x%x  flags %c%c%c\n", s.type, s.vaddr,
                            s.file_size, s.mem_size, (s.flags & 4) ? 'r' : '-', (s.flags & 2) ? 'w' : '-',
                            (s.flags & 1) ? 'x' : '-');
            for (const auto& s : elf->sections)
                if (!s.name.empty())
                    std::printf("  section     : %-12s addr 0x%08x  size 0x%x\n", s.name.c_str(), s.addr, s.size);
        } else {
            std::printf("ELF           : %s\n", error.c_str());
        }
    }

    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::size_t compressed = 0, raw = 0, external = 0, matched = 0;
    u64 stored = 0, unpacked = 0;
    for (std::size_t i = 0; i < archive->count(); ++i) {
        const auto& e = archive->entry(i);
        if (archive->is_external(i)) {
            ++external;
            if (archive->external_file(i)) ++matched;
            continue;
        }
        (e.compressed() ? compressed : raw)++;
        stored += e.stored_size;
        unpacked += e.size();
    }
    std::printf("BUILD.TOC     : %zu entries (%zu compressed, %zu raw, %zu external, %zu matched to MOV/)\n",
                archive->count(), compressed, raw, external, matched);
    std::printf("  header      : 0x%08x 0x%08x 0x%08x\n", archive->header_words()[0], archive->header_words()[1],
                archive->header_words()[2]);
    std::printf("BUILD.DAT     : %u bytes; entries %llu stored -> %llu unpacked\n", archive->dat().size,
                static_cast<unsigned long long>(stored), static_cast<unsigned long long>(unpacked));
    return 0;
}

TXRD2R_COMMAND(ls, "ls", "ls <iso> [dir]                  list files on the disc (recursive)")
{
    if (args.empty() || args.size() > 2) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    const auto start = args.size() == 2 ? iso->find(args[1]) : std::optional<IsoEntry>(iso->root());
    if (!start || !start->is_dir) {
        std::fprintf(stderr, "error: no such directory\n");
        return 1;
    }
    struct Walker {
        const IsoImage& iso;
        void walk(const IsoEntry& dir, const std::string& prefix)
        {
            for (const auto& e : iso.list(dir)) {
                std::printf("%10u  %8u  %s%s%s\n", e.size, e.lba, prefix.c_str(), e.name.c_str(), e.is_dir ? "/" : "");
                if (e.is_dir) walk(e, prefix + e.name + "/");
            }
        }
    } walker{*iso};
    std::printf("%10s  %8s  %s\n", "bytes", "lba", "path");
    walker.walk(*start, args.size() == 2 ? args[1] + "/" : "");
    return 0;
}

TXRD2R_COMMAND(toc, "toc", "toc <iso> [first [count]] [--magic]   BUILD.TOC entries; --magic shows first 4 bytes")
{
    const auto pos = positional(args);
    if (pos.empty() || pos.size() > 3) return 2;
    auto iso = open_iso(pos[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::size_t first, count;
    range_args(pos, 1, archive->count(), &first, &count);
    const bool magic = has_flag(args, "--magic");

    std::printf("%6s %8s %10s %10s %10s %4s%s\n", "index", "sector", "stored", "unpacked", "tag", "kind",
                magic ? "  magic" : "");
    for (std::size_t i = first; i < first + count; ++i) {
        const auto& e = archive->entry(i);
        const char* kind = archive->is_external(i) ? "ext" : e.compressed() ? "ucl" : "raw";
        std::printf("%6zu %8u %10u %10u 0x%08x %4s", i, e.sector, e.stored_size, e.unpacked_size, e.tag, kind);
        if (magic) {
            std::string error;
            const auto data = archive->read(i, &error);
            std::printf("  %s", data ? magic_string(*data).c_str() : ("<" + error + ">").c_str());
        }
        if (const IsoEntry* f = archive->external_file(i)) std::printf("  -> %s", f->name.c_str());
        std::printf("\n");
    }
    return 0;
}

TXRD2R_COMMAND(extract, "extract",
               "extract <iso> <out-dir> [first [count]] [--stored]   write entries as NNNNN.bin (unpacked)")
{
    const auto pos = positional(args);
    if (pos.size() < 2 || pos.size() > 4) return 2;
    auto iso = open_iso(pos[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::size_t first, count;
    range_args(pos, 2, archive->count(), &first, &count);
    const bool stored_only = has_flag(args, "--stored");

    const std::filesystem::path out_dir = pos[1];
    std::error_code ec;
    std::filesystem::create_directories(out_dir, ec);
    std::size_t failures = 0, written = 0;
    for (std::size_t i = first; i < first + count; ++i) {
        if (archive->is_external(i)) continue; // movies: use extract-file on MOV/...
        std::string error;
        const auto data = stored_only ? archive->read_stored(i, &error) : archive->read(i, &error);
        char name[32];
        std::snprintf(name, sizeof name, "%05zu.bin", i);
        if (!data || !write_whole_file(out_dir / name, *data)) {
            std::fprintf(stderr, "entry %zu: %s\n", i, data ? "write failed" : error.c_str());
            ++failures;
        } else {
            ++written;
        }
    }
    std::printf("extracted %zu entries, %zu failed\n", written, failures);
    return failures ? 1 : 0;
}

TXRD2R_COMMAND(extract_file, "extract-file", "extract-file <iso> <path-on-disc> <out-file>")
{
    if (args.size() != 3) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    const auto entry = iso->find(args[1]);
    if (!entry || entry->is_dir) {
        std::fprintf(stderr, "error: no such file on disc: %s\n", args[1].c_str());
        return 1;
    }
    const auto data = iso->read_all(*entry);
    if (!data || !write_whole_file(args[2], *data)) {
        std::fprintf(stderr, "error: copy failed\n");
        return 1;
    }
    return 0;
}

TXRD2R_COMMAND(vram, "vram",
               "vram <gs-memory.bin> <tbp hex> <tbw> <psm hex 0/2/13/14> <w> <h> <cbp hex> <out.png>   a texture "
               "from a 4 MiB GS memory image (CLUT: CT32, CSM1)")
{
    const auto pos = positional(args);
    if (pos.size() != 8) return 2;
    const auto file = read_whole_file(pos[0]);
    if (!file || file->size() < 4u * 1024 * 1024) return 1;
    const std::vector<u8>& vm = *file;
    const u32 tbp = static_cast<u32>(std::stoul(pos[1], nullptr, 16)), tbw = static_cast<u32>(std::stoul(pos[2]));
    const auto psm = static_cast<GsPsm>(std::stoul(pos[3], nullptr, 16));
    const u32 w = static_cast<u32>(std::stoul(pos[4])), h = static_cast<u32>(std::stoul(pos[5]));
    const u32 cbp = static_cast<u32>(std::stoul(pos[6], nullptr, 16));
    const auto word = [&](u32 block, u32 a) { // a 32-bit word at block * 64 + a, wrapping like the GS
        const u32 i = ((block * 64 + a) * 4) & (4u * 1024 * 1024 - 1);
        return static_cast<u32>(vm[i] | vm[i + 1] << 8 | vm[i + 2] << 16 | static_cast<u32>(vm[i + 3]) << 24);
    };
    const auto clut = [&](u32 index) { // CSM1, CT32: entries 8–15 and 16–23 of each 32 swapped (T8)
        if (psm == GsPsm::T8) index = (index & ~0x18u) | ((index & 8u) << 1) | ((index & 16u) >> 1);
        const u32 x = psm == GsPsm::T8 ? index % 16 : index % 8, y = psm == GsPsm::T8 ? index / 16 : index / 8;
        return word(cbp, gs_pixel_address(GsPsm::Ct32, x, y, 1));
    };
    std::vector<u8> rgba(static_cast<std::size_t>(w) * h * 4);
    for (u32 y = 0; y < h; ++y)
        for (u32 x = 0; x < w; ++x) {
            const u32 a = gs_pixel_address(psm, x, y, tbw);
            u32 c = 0;
            switch (psm) {
            case GsPsm::Ct32: c = word(tbp, a); break;
            case GsPsm::Ct16: {
                const u32 v = word(tbp, a / 2) >> (a % 2 * 16) & 0xFFFF;
                c = (v & 31) << 3 | ((v >> 5) & 31) << 11 | ((v >> 10) & 31) << 19 | (v & 0x8000 ? 0x80u << 24 : 0);
                break;
            }
            case GsPsm::T8: c = clut(word(tbp, a / 4) >> (a % 4 * 8) & 0xFF); break;
            case GsPsm::T4: c = clut(word(tbp, a / 8) >> (a % 8 * 4) & 0xF); break;
            }
            u8* o = &rgba[(static_cast<std::size_t>(y) * w + x) * 4];
            o[0] = static_cast<u8>(c);
            o[1] = static_cast<u8>(c >> 8);
            o[2] = static_cast<u8>(c >> 16);
            o[3] = static_cast<u8>(std::min(255u, (c >> 24) * 2));
        }
    return write_png_rgba(pos[7], w, h, rgba) ? 0 : 1;
}

TXRD2R_COMMAND(garage, "garage",
               "garage <card-folder>   the SYS save's garage: list position, car id and the record's tuning and set-up bytes (+0x19…+0x6A)")
{
    const auto pos = positional(args);
    if (pos.size() != 1) return 2;
    SystemDataStore store{memcard::CardFolder{pos[0]}, std::vector<u8>{}, nullptr};
    std::vector<u8> data;
    if (store.read(&data) != memcard::LoadStatus::Ok) {
        std::fprintf(stderr, "no readable SYS save in %s\n", pos[0].c_str());
        return 1;
    }
    SaveState st;
    if (!st.assign(std::move(data))) return 1;
    const auto cars = st.garage();
    std::printf("current position %d\n", st.current_car());
    for (std::size_t i = 0; i < cars.size(); ++i) {
        const auto rec = st.garage_record(static_cast<int>(i));
        std::printf("%2zu car %3d  +0x19..0x6A:", i, cars[i]);
        for (u32 o = 0x19; o <= 0x6A && o < rec.size(); ++o) std::printf(" %02x", rec[o]);
        if (rec.size() > 0xC2) std::printf("  plate %02x  chars %u %u %u %u %u %u\n", rec[0xBC], rec[0xBD], rec[0xBE], rec[0xBF], rec[0xC0], rec[0xC1], rec[0xC2]);
    }
    return 0;
}

TXRD2R_COMMAND(card_import, "card-import",
               "card-import <card.ps2> <card-folder> [--list]   copy this game's saves (BASLUS-21394*) from a PCSX2 card image")
{
    const auto pos = positional(args);
    if (pos.size() != 2) return 2;
    const bool list_only = std::find(args.begin(), args.end(), "--list") != args.end();
    auto bytes = read_whole_file(pos[0]);
    if (!bytes) {
        std::fprintf(stderr, "error: can't read %s\n", pos[0].c_str());
        return 1;
    }
    std::string error;
    auto card = Ps2CardImage::open(std::move(*bytes), &error);
    if (!card) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    const auto root = card->list("/", &error);
    if (!root) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    int copied = 0;
    for (const auto& dir : *root) {
        std::printf("%s %s\n", dir.directory ? "dir " : "file", dir.name.c_str());
        // memcard.md §1: this game's folders are BASLUS-21394-SYS, -RCQ, … (with .NN for slots)
        if (!dir.directory || dir.name.rfind("BASLUS-21394", 0) != 0) continue;
        const auto files = card->list("/" + dir.name, &error);
        if (!files) {
            std::fprintf(stderr, "  %s\n", error.c_str());
            continue;
        }
        for (const auto& f : *files) {
            std::printf("    %-28s %7u bytes\n", f.name.c_str(), f.size);
            if (list_only || f.directory) continue;
            const auto data = card->read("/" + dir.name + "/" + f.name, &error);
            const std::filesystem::path out = std::filesystem::path(pos[1]) / dir.name / f.name;
            std::filesystem::create_directories(out.parent_path());
            if (!data || !write_whole_file(out, *data)) {
                std::fprintf(stderr, "  error: %s\n", data ? "write failed" : error.c_str());
                return 1;
            }
            ++copied;
        }
    }
    if (!list_only) std::printf("%d files copied into %s\n", copied, pos[1].c_str());
    return 0;
}

TXRD2R_COMMAND(tex, "tex",
               "tex <iso> <out-dir> [first [count]] [--list] [--opaque]   TIM2 textures -> PNG; --opaque ignores alpha")
{
    const auto pos = positional(args);
    if (pos.size() < 2 || pos.size() > 4) return 2;
    auto iso = open_iso(pos[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::size_t first, count;
    range_args(pos, 2, archive->count(), &first, &count);
    const bool list_only = has_flag(args, "--list");
    // Many textures use alpha for something other than opacity (tim2.md §5); --opaque shows the colours alone.
    const bool opaque = has_flag(args, "--opaque");

    const std::filesystem::path out_dir = pos[1];
    std::error_code ec;
    if (!list_only) std::filesystem::create_directories(out_dir, ec);
    std::size_t files = 0, pictures = 0, failures = 0;
    for (std::size_t i = first; i < first + count; ++i) {
        if (archive->is_external(i)) continue;
        std::string error;
        const auto data = archive->read(i, &error);
        if (!data) {
            std::fprintf(stderr, "entry %zu: %s\n", i, error.c_str());
            ++failures;
            continue;
        }
        for (const std::size_t at : find_tim2(*data)) {
            const auto tim = decode_tim2(ByteSpan(*data).subspan(at), &error);
            if (!tim) {
                std::fprintf(stderr, "entry %zu +0x%zx: %s\n", i, at, error.c_str());
                ++failures;
                continue;
            }
            ++files;
            for (std::size_t k = 0; k < tim->pictures.size(); ++k) {
                auto p = tim->pictures[k];
                if (opaque)
                    for (std::size_t a = 3; a < p.rgba.size(); a += 4) p.rgba[a] = 255;
                char name[64];
                std::snprintf(name, sizeof name, "%05zu_%06zx_%02zu.png", i, at, k);
                if (list_only) {
                    std::printf("%s  %ux%u  type %u  clut 0x%02x x%u  mips %u\n", name, p.width, p.height,
                                p.image_type, p.clut_type, p.clut_colors, p.mipmaps);
                } else if (!write_png_rgba(out_dir / name, p.width, p.height, p.rgba)) {
                    std::fprintf(stderr, "%s: write failed\n", name);
                    ++failures;
                    continue;
                }
                ++pictures;
            }
        }
    }
    std::printf("%zu TIM2 files, %zu pictures%s, %zu failures\n", files, pictures, list_only ? "" : " written",
                failures);
    return failures ? 1 : 0;
}

TXRD2R_COMMAND(screen, "screen", "screen <iso> <entry>   list a screen file's items (id, kind, position, size)")
{
    if (args.size() != 2) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::string error;
    const auto data = archive->read(parse_count(args[1]), &error);
    const auto f = data ? decode_screen(*data, &error) : std::nullopt;
    if (!f) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    static const char* kinds[] = {"sprite", "group", "polygon", "text"};
    for (std::size_t i = 0; i < f->items.size(); ++i) {
        const auto& it = f->items[i];
        const ScreenNode& n = f->node(it);
        std::printf("%3zu id %4d %-7s param %4d at %6.1f,%6.1f size %dx%d", i, it.id, kinds[static_cast<int>(it.type) & 3],
                    n.param, static_cast<double>(n.x), static_cast<double>(n.y), n.width, n.height);
        if (it.type == ScreenItemType::Group && n.param >= 0 && static_cast<std::size_t>(n.param) < f->child_lists.size()) {
            const auto& cl = f->child_lists[static_cast<std::size_t>(n.param)];
            std::printf(" children %u..%u", cl.first, cl.first + cl.count);
        }
        if (n.origin_x != 0 || n.origin_y != 0)
            std::printf(" origin %.1f,%.1f", static_cast<double>(n.origin_x), static_cast<double>(n.origin_y));
        if (it.type == ScreenItemType::Polygon) {
            const auto& vs = f->polygons[it.index].vertices;
            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            for (const auto& v : vs) {
                x0 = std::min(x0, v.x); x1 = std::max(x1, v.x); y0 = std::min(y0, v.y); y1 = std::max(y1, v.y);
            }
            if (!vs.empty())
                std::printf(" vertices %.0f..%.0f x %.0f..%.0f", static_cast<double>(x0), static_cast<double>(x1),
                            static_cast<double>(y0), static_cast<double>(y1));
        }
        std::printf("\n");
    }
    const auto& r = f->root();
    std::printf("root children %u..%u\n", r.first, r.first + r.count);
    return 0;
}

TXRD2R_COMMAND(carshot, "carshot",
               "carshot <iso> <car id> <out.png> [WxH] [yaw deg] [lod]   draw a car with wheels and paint (software 3D)")
{
    if (args.size() < 3 || args.size() > 6) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    Vfs vfs(*archive);
    std::string error;
    const auto db = CarDatabase::load(vfs, &error);
    unsigned w = 800, h = 560;
    if (args.size() > 3 && std::sscanf(args[3].c_str(), "%ux%u", &w, &h) != 2) return 2;
    const float yaw = args.size() > 4 ? std::strtof(args[4].c_str(), nullptr) * 3.14159265f / 180.0f : 0.0f;
    const int lod = args.size() > 5 ? std::atoi(args[5].c_str()) : 0;
    // TXRD2R_CARD=<card folder>:<garage position>: that garage car's record supplies the tuning parts
    std::optional<CarTuning> tuning;
    if (const char* card = std::getenv("TXRD2R_CARD")) {
        const std::string spec = card;
        const auto colon = spec.rfind(':');
        SystemDataStore store{memcard::CardFolder{spec.substr(0, colon)}, std::vector<u8>{}, nullptr};
        std::vector<u8> data;
        SaveState st;
        if (colon != std::string::npos && store.read(&data) == memcard::LoadStatus::Ok && st.assign(std::move(data)))
            tuning = car_tuning(st.garage_record(std::atoi(spec.c_str() + colon + 1)));
    }
    const auto scene = db ? build_car_scene(vfs, *db, std::atoi(args[1].c_str()), lod, &error,
                                            std::getenv("TXRD2R_COLOUR") ? std::atoi(std::getenv("TXRD2R_COLOUR")) : 0,
                                            tuning ? &*tuning : nullptr)
                          : std::nullopt;
    if (!scene) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    RasterTarget target;
    if (std::getenv("TXRD2R_BENCH")) {
        // time the dealer's showroom path: the size and samples the page uses, 60 frames of turning
        target.resize(w, h, 2);
        const Camera3D cam = showroom_camera(*scene, static_cast<float>(w) / static_cast<float>(h));
        const auto t0 = std::chrono::steady_clock::now();
        for (int f = 0; f < 60; ++f) {
            target.clear();
            raster_car_showroom(*scene, cam, yaw - 0.004f * static_cast<float>(f), target);
            target.resolve();
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("showroom %ux%u x2 samples: %.1f ms per frame\n", w, h, ms / 60.0);
        return 0;
    }
    const bool showroom = std::getenv("TXRD2R_SHOWROOM") != nullptr; // the dealer's camera, floor and lights
    target.resize(w, h, showroom ? 2 : 3);
    target.clear();
    if (showroom)
        raster_car_showroom(*scene, showroom_camera(*scene, static_cast<float>(w) / static_cast<float>(h)), yaw, target);
    else
        raster_car_scene(*scene, camera_for(*scene), yaw, target);
    target.resolve();
    // over a dark grey background; TXRD2R_BG = another grey level (0–255), e.g. the dealer floor's ≈200
    const unsigned bg = std::getenv("TXRD2R_BG") ? static_cast<unsigned>(std::atoi(std::getenv("TXRD2R_BG"))) : 40u;
    for (std::size_t i = 0; i < target.rgba.size(); i += 4) { // over a dark grey background
        const unsigned a = target.rgba[i + 3];
        for (int c = 0; c < 3; ++c)
            target.rgba[i + static_cast<std::size_t>(c)] =
                static_cast<u8>(std::min(255u, target.rgba[i + static_cast<std::size_t>(c)] + bg * (255u - a) / 255u)); // premultiplied
        target.rgba[i + 3] = 255;
    }
    std::printf("%zu triangles, %zu images\n", scene->tris.size(), scene->images.size());
    return write_png_rgba(args[2], w, h, target.rgba) ? 0 : 1;
}

TXRD2R_COMMAND(model, "model", "model <iso> <index> <out.obj>   car model (XVI0) -> OBJ; prints parts")
{
    if (args.size() != 3) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    const std::size_t index = parse_count(args[1]);
    std::string error;
    const auto data = index < archive->count() ? archive->read(index, &error) : std::nullopt;
    const auto items = data ? parse_pack(*data) : std::nullopt;
    if (!items || items->empty()) {
        std::fprintf(stderr, "error: entry %zu is not a model pack\n", index);
        return 1;
    }
    const auto m = decode_car_model(ByteSpan(*data).subspan((*items)[0].offset, (*items)[0].size), &error);
    if (!m) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    std::FILE* f = std::fopen(args[2].c_str(), "w");
    if (!f) return 1;
    std::size_t base = 1;
    if (std::getenv("TXRD2R_MESH_INFO"))
        for (const auto& l : m->locators) std::printf("locator %u at %.3f %.3f %.3f\n", l.id, l.pos[0], l.pos[1], l.pos[2]);
    for (const auto& p : m->parts) {
        std::printf("part %2u%s: %zu meshes", p.id, p.has_pivot ? " (pivot)" : "", p.meshes.size());
        if (std::getenv("TXRD2R_MESH_INFO"))
            std::printf("  box %.3f %.3f %.3f … %.3f %.3f %.3f", p.bbox_min[0], p.bbox_min[1], p.bbox_min[2], p.bbox_max[0],
                        p.bbox_max[1], p.bbox_max[2]);
        std::printf("\n");
        for (std::size_t mi = 0; mi < p.meshes.size(); ++mi) {
            const auto& me = p.meshes[mi];
            if (std::getenv("TXRD2R_MESH_INFO"))
                std::printf("  mesh %zu flags %03X layer %X tex %u/%u test %05llX clamp %011llX uv %u  c0 %.2f %.2f %.2f %.2f  c1 %.2f %.2f %.2f %.2f\n",
                            mi, me.flags, me.layer, me.texture, me.texture2,
                            static_cast<unsigned long long>(me.test), static_cast<unsigned long long>(me.clamp), me.uv_pairs, me.colour[0][0],
                            me.colour[0][1], me.colour[0][2], me.colour[0][3], me.colour[1][0], me.colour[1][1],
                            me.colour[1][2], me.colour[1][3]);
            if (std::getenv("TXRD2R_MESH_INFO") && me.has_colours) {
                std::size_t n = 0;
                unsigned lo = 255, hi = 0;
                for (const auto& b : me.batches)
                    for (const auto& v : b) {
                        ++n;
                        lo = std::min<unsigned>(lo, v.rgba[3]);
                        hi = std::max<unsigned>(hi, v.rgba[3]);
                    }
                std::printf("    %zu vertices, colour alpha %u…%u\n", n, lo, hi);
            }
            // Group name: part, mesh, layer word, then the texture slot or "flat" when the geometry has no
            // texture coordinates (mesh flag 0x40 clear; car_model.md §4).
            if (me.uv_pairs)
                std::fprintf(f, "g part%u_mesh%zu_L%X_tex%u\n", p.id, mi, me.layer, me.texture);
            else
                std::fprintf(f, "g part%u_mesh%zu_L%X_flat\n", p.id, mi, me.layer);
            for (const auto& b : me.batches) {
                for (const auto& v : b) {
                    const float* uv = std::getenv("TXRD2R_OBJ_UV2") && me.uv_pairs == 2 ? v.uv2 : v.uv; // research: second layer
                    std::fprintf(f, "v %g %g %g\nvt %g %g\nvn %d %d %d\n", v.pos[0], v.pos[1], v.pos[2], uv[0],
                                 1.0f - uv[1], v.normal[0], v.normal[1], v.normal[2]);
                }
                for (std::size_t k = 2; k < b.size(); ++k) {
                    if (b[k].strip_start) continue;
                    std::size_t a = base + k - 2, c = base + k - 1, d = base + k;
                    if (k % 2) std::swap(a, c);
                    std::fprintf(f, "f %zu/%zu/%zu %zu/%zu/%zu %zu/%zu/%zu\n", a, a, a, c, c, c, d, d, d);
                }
                base += b.size();
            }
        }
    }
    std::fclose(f);
    std::printf("%zu meshes, %zu vertices -> %s\n", m->mesh_count(), m->vertex_count(), args[2].c_str());
    // The textures beside the OBJ as <name>_tex<n>.png (car_model.md §5); run-time slots are skipped.
    if (items->size() > 1) {
        const auto& t = (*items)[1];
        const auto tex = decode_model_textures(ByteSpan(*data).subspan(t.offset, t.size), &error);
        if (!tex) std::fprintf(stderr, "textures: %s\n", error.c_str());
        const std::filesystem::path obj(args[2]);
        for (std::size_t i = 0; tex && i < tex->size(); ++i) {
            const ModelTexture& mt = (*tex)[i];
            if (mt.empty) {
                std::printf("texture %zu: %ux%u, filled at run time\n", i, mt.picture.width, mt.picture.height);
                continue;
            }
            const auto png = obj.parent_path() / (obj.stem().string() + "_tex" + std::to_string(i) + ".png");
            write_png_rgba(png, mt.picture.width, mt.picture.height, mt.picture.rgba);
            std::printf("texture %zu: %ux%u -> %s\n", i, mt.picture.width, mt.picture.height, png.string().c_str());
        }
    }
    return 0;
}

// Reads every file of the courses and compares what they say about each other (docs/formats/course.md).
TXRD2R_COMMAND(course, "course", "course <iso> [course]           read and cross-check the course data")
{
    if (args.empty() || args.size() > 2) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::string error;
    const auto disc = identify_disc(*iso, &error);
    const auto exe = disc && disc->release && std::string(disc->release->id) == "us" ? ExeImage::load(*iso, *disc, &error) : std::nullopt;
    if (!exe) {
        std::fprintf(stderr, "error: the course table is only known for the NTSC-U disc %s\n", error.c_str());
        return 1;
    }
    int problems = 0;
    const auto complain = [&](int entry, const std::string& text) {
        ++problems;
        if (problems <= 200) std::printf("  entry %d: %s\n", entry, text.c_str());
    };
    const int from = args.size() > 1 ? static_cast<int>(parse_count(args[1])) : 0;
    const int to = args.size() > 1 ? from + 1 : kCourseCount;
    std::set<u32> done;
    for (int c = from; c < to; ++c)
        for (int variant = 0; variant < kCourseVariants; ++variant) {
            const auto v = load_course_variant(*exe, c, variant, &error);
            if (!v) {
                std::printf("course %d variant %d: %s\n", c, variant, error.c_str());
                ++problems;
                continue;
            }
            if (!done.insert(v->key).second) continue;
            const auto load = [&](int entry) {
                auto d = archive->read(static_cast<std::size_t>(entry), &error);
                if (!d) complain(entry, error);
                return d ? std::move(*d) : std::vector<u8>();
            };
            const auto road = decode_road(load(v->road), &error);
            if (!road) complain(v->road, error);
            const auto line = decode_driving_line(load(v->line), &error);
            if (!line) complain(v->line, error);
            std::size_t faces = 0, walls = 0, segments = 0;
            if (road)
                for (const auto& a : *road) {
                    faces += a.faces.size();
                    walls += a.walls.size();
                    for (const auto& f : a.faces)
                        for (int k = 0; k < 4; ++k)
                            if (f.vertex[k] >= a.vertices.size() && !(k == 3 && f.vertex[k] == 0xFFFF)) complain(v->road, "face vertex out of range");
                    for (const auto& w : a.walls)
                        if (w.a >= a.vertices.size() || w.b >= a.vertices.size()) complain(v->road, "wall vertex out of range");
                    std::size_t nf = 0, nw = 0;
                    for (const auto& b : a.blocks) {
                        if (b.first_face != nf || b.first_wall != nw) complain(v->road, "blocks do not follow each other");
                        nf += b.face_count;
                        nw += b.wall_count;
                        for (int k = 0; k < 4; ++k)
                            if (b.outline[k] >= a.outline.size() && !(k == 3 && b.outline[k] == 0xFFFF)) complain(v->road, "outline point out of range");
                    }
                    if (nf != a.faces.size()) complain(v->road, "faces " + std::to_string(nf) + " used of " + std::to_string(a.faces.size()));
                    if (nw != a.walls.size()) complain(v->road, "walls " + std::to_string(nw) + " used of " + std::to_string(a.walls.size()));
                    for (const auto& l : a.links)
                        if (l.from != -1 && (l.from < 0 || l.from >= static_cast<int>(a.blocks.size()) || l.area < 0 || l.area >= static_cast<int>(road->size())
                                             || l.block < 0 || l.block >= static_cast<int>((*road)[l.area].blocks.size())))
                            complain(v->road, "link out of range");
                }
            const auto on_line = [&](const CoursePlace& p, const char* what) {
                if (line && (p.area < 0 || p.area >= static_cast<int>(line->areas.size()) || p.segment < 0 ||
                             p.segment >= static_cast<int>(line->areas[p.area].segments.size())))
                    complain(v->line, std::string(what) + " outside the line: " + std::to_string(p.area) + "/" + std::to_string(p.segment));
            };
            if (line)
                for (const auto& a : line->areas) {
                    segments += a.segments.size();
                    for (const auto& s : a.segments)
                        if (road && s.road_area != 0xFFFF && (s.road_area >= road->size() || s.road_block >= (*road)[s.road_area].blocks.size())) complain(v->line, "road block out of range");
                    for (const auto& n : a.next) on_line(n, "next area");
                    for (const auto& n : a.previous) on_line(n, "previous area");
                }
            for (const auto& g : v->gates)
                for (const auto& p : g) {
                    on_line(p.place, "gate");
                    if (p.model > 0 && !decode_course_model(load(p.model), &error)) complain(p.model, error);
                }
            for (const auto& k : v->corners) {
                on_line(k.start, "corner start");
                on_line({k.end.area, 0}, "corner end"); // the last corner of an area may end past its last segment
            }

            if (const auto air = load_course_atmosphere(*exe, c, variant, &error)) {
                for (const auto& f : air->fog)
                    if (!(f.draw_distance > 0 && f.draw_distance < 100000) || f.clear > 0xFFFFFF || f.colour > 0xFFFFFF || !(f.start < f.effective_end())) complain(v->fixed, "odd fog");
            } else complain(v->fixed, error);

            const auto fixed = load(v->fixed);
            const auto items = parse_pack(fixed);
            std::vector<VisibilityTable> visibility;
            if (!items || items->size() != 8) complain(v->fixed, "not a pack of 8");
            else if (const auto vis = parse_pack(ByteSpan(fixed).subspan((*items)[4].offset, (*items)[4].size))) {
                for (const auto& i : *vis) {
                    auto t = decode_visibility(ByteSpan(fixed).subspan((*items)[4].offset + i.offset, i.size), &error);
                    if (!t) complain(v->fixed, error);
                    visibility.push_back(t ? std::move(*t) : VisibilityTable{});
                }
            } else complain(v->fixed, "no visibility pack");
            if (!decode_hiding_walls(load(v->hiding), &error)) complain(v->hiding, error);
            if (visibility.size() != v->groups.size()) complain(v->fixed, std::to_string(visibility.size()) + " visibility tables for " + std::to_string(v->groups.size()) + " groups");

            std::size_t chunks = 0, meshes = 0, vertices = 0, bad_starts = 0, unlisted = 0, sprites = 0;
            std::map<std::string, int> layers;
            for (std::size_t g = 0; g < v->groups.size(); ++g) {
                const auto& group = v->groups[g];
                if (group.index < 0) continue;
                const auto index = load(group.index);
                const auto parts = parse_pack(index);
                std::optional<std::vector<CourseMaterial>> materials;
                if (parts && parts->size() == 4) materials = decode_course_materials(ByteSpan(index).subspan((*parts)[3].offset, (*parts)[3].size), &error);
                if (!materials) complain(group.index, "no materials: " + error);
                if (materials && items && items->size() == 8) {
                    // The picture word names one of four sets: the course's two, then the group's two (course.md §7).
                    const auto pictures = [](ByteSpan f, const PackItem& i) -> int {
                        const ByteSpan t = f.subspan(i.offset, i.size);
                        return t.size() >= 16 && std::memcmp(t.data(), "TIM2", 4) == 0 ? read_le16(&t[6]) : 0;
                    };
                    const int sets[4] = {pictures(fixed, (*items)[0]), pictures(fixed, (*items)[1]), pictures(index, (*parts)[0]), pictures(index, (*parts)[1])};
                    for (const auto& m : *materials)
                        if ((m.flags & CourseMaterial::kTextured) && ((m.layer[0].file >> 8) > 3 || m.layer[0].picture >= sets[m.layer[0].file >> 8])) complain(group.index, "picture out of range");
                }
                if (materials)
                    for (const auto& m : *materials)
                        for (int l = 0; l < 2; ++l) {
                            char t[96];
                            std::snprintf(t, sizeof t, "order %u layer %d file %04X prim %llX alpha %llX test %llX", m.order, l, m.layer[l].file,
                                          static_cast<unsigned long long>(m.layer[l].prim), static_cast<unsigned long long>(m.layer[l].alpha), static_cast<unsigned long long>(m.layer[l].test));
                            ++layers[t];
                        }
                if (materials)
                    for (const auto& m : *materials) {
                        if (m.order >= 150) complain(group.index, "draw order out of range");
                        if (((m.flags & CourseMaterial::kTextured) != 0) != m.layer[0].textured()) complain(group.index, "texture flag and PRIM differ");
                        if (m.flags & CourseMaterial::kSecondLayer) complain(group.index, "a second layer");
                    }
                if (parts && parts->size() == 4) {
                    const ByteSpan pack = ByteSpan(index).subspan((*parts)[2].offset, (*parts)[2].size);
                    if (const auto lists = parse_pack(pack))
                        for (const auto& i : *lists) {
                            const auto s = decode_scenery_sprites(pack.subspan(i.offset, i.size), &error);
                            if (!s) complain(group.index, error);
                            else
                                for (const auto& k : *s) sprites += k.sprites.size();
                        }
                }
                std::set<int> slots;
                for (int e = group.first; e <= group.last; ++e) {
                    const auto chunk = decode_scenery_chunk(load(e), &error);
                    if (!chunk) {
                        complain(e, error);
                        continue;
                    }
                    ++chunks;
                    meshes += chunk->size();
                    const int slot = static_cast<int>(archive->entry(static_cast<std::size_t>(e)).tag & 0xFFFF);
                    slots.insert(slot);
                    if (g < visibility.size()) {
                        const auto& boxes = visibility[g].slots;
                        const auto box = std::find_if(boxes.begin(), boxes.end(), [&](const VisibilitySlot& s) { return s.slot == slot; });
                        if (box == boxes.end()) ++unlisted;
                        else if (box->meshes < static_cast<int>(chunk->size()))
                            complain(e, "meshes " + std::to_string(chunk->size()) + ", visibility says " + std::to_string(box->meshes));
                    }
                    for (const auto& m : *chunk) {
                        if (materials && m.material >= materials->size()) complain(e, "material out of range");
                        for (const auto& b : m.batches) {
                            vertices += b.size();
                            if (b.size() < 3 || !b[0].no_triangle || !b[1].no_triangle) ++bad_starts;
                        }
                    }
                }
                if (g < visibility.size() && slots.size() < visibility[g].slots.size()) complain(group.first, std::to_string(slots.size()) + " slots of " + std::to_string(visibility[g].slots.size()));
            }
            std::printf("course %2d variant %d: road %d (%zu areas, %zu faces, %zu walls), line %d (%zu areas%s, %zu segments), scenery %d (%zu groups, %zu chunks, %zu meshes, %zu vertices), corners %zu, gates %zu/%zu/%zu/%zu, odd strips %zu, chunks without a box %zu, sprites %zu\n",
                        c, variant, v->road, road ? road->size() : 0, faces, walls, v->line, line ? line->areas.size() : 0, line && line->packed ? " packed" : "", segments, v->fixed, v->groups.size(),
                        chunks, meshes, vertices, v->corners.size(), v->gates[0].size(), v->gates[1].size(), v->gates[2].size(), v->gates[3].size(), bad_starts, unlisted, sprites);
            if (std::getenv("TXRD2R_MESH_INFO"))
                for (const auto& [t, n] : layers) std::printf("    %s: %d\n", t.c_str(), n);
            std::fflush(stdout);
        }
    std::printf("%d problems\n", problems);
    return problems ? 1 : 0;
}

TXRD2R_COMMAND(pack, "pack", "pack <iso> <index>              list the items of a pack entry (nested packs too)")
{
    if (args.size() != 2) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    const std::size_t index = parse_count(args[1]);
    std::string error;
    const auto data = index < archive->count() ? archive->read(index, &error) : std::nullopt;
    if (!data) {
        std::fprintf(stderr, "error: %s\n", index < archive->count() ? error.c_str() : "index out of range");
        return 1;
    }
    struct Lister {
        static void list(ByteSpan d, std::size_t base, int depth)
        {
            const auto items = parse_pack(d);
            if (!items) return;
            for (std::size_t k = 0; k < items->size(); ++k) {
                const auto& it = (*items)[k];
                const ByteSpan sub = d.subspan(it.offset, it.size);
                std::printf("%*s[%zu] +0x%06zx  %8u bytes  %s\n", depth * 4, "", k, base + it.offset, it.size,
                            classify_item(sub));
                list(sub, base + it.offset, depth + 1);
            }
        }
    };
    if (!parse_pack(*data)) {
        std::printf("entry %zu is not a pack (%s, %zu bytes)\n", index, classify_item(*data), data->size());
        return 0;
    }
    Lister::list(*data, 0, 0);
    return 0;
}

TXRD2R_COMMAND(movie, "movie",
               "movie <iso> <path-on-disc> <out-dir> [every [max]]   decode a .PSS video, save every Nth frame as PNG")
{
    if (args.size() < 3 || args.size() > 5) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    const auto entry = iso->find(args[1]);
    std::string error;
    const auto file = entry ? iso->read_all(*entry) : std::nullopt;
    if (!file) {
        std::fprintf(stderr, "error: cannot read %s\n", args[1].c_str());
        return 1;
    }
    auto streams = demux_pss(*file, &error);
    if (!streams) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    std::printf("%u packs, %u video packets (%zu bytes), %u audio packets (%zu bytes)\n", streams->packs,
                streams->video_packets, streams->video.size(), streams->audio_packets, streams->audio.size());
    if (const auto a = parse_pss_audio(streams->audio, &error))
        std::printf("audio: format %u, %u Hz, %u channels, interleave %u, %.2f s\n", a->format, a->rate, a->channels,
                    a->interleave, a->channels ? static_cast<double>(a->pcm.size()) / a->channels / a->rate : 0.0);
    else
        std::printf("audio: %s\n", error.c_str());
    const std::size_t every = args.size() > 3 ? std::max<std::size_t>(1, parse_count(args[3])) : 30;
    const std::size_t max = args.size() > 4 ? parse_count(args[4]) : static_cast<std::size_t>(-1);
    std::error_code ec;
    std::filesystem::create_directories(args[2], ec);
    Mpeg2Decoder dec(std::move(streams->video));
    std::size_t n = 0;
    while (n < max) {
        const auto f = dec.next_frame();
        if (!f) break;
        if (n % every == 0) {
            char name[32];
            std::snprintf(name, sizeof name, "frame_%05zu.png", n);
            write_png_rgba(std::filesystem::path(args[2]) / name, f->width, f->height, f->to_rgba());
        }
        ++n;
    }
    std::printf("%zu frames, %ux%u at %.3f fps%s%s\n", n, dec.width(), dec.height(), dec.frame_rate(),
                dec.error().empty() ? "" : ", stopped: ", dec.error().c_str());
    return dec.error().empty() ? 0 : 1;
}

TXRD2R_COMMAND(wav, "wav",
               "wav <iso> <bank 0-70> <out-dir>   sound bank (sound_bank.md): each program at note 60 as a WAV file")
{
    if (args.size() != 3) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    const std::size_t k = parse_count(args[1]);
    std::string error;
    const auto hd = archive->read(2872 + k, &error);
    const auto bd = hd ? archive->read(2943 + k, &error) : std::nullopt;
    const auto bank = bd ? SoundBank::decode(*hd, bd->size(), &error) : std::nullopt;
    if (!bank) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    std::error_code ec;
    std::filesystem::create_directories(args[2], ec);
    // One WAV per program: its first split's first sample, at the sample's own rate (no pitch, volume or envelope).
    for (std::size_t p = 0; p < bank->programs.size(); ++p) {
        const BankProgram& prog = bank->programs[p];
        if (!prog.present || prog.splits.empty()) continue;
        const i32 set = prog.splits[0].sample_set;
        if (set < 0 || static_cast<std::size_t>(set) >= bank->sample_sets.size() || bank->sample_sets[set].empty()) continue;
        const i32 si = bank->sample_sets[static_cast<std::size_t>(set)][0];
        if (si < 0 || static_cast<std::size_t>(si) >= bank->samples.size()) continue;
        const i32 vi = bank->samples[static_cast<std::size_t>(si)].vag;
        if (vi < 0 || static_cast<std::size_t>(vi) >= bank->vags.size()) continue;
        const BankVag& v = bank->vags[static_cast<std::size_t>(vi)];
        if (v.offset >= bd->size()) continue;
        const auto pcm = decode_vag(bd->data() + v.offset, std::min<std::size_t>(v.size, bd->size() - v.offset));
        std::vector<u8> w;
        auto put32 = [&](u32 x) { for (int i = 0; i < 4; ++i) w.push_back(static_cast<u8>(x >> (8 * i))); };
        auto put16 = [&](u16 x) { w.push_back(static_cast<u8>(x)); w.push_back(static_cast<u8>(x >> 8)); };
        const u32 bytes = static_cast<u32>(pcm.size() * 2);
        w.insert(w.end(), {'R', 'I', 'F', 'F'});
        put32(36 + bytes);
        w.insert(w.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
        put32(16); put16(1); put16(1); put32(v.sample_rate); put32(v.sample_rate * 2); put16(2); put16(16);
        w.insert(w.end(), {'d', 'a', 't', 'a'});
        put32(bytes);
        for (const i16 x : pcm) put16(static_cast<u16>(x));
        char name[48];
        std::snprintf(name, sizeof name, "bank%02zu_prog%02zu.wav", k, p);
        if (!write_whole_file(std::filesystem::path(args[2]) / name, ByteSpan(w.data(), w.size()))) {
            std::fprintf(stderr, "error: cannot write %s\n", name);
            return 1;
        }
        std::printf("%s  %zu samples at %u Hz\n", name, pcm.size(), v.sample_rate);
    }
    return 0;
}

TXRD2R_COMMAND(music, "music",
               "music <iso> [track out.wav [seconds]]   list the music tracks (music.md), or write the start of one as WAV")
{
    if (args.empty() || args.size() == 2 || args.size() > 4) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::string error;
    const auto data = archive->read(kMusicIndexEntry, &error);
    const auto idx = data ? MusicIndex::decode(*data, &error) : std::nullopt;
    if (!idx) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    if (args.size() == 1) {
        for (std::size_t i = 0; i < idx->tracks.size(); ++i) {
            const MusicTrack& t = idx->tracks[i];
            std::printf("%3zu  %-24s %5u Hz  %7.1f s\n", i, t.name.c_str(), t.rate,
                        static_cast<double>(t.size) / 32.0 * 28.0 / t.rate);
        }
        return 0;
    }
    const std::size_t n = parse_count(args[1]);
    if (n >= idx->tracks.size()) return 2;
    const MusicTrack& t = idx->tracks[n];
    const double seconds = args.size() > 3 ? std::atof(args[3].c_str()) : 30.0;
    std::vector<i16> frames;
    AdpcmState l, r;
    std::vector<u8> block;
    for (std::size_t b = 0; b < MusicIndex::block_count(t) && frames.size() / 2 < seconds * t.rate; ++b) {
        const u64 at = static_cast<u64>(b) * 2 * kMusicInterleave;
        const std::size_t bytes = static_cast<std::size_t>(std::min<u64>(2 * kMusicInterleave, t.size - at));
        block.resize(bytes);
        if (!archive->read_range(kMusicStreamEntry, t.offset + at, block.data(), bytes, &error)) {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return 1;
        }
        decode_music_block(block.data(), bytes / 2, l, r, frames);
    }
    std::vector<u8> w;
    auto put32 = [&](u32 x) { for (int i = 0; i < 4; ++i) w.push_back(static_cast<u8>(x >> (8 * i))); };
    auto put16 = [&](u16 x) { w.push_back(static_cast<u8>(x)); w.push_back(static_cast<u8>(x >> 8)); };
    const u32 bytes = static_cast<u32>(frames.size() * 2);
    w.insert(w.end(), {'R', 'I', 'F', 'F'});
    put32(36 + bytes);
    w.insert(w.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    put32(16); put16(1); put16(2); put32(t.rate); put32(t.rate * 4); put16(4); put16(16);
    w.insert(w.end(), {'d', 'a', 't', 'a'});
    put32(bytes);
    for (const i16 x : frames) put16(static_cast<u16>(x));
    if (!write_whole_file(args[2], ByteSpan(w.data(), w.size()))) {
        std::fprintf(stderr, "error: cannot write %s\n", args[2].c_str());
        return 1;
    }
    std::printf("%s: %.1f s of %s\n", args[2].c_str(), static_cast<double>(frames.size()) / 2 / t.rate, t.name.c_str());
    return 0;
}

TXRD2R_COMMAND(text, "text",
               "text <iso> [first [count]]   the game's strings (text.md) by id, as ASCII")
{
    if (args.empty() || args.size() > 3) return 2;
    auto iso = open_iso(args[0]);
    if (!iso) return 1;
    auto archive = open_archive(*iso);
    if (!archive) return 1;
    std::string error;
    const auto a = archive->read(kShortTextEntry, &error);
    const auto b = a ? archive->read(kLongTextEntry, &error) : std::nullopt;
    const auto bank = b ? TextBank::decode(ByteSpan(a->data(), a->size()), ByteSpan(b->data(), b->size()), &error)
                        : std::nullopt;
    if (!bank) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    const std::size_t total = bank->short_count() + bank->long_count();
    const std::size_t first = args.size() > 1 ? parse_count(args[1]) : 0;
    const std::size_t count = args.size() > 2 ? parse_count(args[2]) : total;
    for (std::size_t id = first; id < total && id < first + count; ++id) {
        const std::string s = text_to_ascii(bank->string(static_cast<u32>(id)));
        if (!s.empty()) std::printf("%5zu  %s\n", id, s.c_str());
    }
    return 0;
}

int main(int argc, char** argv)
{
    if (argc >= 2) {
        for (const auto& c : commands()) {
            if (std::strcmp(argv[1], c.name) == 0) {
                const int rc = c.run(std::vector<std::string>(argv + 2, argv + argc));
                if (rc == 2) std::fprintf(stderr, "usage: txrd2rtool %s\n", c.usage);
                return rc;
            }
        }
    }
    std::fprintf(stderr, "usage: txrd2rtool <command> ...\n");
    for (const auto& c : commands()) std::fprintf(stderr, "  %s\n", c.usage);
    return 2;
}
