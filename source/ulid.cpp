/*
   This is free and unencumbered software released into the public domain.

   Anyone is free to copy, modify, publish, use, compile, sell, or
   distribute this software, either in source code form or as a compiled
   binary, for any purpose, commercial or non-commercial, and by any
   means.

   In jurisdictions that recognize copyright laws, the author or authors
   of this software dedicate any and all copyright interest in the
   software to the public domain. We make this dedication for the benefit
   of the public at large and to the detriment of our heirs and
   successors. We intend this dedication to be an overt act of
   relinquishment in perpetuity of all present and future rights to this
   software under copyright law.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
   EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
   MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
   IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
   OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
   ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
   OTHER DEALINGS IN THE SOFTWARE.

   For more information, please refer to <http://unlicense.org/>
*/

#include "ulid.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <new>
#include <optional>
#include <string>
#include <string_view>

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

// Apple clang ignores __restrict. It honors __restrict__.
// MSVC only knows __restrict.
#ifdef _MSC_VER
#    define ULID_RESTRICT __restrict
#else
#    define ULID_RESTRICT __restrict__
#endif

namespace {

// splitmix64. Spreads close inputs far apart.
u64 mix(u64 value)
{
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}

// Each thread gets its own seed. The counter keeps seeds apart when threads start together.
u64 rng_seed()
{
    static std::atomic<u64> counter{0};
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    const u64 seed = mix(static_cast<u64>(now) ^ mix(counter.fetch_add(1, std::memory_order_relaxed)));
    // xorshift dies on zero.
    return seed != 0 ? seed : 1;
}

// How far apart to keep data written by different threads. The compiler picks this for the target.
#ifdef __cpp_lib_hardware_interference_size
// GCC warns that the value varies with tuning flags. That only matters in a public ABI; this is private.
#    if defined(__GNUC__) && !defined(__clang__)
#        pragma GCC diagnostic push
#        pragma GCC diagnostic ignored "-Winterference-size"
#    endif
constexpr std::size_t CACHE_LINE_SIZE = std::hardware_destructive_interference_size;
#    if defined(__GNUC__) && !defined(__clang__)
#        pragma GCC diagnostic pop
#    endif
#else
// Older standard libraries lack it. 128 covers Apple silicon and x86 adjacent-line prefetch.
constexpr std::size_t CACHE_LINE_SIZE = 128;
#endif

// Fills whole cache lines. macOS packs small thread-locals from different threads next to
// each other, and the resulting false sharing kills scaling.
struct alignas(CACHE_LINE_SIZE) rng_state {
    u64 value;
};

// xorshift64*. One state per thread. No sharing, no contention.
u64 rng()
{
    thread_local rng_state slot{rng_seed()};
    u64& state = slot.value;
    state ^= state >> 12;
    state ^= state << 25;
    state ^= state >> 27;
    return state * 0x2545F4914F6CDD1DULL;
}

#ifdef CLOCK_REALTIME_COARSE
clockid_t pick_clock()
{
    // Linux. The coarse clock is much cheaper than the precise one, but it only advances on the
    // kernel tick (CONFIG_HZ). Timestamps would lag by up to 4 ms at 250 Hz, or 10 ms at 100 Hz,
    // so use it only if the kernel ticks at 1000 Hz or faster.
    timespec tick;
    const bool fine_enough = clock_getres(CLOCK_REALTIME_COARSE, &tick) == 0 && tick.tv_sec == 0 &&
                             tick.tv_nsec <= 1000000;
    return fine_enough ? CLOCK_REALTIME_COARSE : CLOCK_REALTIME;
}
#endif

// Milliseconds since the Unix epoch.
u64 timestamp_ms()
{
#ifdef CLOCK_REALTIME_COARSE
    static const clockid_t clock_id = pick_clock();
    timespec now;
    if (clock_gettime(clock_id, &now) == 0) {
        return static_cast<u64>(now.tv_sec) * 1000 + static_cast<u64>(now.tv_nsec) / 1000000;
    }
#endif
    using namespace std::chrono;
    return static_cast<u64>(duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
}

void ulid_create(u8* ulid_buffer)
{
    const u64 timestamp = timestamp_ms();

    ulid_buffer[0] = timestamp >> 40;
    ulid_buffer[1] = timestamp >> 32;
    ulid_buffer[2] = timestamp >> 24;
    ulid_buffer[3] = timestamp >> 16;
    ulid_buffer[4] = timestamp >> 8;
    ulid_buffer[5] = timestamp >> 0;

    u32 num = rng();
    ulid_buffer[6] = num >> 24;
    ulid_buffer[7] = num >> 16;
    ulid_buffer[8] = num >> 8;
    ulid_buffer[9] = num;
    num = rng();
    ulid_buffer[10] = num >> 24;
    ulid_buffer[11] = num >> 16;
    ulid_buffer[12] = num >> 8;
    ulid_buffer[13] = num >> 0;
    num = rng();
    ulid_buffer[14] = num >> 8;
    ulid_buffer[15] = num;
}

void ulid_create(u8* ULID_RESTRICT ulid_buffer, const u8 (&entropy)[10])
{
    const u64 timestamp = timestamp_ms();

    ulid_buffer[0] = timestamp >> 40;
    ulid_buffer[1] = timestamp >> 32;
    ulid_buffer[2] = timestamp >> 24;
    ulid_buffer[3] = timestamp >> 16;
    ulid_buffer[4] = timestamp >> 8;
    ulid_buffer[5] = timestamp >> 0;

    ulid_buffer[6] = entropy[0];
    ulid_buffer[7] = entropy[1];
    ulid_buffer[8] = entropy[2];
    ulid_buffer[9] = entropy[3];
    ulid_buffer[10] = entropy[4];
    ulid_buffer[11] = entropy[5];
    ulid_buffer[12] = entropy[6];
    ulid_buffer[13] = entropy[7];
    ulid_buffer[14] = entropy[8];
    ulid_buffer[15] = entropy[9];
}

void ulid_encode(const u8* ULID_RESTRICT ulid_data, u8* output)
{
    constexpr char lookup[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

    output[0] = lookup[ulid_data[0] >> 5 & 7]; // bits[7,6,5]
    output[1] = lookup[ulid_data[0] & 31];     // bits[4,3,2,1,0]
    output += 2;
    ulid_data += 1;

    int repeat = 3;
    while (repeat--) {
        output[0] = lookup[ulid_data[0] >> 3 & 31];                       // bits[7,6,5,4,3]
        output[1] = lookup[(ulid_data[0] & 7) << 2 | ulid_data[1] >> 6];  // bits[2,1,0] | [7, 6]
        output[2] = lookup[ulid_data[1] >> 1 & 31];                       // bits[5,4,3,2,1]
        output[3] = lookup[(ulid_data[1] & 1) << 4 | ulid_data[2] >> 4];  // bits[0] | [7,6,5,4]
        output[4] = lookup[(ulid_data[2] & 15) << 1 | ulid_data[3] >> 7]; // bits[3,2,1,0] | [7]
        output[5] = lookup[ulid_data[3] >> 2 & 31];                       // bits[6,5,4,3,2]
        output[6] = lookup[(ulid_data[3] & 3) << 3 | ulid_data[4] >> 5];  // bits[1,0] | [7,6,5]
        output[7] = lookup[ulid_data[4] & 31];                            // bits[4,3,2,1,0]
        output += 8;
        ulid_data += 5;
    }
}

constexpr u8 INVALID_CHAR = 0xFF;

// Crockford's base32, either case. I, L, O and U are invalid.
// One entry per byte, so any char indexes safely.
constexpr std::array<u8, 256> make_decode_table()
{
    constexpr char alphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    std::array<u8, 256> table{};
    for (auto& entry : table) {
        entry = INVALID_CHAR;
    }
    for (u8 value = 0; value < 32; ++value) {
        const auto upper = static_cast<u8>(alphabet[value]);
        table[upper] = value;
        if (upper >= 'A') {
            table[upper | 0x20] = value; // lowercase
        }
    }
    return table;
}

constexpr std::array<u8, 256> DECODE_TABLE = make_decode_table();

// Validate and decode in one pass. False on any bad char; output is then garbage.
bool ulid_decode(std::string_view ulid_data, u8* output)
{
    u8 decoded[26];
    u8 seen = 0;
    for (int i = 0; i < 26; ++i) {
        decoded[i] = DECODE_TABLE[static_cast<u8>(ulid_data[i])];
        seen |= decoded[i];
    }
    // Valid values fit in 5 bits. INVALID_CHAR sets the top 3.
    if (seen & 0xE0) {
        return false;
    }
    // 26 chars hold 130 bits. The spec requires rejecting anything that overflows 128.
    if (decoded[0] > 7) {
        return false;
    }

    output[0] = decoded[0] << 5 | decoded[1];
    const u8* group = decoded + 2;
    output += 1;

    for (int i = 0; i < 3; ++i) {
        output[0] = (group[0] << 3) | (group[1] >> 2);
        output[1] = (group[1] << 6) | (group[2] << 1) | (group[3] >> 4);
        output[2] = (group[3] << 4) | (group[4] >> 1);
        output[3] = (group[4] << 7) | (group[5] << 2) | (group[6] >> 3);
        output[4] = (group[6] << 5) | group[7];
        output += 5;
        group += 8;
    }
    return true;
}

} // namespace

namespace ulid {

std::string ulid_t::str() const
{
    u8 output[26];
    ulid_encode(bits, output);
    return {reinterpret_cast<const char*>(output), 26};
}

void ulid_t::str(char (&output)[27]) const
{
    ulid_encode(bits, reinterpret_cast<u8*>(output));
    output[26] = '\0';
}

ulid_t generate()
{
    ulid_t out;
    ulid_create(out.bits);
    return out;
}

ulid_t generate(const u8 (&entropy)[10])
{
    ulid_t out;
    ulid_create(out.bits, entropy);
    return out;
}

void generate(char (&output)[27])
{
    ulid_t out;
    ulid_create(out.bits);
    out.str(output);
}

std::optional<ulid_t> from_str(std::string_view ulid_string)
{
    if (ulid_string.size() != 26) {
        return std::nullopt;
    }

    ulid_t out;
    if (!ulid_decode(ulid_string, out.bits)) {
        return std::nullopt;
    }
    return out;
}
} // namespace ulid
