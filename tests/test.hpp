// Tiny self-registering test framework.
//
//   TXRD2R_TEST(name) { CHECK(x == y); }                 unit test, no game data
//   TXRD2R_DISC_TEST(name) { use disc_path(); }          needs TXRD2R_DISC=/path/to/game.iso, skipped without it
#pragma once

#include <cstdio>
#include <string>
#include <vector>

namespace txrd2r::test {

struct TestCase {
    const char* name;
    void (*fn)();
    bool needs_disc;
};

std::vector<TestCase>& registry();
const std::string& disc_path();
void report_failure(const char* file, int line, const char* expr);

struct Registrar {
    Registrar(const char* name, void (*fn)(), bool needs_disc) { registry().push_back({name, fn, needs_disc}); }
};

} // namespace txrd2r::test

#define TXRD2R_TEST_IMPL(name, disc)                                                                                   \
    static void test_##name();                                                                                         \
    static ::txrd2r::test::Registrar test_registrar_##name(#name, test_##name, disc);                                  \
    static void test_##name()

#define TXRD2R_TEST(name) TXRD2R_TEST_IMPL(name, false)
#define TXRD2R_DISC_TEST(name) TXRD2R_TEST_IMPL(name, true)

#define CHECK(expr)                                                                                                    \
    do {                                                                                                               \
        if (!(expr)) ::txrd2r::test::report_failure(__FILE__, __LINE__, #expr);                                        \
    } while (0)

// Stops the current test on failure (for preconditions whose failure would make the rest meaningless).
#define REQUIRE(expr)                                                                                                  \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            ::txrd2r::test::report_failure(__FILE__, __LINE__, #expr);                                                 \
            return;                                                                                                    \
        }                                                                                                              \
    } while (0)
