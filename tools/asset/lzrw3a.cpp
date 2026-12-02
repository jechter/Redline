// Bounds-checked decoder for Ross Williams' public-domain LZRW3-A format.
// Algorithm reference: packer/LZRW3-A.C. No legacy pointer/integer ABI exposed.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

// Returns 0 only when exactly expected bytes were decoded. Output on error is
// partial and must be discarded. Caller supplies distinct input/output buffers.
extern "C" int redline_decode(const uint8_t* src, size_t size,
                              uint8_t* out, size_t expected) {
    if (!src || !out || size < 4 || expected > size_t(PTRDIFF_MAX)) return 1;
    if (src[0] == 1) {
        if (size - 4 != expected) return 2;
        std::memcpy(out, src + 4, expected);
        return 0;
    }
    if (src[0] != 0) return 3;
    constexpr size_t seed = std::numeric_limits<size_t>::max();
    constexpr char initial[] = "123456789012345678";
    std::array<size_t, 4096> table;
    table.fill(seed);
    size_t pos = 4, produced = 0;
    unsigned control = 1, literals = 0, cycle = 0;
    auto update = [&](unsigned base, size_t offset) {
        table[base + cycle] = offset;
        cycle = (cycle + 1) & 7;
    };
    auto hash = [&](size_t p) -> unsigned {
        const uint32_t v = (uint32_t(out[p]) << 8) ^
                           (uint32_t(out[p + 1]) << 4) ^ out[p + 2];
        return (((40543u * v) >> 4) & 511u) << 3;
    };
    while (pos < size) {
        if (control == 1) {
            if (size - pos < 2) return 4;
            control = 0x10000u | src[pos] | (unsigned(src[pos + 1]) << 8);
            pos += 2;
            if (pos == size) return 4;
        }
        if (control & 1) {
            if (size - pos < 2) return 4;
            unsigned a = src[pos++], b = src[pos++];
            unsigned index = ((a & 0xf0) << 4) | b;
            size_t length = (a & 15) + 3, start = produced;
            if (length > expected - produced) return 5;
            size_t from = table[index];
            if (from != seed && from >= produced) return 6;
            for (size_t j = 0; j < length; ++j) {
                // Byte-wise copy intentionally supports overlapping matches.
                out[produced++] = from == seed ? uint8_t(initial[j]) : out[from + j];
            }
            if (literals) {
                size_t p = start - literals;
                update(hash(p), p);
                if (literals == 2) { ++p; update(hash(p), p); }
                literals = 0;
            }
            update(index & ~7u, start);
        } else {
            if (produced == expected) return 5;
            out[produced++] = src[pos++];
            if (++literals == 3) {
                size_t p = produced - 3;
                update(hash(p), p);
                literals = 2;
            }
        }
        control >>= 1;
    }
    return produced == expected ? 0 : 7;
}
