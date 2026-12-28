
#include "sndstreamsourceproducer.h"

namespace Snd
{

StreamSourceNProducer::StreamSourceNProducer()
    : mProducers(0), mNumProducers(0)
{
}

StreamSourceProducer::StreamSourceProducer()
{
    mPackets = 0;
    mNumPackets = 0;
    mPacketSize = 0;
    mReadPacketIndex = 0;
    mLockPacketIndex = 0;
}

StreamSourceNProducer::~StreamSourceNProducer()
{
}

StreamSourceProducer::~StreamSourceProducer()
{

    Flush();
}

void Snd::StreamSourceProducer::SetPackets(unsigned int uiPacketSize, StreamPacket* pPackets, unsigned int uiNumPackets, const bool bCheckPacketBuffers)
{
    (void)bCheckPacketBuffers;

    if (uiPacketSize == 0 || uiNumPackets == 0 || pPackets == 0)
    {
        mPackets = 0;
        mNumPackets = 0;
        mPacketSize = 0;
        return;
    }

    mPackets = pPackets;
    mNumPackets = uiNumPackets;
    mPacketSize = uiPacketSize;

    for (unsigned int i = 0; i < mNumPackets; ++i)
    {
        mPackets[i].SetUsed(0);
    }
}

void StreamSourceProducer::SetPackets(unsigned int uiPacketSize,
                                      StreamPacket* pPackets,
                                      unsigned int uiNumPackets)
{
    SetPackets(uiPacketSize, pPackets, uiNumPackets, true);
}

void StreamSourceNProducer::SetProducers(StreamSourceProducer* pProducers,
                                         unsigned int uiNumProducers)
{
    if (pProducers == 0 || uiNumProducers == 0)
    {
        mProducers = 0;
        mNumProducers = 0;
        return;
    }

    mProducers = pProducers;
    mNumProducers = uiNumProducers;
}

void StreamSourceProducer::Flush()
{
    StreamPacket* pPacket;
    do
    {
        pPacket = GetPacket(0);
        if (pPacket != 0)
        {
            pPacket->Unlock();
        }
    } while (pPacket != 0);
}

StreamPacket* StreamSourceProducer::GetPacket(unsigned int uiOutput)
{
    (void)uiOutput;
    if (mPackets)
    {
        StreamPacket* const pPacket = &mPackets[mLockPacketIndex];
        if (!pPacket->IsLocked() && pPacket->GetUsed())
        {
            pPacket->Lock();
            if (++mLockPacketIndex == mNumPackets)
            {
                mLockPacketIndex = 0;
            }
            return pPacket;
        }
    }
    return 0;
}

unsigned int StreamSourceProducer::GetNumQueuedPackets() const
{
    unsigned int uiIndex = mReadPacketIndex;
    unsigned int uiQueued = 0;
    const unsigned int uiNumPackets = mNumPackets;

    if (uiNumPackets != 0)
    {
        const StreamPacket* const pPackets = mPackets;
        for (unsigned int i = uiNumPackets; i != 0; --i)
        {
            const StreamPacket& packet = pPackets[uiIndex++];
            if (packet.mRefCount > 0 || packet.mBufferUsed != 0)
            {
                ++uiQueued;
            }
            if (uiIndex == uiNumPackets)
            {
                uiIndex = 0;
            }
        }
    }
    return uiQueued;
}

StreamPacket* StreamNodeSource::GetPacket(unsigned int uiOutput)
{
    (void)uiOutput;
    return 0;
}

StreamPacket* StreamSourceNProducer::GetPacket(unsigned int uiOutput)
{
    StreamSourceProducer* const pOut = mProducers + uiOutput;
    return pOut->GetPacket(0);
}

StreamPacket* StreamSourceProducer::GetReadPacket()
{
    StreamPacket* const pPacket = &mPackets[mReadPacketIndex];
    if (pPacket->GetUsed() || pPacket->IsLocked())
    {
        return 0;
    }
    return pPacket;
}

void StreamSourceProducer::PacketComplete(StreamPacket* const pPacket,
                                          unsigned int uiBufferUsed,
                                          unsigned int uiUnused,
                                          bool bFlagBit0, bool bFlagBit1,
                                          unsigned int uiPos)
{
    (void)uiUnused;

    pPacket->SetUsed(uiBufferUsed);
    pPacket->SetPosition(uiPos);

    pPacket->SetLast(bFlagBit0);
    pPacket->SetDiscontinuity(bFlagBit1);

    ++mReadPacketIndex;
    if (mReadPacketIndex == mNumPackets)
    {
        mReadPacketIndex = 0;
    }
}

}

namespace Snd
{

StreamPacket* StreamSourceNProducer::GetReadPacket(const unsigned int uiOutput) const
{
    return GetProducer(uiOutput)->GetReadPacket();
}
}

namespace Snd
{

void StreamSourceNProducer::PacketComplete(StreamPacket* const pPacket,
                                   unsigned int uiBufferUsed, unsigned int uiUnused,
                                   bool bFlagBit0, bool bFlagBit1, unsigned int uiPos,
                                   unsigned int uiOutput)
{
    GetProducer(uiOutput)->PacketComplete(pPacket, uiBufferUsed, uiUnused,
                                         bFlagBit0, bFlagBit1, uiPos);
}
}
