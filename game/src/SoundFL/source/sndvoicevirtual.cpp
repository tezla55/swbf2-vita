#include "sndvoicevirtual.h"

#include "sndvoicevirtualmanager.h"
#include "sndenginebase.h"
#include "win/sndsamplebank.h"
#include "sndsourcei3dl2.h"

extern "C" { extern volatile int g_r0SndJobBusy; void R0SndJobGuard(const char* pcWhere, void* pCaller); }
#define R0SND_GUARD(where) do { if (__builtin_expect(g_r0SndJobBusy, 0)) R0SndJobGuard(where, __builtin_return_address(0)); } while (0)

namespace Snd
{

void VoiceVirtual::ResetPriority()
{
    mFlags |= flags_updatePriority;
    Source3D::mFlags |= Source3D::flags_updateListener;
}

void VoiceVirtual::Pause()
{
    if (((unsigned char)(mFlags >> 1)) & 1)
    {
        mVoiceManager->RemoveVoice(this);
        mFlags &= ~(unsigned int)flags_active;
        Inactive();
        Inactive();
    }
    SourceTransport::Pause();
}

VoiceVirtual::VoiceVirtual(unsigned int uiCustomFlags,
                           VoiceVirtualManager* pManager,
                           bool bRestorePlaybackPos)
    : VoiceBase(),
      SourceVirtual(),
      mNode(0.0f),
      mFlags(0),
      mVoice(0),
      mCustomFlags(uiCustomFlags),
      mVoiceManager(pManager),
      mInactiveCallback(0),
      mInactiveCallbackData(0)
{
    if (!mVoiceManager)
    {
        mVoiceManager =
            EngineBase::GetVoiceVirtualManager(Source2D3D::Get3DMode());
    }

    mFlags |= (unsigned int)((bRestorePlaybackPos ? flags_restorePlaybackPos : 0)
                             | flags_updatePriority);

    mVoiceManager->mInactiveList.Add(&mNode);
}

float VoiceVirtual::CalculatePriority(bool bForce)
{
    if ((mFlags & flags_updatePriority) || GetPriorityChanged() || GetBiasChanged() || bForce)
    {
        if (Get3DMode())
        {
            DetermineClosestListener();
        }

        SourceI3DL2 sourceI3DL2;
        const SourceI3DL2* pSourceI3DL2;
        if (mClosestListener)
        {
            sourceI3DL2.Update(mClosestListener, mPos3D, Source3D::mProps->mSpaceDistance,
                               true, 0);
            pSourceI3DL2 = &sourceI3DL2;
        }
        else
        {
            pSourceI3DL2 = 0;
        }
        mNode.mSortValue = SourceVirtual::CalculatePriority(this, this, this, pSourceI3DL2,
                                                            mSample, 1.0f, bForce);
        mFlags &= ~(unsigned int)flags_updatePriority;
    }
    return mNode.mSortValue;
}

void VoiceVirtual::Remove()
{
    mVoiceManager->RemoveVoice(this);
    mFlags &= ~(unsigned int)flags_active;
    Inactive();
}

void VoiceVirtual::RemoveAll()
{
    Stop();
    SetSample(0);
    SetVoice(0);
    if (mNode.mNode.IsAttached())
    {
        mNode.mNode.Remove();
    }
}

void VoiceVirtual::SetVoice(VoiceBase* pVoice)
{
    mFlags |= flags_updateVoice;
    if (mVoice)
    {
        mVoice->SourceTransport::Stop();
        mVoice->Lock(false);
    }
    if (pVoice)
    {
        pVoice->Lock(true);
    }
    mVoice = pVoice;
}

void VoiceVirtual::Stop()
{
    R0SND_GUARD("VoiceVirtual::Stop");
    SourceTransport::Stop();
    if (mVoice)
    {
        mVoice->SourceTransport::Stop();
    }
    if (GetActive())
    {
        Remove();
    }
    Inactive();
}

void VoiceVirtual::Update3DMode()
{
    bool b3DMode = Get3DMode();
    VoiceVirtualManager* p2DManager = EngineBase::GetVoiceVirtualManager(false);
    VoiceVirtualManager* p3DManager = EngineBase::GetVoiceVirtualManager(true);
    VoiceVirtualManager* pManager = b3DMode ? p3DManager : p2DManager;

    if ((p2DManager == mVoiceManager || p3DManager == mVoiceManager)
        && pManager != mVoiceManager)
    {
        const Sample* pSample = mSample;
        RemoveAll();
        mVoiceManager = pManager;
        pManager->mInactiveList.Add(&mNode);
        Stop();
        SetSample(pSample);
        if (GetActive())
        {

            SourceTransport::Play(true);
            mVoiceManager->InsertVoice(this);
            mFlags |= flags_active;
        }
    }
}

void VoiceVirtual::Update(float fDeltaTime)
{
    const Sample* pSample = mSample;

    if (Get3DModeChanged())
    {
        Update3DMode();
    }
    ResetPriority();

    if (GetPlayState() == playState_playing && mVoice)
    {
        if (GetVoiceChanged())
        {
            mVoice->SourceTransport::Stop();
            mVoice->SetSample(mSample);
            mVoice->SourceTransport::Play(true);
            if (mFlags & flags_restorePlaybackPos)
            {
                mVoice->SetPlaybackPosition(mPlaybackPosition);
            }
        }
        mVoice->CopyParameters(*this, false);
    }

    switch (GetDesiredPlayState())
    {
    case playState_stopped:
        SetPlayState(playState_stopped);
        mPlaybackPosition = 0;
        Inactive();
        break;
    case playState_paused:
        SetPlayState(playState_paused);
        if (mVoice)
        {
            mVoice->SourceTransport::Pause();
        }
        break;
    case playState_playing:
        SetPlayState(playState_playing);
        if (mVoice && GetPlaybackPositionChanged())
        {
            mVoice->SetPlaybackPosition(mPlaybackPosition);
        }
        break;
    }

    if (!pSample)
    {
        return;
    }

    const PlayState ePlayState = GetPlayState();
    if (mVoice)
    {
        mPlaybackPosition = mVoice->mPlaybackPosition;
        SetPlayState(mVoice->GetPlayState());
    }
    else if (ePlayState == playState_playing)
    {
        unsigned int uiPos = mPlaybackPosition;
        const unsigned int uiLength = pSample->mLengthSamples;
        DetermineClosestListener();
        const unsigned int uiFrequency = pSample->mFrequency;
        uiPos += (unsigned int)(Source2D3D::CalculatePitch(this) * fDeltaTime
                                * (float)uiFrequency);
        if (uiPos >= uiLength)
        {
            if (GetLooping())
            {
                uiPos -= uiLength;
            }
            else
            {
                uiPos = 0;
                Stop();
            }
        }
        mPlaybackPosition = uiPos;
    }

    if (GetActive() && ePlayState == playState_playing
        && GetPlayState() == playState_stopped)
    {
        Stop();
        mPlaybackPosition = 0;
        Remove();
    }
}

}

namespace Snd
{

VoiceVirtual::~VoiceVirtual()
{
    RemoveAll();
}
}

namespace Snd
{

void VoiceVirtual::Play(bool bRestart)
{
    R0SND_GUARD("VoiceVirtual::Play");
    SourceTransport::mFlags = (unsigned short)((SourceTransport::mFlags
                                                & ~(unsigned int)(flags_updateStop | flags_updatePause))
                                               | (unsigned int)flags_updatePlay);
    if ((SourceTransport::mFlags & flags_updatePlaybackPosition) == 0 && bRestart)
    {
        mPlaybackPosition = 0;
        SourceTransport::mFlags = (unsigned short)(SourceTransport::mFlags
                                                   | (unsigned int)flags_updatePlaybackPosition);
    }
    mVoiceManager->InsertVoice(this);
    mFlags |= flags_active;
}
}

namespace Snd
{

void VoiceVirtual::Set3DMode(bool b3DMode)
{
    Source2D3D::Set3DMode(b3DMode);
    Update3DMode();
}
}

namespace Snd
{

void VoiceVirtual::SetInactiveCallback(InactiveCallback pfnCallback,
                                       void* const pData)
{
    mInactiveCallback = pfnCallback;
    mInactiveCallbackData = pData;
}
}

namespace Snd
{

void VoiceVirtual::SetVoiceVirtualManager(VoiceVirtualManager* pManager)
{
    Stop();
    SetVoice(0);
    mNode.mNode.Remove();
    mVoiceManager = pManager;
    pManager->mInactiveList.Add(&mNode);
}
}
