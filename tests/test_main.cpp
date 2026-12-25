#include "test.hpp"

#include <chrono>
#include <cstdlib>
#include <cstring>

namespace txrd2r::test {

namespace {
int g_failures = 0;
std::string g_disc;
} // namespace

std::vector<TestCase>& registry()
{
    static std::vector<TestCase> list;
    return list;
}

const std::string& disc_path() { return g_disc; }

void report_failure(const char* file, int line, const char* expr)
{
    ++g_failures;
    std::fprintf(stderr, "    FAILED %s:%d: %s\n", file, line, expr);
}

} // namespace txrd2r::test

// Usage: txrd2r_tests [name-substring]
int main(int argc, char** argv)
{
    using namespace txrd2r::test;
    if (const char* d = std::getenv("TXRD2R_DISC")) g_disc = d;
    const char* filter = argc > 1 ? argv[1] : nullptr;

    int passed = 0, failed = 0, skipped = 0;
    for (const auto& t : registry()) {
        if (filter && !std::strstr(t.name, filter)) continue;
        if (t.needs_disc && g_disc.empty()) {
            ++skipped;
            continue;
        }
        const int before = g_failures;
        const auto start = std::chrono::steady_clock::now();
        t.fn();
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        const bool ok = g_failures == before;
        std::fprintf(stderr, "%s %s (%.2fs)\n", ok ? "[ ok ]" : "[FAIL]", t.name, secs);
        (ok ? passed : failed)++;
    }
    std::fprintf(stderr, "%d passed, %d failed, %d skipped%s\n", passed, failed, skipped,
                 skipped ? " (set TXRD2R_DISC to run disc tests)" : "");
    return failed ? 1 : 0;
}
