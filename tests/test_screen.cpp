// Screen file decoder tests (docs/formats/screen.md). Unit tests build synthetic files; the disc tests read the
// player's disc (TXRD2R_DISC).

#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/screen.hpp"

#include <cstring>
#include <vector>

using namespace txrd2r;

namespace {

void put32(std::vector<u8>& v, u32 x)
{
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<u8>(x >> (8 * i)));
}
void putf(std::vector<u8>& v, float f)
{
    u32 x;
    std::memcpy(&x, &f, 4);
    put32(v, x);
}

// A common header (screen.md §2.2) at position (x, y), size w x h.
void put_node(std::vector<u8>& v, i32 param, float x, float y, i32 w, i32 h)
{
    put32(v, static_cast<u32>(param));
    put32(v, 0);
    putf(v, x);
    putf(v, y);
    for (int i = 0; i < 4; ++i) put32(v, 0);
    put32(v, static_cast<u32>(w));
    put32(v, static_cast<u32>(h));
    putf(v, 0);
    putf(v, 0);
    putf(v, 1);
    putf(v, 1);
    putf(v, 0);
    putf(v, 1);
    put32(v, 3);
    put32(v, 0);
}

// One sprite and one 4-vertex polygon inside a group, no texture. Root lists [group]; the group lists both.
std::vector<u8> make_screen()
{
    std::vector<u8> f;
    put32(f, 12);
    put32(f, 0); // layout size, patched below
    put32(f, 0); // no texture
    put32(f, 1); // n0
    put32(f, 1); // sprites
    put32(f, 1); // groups
    put32(f, 1); // polygons
    put32(f, 0); // text boxes
    // A
    put32(f, 0); put32(f, 0); put32(f, 0); putf(f, 1); putf(f, 1);
    // B: items (id, type, index)
    put32(f, 0); put32(f, 0); put32(f, 0); // sprite 0
    put32(f, 1); put32(f, 2); put32(f, 0); // polygon 0
    put32(f, 2); put32(f, 1); put32(f, 0); // group 0
    // C: sprite
    put_node(f, 0, 10, 20, 32, 16);
    put32(f, 1); put32(f, 32); put32(f, 16); put32(f, 32); put32(f, 16); put32(f, 0); put32(f, 2); put32(f, 0x808080);
    // D: group -> child list 0
    put_node(f, 0, 100, 50, 64, 64); // a group is the common header alone
    // E: polygon
    put_node(f, 4, 0, 0, 64, 64);
    put32(f, 4);
    const float xy[4][2] = {{640, 2}, {640, 0}, {0, 2}, {0, 0}};
    for (int i = 0; i < 16; ++i) {
        putf(f, i < 4 ? xy[i][0] : 0);
        putf(f, i < 4 ? xy[i][1] : 0);
        put32(f, i < 4 ? 0xFF0B175Eu : 0);
    }
    // G: child list 0 = items 0..1, root = item 2
    put32(f, 0); put32(f, 0); put32(f, 2); put32(f, 64); put32(f, 64);
    put32(f, 0xFFFFFFFFu); put32(f, 2); put32(f, 1); put32(f, 640); put32(f, 448);
    // The size field is 4 mod 16 and may fall short of the tables' end (screen.md §2.1).
    const u32 end = static_cast<u32>(f.size());
    const u32 layout = ((end - 4) & ~15u) + 4;
    std::memcpy(&f[4], &layout, 4);
    while (f.size() % 16) f.push_back(0);
    return f;
}

} // namespace

TXRD2R_TEST(screen_decodes_tree)
{
    const auto f = make_screen();
    REQUIRE(is_screen_file(f));
    std::string err;
    const auto s = decode_screen(f, &err);
    if (!s) std::fprintf(stderr, "    %s\n", err.c_str());
    REQUIRE(s.has_value());
    CHECK(s->items.size() == 3);
    CHECK(s->sprites.size() == 1 && s->polygons.size() == 1 && s->groups.size() == 1);
    CHECK(s->child_lists.size() == 2);
    CHECK(s->root().parent == -1 && s->root().first == 2 && s->root().count == 1);
    CHECK(s->items[2].type == ScreenItemType::Group);
    CHECK(s->groups[0].x == 100.0f && s->groups[0].param == 0);
    CHECK(s->sprites[0].node.width == 32 && s->sprites[0].tex_height == 16);
    REQUIRE(s->polygons[0].vertices.size() == 4);
    CHECK(s->polygons[0].vertices[0].x == 640.0f && s->polygons[0].vertices[3].argb == 0xFF0B175Eu);
    CHECK(s->tim2_offset == 0);
}

TXRD2R_TEST(screen_rejects_bad_tables)
{
    std::string err;
    auto f = make_screen();
    f[12 + 4] = 5; // claims five sprites: the tables no longer end where the layout does
    CHECK(!decode_screen(f, &err).has_value());
    auto g = make_screen();
    g[32 + 20 + 4] = 7; // item type 7
    CHECK(!decode_screen(g, &err).has_value());
    CHECK(!is_screen_file(std::vector<u8>{11, 0, 0, 0}));
}

namespace {

std::unique_ptr<IsoImage> open_screen_disc()
{
    std::string error;
    return IsoImage::open(test::disc_path(), &error);
}

} // namespace

// screen.md §2: every screen file in the archive decodes, and every item is reachable from the root at most once.
TXRD2R_DISC_TEST(every_screen_file_decodes)
{
    auto iso = open_screen_disc();
    REQUIRE(iso);
    std::string error;
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    std::size_t screens = 0, failures = 0, items = 0, unreachable = 0, twice = 0;
    for (std::size_t i = 0; i < archive->count(); ++i) {
        if (archive->is_external(i)) continue;
        const auto data = archive->read(i, &error);
        if (!data || !is_screen_file(*data)) continue;
        ++screens;
        const auto s = decode_screen(*data, &error);
        if (!s) {
            if (failures++ < 10) std::fprintf(stderr, "    entry %zu: %s\n", i, error.c_str());
            continue;
        }
        std::vector<int> seen(s->items.size(), 0);
        std::vector<std::size_t> stack{s->child_lists.size() - 1};
        int guard = 0;
        while (!stack.empty() && guard++ < 100000) {
            const ScreenChildList& cl = s->child_lists[stack.back()];
            stack.pop_back();
            for (u32 k = 0; k < cl.count; ++k) {
                const ScreenItem& it = s->items[cl.first + k];
                ++seen[cl.first + k];
                if (it.type == ScreenItemType::Group) stack.push_back(static_cast<std::size_t>(s->groups[it.index].param));
            }
        }
        items += s->items.size();
        for (const int n : seen) {
            unreachable += n == 0;
            twice += n > 1;
        }
    }
    std::fprintf(stderr, "    %zu screen files, %zu items, %zu unreachable, %zu reached twice, %zu failed\n", screens,
                 items, unreachable, twice, failures);
    CHECK(screens > 600);
    CHECK(failures == 0);
    CHECK(twice == 0);
}
