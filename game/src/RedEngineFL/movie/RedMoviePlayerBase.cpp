#include "RedMoviePlayerBase.h"

#include <stdio.h>
#include <windows.h>

#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include <new>

PblList<RedMoviePlayerBase> RedMoviePlayerBase::sMovieList;

PblList<RedMoviePlayerBase::Info> RedMoviePlayerBase::Info::sInfoList;

RedMoviePlayerBase::RedMoviePlayerBase(unsigned int uiMediaSectorSize)
    : mTextures(0), mNumTextures(0), mNotifyCallback(0), mNotifyCallbackData(0),
      mBufferingCallback(0), mBufferingCallbackData(0), mInfo(0), mCurrentSegment(0),
      mCurrentPlayState(playState_stopped), mDesiredPlayState(playState_stopped),
      mInvalidStartData(0), mReadBuffer(0), mFileReadSize(0), mFileScheduledReadSize(0),
      mMediaSectorSize(uiMediaSectorSize), mNumReallocTextures(0), mFlags(0)
{
    sMovieList.AddLast(this, this);
}

RedMoviePlayerBase::SegmentSequence::SegmentSequence()
{
    mSegment = 0;
    mFlags = 0;
}

RedMoviePlayerBase::TextureQueue::TextureQueue()
{
    mHead = 0;
    mUsed = 0;
}

RedMoviePlayerBase::TextureStack::TextureStack()
{
    mHeight = 0;
}

void RedMoviePlayerBase::SetNotifyCallback(NotifyCallback pfnCallback, void* pData)
{
    mNotifyCallback = pfnCallback;
    mNotifyCallbackData = pData;
}

void RedMoviePlayerBase::TextureQueue::Add(RedTexture** const ppTextures,
                                           RedTexture* const pTexture,
                                           unsigned int uiSize)
{
    ppTextures[mHead] = pTexture;
    ++mHead;
    ++mUsed;
    if (mHead == uiSize)
    {
        mHead = 0;
    }
}

void RedMoviePlayerBase::Info::AddRef()
{
    ++mRefCount;
}

void* RedMoviePlayerBase::BufferGetBuffer() const
{
    return mBuffer.GetBuffer();
}

unsigned int RedMoviePlayerBase::BufferGetUsed() const
{
    return mBuffer.GetUsed();
}

unsigned int RedMoviePlayerBase::BufferReadData(void* pDest, unsigned int uiSize, bool bUpdate)
{
    unsigned int uiRead = mBuffer.ReadData(pDest, uiSize, bUpdate);
    if (mReadBuffer == &mBufferStart && bUpdate)
    {
        mBufferStart.UpdateReadPos(uiRead);
        mInvalidStartData -= uiRead;
    }
    return uiRead;
}

void RedMoviePlayerBase::Close()
{
    ResetStart();
    Flush();
    CloseHeader();
    mFile.Close();
    mBuffer.SetBuffer(0, 0);
    mBufferStart.SetBuffer(0, 0);
    mInvalidStartData = 0;
    mFreeTextures.Empty();
    mUsedTextures.Empty();
    mFlags &= ~flags_Reading;
    mReadBuffer = 0;
    mTextures = 0;
    mNumTextures = 0;
    mCurrentSegment = 0;
    mFileReadSize = 0;
    mFileScheduledReadSize = 0;
}

void RedMoviePlayerBase::CloseHeader()
{
    Info::Release(mInfo);
    mInfo = 0;
}

unsigned int RedMoviePlayerBase::CreateTextureHash(unsigned int uiIndex) const
{
    char acName[128];
    _snprintf(acName, sizeof(acName), "RedMoviePlayer_0x%08x_0x%08x\n", this, uiIndex);
    return PblHash(acName);
}

bool RedMoviePlayerBase::CreateTextures(unsigned int uiWidth, unsigned int uiHeight,
                                        unsigned int uiFormat, unsigned char ucFlags)
{
    RedTexture** ppAlloc = GetAllocTextures();
    RedTexture** ppFree = GetFreeTextures();

    for (unsigned int i = 0; i < mNumTextures; ++i)
    {
        if (ppAlloc[i] == 0)
        {
            RedTexture* pTexture = AllocTexture((ucFlags & 1) ? CreateTextureHash(i) : 0,
                                                uiWidth, uiHeight, uiFormat, i, ucFlags);
            if (pTexture == 0)
            {
                return false;
            }

            if (mTextures[i] == 0)
            {
                mTextures[i] = pTexture;
                mFreeTextures.Push(ppFree, mTextures[i], mNumTextures);
            }
        }
    }
    return true;
}

void RedMoviePlayerBase::DestroyTextures(bool bForce, unsigned char ucFlags)
{
    RedTexture** ppAlloc = GetAllocTextures();
    mNumReallocTextures = 0;

    for (unsigned int i = 0; i < mNumTextures; ++i)
    {
        RedTexture* pTexture = mTextures[i];
        bool bUsed = TextureUsed(pTexture);

        if (!bForce && bUsed)
        {
            ppAlloc[i] = pTexture;
            ++mNumReallocTextures;
        }
        else
        {
            FreeTexture(pTexture, i, ucFlags);
            if (ucFlags & 1)
            {
                if (!bUsed)
                {
                    mFreeTextures.Remove(GetFreeTextures(), mTextures[i]);
                }
                mTextures[i] = 0;
            }
            ppAlloc[i] = 0;
        }
    }
}

void RedMoviePlayerBase::TextureQueue::Empty()
{
    mUsed = 0;
}

void RedMoviePlayerBase::TextureStack::Empty()
{
    mHeight = 0;
}

bool RedMoviePlayerBase::TextureStack::Exists(RedTexture** const ppTextures,
                                              const RedTexture* const pTexture) const
{
    for (unsigned int i = 0; i < mHeight; ++i)
    {
        if (pTexture == ppTextures[i])
        {
            return true;
        }
    }
    return false;
}

const RedMoviePlayerBase::Info* RedMoviePlayerBase::Info::FindByHashID(unsigned int uiHashID)
{
    for (PblList<Info>::Itor it(sInfoList); it != sInfoList._head._pObject; ++it)
    {
        if (it->GetHashID() == uiHashID)
        {
            return it;
        }
    }
    return 0;
}

const RedMoviePlayerBase::Segment* RedMoviePlayerBase::Info::FindSegmentByHashID(unsigned int uiHashID) const
{
    for (unsigned int i = 0; i < mNumSegments; ++i)
    {
        if (mSegments[i].mHashID == uiHashID)
        {
            return &mSegments[i];
        }
    }
    return 0;
}

const RedMoviePlayerBase::Segment* RedMoviePlayerBase::Info::FindSegmentByIndex(unsigned int uiIndex) const
{
    return &mSegments[uiIndex];
}

void RedMoviePlayerBase::Flush()
{
    if (mFlags & flags_Reading)
    {
        unsigned int uiTimeout = 1500;
        while (!mFile.FileOperationComplete() && uiTimeout-- != 0)
        {
            Sleep(1);
        }
        mFlags &= ~flags_Reading;
        mFileScheduledReadSize = 0;
    }

    ResetStart();
    mBuffer.Flush();
    mFlags &= ~flags_BufferFull;

    RedTexture* pTexture;
    do
    {
        pTexture = mUsedTextures.Get(GetUsedTextures(), mNumTextures);
        if (pTexture)
        {
            mFreeTextures.Push(GetFreeTextures(), pTexture, mNumTextures);
        }
    } while (pTexture);
}

RedTexture* RedMoviePlayerBase::TextureQueue::Get(RedTexture** const ppTextures,
                                                  unsigned int uiSize)
{
    if (mUsed != 0)
    {
        unsigned int uiIndex;
        if (mHead >= mUsed)
        {
            uiIndex = mHead - mUsed;
        }
        else
        {
            uiIndex = mHead - mUsed + uiSize;
        }
        --mUsed;
        return ppTextures[uiIndex];
    }
    return 0;
}

void RedMoviePlayerBase::ResetStart()
{
    if (mReadBuffer == &mBufferStart)
    {
        mBufferStart.UpdateReadPos(mInvalidStartData);
        mInvalidStartData = 0;
        mBuffer = mBufferStart;
        mFlags &= ~(flags_End | flags_Discontinuity | flags_BufferingEnd);
        mReadBuffer = &mBuffer;
        mBufferStart.Flush();
    }
}

RedTexture** RedMoviePlayerBase::GetAllocTextures() const
{
    return mTextures + mNumTextures * 3;
}

RedTexture** RedMoviePlayerBase::GetFreeTextures() const
{
    return mTextures + mNumTextures;
}

unsigned int RedMoviePlayerBase::Info::GetHashID() const
{
    return mHashID;
}

const RedMoviePlayerBase::Info* RedMoviePlayerBase::GetInfo() const
{
    return mInfo;
}

RedMoviePlayerBase::PlayState RedMoviePlayerBase::GetPlayState() const
{
    return mCurrentPlayState;
}

int RedMoviePlayerBase::Info::GetRedHeap() const
{
    return mRedMemoryHeap;
}

void RedMoviePlayerBase::TextureStack::Push(RedTexture** const ppTextures,
                                            RedTexture* const pTexture, unsigned int uiSize)
{
    ppTextures[mHeight++] = pTexture;
}

void RedMoviePlayerBase::TextureStack::Remove(RedTexture** const ppTextures,
                                              RedTexture* const pTexture)
{
    unsigned int i = mHeight;
    while (i != 0)
    {
        --i;
        if (ppTextures[i] == pTexture)
        {
            for (; i < mHeight - 1; ++i)
            {
                ppTextures[i] = ppTextures[i + 1];
            }
            --mHeight;
            return;
        }
    }
}

bool RedMoviePlayerBase::TextureUsed(const RedTexture* const pTexture) const
{
    return !mFreeTextures.Exists(GetFreeTextures(), pTexture);
}

const RedMoviePlayerBase::Segment* RedMoviePlayerBase::GetCurrentSegment() const
{
    return mCurrentSegment;
}

bool RedMoviePlayerBase::GetLooping() const
{
    return (mFlags & flags_Loop) != 0;
}

unsigned int RedMoviePlayerBase::GetNumReallocTextures() const
{
    return mNumReallocTextures;
}

unsigned int RedMoviePlayerBase::TextureQueue::GetNumEntries() const
{
    return mUsed;
}

unsigned int RedMoviePlayerBase::GetNumUsedTextures() const
{
    return mUsedTextures.GetNumEntries();
}

void RedMoviePlayerBase::Play()
{
    mDesiredPlayState = playState_playing;
}

unsigned int RedMoviePlayerBase::GetDataLeft() const
{
    unsigned int uiEnd = mCurrentSegment->mStartPos + mCurrentSegment->mLength;
    unsigned int uiPos = mFile.GetPos();
    return uiEnd > uiPos ? uiEnd - mFile.GetPos() : 0;
}

RedMoviePlayerBase::Segment* RedMoviePlayerBase::SegmentSequence::GetSegment() const
{
    return mSegment;
}

bool RedMoviePlayerBase::SegmentSequence::PlayAtEnd() const
{
    return (mFlags & flags_playAtEnd) != 0;
}

void RedMoviePlayerBase::SegmentSequence::Setup(
    Segment* pSegment, bool bPlayAtEnd)
{
    mSegment = pSegment;
    if (bPlayAtEnd)
    {
        mFlags |= flags_playAtEnd;
    }
    else
    {
        mFlags &= ~flags_playAtEnd;
    }
}

const RedTexture* RedMoviePlayerBase::LockTexture()
{
    return mUsedTextures.Get(GetUsedTextures(), mNumTextures);
}

void RedMoviePlayerBase::Notify(NotifyType eType)
{
    if (mNotifyCallback)
    {
        mNotifyCallback(this, eType, mNotifyCallbackData);
    }
}

bool RedMoviePlayerBase::GetReadBufferFull() const
{
    return (mFlags >> 2) & 1;
}

RedTexture* RedMoviePlayerBase::GetTexture()
{
    return mFreeTextures.Peek(GetFreeTextures());
}

bool RedMoviePlayerBase::IsDiscontinuity() const
{
    return (mFlags >> 4) & 1;
}

bool RedMoviePlayerBase::IsEnd() const
{
    return (mFlags >> 3) & 1;
}

void RedMoviePlayerBase::Pause()
{
    mDesiredPlayState = playState_paused;
}

RedTexture* RedMoviePlayerBase::TextureStack::Peek(RedTexture** const ppTextures)
{
    if (mHeight)
    {
        return ppTextures[mHeight - 1];
    }
    return 0;
}

RedTexture* RedMoviePlayerBase::TextureStack::Pop(RedTexture** const ppTextures)
{
    if (mHeight)
    {
        return ppTextures[--mHeight];
    }
    return 0;
}

void RedMoviePlayerBase::TextureComplete(RedTexture* const pTexture)
{
    (void)pTexture;
    mUsedTextures.Add(GetUsedTextures(), mFreeTextures.Pop(GetFreeTextures()), mNumTextures);
}

void RedMoviePlayerBase::UnlockTexture(const RedTexture* const pTexture)
{
    mFreeTextures.Push(GetFreeTextures(), const_cast<RedTexture*>(pTexture),
                       mNumTextures);
}

template RedMoviePlayerBase::SegmentSequence*
Snd::QueueLock<RedMoviePlayerBase::SegmentSequence, 10>::Lock();

void RedMoviePlayerBase::SeekSegment(const Segment* const pSegment, bool bPlayAtEnd)
{
    Snd::Queue<SegmentSequence, 10>& rQueue = mSegmentQueue;
    SegmentSequence* pSequence = (SegmentSequence*)rQueue.Snd::QueueBase::Add(
        sizeof(SegmentSequence), rQueue.mElements, 10);
    if (pSequence)
    {
        pSequence->Setup(const_cast<Segment*>(pSegment), bPlayAtEnd);
    }
}

template void Snd::QueueLock<RedMoviePlayerBase::SegmentSequence, 10>::Unlock(
    const RedMoviePlayerBase::SegmentSequence* const);

void RedMoviePlayerBase::ReallocTextures(unsigned int uiWidth,
                                         unsigned int uiHeight,
                                         unsigned int uiFormat,
                                         unsigned char ucFlags)
{
    RedTexture** ppAlloc = GetAllocTextures();
    for (unsigned int i = 0; i < mNumTextures; ++i)
    {
        if (!ppAlloc[i] || TextureUsed(ppAlloc[i]))
        {
            continue;
        }

        if (mTextures[i])
        {
            mFreeTextures.Remove(GetFreeTextures(), mTextures[i]);
            FreeTexture(mTextures[i], i, ucFlags);
        }

        mTextures[i] = AllocTexture(CreateTextureHash(i), uiWidth, uiHeight,
                                    uiFormat, i, ucFlags);
        if (mTextures[i])
        {
            mFreeTextures.Push(GetFreeTextures(), mTextures[i], mNumTextures);
            ppAlloc[i] = 0;
            --mNumReallocTextures;
        }
    }
}

bool RedMoviePlayerBase::SetupStart()
{
    if (mReadBuffer == &mBufferStart)
    {
        return false;
    }

    if (mBuffer.GetFreeAligned(mFileReadSize) < mFileReadSize)
    {
        return false;
    }
    const unsigned int uiWriteAligned =
        mFileReadSize * ((mBuffer.GetWriteOffset() - 1 + mFileReadSize) / mFileReadSize);
    const unsigned int uiPadding = uiWriteAligned - mBuffer.GetWriteOffset();
    if (uiPadding > mBuffer.GetFree())
    {
        return false;
    }

    mBufferStart = mBuffer;
    mReadBuffer = &mBufferStart;
    mInvalidStartData = mBufferStart.GetUsed();
    mBufferStart.UpdateWritePos(uiPadding);
    mInvalidStartData += uiPadding;
    return true;
}

void RedMoviePlayerBase::Update()
{
    PlayState state = GetPlayState();
    for (;;)
    {
        if (state == playState_stopped)
        {
            mFlags = (mFlags & 0xdb) | flags_ResetSegment;
            if ((mFlags & flags_Reading) && mFile.FileOperationComplete())
            {
                mFlags &= ~flags_Reading;
                mFileScheduledReadSize = 0;
            }
            break;
        }
        if (state <= playState_stopped || state > playState_playing)
        {
            break;
        }
        if (mFlags & flags_Reading)
        {
            if (!mFile.FileOperationComplete())
            {
                break;
            }
            if (!(mFlags & flags_ResetSegment))
            {
                mReadBuffer->UpdateWritePos(mFileScheduledReadSize);
            }
            mFlags &= ~flags_Reading;
            mFileScheduledReadSize = 0;
            break;
        }
        if (mFlags & flags_ResetSegment)
        {
            break;
        }

        unsigned int uiFreeBlock = mReadBuffer->GetFreeBlock();
        unsigned int uiDataLeft = GetDataLeft();
        bool bPlayAtEnd = false;
        Segment* pNextSegment = 0;
        if (!mSegmentQueue.IsEmpty())
        {
            const SegmentSequence* pNext = mSegmentQueue.Peek(0);
            if (pNext)
            {
                pNextSegment = pNext->GetSegment();
                bPlayAtEnd = pNext->PlayAtEnd();
            }
        }

        if (!(uiDataLeft && (!pNextSegment || bPlayAtEnd)))
        {
            bool bQueueDone = true;
            if (!(mFlags & flags_BufferingEnd))
            {
                Notify(notifyType_BufferingComplete);
                mFlags |= flags_BufferingEnd;
                bQueueDone = mSegmentQueue.IsEmpty();
            }
            if (!bQueueDone && !pNextSegment)
            {
                state = GetPlayState();
                continue;
            }

            if ((GetLooping() || pNextSegment) &&
                !(mFlags & (flags_End | flags_Discontinuity)))
            {
                if (!SetupStart())
                {
                    return;
                }
                Segment* pSegment = pNextSegment ? pNextSegment : mCurrentSegment;
                mFile.Seek(pSegment->mStartPos);
                if (pNextSegment)
                {
                    SegmentSequence* pLocked = mSegmentQueue.Lock();
                    mSegmentQueue.Unlock(pLocked);
                }
                mCurrentSegment = pSegment;
                if (!uiDataLeft)
                {
                    mFlags |= flags_End;
                }
                else
                {
                    mFlags |= flags_Discontinuity;
                }
                uiFreeBlock = mReadBuffer->GetFreeBlock();
                uiDataLeft = GetDataLeft();
            }
        }

        unsigned int uiReadSize = uiFreeBlock;
        if (uiReadSize > uiDataLeft)
        {
            uiReadSize = uiDataLeft;
        }
        if (uiReadSize > mFileReadSize)
        {
            uiReadSize = mFileReadSize;
        }
        if (uiReadSize < mFileReadSize && uiReadSize != uiDataLeft)
        {
            mFlags |= flags_BufferFull;
            break;
        }
        const unsigned int uiAlignedSize = mMediaSectorSize *
            ((uiReadSize + mMediaSectorSize - 1) / mMediaSectorSize);
        if (!uiAlignedSize || mReadBuffer->GetFreeBlock() < uiAlignedSize)
        {
            mFlags |= flags_BufferFull;
            break;
        }
        mFlags &= ~flags_BufferFull;
        mFile.Read(mReadBuffer->GetWritePos(), uiAlignedSize);
        mFlags |= flags_Reading;
        mFileScheduledReadSize = uiReadSize;
        break;
    }

    if ((mFlags & flags_ResetSegment) && !(mFlags & flags_Reading))
    {
        const unsigned int uiStart = mCurrentSegment->mStartPos;
        if (mFile.GetPos() != uiStart)
        {
            mFile.Seek(mCurrentSegment->mStartPos);
            Flush();
        }
        mFlags &= ~flags_ResetSegment;
    }
}

namespace Snd
{

void* QueueBase::Add(unsigned int uiElementSize, void* const pElements,
                     unsigned short usCapacity)
{
    if (mFull)
    {
        return 0;
    }
    unsigned short i = mHead++;
    void* pResult = (char*)pElements + i * uiElementSize;
    if (mHead == usCapacity)
    {
        mHead = 0;
    }
    mFull = mHead == mTail;
    return pResult;
}

void* QueueLockBase::Get(QueueBase* const pQueue, unsigned int uiElementSize,
                         void* const pElements, unsigned short usCapacity)
{
    if (mLock == pQueue->mHead)
    {
        return 0;
    }
    unsigned short i = mLock++;
    void* pResult = (char*)pElements + i * uiElementSize;
    if (mLock == usCapacity)
    {
        mLock = 0;
    }
    return pResult;
}

void QueueLockBase::Unlock(QueueBase* const pQueue, const void* const pElement,
                           unsigned int uiElementSize, void* const pElements,
                           unsigned short usCapacity)
{
    (void)pElement;
    (void)uiElementSize;
    (void)pElements;
    ++pQueue->mTail;
    if (pQueue->mTail == usCapacity)
    {
        pQueue->mTail = 0;
    }
}
}

RedMoviePlayerBase::Info::Info(unsigned int uiHashID, Segment* const pSegments,
                               unsigned int uiNumSegments, int iRedHeap)
    : mHashID(uiHashID),
      mSegments(pSegments),
      mNumSegments(uiNumSegments),
      mRedMemoryHeap(iRedHeap),
      mRefCount(0)
{
    sInfoList.Add(this, this);
}

RedMoviePlayerBase::Info::~Info()
{
    sInfoList.Remove(this);
}

RedMoviePlayerBase::~RedMoviePlayerBase()
{
    if (IsOpen())
    {
        Close();
    }
    GetList()->Remove(this);
}

void RedMoviePlayerBase::FlushSegmentQueue()
{
    mSegmentQueue.Empty(0, 0);
}

RedMoviePlayerBase::PlayState RedMoviePlayerBase::GetDesiredPlayState() const
{
    return mDesiredPlayState;
}

unsigned int RedMoviePlayerBase::Info::GetNumSegments() const
{
    return mNumSegments;
}

RedTexture** RedMoviePlayerBase::GetUsedTextures() const
{
    return mTextures + mNumTextures * 2;
}

bool RedMoviePlayerBase::IsOpen() const
{
    return mInfo != 0;
}

bool RedMoviePlayerBase::Open(const char* const pFileName, RedTexture** ppTextures,
                              unsigned int uiNumTextures, int iHeap, unsigned int uiArg4,
                              void* pBuffer, unsigned int uiBufferSize, unsigned int uiReadSize,
                              unsigned int uiArg8)
{
    bool bOpened = false;
    PblFile file;
    if (file.Open(pFileName, true, false, true))
    {
        PblFileChunk chunk(&file);
        bool bHeader = OpenHeader(chunk, iHeap, uiArg4);
        file.Close();
        if (bHeader && mFile.Open(pFileName, uiArg8, true))
        {
            mBuffer.SetBuffer(pBuffer, uiBufferSize);
            mBufferStart.SetBuffer(pBuffer, uiBufferSize);
            mCurrentSegment = const_cast<Segment*>(mInfo->FindSegmentByIndex(0));
            mFileReadSize = uiReadSize;
            mTextures = ppTextures;
            mNumTextures = uiNumTextures;
            mInvalidStartData = 0;
            mReadBuffer = &mBuffer;
            mFlags = (mFlags & ~(flags_Reading | flags_BufferFull)) | flags_ResetSegment;
            memset(ppTextures, 0, uiNumTextures * 4 * sizeof(RedTexture*));
            bOpened = true;
        }
    }
    return bOpened;
}

bool RedMoviePlayerBase::OpenHeader(PblFileChunk& chunk, int iHeap, unsigned int uiArg4)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case 0x0fb40705:
            mInfo = Info::Read(child, iHeap);
            break;

        case 0xd872e2a5:
        {
            unsigned int uiDataPos = child._pFile->Tell();
            if (mInfo)
            {
                for (unsigned int i = 0; i < mInfo->GetNumSegments(); ++i)
                {
                    mInfo->mSegments[i].mStartPos += uiDataPos;
                }
            }
            break;
        }

        case 0x2f1f7060:
        case 0xf9f40518:
            if (OpenHeader(child, iHeap, uiArg4))
            {
                return true;
            }
            break;
        }
    }

    if (!mInfo)
    {
        return false;
    }
    mCurrentSegment = const_cast<Segment*>(mInfo->FindSegmentByIndex(0));
    return true;
}

RedMoviePlayerBase::Info* RedMoviePlayerBase::Info::Read(PblFileChunk& chunk, int iHeap)
{
    unsigned int uiHashID = 0;
    unsigned int uiNumSegments = 0;

    while (!chunk.IsDone())
    {
        switch ((unsigned int)chunk._pFile->Read32())
        {
        case 0x40fbdebd:
            uiNumSegments = chunk._pFile->Read32();
            break;

        case 0x8d39bde6:
        {
            uiHashID = chunk._pFile->Read32();
            Info* pInfo = const_cast<Info*>(FindByHashID(uiHashID));
            if (pInfo)
            {
                pInfo->AddRef();
                return pInfo;
            }
            break;
        }

        case 0xb969be96:
        {
            void* pMem = RedAllocFromHeap(iHeap, sizeof(Info) + uiNumSegments * sizeof(Segment), 0);
            if (!pMem)
            {
                return 0;
            }
            Info* pInfo = new (pMem) Info(uiHashID, (Segment*)((Info*)pMem + 1), uiNumSegments, iHeap);
            pInfo->AddRef();
            if (!pInfo->ReadSegments(chunk, uiNumSegments))
            {
                Release(pInfo);
                return 0;
            }
            return pInfo;
        }
        }
    }
    return 0;
}

bool RedMoviePlayerBase::Info::ReadSegments(PblFileChunk& chunk, unsigned int uiNumSegments)
{
    unsigned int uiIndex = 0;
    unsigned int uiStartPos = 0;

    while (!chunk.IsDone() && uiNumSegments)
    {
        if ((unsigned int)chunk._pFile->Read32() != 0xf3c342e6  )
        {
            continue;
        }

        unsigned int uiHashID = 0;
        unsigned int uiLength = 0;
        unsigned int uiGap = 0;
        bool bReading = true;
        while (!chunk.IsDone() && bReading)
        {
            switch ((unsigned int)chunk._pFile->Read32())
            {
            case 0x8d39bde6:
                uiHashID = chunk._pFile->Read32();
                break;
            case 0x83d03615:
                uiLength = chunk._pFile->Read32();
                break;
            case 0x809608b6:
                uiGap = chunk._pFile->Read32();
                break;
            case 0x7db1d043:
                new (&mSegments[uiIndex++]) Segment(uiHashID, uiStartPos, uiLength);
                uiStartPos += uiGap + uiLength;
                bReading = false;
                --uiNumSegments;
                break;
            }
        }
    }
    return uiNumSegments == 0;
}

void __cdecl RedMoviePlayerBase::Info::Release(Info* const pInfo)
{
    if (pInfo->RemoveRef())
    {
        int iHeap = pInfo->mRedMemoryHeap;
        pInfo->~Info();
        RedFreeToHeap(iHeap, pInfo, 0);
    }
}

bool RedMoviePlayerBase::Info::RemoveRef()
{
    return --mRefCount == 0;
}

void RedMoviePlayerBase::SetCurrentPlayState(PlayState eState)
{
    mCurrentPlayState = eState;
}

void RedMoviePlayerBase::SetLooping(bool bLoop)
{
    if (bLoop)
    {
        mFlags |= flags_Loop;
    }
    else
    {
        mFlags &= ~flags_Loop;
    }
}

void RedMoviePlayerBase::Stop()
{
    mDesiredPlayState = playState_stopped;
    FlushSegmentQueue();
}
