#include <string.h>

#include "VoiceChatNode.h"
#include "VoiceChatTransport.h"
#include "VoiceChatUtil.h"
#include "VOHelper.h"
#include "NetPacket.h"
#include "PebbleFL/Common/PblValues.h"
#include "GameVoiceChatUtil.h"
#include "GameVoiceChatDecoder.h"
#include <float.h>

#include "GameVoiceChat.h"

#include "GameVoiceChatNode.h"

VoiceChat::Transport* VoiceChat::Node::sTransport;

unsigned short VoiceChat::Node::sSeqNumVariance;

bool           VoiceChat::Node::sSkipDropped;

float          VoiceChat::Node::sBufferSizeMs;

unsigned short VoiceChat::Node::sRepeatMax;

float          VoiceChat::Node::sReceiveBufferSize;

VoiceChat::Node::SendMetrics* VoiceChat::Node::sSendMetrics;

VoiceChat::Node::ReceiveMetrics* VoiceChat::Node::sReceiveMetrics;

float          VoiceChat::Node::sTime;

VoiceChat::Node::Header::Header()
{
    mBitmap = 0;
    mSize = 0;
    mBits = 0;
}

VoiceChat::Node::Header VoiceChat::Node::sReadHeader;

VoiceChat::Node::Header VoiceChat::Node::sWriteHeader;

namespace VoiceChat
{
    void* Alloc(unsigned int uiSize);
}

namespace VoiceChat
{
    void Free(void* pBlock);
}

PblList<VoiceChat::Node> VoiceChat::Node::sList;

void VoiceChat::Node::SetSkipOutOfSequence(bool skip, float fRate)
{
    const float fPeriod = VoiceChat::Node::sBufferSizeMs / 1000.0f;

    VoiceChat::Node::sSkipDropped = skip;

    const int iCount = (int)(fRate / fPeriod);
    VoiceChat::Node::sRepeatMax = (iCount > 0xFFFF) ? (unsigned short)0xFFFF
                                     : (unsigned short)iCount;
}

bool VoiceChat::Node::OpenStatic(Transport* transport, float fSeconds, float fA, float fB)
{

    VoiceChat::Node::sTransport = transport;

    const unsigned char uiNodes = transport->GetNumNodes();
    const unsigned int uiNodesLog2 = transport->GetNumNodesLog2();

    const unsigned int uiBitmapBytes = ((uiNodesLog2 + 8 + uiNodes) & ~7u) / 8;
    VoiceChat::Node::sReadHeader.mSize = uiBitmapBytes;
    VoiceChat::Node::sWriteHeader.mSize = uiBitmapBytes;

    const unsigned int uiSize = uiNodes * 68 + ((uiBitmapBytes + 3) >> 2) * 8;

    char* p = (char*)VoiceChat::Alloc(uiSize);
    VoiceChat::Node::sReadHeader.mBitmap = (unsigned char*)p;
    VoiceChat::Node::sReadHeader.mBits = 0;
    VoiceChat::Node::sWriteHeader.mBits = 0;

    if (p)
    {
        char* pSecond = p + ((VoiceChat::Node::sReadHeader.mSize + 3) >> 2) * 4;
        VoiceChat::Node::sWriteHeader.mBitmap = (unsigned char*)pSecond;

        char* pPerNode = pSecond + ((VoiceChat::Node::sWriteHeader.mSize + 3) >> 2) * 4;
        VoiceChat::Node::sReceiveMetrics = (ReceiveMetrics*)pPerNode;
        VoiceChat::Node::sSendMetrics = (SendMetrics*)(pPerNode + uiNodes * sizeof(ReceiveMetrics));

        memset(VoiceChat::Node::sReadHeader.mBitmap, 0, VoiceChat::Node::sWriteHeader.mSize + uiNodes * 68 + VoiceChat::Node::sReadHeader.mSize);

        VoiceChat::Node::sTime = 0;
        VoiceChat::Node::sBufferSizeMs = (1.0f / fSeconds) * 2.0f * 1000.0f;
        VoiceChat::Node::sReceiveBufferSize = fA / 1000.0f;

        for (unsigned char i = 0; i < uiNodes; ++i)
        {
            ((ReceiveMetrics*)pPerNode)[i].receiveLatency = fB / 1000.0f;
        }

        VoiceChat::Node::sSeqNumVariance = (unsigned short)(int)fSeconds;
        if (VoiceChat::Node::sSeqNumVariance > 0x3FF)
        {
            VoiceChat::Node::sSeqNumVariance = 0x3FF;
        }

        VoiceChat::Node::SetSkipOutOfSequence(false, 0.2f);
        return true;
    }

    VoiceChat::Node::sTransport = 0;
    VoiceChat::Node::sReadHeader.mSize = 0;
    return false;
}

VoiceChat::Node::Node(Encoder* const encoder, Decoder* const decoder)
    : mEncoder(encoder),
      mDecoder(decoder),
      mLastCaptureTime(0.0f),
      mLastSendTime(0.0f),
      mLastReceiveTime(0.0f),
      mBufferUpdateTime(0.0f),
      mReceiveStreams(0),
      mAllocatedInputs(0),
      mMaxReceiveSize(0)
{
    mMaxReceivePackets = 0;
    mSendSeq = 0;
    mIsOpen = false;
    mNodeID = 0xFF;
    mNumDecoderInputs = 0;
}

unsigned int VoiceChat::Node::UpdateReceiveStreamLatency(unsigned char ucIndex)
{
    const unsigned int uiIndex = ucIndex;

    ReceiveStream& stream = mReceiveStreams[uiIndex];
    const ReceiveMetrics& slot = ((const ReceiveMetrics*)sReceiveMetrics)[uiIndex];

    int iDenom = 1;
    if (slot.lastPacketSize)
    {
        iDenom = slot.lastPacketSize;
    }

    const unsigned int uiBytes = mEncoder->GetMaxOutputPacketSizeBytes();

    const float fShare = (float)(int)uiBytes / (float)iDenom;
    const float fRate = slot.receiveLatency / mEncoderPacketSizeSec;

    unsigned int uiCount = (unsigned int)(int)(fShare * fRate);
    if (uiCount == 0)
    {
        uiCount = 1;
    }
    else
    {
        const unsigned int uiPackets = mMaxReceivePackets;
        if (uiCount > uiPackets)
        {
            uiCount = uiPackets;
        }
    }

    stream.numPackets = (unsigned short)uiCount;

    return (unsigned short)uiCount;
}

bool VoiceChat::Node::Open(unsigned int captureDeviceIndex, unsigned int renderDeviceIndex, unsigned char numDecoderInputs)
{
    if (mEncoder->Open(captureDeviceIndex, sBufferSizeMs, 2))
    {
        if (mDecoder->Open(renderDeviceIndex, mEncoder->GetMaxOutputPacketSizeMs(), 2, numDecoderInputs))
        {
            const float fSeconds = mEncoder->GetMaxOutputPacketSizeMs() / 1000.0f;
            const unsigned short uiPackets =
                (unsigned short)(int)(VoiceChat::Node::sReceiveBufferSize / fSeconds);

            const unsigned int uiBytes = mEncoder->GetMaxOutputPacketSizeBytes();
            const unsigned char uiNodes = ((const VoiceChat::Transport*)(VoiceChat::Node::sTransport))->GetNumNodes();
            const unsigned int uiAlignedBytes = (uiBytes + 3u) & ~3u;

            char* const pBlock = (char*)VoiceChat::Alloc(
                ((uiAlignedBytes + 0x10u) * uiPackets + 0x1Cu) * uiNodes + 0x0Cu);
            mReceiveStreams = (ReceiveStream*)pBlock;

            if (pBlock)
            {
                AudioPacket* pPackets = (AudioPacket*)(pBlock + uiNodes * sizeof(ReceiveStream));
                unsigned char* pData = (unsigned char*)(((unsigned long)(pPackets + uiPackets * uiNodes) + 3u) & ~3u);

                mIsOpen = true;
                mEncoderPacketSizeSec = fSeconds;
                mMaxReceiveSize = uiBytes;
                mMaxReceivePackets = uiPackets;
                mLastCaptureTime = 0;
                mLastSendTime = 0;
                mLastReceiveTime = 0;
                mBufferUpdateTime = 0;
                mSendSeq = 0;
                mNumDecoderInputs = numDecoderInputs;

                for (unsigned char i = 0; i < uiNodes; ++i)
                {
                    ReceiveStream& entry = mReceiveStreams[i];
                    unsigned char* const pEntry = (unsigned char*)&entry;

                    pEntry[0x17] &= 0xFC;
                    *(unsigned int*)(pEntry + 0x12) = 0;
                    entry.packet = pPackets;
                    *(unsigned int*)(pEntry + 0x04) = 0;
                    *(unsigned int*)(pEntry + 0x08) = 0;
                    *(unsigned int*)(pEntry + 0x0C) = 0;
                    pEntry[0x16] = (char)0xFF;

                    UpdateReceiveStreamLatency(i);

                    for (unsigned int p = uiPackets; p != 0; --p)
                    {
                        pPackets->mDiscontinuity = false;
                        pPackets->mData = pData;
                        pData += uiAlignedBytes;
                        pPackets->mSize = 0;
                        pPackets->mAppData = 0;
                        ++pPackets;
                    }
                }

                mAllocatedInputs = (unsigned char*)pData;
                for (unsigned char b = 0; b < mNumDecoderInputs; ++b)
                {
                    mAllocatedInputs[b] = (unsigned char)0xFF;
                }

                return true;
            }
            mDecoder->Close();
        }
        mEncoder->Close();
    }
    return false;
}

bool VoiceChat::Node::IsOpen() const
{
    return mIsOpen;
}

void VoiceChat::Node::Close()
{
    Close(false, false);
}

void VoiceChat::Node::Close(bool, bool)
{
    mEncoder->Stop();
    mEncoder->Close();
    mDecoder->Stop();
    mDecoder->Close();

    SetID(0xFF);
    VoiceChat::Free(mReceiveStreams);

    mIsOpen = false;

    mEncoderPacketSizeSec = 0;
    mReceiveStreams = 0;
    mMaxReceiveSize = 0;
    mMaxReceivePackets = 0;
    mSendSeq = 0;
    mNumDecoderInputs = 0;
    mAllocatedInputs = 0;
    mLastCaptureTime = 0;
    mLastSendTime = 0;
    mLastReceiveTime = 0;
    mBufferUpdateTime = 0;
}

void VoiceChat::Node::SetID(unsigned char uChannel)
{
    if (mNodeID == uChannel)
    {
        return;
    }

    if (uChannel == 0xFF || mNodeID != 0xFF)
    {
        ((VoiceChat::Transport*)VoiceChat::Node::sTransport)->SetLocalNode(mNodeID, false, false, false);
        sList.Remove(this);

        const unsigned char uNodes = ((const VoiceChat::Transport*)(VoiceChat::Node::sTransport))->GetNumNodes();

        VoiceChat::AudioPacket packet;
        packet.mDiscontinuity = true;
        packet.mData = 0;
        packet.mSize = 0;
        packet.mAppData = 0;

        for (unsigned char i = 0; i < uNodes; ++i)
        {
            Flush(mReceiveStreams[i], packet);
        }

        mEncoder->Stop();
        mDecoder->Stop();
    }

    if (uChannel != 0xFF)
    {
        mEncoder->Play();
        mDecoder->Play();

        ((VoiceChat::Transport*)VoiceChat::Node::sTransport)->SetLocalNode(uChannel, true, mDecoder->IsEnabled(), mEncoder->IsEnabled());
        sList.AddLast(this, this);
    }

    mNodeID = uChannel;
}

void VoiceChat::Node::CloseStatic()
{

    VoiceChat::Node::sTransport = 0;
    VoiceChat::Free(VoiceChat::Node::sReadHeader.mBitmap);
    VoiceChat::Node::sReadHeader.mBitmap = 0;
    VoiceChat::Node::sReadHeader.mSize = 0;
    VoiceChat::Node::sReadHeader.mBits = 0;
    VoiceChat::Node::sWriteHeader.mBitmap = 0;
    VoiceChat::Node::sWriteHeader.mSize = 0;
    VoiceChat::Node::sWriteHeader.mBits = 0;
    VoiceChat::Node::sReceiveMetrics = 0;
    VoiceChat::Node::sBufferSizeMs = 0.0f;
    VoiceChat::Node::sTime = 0;

}

float VoiceChat::Node::GetLastSendTime() const
{
    return mLastSendTime;
}

bool VoiceChat::Node::IsReceiving() const
{
    return (GetTime() - mLastReceiveTime) * 1000.0f < GetBufferSizeMs() * 2.0f;
}

bool VoiceChat::Node::IsCapturing() const
{
    return (GetTime() - mLastCaptureTime) * 1000.0f < GetBufferSizeMs() * 2.0f;
}

float VoiceChat::Node::GetTime()
{
    return VoiceChat::Node::sTime;
}

float VoiceChat::Node::GetBufferSizeMs()
{
    return VoiceChat::Node::sBufferSizeMs;
}

VoiceChat::Node* VoiceChat::Node::FindByID(unsigned char uNodeID)
{
    for (PblList<VoiceChat::Node>::Itor itor(sList); itor; ++itor)
    {
        if (itor->GetID() == uNodeID)
        {
            return itor;
        }
    }
    return 0;
}

void VoiceChat::Node::Send()
{
    if (mNodeID == 0xFF)
    {
        return;
    }

    while (AudioPacket* packet = mEncoder->GetData())
    {
        if (packet->mSize || packet->mDiscontinuity)
        {
            PblValues::Record(packet->mSize, PVT_FULL);
            mLastCaptureTime = GetTime();
            SendAudioPacket(packet);
        }
        mEncoder->FreeAudioPacket(packet);
    }

    (VoiceChat::Node::sTransport)->SetSending(
        GetID(), (GetTime() - GetLastSendTime()) * 1000.0f < GetBufferSizeMs() * 2.0f);
}

void VoiceChat::Node::Flush(ReceiveStream& stream, AudioPacket& packet)
{
    while (stream.packet[stream.readIndex].mAppData)
    {
        AudioPacket& queued = stream.packet[stream.readIndex++];
        queued.mAppData = 0;
        queued.mSize = 0;
        if (stream.readIndex == mMaxReceivePackets)
        {
            stream.readIndex = 0;
        }
    }
    DecoderReceiveAudioPacket((unsigned char)(((unsigned int)&stream - (unsigned int)mReceiveStreams) / sizeof(ReceiveStream)), &packet);
}

bool VoiceChat::Node::DecoderReceiveAudioPacket(unsigned char stream,
                                                const AudioPacket* const packet)
{
    bool bReceived = false;
    ReceiveStream& s = mReceiveStreams[stream];

    if (packet->mSize)
    {
        if (s.decoderInput == 0xFF)
        {
            DecoderInputAlloc(stream);
        }
        if (s.decoderInput != 0xFF)
        {
            bReceived = mDecoder->ReceivePacket(s.decoderInput, packet);
        }
    }

    if (packet->mDiscontinuity && s.decoderInput != 0xFF)
    {
        if (bReceived || !packet->mSize)
        {
            if (packet->mSize || (bReceived = mDecoder->ReceivePacket(s.decoderInput, packet)))
            {
                DecoderInputFree(s.decoderInput, false);
                bReceived = true;
            }
        }
    }
    return bReceived;
}

void VoiceChat::Node::Decode(float fDeltaTime)
{
    const unsigned char numStreams = ((const VoiceChat::Transport*)(VoiceChat::Node::sTransport))->GetNumNodes();
    unsigned char i;
    bool bStarving = false;

    for (i = 0; i < numStreams; ++i)
    {
        ReceiveStream& stream = mReceiveStreams[i];
        if (stream.activated)
        {
            DecodeQueue(i, false);
            if (stream.bufferedData == 0.0f)
            {
                bStarving |= mReceiveStreams[i].decoderInput != 0xFF && VoiceChat::Node::sTransport->GetReceivePossible(mNodeID, i) &&
                             CalculateNumPackets(stream) == 0;
            }
        }
        if (stream.bufferedData != 0.0f)
        {
            stream.bufferedData -= fDeltaTime;
            if (stream.bufferedData < 0.0f)
            {
                stream.bufferedData = 0.0f;
            }
        }
    }

    const bool bWasReceiving = VoiceChat::Node::sTransport->IsConnectedReceive(mNodeID);
    const bool bDecoderEnabled = mDecoder->IsEnabled();
    VoiceChat::Node::sTransport->SetLocalNode(mNodeID, true, bDecoderEnabled, ((VoiceChat::Encoder*)mEncoder)->IsEnabled());
    if (bDecoderEnabled != bWasReceiving)
    {
        AudioPacket packet;
        packet.mDiscontinuity = true;
        packet.mData = 0;
        packet.mSize = 0;
        packet.mAppData = 0;
        for (unsigned char i = 0; i < numStreams; ++i)
        {
            Flush(mReceiveStreams[i], packet);
        }
    }

    if (bStarving || mDecoder->Update())
    {
        AudioPacket packet;
        packet.mDiscontinuity = true;
        packet.mData = 0;
        packet.mSize = 0;
        packet.mAppData = 0;
        for (i = 0; i < numStreams; ++i)
        {
            ReceiveStream& stream = mReceiveStreams[i];
            if (DecoderIsStarving(i, bStarving) && stream.activated)
            {
                ReceiveMetrics& metrics = VoiceChat::Node::sReceiveMetrics[i];
                const float fTime = VoiceChat::Node::sTime;
                ++metrics.starvedCount;
                metrics.starvedFrequency = (fTime - metrics.lastStarveTime + metrics.starvedFrequency) * 0.5f;
                metrics.lastStarveTime = fTime;
                metrics.receiveLatency = VoiceChat::Node::sReceiveBufferSize;
                UpdateReceiveStreamLatency(i);
                if (!stream.activated && CalculateNumPackets(stream) >= stream.numPackets)
                {
                    stream.activated = true;
                    stream.activationTime = GetTime();
                }
                mBufferUpdateTime = 1.0f;
                DecoderReceiveAudioPacket(i, &packet);
            }
        }
        if (bStarving)
        {
            mDecoder->Update();
        }
    }

    if (mBufferUpdateTime <= 0.0f)
    {
        for (unsigned char i = 0; i < numStreams; ++i)
        {
            if (VoiceChat::Node::sReceiveMetrics[i].activated)
            {
                UpdateReceiveStreamLatency(i);
            }
        }
        mBufferUpdateTime = 1.0f;
    }
    mBufferUpdateTime -= fDeltaTime;
}

const VoiceChat::Node::ReceiveStream& VoiceChat::Node::GetReceiveStream(unsigned char stream) const
{
    return mReceiveStreams[stream];
}

unsigned int VoiceChat::Node::CalculateNumPackets(const ReceiveStream& stream) const
{
    if (stream.writeIndex == stream.readIndex)
    {
        return stream.packet[stream.writeIndex].mAppData ? mMaxReceivePackets : 0;
    }
    if (stream.writeIndex > stream.readIndex)
    {
        return stream.writeIndex - stream.readIndex;
    }
    return stream.writeIndex + mMaxReceivePackets - stream.readIndex;
}

const VoiceChat::Node::SendMetrics& VoiceChat::Node::GetSendMetrics(unsigned char node)
{
    return VoiceChat::Node::sSendMetrics[node];
}

const VoiceChat::Node::ReceiveMetrics& VoiceChat::Node::GetReceiveMetrics(unsigned char node)
{
    return VoiceChat::Node::sReceiveMetrics[node];
}

float VoiceChat::Node::GetLastReceiveTime(unsigned char ucNode)
{
    return VoiceChat::Node::sReceiveMetrics[ucNode].lastReceiveTime;
}

namespace VoiceChat
{

void Node::Header::SendSetup(const Transport& transport, unsigned char node, unsigned char receiver,
                             bool send, unsigned short sequence)
{
    Reset();
    WriteBits(receiver == 0xff, 1);
    WriteBits(send ? 1 : 0, 1);
    WriteBits(sequence, 10);
    WriteBits(node, transport.GetNumNodesLog2());
    if (receiver == 0xff)
    {
        WriteBits(0, transport.GetNumNodes());
    }
    else
    {
        WriteBits(receiver, transport.GetNumNodesLog2());
    }
}

void Node::Header::SetReceiveNode(const Transport& transport, unsigned char node, bool receive)
{
    const unsigned int bit = mBits + node - transport.GetNumNodes();
    VoiceChat::SetBit(mBitmap, bit, receive);
}

bool Node::Header::GetReceiveNode(const Transport& transport, unsigned char node)
{
    switch (GetFormat())
    {
    case format_direct:
        return node == ReadBits(12 + transport.GetNumNodesLog2(), transport.GetNumNodesLog2());
    case format_relay:
        return VoiceChat::GetBit(mBitmap, 12 + transport.GetNumNodesLog2() + node);
    default:
        return false;
    }
}

unsigned int Node::Header::Write(NetPacketAudio* const pPacket) const
{
    const unsigned int nBytes = ((mBits + 7) / 8 * 8) / 8;
    pPacket->Write(mBitmap, nBytes);
    return nBytes;
}

bool Node::Header::Read(const Transport& transport, NetPacketAudio* const pPacket)
{
    Reset();
    if (pPacket->Read(mBitmap, 1) != 1)
    {
        return false;
    }
    const Format format = GetFormat();
    const unsigned int nBits = CalculateSize(transport, format);
    const unsigned int nBytes = ((nBits + 7) / 8 * 8) / 8 - 1;
    if (nBytes != pPacket->Read((char*)mBitmap + 1, nBytes))
    {
        return false;
    }
    mBits = nBits;
    return true;
}

unsigned char Node::Header::GetSendNodeID(const Transport& transport) const
{
    return (unsigned char)ReadBits(12, transport.GetNumNodesLog2());
}

unsigned char Node::Header::GetNumReceiveNodes(const Transport& transport) const
{
    switch (GetFormat())
    {
    case format_direct:
        return 1;
    case format_relay:
    {
        unsigned char numNodes = 0;
        const unsigned int headerOffset = transport.GetNumNodesLog2() + 1;
        for (unsigned char i = 0; i < transport.GetNumNodes(); ++i)
        {
            if (ReadBits(headerOffset + i, 1))
            {
                ++numNodes;
            }
        }
        return numNodes;
    }
    default:
        return 0;
    }
}

bool Node::Header::GetDiscontinuity() const
{
    return ReadBits(1, 1) != 0;
}

unsigned short Node::Header::GetSeqNum() const
{
    return (unsigned short)ReadBits(2, 10);
}

void Node::Header::Reset()
{
    memset(mBitmap, 0, mSize);
    mBits = 0;
}

void Node::Header::WriteBits(unsigned int value, unsigned char count)
{
    VoiceChat::SetBits(mBitmap, value, mBits, count);
    mBits += count;
}

unsigned int Node::Header::ReadBits(unsigned int bit, unsigned char count) const
{
    return VoiceChat::GetBits(mBitmap, bit, count);
}

Node::Header::Format Node::Header::GetFormat() const
{
    return (Format)(ReadBits(0, 1) + 1);
}

unsigned int Node::Header::CalculateSize(const Transport& transport, Format format) const
{
    const unsigned int fixedSize = 12 + transport.GetNumNodesLog2();
    switch (format)
    {
    case format_direct:
        return fixedSize + transport.GetNumNodesLog2();
    case format_relay:
        return fixedSize + transport.GetNumNodes();
    default:
        return 0;
    }
}

}

void VoiceChat::Node::SendAudioPacket(const AudioPacket* const packet)
{
    unsigned char node;
    Transport* transport = (Transport*)VoiceChat::Node::sTransport;
    const Transport::Method& method = transport->GetMethod();
    const unsigned char numNodes = transport->GetNumNodes();
    switch (method.GetType())
    {
    case Transport::Method::type_direct:
        for (node = 0; node < numNodes; ++node)
        {
            if (VoiceChat::Node::sTransport->GetSendPossible(mNodeID, node))
            {
                VoiceChat::Node::sWriteHeader.SendSetup((*(const VoiceChat::Transport*)VoiceChat::Node::sTransport), mNodeID, node, packet->mDiscontinuity, mSendSeq);
                SendAudioPacket(packet, &sWriteHeader, node, &mLastSendTime);
            }
        }
        ++mSendSeq;
        break;
    case Transport::Method::type_relay:
    {
        unsigned char receivers = 0;
        for (node = 0; node < numNodes; ++node)
        {
            if (VoiceChat::Node::sTransport->GetSendPossible(mNodeID, node))
            {
                ++receivers;
            }
        }
        const unsigned short sequence = mSendSeq++;
        SendAudioPacketPeerRelay(packet, mNodeID, numNodes, method.CalculateOptimalRelayNodes(receivers),
                   sequence, false, &mLastSendTime);
        break;
    }
    case Transport::Method::type_serverRelay:
    {
        const unsigned short sequence = mSendSeq++;
        VoiceChat::Node::sWriteHeader.SendSetup((*(const VoiceChat::Transport*)VoiceChat::Node::sTransport), mNodeID, 0xff, packet->mDiscontinuity, sequence);

        const float sendTime = GetTime();
        for (node = 0; node < numNodes; ++node)
        {
            const bool receive = VoiceChat::Node::sTransport->GetSendPossible(mNodeID, node);
            sWriteHeader.SetReceiveNode((*(const VoiceChat::Transport*)VoiceChat::Node::sTransport), node, receive);
            SendMetrics& metrics = VoiceChat::Node::sSendMetrics[node];
            ++metrics.sendCount;
            metrics.lastSendTime = sendTime;
        }
        SendAudioPacket(packet, &sWriteHeader, 0xff, &mLastSendTime);
        break;
    }
    default:
        break;
    }
    mSendSeq &= 0x3ff;
}

void VoiceChat::Node::SendAudioPacketPeerRelay(const AudioPacket* const packet, unsigned char first,
                           unsigned char numNodes, unsigned char maxRelayNodes,
                           unsigned short sequence, bool incoming, float* sendTime)
{
    unsigned char selected = 0xff;
    unsigned char node = first;
    unsigned char grouped = 0;
    for (unsigned char index = 0; index < numNodes; ++index)
    {
        const bool last = index == numNodes - 1;
        const bool receive = incoming ? VoiceChat::Node::sReadHeader.GetReceiveNode((*VoiceChat::Node::sTransport), node)
                                      : VoiceChat::Node::sTransport->GetSendPossible(first, node);
        bool handle;
        if (!receive)
        {
            handle = last && selected != 0xff;
        }
        else if (selected == 0xff)
        {
            VoiceChat::Node::sWriteHeader.SendSetup((*VoiceChat::Node::sTransport), first, 0xff, packet->mDiscontinuity, sequence);
            for (unsigned char i = 0; i < numNodes; ++i)
            {
                VoiceChat::Node::sWriteHeader.SetReceiveNode((*VoiceChat::Node::sTransport), i, node == i);
            }
            selected = node;
            grouped = 0;
            handle = last;
        }
        else
        {
            handle = true;
        }
        if (handle)
        {
            VoiceChat::Node::sWriteHeader.SetReceiveNode((*VoiceChat::Node::sTransport), node, receive);
            if (++grouped == maxRelayNodes || last)
            {
                SendAudioPacket(packet, &VoiceChat::Node::sWriteHeader, selected, sendTime);
                selected = 0xff;
            }
        }
        if (++node == numNodes)
        {
            node = 0;
        }
    }
}

bool VoiceChat::Node::SendAudioPacket(const AudioPacket* const audio, const Header* const  ,
                                       unsigned char destination, float* const sendTime)
{
    VoiceChat::Node::SendMetrics* metrics = destination == 0xff ? 0
        : &((VoiceChat::Node::SendMetrics*)VoiceChat::Node::sSendMetrics)[destination];
    NetPacket* packet = (NetPacket*)VoiceChat::NetPacketAudio::Alloc();
    if (packet)
    {
        VoiceChat::NetPacketAudio wrapper(packet);
        const unsigned int headerBytes = VoiceChat::Node::sWriteHeader.Write(&wrapper);
        const unsigned int bytes = audio->mSize ? wrapper.Write(
            audio->mData, audio->mSize) : 0;
        VoiceChat::NetPacketAudio::Send(&wrapper, destination, headerBytes);
        if (sendTime)
        {
            *sendTime = VoiceChat::Node::GetTime();
        }
        if (metrics)
        {
            if (sendTime)
            {
                if (*sendTime > metrics->lastSendTimeDirect)
                {
                    metrics->lastSendInterval = *sendTime - metrics->lastSendTimeDirect;
                    metrics->bandwidth = (float)bytes * 0.0078125f / metrics->lastSendInterval;
                }
                else
                {
                    metrics->bandwidth = (float)bytes * 0.0078125f / metrics->lastSendInterval + metrics->bandwidth;
                }
                metrics->lastSendTime = *sendTime;
                metrics->lastSendTimeDirect = *sendTime;
            }
            ++metrics->sendCountDirect;
            ++metrics->sendCount;
        }
        return true;
    }
    if (metrics)
    {
        ++metrics->droppedCount;
    }
    return false;
}

void VoiceChat::Node::RelayAudioPacket(const AudioPacket* const packet, unsigned char node,
                                        unsigned short sequence)
{
    VoiceChat::Transport* transport = (VoiceChat::Transport*)VoiceChat::Node::sTransport;
    const VoiceChat::Transport::Method& method = transport->GetMethod();
    switch (method.GetType())
    {
    case VoiceChat::Transport::Method::type_relay:
        SendAudioPacketPeerRelay(packet, node, transport->GetNumNodes(), method.GetNumRelayNodes(),
                   sequence, true, 0);
        break;
    case VoiceChat::Transport::Method::type_serverRelay:
    {
        const unsigned char numNodes = transport->GetNumNodes();
        for (unsigned char i = 0; i < numNodes; ++i)
        {
            if (VoiceChat::Node::sReadHeader.GetReceiveNode((*(const VoiceChat::Transport*)VoiceChat::Node::sTransport), i))
            {
                VoiceChat::Node::sWriteHeader.SendSetup((*(const VoiceChat::Transport*)VoiceChat::Node::sTransport), node, i, packet->mDiscontinuity, sequence);
                SendAudioPacket(packet, &VoiceChat::Node::sWriteHeader, i, 0);
            }
        }
        break;
    }
    }
}

namespace VoiceChat
{

void Node::RepeatLastPacket(unsigned char stream)
{
    ReceiveStream& receive = mReceiveStreams[stream];
    if (!receive.lastPacketSize)
    {
        return;
    }
    const int previous = receive.readIndex ? receive.readIndex - 1 : mMaxReceivePackets - 1;
    AudioPacket& packet = receive.packet[previous];
    if (packet.mAppData)
    {
        return;
    }
    const bool different = &receive.packet[receive.writeIndex] != &packet;
    packet.mSize = receive.lastPacketSize;
    ReceiveAudioPacket(stream, &packet);
    if (different)
    {
        packet.mSize = 0;
    }
    DecodeQueue(stream, true);
}

void Node::DecodeQueue(unsigned char stream, bool force)
{
    ReceiveStream& receive = mReceiveStreams[stream];
    if (!receive.activated && CalculateNumPackets(receive) < receive.numPackets && !force)
    {
        return;
    }

    AudioPacket* packet = &receive.packet[receive.readIndex];
    const float timePerByte = mEncoderPacketSizeSec / (float)(int)mEncoder->GetMaxOutputPacketSizeBytes();
    const bool connected = ((Transport*)VoiceChat::Node::sTransport)->GetReceivePossible(mNodeID, stream);
    if (!connected && receive.activated)
    {
        AudioPacket discontinuity;
        discontinuity.mDiscontinuity = true;
        discontinuity.mData = 0;
        discontinuity.mSize = 0;
        discontinuity.mAppData = 0;
        DecoderReceiveAudioPacket(stream, &discontinuity);
    }
    while (packet->mAppData)
    {
        if (connected && !DecoderReceiveAudioPacket(stream, packet))
        {
            return;
        }
        if (force)
        {
            receive.activated = true;
            receive.starving = connected;
        }
        else if (connected)
        {
            receive.activated = !packet->mDiscontinuity;
            receive.starving = false;
            receive.lastPacketSize = packet->mSize;
            receive.bufferedData += (float)(int)packet->mSize * timePerByte;
        }
        packet->mAppData = 0;
        packet->mSize = 0;
        if (++receive.readIndex == mMaxReceivePackets)
        {
            receive.readIndex = 0;
        }
        packet = &receive.packet[receive.readIndex];
    }
}

bool Node::ReceiveAudioPacket(unsigned char stream, const AudioPacket* packet)
{
    unsigned int copied = 0;
    if (packet->mSize)
    {
        mLastReceiveTime = Node::GetTime();
    }
    bool more;
    do
    {
        Node::ReceiveStream& receive = mReceiveStreams[stream];
        AudioPacket& slot = receive.packet[receive.writeIndex];
        DecodeQueue(stream, false);
        if (slot.mAppData)
        {
            AudioPacket discontinuity;
            discontinuity.mDiscontinuity = true;
            discontinuity.mAppData = 0;
            discontinuity.mData = 0;
            discontinuity.mSize = 0;
            Flush(receive, discontinuity);
            return false;
        }
        unsigned int size = packet->mSize - copied;
        const unsigned int remaining = mMaxReceiveSize - slot.mSize;
        if (size > remaining)
        {
            size = remaining;
        }
        if (size)
        {
            void* dst = (unsigned char*)slot.mData + slot.mSize;
            const void* src = (const unsigned char*)packet->mData + copied;
            if (src != dst)
            {
                memcpy(dst, src, size);
            }
        }
        slot.mSize += size;
        copied += size;
        more = copied < packet->mSize;
        slot.mDiscontinuity = !more && packet->mDiscontinuity;
        if (slot.mSize == mMaxReceiveSize || slot.mDiscontinuity)
        {
            slot.mAppData = this;
            if (++receive.writeIndex == mMaxReceivePackets)
            {
                receive.writeIndex = 0;
            }
            if (slot.mDiscontinuity)
            {
                receive.activated = true;
            }
            DecodeQueue(stream, false);
        }
    } while (more);
    return true;
}

unsigned char Node::DecoderInputAlloc(unsigned char stream)
{
    ReceiveStream* const streams = mReceiveStreams;
    ReceiveStream& receive = streams[stream];
    const unsigned char count = ((const VoiceChat::Transport*)(VoiceChat::Node::sTransport))->GetNumNodes();
    if (mNumDecoderInputs == count)
    {
        mAllocatedInputs[stream] = stream;
        receive.decoderInput = stream;
        return stream;
    }

    unsigned char oldest = 0xff;
    float oldestTime = FLT_MAX;
    for (unsigned char input = 0; input < mNumDecoderInputs; ++input)
    {
        const unsigned char owner = mAllocatedInputs[input];
        if (owner == 0xff)
        {
            mAllocatedInputs[input] = stream;
            receive.decoderInput = input;
            return input;
        }
        if (oldestTime > streams[owner].activationTime)
        {
            oldestTime = streams[owner].activationTime;
            oldest = input;
        }
    }
    DecoderInputFree(oldest, true);
    mAllocatedInputs[oldest] = stream;
    receive.decoderInput = oldest;
    return oldest;
}

void Node::DecoderInputFree(unsigned char input, bool flush)
{
    if (mNumDecoderInputs == ((const VoiceChat::Transport*)(VoiceChat::Node::sTransport))->GetNumNodes())
    {
        return;
    }
    unsigned char& owner = mAllocatedInputs[input];
    ReceiveStream& receive = mReceiveStreams[owner];
    if (flush)
    {
        AudioPacket packet;
        packet.mDiscontinuity = true;
        packet.mData = 0;
        packet.mSize = 0;
        packet.mAppData = 0;
        Flush(receive, packet);
    }
    else
    {
        receive.decoderInput = 0xff;
        owner = 0xff;
    }
}

bool Node::DecoderIsStarving(unsigned char stream, bool force)
{
    const unsigned char input = mReceiveStreams[stream].decoderInput;
    if (input == 0xff)
    {
        return false;
    }
    return mDecoder->IsStarving(input, force);
}
}

unsigned char VoiceChat::Node::GetID() const
{
    return mNodeID;
}

VoiceChat::Encoder& VoiceChat::Node::GetEncoder() const
{
    return *mEncoder;
}

VoiceChat::Decoder& VoiceChat::Node::GetDecoder() const
{
    return *mDecoder;
}

bool VoiceChat::Node::IsOpenStatic()
{
    return VoiceChat::Node::sTransport != 0;
}

void VoiceChat::Node::Update(float fDeltaTime)
{
    void* pAppPacket;
    while ((pAppPacket = NetPacketAudio::Receive()) != 0)
    {
        NetPacketAudio kAudio(pAppPacket);
        if (VoiceChat::Node::sReadHeader.Read(*VoiceChat::Node::sTransport, &kAudio))
        {
            const unsigned short uSeq = VoiceChat::Node::sReadHeader.GetSeqNum();
            const unsigned char uID = VoiceChat::Node::sReadHeader.GetSendNodeID(*VoiceChat::Node::sTransport);
            ReceiveMetrics& rm = VoiceChat::Node::sReceiveMetrics[uID];
            const bool bDiscontinuity = VoiceChat::Node::sReadHeader.GetDiscontinuity();
            unsigned short uReceiveSeq = rm.receiveSeq;

            if (!(uSeq < uReceiveSeq
                  && uSeq - uReceiveSeq + 1023 >= (int)VoiceChat::Node::sSeqNumVariance
                  && rm.activated))
            {
                unsigned short uDropped = rm.activated
                    ? (unsigned short)(uSeq - uReceiveSeq - 1) : 0;

                AudioPacket kPacket;
                unsigned int uiSize = 0xFFFFFFFF;
                kPacket.mData = kAudio.Read(uiSize);
                kPacket.mSize = uiSize;
                kPacket.mAppData = 0;
                kPacket.mDiscontinuity = bDiscontinuity;

                if (uDropped)
                {
                    ++rm.outOfOrderCount;
                    if (uDropped > VoiceChat::Node::sRepeatMax)
                    {
                        uDropped = VoiceChat::Node::sRepeatMax;
                    }
                }

                if (ReceiveAudioPacketAllLocalNodes(uID, &kPacket, bDiscontinuity, uDropped))
                {
                    RelayAudioPacket(&kPacket, uID, uSeq);
                }

                if (rm.activated)
                {
                    const float fInterval = sTime - rm.lastReceiveTime;
                    if (fInterval != 0.0f)
                    {
                        if (fInterval > rm.receiveLatency)
                        {
                            rm.receiveLatency = rm.receiveLatency * 0.5f + fInterval * 0.5f;
                        }
                        else
                        {
                            rm.receiveLatency = rm.receiveLatency * 0.99f + fInterval * 0.01f;
                        }
                    }
                }

                rm.lastPacketSize = uiSize;
                rm.activated = !bDiscontinuity;
            }

            rm.receiveSeq = uSeq;
            rm.lastReceiveTime = sTime;
        }
        NetPacketAudio::Free(pAppPacket);
    }

    for (PblList<VoiceChat::Node>::Itor itor(sList); itor; ++itor)
    {
        VoiceChat::Node::sSendMetrics[itor->GetID()].bandwidth = 0.0f;
        if (itor->IsOpen())
        {
            itor->Send();
            itor->Decode(fDeltaTime);
        }
    }

    const unsigned char uNodes = VoiceChat::Node::sTransport->GetNumNodes();
    for (unsigned char i = 0; i < uNodes; ++i)
    {
        ReceiveMetrics& rm = VoiceChat::Node::sReceiveMetrics[i];
        if (rm.activated && sTime - rm.lastReceiveTime > VoiceChat::Node::sReceiveBufferSize)
        {
            rm.activated = false;

            AudioPacket kSilence;
            kSilence.mDiscontinuity = true;
            kSilence.mData = 0;
            kSilence.mSize = 0;
            kSilence.mAppData = 0;
            for (PblList<VoiceChat::Node>::Itor itor(sList); itor; ++itor)
            {
                itor->ReceiveAudioPacket(i, &kSilence);
            }
        }

        SendMetrics& sm = VoiceChat::Node::sSendMetrics[i];
        sm.bandwidthAverage = sm.bandwidth * (1.0f - 0.9f) + sm.bandwidthAverage * 0.9f;
    }

    sTime += fDeltaTime;
}

unsigned char __cdecl VoiceChat::Node::ReceiveAudioPacketAllLocalNodes(unsigned char uID,
                           const VoiceChat::AudioPacket* pPacket,
                           bool  , unsigned short uDropped)
{
    unsigned char uRemaining = VoiceChat::Node::sReadHeader.GetNumReceiveNodes((*VoiceChat::Node::sTransport));
    for (PblList<VoiceChat::Node>::Itor itor(sList); itor; ++itor)
    {
        unsigned char uNodeID = itor->GetID();
        if (!VoiceChat::Node::sReadHeader.GetReceiveNode((*VoiceChat::Node::sTransport), uNodeID))
        {
            continue;
        }
        VoiceChat::Transport* pTransport = VoiceChat::Node::sTransport;
        if (pTransport->GetReceivePossible(uNodeID, uID))
        {
            if (!VoiceChat::Node::sSkipDropped)
            {
                for (unsigned short i = uDropped; i != 0; --i)
                {
                    itor->RepeatLastPacket(uID);
                }
            }
            itor->ReceiveAudioPacket(uID, pPacket);
        }
        if (VoiceChat::Node::sReadHeader.GetFormat() == VoiceChat::Node::Header::format_relay)
        {
            VoiceChat::Node::sReadHeader.SetReceiveNode((*VoiceChat::Node::sTransport), uNodeID, false);
        }
        --uRemaining;
    }
    return uRemaining;
}
