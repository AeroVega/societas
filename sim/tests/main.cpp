#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "societas/sim/carved.h"

namespace {

// The worn country every drawn land lies under (WornLand), as the game loads it. The tests run from the
// repository's root.
const bool g_worn_land = [] {
    std::FILE *f = std::fopen("game/assets/terrain/worn_land.bin", "rb");
    std::vector<unsigned char> bytes;
    if (f) {
        std::fseek(f, 0, SEEK_END);
        bytes.resize(static_cast<size_t>(std::ftell(f)));
        std::rewind(f);
        bytes.resize(std::fread(bytes.data(), 1, bytes.size(), f));
        std::fclose(f);
    }
    if (societas::WornLand::use(bytes.data(), bytes.size())) return true;
    std::fprintf(stderr, "no game/assets/terrain/worn_land.bin here: run the tests from the repository's root\n");
    std::exit(3);
}();

// The core builds without exceptions, so doctest's REQUIRE cannot unwind out
// of a failing test case: on its own it carries on like CHECK, into whatever
// the requirement was guarding (a bad index, a null pointer). This listener
// stops the run instead, saying which requirement failed.
struct StopOnRequire : doctest::IReporter {
    explicit StopOnRequire(const doctest::ContextOptions &) {}
    void report_query(const doctest::QueryData &) override {}
    void test_run_start() override {}
    void test_run_end(const doctest::TestRunStats &) override {}
    void test_case_start(const doctest::TestCaseData &) override {}
    void test_case_reenter(const doctest::TestCaseData &) override {}
    void test_case_end(const doctest::CurrentTestCaseStats &) override {}
    void test_case_exception(const doctest::TestCaseException &) override {}
    void subcase_start(const doctest::SubcaseSignature &) override {}
    void subcase_end() override {}
    void log_message(const doctest::MessageData &) override {}
    void test_case_skipped(const doctest::TestCaseData &) override {}
    void log_assert(const doctest::AssertData &a) override {
        if (!a.m_failed || !(a.m_at & doctest::assertType::is_require)) return;
        std::fprintf(stderr, "\n%s:%d: REQUIRE( %s ) failed: stopping, since this build cannot unwind the test case\n",
                     a.m_file, a.m_line, a.m_expr);
        std::fflush(stdout);
        std::fflush(stderr);
        std::exit(3);
    }
};

}  // namespace

DOCTEST_REGISTER_LISTENER("stop-on-require", 1, StopOnRequire);
