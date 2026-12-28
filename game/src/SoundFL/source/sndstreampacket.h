#pragma once

namespace Snd
{

struct StreamPacket
{

    StreamPacket()
        : mPos(0),
          mBuffer(0),
          mBufferUsed(0),
          mRefCount(0),
          mFlags(0),
          mCallback(0),
          mCallbackData(0)
    {
    }

    ~StreamPacket() {}

    void Lock() { ++mRefCount; }
    bool IsLocked() const { return mRefCount > 0; }

    void SetUsed(unsigned int uiUsed) { mBufferUsed = uiUsed; }
    unsigned int GetUsed() const { return mBufferUsed; }
    void SetPosition(unsigned int uiPosition) { mPos = uiPosition; }
    unsigned int GetPosition() const { return mPos; }
    void SetBuffer(void* pBuffer) { mBuffer = pBuffer; }
    void* GetBuffer() const { return mBuffer; }

    void Unlock()
    {
        if (mRefCount != 0)
        {
            --mRefCount;
        }

        if (0 == mRefCount)
        {
            if (mCallback != 0)
            {
                mCallback(this, mCallbackData);
            }

            mBufferUsed = 0;
            mFlags = 0;
        }
    }

    bool GetLast() const { return (mFlags & 1) != 0; }

    bool GetDiscontinuity() const { return ((mFlags >> 1) & 1) != 0; }

    void SetLast(bool bLast)
    {
        if (bLast)
        {
            mFlags |= 1;
        }
        else
        {
            mFlags &= 0xFFFE;
        }
    }

    void SetDiscontinuity(bool bDiscontinuity)
    {
        if (bDiscontinuity)
        {
            mFlags |= 2;
        }
        else
        {
            mFlags &= 0xFFFD;
        }
    }

    unsigned int mPos;
    void* mBuffer;
    unsigned int mBufferUsed;
    unsigned short mRefCount;
    unsigned short mFlags;
    void (__cdecl* mCallback)(StreamPacket* const,
                             void* const);
    void* mCallbackData;
};

}
