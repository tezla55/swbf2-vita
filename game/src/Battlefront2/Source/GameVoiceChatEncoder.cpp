#include <new>
#include "SoundFL/source/sndsampleinfo.h"
#include "SoundFL/source/sndstreamformat.h"
#include "SoundFL/source/sndstreampacket.h"
#include "SoundFL/source/sndstreamagc.h"
#include "SoundFL/source/sndstreamgsmencoder.h"
#include "SoundFL/source/sndstreamvad.h"
#include "SoundFL/source/win/sndstreamcapturesource.h"
#include "GameVoiceChatEncoder.h"
#include "GameVoiceChatNode.h"
#include "VoiceChatNode.h"

#include "SoundFL/source/sndsourcetransport.h"
#include "GameVoiceChat.h"
#include "GameVoiceChatTransport.h"

#include "SoundFL/source/sndstreamcodec.h"

namespace GameVoiceChat
{
unsigned int CalculatePlayCaptureBufferSizeSamples(float fMilliseconds);
}
namespace GameVoiceChat
{
unsigned int CalculateEncodedPacketSize(unsigned int uiSamples);
}

namespace VoiceChat
{
void* Alloc(unsigned int uiSize);
}
namespace VoiceChat
{
void Free(void* pBlock);
}

namespace Snd
{

}

bool GameVoiceChat::Encoder::Open(unsigned int captureDeviceIndex, float fMaxPacketMs, unsigned int minBuffers)
{

    float fMs = fMaxPacketMs;
    if (200.0f > fMs)
    {
        fMs = 200.0f;
    }

    const unsigned int uiSamples = GameVoiceChat::CalculatePlayCaptureBufferSizeSamples(fMs);
    const unsigned int uiFrameBytes = uiSamples * 2u;
    const unsigned int uiAlignedFrame = (uiFrameBytes + 3u) & ~3u;
    const unsigned int uiEncodedBytes = GameVoiceChat::CalculateEncodedPacketSize(uiSamples);
    const unsigned int uiAlignedEncoded = (uiEncodedBytes + 3u) & ~3u;

    mCaptureBuffer = (unsigned char*)VoiceChat::Alloc(uiAlignedEncoded + (uiAlignedFrame + 0x2Eu) * 2u);

    if (!mCaptureBuffer)
    {
        return false;
    }

    unsigned char* pCursor = (unsigned char*)(((unsigned long)mCaptureBuffer + 3u) & ~3u);
    mEncoderBuffer = pCursor + uiAlignedFrame * 2u;
    mCapturePackets = (Snd::StreamPacket*)(mEncoderBuffer + uiAlignedEncoded);
    mEncoderPackets = mCapturePackets + 2;
    mAudioPacket = (VoiceChat::AudioPacket*)(mEncoderPackets + 1);

    unsigned int i = 0;
    do
    {
        ::new (&mCapturePackets[i]) Snd::StreamPacket();
        mCapturePackets[i].mBuffer = pCursor;
        pCursor += uiAlignedFrame;
        ++i;
    } while (i < 2);

    ::new (mEncoderPackets) Snd::StreamPacket();
    mEncoderPackets->mBuffer = mEncoderBuffer;

    VoiceChat::AudioPacket* pAudioPacket = mAudioPacket;
    pAudioPacket->mDiscontinuity = false;
    pAudioPacket->mData = 0;
    pAudioPacket->mSize = 0;
    pAudioPacket->mAppData = 0;

    Snd::StreamFormat cFormat(Snd::SampleInfo::format_PCM16, 8000, 1);

    if (!mSource.Open(0xFF, cFormat, uiFrameBytes, 2, mCapturePackets))
    {

        FreeBuffers();
        return false;
    }

    mEncoder.SetPackets(uiEncodedBytes, mEncoderPackets, 1);

    mEncoder.Connect(&mVAD, 0);
    mVAD.Connect(&mAGC, 0);
    mAGC.Connect(&mSource, 0);
    mAudioPacketIndex = 0;
    mSourceDeviceIndex = 0xFF;
    mPacketSizeMs = fMs;
    mPacketSizeBytes = uiEncodedBytes;
    mAppData = this;
    mNumBuffers = 2;

    SetGain(1.0f);
    return true;
}

void GameVoiceChat::Encoder::FreeBuffers()
{
    VoiceChat::Free(mCaptureBuffer);

    mCaptureBuffer = 0;
    mCapturePackets = 0;
    mEncoderBuffer = 0;
    mEncoderPackets = 0;
    mAudioPacket = 0;
}

void GameVoiceChat::Encoder::Close()
{
    mEncoder.Connect(0, 0);
    mVAD.Connect(0, 0);
    mAGC.Connect(0, 0);

    if (IsPlaying())
    {
        Stop();
    }

    if (mAudioPacket->mAppData != 0)
    {
        FreeAudioPacket(mAudioPacket);
    }

    FreeBuffers();

    mPacketSizeMs = 0.0f;
    mPacketSizeBytes = 0;
    mAudioPacketIndex = 0;
    mSourceDeviceIndex = 0;
    mSourceGain = 0.0f;
    mAppData = 0;
    mNumBuffers = 0;

    mSource.Close();
}

void GameVoiceChat::Encoder::FreeAudioPacket(VoiceChat::AudioPacket* packet)
{

    ((Snd::StreamPacket*)packet->mAppData)->Unlock();

    packet->mDiscontinuity = false;
    packet->mData = 0;
    packet->mSize = 0;
    packet->mAppData = 0;
}

void GameVoiceChat::Encoder::Flush()
{

    mSource.Flush(false);
    mAGC.Flush();
    mVAD.Flush();
    mEncoder.Flush();
}

void GameVoiceChat::Encoder::Stop()
{
    Flush();

    mSource.Stop();
    mAGC.Stop();
    mVAD.Stop();
    mEncoder.Stop();

    mPlaying = false;
}

bool GameVoiceChat::Encoder::IsPlaying()
{
    return mPlaying;
}

void GameVoiceChat::Encoder::SetGain(float fGain)
{
    mSourceGain = fGain;
}

unsigned int GameVoiceChat::Encoder::GetMaxOutputPacketSizeBytes() const
{
    return mPacketSizeBytes;
}

float GameVoiceChat::Encoder::GetMaxOutputPacketSizeMs() const
{
    return mPacketSizeMs;
}

bool VoiceChat::Encoder::Open(unsigned int captureDeviceIndex, float minBufferSizeMs, unsigned int minBuffers)
{
    return ((GameVoiceChat::Encoder*)this)->Open(captureDeviceIndex, minBufferSizeMs, minBuffers);
}

void VoiceChat::Encoder::Close()
{
    ((GameVoiceChat::Encoder*)this)->Close();
}

void VoiceChat::Encoder::Stop()
{
    ((GameVoiceChat::Encoder*)this)->Stop();
}

unsigned int VoiceChat::Encoder::GetMaxOutputPacketSizeBytes() const
{
    return ((const GameVoiceChat::Encoder*)this)->GetMaxOutputPacketSizeBytes();
}

float VoiceChat::Encoder::GetMaxOutputPacketSizeMs() const
{
    return ((const GameVoiceChat::Encoder*)this)->GetMaxOutputPacketSizeMs();
}

namespace Snd
{

}

VoiceChat::Encoder::Encoder()
    : mAppData(0)
{
}

GameVoiceChat::Encoder::Encoder()
{
    mPlaying = false;
    mPacketSizeMs = 0.0f;
    mPacketSizeBytes = 0;
    mSourceGain = 0.0f;
    mNumBuffers = 0;
    mCaptureBuffer = 0;
    mCapturePackets = 0;
    mEncoderBuffer = 0;
    mEncoderPackets = 0;
    mAudioPacket = 0;
    mAudioPacketIndex = 0;
    mSourceDeviceIndex = 0;
}

GameVoiceChat::Encoder::~Encoder()
{
}

namespace GameVoiceChat
{
bool IsSuspended();
}
namespace GameVoiceChat
{
bool IsBanned();
}

bool GameVoiceChat::Encoder::IsEnabled()
{
    return mPlaying
        && mSource.GetPlayState()
               != Snd::SourceTransport::playState_stopped;
}

bool VoiceChat::Encoder::IsEnabled()
{
    return ((GameVoiceChat::Encoder*)this)->IsEnabled();
}

VoiceChat::AudioPacket* GameVoiceChat::Encoder::GetData()
{
    VoiceChat::AudioPacket* const pAudio = mAudioPacket + mAudioPacketIndex;

    if (IsPlaying() && pAudio->mAppData == 0)
    {
        mAGC.Update();
        mVAD.Update();
        mEncoder.Update();

        Snd::StreamPacket* const pPacket = mEncoder.GetPacket(0);
        if (pPacket != 0)
        {
            pAudio->mAppData = pPacket;
            pAudio->mData = pPacket->mBuffer;
            pAudio->mDiscontinuity = pPacket->GetDiscontinuity();
            pAudio->mSize = pPacket->mBufferUsed;

            if (++mAudioPacketIndex == 1)
            {
                mAudioPacketIndex = 0;
            }

            return pAudio;
        }
    }
    return 0;
}

void GameVoiceChat::Encoder::Play()
{
    mSource.Play(true);
    mAGC.Play(true);
    mVAD.Play(true);
    mEncoder.Play(true);

    mPlaying = true;
}

VoiceChat::AudioPacket* VoiceChat::Encoder::GetData()
{
    return ((GameVoiceChat::Encoder*)this)->GetData();
}

void VoiceChat::Encoder::Play()
{
    ((GameVoiceChat::Encoder*)this)->Play();
}

void VoiceChat::Encoder::FreeAudioPacket(VoiceChat::AudioPacket* packet) { ((GameVoiceChat::Encoder*)this)->FreeAudioPacket(packet); }

void VoiceChat::Encoder::SetGain(float fGain)
{
    ((GameVoiceChat::Encoder*)this)->SetGain(fGain);
}
