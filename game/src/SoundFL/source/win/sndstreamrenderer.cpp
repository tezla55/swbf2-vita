
#include "sndstreamrenderer.h"

#include "SoundFL/source/sndglobals.h"
#include "sndsoftoutput.h"
#include "sndengine.h"

namespace Snd
{

StreamRenderer::StreamRenderer()
    : mFrequency(0),
      mNumChannels(0),
      mFormat(SampleInfo::format_Unknown),
      mChannelMask(0),
      mHardwareRenderer(0),
      mOutConnIdx(0xFFFFFFFF),
      mResamplerBuffer(0)
{

    ConnectInternal();
}

void StreamRenderer::ConnectInternal()
{
    DisconnectInternal();

    const Engine::MixConfig eMixConfig = Engine::GetMixConfig();
    if ((unsigned int)(eMixConfig - 1) > 2)
    {
        return;
    }
    if (mHardwareRenderer != 0)
    {
        return;
    }

    Engine::GetThreadUpdate()->Resume();
    mHardwareRenderer = new (mHardwareRendererStorage, false) DSBufferRenderer;
    Engine::GetThreadUpdate()->Pause(false);

    if (mFormat != 0)
    {

        mHardwareRenderer->SetFormat(mFormat, mNumChannels, mFrequency,
                                     Source2D3D::Get3DMode(), 200.0f,
                                     false, 0, mChannelMask, false);
    }

    mHardwareRenderer->StreamNodeSink::Connect(this, 0);
}

void StreamRenderer::DisconnectInternal()
{
    if (mHardwareRenderer != 0)
    {
        delete mHardwareRenderer;
        mHardwareRenderer = 0;
    }

    if (mOutConnIdx != 0xFFFFFFFF)
    {
        Engine::GetSoftOutput()->Connect(0, 0, 0);
    }

    if (mResamplerBuffer != 0)
    {
        mResampler.SetBuffer(0, 0);
        Free(mResamplerBuffer);
        mResamplerBuffer = 0;
    }
}

void StreamRenderer::Flush()
{
    if (mHardwareRenderer != 0)
    {
        mHardwareRenderer->Flush();
    }
    else if (mOutConnIdx != 0xFFFFFFFF)
    {
        mResampler.Flush();
    }
}

StreamPacket* StreamRenderer::GetPacket(unsigned int)
{
    StreamNodeSource* const pInputNode = mConnection.mInputNode;

    if (pInputNode != 0)
    {
        return pInputNode->GetPacket(mConnection.mInputNodeOutputIndex);
    }
    return 0;
}

bool StreamRenderer::SetFormat(SampleInfo::Format eFormat,
                               unsigned int uiNumChannels,
                               unsigned int uiFrequency, bool b3D,
                               unsigned long ulFlags, float fBufferMs)
{

    mChannelMask = ulFlags;

    bool bOk;

    if (mHardwareRenderer != 0)
    {
        bOk = mHardwareRenderer->SetFormat(eFormat, uiNumChannels, uiFrequency,
                                           b3D, fBufferMs, false, 0, ulFlags,
                                           false);
        if (!bOk)
        {
            mFormat = SampleInfo::format_Unknown;
            mNumChannels = 0;
            mFrequency = 0;
            return false;
        }
    }
    else
    {
        bOk = true;
    }

    mFormat = eFormat;
    mNumChannels = uiNumChannels;
    mFrequency = uiFrequency;

    Source2D3D::Set3DMode(b3D);

    return bOk;
}

void StreamRenderer::Update()
{
    switch (GetDesiredPlayState())
    {
    case playState_playing:
        if (mHardwareRenderer)
        {
            mHardwareRenderer->StreamNode::Play(true);
        }
        else if (mOutConnIdx != 0xFFFFFFFF)
        {
            mResampler.SourceTransport::mFlags = (unsigned short)((mResampler.SourceTransport::mFlags
                                       & ~(unsigned int)(flags_updateStop
                                                         | flags_updatePause))
                                      | (unsigned int)flags_updatePlay);
            if ((mResampler.SourceTransport::mFlags & flags_updatePlaybackPosition) == 0)
            {
                mResampler.mPlaybackPosition = 0;
                mResampler.SourceTransport::mFlags = (unsigned short)(mResampler.SourceTransport::mFlags
                                          | (unsigned int)flags_updatePlaybackPosition);
            }
        }
        break;
    case playState_paused:
        if (mHardwareRenderer)
        {
            mHardwareRenderer->StreamNode::Pause();
        }
        else if (mOutConnIdx != 0xFFFFFFFF)
        {
            mResampler.StreamNode::Pause();
        }
        break;
    case playState_stopped:
        if (mHardwareRenderer)
        {
            mHardwareRenderer->StreamNode::Stop();
        }
        else if (mOutConnIdx != 0xFFFFFFFF)
        {
            mResampler.StreamNode::Stop();
        }
        break;
    }

    const bool b3D = Source2D3D::Get3DMode();
    if (b3D)
    {
        Source3D::mFlags |= Source3D::flags_updateListener;
        DetermineClosestListener();
    }

    if (mHardwareRenderer)
    {
        if (b3D != (mHardwareRenderer->Get3DMode()))
        {
            mHardwareRenderer->Set3DMode(b3D, mChannelMask);
        }
        mHardwareRenderer->Source3D::CopyParameters(*this);
        mHardwareRenderer->SetPan(mPan);
        mHardwareRenderer->SetGain(Source::mGain);
        mHardwareRenderer->SetDopplerMode(GetDopplerMode());
    }
    else if (GetPanChanged() || GetGainChanged() || b3D)
    {
        if (mOutConnIdx != 0xFFFFFFFF)
        {
            GainMatrix matrix;
            if (b3D)
            {
                const float fReverbGain = mReverbGain;
                const float fGain = Source::mGain;
                Source3D::CalculateGain(fGain * CalculateGainEstimate(),
                                        fReverbGain, matrix);
            }
            else
            {
                Source2D::CalculateGain(Source::mGain, mReverbGain, matrix);
            }
            Engine::GetSoftOutput()->SetGain(mOutConnIdx, matrix.frontLeft,
                                             matrix.frontRight, mReverbGain, false);
        }
    }

    if (mHardwareRenderer)
    {
        mHardwareRenderer->SetFrequency(mFrequency);
        mHardwareRenderer->SetPitch(mPitch);
    }
    else if (Engine::GetSoftOutput())
    {
        const float fRatio = (float)mFrequency
                             / (float)Engine::GetSoftOutput()->GetOutputFrequency();
        const float fPitch3D = b3D ? Source3D::CalculatePitch() : 1.0f;
        mResampler.mStepSize = (unsigned int)(mPitch * fRatio * fPitch3D * 65536.0f);
    }

    if (mHardwareRenderer)
    {
        SetPlayState(mHardwareRenderer->GetPlayState());
        mPlaybackPosition = mHardwareRenderer->mPlaybackPosition;
    }
    else
    {
        SetPlayState(mResampler.GetPlayState());
        mPlaybackPosition = mResampler.mPlaybackPosition;
    }
}

}

namespace Snd
{

StreamRenderer::~StreamRenderer()
{
    DisconnectInternal();

}
}
