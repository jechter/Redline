#pragma once
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>

namespace redline {
// Intrusive ownership lets parsed definitions (including all their nested
// arrays) be discarded together, without leaking on parse failure or remount.
struct BlockHeader;
struct AllocationGroup {
    BlockHeader* first=nullptr;
    size_t bytes=0;
    static constexpr size_t limit=64*1024*1024;
    AllocationGroup()=default;
    AllocationGroup(const AllocationGroup&)=delete;
    AllocationGroup& operator=(const AllocationGroup&)=delete;
    ~AllocationGroup();
};
inline thread_local AllocationGroup* allocationGroup=nullptr;
struct AllocationScope {
    AllocationGroup* previous;
    explicit AllocationScope(AllocationGroup* group):previous(allocationGroup){allocationGroup=group;}
    AllocationScope(const AllocationScope&)=delete;
    AllocationScope& operator=(const AllocationScope&)=delete;
    ~AllocationScope(){allocationGroup=previous;}
};
struct alignas(std::max_align_t) BlockHeader {
    size_t size, capacity;
    AllocationGroup* owner;
    BlockHeader *prev,*next;
};
inline void* allocate(size_t size, bool zero = false) {
    if (size > std::numeric_limits<size_t>::max() - sizeof(BlockHeader)) throw std::bad_alloc();
    if(allocationGroup&&size>AllocationGroup::limit-allocationGroup->bytes)throw std::runtime_error("Parsed definition allocation budget exceeded");
    auto* h = static_cast<BlockHeader*>(std::malloc(sizeof(BlockHeader) + size));
    if (!h) throw std::bad_alloc();
    h->size=h->capacity=size;h->owner=allocationGroup;h->prev=nullptr;
    h->next=h->owner?h->owner->first:nullptr;
    if(h->next)h->next->prev=h;
    if(h->owner){h->owner->first=h;h->owner->bytes+=size;}
    void* p=h+1;
    if (zero) std::memset(p,0,size);
    return p;
}
inline BlockHeader* header(void* p){return static_cast<BlockHeader*>(p)-1;}
inline size_t blockSize(void* p){return p?header(p)->size:0;}
inline void freeBlock(void* p){
    if(!p)return;
    auto* h=header(p);
    if(h->owner)h->owner->bytes-=h->capacity;
    if(h->prev)h->prev->next=h->next;else if(h->owner)h->owner->first=h->next;
    if(h->next)h->next->prev=h->prev;
    std::free(h);
}
inline AllocationGroup::~AllocationGroup(){while(first)freeBlock(first+1);}
// Do not substitute moving realloc for the old nonmoving SetPtrSize API.
inline void resizeInPlace(void* p,size_t size){
    if(!p||size>header(p)->capacity)throw std::runtime_error("in-place block growth unsupported");
    header(p)->size=size;
}
}
