#include "sndsubstreamsplitter.h"
#include <string.h>

namespace Snd
{

SubstreamSplitter::SubstreamSplitter()
    : mNumPackets(0),
      mPacketsPerSubstream(0),
      mPackets(0),
      mNumSubstreams(0),
      mSubstreamInterleave(0),
      mReadPos(0),
      mLockPos(0)
{

}

SubstreamSplitter::~SubstreamSplitter()
{
}

}

namespace Snd
{

void SubstreamSplitter::Flush()
{
    PlayState ePlayState = GetCurrentPlayState();
    SetPlayState(playState_playing);

    for (unsigned int i = 0; i < mNumSubstreams; ++i)
    {
        StreamPacket* pPacket;
        do
        {
            pPacket = GetPacket(i);
            if (pPacket)
            {
                pPacket->Unlock();
            }
        } while (pPacket);
    }

    SetPlayState(ePlayState);
}

StreamPacket* SubstreamSplitter::GetPacket(unsigned int uiSubstream)
{
    Update();

    if (GetCurrentPlayState() == playState_playing && mPackets != 0 && mLockPos != 0)
    {
        unsigned short& rPos = mLockPos[uiSubstream];
        StreamPacket* pPacket = &mPackets[rPos + uiSubstream * mPacketsPerSubstream];
        if (pPacket->mBufferUsed != 0 && pPacket->mRefCount <= 0)
        {
            if (++rPos == mPacketsPerSubstream)
            {
                rPos = 0;
            }
            ++pPacket->mRefCount;
            return pPacket;
        }
    }
    return 0;
}

}

namespace Snd
{

bool SubstreamSplitter::IsQueueFull() const
{
    bool bFull = false;
    for (unsigned int i = 0; i < mNumSubstreams; ++i)
    {
        bFull |= mPackets[mReadPos[i] + i * mPacketsPerSubstream].mBufferUsed != 0;
    }
    return bFull;
}

void __cdecl SubstreamSplitter::PacketCompleteCallback(StreamPacket* const  ,
                                                       void* const pData)
{
    ((StreamPacket*)pData)->Unlock();
}

void SubstreamSplitter::Update()
{
    const PlayState eDesired = QueryDesiredPlayState();

    SourceTransport::mFlags = (unsigned short)
        (SourceTransport::mFlags & ~(unsigned int)flags_updateTransport);
    PlayState eCurrent = GetCurrentPlayState();

    switch (eDesired)
    {
    case playState_playing:
    case playState_stopped:
        eCurrent = eDesired;
        SetPlayState(eDesired);
        break;
    case playState_paused:
        if (IsQueueFull())
        {
            SetPlayState(playState_paused);
            return;
        }
        SetPlayState(playState_pausing);
        Pause();
        goto fill;
    }

    if (eCurrent != playState_playing && eCurrent != playState_pausing)
    {
        return;
    }

fill:
    while (!IsQueueFull())
    {
        StreamPacket* const pPacket = ConnectionGetPacket();
        if (pPacket == 0)
        {
            break;
        }

        const unsigned int uiShort =
            (mSubstreamBlockSize - pPacket->mBufferUsed) / mNumSubstreams;

        for (unsigned int i = 0; i < mNumSubstreams; ++i)
        {
            unsigned short& rPos = mReadPos[i];
            StreamPacket& rSub = mPackets[rPos + i * mPacketsPerSubstream];

            pPacket->Lock();
            rSub.mCallback = PacketCompleteCallback;
            rSub.mCallbackData = pPacket;
            rSub.mBuffer = (char*)pPacket->mBuffer + i * mSubstreamInterleave;
            rSub.mBufferUsed = mSubstreamInterleave - uiShort;
            if (pPacket->GetDiscontinuity())
            {
                rSub.mFlags |= 2;
            }
            else
            {
                rSub.mFlags &= ~2;
            }
            if (pPacket->GetLast())
            {
                rSub.mFlags |= 1;
            }
            else
            {
                rSub.mFlags &= ~1;
            }
            rSub.mPos = pPacket->mPos / mNumSubstreams;

            if (++rPos == mPacketsPerSubstream)
            {
                rPos = 0;
            }
        }

        pPacket->Unlock();
    }
}

}

namespace Snd
{

void SubstreamSplitter::Setup(unsigned int uiNumSubstreams, unsigned int uiSubstreamInterleave,
                              StreamPacket* pPackets, unsigned short* pReadPos,
                              unsigned short* pLockPos, unsigned int uiNumPackets)
{
    mNumPackets = uiNumPackets;
    mPacketsPerSubstream = uiNumPackets / uiNumSubstreams;
    mPackets = pPackets;
    mNumSubstreams = uiNumSubstreams;
    mSubstreamInterleave = uiSubstreamInterleave;
    mSubstreamBlockSize = uiNumSubstreams * uiSubstreamInterleave;
    mReadPos = pReadPos;
    mLockPos = pLockPos;
    memset(pReadPos, 0, uiNumSubstreams * sizeof(unsigned short));
    memset(pLockPos, 0, uiNumSubstreams * sizeof(unsigned short));
}
}
