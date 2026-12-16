#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "ulid.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

TEST_CASE("ulid::generate() generates a valid ULID")
{
    const auto ulid = ulid::generate();
    REQUIRE(ulid.str().size() == 26);
}

TEST_CASE("Invalid ULID does not parse")
{
    const std::string invalid_ulid = "01B3EAF48P97LF8X1ANX1BMA6X"; // contains invalid character 'L'
    REQUIRE(ulid::from_str(invalid_ulid) == std::nullopt);
}

TEST_CASE("ULID with lowercase characters parses successfully")
{
    const std::string lowercase_ulid = "01b3eaf48p97mf8x1anx1bma6x";
    REQUIRE(ulid::from_str(lowercase_ulid) != std::nullopt);
}

TEST_CASE("ULID with mixed-case characters parses successfully")
{
    const std::string lowercase_ulid = "01b3eaF48P97MF8X1anx1bma6x";
    REQUIRE(ulid::from_str(lowercase_ulid) != std::nullopt);
}

TEST_CASE("ULID with invalid length does not parse")
{
    const std::string invalid_ulid = "01b3eaf48p97mf";
    REQUIRE(ulid::from_str(invalid_ulid) == std::nullopt);
}

TEST_CASE("ULID with extra characters does not parse")
{
    const std::string invalid_ulid = "01B3EAF48P97KF8X1ANX1BMA6XN0PE";
    REQUIRE(ulid::from_str(invalid_ulid) == std::nullopt);
}

TEST_CASE("ulid_t::str() into a buffer matches the std::string overload")
{
    for (int i = 0; i < 100; ++i) {
        const auto ulid = ulid::generate();
        char buffer[27];
        std::fill(std::begin(buffer), std::end(buffer), 'x');
        ulid.str(buffer);
        REQUIRE(buffer[26] == '\0');
        REQUIRE(std::string(buffer) == ulid.str());
    }
}

TEST_CASE("Largest valid ULID parses successfully")
{
    const std::string max_ulid = "7ZZZZZZZZZZZZZZZZZZZZZZZZZ";
    const auto ulid = ulid::from_str(max_ulid);
    REQUIRE((ulid.has_value() && ulid->str() == max_ulid));
}

TEST_CASE("ULID that overflows 128 bits does not parse")
{
    REQUIRE(ulid::from_str("80000000000000000000000000") == std::nullopt);
    REQUIRE(ulid::from_str("8ZZZZZZZZZZZZZZZZZZZZZZZZZ") == std::nullopt);
    REQUIRE(ulid::from_str("ZZZZZZZZZZZZZZZZZZZZZZZZZZ") == std::nullopt);
    REQUIRE(ulid::from_str("zzzzzzzzzzzzzzzzzzzzzzzzzz") == std::nullopt);
}

// ULID round-trip test (encode -> decode -> encode)
TEST_CASE("ULID round-trip")
{
    const std::string ulid_str = ulid::generate().str();
    const auto ulid = ulid::from_str(ulid_str);
    REQUIRE((ulid.has_value() && ulid->str() == ulid_str));
}

TEST_CASE("ULID generate into a pre-allocated buffer is null-terminated")
{
    char output[27];
    ulid::generate(output);
    REQUIRE(output[26] == '\0');
    REQUIRE(ulid::from_str(output) != std::nullopt);
}

TEST_CASE("ULID decodes to correct byte values")
{
    const std::string ulid_str = "01GFBZE3YBBJX1DVTM13EXZ2X6";
    const auto ulid = ulid::from_str(ulid_str);
    // Equivalent UUID of this ULID is 0183D7F7-0FCB-5CBA-16EF-5408DDDF8BA6
    const ulid::u8 expected[] = {
        0x01, 0x83, 0xD7, 0xF7, 0x0F, 0xCB, 0x5C, 0xBA, 0x16, 0xEF, 0x54, 0x08, 0xDD, 0xDF, 0x8B, 0xA6};
    REQUIRE((ulid.has_value() && std::equal(std::begin(expected), std::end(expected), ulid->bits)));
}

TEST_CASE("ULID generate using entropy from another source")
{
    // Generate 10 random bytes from std::random_device
    std::random_device random_device;
    ulid::u8 entropy[10];
    std::generate_n(entropy, 10, std::ref(random_device));

    const auto ulid_string = ulid::generate(entropy).str();
    // parse the generated ULID back into a ulid::ulid_t
    const std::optional<ulid::ulid_t> ulid = ulid::from_str(ulid_string);
    REQUIRE(ulid.has_value());
    if (!ulid) {
        return;
    }
    const auto* bits = ulid->bits + 6; // skip the first 6 bytes (timestamp)

    // check that the last 10 bytes of the ULID match the entropy we provided
    REQUIRE(std::equal(bits, bits + 10, entropy));
}

TEST_CASE("ULID random number generation is thread-safe")
{
    std::vector<std::string> thread_one_ulids;
    std::thread thread_one([&]() {
        for (int i = 0; i < 1000; i++) {
            thread_one_ulids.emplace_back(ulid::generate().str());
        }
    });

    std::vector<std::string> thread_two_ulids;
    std::thread thread_two([&]() {
        for (int i = 0; i < 1000; i++) {
            thread_two_ulids.emplace_back(ulid::generate().str());
        }
    });

    thread_one.join();
    thread_two.join();

    std::vector<std::string> all_ulids;
    all_ulids.insert(all_ulids.end(), thread_one_ulids.begin(), thread_one_ulids.end());
    all_ulids.insert(all_ulids.end(), thread_two_ulids.begin(), thread_two_ulids.end());

    std::sort(all_ulids.begin(), all_ulids.end());
    REQUIRE(std::adjacent_find(all_ulids.begin(), all_ulids.end()) == all_ulids.end());
}

TEST_CASE("Threads started together generate distinct ULIDs")
{
    constexpr int thread_count = 16;
    constexpr int per_thread = 100;
    std::vector<std::vector<std::string>> results(thread_count);
    std::vector<std::thread> threads;
    threads.reserve(thread_count);
    for (auto& result : results) {
        threads.emplace_back([&result]() {
            for (int i = 0; i < per_thread; i++) {
                result.emplace_back(ulid::generate().str());
            }
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }

    std::vector<std::string> all_ulids;
    for (const auto& result : results) {
        all_ulids.insert(all_ulids.end(), result.begin(), result.end());
    }
    std::sort(all_ulids.begin(), all_ulids.end());
    REQUIRE(std::adjacent_find(all_ulids.begin(), all_ulids.end()) == all_ulids.end());
}

TEST_CASE("Characters outside the base32 alphabet do not parse")
{
    // Neighbours of the valid ranges, the old table's out-of-bounds range, and high bytes.
    const std::vector<char> bad_chars = {' ',    '/',    ':', '@', '[', '`', '{', '~', '\0', '\x7f',
                                         '\x80', '\xff', 'I', 'L', 'O', 'U', 'i', 'l', 'o',  'u'};
    const std::string valid = "01GFBZE3YBBJX1DVTM13EXZ2X6";
    REQUIRE(ulid::from_str(valid) != std::nullopt);
    for (const char bad : bad_chars) {
        for (const std::size_t pos : {std::size_t{0}, std::size_t{13}, std::size_t{25}}) {
            std::string candidate = valid;
            candidate[pos] = bad;
            CHECK(ulid::from_str(candidate) == std::nullopt);
        }
    }
}

TEST_CASE("Every base32 character decodes to its value, in either case")
{
    const std::string_view alphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    // The last char holds the low 5 bits of the final byte.
    char candidate[] = "0000000000000000000000000_";
    for (std::size_t value = 0; value < alphabet.size(); ++value) {
        const char upper = alphabet[value];
        const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(upper)));
        for (const char letter : {upper, lower}) {
            candidate[25] = letter;
            const auto parsed = ulid::from_str(candidate);
            CHECK((parsed.has_value() && parsed->bits[15] == value));
        }
    }
}
