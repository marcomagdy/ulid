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

#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace ulid {
using u8 = unsigned char;
struct ulid_t {
    u8 bits[16];

    /**
     * Serialize the ULID bits into a string.
     */
    std::string str() const;

    /**
     * Serialize the ULID bits into the provided buffer (26 characters) and null terminate it.
     * Does not allocate.
     */
    void str(char (&output)[27]) const;
};

/**
 * Generate a new ULID.
 */
ulid_t generate();

/**
 * Generate a new ULID using the given entropy source.
 */
ulid_t generate(const u8 (&entropy)[10]);

/**
 * Generate a new ULID string (26 characters) in the provided buffer and null terminate it.
 */
void generate(char (&output)[27]);

/**
 * Decode a ULID string into its binary format.
 */
std::optional<ulid_t> from_str(std::string_view ulid_str);

} // namespace ulid
