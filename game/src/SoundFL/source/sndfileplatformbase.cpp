#include "sndfileplatformbase.h"
#include "sndglobals.h"

#include <string.h>

namespace Snd
{

FilePlatformBase::FilePlatformBase()
    : mAccess(0),
      mFlags(0),
      mBufferAlloc(0),
      mBuffer(),
      mSectorSize(0),
      mPos(0)
{
}

FilePlatformBase::~FilePlatformBase()
{
}

FilePlatformBase& FilePlatformBase::operator=(FilePlatformBase& rOther)
{
    memcpy(this, &rOther, sizeof(FilePlatformBase));
    rOther.mBufferAlloc = 0;
    rOther.mBuffer.Init(0, 0);
    rOther.Close();
    return *this;
}

unsigned int FilePlatformBase::BufferedReadWrite(void* pBuffer, unsigned int uiSize, bool bRead)
{
    unsigned int uiDone = 0;

    while (uiDone < uiSize)
    {
        unsigned int uiLeft = uiSize - uiDone;
        unsigned int uiSectors = uiLeft & ~(mSectorSize - 1);

        if ((uiSectors && !((unsigned int)pBuffer & (mAlignment - 1)) && !(GetPos() & (mSectorSize - 1)))
            || (mAccess & 8))
        {

            unsigned int uiDirect = (mAccess & 8) ? uiLeft : uiSectors;
            if (bRead)
            {
                uiDirect = SeekRead(pBuffer, uiDirect);
            }
            else
            {
                uiDirect = SeekWrite(pBuffer, uiDirect);
            }

            Seek(RealGetPos() + uiDirect, true);
            uiDone += uiDirect;
            pBuffer = (char*)pBuffer + uiDirect;
            if (uiDirect != uiSectors)
            {
                break;
            }
        }
        else if (bRead)
        {
            if (mFlags & 4)
            {
                unsigned int uiPos = GetPos();
                Flush();
                Seek(uiPos, false);
            }

            if (mBuffer.IsEmpty())
            {
                mBuffer.UpdateWritePos(SeekRead(mBuffer.GetWritePos(), mBuffer.GetSize()));
                if (mBuffer.GetUsed() < uiLeft && uiLeft < mBuffer.GetSize())
                {
                    break;
                }
            }

            unsigned int uiRead = mBuffer.Read(pBuffer, uiLeft);
            if (!uiRead)
            {
                return 0;
            }

            if (mBuffer.IsEmpty())
            {
                Seek(mPos + mBuffer.GetSize(), true);
            }

            uiDone += uiRead;
            pBuffer = (char*)pBuffer + uiRead;
        }
        else
        {
            if (mBuffer.IsFull())
            {
                Flush();
            }

            if (mBuffer.IsEmpty() && (mPos < GetSize() || uiLeft < mBuffer.GetSize()))
            {
                CommitSeek(false);
                RealRead(mBuffer.GetWritePos(), mBuffer.GetSize());
                mBuffer.UpdateWritePos(mBuffer.GetReadOffset());
            }

            unsigned int uiWritten = mBuffer.Write(pBuffer, uiLeft);
            mFlags |= 4;

            uiDone += uiWritten;
            pBuffer = (char*)pBuffer + uiWritten;
        }
    }

    return uiDone;
}

void FilePlatformBase::Close()
{
    Flush();
    mFlags &= ~1;
    mAccess = 0;
    if (mBufferAlloc)
    {
        Free(mBufferAlloc);
        mBufferAlloc = 0;
        mBuffer.Init(0, 0);
    }
    mSectorSize = 0;
    mPos = 0;
}

void FilePlatformBase::Flush()
{
    if (mFlags & 4)
    {

        if (mPos == GetSize())
        {
            unsigned int uiPad = mBuffer.GetWriteLeft();
            if (uiPad)
            {
                memset(mBuffer.GetWritePos(), 0, uiPad);
                mBuffer.UpdateWritePos(uiPad);
            }
        }

        const unsigned int uiSize = mBuffer.GetSize();
        void* const pBuffer = mBuffer.GetBuffer();
        CommitSeek(true);
        RealWrite(pBuffer, uiSize);

        mFlags &= ~4;
        Seek(mPos + mBuffer.GetUsed(), false);
    }

    unsigned int uiPos = GetPos();
    mBuffer.Flush();
    Seek(uiPos, false);
}

unsigned int FilePlatformBase::GetPos() const
{
    return mPos + ((mFlags & 4) ? mBuffer.GetUsed() : mBuffer.GetReadOffset());
}

bool FilePlatformBase::IsDataBuffered(unsigned int uiPos, unsigned int uiSize)
{
    return !mBuffer.IsEmpty() && uiPos >= mPos && uiPos + uiSize <= mPos + mBuffer.GetUsed();
}

bool FilePlatformBase::IsOpen() const
{
    return (mFlags & 1) != 0;
}

bool FilePlatformBase::Open(char const* pcFileName, unsigned int uiAccessFlags, unsigned int uiBufferSize,
                            unsigned int uiSectorSize, unsigned int uiAlignment)
{
    if (uiBufferSize)
    {
        mBufferAlloc = Alloc(uiBufferSize + uiAlignment);
        if (!mBufferAlloc)
        {
            return false;
        }
        mBuffer.Init((void*)(((unsigned int)mBufferAlloc + uiAlignment - 1) / uiAlignment * uiAlignment),
                     uiBufferSize);
    }

    mPos = 0;

    if (!uiBufferSize && (uiAccessFlags & 8))
    {
        mAlignment = 1;
        mSectorSize = 1;
    }
    else
    {
        mAlignment = uiAlignment;
        mSectorSize = uiSectorSize;
    }

    if (mBuffer.GetSize() && mSectorSize < mBuffer.GetSize())
    {
        mSectorSize = mBuffer.GetSize();
    }

    mAccess |= uiAccessFlags;
    mFlags |= 1;
    return true;
}

unsigned int FilePlatformBase::Read(void* pBuffer, unsigned int uiSize)
{
    if (!pBuffer)
    {
        return 0;
    }
    return BufferedReadWrite(pBuffer, uiSize, true);
}

void FilePlatformBase::Seek(unsigned int uiPos)
{
    Seek(uiPos, true);
}

unsigned int FilePlatformBase::Write(void* pBuffer, unsigned int uiSize)
{
    if (!pBuffer)
    {
        return 0;
    }
    return BufferedReadWrite(pBuffer, uiSize, false);
}

}
