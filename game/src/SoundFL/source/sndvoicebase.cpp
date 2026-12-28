#include "sndvoicebase.h"
#include "sndvoicevirtualmanager.h"

namespace Snd
{

VoiceBase::VoiceBase()
    : Source3D(0),
      mManager(0),
      mSample(0),
      mFlags(0)
{

    SetGain(1.0f);
    SetPitch(1.0f);
    Source::mFlags = (unsigned char)((Source::mFlags & ~Source::flags_looping)
                                     | Source::flags_loopingChanged);
    SetReverbGain(0.0f);
    SetPan(0.0f);
    SetMinDistance(0.0f);
    SetMuteDistance(1.0f);
    SetMaxDistance(1.0f);

    Source3D::mProps = (Source3D::Properties*)this;
    SetPosVel3D(&Globals::smNullVector, &Globals::smNullVector);

    Set3DMode(true);
}

VoiceBase::~VoiceBase()
{
    SourceTransport::Stop();
    SetSample(0);
}

void VoiceBase::CopyParameters(const VoiceBase& rOther, bool bSample)
{
    Source::CopyParameters(rOther);
    Source2D::CopyParameters(rOther);
    Source3D::CopyParameters(rOther);
    Source2D3D::CopyParameters(rOther);
    if (bSample)
    {
        SetSample(rOther.mSample);
    }
}

void VoiceBase::Lock(bool bLocked)
{
    if (bLocked)
    {
        mFlags = (unsigned char)(mFlags | flags_locked);
    }
    else
    {
        mFlags = (unsigned char)(mFlags & ~flags_locked);
    }
}

void VoiceBase::RemoveFromManager()
{
    VoiceVirtualManager* const pManager = mManager;

    mNode.Remove();

    mManager = 0;
    --pManager->mNumManagedVoices;
}

void VoiceBase::SetSample(const Sample* pSample)
{
    if (pSample != mSample)
    {
        mFlags |= flags_updateSample;
        mSample = pSample;
    }
}

}
