#include <windows.h>
#include <dsound.h>

#include "SoundFL/source/sndi3dl2reverb.h"
#include "sndsoftoutput.h"

namespace Snd
{

SoftOutput::SoftOutput()
{
    mMixBuffer = 0;
    mEffectsEnabled = false;

    mSplitter.Setup(mSplitterInfo.mPacketQueue, mSplitterInfo.mRefCounts, 2,
                    mSplitterInfo.mRemaining, 2);

    mPostOutputMixFlusher.SetOutput(this);
}

SoftOutput::PostOutputMixFlusher::~PostOutputMixFlusher()
{
}

SoftOutput::BusMixerInfo::~BusMixerInfo()
{
}

SoftOutput::MainMixerInfo::~MainMixerInfo()
{
}

void SoftOutput::Connect(StreamNodeSource* const pSource, unsigned int uiOutput,
                         unsigned int uiInput)
{
    mMixer.StreamNodeSinkNInput::Connect(pSource, uiOutput, uiInput);
}

void SoftOutput::Connect()
{
    if (mEffectsEnabled)
    {
        mSplitter.StreamNodeSink::Connect(&mMixer, 0);
        mMixerOutput.StreamNodeSinkNInput::Connect(&mSplitter, 0, 0);
        mDMO.StreamNodeSink::Connect(&mSplitter, 1);
        mMixerOutput.StreamNodeSinkNInput::Connect(&mDMO, 0, 1);
        mPostOutputMixFlusher.StreamNodeSink::Connect(&mMixerOutput, 0);
        mRenderer.StreamNodeSink::Connect(&mPostOutputMixFlusher, 0);
    }
    else
    {
        mRenderer.StreamNodeSink::Connect(&mMixer, 0);
    }
}

void SoftOutput::Disconnect()
{
    unsigned int uiNumInputs = mMixer.StreamNodeSinkNInput::GetNumInputs();
    for (unsigned int i = 0; i < uiNumInputs; i++)
    {
        mMixer.StreamNodeSinkNInput::Connect(0, 0, i);
    }

    mSplitter.StreamNodeSink::Connect(0, 0);
    mDMO.StreamNodeSink::Connect(0, 0);
    mRenderer.StreamNodeSink::Connect(0, 0);

    uiNumInputs = mMixerOutput.StreamNodeSinkNInput::GetNumInputs();
    for (unsigned int i = 0; i < uiNumInputs; i++)
    {
        mMixerOutput.StreamNodeSinkNInput::Connect(0, 0, i);
    }
}

void SoftOutput::FreeMixBuffer()
{
    if (mMixBuffer)
    {
        FreePerm(mMixBuffer);
    }

    mMixer.SetPackets(0, 0, 0);
    mMixer.SetChannels(1, 1);
    mMixer.StreamNodeSinkNInput::SetConnectionArray(0, 0);
    mMixer.SetGainArray(0);
    mMixer.SetMixBuffer(0);
    mMixer.SetPacketArray(0, 0);

    mDMO.SetInputBuffer(0, 0);
    mDMO.SetPackets(0, 0, 0);

    mMixerOutput.SetPackets(0, 0, 0);
    mMixerOutput.SetChannels(0, 0);
    mMixerOutput.StreamNodeSinkNInput::SetConnectionArray(0, 0);
    mMixerOutput.SetGainArray(0);
    mMixerOutput.SetMixBuffer(0);
    mMixerOutput.SetPacketArray(0, 0);
}

unsigned int SoftOutput::GetOutputFrequency() const
{
    return mRenderer.mFrequency;
}

DSBufferRenderer& SoftOutput::GetRenderer()
{
    return mRenderer;
}

unsigned int SoftOutput::GetUnconnectedInput() const
{
    for (unsigned int i = 0; i < 32; i++)
    {
        if (!mMixer.StreamNodeSinkNInput::ConnectionGetNode(i))
        {
            return i;
        }
    }

    return 0xffffffff;
}

void SoftOutput::SetBusGain(unsigned int uiBus, float fLeftGain, float fRightGain,
                            bool bImmediate)
{
    mMixerOutput.SetGain(uiBus, 0, fLeftGain, bImmediate);
    mMixerOutput.SetGain(uiBus, 1, fRightGain, bImmediate);
}

bool SoftOutput::SetOutputBufferSize(float fBufferMs, bool bRestart, bool bEffects,
                                     unsigned int uiFrequency)
{
    StreamFormat format(SampleInfo::format_PCM16, uiFrequency, 2);

    Engine::GetThreadUpdate()->Pause(false);
    Disconnect();

    mEffectsEnabled = bEffects;

    mRenderer.SetFormat(format.GetFormat(), format.GetNumChannels(), format.GetFrequency(),
                        false, fBufferMs, bRestart, 0, 0, false);

    Engine::GetThreadUpdate()->Resume();

    const unsigned int uiChannels = mRenderer.mNumChannels;
    if (uiChannels != format.GetNumChannels()
        || mRenderer.mFormat != format.GetFormat())
    {
        if (!bRestart || !SetOutputBufferSize(fBufferMs, false, true, 48000))
        {
            return false;
        }
    }

    format.SetFrequency(mRenderer.mFrequency);

    if (bEffects
        && !mDMO.CreateDMO(GUID_DSFX_STANDARD_I3DL2REVERB, format, format))
    {
        mEffectsEnabled = false;
    }

    const unsigned int uiInputAlignment = mDMO.GetInputAligment();
    const unsigned int uiMinInputSize = mDMO.GetMinInputSize();
    const unsigned int uiDMOSum =
        uiMinInputSize + ((uiInputAlignment == 1) ? 0 : uiInputAlignment);
    const unsigned int uiDMOBytes = uiDMOSum ? uiDMOSum : 4;
    const unsigned int uiAlignment = uiInputAlignment ? uiInputAlignment : 1;

    const unsigned int uiGranularity = uiDMOBytes / 4;
    const unsigned int uiPacketBytes =
        (unsigned int)((float)mRenderer.mFrequency * 20.0f
                       * (float)mRenderer.mNumChannels * 2.0f / 1000.0f);
    const unsigned int uiPacketSize =
        ((uiPacketBytes - 1 + uiGranularity) / uiGranularity) * uiGranularity;
    const unsigned int uiHalfPacket = uiPacketSize / 2;
    const unsigned int uiMixBytes = uiHalfPacket * 4;

    FreeMixBuffer();

    mMixBuffer = AllocPerm(uiMixBytes
                           + (uiHalfPacket + uiPacketSize * 2) * 4
                           + uiDMOBytes);
    if (!mMixBuffer)
    {
        return false;
    }

    unsigned char* pBuffer = (unsigned char*)mMixBuffer;
    mMixerInfo.mMixersPackets[0].mBuffer = pBuffer;
    pBuffer += uiPacketSize;
    mMixerInfo.mMixersPackets[1].mBuffer = pBuffer;
    pBuffer += uiPacketSize;

    mMixer.SetPackets(uiPacketSize, mMixerInfo.mMixersPackets, 2);
    mMixer.SetChannels(1, 2);
    mMixer.StreamNodeSinkNInput::SetConnectionArray(mMixerInfo.mMixerConns, 32);
    mMixer.SetGainArray(mMixerInfo.mMixerGains);
    mMixer.SetMixBuffer((int*)pBuffer);
    mMixer.SetPacketArray(mMixerInfo.mPacketIO, mMixerInfo.mOffsets);
    mMixer.SetSynchronizedMixing(true);
    mMixer.SetSynchronizedActivation(false);
    mMixer.SetConstantOutputPacketSize(true);
    mMixer.SetLastPacketInfo(mEffectsEnabled);
    mMixer.SetStopOnLast(mEffectsEnabled);

    unsigned char* pSlice =
        (unsigned char*)(((unsigned int)(pBuffer + uiMixBytes) + uiAlignment - 1)
                         & ~(uiAlignment - 1));
    const unsigned int uiDMOInput = (uiDMOBytes / uiAlignment) * uiAlignment;

    if (mEffectsEnabled)
    {
        mDMO.SetInputBuffer(pSlice, uiDMOInput);
    }
    pSlice += uiDMOInput;

    if (mEffectsEnabled)
    {
        mDMOPackets[0].mBuffer = pSlice;
        pSlice += uiPacketSize;
        mDMOPackets[1].mBuffer = pSlice;
        pSlice += uiPacketSize;
        mDMO.SetPackets(uiPacketSize, mDMOPackets, 2);
    }

    mMixerOutputInfo.mMixersPackets[0].mBuffer = pSlice;
    pSlice += uiPacketSize;
    mMixerOutputInfo.mMixersPackets[1].mBuffer = pSlice;
    pSlice += uiPacketSize;

    mMixerOutput.SetPackets(uiPacketSize, mMixerOutputInfo.mMixersPackets, 2);
    mMixerOutput.StreamNodeSinkNInput::SetConnectionArray(mMixerOutputInfo.mMixerConns, 2);
    mMixerOutput.SetMixBuffer((int*)pSlice);
    mMixerOutput.SetPacketArray(mMixerOutputInfo.mPacketIO, mMixerOutputInfo.mOffsets);
    mMixerOutput.SetChannels(2, 2);
    mMixerOutput.SetGainArray(mMixerOutputInfo.mMixerGains);
    mMixerOutput.SetSynchronizedMixing(true);
    mMixerOutput.SetSynchronizedActivation(false);
    if (mEffectsEnabled)
    {
        mMixerOutput.SetSynchronizedDeactivation(true);
    }
    mMixerOutput.SetConstantOutputPacketSize(true);

    Connect();
    return true;
}

bool SoftOutput::SetReverb(const I3DL2Reverb* const pReverb)
{

    if (!mEffectsEnabled)
    {
        return false;
    }

    IDirectSoundFXI3DL2Reverb8* pFX;
    if (Engine::Failed(mDMO.mDMO.GetMediaObject()->QueryInterface(
                           IID_IDirectSoundFXI3DL2Reverb8, (void**)&pFX),
                       "source\\win\\sndsoftoutput.cpp", 0x188))
    {
        return false;
    }

    DSFXI3DL2Reverb reverb;

    reverb.flDecayHFRatio =
        (DSFX_I3DL2REVERB_DECAYHFRATIO_MIN > pReverb->mDecayHFRatio)
            ? DSFX_I3DL2REVERB_DECAYHFRATIO_MIN
            : (pReverb->mDecayHFRatio > DSFX_I3DL2REVERB_DECAYHFRATIO_MAX
                   ? DSFX_I3DL2REVERB_DECAYHFRATIO_MAX
                   : pReverb->mDecayHFRatio);

    reverb.flDecayTime =
        (DSFX_I3DL2REVERB_DECAYTIME_MIN > pReverb->mDecayTime)
            ? DSFX_I3DL2REVERB_DECAYTIME_MIN
            : (pReverb->mDecayTime > DSFX_I3DL2REVERB_DECAYTIME_MAX
                   ? DSFX_I3DL2REVERB_DECAYTIME_MAX
                   : pReverb->mDecayTime);

    reverb.flDensity =
        (DSFX_I3DL2REVERB_DENSITY_MIN > pReverb->mDensity)
            ? DSFX_I3DL2REVERB_DENSITY_MIN
            : (pReverb->mDensity > DSFX_I3DL2REVERB_DENSITY_MAX
                   ? DSFX_I3DL2REVERB_DENSITY_MAX
                   : pReverb->mDensity);

    reverb.flDiffusion =
        (DSFX_I3DL2REVERB_DIFFUSION_MIN > pReverb->mDiffusion)
            ? DSFX_I3DL2REVERB_DIFFUSION_MIN
            : (pReverb->mDiffusion > DSFX_I3DL2REVERB_DIFFUSION_MAX
                   ? DSFX_I3DL2REVERB_DIFFUSION_MAX
                   : pReverb->mDiffusion);

    reverb.flHFReference =
        (DSFX_I3DL2REVERB_HFREFERENCE_MIN > pReverb->mHFReference)
            ? DSFX_I3DL2REVERB_HFREFERENCE_MIN
            : (pReverb->mHFReference > DSFX_I3DL2REVERB_HFREFERENCE_MAX
                   ? DSFX_I3DL2REVERB_HFREFERENCE_MAX
                   : pReverb->mHFReference);

    reverb.flReflectionsDelay =
        (DSFX_I3DL2REVERB_REFLECTIONSDELAY_MIN > pReverb->mERDelay)
            ? DSFX_I3DL2REVERB_REFLECTIONSDELAY_MIN
            : (pReverb->mERDelay > 0.1f ? 0.1f : pReverb->mERDelay);

    reverb.flReverbDelay =
        (DSFX_I3DL2REVERB_REVERBDELAY_MIN > pReverb->mReverbDelay)
            ? DSFX_I3DL2REVERB_REVERBDELAY_MIN
            : (pReverb->mReverbDelay > DSFX_I3DL2REVERB_REVERBDELAY_MAX
                   ? DSFX_I3DL2REVERB_REVERBDELAY_MAX
                   : pReverb->mReverbDelay);

    reverb.flRoomRolloffFactor =
        (DSFX_I3DL2REVERB_ROOMROLLOFFFACTOR_MIN > pReverb->mRoomRollOff)
            ? DSFX_I3DL2REVERB_ROOMROLLOFFFACTOR_MIN
            : (pReverb->mRoomRollOff > DSFX_I3DL2REVERB_ROOMROLLOFFFACTOR_MAX
                   ? DSFX_I3DL2REVERB_ROOMROLLOFFFACTOR_MAX
                   : pReverb->mRoomRollOff);

    const int iReflections = ConvertLinearToLog(pReverb->mERGain);
    reverb.lReflections =
        (iReflections < DSFX_I3DL2REVERB_REFLECTIONS_MIN)
            ? DSFX_I3DL2REVERB_REFLECTIONS_MIN
            : (iReflections > DSFX_I3DL2REVERB_REFLECTIONS_MAX
                   ? DSFX_I3DL2REVERB_REFLECTIONS_MAX
                   : iReflections);

    const int iReverb = ConvertLinearToLog(pReverb->mReverbGain);
    reverb.lReverb = (iReverb < DSFX_I3DL2REVERB_REVERB_MIN)
                         ? DSFX_I3DL2REVERB_REVERB_MIN
                         : (iReverb > DSFX_I3DL2REVERB_REVERB_MAX
                                ? DSFX_I3DL2REVERB_REVERB_MAX
                                : iReverb);

    const int iRoom = ConvertLinearToLog(pReverb->mRoomGain);
    reverb.lRoom = (iRoom < DSFX_I3DL2REVERB_ROOM_MIN)
                       ? DSFX_I3DL2REVERB_ROOM_MIN
                       : (iRoom > DSFX_I3DL2REVERB_ROOM_MAX
                              ? DSFX_I3DL2REVERB_ROOM_MAX
                              : iRoom);

    const int iRoomHF = ConvertLinearToLog(pReverb->mRoomHFGain);
    reverb.lRoomHF = (iRoomHF < DSFX_I3DL2REVERB_ROOMHF_MIN)
                         ? DSFX_I3DL2REVERB_ROOMHF_MIN
                         : (iRoomHF > DSFX_I3DL2REVERB_ROOMHF_MAX
                                ? DSFX_I3DL2REVERB_ROOMHF_MAX
                                : iRoomHF);

    const bool bOK = Engine::Succeeded(pFX->SetAllParameters(&reverb),
                                       "source\\win\\sndsoftoutput.cpp", 0x1b2);
    pFX->Release();
    return bOK;
}

void Snd::SoftOutput::Discontinuity(unsigned int uiInput)
{
    SoftOutput* pOutput = (SoftOutput*)this;
    pOutput->mMixer.Discontinuity(uiInput, true);
}

StreamPacket* SoftOutput::PostOutputMixFlusher::GetPacket(unsigned int  )
{
    typedef StreamPacket* (__thiscall* GetPacketFn)(StreamNodeSource* pThis,
                                                    unsigned int uiOutput);

    StreamNodeSource* const pSource = StreamNodeSink::mConnection.mInputNode;
    if (pSource != 0)
    {
        StreamPacket* const pPacket = pSource->GetPacket(StreamNodeSink::mConnection.mInputNodeOutputIndex);
        if (pPacket == 0 || (!pPacket->GetDiscontinuity() && !pPacket->GetLast()))
        {
            return pPacket;
        }
        mSoftOutput->mDMO.StreamNode::Play(true);
        mSoftOutput->mSplitter.StreamNode::Play(true);
        mSoftOutput->mMixer.StreamNode::Play(true);
        pPacket->mFlags = (unsigned short)((pPacket->mFlags & ~1u) | 2u);
        return pPacket;
    }
    return 0;
}

void SoftOutput::Update()
{
    const PlayState eDesired = QueryDesiredPlayState();
    mFlags = (unsigned short)(mFlags & ~(unsigned int)flags_updateTransport);

    switch (eDesired)
    {
    case playState_playing:
        SetPlayState(playState_playing);
        mMixer.StreamNode::Play(true);
        mSplitter.StreamNode::Play(true);
        mDMO.StreamNode::Play(true);
        mMixerOutput.StreamNode::Play(true);
        mRenderer.StreamNode::Play(true);
        break;

    case playState_paused:
        mMixer.StreamNode::Pause();
        mSplitter.StreamNode::Pause();
        mDMO.StreamNode::Pause();
        mMixerOutput.StreamNode::Pause();
        mRenderer.StreamNode::Pause();
        SetPlayState(playState_paused);
        break;

    case playState_stopped:
        mMixer.StreamNode::Stop();
        mSplitter.StreamNode::Stop();
        mDMO.StreamNode::Stop();
        mMixerOutput.StreamNode::Stop();
        mRenderer.StreamNode::Stop();
        mRenderer.Flush();
        mMixerOutput.Flush();
        mDMO.Flush();
        mSplitter.Flush();
        mMixer.Flush();
        SetPlayState(playState_stopped);
        break;
    }
}

}

namespace Snd
{

}

namespace Snd
{

void SoftOutput::SetGain(unsigned int uiInput, float fLeftGain, float fRightGain,
                         float fReverbGain, bool bImmediate)
{
    (void)fReverbGain;
    mMixer.SetGain(uiInput, 0, fLeftGain, bImmediate);
    mMixer.SetGain(uiInput, 1, fRightGain, bImmediate);
}
}

namespace Snd
{

SoftOutput::~SoftOutput()
{
    FreeMixBuffer();
}
}
