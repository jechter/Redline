#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>
extern "C" int redline_decode(const uint8_t*, size_t, uint8_t*, size_t);
int main() {
    uint8_t out[128] = {};
    const uint8_t copy[] = {1,0,0,0,'a','b','c'};
    assert(redline_decode(copy, sizeof(copy), out, 3) == 0);
    assert(std::memcmp(out, "abc", 3) == 0);
    assert(redline_decode(copy, sizeof(copy), out, 2) != 0);
    const uint8_t literal[] = {0,0,0,0,0,0,'a','b','c'};
    assert(redline_decode(literal, sizeof(literal), out, 3) == 0);
    assert(std::memcmp(out, "abc", 3) == 0);
    // Initial dictionary entry, match length 18.
    const uint8_t seed[] = {0,0,0,0,1,0,15,0};
    assert(redline_decode(seed, sizeof(seed), out, 18) == 0);
    assert(std::memcmp(out, "123456789012345678", 18) == 0);
    // Literal 'a' hashes to partition 3768 after three bytes; slot zero
    // is updated at cycle zero. Overlapping match must expand sequentially.
    unsigned hash = (((40543u * ((unsigned('a')<<8) ^ (unsigned('a')<<4) ^ 'a'))>>4)&511u)<<3;
    const uint8_t overlap[] = {0,0,0,0,8,0,'a','a','a',uint8_t((hash>>4)&0xf0),uint8_t(hash)};
    assert(redline_decode(overlap, sizeof(overlap), out, 6) == 0);
    assert(std::memcmp(out, "aaaaaa", 6) == 0);
    assert(redline_decode(seed, sizeof(seed), out, 17) != 0);
    assert(redline_decode(literal, sizeof(literal), out, 4) != 0);
    const uint8_t bad[] = {0,0,0,0,1,0,0};
    assert(redline_decode(bad, sizeof(bad), out, 18) != 0);
    for (size_t n=0; n<4; ++n) assert(redline_decode(copy,n,out,3)!=0);
    std::mt19937 rng(12345);
    for (unsigned i=0; i<50000; ++i) {
        std::vector<uint8_t> input(rng()%100);
        for (auto& b : input) b=uint8_t(rng());
        if (!input.empty()) input[0]=uint8_t(i%3);
        redline_decode(input.data(),input.size(),out,rng()%sizeof(out));
    }
}
