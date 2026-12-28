extern "C" { extern volatile int g_r0SndJobBusy; void R0SndJobGuard(const char* pcWhere, void* pCaller); }
#include "sndsoundlayered.h"

#include <float.h>

#include "PebbleFL/Common/PblRandom.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"

namespace Snd
{

template <>
void Allocator<SoundLayered::FireForgetLayer>::operator delete(void* p, unsigned int uiSize)
{
    (void)uiSize;
    switch (((SoundLayered::FireForgetLayer*)p)->GetAllocType())
    {
    case allocType_heap:
        Free(p);
        break;
    case allocType_tempHeap:
        FreeTemp(p);
        break;
    default:
        break;
    }
}
}

namespace Snd
{

SoundLayered::FireForgetLayer* SoundLayered::smFireForgetLayers;

bool SoundLayered::smIsOpen;

unsigned char SoundLayered::smFireForgetLayerStorage[5888];

PblListDouble SoundLayered::FireForgetLayer::smInactiveList;

PblListDouble SoundLayered::FireForgetLayer::smActiveList;

FreeList SoundLayered::Properties::Layer::smFreeList(sizeof(SoundLayered::Properties::Layer), 1, true, 8);

FreeList SoundLayered::Properties::smFreeList(0x0c, 1, true, 8);

FreeList SoundLayered::SoundLayer::smFreeList(sizeof(SoundLayered::SoundLayer), 1, false, 0x40);

PblListSingle SoundLayered::Properties::smPropertyList;

PblListDouble SoundLayered::smSoundLayeredList;

template <>
void Allocator<SoundLayered::FireForgetLayer>::operator delete(void* p,
                                                               void* pMemory,
                                                               bool bTemp)
{
    (void)pMemory;
    (void)bTemp;

    if (!p)
    {
        return;
    }

    switch (((SoundLayered::FireForgetLayer*)p)->GetAllocType())
    {
    case allocType_heap:
        Free(p);
        break;
    case allocType_tempHeap:
        FreeTemp(p);
        break;
    default:

        break;
    }
}

void SoundLayered::Open()
{
    for (unsigned int i = 0; i < 64; ++i)
    {
        new (&((FireForgetLayer*)smFireForgetLayerStorage)[i], false) FireForgetLayer();
    }

    smFireForgetLayers = (FireForgetLayer*)smFireForgetLayerStorage;
    smIsOpen = true;
}

void SoundLayered::FireForgetLayer::Update(float fDeltaTime)
{
    if (mTimeElapsed >= mTriggerTime)
    {
        const Sound::Properties* pProps = mLayer->mSoundProps;
        Sound::Play(pProps->Get3DMode() ? &mSource3D : 0, pProps, 0, 0, true);
        mNode.Remove();
        smInactiveList.AddLast(&mNode);
    }
    mTimeElapsed += fDeltaTime;
}

void SoundLayered::FireForgetLayer::UpdateAll(float fDeltaTime)
{
    for (PblListDouble::Itor itor(smActiveList); itor.GetNode() != smActiveList.GetTerminator();)
    {
        FireForgetLayer* const pLayer = (FireForgetLayer*)itor.GetNode()->GetObjectA(&smActiveList, offsetof(FireForgetLayer, mNode));
        ++itor;
        pLayer->Update(fDeltaTime);
    }
}

void SoundLayered::UpdateAll(float fDeltaTime)
{
    PblListDouble::Node* pLink = smSoundLayeredList.mTerminator.mNext;
    while (pLink != &smSoundLayeredList.mTerminator)
    {
        ((SoundLayered*)pLink->GetObjectA(&smSoundLayeredList, offsetof(SoundLayered, mNode)))->Update(fDeltaTime);
        pLink = pLink->mNext;
    }
    FireForgetLayer::UpdateAll(fDeltaTime);
}

void SoundLayered::SoundLayerDestroy(SoundLayer* pLayer)
{
    delete pLayer;
}

__forceinline void SoundLayered::FreeLayers(void (__cdecl* pLayerDestroy)(SoundLayer*))
{
    if (mProperties)
    {
        mProperties = 0;
    }
    while (!mSoundList.IsEmpty())
    {
        pLayerDestroy((SoundLayer*)mSoundList.GetFirst()->GetObjectA(
            &mSoundList, offsetof(SoundLayer, mLayerNode)));
    }
}

void SoundLayered::RemoveAll()
{
    for (PblListDouble::Itor itor(smSoundLayeredList); itor.GetNode() != smSoundLayeredList.GetTerminator();)
    {
        SoundLayered* const pSound = (SoundLayered*)itor.GetNode()->GetObjectA(&smSoundLayeredList, offsetof(SoundLayered, mNode));
        ++itor;
        pSound->Stop();
        pSound->mNode.Remove();
        pSound->FreeLayers(SoundLayerDestroy);
    }
}

void SoundLayered::FireForgetLayer::StopAll()
{
    for (PblListDouble::Itor itor(smActiveList); itor.GetNode() != smActiveList.GetTerminator();)
    {
        FireForgetLayer* const pLayer = (FireForgetLayer*)itor.GetNode()->GetObjectA(&smActiveList, offsetof(FireForgetLayer, mNode));
        ++itor;
        pLayer->Stop();
    }
}

SoundLayered::Properties* __cdecl SoundLayered::Properties::FindByHashID(unsigned int uiHashID)
{
    for (PblListSingle::Node* pNode = smPropertyList.mHead.mNext; pNode != &smPropertyList.mHead;
         pNode = pNode->mNext)
    {
        Properties* pProps = (Properties*)pNode->GetObjectA(&smPropertyList, offsetof(Properties, mNode));
        if (pProps->mHashID == uiHashID)
        {
            return pProps;
        }
    }
    return 0;
}

extern PblRandom sndRandom;

SoundLayered::SoundLayered()
    : mTimeElapsed(0.0f),
      mStopTime(FLT_MAX),
      mProperties(0)
{
    smSoundLayeredList.AddLast(&mNode);
}

SoundLayered::~SoundLayered()
{
    FreeLayers(SoundLayerDestroy);
    if (mNode.IsAttached())
    {
        mNode.Remove();
    }
}

Sound* SoundLayered::FindLayerByHashID(unsigned int uiHashID)
{
    PblListSingle::Node* pSoundNode = mSoundList.mHead.mNext;
    for (const PblListSingle::Node* pNode = mProperties->mLayerList.mHead.mNext;
         pNode != &mProperties->mLayerList.mHead;
         pNode = pNode->mNext, pSoundNode = pSoundNode->mNext)
    {
        const Properties::Layer* pLayer =
            (const Properties::Layer*)pNode->GetObjectA(&mProperties->mLayerList, offsetof(Properties::Layer, mNode));
        if (pLayer->mHashID == uiHashID)
        {            return (SoundLayer*)pSoundNode->GetObjectA(
                &mSoundList, offsetof(SoundLayer, mLayerNode));
        }
    }
    return 0;
}

void SoundLayered::Update(float fDeltaTime)
{
    PlayState ePlayState = GetCurrentPlayState();
    const PlayState eDesired = QueryDesiredPlayState();
    SourceTransport::mFlags = (unsigned short)
        (SourceTransport::mFlags & ~(unsigned int)flags_updateTransport);
    const Properties* const pProps = mProperties;

    if (pProps && eDesired != playState_invalid && ePlayState != eDesired)
    {
        PblListSingle::Itor soundItor(mSoundList);
        switch (eDesired)
        {
        case playState_playing:
        {
            PblListSingle::Itor itor(pProps->mLayerList);
            mTimeElapsed = 0.0f;
            mStopTime = 0.0f;
            for (; itor.GetNode() != pProps->mLayerList.GetTerminator(); ++itor, ++soundItor)
            {
                const Properties::Layer* const pLayer = (const Properties::Layer*)itor.GetNode()->GetObjectA(
                    &pProps->mLayerList, offsetof(Properties::Layer, mNode));
                SoundLayer* const pSound = (SoundLayer*)soundItor.GetNode()->GetObjectA(
                    &mSoundList, offsetof(SoundLayer, mLayerNode));
                pSound->mPlayTime =
                    (sndRandom.GetFloat() - 0.5f) * pLayer->mDelayVar * 2.0f + pLayer->mDelay;
                pSound->mStopTime =
                    (sndRandom.GetFloat() - 0.5f) * pLayer->mPlayTimeVar * 2.0f
                    + pLayer->mPlayTime + pSound->mPlayTime;
                if (pSound->mStopTime > mStopTime)
                {
                    mStopTime = pSound->mStopTime;
                }
            }
            break;
        }

        case playState_paused:
            for (; soundItor.GetNode() != mSoundList.GetTerminator(); ++soundItor)
            {
                ((SoundLayer*)soundItor.GetNode()->GetObjectA(&mSoundList, offsetof(SoundLayer, mLayerNode)))->Pause();
            }
            break;

        case playState_stopped:
            for (; soundItor.GetNode() != mSoundList.GetTerminator(); ++soundItor)
            {
                SoundLayer* const pSound = (SoundLayer*)soundItor.GetNode()->GetObjectA(
                    &mSoundList, offsetof(SoundLayer, mLayerNode));
                pSound->SourceBus::Stop(pSound);
                pSound->VoiceVirtual::Stop();
            }
            break;
        }
        SetPlayState(eDesired);
        ePlayState = eDesired;
    }

    if (ePlayState == playState_playing && mProperties)
    {
        for (PblListSingle::Itor soundItor(mSoundList);
             soundItor.GetNode() != mSoundList.GetTerminator(); ++soundItor)
        {
            SoundLayer* const pSound = (SoundLayer*)soundItor.GetNode()->GetObjectA(
                &mSoundList, offsetof(SoundLayer, mLayerNode));
            if (pSound->GetPlayState() == playState_playing)
            {
                if (mTimeElapsed >= pSound->mStopTime)
                {
                    pSound->SourceBus::Stop(pSound);
                    pSound->VoiceVirtual::Stop();
                }
            }
            else if (mTimeElapsed >= pSound->mPlayTime)
            {
                pSound->Play(true);
            }
        }
        if (mTimeElapsed >= mStopTime)
        {
            Stop();
        }
        mTimeElapsed += fDeltaTime;
    }
}

inline float __cdecl SoundLayered::FireForgetLayer::CalculatePriority(Source3D* pSource3D,
                                                                      const Sound::Properties* pProps)
{
    SourceTransport transport;
    transport.mPlaybackPosition = 0;
    transport.mFlags = SourceTransport::flags_stopped;
    transport.Play(true);
    const Source2D3D* pSource2D3D = pProps;
    const Sample* pSample = (const Sample*)pProps->mSelObjectWeightList->GetObjectA();
    return pProps->SourceVirtual::CalculatePriority(&transport, pSource2D3D, pSource3D, 0,
                                                    pSample, 1.0f, false);
}

__forceinline SoundLayered::FireForgetLayer* __cdecl SoundLayered::FireForgetLayer::StealLayer(float fPriority)
{
    FireForgetLayer* pSteal = 0;
    float fLowest = FLT_MAX;
    for (PblListDouble::Node* pLink = smActiveList.mTerminator.mNext; pLink != &smActiveList.mTerminator;
         pLink = pLink->mNext)
    {
        FireForgetLayer* pLayer = pLink == &smInactiveList.mTerminator
            ? 0
            : (FireForgetLayer*)((char*)pLink - offsetof(FireForgetLayer, mNode));
        if (fPriority > pLayer->mPriority && fLowest > pLayer->mPriority)
        {
            fLowest = pLayer->mPriority;
            pSteal = pLayer;
        }
    }
    return pSteal;
}

SoundLayered::FireForgetLayer* __cdecl SoundLayered::FireForgetLayer::GetFreeLayer()
{
    PblListDouble::Node* pFirst = smInactiveList.mTerminator.mNext;
    if (pFirst == &smInactiveList.mTerminator)
    {
        return 0;
    }
    return (FireForgetLayer*)((char*)pFirst - offsetof(FireForgetLayer, mNode));
}

void SoundLayered::FireForgetLayer::Play(Source3D* pSource3D, const Properties::Layer* pLayer, float fPriority)
{
    if (pSource3D)
    {
        mSource3D = *pSource3D;
        mPos = *pSource3D->mPos3D;
        mVel = *pSource3D->mVel3D;
        mSource3D.SetPosition(&mPos);
        mSource3D.SetVelocity(&mVel);
    }
    mLayer = pLayer;
    mTimeElapsed = 0.0f;
    mTriggerTime = (sndRandom.GetFloat() - 0.5f) * pLayer->mDelayVar * 2.0f + pLayer->mDelay;
    mNode.Remove();
    smActiveList.AddLast(&mNode);
    if (0.0f == fPriority)
    {
        mPriority = CalculatePriority(pSource3D, pLayer->mSoundProps);
    }
    else
    {
        mPriority = fPriority;
    }
}

void __cdecl SoundLayered::Play(Source3D* pSource3D, const Properties* pProps)
{
    if (__builtin_expect(g_r0SndJobBusy, 0)) R0SndJobGuard("SoundLayered::Play", __builtin_return_address(0));
    const PblListSingle* const pList = &pProps->mLayerList;
    for (PblListSingle::Itor itor(pList); itor.GetNode() != pList->GetTerminator(); ++itor)
    {
        Properties::Layer* const pLayer = (Properties::Layer*)itor.GetNode()->GetObjectA(
            pList, offsetof(Properties::Layer, mNode));
        if (0.0f == pLayer->mDelay)
        {
            Sound::Play(pLayer->mSoundProps->Get3DMode() ? pSource3D : 0,
                        pLayer->mSoundProps, 0, 0, true);
        }
        else
        {
            float fPriority = 0.0f;
            FireForgetLayer* pFireForget = FireForgetLayer::GetFreeLayer();
            pSource3D->SetProperties(pLayer->mSoundProps);
            pSource3D->mFlags |= Source3D::flags_updateListener;
            pSource3D->DetermineClosestListener();
            if (!pFireForget)
            {
                fPriority = FireForgetLayer::CalculatePriority(pSource3D,
                                                             pLayer->mSoundProps);
                pFireForget = FireForgetLayer::StealLayer(fPriority);
            }
            if (pFireForget)
            {
                pFireForget->Play(pSource3D, pLayer, fPriority);
            }
            pSource3D->SetProperties(0);
        }
    }
}

void SoundLayered::SetPosition(const PblVector3* pPos)
{
    for (PblListSingle::Itor it(mSoundList); it.GetNode() != mSoundList.GetTerminator(); ++it)
    {
        PblListSingle::Node* pNode = it.GetNode();
        SoundLayer* pSound = pNode == &mSoundList.mHead
            ? 0
            : (SoundLayer*)((char*)pNode - offsetof(SoundLayer, mLayerNode));
        pSound->Source3D::SetPosition(pPos);
    }
}

void SoundLayered::SetProperties(const Properties* pProps, SoundLayer* (__cdecl* pLayerCreate)(void),
                                 void (__cdecl* pLayerDestroy)(SoundLayer*))
{
    FreeLayers(pLayerDestroy);
    if (!pProps)
    {
        return;
    }
    for (PblListSingle::Itor it(pProps->mLayerList); it.GetNode() != pProps->mLayerList.GetTerminator(); ++it)
    {
        const Properties::Layer* pLayer =
            (const Properties::Layer*)it.GetNode()->GetObjectA(&pProps->mLayerList, offsetof(Properties::Layer, mNode));
        SoundLayer* pSound = pLayerCreate();
        if (!pSound)
        {
            while (!mSoundList.IsEmpty())
            {
                pLayerDestroy((SoundLayer*)mSoundList.GetFirst()->GetObjectA(
                    &mSoundList, offsetof(SoundLayer, mLayerNode)));
            }
            return;
        }
        mSoundList.AddLast(&pSound->mLayerNode);
        pSound->Sound::SetProperties(pLayer->mSoundProps);
    }
    mProperties = pProps;
}

void SoundLayered::SetVelocity(const PblVector3* pVel)
{
    for (PblListSingle::Itor it(mSoundList); it.GetNode() != mSoundList.GetTerminator(); ++it)
    {
        PblListSingle::Node* pNode = it.GetNode();
        SoundLayer* pSound = pNode == &mSoundList.mHead
            ? 0
            : (SoundLayer*)((char*)pNode - offsetof(SoundLayer, mLayerNode));
        pSound->Source3D::SetVelocity(pVel);
    }
}

}

namespace Snd
{

SoundLayered::Properties::~Properties()
{
    while (!mLayerList.IsEmpty())
    {
        delete (Layer*)((char*)mLayerList.mHead.mNext - offsetof(Layer, mNode));
    }
}
}

namespace Snd
{

void SoundLayered::Close()
{
    for (unsigned int i = 0; i < 64; ++i)
    {
        delete (FireForgetLayer*)(smFireForgetLayerStorage + i * sizeof(FireForgetLayer));
    }
    smFireForgetLayers = 0;
    smIsOpen = false;
}
}

namespace Snd
{

SoundLayered::Properties::Layer* SoundLayered::Properties::FindLayerByHashID(unsigned int uiHashID)
{
    for (PblListSingle::Node* pNode = mLayerList.mHead.mNext; pNode != &mLayerList.mHead;
         pNode = pNode->mNext)
    {
        Layer* const pLayer = (Layer*)pNode->GetObjectA(&mLayerList, offsetof(Layer, mNode));
        if (pLayer->mHashID == uiHashID)
        {
            return pLayer;
        }
    }
    return 0;
}
}

namespace Snd
{

void __cdecl SoundLayered::Properties::Load(PblFileChunk& chunk, bool bOnce)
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
}

namespace Snd
{

void SoundLayered::Properties::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        const unsigned int uiID = child._pFile->Read32();
        switch (uiID)
        {
        case 0x07A640F6u:
        {
            const char cVersion = child._pFile->Read8();
            const unsigned int uiHashID = child._pFile->Read32();
            Sound::Properties* const pSoundProps =
                (Sound::Properties*)Sound::Properties::FindByHashID(child._pFile->Read32());
            if (pSoundProps)
            {
                const float fDelay = child._pFile->ReadFloat();
                const float fDelayVar = cVersion >= 4 ? child._pFile->ReadFloat() : 0.0f;
                const float fPlayTime = cVersion >= 5 ? child._pFile->ReadFloat() : FLT_MAX;
                const float fPlayTimeVar = cVersion >= 6 ? child._pFile->ReadFloat() : 0.0f;
                new Layer(pSoundProps, fDelay, fDelayVar, fPlayTime, fPlayTimeVar, uiHashID,
                          mLayerList);
            }
            break;
        }
        case 0x8D39BDE6u:
        {
            child._pFile->Read8();
            mHashID = child._pFile->Read32();
            break;
        }
        }
    }
}
}
