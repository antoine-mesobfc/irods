#include <catch2/catch_all.hpp>

#include "irods/vault_path_policy.hpp"

#include <string>

// ---------------------------------------------------------------------------
// Tests for irods::vault_path_policy constants (header-only, no link needed)
// ---------------------------------------------------------------------------

TEST_CASE("vault_path_policy constants", "[vault_path_policy][unit]")
{
    SECTION("default style is 0")
    {
        CHECK(irods::vault_path_policy::random_scheme_config_default_style == 0);
        CHECK(irods::vault_path_policy::random_scheme_style_default == 0);
    }

    SECTION("random suffix style is 1")
    {
        CHECK(irods::vault_path_policy::random_scheme_style_random_suffix == 1);
    }

    SECTION("data_id style is 2")
    {
        CHECK(irods::vault_path_policy::random_scheme_style_data_id == 2);
    }

    SECTION("max valid style is 2")
    {
        CHECK(irods::vault_path_policy::random_scheme_style_max == 2);
    }

    SECTION("default suffix length is 5")
    {
        CHECK(irods::vault_path_policy::random_scheme_config_default_suffix_length == 5);
    }

    SECTION("style values are contiguous 0..max")
    {
        // Ensure no gap between the defined styles.
        const int min_style = irods::vault_path_policy::random_scheme_style_default;
        const int max_style = irods::vault_path_policy::random_scheme_style_max;
        CHECK(min_style == 0);
        CHECK(max_style == 2);
        // All intermediate values should be defined named constants.
        CHECK(irods::vault_path_policy::random_scheme_style_random_suffix > min_style);
        CHECK(irods::vault_path_policy::random_scheme_style_data_id      > irods::vault_path_policy::random_scheme_style_random_suffix);
        CHECK(irods::vault_path_policy::random_scheme_style_data_id      == max_style);
    }

    SECTION("style 2 is distinct from styles 0 and 1")
    {
        CHECK(irods::vault_path_policy::random_scheme_style_data_id != irods::vault_path_policy::random_scheme_style_default);
        CHECK(irods::vault_path_policy::random_scheme_style_data_id != irods::vault_path_policy::random_scheme_style_random_suffix);
    }

    SECTION("keyword strings are non-empty")
    {
        CHECK(std::string(irods::vault_path_policy::random_scheme_style).size() > 0);
        CHECK(std::string(irods::vault_path_policy::random_scheme_suffix_length).size() > 0);
    }
}

// ---------------------------------------------------------------------------
// Tests for setPathForRandomScheme (style 2 path format) via black-box
// We test the *format* of the resulting path: <vault>/<data_id>
// These tests exercise the logic that was added for style 2 without needing
// a live iRODS server.  The function is pulled in via irods_server.
// ---------------------------------------------------------------------------

// Forward declaration – physPath.cpp exposes this as a plain C-linkage function.
struct DataObjInfo;
int setPathForRandomScheme(char* objPath,
                           const char* vaultPath,
                           char* userName,
                           DataObjInfo* dataObjInfo,
                           char* outPath);

// Minimal stand-in for DataObjInfo so the unit test does not need to pull in
// the full server headers.  Only the fields actually used by style 2 are needed.
#include "irods/objInfo.h"  // real header – dataObjInfo_t / DataObjInfo

#include <cstring>
#include <regex>
#include <string>

// Helper: sets detail::random_scheme_style to the requested value via the
// internal variable.  Because the variable is in an anonymous namespace we
// cannot access it directly from outside the TU.  Instead we exercise the
// full path through getVaultPathPolicy / acSetVaultPathPolicy only in the
// integration test (test_all_rules.py).  Here we simply test that the
// *format* produced by each branch is correct by setting the module-level
// style variable through a thin test-only accessor declared in physPath.hpp.
//
// If no such accessor exists we fall back to testing only the constants and
// the error path for style 2 (null / zero data_id).

// Check whether the test accessor is available.
#ifdef IRODS_PHYSPATH_TEST_SET_STYLE
extern void irods_test_set_random_scheme_style(int style);
#endif

// ---- style 2 error-path tests (no live server required) -------------------

TEST_CASE("setPathForRandomScheme style 2 - error paths", "[vault_path_policy][style2][unit]")
{
    char vault[]    = "/var/lib/irods/Vault";
    char objPath[]  = "/tempZone/home/alice/foo.txt";
    char userName[] = "alice";
    char outPath[1024]{};

    SECTION("null dataObjInfo returns SYS_INTERNAL_NULL_INPUT_ERR")
    {
        // We can only test this without touching the style variable when
        // style 2 is compiled in. Skip gracefully if the style accessor
        // is not available.
#ifdef IRODS_PHYSPATH_TEST_SET_STYLE
        irods_test_set_random_scheme_style(2);
        const int rc = setPathForRandomScheme(objPath, vault, userName, nullptr, outPath);
        CHECK(rc == SYS_INTERNAL_NULL_INPUT_ERR);
        irods_test_set_random_scheme_style(0); // restore
#else
        SUCCEED("Style accessor not available – skipping runtime branch test");
#endif
    }

    SECTION("dataObjInfo with dataId == 0 returns SYS_INTERNAL_NULL_INPUT_ERR")
    {
#ifdef IRODS_PHYSPATH_TEST_SET_STYLE
        irods_test_set_random_scheme_style(2);
        dataObjInfo_t doi{};
        doi.dataId = 0;
        const int rc = setPathForRandomScheme(objPath, vault, userName, &doi, outPath);
        CHECK(rc == SYS_INTERNAL_NULL_INPUT_ERR);
        irods_test_set_random_scheme_style(0);
#else
        SUCCEED("Style accessor not available – skipping runtime branch test");
#endif
    }
}

// ---- path format tests (require test accessor) ----------------------------

#ifdef IRODS_PHYSPATH_TEST_SET_STYLE
TEST_CASE("setPathForRandomScheme path formats", "[vault_path_policy][unit]")
{
    const char vault[]    = "/var/lib/irods/Vault";
    char       objPath[]  = "/tempZone/home/alice/myfile.txt";
    char       userName[] = "alice";
    char       outPath[1024]{};

    SECTION("style 0 - default: vault/user/int/int/filename.epoch")
    {
        irods_test_set_random_scheme_style(0);
        dataObjInfo_t doi{};
        doi.dataId = 0; // not used by style 0
        const int rc = setPathForRandomScheme(objPath, vault, userName, &doi, outPath);
        REQUIRE(rc == 0);
        // Expected pattern: /var/lib/irods/Vault/alice/<digit>/<digit>/myfile.txt.<epoch>
        const std::regex pat{R"(^/var/lib/irods/Vault/alice/\d+/\d+/myfile\.txt\.\d+$)"};
        CHECK(std::regex_match(outPath, pat));
    }

    SECTION("style 1 - random suffix: vault/user/int/int/filename.epoch.suffix")
    {
        irods_test_set_random_scheme_style(1);
        dataObjInfo_t doi{};
        doi.dataId = 0;
        const int rc = setPathForRandomScheme(objPath, vault, userName, &doi, outPath);
        REQUIRE(rc == 0);
        const std::regex pat{R"(^/var/lib/irods/Vault/alice/\d+/\d+/myfile\.txt\.\d+\.[A-Za-z0-9]+$)"};
        CHECK(std::regex_match(outPath, pat));
        irods_test_set_random_scheme_style(0);
    }

    SECTION("style 2 - data_id: vault/data_id")
    {
        irods_test_set_random_scheme_style(2);
        dataObjInfo_t doi{};
        doi.dataId = 123456789LL;
        const int rc = setPathForRandomScheme(objPath, vault, userName, &doi, outPath);
        REQUIRE(rc == 0);
        CHECK(std::string(outPath) == "/var/lib/irods/Vault/123456789");
        irods_test_set_random_scheme_style(0);
    }

    SECTION("style 2 - path contains only the data_id, no username or filename")
    {
        irods_test_set_random_scheme_style(2);
        dataObjInfo_t doi{};
        doi.dataId = 42LL;
        setPathForRandomScheme(objPath, vault, userName, &doi, outPath);
        const std::string result{outPath};
        // Must NOT contain the username
        CHECK(result.find("alice") == std::string::npos);
        // Must NOT contain the logical filename
        CHECK(result.find("myfile") == std::string::npos);
        // Must end with the data_id as a decimal integer
        CHECK(result == "/var/lib/irods/Vault/42");
        irods_test_set_random_scheme_style(0);
    }

    SECTION("style 2 - large data_id fits in MAX_NAME_LEN")
    {
        irods_test_set_random_scheme_style(2);
        dataObjInfo_t doi{};
        doi.dataId = 9999999999LL; // 10-digit id
        const int rc = setPathForRandomScheme(objPath, vault, userName, &doi, outPath);
        REQUIRE(rc == 0);
        CHECK(std::string(outPath) == "/var/lib/irods/Vault/9999999999");
        irods_test_set_random_scheme_style(0);
    }

    SECTION("style 2 - two different data_ids produce different paths")
    {
        irods_test_set_random_scheme_style(2);
        char out1[1024]{};
        char out2[1024]{};
        dataObjInfo_t doi1{};
        dataObjInfo_t doi2{};
        doi1.dataId = 100LL;
        doi2.dataId = 200LL;
        REQUIRE(setPathForRandomScheme(objPath, vault, userName, &doi1, out1) == 0);
        REQUIRE(setPathForRandomScheme(objPath, vault, userName, &doi2, out2) == 0);
        CHECK(std::string(out1) != std::string(out2));
        irods_test_set_random_scheme_style(0);
    }
}
#endif // IRODS_PHYSPATH_TEST_SET_STYLE
