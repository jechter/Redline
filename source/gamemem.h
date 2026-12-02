#ifndef __GAMEMEM
#define __GAMEMEM

#ifdef REDLINE_PORTABLE
#include "../platform/memory.h"
#define MemoryAllocateBlock(size) redline::allocate(size)
#define MemoryAllocateZeroedBlock(size) redline::allocate(size, true)
#define MemoryFreeBlock(ptr) redline::freeBlock(ptr)
#define MemoryBlockSize(ptr) redline::blockSize(ptr)
#define MemoryResizeBlock(ptr,size) redline::resizeInPlace(ptr,size)
#define MemoryMove(dest,source,n) std::memmove(dest,source,n)
#else

#define MemoryAllocateBlock(size) ((void*)NewPtr(size))
#define MemoryResizeBlock(ptr,size) (SetPtrSize((Ptr)(ptr),size))
#define MemoryFreeBlock(ptr) DisposePtr((Ptr)(ptr))

#define MemoryAllocateZeroedBlock(size) ((void*)NewPtrClear(size))	//allocated block of zeros
#define MemoryBlockSize(ptr) GetPtrSize((Ptr)(ptr))				//size of an allocated block

#define MemoryMove(dest,source,n) BlockMoveData(source,dest,n)

#endif // REDLINE_PORTABLE

#endif
