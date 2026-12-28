extern "C" { extern volatile int g_r0SndJobBusy; void R0SndJobGuard(const char* pcWhere, void* pCaller); }
#include "sndsoundstream.h"

#include <stddef.h>
#include <stdlib.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblRandom.h"
#include "PebbleFL/Common/PblVector.h"
#include "sndenginebase.h"
#include "sndvoicevirtualbus.h"
#include "win/sndstream.h"

namespace Snd
{

SoundStream::FireForget::~FireForget()
{
}

unsigned int SoundStream::smCount[6];

SoundStream::Properties* SoundStream::smPlayingProps[6];

PblListDoubleSorted SoundStream::smQueue[6];

SoundStream::FireForget::FireForget()
    : mProperties(0),
      mPitch(1.0f),
      mGain(0.0f),
      mSegmentID(0)
{
}

SoundStream::FireForget SoundStream::smFireForget[24];

PblVector3 SoundStream::smPlayingPos[6];

PblVector3 SoundStream::smPlayingVel[6];

PblListDoubleSorted SoundStream::smFree;

void SoundStream::Init()
{
    StopAll();

    for (unsigned int i = 0; i < 6; ++i)
    {
        smQueue[i].SetSortOnAdd(true);
        smPlayingProps[i] = 0;
    }

    for (unsigned int i = 0; i < 24; ++i)
    {
        if (smFireForget[i].mNode.mNode.IsAttached())
        {
            smFireForget[i].mNode.mNode.Remove();
        }

        smFree.Add(&smFireForget[i].mNode);
    }
}

void SoundStream::StopAll()
{
    for (unsigned int i = 0; i < 6; ++i)
    {
        while (GetFireForget(i))
        {
        }
    }
}

FreeList SoundStream::Properties::smFreeList(sizeof(SoundStream::Properties), 1, true, 8);

PblListSingle SoundStream::Properties::smPropertyList;

FreeList SoundStream::smFreeList(0xcc, 1, true, 4);

PblListSingle SoundStream::smList;

SoundStream::Properties::Properties()
    : mSelObjectWeightList(&mObjectWeightList), mStreamID(0)
{
    smPropertyList.AddLast(&mNode);
}

void __cdecl SoundStream::Properties::operator delete(void* p)
{
    smFreeList.Free(p);
}

void __cdecl SoundStream::Properties::Load(PblFileChunk& chunk, bool bOnce)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != 0x41544144u)
        {
            continue;
        }

        child._pFile->Read32();
        child = chunk.ReadNextChild();

        Properties* const pProperties = new Properties;
        pProperties->Read(child);
        if (bOnce)
        {
            break;
        }
    }
}

void SoundStream::Properties::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        const unsigned int uiID = child._pFile->Read32();
        switch (uiID)
        {
        case 0x0A8325F2u:
            child = chunk.ReadNextChild();
            mSelObjectWeightList = &mObjectWeightList;
            mObjectWeightList.ReadObjectWeights(child, 0xF3C342E6u  , 0);
            break;
        case 0x5F6F6D65u:
            child._pFile->Read8();
            mStreamID = child._pFile->Read32();
            break;
        case 0xCA04EFE0u:
        {
            child._pFile->Read8();
            const unsigned int uiParentID = child._pFile->Read32();
            for (PblListSingle::Node* pNode = smPropertyList.mHead.mNext;
                 pNode != &smPropertyList.mHead; pNode = pNode->mNext)
            {
                Properties* const pParent = (Properties*)(pNode->GetObjectA(
                    &smPropertyList, offsetof(Properties, mNode)));
                if (pParent->mHashID != uiParentID)
                {
                    continue;
                }

                mSelObjectWeightList = &pParent->mObjectWeightList;
                SetPitch(pParent->mPitch);
                mPitchDev = pParent->mPitchDev;
                SetGain(pParent->mGain);
                mGainDev = pParent->mGainDev;
                SetReverbGain(pParent->mReverbGain);
                mBus = pParent->mBus;
                SetLooping(pParent->GetLooping());
                SetPan(pParent->mPan);
                SetRollIn(pParent->mRollInFactor);
                SetRollInDistance(pParent->mRollInDistance);
                SetMinDistance(pParent->mMinDistance);
                SetMuteDistance(pParent->mMuteDistance);
                SetMaxDistance(pParent->mMaxDistance);
                SetRollOff(pParent->mRollOffFactor);
                Set3DMode(pParent->Get3DMode());
                SetDopplerMode(pParent->GetDopplerMode());
                SetBias(pParent->mBias);
                SetPriority(pParent->mPriority);
                mPlayProbability = pParent->mPlayProbability;
                mPlayInterval = pParent->mPlayInterval;
                mPlayIntervalDev = pParent->mPlayIntervalDev;
                SetRandomPlayPosition(pParent->GetRandomPlayPosition());
                mStreamID = pParent->mStreamID;
                break;
            }
            break;
        }
        default:
            if (!SoundProperties::Read(child, uiID)
                && !Source2D3D::Read(child, uiID)
                && !SourceVariation::Read(child, uiID)
                && !SourceVirtual::Read(child, uiID))
            {
                mObjectWeightList.Read(child, uiID);
            }
            break;
        }
    }
}

extern PblRandom sndRandom;

void __cdecl SoundStream::FreeFireForget(const unsigned int streamIndex,
                                          FireForget* const fireForget)
{
    --smCount[streamIndex];
    fireForget->mNode.mNode.Remove();
    smFree.Add(&fireForget->mNode);
}

SoundStream::FireForget* __cdecl SoundStream::GetFireForget(const unsigned int streamIndex)
{
    PblListDoubleSorted& list = smQueue[streamIndex];
    if (list.GetFirst() == list.GetTerminator())
    {
        return 0;
    }
    FireForget* const ff = (FireForget*)(list.GetFirst()->GetObjectA(
        &list, offsetof(FireForget, mNode)));
    FreeFireForget(streamIndex, ff);
    return ff;
}

bool SoundStream::Properties::SetupStream(Stream* pStream, unsigned int uiSegmentID) const
{
    if (!pStream->IsOpen())
    {
        return false;
    }
    if (!uiSegmentID)
    {
        uiSegmentID = (unsigned int)mSelObjectWeightList->GetObjectA();
    }

    const StreamBase::Segment* pSegment = pStream->FindSegment(uiSegmentID);
    if (!pSegment)
    {
        return false;
    }

    pStream->SetLooping(GetLooping());
    pStream->SourceBus::SetBus(mBus);
    pStream->SetReverbGain(mReverbGain);
    pStream->SetPan(mPan);
    pStream->SetRollIn(mRollInFactor);
    pStream->SetRollInDistance(mRollInDistance);
    pStream->SetMinDistance(mMinDistance);
    pStream->SetMuteDistance(mMuteDistance);
    pStream->SetMaxDistance(mMaxDistance);
    pStream->SetRollOff(mRollOffFactor);
    pStream->Set3DMode(Get3DMode());
    pStream->SetDopplerMode(GetDopplerMode());
    pStream->SeekSegment(pSegment);

    if (GetRandomPlayPosition())
    {
        const unsigned int uiLength = pSegment->mLengthSamples;
        pStream->mPlaybackPosition = (unsigned int)(sndRandom.GetFloat() * (float)uiLength);
        pStream->SourceTransport::mFlags |= SourceTransport::flags_updatePlaybackPosition;
    }
    return true;
}

void __cdecl SoundStream::UpdateAll()
{
    for (unsigned int i = 0; i < 6; ++i)
    {
        Stream* pStream = &EngineBase::smStreams[i];
        if (pStream->GetPlayState() != SourceTransport::playState_stopped)
        {
            continue;
        }
        FireForget* pFF = GetFireForget(i);
        if (!pFF)
        {
            continue;
        }
        Properties* pProps = pFF->mProperties;
        if (!pProps->SetupStream(pStream, pFF->mSegmentID))
        {
            continue;
        }

        smPlayingProps[i] = pProps;
        smPlayingPos[i] = pFF->mPos;
        smPlayingVel[i] = pFF->mVel;
        pStream->SetPitch(pFF->mPitch);
        pStream->SetGain(pFF->mGain);
        pStream->SetPosVel3D(&smPlayingPos[i], &smPlayingVel[i]);
        pStream->SourceBus::Play(pStream);
        pStream->SourceTransport::Play(true);
    }

    for (PblListSingle::Node* pNode = smList.mHead.mNext; pNode != &smList.mHead;
         pNode = pNode->mNext)
    {
        reinterpret_cast<SoundStream*>(reinterpret_cast<char*>(pNode) - offsetof(SoundStream, mNode))->VoiceVirtualBus::Update();
    }
}

float SoundStream::Properties::CalculatePriority(const PblVector3* const pPos,
                                                 const PblVector3* const pVel) const
{
    Source3D source3D;

    SourceTransport transport;
    transport.mPlaybackPosition = 0;
    transport.mFlags = SourceTransport::flags_stopped;
    transport.Play(true);

    const Source3D* pSource3D;
    if (Get3DMode())
    {
        source3D.SetProperties(const_cast<Properties*>(this));
        source3D.SetPosition(pPos);
        source3D.SetVelocity(pVel);
        source3D.mFlags |= Source3D::flags_updateListener;
        source3D.DetermineClosestListener();
        pSource3D = &source3D;
    }
    else
    {
        pSource3D = 0;
    }
    return SourceVirtual::CalculatePriority(&transport, this, pSource3D, 0, 0,
                                            mBus->mFinalGain, false);
}

SoundStream::FireForget* __cdecl SoundStream::AllocFireForget(const unsigned int streamIndex,
                                                              const float priority, const bool is3D)
{
    PblListDoubleSorted& list = smQueue[streamIndex];
    FireForget* ff = (FireForget*)(smFree.GetFirst()->GetObjectA(
        &smFree, offsetof(FireForget, mNode)));

    PblListDoubleSorted::Itor itor(list);
    for (;;)
    {
        PblListDoubleSorted::Node* const node = itor.GetNode(&list);
        if (node == list.GetTerminator())
        {
            break;
        }
        FireForget* const queued = (FireForget*)(node->GetObjectA(
            &list, offsetof(FireForget, mNode)));
        queued->mNode.mSortValue = queued->mProperties->CalculatePriority(&queued->mPos,
                                                                       &queued->mVel);
        ++itor;
        if (queued->mNode.mSortValue <= 0.0f)
        {
            FreeFireForget(streamIndex, queued);
        }
    }

    ff->mNode.mNode.Remove();
    ff->mNode.mSortValue = priority;
    list.Add(&ff->mNode);
    if (++smCount[streamIndex] > 4)
    {
        PblListDoubleSorted::Node* node = list.GetLast();
        if (node == &ff->mNode)
        {
            if (is3D)
            {
                ff = 0;
            }
            else
            {
                node = node->GetPrevious(&list);
            }
        }
        FireForget* const drop = (FireForget*)(node->GetObjectA(
            &list, offsetof(FireForget, mNode)));
        FreeFireForget(streamIndex, drop);
    }
    return ff;
}

void __cdecl SoundStream::Play(const Properties* pProps, Source3D* pSource3D, bool bQueue)
{
    if (__builtin_expect(g_r0SndJobBusy, 0)) R0SndJobGuard("SoundStream::Play", __builtin_return_address(0));
    Source3D source3D;

    Stream* const pStream = EngineBase::GetOpenStream(pProps->mStreamID);
    if (!pStream || !pProps->mBus || pProps->mBus->mFinalGain <= 0.0f)
    {
        return;
    }

    const unsigned int uiSegmentID = (unsigned int)pProps->mSelObjectWeightList->GetObjectA();
    if (!uiSegmentID)
    {
        return;
    }

    const float fGain = pProps->SourceVariation::CalculateGain(pProps->mGain);
    if (fGain <= 0.0f)
    {
        return;
    }
    if (!pProps->DeterminePlaySource(false))
    {
        return;
    }

    if (pSource3D)
    {
        source3D.CopyParameters(*pSource3D);
        source3D.SetProperties(const_cast<Properties*>(pProps));
    }

    const float fPriority = pProps->CalculatePriority(source3D.mPos3D, source3D.mVel3D);
    if (fPriority <= 0.0f)
    {
        return;
    }

    const unsigned int uiIndex =
        ((unsigned int)pStream - (unsigned int)EngineBase::smStreams) / sizeof(Stream);

    if (bQueue)
    {
        FireForget* const pFF = AllocFireForget(uiIndex, fPriority, pProps->Get3DMode());
        if (!pFF)
        {
            return;
        }
        pFF->mProperties = const_cast<Properties*>(pProps);
        pFF->mPos = *source3D.mPos3D;
        pFF->mVel = *source3D.mVel3D;
        pFF->mSegmentID = uiSegmentID;
        pFF->mGain = fGain;
        pFF->mPitch = pProps->SourceVariation::CalculatePitch(pProps->mPitch);
        return;
    }

    Stream* const pPlaying = &EngineBase::smStreams[uiIndex];
    if (pPlaying->GetPlayState() != SourceTransport::playState_stopped && smPlayingProps[uiIndex]
        && !(fPriority >= smPlayingProps[uiIndex]->CalculatePriority(&smPlayingPos[uiIndex],
                                                                     &smPlayingVel[uiIndex])))
    {
        return;
    }

    if (!pProps->SetupStream(&EngineBase::smStreams[uiIndex], uiSegmentID))
    {
        return;
    }

    smPlayingProps[uiIndex] = const_cast<Properties*>(pProps);
    smPlayingPos[uiIndex] = *source3D.mPos3D;
    smPlayingVel[uiIndex] = *source3D.mVel3D;
    pPlaying->SetPitch(pProps->SourceVariation::CalculatePitch(pProps->mPitch));
    pPlaying->SetGain(fGain);
    pPlaying->SetPosition(&smPlayingPos[uiIndex]);
    pPlaying->SetVelocity(&smPlayingVel[uiIndex]);
    pPlaying->Play(true);
}

void __cdecl SoundStream::Play(const Properties* pProps, bool bQueue)
{
    Play(pProps, 0, bQueue);
}

void SoundStream::Properties::SetupSoundStream(SoundStream* pStream) const
{
    const unsigned int uiStreamID = mStreamID;
    pStream->mInfo = StreamBase::Info::Find(uiStreamID);
    if (!pStream->mInfo)
    {
        return;
    }

    pStream->SetVoiceVirtualManager(pStream->mInfo->GetStreamManager());
    pStream->SetLooping(GetLooping());
    pStream->SourceBus::SetBus(mBus);
    pStream->SetReverbGain(mReverbGain);
    pStream->SetPan(mPan);
    pStream->SetRollIn(mRollInFactor);
    pStream->SetRollInDistance(mRollInDistance);
    pStream->SetMinDistance(mMinDistance);
    pStream->SetMuteDistance(mMuteDistance);
    pStream->SetMaxDistance(mMaxDistance);
    pStream->SetRollOff(mRollOffFactor);
    pStream->Set3DMode(Get3DMode());
    pStream->SetDopplerMode(GetDopplerMode());
    pStream->SetBias(mBias);
    pStream->SetPriority(mPriority);
    pStream->SetSpaceDistance(mSpaceDistance);
}

void SoundStream::Play(bool bRestart)
{
    if (!mProperties->DeterminePlaySource(false))
    {
        return;
    }

    const unsigned int uiSegmentID = (unsigned int)mProperties->mSelObjectWeightList->GetObjectA();
    const unsigned int uiStreamID = mProperties->mStreamID;
    const StreamBase::Info* pInfo = StreamBase::Info::Find(uiStreamID);
    if (pInfo)
    {
        unsigned int uiSearchKey = uiSegmentID;
        const StreamBase::Segment* pSegment = (const StreamBase::Segment*)bsearch(
            &uiSearchKey, pInfo->mSegments, pInfo->mNumSegments, sizeof(StreamBase::Segment),
            StreamBase::Segment::CompareSearch);
        if (pSegment)
        {
            SetPitch(mProperties->SourceVariation::CalculatePitch(mProperties->mPitch));
            SetGain(mProperties->SourceVariation::CalculateGain(mProperties->mGain));
            SetSample((const Sample*)pSegment);
            if (mProperties->GetRandomPlayPosition())
            {
                const unsigned int uiLength = pSegment->mLength;
                mPlaybackPosition = (unsigned int)(sndRandom.GetFloat() * (float)uiLength);
                SourceTransport::mFlags |= SourceTransport::flags_updatePlaybackPosition;
            }

            SourceBus::Play(this);
            VoiceVirtual::Play(bRestart);
        }
    }
}

}

namespace Snd
{

void __cdecl SoundStream::Properties::DestroyAll()
{
    StopAll();
    while (!smPropertyList.IsEmpty())
    {
        delete (Properties*)((char*)smPropertyList.mHead.mNext - offsetof(Properties, mNode));
    }
}
}

namespace Snd
{

const SoundStream::Properties* __cdecl SoundStream::Properties::FindByHashID(unsigned int uiHashID)
{
    for (PblListSingle::Node* pNode = smPropertyList.mHead.mNext;
         pNode != &smPropertyList.mHead; pNode = pNode->mNext)
    {
        const Properties* const pProps =
            (const Properties*)pNode->GetObjectA(&smPropertyList, offsetof(Properties, mNode));
        if (pProps->mHashID == uiHashID)
        {
            return pProps;
        }
    }
    return 0;
}
}

namespace Snd
{

SoundStream::Properties::~Properties()
{
}
}
