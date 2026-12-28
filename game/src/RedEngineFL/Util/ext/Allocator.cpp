#include "Allocator.h"

namespace util
{
namespace
{

StackAllocator gStackAllocator_(true, true, 32);

StaticMemoryBlock<1024> gStackBlock_;

StackAllocator gStaticAllocator_(true, false, 32);

StaticMemoryBlock<4096> gStaticBlock_;
}

char* gLastError;

void SetLastError(char* pError)
{
    gLastError = pError;
}

void StackAllocator::Allocate(Buffer& rBuf)
{
    unsigned int uSize = rBuf.size_;
    char* pPos = pos_;
    if (uSize > (unsigned int)(pool_.data_ + pool_.size_ - pPos))
    {
        if (alloc_)
        {
            alloc_->Allocate(rBuf);
        }
        return;
    }

    rBuf.data_ = pPos;
    pos_ += uSize;
    sizes_[bpos_] = rBuf.size_;
    bpos_ = (bpos_ + 1) % 8;
}

void StackAllocator::Deallocate(Buffer& rBuf)
{
    if (!dealloc_)
    {
        return;
    }

    if (alloc_ && ((char*)rBuf.data_ < pool_.data_
                   || (char*)rBuf.data_ >= pool_.data_ + pool_.size_))
    {
        alloc_->Deallocate(rBuf);
        return;
    }

    bpos_ = (bpos_ - 1) % 8;
    pos_ -= rBuf.size_;
    rBuf.data_ = 0;
}

template void StaticMemoryBlock<4096>::Allocate(Buffer&);

template void StaticMemoryBlock<4096>::Deallocate(Buffer&);

template void StaticMemoryBlock<1024>::Allocate(Buffer&);

template void StaticMemoryBlock<1024>::Deallocate(Buffer&);

void* Allocate_(unsigned int uiSize, IAllocator& rAlloc)
{
    Buffer buf(0, uiSize);
    rAlloc.Allocate(buf);
    return buf.data_;
}

HashMultiAllocator* HashMultiAllocator::sDefault;

void HashMultiAllocator::ClearDefault()
{
    delete sDefault;
    sDefault = 0;
}

IAllocator& DefaultStackAllocator::GetInstance()
{
    static bool first_ = true;
    if (first_)
    {
        Buffer buf(0, 1024);
        gStackBlock_.Allocate(buf);
        gStackAllocator_.Set(buf);
        first_ = false;
    }
    return gStackAllocator_;
}

IAllocator& DefaultStaticAllocator::GetInstance()
{

    static bool first_ = true;
    if (first_)
    {
        Buffer buf(0, 4096);
        gStaticBlock_.Allocate(buf);
        gStaticAllocator_.Set(buf);
        first_ = false;
    }
    return gStaticAllocator_;
}

void ResetMemory_()
{
    HashMultiAllocator::ClearDefault();
}

}

namespace util
{

void Deallocate_(void* p, unsigned int uiSize, util::IAllocator& rAlloc)
{
    if (p)
    {
        util::Buffer buf(p, uiSize);
        rAlloc.Deallocate(buf);
    }
}

}
