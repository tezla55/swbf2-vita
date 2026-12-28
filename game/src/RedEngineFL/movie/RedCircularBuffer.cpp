#include "RedCircularBuffer.h"
#include <string.h>

RedCircularBuffer::RedCircularBuffer()
{
    mBuffer = 0;
    mPos = 0;
    mUsed = 0;
    mSize = 0;
}

void* RedCircularBuffer::GetBuffer() const
{
    return mBuffer;
}

unsigned int RedCircularBuffer::GetUsed() const
{
    return mUsed;
}

void RedCircularBuffer::UpdateReadPos(unsigned int uiSize)
{
    mUsed -= uiSize;
    mPos += uiSize;
    if (mPos >= mSize)
    {
        mPos -= mSize;
    }
}

unsigned int RedCircularBuffer::ReadData(void* pDest, unsigned int uiSize, bool bUpdate)
{
    unsigned int total = 0;
    unsigned int used = GetUsed();
    if (uiSize > used)
    {
        uiSize = used;
    }
    unsigned int pos = mPos;
    unsigned int first = mSize - pos;
    if (first > uiSize)
    {
        first = uiSize;
    }
    if (first)
    {
        memcpy(pDest, mBuffer + pos, first);
        if (bUpdate)
        {
            UpdateReadPos(first);
        }
        pos += first;
        if (pos == mSize)
        {
            pos = 0;
        }
        uiSize -= first;
        total = first;
    }
    unsigned int second = mSize - pos;
    if (second > uiSize)
    {
        second = uiSize;
    }
    if (second)
    {
        memcpy((unsigned char*)pDest + first, mBuffer + pos, second);
        if (bUpdate)
        {
            UpdateReadPos(second);
        }
    }
    return total + second;
}

RedCircularBuffer::~RedCircularBuffer()
{
}

void RedCircularBuffer::Flush()
{
    mPos = 0;
    mUsed = 0;
}

void RedCircularBuffer::SetBuffer(void* pBuffer, unsigned int uiSize)
{
    mBuffer = (unsigned char*)pBuffer;
    mSize = uiSize;
    mUsed = 0;
    mPos = 0;
}

RedCircularBuffer& RedCircularBuffer::operator=(const RedCircularBuffer& other)
{
    mBuffer = other.mBuffer;
    mPos = other.mPos;
    mUsed = other.mUsed;
    mSize = other.mSize;
    return *this;
}

unsigned int RedCircularBuffer::GetFree() const
{
    return mSize - mUsed;
}

unsigned int RedCircularBuffer::GetFreeAligned(unsigned int uiAlign) const
{
    unsigned int uiRead = uiAlign * (mPos / uiAlign);
    unsigned int uiWrite = uiAlign * ((uiAlign + GetWriteOffset() - 1) / uiAlign);
    unsigned int uiDistance = uiWrite >= uiRead ? uiWrite - uiRead : uiWrite + (mSize - uiRead);
    if (mSize > uiDistance)
    {
        return mSize - uiDistance;
    }
    return 0;
}

unsigned int RedCircularBuffer::GetFreeBlock() const
{
    unsigned int uiWrite = GetWriteOffset();
    if (!GetFree())
    {
        return 0;
    }
    return (mPos <= uiWrite ? mSize : mPos) - uiWrite;
}

unsigned int RedCircularBuffer::GetWriteOffset() const
{
    unsigned int uiWrite = mPos + mUsed;
    if (uiWrite >= mSize)
    {
        uiWrite -= mSize;
    }
    return uiWrite;
}

void* RedCircularBuffer::GetWritePos() const
{
    return mBuffer + GetWriteOffset();
}

void RedCircularBuffer::UpdateWritePos(unsigned int uiSize)
{
    mUsed += uiSize;
}
