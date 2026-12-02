#include <cassert>
#include <cmath>
#include <limits>
#include <cstdint>
#include "vectors.h"
#include "gamemem.h"
int main() {
    void* p=MemoryAllocateZeroedBlock(128);assert(MemoryBlockSize(p)==128);
    assert(reinterpret_cast<uintptr_t>(p)%alignof(std::max_align_t)==0);
    for(int i=0;i<128;i++)assert(static_cast<unsigned char*>(p)[i]==0);
    MemoryResizeBlock(p,64);assert(MemoryBlockSize(p)==64);
    bool caught=false;try{MemoryResizeBlock(p,256);}catch(const std::runtime_error&){caught=true;}assert(caught);
    MemoryFreeBlock(p);MemoryFreeBlock(nullptr);
    {
        redline::AllocationGroup group;
        {redline::AllocationScope scope(&group);
            void* a=MemoryAllocateBlock(17);MemoryAllocateBlock(19);assert(group.bytes==36);
            MemoryFreeBlock(a);assert(group.bytes==19);
            bool budget=false;try{MemoryAllocateBlock(redline::AllocationGroup::limit);}catch(const std::runtime_error&){budget=true;}assert(budget);
        }
        assert(redline::allocationGroup==nullptr);
        // Remaining block is reclaimed automatically by group's destructor.
    }
    tMatrix3 identity,rotation,copy;MatrixIdentity(identity);MatrixCopy(identity,copy);assert(MatrixVerify(copy));
    tVector3 v=Vector(1,2,3);assert(VectorEqual(v*identity,v));
    EulerAnglesToMatrix(Vector(0,float(PI/2),0),rotation);
    assert(std::abs(~(v*rotation)-~v)<1e-5);
    assert(std::abs((Vector(1,0,0)%Vector(0,1,0)).z-1)<1e-5);
}
