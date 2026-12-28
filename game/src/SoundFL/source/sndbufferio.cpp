#include <string.h>

#include "sndbufferio.h"

namespace Snd
{

void* BufferIO::GetBuffer() const
{
    return mBuffer;
}

void* BufferIO::GetData() const
{

    return (void*)(mOffset + (char*)mBuffer);
}

unsigned int BufferIO::GetDataLeft() const
{
    return mSize - mOffset;
}

unsigned int BufferIO::GetOffset() const
{
    return mOffset;
}

void BufferIO::Reset()
{
    mOffset = 0;
}

void BufferIO::SetBuffer(void* const pBuffer, unsigned int uiSize)
{
    mBuffer = pBuffer;
    mOffset = 0;
    mSize = uiSize;
}

bool BufferIO::UpdateOffset(unsigned int uiAmount)
{
    mOffset += uiAmount;
    return mOffset == mSize;
}

unsigned int BufferIO::Write(const void* pSrc, unsigned int uiSize)
{

    unsigned int uiCount = uiSize;
    const unsigned int uiLeft = mSize - mOffset;
    if (uiCount > uiLeft)
    {
        uiCount = uiLeft;
    }

    memcpy((char*)mBuffer + mOffset, pSrc, uiCount);

    mOffset += uiCount;
    return uiCount;
}

}

namespace Snd
{

BufferIO::BufferIO()
    : mBuffer(NULL),
      mSize(0),
      mOffset(0)
{
}
}

namespace Snd
{

BufferIO::~BufferIO()
{
}
}
