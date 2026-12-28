#include "sndsourcebus.h"

#include "sndsourcetransport.h"
#include "sndbus.h"
#include "sndglobals.h"
#include "sndsource.h"

namespace Snd
{

Bus* SourceBus::GetBus() const { return mBus; }

SourceBus::~SourceBus()
{
}

SourceBus::SourceBus()
    : mBus(&Bus::smRootBus),
      mGain(1.0f),
      mPlayState((unsigned char)SourceTransport::playState_stopped)
{
}

float SourceBus::GetGain() const
{
    return mGain;
}

void SourceBus::SetBus(Bus* pBus)
{
    mBus = pBus ? pBus : &Bus::smRootBus;
}

void SourceBus::Stop(SourceTransport* pTransport)
{
    if (pTransport->GetPlayState() != SourceTransport::playState_playing)
    {
        return;
    }

    Bus* const pBus = mBus;
    Bus* const pAttenuateBus = pBus->mAttenuateBus;
    if (pAttenuateBus && --pBus->mAttenuationRefCount == 0)
    {
        pAttenuateBus->Fade(pBus->mAttenuationLeadOutTime, 1.0f, -1.0f);
    }
    mPlayState = SourceTransport::playState_stopped;
}

void SourceBus::Update(Source* pSource, SourceTransport* pTransport)
{
    if (pSource->GetGainCopied())
    {
        mGain = 1.0f;
    }
    else
    {
        pSource->SetGain(Clamp(mBus->mFinalGain * mGain, 0.0f, 1.0f));
    }

    if (mPlayState == SourceTransport::playState_playing
        && pTransport->GetPlayState() == SourceTransport::playState_stopped)
    {
        Bus* const pBus = mBus;
        Bus* const pAttenuateBus = pBus->mAttenuateBus;
        if (pAttenuateBus && --pBus->mAttenuationRefCount == 0)
        {
            pAttenuateBus->Fade(pBus->mAttenuationLeadOutTime, 1.0f, -1.0f);
        }
        mPlayState = SourceTransport::playState_stopped;
    }
}

}

namespace Snd
{

void SourceBus::Play(SourceTransport* pTransport)
{
    if (pTransport->GetPlayState() != SourceTransport::playState_stopped)
    {
        return;
    }

    Bus* const pBus = mBus;
    if (pBus->mAttenuateBus && pBus->mAttenuationRefCount++ == 0)
    {
        pBus->mAttenuateBus->Fade(pBus->mAttenuationLeadInTime,
                                  1.0f - pBus->mAttenuation, -1.0f);
    }
    mPlayState = SourceTransport::playState_playing;
}
}

namespace Snd
{

void SourceBus::SetGain(Source* pSource, float fGain)
{
    mGain = fGain;
    pSource->SetGain(mBus->mFinalGain * fGain);
}
}
