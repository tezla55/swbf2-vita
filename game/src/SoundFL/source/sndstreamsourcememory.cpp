#include "sndstreamsourcememory.h"

namespace Snd
{

StreamSourceMemory::StreamSourceMemory()
    : mData(0),
      mDataSize(0),
      mAudioFrameSize(1),
      mLooping(0)
{
}

StreamPacket* StreamSourceMemory::GetPacket(unsigned int uiOutput, bool bUpdate)
{
    StreamPacket* const pPacket = StreamSourceProducer::GetPacket(uiOutput);
    if (pPacket != 0)
    {
        if (pPacket->mFlags & 1)
        {
            Stop();
        }

        return pPacket;
    }

    if (!bUpdate)
    {
        return 0;
    }
    Update();
    return GetPacket(uiOutput, false);
}

StreamPacket* StreamSourceMemory::GetPacket(unsigned int uiOutput)
{
    return GetPacket(uiOutput, true);
}

void StreamSourceMemory::Update()
{
    if (IsFlushing())
    {
        return;
    }

    const unsigned int uiPacketSize = GetPacketSize();
    if (mDataSize == 0 || uiPacketSize == 0)
    {
        Stop();
        return;
    }

    const PlayState eDesired = GetDesiredPlayState();

    bool bStop;
    const PlayState eCurrent = GetCurrentPlayState();
    if (eCurrent >= playState_playing && eCurrent <= playState_pausing)
    {
        unsigned int uiPos = mPlaybackPosition * mAudioFrameSize;
        bStop = false;

        StreamPacket* pPacket;
        while ((pPacket = GetReadPacket()) != 0 && uiPos != mSegment.mLength && !bStop)
        {
            unsigned int uiSize = mSegment.mLength - uiPos;
            bool bLast = false;
            pPacket->mBuffer = (unsigned char*)mData + mSegment.mOffset + uiPos;
            if (uiSize > uiPacketSize)
            {
                uiSize = uiPacketSize;
            }
            uiPos += uiSize;

            if (uiPos == mSegment.mLength)
            {
                if (mLooping)
                {
                    uiPos = 0;
                }
                else if (mNextSegment.mLength != 0)
                {
                    uiPos = 0;
                    mSegment = mNextSegment;
                }
                else
                {
                    bLast = true;
                }
            }

            mPlaybackPosition = uiPos / mAudioFrameSize;
            if (eDesired != playState_invalid)
            {
                bStop = eDesired != playState_playing;
            }

            PacketComplete(pPacket, uiSize, 0, bLast, bStop, mPlaybackPosition);
        }
    }
    else
    {
        bStop = true;
    }

    switch (eDesired)
    {
    case playState_playing:
        SetPlayState(playState_playing);
        break;
    case playState_paused:
        SetPlayState(playState_pausing);
        break;
    case playState_stopped:
        if (bStop)
        {
            mPlaybackPosition = 0;
            SetPlayState(playState_stopped);
        }
        else
        {
            Stop();
        }
        break;
    default:
        break;
    }
}

}

namespace Snd
{

void StreamSourceMemory::SetLooping(unsigned char bLooping)
{
    mLooping = bLooping;
}
}

namespace Snd
{

void StreamSourceMemory::Setup(const StreamFormat& rFormat, void* const pData,
                               unsigned int uiDataSize, unsigned int uiPacketSize,
                               StreamPacket* pPackets, unsigned char uiNumPackets,
                               bool bSetPackets)
{
    mFormat = rFormat;
    mData = pData;
    mDataSize = uiDataSize;
    if (bSetPackets)
    {
        SetPackets(uiPacketSize, pPackets, uiNumPackets, 0);
    }

    if (mData)
    {
        mAudioFrameSize = SampleInfo::GetFrameSize(mFormat.GetFormat()) * mFormat.GetNumChannels();
        mSegment.mLength = mDataSize;
    }
    else
    {
        mSegment.mLength = 0;
    }
    mNextSegment.mLength = 0;
    mNextSegment.mOffset = 0;
    mSegment.mOffset = 0;
}
}

namespace Snd
{

StreamSourceMemory::~StreamSourceMemory()
{

}
}
