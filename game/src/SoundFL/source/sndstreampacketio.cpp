#include "sndstreampacketio.h"

namespace Snd
{

unsigned int StreamPacketIO::GetOffset() const
{
    return mOffset;
}

StreamPacketIOLite::StreamPacketIOLite()
    : mOffset(0)
{
}

StreamPacketIOLite::~StreamPacketIOLite()
{
    mOffset = 0;
}

void StreamPacketIOLite::Reset()
{
    mOffset = 0;
}

unsigned int StreamPacketIOLite::GetOffset() const
{
    return mOffset;
}

void* StreamPacketIOLite::GetData(const StreamPacket* const pPacket) const
{
    return (char*)pPacket->mBuffer + mOffset;
}

unsigned int StreamPacketIOLite::GetDataLeft(unsigned int uiDataSize) const
{
    return uiDataSize - mOffset;
}

bool StreamPacketIOLite::UpdateOffset(unsigned int uiDataSize,
                                      unsigned int uiAmount)
{
    mOffset += uiAmount;
    return mOffset == uiDataSize;
}

StreamPacketIOHeavy::StreamPacketIOHeavy()
    : mPacketSize(0)
{
}

StreamPacketIOHeavy::~StreamPacketIOHeavy()
{
}

StreamPacketIO::StreamPacketIO()
    : mPacket(0)
{
}

StreamPacketIO::~StreamPacketIO()
{
    if (mPacket != 0)
    {
        mPacket->Unlock();
        mPacket = 0;
        mOffset = 0;
    }
}

void StreamPacketIO::Flush()
{
    if (mPacket == 0)
    {
        return;
    }

    mPacket->Unlock();
    mPacket = 0;
    mOffset = 0;
}

void* StreamPacketIO::GetData() const
{
    return (char*)mPacket->mBuffer + mOffset;
}

unsigned int StreamPacketIO::GetDataLeft(unsigned int uiDataSize) const
{
    return uiDataSize - mOffset;
}

StreamPacket* StreamPacketIO::GetPacket() const
{
    return mPacket;
}

void StreamPacketIO::SetPacket(StreamPacket* const pPacket)
{
    Flush();
    mPacket = pPacket;
}

bool StreamPacketIO::UpdateOffset(unsigned int uiDataSize,
                                  unsigned int uiAmount)
{
    mOffset += uiAmount;
    return mOffset == uiDataSize;
}

}

namespace Snd
{

unsigned int StreamPacketIOLite::ClampToDataLeft(unsigned int uiDataSize, unsigned int uiAmount)
{
    unsigned int uiDataLeft = uiDataSize - mOffset;
    if (uiAmount > uiDataLeft)
    {
        uiAmount = uiDataLeft;
    }
    return uiAmount;
}
}

namespace Snd
{

void StreamPacketIOHeavy::Flush()
{
    StreamPacketIO::Flush();
    mPacketSize = 0;
}
}

namespace Snd
{

void* StreamPacketIOHeavy::GetData() const
{
    return (char*)mPacket->mBuffer + mOffset;
}
}

namespace Snd
{

unsigned int StreamPacketIOHeavy::GetDataLeft(unsigned int uiDataSize) const
{
    return mPacketSize - mOffset;
}
}

namespace Snd
{

StreamPacket* StreamPacketIOHeavy::GetPacket() const
{
    return mPacket;
}
}

namespace Snd
{

unsigned int StreamPacketIOHeavy::GetPacketSize() const
{
    return mPacketSize;
}
}

namespace Snd
{

void StreamPacketIOHeavy::SetPacket(StreamPacket* const pPacket, unsigned int uiPacketSize)
{
    Flush();
    StreamPacketIO::SetPacket(pPacket);
    mPacketSize = uiPacketSize;
}
}

namespace Snd
{

bool StreamPacketIOHeavy::UpdateOffset(unsigned int uiAmount)
{
    mOffset += uiAmount;
    return mOffset == mPacketSize;
}
}
