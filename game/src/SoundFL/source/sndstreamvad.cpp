
#include "snddsp.h"
#include "sndqueue.h"
#include "sndstreampacket.h"
#include "sndstreamvad.h"

namespace Snd
{

StreamVAD::StreamVAD()
    : mSampleRate(0x1F40),
      mReleaseTimeBytesRemaining(0),
      mActive(false)
{
    mReleaseTimeBytes = 0x0AF0;
}

StreamVAD::~StreamVAD()
{
}

StreamPacket* StreamVAD::GetPacket(unsigned int uiOutput)
{
    typedef StreamPacket* (__thiscall* GetPacketFn)(StreamNodeSource* pThis,
                                                    unsigned int uiOutput);
    (void)uiOutput;

    if (GetCurrentPlayState() != playState_playing)
    {
        return 0;
    }

    StreamPacket* pPacket = 0;
    if (!mActive || !mPacketQueue.IsFull())
    {

        StreamNodeSource* const pNode = mConnection.mInputNode;
        pPacket = pNode
            ? pNode->GetPacket(mConnection.mInputNodeOutputIndex)
            : 0;

        if (pPacket != 0)
        {
            unsigned int uiBytes = pPacket->mBufferUsed;
            bool bVoice = false;

            if (DSP::SignalPower16((const short*)pPacket->mBuffer,
                                   pPacket->mBufferUsed >> 1) > 30000)
            {
                const unsigned int uiNumSamples = pPacket->mBufferUsed >> 1;
                const unsigned int uiFrequency = DSP::TurningPointsFrequency16(
                    (const short*)pPacket->mBuffer, uiNumSamples,
                    mSampleRate);
                if ((uiFrequency > 120 && uiFrequency < 7000) ||
                    uiFrequency - 10001 <= 1998)
                {
                    if (!mActive)
                    {
                        mActive = true;
                        mReleaseTimeBytesRemaining = mReleaseTimeBytes;
                    }
                    bVoice = true;
                }
            }

            if (mActive)
            {
                mPacketQueue.Add(pPacket);
                mPlaybackPosition = pPacket->mPos;

                if (!bVoice)
                {
                    short* const pSamples = (short*)pPacket->mBuffer;
                    if (uiBytes > mReleaseTimeBytesRemaining)
                    {
                        uiBytes = mReleaseTimeBytesRemaining;
                    }

                    const unsigned int uiNumSamples = uiBytes >> 1;
                    for (unsigned int i = 0; i < uiNumSamples; i++)
                    {
                        const unsigned int uiGain =
                            (mReleaseTimeBytesRemaining * 0x7FFF) / mReleaseTimeBytes;
                        mReleaseTimeBytesRemaining -= 2;
                        pSamples[i] = (short)((pSamples[i] * (int)uiGain) >> 16);
                    }

                    if (mReleaseTimeBytesRemaining == 0)
                    {
                        pPacket->mFlags |= 2;
                        mActive = false;
                    }
                }
            }
            else
            {
                pPacket->Unlock();
                pPacket = 0;
            }
        }
    }

    if (!mPacketQueue.IsEmpty())
    {
        mPacketQueue.Get(pPacket);
        if (pPacket->GetLast())
        {
            Stop();
        }
    }

    return pPacket;
}

}

void Snd::StreamVAD::Flush()
{

    while (!mPacketQueue.IsEmpty())
    {
        Snd::StreamPacket* pPacket;
        mPacketQueue.Get(pPacket);
        pPacket->Unlock();
    }

    mReleaseTimeBytesRemaining = 0;
    mActive = false;
}

void Snd::StreamVAD::Update()
{
    if (StreamNode::UpdateNode(false))
    {
        Flush();
    }
}
