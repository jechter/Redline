#pragma once
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>

namespace redline {
struct alignas(std::max_align_t) BlockHeader { size_t size, capacity; };
inline void* allocate(size_t size, bool zero = false) {
    if (size > std::numeric_limits<size_t>::max() - sizeof(BlockHeader)) throw std::bad_alloc();
    auto* h = static_cast<BlockHeader*>(std::malloc(sizeof(BlockHeader) + size));
    if (!h) throw std::bad_alloc();
    h->size = h->capacity = size;
    void* p = h + 1;
    if (zero) std::memset(p, 0, size);
    return p;
}
inline BlockHeader* header(void* p) { return static_cast<BlockHeader*>(p) - 1; }
inline size_t blockSize(void* p) { return p ? header(p)->size : 0; }
inline void freeBlock(void* p) { if (p) std::free(header(p)); }
// No active game call sites currently resize blocks. Never silently substitute
// moving realloc for SetPtrSize, whose callers expect the pointer to stay put.
inline void resizeInPlace(void* p, size_t size) {
    if (!p || size > header(p)->capacity) throw std::runtime_error("in-place block growth unsupported");
    header(p)->size = size;
}
}
