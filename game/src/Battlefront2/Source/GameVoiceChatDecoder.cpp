#include <new>
#include <string.h>

#include "SoundFL/source/sndsampleinfo.h"
#include "SoundFL/source/sndstreamgsmdecoder.h"
#include "SoundFL/source/sndstreamnode.h"
#include "SoundFL/source/sndstreamsourceproducer.h"
#include "SoundFL/source/win/snddsbufferrenderer.h"
#include "SoundFL/source/win/sndsoftoutput.h"
#include "SoundFL/source/win/sndstreamauxrenderer.h"
#include "GameVoiceChatDecoder.h"
#include "VoiceChatNode.h"

#include "SoundFL/source/sndstreammixer.h"

bool VoiceChat::Decoder::Open(unsigned int playbackDevice, float fPacketMs, unsigned int minBuffers, unsigned int iSlots)
{
    return ((GameVoiceChat::Decoder*)this)->Open(playbackDevice, fPacketMs, minBuffers, iSlots);
}

void VoiceChat::Decoder::Close()
{
    ((GameVoiceChat::Decoder*)this)->Close();
}

void VoiceChat::Decoder::Stop()
{
    ((GameVoiceChat::Decoder*)this)->Stop();
}

VoiceChat::Decoder::Decoder()
    : mAppData(0)
{
}

GameVoiceChat::Decoder::Decoder()
    : mProducers(0),
      mDecoders(0)
{
    mPlaying = false;
    mEnabled = false;
    mProducerPackets = 0;
    mDecoderBuffer = 0;
    mDecoderPackets = 0;
    mMixerAccBuffer = 0;
    mMixerOutBuffer = 0;
    mMixerPackets = 0;
    mMixerConnections = 0;
    mMixerPacketIO = 0;
    mMixerBufferOffsets = 0;
    mNumInputStreams = 0;
    mNumBuffers = 0;
    mRenderDeviceIndex = 0;
}

GameVoiceChat::Decoder::~Decoder()
{
}

namespace VoiceChat
{
void* Alloc(unsigned int uiSize);
}
namespace VoiceChat
{
void Free(void* pBlock);
}
namespace GameVoiceChat
{
unsigned int CalculatePlayCaptureBufferSizeSamples(float fMilliseconds);
}
namespace GameVoiceChat
{
unsigned int CalculateEncodedPacketSize(unsigned int uiSamples);
}

void GameVoiceChat::Decoder::FreeBuffers()
{
    VoiceChat::Free(mProducers);

    mProducers = 0;
    mDecoders = 0;
    mProducerPackets = 0;
    mDecoderBuffer = 0;
    mDecoderPackets = 0;
    mMixerAccBuffer = 0;
    mMixerOutBuffer = 0;
    mMixerPackets = 0;
    mMixerConnections = 0;
    mMixerPacketIO = 0;
    mMixerBufferOffsets = 0;
}

bool GameVoiceChat::Decoder::IsPlaying()
{
    return mPlaying;
}

void GameVoiceChat::Decoder::Flush()
{
    if (mDecoders == 0)
    {
        return;
    }

    for (unsigned int i = 0; i < mNumInputStreams; ++i)
    {
        mDecoders[i].Flush();
    }

    mMixer.Flush();

    mAuxRenderer.Snd::DSBufferRenderer::Flush();
}

void GameVoiceChat::Decoder::Stop()
{
    Flush();

    for (unsigned int i = 0; i < mNumInputStreams; ++i)
    {
        mDecoders[i].Stop();
    }

    mMixer.Stop();
    mAuxRenderer.Snd::SourceTransport::Stop();

    mPlaying = false;
}

void GameVoiceChat::Decoder::Close()
{

    for (unsigned int i = 0; i < mNumInputStreams; ++i)
    {
        mDecoders[i].Connect(0, 0);
        mMixer.StreamNodeSinkNInput::Connect(0, 0, i);
    }

    mAuxRenderer.Connect(0, 0);

    if (IsPlaying())
    {
        Stop();
    }

    mAuxRenderer.Close();

    mMixer.Snd::StreamSourceProducer::SetPackets(0, 0, 0);
    mMixer.SetMixBuffer(0);
    mMixer.StreamNodeSinkNInput::SetConnectionArray(0, 0);
    mMixer.SetPacketArray(0, 0);

    SetProducers(0, 0);

    for (unsigned int i = 0; i < mNumInputStreams; ++i)
    {
        mProducers[i].~StreamSourceProducer();
        mDecoders[i].~StreamGSMDecoder();
        mMixerPacketIO[i].~StreamPacketIO();
    }

    mDecoders = 0;
    FreeBuffers();
    mPlaying = false;
    mEnabled = false;
    mNumBuffers = 0;
    mAppData = 0;
}

bool GameVoiceChat::Decoder::Open(unsigned int playbackDevice, float fPacketMs, unsigned int minBuffers, unsigned int iSlots)
{
    const unsigned int uiSlots = (unsigned int)iSlots;

    const unsigned int uiSamples = GameVoiceChat::CalculatePlayCaptureBufferSizeSamples(fPacketMs);
    const unsigned int uiPacket = GameVoiceChat::CalculateEncodedPacketSize(uiSamples);

    const unsigned int uiSamples4 = (uiSamples * 4u + 3u) & 0xFFFFFFFCu;
    const unsigned int uiSamples2 = uiSamples * 2u;
    const unsigned int uiAligned2 = (uiSamples2 + 3u) & 0xFFFFFFFCu;

    const unsigned int uiSize = (uiAligned2 + 0x330u) * uiSlots + 0x3Cu
                              + uiSamples4 + uiAligned2 * 2u;

    char* const pBlock = (char*)VoiceChat::Alloc(uiSize);
    mProducers = (Snd::StreamSourceProducer*)pBlock;
    if (pBlock == 0)
    {
        return false;
    }

    const unsigned int uiSlots24 = uiSlots * 24u;
    char* p = pBlock + uiSlots24;
    mProducerPackets = (Snd::StreamPacket*)p;
    p += uiSlots24;
    mDecoders = (Snd::StreamGSMDecoder*)p;
    p = (char*)(((unsigned int)(p + uiSlots * 0x2D4u) + 3u) & 0xFFFFFFFCu);
    mDecoderBuffer = (unsigned char*)p;
    p += uiAligned2 * uiSlots;
    mDecoderPackets = (Snd::StreamPacket*)p;
    p += uiSlots24;
    mMixerConnections = (Snd::StreamNodeConnection*)p;
    p += uiSlots * 8u;
    mMixerPacketIO = (Snd::StreamPacketIO*)p;
    p += uiSlots * 8u;
    mMixerBufferOffsets = (unsigned int*)p;
    p = (char*)(((unsigned int)(p + uiSlots * 4u) + 3u) & 0xFFFFFFFCu);
    mMixerAccBuffer = (int*)p;
    p += uiSamples4;
    mMixerPackets = (Snd::StreamPacket*)p;
    p = (char*)(((unsigned int)(p + 0x33u)) & 0xFFFFFFFCu);
    mMixerOutBuffer = (short*)p;

    for (unsigned int i = 0; i < uiSlots; ++i)
    {
        ::new (&mProducers[i]) Snd::StreamSourceProducer();
        ::new (&mProducerPackets[i]) Snd::StreamPacket();
        ::new (&mDecoders[i]) Snd::StreamGSMDecoder();
        ::new (&mDecoderPackets[i]) Snd::StreamPacket();
        ::new (&mMixerConnections[i]) Snd::StreamPacket();
        ::new (&mMixerPacketIO[i]) Snd::StreamPacketIO;
    }

    for (unsigned int i = 0; i < 2; ++i)
    {
        ::new (&mMixerPackets[i]) Snd::StreamPacket();
    }

    for (unsigned int i = 0; i < uiSlots; ++i)
    {
        *(unsigned int*)&mProducerPackets[i].mBuffer = 1;
        mProducers[i].SetPackets(uiPacket, &mProducerPackets[i], 1);
        *(unsigned int*)&mProducerPackets[i].mBuffer = 0;

        mDecoderPackets[i].mBuffer = mDecoderBuffer + i * uiAligned2;
        mDecoders[i].SetPackets(uiSamples2, &mDecoderPackets[i], 1);

        mMixerBufferOffsets[i] = 0;
    }

    for (unsigned int i = 0; i < 2; ++i)
    {
        mMixerPackets[i].mBuffer = (char*)mMixerOutBuffer + i * uiAligned2;
    }

    SetProducers(mProducers, uiSlots);

    mMixer.Snd::StreamSourceProducer::SetPackets(uiSamples2, mMixerPackets, 2);
    mMixer.SetMixBuffer(mMixerAccBuffer);
    mMixer.StreamNodeSinkNInput::SetConnectionArray(mMixerConnections, uiSlots);
    mMixer.SetPacketArray(mMixerPacketIO, mMixerBufferOffsets);
    mMixer.SetSynchronizedMixing(true);
    mMixer.SetConstantOutputPacketSize(true);
    mMixer.SetLastPacketInfo(0);

    Snd::StreamFormat cFormat(Snd::SampleInfo::format_PCM16, 0x1F40u, 1);

    if (!mAuxRenderer.Open(0xFF, cFormat, 200.0f))
    {
        FreeBuffers();
        return false;
    }

    for (unsigned int i = 0; i < uiSlots; ++i)
    {
        mDecoders[i].Connect(this, i);
        mMixer.StreamNodeSinkNInput::Connect(&mDecoders[i], 0, i);
    }

    mAuxRenderer.Connect(&mMixer, 0);

    mAuxRenderer.SetLowTideMark(1.0f);

    mNumInputStreams = uiSlots;
    mRenderDeviceIndex = 0xFF;
    mPlaying = false;
    mEnabled = true;
    mNumBuffers = 2;
    mAppData = this;

    return true;
}

void GameVoiceChat::Decoder::Play()
{
    for (unsigned int i = 0; i < mNumInputStreams; ++i)
    {
        mDecoders[i].Play(true);
    }

    mMixer.Play(true);
    mAuxRenderer.Snd::StreamNode::Play(true);

    mPlaying = true;
}

bool GameVoiceChat::Decoder::IsEnabled()
{
    return mPlaying && IsEnabled(mRenderDeviceIndex);
}

bool GameVoiceChat::Decoder::IsEnabled(unsigned int  )
{
    return mAuxRenderer.GetPlayState()
        != Snd::SourceTransport::playState_stopped;
}

bool GameVoiceChat::Decoder::Update()
{
    const bool bEnabled = IsEnabled(mRenderDeviceIndex);
    if (mEnabled != bEnabled)
    {
        mEnabled = bEnabled;
        return true;
    }

    mMixer.Update();
    return mAuxRenderer.Snd::StreamNode::IsStarving();
}

void VoiceChat::Decoder::Play()
{
    ((GameVoiceChat::Decoder*)this)->Play();
}

bool VoiceChat::Decoder::IsEnabled()
{
    return ((GameVoiceChat::Decoder*)this)->IsEnabled();
}

bool VoiceChat::Decoder::Update()
{
    return ((GameVoiceChat::Decoder*)this)->Update();
}

namespace GameVoiceChat
{

bool Decoder::ReceivePacket(unsigned int uiInput, const VoiceChat::AudioPacket* pPacket)
{
    if (pPacket->mSize)
    {
        if (mDecoders[uiInput].GetNumQueuedPackets() < 1)
        {
            Snd::StreamPacket* pOutput = ((Snd::StreamSourceNProducer*)this)->GetReadPacket(uiInput);
            if (pOutput)
            {
                pOutput->mBuffer = pPacket->mData;
                ((Snd::StreamSourceNProducer*)this)->PacketComplete(pOutput, pPacket->mSize,
                                160 * (pPacket->mSize / 33u), false,
                                pPacket->mDiscontinuity, 0, uiInput);
                mDecoders[uiInput].Update();
                mMixer.Update();
                return true;
            }
        }
    }
    else if (pPacket->mDiscontinuity)
    {
        mDecoders[uiInput].Flush();
        mMixer.Discontinuity(uiInput, true);
        return true;
    }
    return false;
}
}

namespace GameVoiceChat
{

bool Decoder::IsStarving(unsigned int uiInput, bool bForce)
{
    return (bForce || (mAuxRenderer.GetPlayState() == 1 && mAuxRenderer.IsStarving())) &&
           !mMixer.IsMixed(uiInput);
}
}

bool VoiceChat::Decoder::ReceivePacket(unsigned int input, const AudioPacket* packet)
{
    return ((GameVoiceChat::Decoder*)this)->ReceivePacket(input, packet);
}

bool VoiceChat::Decoder::IsStarving(unsigned int input, bool force)
{
    return ((GameVoiceChat::Decoder*)this)->IsStarving(input, force);
}

void GameVoiceChat::Decoder::SetGain(float fGain, unsigned int uiOutput)
{
    if (uiOutput == 0)
    {
        mMixer.SetOutputGain(fGain);
    }

    mRenderGain[uiOutput] = fGain;
}

float GameVoiceChat::Decoder::GetGain(unsigned int uiOutput) const
{
    return mRenderGain[uiOutput];
}

unsigned int GameVoiceChat::Decoder::GetNumOutputs() const
{
    return 1;
}

void VoiceChat::Decoder::SetGain(float fGain, unsigned int uiOutput)
{
    ((GameVoiceChat::Decoder*)this)->SetGain(fGain, uiOutput);
}

float VoiceChat::Decoder::GetGain(unsigned int uiOutput) const
{
    return ((const GameVoiceChat::Decoder*)this)->GetGain(uiOutput);
}

unsigned int VoiceChat::Decoder::GetNumOutputs() const
{
    return ((const GameVoiceChat::Decoder*)this)->GetNumOutputs();
}
